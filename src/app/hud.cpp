#include "hud.h"
#include <algorithm>
#include <cstdio>
#include "content.h"
#include "mathx.h"
#include "pages.h"
namespace vor {
using namespace tone;
namespace {
constexpr float kNumberLife = .85f, kStartWord = .95f;
constexpr size_t kMaxNumbers = 24;
constexpr std::pair<int, const char*> kOrder[] = {{Attack, "LMB"}, {Skill, "1"}, {Skill2, "2"}, {Skill3, "3"}, {Dash, "Space"}, {Ult, "R"}};
std::string whole(float v) { return std::to_string(int(std::ceil(v - 1e-3f))); }
float share(const World& w, const Fighter& f) { return saturate(f.health / std::max(1.f, w.def(f.def).health)); }
// A row of teeth, those that were won filled in. way: 1 to the right, -1 to the left.
void teeth(Ui& ui, glm::vec2 at, int won, int of, glm::vec4 color, float way, float size) {
  for (int i = 0; i < of; ++i) {
    const glm::vec2 c = at + glm::vec2(way * float(i) * size * 1.85f, 0);
    if (i < won) ui.sign(Sign::Fang, c, size * 1.5f, with(color, .35f), size), ui.sign(Sign::Fang, c, size, glm::mix(color, kBone, .25f));
    else ui.sign(Sign::Fang, c, size * 1.25f, with(kInk, .85f)), ui.sign(Sign::Fang, c, size * .85f, with(kBone, .38f));
  }
}
}

void Hud::reset() { *this = {}; }
void Hud::damage(glm::vec3 pos, float amount, bool toPlayer, float side) {
  for (Number& n : numbers_)      // hits in quick succession add up instead of printing over each other
    if (!n.text && !n.gain && n.toPlayer == toPlayer && n.age < .3f && glm::length(n.pos - pos) < 1.2f) { n.amount += amount; n.pos = pos; n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  spread_ = (spread_ + 1) % 5;
  numbers_.push_back({pos, amount, (float(spread_) - 2) * .22f, 0, toPlayer, side});
}
void Hud::gain(glm::vec3 pos, float amount, bool shield) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, amount, 0, 0, false, -1, nullptr, shield ? 2 : 1});
}
void Hud::word(glm::vec3 pos, const char* text) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, 0, 0, 0, false, 0, text});
}
void Hud::roundWon(int winner, int player) { bannerKind_ = winner < 0 ? 3 : winner == player ? 1 : 2; banner_ = 0; }
void Hud::roundStarted() { fight_ = kStartWord; }
void Hud::update(float dt, const World& world, int player) {
  time_ += dt;
  banner_ += dt;
  if (world.phase() != Phase::RoundOver) bannerKind_ = 0;
  fight_ = std::max(0.f, fight_ - dt);
  hunger_ = !world.hunger() ? -1 : hunger_ < 0 ? 0 : hunger_ + dt;
  for (Number& n : numbers_) n.age += dt;
  std::erase_if(numbers_, [](const Number& n) { return n.age >= kNumberLife; });
  const Fighter &f = world.fighters()[size_t(player)], &foe = world.fighters()[size_t(1 - player)];
  if (world.phase() == Phase::Fighting) clock_ = std::max(0.f, world.roundLimit() - world.phaseTime());
  // What the fog of war hides isn't shown up here either: the bar keeps what was last seen.
  const bool seen = world.phase() != Phase::Fighting || f.act == Act::Dead || foe.act == Act::Dead || world.canSee(f, foe);
  foeSeen_ = approach(foeSeen_, seen ? 1.f : 0.f, dt / .25f);
  if (seen) foe_ = share(world, foe);
  foeChip_ = foeChip_ < foe_ ? foe_ : std::max(foe_, foeChip_ - dt * .55f);
  mineChip_ = mineChip_ < share(world, f) ? share(world, f) : std::max(share(world, f), mineChip_ - dt * .55f);
  flare_ = f.enraged && !wasEnraged_ ? 1.f : std::max(0.f, flare_ - dt * 1.6f);
  wasEnraged_ = f.enraged;
  turned_ = std::max(0.f, turned_ - dt);
  if (weapon_ != f.pick[Attack]) weapon_ = f.pick[Attack], turned_ = 1.3f;
  for (int s = 0; s < SlotCount; ++s) {
    ready_[s] = std::max(0.f, ready_[s] - dt * 3);
    const float left = world.wait(f, s);
    if (wasCooling_[s] > 0 && left <= 0 && s != Attack) ready_[s] = 1;
    wasCooling_[s] = left;
  }
}

float Hud::barRoom(int which, glm::vec2 screen) { return (which ? 38.f : 122.f) * uiScale(screen); }
void Hud::bar(FrameScene& s, glm::vec2 at, glm::vec2 screen, bool own, const CharacterDef& def, const Fighter& f, const HealthView& view, const char* state) const {
  Ui ui(s, screen, uiScale(screen));
  const bool creature = f.brain == Brain::Creature;
  const float w = creature && !def.summon.boss ? 78 : 112, h = creature ? 6 : 9;
  const glm::vec2 p = at / ui.k - glm::vec2(w / 2, h);
  const glm::vec4 color = own ? kOwn : kFoe;
  const float most = std::max(1.f, def.health), ratio = saturate(f.health / most), lost = std::min(ratio, f.wound / most), strip = def.rage.exists() ? 3.f : 0.f;       // the rage meter in small
  ui.rect(Box{p, {w, h + (strip > 0 ? strip + 2 : 0)}}.grown(2), with(kInk, .86f), 2);
  if (strip > 0 && f.rage > 0) ui.rect({p + glm::vec2(0, h + 2), {w * f.rage, strip}}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1));
  for (int n = 0; n < f.bleeds; ++n) ui.sign(Sign::Drop, p + glm::vec2(w + 10 + 11 * float(n), h / 2), 6, {.80f, .16f, .14f, 1});
  if (view.chip > ratio) ui.rect({p + glm::vec2(w * ratio, 0), {w * (view.chip - ratio), h}}, {1.f, .9f, .72f, .95f});
  if (ratio > 0) {
    ui.shade({p, {w * ratio, h}}, glm::mix(color, kBone, .18f), color * glm::vec4(.78f, .78f, .78f, 1), {0, 1}, 1);
    if (lost > .004f) ui.rect({p + glm::vec2(w * (ratio - lost), 0), {w * lost, h}}, {.10f, .06f, .07f, .62f});   // delayed damage that will still take this much
  }
  if (f.shield > 0) ui.rect({p - glm::vec2(0, 2), {w * saturate(f.shield / most), 4}}, kShield, 1);
  for (float tick = 25; !creature && tick < def.health - 1; tick += 25) ui.rect({p + glm::vec2(w * tick / def.health, h * .5f), {1, h * .5f}}, {0, 0, 0, .55f});
  ui.text(p + glm::vec2(w / 2, creature ? -11 : -13), state ? state : def.name, {creature ? 14.f : 18.f, state ? kGlow : creature ? kDim : kBone, kNarrow, .04f, 1});
}

// The painted meter: back, fill, frame, and a glow while it lasts. Without the pictures a plain bar does the job.
void Hud::rage(Ui& ui, glm::vec2 bottom, const Fighter& f, const CharacterLook& look) const {
  constexpr glm::vec4 kShown(.006f, .10f, .987f, .965f);     // the part of the pictures that isn't empty
  constexpr float kFrom = .24f, kTo = .935f;                // where the fill runs
  const float w = 340, full = w / (kShown.z - kShown.x), h = full / 4 * (kShown.w - kShown.y);
  const glm::vec2 pos(bottom.x - w / 2, bottom.y - h);
  const auto layer = [&](int icon, glm::vec4 color, float to) {
    if (icon < 0 || to <= kShown.x) return;
    glm::vec4 part = kShown;
    part.z = std::min(kShown.z, to);
    ui.picture(icon, {pos, {w * (part.z - kShown.x) / (kShown.z - kShown.x), h}}, color, 0, part);
  };
  const float beat = .5f + .5f * std::sin(time_ * 5.5f);
  if (look.meter.back < 0 || look.meter.fill < 0) {
    ui.rect({pos + glm::vec2(w * .1f, h * .5f), {w * .8f, 12}}, with(kInk, .8f), 2);
    if (f.rage > 0) ui.rect({pos + glm::vec2(w * .1f, h * .5f), {w * .8f * f.rage, 12}}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1), 2);
    return;
  }
  layer(look.meter.back, glm::vec4(1), 1);
  const float tone = f.enraged ? .92f + .08f * beat : .62f;             // dull until it is full
  layer(look.meter.fill, glm::vec4(tone, tone, tone, 1), kFrom + (kTo - kFrom) * f.rage);
  layer(look.meter.frame, glm::vec4(1), 1);
  if (f.enraged || flare_ > 0) layer(look.meter.glow, glm::vec4(1, .92f, .85f, (f.enraged ? .16f + .08f * beat : 0.f) + .4f * flare_), 1);
}

// The choices of a slot in a row, the one in hand marked.
void Hud::choices(Ui& ui, glm::vec2 bottom, const World& world, const Fighter& f, const CharacterLook& look, int slot, float alpha) const {
  const CharacterDef& def = world.def(f.def);
  const int n = def.choices(slot), now = world.choice(f, slot);
  const float box = 48, gap = 7, total = box * float(n) + gap * float(n - 1), before = ui.alpha;
  const glm::vec2 pos(bottom.x - total / 2, bottom.y - box - 34);
  ui.alpha *= alpha;
  ui.rect({pos - glm::vec2(12, 10), {total + 24, box + 42}}, with(kInk, .84f), 3);
  ui.rule({bottom.x, pos.y - 10}, total * .8f, with(kBrass, .8f));
  for (int i = 0; i < n; ++i) {
    const Box b{pos + glm::vec2((box + gap) * float(i), 0), glm::vec2(box)};
    const int icon = look.iconOf(slot, i);
    const float tone = i == now ? 1.f : .55f;
    ui.rect(b, kInk, 3);
    ui.picture(icon, b, icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f) * tone, 1), 3);
    ui.frame(b, i == now ? kGlow : with(kBone, .16f), i == now ? 2.f : 1.f, 3);
    if (i == now) ui.sign(Sign::Fang, {b.mid().x, b.pos.y - 9}, 6, kGlow);
  }
  ui.text({bottom.x, pos.y + box + 17}, def.ability(slot, now).name, {18, kBone, kNarrow, .04f, 1, 0});
  ui.alpha = before;
}

// What works for or against the player at the moment.
void Hud::state(Ui& ui, glm::vec2 centre, const Fighter& f) const {
  std::vector<std::pair<std::string, glm::vec4>> list;
  const auto timed = [](const char* what, float t) { return std::string(what) + " " + whole(t); };
  if (f.supply > 0) list.push_back({std::string(f.material == 2 ? "Steel" : "Stone") + " x" + std::to_string(f.supply), kBone});
  if (f.shield > 0) list.push_back({"Shield " + whole(f.shield), kShield});
  if (f.hasted > 0 || f.ground > 0) list.push_back({f.hasted > 0 ? timed("Faster", f.hasted) : "Faster", kGood});
  if (f.boosted > 0 || f.power > 0) list.push_back({f.boosted > 0 ? timed("Stronger", f.boosted) : "Stronger", kGood});
  if (f.quick > 0) list.push_back({"Quicker cooldowns", kGood});
  if (f.hearing > 0) list.push_back({timed("Listening", f.hearing), kGood});
  if (f.cover) list.push_back({"Hidden", kGood});
  if (f.lit > .05f) list.push_back({timed("Lit", f.lit), kBad});
  if (f.slowed > 0 || f.mud > 0) list.push_back({"Slowed", kBad});
  float total = -8;
  for (const auto& [text, color] : list) total += Ui::width(text, {16, color, kNarrow, .04f}) + 28;
  float x = centre.x - total / 2;
  for (const auto& [text, color] : list) {
    const Letters l{16, color, kNarrow, .04f, 0, 0};
    const Box b{{x, centre.y - 12}, {Ui::width(text, l) + 20, 24}};
    ui.leaning(b, with(kInk, .80f), 6);
    ui.leaning({{b.pos.x - 1, b.pos.y}, {3, 24}}, color, 6);
    ui.text({b.pos.x + 11, centre.y}, text, l);
    x += b.size.x + 8;
  }
}

void Hud::abilities(Ui& ui, const World& world, const Fighter& f, const CharacterLook& look, const HudMode& mode) const {
  constexpr float kBox = 64, kUlt = 78, kGap = 11;
  const CharacterDef& def = world.def(f.def);
  float total = -kGap;
  for (const auto& o : kOrder) if (def.abilities[o.first].exists()) total += (o.first == Ult ? kUlt + 6 : kBox) + kGap;
  const float base = ui.room.y - 44, cx = ui.room.x / 2;                       // the lower edge of the boxes
  bool named = false;                       // abilities that change need their name above them
  for (int s = 0; s < kInputSlots; ++s) named |= s != Attack && def.choices(s) > 1;
  ui.shade({{0, ui.room.y - 190}, {ui.room.x, 190}}, {0, 0, 0, 0}, {0, 0, 0, .50f}, {0, 1});
  // Own health, large enough to read without looking for the bar over the head.
  const Box hb{{cx - 220, base - kBox - (named ? 60 : 40)}, {440, 17}};
  const float most = std::max(1.f, def.health), ratio = saturate(f.health / most), beat = .5f + .5f * std::sin(time_ * 7);
  const bool low = ratio < .28f && ratio > 0;
  const glm::vec4 fill = low ? glm::mix(kFoe, kBad, beat) : kOwn;
  if (low) ui.soft(hb, with(kBad, .30f * beat), 14, 2);
  ui.rect(hb.grown(3), with(kInk, .86f), 3);
  if (mineChip_ > ratio) ui.rect({hb.pos + glm::vec2(hb.size.x * ratio, 0), {hb.size.x * (mineChip_ - ratio), hb.size.y}}, {1.f, .9f, .72f, .85f}, 1);
  if (ratio > 0) ui.shade({hb.pos, {hb.size.x * ratio, hb.size.y}}, glm::mix(fill, kBone, .20f), fill * glm::vec4(.70f, .70f, .70f, 1), {0, 1}, 1);
  if (const float lost = std::min(ratio, f.wound / most); lost > .003f) ui.rect({hb.pos + glm::vec2(hb.size.x * (ratio - lost), 0), {hb.size.x * lost, hb.size.y}}, {.10f, .06f, .07f, .66f});    // delayed damage that will still take this much
  if (f.shield > 0) ui.rect({hb.pos - glm::vec2(0, 3), {hb.size.x * saturate(f.shield / most), 6}}, kShield, 1);
  for (float tick = 25; tick < def.health - 1; tick += 25) ui.rect({hb.pos + glm::vec2(hb.size.x * tick / def.health, hb.size.y * .55f), {1, hb.size.y * .45f}}, {0, 0, 0, .5f});
  ui.text({hb.pos.x + 9, hb.mid().y}, whole(f.health), {18, kBone, kNarrow, .02f});
  ui.text({hb.right() - 8, hb.mid().y}, whole(def.health), {14, with(kBone, .70f), kNarrow, .02f, 2});
  float over = hb.pos.y - 8;
  if (f.form > 0) {         // how long it stays in this form
    const float longest = std::max(f.form, world.def(f.self).abilities[Ult].effects.front().lasts);
    ui.rect({{hb.pos.x - 3, over - 5}, {hb.size.x + 6, 5}}, with(kInk, .8f));
    ui.shade({{hb.pos.x, over - 4}, {hb.size.x * f.form / longest, 3}}, kBrass, kGlow, {1, 0});
    over -= 10;
  }
  if (def.rage.exists()) rage(ui, {cx, over + 2}, f, look), over -= 72;
  state(ui, {cx, over - 14}, f);
  if (mode.held >= 0) choices(ui, {cx, over - 32}, world, f, look, mode.held, 1);
  else if (turned_ > 0 && def.choices(Attack) > 1) choices(ui, {cx, over - 32}, world, f, look, Attack, saturate(turned_ * 4));
  float x = cx - total / 2;
  for (const auto& [slot, key] : kOrder) {
    if (!def.abilities[slot].exists()) continue;
    if (slot == Ult) x += 6;
    const bool other = slot == Attack && f.swapped, armed = slot == Ult && f.swapped;      // the attack box shows the weapon in hand
    const int i = other ? int(AltAttack) : slot, pick = world.choice(f, i);
    const AbilityDef& a = def.ability(i, pick);
    const float left = world.wait(f, i), size = slot == Ult ? kUlt : kBox;
    const Box b{{x, base - size}, glm::vec2(size)};
    const bool locked = a.needsRage && !f.enraged && !armed, cooling = left > 0 && !armed, casting = (f.castSlot == i && f.act != Act::Dead) || armed || mode.held == i;
    const bool special = (a.needsRage && !locked && !cooling) || (a.needsNoble && !cooling);
    const int icon = look.iconOf(i, pick);
    if (casting || special) ui.soft(b, with(kBrass, .35f), 12, 3);
    ui.rect(b.grown(2), with(kInk, .92f), 4);
    const float tone = f.act == Act::Dead ? .30f : locked ? .32f : cooling && slot != Attack ? .42f : 1.f;
    ui.picture(icon, b, icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f) * tone, 1), 3);
    if (cooling) ui.wedge(b, {0, 0, 0, .60f}, left / std::max(.01f, a.cooldown), 3);
    ui.frame(b, casting ? kGlow : slot == Ult && !locked && !cooling ? kBrass : special ? kBrass : cooling || locked ? with(kBone, .14f) : with(kBone, .42f), casting || slot == Ult ? 2.f : 1.f, 3);
    if (ready_[i] > 0 && !locked) ui.rect(b, with(kGlow, .45f * ready_[i]), 3), ui.soft(b, with(kGlow, .30f * ready_[i]), 14, 3);
    if (cooling && left > .05f && (a.cooldown >= 1.5f || left > 1.5f)) {
      char text[16];
      if (left >= 1) std::snprintf(text, sizeof text, "%d", int(std::ceil(left)));
      else std::snprintf(text, sizeof text, "%.1f", double(left));
      ui.text(b.mid(), text, {size * .46f, kBone, kNarrow, 0, 1});
    }
    if (armed) ui.text(b.mid(), std::to_string(f.shots), {size * .46f, kBone, kNarrow, 0, 1});
    // Shots, shells and charges as marks along the foot of the box
    const float inside = size - 8, my = b.bottom() - 8;
    const auto marks = [&](int n, auto&& full, auto&& part) {
      const float w = inside / float(std::max(1, n));
      for (int m = 0; m < n; ++m) {
        const Box one{{b.pos.x + 4 + w * float(m) + 1, my}, {w - 2, 4}};
        ui.rect(one, full(m) ? kGlow : glm::vec4(.17f, .17f, .19f, .95f));
        if (const float p = part(m); !full(m) && p > .02f) ui.rect({one.pos, {one.size.x * std::min(1.f, p), 4}}, with(kBrass, .8f));
      }
    };
    if (other) marks(def.abilities[Ult].effects.front().shots, [&](int m) { return m < f.shots; }, [](int) { return 0.f; });       // every shot that is left
    if (const int shells = a.shells; shells > 0) {  // the shells in the gun, or how far the reload is
      const float loaded = f.reload > 0 ? 1 - saturate(f.reload / std::max(.01f, f.reloadFor)) : 0.f;
      if (shells > 8) {                             // too many to count
        ui.rect({{b.pos.x + 5, my}, {inside - 2, 4}}, {.17f, .17f, .19f, .95f});
        ui.rect({{b.pos.x + 5, my}, {(inside - 2) * (f.reload > 0 ? loaded : float(f.shells) / float(shells)), 4}}, f.reload > 0 ? with(kBrass, .8f) : kGlow);
        ui.text({b.right() - 5, my - 11}, std::to_string(f.shells), {18, kBone, kNarrow, 0, 2});
      } else marks(shells, [&](int m) { return m < f.shells; }, [&](int m) { return loaded * float(shells) - float(m); });
    }
    if (a.charges > 1) {                             // how many are saved up, and how far the next one is
      const int there = int(f.stock[i] + .001f);
      const float next = 1 - saturate(f.cooldown[i] / std::max(.01f, a.cooldown));
      marks(a.charges, [&](int m) { return m < there; }, [&](int m) { return m == there ? next : 0.f; });
    }
    if (locked && !cooling) ui.text(b.mid(), "RAGE", {19, {.95f, .60f, .40f, 1}, kNarrow, .10f, 1});
    ui.key({b.mid().x - Ui::keyWidth(key, 22) / 2, base + 19}, key, 22, cooling && slot != Attack ? .55f : 1.f);
    if (slot < kInputSlots && def.choices(slot) > 1 && slot != Attack) {        // which one it is, for cards at a glance and for choices as a reminder
      Letters l{15, a.needsNoble ? kGlow : kBone, kNarrow, .02f, 1};
      l.size *= std::min(1.f, (size + kGap - 14) / std::max(1.f, Ui::width(a.name, l)));
      ui.text({b.mid().x, b.pos.y - 11}, a.name, l);
    }
    x += size + kGap;
  }
  if (const HopDef& h = def.abilities[Dash].hop; f.castSlot == Dash && f.hops > 0) {
    char line[48];
    std::snprintf(line, sizeof line, "HOP %d   +%d%% SPEED", f.hops, int(std::lround(h.gain * float(f.hops) * 100)));
    ui.text({cx, over - 44}, line, {24 + float(f.hops), kGood, kNarrow, .10f, 1});
  }
}

void Hud::numbers(Ui& ui, const ViewCamera& camera, glm::vec2 screen, const HudMode& mode) const {
  for (const Number& n : numbers_) {
    glm::vec2 at;
    if (!camera.project(n.pos, screen, at)) continue;
    at /= ui.k;
    const float t = n.age / kNumberLife, rise = 1 - (1 - t) * (1 - t), out = saturate((1 - t) * 2.5f);
    if (n.text) { ui.text(at - glm::vec2(0, 16 + 40 * t), upper(n.text), {28, with(kBad, out), kNarrow, .14f, 1}); continue; }
    if (!mode.numbers && !n.gain) continue;
    const std::string text = (n.gain ? "+" : "") + whole(n.amount);
    const Letters l{(27 + std::min(n.amount, 30.f) * .6f) * (1 + .55f * std::max(0.f, 1 - n.age / .12f)), with(n.gain == 1 ? kGood : n.gain == 2 ? kShield : n.toPlayer ? glm::vec4(1.f, .36f, .28f, 1) : glm::vec4(1.f, .93f, .74f, 1), out), kNarrow, 0, 1, 1, .15f};
    at += glm::vec2(n.side * (Ui::width(text, l) / 2 + 68 + std::abs(n.drift) * 40 * (1 + t)), -4 - rise * 46);   // beside the health bar, never over it
    ui.text(at, text, l);
  }
}

// Who fights, how much is left of them, the rounds they won and the time.
void Hud::score(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float cx = ui.room.x / 2, reach = std::min(330.f, cx - 160);
  ui.shade({{0, 0}, {ui.room.x, 120}}, {0, 0, 0, .50f}, {0, 0, 0, 0}, {0, 1});
  const float limit = world.roundLimit(), left = world.phase() == Phase::Countdown ? limit : clock_;
  for (const int side : {0, 1}) {
    const Fighter& f = world.fighters()[size_t(side ? 1 - player : player)];
    const glm::vec4 color = side ? kFoe : kOwn;
    const float way = side ? 1.f : -1.f, from = cx + way * 62, seen = side ? .40f + .60f * foeSeen_ : 1.f, ratio = side ? foe_ : share(world, f), chip = side ? foeChip_ : mineChip_;
    const auto box = [&](float a, float b, float y, float h) { const float l = from + way * a, r = from + way * b; return Box{{std::min(l, r), y}, {std::abs(r - l), h}}; };
    ui.rect(box(-2, reach + 2, 22, 12), with(kInk, .82f), 2);
    if (chip > ratio) ui.rect(box(reach * ratio, reach * chip, 24, 8), {1.f, .9f, .72f, .8f * seen});
    if (ratio > 0) ui.shade(box(0, reach * ratio, 24, 8), with(glm::mix(color, kBone, .2f), seen), with(color * glm::vec4(.72f, .72f, .72f, 1), seen), {0, 1});
    if (!side && f.shield > 0) ui.rect(box(0, reach * saturate(f.shield / std::max(1.f, world.def(f.def).health)), 22, 3), kShield);
    const Box portrait{{side ? from + reach + 12 : from - reach - 12 - 60, 16}, {60, 60}};
    ui.rect(portrait.grown(2), with(kInk, .9f), 3);
    drawPortrait(ui, content, roster.of(f.self), portrait, f.act == Act::Dead ? .35f : side ? .55f + .45f * foeSeen_ : 1.f);
    ui.frame(portrait, color, 2, 2);
    if (f.act == Act::Dead) ui.sign(Sign::Cross, portrait.mid(), 20, with(kBad, .9f));
    const std::string who = side ? mode.opponent : "You";
    const float far = side ? from + reach : from - reach;
    ui.text({far, 48}, content.defs[size_t(f.self)].name, {21, kBone, kNarrow, .04f, side ? 2 : 0});
    ui.text({far, 68}, Ui::fit(who, 150, {15}), {15, with(color, .95f), kNarrow, .08f, side ? 2 : 0});
    if (world.roundsToWin() > 0) teeth(ui, {from + way * 10, 53}, world.score(f.team), std::min(10, world.roundsToWin()), color, way, std::min(9.f, 90.f / float(world.roundsToWin())));
    else ui.text({from + way * 4, 53}, std::to_string(world.score(f.team)), {30, kBone, kNarrow, 0, side ? 0 : 2});
  }
  if (limit > 0) {
    const bool close = left < 10.5f && world.phase() == Phase::Fighting;
    const float beat = close ? std::pow(1 - std::fmod(world.phaseTime(), 1.f), 3.f) : 0.f;
    if (hunger_ >= 0) ui.sign(Sign::Fang, {cx, 37}, 25 + 3 * std::sin(time_ * 8), kBad), ui.sign(Sign::Fang, {cx, 30}, 14, kInk);
    else ui.text({cx, 34}, whole(left), {44 + 6 * beat, close ? glm::mix(kBone, kBad, .6f + .4f * beat) : kBone, kNarrow, 0, 1});
  }
  if (world.roundsToWin() > 0) ui.text({cx, 71}, "ROUND " + std::to_string(world.round()), {16, glm::mix(kDim, kBone, .5f), kNarrow, .16f, 1});
  if (hunger_ >= 0) {
    const float in = ease(hunger_ / .4f), out = 1 - smooth((hunger_ - 3.f) / .8f), y = 142;
    ui.rule({cx, y - 26}, 420 * in, with(kBad, .9f * out)), ui.rule({cx, y + 42}, 420 * in, with(kBad, .9f * out));
    ui.text({cx, y}, "THE HUNGER", {38, with(kBad, in * out), kTitle, .10f, 1, 1, .2f});
    ui.text({cx, y + 27}, "It takes you both. Finish this.", {17, with(kBone, in * out), kNarrow, .05f, 1});
  }
}

// The camera shows both fighters before the first round.
void Hud::opening(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float t = 1 + world.phaseTime() / World::kOpening;               // 0..1
  const float bars = 92 * (1 - smooth((t - .86f) / .14f));
  ui.rect({{0, 0}, {ui.room.x, bars}}, {0, 0, 0, 1}), ui.rect({{0, ui.room.y - bars}, {ui.room.x, bars}}, {0, 0, 0, 1});
  ui.shade({{0, ui.room.y - bars - 260}, {ui.room.x, 260}}, {0, 0, 0, 0}, {0, 0, 0, .66f * bars / 92}, {0, 1});
  const auto shown = [&](float from, float to) { return smooth((t - from) / .07f) * smooth((to - t) / .06f); };
  ui.alpha = shown(.03f, .40f);
  ui.text({ui.room.x / 2, 46}, upper(content.arena.title), {30, kBone, kTitle, .24f, 1, 0});
  for (const int side : {1, 0}) {
    const Fighter& f = world.fighters()[size_t(side ? 1 - player : player)];
    const RosterEntry& r = roster.of(f.self);
    const float from = side ? .10f : .52f, a = shown(from, from + .34f), x = side ? ui.room.x - 96 : 96, slide = (1 - ease((t - from) / .12f)) * 50 * (side ? 1.f : -1.f), y = ui.room.y - 206;
    ui.alpha = a;
    ui.text({x + slide, y - 58}, upper(side ? mode.opponent : "You"), {20, side ? kFoe : kOwn, kNarrow, .28f, side ? 2 : 0});
    ui.text({x + slide, y}, upper(content.defs[size_t(f.self)].name), {80, kBone, kTitle, .04f, side ? 2 : 0, 1, .28f});
    ui.line({x, y + 48}, (side ? -480.f : 480.f) * ease((t - from) / .2f), side ? kFoe : kOwn, 2);
    ui.text({x + slide, y + 72}, upper(r.title), {20, kDim, kNarrow, .22f, side ? 2 : 0});
  }
  ui.alpha = 1;
  if (!mode.online && t > .06f && t < .85f) hints(ui, {ui.room.x - 40, ui.room.y - 40}, {{"Space", "Skip"}});
  if (const float dark = 1 - smooth(t / .10f); dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}

// The winner, from close by, and the score.
void Hud::ending(Ui& ui, const Content& content, const World& world, int player, const HudMode& mode) const {
  const Fighter& f = world.fighters()[size_t(mode.victor)];
  const bool own = mode.victor == player;
  const glm::vec4 c = own ? kGlow : glm::vec4(.92f, .42f, .32f, 1);
  const float t = world.phaseTime() - kEnding, cx = ui.room.x / 2, y = ui.room.y - 236, in = ease((t - .15f) / .45f), then = smooth((t - .55f) / .35f);
  ui.rect({{0, 0}, {ui.room.x, 92}}, {0, 0, 0, 1}), ui.rect({{0, ui.room.y - 92}, {ui.room.x, 92}}, {0, 0, 0, 1});
  ui.shade({{0, ui.room.y - 432}, {ui.room.x, 340}}, {0, 0, 0, 0}, {0, 0, 0, .80f}, {0, 1});
  ui.alpha = in;
  ui.text({cx, y}, own ? "VICTORY" : "DEVOURED", {132 + 50 * (1 - in), c, kTitle, .10f + .012f * std::max(0.f, t), 1, 1, .35f});
  ui.alpha = then;
  ui.rule({cx, y + 68}, 720 * then, c, 1.5f);
  const int need = world.roundsToWin(), team = world.fighters()[size_t(player)].team;
  const std::string name = upper(content.defs[size_t(f.self)].name);
  ui.text({cx, y + 98}, own ? name : name + " TAKES THE DUEL", {22, kBone, kNarrow, .24f, 1});
  const float size = std::min(11.f, 110.f / float(std::max(1, need)));
  teeth(ui, {cx - 30, ui.room.y - 46}, world.score(team), need, kOwn, -1, size), teeth(ui, {cx + 30, ui.room.y - 46}, world.score(1 - team), need, kFoe, 1, size);
  ui.rect({{cx - 5, ui.room.y - 47}, {10, 2}}, kDim);
  if (mode.online) ui.text({ui.room.x - 40, ui.room.y - 46}, "Back to the lobby in a moment", {17, kDim, kNarrow, .05f, 2});
  else hints(ui, {ui.room.x - 40, ui.room.y - 40}, {{"Space", "Continue"}});
  ui.alpha = 1;
  if (const float dark = 1 - smooth(t / .30f); dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}
void Hud::banners(Ui& ui, const World& world, int player) const {
  const float cx = ui.room.x / 2, y = ui.room.y * .27f;
  if (world.phase() == Phase::Countdown) {
    const float left = World::kCountdown - world.phaseTime();
    if (world.phaseTime() < 0) {                 // between two rounds
      const float in = ease((World::kBetween + world.phaseTime()) / .3f), out = smooth(-world.phaseTime() / .2f);
      const int now = world.round();
      const int need = world.roundsToWin(), mine = world.score(world.fighters()[size_t(player)].team), theirs = world.score(1 - world.fighters()[size_t(player)].team);
      ui.alpha = in * out;
      ui.text({cx, y}, "ROUND " + std::to_string(now), {82, kBone, kTitle, .10f + .10f * (1 - in), 1, 1, .25f});
      ui.rule({cx, y + 54}, 520 * in, kBrass, 1.5f);
      if (mine == need - 1 || theirs == need - 1) ui.text({cx, y + 80}, mine == theirs ? "The next one decides" : mine > theirs ? "One more and it is yours" : "One more and it is theirs", {20, kDim, kNarrow, .08f, 1});
      ui.alpha = 1;
      return;
    }
    const float unit = World::kCountdown / 3;
    const int n = std::clamp(int(std::ceil(left / unit)), 1, 3);
    const float into = 1 - (left / unit - float(n - 1));
    ui.sign(Sign::Fang, {cx, y + 8}, 120 + 24 * into, with(kInk, .34f * (1 - into)), 18);
    ui.text({cx, y}, std::to_string(n), {112 + 80 * std::max(0.f, 1 - into * 5), with(kBone, saturate((1 - into) * 4 + .15f)), kTitle, 0, 1, 1, .25f});
  } else if (fight_ > 0) {
    const float age = kStartWord - fight_, in = ease(age / .16f), out = saturate(fight_ * 3.4f);
    ui.alpha = out;
    ui.rule({cx, y - 62}, 900 * in, with(kGlow, .9f), 1.5f), ui.rule({cx, y + 62}, 900 * in, with(kGlow, .9f), 1.5f);
    ui.soft({{cx - 260, y - 30}, {520, 60}}, {0, 0, 0, .40f}, 50, 20);
    ui.text({cx, y}, "DEVOUR", {104 + 80 * (1 - in), kGlow, kTitle, .10f + .05f * age, 1, 1, .35f});
    ui.alpha = 1;
  }
  if (!bannerKind_ || world.matchOver()) return;            // the last one has an ending of its own
  const float after = banner_ - .25f, in = ease(after / .35f), out = smooth((World::kRoundOver - world.phaseTime()) / .3f);
  if (after <= 0) return;
  const glm::vec4 c = bannerKind_ == 1 ? kGlow : bannerKind_ == 2 ? glm::vec4(.92f, .42f, .32f, 1) : kBone;
  const float h = 168;
  ui.alpha = in * out;
  ui.shade({{0, y - h / 2}, {cx, h}}, with(kInk, 0), with(kInk, .86f), {1, 0}), ui.shade({{cx, y - h / 2}, {cx, h}}, with(kInk, .86f), with(kInk, 0), {1, 0});
  ui.rule({cx, y - h / 2}, ui.room.x * .8f * in, with(c, .9f), 1.5f), ui.rule({cx, y + h / 2}, ui.room.x * .8f * in, with(c, .9f), 1.5f);
  const std::string text = bannerKind_ == 1 ? "ROUND WON" : bannerKind_ == 2 ? "ROUND LOST" : "BOTH FELL";
  ui.text({cx, y - 16}, text, {80 + 46 * (1 - in), c, kTitle, .08f + .015f * after, 1, 1, .35f});
  const int team = world.fighters()[size_t(player)].team, need = world.roundsToWin();
  const float line = y + 52;
  if (need > 0) {
    const float size = std::min(11.f, 110.f / float(need));
    teeth(ui, {cx - 26, line}, world.score(team), need, kOwn, -1, size), teeth(ui, {cx + 26, line}, world.score(1 - team), need, kFoe, 1, size);
    ui.rect({{cx - 5, line - 1}, {10, 2}}, kDim);
  } else ui.text({cx, line}, std::to_string(world.score(team)) + " : " + std::to_string(world.score(1 - team)), {34, kBone, kNarrow, .04f, 1});
  ui.alpha = 1;
}

void Hud::draw(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  Ui ui(s, screen, uiScale(screen));
  const Fighter& me = world.fighters()[size_t(player)];
  if (world.phase() == Phase::Countdown && world.phaseTime() < 0 && world.round() == 1) { opening(ui, content, roster, world, player, mode); return; }
  if (mode.victor >= 0) { ending(ui, content, world, player, mode); return; }
  numbers(ui, camera, screen, mode);
  if (!world.matchOver()) abilities(ui, world, me, content.looks[size_t(me.def)], mode);
  const float cx = ui.room.x / 2;
  if (mode.versus) score(ui, content, roster, world, player, mode);
  else {
    ui.shade({{0, 0}, {ui.room.x, 110}}, {0, 0, 0, .5f}, {0, 0, 0, 0}, {0, 1});
    ui.text({cx, 32}, "TRAINING", {27, kBone, kTitle, .16f, 1});
    ui.rule({cx, 52}, 300, kBrass);
  }
  if (mode.online) ui.text({ui.room.x - 14, 18}, std::to_string(mode.ping) + " ms", {16, mode.ping < 90 ? kDim : mode.ping < 170 ? kBrass : kBad, kNarrow, .03f, 2});
  if (!mode.online && world.roundsToWin() == 0) hints(ui, {ui.room.x - 26, ui.room.y - 28}, {{"C", "Fighter"}, {"X", "Opponent"}, {"Tab", mode.versus ? "Dummy" : "Bot"}, {"H", mode.moves ? "Hide abilities" : "Abilities"}});
  else if (!mode.moves && world.round() <= 1) hints(ui, {ui.room.x - 26, ui.room.y - 28}, {{"H", "Abilities"}});
  if (mode.moves) {
    const RosterEntry& r = roster.of(me.self);
    const glm::vec2 at(26, 118);
    ui.layer();
    const std::vector<Box> rows = MoveList::layout(r, at, 390);
    MoveList::draw(ui, r, rows, -1, 0, true);
    hints(ui, {at.x + 100, rows.back().bottom() + 24}, {{"H", "Hide"}});
  }
  banners(ui, world, player);
  const auto note = [&](const std::string& line, float y) {
    const Letters l{21, kGlow, kNarrow, .05f, 1, 0};
    const float w = Ui::width(line, l) + 56;
    ui.rect({{cx - w / 2, y - 21}, {w, 42}}, with(kInk, .88f), 2);
    ui.rule({cx, y - 21}, w * .8f, kBrass);
    ui.text({cx, y}, line, l);
  };
  if (!mode.loading.empty()) note("Loading " + mode.loading, 122);
  if (mode.waiting > .4f) note("Waiting for " + mode.opponent, ui.room.y * .5f - 110);
}

void drawSoundOff(FrameScene& s, glm::vec2 screen) { Ui ui(s, screen, uiScale(screen)); ui.text({ui.room.x - 14, 38}, "Sound off (M)", {15, kDim, kNarrow, .03f, 2}); }
void drawStats(FrameScene& s, glm::vec2 screen, float ms, const std::string& device) {
  Ui ui(s, screen, uiScale(screen));
  char line[64];
  std::snprintf(line, sizeof line, "%.1f ms   %.0f fps", double(ms), ms > 0 ? 1000.0 / double(ms) : 0.0);
  ui.text({14, 18}, line, {18, kBone, kNarrow, .02f});
  float y = 38;
  for (size_t from = 0; from < device.size(); y += 19) {
    const size_t to = std::min(device.find('\n', from), device.size());
    y += ui.paragraph({14, y}, 240, device.substr(from, to - from), {14, kBone, kNarrow, .02f, 0, .9f}, 1.3f) - 18;
    from = to + 1;
  }
}
}
