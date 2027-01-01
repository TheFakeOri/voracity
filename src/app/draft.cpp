#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include "content.h"
#include "hud.h"
#include "input.h"
#include "mathx.h"
#include "pages.h"
#include "shop.h"
// The draft: before each round a few items to choose one from. The rules are in sim/items.cpp.
namespace vor {
using namespace tone;
namespace {
constexpr int kKeep = 100, kFuse = 200;         // ids of the button, and of what can be fused, besides the cards
constexpr float kArrive = .5f;                  // seconds until a card can be taken, so that nobody does it with the last click of a fight
constexpr float kLinger = .4f;                  // a card that was clicked is shown for so long before the others are told
constexpr float kWide = 316, kHigh = 500, kGap = 32, kUp = 172, kFoot = 734;
int offered(const Fighter& f) { return int(std::count_if(std::begin(f.choices), std::end(f.choices), [](uint8_t c) { return c > 0; })); }
bool full(const Fighter& f) { return std::all_of(std::begin(f.items), std::end(f.items), [](uint8_t i) { return i > 0; }); }
Box card(int i, int of) { return {{800 - (float(of) * (kWide + kGap) - kGap) / 2 + float(i) * (kWide + kGap), kUp}, {kWide, kHigh}}; }
Box keep() { return {{1236, kFoot}, {304, 70}}; }
}

void ShopPage::updateDraft(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, const World& w, int me, const Builds& builds, float dt) {
  const Fighter& f = w.fighters()[size_t(me)];
  time_ += dt, denied_ += dt;
  FrameScene none;
  Ui ui(none, screen, menuScale(screen));
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  const int n = offered(f);
  if (taken_ >= 0 && !sent_) {
    takenFor_ += dt;
    const float left = w.shopTime() > 0 ? w.shopTime() - w.phaseTime() : 100.f;
    if (takenFor_ >= kLinger || left < 1) {
      const int place = taken_ == kKeep ? -1 : w.placeFor(f, taken_);
      orders_.push_back(taken_ == kKeep ? kNotDone : buying(taken_)), sent_ = true;
      if (bindTo_ > 0 && place >= 0) orders_.push_back(imbuing(place, bindTo_));
    }
  }
  if (binding_ >= 0) {
    const int item = binding_;
    int to = updateImbue(in, pointer, ui, w, f, dt);
    if (to <= 0 && binding_ >= 0 && w.shopTime() > 0 && w.shopTime() - w.phaseTime() < 1) to = suggested_ > 0 ? suggested_ : w.bestFor(f, item);      // no time left to choose
    if (to > 0) binding_ = -1, taken_ = item, bindTo_ = to, takenFor_ = 0, sound_ = "lock";
    return;
  }
  std::vector<Choice> list;
  const bool open = taken_ < 0 && !f.done;
  for (int i = 0; i < n; ++i) list.push_back({i, pixels(ui, card(i, n)), open});
  if (full(f)) list.push_back({kKeep, pixels(ui, keep()), open});
  const std::vector<int> fusions = begun(w, f);
  for (size_t i = 0; i < fusions.size(); ++i) if (w.deal(f, fusions[i]) == Deal::Fine) list.push_back({kFuse + int(i), pixels(ui, chip(int(i))), open});
  Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  if (!open || time_ < kArrive) return;
  if (did.moved) sound_ = "move";
  for (int i = 0; i < n; ++i) if (in.keyPressed(GLFW_KEY_1 + i)) did.pressed = i;
  if (did.pressed < 0) return;
  if (did.pressed >= kFuse) { if (orders_.empty()) orders_.push_back(buying(fusions[size_t(did.pressed - kFuse)])), sound_ = "press"; return; }      // costs nothing, one still chooses a card
  if (did.pressed != kKeep && w.shop().items[size_t(f.choices[did.pressed] - 1)].imbue && w.suits(f, f.choices[did.pressed] - 1)) { choose(w, f, builds, f.choices[did.pressed] - 1), sound_ = "press"; return; }
  taken_ = did.pressed == kKeep ? kKeep : f.choices[did.pressed] - 1, takenFor_ = 0;
  sound_ = "lock";
}

std::string ShopPage::waitsFor(const World& w, int me, const std::vector<std::string>& names) {
  int waits = 0;
  std::string whom;
  for (const Fighter& o : w.fighters()) if (o.id != me && o.brain == Brain::Human && !o.done) whom = size_t(o.id) < names.size() ? names[size_t(o.id)] : "", ++waits;
  return waits < 2 ? whom : std::to_string(waits) + " others";
}

// Everybody else in the match: with one or two the items stand in a row, with more in two.
void ShopPage::drawOthers(Ui& ui, const Content& content, const Roster& roster, const World& w, int me, const std::vector<std::string>& names) const {
  const Fighter& f = w.fighters()[size_t(me)];
  std::vector<const Fighter*> others;
  for (const Fighter& o : w.fighters()) if (o.id != me && o.brain != Brain::Creature) others.push_back(&o);
  if (others.empty()) return;
  const bool wide = others.size() == 1;
  const float left = slot(kItems).pos.x + 46, room = (wide ? 1236.f : 1200.f) - left, each = room / float(others.size());
  for (size_t n = 0; n < others.size(); ++n) {
    const Fighter& o = *others[n];
    const float x = left + each * float(n), face = wide ? 70.f : std::min(70.f, each * .38f), size = wide ? 46.f : std::min(32.f, (each - face - 16) / 3 - 3), step = size + (wide ? 8.f : 3.f);
    const glm::vec4 color = o.team == f.team ? kMate : kFoe;
    const std::string name = size_t(o.id) < names.size() ? names[size_t(o.id)] : content.defs[size_t(o.self)].name;
    drawPortrait(ui, content, roster.of(o.self), {{x, kFoot}, {face, face}}, .85f);
    ui.frame({{x, kFoot}, {face, face}}, color, 1.5f, 2);
    const Letters l{16, color, kNarrow, wide ? .12f : .04f};
    ui.text({x, kFoot - 18}, Ui::fit(upper(name), wide ? 260 : each - 30, l), l);
    const bool ready = w.market() != Market::Open && o.done;
    if (ready && wide) ui.text({x + 84 + 6 * step - 6, kFoot - 18}, "Ready", {17, kGood, kNarrow, .05f, 2});
    else if (ready) ui.sign(Sign::Check, {x + face - 8, kFoot + 9}, 7, kGood);
    for (int i = 0; i < kItems; ++i) {
      const Box b = wide ? Box{{x + 84 + float(i) * step, kFoot + 12}, {size, size}} : Box{{x + face + 6 + float(i % 3) * step, kFoot + float(i / 3) * step}, {size, size}};
      if (o.items[i]) drawItem(ui, content, o.items[i] - 1, b, .9f);
      else ui.frame(b, with(kBone, .10f), 1, 4);
    }
  }
}

void ShopPage::drawDraft(FrameScene& scene, glm::vec2 screen, const Content& content, const Roster& roster, const World& w, int me, const std::vector<std::string>& names) const {
  const Fighter& f = w.fighters()[size_t(me)];
  const ShopDef& s = w.shop();
  const int n = offered(f);
  Ui ui(scene, screen, menuScale(screen));
  ui.layer();
  ui.rect({{0, 0}, ui.room}, {.012f, .013f, .017f, .86f});
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  ui.shade({{0, 0}, {1600, 150}}, {0, 0, 0, .4f}, {0, 0, 0, 0}, {0, 1});
  heading(ui, {60, 88}, "Choose one", "Before round " + std::to_string(w.round()));
  ui.text({1540, 88}, "Tier " + std::string(tierName(w.draftTier())), {34, glm::vec4(rarityColor(w.draftTier()), 1), kTitle, .06f, 2});
  if (const float limit = w.shopTime(); limit > 0) {
    const float left = std::max(0.f, limit - w.phaseTime());
    ui.text({800, 72}, std::to_string(int(std::ceil(left))), {52, left < 6 ? glm::mix(kBone, kBad, .7f) : kBone, kNarrow, 0, 1});
    ui.text({800, 106}, "SECONDS LEFT", {14, kDim, kNarrow, .16f, 1});
  }
  // What was taken: known at once to whoever clicked, and from the world after that.
  int mine = taken_;
  if (f.done && mine < 0) for (const uint8_t c : f.choices) if (c && w.placeOf(f, c - 1) >= 0) mine = c - 1;
  const bool chosen = mine >= 0 || f.done;
  for (int i = 0; i < n; ++i) {
    const int id = f.choices[i] - 1;
    const ItemDef& d = s.items[size_t(id)];
    const glm::vec4 tier(rarityColor(d.tier), 1);
    const bool on = !chosen && focus_.on == i, won = mine == id;
    const float in = ease((time_ - .07f * float(i)) / .38f), glow = won ? 1.f : on ? ease(focus_.lit) : 0.f, gone = chosen && !won ? smooth(taken_ >= 0 ? takenFor_ / .25f : 1.f) : 0.f;
    Box b = card(i, n);
    b.pos.y += 46 * (1 - in) - 10 * glow + 12 * gone;
    ui.alpha = in * (1 - .74f * gone);
    if (glow > 0) ui.soft(b, with(won ? kGlow : kBrass, (won ? .34f : .26f) * glow), 26, 6);
    ui.shade(b, {.092f, .092f, .104f, .98f}, {.036f, .037f, .044f, .98f}, {0, 1}, 6);
    ui.shade({b.pos, {b.size.x, 190}}, with(tier, .20f + .08f * glow), with(tier, 0), {0, 1}, 6);
    ui.frame(b, won ? kGlow : glm::mix(with(tier, .45f), kBrass, glow), won || on ? 2.f : 1.2f, 6);
    const float cx = b.mid().x, x = b.pos.x + 26, wide = b.size.x - 52;
    ui.text({x, b.pos.y + 26}, upper(kGroupNames[d.group]), {15, kGroupColors[d.group], kNarrow, .14f});
    ui.text({b.right() - 26, b.pos.y + 26}, d.power.when == When::Key ? "ACTIVE" : d.imbue ? "IMBUE" : tierName(d.tier), {15, d.power.when == When::Key || d.imbue ? kGlow : tier, kNarrow, .14f, 2});
    drawItem(ui, content, id, {{cx - 52, b.pos.y + 50}, {104, 104}}, 1, won);
    Letters name{29, won ? kGlow : kBone, kNarrow, .02f, 1};
    name.size *= std::min(1.f, wide / Ui::width(d.name, name));
    ui.text({cx, b.pos.y + 186}, d.name, name);
    ui.rule({cx, b.pos.y + 210}, wide, with(tier, .7f), 1.5f);
    float y = b.pos.y + 236;
    for (const std::string& line : statLines(d.stats)) y += ui.paragraph({x, y}, wide, line, {18, kBone, kNarrow, .02f}, 1.3f) + 3;
    if (d.imbue) {
      ui.text({x, y + 4}, "One ability of your choice", {17, kGlow, kNarrow, .04f}), y += 28;
      for (const std::string& line : giftLines(d)) y += ui.paragraph({x + 12, y}, wide - 12, line, {18, kBone, kNarrow, .02f}, 1.3f) + 3;
    }
    int into = -1;                               // what it could be fused into with something that is there already
    for (const int whole : s.fused) if (const std::vector<int>& parts = s.items[size_t(whole)].fuse.parts; w.suits(f, whole) && std::find(parts.begin(), parts.end(), id) != parts.end() && std::any_of(parts.begin(), parts.end(), [&](int p) { return p != id && w.placeOf(f, p) >= 0; })) into = whole;
    if (into >= 0) ui.text({cx, b.bottom() - 72}, Ui::fit("Part of " + s.items[size_t(into)].name, wide, {17}), {17, glm::vec4(rarityColor(kFused), 1), kNarrow, .03f, 1});
    if (!d.about.empty()) {
      y += 6;
      ui.text({x, y}, powerLine(d, d.power.cooldown * (1 - std::min(.5f, w.stats(f).items))), {17, kGlow, kNarrow, .04f});
      Letters about{16, with(kBone, .92f)};     // smaller if it wouldn't end above what stands at the foot
      while (about.size > 12 && y + 26 + float(Ui::wrap(d.about, wide, about).size()) * about.size * 1.4f > b.bottom() - (into >= 0 ? 86 : 62)) about.size -= .5f;
      ui.paragraph({x, y + 26}, wide, d.about, about, 1.4f);
    }
    // At the foot, what would have to go for it
    const int place = w.placeFor(f, id);
    if (const ItemDef* old = chosen || place < 0 ? nullptr : w.item(f, place)) ui.text({cx, b.bottom() - 48}, Ui::fit("Replaces " + old->name, wide, {16}), {16, kBad, kNarrow, .03f, 1});
    if (won) ui.sign(Sign::Check, {cx, b.bottom() - 24}, 10, kGood);
    else if (!controllerPrompts()) ui.key({cx - Ui::keyWidth("=" + std::to_string(i + 1), 24) / 2, b.bottom() - 22}, "=" + std::to_string(i + 1), 24, on ? 1.f : .6f);
    ui.alpha = 1;
  }
  // One's own
  ui.text({slot(0).pos.x, kFoot - 18}, "YOURS", {16, kDim, kNarrow, .16f});
  drawOwn(ui, content, w, f);
  drawOthers(ui, content, roster, w, me, names);
  drawChips(ui, content, w, f);
  if (chosen) {
    if (const std::string whom = waitsFor(w, me, names); !whom.empty()) ui.text({1540, kFoot + 35}, Ui::fit("Waiting for " + whom, 330, {21, kDim, kNarrow, .05f}), {21, kDim, kNarrow, .05f, 2});
  } else if (full(f)) button(ui, keep(), "Keep what you have", focus_.on == kKeep, true, focus_.lit);
  hints(ui, {1540, 852}, {{controllerPrompts() ? "Enter" : "=LMB", "Choose"}, {"Esc", "Menu"}});
  drawImbue(ui, content, roster, w, f);
}
}
