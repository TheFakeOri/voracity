#include "hide.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
namespace vor {
namespace {
constexpr float kNear = .12f;                    // what comes closer than this is left out of the picture
constexpr size_t kMost = 24000;                  // triangles per picture
}

std::vector<Solid> solidsOf(const ModelData& m) {
  std::vector<Solid> out(m.prims.size());
  for (size_t i = 0; i < m.prims.size(); ++i) {
    const Primitive& p = m.prims[i];
    const MaterialData& mat = m.materials[size_t(p.material)];
    const glm::vec3 span = (p.bounds.hi - p.bounds.lo) * p.metresPerUnit;
    if (p.skinned || mat.alpha != AlphaMode::Opaque || mat.kind != 0 || span.y < 1.1f || std::max(span.x, span.z) < .8f) continue;
    out[i].twoSided = mat.doubleSided;
    const auto add = [&](uint32_t first, uint32_t count, float shape) {
      Solid::Version v;
      v.shape = shape;
      std::unordered_map<uint32_t, uint32_t> known;
      for (uint32_t k = first; k < first + count; ++k) {
        const auto [it, fresh] = known.try_emplace(m.indices[k], uint32_t(v.corners.size()));
        if (fresh) v.corners.push_back(m.vertices[size_t(p.vertexOffset) + m.indices[k]].pos);
        v.indices.push_back(it->second);
      }
      out[i].versions.push_back(std::move(v));
    };
    add(p.firstIndex, p.indexCount, 0);
    for (const Simpler& s : p.simpler) add(s.firstIndex, s.indexCount, s.shape);
  }
  return out;
}

void Blinds::open(const glm::mat4& viewProj, glm::vec3 eye, float perHeight) {
  view_ = viewProj, eye_ = eye, perPixel_ = perHeight / kHigh, ready_ = false;
  near_.assign(size_t(kWide * kHigh), 0.f);
}

void Blinds::draw(std::vector<Piece>& pieces) {
  const auto away = [&](const Piece& p) { return std::max(glm::length(eye_ - glm::clamp(eye_, p.box->lo, p.box->hi)), .3f); };
  const auto worth = [&](const Piece& p) { const glm::vec3 s = p.box->hi - p.box->lo; const float d = away(p); return s.y * std::max(s.x, s.z) / (d * d); };
  std::sort(pieces.begin(), pieces.end(), [&](const Piece& a, const Piece& b) { return worth(a) > worth(b); });
  size_t left = kMost;
  for (const Piece& p : pieces) {
    if (worth(p) < .004f) break;
    const float allowed = .5f * perPixel_ * away(p);                    // the edge that `thin_` loses makes up for it
    const Solid::Version* best = &p.solid->versions[0];
    for (const Solid::Version& v : p.solid->versions) if (v.shape * p.scale <= allowed) best = &v;
    if (best->indices.size() / 3 > left) continue;
    left -= best->indices.size() / 3;
    raster(p, *best);
  }
  // Everything loses its outermost pixel, which may be covered only in part.
  const size_t w = size_t(kWide);
  thin_.assign(near_.size(), 0.f);
  spots_.clear();
  std::vector<float>& row = tiles_;
  row.assign(near_.size(), 0.f);
  for (size_t y = 0; y < size_t(kHigh); ++y) {
    const float* from = &near_[y * w];
    float* to = &row[y * w];
    for (size_t x = 1; x + 1 < w; ++x) to[x] = std::min(from[x], std::min(from[x - 1], from[x + 1]));
    to[0] = std::min(from[0], from[1]), to[w - 1] = std::min(from[w - 1], from[w - 2]);
  }
  for (size_t y = 0; y < size_t(kHigh); ++y) {
    const float *a = &row[(y ? y - 1 : y) * w], *b = &row[y * w], *c = &row[(y + 1 < size_t(kHigh) ? y + 1 : y) * w];
    float* to = &thin_[y * w];
    for (size_t x = 0; x < w; ++x) to[x] = std::min(b[x], std::min(a[x], c[x]));
  }
  constexpr size_t tw = size_t(kWide / kTile);
  tiles_.assign(tw * size_t(kHigh / kTile), 1e9f);
  for (size_t y = 0; y < size_t(kHigh); ++y) for (size_t x = 0; x < w; ++x) { float& t = tiles_[y / kTile * tw + x / kTile]; t = std::min(t, thin_[y * w + x]); }
  ready_ = true;
}

void Blinds::raster(const Piece& p, const Solid::Version& v) {
  const glm::mat4 to = view_ * *p.world;
  const glm::vec3 eye = glm::vec3(glm::inverse(*p.world) * glm::vec4(eye_, 1));       // sides are told apart where the shape was made
  spots_.resize(v.corners.size());
  for (size_t i = 0; i < v.corners.size(); ++i) {
    const glm::vec4 c = to * glm::vec4(v.corners[i], 1);
    spots_[i] = c.w > kNear ? glm::vec3((c.x / c.w * .5f + .5f) * kWide, (c.y / c.w * .5f + .5f) * kHigh, 1 / c.w) : glm::vec3(0);
  }
  for (size_t i = 0; i + 2 < v.indices.size(); i += 3) {
    const uint32_t ia = v.indices[i], ib = v.indices[i + 1], ic = v.indices[i + 2];
    const glm::vec3 &a = spots_[ia], &b = spots_[ib], &c = spots_[ic];
    if (a.z <= 0 || b.z <= 0 || c.z <= 0) continue;
    const int x0 = std::max(0, int(std::ceil(std::min({a.x, b.x, c.x}) - .5f))), x1 = std::min(kWide - 1, int(std::floor(std::max({a.x, b.x, c.x}) - .5f)));
    const int y0 = std::max(0, int(std::ceil(std::min({a.y, b.y, c.y}) - .5f))), y1 = std::min(kHigh - 1, int(std::floor(std::max({a.y, b.y, c.y}) - .5f)));
    if (x0 > x1 || y0 > y1) continue;
    if (!p.solid->twoSided) {
      const glm::vec3 &pa = v.corners[ia], &pb = v.corners[ib], &pc = v.corners[ic];
      if (glm::dot(glm::cross(pb - pa, pc - pa), eye - pa) <= 0) continue;
    }
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-6f) continue;
    const float k = 1 / area;
    const float ux = (b.y - c.y) * k, uy = (c.x - b.x) * k, vx = (c.y - a.y) * k, vy = (a.x - c.x) * k;      // shares of a and b, per pixel
    const float px = float(x0) + .5f - c.x, py = float(y0) + .5f - c.y;
    float u0 = ux * px + uy * py, v0 = vx * px + vy * py;
    const float zx = (a.z - c.z) * ux + (b.z - c.z) * vx, zy = (a.z - c.z) * uy + (b.z - c.z) * vy, least = std::min({a.z, b.z, c.z});
    float z0 = c.z + (a.z - c.z) * u0 + (b.z - c.z) * v0;
    const float slack = .5f * (std::fabs(zx) + std::fabs(zy));          // the farthest it is within the pixel
    for (int y = y0; y <= y1; ++y, u0 += uy, v0 += vy, z0 += zy) {
      float* row = &near_[size_t(y * kWide)];
      float s = u0, t = v0, z = z0;
      for (int x = x0; x <= x1; ++x, s += ux, t += vx, z += zx)
        if (s >= 0 && t >= 0 && s + t <= 1) row[x] = std::max(row[x], std::max(z - slack, least));
    }
  }
}

bool Blinds::hides(const Box& b) const {
  if (!ready_) return false;
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, close = 0;
  for (int i = 0; i < 8; ++i) {
    const glm::vec4 c = view_ * glm::vec4(i & 1 ? b.hi.x : b.lo.x, i & 2 ? b.hi.y : b.lo.y, i & 4 ? b.hi.z : b.lo.z, 1);
    if (c.w <= kNear) return false;
    const float x = (c.x / c.w * .5f + .5f) * kWide, y = (c.y / c.w * .5f + .5f) * kHigh;
    x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y), close = std::max(close, 1 / c.w);
  }
  const int l = std::max(0, int(std::floor(x0))), r = std::min(kWide - 1, int(std::floor(x1))), t = std::max(0, int(std::floor(y0))), d = std::min(kHigh - 1, int(std::floor(y1)));
  if (l > r || t > d) return false;
  const float needed = close * 1.002f;
  bool all = true;
  for (int y = t / kTile; all && y <= d / kTile; ++y) for (int x = l / kTile; x <= r / kTile; ++x) if (tiles_[size_t(y * (kWide / kTile) + x)] <= needed) { all = false; break; }
  if (all) return true;
  for (int y = t; y <= d; ++y) for (int x = l; x <= r; ++x) if (thin_[size_t(y * kWide + x)] <= needed) return false;
  return true;
}
}
