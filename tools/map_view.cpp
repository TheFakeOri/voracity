// Pictures of the arena without starting the game: map_view <asset dir> <out dir> [WIDTHxHEIGHT] NAME,X,Z[,DISTANCE[,PITCH[,YAW]]] ...
// Environment: QUALITY=low|medium|high; BENCH=n draws every picture n more times with the camera on the move, tells how long the parts took and
// saves the last one as NAME_moved; ADAPTIVE lets the resolution fall meanwhile; VALIDATE checks the use of Vulkan.
// The camera looks at X,Z as in the game; two fighters stand there. A name that starts with "free" shows no fighters and no fog of war.
// SAFE=X,Z,RADIUS[,X,Z,RADIUS] shows the edge of the safe area there, and the one it closes to.
// A name that starts with "eyes" looks out of the head of somebody who stands at X,Z: PITCH down and YAW in degrees, DISTANCE doesn't matter.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include "app/look.h"
#include "app/maw_view.h"
#include "render/renderer.h"
#include "sim/sim.h"
using namespace vor;

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "usage: map_view <asset dir> <out dir> [WIDTHxHEIGHT] NAME,X,Z[,DISTANCE[,PITCH[,YAW]]] ...\n"); return 2; }
  const std::string assets = argv[1], out = argv[2];
  std::string error;
  ArenaDef a;
  const char* file = std::getenv("ARENA");
  if (!loadArena(assets + "/arena/" + (file ? file : "knellwater") + ".json", a, error)) { std::printf("%s\n", error.c_str()); return 1; }
  RendererConfig c;
  c.width = 1600; c.height = 900; c.assetDir = assets; c.shadowSize = 4096;
  if (const char* q = std::getenv("QUALITY")) c.quality = std::string(q) == "low" ? Quality::Low : std::string(q) == "medium" ? Quality::Medium : Quality::High;
  const int bench = std::getenv("BENCH") ? std::atoi(std::getenv("BENCH")) : 0;
  c.validation = std::getenv("VALIDATE") != nullptr; c.adaptive = std::getenv("ADAPTIVE") != nullptr;
  int first = 3;
  if (std::sscanf(argv[3], "%dx%d", &c.width, &c.height) == 2) ++first;
  Renderer r;
  if (!r.init(c, error)) { std::printf("%s\n", error.c_str()); return 1; }
  const auto t0 = std::chrono::steady_clock::now();
  const auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  FrameScene base;
  std::map<std::string, ModelId> loaded;
  for (const PropDef& p : a.props) {
    const auto [it, fresh] = loaded.try_emplace(p.model, -1);
    if (fresh && (it->second = r.loadModel(p.model, error)) < 0) std::printf("%s\n", error.c_str());
    Instance i;
    i.model = it->second; i.castShadow = p.shadow; i.seeThrough = p.thin; i.still = true; i.reach = p.reach;
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), p.pos), p.yaw, glm::vec3(0, 1, 0)), p.scale);
    base.instances.push_back(i);
  }
  r.setScenery(base.instances);
  const size_t placed = base.instances.size();
  base.instances.clear(), base.scenery = true;
  const bool covered = !a.look.cover.empty() && r.loadCover(a.look.cover, error);
  if (!covered || !r.loadEnvironment(a.environment, error)) std::printf("%s\n", error.c_str());
  base.env = placeLight(a, covered);
  for (const LightDef& l : a.lights) base.lights.push_back({l.pos, l.radius, l.color});
  for (const LightDef& l : a.lights) if (isFire(l)) { Particle q; q.pos = l.pos - glm::vec3(0, .42f, 0); q.size = .40f; q.picture = kFlame; q.angle = l.pos.x; base.particles.push_back(q); }
  for (const Wall& w : a.walls) base.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall()});
  const ModelId fighter = r.loadModel("models/hero.glb", error);
  std::printf("%zu models, %zu props in %.1f s\n", loaded.size(), placed, since());
  for (int n = first; n < argc; ++n) {
    char name[64] = "";
    float x = 0, z = 0, far = 19.5f, pitch = 60, yaw = 0;
    if (std::sscanf(argv[n], "%63[^,],%f,%f,%f,%f,%f", name, &x, &z, &far, &pitch, &yaw) < 3) continue;
    FrameScene s = base;
    s.time = 3;
    const float p = glm::radians(pitch), y = glm::radians(yaw);
    s.camera.target = {x, .4f, z};
    s.camera.eye = s.camera.target + glm::vec3(std::sin(y) * std::cos(p), std::sin(p), std::cos(y) * std::cos(p)) * far;
    s.camera.nearZ = 1, s.camera.farZ = std::max(120.f, far * 2.2f);
    if (far > 40) s.env.fogDensity *= 40 / far;           // as the game does it
    if (std::string(name).rfind("eyes", 0) == 0) {
      s.camera.eye = {x, 1.62f, z}, s.camera.target = s.camera.eye + glm::vec3(std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p));
      s.sceneryThins = false;
      s.camera.fovY = .95f, s.camera.nearZ = .05f, s.camera.farZ = 170;
    } else if (std::string(name).rfind("free", 0) != 0) {
      s.vision = {{x, z}, 1};
      Instance f;
      f.model = fighter; f.clipA = r.info(fighter).clips.empty() ? -1 : 0; f.rim = {.05f, .1f, .16f};
      f.transform = glm::rotate(glm::translate(glm::mat4(1), {x, 0, z}), 1.f, {0, 1, 0});
      s.instances.push_back(f);
      s.decals.push_back({DecalShape::Ring, {x, z}, 0, {.68f, .07f}, {.1f, .45f, .75f, .9f}, 1});
    }
    if (const char* safe = std::getenv("SAFE")) {
      Maw& m = s.maw;
      if (std::sscanf(safe, "%f,%f,%f,%f,%f,%f", &m.pos.x, &m.pos.y, &m.radius, &m.next.x, &m.next.y, &m.nextRadius) >= 3) m.amount = m.closing = 1;
      maw::teeth(s, r.loadModel("models/menu/fang.glb", error), {s.camera.target.x, s.camera.target.z});
    }
    if (!r.draw(s, error) || !r.screenshot(out + "/" + name + ".png")) { std::printf("%s: %s\n", name, error.c_str()); return 1; }
    std::printf("%s.png (%.1f s)\n", name, since());
    std::vector<double> took;
    for (int i = 1; i <= bench; ++i) {
      const double begun = since();
      s.time += 1 / 60.f;
      const glm::vec3 step(5 / 60.f, 0, 0);
      s.camera.target += step; s.camera.eye += step; s.vision.eye += glm::vec2(step.x, 0);
      if (s.instances.size() > base.instances.size()) s.instances.back().transform[3] += glm::vec4(step, 0);
      if (!r.draw(s, error)) { std::printf("%s\n", error.c_str()); return 1; }
      took.push_back((since() - begun) * 1000);
    }
    std::sort(took.begin(), took.end());
    if (bench) std::printf("%.1f ms per picture\n%s\n", took[took.size() / 2], r.report().c_str()), r.screenshot(out + "/" + name + "_moved.png");
  }
  return r.validationErrors() ? 1 : 0;
}
