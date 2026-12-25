// Renders test scenes to PNG and drives a real window. render_probe <asset dir> <probe asset dir> <out dir> [scene ...]
// Exit code 1 on any failure or validation error.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <json.hpp>
#include "renderer.h"
using namespace vor;
namespace {
std::string assets, probe, outDir;
int failures = 0;
int envInt(const char* n, int def) { const char* v = std::getenv(n); return v ? std::atoi(v) : def; }
void check(bool ok, const std::string& what) { if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); } }

struct Rig {
  Renderer r; std::string error; bool ok;
  explicit Rig(GLFWwindow* win = nullptr, int w = envInt("PROBE_W", 960), int h = envInt("PROBE_H", 540)) {
    RendererConfig c; c.window = win; c.width = w; c.height = h; c.validation = envInt("PROBE_VALIDATE", 1) != 0; c.msaa = envInt("PROBE_MSAA", 4); c.shadowSize = envInt("PROBE_SHADOW", 2048); c.vsync = envInt("PROBE_VSYNC", 1) != 0; c.assetDir = assets;
    ok = r.init(c, error);
    check(ok, "init: " + error);
    if (ok) std::printf("device: %s\n", r.deviceName().c_str());
  }
  ~Rig() { check(r.validationErrors() == 0, std::to_string(r.validationErrors()) + " validation errors"); }
  ModelId load(const std::string& path) { const ModelId m = r.loadModel(path, error); check(m >= 0, error); return m; }
  int clip(ModelId m, const std::string& name) { const auto& c = r.info(m).clips; for (size_t i = 0; i < c.size(); ++i) if (c[i].name == name) return int(i); check(false, "no clip " + name); return -1; }
  void shot(const FrameScene& s, const std::string& name) { const auto t0 = std::chrono::steady_clock::now(); check(r.draw(s, error), error); check(r.screenshot(outDir + "/" + name + ".png"), "screenshot " + name);
    std::printf("%s.png (%.2f s)\n", name.c_str(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); }
};
glm::mat4 place(float x, float z, float yaw = 0, float s = 1, float y = 0) { return glm::scale(glm::rotate(glm::translate(glm::mat4(1), {x, y, z}), yaw, {0, 1, 0}), glm::vec3(s)); }
Instance inst(ModelId m, glm::mat4 t) { Instance i; i.model = m; i.transform = t; return i; }
const char* kFighter = "models/placeholder_fighter.glb";

FrameScene arena(Rig& g, float t = .7f) {  // a bit of everything, from the game's camera
  FrameScene s; s.time = t; s.camera.eye = {0, 13, 8}; s.camera.target = {0, 0, .3f};
  const ModelId ground = g.load(probe + "/ground.gltf"), f = g.load(kFighter), feat = g.load(probe + "/features.gltf");
  s.instances.push_back(inst(ground, glm::mat4(1)));
  s.instances.push_back(inst(feat, place(0, -3.6f)));
  Instance a = inst(f, place(-2.2f, .6f, 1.4f)); a.clipA = g.clip(f, "Running_A"); a.timeA = .3f; a.rim = {.1f, .5f, 1.6f}; s.instances.push_back(a);
  Instance b = inst(f, place(2.0f, .4f, -1.4f)); b.clipA = g.clip(f, "1H_Melee_Attack_Slice_Diagonal"); b.timeA = .55f; b.rim = {1.6f, .2f, .1f}; s.instances.push_back(b);
  Instance h = inst(f, place(5.0f, 1.8f, -.6f)); h.clipA = g.clip(f, "Hit_A"); h.timeA = .2f; h.flash = {1.2f, 1.1f, 1.0f}; s.instances.push_back(h);
  Instance k = inst(f, place(-5.2f, 1.8f, .8f)); k.clipA = g.clip(f, "Death_A"); k.timeA = 1.f; k.dissolve = .42f; s.instances.push_back(k);
  s.lights = {{{-4, 1.6f, -1.5f}, 6, {6, 2.4f, .6f}}, {{4.5f, 1.6f, -1}, 6, {.8f, 2.2f, 7}}, {{0, 1.2f, 3.5f}, 4, {.6f, 3, 1}}};
  s.decals = {{DecalShape::Ring, {-2.2f, .6f}, 0, {.75f, .1f}, {.2f, .7f, 2, 1}, 1}, {DecalShape::Ring, {2, .4f}, 0, {.75f, .1f}, {2, .35f, .2f, 1}, .7f},
              {DecalShape::Cone, {2, .4f}, -1.4f, {2.6f, .7f}, {2, .5f, .15f, 1}, .6f}, {DecalShape::Line, {-2.2f, .6f}, 1.9f, {5.5f, .8f}, {.3f, .9f, 2.2f, 1}, .5f},
              {DecalShape::Disc, {-4.6f, 4}, 0, {1.3f, 0}, {2, .3f, .2f, 1}, .55f}, {DecalShape::Arrow, {3, 4}, .9f, {2.8f, .9f}, {.4f, 2, .7f, 1}, 1}};
  Trail slash; slash.color = {3, 1.4f, .5f, 1};
  for (int i = 0; i <= 8; ++i) { const float u = float(i) / 8, an = -2.7f + u * 2.4f; slash.points.push_back({2 + std::sin(an) * 1.6f, .9f, .4f + std::cos(an) * 1.6f, .05f + .3f * u * u}); }
  Trail dash; dash.color = {.3f, 1.2f, 3, .8f}; for (int i = 0; i <= 3; ++i) dash.points.push_back({-4.6f + .75f * float(i), .7f, .2f + .12f * float(i), .12f + .1f * float(i)});
  s.trails = {slash, dash};
  unsigned seed = 7; const auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return float(seed >> 8) / 16777216.f; };
  for (int i = 0; i < 90; ++i) { Particle p; const float an = rnd() * 6.28f, sp = 1 + 4 * rnd(); p.vel = {std::cos(an) * sp, 1 + 3 * rnd(), std::sin(an) * sp}; p.pos = glm::vec3(.6f, .9f, .6f) + p.vel * (.12f + .1f * rnd()); p.size = .02f + .035f * rnd(); p.stretch = .035f; p.color = {4, 1.8f + rnd(), .5f, 1}; s.particles.push_back(p); }
  for (int i = 0; i < 12; ++i) { Particle p; p.pos = {-4 + rnd() * .5f, .1f + rnd() * .9f, -1.5f + rnd() * .5f}; p.size = .25f + .2f * rnd(); p.color = {1.2f, .4f, .1f, .5f}; s.particles.push_back(p); }
  return s;
}
void hud(FrameScene& s, float w, float h, Renderer& r) {
  const auto bar = [&](float x, float y, float bw, float v, glm::vec4 c, const char* name, int align) {
    s.rects.push_back({{x - 3, y - 3}, {bw + 6, 22}, {.02f, .02f, .03f, .75f}, 8}); s.rects.push_back({{x, y}, {bw * v, 16}, c, 5});
    s.texts.push_back({{align ? x + bw : x, y + 20}, 18, {1, 1, 1, 1}, name, align}); };
  bar(24, 20, 260, .72f, {.25f, .7f, 1, 1}, "HERO  72 / 100", 0); bar(w - 284, 20, 260, .4f, {1, .3f, .22f, 1}, "RIVAL  40 / 100", 2);
  const char* keys[] = {"LMB", "Q", "SPACE"}; const float cd[] = {-1, .65f, .25f};
  for (int i = 0; i < 4; ++i) {
    const float x = w * .5f - 150 + 76 * float(i), y = h - 88;
    s.rects.push_back({{x, y}, {64, 64}, {.07f, .08f, .11f, .88f}, 12}); s.rects.push_back({{x + 12, y + 12}, {40, 40}, {.95f, .93f, .85f, 1}, 0, -1, i});
    if (i < 3) { if (cd[i] >= 0) s.rects.push_back({{x, y}, {64, 64}, {0, 0, 0, .62f}, 12, cd[i]}); s.texts.push_back({{x + 32, y + 65}, 13, {.85f, .87f, .92f, 1}, keys[i], 1}); }
  }
  s.texts.push_back({{w * .5f, 14}, 34, {1, 1, 1, 1}, "2 : 1", 1}); s.texts.push_back({{w * .5f, h * .2f}, 60, {1, .85f, .35f, 1}, "ROUND WON", 1});
  const std::string para = "Quick fox, AVATAR To. {}[]() 0123456789 !?%&@#\nsecond line";
  const glm::vec2 sz = r.textSize(para, 14); s.rects.push_back({{20, h - 24 - sz.y}, sz, {0, 0, 0, .5f}, 0}); s.texts.push_back({{20, h - 24 - sz.y}, 14, {1, 1, 1, 1}, para, 0});
  s.rects.push_back({{w - 90, h - 90}, {70, 70}, {.2f, .8f, .4f, 1}, 35, .4f}); s.rects.push_back({{w - 180, h - 90}, {70, 70}, {.2f, .4f, .9f, 1}, 35});
}

void sceneArena() { Rig g; if (!g.ok) return; FrameScene s = arena(g); hud(s, float(envInt("PROBE_W", 960)), float(envInt("PROBE_H", 540)), g.r); g.shot(s, "arena"); s.env.hurt = 1; s.texts.clear(); s.rects.clear(); g.shot(s, "hurt"); }
void sceneAnim() {  // clips side by side, then blends; near enough to judge joints
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), f = g.load(kFighter);
  FrameScene s; s.camera.eye = {0, 4.5f, 11}; s.camera.target = {0, .8f, 0}; s.camera.fovY = .5f; s.env.sunDir = {-.4f, -1, -.6f};
  s.instances.push_back(inst(ground, glm::mat4(1)));
  const char* names[] = {"", "Idle", "Running_A", "1H_Melee_Attack_Chop", "Spellcast_Shoot", "Dodge_Forward", "Death_A"};
  for (int i = 0; i < 7; ++i) { Instance a = inst(f, place((float(i) - 3) * 1.5f, -1.3f, .35f)); if (i) { a.clipA = g.clip(f, names[i]); a.timeA = g.r.info(f).clips[size_t(a.clipA)].duration * .45f; } s.instances.push_back(a); }
  for (int i = 0; i < 7; ++i) { Instance a = inst(f, place((float(i) - 3) * 1.5f, 1.4f, .35f)); a.clipA = g.clip(f, "Idle"); a.clipB = g.clip(f, i < 5 ? "Running_A" : "Death_A"); a.timeA = .2f; a.timeB = i < 5 ? .3f : 1.2f; a.blend = i < 5 ? float(i) / 4 : float(i - 4) / 3; s.instances.push_back(a); }
  g.shot(s, "anim");
}
void sceneTube() {
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), t = g.load(probe + "/tube.gltf");
  const auto& in = g.r.info(t); std::printf("tube bounds %.2f %.2f %.2f .. %.2f %.2f %.2f, clip length %.2f\n", in.boundsMin.x, in.boundsMin.y, in.boundsMin.z, in.boundsMax.x, in.boundsMax.y, in.boundsMax.z, in.clips[0].duration);
  check(std::fabs(in.boundsMax.y - 2) < .01f && std::fabs(in.boundsMin.x + .2f) < .01f && std::fabs(in.clips[0].duration - 2) < 1e-4f, "tube bounds");
  FrameScene s; s.camera.eye = {0, 3, 11}; s.camera.target = {0, 1, 0}; s.camera.fovY = .5f; s.instances.push_back(inst(ground, glm::mat4(1)));
  const float x0 = -4.5f; struct { int clip; float time; } v[] = {{-1, 0}, {0, .5f}, {0, 1}, {1, .5f}, {1, 1.5f}, {2, .5f}, {2, 1.1f}};
  for (int i = 0; i < 7; ++i) { Instance a = inst(t, place(x0 + 1.5f * float(i), 0)); a.clipA = v[i].clip; a.timeA = v[i].time; s.instances.push_back(a); }
  g.shot(s, "tube");
}
void sceneMaterials() {
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), sp = g.load(probe + "/spheres.gltf"), feat = g.load(probe + "/features.gltf"), f = g.load(kFighter);
  FrameScene s; s.camera.eye = {0, 4.2f, 9}; s.camera.target = {0, .3f, 0}; s.camera.fovY = .55f; s.instances = {inst(ground, glm::mat4(1)), inst(sp, place(0, .9f)), inst(feat, place(-.6f, -1.6f))};
  Instance ghost = inst(f, place(4.2f, 1.2f)); ghost.tint = {.6f, .9f, 1, .4f}; s.instances.push_back(ghost);
  Instance mirror = inst(f, glm::scale(place(-4.2f, 1.2f), {-1, 1, 1})); mirror.tint = {1, .6f, .6f, 1}; s.instances.push_back(mirror);
  g.shot(s, "materials");
  s.camera.eye = {0, 3, 6}; s.camera.target = {0, .9f, 0}; s.camera.fovY = .5f; s.instances.resize(1);  // mirrored copies must be lit and culled like the originals
  s.instances.push_back(inst(f, place(-1.6f, 0))); s.instances.push_back(inst(f, glm::scale(place(1.6f, 0), {-1, 1, 1}))); s.instances.push_back(inst(sp, place(-1.2f, 1.4f, 0, .5f))); s.instances.push_back(inst(sp, glm::scale(place(1.2f, 1.4f, 0, .5f), {-1, 1, 1})));
  s.env.sunDir = {0, -1, -.6f};
  for (int i = 0; i < 4; ++i) s.rects.push_back({{20 + 120 * float(i), 20}, {100, 100}, {1, 1, 1, 1}, 0, -1, i});
  g.shot(s, "mirror");
}
void sceneDecals() {
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), f = g.load(kFighter);
  FrameScene s; s.camera.eye = {0, 14, 7}; s.camera.target = {0, 0, .2f}; s.instances.push_back(inst(ground, glm::mat4(1)));
  const float fills[] = {0, .35f, .7f, 1};
  for (int c = 0; c < 4; ++c) for (int r = 0; r < 5; ++r) {
    const glm::vec2 p(-6 + 4 * float(c), -4 + 2 * float(r)); const float an = 1.57f; Decal d; d.shape = DecalShape(r); d.fill = fills[c]; d.angle = an; d.pos = p; d.color = {r % 2 ? .3f : 2.f, .8f, r % 2 ? 2.f : .3f, 1};
    d.size = r == 0 ? glm::vec2(.9f, 0) : r == 1 ? glm::vec2(.9f, .16f) : r == 2 ? glm::vec2(1.8f, .55f) : r == 3 ? glm::vec2(2.4f, .7f) : glm::vec2(2.4f, .9f); s.decals.push_back(d); }
  s.instances.push_back(inst(f, place(-2, -4))); s.instances.push_back(inst(f, place(2.6f, 0, .5f)));
  g.shot(s, "decals");
}
void sceneDissolve() {
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), f = g.load(kFighter);
  FrameScene s; s.camera.eye = {0, 6, 9}; s.camera.target = {0, .6f, 0}; s.camera.fovY = .42f; s.instances.push_back(inst(ground, glm::mat4(1)));
  for (int i = 0; i < 6; ++i) { Instance a = inst(f, place(-4 + 1.6f * float(i), 0)); a.clipA = g.clip(f, "Idle"); a.dissolve = .19f * float(i); if (i > 2) a.rim = {.2f, .6f, 2}; s.instances.push_back(a); }
  g.shot(s, "dissolve");
}
void sceneSkin() {  // plain silhouette for tools/check_skinning.py: white figure, no ground, no post effects
  Rig g(nullptr, 512, 512); if (!g.ok) return; const ModelId f = g.load(kFighter);
  struct { const char *a, *b; float ta, tb, blend; } v[] = {{"Running_A", "", .3f, 0, 0}, {"1H_Melee_Attack_Slice_Diagonal", "", .55f, 0, 0}, {"Death_A", "", 1, 0, 0}, {"Idle", "Dodge_Forward", .4f, .25f, .35f}, {"", "", 0, 0, 0}};
  int n = 0;
  for (const auto& c : v) {
    FrameScene s; s.camera.eye = {2, 3, 4}; s.camera.target = {0, .9f, 0}; s.camera.fovY = .75f; s.env.fogColor = {0, 0, 0}; s.env.fogDensity = 0; s.env.vignette = 0;
    Instance a = inst(f, place(.1f, 0, .5f)); a.clipA = *c.a ? g.clip(f, c.a) : -1; a.clipB = *c.b ? g.clip(f, c.b) : -1; a.timeA = c.ta; a.timeB = c.tb; a.blend = c.blend; a.flash = {.8f, .8f, .8f}; s.instances = {a};
    s.env.sunDir = {0, 1, 0};
    g.shot(s, "skin" + std::to_string(n++));
  }
}
void sceneCrowd() {  // many copies: checks instancing and buffer growth
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf"), sp = g.load(probe + "/spheres.gltf"), f = g.load(kFighter);
  FrameScene s; s.camera.eye = {0, 16, 12}; g.r.draw(s, g.error); s.instances.push_back(inst(ground, glm::mat4(1)));
  for (int x = -4; x <= 4; ++x) for (int z = -4; z <= 4; ++z) s.instances.push_back(inst(sp, place(float(x) * 3, float(z) * 2.4f, float(x + z), .4f)));
  for (int i = 0; i < 24; ++i) { Instance a = inst(f, place(-8 + float(i % 12) * 1.45f, i < 12 ? 1.2f : -3.6f, float(i), .8f)); a.clipA = i; a.timeA = .3f; s.instances.push_back(a); }
  for (int i = 0; i < 48; ++i) s.lights.push_back({{std::sin(float(i)) * 9, 1, std::cos(float(i) * 2.1f) * 6}, 3, {float(i % 3 == 0) * 4, float(i % 3 == 1) * 3, float(i % 3 == 2) * 5}});
  g.shot(s, "crowd");
}
void sceneAssets() {  // whatever real assets exist
  namespace fs = std::filesystem;
  Rig g; if (!g.ok) return; std::string e;
  FrameScene s; s.camera.eye = {0, 9, 9}; s.camera.target = {0, .6f, 0}; s.camera.fovY = .45f; s.instances.push_back(inst(g.load(probe + "/ground.gltf"), glm::mat4(1)));
  if (fs::exists(assets + "/env")) for (const auto& f : fs::directory_iterator(assets + "/env")) if (f.path().extension() == ".hdr") { check(g.r.loadEnvironment("env/" + f.path().filename().string(), e), e); std::printf("environment %s\n", f.path().filename().string().c_str()); break; }
  std::vector<std::string> list;
  for (const auto& f : fs::recursive_directory_iterator(assets + "/models")) if (f.path().extension() == ".glb") list.push_back(fs::relative(f.path(), assets).generic_string());
  std::sort(list.begin(), list.end());
  std::vector<FrameScene> pages; FrameScene page = s; int n = 0;
  for (const auto& m : list) {
    const auto t0 = std::chrono::steady_clock::now(); const ModelId id = g.load(m); if (id < 0) continue; const auto& in = g.r.info(id); const glm::vec3 d = in.boundsMax - in.boundsMin;
    std::printf("%s  size %.2f %.2f %.2f  min y %.2f  %zu clips  %.2f s\n", m.c_str(), d.x, d.y, d.z, in.boundsMin.y, in.clips.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    const float k = 1.5f / std::max(d.x, std::max(d.y, d.z)); const int c = n % 10; const glm::vec3 mid = (in.boundsMin + in.boundsMax) * .5f;
    Instance a = inst(id, place((float(c % 5) - 2) * 2, c < 5 ? -1.4f : 1.6f, .5f, k) * glm::translate(glm::mat4(1), {-mid.x, -in.boundsMin.y, -mid.z})); a.clipA = in.clips.empty() ? -1 : 0; a.timeA = .4f; page.instances.push_back(a);
    if (++n % 10 == 0) { pages.push_back(page); page = s; }
  }
  if (n % 10) pages.push_back(page);
  for (size_t i = 0; i < pages.size(); ++i) g.shot(pages[i], "assets" + std::to_string(i));
}
void sceneHeroes() {  // every clip of the real characters, half way through
  Rig g; if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf");
  for (const char* name : {"hero", "rival"}) {
    if (!std::filesystem::exists(assets + "/models/" + name + ".glb")) continue;
    const ModelId m = g.load(std::string("models/") + name + ".glb"); if (m < 0) continue; const auto& in = g.r.info(m);
    FrameScene s; s.camera.eye = {0, 4.2f, 8}; s.camera.target = {0, .9f, 0}; s.camera.fovY = .5f; s.instances.push_back(inst(ground, glm::mat4(1)));
    const int n = std::min(int(in.clips.size()), 10);
    for (int i = -1; i < n; ++i) { Instance a = inst(m, place((float((i + 1) % 6) - 2.5f) * 1.7f, i < 5 ? -.8f : 2.2f, .3f)); a.clipA = i; if (i >= 0) { a.timeA = in.clips[size_t(i)].duration * .45f; std::printf("  %s %.2f s\n", in.clips[size_t(i)].name.c_str(), in.clips[size_t(i)].duration); } s.instances.push_back(a); }
    g.shot(s, name);
    s.instances.resize(1); s.camera.eye = {1.2f, 2.2f, 3.4f}; s.camera.target = {0, 1.05f, 0}; Instance a = inst(m, place(0, 0, .2f)); a.clipA = in.clips.empty() ? -1 : 0; s.instances.push_back(a); g.shot(s, std::string(name) + "_close");
  }
}
void sceneBump() {  // straight down on normal-mapped tiles with light from +x, then from +z: the lit bevel must face the light
  Rig g(nullptr, 512, 512); if (!g.ok) return; const ModelId ground = g.load(probe + "/ground.gltf");
  FrameScene s; s.camera.eye = {0, 8, .001f}; s.camera.target = {0, 0, 0}; s.camera.fovY = .5f; s.env.iblIntensity = .05f; s.env.vignette = 0; s.instances.push_back(inst(ground, glm::mat4(1)));
  s.env.sunDir = {-1, -1, 0}; g.shot(s, "bump_x"); s.env.sunDir = {0, -1, -1}; g.shot(s, "bump_z");
}
void sceneSpeed() {  // CPU cost of a full arena, and buffers that must stop growing
  Rig g; if (!g.ok) return; const ModelId sp = g.load(probe + "/spheres.gltf"), f = g.load(kFighter); FrameScene s = arena(g);
  for (int i = 0; i < 100; ++i) s.instances.push_back(inst(sp, place(float(i % 10) * 2 - 9, float(i / 10) * 1.6f - 8, float(i), .4f)));
  for (int i = 0; i < 2; ++i) { Instance a = inst(f, place(float(i), 3)); a.clipA = 1; a.clipB = 2; a.blend = .5f; s.instances.push_back(a); }
  const auto t0 = std::chrono::steady_clock::now(); const int n = 20;
  for (int i = 0; i < n; ++i) { s.time += .016f; check(g.r.draw(s, g.error), g.error); }
  std::printf("%d frames, %.1f ms each including software rasterising\n", n, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n);
}
void sceneRuins() {  // the real arena from the game's camera
  std::ifstream in(assets + "/arena/ruins.json"); if (!in) return; const auto j = nlohmann::json::parse(in, nullptr, false); if (j.is_discarded()) { check(false, "ruins.json"); return; }
  Rig g; if (!g.ok) return; FrameScene s; const auto t0 = std::chrono::steady_clock::now(); check(g.r.loadEnvironment(j.value("environment", ""), g.error), g.error);
  const auto v3 = [](const nlohmann::json& a) { return glm::vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()); };
  for (const auto& p : j["props"]) { const ModelId m = g.load(p["model"].get<std::string>()); glm::vec3 k(1); if (p.contains("scale")) k = p["scale"].is_array() ? v3(p["scale"]) : glm::vec3(p["scale"].get<float>());
    s.instances.push_back(inst(m, glm::scale(glm::rotate(glm::translate(glm::mat4(1), v3(p["pos"])), glm::radians(p.value("yaw", 0.f)), {0, 1, 0}), k))); }
  for (const auto& l : j["lights"]) s.lights.push_back({v3(l["pos"]), l["radius"].get<float>(), v3(l["color"])});
  std::printf("%zu props loaded in %.1f s\n", s.instances.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
  const std::string name = std::filesystem::exists(assets + "/models/hero.glb") ? "models/hero.glb" : kFighter; const ModelId f = g.load(name);
  Instance a = inst(f, place(-1.6f, 1, 1.4f)); a.clipA = g.r.info(f).clips.empty() ? -1 : 0; a.timeA = .25f; a.rim = {.1f, .4f, 1.2f}; s.instances.push_back(a); a.transform = place(1.8f, .6f, -1.5f); a.rim = {1.3f, .2f, .1f}; a.timeA = .1f; s.instances.push_back(a);
  s.decals = {{DecalShape::Ring, {-1.6f, 1}, 0, {.6f, .07f}, {.2f, .7f, 2, 1}, 1}, {DecalShape::Ring, {1.8f, .6f}, 0, {.6f, .07f}, {2, .35f, .2f, 1}, 1}, {DecalShape::Disc, {6, 2.5f}, 0, {1.8f, 0}, {2, .3f, .2f, 1}, .6f}, {DecalShape::Line, {-1.6f, 1}, 2.2f, {5, .8f}, {.3f, .9f, 2.2f, 1}, 1}};
  s.camera.eye = {0, 16, 9.5f}; s.camera.target = {0, 0, .5f}; g.shot(s, "ruins");
  s.camera.eye = {-6, 10, 2}; s.camera.target = {-6, 0, -4}; g.shot(s, "ruins_corner");
  s.camera.eye = {3, 3, 6.5f}; s.camera.target = {0, 1, 0}; s.camera.fovY = .7f; g.shot(s, "ruins_low");
  s.env.iblIntensity = .4f; g.shot(s, "ruins_low_sun");
  s.camera = Camera{}; s.camera.eye = {0, 9, 5.5f}; s.camera.target = {0, 0, .5f}; s.decals.clear(); g.shot(s, "ruins_sun"); for (auto& i : s.instances) i.castShadow = false; g.shot(s, "ruins_noshadow");
}
void sceneErrors() {
  Rig g; if (!g.ok) return; std::string e; const std::string junk = outDir + "/junk.glb"; std::ofstream(junk) << "glTF nonsense";
  check(g.r.loadModel("models/none.glb", e) == -1 && !e.empty(), "missing model"); std::printf("%s\n", e.c_str());
  check(g.r.loadModel(std::filesystem::absolute(junk).string(), e) == -1, "junk model"); std::printf("%s\n", e.c_str());
  check(!g.r.loadEnvironment("env/none.hdr", e), "missing sky"); std::printf("%s\n", e.c_str());
  FrameScene s; Instance bad; bad.model = 99; s.instances = {bad}; bad.model = -1; s.instances.push_back(bad); s.trails.push_back({}); s.texts.push_back({{5, 5}, 0, {1, 1, 1, 1}, "x"}); s.decals.push_back({}); s.lights.push_back({{0, 0, 0}, 0});
  Instance odd = inst(g.load(kFighter), glm::mat4(1)); odd.clipA = 9999; odd.clipB = 3; odd.timeA = NAN; odd.blend = NAN; s.instances.push_back(odd);
  check(g.r.draw(s, e), "odd scene"); g.r.resize(0, 0); check(g.r.draw(s, e), "draw at 0x0"); g.r.resize(200, 120); g.shot(s, "small"); g.r.resize(1, 1); check(g.r.draw(s, e), "draw at 1x1"); g.r.resize(333, 517); g.shot(s, "tall");
  Renderer never; check(!never.draw(s, e) && never.loadModel("x", e) == -1 && !never.screenshot("x"), "use before init");
}
void sceneWindow() {  // needs a display
  if (!glfwInit()) { check(false, "glfwInit"); return; }
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  GLFWwindow* w = glfwCreateWindow(480, 300, "render_probe", nullptr, nullptr); check(w, "window");
  for (int round = 0; round < 2 && w; ++round) {
    Rig g(w, 480, 300); if (!g.ok) break; FrameScene s = arena(g); g.r.textSize("x", 1);
    const glm::ivec2 sizes[] = {{480, 300}, {640, 360}, {200, 150}, {520, 180}, {0, 0}, {400, 300}}; int frames = 0;
    for (const auto& z : sizes) {
      if (z.x) glfwSetWindowSize(w, z.x, z.y); else glfwIconifyWindow(w);
      for (int i = 0; i < 6; ++i) { glfwPollEvents(); int fw, fh; glfwGetFramebufferSize(w, &fw, &fh); if (i != 1) g.r.resize(z.x ? fw : 0, z.x ? fh : 0); s.time += .016f; check(g.r.draw(s, g.error), g.error); ++frames; }
      if (!z.x) glfwRestoreWindow(w);
    }
    std::printf("window round %d: %d frames\n", round, frames); if (round) check(g.r.screenshot(outDir + "/window.png"), "window screenshot");
  }
  if (w) glfwDestroyWindow(w);
  glfwTerminate();
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "usage: render_probe <asset dir> <probe asset dir> <out dir> [scene ...]\n"); return 2; }
  assets = argv[1]; probe = std::filesystem::absolute(argv[2]).string(); outDir = argv[3]; std::filesystem::create_directories(outDir);
  const std::pair<const char*, void (*)()> all[] = {{"arena", sceneArena}, {"anim", sceneAnim}, {"tube", sceneTube}, {"materials", sceneMaterials}, {"decals", sceneDecals}, {"dissolve", sceneDissolve}, {"skin", sceneSkin}, {"crowd", sceneCrowd}, {"assets", sceneAssets}, {"heroes", sceneHeroes}, {"ruins", sceneRuins}, {"bump", sceneBump}, {"speed", sceneSpeed}, {"errors", sceneErrors}, {"window", sceneWindow}};
  for (const auto& s : all) { bool run = argc == 4; for (int i = 4; i < argc; ++i) run |= !std::strcmp(argv[i], s.first); if (run) { std::printf("== %s\n", s.first); std::fflush(stdout); s.second(); } }
  std::printf(failures ? "%d failure(s)\n" : "all good\n", failures);
  return failures ? 1 : 0;
}
