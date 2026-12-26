#include "ops.h"
#include <algorithm>
#include <cmath>
// Wild creatures. They live in groups in the camps of the arena, belong to nobody and carry gold. They leave everybody alone who keeps away,
// defend each other, and don't go far from home. Everything they are is in assets/characters, where they live is in the arena's `camps`.
namespace vor {
namespace {
constexpr float kDt = World::kStep, kNear = 3.2f;     // somebody this close bothers them
constexpr float kLeash = 9;                           // from home: whoever is farther away is left alone
constexpr float kApart = 1.15f, kStray = .9f;         // between the members of a group and its middle; how far each one strolls
constexpr float kMends = .12f;                        // of the full health per second while nobody bothers it
constexpr float kFarm = 35;                           // seconds into the round until a bot thinks no more of gold than of its opponents
}  // namespace

void World::Ops::settleCamps() {
  const std::vector<ArenaDef::Camp>& all = w.arena().camps;
  for (size_t c = 0; c < all.size() && c < 100; ++c)
    for (size_t i = 0; i < all[c].index.size() && w.fighters_.size() < 64; ++i) {
      const CharacterDef& d = w.def(all[c].index[i]);
      const float angle = 6.2831853f * float(i) / float(all[c].index.size()) + .7f * float(c);
      Fighter f;
      f.id = int(w.fighters_.size()), f.def = f.self = all[c].index[i], f.team = kWild, f.brain = Brain::Creature, f.camp = int8_t(c);
      f.home = freeSpot(w.arena(), all[c].pos + dirOf(angle) * (all[c].index.size() > 1 ? kApart : 0.f), d.width());
      w.fighters_.push_back(f);
      w.memory_.emplace_back();
      w.made_.push_back(0);
      toHome(w.fighters_.back());
    }
}

void World::Ops::lurk(Fighter& f) {
  if (w.phase_ != Phase::Fighting || w.hunger() || f.respawn < 0) return;     // below zero: others of the group are still there
  f.respawn = std::max(0.f, f.respawn - kDt);
  if (f.respawn > 0) return;
  const CharacterDef& d = w.def(f.self);
  Fighter c;
  c.id = f.id, c.team = f.team, c.brain = f.brain, c.def = c.self = f.self, c.home = f.home, c.camp = f.camp;
  c.pos = c.castPoint = freeSpot(w.ground(), f.home, d.width());
  c.facing = random(-3.14f, 3.14f), c.castDir = dirOf(c.facing);
  c.health = w.most(c), c.life = d.summon.life, c.entering = c.invulnerable = d.summon.enter;
  f = c;
  Memory& m = w.memory_[size_t(f.id)];
  m = Memory{};
  equip(f);
  for (int s = 0; s < SlotCount; ++s) f.cooldown[s] = d.abilities[s].warmup;
  emit(EventKind::Summoned, f, f.castDir);
}

void World::Ops::graze(Fighter& f) {
  const Memory& m = w.memory_[size_t(f.id)];
  if (w.phase_ == Phase::Fighting && m.target < 0) f.health = std::min(w.most(f), f.health + w.most(f) * kMends * kDt);
}

const Fighter* World::Ops::prey(const Fighter& self) {
  Memory& m = w.memory_[size_t(self.id)];
  const auto fair = [&](const Fighter& o) { return !o.wild() && o.act != Act::Dead && o.entering <= 0 && glm::distance(o.pos, self.home) < kLeash; };
  if (m.target >= 0) if (const Fighter& o = w.fighters_[size_t(m.target)]; fair(o)) return &o;
  // Whoever hurt it or one of its group, and whoever comes too close.
  if (m.lastHitBy >= 0) {
    const Fighter& o = w.fighters_[size_t(m.lastHitBy)];
    m.lastHitBy = -1;
    if (fair(o)) return &o;
  }
  const Fighter* best = nullptr;
  float least = kNear;
  for (const Fighter& o : w.fighters_) {
    if (o.wild()) {
      const int theirs = o.camp == self.camp && o.act != Act::Dead ? w.memory_[size_t(o.id)].target : -1;
      if (theirs >= 0 && fair(w.fighters_[size_t(theirs)])) return &w.fighters_[size_t(theirs)];
      continue;
    }
    const float far = glm::distance(o.pos, self.pos);
    if (far < least && fair(o) && w.canSee(self, o)) best = &o, least = far;
  }
  return best;
}

glm::vec2 World::Ops::stroll(const Fighter& self) {
  Memory& m = w.memory_[size_t(self.id)];
  m.strafeTime -= kDt;
  if (m.strafeTime <= 0) m.strafeTime = random(2.f, 5.5f), m.taskAim = self.home + dirOf(random(-3.14f, 3.14f)) * random(0, kStray);
  return m.taskAim;
}

void World::Ops::bounty(const Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  // The group comes back together once the last one is gone.
  bool more = false;
  for (const Fighter& o : w.fighters_) more |= o.camp == f.camp && o.act != Act::Dead;
  for (Fighter& o : w.fighters_) if (o.camp == f.camp && (!more || o.id == f.id)) o.respawn = more ? -1.f : kCampReturn + .15f * float(o.id % 7);
  if (m.lastHitBy < 0) return;
  const Fighter& by = w.fighters_[size_t(m.lastHitBy)];
  Fighter& who = w.fighters_[size_t(by.owner >= 0 ? by.owner : by.id)];      // what its creatures kill counts for whoever called them
  if (who.wild()) return;
  const int gold = w.def(f.def).summon.gold;
  if (w.market_ == Market::Rounds) return earn(who, gold, f.pos);
  Effect e;
  e.kind = EffectKind::Aid, e.heal = float(gold) * kBalm;
  aid(who, e);
}
void World::Ops::earn(Fighter& f, int gold, glm::vec2 where) {
  if (gold <= 0) return;
  f.gold = std::min(1000000, f.gold + gold);
  Event& e = emit(EventKind::Earned, f, dirOf(f.facing));
  e.pos = where, e.amount = float(gold);
}

// Early in the round gold is worth a walk. Nobody turns their back on an opponent for it, and it is no reason to keep away from the others for long.
float World::Ops::worthwhile(const Fighter& bot, const Fighter& wild) const {
  constexpr float kClose = 11, kWalk = 4;
  if (w.hunger() || wild.entering > 0) return -1;
  const bool bothered = w.memory_[size_t(wild.id)].target == bot.id;
  if (w.market_ != Market::Rounds && !bothered && bot.health > w.most(bot) * .75f) return -1;
  for (const Fighter& o : w.fighters_)
    if (o.team != bot.team && !o.wild() && o.act != Act::Dead && o.brain != Brain::Creature && glm::distance(o.pos, bot.pos) < kClose && w.canSee(bot, o)) return -1;
  return bothered ? 0.f : kWalk + 12 * w.phaseTime_ / kFarm;
}
void World::Ops::spare(const Fighter& f, Input& in) const {
  const int target = w.memory_[size_t(f.id)].target;
  if (target < 0 || !w.fighters_[size_t(target)].wild() || f.def != f.self) return;
  in.hold[Slot::Ult] = false;
  for (bool& key : in.use) key = false;
}
}  // namespace vor
