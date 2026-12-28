#include "shatter.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>
#include <string>
#include <unordered_map>
namespace vor {
namespace {
constexpr size_t kMost = 96;                   // pieces per model; the smallest go along with their neighbours
constexpr float kLarge = 1.15f;                // metres: longer brittle pieces are cut in two, and again

struct Solid3 { std::vector<Vertex> corners; std::vector<uint32_t> from; Box box; glm::vec3 centre{0}; float volume = 0; };  // three corners per triangle; from: which vertex of the part each was, ~0u = a new one
struct Raw { size_t use; Solid3 mesh; bool cut = false; };

struct Join {                                    // which corners hang together
  std::vector<uint32_t> up;
  explicit Join(size_t n) : up(n) { std::iota(up.begin(), up.end(), 0u); }
  uint32_t top(uint32_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
  void join(uint32_t a, uint32_t b) { a = top(a), b = top(b); if (a != b) up[std::max(a, b)] = std::min(a, b); }
};

void measure(Solid3& s, const glm::mat4& world) {
  s.box = {};
  for (const Vertex& v : s.corners) s.box.add(glm::vec3(world * glm::vec4(v.pos, 1)));
  s.centre = (s.box.lo + s.box.hi) * .5f;
  float volume = 0;
  for (size_t i = 0; i + 2 < s.corners.size(); i += 3) {
    const auto at = [&](size_t k) { return glm::vec3(world * glm::vec4(s.corners[i + k].pos, 1)) - s.centre; };
    volume += glm::dot(at(0), glm::cross(at(1), at(2))) / 6;
  }
  const glm::vec3 d = glm::max(s.box.hi - s.box.lo, glm::vec3(.01f));
  s.volume = glm::clamp(std::fabs(volume), d.x * d.y * d.z * .05f, d.x * d.y * d.z);
}
Vertex between(const Vertex& a, const Vertex& b, float t) {
  Vertex o = a;
  o.pos = glm::mix(a.pos, b.pos, t), o.uv0 = glm::mix(a.uv0, b.uv0, t), o.uv1 = glm::mix(a.uv1, b.uv1, t);
  for (int k = 0; k < 3; ++k) o.normal[k] = int16_t(glm::mix(float(a.normal[k]), float(b.normal[k]), t)), o.tangent[k] = int16_t(glm::mix(float(a.tangent[k]), float(b.tangent[k]), t));
  for (int k = 0; k < 4; ++k) o.color[k] = uint8_t(glm::mix(float(a.color[k]), float(b.color[k]), t));
  return o;
}
void face(Vertex& v, glm::vec3 n) {
  const glm::vec3 t = glm::normalize(std::fabs(n.y) < .9f ? glm::cross(n, glm::vec3(0, 1, 0)) : glm::cross(n, glm::vec3(1, 0, 0)));
  for (int k = 0; k < 3; ++k) v.normal[k] = int16_t(n[k] * 32767), v.tangent[k] = int16_t(t[k] * 32767);
  v.tangent[3] = 32767;
}
// Cuts along a plane and closes both halves with a slightly uneven face. False if one side would be empty.
bool cut(const Solid3& s, const glm::mat4& world, glm::vec3 through, glm::vec3 normal, float uneven, Solid3& a, Solid3& b) {
  const glm::mat4 back = glm::inverse(world);
  std::vector<std::pair<Vertex, Vertex>> rim;
  const auto side = [&](const Vertex& v) { return glm::dot(glm::vec3(world * glm::vec4(v.pos, 1)) - through, normal); };
  const auto add = [](Solid3& to, const Vertex& v, uint32_t from) { to.corners.push_back(v), to.from.push_back(from); };
  for (size_t i = 0; i + 2 < s.corners.size(); i += 3) {
    const Vertex* v = &s.corners[i];
    const float d[3] = {side(v[0]), side(v[1]), side(v[2])};
    const int over = (d[0] > 0) + (d[1] > 0) + (d[2] > 0);
    if (over == 0 || over == 3) { for (size_t k = 0; k < 3; ++k) add(over ? a : b, v[k], s.from[i + k]); continue; }
    int lone = 0;
    while ((d[lone] > 0) != (over == 1)) ++lone;
    const int p = (lone + 1) % 3, q = (lone + 2) % 3;
    const Vertex x = between(v[lone], v[p], d[lone] / (d[lone] - d[p])), y = between(v[lone], v[q], d[lone] / (d[lone] - d[q]));
    Solid3 &one = over == 1 ? a : b, &two = over == 1 ? b : a;
    add(one, v[lone], s.from[i + size_t(lone)]), add(one, x, ~0u), add(one, y, ~0u);
    add(two, x, ~0u), add(two, v[p], s.from[i + size_t(p)]), add(two, v[q], s.from[i + size_t(q)]);
    add(two, x, ~0u), add(two, v[q], s.from[i + size_t(q)]), add(two, y, ~0u);
    rim.push_back({x, y});
  }
  if (a.corners.empty() || b.corners.empty()) return false;
  if (rim.empty()) return true;
  Vertex mid = rim.front().first;
  glm::vec3 pos(0), uv(0), uv1(0), color(0);
  for (const auto& [x, y] : rim) pos += x.pos + y.pos, uv += glm::vec3(x.uv0 + y.uv0, 0), uv1 += glm::vec3(x.uv1 + y.uv1, 0), color += glm::vec3(x.color[0] + y.color[0], x.color[1] + y.color[1], x.color[2] + y.color[2]);
  const float n = 1 / float(rim.size() * 2);
  mid.pos = glm::vec3(back * (world * glm::vec4(pos * n, 1) + glm::vec4(normal * uneven, 0))), mid.uv0 = glm::vec2(uv) * n, mid.uv1 = glm::vec2(uv1) * n;
  for (int k = 0; k < 3; ++k) mid.color[k] = uint8_t(color[k] * n);
  const glm::mat3 turn = glm::transpose(glm::mat3(world));           // of a normal, up to its length
  for (const auto& [x, y] : rim) {
    const glm::vec3 wx(world * glm::vec4(x.pos, 1)), wy(world * glm::vec4(y.pos, 1)), wm(world * glm::vec4(mid.pos, 1));
    glm::vec3 up = glm::cross(wy - wx, wm - wx);
    if (!(glm::dot(up, up) > 1e-12f)) continue;
    up = glm::normalize(up);
    const bool right = glm::dot(up, normal) > 0;                     // x, y, mid seen from the side of `a`
    if (!right) up = -up;
    Vertex corner[3] = {right ? x : y, right ? y : x, mid};
    const glm::vec3 local = glm::normalize(turn * up);
    for (Vertex& c : corner) face(c, local);
    for (const Vertex& c : corner) add(b, c, ~0u);                   // what is left below shows the face that looks up along the normal
    std::swap(corner[0], corner[1]);
    for (Vertex& c : corner) { face(c, -local); add(a, c, ~0u); }
  }
  return true;
}
float some(uint32_t& seed) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return float(seed >> 8) / 16777216.f; }
void breakUp(Raw&& r, const glm::mat4& world, uint32_t& seed, std::vector<Raw>& out, int depth) {
  const glm::vec3 d = r.mesh.box.hi - r.mesh.box.lo;
  const int longest = d.x > d.y ? (d.x > d.z ? 0 : 2) : (d.y > d.z ? 1 : 2);
  if (depth >= 5 || d[longest] < kLarge) { out.push_back(std::move(r)); return; }
  glm::vec3 normal(0);
  normal[longest] = 1;
  normal = glm::normalize(normal + (glm::vec3(some(seed), some(seed), some(seed)) - .5f) * .8f);
  Raw a{r.use, {}, true}, b{r.use, {}, true};
  if (!cut(r.mesh, world, r.mesh.centre + (some(seed) - .5f) * .25f * d, normal, (some(seed) - .5f) * .16f, a.mesh, b.mesh)) { out.push_back(std::move(r)); return; }
  measure(a.mesh, world), measure(b.mesh, world);
  breakUp(std::move(a), world, seed, out, depth + 1), breakUp(std::move(b), world, seed, out, depth + 1);
}
}  // namespace

void shatter(ModelData& m, bool brittle) {
  if (!m.skins.empty()) return;
  const std::vector<MeshNode> uses = m.meshNodes;
  std::vector<Raw> all;
  std::vector<bool> fresh(uses.size());          // needs corners of its own
  uint32_t seed = 2463534242u + uint32_t(m.indices.size());
  for (size_t u = 0; u < uses.size(); ++u) {
    const Primitive& p = m.prims[size_t(uses[u].prim)];
    if (m.materials[size_t(p.material)].kind == 1) continue;                  // water runs away
    fresh[u] = std::any_of(uses.begin(), uses.begin() + std::ptrdiff_t(u), [&](const MeshNode& o) { return o.prim == uses[u].prim; });
    const glm::mat4& world = m.restGlobals[size_t(uses[u].node)];
    const uint32_t* idx = &m.indices[p.firstIndex];
    uint32_t count = 0;
    for (uint32_t i = 0; i < p.indexCount; ++i) count = std::max(count, idx[i] + 1);
    const Vertex* v = &m.vertices[size_t(p.vertexOffset)];
    Join join(count);
    struct Hash { size_t operator()(const glm::ivec3& k) const { return size_t(uint32_t(k.x) * 73856093u ^ uint32_t(k.y) * 19349663u ^ uint32_t(k.z) * 83492791u); } };
    std::unordered_map<glm::ivec3, uint32_t, Hash> place;
    const float fine = 4000 * p.metresPerUnit;                                // a quarter of a millimetre
    for (uint32_t i = 0; i < count; ++i) join.join(i, place.try_emplace(glm::ivec3(glm::round(v[i].pos * fine)), i).first->second);
    for (uint32_t i = 0; i + 2 < p.indexCount; i += 3) join.join(idx[i], idx[i + 1]), join.join(idx[i], idx[i + 2]);
    std::unordered_map<uint32_t, size_t> which;
    std::vector<Raw> found;
    for (uint32_t i = 0; i + 2 < p.indexCount; i += 3) {
      const auto [it, isNew] = which.try_emplace(join.top(idx[i]), found.size());
      if (isNew) found.push_back({u, {}});
      Solid3& s = found[it->second].mesh;
      for (uint32_t k = 0; k < 3; ++k) s.corners.push_back(v[idx[i + k]]), s.from.push_back(idx[i + k]);
    }
    for (Raw& r : found) {
      measure(r.mesh, world);
      if (!brittle) { all.push_back(std::move(r)); continue; }
      const size_t before = all.size();
      breakUp(std::move(r), world, seed, all, 0);
      if (all.size() > before + 1) fresh[u] = true;
    }
  }
  if (all.empty()) return;
  // The largest become pieces of their own, and the others go with the one next to them.
  std::vector<size_t> order(all.size());
  std::iota(order.begin(), order.end(), size_t(0));
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return all[a].mesh.volume > all[b].mesh.volume; });
  std::vector<int> chunkOf(all.size());
  std::vector<Box> boxes;
  for (const size_t i : order) {
    const Solid3& s = all[i].mesh;
    if (boxes.size() < kMost) { chunkOf[i] = int(boxes.size()), boxes.push_back(s.box), m.info.chunks.push_back({{}, {}, s.volume}); continue; }
    float best = 1e30f;
    for (size_t k = 0; k < kMost; ++k) {
      const float far = glm::length(s.centre - glm::clamp(s.centre, boxes[k].lo, boxes[k].hi)) + .1f * glm::length(s.centre - (boxes[k].lo + boxes[k].hi) * .5f);
      if (far < best) best = far, chunkOf[i] = int(k);
    }
    m.info.chunks[size_t(chunkOf[i])].volume += s.volume;
  }
  for (size_t i = 0; i < all.size(); ++i) boxes[size_t(chunkOf[i])].add(all[i].mesh.box);
  for (size_t k = 0; k < boxes.size(); ++k) m.info.chunks[k].centre = (boxes[k].lo + boxes[k].hi) * .5f, m.info.chunks[k].half = (boxes[k].hi - boxes[k].lo) * .5f;

  m.skinVertices.resize(m.vertices.size());
  const auto hang = [&](size_t vertex, int chunk) { SkinVertex s{}; s.joints[0] = uint16_t(chunk), s.weights[0] = 65535; m.skinVertices[vertex] = s; };
  for (size_t u = 0; u < uses.size(); ++u) {
    if (std::none_of(all.begin(), all.end(), [&](const Raw& r) { return r.use == u; })) continue;
    MeshNode shard = uses[u];
    if (fresh[u]) {
      Primitive p = m.prims[size_t(uses[u].prim)];
      p.simpler.clear(), p.jointBounds.clear(), p.firstIndex = uint32_t(m.indices.size());
      const uint32_t base = uint32_t(p.vertexOffset);                  // what wasn't cut keeps its corners, unless another use of the part has given them away
      const bool again = std::any_of(uses.begin(), uses.begin() + std::ptrdiff_t(u), [&](const MeshNode& o) { return o.prim == uses[u].prim; });
      std::unordered_map<std::string, uint32_t> known;
      for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].use != u) continue;
        const Solid3& s = all[i].mesh;
        known.clear();                                                  // no two chunks share a corner
        for (size_t k = 0; k < s.corners.size(); ++k) {
          if (!all[i].cut && !again) { hang(base + s.from[k], chunkOf[i]), m.indices.push_back(s.from[k]); continue; }
          const auto [it, isNew] = known.try_emplace(std::string(reinterpret_cast<const char*>(&s.corners[k]), sizeof(Vertex)), uint32_t(m.vertices.size()) - base);
          m.indices.push_back(it->second);
          if (!isNew) continue;
          m.vertices.push_back(s.corners[k]), m.skinVertices.push_back({});
          hang(m.vertices.size() - 1, chunkOf[i]);
        }
      }
      p.indexCount = uint32_t(m.indices.size()) - p.firstIndex;
      shard.prim = int(m.prims.size());
      m.prims.push_back(std::move(p));
    } else {
      const size_t offset = size_t(m.prims[size_t(uses[u].prim)].vertexOffset);
      for (size_t i = 0; i < all.size(); ++i) if (all[i].use == u) for (const uint32_t k : all[i].mesh.from) hang(offset + k, chunkOf[i]);
    }
    m.shards.push_back(shard);
  }
}
}  // namespace vor
