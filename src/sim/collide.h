#pragma once
#include "sim.h"
#include "trig.h"
#include <algorithm>
#include <bit>
#include <cmath>
// Geometry for circles moving among rotated boxes, circles and the arena border. Internal to vor_sim.
namespace vor {
struct Sweep { bool hit = false; float t = 1; glm::vec2 normal{0}; int built = -1; bool border = false; int wall = -1; };  // wall: index of the wall of the arena that was hit. t is the fraction of the way from a to b; built: index of the built wall that was hit
// The parts of a wall from the one with the number `from` up to but without `to`, as a wall.
Wall partOf(const Wall&, int from, int to);
int partAt(const Wall&, glm::vec2 p);           // the part that is closest to a place
// What stands in the way: the arena, and walls that were built during the fight. The map only makes it faster. holes: a bit for each part that is gone, for each wall of the arena.
struct Ground {
  const ArenaDef& arena;
  const std::vector<Wall>* built = nullptr;
  const WallMap* map = nullptr;
  const std::vector<uint8_t>* holes = nullptr;
  Ground(const ArenaDef& a, const std::vector<Wall>* b = nullptr, const WallMap* m = nullptr, const std::vector<uint8_t>* h = nullptr) : arena(a), built(b), map(m && m->exists() ? m : nullptr), holes(h && !h->empty() ? h : nullptr) {}
  size_t size() const { return arena.walls.size() + (built ? built->size() : 0); }
  const Wall& operator[](size_t i) const { return i < arena.walls.size() ? arena.walls[i] : (*built)[i - arena.walls.size()]; }
};

inline glm::vec2 dirOf(float angle) { return {sinOf(angle), cosOf(angle)}; }
inline float angleOf(glm::vec2 d) { return atan2Of(d.x, d.y); }
inline glm::vec2 norm(glm::vec2 v, glm::vec2 fallback) {
  const float l = glm::length(v);
  return l > 1e-5f ? v / l : fallback;
}

// Calls each(wall, index) for what is left of a wall of the arena, once for each stretch of it that still hangs together.
template <class Each> bool standing(const Ground& ground, size_t i, Each&& each) {
  const Wall& w = ground.arena.walls[i];
  const unsigned gone = ground.holes ? (*ground.holes)[i] : 0u;
  if (!gone) return each(w, i);
  for (int from = 0; from < w.parts; ++from) {
    if (gone >> from & 1u) continue;
    int to = from + 1;
    while (to < w.parts && !(gone >> to & 1u)) ++to;
    if (each(partOf(w, from, to), i)) return true;
    from = to;
  }
  return false;
}
// Calls each(wall, index) in the order of the index for at least every wall within r of the line a -> b, until it returns true.
template <class Each> bool nearby(const Ground& ground, glm::vec2 a, glm::vec2 b, float r, Each&& each) {
  const size_t fixed = ground.arena.walls.size();
  if (!ground.map) {
    for (size_t i = 0; i < ground.size(); ++i) if (i < fixed ? standing(ground, i, each) : each(ground[i], i)) return true;
    return false;
  }
  const WallMap& map = *ground.map;
  const auto place = [](float v, int most) { return v > 0 ? int(std::min(v / WallMap::kCell, float(most - 1))) : 0; };
  const glm::vec2 lo = glm::min(a, b) - r - map.corner, hi = glm::max(a, b) + r - map.corner;
  const int x0 = place(lo.x, map.across), x1 = place(hi.x, map.across), y0 = place(lo.y, map.down), y1 = place(hi.y, map.down);
  if (x0 == x1 && y0 == y1) {
    const size_t c = size_t(y0 * map.across + x0);
    for (uint32_t k = map.from[c]; k < map.from[c + 1]; ++k) if (standing(ground, size_t(map.list[k]), each)) return true;
  } else {
    uint64_t some[WallMap::kMost / 64]{};
    const glm::vec2 d = b - a;
    for (int y = y0; y <= y1; ++y) {
      int from = x0, to = x1;
      if (y1 > y0 && std::abs(d.y) > 1e-3f) {                      // only the squares of this row that the line passes
        const float top = map.corner.y + float(y) * WallMap::kCell - r, bottom = top + WallMap::kCell + 2 * r;
        const float s = std::clamp((top - a.y) / d.y, 0.f, 1.f), t = std::clamp((bottom - a.y) / d.y, 0.f, 1.f);
        const float p = a.x + d.x * s - map.corner.x, q = a.x + d.x * t - map.corner.x;
        if (y > 0 && y < map.down - 1) from = place(std::min(p, q) - r - .01f, map.across), to = place(std::max(p, q) + r + .01f, map.across);
      }
      for (uint32_t k = map.from[size_t(y * map.across + from)], end = map.from[size_t(y * map.across + to) + 1]; k < end; ++k) some[map.list[k] >> 6] |= uint64_t(1) << (map.list[k] & 63);
    }
    for (size_t w = 0; w * 64 < fixed; ++w)
      for (uint64_t bits = some[w]; bits; bits &= bits - 1)
        if (const size_t i = w * 64 + size_t(std::countr_zero(bits)); standing(ground, i, each)) return true;
  }
  if (ground.built) {
    const glm::vec2 from = glm::min(a, b) - r - .01f, to = glm::max(a, b) + r + .01f;
    for (size_t i = 0; i < ground.built->size(); ++i) {
      const Wall& w = (*ground.built)[i];
      const float wide = w.circle ? w.half.x : w.half.x + w.half.y;
      if (w.center.x + wide < from.x || w.center.x - wide > to.x || w.center.y + wide < from.y || w.center.y - wide > to.y) continue;
      if (each(w, fixed + i)) return true;
    }
  }
  return false;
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
void slide(const Ground&, glm::vec2& p, glm::vec2 delta, float radius, glm::vec2* velA = nullptr, glm::vec2* velB = nullptr, bool low = true);      // low: low walls are in the way as well
// Nearest free place, for spawning.
glm::vec2 freeSpot(const Ground&, glm::vec2 p, float radius);
// A wall given relative to something that stands at `pos`, turned by `angle`.
Wall placed(const Wall&, glm::vec2 pos, float angle);
// Does a circle travelling a -> b touch the target circle? t is the fraction where it first does.
bool sweepHits(glm::vec2 a, glm::vec2 b, float radius, glm::vec2 target, float targetRadius, float& t);
}
