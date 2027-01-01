#include "ops.h"
#include <algorithm>
#include <cmath>
// A heavy clapper on a chain. Its owner has no blow: the arm pulls it around after the pointer, and how fast it is when it meets somebody is all that counts.
// Everything that makes it faster is a rule of its own here: an arm that stays ahead of it, a chain that gets shorter, and the speed of whoever holds it.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f, kTwoPi = 2 * kPi;
constexpr float kAhead = .85f, kBehind = 2.45f;       // radians from the clapper to the pointer: the arm pulls its hardest from here, and less and less from there on, until the pointer is right across
constexpr float kPay = 13, kHaul = 6.5f;               // metres per second that the chain is let out and hauled in
constexpr float kGain = .62f;                          // of what a shorter chain would add to its speed
constexpr float kPush = 34, kTight = 9;                // how a slack chain is thrown out again
constexpr float kTaut = .3f, kJerk = .8f;              // a chain that comes taut with more than this share of the speed going outwards leaves it only so much
constexpr float kTorn = 3;                             // farther out than the chain reaches: its owner has been moved somewhere else
constexpr float kSnag = .12f, kFree = .5f;             // seconds with something in the way of the chain until the arm can't pull any more, and until it comes back by itself
constexpr float kRolls = 10, kPick = 1.05f, kGone = .3f;      // once thrown: slows down by this much a second, and can be picked up this close, after so long
constexpr float kCatch = .5f;                          // of the speed it comes back with stays in it
constexpr float kSink = 42, kShort = 1.3f, kWinds = 9, kTug = 4.5f;      // on its way to where it will be stuck; the least chain to swing around it on; how much faster that gets every second; how fast it pulls in
constexpr float kLively = 1.5f;                        // slower than this it lies there, and hurts nobody
constexpr float kTolling = 1.25f;                      // how much harder the arm pulls during a Toll
constexpr float kGrind = .3f, kSplinter = .6f;         // between two blows against something built; what is left of the speed after going through a wall
void countDown(float& t) { t = std::max(0.f, t - World::kStep); if (t < kEps) t = 0; }
glm::vec2 across(glm::vec2 n) { return {n.y, -n.x}; }   // the way the angle grows
float cross(glm::vec2 a, glm::vec2 b) { return a.y * b.x - a.x * b.y; }      // above zero: b lies that way from a
// The effect of this kind, and the key it is on.
const Effect* effectOf(const CharacterDef& d, EffectKind kind, int* slot = nullptr) {
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < d.choices(s); ++i) for (const Effect& e : d.ability(s, i).effects) if (e.kind == kind) { if (slot) *slot = s; return &e; }
  return nullptr;
}
}  // namespace

void World::Ops::hang(Fighter& f) {
  const BellDef& b = w.def(f.def).bell;
  f.clapper = Clapper::Held, f.bobVel = {0, 0}, f.bobTime = f.caught = f.tolling = f.slung = 0, f.tolls = 0, f.rung.clear();
  f.rope = b.exists() ? b.reeled : 0;
  f.bob = f.hook = f.pos;
  if (b.exists()) f.bob += dirOf(f.facing) * (b.reeled * sweepCircle(w.ground(), f.pos, f.pos + dirOf(f.facing) * b.reeled, b.radius, false).t);
}

void World::Ops::endToll(Fighter& f, bool early) {
  if (f.tolling <= 0) return;
  f.tolling = 0;
  Event& e = emit(EventKind::TollOver, f, dirOf(f.facing), Slot::Ult);
  e.amount = float(f.tolls), e.pick = early;
}

// Stone stops it dead, or nearly. What breaks on the way costs it only some of its speed.
glm::vec2 World::Ops::clang(Fighter& f, glm::vec2 to) {
  const BellDef& b = w.def(f.def).bell;
  const float speed = glm::length(f.bobVel);
  if (speed < b.slow) {                          // it is dragged along the wall
    glm::vec2 at = f.bob;
    slide(w.ground(), at, to - at, b.radius, &f.bobVel, nullptr, false);
    return at;
  }
  const Effect& e = *w.clapper(f);
  for (int i = 0; i < 2; ++i) {
    const Sweep s = sweepCircle(w.ground(), f.bob, to, b.radius, false);
    if (!s.hit) return to;
    const glm::vec2 at = f.bob + (to - f.bob) * s.t, dir = norm(f.bobVel, {0, 1});
    if (glm::dot(s.normal, s.normal) > .5f && glm::dot(dir, s.normal) > -.25f) {      // it only brushes past
      glm::vec2 p = f.bob;
      slide(w.ground(), p, to - p, b.radius, &f.bobVel, nullptr, false);
      return p;
    }
    Event& ev = emit(EventKind::Clanged, f, dir, f.clapper == Clapper::Held ? Slot::Attack : Slot::Skill);
    ev.pos = at - s.normal * b.radius, ev.amount = speed, ev.fx = s.wall >= 0 ? nameOf(w.arena().walls[size_t(s.wall)].stuff) : "stone";
    Effect hit = e;
    hit.damage *= b.share(speed);
    if (f.act != Act::Dead) {
      if (s.wall >= 0) batterWall(s.wall, blowOf(hit, f.id, ev.slot), hit.damage, ev.pos, dir);
      else if (s.built >= 0 && size_t(s.built) < w.builtBy_.size())
        for (Thing& t : w.things_) if (t.id == w.builtBy_[size_t(s.built)] && t.team != f.team) { strike(t, f, hit.damage, at, dir); break; }
    }
    if (i == 0 && !sweepCircle(w.ground(), f.bob, to, b.radius, false).hit) { f.bobVel *= kSplinter; continue; }      // it gave in
    const glm::vec2 back = glm::dot(s.normal, s.normal) < .5f ? -f.bobVel : f.bobVel - s.normal * (2 * std::min(0.f, glm::dot(f.bobVel, s.normal)));
    f.bobVel = back * b.wall;
    endToll(f, true);
    return at + s.normal * .02f;
  }
  return to;
}

void World::Ops::ringAll(Fighter& f, glm::vec2 from, glm::vec2 to) {
  if (w.phase_ != Phase::Fighting || f.act == Act::Dead) return;
  const CharacterDef& d = w.def(f.def);
  const BellDef& b = d.bell;
  const float speed = glm::length(f.bobVel);
  if (speed < kLively) return;
  const bool held = f.clapper == Clapper::Held, home = f.clapper == Clapper::Home, full = !home && speed >= b.full - kEps;
  int slot = Slot::Attack;
  const Effect* of = held ? w.clapper(f) : home ? homing(f.def) : effectOf(d, EffectKind::Hurl, &slot);
  if (home) slot = Slot::Skill;
  if (!of) return;
  const glm::vec2 dir = norm(f.bobVel, {0, 1});
  const float share = home ? 1.f : b.share(speed);
  Effect e = *of;
  e.damage *= share, e.knockback *= share;
  e.fx += home ? "" : full ? "_full" : speed < b.slow ? "_graze" : "";
  bool met = false, weak = false;
  const auto louder = [&](Effect x) { x.damage *= home ? 1.f : w.louder(f); return x; };
  for (const Fighter& t : w.fighters_) {
    float& wait = f.rung[size_t(t.id)];
    float at = 0;
    if (wait > 0 || !canHit(f.team, t) || t.up() || t.aloft() || t.entering > 0 || !w.brushes(from, to, home ? std::max(b.radius, of->radius) : b.radius, t, at)) continue;
    wait = std::max(.2f, b.again / (1 + w.stats(f).rate));
    Effect mine = louder(e);
    if (held && speed >= b.slow) {
      tally(f);
      if (const int i = trick(f, Trick::Count); i >= 0 && f.itemTally[i] >= w.item(f, i)->trick.most) mine.damage *= 1 + w.item(f, i)->trick.amount;
    }
    hits.push_back({f.id, t.id, home || speed >= b.slow ? slot : -1, dir, std::move(mine)});      // no item asks about a touch
    met = true;
    if (full && f.tolling > 0) {
      ++f.tolls;
      Event& ev = emit(EventKind::Tolled, f, dir, Slot::Ult);
      ev.other = t.id, ev.pos = t.pos, ev.amount = float(f.tolls);
    } else {
      weak |= !home && !t.monster();
    }
  }
  const Effect blow = louder(e);
  if (f.grind <= 0)
    for (Thing& t : w.things_) {
      float at = 0;
      if (t.gone || t.team == f.team || w.kind(t).health <= 0 || !w.kind(t).walls.empty() || !sweepHits(from, to, b.radius, t.pos, w.kind(t).radius, at)) continue;
      if (strike(t, f, blow.damage, nearest(t, from), dir)) f.grind = kGrind, met = true;
    }
  brush(from, to, b.radius, blowOf(blow, f.id, slot), blow.damage);
  if (weak) endToll(f, true);
  if (met && !home) f.bobVel *= full && f.tolling > 0 ? b.holds : b.keeps;
}

void World::Ops::chain(Fighter& f, const Input& in) {
  const BellDef& b = w.def(f.def).bell;
  f.rung.resize(w.fighters_.size(), 0.f);
  for (float& t : f.rung) countDown(t);
  countDown(f.grind);
  if (f.act != Act::Dead && f.aloft()) return;   // it is wherever its owner is
  f.bobTime += kStep;
  const bool can = f.act != Act::Dead && f.stunned <= 0 && f.entering <= 0 && w.phase_ != Phase::Shop;
  if (f.tolling > 0 && w.phase_ == Phase::Fighting && f.tolling <= kStep + kEps) endToll(f, false);
  else if (w.phase_ == Phase::Fighting) countDown(f.tolling);
  const glm::vec2 from = f.bob;
  switch (f.clapper) {
    case Clapper::Held: {
      const glm::vec2 pace = f.vel + f.knock;    // of whoever holds it: the clapper is swung from there, and goes along
      glm::vec2 rel = f.bob - f.pos;
      float far = glm::length(rel);
      if (far > f.rope + kTorn) {
        f.bob = f.pos, f.bobVel = pace, f.rope = b.reeled, f.caught = 0;
        return;
      }
      const glm::vec2 n = norm(rel, dirOf(f.facing)), t = across(n);
      const bool snagged = w.blocked(f.pos, f.bob, .04f);
      if (snagged) f.caught += kStep; else f.caught = std::max(0.f, f.caught - 2 * kStep);
      if (f.caught > kFree) { f.clapper = Clapper::Home, f.bobTime = 0, f.caught = 0; return; }
      glm::vec2 v = f.bobVel - pace;
      if (const glm::vec2 look = in.aim - f.pos; can && f.caught < kSnag && glm::length(look) > .25f) {
        const float ahead = std::remainder(angleOf(look) - angleOf(n), kTwoPi), much = std::abs(ahead);
        const float pull = std::min(1.f, much / kAhead) * (much > kBehind ? (kPi - much) / (kPi - kBehind) : 1.f);
        v += t * ((ahead < 0 ? -pull : pull) * b.pull * (1 + .5f * w.stats(f).rate) * (f.tolling > 0 ? kTolling : 1.f) * kStep);
      }
      v -= v * std::min(1.f, b.drag * kStep);
      // A chain that gets shorter makes it faster. Let out again it flies straight on, until the chain is taut.
      const float goal = can && in.hold[Slot::Attack] ? b.reeled : b.chain, before = f.rope;
      f.rope = goal < f.rope ? std::max(goal, f.rope - kHaul * kStep) : std::min(goal, f.rope + kPay * kStep);
      if (f.rope < before && far > f.rope - .05f && before <= b.chain + kEps) v += t * (glm::dot(v, t) * kGain * (before / std::max(.3f, f.rope) - 1));
      if (far < f.rope) v += n * (std::min(kPush, kTight * (f.rope - far) * 6) * kStep);
      if (const float speed = glm::length(v + pace); speed > b.most) v = (v + pace) * (b.most / speed) - pace;
      glm::vec2 to = f.bob + (v + pace) * kStep;
      rel = to - f.pos, far = glm::length(rel);
      if (far > f.rope) {
        const glm::vec2 out = rel / far;
        const float all = glm::length(v), outwards = glm::dot(v, out);
        if (outwards > 0 && all > kEps) {
          v -= out * outwards;
          const float left = glm::length(v), keep = all * (outwards < kTaut * all ? 1.f : kJerk);
          if (left > kEps && left < keep) v *= keep / left;
        }
        to = f.pos + out * f.rope;
      }
      f.bobVel = v + pace;
      f.bob = clang(f, to);
      ringAll(f, from, f.bob);
      return;
    }
    case Clapper::Loose: {
      if (w.halted(f.bob, f.team)) return;       // it hangs in a bubble
      const float speed = glm::length(f.bobVel), less = std::max(0.f, speed - kRolls * kStep);
      if (speed > 0) {
        f.bobVel *= less / speed;
        f.bob = clang(f, f.bob + f.bobVel * kStep);
        ringAll(f, from, f.bob);
      }
      if (!can || f.bobTime < kGone || glm::distance(f.bob, f.pos) > kPick) return;
      f.clapper = Clapper::Held, f.bobTime = 0, f.rope = b.reeled, f.caught = 0;
      emit(EventKind::Returned, f, dirOf(f.facing), Slot::Skill);
      return;
    }
    case Clapper::Home: {
      const Effect* e = homing(f.def);
      if (f.act == Act::Dead || !e) { f.clapper = Clapper::Loose, f.bobTime = 0; return; }
      const glm::vec2 way = f.pos - f.bob;
      const float far = glm::length(way), step = e->speed * kStep;
      f.bobVel = norm(way, {0, 1}) * e->speed;
      f.bob = far <= step ? f.pos : f.bob + way / far * step;
      ringAll(f, from, f.bob);
      if (far > step + .55f) return;
      if (overlaps(w.ground(), f.bob, b.radius, false)) f.bob = f.pos;
      f.bobVel *= kCatch, f.clapper = Clapper::Held, f.bobTime = 0, f.rope = b.reeled, f.caught = 0;
      emit(EventKind::Returned, f, dirOf(f.facing), Slot::Skill);
      return;
    }
    case Clapper::Sinking: {
      int slot = 0;
      const Effect* e = effectOf(w.def(f.def), EffectKind::Moor, &slot);
      if (!can || !e) { f.clapper = Clapper::Held, f.bobVel = {0, 0}, f.rope = glm::distance(f.bob, f.pos); return; }
      const glm::vec2 way = f.hook - f.bob;
      const float far = glm::length(way);
      if (far > kSink * kStep) { f.bob += way / far * (kSink * kStep); return; }
      f.bob = f.hook, f.bobVel = {0, 0};
      f.clapper = Clapper::Moored, f.bobTime = 0, f.rope = std::max(kShort, glm::distance(f.pos, f.bob));
      const glm::vec2 around = across(norm(f.pos - f.bob, {0, 1}));
      if (const float wants = glm::dot(in.move, around); std::abs(wants) > .2f) f.slungWay = wants < 0 ? -1 : 1;      // the feet decide, or else the way it was swinging
      const Effect hit = scaled(*e, w.extent(f, slot));
      Event& ev = emit(EventKind::Moored, f, norm(f.bob - f.pos, {0, 1}), slot);
      ev.amount = hit.radius, ev.pos = f.bob, ev.fx = hit.fx;
      if (w.phase_ != Phase::Fighting) return;
      for (const Fighter& t : w.fighters_)
        if (canHit(f.team, t) && !t.up() && glm::distance(w.flesh(t, f.bob), f.bob) <= hit.radius + w.def(t.def).radius) hits.push_back({f.id, t.id, slot, norm(t.pos - f.bob, {0, 1}), hit});
      for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, f.bob); glm::distance(near, f.bob) <= hit.radius) strike(t, f, hit.damage, near, norm(near - f.bob, {0, 1}));
      blast(f.bob, hit.radius, blowOf(hit, f.id, slot), hit.damage);
      return;
    }
    case Clapper::Moored: {
      if (f.act == Act::Dead) { f.clapper = Clapper::Loose; return; }
      if (glm::distance(f.pos, f.bob) > f.rope + 1.5f) unmoor(f);      // somebody has moved it away
      return;
    }
  }
}

// Around the place where it is stuck, on a chain that gets no longer. The attack key pulls closer, which is quicker.
void World::Ops::orbit(Fighter& f, const Input& in, bool canAct) {
  int slot = 0;
  const Effect* e = effectOf(w.def(f.def), EffectKind::Moor, &slot);
  const float width = w.def(f.def).width();
  f.knock *= .8607079764f;                       // as in move()
  if (glm::length(f.knock) < .05f) f.knock = {0, 0};
  if (f.stunned <= 0) face(f, in.aim - f.pos, 30.f);
  if (!canAct || f.rooted > 0 || w.anchored(f) > 0 || !e) { f.vel = {0, 0}, f.slung = 0; return unmoor(f); }
  if ((!in.hold[slot] && f.bobTime > .08f) || f.bobTime > e->duration) return unmoor(f);
  const float before = f.rope;
  if (in.hold[Slot::Attack]) f.rope = std::max(std::min(before, kShort), before - kTug * kStep);
  const BellDef& b = w.def(f.def).bell;
  f.slung = std::min(b.full, f.slung + kWinds * (1 - f.slowAmount) * kStep) * (1 + kGain * (before / f.rope - 1));
  f.slung = std::min(f.slung, b.most);
  const glm::vec2 n = norm(f.pos - f.bob, {0, 1});
  const glm::vec2 to = f.bob + dirOf(angleOf(n) + float(f.slungWay) * f.slung * kStep / f.rope) * f.rope, way = to - f.pos, was = f.pos;
  slide(w.ground(), f.pos, way, width);
  f.vel = norm(way, across(n) * float(f.slungWay)) * f.slung;
  if (glm::length(way) > .02f && glm::dot(f.pos - was, way) < .45f * glm::dot(way, way)) { f.vel = {0, 0}, f.slung = 0; unmoor(f); }      // into a wall
}

void World::Ops::unmoor(Fighter& f) {
  f.clapper = Clapper::Held, f.bobTime = 0, f.caught = 0;
  f.bobVel = f.vel;
  f.rope = std::max(w.def(f.def).bell.reeled, glm::distance(f.pos, f.bob));
  if (overlaps(w.ground(), f.bob, w.def(f.def).bell.radius, false)) f.bob = freeSpot(w.ground(), f.bob, w.def(f.def).bell.radius);      // out of the wall it was in
  Event& e = emit(EventKind::Launched, f, norm(f.vel, dirOf(f.facing)), Slot::Skill2);
  e.amount = f.slung;
  f.slung = 0;
}

void World::Ops::clapper(Fighter& f, const Effect& e) {
  const BellDef& b = w.def(f.def).bell;
  Memory& m = w.memory_[size_t(f.id)];
  const float speed = glm::length(f.bobVel);
  switch (e.kind) {
    case EffectKind::Hurl:
      if (f.clapper == Clapper::Moored) unmoor(f);
      f.bobVel = norm(f.bobVel, dirOf(f.facing)) * std::clamp(speed, e.speed, b.most);
      f.clapper = Clapper::Loose, f.bobTime = 0, f.castDir = norm(f.bobVel, f.castDir);
      std::fill(f.rung.begin(), f.rung.end(), 0.f);
      return;
    case EffectKind::Recall:
      if (f.clapper == Clapper::Loose) f.clapper = Clapper::Home, f.bobTime = 0, std::fill(f.rung.begin(), f.rung.end(), 0.f);
      return;
    case EffectKind::Moor: {
      const glm::vec2 to = f.pos + f.castDir * std::clamp(m.castReach, .8f, e.range);
      f.hook = f.pos + (to - f.pos) * sweepCircle(w.ground(), f.pos, to, .1f, false).t;
      f.slungWay = cross(f.hook - f.pos, f.bobVel) > 0 ? -1 : 1;      // it goes on around the way the clapper came
      f.slung = std::max({e.speed, speed * .85f, glm::length(f.vel)});
      f.clapper = Clapper::Sinking, f.bobTime = 0;
      return;
    }
    case EffectKind::Counter: {
      if (f.clapper == Clapper::Moored) unmoor(f);
      if (f.clapper == Clapper::Sinking) f.clapper = Clapper::Held;
      if (glm::distance(f.pos, f.bob) > e.range) { f.cooldown[f.castSlot] = std::min(f.cooldown[f.castSlot], .5f); return; }
      const glm::vec2 here = f.pos;
      bring(f, f.bob, f.id, f.castSlot, e.fx, true);
      f.bob = here, f.caught = 0;
      std::fill(f.rung.begin(), f.rung.end(), 0.f);
      return;
    }
    case EffectKind::Ride:
      f.castDir = norm(f.bobVel, f.castDir);
      f.vel = f.castDir * std::max(glm::length(f.vel) * .5f, speed * e.speed);
      return;
    case EffectKind::Toll: f.tolling = e.duration, f.tolls = 0; return;
    default: return;
  }
}

// A bot keeps the pointer ahead of the clapper and its opponent at the end of the chain. The good ones shorten it on the far side and let it out just before it gets there.
void World::Ops::toll(const Fighter& self, Input& in) {
  const CharacterDef& me = w.def(self.def);
  const BellDef& b = me.bell;
  Memory& m = w.memory_[size_t(self.id)];
  const bool flees = in.hold[Slot::Dash];
  for (bool& key : in.hold) key = false;
  const Fighter& foe = w.fighters_[size_t(m.target)];
  const glm::vec2 to = m.seenPos + m.seenVel * (.2f * m.lead) - self.pos, dir = norm(to, dirOf(self.facing)), rel = norm(self.bob - self.pos, dirOf(self.facing));
  const float dist = glm::length(to), speed = glm::length(self.bobVel);
  const glm::vec2 way = norm(self.bobVel, dir);
  const bool sight = m.visible && w.clearSight(self.pos, m.seenPos), able = m.skill && self.castSlot < 0;
  const auto ready = [&](int s) { return able && !m.held[s] && w.ready(self, s); };
  if (self.clapper == Clapper::Moored || self.clapper == Clapper::Sinking) {       // off towards them, or where the feet want to go
    const bool there = self.clapper == Clapper::Moored && self.bobTime > .12f && glm::dot(norm(self.vel, dir), m.visible ? dir : norm(in.move, dir)) > .93f;
    in.hold[Slot::Skill2] = !there && self.bobTime < .9f;
    in.aim = m.seenPos;
    return;
  }
  if (w.away(self)) {
    const glm::vec2 back = self.pos - self.bob;
    float at = 0;
    in.aim = m.seenPos;
    const bool through = m.visible && sweepHits(self.bob, self.pos, .4f, m.seenPos, .35f, at);
    if (self.clapper == Clapper::Loose && self.bobTime > .25f && (through || speed < 3) && glm::length(back) > kPick) in.hold[Slot::Skill] = !m.held[Slot::Skill];
    return;
  }
  const float turning = glm::dot(self.bobVel - self.vel, across(rel)), sign = std::abs(turning) > 1.5f ? (turning < 0 ? -1.f : 1.f) : m.strafe;
  const float ahead = std::remainder((angleOf(dir) - angleOf(rel)) * sign, kTwoPi), rest = ahead < 0 ? ahead + kTwoPi : ahead;      // radians until it is there
  const float lag = 1.5f + m.aimError * 2.5f;
  in.aim = self.pos + dirOf(angleOf(rel) + sign * lag) * 3.f;
  const bool close = m.visible && dist < b.reeled + .95f, artful = m.level >= BotLevel::Hard && m.attack;
  in.hold[Slot::Attack] = close || (artful && m.visible && dist < b.chain + 1.5f && rest > .95f && rest < 2.6f);
  if (!m.visible) {
    const Crate* box = crateFor(self, me.width() - .03f);
    if (box) in.move = norm(box->pos - self.pos, in.move) * std::clamp(glm::distance(box->pos, self.pos) - b.chain * .9f, -.5f, 1.f);
  }
  const float momentum = speed / b.full;
  if (sight && dist < 5 && momentum > .65f && ready(Slot::Ult)) return void(in.hold[Slot::Ult] = true);
  if (ready(Slot::Dash) && self.rooted <= 0 && momentum > .55f) {
    const glm::vec2 wish = m.evade > 0 ? m.evadeDir : m.visible && dist > 5.5f ? dir : flees ? norm(in.move, dir) : glm::vec2(0);
    if (glm::dot(wish, way) > .85f && !sweepCircle(w.ground(), self.pos, self.pos + way * 2.2f, me.width(), true).hit) return void(in.hold[Slot::Dash] = true);
  }
  if (sight && foe.height <= 0 && dist > b.chain + .8f && dist < 9.5f && momentum > .72f && ready(Slot::Skill)) {
    const glm::vec2 off = m.seenPos + m.seenVel * (glm::distance(self.bob, m.seenPos) / std::max(6.f, speed) * m.lead) - self.bob;
    if (glm::dot(off, way) > 0 && std::abs(cross(way, off)) < .45f + .1f * std::abs(m.aimError)) return void(in.hold[Slot::Skill] = true);
  }
  if (sight && dist > 2.4f && dist < 5.2f && momentum < .6f && ready(Slot::Skill2)) { in.hold[Slot::Skill2] = true, in.aim = m.seenPos; return; }
  // Changes places when that puts the clapper behind them, or itself out of a corner.
  if (m.visible && ready(Slot::Skill3)) {
    const glm::vec2 there = m.seenPos - self.pos;
    const bool strikes = momentum > .7f && dist < 2.6f && glm::dot(there, way) > 0 && std::abs(cross(way, there)) < .5f;
    const bool escapes = self.health < w.most(self) * .45f && dist < 2.2f && glm::dot(rel, dir) < -.5f;
    if (strikes || escapes) in.hold[Slot::Skill3] = true;
  }
}
}  // namespace vor
