#include "ops.h"
#include <algorithm>
#include <cmath>
// A ship that is rebuilt in the middle of the fight, see HangarDef: the way into the hangar and out of it, what is built in there, the shots
// that only such a ship has, and how a bot flies it.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kPi = 3.14159265f, kTwoPi = 6.2831853f;
constexpr float kGlance = .35f;                // seconds of each choice in which a press doesn't count yet, so that one isn't taken for two
constexpr float kCursor = 14;                  // metres per second that the move keys carry the chosen place
constexpr float kSeekFar = 11, kSeekWide = 1.35f;     // a shot that seeks sees this far, and so far to either side
int count(const Fighter& f) { return int(std::count_if(std::begin(f.refits), std::end(f.refits), [](uint8_t r) { return r != kNoCard; })); }
}  // namespace

bool World::rebuilt(const Fighter& f, int slot) const {
  const std::vector<RefitDef>& all = def(f.self).hangar.refits;
  for (size_t r = 0; r < all.size(); ++r) if (f.fitted[r] && all[r].slot == slot && (all[r].count > 0 || all[r].fan > 0 || all[r].seek > 0)) return true;
  return false;
}
Effect World::refitted(const Fighter& f, int slot, Effect e) const {
  if (e.kind != EffectKind::Projectile || e.there) return e;
  const std::vector<RefitDef>& all = def(f.self).hangar.refits;
  for (size_t r = 0; r < all.size(); ++r) if (f.fitted[r] && all[r].slot == slot) e.count += all[r].count * f.fitted[r], e.fan += all[r].fan * float(f.fitted[r]), e.seek = std::max(e.seek, all[r].seek);
  return e;
}

void World::Ops::dock(Fighter& f) {
  const HangarDef& g = w.def(f.self).hangar;
  Memory& m = w.memory_[size_t(f.id)];
  emit(EventKind::Refitting, f, dirOf(f.facing), Slot::Ult);
  f.castSlot = -1, f.castTime = 0, f.vel = f.knock = {0, 0}, f.storm = 0, f.landing = f.pos, f.refit = 0;
  std::fill(std::begin(f.refits), std::end(f.refits), kNoCard);
  // What there is no more room for isn't offered, nor what is already there in the place of something else.
  std::vector<float> odds;
  for (size_t r = 0; r < g.refits.size(); ++r) odds.push_back(int(f.fitted[r]) < g.refits[r].most ? g.refits[r].weight : 0.f);
  for (uint8_t& to : f.refits) {
    if (std::none_of(odds.begin(), odds.end(), [](float o) { return o > 0; })) break;
    const int which = roll(odds.data(), int(odds.size()));
    to = uint8_t(which), odds[size_t(which)] = 0;
  }
  const bool any = f.refits[0] != kNoCard;
  f.bay = any ? Bay::Choosing : Bay::Placing, f.bayTime = any ? g.choose : g.place;
  m.nudge = 1;                                   // whichever way the stick is held just now, it has to be let go first
}

void World::Ops::fit(Fighter& f, int which) {
  const HangarDef& g = w.def(f.self).hangar;
  const int r = f.refits[std::clamp(which, 0, kOffered - 1)];
  if (r != kNoCard) {
    const RefitDef& d = g.refits[size_t(r)];
    const float before = w.most(f);
    ++f.fitted[r];
    if (d.pick > 0) {                            // what it takes the place of can come again
      for (size_t o = 0; o < g.refits.size(); ++o) if (int(o) != r && g.refits[o].pick > 0 && g.refits[o].slot == d.slot) f.fitted[o] = 0;
      f.pick[d.slot] = uint8_t(d.pick), f.cooldown[d.slot] = 0;
    }
    if (const float more = w.most(f) - before; more > 0) f.health += more;
    Event& e = emit(EventKind::Fitted, f, dirOf(f.facing), d.slot);
    e.pick = r, e.amount = float(f.fitted[r]), e.fx = d.id;
  }
  f.bay = Bay::Placing, f.bayTime = g.place;
}

void World::Ops::launch(Fighter& f) {
  const float width = w.def(f.def).width();
  const glm::vec2 way = glm::clamp(f.landing, -w.arena().half + width, w.arena().half - width) - f.pos;
  const float reach = w.def(f.self).hangar.reach;
  for (int k = 0; k <= 10; ++k) {                // the free ground next to it may lie outside the circle, then nearer and nearer to where it left
    f.landing = freeSpot(w.ground(), f.pos + way * (1 - .1f * float(k)), width);
    if (glm::distance(f.landing, f.pos) <= reach + .01f) break;
  }
  f.pos = f.landing, f.bay = Bay::Arriving, f.bayTime = w.def(f.self).hangar.arrive;
  emit(EventKind::Inbound, f, dirOf(f.facing), Slot::Ult).amount = f.bayTime;
}

void World::Ops::hangar(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  const CharacterDef& d = w.def(f.def);
  bool pressed[kInputSlots];
  for (int s = 0; s < kInputSlots; ++s) pressed[s] = in.hold[s] && !m.held[s], m.held[s] = m.spent[s] = in.hold[s], m.buffer[s] = m.queue[s] = 0;
  items(f, in, false);
  if (w.ability(f, Slot::Attack).shells > 0) load(f);
  if (w.ability(f, Slot::Attack).heat.exists()) cool(f);
  f.vel = f.knock = {0, 0}, f.perch = 0, f.air = kStep, f.lift = 1;
  f.invulnerable = std::max(f.invulnerable, 2 * kStep);
  f.bayTime = std::max(0.f, f.bayTime - kStep);
  const HangarDef& g = w.def(f.self).hangar;
  const bool over = w.phase_ != Phase::Fighting;           // nobody left to come back to: at once, and where it was
  if (f.bay == Bay::Choosing && !over) {
    const int n = std::max(1, count(f));
    if (in.refit > 0 && int(in.refit) <= n) f.refit = uint8_t(in.refit - 1);
    const int8_t way = in.move.x > .5f ? 1 : in.move.x < -.5f ? -1 : 0;
    if (way != 0 && m.nudge == 0) f.refit = uint8_t((f.refit + way + n) % n);
    m.nudge = way;
    int taken = f.bayTime <= 0 || pressed[Slot::Attack] ? int(f.refit) : -1;
    constexpr int kKeys[kOffered] = {Slot::Skill, Slot::Skill2, Slot::Skill3};
    for (int i = 0; i < n; ++i) if (pressed[kKeys[i]]) taken = i;
    if (taken >= 0 && (f.bayTime <= 0 || g.choose - f.bayTime >= kGlance)) fit(f, taken), m.aimed = in.aim;
    return;
  }
  if (f.bay == Bay::Placing && !over) {
    if (glm::length(in.move) > .1f) f.landing += in.move * (kCursor * kStep);
    else if (glm::distance(in.aim, m.aimed) > .01f) f.landing = in.aim;
    m.aimed = in.aim;
    if (const float far = glm::distance(f.landing, f.pos); far > g.reach) f.landing = f.pos + (f.landing - f.pos) * (g.reach / far);
    f.landing = glm::clamp(f.landing, -w.arena().half + d.width(), w.arena().half - d.width());
    if (f.bayTime <= 0 || (g.place - f.bayTime >= kGlance && (pressed[Slot::Attack] || pressed[Slot::Ult]))) launch(f);
    return;
  }
  if (f.bayTime > 0 && !over) return;
  f.bay = Bay::Out, f.bayTime = 0, f.air = 0, f.lift = 0;
  if (overlaps(w.ground(), f.pos, d.width() - .004f, true)) f.pos = freeSpot(w.ground(), f.pos, d.width());
  f.cooldown[Slot::Ult] = w.cooldown(f, Slot::Ult, 0);     // it begins to wait now
  emit(EventKind::Arrived, f, dirOf(f.facing), Slot::Ult);
}

// ---- shots
// Somebody flat turns by a quarter when its player says so, and never otherwise.
void World::Ops::heading(Fighter& f, const Input& in) {
  if (f.act == Act::Dead || f.stunned > 0 || f.entering > 0) return;
  if (in.turn != 0 && !in.draft) f.nose = uint8_t((f.nose + (in.turn > 0 ? 1 : 3)) & 3);
}

void World::Ops::detonate(Fighter& f, const Effect& e) {
  Memory& m = w.memory_[size_t(f.id)];
  uint64_t struck = 0;                           // everybody once, however many go off
  std::vector<glm::vec2> places;
  for (const Projectile& p : w.projectiles_) {
    if (!bursts(f, p)) continue;
    m.boom = p.pos;
    const glm::vec2 way = norm(p.vel, f.castDir), c = p.pos - way * .1f;
    Event& ev = emit(EventKind::Detonated, f, way, f.castSlot);
    ev.pos = p.pos, ev.amount = e.radius, ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick;
    for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, c); glm::distance(near, c) <= e.radius) strike(t, f, e.damage, near, norm(near - c, way));
    places.push_back(c);
    for (const Fighter& t : w.fighters_) {
      if ((struck >> unsigned(t.id) & 1) || !canHit(f.team, t) || t.up() || glm::distance(w.flesh(t, c), c) > e.radius + w.def(t.def).radius || !sees(c, t.pos)) continue;
      struck |= uint64_t(1) << unsigned(t.id);
      hits.push_back({f.id, t.id, f.castSlot, norm(t.pos - c, way), e});
    }
  }
  for (const glm::vec2 c : places) blast(c, e.radius, blowOf(e, f.id, f.castSlot), e.damage);      // after that: a wall that breaks has still kept off this blast
  std::erase_if(w.projectiles_, [&](const Projectile& p) { return bursts(f, p); });
}

void World::Ops::seek(Projectile& p) {
  const glm::vec2 way = norm(p.vel, {0, 1});
  const Fighter* best = nullptr;
  float least = kSeekFar, by = 0;
  for (const Fighter& t : w.fighters_) {
    if (!canHit(p.team, t) || t.up() || (p.hitMask >> unsigned(t.id) & 1)) continue;
    const glm::vec2 to = t.pos - p.pos;
    const float far = glm::length(to), off = std::remainder(angleOf(to) - angleOf(way), kTwoPi);
    if (far > kSeekFar || far < .05f || std::abs(off) > kSeekWide || far * (1 + std::abs(off)) >= least || !w.clearSight(p.pos, t.pos)) continue;
    least = far * (1 + std::abs(off)), best = &t, by = off;
  }
  if (!best) return;
  const float most = p.effect.seek * kStep;
  p.vel = dirOf(angleOf(way) + std::clamp(by, -most, most)) * glm::length(p.vel);
}

// ---- bots
void World::Ops::choose(const Fighter& self, Input& in) {
  const HangarDef& g = w.def(self.self).hangar;
  const Memory& m = w.memory_[size_t(self.id)];
  if (self.bay == Bay::Choosing) {
    if (g.choose - self.bayTime < 1.2f) return;
    int best = 0;
    for (int i = 0; i < count(self); ++i) if (g.refits[self.refits[i]].weight > g.refits[self.refits[best]].weight + .01f) best = i;
    in.refit = uint8_t(best + 1), in.hold[Slot::Attack] = !m.held[Slot::Attack];
    return;
  }
  if (self.bay != Bay::Placing) return;
  // Level with where the opponent was last seen, with a free line to it, or as close to that as the circle lets it.
  in.aim = self.pos;
  float best = -1e9f;
  for (int i = 0; i < 25; ++i) {                 // a ring of twelve, half as far out as well, and where it was
    const glm::vec2 at = self.pos + dirOf(float(i) * kTwoPi / 12) * (i == 24 ? 0.f : i < 12 ? g.reach * .98f : g.reach * .5f), to = m.seenPos - at;
    if (std::abs(at.x) > w.arena().half.x - 1 || std::abs(at.y) > w.arena().half.y - 1 || overlaps(w.ground(), at, w.def(self.def).width() + .1f, true)) continue;
    const float worth = (w.clearSight(at, m.seenPos) ? 4.f : 0.f) + (w.outside(at) ? 0.f : 40.f) - std::abs(to.y) - .5f * std::abs(std::abs(to.x) - 7) - (glm::length(to) < 3.5f ? 5.f : 0.f);
    if (worth > best) best = worth, in.aim = at;
  }
  if (w.outside(in.aim) && !w.hunger()) in.aim = w.maw_.end;
  in.hold[Slot::Attack] = g.place - self.bayTime > .9f && !m.held[Slot::Attack];
}

// Its guns only shoot to the left and to the right, so it wants to be level with the opponent, and some way off.
void World::Ops::pilot(const Fighter& self, const Fighter& foe, Input& in, bool sight) {
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const float body = me.width() - .03f;
  const glm::vec2 to = m.seenPos - self.pos, nose = self.ahead();
  const float along = glm::dot(to, nose), across = std::abs(to.x * nose.y - to.y * nose.x);
  const float dist = glm::length(to), side = to.x < 0 ? -1.f : 1.f, wide = w.def(foe.def).radius;
  const Effect& shot = w.ability(self, Slot::Attack).effects.front();
  const auto clear = [&](glm::vec2 at) { return !sweepCircle(w.ground(), self.pos, at, body, true).hit; };
  if (m.evade <= 0) {
    glm::vec2 goal = m.seenPos;
    if (m.visible) {
      float least = 1e9f;
      const float want = std::clamp(shot.range * (self.reload > 0 || self.seized ? .85f : .55f), 3.5f, 9.f), lead = m.seenPos.y + m.seenVel.y * (.3f * m.lead);
      for (const float x : {-1.f, 1.f}) for (const float share : {1.f, .72f, .5f}) {
        const glm::vec2 at{m.seenPos.x + x * want * share, lead};
        if (std::abs(at.x) > w.arena().half.x - .8f || overlaps(w.ground(), at, me.width(), true) || !w.clearSight(at, m.seenPos)) continue;
        const float cost = glm::distance(at, self.pos) + (1 - share) * 5 + (x * side > 0 ? 6.f : 0.f);
        if (cost < least) least = cost, goal = at;
      }
      goal.y += m.strafe * .22f;                 // never quite still
    }
    if (glm::distance(goal, self.pos) < .25f) goal = self.pos;
    if (goal != self.pos && !clear(goal)) {
      m.pathTime -= kStep;
      if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) m.pathTime = .2f, m.waypoint = waypoint(self.pos, goal, body);
      goal = m.waypoint;
    }
    if (const glm::vec2 way = goal - self.pos; glm::length(way) > .05f) in.move = way / std::max(.35f, glm::length(way));
  }
  m.heading = in.move;
  m.stuckTime += kStep;
  if (glm::length(in.move) < .1f || self.stunned > 0 || glm::distance(self.pos, m.stuckPos) > .3f) m.stuckTime = 0, m.stuckPos = self.pos;
  if (m.stuckTime > .6f) m.stuckTime = 0, m.evadeDir = dirOf(random(0, kTwoPi)), m.evade = .3f, m.pathTime = 0;
  in.aim = self.pos + glm::vec2((m.visible ? side : in.move.x < -.1f ? -1.f : in.move.x > .1f ? 1.f : sinOf(self.facing)) * 5.f, m.visible ? to.y : 0.f);
  if (m.visible) {                               // up or down only for somebody who is right there, and not at once
    const bool upright = std::abs(to.x) < wide + .5f && std::abs(to.y) > 1.6f * std::abs(to.x) + .8f;
    const int by = ((upright ? (to.y < 0 ? 1 : 3) : to.x < 0 ? 2 : 0) - self.nose + 4) % 4;
    if (by != 0 && random(0, 1) < (upright ? .07f : .16f)) in.turn = by == 3 ? -1 : 1;
  }
  if (self.castSlot >= 0 && self.castSlot != Slot::Attack) return;
  const auto can = [&](int s) { return me.abilities[s].exists() && w.ready(self, s) && !m.held[s]; };
  const float reach = w.stormReach(self);
  for (const int s : {int(Slot::Skill3), int(Slot::Skill2), int(Slot::Ult), int(Slot::Skill)}) {
    if (!can(s)) continue;
    const Effect& e = w.ability(self, s).effects.front();
    const Extent by = w.extent(self, s);
    if (e.kind == EffectKind::Detonate) {        // as close to them as it gets
      for (const Projectile& p : w.projectiles_) if (bursts(self, p) && m.visible) {
        const glm::vec2 there = m.seenPos - p.pos;
        if (const float far = glm::length(there); far < e.radius * by.size * .8f && (far < 1.1f || glm::dot(there, p.vel) < glm::length(p.vel) * .8f) && w.clearSight(p.pos, m.seenPos)) return void(in.hold[s] = m.skill || far < 1);
      }
    } else if (e.kind == EffectKind::Storm) {
      int coming = 0;
      for (const Projectile& p : w.projectiles_) coming += p.team != self.team && glm::distance(p.pos, self.pos) < 5 && glm::dot(self.pos - p.pos, p.vel) > 0;
      const float room = 6 * sweepCircle(w.ground(), m.seenPos, m.seenPos + glm::vec2(side * 6, 0), wide, true).t;
      if (m.visible && m.skill && foe.height <= 0 && ((dist < reach * .8f && (room < 3.5f || dist < 2.4f)) || (coming >= 2 && dist < 9))) return void(in.hold[s] = true);
    } else if (e.kind == EffectKind::Refit) {
      if (m.skill && (!m.visible || self.health < w.most(self) * .6f || dist > 5)) return void(in.hold[s] = true);
    } else if (m.skill && m.visible && sight && foe.height < Fighter::kHigh) {
      const bool ahead = w.ability(self, s).forward;
      if (dist > e.range * by.range * .85f || (ahead && (along < 0 || across > wide + e.radius * .7f))) continue;
      const glm::vec2 at = m.seenPos + m.seenVel * (dist / std::max(1.f, e.speed) * m.lead) - self.pos;
      if (!ahead) in.aim = self.pos + glm::vec2(at.x * cosOf(m.aimError) - at.y * sinOf(m.aimError), at.y * cosOf(m.aimError) + at.x * sinOf(m.aimError));
      return void(in.hold[s] = true);
    }
  }
  if (m.attack && m.visible && sight && foe.height < Fighter::kHigh && along > 0 && across < wide + .45f + std::abs(m.aimError) && along < shot.range * .95f) in.hold[Slot::Attack] = true;
}
}  // namespace vor
