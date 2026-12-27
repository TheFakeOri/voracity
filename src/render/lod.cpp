#include "lod.h"
#include <algorithm>
#include <unordered_map>
#include <meshoptimizer.h>
namespace vor {
namespace {
constexpr uint32_t kFew = 96;                 // indices: not worth another version
struct Version { std::vector<uint32_t> indices; std::vector<Vertex> fresh; float error = 0, shape = 0; };      // indices past the vertices of the part mean fresh ones

// Where a rim is gone, the corners of a flat stone still face the way the rim did, and light bends over it like over a pillow.
// Such corners get a direction of their own. Returns how badly the directions still fit the sides, 0..1.
float straighten(const Vertex* v, size_t count, std::vector<uint32_t>& idx, std::vector<Vertex>* fresh) {
  const auto facing = [&](uint32_t i) { const Vertex& k = i < count ? v[i] : (*fresh)[i - count]; return glm::vec3(k.normal[0], k.normal[1], k.normal[2]) / 32767.f; };
  const auto side = [&](size_t i) { const glm::vec3 a = v[idx[i]].pos; return glm::cross(v[idx[i + 1]].pos - a, v[idx[i + 2]].pos - a); };
  std::vector<glm::vec3> faces(idx.size() / 3);
  for (size_t i = 0; i < faces.size(); ++i) faces[i] = side(i * 3);
  if (fresh) {
    std::unordered_map<uint32_t, glm::vec3> around;
    for (size_t i = 0; i < idx.size(); ++i) around.try_emplace(idx[i], 0.f).first->second += faces[i / 3];
    std::unordered_map<uint32_t, uint32_t> instead;
    for (const auto& [i, sum] : around) {
      const float l = glm::length(sum);
      if (!(l > 0) || glm::dot(facing(i), sum) > .96f * l) continue;
      Vertex k = v[i];
      for (int c = 0; c < 3; ++c) k.normal[c] = int16_t(sum[c] / l * 32767.f);
      instead[i] = uint32_t(count + fresh->size());
      fresh->push_back(k);
    }
    for (uint32_t& i : idx) if (const auto it = instead.find(i); it != instead.end()) i = it->second;
  }
  double sum = 0, area = 0;
  for (size_t i = 0; i < idx.size(); ++i) { const float l = glm::length(faces[i / 3]); sum += l - std::min(l, glm::dot(faces[i / 3], facing(idx[i]))), area += l; }
  return area > 0 ? float(sum / area) : 0;
}
// Something made of pieces that each hang on one bone, such as a boulder that falls apart. Where two of them touch they must not grow together, or they
// stay tied to each other by long skins once they fly off. Empty for everything else, or else every corner with the pieces moved far from each other.
std::vector<glm::vec3> spread(const ModelData& m, const Primitive& p, size_t vertexCount) {
  if (!p.skinned || m.skinVertices.size() < size_t(p.vertexOffset) + vertexCount) return {};
  std::vector<glm::vec3> out(vertexCount);
  Box box;
  int first = -1, last = -1;
  for (size_t i = 0; i < vertexCount; ++i) box.add(m.vertices[size_t(p.vertexOffset) + i].pos);
  const float step = 2 * std::max({box.hi.x - box.lo.x, box.hi.y - box.lo.y, box.hi.z - box.lo.z});
  for (size_t i = 0; i < vertexCount; ++i) {
    const SkinVertex& s = m.skinVertices[size_t(p.vertexOffset) + i];
    const auto most = std::max_element(s.weights, s.weights + 4);
    if (*most < 65000) return {};
    const int bone = s.joints[most - s.weights];
    if (first < 0) first = bone;
    if (bone != first) last = bone;
    out[i] = m.vertices[size_t(p.vertexOffset) + i].pos + step * glm::vec3(bone % 4, bone / 4 % 4, bone / 16);
  }
  return last < 0 ? std::vector<glm::vec3>{} : out;
}
// The corners that move when the eyes blink, which every version keeps: a lid that is only a few large sides would hang in front of the eye
// like a curtain from the brow and throw a shadow on it. Empty without any.
std::vector<unsigned char> eyelids(const ModelData& m, const Primitive& p, size_t vertexCount) {
  const auto use = std::find_if(m.meshNodes.begin(), m.meshNodes.end(), [&](const MeshNode& n) { return n.skin >= 0 && &m.prims[size_t(n.prim)] == &p; });
  if (m.blink.channels.empty() || use == m.meshNodes.end() || m.skinVertices.size() < size_t(p.vertexOffset) + vertexCount) return {};
  const std::vector<int>& joints = m.skins[size_t(use->skin)].joints;
  std::vector<bool> lid(joints.size());
  for (const Channel& c : m.blink.channels) for (size_t j = 0; j < joints.size(); ++j) if (joints[j] == c.node) lid[j] = true;
  std::vector<unsigned char> out(vertexCount);
  bool any = false;
  for (size_t i = 0; i < vertexCount; ++i) {
    const SkinVertex& s = m.skinVertices[size_t(p.vertexOffset) + i];
    for (int k = 0; k < 4; ++k) if (s.weights[k] > 650 && lid[s.joints[k]]) out[i] = 1, any = true;
  }
  return any ? out : std::vector<unsigned char>{};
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
  const std::vector<glm::vec3> apart = spread(m, p, vertexCount);
  const float* corners = apart.empty() ? &v->pos.x : &apart[0].x;
  const size_t stride = apart.empty() ? sizeof(Vertex) : sizeof(glm::vec3);
  const float size = meshopt_simplifyScale(corners, vertexCount, stride), metres = std::max(size * p.metresPerUnit, 1e-3f);
  const float turn = (p.skinned ? .05f : .3f) / metres, slide = .25f / metres;      // flat stones must keep their flat tops: a side that faces another way counts as much as one that is far off its place
  const float weights[] = {turn, turn, turn, slide, slide};
  const std::vector<unsigned char> kept = eyelids(m, p, vertexCount);
  std::vector<uint32_t> room(p.indexCount), source(from, from + p.indexCount);      // each version is made from the one before
  size_t last = p.indexCount;
  float strayed = 0;
  const float asMade = p.skinned ? 0 : straighten(v, vertexCount, source, nullptr);
  for (const float share : {.5f, .22f, .09f, .035f}) {
    const size_t want = std::max<size_t>(size_t(float(p.indexCount) * share) / 3 * 3, kFew / 2);
    float error = 0;
    size_t n = meshopt_simplifyWithAttributes(room.data(), source.data(), source.size(), corners, vertexCount, stride, looks.data(), 20, weights, 5, kept.empty() ? nullptr : kept.data(), want, .25f * meshopt_simplifyScale(&v->pos.x, vertexCount, sizeof(Vertex)) / size,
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
    if (!p.skinned) o.error += std::max(0.f, straighten(v, vertexCount, o.indices, &o.fresh) - asMade) * .6f * size / metres;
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
  std::vector<uint32_t> counts(m.prims.size());
  for (size_t i = 0; i < found.size(); ++i) counts[i] = uint32_t((i + 1 < found.size() ? size_t(m.prims[i + 1].vertexOffset) : m.vertices.size()) - size_t(m.prims[i].vertexOffset));
  for (size_t i = 0; i < found.size(); ++i) for (Version& o : found[i]) {
    const uint32_t after = uint32_t(m.vertices.size()) - uint32_t(m.prims[i].vertexOffset);
    for (uint32_t& k : o.indices) if (k >= counts[i]) k += after - counts[i];
    m.vertices.insert(m.vertices.end(), o.fresh.begin(), o.fresh.end());
    m.prims[i].simpler.push_back({uint32_t(m.indices.size()), uint32_t(o.indices.size()), o.error, o.shape});
    m.indices.insert(m.indices.end(), o.indices.begin(), o.indices.end());
  }
  if (!m.skinVertices.empty()) m.skinVertices.resize(m.vertices.size());
}
}
