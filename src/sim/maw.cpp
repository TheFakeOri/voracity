#include "ops.h"
#include <algorithm>
#include <cmath>
// The hunger: the safe area of a round. It closes in stages around places that were drawn for this round, each one inside the one before,
// and whoever stands outside is eaten. Everybody is told in good time where it will be next. At World::roundLimit() nothing of it is left, so every round ends.
namespace vor {
namespace {
constexpr float kDt = World::kStep;
// waits, closes: shares of the round's limit, which add up to 1. leaves: the radius, as a share of what covers the whole arena, but not less than `least` metres.
// bites: share of the full health that is lost outside in every second, from the moment it begins to close.
struct Stage { float waits, closes, leaves, least, bites; };
constexpr Stage kStages[] = {{.200f, .170f, .42f, 9.f, .02f}, {.110f, .120f, .19f, 5.5f, .04f}, {.100f, .085f, .075f, 3.2f, .07f}, {.080f, .135f, 0, 0, .10f}};
constexpr int kCount = int(std::size(kStages));
constexpr float kWorse = .012f;                  // once nothing is left, it bites this much harder with every second
constexpr float kMiddle = .3f;                   // the first area lies within this share of the arena around its middle, so that it is not a gift for whoever starts on that side

float begins(int stage) { float t = 0; for (int i = 0; i < stage; ++i) t += kStages[i].waits + kStages[i].closes; return t; }      // share of the limit
}  // namespace

float World::closesIn() const { return maw_.stage < 0 ? 0 : (begins(maw_.stage) + kStages[maw_.stage].waits) * limit_ - phaseTime_; }
float World::closedIn() const { return maw_.stage < 0 ? 0 : begins(maw_.stage + 1) * limit_ - phaseTime_; }
float World::bite() const { return maw_.stage < 0 ? 0 : hunger() ? kStages[kCount - 1].bites + kWorse * (phaseTime_ - limit_) : kStages[closesIn() > 0 ? std::max(0, maw_.stage - 1) : maw_.stage].bites; }

void World::Ops::hunger() {
  if (w.limit_ <= 0 || w.phase_ != Phase::Fighting) return;
  Maw& m = w.maw_;
  const auto tell = [&](bool closing) {
    Event e;
    e.kind = EventKind::Hunger, e.pick = m.stage, e.amount = closing, e.pos = m.next.pos;
    w.events_.push_back(e);
  };
  const auto draw = [&](int stage) {             // where it closes to next
    const ArenaDef& a = w.arena();
    if (stage == 0) m.last = {{0, 0}, glm::length(a.half)}; else m.last = m.next;
    m.stage = int8_t(stage), m.now = m.last;
    const Stage& s = kStages[stage];
    m.next = {m.last.pos, s.leaves > 0 ? std::min(m.last.radius, std::max(s.least, s.leaves * glm::length(a.half))) : 0.f};
    const std::vector<glm::vec2>& open = w.fixed_->open;        // its middle can be walked to
    const glm::vec2 room = a.half * (stage == 0 ? kMiddle : 1.f);
    for (int tries = 0; tries < 200 && !open.empty() && m.next.radius > 0; ++tries) {
      const glm::vec2 at = open[std::min(open.size() - 1, size_t(random() * float(open.size())))];
      if (glm::distance(at, m.last.pos) > m.last.radius - m.next.radius || std::abs(at.x) > room.x || std::abs(at.y) > room.y) continue;
      m.next.pos = at;
      break;
    }
  };
  if (m.stage < 0) draw(0);
  else if (m.stage + 1 < kCount && w.closedIn() < kStep / 2) draw(m.stage + 1), tell(false);
  const float left = w.closesIn(), lasts = kStages[m.stage].closes * w.limit_;
  if (left < kStep / 2 && left > -kStep / 2) tell(true);
  const float t = std::clamp(-left / lasts, 0.f, 1.f);
  m.now = {glm::mix(m.last.pos, m.next.pos, t), glm::mix(m.last.radius, m.next.radius, t)};
  // It takes the same share of everybody's health, so of two who are both outside the one who is worse off falls first. Nothing helps against it but to get inside.
  const float bite = w.bite();
  for (Fighter& f : w.fighters_)
    if (f.act != Act::Dead && f.brain != Brain::Dummy && f.brain != Brain::Creature && w.bitten(f)) f.health = std::max(0.f, f.health - w.most(f) * bite * kStep);
}
bool World::bitten(const Fighter& f) const { return hunger() || (f.bay == Bay::Out && outside(f.pos)); }        // whoever is in the hangar is nowhere, but that doesn't help at the very end

// Whether a bot had better go, and where to. hurry: the edge is about to reach it, or has already
bool World::Ops::haven(const Fighter& self, glm::vec2& to, bool& hurry) const {
  constexpr float kEdge = .9f, kAhead = 1.2f, kDeep = 1.5f, kSlack[] = {2, 4, 6, 7};        // metres; seconds to spare, by level
  if (!w.shrinks() || w.hunger()) return false;
  const Ring &now = w.maw_.now, &next = w.maw_.next;
  const bool closing = w.closesIn() <= 0;
  const float in = now.radius - glm::distance(self.pos, now.pos), way = glm::distance(self.pos, next.pos) - next.radius + std::min(kDeep, next.radius * .4f);
  hurry = in < std::min(kEdge + (closing ? kAhead : 0.f), now.radius * .5f);
  to = next.pos;
  // The way around walls and water is longer than the straight one.
  return hurry || (way > 0 && w.closesIn() < 1.5f * way / std::max(1.f, w.def(self.def).speed) + kSlack[size_t(w.memory_[size_t(self.id)].level)]);
}
}  // namespace vor
