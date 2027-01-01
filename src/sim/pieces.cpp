#include "ops.h"
#include <algorithm>
#include <cmath>
// Pieces that take orders, the squares they leave on the ground, and shots that come back off walls.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPress = .25f, kMoves = .3f;      // kMoves: metres an order has to be good for. kPress: seconds an order is remembered until a piece is ready for it
uint64_t bit(int n) { return uint64_t(1) << unsigned(n); }
}  // namespace

bool World::commands(int index) const {
  const std::vector<ThingDef>& all = def(index).things;
  return std::any_of(all.begin(), all.end(), [](const ThingDef& k) { return k.orders.exists(); });
}

const Thing* World::piece(const Fighter& f, glm::vec2 aim) const {
  const Thing* best = nullptr;
  for (const Thing& t : things_) {
    const ThingDef& k = kind(t);
    if (t.owner != f.id || t.gone || !k.orders.exists() || t.age < k.arm || t.ride > 0 || t.rest > 0 || (k.orders.most > 0 && t.orders >= k.orders.most)) continue;
    if (glm::distance(bound(t, aim), t.pos) < kMoves) continue;      // it stands there already, or can't get any closer
    const int rank = best ? kind(*best).orders.rank : 0;
    if (!best || k.orders.rank > rank || (k.orders.rank == rank && glm::distance(t.pos, aim) < glm::distance(best->pos, aim))) best = &t;
  }
  return best;
}

glm::vec2 World::bound(const Thing& t, glm::vec2 aim) const {
  const ThingDef& k = kind(t);
  const glm::vec2 way = aim - t.pos;
  const float far = glm::length(way), most = k.orders.range * t.extent.range;
  const glm::vec2 to = glm::clamp(far > most ? t.pos + way * (most / far) : aim, -arena().half + k.radius, arena().half - k.radius);
  if (k.orders.leaps) return freeSpot(ground(), to, k.radius);
  return t.pos + (to - t.pos) * sweepCircle(ground(), t.pos, to, k.radius * .8f, true).t;
}

void World::Ops::command(Fighter& f, const Input& in) {
  if (w.def(f.def).grow.exists() || !w.commands(f.def)) return;
  Memory& m = w.memory_[size_t(f.id)];
  if (in.grow && !m.grew) m.grow = kPress; else m.grow = std::max(0.f, m.grow - kStep);
  m.grew = in.grow;
  if (m.grow <= 0 || w.phase_ != Phase::Fighting || f.stunned > 0) return;
  const Thing* next = w.piece(f, in.aim);
  if (!next) return;
  Thing& t = w.things_[size_t(next - w.things_.data())];
  const glm::vec2 to = w.bound(t, in.aim);
  if (glm::distance(to, t.pos) < kMoves) return;
  m.grow = 0;
  t.goal = to, t.angle = angleOf(to - t.pos), t.hitMask = 0;
  t.ride = std::max(.12f, glm::distance(to, t.pos) / w.kind(t).orders.speed);
  ++t.orders;
  Event& ev = emit(EventKind::Ordered, f, dirOf(t.angle), t.slot);
  ev.other = t.id, ev.pos = t.pos, ev.amount = t.ride, ev.fx = w.kind(t).id;
}

// On its way, or waiting for the next order.
void World::Ops::ride(Thing& t) {
  const ThingDef& k = w.kind(t);
  if (t.ride <= 0) { t.rest = std::max(0.f, t.rest - kStep); return; }
  const glm::vec2 from = t.pos;
  t.pos += (t.goal - t.pos) * std::min(1.f, kStep / t.ride);
  t.ride -= kStep;
  if (!k.orders.leaps)
    for (const Fighter& f : w.fighters_) {
      float at = 0;
      if ((t.hitMask & bit(f.id)) || !canHit(t.team, f) || f.up() || !w.brushes(from, t.pos, k.radius, f, at)) continue;
      t.hitMask |= bit(f.id);
      for (const Effect& e : k.orders.pass) hits.push_back({t.owner, f.id, t.slot, dirOf(t.angle), e});
    }
  if (t.ride > kEps) return;
  t.pos = t.goal, t.ride = 0, t.rest = k.orders.cooldown;
  spring(t, t.owner);
}

void World::Ops::squares(int owner, int team, int slot, glm::vec2 pos, const Effect& e) {
  Board b;
  b.id = w.newId(owner), b.owner = owner, b.team = team, b.slot = slot, b.pos = pos, b.effect = e;
  b.effect.open *= 1 + w.stats(w.fighters_[size_t(owner)]).abilities;
  for (int line = 0; line < e.lines; ++line)
    for (int i = 0; i < e.reach; ++i) {
      const int n = line * Board::kReach + i;
      const glm::vec2 c = b.cell(n);
      if (glm::any(glm::greaterThan(glm::abs(c), w.arena().half)) || w.blocked(pos, c, .05f)) break;
      b.cells |= bit(n);
    }
  w.boards_.push_back(std::move(b));
}

// False once nothing of it is left.
bool World::Ops::board(Board& b) {
  const Effect& e = b.effect;
  const bool before = b.age >= e.fuse - kEps;
  b.age += kStep;
  if (!before && b.age >= e.fuse - kEps) {
    Event& ev = emit(EventKind::Squares, w.fighters_[size_t(b.owner)], {0, 1}, b.slot);
    ev.pos = b.pos, ev.amount = e.size * float(e.reach), ev.fx = e.fx;
  }
  const float half = e.size * .5f;
  for (int n = 0; n < Board::kCells && b.cells; ++n) {
    if (!b.open(n)) continue;
    const glm::vec2 c = b.cell(n);
    for (const Fighter& f : w.fighters_) {
      if ((e.once && (b.hitMask & bit(f.id))) || !canHit(b.team, f) || f.up() || f.air > 0) continue;
      const glm::vec2 off = glm::max(glm::abs(f.pos - c) - half, glm::vec2(0));
      if (glm::length(off) > w.def(f.def).radius * .5f) continue;     // with a foot on it, not just the hem of a coat
      hits.push_back({b.owner, f.id, b.slot, norm(f.pos - b.pos, {0, 1}), e});
      if (e.once) { b.hitMask |= bit(f.id); continue; }
      b.cells &= ~bit(n);
      Event& ev = emit(EventKind::Stepped, f, {0, 1}, b.slot);
      ev.fighter = b.owner, ev.other = f.id, ev.pos = c, ev.amount = e.size, ev.fx = e.fx;
      break;
    }
  }
  return b.cells != 0 && b.age < b.ends();
}

bool World::Ops::rebound(Projectile& p, glm::vec2 normal) {
  if (p.bounced >= p.effect.bounces || glm::dot(normal, normal) < .5f) return false;
  ++p.bounced;
  p.vel -= normal * (2 * std::min(0.f, glm::dot(p.vel, normal)));
  if (const int i = (p.slot == Slot::Attack || p.slot == Slot::AltAttack) && !p.sent ? trick(w.fighters_[size_t(p.owner)], Trick::Bank) : -1; i >= 0) {
    const TrickDef& t = w.item(w.fighters_[size_t(p.owner)], i)->trick;
    p.effect.damage *= 1 + t.amount, p.travelled *= .4f;
    const Fighter* to = nullptr;
    const glm::vec2 at = p.pos + normal * .05f;
    float least = t.range;
    for (const Fighter& o : w.fighters_)
      if (const glm::vec2 way = o.pos - at; canHit(p.team, o) && !o.up() && glm::dot(way, normal) > 0 && glm::length(way) < least && !sweepCircle(w.ground(), at, o.pos, p.radius, false).hit) to = &o, least = glm::length(way);
    if (to) p.vel = norm(to->pos + to->vel * std::min(.5f, least / std::max(1.f, glm::length(p.vel))) - at, normal) * glm::length(p.vel);
  }
  p.hitMask = 0;                                 // it can strike the same ones on the way back
  Event e;
  e.kind = EventKind::Bounced, e.fighter = p.owner, e.slot = p.slot, e.pos = p.pos, e.dir = norm(p.vel, {0, 1}), e.fx = p.effect.fx;
  w.events_.push_back(std::move(e));
  return true;
}

void World::Ops::settle(const Projectile& p) {
  const Fighter& by = w.fighters_[size_t(p.owner)];
  const float room = w.def(p.def).things[size_t(p.effect.index)].radius;
  if (!p.effect.through) for (const Fighter& f : w.fighters_) if (f.act != Act::Dead && f.team == p.team && glm::distance(w.flesh(f, p.pos), p.pos) < room + w.def(f.def).radius) {   // never on its own side's toes
    if (!p.effect.brittle) return;
    Event e;
    e.kind = EventKind::WallHit, e.fighter = p.owner, e.pos = p.pos, e.dir = norm(p.vel, {0, 1}), e.fx = p.effect.fx;
    w.events_.push_back(std::move(e));
    return;
  }
  Thing* t = put(by, p.effect.index, p.pos, angleOf(norm(p.vel, {0, 1})), p.slot, -1, p.def);
  if (t && p.effect.brittle) t->age = std::max(0.f, w.kind(*t).arm - kStep);     // it has only come to rest: solid with the next step, which makes room for whoever stands there
}

// Sends a piece through the opponent, and presses the key of an ability again when that does the most.
void World::Ops::direct(const Fighter& self, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  const glm::vec2 to = m.seenPos - self.pos;
  const float dist = glm::length(to);
  for (int s = 0; s < kInputSlots && self.castSlot < 0; ++s) {
    const AbilityDef& a = w.ability(self, s);
    if (a.from != AbilityDef::From::Again) continue;
    bool now = false;
    for (const Effect& e : a.effects) {
      if (e.kind == EffectKind::Dash && self.rooted <= 0) {
        const bool runs = self.health < w.most(self) * .3f, late = self.again[s] < .5f;
        now |= runs ? dist < 5 || late : dist < e.range && (dist > 2.2f || late) && (m.skill || late);
        if (now) in.aim = runs ? self.pos - norm(to, {0, 1}) * e.range : m.seenPos + m.seenVel * (e.duration * m.lead);
      }
      if (e.kind != EffectKind::Trigger) continue;
      for (const Projectile& p : w.projectiles_) {
        if (p.owner != self.id || p.effect.index != e.index || p.side == 0) continue;
        const glm::vec2 v = norm(p.vel, {0, 1}), rel = m.seenPos - p.pos;
        const float off = glm::dot(rel, glm::vec2(v.y, -v.x)) * float(p.side);
        now |= std::abs(glm::dot(rel, v)) < .45f && off > .9f && off < p.effect.range * .8f && !w.blocked(p.pos, m.seenPos, p.radius * .8f);
      }
    }
    if (!now) continue;
    in.hold[s] = !m.held[s];
    return;
  }
  if (!m.skill || !w.commands(self.def)) return;
  const Thing* t = w.piece(self, m.seenPos);
  if (!t) return;
  const ThingDef::Orders& o = w.kind(*t).orders;
  const float far = glm::distance(t->pos, m.seenPos);
  const glm::vec2 ahead = m.seenPos + m.seenVel * (far / o.speed * m.lead);
  const glm::vec2 goal = o.leaps ? ahead : ahead + norm(ahead - t->pos, {0, 1}) * 1.3f;      // through, and out on the other side
  if (far > o.range * t->extent.range * .95f || (!o.leaps && w.blocked(t->pos, ahead, .2f))) return;
  in.aim = goal;
  in.grow = !m.grew;
}
}  // namespace vor
