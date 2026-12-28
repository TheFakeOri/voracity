#include "ops.h"
#include <algorithm>
#include <cmath>
// How a creature serves whoever called it: it goes for the nearest opponent its side can see and otherwise stays close to its owner.
namespace vor {
namespace {
constexpr float kDt = World::kStep, kHeel = 2.2f;
}

// Whom one of a swarm hunts: whoever is close, but not all of them the same one while there are others. It remembers for a moment somebody who
// has gone out of sight, so a pillar is no way out, a longer way around one is.
const Fighter* World::Ops::quarry(const Fighter& self, const Fighter& owner) {
  constexpr float kRecalls = 1.2f, kShare = 2.2f, kStays = 1.5f;
  Memory& m = w.memory_[size_t(self.id)];
  const Fighter* best = nullptr;
  float least = 1e9f;
  for (const Fighter& o : w.fighters_) {
    if (o.team == self.team || o.act == Act::Dead || o.entering > 0) continue;
    if (o.wild() && (w.memory_[size_t(o.id)].target < 0 || w.fighters_[size_t(w.memory_[size_t(o.id)].target)].team != self.team)) continue;
    if (o.id != m.target || m.lost >= kRecalls) if (!w.canSee(self, o) && !w.canSee(owner, o)) continue;
    float score = glm::distance(o.pos, self.pos) + (o.brain == Brain::Creature ? 4.f : 0.f) - (o.id == m.target ? kStays : 0.f);
    for (const Fighter& s : w.fighters_) if (s.owner == self.owner && s.id != self.id && s.act != Act::Dead && w.memory_[size_t(s.id)].target == o.id) score += kShare;
    if (score < least) best = &o, least = score;
  }
  m.lost = best && best->id == m.target && !w.canSee(self, *best) && !w.canSee(owner, *best) ? m.lost + .2f : 0.f;
  return best;
}

Input World::Ops::serve(const Fighter& self) {
  Input in;
  in.aim = self.pos + dirOf(self.facing);
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || self.entering > 0 || w.phase_ != Phase::Fighting) return in;
  const CharacterDef& me = w.def(self.def);
  const bool wild = self.wild();
  const Fighter& owner = wild ? self : w.fighters_[size_t(self.owner)];      // a wild one has only itself to look after
  if (self.fly) return attend(self, owner);
  if (self.twin) return lent(self, owner);

  m.seenAge -= kDt;
  if (m.seenAge <= 0 && wild) {
    m.seenAge = .2f;
    const Fighter* foe = prey(self);
    m.target = foe ? foe->id : -1;
  } else if (m.seenAge <= 0 && me.summon.hover > 0) {
    m.seenAge = .2f;
    const Fighter* foe = quarry(self, owner);
    m.target = foe ? foe->id : -1;
  } else if (m.seenAge <= 0) {
    m.seenAge = .2f;
    const Fighter* foe = nullptr;
    float best = 1e9f;
    for (const Fighter& o : w.fighters_) {
      if (o.team == self.team || o.act == Act::Dead || o.entering > 0 || (!w.canSee(self, o) && !w.canSee(owner, o))) continue;
      const float score = glm::distance(o.pos, self.pos) + (o.brain == Brain::Creature ? 2.5f : 0.f) - (o.id == m.target ? 1.f : 0.f);
      if (score < best) foe = &o, best = score;
    }
    m.target = foe ? foe->id : -1;
  }
  const Fighter* foe = m.target >= 0 && w.fighters_[size_t(m.target)].act != Act::Dead ? &w.fighters_[size_t(m.target)] : nullptr;
  // One of a swarm goes round its target until it can strike again, and round its owner while there is nobody to hunt. Each has its own place in the ring.
  const float round = me.summon.hover > 0 ? 1.3f * self.life + 2.3999632f * float(self.id) : 0.f;
  const bool circles = me.summon.hover > 0 && (!foe || self.cooldown[Slot::Attack] > .15f);
  const glm::vec2 goal = circles ? (foe ? foe->pos : owner.pos) + dirOf(round) * me.summon.hover : foe ? foe->pos : wild ? stroll(self) : owner.pos, to = goal - self.pos, dir = norm(to, dirOf(self.facing));
  const float dist = glm::length(to), gap = foe ? glm::distance(foe->pos, self.pos) - w.def(foe->def).radius : dist;

  float near = 1e9f;                             // comes this close: the shortest reach of its attack
  const auto ready = [&](int slot) {
    const AbilityDef& a = me.abilities[slot];
    if (!a.exists()) return false;
    float reach = 0;
    bool harms = false;
    for (const Effect& e : a.effects) {
      harms |= e.damage > 0 || e.slow > 0 || e.stun > 0 || e.blind > 0;
      reach = std::max(reach, e.kind == EffectKind::AreaBurst ? e.range + e.radius * .75f : e.range);
    }
    if (slot == Slot::Attack) near = reach;
    if (self.cooldown[slot] > 0 || self.castSlot >= 0) return false;
    if (!harms) return owner.act != Act::Dead && (foe || glm::distance(owner.pos, self.pos) < 8);   // something for its owner
    return foe && gap < reach * .92f && ((me.summon.flies && me.summon.hover <= 0) || sees(self.pos, foe->pos));
  };
  const bool attack = ready(Slot::Attack);
  if (foe) in.aim = foe->pos + foe->vel * .12f;
  if (circles || dist > (foe ? near * .7f + w.def(foe->def).radius : wild ? .3f : kHeel)) {
    if (me.summon.flies || !sweepCircle(w.ground(), self.pos, goal, me.width() - .03f, true).hit) {
      in.move = circles ? dir * std::min(1.f, dist * 2) : dir;
    } else {
      m.pathTime -= kDt;
      if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .3f) m.pathTime = .25f, m.waypoint = waypoint(self.pos, goal, me.width() - .03f);
      in.move = norm(m.waypoint - self.pos, dir);
    }
    if (!foe) in.aim = self.pos + in.move * 3.f;
    if (!foe && wild && dist < 2.f) in.move *= .4f;           // in no hurry at home
  }
  for (const int s : {int(Slot::Ult), int(Slot::Skill2), int(Slot::Skill)}) if (ready(s)) { in.hold[s] = true; return in; }
  if (attack) in.hold[Slot::Attack] = true;
  // Something the other side built is in the way.
  if (!attack && foe && self.cooldown[Slot::Attack] <= 0)
    if (const Sweep s = sweepCircle(w.ground(), self.pos, self.pos + dir * near, .1f, true); s.built >= 0) in.aim = self.pos + dir * near, in.hold[Slot::Attack] = true;
  return in;
}
}  // namespace vor
