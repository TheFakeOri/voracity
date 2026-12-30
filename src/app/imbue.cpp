#include <algorithm>
#include <cmath>
#include "content.h"
#include "hud.h"
#include "input.h"
#include "mathx.h"
#include "pages.h"
#include "shop.h"
// Choosing the ability that an item with ItemDef::imbue is bound to. It lies over the shop or the draft until the player has chosen or goes back.
namespace vor {
using namespace tone;
namespace {
constexpr int kBack = 100;                      // id of the button, besides the slots
constexpr float kWide = 222, kHigh = 296, kGap = 18, kUp = 318;
Box card(size_t i, size_t of) { return {{800 - (float(of) * (kWide + kGap) - kGap) / 2 + float(i) * (kWide + kGap), kUp}, {kWide, kHigh}}; }
Box back() { return {{800 - 110, 690}, {220, 54}}; }
std::string wait(float s) { return s > 0 ? amountText(s) + " s" : "None"; }
}

std::vector<int> ShopPage::bindable(const CharacterDef& d) {
  std::vector<int> all;
  for (const int s : {int(Skill), int(Skill2), int(Skill3), int(Dash), int(Ult)}) if (d.abilities[s].exists()) all.push_back(s);
  return all;
}
const RosterMove* ShopPage::moveOf(const RosterEntry& r, int slot) {
  const auto it = std::find_if(r.moves.begin(), r.moves.end(), [&](const RosterMove& m) { return m.slot == slot && !m.special; });
  return it == r.moves.end() ? nullptr : &*it;
}
void ShopPage::choose(const World& w, const Fighter& f, const Builds& builds, int item) {
  binding_ = item, bindFor_ = 0, suggested_ = suggested(w, f, builds.of(w.def(f.self).id), item);
  pick_ = {};
  const int place = w.placeOf(f, item);
  pick_.on = place >= 0 && f.imbued[place] ? int(f.imbued[place]) : suggested_ > 0 ? suggested_ : w.bestFor(f, item);
}
bool ShopPage::back() {
  sound_ = "back";
  if (sheet_ != Sheet::None) sheet_ = Sheet::None;
  else if (binding_ >= 0) binding_ = -1;
  else if (changing()) editing_ = false, letGo(), focus_ = {};
  else { sound_ = nullptr; return false; }
  return true;
}

// The slot that was chosen, or 0 as long as there is none.
int ShopPage::updateImbue(const InputLayer& in, glm::vec2 pointer, const Ui& ui, const World& w, const Fighter& f, float dt) {
  bindFor_ += dt;
  const std::vector<int> slots = bindable(w.def(f.self));
  std::vector<Choice> list;
  for (size_t i = 0; i < slots.size(); ++i) list.push_back({slots[i], pixels(ui, card(i, slots.size())), w.imbues(f, binding_, slots[i])});
  list.push_back({kBack, pixels(ui, vor::back()), true});
  const Focus::Did did = pick_.update(in, pointer, list);
  pick_.tick(dt);
  if (did.moved) sound_ = "move";
  if (did.pressed == kBack) back();
  else if (did.pressed > 0) return did.pressed;
  return 0;
}

void ShopPage::drawImbue(Ui& ui, const Content& content, const Roster& roster, const World& w, const Fighter& f) const {
  if (binding_ < 0) return;
  const ItemDef& d = w.shop().items[size_t(binding_)];
  const float in = ease(bindFor_ / .22f);
  const glm::vec2 origin = ui.origin;
  ui.layer();
  ui.alpha = in;
  ui.origin = {0, 0};
  ui.rect({{0, 0}, ui.room}, {.010f, .011f, .014f, .965f});
  ui.origin = origin;
  const std::vector<int> slots = bindable(w.def(f.self));
  const float all = std::max(760.f, float(slots.size()) * (kWide + kGap) - kGap), left = 800 - all / 2;
  drawItem(ui, content, binding_, {{left, 170}, {96, 96}}, 1);
  ui.text({left + 118, 184}, "Imbue with " + d.name, {17, glm::vec4(rarityColor(d.tier), 1), kNarrow, .06f});
  ui.text({left + 118, 218}, "Choose the ability it changes", {38, kBone, kTitle, .01f});
  std::string gives;
  for (const std::string& line : giftLines(d)) gives += (gives.empty() ? "" : ", ") + line;
  ui.text({left + 118, 254}, Ui::fit(gives.empty() ? d.about : gives, all - 118, {18, kDim, kNarrow, .02f}), {18, kDim, kNarrow, .02f});

  // What the numbers would be with it, told by the world itself
  const int own = w.placeOf(f, binding_), place = own >= 0 ? own : w.placeFor(f, binding_);
  Fighter without = f, with_ = f;
  if (place >= 0) {
    if (own >= 0) without.imbued[place] = 0;
    with_.items[place] = uint8_t(binding_ + 1);
  }
  const std::vector<LastingDef> kinds = lastingOf(content.defs, content.shop);
  const RosterEntry& r = roster.of(f.self);
  const float pulse = .5f + .5f * std::sin(bindFor_ * 3.4f);
  for (size_t i = 0; i < slots.size(); ++i) if (slots[i] == suggested_) ui.soft(card(i, slots.size()), with(kGlow, .34f + .22f * pulse), 34, 8);      // below all of the cards
  for (size_t i = 0; i < slots.size(); ++i) {
    const int slot = slots[i], pick = w.choice(f, slot);
    const bool fits = w.imbues(f, binding_, slot), on = pick_.on == slot, now = own >= 0 && int(f.imbued[own]) == slot;
    const RosterMove* move = moveOf(r, slot);
    if (!move) continue;
    const float glow = on ? ease(pick_.lit) : 0.f, tone = fits ? 1.f : .30f;
    Box b = card(i, slots.size());
    b.pos.y -= 6 * glow;
    const bool advised = slot == suggested_;
    if (glow > 0) ui.soft(b, with(kBrass, .28f * glow), 22, 6);
    ui.shade(b, {.092f, .092f, .104f, .98f}, {.036f, .037f, .044f, .98f}, {0, 1}, 6);
    ui.frame(b, now ? kGood : glm::mix(with(kBone, fits ? .20f : .07f), kBrass, glow), on || now ? 2.f : 1.2f, 6);
    if (advised) {                                         // the player's own build names this one
      ui.shade(b, with(kGlow, .20f + .10f * pulse), with(kGlow, .03f), {0, 1}, 6);
      ui.frame(b.grown(3), with(kGlow, .65f + .35f * pulse), 2.5f, 8);
      const Box tag{{b.pos.x + 24, b.pos.y - 17}, {b.size.x - 48, 28}};
      ui.rect(tag.grown(2), kInk, 5), ui.rect(tag, kGlow, 4);
      ui.text(tag.mid(), "SUGGESTED", {17, kInk, kNarrow, .12f, 1, 0});
    }
    const float cx = b.mid().x, x = b.pos.x + 18, wide = b.size.x - 36;
    const Box icon{{cx - 38, b.pos.y + 22}, {76, 76}};
    ui.rect(icon.grown(2), with(kInk, .92f), 4);
    ui.picture(move->icon, icon, move->icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(move->color * tone, 1), 3);
    ui.frame(icon, with(kBone, .42f * tone), 1, 3);
    ui.key({cx - Ui::keyWidth(move->key, 24) / 2, b.pos.y + 112}, move->key, 24, fits ? 1.f : .5f);
    Letters name{22, fits ? kBone : kFaint, kNarrow, .02f, 1};
    name.size *= std::min(1.f, wide / Ui::width(move->name, name));
    ui.text({cx, b.pos.y + 146}, move->name, name);
    ui.rule({cx, b.pos.y + 166}, wide, with(kBrass, .5f * tone));
    if (!fits) { ui.text({cx, b.pos.y + 206}, "Gains nothing from it", {16, kFaint, kNarrow, .02f, 1}); continue; }
    with_.imbued[place >= 0 ? place : 0] = uint8_t(slot);
    float y = b.pos.y + 190;
    const auto line = [&](const char* what, const std::string& was, const std::string& is) {
      ui.text({x, y}, what, {15, kDim, kNarrow, .03f});
      const Letters l{17, was == is ? with(kBone, .8f) : kGlow, kNarrow, .01f, 2};
      const float room = wide - Ui::width(what, {15, kDim, kNarrow, .03f}) - 10;
      ui.text({x + wide, y}, Ui::fit(is, room, l), l);
      if (was != is) ui.text({x + wide, y + 20}, Ui::fit("instead of " + was, wide, {14}), {14, kFaint, kNarrow, .01f, 2});
      y += 48;
    };
    const auto deals = [&](const Fighter& who) {
      const AbilityInfo info = describe(content.defs, kinds, f.self, slot, pick, &w, &who);
      return info.lines.empty() ? std::string("None") : brief(info) + (w.twice(who, slot) >= 0 ? ", twice" : "");
    };
    const auto rests = [&](const Fighter& who) { return wait(std::max(w.cooldown(who, slot, pick), w.rest(who, slot, pick))); };
    line("Effect", deals(without), deals(with_));
    line("Cooldown", rests(without), rests(with_));
    if (now) ui.sign(Sign::Check, {b.right() - 20, b.pos.y + 20}, 8, kGood);
  }
  if (suggested_ > 0) ui.text({800, kUp + kHigh + 34}, "Your build suggests " + w.def(f.self).abilities[suggested_].name + " for this item", {20, kGlow, kNarrow, .03f, 1, 0});
  button(ui, vor::back(), "Back", pick_.on == kBack, true, pick_.lit);
  hints(ui, {1540, 852}, {{controllerPrompts() ? "Enter" : "LMB", "Imbue"}, {"Esc", "Back"}});
  ui.alpha = 1;
}
}
