#include "collide.h"
#include <algorithm>
#include <cmath>
namespace vor {
namespace {
constexpr float kSkin = 1e-3f;
glm::vec2 axisX(float a) { return {cosOf(a), -sinOf(a)}; }

bool rayCircle(glm::vec2 a, glm::vec2 d, glm::vec2 c, float r, float& t) {
  const glm::vec2 m = a - c;
  const float dd = glm::dot(d, d), b = glm::dot(m, d), k = glm::dot(m, m) - r * r;
  if (dd < 1e-12f || b >= 0) return false;
  const float disc = b * b - dd * k;
  if (disc < 0) return false;
  t = std::max(0.f, (-b - std::sqrt(disc)) / dd);
  return t <= 1;
}
bool rayBox(glm::vec2 a, glm::vec2 d, glm::vec2 h, float& t) {
  float lo = 0, hi = 1;
  for (int i = 0; i < 2; ++i) {
    if (std::abs(d[i]) < 1e-9f) {
      if (std::abs(a[i]) >= h[i]) return false;
      continue;
    }
    float t0 = (-h[i] - a[i]) / d[i], t1 = (h[i] - a[i]) / d[i];
    if (t0 > t1) std::swap(t0, t1);
    lo = std::max(lo, t0);
    hi = std::min(hi, t1);
    if (lo > hi) return false;
  }
  t = lo;
  return true;
}
bool sweepWall(const Wall& w, glm::vec2 a, glm::vec2 b, float r, float& t, glm::vec2& normal) {
  const glm::vec2 d = b - a;
  if (penetration(w, a, r, normal) > 0) {
    t = 0;
    return glm::dot(d, normal) < 0;
  }
  bool hit = false;
  float best = 2, s = 0;
  if (w.circle) {
    if (rayCircle(a, d, w.center, w.half.x + r, s)) hit = true, best = s;
  } else {
    // A box grown by r with round corners: two boxes and four circles.
    const glm::vec2 x = axisX(w.angle), z = dirOf(w.angle), rel = a - w.center;
    const glm::vec2 la{glm::dot(rel, x), glm::dot(rel, z)}, ld{glm::dot(d, x), glm::dot(d, z)};
    if (rayBox(la, ld, w.half + glm::vec2{r, 0}, s) && s < best) hit = true, best = s;
    if (rayBox(la, ld, w.half + glm::vec2{0, r}, s) && s < best) hit = true, best = s;
    for (int i = 0; i < 4 && r > 0; ++i) {
      const glm::vec2 c{(i & 1) ? w.half.x : -w.half.x, (i & 2) ? w.half.y : -w.half.y};
      if (rayCircle(la, ld, c, r, s) && s < best) hit = true, best = s;
    }
  }
  if (!hit) return false;
  t = best;
  penetration(w, a + d * best, r, normal);
  return true;
}
glm::vec2 clampToBorder(const ArenaDef& arena, glm::vec2 p, float r) {
  const glm::vec2 lim = glm::max(arena.half - glm::vec2(r), glm::vec2(0));
  return glm::clamp(p, -lim, lim);
}
}  // namespace

Wall partOf(const Wall& w, int from, int to) {
  Wall out = w;
  const bool wide = w.half.x >= w.half.y;
  const float length = 2 * (wide ? w.half.x : w.half.y), each = length / float(w.parts);
  out.center += (wide ? axisX(w.angle) : dirOf(w.angle)) * (each * float(from + to) * .5f - length * .5f);
  (wide ? out.half.x : out.half.y) = each * float(to - from) * .5f;
  out.parts = to - from;
  return out;
}
int partAt(const Wall& w, glm::vec2 p) {
  if (w.parts <= 1 || w.circle) return 0;
  const bool wide = w.half.x >= w.half.y;
  const float half = wide ? w.half.x : w.half.y, along = glm::dot(p - w.center, wide ? axisX(w.angle) : dirOf(w.angle));
  return std::clamp(int(std::floor((along + half) / (2 * half) * float(w.parts))), 0, w.parts - 1);
}

void WallMap::build(const ArenaDef& a) {
  *this = {};
  if (a.walls.empty() || a.walls.size() > kMost) return;
  corner = -a.half, across = std::max(1, int(std::ceil(2 * a.half.x / kCell))), down = std::max(1, int(std::ceil(2 * a.half.y / kCell)));
  std::vector<std::vector<uint16_t>> squares(size_t(across) * size_t(down));
  for (size_t i = 0; i < a.walls.size(); ++i) {
    const Wall& w = a.walls[i];
    const glm::vec2 x = glm::abs(axisX(w.angle)), z = glm::abs(dirOf(w.angle)), size = (w.circle ? glm::vec2(w.half.x) : x * w.half.x + z * w.half.y) + .02f;
    const glm::vec2 lo = (w.center - size - corner) / kCell, hi = (w.center + size - corner) / kCell;
    for (int py = std::clamp(int(std::floor(lo.y)), 0, down - 1); py <= std::clamp(int(std::floor(hi.y)), 0, down - 1); ++py)
      for (int px = std::clamp(int(std::floor(lo.x)), 0, across - 1); px <= std::clamp(int(std::floor(hi.x)), 0, across - 1); ++px) squares[size_t(py * across + px)].push_back(uint16_t(i));
  }
  for (const std::vector<uint16_t>& s : squares) from.push_back(uint32_t(list.size())), list.insert(list.end(), s.begin(), s.end());
  from.push_back(uint32_t(list.size()));
}

bool cutsSight(const Wall& w, glm::vec2 a, glm::vec2 b) {
  if (!w.tall()) return false;
  const glm::vec2 h = w.half * w.core, d = b - a;
  if (w.circle) {
    if (glm::distance(a, w.center) <= h.x || glm::distance(b, w.center) <= h.x) return false;
    const float dd = glm::dot(d, d), t = dd > 1e-12f ? glm::clamp(glm::dot(w.center - a, d) / dd, 0.f, 1.f) : 0.f;
    return glm::distance(a + d * t, w.center) < h.x;
  }
  const glm::vec2 x = axisX(w.angle), z = dirOf(w.angle);
  const auto local = [&](glm::vec2 p) { return glm::vec2(glm::dot(p - w.center, x), glm::dot(p - w.center, z)); };
  const auto inside = [&](glm::vec2 p) { return std::abs(p.x) <= h.x && std::abs(p.y) <= h.y; };
  const glm::vec2 la = local(a), lb = local(b);
  float t = 0;
  return !inside(la) && !inside(lb) && rayBox(la, lb - la, h, t);
}

float penetration(const Wall& w, glm::vec2 p, float r, glm::vec2& normal) {
  const glm::vec2 rel = p - w.center;
  if (w.circle) {
    normal = norm(rel, {0, 1});
    return w.half.x + r - glm::length(rel);
  }
  const glm::vec2 x = axisX(w.angle), z = dirOf(w.angle);
  const glm::vec2 l{glm::dot(rel, x), glm::dot(rel, z)}, q = glm::clamp(l, -w.half, w.half), diff = l - q;
  const float len = glm::length(diff);
  if (len > 1e-6f) {
    normal = (x * diff.x + z * diff.y) / len;
    return r - len;
  }
  const glm::vec2 gap = w.half - glm::abs(l);
  if (gap.x < gap.y) {
    normal = l.x < 0 ? -x : x;
    return r + gap.x;
  }
  normal = l.y < 0 ? -z : z;
  return r + gap.y;
}

bool overlaps(const Ground& ground, glm::vec2 p, float r, bool includeLow) {
  if (p != clampToBorder(ground.arena, p, r)) return true;
  glm::vec2 n;
  return nearby(ground, p, p, r, [&](const Wall& w, size_t) { return (includeLow || !w.low) && penetration(w, p, r, n) > 0; });
}

Sweep sweepBorder(const ArenaDef& arena, glm::vec2 a, glm::vec2 b, float r) {
  Sweep out;
  const glm::vec2 d = b - a, lim = glm::max(arena.half - glm::vec2(r), glm::vec2(0));
  for (int i = 0; i < 2; ++i) {
    if (std::abs(b[i]) <= lim[i] || d[i] * b[i] <= 0) continue;
    const float t = std::clamp((std::copysign(lim[i], b[i]) - a[i]) / d[i], 0.f, 1.f);
    if (!out.hit || t < out.t) {
      out.hit = out.border = true, out.t = t, out.normal = {0, 0};
      out.normal[i] = b[i] > 0 ? -1.f : 1.f;
    }
  }
  return out;
}
Sweep sweepCircle(const Ground& ground, glm::vec2 a, glm::vec2 b, float r, bool includeLow) {
  const ArenaDef& arena = ground.arena;
  Sweep out = sweepBorder(arena, a, b, r);
  float t = 0;
  glm::vec2 n;
  nearby(ground, a, b, r, [&](const Wall& w, size_t i) {
    if ((includeLow || !w.low) && sweepWall(w, a, b, r, t, n) && (!out.hit || t < out.t)) out = {true, t, n, int(i) - int(arena.walls.size()), false, i < arena.walls.size() ? int(i) : -1};
    return false;
  });
  out.built = std::max(out.built, -1);
  return out;
}
Sweep sweepOver(const Ground& ground, glm::vec2 a, glm::vec2 b, float r, float from, float to) {
  Sweep out = sweepBorder(ground.arena, a, b, r);
  const auto meet = [&](const Wall& w, int which) {
    float t = 0;
    glm::vec2 n;
    const bool above = from >= w.height && penetration(w, a, r, n) > 0;
    if (!above && !sweepWall(w, a, b, r, t, n)) return;
    if (above || from + (to - from) * t >= w.height) {                 // over its edge, but perhaps down onto its top
      if (to >= w.height || penetration(w, b, r, n) <= 0) return;
      t = (from - w.height) / (from - to);
    }
    if (!out.hit || t < out.t) out = {true, t, n, which, false, which < 0 ? which + int(ground.arena.walls.size()) : -1};
  };
  nearby(ground, a, b, r, [&](Wall w, size_t i) {
    const int which = int(i) - int(ground.arena.walls.size());
    if (w.core < 1) {                                                  // a plinth, and what stands on it
      Wall foot = w;
      foot.height = std::min(w.height, .9f);
      meet(foot, which);
      w.half *= w.core;
    }
    meet(w, which);
    return false;
  });
  out.built = std::max(out.built, -1);
  return out;
}

void slide(const Ground& ground, glm::vec2& p, glm::vec2 delta, float r, glm::vec2* velA, glm::vec2* velB, bool low) {
  const ArenaDef& arena = ground.arena;
  // Short steps, never longer than a fraction of the radius, so that nothing is skipped however thin.
  const float len = glm::length(delta);
  if (!(len > 0) || !std::isfinite(len)) return;
  const int steps = std::clamp(int(std::ceil(len / (r * .4f))), 1, 256);
  const auto stop = [&](glm::vec2 n) {
    for (glm::vec2* v : {velA, velB})
      if (v) *v -= n * std::min(0.f, glm::dot(*v, n));
  };
  for (int i = 0; i < steps; ++i) {
    const glm::vec2 before = p;
    p += delta / float(steps);
    bool clear = false;
    for (int pass = 0; pass < 6 && !clear; ++pass) {
      clear = true;
      const glm::vec2 inside = clampToBorder(arena, p, r);
      for (int k = 0; k < 2; ++k)
        if (inside[k] != p[k]) {
          glm::vec2 n{0};
          n[k] = p[k] > 0 ? -1.f : 1.f;
          stop(n);
        }
      p = inside;
      nearby(ground, p, p, 2 * r + .5f, [&](const Wall& w, size_t) {       // a bit farther, as it moves on the way
        glm::vec2 n;
        if (w.low && !low) return false;
        const float depth = penetration(w, p, r, n);
        if (depth <= 0) return false;
        p += n * (depth + 1e-5f);
        stop(n);
        if (depth > kSkin) clear = false;
        return false;
      });
      p = clampToBorder(arena, p, r);
    }
    if (!clear && overlaps(ground, p, r - 2 * kSkin, low)) {  // wedged in a tight corner: stay put
      p = before;
      return;
    }
  }
}

glm::vec2 freeSpot(const Ground& ground, glm::vec2 p, float r) {
  const ArenaDef& arena = ground.arena;
  p = clampToBorder(arena, p, r);
  if (!overlaps(ground, p, r, true)) return p;
  for (float ring = .1f; ring < arena.half.x + arena.half.y; ring += .1f)
    for (int i = 0; i < 24; ++i) {
      const glm::vec2 q = p + dirOf(float(i) * 6.2831853f / 24.f) * ring;
      if (!overlaps(ground, q, r, true)) return q;
    }
  return p;
}

Wall placed(const Wall& w, glm::vec2 pos, float angle) {
  Wall out = w;
  out.center = pos + axisX(angle) * w.center.x + dirOf(angle) * w.center.y;
  out.angle = w.angle + angle;
  return out;
}

bool sweepHits(glm::vec2 a, glm::vec2 b, float r, glm::vec2 target, float targetRadius, float& t) {
  const float reach = r + targetRadius;
  if (glm::dot(a - target, a - target) <= reach * reach) {
    t = 0;
    return true;
  }
  return rayCircle(a, b - a, target, reach, t);
}
}  // namespace vor
