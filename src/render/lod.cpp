#include "lod.h"
#include <algorithm>
#include <meshoptimizer.h>
namespace vor {
namespace {
constexpr uint32_t kFew = 96;                 // indices: not worth another version
struct Version { std::vector<uint32_t> indices; float error = 0, shape = 0; };

// How badly the corners' directions fit the sides they belong to, 0..1. Where a flat stone loses its rim, light bends over it like over a pillow.
float bent(const Vertex* v, const std::vector<uint32_t>& idx, size_t n) {
  double sum = 0, area = 0;
  for (size_t i = 0; i + 2 < n; i += 3) {
    const Vertex &a = v[idx[i]], &b = v[idx[i + 1]], &c = v[idx[i + 2]];
    const glm::vec3 face = glm::cross(b.pos - a.pos, c.pos - a.pos);
    const float l = glm::length(face);
    if (!(l > 0)) continue;
    for (const Vertex* k : {&a, &b, &c}) sum += l - std::min(l, glm::dot(face, glm::vec3(k->normal[0], k->normal[1], k->normal[2]) / 32767.f));
    area += 3 * l;
  }
  return area > 0 ? float(sum / area) : 0;
}
std::vector<Version> versions(const ModelData& m, const Primitive& p, size_t vertexCount) {
  std::vector<Version> out;
  if (p.indexCount <= kFew || m.materials[size_t(p.material)].kind == 1) return out;      // water is flat and wide as it is
  const uint32_t* from = &m.indices[p.firstIndex];
  const Vertex* v = &m.vertices[size_t(p.vertexOffset)];
  std::vector<float> looks(vertexCount * 5);      // the direction it faces, and where in the picture it is
  for (size_t i = 0; i < vertexCount; ++i) {
    for (int k = 0; k < 3; ++k) looks[i * 5 + size_t(k)] = float(v[i].normal[k]) / 32767.f;
    looks[i * 5 + 3] = v[i].uv0.x, looks[i * 5 + 4] = v[i].uv0.y;
  }
  const float size = meshopt_simplifyScale(&v->pos.x, vertexCount, sizeof(Vertex)), metres = std::max(size * p.metresPerUnit, 1e-3f);
  const float turn = (p.skinned ? .05f : .3f) / metres, slide = .25f / metres;      // flat stones must keep their flat tops: a side that faces another way counts as much as one that is far off its place
  const float weights[] = {turn, turn, turn, slide, slide};
  std::vector<uint32_t> room(p.indexCount), source(from, from + p.indexCount);      // each version is made from the one before
  size_t last = p.indexCount;
  float strayed = 0;
  const float asMade = p.skinned ? 0 : bent(v, source, source.size());
  for (const float share : {.5f, .22f, .09f, .035f}) {
    const size_t want = std::max<size_t>(size_t(float(p.indexCount) * share) / 3 * 3, kFew / 2);
    float error = 0;
    size_t n = meshopt_simplifyWithAttributes(room.data(), source.data(), source.size(), &v->pos.x, vertexCount, sizeof(Vertex), looks.data(), 20, weights, 5, nullptr, want, .25f,
      meshopt_SimplifyPermissive | meshopt_SimplifyPrune, &error);
    if (n > want * 2 && !p.skinned) {             // loose leaves and such: only the outline counts
      float rough = 0;
      std::vector<uint32_t> other(source.size());
      const size_t k = meshopt_simplifySloppy(other.data(), source.data(), source.size(), &v->pos.x, vertexCount, sizeof(Vertex), nullptr, want, .25f, &rough);
      if (k && k < n) room.swap(other), n = k, error = rough * 1.5f;
    }
    if (!n || float(n) > float(last) * .8f) continue;
    strayed += error;
    last = n;
    Version o;
    o.indices.resize(n);
    meshopt_optimizeVertexCache(o.indices.data(), room.data(), n, vertexCount);
    o.error = o.shape = strayed * size;
    if (!p.skinned) o.error += std::max(0.f, bent(v, room, n) - asMade) * .6f * size / metres;
    source.assign(room.begin(), room.begin() + std::ptrdiff_t(n)), room.resize(n);
    out.push_back(std::move(o));
    if (n <= kFew) break;
  }
  return out;
}
}

void simplify(ModelData& m, const Each& each) {
  std::vector<std::vector<Version>> found(m.prims.size());
  each(m.prims.size(), [&](size_t i) {
    Primitive& p = m.prims[i];
    const size_t end = i + 1 < m.prims.size() ? size_t(m.prims[i + 1].vertexOffset) : m.vertices.size();
    const size_t count = end - size_t(p.vertexOffset);
    found[i] = versions(m, p, count);
    std::vector<uint32_t> sorted(p.indexCount);     // so that the graphics card works out fewer corners twice
    meshopt_optimizeVertexCache(sorted.data(), &m.indices[p.firstIndex], p.indexCount, count);
    std::copy(sorted.begin(), sorted.end(), m.indices.begin() + std::ptrdiff_t(p.firstIndex));
  });
  for (size_t i = 0; i < found.size(); ++i) for (Version& o : found[i]) {
    m.prims[i].simpler.push_back({uint32_t(m.indices.size()), uint32_t(o.indices.size()), o.error, o.shape});
    m.indices.insert(m.indices.end(), o.indices.begin(), o.indices.end());
  }
}
}
