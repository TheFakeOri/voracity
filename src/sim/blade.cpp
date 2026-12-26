#include "ops.h"
#include <algorithm>
#include <cmath>
// A weapon that can be charged, thrown and called back and that sends shots home, and what else acts along a line: beams, rays, and what bends a shot.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f;
constexpr float kSentDamage = .5f, kSentMost = 16, kSentStun = .5f;    // of a shot that is sent back: share of its damage and stun, and the most it can do
constexpr float kSentSlow = 11, kSentFast = 26;                         // its speed stays between these, so that nobody is hit before they can react
constexpr float kAssist = .7f;                // looking this close to whoever fired sends it straight to them, otherwise it goes where the fighter looks
constexpr float kBeamTick = .1f, kSwallow = .45f, kBend = 11;
uint64_t bit(int n) { return uint64_t(1) << unsigned(n); }
float apartFrom(float a, float b) { return std::abs(std::remainder(a - b, 2 * kPi)); }
}  // namespace

bool World::away(const Fighter& f) const {
  for (const Projectile& p : projectiles_) if (p.owner == f.id && p.effect.wielded) return true;
  for (const Thing& t : things_) if (t.owner == f.id && !t.gone && kind(t).wielded) return true;
  return false;
}

// ---- charging
void World::Ops::charge(Fighter& f, const Input& in, bool canAct) {
  Memory& m = w.memory_[size_t(f.id)];
  const bool able = canAct && w.phase_ == Phase::Fighting && !f.dashing;
  if (f.charging <= 0) {
    f.chargeSlot = -1;
    for (int s = 0; s < kInputSlots && able; ++s) {
      if (m.buffer[s] <= 0 || !w.ability(f, s).charge.exists() || !w.ready(f, s) || !gives(f, s)) continue;
      m.buffer[s] = m.queue[s] = 0;
      f.castSlot = -1, f.castTime = 0, f.hops = 0;
      f.charging = kStep, f.chargeSlot = int8_t(s);
      emit(EventKind::Charged, f, dirOf(f.facing), s);
      return;
    }
    return;
  }
  const int s = f.chargeSlot;
  const AbilityDef& a = w.ability(f, s);
  if (!able || f.castSlot >= 0 || !a.charge.exists() || !w.ready(f, s)) { f.charging = 0, f.chargeSlot = -1; return; }
  const bool before = f.charging >= a.charge.full - kEps;
  f.charging = std::min(a.charge.most, f.charging + kStep);
  if (!before && f.charging >= a.charge.full - kEps) emit(EventKind::Charged, f, dirOf(f.facing), s).amount = 1;
  if (a.charge.guardReach > 0) f.guard = std::max(f.guard, 1.5f * kStep), f.guardReach = a.charge.guardReach, f.guardAngle = a.charge.guardAngle;
  if (in.hold[s] && f.charging < a.charge.most - kEps) return;
  m.buffer[s] = 0, m.spent[s] = true;
  startCast(f, s, in);
}

// ---- sending shots back
const Fighter* World::Ops::guarding(glm::vec2 p, glm::vec2 way, int team) const {
  if (w.phase_ != Phase::Fighting) return nullptr;
  for (const Fighter& g : w.fighters_) {
    if (g.team == team || g.act == Act::Dead || g.health <= 0 || (g.guard <= 0 && g.ward <= 0)) continue;
    const glm::vec2 off = p - g.pos;
    const float far = glm::length(off);
    if (glm::dot(off, way) > 0) continue;        // it has passed already
    if (g.ward > 0 && far <= g.wardReach) return &g;
    if (g.guard > 0 && g.stunned <= 0 && far <= g.guardReach && (far < .3f || apartFrom(angleOf(off), g.facing) <= g.guardAngle)) return &g;
  }
  return nullptr;
}

float World::Ops::parry(Projectile& p, glm::vec2 from, glm::vec2 to) {
  if (p.effect.heavy || p.home || std::none_of(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& g) { return g.team != p.team && (g.guard > 0 || g.ward > 0); })) return 1;
  const glm::vec2 way = norm(p.vel, {0, 1});
  const int steps = std::clamp(int(std::ceil(glm::distance(from, to) / .2f)), 1, 16);
  for (int i = 0; i <= steps; ++i) {             // along the way: a fast one would be past the blade in a single step
    const float t = float(i) / float(steps);
    const glm::vec2 at = from + (to - from) * t;
    const Fighter* g = guarding(at, way, p.team);
    if (!g || !w.clearSight(g->pos, at)) continue;
    Event& ev = emit(EventKind::Reflected, *g, way);
    ev.pos = at, ev.fx = p.effect.fx;
    p.pos = at;
    if (g->guard > 0) met(*g);
    if (p.effect.wielded) { returning(p); ev.dir = norm(p.vel, way); return t; }
    const Fighter& shooter = w.fighters_[size_t(p.owner)];
    const glm::vec2 back = shooter.pos - at, look = dirOf(g->facing);
    const bool aimed = shooter.act != Act::Dead && glm::length(back) > .1f && (g->ward > 0 || apartFrom(angleOf(back), g->facing) < kAssist);
    const glm::vec2 dir = aimed ? glm::normalize(back) : look;
    p.effect.speed = std::clamp(p.effect.speed, kSentSlow, kSentFast);
    spend(p);
    p.effect.damage = std::min(p.effect.damage * kSentDamage, kSentMost);
    p.effect.stun *= kSentStun, p.effect.execute = p.effect.mate = 0;
    p.effect.range = std::max(p.effect.range, aimed ? glm::length(back) + 1.5f : 0.f);
    p.vel = dir * p.effect.speed, p.travelled = 0, p.hitMask = 0, p.side = 0, p.sent = uint8_t(std::min(250, p.sent + 1));
    p.shot = 0;
    p.owner = g->id, p.team = g->team, p.slot = g->guard > 0 ? int(Slot::Attack) : int(Slot::Ult), p.id = w.newId(g->id);
    ev.dir = dir, ev.slot = p.slot;
    return t;
  }
  return 1;
}

// A grenade can be batted away as long as it hasn't gone off, in the air or on the ground.
bool World::Ops::parry(Lob& l) {
  const glm::vec2 at = l.pos(), way = l.landed() ? glm::vec2(0) : norm(l.to - l.from, {0, 1});
  const Fighter* g = l.effect.heavy ? nullptr : guarding(at, way, l.team);
  if (!g || !w.clearSight(g->pos, at)) return false;
  if (g->guard > 0) met(*g);
  const Fighter& thrower = w.fighters_[size_t(l.owner)];
  const glm::vec2 back = thrower.pos - at, look = dirOf(g->facing);
  const bool aimed = thrower.act != Act::Dead && glm::length(back) > .1f && (g->ward > 0 || apartFrom(angleOf(back), g->facing) < kAssist);
  const glm::vec2 goal = glm::clamp(aimed ? at + norm(back, look) * std::min(glm::length(back), l.effect.range + 2) : at + look * std::min(6.f, l.effect.range), -w.arena().half + .12f, w.arena().half - .12f);
  l.from = at, l.to = at + (goal - at) * sweepCircle(w.ground(), at, goal, .12f, false).t;
  l.time = 0, l.flight = std::max(.3f, glm::distance(l.from, l.to) / l.effect.speed);
  l.effect.damage = std::min(l.effect.damage * kSentDamage, kSentMost), l.effect.burnDamage *= kSentDamage, l.effect.stun *= kSentStun;
  l.sent = uint8_t(std::min(250, l.sent + 1));
  l.owner = g->id, l.team = g->team, l.slot = g->guard > 0 ? int(Slot::Attack) : int(Slot::Ult), l.id = w.newId(g->id);
  Event& ev = emit(EventKind::Reflected, *g, norm(l.to - l.from, look), l.slot);
  ev.pos = at, ev.fx = l.effect.fx;
  return true;
}

// ---- the thrown weapon
const Effect* World::Ops::homing(int index) const {
  const CharacterDef& d = w.def(index);
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < d.choices(s); ++i)
    for (const Effect& e : d.ability(s, i).effects) if (e.kind == EffectKind::Recall) return &e;
  return nullptr;
}

void World::Ops::recall(Fighter& f, const Effect& e) {
  for (Projectile& p : w.projectiles_) if (p.owner == f.id && p.effect.wielded && !p.home) returning(p);
  for (Thing& t : w.things_) {
    if (t.owner != f.id || t.gone || !w.kind(t).wielded) continue;
    t.gone = 1;
    Projectile p;
    p.id = w.newId(f.id), p.owner = f.id, p.team = f.team, p.pos = t.pos, p.slot = t.slot, p.def = t.def, p.effect = e;
    returning(p);
    w.projectiles_.push_back(std::move(p));
  }
}

void World::Ops::returning(Projectile& p) {
  const Effect* e = homing(p.def);
  if (!e) return;
  p.effect = *e, p.effect.wielded = true, p.radius = e->radius;
  p.home = true, p.travelled = 0, p.hitMask = 0;
  p.vel = norm(w.fighters_[size_t(p.owner)].pos - p.pos, {0, 1}) * e->speed;
}

// ---- lines
float World::ray(glm::vec2 from, glm::vec2 dir, float range, float radius, int team, int* struck) const {
  if (struck) *struck = -1;
  const glm::vec2 to = from + dir * range;
  float t = sweepCircle(ground(), from, to, std::min(radius, .08f), false).t;
  for (const Thing& each : things_)
    if (float at = 0; !each.gone && each.team != team && kind(each).health > 0 && kind(each).walls.empty() && sweepHits(from, to, radius, each.pos, kind(each).radius, at)) t = std::min(t, at);
  for (const Fighter& f : fighters_)
    if (float at = 0; f.team != team && f.act != Act::Dead && f.health > 0 && f.invulnerable <= 0 && !f.up() && sweepHits(from, to, radius, f.pos, def(f.def).radius * .8f, at) && at < t) {
      t = at;
      if (struck) *struck = f.id;
    }
  return t * range;
}

const Effect* World::beam(const Fighter& f) const {
  if (f.castSlot < 0 || f.act == Act::Dead) return nullptr;
  for (const Effect& e : castEffects(f)) if (e.kind == EffectKind::Beam && f.castTime >= e.at - kEps && f.castTime < e.at + e.duration - kEps) return &e;
  return nullptr;
}

void World::Ops::beam(Fighter& f, const Input& in) {
  const Effect* e = w.beam(f);
  if (!e) return;
  const float off = std::remainder(angleOf(norm(in.aim - f.pos, f.castDir)) - angleOf(f.castDir), 2 * kPi), most = e->turn * kStep;
  f.castDir = dirOf(angleOf(f.castDir) + std::clamp(off, -most, most));
  const float since = f.castTime - e->at;
  if (w.phase_ != Phase::Fighting || (since > kEps && int((since + kEps) / kBeamTick) == int((since - kStep + kEps) / kBeamTick))) return;
  int struck = -1;
  const float far = w.ray(f.pos, f.castDir, e->range, e->radius, f.team, &struck);
  Effect tick = *e;
  tick.damage *= kBeamTick;
  if (struck >= 0) {
    const Fighter& t = w.fighters_[size_t(struck)];
    if (!canHit(f.team, t)) return;
    if (const Fighter* g = guarding(t.pos - f.castDir * .5f, f.castDir, f.team)) met(*g);
    else hits.push_back({f.id, struck, f.castSlot, f.castDir, std::move(tick)});
    return;
  }
  const glm::vec2 end = f.pos + f.castDir * (far + .1f);
  for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, end); glm::distance(near, end) <= e->radius + .15f) { strike(t, f, tick.damage, near, f.castDir); break; }
}

void World::Ops::rays(const Thing& t, const Effect& e) {
  uint64_t struck = 0;
  const Fighter& owner = w.fighters_[size_t(t.owner)];
  for (int i = 0; i < e.lines; ++i) {
    const glm::vec2 dir = dirOf(t.angle + e.angle + 2 * kPi * float(i) / float(e.lines)), to = t.pos + dir * e.range;
    const float far = e.range * sweepCircle(w.ground(), t.pos, to, .05f, false).t;
    const glm::vec2 end = t.pos + dir * far;
    Event& ev = emit(EventKind::Rays, owner, dir, t.slot);
    ev.other = t.id, ev.pos = t.pos, ev.amount = far, ev.fx = e.fx;
    for (const Fighter& f : w.fighters_) {
      float at = 0;
      if ((struck & bit(f.id)) || !canHit(t.team, f) || f.up() || !sweepHits(t.pos, end, e.radius, f.pos, w.def(f.def).radius, at)) continue;
      struck |= bit(f.id);
      if (guarding(f.pos - dir * .5f, dir, t.team) == &f) met(f);
      else hits.push_back({t.owner, f.id, t.slot, dir, e});
    }
    for (Thing& o : w.things_) if (float at = 0; o.team != t.team && !o.gone && sweepHits(t.pos, end + dir * .1f, e.radius, nearest(o, end), .05f, at)) strike(o, owner, e.damage, nearest(o, end), dir);
  }
}

bool World::Ops::drag(Projectile& p) {
  if (p.effect.wielded) return false;
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (k.pull <= 0 || t.gone || t.team == p.team || t.age < k.arm) continue;
    const glm::vec2 way = t.pos - p.pos;
    const float far = glm::length(way);
    if (far > k.area) continue;
    if (far < kSwallow) {
      Event& ev = emit(EventKind::Swallowed, w.fighters_[size_t(t.owner)], norm(p.vel, {0, 1}), t.slot);
      ev.other = t.id, ev.pos = p.pos, ev.fx = k.id;
      return true;
    }
    p.vel = norm(norm(p.vel, {0, 1}) + way / far * (kBend * kStep * (1.6f - far / k.area)), {0, 1}) * glm::length(p.vel);
  }
  return false;
}
}  // namespace vor
