#include "impl.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>

namespace vor {
namespace {
void frustumPlanes(const glm::mat4& m, glm::vec4 out[6]) {
  const glm::mat4 t = glm::transpose(m);
  out[0] = t[3] + t[0]; out[1] = t[3] - t[0]; out[2] = t[3] + t[1]; out[3] = t[3] - t[1]; out[4] = t[2]; out[5] = t[3] - t[2];
}
bool visible(const Box& b, const glm::vec4* planes, int count) {
  for (int i = 0; i < count; ++i) {
    const glm::vec4& p = planes[i];
    const glm::vec3 corner(p.x > 0 ? b.hi.x : b.lo.x, p.y > 0 ? b.hi.y : b.lo.y, p.z > 0 ? b.hi.z : b.lo.z);
    if (glm::dot(glm::vec3(p), corner) + p.w < 0) return false;
  }
  return true;
}
glm::vec2 facing(float a) { return {std::sin(a), std::cos(a)}; }
float scaleOf(const glm::mat4& m) { return std::sqrt(std::max(glm::dot(glm::vec3(m[0]), glm::vec3(m[0])), std::max(glm::dot(glm::vec3(m[1]), glm::vec3(m[1])), glm::dot(glm::vec3(m[2]), glm::vec3(m[2]))))); }
bool finite(const glm::mat4& m) { for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) if (!std::isfinite(m[c][r])) return false; return true; }
}  // namespace

// Fits the shadow map to the ground the camera sees. The size stays put and the origin moves in whole texels, so edges don't crawl.
void Renderer::Impl::buildShadow(const FrameScene& s) {
  const glm::vec3 dir = glm::length(s.env.sunDir) > 1e-4f ? glm::normalize(s.env.sunDir) : glm::vec3(0, -1, 0);
  fd.sunDir = glm::vec4(-dir, 0);
  fd.sunColor = glm::vec4(glm::max(s.env.sunColor, 0.f), dir.y < -.02f && glm::length(s.env.sunColor) > 0 && !s.page ? 1.f : 0.f);
  const glm::vec3 eye = s.camera.eye;
  glm::vec3 pts[8];
  constexpr float kTop = 3.5f;
  const float kFar = std::max(70.f, 1.7f * eye.y);
  int n = 0;
  for (int c = 0; c < 4; ++c) {
    glm::vec4 h = fd.invViewProj * glm::vec4(c & 1 ? 1.f : -1.f, c & 2 ? 1.f : -1.f, 1, 1);
    const glm::vec3 ray = glm::normalize(glm::vec3(h) / h.w - eye);
    for (const float y : {0.f, kTop}) {
      const float t = ray.y < -1e-3f ? glm::clamp((y - eye.y) / ray.y, 0.f, kFar) : kFar;
      pts[n++] = eye + ray * t;
    }
  }
  glm::vec3 centre(0);
  for (const auto& p : pts) centre += p / 8.f;
  float r = 1;
  for (const auto& p : pts) r = std::max(r, glm::length(p - centre));
  const float kMaxRadius = std::max(24.f, .9f * eye.y);  // towards a horizon detail counts for more than reach: keep the shadows around the target. From high up they reach over the arena
  if (r > kMaxRadius) {
    r = kMaxRadius / 1.02f;
    const glm::vec3 look = s.camera.target - eye;
    centre = s.camera.target + (look.y < -1e-3f && s.camera.target.y > 0 ? look * (s.camera.target.y / -look.y) : glm::vec3(0));
    if (glm::length(centre - s.camera.target) > kMaxRadius) centre = s.camera.target;
  }
  if (r > shadowRadius || r < shadowRadius * .85f) shadowRadius = std::ceil(r * 1.02f * 4) / 4;
  // The light's view moves in strides, with half a stride to spare on every side, so that the shadows of still things last a while.
  constexpr float kTexels = 256;
  const float stride = 2 * shadowRadius / (float(shadowSize) - kTexels) * kTexels;
  r = shadowRadius + stride * .5f;
  const glm::vec3 up = std::fabs(dir.y) > .99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
  const glm::mat4 look = glm::lookAt(glm::vec3(0), dir, up);
  const float texel = 2 * r / float(shadowSize);
  glm::vec3 c = glm::vec3(look * glm::vec4(centre, 1));
  c = glm::round(c / stride) * stride;
  constexpr float kBehind = 40.f;  // casters this far towards the sun still reach the visible ground
  // Swapped top and bottom: the picture is flipped like the camera projection, so both passes agree on winding.
  const glm::mat4 ortho = glm::ortho(c.x - r, c.x + r, c.y + r, c.y - r, -c.z - r - kBehind, -c.z + r + 5.f);
  fd.vp[1] = ortho * look;
  fd.shadowMat = glm::translate(glm::mat4(1), glm::vec3(.5f, .5f, 0)) * glm::scale(glm::mat4(1), glm::vec3(.5f, .5f, 1)) * fd.vp[1];
  fd.sunDir.w = texel;
  if (doorNow) fd.vp[1] = lastShade.vp, fd.shadowMat = lastShade.mat, fd.sunDir.w = lastShade.texel, fd.sunColor.w = lastShade.on;       // the map still holds what the last picture drew
}

// Everything about a part that doesn't depend on the camera. `it.skinned` is set by the caller. True if some of it is cut out.
uint32_t dyeOf(glm::vec3 c) { const glm::vec3 v = glm::round(glm::clamp(c, 0.f, 1.f) * glm::vec3(31, 63, 31)); return uint32_t(v.r) << 11 | uint32_t(v.g) << 5 | uint32_t(v.b); }
bool Renderer::Impl::describe(const GpuModel& g, ModelId id, const MeshNode& mn, const Instance& in, const glm::mat4& world, DrawItem& it) {
  const Primitive& p = g.data.prims[size_t(mn.prim)];
  const MaterialData& mat = g.data.materials[size_t(p.material)];
  const bool ghost = in.tint.a < .999f || in.throughWalls;
  it.model = &g;
  it.prim = uint32_t(mn.prim);
  it.twoSided = mat.doubleSided;
  it.flipped = glm::determinant(glm::mat3(world)) < 0;
  it.blend = mat.alpha == AlphaMode::Blend || ghost;
  it.core = mat.alpha == AlphaMode::Blend && !ghost;   // its solid texels still go to the depth pass
  it.masked = mat.alpha == AlphaMode::Mask || in.dissolve > 0 || in.seeThrough || it.core;
  it.plain = !it.dynamic && !in.inHand && mat.kind != 1;
  const glm::mat4 t = glm::transpose(world);
  for (int i = 0; i < 3; ++i) it.rec.rows[i] = t[i];
  it.rec.tint = in.tint;
  it.rec.flashDissolve = glm::vec4(in.flash, in.dissolve > 0 ? std::min(in.dissolve, 1.f) : in.seeThrough ? -1.f : 0.f);
  it.rec.rimScale = glm::vec4(in.rim, p.metresPerUnit);
  it.rec.misc = {0, 0, (it.dynamic ? 1u : mat.alpha == AlphaMode::Mask ? 2u : 0u) | (in.inHand ? 8u : 0u) | (in.throughWalls ? 16u : 0u) | (in.dye & 0xFFFFu) << 8, glm::floatBitsToUint(std::max(in.glow, 0.f))};
  it.key = uint64_t(it.twoSided) << 60 | uint64_t(it.plain) << 58 | (uint64_t(id) & 0xFFF) << 40 | (uint64_t(p.material) & 0xFFF) << 28 | (uint64_t(mn.prim) & 0x1FFFFFF) << 3;
  return mat.alpha == AlphaMode::Mask || it.core;
}

// Chooses how simple the shape may be and hands the part to the lists it belongs in. scale: from mesh units to metres.
void Renderer::Impl::put(DrawItem& it, const Box& box, float scale, bool inView, bool inSun, bool still) {
  const Primitive& p = it.model->data.prims[it.prim];
  const int kind = it.model->data.materials[size_t(p.material)].kind;
  const uint64_t base = it.key | uint64_t(it.masked) << 62 | uint64_t(it.skinned) << 61 | uint64_t(it.flipped) << 59;
  const auto choose = [&](float allowed, float Simpler::*error) {      // metres it may stray
    uint64_t version = 0;
    it.indices = p.indexCount, it.from = p.firstIndex;
    for (size_t i = 0; !it.exact && i < p.simpler.size() && p.simpler[i].*error * scale <= allowed; ++i) it.indices = p.simpler[i].indexCount, it.from = p.simpler[i].firstIndex, version = i + 1;
    it.key = base | version;
  };
  const glm::vec3 span = box.hi - box.lo, c = (box.lo + box.hi) * .5f;
  if (inView) {
    const float away = std::max(glm::length(views.eye - glm::clamp(views.eye, box.lo, box.hi)), .3f), pixel = views.perPixel * away;
    if (glm::length(span) < level().speck * pixel) inView = false;
    else {
      choose(level().stray * pixel * std::min(std::exp((fd.fog.w + (views.eye.y < 8 ? .022f * fd.air.y : 0.f)) * away), 2.5f), &Simpler::error);      // the less the air lets through, the less anybody sees of it
      it.key |= uint64_t(it.dynamic) << 63;
      uint32_t mask = 0;
      for (size_t i = 0; i < lightList.size(); ++i) {
        const PointLight& l = lightList[i];
        const glm::vec3 d = l.pos - glm::clamp(l.pos, box.lo, box.hi);
        if (glm::dot(d, d) < l.radius * l.radius) mask |= 1u << i;
      }
      const bool small = std::max(span.x, span.z) < 2.8f;   // hidden by the fog of war as a whole, so its edge never cuts through a prop
      it.rec.misc.y = mask;
      it.rec.misc.z = (it.rec.misc.z & ~4u) | (small ? 4u : 0u);
      it.rec.near = glm::uvec4(0);
      nearOccluders(box, {it.rec.rows[0].w, it.rec.rows[2].w}, small, quality == Quality::Low ? 0 : mask, it.rec.near);
      it.distance = glm::length(c - views.eye);
      (it.blend ? blendItems : solidItems).push_back(it);
    }
  }
  if (inSun && kind != 1 && std::max(span.x, std::max(span.y, span.z)) >= level().noShade) {
    choose(fd.sunDir.w, &Simpler::shape);                                 // who is a character doesn't matter for shadows
    (kind == 2 ? glassItems : still ? stillItems : shadowItems).push_back(it);
  }
}

// Marks what the shadow of a moving thing covers of the shadow map, 0..1.
void Renderer::Impl::addShade(const Box& shade) {
  if (!shade.valid()) return;
  const float size = float(shadowSize);
  const glm::ivec2 lo = glm::clamp(glm::ivec2(glm::floor(glm::vec2(shade.lo) * size)) - 2, 0, int(size)), hi = glm::clamp(glm::ivec2(glm::ceil(glm::vec2(shade.hi) * size)) + 2, 0, int(size));
  if (lo.x < hi.x && lo.y < hi.y) moving.push_back({{lo.x, lo.y}, {uint32_t(hi.x - lo.x), uint32_t(hi.y - lo.y)}});
}
// Something that has fallen apart, or is about to. It keeps the look of a thing that stands still.
void Renderer::Impl::addBroken(const Instance& in, const glm::mat4& transform) {
  const GpuModel& g = *models[size_t(in.model)];
  const ModelData& m = g.data;
  const auto moved = [&](size_t chunk) -> const glm::mat4& { static const glm::mat4 kPlace(1); return chunk < in.bones.size() ? in.bones[chunk] : kPlace; };
  Box box;
  for (size_t i = 0; i < m.info.chunks.size(); ++i) {
    const Chunk& c = m.info.chunks[i];
    const glm::mat4& bone = moved(i);
    if (glm::dot(glm::vec3(bone[0]), glm::vec3(bone[0])) > 1e-6f) box.add(transformed(Box{c.centre - c.half, c.centre + c.half}, bone));
  }
  if (!box.valid()) return;
  box = transformed(box, transform);
  const bool shadows = in.castShadow && !doorNow && fd.sunColor.w > 0 && !(in.still && stillFresh);
  const bool inView = visible(box, views.camera, 6), inSun = shadows && visible(box, views.sun, 4);
  if (!inView && !inSun) return;
  int node = -1;
  uint32_t row = 0;
  for (const MeshNode& mn : m.shards) {
    if (mn.node != node) {
      node = mn.node, row = uint32_t(joints.size());
      const glm::mat4& rest = m.restGlobals[size_t(node)];
      for (size_t i = 0; i < m.info.chunks.size(); ++i) { const glm::mat4 t = glm::transpose(moved(i) * rest); joints.insert(joints.end(), {t[0], t[1], t[2]}); }
    }
    DrawItem it;
    it.skinned = it.exact = true;
    describe(g, in.model, mn, in, transform, it);
    it.flipped = it.flipped != (glm::determinant(glm::mat3(m.restGlobals[size_t(node)])) < 0);
    it.rec.misc.x = row;
    put(it, box, 1, inView, inSun, in.still);
    if (m.materials[size_t(m.prims[size_t(mn.prim)].material)].kind == 2 && inSun && !in.still) glassMoves = true;
  }
  if (inSun && !in.still) addShade(transformed(box, fd.shadowMat));
}

void Renderer::Impl::addInstance(const Instance& in, const glm::mat4& transform) {
  if (in.model < 0 || size_t(in.model) >= models.size() || in.dissolve >= 1 || in.tint.a <= 0 || !finite(transform)) return;
  if (!in.bones.empty() && !models[size_t(in.model)]->data.shards.empty()) { addBroken(in, transform); return; }
  const GpuModel& g = *models[size_t(in.model)];
  const ModelData& m = g.data;
  if (in.reach > 0 && glm::length(glm::vec3(transform[3]) - views.eye) > in.reach) return;
  const bool ghost = in.tint.a < .999f || in.throughWalls, animated = poseInstance(m, in, pose);
  const std::vector<glm::mat4>& globals = animated ? pose.globals : m.restGlobals;
  const bool shadows = in.castShadow && !ghost && !in.inHand && !doorNow && fd.sunColor.w > 0 && !(in.still && stillFresh);

  int lastSkin = -1;
  uint32_t paletteRow = 0;
  bool paletteStored = false, mirroredRig = false;
  Box shade;   // what the shadow of a moving thing covers of the shadow map, 0..1
  for (const MeshNode& mn : m.meshNodes) {
    if (std::find(in.hidden.begin(), in.hidden.end(), mn.node) != in.hidden.end()) continue;
    const Primitive& p = m.prims[size_t(mn.prim)];
    DrawItem it;
    Box box;
    glm::mat4 world;
    if (mn.skin >= 0) {
      const Skin& sk = m.skins[size_t(mn.skin)];
      if (mn.skin != lastSkin) {
        lastSkin = mn.skin;
        paletteStored = false;
        palette.resize(sk.joints.size());
        for (size_t i = 0; i < palette.size(); ++i) palette[i] = globals[size_t(sk.joints[i])] * sk.inverseBind[i];
        mirroredRig = !palette.empty() && glm::determinant(glm::mat3(palette[0])) < 0;
      }
      world = transform;                                 // a skinned mesh ignores the transform of its own node
      for (const auto& jb : p.jointBounds) box.add(transformed(jb.second, palette[size_t(jb.first)]));
      it.skinned = true;
    } else {
      world = transform * globals[size_t(mn.node)];
      box = p.bounds;
    }
    box = transformed(box, world);
    const bool inView = !in.shadowOnly && visible(box, views.camera, 6), inSun = shadows && visible(box, views.sun, 4);
    if (!inView && !inSun) continue;
    if (it.skinned && !paletteStored) {
      paletteStored = true;
      paletteRow = uint32_t(joints.size());
      for (const auto& j : palette) { const glm::mat4 t = glm::transpose(j); joints.insert(joints.end(), {t[0], t[1], t[2]}); }
    }
    it.dynamic = g.dynamic || animated || in.parent >= 0;
    describe(g, in.model, mn, in, world, it);
    it.flipped = it.flipped != (it.skinned && mirroredRig);
    it.rec.misc.x = paletteRow;
    put(it, box, scaleOf(world) * (it.skinned ? p.metresPerUnit : 1.f), inView, inSun, in.still);
    const int kind = m.materials[size_t(p.material)].kind;
    if (inSun && kind != 1 && !in.still) {
      if (kind == 2) glassMoves = true;
      shade.add(transformed(box, fd.shadowMat));
    }
  }
  addShade(shade);
}

void Renderer::Impl::setScenery(const std::vector<Instance>& all) {
  props.clear(), squares.clear(), hiding.clear(), ++sceneryNumber;
  constexpr float kSide = 12;
  std::map<std::pair<int, int>, std::vector<Prop>> sorted;
  for (size_t which = 0; which < all.size(); ++which) {
    const Instance& in = all[which];
    if (in.model < 0 || size_t(in.model) >= models.size() || in.dissolve >= 1 || in.tint.a <= 0 || !finite(in.transform)) continue;
    const GpuModel& g = *models[size_t(in.model)];
    for (const MeshNode& mn : g.data.meshNodes) {
      if (mn.skin >= 0) continue;
      Prop o;
      const glm::mat4 world = in.transform * g.data.restGlobals[size_t(mn.node)];
      o.box = transformed(g.data.prims[size_t(mn.prim)].bounds, world);
      o.item.dynamic = g.dynamic;
      o.cutOut = describe(g, in.model, mn, in, world, o.item);
      o.world = world, o.scale = scaleOf(world), o.reach = in.reach, o.shadow = in.castShadow && in.tint.a >= .999f, o.which = uint32_t(which);
      const glm::vec3 c = (o.box.lo + o.box.hi) * .5f;
      sorted[{int(std::floor(c.x / kSide)), int(std::floor(c.z / kSide))}].push_back(std::move(o));
    }
  }
  for (auto& [at, list] : sorted) {
    Square q;
    q.first = uint32_t(props.size()), q.count = uint32_t(list.size());
    for (Prop& o : list) q.box.add(o.box), props.push_back(std::move(o));
    squares.push_back(q);
  }
  for (size_t i = 0; i < props.size(); ++i) {
    const DrawItem& it = props[i].item;
    if (!it.dynamic && !it.blend && !props[i].cutOut && !it.model->solids[it.prim].versions.empty() && props[i].box.hi.y > 1.1f) hiding.push_back(uint32_t(i));
  }
}
// Whether some of a box may be thinned out so that it doesn't hide the player, see solidBefore in common.glsl.
bool Renderer::Impl::inTheWay(const Box& b) const {
  const glm::vec3 chest(fd.vision.x, 1, fd.vision.y), way = glm::normalize(chest - views.eye + glm::vec3(0, 1e-4f, 0)), from = views.eye - way * 2.f;
  const float room = 2;                          // a little more than where it starts
  float in = 0, out = glm::length(chest - from);
  for (int i = 0; i < 3; ++i) {
    if (std::fabs(way[i]) < 1e-5f) { if (from[i] < b.lo[i] - room || from[i] > b.hi[i] + room) return false; continue; }
    const float x = (b.lo[i] - room - from[i]) / way[i], y = (b.hi[i] + room - from[i]) / way[i];
    in = std::max(in, std::min(x, y)), out = std::min(out, std::max(x, y));
  }
  return in <= out;
}
// From the height of a person walls hide much of what lies behind them; from above there is nothing to gain.
void Renderer::Impl::drawBlinds(const FrameScene& s) {
  blinds.close();
  if (views.eye.y > 5 || hiding.empty()) return;
  pieces.clear();
  for (const uint32_t i : hiding) {
    const Prop& o = props[i];
    if (o.reach > 0 || std::binary_search(s.gone.begin(), s.gone.end(), o.which) || !visible(o.box, views.camera, 6)) continue;
    if (s.sceneryThins && o.item.rec.flashDissolve.w < 0 && inTheWay(o.box)) continue;
    pieces.push_back({&o.item.model->solids[o.item.prim], &o.world, &o.box, o.scale});
  }
  blinds.open(fd.vp[0], views.eye, 2 * std::tan(s.camera.fovY * .5f));
  blinds.draw(pieces);
}
void Renderer::Impl::addScenery(const FrameScene& s) {
  const bool sun = fd.sunColor.w > 0 && !stillFresh;
  drawBlinds(s);
  for (const Square& q : squares) {
    const bool seen = visible(q.box, views.camera, 6) && !blinds.hides(q.box), shines = sun && visible(q.box, views.sun, 4);
    if (!seen && !shines) continue;
    for (uint32_t i = q.first; i < q.first + q.count; ++i) {
      const Prop& o = props[i];
      if (!s.gone.empty() && std::binary_search(s.gone.begin(), s.gone.end(), o.which)) continue;
      const bool inView = seen && visible(o.box, views.camera, 6) && (o.reach <= 0 || glm::length((o.box.lo + o.box.hi) * .5f - views.eye) < o.reach) && !blinds.hides(o.box), inSun = shines && o.shadow && visible(o.box, views.sun, 4);
      if (!inView && !inSun) continue;
      DrawItem it = o.item;
      if (it.rec.flashDissolve.w < 0 && !(s.sceneryThins && inTheWay(o.box))) it.rec.flashDissolve.w = 0, it.masked = o.cutOut;       // a solid thing is quicker to draw
      put(it, o.box, o.scale, inView, inSun, true);
    }
  }
}

// Finds the few occluders that can come between the player, or one of the lights, and anything inside the box.
void Renderer::Impl::nearOccluders(const Box& b, glm::vec2 origin, bool small, uint32_t lights, glm::uvec4& out) const {
  glm::vec2 lo(b.lo.x, b.lo.z), hi(b.hi.x, b.hi.z);
  if (small) lo = glm::min(lo, origin), hi = glm::max(hi, origin);        // the fog of war looks at its origin
  const glm::vec2 c = (lo + hi) * .5f;
  const float r = glm::length(hi - lo) * .5f;
  const auto between = [&](const Occluder& o, float reach, glm::vec2 from, float spread) {
    const glm::vec2 d = c - from, rel = o.center - from;
    const float len2 = glm::dot(d, d), len = std::sqrt(len2), soft = .05f + spread * (len + r);
    if (len < r * 1.5f) return glm::length(o.center - c) < reach + soft + r + len;
    const float t = glm::clamp(glm::dot(rel, d) / len2, 0.f, 1.f), widen = std::sqrt(1 + r * r / len2);
    return glm::length(rel - d * t) < (reach + soft) * widen + r * t * widen;
  };
  for (size_t i = 0; i < occluderList.size(); ++i) {
    const Occluder& o = occluderList[i];
    const float reach = o.circle ? o.half.x : glm::length(o.half);
    const uint32_t bit = 1u << (i & 31);
    if (fd.vision.z > 0 && o.sight && (between(o, reach, {fd.vision.x, fd.vision.y}, .035f) || glm::length(o.center - c) < r + reach * 1.5f + .8f)) out[int(i >> 5)] |= bit;
    for (uint32_t m = lights; m; m &= m - 1) {
      const PointLight& l = lightList[size_t(glm::findLSB(m))];
      if (between(o, reach, {l.pos.x, l.pos.z}, .10f)) { out[2 + int(i >> 5)] |= bit; break; }
    }
  }
}

bool Renderer::Impl::nodeWorld(const Instance& in, int node, PoseScratch& scratch, glm::mat4& out) const {
  if (in.model < 0 || size_t(in.model) >= models.size()) return false;
  const ModelData& m = models[size_t(in.model)]->data;
  if (node < 0 || size_t(node) >= m.nodes.size()) return false;
  out = in.transform * (poseInstance(m, in, scratch) ? scratch.globals : m.restGlobals)[size_t(node)];
  return true;
}

// Writes the instance records in draw order and merges neighbours that share a mesh.
void Renderer::Impl::makeBatches(std::vector<DrawItem>& items, bool byKey, std::vector<Batch>& out) {
  out.clear();
  order.resize(items.size());
  for (uint32_t i = 0; i < order.size(); ++i) order[i] = i;
  if (byKey) std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return items[a].key != items[b].key ? items[a].key < items[b].key : a < b; });
  else std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return items[a].distance != items[b].distance ? items[a].distance > items[b].distance : a < b; });
  const DrawItem* last = nullptr;
  for (uint32_t i : order) {
    const DrawItem& it = items[i];
    if (last && last->key == it.key) ++out.back().count;
    else out.push_back({it.model, it.prim, it.indices, it.from, uint32_t(recs.size()), 1, it.skinned, it.masked, it.core, it.twoSided, it.flipped, it.dynamic, it.plain});
    recs.push_back(it.rec);
    last = &it;
  }
}

void Renderer::Impl::buildEffects(const FrameScene& s) {
  for (const Particle& p : s.particles) {
    if (p.size <= 0 || p.color.a <= 0) continue;
    if (p.picture == kFlame) particles.push_back({glm::vec4(p.pos, p.size), p.color, glm::vec4(0), {p.angle, 0, -1, 0}});
    else if (p.picture < 0) particles.push_back({glm::vec4(p.pos, p.size), p.color, glm::vec4(p.vel, std::max(p.stretch, 0.f)), glm::vec4(0)});
    else particles.push_back({glm::vec4(p.pos, p.size), p.color, {facing(p.angle), 0, -1}, pictureUv(p.picture)});
  }

  for (const Decal& d : s.decals) {
    constexpr float kMargin = .6f;  // glow, and ground that isn't exactly level
    const float r = d.size.x + kMargin;
    glm::vec4 b(-r, -r, r, r);
    if (d.shape == DecalShape::Line || d.shape == DecalShape::Arrow) { const float w = d.size.y * .5f + kMargin; b = {-w, -kMargin, w, r}; }
    if (d.shape == DecalShape::Picture) b = glm::vec4(-1, -1, 1, 1) * d.size.x;
    if (d.shape == DecalShape::Eye) b *= 1.5f;
    decals.push_back({glm::vec4(d.pos, facing(d.angle)), glm::vec4(d.size, d.fill, 0), d.color, b, pictureUv(d.picture), glm::uvec4(uint32_t(d.shape), 0, 0, 0)});
  }

  for (const Trail& t : s.trails) {
    const size_t n = t.points.size();
    if (n < 2) continue;
    trailPoints.clear();
    constexpr int kSteps = 4;  // smooth curves from the caller's few points
    for (size_t i = 0; i + 1 < n; ++i) {
      const glm::vec4 p1 = t.points[i], p2 = t.points[i + 1], p0 = i ? t.points[i - 1] : p1 * 2.f - p2, p3 = i + 2 < n ? t.points[i + 2] : p2 * 2.f - p1;
      for (int k = 0; k < kSteps; ++k) {
        const float u = float(k) / kSteps;
        glm::vec4 q = .5f * (2.f * p1 + (p2 - p0) * u + (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * u * u + (3.f * p1 - p0 - 3.f * p2 + p3) * u * u * u);
        q.w = glm::mix(p1.w, p2.w, u);
        trailPoints.push_back(q);
      }
    }
    trailPoints.push_back(t.points.back());
    float total = 0, along = 0;
    for (size_t i = 1; i < trailPoints.size(); ++i) total += glm::length(glm::vec3(trailPoints[i] - trailPoints[i - 1]));
    if (!(total > 1e-4f)) continue;
    TrailVertex prev[2];
    const float tint = glm::uintBitsToFloat(glm::packUnorm4x8(glm::vec4(glm::clamp(t.tint, 0.f, 1.f), glm::clamp(t.cover, 0.f, .49f))));   // under a half, or the bits can spell "not a number"
    glm::vec3 lastSide(0);
    for (size_t i = 0; i < trailPoints.size(); ++i) {
      const glm::vec3 p(trailPoints[i]), a(trailPoints[i ? i - 1 : 0]), b(trailPoints[std::min(i + 1, trailPoints.size() - 1)]);
      if (i) along += glm::length(p - a);
      glm::vec3 side = glm::cross(b - a, s.camera.eye - p);
      const float l = glm::length(side);
      side = l > 1e-6f ? side / l : lastSide;
      if (t.cut) side = glm::normalize(glm::vec3(p.x - t.centre.x, 0, p.z - t.centre.z) + glm::vec3(1e-5f, 0, 0));
      else if (glm::dot(side, lastSide) < 0) side = -side;
      lastSide = side;
      const float u = along / total, soft = glm::smoothstep(0.f, .12f, u) * glm::smoothstep(0.f, .12f, 1 - u);
      const glm::vec4 c(glm::vec3(t.color), t.cut ? t.color.a : t.color.a * soft);
      const glm::vec4 cut = t.cut ? glm::vec4(u, 1 + t.worn, t.seed, tint) : glm::vec4(0);
      const TrailVertex now[2] = {{glm::vec4(p - side * trailPoints[i].w, -1), c, cut}, {glm::vec4(p + side * trailPoints[i].w, 1), c, cut}};
      if (i) trailVerts.insert(trailVerts.end(), {prev[0], prev[1], now[0], now[0], prev[1], now[1]});
      prev[0] = now[0]; prev[1] = now[1];
    }
  }

  // The farthest first, because the near ones cover them.
  std::vector<const Energy*> lit;
  for (const Energy& e : s.energies) if (e.amount > .01f && e.half.x > 0 && e.color.a > 0) lit.push_back(&e);
  std::stable_sort(lit.begin(), lit.end(), [&](const Energy* a, const Energy* b) { return glm::distance(a->pos, s.camera.eye) > glm::distance(b->pos, s.camera.eye); });
  for (const Energy* e : lit) {
    const bool view = !doorNow && !insetNow && e->view >= 0 && e->view < kViews && doors[e->view].there;
    energies.push_back({glm::vec4(e->pos, float(e->kind)), {e->half, e->angle, e->amount}, e->color, glm::vec4(e->core, e->seed), glm::vec4(e->beyond, std::max(e->wide, .1f)),
                        {e->special, view ? 1.f : 0.f, 0, 0}, view ? doors[e->view].through : glm::mat4(1)});
    energyViews.push_back(view ? e->view : -1);
  }

  size_t rect = 0, text = 0;
  const auto until = [&](size_t rects, size_t texts) {
    for (; rect < std::min(rects, s.rects.size()); ++rect) addRect(s.rects[rect]);
    for (; text < std::min(texts, s.texts.size()); ++text) addText(s.texts[text]);
  };
  for (const auto& l : s.layers) until(l.rects, l.texts);
  until(s.rects.size(), s.texts.size());
}
void Renderer::Impl::addRect(const UiRect& r) {
  const bool fades = r.fade != glm::vec2(0);
  if (r.size.x <= 0 || r.size.y <= 0 || (r.color.a <= 0 && (!fades || r.color2.a <= 0))) return;
  const glm::vec4 uv = pictureUv(r.icon);
  const glm::vec2 from(uv), span = glm::vec2(uv.z, uv.w) - from;
  const float way = !fades ? 0.f : std::fabs(r.fade.x) >= std::fabs(r.fade.y) ? (r.fade.x > 0 ? 1.f : 2.f) : (r.fade.y > 0 ? 3.f : 4.f);
  ui.push_back({glm::vec4(r.pos, r.size), r.color, glm::vec4(from + span * glm::vec2(r.part), from + span * glm::vec2(r.part.z, r.part.w)), {r.radius, r.radial, float(r.icon), 0},
                fades ? r.color2 : r.color, {r.skew, r.border, r.soft, way}});
}

void Renderer::Impl::buildScene(const FrameScene& s) {
  recs.clear(); joints.clear(); particles.clear(); decals.clear(); trailVerts.clear(); energies.clear(); energyViews.clear(); ui.clear();
  solidItems.clear(); blendItems.clear(); shadowItems.clear(); stillItems.clear(); moving.clear(); lightList.clear();

  const Camera& cam = s.camera;
  passing = cam.passing;
  const glm::vec3 look = glm::normalize(glm::length(cam.target - cam.eye) > 1e-5f ? cam.target - cam.eye : glm::vec3(0, -1, 0));
  fd.view = glm::lookAt(cam.eye, cam.eye + look, std::fabs(look.y) > .999f ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0));
  const float w = float(rt.size.width), h = float(rt.size.height);
  fd.proj = glm::perspective(cam.fovY, w / h, cam.nearZ, cam.farZ);
  fd.proj[1][1] *= -1;
  fd.vp[0] = fd.proj * fd.view;
  fd.invViewProj = glm::inverse(fd.vp[0]);
  fd.eyeTime = glm::vec4(cam.eye, s.time);
  const Environment& e = s.env;
  fd.fog = glm::vec4(e.fogColor, std::max(e.fogDensity, 0.f));
  fd.screen = {w, h, 1 / w, 1 / h};
  fd.params = {e.iblIntensity, e.exposure, glm::clamp(e.vignette, 0.f, 1.f), glm::clamp(e.hurt, 0.f, 1.f)};
  for (int i = 0; i < 9; ++i) fd.sh[i] = env.sh[i];
  fd.window = {float(rt.window.width), float(rt.window.height), 1 / float(rt.window.width), 1 / float(rt.window.height)};
  const Level& effort = level();
  fd.detail = {effort.shadowEffort, effort.airSteps, effort.aoDirections, effort.aoSteps};
  // With one sample a pixel the scene is lit right into the picture that would have to be read.
  fd.mirror = {rt.last && samples != VK_SAMPLE_COUNT_1_BIT ? float(effort.looks) : 0.f, 0, 0, 0};
  if (s.env.past > 0 && s.env.present) {
    const auto seen = [&](glm::vec3 p) { const glm::vec4 c = fd.vp[0] * glm::vec4(p, 1); return glm::vec2(c) / std::max(c.w, .01f) * .5f + .5f; };
    const glm::vec2 at = seen(*s.env.present), top = seen(*s.env.present + glm::vec3(0, 1.2f, 0));
    fd.mirror.y = at.x, fd.mirror.z = at.y, fd.mirror.w = std::abs(top.y - at.y) * 1.25f;
  }
  const auto place = [&](glm::vec3 p, glm::vec4& c) { c = fd.vp[0] * glm::vec4(p, 1); return glm::vec2(c) / std::max(c.w, .01f) * .5f + .5f; };
  glm::vec4 clip;
  fd.mind = {glm::clamp(e.mad, 0.f, 1.f), glm::clamp(e.trance, 0.f, 1.f), glm::clamp(e.jolt, 0.f, 1.f), e.steady ? .35f : 1.f};
  fd.mindAt = glm::vec4(.5f, .5f, 0, 0);
  if (e.madBy) if (const glm::vec2 at = place(*e.madBy, clip); clip.w > .1f && glm::all(glm::lessThan(glm::abs(at - .5f), glm::vec2(.62f)))) fd.mindAt = {at, 1, 0};
  for (size_t i = 0; i < kMaxStills; ++i) {
    fd.stills[i] = glm::vec4(0);
    if (i < e.stills.size()) if (const glm::vec2 at = place(glm::vec3(e.stills[i]), clip); clip.w > .1f) fd.stills[i] = {at, e.stills[i].w * std::abs(fd.proj[1][1]) * .5f / clip.w, 0};
  }
  for (const Twist& t : e.twists) {
    const glm::vec2 at = place(t.pos, clip);
    if (fd.mindAt.w >= float(kMaxTwists) || clip.w <= .1f || t.radius <= 0 || std::abs(t.turn) < .01f) continue;
    fd.twists[int(fd.mindAt.w)] = {at, t.radius * std::abs(fd.proj[1][1]) * .5f / clip.w, t.turn * (e.steady ? .4f : 1.f)};
    fd.mindAt.w += 1;
  }
  fd.bent = {glm::clamp(e.bent, 0.f, 1.f), glm::clamp(e.wrench, 0.f, 1.f), e.bent > 0 ? float(kBentColumns) : 1.f, 0};
  fd.lastVp = rt.lastVp;
  buildShadow(s);
  // Has anything about the shadows of still things changed since they were drawn?
  uint64_t key = fd.sunColor.w > 0 ? 1469598103934665603ull : 1;
  const auto mix = [&](const void* data, size_t n) { for (const auto* b = static_cast<const unsigned char*>(data); n >= 4; b += 4, n -= 4) { uint32_t w; std::memcpy(&w, b, 4); key = (key ^ w) * 1099511628211ull; } };
  for (const Instance& in : s.instances) if (in.still) { mix(&in.model, 4); mix(&in.transform[0], 16); mix(&in.transform[3], 16); }
  if (s.scenery) { const uint32_t shown[] = {sceneryNumber, s.sceneryThins}; mix(shown, 8); mix(s.gone.data(), s.gone.size() * 4); }
  stillFresh = doorNow || (stillKey == key && stillView == fd.vp[1] && !glassMoves);
  if (!stillFresh) glassItems.clear(), glassMoves = false;
  stillKey = key; stillView = fd.vp[1];

  glm::vec4 planes[6];
  frustumPlanes(fd.vp[1], planes);
  std::copy(planes, planes + 4, views.sun);
  frustumPlanes(fd.vp[0], views.camera);
  const auto& camPlanes = views.camera;
  views.eye = cam.eye, views.perPixel = 2 * std::tan(cam.fovY * .5f) / h;
  for (const PointLight& l : s.lights) {
    if (!(l.radius > 0) || !(glm::dot(l.color, glm::vec3(1)) > 0)) continue;
    bool in = true;
    for (int i = 0; i < 4; ++i) in = in && glm::dot(glm::vec3(camPlanes[i]), l.pos) + camPlanes[i].w > -l.radius * glm::length(glm::vec3(camPlanes[i]));
    if (in) lightList.push_back(l);
  }
  if (lightList.size() > kMaxLights) {  // too many: the ones nearest to the middle of the view win
    std::sort(lightList.begin(), lightList.end(), [&](const PointLight& a, const PointLight& b) { return glm::length(a.pos - cam.target) - a.radius < glm::length(b.pos - cam.target) - b.radius; });
    lightList.resize(kMaxLights);
  }
  for (size_t i = 0; i < lightList.size(); ++i) fd.lights[i] = {glm::vec4(lightList[i].pos, lightList[i].radius), glm::vec4(lightList[i].color, 0)};
  fd.envInfo = {float(env.cube.mips - 1), float(lightList.size()), float(shadowSize), s.env.past > 0 ? -std::min(s.env.past, 1.f) : glm::clamp(s.env.slow, 0.f, 1.f)};

  fd.sky = glm::vec4(glm::max(e.skyTint, 0.f), glm::clamp(e.canopy, 0.f, 1.f));
  // Walls far from the picture neither hide nor shade anything in it.
  occluderList = s.occluders;
  const glm::vec2 middle(cam.target.x, cam.target.z);
  const auto apart = [&](const Occluder& o) { return glm::length(o.center - middle) - std::max(o.half.x, o.half.y); };
  std::erase_if(occluderList, [&](const Occluder& o) { return o.height < .3f || apart(o) > 26; });
  if (occluderList.size() > kMaxOccluders) {
    std::nth_element(occluderList.begin(), occluderList.begin() + kMaxOccluders, occluderList.end(), [&](const Occluder& a, const Occluder& b) { return apart(a) < apart(b); });
    occluderList.resize(kMaxOccluders);
  }
  const uint32_t occluders = uint32_t(occluderList.size());
  fd.stage = {glm::max(e.stage, 0.f), float(occluders), 0};
  fd.vision = {s.vision.eye, glm::clamp(s.vision.strength, 0.f, 1.f), 0};
  const size_t lamps = std::min<size_t>(s.vision.lamps.size(), kMaxLamps);
  fd.dark = {glm::clamp(s.vision.dark, 0.f, 1.f), std::max(s.vision.near, .01f), float(lamps), 0};
  fd.lens = {glm::clamp(s.lens.strength, 0.f, 1.f), glm::clamp(s.lens.light, 0.f, 1.f), glm::clamp(s.lens.disturbed, 0.f, 1.f), 0};
  fd.maw = {s.maw.pos, std::max(s.maw.radius, 0.f), glm::clamp(s.maw.amount, 0.f, 1.f)};
  fd.sight = glm::uvec4(0);
  for (uint32_t i = 0; i < occluders; ++i) {
    const Occluder& o = occluderList[i];
    fd.occluders[i] = {{o.center, o.half.x, o.circle ? -1.f : o.half.y}, {facing(o.angle), o.height, o.sight ? 1.f : 0.f}};
    if (o.sight) fd.sight[int(i >> 5)] |= 1u << (i & 31);
  }

  // What the picture shows lies about here; farther off the walls are gone through as ever.
  constexpr float kHalf = 24;
  fd.veil = glm::vec4(glm::mix(middle, s.vision.eye, .5f), fd.vision.z > 0 && fd.sight != glm::uvec4(0) ? kHalf : 0.f, kHalf / float(kVeil) * std::sqrt(2.f));
  for (size_t n = 0; n < lamps; ++n) {
    const Lamp& l = s.vision.lamps[n];
    glm::uvec4 walls(0);
    for (uint32_t i = 0; i < occluders; ++i) {
      const Occluder& o = occluderList[i];
      if (o.sight && glm::distance(o.center, l.pos) < l.length + (o.circle ? o.half.x : glm::length(o.half))) walls[int(i >> 5)] |= 1u << (i & 31);
    }
    fd.lamps[n] = {{l.pos, facing(l.angle)}, {l.length, l.halfAngle, glm::clamp(l.strength, 0.f, 1.f), l.beyond ? 1.f : 0.f}, glm::uvec4(walls.x, walls.y, glm::floatBitsToUint(std::max(l.glow, 0.f)), 0)};
  }

  fd.cover = {.5f / glm::max(e.coverHalf, 1.f), e.lake, e.cover && cover.view ? 1.f : 0.f};
  fd.page = s.page && walls.view ? page : glm::vec4(0);
  fd.air = {std::max(e.mist, 0.f), std::max(e.shafts, 0.f), 0, 0};

  const size_t sounds = std::min<size_t>(s.hearing.sounds.size(), kMaxSounds);
  fd.hearing = {glm::clamp(s.hearing.strength, 0.f, 1.f), float(sounds), s.hearing.pulse, 0};
  for (size_t i = 0; i < sounds; ++i) { const Sound& o = s.hearing.sounds[i]; fd.sounds[i] = {glm::vec4(o.pos, o.size), glm::vec4(o.color, o.seed)}; }

  if (s.scenery) addScenery(s);
  for (size_t i = 0; i < s.instances.size(); ++i) {
    const Instance& in = s.instances[i];
    glm::mat4 at = in.transform;
    if (in.parent >= 0) {  // held by another instance: take the pose of the node it hangs on
      if (size_t(in.parent) >= i || !nodeWorld(s.instances[size_t(in.parent)], in.parentNode, pose, at)) continue;
      at = at * in.transform;
    }
    addInstance(in, at);
  }
  makeBatches(solidItems, true, solidBatches);
  makeBatches(blendItems, false, blendBatches);
  makeBatches(shadowItems, true, shadowBatches);
  if (!stillFresh) makeBatches(stillItems, true, stillBatches), makeBatches(glassItems, true, glassBatches);
  drawn_ = triangles = 0;
  for (const auto* list : {&solidBatches, &blendBatches, &shadowBatches, &stillBatches}) if (list != &stillBatches || !stillFresh)
    for (const Batch& b : *list) { const uint32_t passes = list == &solidBatches ? 2 : 1; drawn_ += passes; triangles += passes * b.count * (b.indices / 3); }
  buildEffects(s);
}
}  // namespace vor
