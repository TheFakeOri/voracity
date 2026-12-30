#include "gltf.h"
#include "lod.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <cgltf.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_STDIO
#include <stb_image.h>

namespace vor {
namespace fs = std::filesystem;
fs::path pathFromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
bool readFile(const fs::path& p, std::vector<unsigned char>& out) {
  std::ifstream f(p, std::ios::binary | std::ios::ate);
  if (!f) return false;
  const std::streamoff n = f.tellg();
  if (n < 0) return false;
  out.resize(size_t(n));
  f.seekg(0);
  f.read(reinterpret_cast<char*>(out.data()), n);
  return f.good() || n == 0;
}
Box transformed(const Box& b, const glm::mat4& m) {
  if (!b.valid()) return b;
  const glm::vec3 c = (b.lo + b.hi) * .5f, e = (b.hi - b.lo) * .5f, wc = glm::vec3(m * glm::vec4(c, 1));
  const glm::vec3 we = glm::abs(glm::vec3(m[0])) * e.x + glm::abs(glm::vec3(m[1])) * e.y + glm::abs(glm::vec3(m[2])) * e.z;
  return {wc - we, wc + we};
}

namespace {
struct FileOptions { fs::path dir; };
cgltf_result readCb(const cgltf_memory_options* mem, const cgltf_file_options*, const char* path, cgltf_size* size, void** data) {
  std::vector<unsigned char> bytes;
  if (!readFile(pathFromUtf8(path), bytes)) return cgltf_result_file_not_found;
  if (*size && bytes.size() < *size) return cgltf_result_data_too_short;
  void* p = mem->alloc_func ? mem->alloc_func(mem->user_data, bytes.size()) : std::malloc(bytes.size() ? bytes.size() : 1);
  if (!p) return cgltf_result_out_of_memory;
  std::memcpy(p, bytes.data(), bytes.size());
  *size = bytes.size();
  *data = p;
  return cgltf_result_success;
}
void releaseCb(const cgltf_memory_options* mem, const cgltf_file_options*, void* data, cgltf_size) {
  if (mem->free_func) mem->free_func(mem->user_data, data); else std::free(data);
}
std::string utf8(const fs::path& p) { const auto s = p.u8string(); return std::string(s.begin(), s.end()); }

int16_t snorm(float v) { return int16_t(std::lround(glm::clamp(v, -1.f, 1.f) * 32767.f)); }

std::vector<float> floats(const cgltf_accessor* a, int comps) {
  const size_t n = a->count, have = cgltf_num_components(a->type);
  std::vector<float> raw(n * have), out(n * size_t(comps), 0.f);
  cgltf_accessor_unpack_floats(a, raw.data(), raw.size());
  for (size_t i = 0; i < n; ++i) for (size_t c = 0; c < std::min(size_t(comps), have); ++c) out[i * size_t(comps) + c] = raw[i * have + c];
  return out;
}

bool decode(const unsigned char* data, size_t size, ImageData& out) {
  int comp = 0;
  stbi_uc* px = stbi_load_from_memory(data, int(size), &out.width, &out.height, &comp, 4);
  if (!px) return false;
  out.bytes.assign(px, px + size_t(out.width) * size_t(out.height) * 4);
  stbi_image_free(px);
  if (comp == 4 || comp == 2) for (size_t k = 3; k < out.bytes.size(); k += 4) if (out.bytes[k] < 250) { out.translucent = true; break; }
  return true;
}

// Pictures that lie beside the models and belong to many of them are read once.
struct SharedImage { std::mutex lock; std::weak_ptr<const ImageData> pixels; bool uploaded = false, translucent = false; int width = 0, height = 0; };
std::mutex sharedLock;
std::map<std::string, std::shared_ptr<SharedImage>> sharedImages;
bool readShared(const fs::path& file, int maxTexture, bool compress, ImageData& out) {
  out.shared = utf8(file.lexically_normal()) + (out.srgb ? "|colour" : out.use == ImageData::Use::Normal ? "|normal" : out.use == ImageData::Use::Surface ? "|surface" : "|data");
  std::shared_ptr<SharedImage> s;
  { const std::lock_guard hold(sharedLock); auto& at = sharedImages[out.shared]; if (!at) at = std::make_shared<SharedImage>(); s = at; }
  const std::lock_guard hold(s->lock);
  if (!s->uploaded && !(out.from = s->pixels.lock())) {
    auto im = std::make_shared<ImageData>();
    im->use = out.use;
    if (!loadImageFile(file, out.srgb, *im)) return false;
    while (std::max(im->width, im->height) > maxTexture) halve(*im);
    pack(*im, compress);
    s->width = im->width; s->height = im->height; s->translucent = im->translucent;
    s->pixels = out.from = std::move(im);
  }
  out.width = s->width; out.height = s->height; out.translucent = s->translucent;
  return true;
}

struct Encoded { const unsigned char* data = nullptr; size_t size = 0; std::vector<unsigned char> own; std::string name; };
bool encodedBytes(const cgltf_options& opt, const cgltf_image& im, Encoded& e) {
  e.name = im.name ? im.name : "embedded image";
  if (im.buffer_view) {
    e.data = cgltf_buffer_view_data(im.buffer_view);
    e.size = im.buffer_view->size;
    return e.data != nullptr;
  }
  if (!im.uri) return false;
  if (!std::strncmp(im.uri, "data:", 5)) {
    const char* comma = std::strchr(im.uri, ',');
    if (!comma) return false;
    size_t len = std::strlen(comma + 1);
    while (len && comma[len] == '=') --len;
    const size_t size = len * 3 / 4;
    void* out = nullptr;
    if (cgltf_load_buffer_base64(&opt, size, comma + 1, &out) != cgltf_result_success) return false;
    e.own.assign(static_cast<unsigned char*>(out), static_cast<unsigned char*>(out) + size);
    std::free(out);
  } else return false;
  e.data = e.own.data();
  e.size = e.own.size();
  return true;
}

struct Corner { glm::vec3 p{0}, n{0}; glm::vec4 t{0}; glm::vec2 uv0{0}, uv1{0}; glm::vec4 c{1}; glm::uvec4 j{0}; glm::vec4 w{0}; };

// Per-vertex tangents from the texture layout. Vertices shared by mirrored and unmirrored triangles are split.
void makeTangents(std::vector<Corner>& v, std::vector<uint32_t>& idx, const TextureRef& tex) {
  const auto uvOf = [&](const Corner& c) { const glm::vec2 t = tex.uvSet ? c.uv1 : c.uv0; return glm::vec2(tex.m.x * t.x + tex.m.y * t.y, tex.m.z * t.x + tex.m.w * t.y); };
  const size_t count = v.size();
  std::vector<glm::vec3> acc[2] = {std::vector<glm::vec3>(count, glm::vec3(0)), std::vector<glm::vec3>(count, glm::vec3(0))};
  std::vector<uint8_t> side(idx.size() / 3, 0);
  for (size_t f = 0; f + 2 < idx.size(); f += 3) {
    const Corner *c[3] = {&v[idx[f]], &v[idx[f + 1]], &v[idx[f + 2]]};
    const glm::vec3 e1 = c[1]->p - c[0]->p, e2 = c[2]->p - c[0]->p;
    const glm::vec2 d1 = uvOf(*c[1]) - uvOf(*c[0]), d2 = uvOf(*c[2]) - uvOf(*c[0]);
    const float det = d1.x * d2.y - d2.x * d1.y;
    side[f / 3] = det < 0;                                   // glTF: v runs down, bitangent = cross(n, t) * w
    if (std::fabs(det) < 1e-20f) continue;
    glm::vec3 t = (e1 * d2.y - e2 * d1.y) * (det < 0 ? -1.f : 1.f);
    const float tl = glm::length(t);
    if (!(tl > 0)) continue;
    t /= tl;
    for (int k = 0; k < 3; ++k) {
      const glm::vec3 a = c[(k + 1) % 3]->p - c[k]->p, b = c[(k + 2) % 3]->p - c[k]->p;
      const float la = glm::length(a), lb = glm::length(b);
      if (!(la > 0) || !(lb > 0)) continue;
      acc[side[f / 3]][idx[f + size_t(k)]] += t * std::acos(glm::clamp(glm::dot(a, b) / (la * lb), -1.f, 1.f));
    }
  }
  std::vector<int8_t> used(count, -1);
  std::vector<uint32_t> twin(count, 0);
  const auto finish = [&](Corner& c, glm::vec3 t, int s) {
    t -= c.n * glm::dot(c.n, t);
    if (glm::dot(t, t) < 1e-16f) t = glm::cross(c.n, std::fabs(c.n.y) < .9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));
    // d(position)/dv = cross(n, t) when the uv winding is positive in a v-down layout.
    c.t = glm::vec4(glm::normalize(t), s ? 1.f : -1.f);
  };
  for (size_t i = 0; i < idx.size(); ++i) {
    const uint32_t k = idx[i];
    const int s = side[i / 3];
    if (used[k] == -1) { used[k] = int8_t(s); finish(v[k], acc[s][k], s); }
    else if (used[k] != s) {
      if (!twin[k]) { twin[k] = uint32_t(v.size()); Corner c = v[k]; finish(c, acc[s][k], s); v.push_back(c); }
      idx[i] = twin[k];
    }
  }
}

void readTexture(const cgltf_data* d, const cgltf_texture_view& v, bool srgb, std::map<std::pair<const cgltf_image*, bool>, int>& images, TextureRef& out) {
  if (!v.texture) return;
  const cgltf_image* im = v.texture->image;
  if (!im) return;  // e.g. only a WebP or KTX2 source, reported by the caller
  (void)d;
  const auto [it, fresh] = images.try_emplace({im, srgb}, int(images.size()));
  (void)fresh;
  out.image = it->second;
  out.uvSet = v.texcoord;
  if (const cgltf_sampler* s = v.texture->sampler) {
    if (s->wrap_s) out.sampler.wrapS = int(s->wrap_s);
    if (s->wrap_t) out.sampler.wrapT = int(s->wrap_t);
    if (s->mag_filter) out.sampler.mag = int(s->mag_filter);
    if (s->min_filter) out.sampler.min = int(s->min_filter);
  }
  if (v.has_transform) {
    const auto& t = v.transform;
    const float c = std::cos(t.rotation), s = std::sin(t.rotation);
    out.m = {c * t.scale[0], s * t.scale[1], -s * t.scale[0], c * t.scale[1]};
    out.offset = {t.offset[0], t.offset[1]};
    if (t.has_texcoord) out.uvSet = t.texcoord;
  }
  out.uvSet = std::min(out.uvSet, 1);
}

bool readPrimitive(const cgltf_primitive& src, ModelData& m, const MaterialData& mat, Primitive& prim) {
  const cgltf_accessor *pos = nullptr, *nor = nullptr, *tan = nullptr, *uv0 = nullptr, *uv1 = nullptr, *col = nullptr, *joi = nullptr, *wei = nullptr;
  for (size_t i = 0; i < src.attributes_count; ++i) {
    const auto& a = src.attributes[i];
    switch (a.type) {
      case cgltf_attribute_type_position: pos = a.data; break;
      case cgltf_attribute_type_normal: nor = a.data; break;
      case cgltf_attribute_type_tangent: tan = a.data; break;
      case cgltf_attribute_type_texcoord: if (a.index == 0) uv0 = a.data; else if (a.index == 1) uv1 = a.data; break;
      case cgltf_attribute_type_color: if (a.index == 0) col = a.data; break;
      case cgltf_attribute_type_joints: if (a.index == 0) joi = a.data; break;
      case cgltf_attribute_type_weights: if (a.index == 0) wei = a.data; break;
      default: break;
    }
  }
  if (!pos || !pos->count) return false;
  std::vector<uint32_t> idx;
  if (src.indices) { idx.resize(src.indices->count); for (size_t i = 0; i < idx.size(); ++i) idx[i] = uint32_t(cgltf_accessor_read_index(src.indices, i)); }
  else { idx.resize(pos->count); for (size_t i = 0; i < idx.size(); ++i) idx[i] = uint32_t(i); }
  if (src.type == cgltf_primitive_type_triangle_strip || src.type == cgltf_primitive_type_triangle_fan) {
    std::vector<uint32_t> list;
    for (size_t i = 2; i < idx.size(); ++i) {
      if (src.type == cgltf_primitive_type_triangle_fan) list.insert(list.end(), {idx[0], idx[i - 1], idx[i]});
      else if (i & 1) list.insert(list.end(), {idx[i - 1], idx[i - 2], idx[i]});
      else list.insert(list.end(), {idx[i - 2], idx[i - 1], idx[i]});
    }
    idx.swap(list);
  } else if (src.type != cgltf_primitive_type_triangles) return false;
  idx.resize(idx.size() / 3 * 3);
  for (uint32_t i : idx) if (i >= pos->count) return false;
  if (idx.empty()) return false;

  std::vector<Corner> v(pos->count);
  const auto fill = [&](const cgltf_accessor* a, int comps, auto set) {
    if (!a) return;
    const auto f = floats(a, comps);
    for (size_t i = 0; i < std::min(v.size(), size_t(a->count)); ++i) set(v[i], &f[i * size_t(comps)]);
  };
  fill(pos, 3, [](Corner& c, const float* f) { c.p = {f[0], f[1], f[2]}; });
  fill(nor, 3, [](Corner& c, const float* f) { c.n = {f[0], f[1], f[2]}; });
  fill(tan, 4, [](Corner& c, const float* f) { c.t = {f[0], f[1], f[2], f[3]}; });
  fill(uv0, 2, [](Corner& c, const float* f) { c.uv0 = {f[0], f[1]}; });
  fill(uv1, 2, [](Corner& c, const float* f) { c.uv1 = {f[0], f[1]}; });
  if (col) { const bool alpha = col->type == cgltf_type_vec4; fill(col, 4, [alpha](Corner& c, const float* f) { c.c = {f[0], f[1], f[2], alpha ? f[3] : 1.f}; }); }
  if (joi && wei) {
    for (size_t i = 0; i < std::min(v.size(), size_t(joi->count)); ++i) { cgltf_uint j[4]{}; cgltf_accessor_read_uint(joi, i, j, 4); v[i].j = {j[0], j[1], j[2], j[3]}; }
    fill(wei, 4, [](Corner& c, const float* f) { c.w = {f[0], f[1], f[2], f[3]}; });
    for (auto& c : v) { c.w = glm::max(c.w, 0.f); const float s = c.w.x + c.w.y + c.w.z + c.w.w; c.w = s > 1e-6f ? c.w / s : glm::vec4(1, 0, 0, 0); }
    prim.skinned = true;
  }
  if (!nor) {  // the specification asks for flat shading
    std::vector<Corner> flat;
    flat.reserve(idx.size());
    for (size_t f = 0; f < idx.size(); f += 3) {
      Corner c[3] = {v[idx[f]], v[idx[f + 1]], v[idx[f + 2]]};
      glm::vec3 n = glm::cross(c[1].p - c[0].p, c[2].p - c[0].p);
      const float l = glm::length(n);
      n = l > 0 ? n / l : glm::vec3(0, 1, 0);
      for (auto& k : c) { k.n = n; flat.push_back(k); }
    }
    v.swap(flat);
    for (size_t i = 0; i < idx.size(); ++i) idx[i] = uint32_t(i);
  }
  for (auto& c : v) { const float l = glm::length(c.n); c.n = l > 1e-8f ? c.n / l : glm::vec3(0, 1, 0); }
  if ((!tan || !nor) && mat.tex[2].image >= 0) makeTangents(v, idx, mat.tex[2]);

  prim.vertexOffset = int32_t(m.vertices.size());
  prim.firstIndex = uint32_t(m.indices.size());
  prim.indexCount = uint32_t(idx.size());
  m.indices.insert(m.indices.end(), idx.begin(), idx.end());
  std::map<int, Box> joints;
  for (const auto& c : v) {
    Vertex o{};
    o.pos = c.p; o.uv0 = c.uv0; o.uv1 = c.uv1;
    for (int k = 0; k < 3; ++k) { o.normal[k] = snorm(c.n[k]); o.tangent[k] = snorm(c.t[k]); }
    o.tangent[3] = c.t.w < 0 ? int16_t(-32767) : int16_t(32767);
    for (int k = 0; k < 4; ++k) o.color[k] = uint8_t(std::lround(glm::clamp(c.c[k], 0.f, 1.f) * 255.f));
    m.vertices.push_back(o);
    prim.bounds.add(c.p);
    if (prim.skinned) {
      SkinVertex s{};
      int left = 65535, big = 0;
      for (int k = 0; k < 4; ++k) {
        s.joints[k] = uint16_t(c.j[k]);
        s.weights[k] = uint16_t(std::lround(c.w[k] * 65535.f));
        left -= s.weights[k];
        if (c.w[k] > c.w[big]) big = k;
        if (c.w[k] > 0) joints[int(c.j[k])].add(c.p);
      }
      s.weights[big] = uint16_t(glm::clamp(int(s.weights[big]) + left, 0, 65535));
      m.skinVertices.resize(m.vertices.size() - 1);
      m.skinVertices.push_back(s);
    }
  }
  prim.jointBounds.assign(joints.begin(), joints.end());
  return true;
}
glm::mat4 toMatrix(const Trs& t) {
  glm::mat4 m = glm::mat4_cast(t.r);
  m[0] *= t.s.x; m[1] *= t.s.y; m[2] *= t.s.z;
  m[3] = glm::vec4(t.t, 1);
  return m;
}
}  // namespace

namespace {
// Finds the joints between the hips and the head by name, leaving out any that also carry the legs.
void findSpine(const std::vector<const cgltf_node*>& order, ModelData& m) {
  std::vector<std::string> names;
  for (const cgltf_node* n : order) {
    std::string s = n->name ? n->name : "";
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    names.push_back(std::move(s));
  }
  const auto has = [&](size_t i, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return names[i].find(w) != std::string::npos; });
  };
  std::vector<bool> legs(names.size(), false);
  for (size_t i = names.size(); i-- > 0;) {
    if (has(i, {"thigh", "upleg", "upperleg", "calf"})) legs[i] = true;
    if (const int p = m.nodes[i].parent; legs[i] && p >= 0) legs[size_t(p)] = true;
  }
  for (size_t i = 0; i < names.size() && m.spine.empty(); ++i) {
    if (!has(i, {"head", "neck"})) continue;
    for (int p = m.nodes[i].parent; p >= 0; p = m.nodes[size_t(p)].parent)
      if (!legs[size_t(p)] && has(size_t(p), {"waist", "spine", "chest", "torso"})) m.spine.insert(m.spine.begin(), p);
  }
  m.upper.assign(names.size(), false);
  for (size_t i = 0; i < names.size(); ++i) {
    const int p = m.nodes[i].parent;
    m.upper[i] = (!m.spine.empty() && int(i) == m.spine.front()) || (p >= 0 && m.upper[size_t(p)]);
  }
}
}  // namespace

bool loadImageFile(const fs::path& file, bool srgb, ImageData& out) {
  std::vector<unsigned char> bytes;
  out.srgb = srgb;
  return readFile(file, bytes) && decode(bytes.data(), bytes.size(), out);
}
void sharedUploaded(const std::string& name) {
  const std::lock_guard hold(sharedLock);
  if (const auto it = sharedImages.find(name); it != sharedImages.end()) { const std::lock_guard one(it->second->lock); it->second->uploaded = true; }
}
void forgetShared() { const std::lock_guard hold(sharedLock); sharedImages.clear(); }

bool loadGltf(const fs::path& path, const TextureRules& rules, const Each& each, ModelData& m, std::string& error) {
  const std::string shown = utf8(path.filename());
  std::vector<unsigned char> bytes;
  if (!readFile(path, bytes)) { error = "The model file " + utf8(path) + " could not be opened. Reinstall the game or check that the file exists."; return false; }
  cgltf_options opt{};
  opt.file.read = readCb;
  opt.file.release = releaseCb;
  cgltf_data* raw = nullptr;
  if (cgltf_parse(&opt, bytes.data(), bytes.size(), &raw) != cgltf_result_success) { error = "The model " + shown + " is damaged or is not a glTF file."; return false; }
  const std::unique_ptr<cgltf_data, void (*)(cgltf_data*)> d(raw, cgltf_free);
  for (size_t i = 0; i < d->extensions_required_count; ++i) {
    const std::string e = d->extensions_required[i];
    if (e == "KHR_draco_mesh_compression" || e == "EXT_meshopt_compression" || e == "KHR_texture_basisu" || e == "EXT_texture_webp") {
      error = "The model " + shown + " uses " + e + ", which this game can't read. Export it again without that compression."; return false; }
  }
  if (cgltf_load_buffers(&opt, d.get(), utf8(path).c_str()) != cgltf_result_success) { error = "The model " + shown + " refers to a data file that is missing or damaged."; return false; }
  if (cgltf_validate(d.get()) != cgltf_result_success) { error = "The model " + shown + " is damaged: its data doesn't match its description."; return false; }

  // Materials. The last one is the default for primitives without any.
  std::map<std::pair<const cgltf_image*, bool>, int> images;
  for (size_t i = 0; i < d->materials_count; ++i) {
    const cgltf_material& s = d->materials[i];
    MaterialData o;
    if (s.has_pbr_metallic_roughness) {
      const auto& p = s.pbr_metallic_roughness;
      o.base = glm::make_vec4(p.base_color_factor);
      o.metallic = p.metallic_factor; o.roughness = p.roughness_factor;
      readTexture(d.get(), p.base_color_texture, true, images, o.tex[0]);
      readTexture(d.get(), p.metallic_roughness_texture, false, images, o.tex[1]);
    } else if (s.has_pbr_specular_glossiness) {  // close enough for old downloads: treated as a non-metal
      const auto& p = s.pbr_specular_glossiness;
      o.base = glm::make_vec4(p.diffuse_factor);
      o.metallic = 0; o.roughness = 1 - p.glossiness_factor;
      readTexture(d.get(), p.diffuse_texture, true, images, o.tex[0]);
    }
    readTexture(d.get(), s.normal_texture, false, images, o.tex[2]);
    readTexture(d.get(), s.occlusion_texture, false, images, o.tex[3]);
    readTexture(d.get(), s.emissive_texture, true, images, o.tex[4]);
    o.normalScale = s.normal_texture.texture ? s.normal_texture.scale : 1.f;
    o.occlusion = s.occlusion_texture.texture ? s.occlusion_texture.scale : 1.f;
    o.emissive = glm::make_vec3(s.emissive_factor) * (s.has_emissive_strength ? s.emissive_strength.emissive_strength : 1.f);
    o.alpha = s.alpha_mode == cgltf_alpha_mode_mask ? AlphaMode::Mask : s.alpha_mode == cgltf_alpha_mode_blend ? AlphaMode::Blend : AlphaMode::Opaque;
    o.cutoff = s.alpha_cutoff; o.doubleSided = s.double_sided; o.unlit = s.unlit;
    if (s.name) o.kind = !std::strcmp(s.name, "water") ? 1 : !std::strcmp(s.name, "glass") ? 2 : 0;
    m.materials.push_back(o);
  }
  MaterialData plain;
  plain.metallic = 0;
  m.materials.push_back(plain);

  // Images are decoded in parallel; that is most of the loading time.
  std::vector<std::pair<const cgltf_image*, bool>> list(images.size());
  for (const auto& [key, at] : images) list[size_t(at)] = key;
  m.images.resize(list.size());
  std::vector<int> slots(list.size());
  for (const MaterialData& mat : m.materials) for (size_t t = 0; t < 5; ++t) if (mat.tex[t].image >= 0) slots[size_t(mat.tex[t].image)] |= 1 << t;
  const int maxTexture = d->skins_count ? rules.figures : rules.things;
  std::vector<std::string> bad(list.size());
  each(list.size(), [&](size_t i) {
    try {
      ImageData& out = m.images[i];
      out.srgb = list[i].second;
      out.use = slots[i] == 1 << 2 ? ImageData::Use::Normal : slots[i] == 1 << 1 ? ImageData::Use::Surface : ImageData::Use::Any;
      if (const cgltf_image& im = *list[i].first; !im.buffer_view && im.uri && std::strncmp(im.uri, "data:", 5)) {
        std::string uri = im.uri;
        uri.resize(cgltf_decode_uri(uri.data()));
        if (!readShared(path.parent_path() / pathFromUtf8(uri), maxTexture, rules.compress, out)) bad[i] = uri;
        return;
      }
      Encoded e;
      if (!encodedBytes(opt, *list[i].first, e) || !decode(e.data, e.size, out)) { bad[i] = e.name.empty() ? "an image" : e.name; return; }
      while (std::max(out.width, out.height) > maxTexture) halve(out);
      pack(out, rules.compress);
    } catch (const std::exception&) { bad[i] = "an image"; }
  });
  for (const auto& b : bad) if (!b.empty()) { error = "The model " + shown + " has a texture that can't be read (" + b + "). Use PNG or JPEG textures."; return false; }

  for (auto& mat : m.materials) {  // many exporters mark solid materials as blended, which would only cost quality
    const bool texAlpha = mat.tex[0].image >= 0 && m.images[size_t(mat.tex[0].image)].translucent;
    if (mat.alpha != AlphaMode::Opaque && !texAlpha && mat.base.a >= .999f) {
      bool vertexAlpha = false;
      for (size_t i = 0; i < d->meshes_count; ++i) for (size_t k = 0; k < d->meshes[i].primitives_count; ++k)
        for (size_t a = 0; a < d->meshes[i].primitives[k].attributes_count; ++a) { const auto& at = d->meshes[i].primitives[k].attributes[a]; vertexAlpha |= at.type == cgltf_attribute_type_color && at.data->type == cgltf_type_vec4; }
      if (!vertexAlpha) mat.alpha = AlphaMode::Opaque;
    }
  }

  // Meshes.
  std::map<const cgltf_mesh*, std::vector<int>> meshPrims;
  for (size_t i = 0; i < d->meshes_count; ++i) for (size_t k = 0; k < d->meshes[i].primitives_count; ++k) {
    const auto& src = d->meshes[i].primitives[k];
    Primitive prim;
    prim.material = src.material ? int(src.material - d->materials) : int(m.materials.size()) - 1;
    if (!readPrimitive(src, m, m.materials[size_t(prim.material)], prim)) continue;
    meshPrims[&d->meshes[i]].push_back(int(m.prims.size()));
    m.prims.push_back(std::move(prim));
  }
  if (!m.skinVertices.empty()) m.skinVertices.resize(m.vertices.size());

  // Nodes, parents first. Only what hangs off the scene is drawn, but skins may refer to any node.
  std::map<const cgltf_node*, int> nodeAt;
  const cgltf_scene* scene = d->scene ? d->scene : d->scenes_count ? &d->scenes[0] : nullptr;
  std::vector<const cgltf_node*> order;
  for (size_t i = 0; i < d->nodes_count; ++i) if (!d->nodes[i].parent) order.push_back(&d->nodes[i]);
  for (size_t i = 0; i < order.size(); ++i) for (size_t k = 0; k < order[i]->children_count; ++k) order.push_back(order[i]->children[k]);
  std::vector<bool> inScene(order.size(), false);
  for (size_t i = 0; i < order.size(); ++i) {
    const cgltf_node* s = order[i];
    nodeAt[s] = int(i);
    Node n;
    n.name = s->name ? s->name : "";
    n.parent = s->parent ? nodeAt.at(s->parent) : -1;
    if (n.parent >= 0) inScene[i] = inScene[size_t(n.parent)];
    else if (!scene) inScene[i] = true;
    else for (size_t k = 0; k < scene->nodes_count; ++k) if (scene->nodes[k] == s) inScene[i] = true;
    if (s->has_matrix) {
      n.useMatrix = true;
      n.matrix = glm::make_mat4(s->matrix);
      glm::vec3 skew; glm::vec4 persp;
      glm::decompose(n.matrix, n.rest.s, n.rest.r, n.rest.t, skew, persp);
    } else {
      if (s->has_translation) n.rest.t = glm::make_vec3(s->translation);
      if (s->has_rotation) n.rest.r = glm::normalize(glm::quat(s->rotation[3], s->rotation[0], s->rotation[1], s->rotation[2]));
      if (s->has_scale) n.rest.s = glm::make_vec3(s->scale);
    }
    m.nodes.push_back(n);
  }
  findSpine(order, m);
  for (size_t i = 0; i < d->skins_count; ++i) {
    const cgltf_skin& s = d->skins[i];
    Skin o;
    for (size_t k = 0; k < s.joints_count; ++k) o.joints.push_back(nodeAt.at(s.joints[k]));
    o.inverseBind.assign(o.joints.size(), glm::mat4(1));
    if (s.inverse_bind_matrices) for (size_t k = 0; k < std::min(o.joints.size(), size_t(s.inverse_bind_matrices->count)); ++k) cgltf_accessor_read_float(s.inverse_bind_matrices, k, glm::value_ptr(o.inverseBind[k]), 16);
    m.skins.push_back(std::move(o));
  }
  for (size_t i = 0; i < order.size(); ++i) {
    if (!order[i]->mesh || !inScene[i]) continue;
    for (int p : meshPrims[order[i]->mesh]) {
      int skin = order[i]->skin && m.prims[size_t(p)].skinned ? int(order[i]->skin - d->skins) : -1;
      if (skin >= 0) for (const auto& jb : m.prims[size_t(p)].jointBounds) if (size_t(jb.first) >= m.skins[size_t(skin)].joints.size()) { error = "The model " + shown + " is damaged: a vertex refers to a bone that doesn't exist."; return false; }
      m.meshNodes.push_back({int(i), skin, p});
    }
  }

  // Animations.
  for (size_t i = 0; i < d->animations_count; ++i) {
    const cgltf_animation& s = d->animations[i];
    Clip c;
    c.name = s.name ? s.name : "clip" + std::to_string(i);
    float lo = 1e30f, hi = 0;
    for (size_t k = 0; k < s.channels_count; ++k) {
      const auto& ch = s.channels[k];
      if (!ch.target_node || !ch.sampler || !ch.sampler->input->count) continue;
      Channel o;
      if (ch.target_path == cgltf_animation_path_type_translation) o.path = 0;
      else if (ch.target_path == cgltf_animation_path_type_rotation) o.path = 1;
      else if (ch.target_path == cgltf_animation_path_type_scale) o.path = 2;
      else continue;
      o.node = nodeAt.at(ch.target_node);
      o.interp = ch.sampler->interpolation == cgltf_interpolation_type_step ? 1 : ch.sampler->interpolation == cgltf_interpolation_type_cubic_spline ? 2 : 0;
      o.times = floats(ch.sampler->input, 1);
      const auto vals = floats(ch.sampler->output, 4);
      o.values.resize(vals.size() / 4);
      std::memcpy(static_cast<void*>(o.values.data()), vals.data(), vals.size() * sizeof(float));
      if (o.values.size() < o.times.size() * (o.interp == 2 ? 3 : 1)) continue;
      lo = std::min(lo, o.times.front());
      hi = std::max(hi, o.times.back());
      c.channels.push_back(std::move(o));
    }
    c.start = lo < 1e29f ? lo : 0;
    c.duration = std::max(0.f, hi - c.start);
    if (c.name == "Blink") { m.blink = std::move(c); continue; }
    m.info.clips.push_back({c.name, c.duration});
    m.clips.push_back(std::move(c));
  }

  // Bind-pose bounds, exact for skinned meshes too.
  PoseScratch pose;
  evaluatePose(m, -1, 0, -1, 0, 0, pose);
  m.restGlobals = pose.globals;
  Box all;
  for (const auto& mn : m.meshNodes) {
    Primitive& p = m.prims[size_t(mn.prim)];
    Box b;
    if (mn.skin < 0) b = transformed(p.bounds, m.restGlobals[size_t(mn.node)]);
    else {
      const Skin& sk = m.skins[size_t(mn.skin)];
      std::vector<glm::mat4> pal(sk.joints.size());
      for (size_t k = 0; k < pal.size(); ++k) pal[k] = m.restGlobals[size_t(sk.joints[k])] * sk.inverseBind[k];
      uint32_t last = 0;
      for (uint32_t k = 0; k < p.indexCount; ++k) last = std::max(last, m.indices[p.firstIndex + k]);
      for (uint32_t k = 0; k <= last; ++k) {
        const size_t at = size_t(p.vertexOffset) + k;
        const SkinVertex& s = m.skinVertices[at];
        glm::vec4 w(0);
        for (int q = 0; q < 4; ++q) if (s.weights[q]) w += pal[s.joints[q]] * glm::vec4(m.vertices[at].pos, 1) * (float(s.weights[q]) / 65535.f);
        b.add(glm::vec3(w));
      }
    }
    const float local = glm::length(p.bounds.hi - p.bounds.lo);
    if (local > 0) p.metresPerUnit = glm::length(b.hi - b.lo) / local;
    all.add(b);
  }
  if (!all.valid()) { error = "The model " + shown + " has nothing to draw."; return false; }
  simplify(m, each);
  m.info.boundsMin = all.lo;
  m.info.boundsMax = all.hi;
  return true;
}

namespace {
glm::vec4 sample(const Channel& c, float t) {
  const auto& k = c.times;
  const size_t n = k.size(), stride = c.interp == 2 ? 3 : 1, mid = c.interp == 2 ? 1 : 0;
  if (n == 1 || t <= k.front()) return c.values[mid];
  if (t >= k.back()) return c.values[(n - 1) * stride + mid];
  const size_t i = size_t(std::upper_bound(k.begin(), k.end(), t) - k.begin()) - 1;
  const float dt = k[i + 1] - k[i], u = dt > 0 ? (t - k[i]) / dt : 0.f;
  if (c.interp == 1) return c.values[i];
  if (c.interp == 0) {
    const glm::vec4 a = c.values[i], b = c.values[i + 1];
    if (c.path != 1) return glm::mix(a, b, u);
    const glm::quat q = glm::slerp(glm::quat(a.w, a.x, a.y, a.z), glm::quat(b.w, b.x, b.y, b.z), u);
    return {q.x, q.y, q.z, q.w};
  }
  const glm::vec4 p0 = c.values[i * 3 + 1], m0 = c.values[i * 3 + 2] * dt, p1 = c.values[i * 3 + 4], m1 = c.values[i * 3 + 3] * dt;
  const float u2 = u * u, u3 = u2 * u;
  return p0 * (2 * u3 - 3 * u2 + 1) + m0 * (u3 - 2 * u2 + u) + p1 * (3 * u2 - 2 * u3) + m1 * (u3 - u2);
}
void play(const Clip& c, float t, std::vector<Trs>& out) {
  for (const auto& ch : c.channels) {
    const glm::vec4 v = sample(ch, t);
    Trs& o = out[size_t(ch.node)];
    if (ch.path == 0) o.t = glm::vec3(v);
    else if (ch.path == 2) o.s = glm::vec3(v);
    else { const float l = glm::length(v); if (l > 1e-6f) o.r = glm::quat(v.w / l, v.x / l, v.y / l, v.z / l); }
  }
}
void samplePose(const ModelData& m, int clip, float time, std::vector<Trs>& out) {
  out.resize(m.nodes.size());
  for (size_t i = 0; i < out.size(); ++i) out[i] = m.nodes[i].rest;
  if (clip < 0 || size_t(clip) >= m.clips.size()) return;
  const Clip& c = m.clips[size_t(clip)];
  play(c, c.start + glm::clamp(std::isfinite(time) ? time : 0.f, 0.f, c.duration), out);
}
void toGlobals(const ModelData& m, bool posed, PoseScratch& s, const std::vector<NodeTurn>* turns = nullptr) {  // from the local pose in s.a
  s.globals.resize(m.nodes.size());
  for (size_t i = 0; i < m.nodes.size(); ++i) {
    const Node& n = m.nodes[i];
    const glm::mat4 local = n.useMatrix ? n.matrix : toMatrix(posed ? s.a[i] : n.rest);
    glm::mat4& g = s.globals[i] = n.parent >= 0 ? s.globals[size_t(n.parent)] * local : local;
    if (turns) for (const NodeTurn& t : *turns) if (size_t(t.node) == i) {
      const glm::vec4 at = g[3];
      g = glm::rotate(glm::mat4(1), t.yaw, glm::vec3(0, 1, 0)) * g;
      g[3] = at;
    }
  }
}
}  // namespace

void evaluatePose(const ModelData& m, int clipA, float timeA, int clipB, float timeB, float blend, PoseScratch& s, const LowerBody& legs, const ClipLayer& old) {
  const auto valid = [&](int c) { return c >= 0 && size_t(c) < m.clips.size(); };
  const int a = valid(clipA) ? clipA : -1, b = valid(clipB) ? clipB : -1;
  blend = std::isfinite(blend) ? glm::clamp(blend, 0.f, 1.f) : 0.f;
  const bool posed = a >= 0 || (b >= 0 && blend > 0);
  if (posed) {
    if (blend >= 1) samplePose(m, b, timeB, s.a);
    else samplePose(m, a, timeA, s.a);
    const auto mixIn = [&](int clip, float time, float share) {
      samplePose(m, clip, time, s.b);
      for (size_t i = 0; i < s.a.size(); ++i) {
        s.a[i].t = glm::mix(s.a[i].t, s.b[i].t, share);
        s.a[i].r = glm::normalize(glm::slerp(s.a[i].r, s.b[i].r, share));  // glm takes the short way round
        const float sizeA = glm::length(s.a[i].s), sizeB = glm::length(s.b[i].s);
        if (std::min(sizeA, sizeB) < .1f * std::max(sizeA, sizeB)) s.a[i].s = share < .5f ? s.a[i].s : s.b[i].s;   // shown or hidden by its scale: switch at once
        else s.a[i].s = glm::mix(s.a[i].s, s.b[i].s, share);
      }
    };
    if (blend < 1 && valid(old.clip) && old.weight > 0) mixIn(old.clip, old.time, std::min(old.weight, 1.f));
    if (blend > 0 && blend < 1) mixIn(b, timeB, blend);
  }
  toGlobals(m, posed, s);
  if (posed && !m.spine.empty() && valid(legs.clip) && legs.weight > 0) {
    // The upper body rides on the moving hips but keeps the direction of its own clip, or a rifle would swing with every step.
    samplePose(m, legs.clip, legs.time, s.b);
    const float w = std::min(1.f, legs.weight);
    const size_t base = size_t(m.spine.front());
    const auto blended = [&](size_t i) {
      return m.nodes[i].useMatrix ? m.nodes[i].matrix : toMatrix({glm::mix(s.a[i].t, s.b[i].t, w), glm::normalize(glm::slerp(s.a[i].r, s.b[i].r, w)), glm::mix(s.a[i].s, s.b[i].s, w)});
    };
    for (size_t i = 0; i < m.nodes.size(); ++i)
      if (!m.upper[i]) { const int p = m.nodes[i].parent; s.globals[i] = p >= 0 ? s.globals[size_t(p)] * blended(i) : blended(i); }
    const int hips = m.nodes[base].parent;
    const glm::mat4 local = m.nodes[base].useMatrix ? m.nodes[base].matrix : toMatrix(s.a[base]);
    const glm::vec3 moved = glm::vec3((hips >= 0 ? s.globals[size_t(hips)] * local : local)[3] - s.globals[base][3]);
    for (size_t i = 0; i < m.nodes.size(); ++i) if (m.upper[i]) s.globals[i][3] += glm::vec4(moved, 0) * s.globals[i][3].w;
  }
  if (m.spine.empty() || std::abs(legs.twist) < 1e-3f) return;
  // Each spine joint takes its share, turning everything above it about the upright line through the joint.
  const glm::mat4 share = glm::rotate(glm::mat4(1), legs.twist / float(m.spine.size()), glm::vec3(0, 1, 0));
  s.turned.assign(m.nodes.size(), glm::mat4(1));
  for (size_t i = 0; i < m.nodes.size(); ++i) {
    if (!m.upper[i]) continue;
    glm::mat4& t = s.turned[i];
    if (const int p = m.nodes[i].parent; p >= 0) t = s.turned[size_t(p)];
    if (std::find(m.spine.begin(), m.spine.end(), int(i)) != m.spine.end()) {
      const glm::vec3 at(s.globals[i][3]);
      t = t * glm::translate(glm::mat4(1), at) * share * glm::translate(glm::mat4(1), -at);
    }
  }
  for (size_t i = 0; i < m.nodes.size(); ++i) if (m.upper[i]) s.globals[i] = s.turned[i] * s.globals[i];
}

void evaluateLayers(const ModelData& m, const std::vector<ClipLayer>& layers, const std::vector<NodeTurn>& turns, PoseScratch& s) {
  samplePose(m, -1, 0, s.a);
  for (const ClipLayer& l : layers) {
    if (l.clip < 0 || size_t(l.clip) >= m.clips.size() || !(l.weight > 0)) continue;
    const float w = std::min(l.weight, 1.f);
    samplePose(m, l.clip, l.time, s.b);
    s.masked.assign(m.nodes.size(), l.mask < 0);
    for (size_t i = 0; i < m.nodes.size(); ++i) {
      if (l.mask >= 0) s.masked[i] = int(i) == l.mask || (m.nodes[i].parent >= 0 && s.masked[size_t(m.nodes[i].parent)]);
      if (!s.masked[i]) continue;
      s.a[i].t = glm::mix(s.a[i].t, s.b[i].t, w);
      s.a[i].r = glm::normalize(glm::slerp(s.a[i].r, s.b[i].r, w));
      s.a[i].s = glm::mix(s.a[i].s, s.b[i].s, w);
    }
  }
  toGlobals(m, true, s, &turns);
}

namespace {
bool poseBody(const ModelData& m, const Instance& in, PoseScratch& s) {
  if (!in.bones.empty() && !m.skins.empty()) {
    s.globals = m.restGlobals;
    const std::vector<int>& joints = m.skins.front().joints;
    for (size_t i = 0; i < std::min(joints.size(), in.bones.size()); ++i) s.globals[size_t(joints[i])] = in.bones[i];
    return true;
  }
  if (m.clips.empty()) return false;
  if (!in.layers.empty()) { evaluateLayers(m, in.layers, in.turns, s); return true; }
  if (in.clipA < 0 && in.clipB < 0) return false;
  evaluatePose(m, in.clipA, in.timeA, in.clipB, in.timeB, in.blend, s, {in.clipLegs, in.timeLegs, in.legs, in.twist}, {in.clipOld, in.timeOld, in.old});
  return true;
}
// Turns a node and what hangs on it about a place, and moves it.
void turnTree(const ModelData& m, int node, const glm::quat& q, glm::vec3 about, glm::vec3 by, PoseScratch& s) {
  const glm::mat3 r(q);
  const auto place = [&](glm::mat4& g) {
    for (int c = 0; c < 3; ++c) g[c] = glm::vec4(r * glm::vec3(g[c]), g[c].w);
    g[3] = glm::vec4(r * (glm::vec3(g[3]) - about) + about + by, g[3].w);
  };
  s.masked.assign(m.nodes.size(), 0);
  s.masked[size_t(node)] = 1;
  place(s.globals[size_t(node)]);
  for (size_t i = size_t(node) + 1; i < m.nodes.size(); ++i)            // parents come first
    if (const int p = m.nodes[i].parent; p >= 0 && s.masked[size_t(p)]) s.masked[i] = 1, place(s.globals[i]);
}
glm::quat turnOf(const glm::mat4& g) {
  const glm::vec3 x(g[0]), y(g[1]), z(g[2]);
  const float a = glm::length(x), b = glm::length(y), c = glm::length(z);
  return a > 1e-9f && b > 1e-9f && c > 1e-9f ? glm::normalize(glm::quat_cast(glm::mat3(x / a, y / b, z / c))) : glm::quat(1, 0, 0, 0);
}
glm::quat between(glm::vec3 a, glm::vec3 b) {
  const float la = glm::length(a), lb = glm::length(b);
  if (la < 1e-6f || lb < 1e-6f) return {1, 0, 0, 0};
  a /= la, b /= lb;
  const float d = glm::dot(a, b);
  if (d < -.9999f) return glm::angleAxis(3.14159265f, glm::normalize(std::abs(a.x) < .9f ? glm::cross(a, glm::vec3(1, 0, 0)) : glm::cross(a, glm::vec3(0, 1, 0))));
  const glm::vec3 c = glm::cross(a, b);
  return glm::normalize(glm::quat(1 + d, c.x, c.y, c.z));
}
void reach(const ModelData& m, const Reach& r, glm::vec3 goal, PoseScratch& s) {
  const auto at = [&](int n) { return glm::vec3(s.globals[size_t(n)][3]); };
  const glm::vec3 root = at(r.upper), joint = at(r.lower), end = at(r.end);
  const float a = glm::distance(root, joint), b = glm::distance(joint, end), w = glm::clamp(r.weight, 0.f, 1.f);
  if (a < 1e-5f || b < 1e-5f) return;
  glm::vec3 out(0);                                                    // where the joint goes out
  if (r.from >= 0) {
    const glm::quat turned = turnOf(s.globals[size_t(r.from)]) * glm::inverse(turnOf(m.restGlobals[size_t(r.from)]));
    goal = at(r.from) + turned * r.to, out = turned * r.elbow;
  }
  goal = glm::mix(end, goal, w);
  glm::vec3 way = goal - root;
  float far = glm::length(way);
  if (far < 1e-5f) return;
  way /= far;
  far = glm::clamp(far, std::abs(a - b) * 1.001f + 1e-4f, (a + b) * .9995f);
  const auto beside = [&](glm::vec3 v) { v -= way * glm::dot(v, way); const float l = glm::length(v); return l > 1e-5f ? v / l : glm::vec3(0); };
  glm::vec3 side = beside(joint - root);
  if (out != glm::vec3(0)) side = beside(glm::mix(side, beside(out), w));
  if (side == glm::vec3(0)) side = beside({0, 0, 1});
  const float along = (a * a - b * b + far * far) / (2 * far), off = std::sqrt(std::max(0.f, a * a - along * along));
  const glm::vec3 bent = root + way * along + side * off;
  const glm::quat first = between(joint - root, bent - root);
  turnTree(m, r.upper, first, root, {}, s);
  const glm::quat second = between(at(r.end) - at(r.lower), root + way * far - at(r.lower));
  turnTree(m, r.lower, second, at(r.lower), {}, s);
  if (r.from < 0) turnTree(m, r.end, glm::angleAxis(r.turn * w, glm::vec3(0, 1, 0)) * glm::inverse(second * first), at(r.end), {}, s);
  else if (r.keep > 0) turnTree(m, r.end, glm::slerp(glm::quat(1, 0, 0, 0), glm::inverse(second * first), r.keep * w), at(r.end), {}, s);
}
void giveWay(const ModelData& m, const Instance& in, PoseScratch& s) {
  const auto valid = [&](int n) { return n >= 0 && size_t(n) < m.nodes.size(); };
  std::vector<glm::vec3>& goals = s.goals;                             // of the feet: the ground doesn't move with the hips
  goals.clear();
  for (const Reach& r : in.reaches) goals.push_back(r.from < 0 && valid(r.end) ? glm::vec3(s.globals[size_t(r.end)][3]) + r.to : glm::vec3(0));
  if (valid(in.hips) && in.shift != glm::vec3(0)) turnTree(m, in.hips, {1, 0, 0, 0}, {}, in.shift, s);
  for (const Bend& b : in.bends) if (valid(b.node)) turnTree(m, b.node, b.turn, glm::vec3(s.globals[size_t(b.node)][3]), {}, s);
  for (size_t i = 0; i < in.reaches.size(); ++i)
    if (const Reach& r = in.reaches[i]; valid(r.upper) && valid(r.lower) && valid(r.end) && r.weight > 0 && r.from < int(m.nodes.size())) reach(m, r, goals[i], s);
}
}  // namespace

bool poseInstance(const ModelData& m, const Instance& in, PoseScratch& s) {
  bool posed = poseBody(m, in, s);
  if (!in.bends.empty() || !in.reaches.empty() || in.hips >= 0) {
    if (!posed) s.globals = m.restGlobals;
    giveWay(m, in, s);
    posed = true;
  }
  if (m.blink.channels.empty() || !(in.blink > 0)) return posed;
  if (!posed) s.globals = m.restGlobals;
  s.a.resize(m.nodes.size());
  for (const Channel& ch : m.blink.channels) s.a[size_t(ch.node)] = m.nodes[size_t(ch.node)].rest;
  play(m.blink, m.blink.start + m.blink.duration * std::min(in.blink, 1.f), s.a);
  for (const Channel& ch : m.blink.channels) {      // nothing hangs on the eyelids, and no other clip moves them
    const size_t i = size_t(ch.node);
    const int p = m.nodes[i].parent;
    s.globals[i] = p >= 0 ? s.globals[size_t(p)] * toMatrix(s.a[i]) : toMatrix(s.a[i]);
  }
  return true;
}
}  // namespace vor
