#pragma once
#include "sim.h"
#include "trig.h"
#include <cmath>
// Geometry for circles moving among rotated boxes, circles and the arena border. Internal to vor_sim.
namespace vor {
struct Sweep { bool hit = false; float t = 1; glm::vec2 normal{0}; int built = -1; bool border = false; };  // t is the fraction of the way from a to b; built: index of the built wall that was hit
// What stands in the way: the arena, and walls that were built during the fight.
struct Ground {
  const ArenaDef& arena;
  const std::vector<Wall>* built = nullptr;
  Ground(const ArenaDef& a, const std::vector<Wall>* b = nullptr) : arena(a), built(b) {}
  size_t size() const { return arena.walls.size() + (built ? built->size() : 0); }
  const Wall& operator[](size_t i) const { return i < arena.walls.size() ? arena.walls[i] : (*built)[i - arena.walls.size()]; }
};

inline glm::vec2 dirOf(float angle) { return {sinOf(angle), cosOf(angle)}; }
inline float angleOf(glm::vec2 d) { return atan2Of(d.x, d.y); }
inline glm::vec2 norm(glm::vec2 v, glm::vec2 fallback) {
  const float l = glm::length(v);
  return l > 1e-5f ? v / l : fallback;
}

// First contact of a circle travelling a -> b. A circle already touching something only counts if it moves further in.
Sweep sweepCircle(const Ground&, glm::vec2 a, glm::vec2 b, float radius, bool includeLow);
// The same for something that is `from` metres above the ground at a and `to` metres at b: goes over what is lower. The border has no top.
Sweep sweepOver(const Ground&, glm::vec2 a, glm::vec2 b, float radius, float from, float to);
Sweep sweepBorder(const ArenaDef&, glm::vec2 a, glm::vec2 b, float radius);
// How deep the circle is inside the wall (<= 0 when clear) and the way out.
float penetration(const Wall&, glm::vec2 p, float radius, glm::vec2& normal);
// Does the tall part of the wall cut the line a -> b? A wall that holds one of the ends doesn't.
bool cutsSight(const Wall&, glm::vec2 a, glm::vec2 b);
bool overlaps(const Ground&, glm::vec2 p, float radius, bool includeLow);
// Moves p by delta, sliding along whatever is in the way; removes the blocked part of the velocities given.
void slide(const Ground&, glm::vec2& p, glm::vec2 delta, float radius, glm::vec2* velA = nullptr, glm::vec2* velB = nullptr);
// Nearest free place, for spawning.
glm::vec2 freeSpot(const Ground&, glm::vec2 p, float radius);
// A wall given relative to something that stands at `pos`, turned by `angle`.
Wall placed(const Wall&, glm::vec2 pos, float angle);
// Does a circle travelling a -> b touch the target circle? t is the fraction where it first does.
bool sweepHits(glm::vec2 a, glm::vec2 b, float radius, glm::vec2 target, float targetRadius, float& t);
}
