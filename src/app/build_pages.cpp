#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include "content.h"
#include "hud.h"
#include "input.h"
#include "mathx.h"
#include "pages.h"
#include "shop.h"
// Two pages of the shop: what is recommended for the fighter, and the build that the player puts together. What they are made of is in builds.cpp.
namespace vor {
using namespace tone;
namespace {
constexpr float kLeft = 40, kRight = 1200;
enum { kUse, kEdit, kFinish, kCopy, kPaste, kClear, kUndo, kCategory };      // buttons
// Recommended
constexpr float kAdviceTop = 274, kAdviceRow = 108, kAdviceLeft = 190, kAdvicePitch = 126, kAdviceIcon = 62;
Box useBox() { return {{980, 210}, {220, 46}}; }
// My build
constexpr float kPlanTop = 246, kPlanFoot = 700, kPlanFootEditing = 436, kShelfTop = 454, kShelfRow = 62, kShelfLeft = 252, kShelfIcon = 48;
constexpr float kPad = 10, kHead = 30, kBetween = 8;                   // of the boxes around the categories
float shelfPitch(int most) { return std::min(150.f, (kRight - kShelfLeft) / float(most)); }
Box groupBox(int g) { return {{kLeft, kShelfTop + 28 + float(g) * 50}, {138, 44}}; }
float fusedPitch(const ShopDef& s) {
  int count[kItemGroups]{}, most = 1;
  for (const int i : s.fused) most = std::max(most, ++count[s.items[size_t(i)].group]);
  return std::min(237.f, (kRight - kShelfLeft) / float(most));
}
const char* nameOf(const Plan::Category& c) { return c.name.empty() ? "Items" : c.name.c_str(); }
void nameBelow(Ui& ui, Box b, const std::string& name, float room, glm::vec4 color, bool one = false) {      // one: in one line, because something else stands below
  Letters l{15, color, kNarrow, 0, 1};
  const size_t gap = !one && Ui::width(name, l) > room ? name.find(' ') : std::string::npos;
  const std::string first = name.substr(0, gap), second = gap == std::string::npos ? "" : name.substr(gap + 1);
  l.size *= std::min(1.f, room / std::max(Ui::width(first, l), Ui::width(second, l)));
  ui.text({b.mid().x, b.bottom() + 15}, first, l);
  if (!second.empty()) ui.text({b.mid().x, b.bottom() + 32}, second, l);
}
// A small sheet of paper in the lower right corner: there is a note on it.
void noteMark(Ui& ui, Box b) {
  const Box paper{{b.right() - 17, b.bottom() - 17}, {14, 14}};
  ui.rect(paper.grown(1.5f), kInk, 3), ui.rect(paper, kGlow, 2);
  for (int i = 0; i < 3; ++i) ui.rect({paper.pos + glm::vec2(3, 3 + 3.2f * float(i)), {i == 2 ? 5.f : 8.f, 1.4f}}, kInk);
}
}

std::vector<ShopPage::Tile> ShopPage::adviceTiles(const Advice& a) {
  std::vector<Tile> all;
  int row = 0;
  const auto add = [&](size_t i, int item, const std::string& note) { all.push_back({item, {{kAdviceLeft + (kAdvicePitch - kAdviceIcon) / 2 + kAdvicePitch * float(i), kAdviceTop + kAdviceRow * float(row)}, glm::vec2(kAdviceIcon)}, note}); };
  for (const Build* part : {&a.start, &a.core, &a.late}) { for (size_t i = 0; i < part->size(); ++i) add(i, (*part)[i], {}); ++row; }
  for (size_t i = 0; i < a.other.size(); ++i) add(i, a.other[i].item, a.other[i].when);
  return all;
}
std::vector<ShopPage::Tile> ShopPage::shelfTiles(const ShopDef& s, int group) {
  if (group == kItemGroups) {                               // what is fused: a row for each group, as there is only one tier
    std::vector<Tile> all;
    int at[kItemGroups]{};
    const float pitch = fusedPitch(s);
    for (const int i : s.fused) { const int g = s.items[size_t(i)].group; all.push_back({i, {{kShelfLeft + pitch * float(at[g]++), kShelfTop + kShelfRow * float(g)}, glm::vec2(kShelfIcon)}, {}}); }
    return all;
  }
  const float pitch = shelfPitch(widest(s, group));
  std::vector<Tile> all;
  int at[kTiers]{};
  for (size_t i = 0; i < s.items.size(); ++i)
    if (const ItemDef& d = s.items[i]; d.group == group && d.tier <= kTiers) all.push_back({int(i), {{kShelfLeft + pitch * float(at[d.tier - 1]++), kShelfTop + kShelfRow * float(d.tier - 1)}, glm::vec2(kShelfIcon)}, {}});
  return all;
}
struct ShopPage::Laid {
  struct Part { Box box, name, plus; std::vector<Box> items; glm::vec2 first{0}; int wide = 1; };       // wide: how many stand side by side
  std::vector<Part> parts;                             // one for each category. An empty one has no size unless the build is being changed
  float icon = 0;
  glm::vec2 step{0};                                   // from one item to the next
};
int ShopPage::fewest(const World& w, const Fighter& f, int item) { const int first = w.suits(f, item) ? lacking(w, f, item) : -1; return first >= 0 ? first : item; }
bool ShopPage::shows(const World& w, const Fighter& f, int item) { return w.fuses(item) && w.suits(f, item) && w.placeOf(f, item) < 0 && !w.parts(f, item); }
std::vector<ShopPage::Tile> ShopPage::lackTiles(const World& w, const Fighter& f, const Plan& p, const Laid& l) {
  constexpr float kSize = 21, kStep = 27;
  std::vector<Tile> all;
  int at = 0;
  for (size_t c = 0; c < l.parts.size(); ++c)
    for (size_t i = 0; i < l.parts[c].items.size(); ++i, ++at) {
      const int item = p.categories[c].items[i];
      if (!shows(w, f, item)) continue;
      const Build& parts = w.shop().items[size_t(item)].fuse.parts;
      const Box b = l.parts[c].items[i];
      for (size_t n = 0; n < parts.size(); ++n) all.push_back({parts[n], {{b.mid().x + kStep * (float(n) - float(parts.size() - 1) / 2) - kSize / 2, b.bottom() + 25}, glm::vec2(kSize)}, {}, kOfPlan + 8 * at + int(n)});
    }
  return all;
}
// Boxes side by side, as large as there is room for. While the build is changed each has a free place at its end, which what is held may take. So the
// boxes stay where they are during a drag.
ShopPage::Laid ShopPage::laid(const Plan& p) const {
  const bool open = editing_;
  const Box area{{kLeft, kPlanTop}, {kRight - kLeft, (open ? kPlanFootEditing : kPlanFoot) - kPlanTop}};
  for (float icon = open ? 62.f : 72.f;; icon -= 2) {
    Laid l;
    l.icon = icon, l.step = open ? glm::vec2(icon + 10) : glm::vec2(std::max(icon + 14, 98.f), icon + 48);
    const int most = int((area.size.x - 2 * kPad) / l.step.x);
    glm::vec2 at = area.pos;
    float deep = 0;
    size_t line = 0;
    const auto even = [&](size_t end) { for (; line < end; ++line) if (l.parts[line].box.size.x > 0) l.parts[line].box.size.y = deep; };
    for (const Plan::Category& c : p.categories) {
      Laid::Part part;
      const int n = int(std::count_if(c.items.begin(), c.items.end(), [&](int i) { return !dragging_ || i != held_; })) + int(open);
      if (n > 0) {
        part.wide = std::clamp(n, 1, most);
        const float name = icon > 40 ? Ui::width(nameOf(c), {18, kBone, kNarrow, .04f}) + (c.optional ? 96.f : 30.f) : 0;      // of its name, unless room is scarce
        const glm::vec2 size(std::max(float(part.wide) * l.step.x + 2 * kPad, std::max(open ? 176.f : 150.f, name)), kHead + float((n + part.wide - 1) / part.wide) * l.step.y + 6);
        if (at.x > area.pos.x && at.x + size.x > area.right() + .5f) even(l.parts.size()), at = {area.pos.x, at.y + deep + kBetween}, deep = 0;
        part.box = {at, size}, part.name = {at + 4.f, {size.x - 8, kHead - 6}}, part.first = at + glm::vec2(kPad, kHead);
        const auto place = [&](size_t i) { return Box{part.first + glm::vec2(l.step.x * float(int(i) % part.wide) + (l.step.x - icon) / 2, l.step.y * float(int(i) / part.wide) + 3), glm::vec2(icon)}; };
        for (size_t i = 0; i < c.items.size(); ++i) part.items.push_back(place(i));
        if (open) part.plus = place(c.items.size());
        at.x += size.x + kBetween, deep = std::max(deep, size.y);
      }
      l.parts.push_back(std::move(part));
    }
    even(l.parts.size());
    if (at.y + deep <= area.bottom() + .5f || icon <= 26) return l;
  }
}
std::vector<ShopPage::Command> ShopPage::commands(const Builds& builds, const std::string& who) const {
  const Plan& p = builds.of(who);
  std::vector<Command> all;
  float right = kRight;
  const auto add = [&](int id, const char* what, float wide, bool enabled = true) { right -= wide, all.push_back({kButton + id, what, {{right, 200}, {wide, 36}}, enabled}), right -= 8; };
  if (editing_) add(kFinish, "Done", 110), add(kUndo, "Undo", 84, builds.undoable(who)), add(kClear, "Clear", 84, p != Plan{}), add(kPaste, "Paste a build", 134), add(kCategory, "Add a category", 146, p.categories.size() < kMostCategories);
  else if (!p.empty()) add(kEdit, "Edit", 110), add(kCopy, "Copy to share", 146);
  else {
    const float y = 400, wide = 262;
    float x = (kLeft + kRight) / 2 - (3 * wide + 2 * 14) / 2;
    for (const auto& [id, what] : {std::pair{kEdit, "Make a build"}, std::pair{kUse, "Use the recommended one"}, std::pair{kPaste, "Paste a build"}}) all.push_back({kButton + id, what, {{x, y}, {wide, 46}}, true}), x += wide + 14;
  }
  return all;
}

void ShopPage::listChoices(std::vector<Choice>& list, const Ui& ui, const World& w, const Fighter& f, const Builds& builds) const {
  const std::string& who = w.def(f.self).id;
  const auto add = [&](int id, Box b, bool enabled) { list.push_back({id, pixels(ui, b), enabled}); };
  if (tab_ == Fusions) {
    for (const Tile& t : fusionTiles(w.shop())) add(t.item, t.box, true);
    int n = 0;
    for (const Tile& t : partTiles(w.shop())) add(kOfFusion + n++, t.box.grown(3), true);      // over the cards
  } else if (tab_ >= Groups) for (const Tile& t : groupTiles(w.shop(), tab_ - Groups)) add(t.item, t.box.grown(4), true);
  else if (tab_ == Recommended) {
    const Advice a = adviceFor(builds.advice, w, f);
    for (const Tile& t : adviceTiles(a)) add(t.item, t.box.grown(4), true);
    if (editing_ || builds.of(who).empty()) add(kButton + kUse, useBox(), a.plan() != builds.of(who));
  } else {
    const Plan& p = builds.of(who);
    const Laid l = laid(p);
    int n = 0;
    for (size_t c = 0; c < l.parts.size(); ++c) {
      for (const Box& b : l.parts[c].items) add(kPlanned + n++, b.grown(4), true);
      if (editing_) add(kInto + int(c), l.parts[c].plus.grown(4), true), add(kName + int(c), l.parts[c].name, true);
    }
    if (editing_) {
      for (const Tile& t : shelfTiles(w.shop(), shelf_)) add(t.item, t.box.grown(4), true);
      for (int g = 0; g <= kItemGroups; ++g) add(kShelf + g, groupBox(g), true);
    } else for (const Tile& t : lackTiles(w, f, p, l)) add(t.id, t.box.grown(2), true);
    for (const Command& c : commands(builds, who)) add(c.id, c.box, c.enabled);
  }
}
int ShopPage::itemAt(int id, const World& w, const Fighter& f, const Builds& builds) const {
  if (id < 0) return -1;
  if (id < kPlaces) return size_t(id) < w.shop().items.size() ? id : -1;
  if (id < kPlaces + kItems) return f.items[id - kPlaces] - 1;
  if (id >= kOfPlan) { const Plan& p = builds.of(w.def(f.self).id); for (const Tile& t : lackTiles(w, f, p, laid(p))) if (t.id == id) return t.item; return -1; }
  if (id >= kOfFusion) { const std::vector<Tile> all = partTiles(w.shop()); return size_t(id - kOfFusion) < all.size() ? all[size_t(id - kOfFusion)].item : -1; }
  const Build b = builds.of(w.def(f.self).id).all();
  return id >= kPlanned && size_t(id - kPlanned) < b.size() ? b[size_t(id - kPlanned)] : -1;
}
void ShopPage::change(const World& w, const Fighter& f, Builds& builds, int item) {
  const std::string& who = w.def(f.self).id;
  const Plan& p = builds.of(who);
  const bool out = p.find(item).there();
  if (!out && p.full()) { say("Your build is full, take something out first."), sound_ = "deny"; return; }
  builds.toggle(who, item, into_), saidFor_ = 100, sound_ = out ? "lift" : "place";
  if (!out) ponder(w, f, builds, item);
}
void ShopPage::ponder(const World& w, const Fighter& f, const Builds& builds, int item) {
  const std::string& who = w.def(f.self).id;
  if (w.shop().items[size_t(item)].imbue && w.suits(f, item) && builds.of(who).find(item).there()) open(Sheet::Note, builds, who, item);
}
// A choice of the open page.
void ShopPage::pressed(int id, const World& w, const Fighter& f, Builds& builds) {
  const std::string& who = w.def(f.self).id;
  if (id >= kShelf && id <= kShelf + kItemGroups) { shelf_ = id - kShelf, sound_ = "press"; return; }
  if (id >= kInto && id < kInto + int(kMostCategories)) { into_ = id - kInto, sound_ = "press"; return; }
  if (id >= kName && id < kName + int(kMostCategories)) { into_ = id - kName, open(Sheet::Category, builds, who, into_), sound_ = "press"; return; }
  if (id >= kButton && id < kPlanned) {
    sound_ = "press";
    switch (id - kButton) {
      case kUse: builds.set(who, adviceFor(builds.advice, w, f).plan()), tab_ = Mine, focus_ = {}, into_ = 0; return say(editing_ ? "This is your build now. Change it as you like." : "This is your build now. Press Edit to change it.");
      case kEdit: editing_ = true, focus_ = {}, into_ = 0, saidFor_ = 100; return;
      case kFinish: editing_ = false, focus_ = {}, saidFor_ = 100, sound_ = "lock"; return;
      case kCopy: return copyBuild(w, f, builds);
      case kPaste: return pasteBuild(w, f, builds);
      case kClear: builds.set(who, {}), into_ = 0, sound_ = "back"; return say("Your build is empty. Undo brings it back.");
      case kUndo: builds.undo(who), saidFor_ = 100; return;
      case kCategory: into_ = int(builds.of(who).categories.size()); return open(Sheet::Category, builds, who, into_);
      default: return;
    }
  }
  const int item = itemAt(id, w, f, builds);
  if (item < 0) return;
  if (!changing()) return buy(w, f, builds, tab_ == Mine && id >= kPlanned && id < kName ? fewest(w, f, item) : item);
  if (id >= kPlanned) open(Sheet::Note, builds, who, item), sound_ = "press";
  else change(w, f, builds, item);
}
void ShopPage::copyBuild(const World& w, const Fighter& f, const Builds& builds) {
  const CharacterDef& d = w.def(f.self);
  tab_ = Mine, sound_ = "back";
  if (builds.of(d.id).empty()) return say("Your build is still empty.");
  if (!builds.copy) return;
  builds.copy(shareText(d.name, w.shop(), builds.of(d.id)));
  say("Copied. Send it to a friend, who can paste it here."), sound_ = "lock";
}
void ShopPage::pasteBuild(const World& w, const Fighter& f, Builds& builds) {
  const CharacterDef& d = w.def(f.self);
  tab_ = Mine, sound_ = "back";
  if (!editing_ && !builds.of(d.id).empty()) return say("Press Edit first. Pasting takes the place of your build.");
  SharedBuild got = builds.paste ? readShared(builds.paste(), w.shop()) : SharedBuild{};
  if (!got.found) return say("There is no build to paste. Copy the whole line first.");
  const bool others = !got.fighter.empty() && got.fighter != d.name, lost = others && !got.plan.imbues.empty();
  if (others) got.plan.imbues.clear();                     // the abilities of somebody else
  builds.set(d.id, got.plan), sound_ = "lock", focus_ = {}, into_ = 0;
  const size_t n = got.plan.size();
  std::string what = "Pasted " + std::to_string(n) + (n == 1 ? " item." : " items.");
  if (others) what += " It was made for " + got.fighter + (lost ? ", so choose the abilities to imbue yourself." : ".");
  if (got.unknown > 0) what += " " + std::to_string(got.unknown) + (got.unknown == 1 ? " item isn't" : " items aren't") + " in your version.";
  say(what);
}

Plan::Place ShopPage::landing(const Plan& p) const {
  if (!dragging_) return {};
  Plan rest = p;
  rest.remove(held_);
  const Laid l = laid(rest);
  for (size_t c = 0; c < l.parts.size(); ++c) {
    const Laid::Part& part = l.parts[c];
    if (!part.box.grown(kBetween / 2).has(pointer_)) continue;
    const glm::vec2 at = glm::floor((pointer_ - part.first) / l.step);
    return {int(c), std::clamp(std::max(0, int(at.y)) * part.wide + std::clamp(int(at.x), 0, part.wide - 1), 0, int(part.items.size()))};
  }
  return {};
}
Plan ShopPage::arranged(const Plan& p) const {
  Plan b = p;
  b.put(held_, landing(p));
  return b;
}
// The left button is down on an item. If it moves, it takes the item along; otherwise it was a click.
void ShopPage::holds(const InputLayer& in, const Ui& ui, const World& w, const Fighter& f, Builds& builds) {
  if (in.focusLost()) return letGo();
  if (!dragging_ && glm::distance(pointer_, grabbed_) * ui.k > 8 * std::max(1.f, ui.k)) dragging_ = true, sound_ = "lift";
  if (in.buttonDown(GLFW_MOUSE_BUTTON_LEFT)) return;
  const std::string& who = w.def(f.self).id;
  const Plan& before = builds.of(who);
  const int item = held_, from = from_;
  const Plan now = arranged(before);
  const Plan::Place to = landing(before);
  const bool dragged = dragging_, full = to.there() && !before.find(item).there() && before.full();
  letGo();
  const bool added = dragged && now != before && !before.find(item).there();      // `before` changes with the build
  if (full) say("Your build is full, take something out first."), sound_ = "deny";
  else if (dragged) { if (to.there()) into_ = to.category; if (now != before) builds.set(who, now), sound_ = "place"; if (added) ponder(w, f, builds, item); }
  else if (orders_.empty()) pressed(from >= 0 ? kPlanned + from : item, w, f, builds);
}

void ShopPage::drawAdvice(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  const Advice a = adviceFor(builds.advice, w, f);
  const std::string& name = w.def(f.self).name;
  ui.text({kLeft + 4, 222}, "For " + name, {24, kBone, kNarrow, .03f});
  ui.paragraph({kLeft + 4, 249}, 900, a.tip, {16, kDim}, 1.25f);
  const Plan& own = builds.of(w.def(f.self).id);
  if (const bool same = a.plan() == own; same || editing_ || own.empty()) button(ui, useBox(), same ? "This is your build" : "Use as my build", focus_.on == kButton + kUse, !same, focus_.lit);
  for (int r = 0; r < (a.other.empty() ? 3 : 4); ++r) {
    const float y = kAdviceTop + kAdviceRow * float(r);
    ui.rect({{kLeft, y - 7}, {kRight - kLeft, kAdviceRow - 5}}, {.055f, .057f, .068f, r % 2 ? .28f : .50f}, 3);
    ui.text({kLeft + 16, y + 30}, kAdviceRows[r], {22, r < 3 ? kBrass : kDim, kNarrow, .05f});
  }
  for (const Tile& t : adviceTiles(a)) {
    const ItemDef& d = s.items[size_t(t.item)];
    const Deal deal = w.deal(f, t.item);
    const bool bright = deal == Deal::Fine || deal == Deal::Owned;
    drawItem(ui, content, t.item, t.box, bright ? 1.f : .5f, focus_.on == t.item);
    drawMarks(ui, w, f, builds, t.item, t.box, related(s, t.item, looked));
    Letters l{16, bright ? kBone : kDim, kNarrow, 0, 1};
    l.size *= std::min(1.f, (kAdvicePitch - 8) / Ui::width(d.name, l));
    ui.text({t.box.mid().x, t.box.bottom() + 14}, d.name, l);
    Letters small{14, t.note.empty() ? w.price(f, t.item) <= f.gold ? kGlow : kDim : kDim, kNarrow, .01f, 1};
    const std::string below = !t.note.empty() ? t.note : w.market() == Market::Open || deal == Deal::Owned ? "" : goldText(w.price(f, t.item));
    if (below.empty()) continue;
    small.size *= std::min(1.f, (kAdvicePitch - 8) / Ui::width(below, small));
    ui.text({t.box.mid().x, t.box.bottom() + 30}, below, small);
  }
}

void ShopPage::drawMine(Ui& ui, const Content& content, const Roster& roster, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  const std::string& who = w.def(f.self).id;
  const Plan p = arranged(builds.of(who));
  const std::vector<Command> buttons = commands(builds, who);
  const bool blank = p.empty() && !editing_;
  // Above it: whose it is, or what just happened to it
  if (saidFor_ < 6) {
    const Letters l{17, kGlow, kNarrow, .02f};
    const std::vector<std::string> lines = Ui::wrap(said_, (blank ? kRight : buttons.back().box.pos.x) - kLeft - 24, l);
    for (size_t i = 0; i < lines.size(); ++i) ui.text({kLeft + 4, 218 + 20 * (float(i) - float(lines.size() - 1) / 2)}, lines[i], l);
  } else {
    const float wide = ui.text({kLeft + 4, 218}, (editing_ ? "Changing your build for " : "Your build for ") + w.def(f.self).name, {22, kBone, kNarrow, .03f});
    if (const int cost = costOf(s, p.needed()); cost > 0 && !editing_) ui.text({kLeft + wide + 26, 218}, goldText(cost) + " gold in all", {17, kDim, kNarrow, .03f});
  }
  if (blank) {
    ui.text({(kLeft + kRight) / 2, 330}, "You have no build for " + w.def(f.self).name + " yet", {30, kBone, kTitle, .02f, 1});
    ui.text({(kLeft + kRight) / 2, 366}, "A build is a list of items to buy, in your order, with your own categories and notes.", {17, kDim, kNarrow, .02f, 1});
  }
  for (const Command& c : buttons) button(ui, c.box, c.what, focus_.on == c.id, c.enabled, focus_.lit);
  const Laid l = laid(p);
  const Next next = nextOf(w, f, p);
  const glm::vec4 ember(rarityColor(kFused), 1);
  int n = 0;
  for (size_t c = 0; c < l.parts.size(); ++c) {
    const Laid::Part& part = l.parts[c];
    const Plan::Category& category = p.categories[c];
    if (part.box.size.x <= 0) continue;
    const bool into = editing_ && into_ == int(c), over = focus_.on == kName + int(c) && editing_ && !dragging_;
    ui.rect(part.box, {.055f, .057f, .068f, .62f}, 4);
    ui.frame(part.box, into ? with(kBrass, .65f) : with(kBone, .12f), 1, 4);
    if (over) ui.rect(part.name, with(kBone, .10f), 3);
    Letters small{13, kDim, kNarrow, .05f, 2};
    const float y = part.name.mid().y + 1;
    const float right = category.optional ? ui.text({part.name.right() - 6, y}, "OPTIONAL", small) + 10 : 0;
    const Letters title{18, over ? kGlow : category.optional ? kDim : kBrass, kNarrow, .04f};
    ui.text({part.name.pos.x + 7, y}, Ui::fit(nameOf(category), part.name.size.x - 14 - right, title), title);
    for (size_t i = 0; i < category.items.size(); ++i, ++n) {
      const int item = category.items[i];
      const Box box = part.items[i];
      const bool done = had(w, f, item), moved = dragging_ && item == held_, fits = w.suits(f, item);
      if (item == next.whole) ui.soft(box, with(kGlow, .30f + .12f * std::sin(time_ * 3)), 14, 4);
      drawItem(ui, content, item, box, moved ? .3f : done || !fits ? .42f : 1.f, focus_.on == kPlanned + n && !dragging_);
      if (related(s, item, looked)) ui.frame(box.grown(4), with(kGlow, .55f + .25f * std::sin(time_ * 6)), 2, 6);
      const glm::vec2 corner(box.right() - 5, box.pos.y + 5);
      if (done || !category.optional) {
        ui.rect({corner - 12.5f, glm::vec2(25)}, kInk, 12.5f);
        ui.rect({corner - 10.5f, glm::vec2(21)}, done ? kGood : item == next.whole ? kGlow : kSlate, 10.5f);
        if (done) ui.sign(Sign::Check, corner, 8, kInk);
        else ui.text(corner, std::to_string(n + 1), {14, item == next.whole ? kInk : kBone, kNarrow, 0, 1, 0});
      }
      if (item == next.whole) ui.rect({{box.pos.x + 3, box.bottom() - 17}, {34, 14}}, kGlow, 2), ui.text({box.pos.x + 20, box.bottom() - 10}, item == next.item && w.fuses(item) ? "FUSE" : "NEXT", {11, kInk, kNarrow, .06f, 1, 0});
      if (!p.note(item).empty()) noteMark(ui, box);
      if (s.items[size_t(item)].imbue && fits && l.icon >= 34) {      // which ability it is for; while the build is changed also that nobody has said so yet
        const float size = l.icon * .36f;
        const Box small{box.pos - 5.f, glm::vec2(size)};
        if (const int slot = suggested(w, f, p, item); slot > 0) {
          if (const RosterMove* move = moveOf(roster.of(f.self), slot)) ui.rect(small.grown(2), kInk, 4), ui.picture(move->icon, small, move->icon >= 64 ? glm::vec4(1) : glm::vec4(move->color, 1), 3), ui.frame(small, kGlow, 1.2f, 3);
        } else if (editing_) ui.rect(small.grown(2), kInk, 4), ui.frame(small, with(kGlow, .7f), 1, 3), ui.text(small.mid(), "?", {size * .7f, kGlow, kNarrow, 0, 1, 0});
      }
      if (editing_) continue;
      const bool pending = waits(w, f, item) && fits;
      nameBelow(ui, box, s.items[size_t(item)].name, l.step.x - 6, done ? kDim : fits ? kBone : kBad, pending || shows(w, f, item));
      if (pending) {                                         // it has its parts, and the quest is all that is missing
        bar(ui, {{box.mid().x - 36, box.bottom() + 28}, {72, 4}}, w.quest(f, item) / s.items[size_t(item)].fuse.amount, false);
        ui.text({box.mid().x, box.bottom() + 41}, progress(w, f, item), {14, kGlow, kNarrow, .02f, 1});
      }
    }
    if (!editing_ || (dragging_ && p.find(held_).category == int(c))) continue;
    // The free place
    const bool on = focus_.on == kInto + int(c) && !dragging_;
    ui.rect(part.plus, {.05f, .052f, .062f, .7f}, 4), ui.frame(part.plus, into ? with(kGlow, .75f) : with(kBone, on ? .45f : .14f), 1, 4);
    const glm::vec2 mid = part.plus.mid();
    const float arm = l.icon * .17f;
    const glm::vec4 color = into ? kGlow : with(kBone, on ? .7f : .3f);
    ui.rect({mid - glm::vec2(arm, 1.5f), {2 * arm, 3}}, color), ui.rect({mid - glm::vec2(1.5f, arm), {3, 2 * arm}}, color);
  }
  if (!editing_) {                                          // what the fused ones are made from
    for (const Tile& t : lackTiles(w, f, p, l)) {
      const bool has = w.placeOf(f, t.item) >= 0, on = focus_.on == t.id;
      if (t.item == next.item) ui.soft(t.box, with(kGlow, .30f + .12f * std::sin(time_ * 3)), 9, 3);
      drawItem(ui, content, t.item, t.box, has ? 1.f : on || t.item == next.item ? .85f : .5f, on || t.item == next.item);
      if (has) ui.rect({{t.box.right() - 8, t.box.pos.y - 4}, {12, 12}}, kInk, 6), ui.rect({{t.box.right() - 6.5f, t.box.pos.y - 2.5f}, {9, 9}}, kGood, 4.5f);
    }
  }
  if (editing_) drawShelf(ui, content, w, f, builds, looked);
  if (dragging_) ui.layer(), drawItem(ui, content, held_, {pointer_ - 30.f, glm::vec2(60)}, 1, true);
}

void ShopPage::drawShelf(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  ui.rule({(kLeft + kRight) / 2, (kPlanFootEditing + kShelfTop) / 2 - 1}, kRight - kLeft, with(kBrass, .5f));
  ui.text({kLeft + 4, kShelfTop + 12}, "ADD ITEMS", {15, kDim, kNarrow, .14f});
  const bool fused = shelf_ == kItemGroups;
  const glm::vec4 ember(rarityColor(kFused), 1);
  for (int g = 0; g <= kItemGroups; ++g) {
    const Box box = groupBox(g);
    const bool open = shelf_ == g, on = focus_.on == kShelf + g;
    const glm::vec4 color = g < kItemGroups ? kGroupColors[g] : ember;
    ui.rect(box, open ? with(color, .26f) : glm::vec4(.055f, .057f, .068f, .8f), 3);
    ui.frame(box, open ? with(color, .9f) : with(kBone, on ? .45f : .14f), 1, 3);
    ui.text(box.mid(), g < kItemGroups ? kGroupNames[g] : "Fusions", {19, open || on ? kBone : kDim, kNarrow, .04f, 1, 0});
  }
  if (fused) for (int g = 0; g < kItemGroups; ++g) ui.text({kShelfLeft - 37, kShelfTop + kShelfRow * float(g) + kShelfIcon / 2}, kGroupNames[g], {15, kGroupColors[g], kNarrow, .03f, 1});
  else for (int t = 0; t < kTiers; ++t) ui.text({kShelfLeft - 34, kShelfTop + kShelfRow * float(t) + kShelfIcon / 2}, tierName(t + 1), {22, glm::vec4(rarityColor(t + 1), 1), kTitle, .04f, 1});
  const Plan& p = builds.of(w.def(f.self).id);
  const float room = fused ? fusedPitch(s) - kShelfIcon - 18 : std::min(64.f, shelfPitch(widest(s, shelf_)) - kShelfIcon - 12);
  for (const Tile& t : shelfTiles(s, shelf_)) {
    const bool in = p.find(t.item).there(), fits = w.suits(f, t.item);
    drawItem(ui, content, t.item, t.box, !fits ? .30f : in ? .5f : .95f, focus_.on == t.item);
    drawMarks(ui, w, f, builds, t.item, t.box, related(s, t.item, looked));
    Letters l{15, !fits ? kFaint : in ? kDim : kBone, kNarrow, 0};
    if (fused) {                                            // its name, and below that what it is made from
      const ItemDef& d = s.items[size_t(t.item)];
      l.size = 17 * std::min(1.f, room / Ui::width(d.name, {17, kBone, kNarrow, 0}));
      ui.text({t.box.right() + 10, t.box.pos.y + 11}, d.name, l);
      for (size_t i = 0; i < d.fuse.parts.size(); ++i) drawItem(ui, content, d.fuse.parts[i], {{t.box.right() + 11 + 28 * float(i), t.box.pos.y + 25}, glm::vec2(21)}, !fits ? .3f : .8f);
      continue;
    }
    const std::vector<std::string> lines = Ui::wrap(s.items[size_t(t.item)].name, room, l);
    float most = room;
    for (const std::string& line : lines) most = std::max(most, Ui::width(line, l));
    l.size *= room / most;
    for (size_t i = 0; i < lines.size(); ++i) ui.text({t.box.right() + 8, t.box.mid().y + 17 * (float(i) - float(lines.size() - 1) / 2)}, lines[i], l);
  }
}
}
