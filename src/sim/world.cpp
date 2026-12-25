#include "ops.h"
#include <algorithm>
#include <cmath>
namespace vor {
namespace {
constexpr float kPi = 3.14159265f, kEps = 1e-4f, kKnockDecay = 9.f, kMaxKnock = 24.f, kFlinch = .2f;
constexpr size_t kMaxFighters = 64;  // one bit each in the hit masks
uint64_t bit(int id) { return uint64_t(1) << unsigned(id); }
bool finite(glm::vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
void countDown(float& t) { t = std::max(0.f, t - World::kStep); if (t < kEps) t = 0; }
glm::vec2 approach(glm::vec2 v, glm::vec2 to, float by) {
  const glm::vec2 d = to - v;
  const float l = glm::length(d);
  return l <= by ? to : v + d * (by / l);
}
}  // namespace

World::World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed) : arena_(std::move(arena)), defs_(std::move(defs)) {
  rng_ = seed * 2654435761u ^ 0x9e3779b9u;
  if (!rng_) rng_ = 1;
  const auto inOrder = [](AbilityDef& a) { std::stable_sort(a.effects.begin(), a.effects.end(), [](const Effect& l, const Effect& r) { return l.at < r.at; }); };
  for (CharacterDef& d : defs_) {
    for (AbilityDef& a : d.abilities) inOrder(a);
    for (AbilityDef& a : d.loadout) inOrder(a);
  }
  Ops{*this}.buildGrid();
}

int World::addFighter(int def, int team, Brain brain, glm::vec2 pos) {
  if (def < 0 || size_t(def) >= defs_.size() || fighters_.size() >= kMaxFighters || !finite(pos)) return -1;
  Fighter f;
  f.id = int(fighters_.size());
  f.def = def, f.team = team, f.brain = brain;
  f.home = freeSpot(arena_, pos, defs_[size_t(def)].radius);
  fighters_.push_back(f);
  memory_.emplace_back();
  Ops ops{*this};
  ops.toHome(fighters_.back());
  if (phase_ == Phase::Countdown)
    for (Fighter& each : fighters_) ops.faceEnemy(each);
  else
    ops.faceEnemy(fighters_.back());
  return f.id;
}

bool World::changeForm(int id, int form) {
  if (id < 0 || size_t(id) >= fighters_.size() || form < 0 || size_t(form) >= defs_.size()) return false;
  Fighter& f = fighters_[size_t(id)];
  if (f.act == Act::Dead || f.castSlot >= 0) return false;
  f.health = std::max(1.f, f.health / def(f.def).health * def(form).health);
  f.def = form, f.weapon = 0;
  for (float& c : f.cooldown) c = 0;
  f.pos = freeSpot(arena_, f.pos, def(form).radius);
  return true;
}

bool World::setWeapon(int id, int weapon) {
  if (id < 0 || size_t(id) >= fighters_.size()) return false;
  Fighter& f = fighters_[size_t(id)];
  if (weapon < 0 || size_t(weapon) > def(f.def).loadout.size() || f.act == Act::Dead || f.castSlot == Slot::Attack) return false;
  f.weapon = weapon;
  return true;
}

bool World::clearSight(glm::vec2 a, glm::vec2 b) const {
  for (const Wall& w : arena_.walls) if (cutsSight(w, a, b)) return false;
  return true;
}
bool World::canSee(const Fighter& viewer, const Fighter& target) const {
  const glm::vec2 d = norm(target.pos - viewer.pos, {0, 1}), side = glm::vec2(-d.y, d.x) * (def(target.def).radius * .8f);
  return clearSight(viewer.pos, target.pos) || clearSight(viewer.pos, target.pos + side) || clearSight(viewer.pos, target.pos - side);
}
bool World::blocked(glm::vec2 a, glm::vec2 b, float radius) const { return sweepCircle(arena_, a, b, radius, false).hit; }

void World::restart() {
  pending_.clear();  // announced by the next step
  Ops{*this}.resetRound(pending_);
}

Input World::botInput(const Fighter& f) {
  if (f.id < 0 || size_t(f.id) >= fighters_.size()) return {};
  return Ops{*this}.think(f);
}

void World::step(const Input& human) {
  events_.clear();
  events_.swap(pending_);
  Ops ops{*this};
  phaseTime_ += kStep;
  if (phase_ == Phase::Countdown && phaseTime_ >= kCountdown - kEps) {
    phase_ = Phase::Fighting;
    phaseTime_ = 0;
    events_.push_back({EventKind::RoundStart, -1, -1, -1, {0, 0}, {0, 1}, 0, {}});
  } else if (phase_ == Phase::RoundOver && phaseTime_ >= kRoundOver - kEps) {
    ops.resetRound(events_);
  }

  // Everyone decides on the same picture of the world, then everyone acts.
  std::vector<Input> inputs(fighters_.size());
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter& f = fighters_[i];
    inputs[i].aim = f.pos + dirOf(f.facing);
    if (f.brain == Brain::Human) inputs[i] = human;
    if (f.brain == Brain::Bot) inputs[i] = ops.think(f);
    if (f.brain == Brain::Dummy && f.knock == glm::vec2(0)) {   // walks back after being knocked away, so it stays easy to train on
      const glm::vec2 back = f.home - f.pos;
      const float d = glm::length(back);
      if (d > .3f) inputs[i].move = back / d * std::min(1.f, d), inputs[i].aim = f.pos + back;
    }
    if (!finite(inputs[i].move)) inputs[i].move = {0, 0};
    if (!finite(inputs[i].aim)) inputs[i].aim = f.pos + dirOf(f.facing);
  }
  for (size_t i = 0; i < fighters_.size(); ++i) ops.control(fighters_[i], inputs[i]);
  ops.separate();
  size_t kept = 0;
  for (size_t i = 0; i < projectiles_.size(); ++i) {
    if (!ops.advance(projectiles_[i], projectiles_[i].effect.speed * kStep)) continue;
    if (kept != i) projectiles_[kept] = std::move(projectiles_[i]);
    ++kept;
  }
  projectiles_.erase(projectiles_.begin() + std::ptrdiff_t(kept), projectiles_.end());
  ops.applyHits();
  ops.deaths();
  ops.rounds();
  for (Fighter& f : fighters_) ops.animate(f, kStep);
}

float World::Ops::random() {
  uint32_t& s = w.rng_;
  s ^= s << 13, s ^= s >> 17, s ^= s << 5;
  return float(s >> 8) / 16777216.f;
}

Event& World::Ops::emit(EventKind kind, const Fighter& f, glm::vec2 dir, int slot) {
  Event e;
  e.kind = kind, e.fighter = f.id, e.slot = slot, e.pos = f.pos, e.dir = dir;
  w.events_.push_back(std::move(e));
  return w.events_.back();
}

bool World::Ops::canHit(int team, const Fighter& t) const {
  return w.phase_ == Phase::Fighting && t.team != team && t.act != Act::Dead && t.health > 0 && t.invulnerable <= 0;
}

void World::Ops::face(Fighter& f, glm::vec2 dir, float rate) {
  const float diff = std::remainder(angleOf(dir) - f.facing, 2 * kPi), most = rate * kStep;
  f.facing = std::remainder(f.facing + std::clamp(diff, -most, most), 2 * kPi);
}

void World::Ops::faceEnemy(Fighter& f) {
  const Fighter* best = nullptr;
  for (const Fighter& o : w.fighters_)
    if (o.team != f.team && (!best || glm::distance(o.pos, f.pos) < glm::distance(best->pos, f.pos))) best = &o;
  const glm::vec2 dir = norm(best ? best->pos - f.pos : -f.pos, {0, 1});
  f.facing = angleOf(dir);
  f.castDir = dir;
}

void World::Ops::toHome(Fighter& f) {
  Fighter fresh;
  fresh.id = f.id, fresh.def = f.def, fresh.team = f.team, fresh.brain = f.brain, fresh.home = f.home;
  fresh.pos = fresh.castPoint = f.home;
  fresh.health = w.def(f.def).health;
  fresh.facing = f.facing, fresh.castDir = dirOf(f.facing);
  f = fresh;
  Memory& m = w.memory_[size_t(f.id)];
  m = Memory{};
  m.think = random(.15f, .5f);  // nobody reacts to the gong instantly
}

void World::Ops::resetRound(std::vector<Event>& out) {
  w.projectiles_.clear();
  w.phase_ = Phase::Countdown;
  w.phaseTime_ = 0;
  for (Fighter& f : w.fighters_) toHome(f);
  for (Fighter& f : w.fighters_) {
    faceEnemy(f);
    Event e;
    e.kind = EventKind::Respawn, e.fighter = f.id, e.pos = f.pos, e.dir = dirOf(f.facing);
    out.push_back(e);
  }
}

void World::Ops::control(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  if (f.act == Act::Dead) {
    if (f.brain != Brain::Dummy || w.phase_ != Phase::Fighting) return;
    countDown(f.respawn);
    if (f.respawn > 0) return;
    toHome(f);
    emit(EventKind::Respawn, f, dirOf(f.facing));
    return;
  }
  for (float& c : f.cooldown) countDown(c);
  for (float* t : {&f.stunned, &f.slowed, &f.invulnerable, &m.flinch}) countDown(*t);
  if (f.slowed <= 0) f.slowAmount = 0;

  // A press is remembered for a moment, and for as long as it is held. Only the attack repeats while held.
  for (int s = 0; s < SlotCount; ++s) {
    if (!in.hold[s]) m.spent[s] = false;
    if (in.hold[s] && !m.spent[s]) m.buffer[s] = kBuffer;
    else countDown(m.buffer[s]);
  }

  if (f.castSlot >= 0) {
    const AbilityDef& a = w.ability(f, f.castSlot);
    f.castTime += kStep;
    fireEffects(f);
    if (!f.dashing && f.castTime >= a.castTime + a.recover - kEps) f.castSlot = -1, f.castTime = 0;
  }
  const bool canAct = f.stunned <= 0 && w.phase_ != Phase::Countdown;
  if (canAct && w.phase_ == Phase::Fighting)
    for (const int s : {int(Slot::Dash), int(Slot::Skill), int(Slot::Attack)}) {
      if (m.buffer[s] <= 0 || f.cooldown[s] > 0) continue;
      const bool recovering = f.castSlot >= 0 && !f.dashing && f.castTime >= w.ability(f, f.castSlot).castTime - kEps;
      if (f.castSlot >= 0 && !(s == Slot::Dash && f.castSlot != Slot::Dash && recovering)) continue;
      startCast(f, s, in);
      break;
    }
  move(f, in, canAct);
}

void World::Ops::startCast(Fighter& f, int slot, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  const AbilityDef& a = w.ability(f, slot);
  m.buffer[slot] = 0;
  m.spent[slot] = slot != Slot::Attack;
  m.nextEffect = 0;
  f.cooldown[slot] = a.cooldown;
  f.castSlot = slot, f.castTime = 0, f.actTime = 0;
  const glm::vec2 toAim = in.aim - f.pos;
  f.castDir = norm(toAim, dirOf(f.facing));
  if (slot == Slot::Dash && glm::length(in.move) > .1f) f.castDir = glm::normalize(in.move);  // dash where you run
  float reach = 0;
  for (const Effect& e : a.effects)
    if (e.kind == EffectKind::AreaBurst) reach = std::max(reach, e.range);
  m.castReach = std::min(reach, glm::length(toAim));
  f.castPoint = f.pos + f.castDir * m.castReach;
  Event& e = emit(EventKind::CastStart, f, f.castDir, slot);
  e.fx = a.fx;
  e.amount = a.effects.empty() ? 0 : a.effects.front().at;
  fireEffects(f);
}

void World::Ops::fireEffects(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  const std::vector<Effect>& effects = w.ability(f, f.castSlot).effects;
  while (m.nextEffect < effects.size() && effects[m.nextEffect].at <= f.castTime + kEps) fire(f, effects[m.nextEffect++]);
}

void World::Ops::fire(Fighter& f, const Effect& e) {
  Memory& m = w.memory_[size_t(f.id)];
  const float radius = w.def(f.def).radius;
  if (e.kind == EffectKind::Dash) {
    if (f.dashing) endDash(f);
    f.dashing = true;
    m.dash = e, m.dashLeft = e.duration, m.dashVel = f.castDir * (e.range / e.duration), m.dashHits = 0;
    if (e.invulnerable) f.invulnerable = std::max(f.invulnerable, e.duration);
    emit(EventKind::DashStart, f, f.castDir, f.castSlot).fx = e.fx;
    return;
  }
  Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
  ev.fx = e.fx;
  ev.amount = e.radius;
  if (e.kind == EffectKind::MeleeCone) {
    ev.amount = e.range;
    for (const Fighter& t : w.fighters_) {
      if (!canHit(f.team, t)) continue;
      const float tr = w.def(t.def).radius;
      const glm::vec2 to = t.pos - f.pos;
      const float d = glm::length(to);
      if (d - tr > e.range) continue;
      // Touching the edge of the cone is enough: widen the angle by the size of the target.
      const float widen = d > tr ? std::asin(tr / d) : kPi;
      if (std::abs(std::remainder(angleOf(to) - angleOf(f.castDir), 2 * kPi)) > e.halfAngle + widen) continue;
      if (sees(f.pos, t.pos)) hits.push_back({f.id, t.id, f.castSlot, norm(to, f.castDir), e});
    }
  } else if (e.kind == EffectKind::AreaBurst) {
    glm::vec2 c = f.pos;
    if (e.range > 0) {
      // castPoint is as far as the longest burst of the ability reaches; shorter ones fall short of it.
      c = f.castPoint - f.castDir * std::max(0.f, m.castReach - e.range);
      c = glm::clamp(c, -w.arena_.half, w.arena_.half);
    }
    ev.pos = c;
    const bool buried = overlaps(w.arena_, c, 0, false);
    for (const Fighter& t : w.fighters_) {
      if (!canHit(f.team, t) || glm::distance(t.pos, c) > e.radius + w.def(t.def).radius) continue;
      if (buried || sees(c, t.pos)) hits.push_back({f.id, t.id, f.castSlot, norm(t.pos - c, f.castDir), e});
    }
  } else {
    // Starts at the body centre and flies to the hand at once, so it cannot begin behind a thin wall.
    const glm::vec2 dir = e.angle == 0 ? f.castDir : dirOf(angleOf(f.castDir) + e.angle);
    ev.dir = dir;
    ev.pos = f.pos + dir * (radius + e.radius);
    Projectile p;
    p.id = w.nextId_++;
    p.owner = f.id, p.team = f.team, p.pos = f.pos, p.vel = dir * e.speed, p.radius = e.radius, p.effect = e, p.slot = f.castSlot;
    if (advance(p, std::min(radius + e.radius, e.range))) w.projectiles_.push_back(std::move(p));
  }
}

bool World::Ops::advance(Projectile& p, float distance) {
  distance = std::min(distance, p.effect.range - p.travelled);
  const glm::vec2 dir = norm(p.vel, {0, 1}), from = p.pos, to = from + dir * distance;
  const Sweep wall = sweepCircle(w.arena_, from, to, p.radius, false);
  const auto hit = [&](const Fighter& t) {
    p.hitMask |= bit(t.id);
    hits.push_back({p.owner, t.id, p.slot, dir, p.effect});
  };
  const Fighter* first = nullptr;
  float firstT = 2;
  for (const Fighter& t : w.fighters_) {
    float at = 0;
    if ((p.hitMask & bit(t.id)) || !canHit(p.team, t)) continue;
    if (!sweepHits(from, to, p.radius, t.pos, w.def(t.def).radius, at) || (wall.hit && at > wall.t)) continue;
    if (p.effect.pierce) hit(t);
    else if (at < firstT) first = &t, firstT = at;
  }
  if (first) {
    p.pos = from + (to - from) * firstT;
    hit(*first);
    return false;
  }
  p.pos = from + (to - from) * wall.t;
  p.travelled += distance;
  if (wall.hit) {
    Event e;
    e.kind = EventKind::WallHit, e.fighter = p.owner, e.pos = p.pos, e.dir = dir, e.fx = p.effect.fx;
    w.events_.push_back(std::move(e));
    return false;
  }
  return p.travelled < p.effect.range - kEps;
}

void World::Ops::endDash(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  if (!f.dashing) return;
  f.dashing = false;
  m.dashLeft = 0;
  f.vel = norm(m.dashVel, f.castDir) * w.def(f.def).speed;  // run on out of it
  emit(EventKind::DashEnd, f, f.castDir, f.castSlot).fx = m.dash.fx;
}

void World::Ops::move(Fighter& f, const Input& in, bool canAct) {
  Memory& m = w.memory_[size_t(f.id)];
  const CharacterDef& d = w.def(f.def);
  const float radius = d.radius;
  glm::vec2 want{0};
  if (canAct) {
    want = in.move;
    const float l = glm::length(want);
    if (l > 1) want /= l;
  }
  if (f.dashing) {
    const glm::vec2 from = f.pos;
    slide(w.arena_, f.pos, m.dashVel * std::min(kStep, m.dashLeft) + f.knock * kStep, radius, nullptr, &f.knock);
    f.vel = m.dashVel;
    if (m.dash.hitOnPass)
      for (const Fighter& t : w.fighters_) {
        float at = 0;
        if ((m.dashHits & bit(t.id)) || !canHit(f.team, t)) continue;
        if (!sweepHits(from, f.pos, std::max(m.dash.radius, radius), t.pos, w.def(t.def).radius, at) || !sees(f.pos, t.pos)) continue;
        m.dashHits |= bit(t.id);
        hits.push_back({f.id, t.id, f.castSlot, norm(f.castDir + .5f * norm(t.pos - from, f.castDir), f.castDir), m.dash});
      }
    m.dashLeft -= kStep;
    if (m.dashLeft < kEps) endDash(f);
  } else {
    float speed = d.speed * (1 - f.slowAmount);
    if (f.castSlot >= 0 && f.castTime < w.ability(f, f.castSlot).castTime - kEps) speed *= w.ability(f, f.castSlot).moveScale;
    const glm::vec2 goal = want * speed;
    const bool braking = glm::dot(goal, goal) < glm::dot(f.vel, f.vel);
    f.vel = approach(f.vel, goal, d.speed * (braking ? 14.f : 11.f) * kStep);
    slide(w.arena_, f.pos, (f.vel + f.knock) * kStep, radius, &f.vel, &f.knock);
  }
  f.knock *= std::exp(-kKnockDecay * kStep);
  if (glm::length(f.knock) < .05f) f.knock = {0, 0};

  if (f.castSlot >= 0) face(f, f.castDir, 28.f);
  else if (glm::length(want) > .1f) face(f, want, 16.f);
}

void World::Ops::separate() {
  // Bodies ease apart rather than bounce. Whoever dashes slips through.
  for (size_t i = 0; i < w.fighters_.size(); ++i)
    for (size_t j = i + 1; j < w.fighters_.size(); ++j) {
      Fighter &a = w.fighters_[i], &b = w.fighters_[j];
      if (a.act == Act::Dead || b.act == Act::Dead || a.dashing || b.dashing) continue;
      const float ra = w.def(a.def).radius, rb = w.def(b.def).radius, overlap = ra + rb - glm::distance(a.pos, b.pos);
      if (overlap <= 0) continue;
      const glm::vec2 push = norm(b.pos - a.pos, dirOf(float(i + 3 * j))) * std::min(overlap * .4f, .11f);
      slide(w.arena_, a.pos, -push, ra);
      slide(w.arena_, b.pos, push, rb);
    }
}

void World::Ops::applyHits() {
  for (const PendingHit& h : hits) {
    Fighter& t = w.fighters_[size_t(h.victim)];
    if (!canHit(t.team + 1, t)) continue;  // already down, or gone invulnerable in this very step
    Memory& m = w.memory_[size_t(h.victim)];
    const Effect& e = h.effect;
    t.health = std::max(0.f, t.health - e.damage);
    t.knock += h.dir * e.knockback;
    if (const float k = glm::length(t.knock); k > kMaxKnock) t.knock *= kMaxKnock / k;
    if (e.slowTime > 0 && e.slow > 0) t.slowAmount = std::max(t.slowAmount, e.slow), t.slowed = std::max(t.slowed, e.slowTime);
    if (e.stun > 0) {
      t.stunned = std::max(t.stunned, e.stun);
      endDash(t);
      t.castSlot = -1, t.castTime = 0;
    }
    m.flinch = kFlinch;
    m.lastHitBy = h.attacker;
    Event& ev = emit(EventKind::Hit, t, h.dir, h.slot);
    ev.fighter = h.attacker, ev.other = h.victim, ev.amount = e.damage, ev.fx = e.fx;
  }
  hits.clear();
}

void World::Ops::deaths() {
  for (Fighter& f : w.fighters_) {
    if (f.act == Act::Dead || f.health > 0) continue;
    endDash(f);
    f.act = Act::Dead, f.actTime = 0;
    f.vel = f.knock = {0, 0};
    f.castSlot = -1, f.castTime = 0;
    f.stunned = f.slowed = f.slowAmount = f.invulnerable = 0;
    f.respawn = f.brain == Brain::Dummy ? kDummyRespawn : 0;
    emit(EventKind::Death, f, dirOf(f.facing)).other = w.memory_[size_t(f.id)].lastHitBy;
  }
}

void World::Ops::rounds() {
  if (w.phase_ != Phase::Fighting) return;
  // Dummies are furniture here: only teams with a real fighter can win or lose.
  const Fighter* winner = nullptr;
  bool lost = false;
  for (const Fighter& f : w.fighters_) {
    if (f.brain == Brain::Dummy) continue;
    bool standing = false;
    for (const Fighter& o : w.fighters_) standing |= o.team == f.team && o.brain != Brain::Dummy && o.act != Act::Dead;
    if (!standing) lost = true;
    else if (!winner && f.act != Act::Dead) winner = &f;
  }
  if (!lost) return;
  w.phase_ = Phase::RoundOver;
  w.phaseTime_ = 0;
  Event e;
  e.kind = EventKind::RoundWon, e.amount = -1;
  if (winner) {
    ++w.score_[winner->team & 1];
    e.fighter = winner->id, e.pos = winner->pos, e.dir = dirOf(winner->facing), e.amount = float(winner->team);
  }
  w.events_.push_back(e);
}

void World::Ops::animate(Fighter& f, float dt) {
  f.actTime += dt;
  if (f.act == Act::Dead) return;
  const bool moving = glm::length(f.vel) > .4f;
  Act next = moving ? Act::Run : Act::Idle;
  if (f.castSlot >= 0) next = Act::Cast;
  else if (f.stunned > 0 || (w.memory_[size_t(f.id)].flinch > 0 && !moving)) next = Act::Hit;
  if (next != f.act) f.act = next, f.actTime = 0;
}
}  // namespace vor
