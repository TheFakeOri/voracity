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
enum { kUse = 0, kCopy = 0, kPaste, kClear, kUndo, kButtons };          // the buttons of the one page, and of the other
// Recommended
constexpr float kAdviceTop = 274, kAdviceRow = 108, kAdviceLeft = 190, kAdvicePitch = 126, kAdviceIcon = 62;
constexpr const char* kRows[] = {"First", "Then", "At the end", "Sometimes"};
Box useBox() { return {{980, 210}, {220, 46}}; }
// My build
constexpr float kPlanTop = 238, kPlanIcon = 72, kPlanPitch = (kRight - kLeft) / float(kMostPlanned), kShelfTop = 424, kShelfRow = 70, kShelfLeft = 252, kShelfIcon = 48;
Box buttonBox(int i) { return {{kLeft + float(i) * 158, 356}, {150, 40}}; }
float shelfPitch(int most) { return std::min(150.f, (kRight - kShelfLeft) / float(most)); }
Box groupBox(int g) { return {{kLeft, kShelfTop + 28 + float(g) * 50}, {138, 44}}; }
void nameBelow(Ui& ui, Box b, const std::string& name, float room, glm::vec4 color, float size = 15) {
  Letters l{size, color, kNarrow, 0, 1};
  const size_t gap = Ui::width(name, l) > room ? name.find(' ') : std::string::npos;
  const std::string first = name.substr(0, gap), second = gap == std::string::npos ? "" : name.substr(gap + 1);
  l.size *= std::min(1.f, room / std::max(Ui::width(first, l), Ui::width(second, l)));
  ui.text({b.mid().x, b.bottom() + 15}, first, l);
  if (!second.empty()) ui.text({b.mid().x, b.bottom() + 32}, second, l);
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
  const float pitch = shelfPitch(widest(s, group));
  std::vector<Tile> all;
  int at[kTiers]{};
  for (size_t i = 0; i < s.items.size(); ++i)
    if (const ItemDef& d = s.items[i]; d.group == group) all.push_back({int(i), {{kShelfLeft + pitch * float(at[d.tier - 1]++), kShelfTop + kShelfRow * float(d.tier - 1)}, glm::vec2(kShelfIcon)}, {}});
  return all;
}
Box ShopPage::planned(size_t place) { return {{kLeft + (kPlanPitch - kPlanIcon) / 2 + kPlanPitch * float(place), kPlanTop}, glm::vec2(kPlanIcon)}; }

void ShopPage::listChoices(std::vector<Choice>& list, const Ui& ui, const World& w, const Fighter& f, const Builds& builds) const {
  const std::string& who = w.def(f.self).id;
  const auto add = [&](int id, Box b, bool enabled) { list.push_back({id, pixels(ui, b), enabled}); };
  if (tab_ >= Groups) for (const Tile& t : groupTiles(w.shop(), tab_ - Groups)) add(t.item, t.box.grown(4), true);
  else if (tab_ == Recommended) {
    const Advice a = adviceFor(builds.advice, w, f);
    for (const Tile& t : adviceTiles(a)) add(t.item, t.box.grown(4), true);
    add(kButton + kUse, useBox(), a.all() != builds.of(who));
  } else {
    const size_t n = builds.of(who).size();
    for (size_t i = 0; i < n; ++i) add(kPlanned + int(i), planned(i).grown(4), true);
    for (const Tile& t : shelfTiles(w.shop(), shelf_)) add(t.item, t.box.grown(4), true);
    for (int i = 0; i < kButtons; ++i) add(kButton + i, buttonBox(i), i == kPaste ? true : i == kUndo ? builds.undoable(who) : n > 0);
    for (int g = 0; g < kItemGroups; ++g) add(kShelf + g, groupBox(g), true);
  }
}
int ShopPage::itemAt(int id, const World& w, const Fighter& f, const Builds& builds) const {
  if (id < 0) return -1;
  if (id < kPlaces) return size_t(id) < w.shop().items.size() ? id : -1;
  if (id < kPlaces + kItems) return f.items[id - kPlaces] - 1;
  const Build& b = builds.of(w.def(f.self).id);
  return id >= kPlanned && size_t(id - kPlanned) < b.size() ? b[size_t(id - kPlanned)] : -1;
}
// A choice of the open page.
void ShopPage::pressed(int id, const World& w, const Fighter& f, Builds& builds) {
  const std::string& who = w.def(f.self).id;
  if (id >= kShelf && id < kShelf + kItemGroups) shelf_ = id - kShelf, sound_ = "press";
  else if (id >= kButton && id < kButton + kButtons) {
    if (tab_ == Recommended) builds.set(who, adviceFor(builds.advice, w, f).all()), tab_ = Mine, focus_ = {}, say("This is your build now. Change it as you like."), sound_ = "press";
    else if (id == kButton + kCopy) copyBuild(w, f, builds);
    else if (id == kButton + kPaste) pasteBuild(w, f, builds);
    else if (id == kButton + kClear) builds.set(who, {}), say("Your build is empty. Undo brings it back."), sound_ = "back";
    else builds.undo(who), sound_ = "press";
  } else if (const int item = itemAt(id, w, f, builds); item >= 0) {
    if (tab_ != Mine || id >= kPlanned) return buy(w, f, item);
    const bool out = builds.placeIn(who, item) >= 0;
    if (!out && builds.full(who)) say("Your build is full, take something out first."), sound_ = "back";
    else builds.toggle(who, item), sound_ = out ? "back" : "press";
  }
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
  const SharedBuild got = builds.paste ? readShared(builds.paste(), w.shop()) : SharedBuild{};
  tab_ = Mine, sound_ = "back";
  if (!got.found) return say("There is no build to paste. Copy the whole line first.");
  builds.set(d.id, got.items), sound_ = "lock";
  std::string what = "Pasted " + std::to_string(got.items.size()) + (got.items.size() == 1 ? " item." : " items.");
  if (!got.fighter.empty() && got.fighter != d.name) what += " It was made for " + got.fighter + ".";
  if (got.unknown > 0) what += " " + std::to_string(got.unknown) + (got.unknown == 1 ? " item isn't" : " items aren't") + " in your version.";
  say(what);
}

int ShopPage::landing(size_t length) const {
  if (!dragging_ || pointer_.y < kPlanTop - 40 || pointer_.y > kPlanTop + 116 || pointer_.x < kLeft - 20 || pointer_.x > kRight + 20) return -1;
  return std::clamp(int((pointer_.x - kLeft) / kPlanPitch), 0, int(length));
}
Build ShopPage::arranged(const Build& build) const {
  Build b = build;
  const auto at = std::find(b.begin(), b.end(), held_);
  if (!dragging_ || (at == b.end() && b.size() >= kMostPlanned)) return b;
  if (at != b.end()) b.erase(at);
  const int to = landing(b.size());
  if (to < 0) return build;
  b.insert(b.begin() + to, held_);
  return b;
}
// The left button is down on an item. If it moves, it takes the item along; otherwise it was a click.
void ShopPage::holds(const InputLayer& in, const Ui& ui, const World& w, const Fighter& f, Builds& builds) {
  if (in.focusLost()) return letGo();
  dragging_ |= glm::distance(pointer_, grabbed_) * ui.k > 8 * std::max(1.f, ui.k);
  if (in.buttonDown(GLFW_MOUSE_BUTTON_LEFT)) return;
  const std::string& who = w.def(f.self).id;
  const int item = held_, from = from_;
  const Build now = arranged(builds.of(who));
  const bool dragged = dragging_, full = dragged && from < 0 && builds.full(who) && builds.placeIn(who, item) < 0 && landing(kMostPlanned) >= 0;
  letGo();
  if (full) say("Your build is full, take something out first."), sound_ = "back";
  else if (dragged) { if (now != builds.of(who)) builds.set(who, now), sound_ = "press"; }
  else if (orders_.empty()) pressed(from >= 0 ? kPlanned + from : item, w, f, builds);
}

void ShopPage::drawAdvice(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  const Advice a = adviceFor(builds.advice, w, f);
  const std::string& name = w.def(f.self).name;
  ui.text({kLeft + 4, 222}, "For " + name, {24, kBone, kNarrow, .03f});
  ui.paragraph({kLeft + 4, 249}, 900, a.tip, {16, kDim}, 1.25f);
  const bool same = a.all() == builds.of(w.def(f.self).id);
  button(ui, useBox(), same ? "This is your build" : "Use as my build", focus_.on == kButton + kUse, !same, focus_.lit);
  for (int r = 0; r < (a.other.empty() ? 3 : 4); ++r) {
    const float y = kAdviceTop + kAdviceRow * float(r);
    ui.rect({{kLeft, y - 7}, {kRight - kLeft, kAdviceRow - 5}}, {.055f, .057f, .068f, r % 2 ? .28f : .50f}, 3);
    ui.text({kLeft + 16, y + 30}, kRows[r], {22, r < 3 ? kBrass : kDim, kNarrow, .05f});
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

void ShopPage::drawMine(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  const std::string& who = w.def(f.self).id;
  const Build b = arranged(builds.of(who));
  const int next = nextOf(w, f, b);
  ui.text({kLeft + 4, 216}, "Your build for " + w.def(f.self).name, {21, kBone, kNarrow, .03f});
  if (!b.empty()) ui.text({kRight - 4, 216}, goldText(costOf(s, b)) + " gold in all", {17, kDim, kNarrow, .03f, 2});
  for (size_t i = 0; i < kMostPlanned; ++i) {
    const Box box = planned(i);
    if (i >= b.size()) {
      ui.rect(box, {.05f, .052f, .062f, .7f}, 4), ui.frame(box, with(kBone, .12f), 1, 4);
      ui.text(box.mid(), std::to_string(i + 1), {22, with(kBone, .22f), kNarrow, 0, 1, 0});
      continue;
    }
    const int item = b[i];
    const bool done = had(w, f, item), moved = dragging_ && item == held_, fits = w.suits(f, item);
    if (int(i) == next) ui.soft(box, with(kGlow, .30f + .12f * std::sin(time_ * 3)), 14, 4);
    drawItem(ui, content, item, box, moved ? .3f : done || !fits ? .42f : 1.f, focus_.on == kPlanned + int(i) && !dragging_);
    if (related(s, item, looked)) ui.frame(box.grown(4), with(kGlow, .55f + .25f * std::sin(time_ * 6)), 2, 6);
    const glm::vec2 corner(box.right() - 6, box.pos.y + 6);
    ui.rect({corner - 12.5f, glm::vec2(25)}, kInk, 12.5f);
    ui.rect({corner - 10.5f, glm::vec2(21)}, done ? kGood : int(i) == next ? kGlow : kSlate, 10.5f);
    if (done) ui.sign(Sign::Check, corner, 8, kInk);
    else ui.text(corner, std::to_string(i + 1), {14, int(i) == next ? kInk : kBone, kNarrow, 0, 1, 0});
    if (int(i) == next) ui.rect({{box.pos.x + 3, box.bottom() - 17}, {34, 14}}, kGlow, 2), ui.text({box.pos.x + 20, box.bottom() - 10}, "NEXT", {11, kInk, kNarrow, .06f, 1, 0});
    if (i > 0) ui.sign(Sign::Right, {box.pos.x - (kPlanPitch - kPlanIcon) / 2, box.mid().y}, 6, with(kBone, .35f));
    nameBelow(ui, box, s.items[size_t(item)].name, kPlanPitch - 6, done ? kDim : fits ? kBone : kBad);
  }
  // What to do with it
  constexpr const char* kWords[] = {"Copy to share", "Paste a build", "Clear", "Undo"};
  for (int i = 0; i < kButtons; ++i) button(ui, buttonBox(i), kWords[i], focus_.on == kButton + i, i == kPaste ? true : i == kUndo ? builds.undoable(who) : !builds.of(who).empty(), focus_.lit);
  const float x = buttonBox(kButtons).pos.x + 6, y = buttonBox(0).mid().y;
  const bool said = saidFor_ < 6;
  const std::string words = said ? said_ : b.empty() ? "Choose items below, in the order you want to buy them." : controllerPrompts() ? "" : "Drag to change the order. A click up there buys.";
  if (!words.empty()) {
    const Letters l{16, said ? kGlow : kDim, kNarrow, .02f};
    const std::vector<std::string> lines = Ui::wrap(words, kRight - x, l);
    for (size_t i = 0; i < lines.size(); ++i) ui.text({x, y + 20 * (float(i) - float(lines.size() - 1) / 2)}, lines[i], l);
  } else {
    float at = x;
    at += ui.knob({at, y}, Knob::LT, 24) + 5, at += ui.knob({at, y}, Knob::RT, 24) + 10;
    ui.text({at, y}, "Change the order", {16, kDim, kNarrow, .02f});
  }
  // What there is to choose from
  ui.rule({(kLeft + kRight) / 2, 408}, kRight - kLeft, with(kBrass, .5f));
  ui.text({kLeft + 4, kShelfTop + 8}, "ADD ITEMS", {15, kDim, kNarrow, .14f});
  for (int g = 0; g < kItemGroups; ++g) {
    const Box box = groupBox(g);
    const bool open = shelf_ == g, on = focus_.on == kShelf + g;
    ui.rect(box, open ? with(kGroupColors[g], .26f) : glm::vec4(.055f, .057f, .068f, .8f), 3);
    ui.frame(box, open ? with(kGroupColors[g], .9f) : with(kBone, on ? .45f : .14f), 1, 3);
    ui.text(box.mid(), kGroupNames[g], {19, open || on ? kBone : kDim, kNarrow, .04f, 1, 0});
  }
  for (int t = 0; t < kTiers; ++t) ui.text({kShelfLeft - 34, kShelfTop + kShelfRow * float(t) + kShelfIcon / 2}, tierName(t + 1), {22, glm::vec4(rarityColor(t + 1), 1), kTitle, .04f, 1});
  const std::vector<Tile> shelf = shelfTiles(s, shelf_);
  const float room = std::min(64.f, shelfPitch(widest(s, shelf_)) - kShelfIcon - 12);
  for (const Tile& t : shelf) {
    const bool in = builds.placeIn(who, t.item) >= 0, fits = w.suits(f, t.item);
    drawItem(ui, content, t.item, t.box, !fits ? .30f : in ? .5f : .95f, focus_.on == t.item);
    drawMarks(ui, w, f, builds, t.item, t.box, related(s, t.item, looked));
    Letters l{15, !fits ? kFaint : in ? kDim : kBone, kNarrow, 0};
    const std::vector<std::string> lines = Ui::wrap(s.items[size_t(t.item)].name, room, l);
    float most = room;
    for (const std::string& line : lines) most = std::max(most, Ui::width(line, l));
    l.size *= room / most;
    for (size_t i = 0; i < lines.size(); ++i) ui.text({t.box.right() + 8, t.box.mid().y + 17 * (float(i) - float(lines.size() - 1) / 2)}, lines[i], l);
  }
  if (dragging_) ui.layer(), drawItem(ui, content, held_, {pointer_ - 30.f, glm::vec2(60)}, 1, true);
}
}
