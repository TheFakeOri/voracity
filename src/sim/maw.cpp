#include "ops.h"
#include <algorithm>
#include <cmath>
// The hunger: the safe area of a round. It is a circle around the whole arena that never stops shrinking, towards a place that was drawn for this round,
// and whoever stands outside is eaten. At World::roundLimit() nothing of it is left, so every round ends.
namespace vor {
namespace {
constexpr float kDt = World::kStep;
constexpr float kWaits = .04f;                   // share of the round's limit before it begins
constexpr float kLinear = .35f;                  // it is fast at first and slows down; this share of the way goes at an even pace, or it would crawl at the end
constexpr float kLeast = 24;                     // metres, its first radius on a small arena, where one that only just covers it would leave no time
constexpr float kBites[] = {.02f, .10f};         // share of the full health that is lost outside in every second, at first and in the end
constexpr float kWorse = .012f;                  // once nothing is left, it bites this much harder with every second
constexpr float kMiddle = .3f;                   // it closes to a place within this share of the arena around its middle, so that it is not a gift for whoever starts on that side
}  // namespace

float World::closedIn() const { return maw_.on ? limit_ - phaseTime_ : 0; }
World::Ring World::safeIn(float seconds) const {
  if (!maw_.on) return {};
  const float left = 1 - std::clamp(((phaseTime_ + seconds) / limit_ - kWaits) / (1 - kWaits), 0.f, 1.f), size = left * (kLinear + (1 - kLinear) * left);
  return {maw_.end * (1 - size), std::max(kLeast, glm::length(arena().half)) * size};      // its middle moves with it, so each circle lies inside all earlier ones
}
float World::bite() const {
  if (!maw_.on) return 0;
  const float t = std::clamp(phaseTime_ / limit_, 0.f, 1.f);
  return kBites[0] + (kBites[1] - kBites[0]) * t * t + kWorse * std::max(0.f, phaseTime_ - limit_);
}

void World::Ops::hunger() {
  if (w.limit_ <= 0 || w.phase_ != Phase::Fighting) return;
  Maw& m = w.maw_;
  const auto tell = [&](int what) {
    Event e;
    e.kind = EventKind::Hunger, e.pick = what, e.pos = m.now.pos;
    w.events_.push_back(e);
  };
  if (!m.on) {
    m.on = true;
    const std::vector<glm::vec2>& open = w.fixed_->open;        // the place can be walked to
    const glm::vec2 room = w.arena().half * kMiddle;
    for (int tries = 0; tries < 200 && !open.empty(); ++tries) {
      const glm::vec2 at = open[std::min(open.size() - 1, size_t(random() * float(open.size())))];
      if (std::abs(at.x) > room.x || std::abs(at.y) > room.y) continue;
      m.end = at;
      break;
    }
  }
  m.now = w.safeIn(0);
  const auto passes = [&](float when) { return w.phaseTime_ > when - kStep / 2 && w.phaseTime_ <= when + kStep / 2; };
  if (passes(kWaits * w.limit_)) tell(0);
  if (passes(w.limit_)) tell(1);
  // It takes the same share of everybody's health, so of two who are both outside the one who is worse off falls first. Nothing helps against it but to get inside.
  // A fly that nobody flies pays with its own health only, or a swarm would be eaten several times over.
  const float bite = w.bite();
  for (Fighter& f : w.fighters_)
    if (f.act != Act::Dead && (f.fly ? w.outside(f.pos) : f.brain != Brain::Dummy && f.brain != Brain::Creature && w.bitten(f))) f.health = std::max(0.f, f.health - w.most(f) * bite * kStep);
}
bool World::bitten(const Fighter& f) const { return (hunger() && f.bay != Bay::Then) || (f.bay == Bay::Out && outside(f.pos)); }        // whoever is in the hangar is nowhere, but that doesn't help at the very end

// Whether a bot had better go, and where to. hurry: the edge is about to reach it, or has already
bool World::Ops::haven(const Fighter& self, glm::vec2& to, bool& hurry) const {
  constexpr float kEdge = 2.1f, kAhead[] = {6, 8, 10, 12};        // metres; seconds that it looks ahead, by level
  if (!w.shrinks() || w.hunger()) return false;
  const Ring &now = w.maw_.now, soon = w.safeIn(kAhead[size_t(w.memory_[size_t(self.id)].level)]);
  hurry = now.radius - glm::distance(self.pos, now.pos) < std::min(kEdge, now.radius * .5f);
  to = w.maw_.end;
  return hurry || glm::distance(self.pos, soon.pos) > soon.radius;
}
}  // namespace vor
