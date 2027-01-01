#include "ops.h"
#include <algorithm>
#include <cmath>
// Wooden crates with a little gold in them. They turn up at random places, a good number when a round begins and new ones all the time, always out of
// reach of everybody. Any attack breaks them, whatever it does to walls, and whoever breaks one gets what was in it. They hold up feet, but no shots.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kKeep = 1.15f;  // kKeep: room around one, so that nobody is shut in by it
constexpr float kFromCrates = 4.5f, kFromHome = 3.5f, kFromCamp = 2.8f;
constexpr float kUnseen = 11;                         // from everybody, for those that come during the fight
constexpr float kLastScrap = .02f;
constexpr int kLeast = 3, kFives = 4;                 // gold: 15, 20, 25 or 30
}  // namespace

const Crate* World::crateAt(int built) const {
  if (built < 0 || size_t(built) >= builtBy_.size() || builtBy_[size_t(built)] >= 0) return nullptr;
  for (const Crate& c : crates_) if (!c.gone && ~c.id == builtBy_[size_t(built)]) return &c;
  return nullptr;
}

bool World::Ops::stow(bool first) {
  const std::vector<glm::vec2>& open = w.fixed_->open;
  if (open.empty()) return false;
  const PrizeDef& prize = w.arena().prize;
  const World::Ring later = w.safeIn(12);
  const auto fits = [&](glm::vec2 p) {
    const auto close = [&](glm::vec2 to, float far) { return glm::distance(p, to) < far; };
    if (prize.exists() && close(prize.pos, prize.radius + .8f)) return false;
    if (w.shrinks() && !close(later.pos, later.radius - 1)) return false;
    for (const Crate& c : w.crates_) if (close(c.pos, kFromCrates)) return false;
    for (const ArenaDef::Camp& c : w.arena().camps) if (close(c.pos, kFromCamp)) return false;
    for (const Fighter& f : w.fighters_) if (!f.wild() && (close(f.home, kFromHome) || (!first && f.act != Act::Dead && f.brain != Brain::Creature && close(f.pos, kUnseen)))) return false;
    for (const Thing& t : w.things_) if (!t.gone && close(t.pos, 2)) return false;
    return !overlaps(w.ground(), p, kKeep, true);
  };
  for (int i = 0; i < 24; ++i) {
    const glm::vec2 p = open[std::min(open.size() - 1, size_t(random() * float(open.size())))];
    if (!fits(p)) continue;
    Crate c;
    c.id = w.stowed_++, c.pos = p, c.angle = random(-3.14f, 3.14f), c.health = Crate::kHealth;
    c.gold = uint8_t(5 * (kLeast + std::min(kFives - 1, int(random() * float(kFives))))), c.look = uint8_t(random() * 255);
    w.crates_.push_back(c);
    return true;
  }
  return false;
}

void World::Ops::crates() {
  const CratesDef& d = w.arena().crates;
  if (!w.crates()) return;
  std::erase_if(w.crates_, [](const Crate& c) { return c.gone; });
  if (w.stowed_ == 0) {                            // what lies about when the round begins
    for (int i = 0; i < d.start; ++i) stow(true);
    w.stowed_ = std::max(1, w.stowed_), w.nextCrate_ = d.every;
  } else if (w.phase_ == Phase::Fighting && !w.hunger()) {
    if (int(w.crates_.size()) >= d.most) w.nextCrate_ = d.every;
    else if ((w.nextCrate_ -= kStep) <= 0) w.nextCrate_ = d.every, stow(false);
  }
}

bool World::Ops::smash(Crate& c, const Blow& b, float damage, glm::vec2 at, glm::vec2 dir) {
  if (w.phase_ != Phase::Fighting || c.gone || b.by < 0 || b.force == Force::None || b.force == Force::Auto) return false;
  Fighter& by = w.fighters_[size_t(b.by)];
  if (by.wild()) return false;                     // crabs don't rob themselves
  damage *= std::max(1.f, breaking(b.force, Stuff::Wood)) * b.wreck;
  if (!(damage > 0)) return false;
  const float before = c.health;
  c.health = before - damage > Crate::kHealth * kLastScrap ? before - damage : 0;
  c.gone = c.health <= 0;
  Event& e = emit(c.gone ? EventKind::Smashed : EventKind::Dented, by, dir, b.slot);
  e.other = c.id, e.pos = c.gone ? c.pos : at, e.amount = (before - c.health) / Crate::kHealth, e.pick = int(b.force), e.fx = nameOf(Stuff::Wood);
  if (c.gone) spoils(by.owner >= 0 ? w.fighters_[size_t(by.owner)] : by, c.gold, c.pos);      // what a creature breaks counts for whoever called it
  return true;
}
void World::Ops::smashBuilt(int built, const Blow& b, float damage, glm::vec2 at, glm::vec2 dir) {
  if (const Crate* c = w.crateAt(built)) smash(const_cast<Crate&>(*c), b, damage, at, dir);
}

// The closest one that is worth the few steps, for a bot that sees nobody.
const Crate* World::Ops::crateFor(const Fighter& bot, float radius) const {
  constexpr float kDetour = 8;
  const Crate* best = nullptr;
  float least = kDetour;
  for (const Crate& c : w.crates_) {
    const float far = glm::distance(c.pos, bot.pos);
    if (c.gone || far >= least || w.outside(c.pos)) continue;
    const Sweep s = sweepCircle(w.ground(), bot.pos, c.pos, radius, true);
    if (!s.hit || w.crateAt(s.built) == &c) best = &c, least = far;
  }
  return best;
}
}  // namespace vor
