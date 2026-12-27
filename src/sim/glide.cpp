#include "ops.h"
#include <algorithm>
#include <cmath>
// The way through a rift: gone from the ground, out of it high above the same place, and down on a glider to wherever the fighter steers.
namespace vor {
namespace {
constexpr float kEps = 1e-4f;
constexpr float kDrop = .7f, kFall = 5;        // seconds until the glider is open, and how much faster it goes down at first, in metres per second
constexpr float kGrip = 34;                    // how quickly it changes direction, in metres per second and second
constexpr float kEase = 1.5f;                  // metres from the pointer where it begins to slow down
}  // namespace

// Without a direction the glider makes for the pointer.
void World::Ops::glide(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  const CharacterDef& d = w.def(f.def);
  const GlideDef& g = d.glide;
  for (int s = 0; s < kInputSlots; ++s) m.held[s] = m.spent[s] = in.hold[s], m.buffer[s] = m.queue[s] = 0;    // a key that is held on the way doesn't mean something else after the landing
  items(f, in, false);
  if (w.ability(f, Slot::Attack).shells > 0) load(f);
  f.knock = {0, 0}, f.perch = 0;
  f.air = kStep, f.lift = 1;                     // blows, blasts and traps on the ground pass below
  if (f.rift > 0) {
    f.rift -= kStep;
    f.invulnerable = std::max(f.invulnerable, 2 * kStep);
    if (f.rift > kEps) return;
    f.rift = 0, f.height = g.height, f.castTime = 0;
    emit(EventKind::Rifted, f, dirOf(f.facing), Slot::Ult).amount = g.height;
    return;
  }
  glm::vec2 want = in.move;
  if (const float l = glm::length(want); l > 1) want /= l;
  if (glm::length(want) < .1f) {
    const glm::vec2 to = in.aim - f.pos;
    const float far = glm::length(to);
    want = far < .1f ? glm::vec2(0) : to / far * std::min({1.f, far / kEase, std::sqrt(1.7f * kGrip * far) / g.speed});      // no faster than it can still stop there
  }
  f.castTime += kStep;                           // seconds in the air
  const glm::vec2 way = want * g.speed - f.vel;
  const float change = glm::length(way), most = kGrip * kStep;
  f.vel += change <= most ? way : way * (most / change);
  const float width = d.width();
  const bool high = f.height > Fighter::kHigh;
  if (high) f.pos = glm::clamp(f.pos + f.vel * kStep, -w.arena().half + width, w.arena().half - width);
  else slide(w.ground(), f.pos, f.vel * kStep, width, &f.vel);
  f.height -= ((in.hold[Slot::Attack] ? g.dive : g.sink) + kFall * std::max(0.f, 1 - f.castTime / kDrop)) * kStep;
  if (glm::length(f.vel) > .5f) face(f, f.vel, 6.f);
  // From here on it has to go around the walls.
  if (high && f.height <= Fighter::kHigh && overlaps(w.ground(), f.pos, width - .004f, true)) f.pos = freeSpot(w.ground(), f.pos, width);
  if (f.height > Fighter::kHigh) f.invulnerable = std::max(f.invulnerable, 2 * kStep);
  if (f.height > kEps) return;
  f.height = f.air = f.castTime = 0, f.lift = 0;
  if (overlaps(w.ground(), f.pos, width - .004f, true)) f.pos = freeSpot(w.ground(), f.pos, width);
  emit(EventKind::Alighted, f, dirOf(f.facing), Slot::Ult);
}

// To something worth having that is far enough from the opponent, or else to a good distance for the gun.
void World::Ops::steer(const Fighter& self, Input& in) {
  const Memory& m = w.memory_[size_t(self.id)];
  const bool weak = self.health < w.most(self) * .5f;
  glm::vec2 goal = m.seenPos + norm(self.pos - m.seenPos, {0, 1}) * (weak ? 11.f : 6.f);
  float best = 99;
  for (const Thing& t : w.things_) {
    if (!w.opens(self, t) && !(w.kind(t).pickup && useful(t, self))) continue;
    const float room = glm::distance(t.pos, m.seenPos), far = glm::distance(t.pos, self.pos) - (weak ? 1.5f * std::min(12.f, room) : 0.f);
    if (room > 5 && far < best && !w.outside(t.pos)) best = far, goal = t.pos + glm::vec2(0, .9f);
  }
  if (w.outside(goal) && !w.hunger()) goal = w.maw_.next.pos;
  goal = freeSpot(w.ground(), glm::clamp(goal, -w.arena().half + 1.f, w.arena().half - 1.f), w.def(self.def).width());
  in.aim = goal;
  const GlideDef& g = w.def(self.def).glide;
  const float slow = std::max(0.f, g.speed - glm::dot(self.vel, norm(goal - self.pos, {0, 1}))), takes = glm::distance(goal, self.pos) / g.speed + slow * slow / (2 * kGrip * g.speed) + g.speed / (4 * kGrip);
  in.hold[Slot::Attack] = takes < std::max(.1f, self.height / g.dive - .15f);      // dives as soon as it will still get there
}
}  // namespace vor
