#include "ops.h"
#include <algorithm>
#include <cmath>
// Going from one place to another without the way between them: portals, shots that gather everybody where they land, and shots that change places.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f;
uint64_t bit(int id) { return uint64_t(1) << unsigned(id); }
// Where a portal is. It stands upright and leans back, so from above it covers the ground behind its foot, as deep as it is high. Somebody is in it when
// their chest is, and that is seen a little farther up than their feet.
constexpr float kChest = .5f;
glm::vec2 middle(const Thing& t, const ThingDef& k) { return t.pos - dirOf(t.angle) * (k.half.y * t.extent.size - kChest); }
// How far a place is from there, as a share of its size: below 1 is inside.
float depth(const Thing& t, const ThingDef& k, glm::vec2 p, float more = 0) {
  const glm::vec2 d = p - middle(t, k), z = dirOf(t.angle), size = k.half * t.extent.size + more;
  return glm::length(glm::vec2(glm::dot(d, {z.y, -z.x}), glm::dot(d, z)) / size);
}
constexpr float kBody = .32f, kClear = .12f;     // a shoulder in the rim is enough, and it has to be this far out of one before any works again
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

// Whether somebody who came out of the portal `through` is still in it, or in the one they went into. As long as they are, no portal takes them.
bool World::Ops::leaving(int through, glm::vec2 pos, float more) const {
  if (!through) return false;
  for (const Thing& t : w.things_) {
    if (t.id != through || t.gone) continue;
    const Thing* other = w.mate(t);
    return depth(t, w.kind(t), pos, more) < 1 || (other && depth(*other, w.kind(*other), pos, more) < 1);
  }
  return false;
}

// Whoever touches a portal comes out of the other one on the far side, the way they were going, and clear of it.
// With a wall in that way they turn to another side of it.
glm::vec2 World::Ops::exit(const Fighter& f, const Thing& in, const Thing& out) const {
  const ThingDef &a = w.kind(in), &b = w.kind(out);
  const Memory& m = w.memory_[size_t(f.id)];
  const glm::vec2 at = f.pos - middle(in, a), way = norm(f.dashing ? m.dashVel : f.vel + f.knock, norm(-at, {0, 1})), side{way.y, -way.x};
  const float width = w.def(f.def).width();
  for (const glm::vec2 dir : {way, side, -side, -way}) {
    glm::vec2 to = middle(out, b) + at * out.extent.size / in.extent.size;
    for (int i = 0; i < 80 && depth(out, b, to, kBody + kClear) < 1.02f; ++i) to += dir * .1f;
    if (glm::clamp(to, -w.arena().half, w.arena().half) == to && !overlaps(w.ground(), to, width, true) && !w.blocked(out.pos, to, .05f)) return to;
  }
  return out.pos;
}

void World::Ops::portals() {
  for (Fighter& f : w.fighters_) {
    if (f.act == Act::Dead || f.aloft() || f.slip > 0 || f.up() || f.perch != 0 || f.entering > 0 || w.def(f.def).summon.flies) continue;
    if (leaving(f.through, f.pos, kBody + kClear)) continue;
    f.through = 0;
    for (const Thing& t : w.things_) {
      if (!w.kind(t).portal || t.gone) continue;
      const Thing* other = w.mate(t);
      if (!other || depth(t, w.kind(t), f.pos, kBody) >= 1 || w.blocked(f.pos, t.pos, .05f)) continue;      // not through the wall it stands at
      const int id = other->id;
      bring(f, exit(f, t, *other), t.owner, t.slot, w.kind(t).id, true);
      f.through = id;
      break;
    }
  }
}

// How far a shot may go in this step until it is in a portal.
float World::Ops::portalAhead(const Projectile& p, float distance) const {
  if (p.home || p.effect.wielded || leaving(p.through, p.pos, p.radius * .5f + kClear)) return distance;
  const glm::vec2 dir = norm(p.vel, {0, 1});
  constexpr float kFine = .15f;
  for (const Thing& t : w.things_) {
    if (!w.kind(t).portal || t.gone || glm::distance(t.pos, p.pos) > distance + 3 * std::max(1.f, t.extent.size) || !w.mate(t)) continue;
    for (float at = 0; at < distance + kFine; at += kFine)
      if (depth(t, w.kind(t), p.pos + dir * std::min(at, distance), p.radius * .5f) < 1) { distance = std::min(at, distance); break; }
  }
  return distance;
}
// A shot goes on at the same place of the other one, with everything it has left.
void World::Ops::passPortal(Projectile& p) {
  if (p.home || p.effect.wielded || leaving(p.through, p.pos, p.radius * .5f + kClear)) return;
  p.through = 0;
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (!k.portal || t.gone) continue;
    const Thing* other = depth(t, k, p.pos, p.radius * .5f + .01f) < 1 ? w.mate(t) : nullptr;
    if (!other) continue;
    Event e;
    e.kind = EventKind::Passed, e.fighter = p.owner, e.other = t.id, e.slot = p.slot, e.pos = p.pos, e.dir = norm(p.vel, {0, 1}), e.amount = float(p.id), e.fx = p.effect.fx, e.def = p.def;
    w.events_.push_back(std::move(e));
    p.pos = glm::clamp(middle(*other, w.kind(*other)) + (p.pos - middle(t, k)) * other->extent.size / t.extent.size, -w.arena().half, w.arena().half);
    if (p.bore != 2 && !p.effect.through) {
      if (w.blocked(other->pos, p.pos, .05f)) p.pos = other->pos;           // never out of the wall behind it
      if (overlaps(w.ground(), p.pos, p.radius, false)) p.pos = freeSpot(w.ground(), p.pos, p.radius);      // a large one can need more room than the portal did
    }
    if (!p.warped) p.effect.damage *= 1 + p.effect.warped;
    p.warped = true, p.through = other->id;
    break;
  }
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
