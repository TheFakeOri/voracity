#include "ops.h"
#include <algorithm>
#include <cmath>
// Boulders: things that roll when their owner knocks them away, rings of them, and a dash that carries whoever it hits into the next wall.
namespace vor {
namespace {
constexpr float kPi = 3.14159265f, kGrab = .35f, kShove = 5;   // kGrab: how far in a step somebody is pushed into place in front of the one who carries them; kShove: the push when they are let go
uint64_t bit(int n) { return uint64_t(1) << unsigned(n); }
// Boulders may stand partly inside a tall wall. Before one rolls off it comes out, and the edge of the arena holds it as well.
glm::vec2 clearOf(const Ground& ground, glm::vec2 p, float radius) {
  for (int pass = 0; pass < 6 && overlaps(ground, p, radius, false); ++pass) {
    const glm::vec2 room = glm::max(ground.arena.half - glm::vec2(radius), glm::vec2(0));
    p = glm::clamp(p, -room, room);
    nearby(ground, p, p, radius, [&](const Wall& wall, size_t) {
      glm::vec2 out;
      if (const float deep = wall.low ? 0 : penetration(wall, p, radius, out); deep > 0) p += out * (deep + 1e-3f);
      return false;
    });
  }
  return p;
}
}  // namespace

const Thing* World::atHand(const Fighter& f, int index) const {
  const Thing* best = nullptr;
  float least = kAtHand;
  for (const Thing& t : things_) {
    const ThingDef& k = kind(t);
    const bool same = t.kind == index || (!k.roll.empty() && k.roll[0].index == index);     // it would come to rest as one
    if (t.gone || t.owner != f.id || t.def != f.def || !same || t.age < k.arm) continue;
    if (const float d = glm::distance(t.pos, f.pos); d < least) best = &t, least = d;
  }
  return best;
}

void World::Ops::knock(Thing& t, int slot, glm::vec2 dir) {
  const Effect e = scaled(w.kind(t).roll[0], {1, t.extent.range});      // the boulder itself stays as large as it looks
  Projectile p;
  p.id = w.newId(t.owner);
  p.owner = t.owner, p.team = t.team, p.pos = clearOf(w.terrain(), t.pos, e.radius), p.vel = dir * e.speed, p.radius = e.radius, p.effect = e, p.slot = t.slot >= 0 ? t.slot : slot, p.def = t.def;
  p.effect.damage *= t.longer;
  rolls.push_back(std::move(p));
  t.gone = 4;
  Event& ev = emit(EventKind::Rolled, w.fighters_[size_t(t.owner)], dir, slot);
  ev.other = t.id, ev.pos = t.pos, ev.fx = w.kind(t).id;
  w.rebuild();                                   // it doesn't stand in its own way
}

// Towards the pointer, or the way of the blow if that is closer than the boulder.
void World::Ops::bat(Fighter& f, const Effect& e) {
  for (Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (t.gone || t.owner != f.id || k.roll.empty() || t.age < k.arm) continue;
    const glm::vec2 to = t.pos - f.pos;
    const float d = glm::length(to), wide = d > k.radius ? asinOf(k.radius / d) : kPi;
    if (d - k.radius > e.range || std::abs(std::remainder(angleOf(to) - angleOf(f.castDir), 2 * kPi)) > e.halfAngle + wide) continue;
    const bool ahead = glm::distance(f.castPoint, f.pos) > d + 1;
    knock(t, f.castSlot, ahead ? norm(f.castPoint - t.pos, f.castDir) : f.castDir);
  }
}

// A wave runs on behind it. Another boulder stops there and passes on its push.
bool World::Ops::nudge(Projectile& p, Thing& with, glm::vec2 dir) {
  const glm::vec2 way = p.effect.brittle ? norm(dir * .4f + norm(with.pos - p.pos, dir), dir) : dir;
  knock(with, p.slot, way);
  if (p.effect.pierce && !p.effect.brittle) return true;
  settle(p);
  return false;
}

void World::Ops::ring(Fighter& f, const Effect& e) {
  const float width = w.def(f.def).things[size_t(e.index)].radius;
  const glm::vec2 centre = f.castPoint;
  for (int i = 0; i < e.count; ++i) {
    const float angle = angleOf(f.castDir) + 2 * kPi * (float(i) + .5f) / float(e.count);
    const glm::vec2 at = centre + dirOf(angle) * e.ring;
    if (!overlaps(w.terrain(), at, width * .4f, true)) put(f, e.index, at, angle, f.castSlot);    // walls close the gaps
  }
}

// Before each step of the dash: moves them along in front, or runs them into whatever stands there.
void World::Ops::haul(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  const glm::vec2 dir = f.castDir;
  const float step = glm::length(m.dashVel) * std::min(kStep, m.dashLeft), radius = w.def(f.def).radius;
  bool stopped = false;
  for (Fighter& t : w.fighters_) {
    if (!(m.dashHits & bit(t.id)) || t.act == Act::Dead || t.health <= 0 || t.dashing || t.up() || w.def(t.def).summon.boss) continue;
    const float width = w.def(t.def).width();
    const glm::vec2 place = f.pos + dir * (step + radius + w.def(t.def).radius), way = place - t.pos;
    const float far = glm::length(way);
    if (far < 1e-4f) continue;
    const glm::vec2 to = t.pos + way * (std::min(far, step + kGrab) / far);
    const Sweep s = sweepCircle(w.ground(), t.pos, to, width, true);
    t.vel = t.knock = {0, 0};
    t.pos += (to - t.pos) * s.t;
    if (!s.hit || glm::dot(s.normal, dir) > -.35f) {           // free, or along a wall
      if (s.hit) slide(w.ground(), t.pos, (to - t.pos), width);
      if (m.dashLeft <= kStep * 1.5f) t.knock = dir * kShove;
      continue;
    }
    stopped = true;
    smashBuilt(s.built, {Force::Blunt, 1, f.id, m.dashSlot}, m.dash.slam, t.pos + dir * width, dir);
    if (s.built >= 0) {
      for (Thing& o : w.things_) if (o.id == w.builtBy_[size_t(s.built)]) {
        if (o.owner == f.id && !w.kind(o).roll.empty()) o.gone = 2, o.taker = f.id;        // it breaks on them
        else strike(o, f, m.dash.slam, t.pos, dir);
      }
    } else if (s.wall >= 0) batterWall(s.wall, {m.dash.force == Force::Auto ? Force::Blunt : m.dash.force, m.dash.wreck, f.id, m.dashSlot}, m.dash.slam, t.pos + dir * width, dir);
    Effect blow = m.dash;
    blow.damage = m.dash.slam, blow.stun = m.dash.slamStun, blow.knockback = 0, blow.apply.clear();
    if (canHit(f.team, t)) hits.push_back({f.id, t.id, m.dashSlot, dir, std::move(blow)});
    Event& ev = emit(EventKind::Slammed, f, dir, m.dashSlot);
    ev.other = t.id, ev.pos = t.pos, ev.fx = m.dash.fx;
  }
  if (stopped) { w.rebuild(), m.dashLeft = 0; return; }
  for (Thing& t : w.things_) {                   // nobody in between: the shoulder goes into the stone
    const ThingDef& k = w.kind(t);
    float at = 0;
    if (t.gone || t.owner != f.id || k.roll.empty() || t.age < k.arm || !sweepHits(f.pos, f.pos + dir * (step + .05f), w.def(f.def).width(), t.pos, k.radius, at) || glm::dot(t.pos - f.pos, dir) < 0) continue;
    knock(t, m.dashSlot, dir);
  }
}
}  // namespace vor
