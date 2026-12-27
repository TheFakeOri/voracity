#include "ops.h"
#include <algorithm>
#include <cmath>
// What brings the fighters together early: something worth having in the middle of the arena, at a time that everybody knows. And the calls
// of teammates to each other, which bots follow as well.
namespace vor {
namespace {
constexpr float kGone = 2;                       // how much faster than it came what somebody had held is lost again
constexpr float kLeaves = 4;                     // seconds before the prize comes at which a bot sets out
constexpr float kMates = .5f;                    // share of the gold for everybody else in the team
constexpr float kHeal = .3f, kBoost = .15f, kFor = 15;    // of a shrine: share of the full health, more damage and speed, seconds of it
constexpr float kAnswer = 9, kThere = 2.2f;      // seconds that a bot follows a call, and how close it goes
}

bool World::prizeIn(float seconds) const {
  const PrizeDef& d = arena().prize;
  const float at = phaseTime_ + seconds;
  return prizes_ && phase_ == Phase::Fighting && d.exists() && !hunger() && at >= d.first - kStep / 2 && std::fmod(at - d.first + kStep / 2, d.every) < kStep;
}
// It has to be worth the way: the safe area leaves the middle alone, or only comes for it when there was time to take it.
bool World::prizeFits() const {
  const glm::vec2 at = arena().prize.pos;
  return !shrinks() || (!outside(at) && (glm::distance(at, maw_.next.pos) <= maw_.next.radius || closesIn() > kPrizeWarning + 12));
}
int World::inPrize(const Fighter& f) const { return prize_.kind && f.act != Act::Dead && f.brain != Brain::Creature && f.brain != Brain::Dummy && f.bay == Bay::Out && glm::distance(f.pos, arena().prize.pos) <= arena().prize.radius; }

void World::Ops::prize() {
  const PrizeDef& d = w.arena().prize;
  const auto tell = [&](EventKind kind, const Fighter* who) {
    Event e;
    e.kind = kind, e.pos = d.pos, e.pick = w.prize_.kind;
    if (who) e.fighter = who->id;
    w.events_.push_back(e);
  };
  if (w.prizeIn(kPrizeWarning) && w.prizeFits()) w.prize_.due = true, tell(EventKind::Promised, nullptr);
  if (w.prize_.kind && w.outside(d.pos)) w.prize_ = {};      // nobody can want it there any more
  // It comes at fixed times, whether or not the last one was taken, so its coming says nothing about where anybody is.
  if (w.prizeIn(0)) {
    const bool comes = !w.outside(d.pos) && (w.prize_.due || (w.phaseTime_ < kPrizeWarning && w.prizeFits()));      // or it is too early for a warning
    const int before = int((w.phaseTime_ - d.first + kStep) / d.every);
    w.prize_ = {};
    if (comes) w.prize_.kind = w.market_ == Market::Rounds && (w.round_ + before) % 2 ? Prize::Hoard : Prize::Shrine, tell(EventKind::Prized, nullptr);
  }
  Prize& p = w.prize_;
  if (!p.kind || w.phase_ != Phase::Fighting) return;
  const Fighter* holder = nullptr;               // whoever was there first keeps on
  for (const Fighter& f : w.fighters_) if (w.inPrize(f) && (!holder || (f.team == p.team && holder->team != p.team))) holder = &f;
  if (!holder || (p.team >= 0 && holder->team != p.team)) {
    p.held = std::max(0.f, p.held - kGone * kStep);
    if (p.held <= 0) p.team = holder ? int8_t(holder->team) : int8_t(-1);
    return;
  }
  p.team = int8_t(holder->team);
  // An opponent in the circle stops it, but only one that somebody there sees: it must not give away who is hidden.
  for (const Fighter& o : w.fighters_) if (o.team != p.team && w.inPrize(o)) for (const Fighter& f : w.fighters_) if (f.team == p.team && w.inPrize(f) && w.canSee(f, o)) return;
  if ((p.held += kStep) < Prize::kHold - kStep / 2) return;
  const Fighter taker = *holder;
  const uint8_t kind = p.kind;
  tell(EventKind::Claimed, holder);
  p = {};                                        // the next one is promised later than this
  for (Fighter& f : w.fighters_) {
    if (f.team != taker.team || f.brain == Brain::Creature || f.act == Act::Dead) continue;
    if (kind == Prize::Hoard) { earn(f, f.id == taker.id ? d.gold : int(float(d.gold) * kMates), d.pos); continue; }
    if (f.id != taker.id && glm::distance(f.pos, d.pos) > d.radius) continue;
    Effect e;
    e.kind = EffectKind::Aid, e.heal = kHeal * w.most(f), e.boost = e.haste = kBoost, e.boostTime = e.hasteTime = kFor;
    aid(f, e);
  }
}
// A bot that sees nobody goes to the prize, and walks around in the circle until it is taken. False = it has no reason to.
bool World::Ops::prizeCalls(const Fighter& f, glm::vec2& to) const {
  const PrizeDef& d = w.arena().prize;
  if (!w.prizes_ || !d.exists() || w.hunger()) return false;
  if (!w.prize_.kind) {
    const float next = w.phaseTime_ < d.first ? d.first - w.phaseTime_ : d.every - std::fmod(w.phaseTime_ - d.first, d.every);
    if (!w.prize_.due || next > kLeaves + glm::distance(f.pos, d.pos) / 9) return false;
  }
  if (f.health < w.most(f) * .3f && w.prize_.kind != Prize::Shrine) return false;
  const glm::vec2 out = f.pos - d.pos;
  const bool there = glm::length(out) < d.radius;
  to = freeSpot(w.ground(), d.pos + dirOf(angleOf(norm(out, {1, 0})) + (there ? .7f : 0.f)) * (d.radius * .72f), w.def(f.def).radius + .1f);
  return true;
}

// "Go here" and "I need help", for the team alone.
void World::Ops::ping(Fighter& f, bool help, glm::vec2 at) {
  if (w.phase_ != Phase::Fighting || f.act == Act::Dead || w.sides() < 1) return;
  const glm::vec2 half = w.arena().half;
  at = help ? f.pos : glm::clamp(at, -half, half);
  Event& e = emit(EventKind::Pinged, f, dirOf(f.facing));
  e.pos = at, e.pick = help;
  for (const Fighter& o : w.fighters_) if (o.id != f.id && o.team == f.team && o.brain == Brain::Bot) {
    Memory& m = w.memory_[size_t(o.id)];
    m.called = kAnswer, m.calledTo = freeSpot(w.ground(), at + norm(o.pos - at, {0, 1}) * (kThere * .6f), w.def(o.def).radius + .1f);
  }
}
}  // namespace vor
