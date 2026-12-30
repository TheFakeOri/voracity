#include "sounds.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include "audio/audio.h"
// Sounds that no event tells about: what a fighter's state gives away, and the place they fight in. All of it compares this frame with the last one, so a rollback
// or a replay can't leave a sound out for good, and nothing here ever changes the fight.
namespace vor {
namespace {
enum Key : uint64_t { HeartKey = 32ull << 32, ShoreKey = 33ull << 32, HoldsKey = 34ull << 32, WaitsKey = 35ull << 32 };
constexpr float kLow = .3f;                 // with less than this share of its health left, the player hears their own heart
constexpr float kMends = 4;                 // health at once: less than that heals without a sound
constexpr float kLong = 5;                  // seconds: whatever took longer than that says when it is ready again
constexpr float kOthers = .62f;             // how loud these are for everybody else
constexpr float kRests = 7;                 // seconds until a wild creature can start up again
constexpr float kShore = 15;                // metres at which water can be heard
int number(uint32_t& state, int below) {    // the map has dice of its own, so that a script always sounds the same
  state = uint32_t(uint64_t(state) * 48271 % 2147483647);
  return int(state >> 8) % below;
}
}
void Sounds::survey(const World& w) {
  bodies_.assign(w.fighters().size(), {});
  shore_.clear(), brush_.clear(), slabs_.clear();
  longest_.fill(0), itemLongest_.fill(0);
  water_ = 0, stirs_ = 3, dice_ = 20261, ticked_ = -1;
  for (const PropDef& p : w.arena().props) {
    const auto is = [&](const char* what) { return p.model.find(what) != std::string::npos; };
    const glm::vec2 at(p.pos.x, p.pos.z);
    if (is("lilies") || is("reeds") || is("/boat")) shore_.push_back(at);
    if (is("fern_large") || is("grass_tall") || is("dry_grass") || is("shrub")) brush_.push_back(at);
    if (is("/bridge")) slabs_.push_back({at, std::abs(std::sin(glm::radians(p.yaw))) > .7f ? glm::vec2(1.35f, 1.5f) : glm::vec2(1.5f, 1.35f)});
  }
}
// What lies under a foot, on top of the step itself.
void Sounds::ground(const Fighter& f, glm::vec2 pos) {
  Play p; p.pos = pos, p.volume = f.id == me_ ? 1.f : kOthers;
  if (f.ground > 0 || f.power > 0) audio_.cue("ground", "planks", p);
  else if (std::any_of(slabs_.begin(), slabs_.end(), [&](const auto& s) { const glm::vec2 d = glm::abs(pos - s.first); return d.x < s.second.x && d.y < s.second.y; })) audio_.cue("ground", "bridge", p);
  else if (std::any_of(brush_.begin(), brush_.end(), [&](glm::vec2 b) { const glm::vec2 d = pos - b; return glm::dot(d, d) < .36f; })) audio_.cue("ground", "brush", p);
}
void Sounds::watch(const World& w, const Fighter& f, bool seen) {
  if (bodies_.size() < w.fighters().size()) bodies_.resize(w.fighters().size());
  Body& b = bodies_[size_t(f.id)];
  const Body was = b;
  const bool there = f.act != Act::Dead && f.bay == Bay::Out && w.phase() == Phase::Fighting;
  const float rests = std::max(0.f, was.rests - dt_), speed = glm::length(f.vel);
  b = {there, f.def, f.stunned, f.rooted, f.slowed, f.haste, f.boost, f.frail, f.shield, f.shielded, f.health, speed, rests};
  if (!there || !was.there || was.def != f.def || !seen || f.fly) return;
  Play p; p.pos = f.pos; p.volume = f.id == me_ ? 1.f : f.monster() ? kOthers * .6f : kOthers;
  const auto begins = [&](float now, float before, const char* what) { if (now > 0 && before <= 0) audio_.cue("state", what, p); };
  begins(f.stunned, was.stunned, "stunned");
  if (f.stunned <= 0) begins(f.rooted, was.rooted, "rooted"), begins(f.rooted > 0 ? 0 : f.slowed, was.slowed, "slowed");
  begins(f.haste, was.haste, "hasted"), begins(f.boost, was.boost, "boosted"), begins(f.frail, was.frail, "weakened");
  if (f.shield > was.shield + 3) audio_.cue("state", "shielded", p);
  if (f.id == me_ && f.shield <= 0 && was.shield > 0 && was.shielded <= .1f) audio_.cue("state", "unshielded", p);
  if (const float more = f.health - was.health; more >= kMends) { Play balm = p; balm.volume *= std::min(1.f, .6f + more / 60); audio_.cue("state", "mended", balm); }
  if (f.wild() && speed > .8f && was.speed <= .2f && rests <= 0) b.rests = kRests, audio_.cue("roused", w.def(f.def).id, p);
}
// Only the player: how badly off they are, and what they can use again.
void Sounds::own(const World& w) {
  const Fighter& f = w.fighters()[size_t(me_)];
  if (w.phase() != Phase::Fighting || f.act == Act::Dead) { longest_.fill(0), itemLongest_.fill(0), low_ = false; return; }
  Play flat; flat.placed = false;
  const float share = f.health / std::max(1.f, w.most(f));
  const bool low = share < (low_ ? kLow + .05f : kLow);
  if (low && !low_) audio_.cue("danger", "begins", flat);
  low_ = low;
  if (low && w.dread(f) <= 2) { Play heart = flat; heart.volume = .5f + .5f * std::clamp((kLow - share) / kLow, 0.f, 1.f), heart.pitch = .94f + .22f * std::clamp((kLow - share) / kLow, 0.f, 1.f); audio_.hold(HeartKey, "danger", "heart", heart); }
  if (f.bay != Bay::Out) return;
  const auto again = [&](float left, float& longest, const char* what) {
    if (left > 0) { longest = std::max(longest, left); return; }
    if (longest >= kLong) audio_.cue("ready", what, flat);
    longest = 0;
  };
  for (int s = Skill; s < kInputSlots; ++s) if (w.ability(f, s).exists() && w.owns(f, s)) again(w.wait(f, s), longest_[size_t(s)], s == Ult ? "ult" : "ability");
  for (size_t i = 0; i < std::size(f.itemWait); ++i) if (const ItemDef* d = w.item(f, int(i)); d && d->power.when == When::Key) again(f.itemWait[i], itemLongest_[i], "item");
}
// The place: water, what lives there at night, and the seconds before the shop closes.
void Sounds::place(const World& w, glm::vec2 ear, float dt) {
  glm::vec2 best{0}; float far = kShore;
  for (const glm::vec2 s : shore_) if (const float d = glm::distance(s, ear); d < far) far = d, best = s;
  const float want = far < kShore ? 1 - far / kShore : 0.f;
  if (water_ <= 0) shoreAt_ = best; else if (want > 0) shoreAt_ += (best - shoreAt_) * std::min(1.f, dt * 1.5f);      // it moves along with the listener instead of jumping
  water_ += std::clamp(want - water_, -dt, dt);
  if (water_ > 0) { Play p; p.pos = shoreAt_, p.volume = water_; audio_.hold(ShoreKey, "shore", w.arena().name, p); }
  if ((stirs_ -= dt) <= 0) {
    int n = 0;
    while (audio_.has("night", w.arena().name + " " + std::to_string(n + 1))) ++n;
    stirs_ = 9 + 1.2f * float(number(dice_, 10));
    if (n > 0) {
      int which = 1 + number(dice_, n);
      if (which == stirred_ && n > 1) which = 1 + which % n;
      stirred_ = which;
      const float a = .7854f * float(number(dice_, 8));
      Play p; p.pos = ear + glm::vec2(std::cos(a), std::sin(a)) * (9.f + float(number(dice_, 7)));
      audio_.cue("night", w.arena().name + " " + std::to_string(which), p);
    }
  }
  const Fighter& f = w.fighters()[size_t(me_)];
  const float left = w.phase() == Phase::Shop && w.shopTime() > 0 && !f.done ? w.shopTime() - w.phaseTime() : -1;
  const int now = left > 0 && left <= 5 ? int(left) : -1;
  if (now >= 0 && now != ticked_) { Play flat; flat.placed = false; audio_.cue("shop", "closing", flat); }
  ticked_ = now;
}
void Sounds::circle(const World& w, bool contested) {
  const Prize& z = w.prize();
  if (!z.kind) return;
  Play p; p.pos = w.arena().prize.pos;
  audio_.hold(WaitsKey, "prize", "waits", p);
  if (z.held <= 0 || !contested) return;
  p.pitch = 1 + .5f * std::min(1.f, z.held / Prize::kHold), p.volume = .6f + .4f * std::min(1.f, z.held / Prize::kHold);
  audio_.hold(HoldsKey, "prize", "held", p);
}
// Who is left, for whoever fights at somebody's side.
void Sounds::fell(const World& w, const Fighter& f) {
  const auto& all = w.fighters();
  const auto plays = [](const Fighter& x) { return !x.monster() && !x.fly && !x.twin; };
  const Fighter& own = all[size_t(me_)];
  if (!plays(f) || f.id == me_ || w.phase() != Phase::Fighting) return;
  int mates = 0, up = 0;
  for (const Fighter& x : all) if (plays(x) && x.team == own.team && x.id != me_) ++mates, up += x.act != Act::Dead && x.id != f.id;
  Play flat; flat.placed = false;
  if (f.team == own.team) audio_.cue("fallen", up == 0 && own.act != Act::Dead ? "alone" : "mate", flat);
  else if (mates > 0) audio_.cue("fallen", "foe", flat);
}
}
