#include "ops.h"
#include <algorithm>
#include <cmath>
// A swarm, see SwarmDef: changing from one body to the next, telling them where to wait, hatching, moving on while the world is slow, and what the
// bodies do that nobody flies.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kPi = 3.14159265f, kTwoPi = 6.2831853f;
constexpr float kSeries = 1.3f;                // seconds in which the next change goes to a body that wasn't flown just before
constexpr float kFlit = .35f;                  // seconds a wish to change waits for the end of whatever is in its way
constexpr float kUrgent = .6f;                 // without any body the next one comes so much faster
constexpr float kNowhere = .6f;                // seconds it is nowhere at least
constexpr float kStartled = 1.5f;             // seconds before the same opponent can be taken by surprise again
constexpr float kScreen = 13;                 // metres: what is farther away than this is out of the picture for most
constexpr float kForgets = .5f;               // a body that was in view for long is a surprise again once it has been out of sight for this and a bit more
constexpr float kCorner = .5f;                // cosine of how far from the middle of the view somebody in first person still notices things
constexpr float kAstray = 4.5f;               // metres: a bot calls the others when one of them is farther away
constexpr uint8_t kAttackKey = 1, kPostKey = 2, kChangeKey = 4;
uint64_t bit(int id) { return uint64_t(1) << unsigned(id); }
}  // namespace

int World::bodies(const Fighter& f) const {
  return int(f.act != Act::Dead && f.bay != Bay::Gone) + int(std::count_if(fighters_.begin(), fighters_.end(), [&](const Fighter& o) { return o.fly && o.owner == f.id && o.act != Act::Dead; }));
}
float World::slipReach(const Fighter& f) const {
  return f.slip <= 0 ? 0.f : def(f.def).radius + (f.slipFor - f.slip) * def(f.def).speed * def(f.self).swarm.quick * (1 + stats(f).speed + f.haste);
}
const Fighter* World::nextBody(const Fighter& f, glm::vec2 aim, uint64_t but) const {
  const Fighter* foe = nullptr;                  // only one the player knows about, or the choice would give somebody away
  for (const Fighter& o : fighters_)
    if (o.team != f.team && !o.wild() && o.act != Act::Dead && o.entering <= 0 && (!foe || glm::distance(o.pos, f.pos) < glm::distance(foe->pos, f.pos)) && canSee(f, o)) foe = &o;
  const glm::vec2 to = foe ? foe->pos : aim;
  const Fighter* best = nullptr;
  const auto cost = [&](const Fighter& o) { return glm::distance(o.pos, to) + (o.entering > 0 ? 1000.f : 0.f); };       // one that is only just hatching if there is no other
  for (const Fighter& o : fighters_) if (o.fly && o.owner == f.id && o.act != Act::Dead && o.health > 0 && !(but & bit(o.id)) && (!best || cost(o) < cost(*best))) best = &o;
  return best;
}
const Fighter* World::toPost(const Fighter& f, glm::vec2 aim) const {
  if (f.posting <= 0) return nullptr;
  const Fighter* best = nullptr;
  for (const Fighter& o : fighters_) if (o.fly && o.owner == f.id && o.act != Act::Dead && !o.told && (!best || glm::distance(o.pos, aim) + .3f < glm::distance(best->pos, aim))) best = &o;
  return best;
}
float World::hatchesIn(const Fighter& f) const { return f.bay != Bay::Gone || f.act == Act::Dead ? 0.f : std::max(f.cooldown[Slot::Skill2] / (1 + kUrgent), kNowhere - f.bayTime); }
bool World::swarmSees(const Fighter& f, glm::vec2 p, float radius) const {
  const float far = def(f.self).swarm.sight + radius;
  return std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& o) { return o.fly && o.owner == f.id && o.act != Act::Dead && glm::distance(o.pos, p) < far && clearSight(o.pos, p); });
}

bool World::Ops::hatch(Fighter& f, glm::vec2 at, float enter) {
  if (w.bodies(f) >= w.def(f.self).swarm.most) return false;
  const auto seat = std::find_if(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& o) { return o.fly && o.owner == f.id && o.act == Act::Dead; });
  if (seat == w.fighters_.end()) return false;
  const CharacterDef& d = w.def(seat->self);
  Fighter c;
  c.id = seat->id, c.owner = f.id, c.team = f.team, c.brain = Brain::Creature, c.def = c.self = seat->self, c.home = f.home, c.called = int8_t(Slot::Skill2), c.fly = true;
  c.pos = c.post = c.castPoint = freeSpot(w.ground(), at, d.width());
  c.castDir = dirOf(f.facing), c.facing = f.facing;
  c.health = w.bodyOf(f), c.life = d.summon.life, c.entering = c.invulnerable = enter;
  *seat = c;
  w.memory_[size_t(c.id)] = Memory{};
  equip(*seat);
  emit(EventKind::Summoned, *seat, c.castDir, Slot::Skill2).other = f.id;
  return true;
}

void World::Ops::muster(Fighter& f) {
  if (!w.swarms(f) || f.act == Act::Dead) return;
  const SwarmDef& s = w.def(f.self).swarm;
  for (int i = 1; i < s.start; ++i) hatch(f, f.pos + dirOf(f.facing + kPi + (float(i) - .5f * float(s.start)) * 1.1f) * s.apart, 0);
}

// The two change places. What one body suffers from stays with that body; keys, items and cooldowns stay with the player.
void World::Ops::fly(Fighter& f, Fighter& to, bool dead) {
  Memory &m = w.memory_[size_t(f.id)], &other = w.memory_[size_t(to.id)];
  const glm::vec2 was = f.pos;
  to.vel = f.vel;                                // the player goes on as they were going, in the other body
  std::swap(f.pos, to.pos), std::swap(f.knock, to.knock), std::swap(f.facing, to.facing), std::swap(f.lasting, to.lasting);
  std::swap(f.invulnerable, to.invulnerable), std::swap(f.entering, to.entering), std::swap(f.spent, to.spent), std::swap(f.body, to.health), std::swap(f.noticed, to.noticed), std::swap(f.crowd, to.crowd), std::swap(f.startled, to.startled), std::swap(m.flinch, other.flinch);
  f.castSlot = to.castSlot = -1, f.castTime = to.castTime = 0;
  f.castDir = dirOf(f.facing), to.castDir = dirOf(to.facing);
  other.lastHitBy = m.lastHitBy;
  to.post = to.pos, to.along = to.kept = false;  // the one that is left behind stays there, unless the other one is close
  for (Fighter& o : w.fighters_) if (o.along && o.owner == f.id && glm::distance(o.pos, f.pos) > w.def(f.self).swarm.joins) o.along = false, o.post = o.pos;      // they were with the other one
  f.fresh = dead ? 0 : w.def(f.self).swarm.unseen;
  sum(f), sum(to);
  Event& e = emit(EventKind::Flown, f, dirOf(f.facing));
  e.other = to.id, e.pos = was, e.amount = dead;
}

void World::Ops::fallen(Fighter& f) {
  endDash(f);
  f.castSlot = -1, f.castTime = 0, f.body = 0;
  if (const Fighter* next = w.nextBody(f, f.pos + dirOf(f.facing) * 3.f)) {
    Fighter& to = w.fighters_[size_t(next->id)];
    fly(f, to, true);
    if (to.spent) to.spent = false, dismiss(to);
    w.memory_[size_t(f.id)].flown = 0;
    return;
  }
  Event& e = emit(EventKind::Fallen, f, dirOf(f.facing));
  e.amount = f.spent;
  cure(f);
  f.spent = false, f.posting = f.slip = f.fresh = 0, f.vel = f.knock = {0, 0}, f.landing = f.pos;
  f.bay = Bay::Gone, f.bayTime = 0;
}

// A place of its own for each of them close to this one.
glm::vec2 World::Ops::around(glm::vec2 p, const Fighter& body) const {
  return freeSpot(w.ground(), p + dirOf(2.3999632f * float(body.id)) * w.def(w.fighters_[size_t(body.owner)].self).swarm.apart, w.def(body.def).width() + .02f);
}
// Where the safe area is closest to that place.
glm::vec2 World::Ops::sheltered(glm::vec2 p) const {
  return w.outside(p) && !w.hunger() ? w.maw_.now.pos + norm(p - w.maw_.now.pos, {0, 1}) * (w.maw_.now.radius * .9f) : p;
}

// Nothing is left of it but the wish to go on: the next one hatches by itself, close to where the last one fell and where the pointer is.
void World::Ops::unhatched(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  for (int s = 0; s < kInputSlots; ++s) m.held[s] = in.hold[s], m.spent[s] = s != Slot::Attack && in.hold[s], m.buffer[s] = m.queue[s] = 0;
  items(f, in, false);
  f.vel = f.knock = {0, 0}, f.perch = 0, f.air = kStep, f.lift = 1;
  f.invulnerable = std::max(f.invulnerable, 2 * kStep);
  f.bayTime += kStep;
  const SwarmDef& s = w.def(f.self).swarm;
  const glm::vec2 way = in.aim - f.pos;
  f.landing = glm::clamp(f.pos + way * std::min(1.f, s.reach / std::max(.01f, glm::length(way))), -w.arena().half + 1.f, w.arena().half - 1.f);
  f.landing = sheltered(f.landing);
  f.cooldown[Slot::Skill2] = std::max(0.f, f.cooldown[Slot::Skill2] - kUrgent * kStep);
  if ((f.cooldown[Slot::Skill2] <= 0 && f.bayTime >= kNowhere) || w.phase_ != Phase::Fighting) emerge(f);
}
void World::Ops::emerge(Fighter& f) {
  f.bay = Bay::Out, f.bayTime = 0, f.air = 0, f.lift = 0;
  f.pos = freeSpot(w.ground(), f.landing, w.def(f.def).width());
  f.body = w.bodyOf(f), f.noticed.clear(), f.entering = kHatching, f.invulnerable = std::max(f.invulnerable, kHatching);
  f.cooldown[Slot::Skill2] = w.cooldown(f, Slot::Skill2, 0);
  emit(EventKind::Emerged, f, dirOf(f.facing), Slot::Skill2).amount = kHatching;
}

// Whoever is really close flies along. After a slip they are left behind: they would show where it went.
void World::Ops::company(Fighter& f) {
  const SwarmDef& s = w.def(f.self).swarm;
  const bool lost = f.slip > 0 || f.bay != Bay::Out;
  for (Fighter& o : w.fighters_) {
    if (!o.fly || o.owner != f.id || o.act == Act::Dead) continue;
    const float far = glm::distance(o.pos, f.pos);
    if (o.along) {
      if (lost || far > s.loses) o.along = false, o.post = o.pos;
    } else if (o.kept) {                         // not on its way there, and not before the player has been away
      o.kept = lost || glm::distance(o.pos, sheltered(o.post)) > .5f || glm::distance(f.pos, o.post) < s.joins * 1.7f;
    } else o.along = !lost && far < s.joins;
  }
}

void World::Ops::slip(Fighter& f) {
  const float all = w.slipTime(f);
  emit(EventKind::Slipped, f, f.castDir, f.castSlot).amount = all;
  f.castSlot = -1, f.castTime = 0;
  f.slip = f.slipFor = all, f.slipFrom = f.pos;
  f.invulnerable = std::max(f.invulnerable, all + kStep);
}

void World::Ops::swarm(Fighter& f, Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  const uint8_t now = uint8_t((in.hold[Slot::Attack] ? kAttackKey : 0) | (in.hold[Slot::Skill3] ? kPostKey : 0) | (in.grow ? kChangeKey : 0)), pressed = uint8_t(now & ~m.keys);
  m.keys = now;
  in.grow = false;
  company(f);
  if (!(now & kAttackKey)) m.clicked = false;
  if (m.clicked) in.hold[Slot::Attack] = false;
  if (f.act == Act::Dead) return;
  const auto count = [](float& t) { t = t > kStep * 1.001f ? t - kStep : 0; };
  if (f.slip > 0) if (count(f.slip); f.slip <= 0) f.noticed.clear(), emit(EventKind::SlipOver, f, dirOf(f.facing));      // nobody knows it is there
  count(f.entering), count(f.fresh), count(m.series), count(m.flit);
  if (m.series <= 0) m.flown = 0;
  if (w.phase_ != Phase::Fighting || f.bay != Bay::Out) { f.posting = 0; return; }
  count(f.frenzy);

  if (f.posting > 0) {
    count(f.posting);
    const auto call = [&](int s) { return in.hold[s] && !m.held[s]; };
    if ((pressed & kPostKey) && !f.charted) {    // the same key again: now on the whole map
      f.charted = true, f.posting = w.ability(f, Slot::Skill3).effects.front().duration, m.spent[Slot::Skill3] = true;
      emit(EventKind::Unrolled, f, dirOf(f.facing), Slot::Skill3);
    } else if (pressed & kPostKey) {             // and once more: all that have no new place yet come here
      f.posting = 0, m.spent[Slot::Skill3] = true;
      for (Fighter& o : w.fighters_) if (o.fly && o.owner == f.id && o.act != Act::Dead && !o.told) o.told = o.kept = true, o.along = false, o.post = around(f.pos, o);
      emit(EventKind::Recalled, f, dirOf(f.facing), Slot::Skill3);
    } else if ((pressed & kChangeKey) || call(Slot::Skill) || call(Slot::Skill2) || call(Slot::Dash) || call(Slot::Ult)) {
      f.posting = 0;
    } else if (const Fighter* next = pressed & kAttackKey ? w.toPost(f, in.aim) : nullptr) {
      Fighter& o = w.fighters_[size_t(next->id)];
      int nth = 1;
      for (const Fighter& t : w.fighters_) nth += t.fly && t.owner == f.id && t.act != Act::Dead && t.told;
      o.told = o.kept = true, o.along = false, o.post = freeSpot(w.ground(), glm::clamp(in.aim, -w.arena().half, w.arena().half), w.def(o.def).width() + .02f);
      Event& e = emit(EventKind::Posted, f, norm(o.post - o.pos, dirOf(o.facing)), Slot::Skill3);
      e.other = o.id, e.pos = o.post, e.pick = nth;
      f.posting = w.toPost(f, in.aim) ? w.ability(f, Slot::Skill3).effects.front().duration : 0.f;
      m.clicked = true;
    }
    in.hold[Slot::Attack] = false;
  } else if (pressed & kChangeKey) {
    m.flit = kFlit;
  }
  if ((m.flit > 0 || (in.turn != 0 && !in.draft)) && f.slip <= 0 && (f.castSlot < 0 || f.castTime >= w.casting(f).castTime)) {
    const Fighter* to = nullptr;
    if (m.flit > 0) {
      to = w.nextBody(f, in.aim, m.flown);
      if (!to && m.flown) m.flown = 0, to = w.nextBody(f, in.aim);
    } else {                                     // one after the other
      const int n = int(w.fighters_.size());
      for (int i = 1; i <= n && !to; ++i) {
        const Fighter& o = w.fighters_[size_t(((m.nth + (in.turn > 0 ? i : -i)) % n + n) % n)];
        if (o.fly && o.owner == f.id && o.act != Act::Dead && o.entering <= 0) to = &o;
      }
      if (to) m.nth = to->id;
    }
    m.flit = 0;
    if (to) fly(f, w.fighters_[size_t(to->id)], false), m.flown |= bit(to->id), m.series = kSeries;
  }
  in.turn = 0;
}

// ---- the sting: in and out again, see AbilityDef::lunge
constexpr float kHelp = .82f, kBack = .20f, kReturns = .45f;      // cosine of how far beside the pointer an opponent may be to be darted at; seconds of the way back, and how much of the way that is
void World::Ops::lunge(Fighter& f, const AbilityDef& a) {
  const float reach = a.effects.front().range;
  float far = a.lunge * .7f, best = a.lunge + reach;
  const glm::vec2 aimed = f.castDir;
  for (const Fighter& t : w.fighters_) {
    if (!canHit(f.team, t) || t.up()) continue;
    const glm::vec2 way = t.pos - f.pos;
    const float gap = glm::length(way) - w.def(t.def).radius;
    if (gap > best || glm::dot(norm(way, aimed), aimed) < kHelp || !sees(f.pos, t.pos)) continue;
    best = gap, f.castDir = norm(way, aimed), far = glm::clamp(gap - reach * .4f, 0.f, a.lunge);
  }
  w.memory_[size_t(f.id)].castReach = far;
  f.castPoint = f.pos + f.castDir * far;
}
glm::vec2 World::Ops::darting(const Fighter& f) const {
  if (f.castSlot < 0 || w.casting(f).lunge <= 0 || w.anchored(f) > 0) return {0, 0};
  const float in = std::max(kStep, w.casting(f).effects.front().at), far = w.memory_[size_t(f.id)].castReach;
  if (f.castTime < in) return f.castDir * (far / in);
  const float t = (f.castTime - in) / kBack;     // fast at first
  return t < 1 ? f.castDir * (-far * kReturns * 2 * (1 - t) / kBack) : glm::vec2(0);
}

// ---- Dread, see SwarmDef
bool World::startles(const Fighter& body, const Fighter& victim) const {
  const Fighter& owner = body.fly ? fighters_[size_t(body.owner)] : body;
  const SwarmDef& s = def(owner.self).swarm;
  if (s.dreadIndex < 0 || s.startle <= 0 || victim.startled > 0 || victim.monster() || victim.wild()) return false;
  const size_t eyes = size_t(victim.fly ? victim.owner : victim.id);
  return body.fresh > 0 || (eyes < body.noticed.size() ? body.noticed[eyes] : 0.f) < s.unseen;
}
void World::Ops::startle(Fighter& victim, const Fighter& body, const Fighter& owner, const Effect& blow, int slot, glm::vec2 dir) {
  if (!w.startles(body, victim)) return;
  const SwarmDef& s = w.def(owner.self).swarm;
  victim.startled = kStartled;
  inflict(victim, s.dreadIndex, s.startle * (blow.spends ? 2 : 1), 0, 1, owner.id, slot);
  Event& e = emit(EventKind::Startled, owner, dir, slot);
  e.other = victim.id, e.pos = victim.pos, e.amount = float(w.stacks(victim, s.dreadIndex));
}
void World::Ops::dread() {
  for (Fighter& t : w.fighters_) if (t.startled > 0) t.startled = std::max(0.f, t.startled - kStep);
  for (const Fighter& f : w.fighters_) {
    const SwarmDef& s = w.def(f.self).swarm;
    if (s.dreadIndex < 0 || !w.swarms(f) || f.act == Act::Dead) continue;
    std::vector<Fighter*> bodies;                // those that are out in the open
    for (Fighter& o : w.fighters_) if ((o.id == f.id ? f.bay == Bay::Out : o.fly && o.owner == f.id) && o.act != Act::Dead) o.noticed.resize(w.fighters_.size()), bodies.push_back(&o);
    for (Fighter& t : w.fighters_) {
      if (t.team == f.team || t.monster() || t.wild() || t.act == Act::Dead) continue;
      const CharacterDef& d = w.def(t.def);
      int close = 0;
      for (Fighter* b : bodies) {
        const float far = glm::distance(b->pos, t.pos);
        bool seen = far < kScreen && b->slip <= 0 && b->entering <= 0 && (d.blind || w.canSee(t, *b));     // the blind hear them hum
        if (d.eyes.exists() && glm::dot(dirOf(t.facing), norm(b->pos - t.pos, dirOf(t.facing))) < kCorner) seen = false;      // behind the back of somebody in first person
        if (!t.fly) {
          float& n = b->noticed[size_t(t.id)];
          n = seen ? std::min(s.unseen + kForgets, n + kStep) : std::max(0.f, n - 1.5f * kStep);
        }
        close += seen && t.bay == Bay::Out && far < s.near + d.radius;
      }
      if (close < 2 || w.phase_ != Phase::Fighting) { t.crowd = std::max(0.f, t.crowd - kStep); continue; }
      for (Status& on : t.lasting) if (on.kind == s.dreadIndex) on.left = std::max(on.left, on.lasts);
      if ((t.crowd += s.crowd * float(close - 1) * kStep) < 1) continue;
      t.crowd -= 1;
      inflict(t, s.dreadIndex, 1, 0, 1, f.id, -1);
    }
  }
}

// A body that nobody flies comes along with the one that is flown, or waits at its post and only leaves it when the safe area does. During a Frenzy it hunts by itself.
Input World::Ops::attend(const Fighter& self, const Fighter& owner) {
  Input in;
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const SwarmDef& s = w.def(owner.self).swarm;
  in.aim = self.pos + dirOf(self.facing);
  const float width = me.width() - .03f;
  const auto head = [&](glm::vec2 goal) {
    const float far = glm::distance(goal, self.pos);
    if (far < .12f) return;
    if (!sweepCircle(w.ground(), self.pos, goal, width, false).hit) m.waypoint = goal, m.pathTime = 0;
    else if ((m.pathTime -= kStep) <= 0 || glm::distance(self.pos, m.waypoint) < .3f) m.pathTime = .25f, m.waypoint = waypoint(self.pos, goal, width);
    in.move = norm(m.waypoint - self.pos, dirOf(self.facing)) * std::min(1.f, far * 1.6f);
  };
  const float round = 2.3999632f * float(self.id) + .45f * (s.most * .3f + self.actTime * .1f);
  if (owner.frenzy > 0) {
    m.seenAge -= kStep;
    if (m.seenAge <= 0) {
      m.seenAge = .2f;
      const Fighter* foe = quarry(self, owner);
      m.target = foe && glm::distance(foe->pos, self.pos) < s.hunts ? foe->id : -1;
    }
    const Fighter* foe = m.target >= 0 && w.fighters_[size_t(m.target)].act != Act::Dead && w.fighters_[size_t(m.target)].bay == Bay::Out ? &w.fighters_[size_t(m.target)] : nullptr;
    if (foe) {
      const AbilityDef &sting = me.abilities[Slot::Attack], &blast = me.abilities[Slot::Skill];
      const float gap = glm::distance(foe->pos, self.pos) - w.def(foe->def).radius, reach = blast.effects.front().radius;
      in.aim = foe->pos + foe->vel * .1f;
      if (gap > sting.effects.front().range * .55f) head(foe->pos + dirOf(round) * .35f);
      if (self.castSlot >= 0 || !sees(self.pos, foe->pos)) return in;
      // The blast is for when it would die anyway, when it ends the fight and no other blast already does, or when the hunt is nearly over: then every other one goes, one after the other.
      const float blow = blast.effects.front().damage;
      float coming = 0;
      bool first = true;                         // of those that could do it in this very step
      for (const Fighter& o : w.fighters_) {
        if (o.id == self.id || o.act == Act::Dead || !(o.id == owner.id || (o.fly && o.owner == owner.id)) || glm::distance(o.pos, foe->pos) > reach + w.def(foe->def).radius) continue;
        if (o.castSlot == Slot::Skill) coming += blow;
        else if (o.fly && o.id < self.id && o.castSlot < 0 && glm::distance(o.pos, foe->pos) - w.def(foe->def).radius < reach * .55f) first = false;
      }
      const bool enough = coming >= foe->health, ends = !enough && first && foe->health <= coming + blow, last = !enough && self.id % 2 == 0 && owner.frenzy < .6f + .35f * float(self.id / 2 % 3);
      const bool needed = self.health < w.bodyOf(owner) * .5f || ends || last;
      if (needed && gap < reach * .55f) in.hold[Slot::Skill] = !m.held[Slot::Skill];
      else if (gap < sting.effects.front().range * .9f) in.hold[Slot::Attack] = true;
      return in;
    }
  }
  head(self.along ? owner.pos + owner.vel * .14f + dirOf(round) * s.apart : sheltered(self.post));
  if (self.along) {                              // where the player looks, all of them look, and one after the other they sting along
    in.aim = owner.pos + dirOf(owner.facing) * 6.f;
    if (!s.helps || owner.castSlot != Slot::Attack || owner.castTime < .03f + .05f * float(self.id % 4) || !w.ready(self, Slot::Attack)) return in;
    const AbilityDef& sting = me.abilities[Slot::Attack];
    const Fighter* foe = nullptr;
    for (const Fighter& t : w.fighters_)
      if (canHit(self.team, t) && !t.up() && glm::distance(t.pos, owner.castPoint) < 2.2f && (!foe || glm::distance(t.pos, owner.castPoint) < glm::distance(foe->pos, owner.castPoint))) foe = &t;
    if (foe && glm::distance(foe->pos, self.pos) - w.def(foe->def).radius < sting.lunge + sting.effects.front().range) in.aim = foe->pos, in.hold[Slot::Attack] = !m.held[Slot::Attack];
    return in;
  }
  if ((m.seenAge -= kStep) <= 0) {               // who waits keeps an eye on whoever comes near
    m.seenAge = .2f;
    const Fighter* foe = quarry(self, owner);
    m.target = foe && glm::distance(foe->pos, self.pos) < s.sight ? foe->id : -1;
  }
  if (m.target >= 0 && w.fighters_[size_t(m.target)].act != Act::Dead) return in.aim = w.fighters_[size_t(m.target)].pos, in;
  in.aim = self.pos + (glm::length(in.move) > .3f ? in.move * 3.f : dirOf(self.facing + .25f * sinOf(self.actTime * .7f)) * 3.f);
  return in;
}

// A bot goes in with a body it can spare and stays away while it has only one.
void World::Ops::lead(const Fighter& self, const Fighter& foe, Input& in, bool sight) {
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const float width = me.width() - .03f, wide = w.def(foe.def).radius;
  const glm::vec2 to = m.seenPos - self.pos, dir = norm(to, dirOf(self.facing));
  const float dist = glm::length(to);
  const int bodies = w.bodies(self);
  const Effect &sting = w.ability(self, Slot::Attack).effects.front(), &blast = w.ability(self, Slot::Skill).effects.front();
  const float reach = blast.radius * w.extent(self, Slot::Skill).size;
  const bool ends = foe.health <= blast.damage * .9f, keen = ends || self.frenzy > 0 || (bodies > 1 && self.cooldown[Slot::Skill] < .5f) || self.body < w.bodyOf(self) * .35f;
  in.aim = m.seenPos;
  if (m.evade <= 0 || self.slip > 0) {
    glm::vec2 goal = m.seenPos + m.seenVel * (.3f * m.lead);
    if (m.visible && !keen) {                    // around the opponent, out of the reach of most blades, unless there are flies to spare: a sting is always ready, the blast is not
      const float ring = bodies > 1 && m.strafeTime < 1.2f ? .9f : 6.5f;
      goal = m.seenPos + dirOf(angleOf(-dir) + m.strafe * .7f) * ring;
    }
    if (sweepCircle(w.ground(), self.pos, goal, width, false).hit) {
      m.pathTime -= kStep;
      if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) m.pathTime = .2f, m.waypoint = waypoint(self.pos, goal, width);
      goal = m.waypoint;
    }
    if (glm::distance(goal, self.pos) > .1f) in.move = norm(goal - self.pos, dir);
  }
  if (self.slip > 0 || self.castSlot >= 0 || self.entering > 0) return;
  if (self.posting > 0) return void(in.hold[Slot::Skill3] = !(m.keys & kPostKey));      // all of them to where it is
  const auto can = [&](int s) { return w.ready(self, s) && !m.held[s]; };
  if (can(Slot::Skill2) && (m.skill || bodies == 1)) return void(in.hold[Slot::Skill2] = true);
  if (can(Slot::Skill3) && self.frenzy <= 0 && std::any_of(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& o) { return o.fly && o.owner == self.id && o.act != Act::Dead && !o.along && glm::distance(o.post, self.pos) > kAstray; })) return void(in.hold[Slot::Skill3] = true);
  if (!m.visible) return;
  if (can(Slot::Ult) && m.skill && bodies >= 2 && dist < 11) return void(in.hold[Slot::Ult] = true);
  if (can(Slot::Skill) && keen && sight && dist < reach * .5f + wide && (m.attack || ends)) return void(in.hold[Slot::Skill] = true);
  if (can(Slot::Dash) && m.skill && (keen ? dist > 3.f && dist < 7.5f : dist < 2.6f && foe.castSlot >= 0) && random() < .15f) return void(in.hold[Slot::Dash] = true);
  if (const Fighter* other = bodies > 1 && !(m.keys & kChangeKey) && self.cooldown[Slot::Skill] < 1 ? w.nextBody(self, m.seenPos) : nullptr; other && glm::distance(other->pos, m.seenPos) + 2 < dist && random() < .06f) in.grow = true;
  if (m.attack && sight && dist < sting.range + wide) in.hold[Slot::Attack] = true;
}
}  // namespace vor
