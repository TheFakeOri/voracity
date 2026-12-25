#include "hud.h"
#include "content.h"
#include <cstdio>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kHint = 9.f, kNumberLife = .85f;
constexpr size_t kMaxNumbers = 24;
const glm::vec4 kPanel(.035f, .042f, .06f, .78f), kText(.93f, .95f, .98f, 1), kDim(.68f, .73f, .8f, 1), kGold(1.f, .8f, .42f, 1);
glm::vec4 faded(glm::vec4 c, float a) { c.a *= a; return c; }
void rect(FrameScene& s, glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius = 0) {
  UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius;
  s.rects.push_back(r);
}
std::string whole(float v) { char b[16]; std::snprintf(b, sizeof b, "%d", int(std::ceil(v - 1e-3f))); return b; }
}
float uiScale(glm::vec2 screen) { return std::clamp(std::pow(std::min(screen.x / 1600.f, screen.y / 900.f), .8f), .5f, 4.f); }

void label(FrameScene& s, glm::vec2 pos, float size, glm::vec4 color, const std::string& text, int align) {
  UiText t; t.pos = pos; t.size = size; t.color = color; t.text = text; t.align = align;
  s.texts.push_back(std::move(t));
}

void Hud::reset() { *this = {}; }
void Hud::damage(glm::vec3 pos, float amount, bool toPlayer, float side) {
  for (Number& n : numbers_)      // hits in quick succession add up instead of printing over each other
    if (!n.text && n.toPlayer == toPlayer && n.age < .3f && glm::length(n.pos - pos) < 1.2f) { n.amount += amount; n.pos = pos; n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  spread_ = (spread_ + 1) % 5;
  numbers_.push_back({pos, amount, (float(spread_) - 2) * .22f, 0, toPlayer, side});
}
void Hud::word(glm::vec3 pos, const char* text) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, 0, 0, 0, false, 0, text});
}
void Hud::roundWon(int winner, int player) { bannerKind_ = winner < 0 ? 3 : winner == player ? 1 : 2; banner_ = 0; }
void Hud::roundStarted() { fight_ = .8f; }
void Hud::update(float dt, const World& world, int player) {
  time_ += dt;
  hintTime_ += dt;
  banner_ += dt;
  if (world.phase() != Phase::RoundOver) bannerKind_ = 0;
  fight_ = std::max(0.f, fight_ - dt);
  for (Number& n : numbers_) n.age += dt;
  std::erase_if(numbers_, [](const Number& n) { return n.age >= kNumberLife; });
  const Fighter& f = world.fighters()[size_t(player)];
  flare_ = f.enraged && !wasEnraged_ ? 1.f : std::max(0.f, flare_ - dt * 1.6f);
  wasEnraged_ = f.enraged;
  for (int s = 0; s < SlotCount; ++s) {
    ready_[s] = std::max(0.f, ready_[s] - dt * 3);
    if (wasCooling_[s] > 0 && f.cooldown[s] <= 0 && s != Attack) ready_[s] = 1;
    wasCooling_[s] = f.cooldown[s];
  }
}

// Shown as they are, unlike the marks on the ground, which go through the camera's exposure.
glm::vec3 Hud::sideColor(bool own) { return own ? glm::vec3(.36f, .53f, .68f) : glm::vec3(.70f, .33f, .27f); }
glm::vec2 Hud::barRoom(glm::vec2 screen) { return glm::vec2(122, 37) * uiScale(screen); }
void Hud::bar(FrameScene& s, glm::vec2 at, glm::vec2 screen, bool own, const CharacterDef& def, const Fighter& f, const HealthView& view, const char* state) const {
  const glm::vec3 color = sideColor(own);
  const float maxHealth = def.health;
  const float k = uiScale(screen), w = std::round(112 * k), h = std::round(11 * k), b = std::max(1.f, std::round(2 * k));
  at = glm::round(at - glm::vec2(w / 2, h));
  const float ratio = saturate(f.health / std::max(1.f, maxHealth)), lost = std::min(ratio, f.wound / std::max(1.f, maxHealth));
  const float strip = def.rage.exists() ? std::round(4 * k) : 0.f;            // the rage meter in small
  rect(s, at - b, glm::vec2(w, h + (strip > 0 ? strip + b : 0)) + 2 * b, {.02f, .025f, .035f, .88f}, 3 * k);
  if (strip > 0 && f.rage > 0) rect(s, at + glm::vec2(0, h + b), {std::max(1.f, w * f.rage), strip}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1), k);
  for (int n = 0; n < f.bleeds; ++n) rect(s, at + glm::vec2(w + 5 * k + 9 * k * float(n), h / 2 - 3.5f * k), glm::vec2(7 * k), {.72f, .13f, .12f, 1}, 3.5f * k);
  if (view.chip > ratio) rect(s, at + glm::vec2(w * ratio, 0), {w * (view.chip - ratio), h}, {1.f, .9f, .72f, .95f}, 1);
  if (ratio > 0) {
    rect(s, at, {w * ratio, h}, glm::vec4(color, 1), 1.5f * k);
    rect(s, at, {w * ratio, h * .42f}, {1, 1, 1, .10f}, 1.5f * k);
    if (lost > .004f) rect(s, at + glm::vec2(w * (ratio - lost), 0), {w * lost, h}, {.10f, .06f, .07f, .62f}, k);   // delayed damage that will still take this much
  }
  for (float tick = 25; tick < maxHealth - 1; tick += 25)
    rect(s, at + glm::vec2(std::round(w * tick / maxHealth), h * .45f), {std::max(1.f, k), h * .55f}, {0, 0, 0, .55f});
  label(s, at + glm::vec2(w / 2, -19 * k), 15 * k, state ? kGold : kText, state ? state : def.name, 1);
}

// The painted meter: back, fill, frame, and a glow while it lasts. Without the pictures a plain bar does the job.
void Hud::rage(FrameScene& s, glm::vec2 bottom, float k, const Fighter& f, const CharacterLook& look) const {
  constexpr glm::vec4 kShown(.006f, .10f, .987f, .965f);     // the part of the pictures that isn't empty
  constexpr float kFrom = .24f, kTo = .935f;                // where the fill runs
  const float w = std::round(340 * k), full = w / (kShown.z - kShown.x), h = std::round(full / 4 * (kShown.w - kShown.y));
  const glm::vec2 pos(std::round(bottom.x - w / 2), std::round(bottom.y - h));
  const auto layer = [&](int icon, glm::vec4 color, float to) {
    if (icon < 0 || to <= kShown.x) return;
    UiRect r; r.icon = icon; r.color = color; r.part = kShown; r.part.z = std::min(kShown.z, to);
    r.pos = pos; r.size = {w * (r.part.z - kShown.x) / (kShown.z - kShown.x), h};
    s.rects.push_back(r);
  };
  const float beat = .5f + .5f * std::sin(time_ * 5.5f);
  if (look.meter.back < 0 || look.meter.fill < 0) {
    rect(s, pos + glm::vec2(w * .1f, h * .5f), {w * .8f, 14 * k}, kPanel, 5 * k);
    if (f.rage > 0) rect(s, pos + glm::vec2(w * .1f, h * .5f), {w * .8f * f.rage, 14 * k}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1), 5 * k);
    return;
  }
  layer(look.meter.back, glm::vec4(1), 1);
  const float tone = f.enraged ? .92f + .08f * beat : .62f;             // dull until it is full
  layer(look.meter.fill, glm::vec4(tone, tone, tone, 1), kFrom + (kTo - kFrom) * f.rage);
  layer(look.meter.frame, glm::vec4(1), 1);
  if (f.enraged || flare_ > 0) layer(look.meter.glow, glm::vec4(1, .92f, .85f, (f.enraged ? .16f + .08f * beat : 0.f) + .4f * flare_), 1);
}

void Hud::abilities(FrameScene& s, glm::vec2 screen, const World& world, const Fighter& f, const CharacterLook& look) const {
  const int* icons = look.icon;
  const float k = uiScale(screen), box = std::round(66 * k), gap = std::round(14 * k), b = std::round(2 * k);
  const CharacterDef& def = world.def(f.def);
  constexpr std::pair<int, const char*> kOrder[] = {{Attack, "Left click"}, {Skill, "1"}, {Skill2, "2"}, {Skill3, "3"}, {Dash, "Space"}, {Ult, "R"}};
  int shown = 0;
  for (const auto& o : kOrder) shown += def.abilities[o.first].exists();
  const float total = box * float(shown) + gap * float(shown - 1), top = screen.y - box - 34 * k;
  float x = std::round((screen.x - total) / 2);
  // Own health, large enough to read without looking for the bar over the head.
  const float hw = total + 70 * k, hh = std::round(16 * k), hy = std::round(top - hh - 14 * k), hx = std::round((screen.x - hw) / 2);
  const float ratio = saturate(f.health / std::max(1.f, def.health));
  const glm::vec4 fill = ratio < .28f ? glm::vec4(sideColor(false), 1) : glm::vec4(sideColor(true), 1);
  rect(s, {hx - b, hy - b}, {hw + 2 * b, hh + 2 * b}, kPanel, 5 * k);
  if (ratio > 0) { rect(s, {hx, hy}, {hw * ratio, hh}, fill, 3 * k); rect(s, {hx, hy}, {hw * ratio, hh * .4f}, {1, 1, 1, .15f}, 3 * k); }
  if (const float lost = std::min(ratio, f.wound / std::max(1.f, def.health)); lost > .003f)
    rect(s, {hx + hw * (ratio - lost), hy}, {hw * lost, hh}, {.10f, .06f, .07f, .62f}, 2 * k);      // delayed damage that will still take this much
  if (def.rage.exists()) rage(s, {screen.x / 2, hy - 4 * k}, k, f, look);
  label(s, {screen.x / 2, hy + hh / 2 - 8 * k}, 14 * k, kText, whole(f.health) + " / " + whole(def.health), 1);
  for (const auto& [slot, key] : kOrder) {
    if (!def.abilities[slot].exists()) continue;
    const bool other = slot == Attack && f.swapped, armed = slot == Ult && f.swapped;      // the attack box shows the weapon in hand
    const int i = other ? int(AltAttack) : slot;
    const bool locked = def.abilities[i].needsRage && !f.enraged && !armed;
    const bool cooling = f.cooldown[i] > 0 && !armed, casting = f.castSlot == i || armed;
    const glm::vec4 edge = casting || (def.abilities[i].needsRage && !locked && !cooling) ? kGold : cooling || locked ? glm::vec4(.24f, .27f, .33f, .9f) : glm::vec4(.55f, .62f, .72f, .95f);
    rect(s, {x - b, top - b}, glm::vec2(box + 2 * b), edge, 10 * k);
    rect(s, {x, top}, glm::vec2(box), {.06f, .072f, .1f, 1}, 8 * k);
    UiRect icon; icon.pos = {x + box * .14f, top + box * .14f}; icon.size = glm::vec2(box * .72f); icon.icon = icons[i];
    if (icon.icon >= 64) icon.pos = {x + box * .04f, top + box * .04f}, icon.size = glm::vec2(box * .92f);   // painted icons fill their box
    icon.color = f.act == Act::Dead ? glm::vec4(.35f, .37f, .42f, 1) : locked ? glm::vec4(.34f, .33f, .35f, 1) : cooling && slot != Attack ? glm::vec4(.5f, .53f, .6f, 1) : icon.icon >= 64 ? glm::vec4(1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f), 1);
    s.rects.push_back(icon);
    if (cooling) {
      UiRect wedge; wedge.pos = {x, top}; wedge.size = glm::vec2(box); wedge.color = {0, 0, 0, .62f}; wedge.radius = 8 * k;
      wedge.radial = saturate(f.cooldown[i] / std::max(.01f, def.abilities[i].cooldown));
      s.rects.push_back(wedge);
      if (f.cooldown[i] > .05f && def.abilities[i].cooldown >= 1.5f) {
        char left[16];
        if (f.cooldown[i] >= 1) std::snprintf(left, sizeof left, "%d", int(std::ceil(f.cooldown[i])));
        else std::snprintf(left, sizeof left, "%.1f", double(f.cooldown[i]));
        label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, left, 1);
      }
    }
    if (armed) label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, std::to_string(f.shots), 1);
    if (other) {        // one pip for every shot that is left
      const int most = def.abilities[Ult].effects.front().shots;
      const float w = (box - 4 * k) / float(std::max(1, most));
      for (int n = 0; n < most; ++n) rect(s, {x + 2 * k + w * float(n) + k, top + box - 9 * k}, {w - 2 * k, 5 * k}, n < f.shots ? kGold : glm::vec4(.2f, .22f, .27f, .9f), 2 * k);
    }
    if (const int most = def.abilities[i].shells; most > 0) {      // the shells in the gun, or how far the reload is
      const float w = (box - 4 * k) / float(most), y = top + box - 9 * k;
      const float loaded = f.reload > 0 ? 1 - saturate(f.reload / std::max(.01f, f.reloadFor)) : 0.f;
      for (int n = 0; n < most; ++n) {
        const glm::vec2 at(x + 2 * k + w * float(n) + k, y), size(w - 2 * k, 5 * k);
        rect(s, at, size, n < f.shells ? kGold : glm::vec4(.2f, .22f, .27f, .9f), 2 * k);
        if (const float part = saturate(loaded * float(most) - float(n)); n >= f.shells && part > .02f) rect(s, at, {size.x * part, size.y}, {.72f, .62f, .44f, 1}, 2 * k);
      }
    }
    if (locked && !cooling) label(s, {x + box / 2, top + box / 2 - 9 * k}, 15 * k, {.95f, .66f, .44f, 1}, "Rage", 1);
    if (ready_[i] > 0 && !locked) rect(s, {x, top}, glm::vec2(box), {1, 1, 1, .5f * ready_[i]}, 8 * k);
    label(s, {x + box / 2, top + box + 6 * k}, 15 * k, cooling && slot != Attack ? kDim : kText, key, 1);
    x += box + gap;
  }
  if (const HopDef& h = def.abilities[Dash].hop; f.castSlot == Dash && f.hops > 0) {
    char line[48];
    std::snprintf(line, sizeof line, "Hop %d   +%d%% speed", f.hops, int(std::lround(h.gain * float(f.hops) * 100)));
    label(s, {screen.x / 2, hy - 34 * k}, (20 + float(f.hops)) * k, {.66f, .86f, .62f, 1}, line, 1);
  }
}

void Hud::hint(FrameScene& s, glm::vec2 screen, const TextMeasure& measure, const CharacterDef& def, const HudMode& mode) const {
  if (hintTime_ > kHint) return;
  const float k = uiScale(screen), a = saturate((kHint - hintTime_) / .6f) * saturate(hintTime_ / .25f), size = 16 * k, line = 25 * k, pad = 16 * k;
  std::vector<std::pair<std::string, std::string>> rows{{"WASD", "Move"}, {"Mouse", "Aim"}, {"Left click", def.abilities[Attack].name}, {"1 or right click", def.abilities[Skill].name}};
  if (def.abilities[Skill2].exists()) rows.push_back({"2", def.abilities[Skill2].name});
  if (def.abilities[Skill3].exists()) rows.push_back({"3", def.abilities[Skill3].name});
  if (def.abilities[Ult].exists()) rows.push_back({"R", def.abilities[Ult].name + (def.abilities[Ult].needsRage ? " (at full rage)" : "")});
  rows.push_back({"Space", def.abilities[Dash].hop.window > 0 ? def.abilities[Dash].name + ", again on landing to hop" : def.abilities[Dash].name});
  if (!mode.online)
    for (const auto& r : {std::pair{"C / X", "Change character / opponent"}, std::pair{"Tab", mode.versus ? "Train on the dummy" : "Fight the bot"}, std::pair{"Backspace", "Restart"}})
      rows.push_back({r.first, r.second});
  rows.push_back({"Esc", mode.online ? "Menu" : "Menu, play online"});
  float left = 0, right = 0;
  for (const auto& r : rows) { left = std::max(left, measure(r.first, size).x); right = std::max(right, measure(r.second, size).x); }
  const glm::vec2 panel(left + right + 18 * k + 2 * pad, line * float(rows.size()) + 2 * pad - 6 * k);
  glm::vec2 pos(std::round(24 * k), std::round(screen.y - panel.y - 24 * k));
  if (pos.x + panel.x > screen.x / 2 - (def.abilities[Ult].exists() ? 275 : 155) * k) pos.y -= std::round(120 * k);   // narrow window: sit above the ability bar
  rect(s, pos, panel, faded(kPanel, a), 10 * k);
  float y = pos.y + pad;
  for (const auto& r : rows) {
    label(s, {pos.x + pad, y}, size, faded(kGold, a), r.first);
    label(s, {pos.x + pad + left + 18 * k, y}, size, faded(kText, a), r.second);
    y += line;
  }
}

void Hud::draw(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, const TextMeasure& measure, const World& world, int player, const HudMode& mode, const CharacterLook& look) const {
  const float k = uiScale(screen);
  const Fighter& me = world.fighters()[size_t(player)];
  for (const Number& n : numbers_) {
    glm::vec2 at;
    if (n.text) {
      if (camera.project(n.pos, screen, at)) label(s, at - glm::vec2(0, (20 + 40 * n.age / kNumberLife) * k), 24 * k, {.95f, .42f, .28f, saturate((1 - n.age / kNumberLife) * 2.5f)}, n.text, 1);
      continue;
    }
    const float t = n.age / kNumberLife, rise = 1 - (1 - t) * (1 - t);
    if (!camera.project(n.pos, screen, at)) continue;
    const float pop = 1 + .55f * std::max(0.f, 1 - n.age / .12f), size = (24 + std::min(n.amount, 30.f) * .5f) * k * pop;
    const float halfWidth = size * .3f * float(whole(n.amount).size());
    at += glm::vec2(n.side * (halfWidth + (68 + std::abs(n.drift) * 40 * (1 + t)) * k), (-4 - rise * 46) * k);   // beside the health bar, never over it
    const glm::vec4 c = n.toPlayer ? glm::vec4(1.f, .36f, .28f, 1) : glm::vec4(1.f, .92f, .62f, 1);
    label(s, at - glm::vec2(0, size / 2), size, faded(c, saturate((1 - t) * 2.5f)), whole(n.amount), 1);
  }
  abilities(s, screen, world, me, look);
  hint(s, screen, measure, world.def(me.def), mode);
  const float cx = screen.x / 2;
  // Score, or what this mode is for
  if (mode.versus) {
    const glm::vec2 size(190 * k, 52 * k), pos(std::round(cx - size.x / 2), std::round(14 * k));
    rect(s, pos, size, kPanel, 10 * k);
    rect(s, pos + glm::vec2(8 * k, size.y - 6 * k), {size.x / 2 - 12 * k, 3 * k}, glm::vec4(sideColor(true), .95f), k);
    rect(s, pos + glm::vec2(size.x / 2 + 4 * k, size.y - 6 * k), {size.x / 2 - 12 * k, 3 * k}, glm::vec4(sideColor(false), .95f), k);
    char a[16], b[16];
    std::snprintf(a, sizeof a, "%d", world.score(me.team)); std::snprintf(b, sizeof b, "%d", world.score(1 - me.team));
    label(s, {cx - 24 * k, pos.y + 8 * k}, 30 * k, kText, a, 2);
    label(s, {cx, pos.y + 8 * k}, 28 * k, kDim, ":", 1);
    label(s, {cx + 24 * k, pos.y + 8 * k}, 30 * k, kText, b, 0);
    label(s, {pos.x - 10 * k, pos.y + 14 * k}, 18 * k, kText, "You", 2);
    label(s, {pos.x + size.x + 10 * k, pos.y + 14 * k}, 18 * k, kText, mode.opponent, 0);
    if (world.roundsToWin() > 0) label(s, {cx, pos.y + size.y + 7 * k}, 14 * k, kDim, "First to " + std::to_string(world.roundsToWin()), 1);
    if (mode.online) {
      const glm::vec4 c = mode.ping < 90 ? kDim : mode.ping < 170 ? glm::vec4(.95f, .78f, .42f, 1) : glm::vec4(.95f, .45f, .35f, 1);
      label(s, {screen.x - 14 * k, 12 * k}, 14 * k, c, std::to_string(mode.ping) + " ms", 2);
    }
  } else {
    label(s, {cx, 16 * k}, 22 * k, kText, "Training", 1);
    label(s, {cx, 44 * k}, 15 * k, kDim, "Press Tab to fight the bot", 1);
  }
  // Countdown and banners
  if (world.phase() == Phase::Countdown) {
    const float left = std::max(0.f, World::kCountdown - world.phaseTime()), unit = World::kCountdown / 3;
    const int n = std::clamp(int(std::ceil(left / unit)), 1, 3);
    const float into = 1 - (left / unit - float(n - 1)), size = (92 + 60 * std::max(0.f, 1 - into * 5)) * k;
    label(s, {cx, screen.y * .27f - size / 2}, size, faded(kText, saturate((1 - into) * 4 + .15f)), std::to_string(n), 1);
  } else if (fight_ > 0) {
    const float age = .8f - fight_, size = (84 + 70 * std::max(0.f, 1 - age * 9)) * k;
    label(s, {cx, screen.y * .27f - size / 2}, size, faded(kGold, saturate(fight_ * 4)), "Fight", 1);
  }
  if (bannerKind_) {
    const float in = saturate(banner_ / .18f), size = (76 + 50 * (1 - in)) * k, h = 150 * k, y = screen.y * .27f - h / 2;
    rect(s, {0, y}, {screen.x, h}, {.02f, .025f, .04f, .62f * in});
    const glm::vec4 c = bannerKind_ == 1 ? kGold : bannerKind_ == 2 ? glm::vec4(1.f, .36f, .28f, 1) : kText;
    rect(s, {0, y}, {screen.x, 2 * k}, faded(c, .7f * in)); rect(s, {0, y + h - 2 * k}, {screen.x, 2 * k}, faded(c, .7f * in));
    label(s, {cx, y + 48 * k - size / 2 + 12 * k}, size, faded(c, in), world.matchOver() ? (bannerKind_ == 1 ? "Victory" : "Defeat") : bannerKind_ == 1 ? "You win" : bannerKind_ == 2 ? "You lose" : "Draw", 1);
    label(s, {cx, y + h - 38 * k}, 18 * k, faded(kDim, in), world.matchOver() ? "The match is over. Back to the lobby in a moment." : "Next round starts soon", 1);
  }
  if (mode.waiting > .4f) {
    const std::string line = "Waiting for " + mode.opponent;
    const glm::vec2 size(measure(line, 20 * k).x + 44 * k, 44 * k), pos(std::round(cx - size.x / 2), std::round(screen.y * .5f - 130 * k));
    rect(s, pos, size, kPanel, 10 * k);
    label(s, {cx, pos.y + 11 * k}, 20 * k, kGold, line, 1);
  }
}

void drawSoundOff(FrameScene& s, glm::vec2 screen) {
  const float k = uiScale(screen);
  label(s, {screen.x - 14 * k, 32 * k}, 14 * k, kDim, "Sound off (M)", 2);
}

void drawStats(FrameScene& s, glm::vec2 screen, float ms, const std::string& device) {
  const float k = uiScale(screen);
  char line[64];
  std::snprintf(line, sizeof line, "%.1f ms   %.0f fps", double(ms), ms > 0 ? 1000.0 / double(ms) : 0.0);
  label(s, {12 * k, 10 * k}, 16 * k, kText, line);
  label(s, {12 * k, 32 * k}, 14 * k, kDim, device);
}
}
