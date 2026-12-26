#include "ops.h"
#include <algorithm>
#include <cmath>
// Going from one place to another without the way between them: portals, shots that gather everybody where they land, and shots that change places.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f;
uint64_t bit(int id) { return uint64_t(1) << unsigned(id); }
// How deep a place is in a portal, as a share of its size: below 1 is inside. It is an upright oval, so its foot is a line with round ends.
float depth(const Thing& t, const ThingDef& k, glm::vec2 p, float more = 0) {
  const glm::vec2 d = p - t.pos, z = dirOf(t.angle), x{z.y, -z.x};
  const float side = std::max(0.f, std::abs(glm::dot(d, x)) - std::max(0.f, k.half.x - k.half.y)), front = glm::dot(d, z);
  return std::sqrt(side * side + front * front) / (k.half.y + more);
}
}  // namespace

const Thing* World::mate(const Thing& t) const {
  if (!kind(t).portal || t.gone || t.age < kind(t).arm - kEps) return nullptr;
  for (const Thing& o : things_) if (o.id != t.id && o.owner == t.owner && o.def == t.def && o.kind == t.kind && !o.gone && o.age >= kind(o).arm - kEps) return &o;
  return nullptr;
}

// Takes somebody to another place at once. What they were doing goes on there, but a dash is over unless `on`.
void World::Ops::bring(Fighter& f, glm::vec2 to, int by, int slot, const std::string& fx, bool on) {
  const glm::vec2 from = f.pos;
  Memory& m = w.memory_[size_t(f.id)];
  if (!on) endDash(f), f.vel = f.knock = {0, 0};
  f.perch = 0, f.lift = 0;
  f.pos = freeSpot(w.ground(), glm::clamp(to, -w.arena().half, w.arena().half), w.def(f.def).width());
  if (on) m.dashFrom += f.pos - from, f.castPoint += f.pos - from;       // a dash goes on as if nothing had happened
  m.pathTime = 0;
  Event& e = emit(EventKind::Moved, f, norm(f.pos - from, dirOf(f.facing)), slot);
  e.other = by, e.pos = from, e.amount = glm::distance(from, f.pos), e.fx = fx;
}

// Whoever steps into a portal comes out of the other one with the same speed and on the same side of it, and has to leave that one before it works again.
void World::Ops::portals() {
  for (Fighter& f : w.fighters_) {
    if (f.act == Act::Dead || f.aloft() || f.up() || f.perch != 0 || f.entering > 0 || w.def(f.def).summon.flies) continue;
    bool still = false;
    for (size_t i = 0; i < w.things_.size(); ++i) {
      const Thing& t = w.things_[i];
      if (!w.kind(t).portal || t.gone) continue;
      if (t.id == f.through) { still = depth(t, w.kind(t), f.pos, .12f) < 1; continue; }
      const Thing* other = w.mate(t);
      if (!other || depth(t, w.kind(t), f.pos) >= 1) continue;
      const int id = other->id;
      bring(f, f.pos + other->pos - t.pos, t.owner, t.slot, w.kind(t).id, true);
      f.through = id, still = true;
      break;
    }
    if (!still) f.through = 0;
  }
}

// How far a shot may go in this step until it is in a portal.
float World::Ops::portalAhead(const Projectile& p, float distance) const {
  if (p.home || p.effect.wielded) return distance;
  const glm::vec2 dir = norm(p.vel, {0, 1});
  constexpr float kFine = .15f;
  for (const Thing& t : w.things_) {
    if (!w.kind(t).portal || t.gone || t.id == p.through || glm::distance(t.pos, p.pos) > distance + 3 || !w.mate(t)) continue;
    for (float at = 0; at < distance + kFine; at += kFine)
      if (depth(t, w.kind(t), p.pos + dir * std::min(at, distance), p.radius * .5f) < 1) { distance = std::min(at, distance); break; }
  }
  return distance;
}
void World::Ops::passPortal(Projectile& p) {
  if (p.home || p.effect.wielded) return;
  bool still = false;
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (!k.portal || t.gone) continue;
    if (t.id == p.through) { still = depth(t, k, p.pos, p.radius * .5f + .12f) < 1; continue; }
    const Thing* other = depth(t, k, p.pos, p.radius * .5f + .01f) < 1 ? w.mate(t) : nullptr;
    if (!other) continue;
    Event e;
    e.kind = EventKind::Passed, e.fighter = p.owner, e.other = t.id, e.slot = p.slot, e.pos = p.pos, e.dir = norm(p.vel, {0, 1}), e.amount = float(p.id), e.fx = p.effect.fx, e.def = p.def;
    w.events_.push_back(std::move(e));
    p.pos = glm::clamp(p.pos + other->pos - t.pos, -w.arena().half, w.arena().half);
    if (p.bore != 2 && overlaps(w.ground(), p.pos, p.radius, false)) p.pos = freeSpot(w.ground(), p.pos, p.radius);      // a large one can need more room than the portal did
    if (!p.warped) p.effect.damage *= 1 + p.effect.warped;
    p.warped = true, p.through = other->id, still = true;
    break;
  }
  if (!still) p.through = 0;
}

// Small things that lie or stand around by themselves. Walls stay where they were built, and portals and what follows somebody have a place of their own.
bool World::Ops::loose(const Thing& t) const {
  const ThingDef& k = w.kind(t);
  return !t.gone && k.walls.empty() && k.grid <= 0 && !k.follows && !k.portal && !k.orders.exists() && w.def(t.def).grow.kind != int(t.kind);
}

// Everybody around the place where it landed ends up there, whichever side they are on.
void World::Ops::collect(const Projectile& p) {
  const Effect& e = p.effect;
  const glm::vec2 way = norm(p.vel, {0, 1}), to = freeSpot(w.ground(), glm::clamp(p.pos - way * .05f, -w.arena().half + .5f, w.arena().half - .5f), .5f);
  Event ev;
  ev.kind = EventKind::Gathered, ev.fighter = p.owner, ev.slot = p.slot, ev.pos = to, ev.dir = way, ev.amount = e.gather, ev.fx = e.fx, ev.def = p.def;
  w.events_.push_back(std::move(ev));
  std::vector<int> all;
  for (const Fighter& f : w.fighters_) {
    if (f.act == Act::Dead || f.aloft() || f.entering > 0 || (f.team != p.team && !canHit(p.team, f))) continue;
    if (glm::distance(f.pos, to) <= e.gather + w.def(f.def).radius) all.push_back(f.id);
  }
  // One of them stands right there, more of them shoulder to shoulder around it.
  const float turn = angleOf(way);
  for (size_t i = 0; i < all.size(); ++i) {
    Fighter& f = w.fighters_[size_t(all[i])];
    const float room = all.size() < 2 ? 0.f : std::max(.5f, .2f * float(all.size()));
    const bool strikes = f.team != p.team && !(p.hitMask & bit(f.id));
    bring(f, to + dirOf(turn + 2 * kPi * float(i) / float(all.size())) * room, p.owner, p.slot, e.fx, false);
    if (strikes) hits.push_back({p.owner, f.id, p.slot, norm(f.pos - to, way), e});
  }
  size_t n = 0;
  for (Thing& t : w.things_) {
    if (!loose(t) || glm::distance(t.pos, to) > e.gather + w.kind(t).radius) continue;
    t.pos = glm::clamp(to + dirOf(turn + 2.4f * float(n)) * (n ? .45f * std::sqrt(float(n)) : 0.f), -w.arena().half, w.arena().half);       // like the seeds of a sunflower
    ++n;
  }
}

void World::Ops::change(Fighter& a, Fighter& b, int slot, const std::string& fx) {
  const glm::vec2 here = a.pos, there = b.pos;
  bring(a, there, a.id, slot, fx, false), bring(b, here, a.id, slot, fx, false);
}
void World::Ops::change(Fighter& f, Thing& t, int slot, const std::string& fx) {
  const glm::vec2 here = f.pos;
  bring(f, t.pos, f.id, slot, fx, false);
  t.pos = here;
}
}  // namespace vor
