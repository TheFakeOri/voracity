#include "hud.h"
#include "content.h"
#include "kit.h"
#include <cstdio>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kHint = 9.f, kNumberLife = .85f;
constexpr size_t kMaxNumbers = 24, kMaxNotes = 4;
constexpr float kCardTall = 737.f / 384.f, kPlayed = .3f;      // a card is this much taller than wide; seconds in which a played one goes
constexpr float kNoteLife = 2.6f, kNames = 5.5f;     // kNames: metres from which the name of a weapon on the ground can be read
const glm::vec4 kPanel(.035f, .042f, .06f, .78f), kText(.93f, .95f, .98f, 1), kDim(.68f, .73f, .8f, 1), kGold(1.f, .8f, .42f, 1);
glm::vec4 faded(glm::vec4 c, float a) { c.a *= a; return c; }
void rect(FrameScene& s, glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius = 0) {
  UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius;
  s.rects.push_back(r);
}
// The picture of a lasting effect, or a plain square in its place.
void mark(FrameScene& s, glm::vec2 pos, float size, int icon, bool good) {
  if (icon < 64) return rect(s, pos, glm::vec2(size), good ? glm::vec4(.36f, .50f, .32f, 1) : glm::vec4(.52f, .27f, .22f, 1), size * .2f);
  UiRect r; r.pos = pos; r.size = glm::vec2(size); r.icon = icon; r.color = glm::vec4(1);
  s.rects.push_back(r);
}
std::string whole(float v) { char b[16]; std::snprintf(b, sizeof b, "%d", int(std::ceil(v - 1e-3f))); return b; }
}
const char* rarityName(int r) { constexpr const char* kNamesOf[] = {"", "Common", "Rare", "Epic", "Mythic"}; return kNamesOf[std::clamp(r, 0, kRarities)]; }
glm::vec3 rarityColor(int r) {
  constexpr glm::vec3 kColors[] = {{.80f, .84f, .90f}, {.74f, .75f, .74f}, {.44f, .66f, .90f}, {.80f, .63f, .96f}, {.96f, .72f, .32f}};
  return kColors[std::clamp(r, 0, kRarities)];
}
float uiScale(glm::vec2 screen) { return std::clamp(std::pow(std::min(screen.x / 1600.f, screen.y / 900.f), .8f), .5f, 4.f); }

void label(FrameScene& s, glm::vec2 pos, float size, glm::vec4 color, const std::string& text, int align) {
  UiText t; t.pos = pos; t.size = size; t.color = color; t.text = text; t.align = align;
  s.texts.push_back(std::move(t));
}

void Hud::reset() { *this = {}; }
void Hud::damage(glm::vec3 pos, float amount, DamageType type, bool toPlayer, float side) {
  for (Number& n : numbers_)      // hits in quick succession add up instead of printing over each other
    if (!n.text && !n.gain && n.toPlayer == toPlayer && n.type == type && n.age < .3f && glm::length(n.pos - pos) < 1.2f) { n.amount += amount; n.pos = pos; n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  spread_ = (spread_ + 1) % 5;
  numbers_.push_back({pos, amount, (float(spread_) - 2) * .22f, 0, toPlayer, side, nullptr, 0, type});
}
void Hud::gain(glm::vec3 pos, float amount, bool shield) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, amount, 0, 0, false, -1, nullptr, shield ? 2 : 1});
}
void Hud::word(glm::vec3 pos, const char* text) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, 0, 0, 0, false, 0, text});
}
void Hud::note(const std::string& text, glm::vec3 color) {
  if (notes_.size() >= kMaxNotes) notes_.erase(notes_.begin());
  notes_.push_back({text, color});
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
  for (Note& n : notes_) n.age += dt;
  std::erase_if(notes_, [](const Note& n) { return n.age >= kNoteLife; });
  const Fighter& f = world.fighters()[size_t(player)];
  left_ = f.home.x < 0;
  flare_ = f.enraged && !wasEnraged_ ? 1.f : std::max(0.f, flare_ - dt * 1.6f);
  wasEnraged_ = f.enraged;
  turned_ = std::max(0.f, turned_ - dt);
  if (weapon_ != f.pick[Attack]) weapon_ = f.pick[Attack], turned_ = 1.3f;
  // The hand, sorted by what the cards are.
  for (Held& c : held_) c.age += dt;
  for (Held& c : played_) c.age += dt;
  std::erase_if(played_, [](const Held& c) { return c.age >= kPlayed; });
  std::vector<uint8_t> now = f.hand;
  for (size_t i = held_.size(); i-- > 0;) {
    const auto it = std::find(now.begin(), now.end(), held_[i].code);
    if (it != now.end()) { now.erase(it); continue; }
    if (f.act != Act::Dead) played_.push_back({held_[i].code, 0, held_[i].x});
    held_.erase(held_.begin() + std::ptrdiff_t(i));
  }
  for (const uint8_t c : now) held_.push_back({c});
  std::stable_sort(held_.begin(), held_.end(), [](const Held& a, const Held& b) { return a.code < b.code; });
  for (size_t i = 0; i < held_.size(); ++i) held_[i].x = held_[i].x < 0 ? float(i) : held_[i].x + (float(i) - held_[i].x) * damp(14, dt);
  for (int s = 0; s < SlotCount; ++s) {
    ready_[s] = std::max(0.f, ready_[s] - dt * 3);
    const float left = world.wait(f, s);
    if (wasCooling_[s] > 0 && left <= 0 && s != Attack) ready_[s] = 1;
    wasCooling_[s] = left;
  }
}

// Shown as they are, unlike the marks on the ground, which go through the camera's exposure.
glm::vec3 Hud::sideColor(bool own) { return own ? glm::vec3(.36f, .53f, .68f) : glm::vec3(.70f, .33f, .27f); }
glm::vec2 Hud::barRoom(glm::vec2 screen, const Fighter& f) { return glm::vec2(122, f.lasting.empty() ? 37 : 70) * uiScale(screen); }
void Hud::bar(FrameScene& s, glm::vec2 at, glm::vec2 screen, bool own, const World& world, const Content& content, const Fighter& f, const HealthView& view, const char* state) const {
  const CharacterDef& def = world.def(f.def);
  const glm::vec3 color = sideColor(own);
  const float maxHealth = def.health;
  const bool creature = f.brain == Brain::Creature;
  const float k = uiScale(screen), w = std::round((creature && !def.summon.boss ? 78 : 112) * k), h = std::round((creature ? 7 : 11) * k), b = std::max(1.f, std::round(2 * k));
  at = glm::round(at - glm::vec2(w / 2, h));
  const float ratio = saturate(f.health / std::max(1.f, maxHealth)), lost = std::min(ratio, f.wound / std::max(1.f, maxHealth));
  const float strip = def.rage.exists() ? std::round(4 * k) : 0.f;            // the rage meter in small
  rect(s, at - b, glm::vec2(w, h + (strip > 0 ? strip + b : 0)) + 2 * b, {.02f, .025f, .035f, .88f}, 3 * k);
  if (strip > 0 && f.rage > 0) rect(s, at + glm::vec2(0, h + b), {std::max(1.f, w * f.rage), strip}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1), k);
  if (view.chip > ratio) rect(s, at + glm::vec2(w * ratio, 0), {w * (view.chip - ratio), h}, {1.f, .9f, .72f, .95f}, 1);
  if (ratio > 0) {
    rect(s, at, {w * ratio, h}, glm::vec4(color, 1), 1.5f * k);
    rect(s, at, {w * ratio, h * .42f}, {1, 1, 1, .10f}, 1.5f * k);
    if (lost > .004f) rect(s, at + glm::vec2(w * (ratio - lost), 0), {w * lost, h}, {.10f, .06f, .07f, .62f}, k);   // delayed damage that will still take this much
  }
  if (f.shield > 0) rect(s, at - glm::vec2(0, b), {w * saturate(f.shield / maxHealth), std::round(4 * k)}, {.74f, .84f, .92f, 1}, k);
  for (float tick = 25; !creature && tick < maxHealth - 1; tick += 25)
    rect(s, at + glm::vec2(std::round(w * tick / maxHealth), h * .45f), {std::max(1.f, k), h * .55f}, {0, 0, 0, .55f});
  const float size = (creature ? 12 : 15) * k;
  label(s, at + glm::vec2(w / 2, -size - 4 * k), size, state ? kGold : creature ? kDim : kText, state ? state : def.name, 1);
  // What is on them: an icon each, with the number of stacks and, below it, the time that is left.
  const float tile = std::round((creature ? 18 : 24) * k), gap = std::round(5 * k), digits = std::round(tile * .55f);
  const auto wide = [&](const Status& each) { return tile + (world.lasting(each.kind).most > 1 ? digits * (each.stacks > 9 ? 2.f : 1.f) + 2 * k : 0.f); };
  float total = -gap;
  for (const Status& each : f.lasting) total += wide(each) + gap;
  glm::vec2 pos = glm::round(at + glm::vec2((w - total) / 2, -size - 8 * k - tile - 4 * k));
  for (const Status& each : f.lasting) {
    const LastingDef& kind = world.lasting(each.kind);
    const float room = wide(each);
    rect(s, pos - b, {room + 2 * b, tile + 4 * k + 2 * b}, {.02f, .025f, .035f, .80f}, 5 * k);
    mark(s, pos, tile, content.lasting[size_t(each.kind)], kind.good);
    rect(s, pos + glm::vec2(0, tile + k), {room * saturate(each.left / std::max(.01f, each.lasts)), 3 * k}, kind.good ? glm::vec4(.60f, .76f, .54f, 1) : glm::vec4(.86f, .62f, .46f, 1), k);
    if (kind.most > 1) label(s, pos + glm::vec2(tile + (room - tile) / 2, tile * .5f - 9.5f * k), 18 * k, kText, std::to_string(each.stacks), 1);
    pos.x += room + gap;
  }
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

// The choices of a slot in a row, the one in hand in the middle of it all.
void Hud::choices(FrameScene& s, glm::vec2 bottom, float k, const World& world, const Fighter& f, const CharacterLook& look, int slot, float alpha) const {
  const CharacterDef& def = world.def(f.def);
  const int now = world.choice(f, slot);
  std::vector<int> there;                    // what has yet to be found isn't offered
  for (int i = 0; i < def.choices(slot); ++i) if (world.owns(f, slot, i)) there.push_back(i);
  const int n = int(there.size());
  if (n == 0) {
    const float w = 300 * k;
    rect(s, {std::round(bottom.x - w / 2), std::round(bottom.y - 34 * k)}, {w, 30 * k}, faded(kPanel, alpha), 8 * k);
    label(s, {bottom.x, bottom.y - 28 * k}, 15 * k, faded(kText, alpha), "Nothing here yet. Look for chests", 1);
    return;
  }
  const float box = std::round(46 * k), gap = std::round(6 * k), pad = std::round(8 * k), total = box * float(n) + gap * float(n - 1);
  const glm::vec2 pos(std::round(bottom.x - total / 2), std::round(bottom.y - box - pad - 24 * k));
  rect(s, pos - pad, {total + 2 * pad, box + 2 * pad + 22 * k}, faded(kPanel, alpha), 8 * k);
  for (int nth = 0; nth < n; ++nth) {
    const int i = there[size_t(nth)], have = def.ability(slot, i).found > 0 ? f.bag[slot][i] : 0;
    const glm::vec2 at = pos + glm::vec2((box + gap) * float(nth), 0);
    if (i == now) rect(s, at - 2 * k, glm::vec2(box + 4 * k), faded(kGold, alpha), 7 * k);
    rect(s, at, glm::vec2(box), {.06f, .072f, .1f, alpha}, 6 * k);
    UiRect icon; icon.icon = look.iconOf(slot, i); icon.pos = at + 2 * k; icon.size = glm::vec2(box - 4 * k);
    const float tone = i == now ? 1.f : .62f;
    icon.color = icon.icon >= 64 ? glm::vec4(tone, tone, tone, alpha) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f) * tone, alpha);
    s.rects.push_back(icon);
    if (have > 0 && slot == Attack) rect(s, at + glm::vec2(3 * k, box - 7 * k), {box - 6 * k, 4 * k}, glm::vec4(rarityColor(have), alpha), 2 * k);
    else if (have > 0) label(s, at + glm::vec2(box - 4 * k, box - 20 * k), 15 * k, faded(kText, alpha), "x" + std::to_string(have), 2);
  }
  const int rarity = slot == Attack && def.ability(slot, now).found > 0 ? f.bag[slot][now] : 0;
  std::string name = def.ability(slot, now).name;
  if (rarity > 0) {
    const int more = int(std::lround((world.strength(f, slot, now) - 1) * 100));
    name = std::string(rarityName(rarity)) + " " + name + (more > 0 ? "   +" + std::to_string(more) + "% damage" : "");
  }
  label(s, {bottom.x, pos.y + box + 5 * k}, 15 * k, rarity > 0 ? glm::vec4(rarityColor(rarity), alpha) : faded(kText, alpha), name, 1);
}

// What works for or against the player at the moment.
void Hud::state(FrameScene& s, glm::vec2 left, float k, const TextMeasure& measure, const World& world, const Content& content, const Fighter& f) const {
  const glm::vec4 good(.66f, .82f, .60f, 1), bad(.93f, .56f, .44f, 1), plain(.80f, .85f, .92f, 1);
  struct Chip { std::string text; glm::vec4 color; int icon = -1; };
  std::vector<Chip> list;
  for (const Status& each : f.lasting) {
    const LastingDef& kind = world.lasting(each.kind);
    list.push_back({kind.name + (kind.most > 1 ? " x" + std::to_string(each.stacks) : "") + "  " + whole(each.left) + " s", kind.good ? good : bad, content.lasting[size_t(each.kind)]});
  }
  if (f.supply > 0) list.push_back({std::string(f.material == 2 ? "Steel" : "Stone") + " x" + std::to_string(f.supply), plain});
  if (f.shield > 0) list.push_back({"Shield " + whole(f.shield), plain});
  if (f.hasted <= 0 && f.ground > 0) list.push_back({"Faster", good, content.lasting[Haste]});
  if (f.boosted <= 0 && f.power > 0) list.push_back({"Stronger", good, content.lasting[Boost]});
  if (f.quick > 0) list.push_back({"Quicker cooldowns", good});
  if (f.hearing > 0) list.push_back({"Listening  " + whole(f.hearing) + " s", good, content.listening});
  if (f.cover) list.push_back({"Hidden", good});
  if (f.slowed <= 0 && f.mud > 0) list.push_back({"Slowed", bad, content.lasting[Slow]});
  for (const auto& [text, color, icon] : list) {
    const float room = icon >= 64 ? 22 * k : 0;
    const glm::vec2 size(measure(text, 14 * k).x + 16 * k + room, 24 * k);
    rect(s, left, size, kPanel, 6 * k);
    if (room > 0) mark(s, left + glm::vec2(3 * k, 2 * k), 20 * k, icon, true);
    label(s, left + glm::vec2(room + 8 * k, 4.5f * k), 14 * k, color, text);
    left.x += size.x + 6 * k;
  }
}

void Hud::abilities(FrameScene& s, glm::vec2 screen, const World& world, const Fighter& f, const Content& content, const HudMode& mode, const TextMeasure& measure) const {
  const CharacterLook& look = content.looks[size_t(f.def)];
  const float k = uiScale(screen), box = std::round(66 * k), gap = std::round(14 * k), b = std::round(2 * k);
  const CharacterDef& def = world.def(f.def);
  constexpr int kGrowing = -1;               // the box for shots that can be made to grow
  constexpr std::pair<int, const char*> kOrder[] = {{Attack, "Left click"}, {kGrowing, "Right click"}, {Skill, "1"}, {Skill2, "2"}, {Skill3, "3"}, {Dash, "Space"}, {Ult, "R"}};
  int shown = 0;
  for (const auto& o : kOrder) shown += o.first == kGrowing ? def.grow.exists() : def.abilities[o.first].exists();
  const float total = box * float(shown) + gap * float(shown - 1), top = screen.y - box - 34 * k;
  float x = std::round((screen.x - total) / 2);
  bool named = false;                       // abilities that change need their name above them
  for (int i = 0; i < kInputSlots; ++i) named |= (i != Attack && def.choices(i) > 1) || def.finds.exists();
  // Own health, large enough to read without looking for the bar over the head.
  const float hw = total + 70 * k, hh = std::round(16 * k), hy = std::round(top - hh - (named ? 21 : 14) * k), hx = std::round((screen.x - hw) / 2);
  const float ratio = saturate(f.health / std::max(1.f, def.health));
  const glm::vec4 fill = ratio < .28f ? glm::vec4(sideColor(false), 1) : glm::vec4(sideColor(true), 1);
  rect(s, {hx - b, hy - b}, {hw + 2 * b, hh + 2 * b}, kPanel, 5 * k);
  if (ratio > 0) { rect(s, {hx, hy}, {hw * ratio, hh}, fill, 3 * k); rect(s, {hx, hy}, {hw * ratio, hh * .4f}, {1, 1, 1, .15f}, 3 * k); }
  if (const float lost = std::min(ratio, f.wound / std::max(1.f, def.health)); lost > .003f)
    rect(s, {hx + hw * (ratio - lost), hy}, {hw * lost, hh}, {.10f, .06f, .07f, .62f}, 2 * k);      // delayed damage that will still take this much
  if (f.shield > 0) rect(s, {hx, hy - 2 * k}, {hw * saturate(f.shield / std::max(1.f, def.health)), 5 * k}, {.74f, .84f, .92f, 1}, 2 * k);
  if (def.rage.exists()) rage(s, {screen.x / 2, hy - 4 * k}, k, f, look);
  if (f.form > 0) {         // how long it stays in this form
    const float most = std::max(f.form, world.def(f.self).abilities[Ult].effects.front().lasts);
    rect(s, {hx - b, hy - 12 * k}, {hw + 2 * b, 6 * k}, kPanel, 3 * k);
    rect(s, {hx, hy - 11 * k}, {hw * f.form / most, 4 * k}, kGold, 2 * k);
  }
  state(s, {hx, hy - (def.rage.exists() ? 112 : 40) * k}, k, measure, world, content, f);     // above the rage meter
  float up = hy - 74 * k;                          // the newest find is the lowest
  if ((mode.held >= 0 && !def.deck.exists()) || turned_ > 0) up -= 92 * k;
  for (size_t n = notes_.size(); n-- > 0; up -= 24 * k) {
    const Note& note = notes_[n];
    const float alpha = saturate((kNoteLife - note.age) * 3) * saturate(note.age * 10), w = measure(note.text, 16 * k).x + 24 * k;
    rect(s, {std::round(screen.x / 2 - w / 2), up}, {w, 22 * k}, faded(kPanel, alpha), 6 * k);
    label(s, {screen.x / 2, up + 2.5f * k}, 16 * k, glm::vec4(note.color, alpha), note.text, 1);
  }
  if (def.deck.exists()) cards(s, screen, k, measure, world, f, look, mode);
  else if (mode.held >= 0) choices(s, {screen.x / 2, hy - 44 * k}, k, world, f, look, mode.held, 1);
  else if (turned_ > 0 && def.choices(Attack) > 1) choices(s, {screen.x / 2, hy - 44 * k}, k, world, f, look, Attack, saturate(turned_ * 4));
  label(s, {screen.x / 2, hy + hh / 2 - 8 * k}, 14 * k, kText, whole(f.health) + " / " + whole(def.health), 1);
  for (const auto& [slot, key] : kOrder) {
    if (slot == kGrowing) {
      if (!def.grow.exists()) continue;
      const bool flying = f.growing <= 0 && std::any_of(world.projectiles().begin(), world.projectiles().end(), [&](const Projectile& p) { return p.owner == f.id && p.slot == Attack && p.travelled > .9f; });   // now is the time
      rect(s, {x - b, top - b}, glm::vec2(box + 2 * b), flying ? kGold : f.growing > 0 ? glm::vec4(.24f, .27f, .33f, .9f) : glm::vec4(.55f, .62f, .72f, .95f), 10 * k);
      rect(s, {x, top}, glm::vec2(box), {.06f, .072f, .1f, 1}, 8 * k);
      UiRect icon; icon.pos = {x + box * .04f, top + box * .04f}, icon.size = glm::vec2(box * .92f), icon.icon = look.iconOf(Dash, def.choices(Dash) - 1);
      icon.color = f.growing > 0 ? glm::vec4(.5f, .53f, .6f, 1) : glm::vec4(1);
      s.rects.push_back(icon);
      if (f.growing > 0) {
        UiRect wedge; wedge.pos = {x, top}; wedge.size = glm::vec2(box); wedge.color = {0, 0, 0, .62f}; wedge.radius = 8 * k; wedge.radial = saturate(f.growing / def.grow.cooldown);
        s.rects.push_back(wedge);
        label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, whole(f.growing), 1);
      }
      label(s, {x + box / 2, top + box + 6 * k}, 15 * k, f.growing > 0 ? kDim : kText, key, 1);
      label(s, {x + box / 2, top - 18 * k}, 13 * k, kText, "Grow card", 1);
      x += box + gap;
      continue;
    }
    if (!def.abilities[slot].exists()) continue;
    const bool other = slot == Attack && f.swapped, armed = slot == Ult && f.swapped;      // the attack box shows the weapon in hand
    const int i = other ? int(AltAttack) : slot, pick = world.choice(f, i);
    const AbilityDef& a = def.ability(i, pick);
    const float left = world.wait(f, i);
    const bool locked = a.needsRage && !f.enraged && !armed;
    const bool empty = !world.owns(f, i, pick), sooner = left > 0 && !empty && world.sooner(f, i), lacking = !empty && !world.affords(f, i, pick);
    const int have = a.found > 0 && i < kInputSlots && pick < kCarried ? f.bag[i][pick] : 0, rarity = i == Attack ? have : 0;
    const bool cooling = left > 0 && !armed && !empty, casting = (f.castSlot == i && f.act != Act::Dead) || armed || mode.held == i;
    const glm::vec4 edge = casting || (a.needsRage && !locked && !cooling) || sooner ? kGold : rarity > 0 ? glm::vec4(rarityColor(rarity), 1) : cooling || locked || empty || lacking ? glm::vec4(.24f, .27f, .33f, .9f) : glm::vec4(.55f, .62f, .72f, .95f);
    rect(s, {x - b, top - b}, glm::vec2(box + 2 * b), edge, 10 * k);
    rect(s, {x, top}, glm::vec2(box), {.06f, .072f, .1f, 1}, 8 * k);
    UiRect icon; icon.pos = {x + box * .14f, top + box * .14f}; icon.size = glm::vec2(box * .72f); icon.icon = look.iconOf(i, pick);
    if (icon.icon >= 64) icon.pos = {x + box * .04f, top + box * .04f}, icon.size = glm::vec2(box * .92f);   // painted icons fill their box
    icon.color = f.act == Act::Dead ? glm::vec4(.35f, .37f, .42f, 1) : locked || empty || lacking ? glm::vec4(.30f, .30f, .33f, 1) : cooling && slot != Attack ? glm::vec4(.5f, .53f, .6f, 1) : icon.icon >= 64 ? glm::vec4(1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f), 1);
    s.rects.push_back(icon);
    if (cooling) {
      UiRect wedge; wedge.pos = {x, top}; wedge.size = glm::vec2(box); wedge.color = {0, 0, 0, .62f}; wedge.radius = 8 * k;
      wedge.radial = saturate(left / std::max(.01f, a.cooldown));
      s.rects.push_back(wedge);
      if (left > .05f && (a.cooldown >= 1.5f || left > 1.5f)) {
        char text[16];
        if (left >= 1) std::snprintf(text, sizeof text, "%d", int(std::ceil(left)));
        else std::snprintf(text, sizeof text, "%.1f", double(left));
        label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, text, 1);
      }
    }
    if (armed) label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, std::to_string(f.shots), 1);
    if (other) {        // one pip for every shot that is left
      const int most = def.abilities[Ult].effects.front().shots;
      const float w = (box - 4 * k) / float(std::max(1, most));
      for (int n = 0; n < most; ++n) rect(s, {x + 2 * k + w * float(n) + k, top + box - 9 * k}, {w - 2 * k, 5 * k}, n < f.shots ? kGold : glm::vec4(.2f, .22f, .27f, .9f), 2 * k);
    }
    if (const int most = a.shells; most > 0) {      // the shells in the gun, or how far the reload is
      const float w = (box - 4 * k) / float(most), y = top + box - 9 * k;
      const float loaded = f.reload > 0 ? 1 - saturate(f.reload / std::max(.01f, f.reloadFor)) : 0.f;
      if (most > 8) {                               // too many to count
        rect(s, {x + 3 * k, y}, {box - 6 * k, 5 * k}, {.2f, .22f, .27f, .9f}, 2 * k);
        rect(s, {x + 3 * k, y}, {(box - 6 * k) * (f.reload > 0 ? loaded : float(f.shells) / float(most)), 5 * k}, f.reload > 0 ? glm::vec4(.72f, .62f, .44f, 1) : kGold, 2 * k);
        label(s, {x + box - 4 * k, y - 18 * k}, 15 * k, kText, std::to_string(f.shells), 2);
      } else for (int n = 0; n < most; ++n) {
        const glm::vec2 at(x + 2 * k + w * float(n) + k, y), size(w - 2 * k, 5 * k);
        rect(s, at, size, n < f.shells ? kGold : glm::vec4(.2f, .22f, .27f, .9f), 2 * k);
        if (const float part = saturate(loaded * float(most) - float(n)); n >= f.shells && part > .02f) rect(s, at, {size.x * part, size.y}, {.72f, .62f, .44f, 1}, 2 * k);
      }
    }
    if (a.charges > 1) {                             // how many are saved up, and how far the next one is
      const float w = (box - 4 * k) / float(a.charges), y = top + box - 9 * k, next = 1 - saturate(f.cooldown[i] / std::max(.01f, a.cooldown));
      for (int n = 0; n < a.charges; ++n) {
        const bool there = float(n) < std::floor(f.stock[i] + .001f);
        rect(s, {x + 2 * k + w * float(n) + k, y}, {w - 2 * k, 5 * k}, there ? kGold : glm::vec4(.2f, .22f, .27f, .9f), 2 * k);
        if (!there && n == int(f.stock[i] + .001f) && next > .02f) rect(s, {x + 2 * k + w * float(n) + k, y}, {(w - 2 * k) * next, 5 * k}, {.72f, .62f, .44f, 1}, 2 * k);
      }
    }
    if (empty) label(s, {x + box / 2, top + box / 2 - 9 * k}, 15 * k, kDim, def.deck.exists() ? "No card" : "Empty", 1);
    else if (sooner) label(s, {x + box / 2, top + box - 18 * k}, 14 * k, kGold, "Sacrifice", 1);
    else if (have > 0 && i != Attack && !def.deck.exists()) label(s, {x + box - 5 * k, top + box - 23 * k}, 18 * k, cooling ? kDim : kText, "x" + std::to_string(have), 2);
    if (locked && !cooling) label(s, {x + box / 2, top + box / 2 - 9 * k}, 15 * k, {.95f, .66f, .44f, 1}, "Rage", 1);
    if (ready_[i] > 0 && !locked) rect(s, {x, top}, glm::vec2(box), {1, 1, 1, .5f * ready_[i]}, 8 * k);
    label(s, {x + box / 2, top + box + 6 * k}, 15 * k, cooling && slot != Attack ? kDim : kText, key, 1);
    if (slot < kInputSlots && def.choices(slot) > 1 && !empty && (slot != Attack || (def.finds.exists() && !other))) {        // which one it is, for cards at a glance and for choices as a reminder
      const std::string& name = a.name;
      const float size = 13 * k * std::min(1.f, (box + gap - 3 * k) / std::max(1.f, measure(name, 13 * k).x));
      label(s, {x + box / 2, top - 10.5f * k - size * .62f}, size, lacking ? kDim : rarity > 0 ? glm::vec4(rarityColor(rarity), 1) : kText, name, 1);
    }
    x += box + gap;
  }
  if (const HopDef& h = def.abilities[Dash].hop; f.castSlot == Dash && f.hops > 0) {
    char line[48];
    std::snprintf(line, sizeof line, "Hop %d   +%d%% speed", f.hops, int(std::lround(h.gain * float(f.hops) * 100)));
    label(s, {screen.x / 2, hy - 34 * k}, (20 + float(f.hops)) * k, {.66f, .86f, .62f, 1}, line, 1);
  }
}

// What has to be given up for a card, in words.
std::string Hud::price(const World& world, const std::vector<std::string>& asked) const {
  std::string text;
  for (size_t i = 0; i < asked.size(); ++i) {
    const std::string& a = asked[i];
    std::string what = a == "any" ? (i ? "another monster" : "any monster") : a == "trap" ? "one of your traps" : a == "card" ? "a card from your hand" : "";
    for (int d = 0; what.empty() && d < world.defCount(); ++d) if (world.def(d).id == a) what = world.def(d).name;
    if (what.empty()) what = "a " + a, what[2] = char(std::toupper(static_cast<unsigned char>(what[2])));       // a kind of monster
    text += (i == 0 ? "" : i + 1 == asked.size() ? " and " : ", ") + what;
  }
  return text;
}
float Hud::paragraph(FrameScene& s, glm::vec2 pos, float width, float size, glm::vec4 color, const std::string& text, const TextMeasure& measure) {
  std::string line;
  float y = pos.y;
  const auto out = [&] { if (!line.empty()) label(s, {pos.x, y}, size, color, line), y += size * 1.32f; line.clear(); };
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(' ', at), text.size());
    const std::string word = text.substr(at, end - at), longer = line.empty() ? word : line + " " + word;
    if (!line.empty() && measure(longer, size).x > width) out(), line = word; else line = longer;
    at = end + 1;
  }
  out();
  return y;
}
void Hud::card(FrameScene& s, glm::vec2 pos, float width, int picture, float tone, float alpha, glm::vec4 edge, float border) const {
  const glm::vec2 size(width, std::round(width * kCardTall));
  if (edge.a > 0) rect(s, pos - border, size + 2 * border, edge, width * .13f + border);
  if (picture < 64) return rect(s, pos, size, {.10f, .10f, .13f, alpha}, width * .1f);
  UiRect r; r.pos = pos; r.size = size; r.icon = picture; r.color = {tone, tone, tone, alpha};
  s.rects.push_back(r);
}

// The hand at the lower right with the deck beside it, new cards to choose from, and what the chosen card does while its key is held.
void Hud::cards(FrameScene& s, glm::vec2 screen, float k, const TextMeasure& measure, const World& world, const Fighter& f, const CharacterLook& look, const HudMode& mode) const {
  const CharacterDef& def = world.def(f.def);
  const DeckDef& deck = def.deck;
  constexpr const char* kKeys[] = {"", "1", "", "2", "3", "R"};
  const auto ability = [&](int code) -> const AbilityDef& { return def.ability(code / kCarried, code % kCarried); };
  const auto kind = [&](int code) { const int slot = code / kCarried; return slot == Skill ? glm::vec4(.62f, .45f, .22f, 1) : slot == Skill2 ? glm::vec4(.36f, .47f, .56f, 1) : slot == Skill3 ? glm::vec4(.66f, .33f, .18f, 1) : kGold; };
  const float w = std::round(64 * k), h = std::round(w * kCardTall), gap = std::round(5 * k), b = std::max(1.f, std::round(2 * k));
  const float top = std::round(screen.y - 34 * k - h), pileX = std::round(screen.x - 20 * k - w), left = pileX - 16 * k - (w + gap) * float(deck.hand) + gap;
  const float gone = f.act == Act::Dead ? .5f : 1.f;
  rect(s, {left - 8 * k, top - 8 * k}, {screen.x - 12 * k - left + 8 * k, h + 36 * k}, faded(kPanel, .62f), 10 * k);
  // The deck: as thick as what is left of it.
  for (int n = std::min(3, int(f.pile.size() + 5) / 6); n-- > 0;) card(s, {pileX + float(n) * 2 * k, top - float(n) * 2 * k}, w, look.back, .55f + .45f * float(n == 0), 1, {0, 0, 0, 0}, 0);
  if (f.pile.empty()) rect(s, {pileX, top}, {w, h}, {.10f, .11f, .14f, .8f}, 7 * k);
  const std::string count = std::to_string(f.pile.size());
  const float room = measure(count, 20 * k).x + 14 * k;
  rect(s, {pileX + (w - room) / 2, top + h * .5f - 13 * k}, {room, 26 * k}, {.02f, .025f, .035f, .82f}, 6 * k);
  label(s, {pileX + w / 2, top + h * .5f - 11 * k}, 20 * k, kText, count, 1);
  const bool full = int(f.hand.size()) >= deck.hand;
  rect(s, {pileX, top + h + 4 * k}, {w, 4 * k}, {.2f, .22f, .27f, .9f}, 2 * k);
  if (!full) rect(s, {pileX, top + h + 4 * k}, {w * saturate(1 - f.draw / std::max(.1f, deck.every)), 4 * k}, {.72f, .62f, .44f, 1}, 2 * k);
  label(s, {pileX + w / 2, top + h + 10 * k}, 13 * k, kDim, full ? "Hand full" : "Deck", 1);
  // The hand.
  for (int n = int(held_.size()); n < deck.hand; ++n) rect(s, {left + (w + gap) * float(n) + 3 * k, top + 3 * k}, {w - 6 * k, h - 6 * k}, {.16f, .18f, .22f, .35f}, 7 * k);
  bool shown[kInputSlots]{};
  int place = 0;
  for (const Held& c : held_) {
    const int slot = c.code / kCarried, pick = c.code % kCarried;
    const bool chosen = world.choice(f, slot) == pick && !shown[slot];
    if (chosen) shown[slot] = true;
    const float t = 1 - std::pow(1 - saturate(c.age / .38f), 3.f), wait = world.wait(f, slot);
    const bool able = world.affords(f, slot, pick);
    glm::vec2 pos(c.x < 0 ? pileX : left + (w + gap) * c.x, top - (chosen ? 9 * k : 0.f));
    pos.x = glm::mix(pileX, pos.x, t);
    const float turned = saturate(c.age / .22f), wide = std::max(.06f, std::abs(1 - 2 * turned));           // it turns over on its way
    const float tone = gone * (able ? 1.f : .42f) * (wait > 0 ? .62f : 1.f);
    const glm::vec4 edge = chosen ? (able && wait <= 0 ? kGold : glm::vec4(.55f, .58f, .64f, 1)) : kind(c.code) * glm::vec4(.75f, .75f, .75f, 1);
    if (turned < 1) card(s, {pos.x + w * (1 - wide) / 2, pos.y}, w * wide, turned < .5f ? look.back : look.cardOf(c.code), 1, 1, {0, 0, 0, 0}, 0);
    else card(s, pos, w, look.cardOf(c.code), tone, 1, edge, b);
    label(s, {pos.x + w / 2, top + h + 5 * k}, 15 * k, chosen && able && wait <= 0 ? kGold : kDim, kKeys[slot], 1);
    ++place;
  }
  for (const Held& c : played_) {
    const float t = c.age / kPlayed;
    card(s, {left + (w + gap) * std::max(0.f, c.x), top - 9 * k - 46 * k * t}, w, look.cardOf(c.code), 1, 1 - t, {0, 0, 0, 0}, 0);
  }
  // Above it: what the held key would play, or else the new cards.
  const float wide = screen.x - 12 * k - left + 8 * k, x = left - 8 * k, pad = 12 * k;
  float bottom = top - 26 * k;
  const auto about = [&](int code, bool boss) {
    const AbilityDef& a = ability(code);
    const std::vector<std::string>& asked = boss ? a.early : a.needs;
    const float inner = wide - 2 * pad, size = 15 * k;
    FrameScene sheet;                            // written once to see how tall it gets
    float y = 0;
    label(sheet, {0, y}, 19 * k, kText, a.name), y += 26 * k;
    if (!asked.empty()) {
      const bool there = boss ? world.pays(f, a.sooner) : world.affords(f, code / kCarried, code % kCarried);
      const std::string text = (boss ? "Before it is charged, sacrifice " : "Sacrifice ") + price(world, asked);
      y = paragraph(sheet, {0, y}, inner, 14 * k, there ? kGold : glm::vec4(.90f, .52f, .42f, 1), text, measure) + 2 * k;
    }
    if (!a.about.empty()) y = paragraph(sheet, {0, y}, inner, size, kDim, a.about, measure);
    const glm::vec2 at(x, std::round(bottom - y - 2 * pad + 6 * k));
    rect(s, at, {wide, y + 2 * pad - 6 * k}, faded(kPanel, .9f), 10 * k);
    for (UiText& t : sheet.texts) t.pos += at + glm::vec2(pad, pad - 2 * k), s.texts.push_back(std::move(t));
    bottom = at.y - 8 * k;
  };
  if (mode.held > Attack && mode.held < kInputSlots && mode.held != Dash && world.owns(f, mode.held)) {
    const int now = world.choice(f, mode.held);
    about(mode.held * kCarried + now, mode.held == Ult);
    if (mode.held != Ult) return;
    const int n = std::min(kCarried, def.choices(Ult));                    // the legends, one beside the other
    const float cw = std::round(std::min(92 * k, (wide - 2 * pad - gap * 2 * float(n - 1)) / float(n))), ch = std::round(cw * kCardTall), all = cw * float(n) + 2 * gap * float(n - 1);
    const glm::vec2 at(x + (wide - all) / 2, bottom - ch - pad);
    rect(s, {x, at.y - pad}, {wide, ch + 2 * pad}, faded(kPanel, .9f), 10 * k);
    for (int i = 0; i < n; ++i) {
      const bool can = world.wait(f, Ult) <= 0 || world.pays(f, def.ability(Ult, i).sooner);
      card(s, at + glm::vec2((cw + 2 * gap) * float(i), 0), cw, look.cardOf(Ult * kCarried + i), i == now ? 1.f : .55f, 1, i == now ? (can ? kGold : glm::vec4(.55f, .58f, .64f, 1)) : can ? glm::vec4(.62f, .45f, .22f, 1) : glm::vec4(0), b);
    }
    return;
  }
  if (!f.offered()) return;
  const int marked = f.offer[std::min<int>(f.marked, kOffered - 1)];
  if (mode.drafting && marked != kNoCard) about(marked, false);
  const float cw = std::round((mode.drafting ? 92 : 62) * k), ch = std::round(cw * kCardTall), all = cw * kOffered + 2 * gap * (kOffered - 1), headed = 46 * k;
  const glm::vec2 at(x + wide - all - pad, bottom - ch - pad);
  const float in = saturate((deck.decide - f.draft) / .3f);
  rect(s, {at.x - pad, at.y - headed}, {all + 2 * pad, ch + headed + pad}, faded(kPanel, .9f * in), 10 * k);
  label(s, {at.x + all / 2, at.y - headed + 6 * k}, 16 * k, faded(kText, in), "New card for the deck", 1);
  label(s, {at.x + all / 2, at.y - headed + 25 * k}, 13 * k, faded(kGold, in), mode.drafting ? "Wheel to choose, let go to take" : "Hold G to choose", 1);
  for (int i = 0; i < kOffered; ++i) {
    if (f.offer[i] == kNoCard) continue;
    const bool now = i == f.marked;
    card(s, at + glm::vec2((cw + 2 * gap) * float(i), 0), cw, look.cardOf(f.offer[i]), now ? 1.f : .6f, in, now ? faded(kGold, in) : faded(kind(f.offer[i]), .8f * in), b);
  }
  rect(s, {at.x, at.y + ch + 5 * k}, {all * saturate(f.draft / std::max(.1f, deck.decide)), 3 * k}, faded(kGold, .8f * in), k);
}

// A chest out of view gets a mark at the edge of the screen. The nearest few are enough, but the way to the one that was called is always shown.
void Hud::finds(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, float k, const TextMeasure& measure, const World& world, const Fighter& me, const Kit* kit, const Panel& help) const {
  if (!world.def(me.def).finds.exists() || me.act == Act::Dead) return;
  struct Mark { glm::vec2 pos; float far; int icon; bool called; };
  std::vector<Mark> marks;
  for (const Thing& t : world.things()) {
    if (t.def != me.def) continue;
    const float far = glm::distance(t.pos, me.pos);
    glm::vec2 at;
    if (t.rarity > 0 && far < kNames && t.age > .4f && (t.team == me.team || world.clearSight(me.pos, t.pos)) && camera.project(ground(t.pos, 1.05f), screen, at)) {
      const std::string& name = world.kind(t).name;
      const float w = measure(name, 14 * k).x + 14 * k, alpha = saturate((kNames - far) * 1.5f);
      if (help.covers(at, {w / 2, 10 * k})) continue;
      rect(s, glm::round(at - glm::vec2(w / 2, 10 * k)), {w, 20 * k}, faded(kPanel, alpha), 5 * k);
      label(s, at - glm::vec2(0, 8.5f * k), 14 * k, glm::vec4(rarityColor(t.rarity), alpha), name, 1);
    }
    if (world.opens(me, t)) marks.push_back({t.pos, far, kit && size_t(t.kind) < kit->things.size() ? kit->things[size_t(t.kind)].icon : -1, t.slot >= 0});
  }
  std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.called != b.called ? a.called : a.far < b.far; });
  const glm::vec2 low(44 * k, 100 * k), high(screen.x - 44 * k, screen.y - 212 * k), middle = (low + high) * .5f;
  int shown = 0;
  for (const Mark& m : marks) {
    glm::vec2 at;
    const bool seen = camera.project(ground(m.pos, .5f), screen, at);
    if (seen && at.x > 0 && at.y > 0 && at.x < screen.x && at.y < screen.y - 60 * k) continue;
    if (!m.called && ++shown > 3) continue;
    glm::vec2 way = seen ? at - middle : m.pos - me.pos;
    if (glm::length(way) < 1e-3f) continue;
    const float reach = std::min((high.x - middle.x) / std::max(1e-3f, std::abs(way.x)), (high.y - middle.y) / std::max(1e-3f, std::abs(way.y)));
    glm::vec2 pos = glm::round(middle + way * reach);
    const float box = std::round((m.called ? 46 : 36) * k), beat = m.called ? .75f + .25f * std::sin(time_ * 5) : .7f;
    if (help.covers(pos, glm::vec2(box / 2 + 22 * k))) pos.y = std::round(help.pos.y - box / 2 - 24 * k);      // above the list of controls, not in it
    rect(s, pos - box / 2 - 2 * k, glm::vec2(box + 4 * k), m.called ? faded(kGold, beat) : glm::vec4(.42f, .46f, .52f, .8f), 9 * k);
    rect(s, pos - box / 2, glm::vec2(box), {.06f, .072f, .1f, .92f}, 7 * k);
    if (m.icon >= 0) { UiRect icon; icon.icon = m.icon; icon.pos = pos - box / 2 + 2 * k; icon.size = glm::vec2(box - 4 * k); icon.color = glm::vec4(1, 1, 1, m.called ? 1.f : .85f); s.rects.push_back(icon); }
    label(s, pos + glm::vec2(0, box / 2 + 3 * k), 13 * k, m.called ? kGold : kDim, whole(m.far) + " m", 1);
  }
}

Hud::Panel Hud::hint(FrameScene& s, glm::vec2 screen, const TextMeasure& measure, const CharacterDef& def, const HudMode& mode) const {
  const float shown = def.choices(Attack) > 1 || def.deck.exists() ? kHint * 1.6f : kHint;      // more to read
  if (hintTime_ > shown || (def.deck.exists() && (mode.held >= 0 || mode.drafting))) return {};
  const float k = uiScale(screen), a = saturate((shown - hintTime_) / .6f) * saturate(hintTime_ / .25f), size = 16 * k, line = 25 * k, pad = 16 * k;
  std::vector<std::pair<std::string, std::string>> rows{{"WASD", "Move"}, {"Mouse", "Aim"}};
  const auto row = [&](int slot, const char* key) {
    const AbilityDef& ability = def.abilities[slot];
    if (!ability.exists()) return;
    const int more = def.choices(slot) - 1;
    if (more <= 0) rows.push_back({key, ability.name + (ability.found > 0 ? ", once you found some" : ability.needsRage ? " (at full rage)" : ability.onRelease ? ", let go to place it" : "")});
    else if (slot == Ult && def.deck.exists()) rows.push_back({std::string("Hold ") + key, "Legend: wheel to choose. Sooner if you sacrifice monsters"});
    else if (ability.found > 0 && def.deck.exists()) rows.push_back({std::string("Hold ") + key, std::string(slot == Skill ? "Monster" : slot == Skill2 ? "Trap" : "Spell") + " from your hand: wheel to choose, let go to use"});
    else if (slot != Attack && ability.found > 0) rows.push_back({std::string("Hold ") + key, "Items you found: wheel to choose, let go to use"});
    else if (slot != Attack) rows.push_back({std::string("Hold ") + key, ability.name + " and " + std::to_string(more) + " more: wheel to choose, let go to use"});
    else rows.push_back({key, ability.name}), rows.push_back({"Wheel or V", "Change weapon"});
  };
  if (def.finds.exists()) rows.push_back({"Chests", "Walk into them for weapons and items"});
  row(Attack, "Left click");
  if (def.grow.exists()) rows.push_back({"Right click", "Makes a flying card grow: it shoves, and you can climb it"});
  row(Skill, def.grow.exists() ? "1" : "1 or right click"); row(Skill2, "2"); row(Skill3, "3"); row(Ult, "R");
  rows.push_back({"Space", def.abilities[Dash].hop.window > 0 ? def.abilities[Dash].name + ", again on landing to hop" : def.grow.exists() ? def.abilities[Dash].name + ", or onto a floating card and off it" : def.abilities[Dash].name});
  if (def.deck.exists()) rows.push_back({"Hold G", "Choose a new card for your deck"});
  if (!mode.online)
    for (const auto& r : {std::pair{"C / X", "Change character / opponent"}, std::pair{"Tab", mode.versus ? "Train on the dummy" : "Fight the bot"}, std::pair{"Backspace", "Restart"}})
      rows.push_back({r.first, r.second});
  rows.push_back({"Esc", mode.online ? "Menu" : "Menu, play online"});
  float left = 0, right = 0;
  for (const auto& r : rows) { left = std::max(left, measure(r.first, size).x); right = std::max(right, measure(r.second, size).x); }
  const glm::vec2 panel(left + right + 18 * k + 2 * pad, line * float(rows.size()) + 2 * pad - 6 * k);
  glm::vec2 pos(std::round(24 * k), std::round(screen.y - panel.y - 24 * k));
  const float inset = pos.x;
  if (left_) pos.x = std::round(screen.x - panel.x - inset);       // on the side where the player doesn't stand at the start
  if (def.deck.exists() && left_) pos.y = std::round(64 * k);        // clear of the hand and what is shown above it
  else if (inset + panel.x > screen.x / 2 - (def.abilities[Ult].exists() ? 275 : 155) * k) pos.y -= std::round(120 * k);   // narrow window: sit above the ability bar
  rect(s, pos, panel, faded(kPanel, a), 10 * k);
  float y = pos.y + pad;
  for (const auto& r : rows) {
    label(s, {pos.x + pad, y}, size, faded(kGold, a), r.first);
    label(s, {pos.x + pad + left + 18 * k, y}, size, faded(kText, a), r.second);
    y += line;
  }
  return {pos, panel};
}

void Hud::draw(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, const TextMeasure& measure, const World& world, int player, const HudMode& mode, const Content& content) const {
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
    const bool magical = n.type == DamageType::Magical;
    const glm::vec4 c = n.gain == 1 ? glm::vec4(.62f, .90f, .55f, 1) : n.gain == 2 ? glm::vec4(.74f, .86f, .96f, 1) : n.toPlayer ? (magical ? glm::vec4(.80f, .36f, .72f, 1) : glm::vec4(1.f, .36f, .28f, 1))
                      : magical ? glm::vec4(.76f, .68f, .98f, 1) : glm::vec4(1.f, .92f, .62f, 1);
    label(s, at - glm::vec2(0, size / 2), size, faded(c, saturate((1 - t) * 2.5f)), (n.gain ? "+" : "") + whole(n.amount), 1);
  }
  const Panel help = hint(s, screen, measure, world.def(me.def), mode);
  finds(s, camera, screen, k, measure, world, me, content.kits[size_t(me.def)].get(), help);
  abilities(s, screen, world, me, content, mode, measure);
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
  if (!mode.loading.empty()) {
    const std::string line = "Loading " + mode.loading;
    const glm::vec2 size(measure(line, 18 * k).x + 36 * k, 38 * k), pos(std::round(cx - size.x / 2), std::round(92 * k));
    rect(s, pos, size, kPanel, 9 * k);
    label(s, {cx, pos.y + 9 * k}, 18 * k, kGold, line, 1);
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
