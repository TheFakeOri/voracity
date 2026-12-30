#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include "content.h"
#include "input.h"
#include "mathx.h"
#include "pages.h"
#include "shop.h"
// The sheet to write on, over the page of the player's build: a note on an item and, if it is an imbue item, the ability it is for, or what a category is called. Nothing counts until it is done.
namespace vor {
using namespace tone;
namespace {
constexpr float kX = 460, kWide = 680, kY = 236, kIn = 32;
constexpr const char* kNames[] = {"Early", "Core", "Late", "Against guns", "Against magic", "Situational"};      // for whoever has no keyboard at hand
enum { kEnd, kRemove, kTakeOut, kOptional, kEarlier, kLater, kDelete, kReadyNames, kAbility = 20 };      // kAbility: and the slot
constexpr float kChoose = 164;                                         // how much higher it is with a row of abilities to choose from
struct Shape { bool note = false, imbue = false; };                    // of the sheet
float high(Shape s) { return s.note ? 330.f + (s.imbue ? kChoose : 0.f) : 420.f; }
Box field(Shape s) { return {{kX + kIn, kY + (s.note ? 104.f + (s.imbue ? kChoose : 0.f) : 88.f)}, {kWide - 2 * kIn, s.note ? 118.f : 50.f}}; }
Box foot(Shape s, int i) { return {{kX + kWide - kIn - 190.f * float(i + 1) - 10.f * float(i), kY + high(s) - 28 - 46}, {190, 46}}; }
Box ability(int i) { constexpr float wide = (kWide - 2 * kIn - 4 * 9) / 5; return {{kX + kIn + (wide + 9) * float(i), kY + 128}, {wide, 104}}; }
Box ready(int i) { constexpr float wide = (kWide - 2 * kIn - 5 * 8) / 6; return {{kX + kIn + (wide + 8) * float(i), kY + 152}, {wide, 36}}; }
Box half(int i, float y) { constexpr float wide = (kWide - 2 * kIn - 10) / 2; return {{kX + kIn + (wide + 10) * float(i), kY + y}, {wide, 44}}; }
constexpr Letters kWritten{20, kBone, kNarrow, .02f};
// Every letter stays, unlike with Ui::wrap, so that the cursor can stand anywhere.
std::vector<std::string> broken(const std::string& text, float most) {
  std::vector<std::string> lines{""};
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(' ', at), text.size() - 1) + 1;
    const std::string word = text.substr(at, end - at);
    if (!lines.back().empty() && Ui::width(lines.back() + word, kWritten) > most) lines.push_back("");
    for (const char c : word) { if (Ui::width(lines.back() + c, kWritten) > most) lines.push_back(""); lines.back() += c; }
    at = end;
  }
  return lines;
}
}

void ShopPage::open(Sheet sheet, const Builds& builds, const std::string& who, int about) {
  sheet_ = sheet, whose_ = who, about_ = about, draft_ = builds.of(who);
  sheetFor_ = 0, strange_ = 100, sheetFocus_ = {}, sheetFocus_.on = kEnd, byKeys_ = false;
  if (sheet == Sheet::Category && size_t(about) >= draft_.categories.size()) draft_.categories.emplace_back(), about_ = int(draft_.categories.size()) - 1;
  if (sheet == Sheet::Note) field_.start(draft_.note(about), kLongestNote);
  else field_.start(draft_.categories[size_t(about_)].name, kLongestName);
}
void ShopPage::finish(Builds& builds) {
  if (sheet_ == Sheet::None) return;
  if (sheet_ == Sheet::Note) draft_.notes[about_] = field_.text();
  else draft_.categories[size_t(about_)].name = field_.text(), into_ = about_;
  builds.set(whose_, draft_);
  sheet_ = Sheet::None;
}
void ShopPage::updateSheet(const InputLayer& in, glm::vec2 pointer, const Ui& ui, const World& w, const Fighter& f, Builds& builds, float dt) {
  const bool note = sheet_ == Sheet::Note;
  const Shape shape{note, note && w.shop().items[size_t(about_)].imbue && w.suits(f, about_)};
  sheetFor_ += dt, strange_ += dt;
  const TextField::Did wrote = field_.update(in, builds.paste);
  if (wrote == TextField::Did::Refused) strange_ = 0, sound_ = "deny";
  else if (wrote == TextField::Did::Changed) sound_ = "type";
  // Enter ends it, wherever the pointer rests. Only somebody who goes from button to button with the keys presses those with it.
  if (in.way() != glm::ivec2(0)) byKeys_ = true;
  else if (in.mouseMoved() || wrote != TextField::Did::Nothing) byKeys_ = false;
  if (!byKeys_ && in.confirmed()) { finish(builds), sound_ = "lock"; return; }
  std::vector<Choice> list;
  const auto add = [&](int id, Box b, bool enabled = true) { list.push_back({id, pixels(ui, b), enabled}); };
  const int last = int(draft_.categories.size()) - 1;
  if (shape.imbue) {
    const std::vector<int> slots = bindable(w.def(f.self));
    for (size_t i = 0; i < slots.size(); ++i) add(kAbility + slots[i], ability(int(i)), w.imbues(f, about_, slots[i]));
  }
  if (note) add(kRemove, foot(shape, 1), !draft_.note(about_).empty() || !field_.text().empty()), add(kTakeOut, foot(shape, 2));
  else {
    for (int i = 0; i < 6; ++i) add(kReadyNames + i, ready(i));
    add(kOptional, {half(0, 210).pos, {kWide - 2 * kIn, 44}});
    add(kEarlier, half(0, 264), about_ > 0), add(kLater, half(1, 264), about_ < last), add(kDelete, foot(shape, 1), last > 0);
  }
  add(kEnd, foot(shape, 0));
  const Focus::Did did = sheetFocus_.update(in, pointer, list);
  sheetFocus_.tick(dt);
  if (did.moved) sound_ = "move";
  const bool beside = in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT) && !Box(pixels(ui, {{kX, kY}, {kWide, high(shape)}})).has(pointer);
  if (did.pressed == kEnd || beside) { finish(builds), sound_ = "lock"; return; }
  if (did.pressed < 0) return;
  sound_ = "press";
  auto& all = draft_.categories;
  if (did.pressed >= kAbility) {
    const int slot = did.pressed - kAbility;
    if (draft_.imbue(about_) == slot) draft_.imbues.erase(about_);      // once more takes it back
    else draft_.imbues[about_] = slot;
  } else if (did.pressed == kRemove) field_.set(""), finish(builds);
  else if (did.pressed == kTakeOut) draft_.remove(about_), builds.set(whose_, draft_), sheet_ = Sheet::None, focus_ = {}, sound_ = "back";
  else if (did.pressed == kOptional) all[size_t(about_)].optional = !all[size_t(about_)].optional;
  else if (did.pressed == kEarlier) std::swap(all[size_t(about_)], all[size_t(about_ - 1)]), --about_;
  else if (did.pressed == kLater) std::swap(all[size_t(about_)], all[size_t(about_ + 1)]), ++about_;
  else if (did.pressed == kDelete) {
    const size_t lost = all[size_t(about_)].items.size();
    all.erase(all.begin() + about_), builds.set(whose_, draft_), sheet_ = Sheet::None, into_ = std::max(0, about_ - 1), focus_ = {}, sound_ = "back";
    say(lost == 0 ? "The category is gone. Undo brings it back." : "The category is gone, with " + std::to_string(lost) + (lost == 1 ? " item." : " items.") + " Undo brings it back.");
  } else field_.set(kNames[did.pressed - kReadyNames]);
}

void ShopPage::drawSheet(Ui& ui, const Content& content, const Roster& roster, const World& w, const Fighter& f) const {
  if (sheet_ == Sheet::None) return;
  const bool note = sheet_ == Sheet::Note;
  const Shape shape{note, note && w.shop().items[size_t(about_)].imbue && w.suits(f, about_)};
  const glm::vec2 origin = ui.origin;
  ui.layer();
  ui.alpha = ease(sheetFor_ / .16f);
  ui.origin = {0, 0};
  ui.rect({{0, 0}, ui.room}, {.010f, .011f, .014f, .90f});
  ui.origin = origin;
  panel(ui, {{kX, kY}, {kWide, high(shape)}});
  const float x = kX + kIn, right = kX + kWide - kIn;
  if (note) {
    const ItemDef& d = w.shop().items[size_t(about_)];
    drawItem(ui, content, about_, {{x, kY + 26}, {56, 56}}, 1);
    ui.text({x + 74, kY + 40}, shape.imbue ? "In your build" : "Your note on", {16, kDim, kNarrow, .05f});
    ui.text({x + 74, kY + 66}, d.name, {27, kBone, kTitle, .01f});
    if (shape.imbue) {
      ui.text({x, kY + 110}, "Which ability is it for? The shop will suggest it when you buy this.", {17, kGlow, kNarrow, .02f});
      const std::vector<int> slots = bindable(w.def(f.self));
      for (size_t i = 0; i < slots.size(); ++i) {
        const RosterMove* move = moveOf(roster.of(f.self), slots[i]);
        if (!move) continue;
        const bool fits = w.imbues(f, about_, slots[i]), chosen = fits && draft_.imbue(about_) == slots[i], on = sheetFocus_.on == kAbility + slots[i];
        const float tone = fits ? 1.f : .3f;
        const Box b = ability(int(i)), icon{{b.mid().x - 26, b.pos.y + 12}, {52, 52}};
        if (chosen) ui.soft(b, with(kGlow, .30f), 14, 4);
        ui.rect(b, chosen ? glm::vec4(.17f, .135f, .07f, 1) : glm::vec4(.055f, .057f, .068f, on ? 1.f : .8f), 4);
        ui.frame(b, chosen ? kGlow : with(kBone, on && fits ? .55f : .14f), chosen ? 2.f : 1.f, 4);
        ui.rect(icon.grown(2), with(kInk, .92f), 4);
        ui.picture(move->icon, icon, move->icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(move->color * tone, 1), 3);
        ui.key({b.pos.x + 7, b.pos.y + 18}, move->key, 19, fits ? 1.f : .5f);
        if (chosen) ui.sign(Sign::Check, {b.right() - 15, b.pos.y + 16}, 7, kGood);
        Letters l{16, chosen ? kGlow : fits ? kBone : kFaint, kNarrow, .01f, 1};
        l.size *= std::min(1.f, (b.size.x - 12) / Ui::width(move->name, l));
        ui.text({b.mid().x, b.bottom() - 19}, move->name, l);
      }
      ui.text({x, kY + 251}, "Your note", {15, kDim, kNarrow, .05f});
    }
  } else {
    ui.text({x, kY + 46}, "Category", {30, kBone, kTitle, .01f});
    ui.text({right, kY + 48}, "Number " + std::to_string(about_ + 1) + " of " + std::to_string(draft_.categories.size()), {17, kDim, kNarrow, .04f, 2});
  }
  // What is written
  const Box box = field(shape);
  ui.rect(box, {.020f, .021f, .027f, 1}, 3), ui.frame(box, with(kBrass, .75f), 1.5f, 3);
  const std::vector<std::string> lines = note ? broken(field_.text(), box.size.x - 32) : std::vector<std::string>{field_.text()};
  const float top = note ? box.pos.y + 24 : box.mid().y, x0 = box.pos.x + 16;
  if (field_.text().empty()) ui.text({x0 + 5, top}, note ? "When to buy it, or how to use it" : "Name it, for example Early or Against guns", {19, kFaint, kNarrow, .02f});
  size_t before = 0;
  for (size_t i = 0; i < lines.size(); ++i) {
    const float y = top + 26 * float(i);
    ui.text({x0, y}, lines[i], kWritten);
    const bool here = field_.cursor() >= before && (field_.cursor() < before + lines[i].size() || i + 1 == lines.size());
    if (here && std::fmod(sheetFor_, 1.f) < .6f) ui.rect({{x0 + Ui::width(lines[i].substr(0, field_.cursor() - before), kWritten), y - 12}, {2, 23}}, kGlow);
    before += lines[i].size();
  }
  const auto pressable = [&](int id, Box b, const std::string& what, bool enabled = true) { button(ui, b, what, sheetFocus_.on == id, enabled, sheetFocus_.lit); };
  const int last = int(draft_.categories.size()) - 1;
  if (note) {
    const float y = box.bottom() + 16;
    ui.text({right, y}, std::to_string(field_.text().size()) + " of " + std::to_string(field_.most()), {15, field_.text().size() >= field_.most() ? kGlow : kDim, kNarrow, .03f, 2});
    if (strange_ < 4) ui.text({x, y}, "The game only has English letters, numbers and signs.", {15, kBad, kNarrow, .03f});
    else if (controllerPrompts()) ui.text({x, y}, "Writing needs a keyboard.", {15, kDim, kNarrow, .03f});
    pressable(kRemove, foot(shape, 1), "Remove the note", !draft_.note(about_).empty() || !field_.text().empty()), pressable(kTakeOut, foot(shape, 2), "Take the item out");
  } else {
    if (strange_ < 4) ui.text({x + 150, kY + 48}, "Only English letters, please", {15, kBad, kNarrow, .03f});
    for (int i = 0; i < 6; ++i) {
      const Box b = ready(i);
      const bool on = sheetFocus_.on == kReadyNames + i;
      ui.rect(b, {.055f, .057f, .068f, on ? 1.f : .8f}, 3), ui.frame(b, with(kBone, on ? .5f : .14f), 1, 3);
      ui.text(b.mid(), kNames[i], {16, on ? kBone : kDim, kNarrow, .02f, 1, 0});
    }
    const bool optional = draft_.categories[size_t(about_)].optional, on = sheetFocus_.on == kOptional;
    const Box all{half(0, 210).pos, {kWide - 2 * kIn, 44}}, tick{all.pos + glm::vec2(12, 11), glm::vec2(22)};
    ui.rect(all, {.055f, .057f, .068f, on ? 1.f : .8f}, 3), ui.frame(all, with(kBone, on ? .5f : .14f), 1, 3);
    ui.rect(tick, optional ? kGlow : kInk, 3), ui.frame(tick, with(kBone, .5f), 1, 3);
    if (optional) ui.sign(Sign::Check, tick.mid(), 9, kInk);
    const float wide = ui.text({tick.right() + 12, all.mid().y}, "Optional", {19, kBone, kNarrow, .03f});
    ui.text({tick.right() + wide + 26, all.mid().y}, "Its items are never marked as the next one to buy", {16, kDim, kNarrow, .02f});
    pressable(kEarlier, half(0, 264), "Move earlier", about_ > 0), pressable(kLater, half(1, 264), "Move later", about_ < last);
    pressable(kDelete, foot(shape, 1), "Delete category", last > 0);
  }
  primary(ui, foot(shape, 0), "Done", "", sheetFocus_.on == kEnd, sheetFocus_.lit, sheetFor_);
  ui.alpha = 1;
  hints(ui, {kX + kWide, kY + high(shape) + 26}, {{"Enter", "Done"}, {"Esc", "Leave it as it was"}});
}
}
