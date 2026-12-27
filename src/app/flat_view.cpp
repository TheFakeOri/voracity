#include "flat_view.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
namespace vor::flat {
namespace {
constexpr float kBelly = .95f, kSize = .8f;    // this height of a body lies on the spot where it stands; they are drawn a little smaller, so that they fill about the circle that can be hit
constexpr float kLift = 3;                     // above the page, or the things behind it would show through
}
glm::vec3 laid(glm::vec3 p) { return {p.x, kLift, p.z - kSize * (p.y - kBelly) * saturate(p.y / .5f)}; }

void lay(FrameScene& s) {
  for (Instance& i : s.instances) {
    i.seeThrough = i.castShadow = false;
    if (i.parent >= 0) continue;               // goes with whoever holds it
    const glm::vec3 at(i.transform[3]);
    const glm::mat4 turn = i.fromAbove ? glm::mat4(1) : glm::scale(glm::rotate(glm::mat4(1), -kPi / 2, glm::vec3(1, 0, 0)), glm::vec3(kSize));
    const glm::vec3 to = i.fromAbove ? laid(at) - glm::vec3(0, 1, 0) : glm::vec3(at.x, kLift, at.z - kSize * (at.y - kBelly));
    i.transform = glm::translate(glm::mat4(1), to) * turn * glm::translate(glm::mat4(1), -at) * i.transform;
  }
  const auto turned = [](glm::vec3 v) { return glm::vec3(v.x, 0, v.z - kSize * v.y); };
  for (Particle& p : s.particles) p.pos = laid(p.pos) + glm::vec3(0, 1.5f, 0), p.vel = turned(p.vel);
  for (Trail& t : s.trails) {
    for (glm::vec4& p : t.points) p = glm::vec4(laid(glm::vec3(p)) + glm::vec3(0, 1.4f, 0), p.w);
    t.centre = laid(t.centre) + glm::vec3(0, 1.4f, 0);
  }
  for (Energy& e : s.energies) e.pos = laid(e.pos), e.view = -1;
  for (PointLight& l : s.lights) l.pos = laid(l.pos) + glm::vec3(0, 1.2f, 0);
  s.page = true, s.scenery = false;
  Environment& e = s.env;
  e.sunDir = glm::normalize(glm::vec3(.35f, -.60f, .72f));                   // from the top of the picture, a little towards the page
  const float bright = std::max({e.sunColor.r, e.sunColor.g, e.sunColor.b, 1e-3f});
  e.sunColor *= 1.2f / bright, e.iblIntensity *= .6f;
  e.fogDensity = e.mist = e.shafts = e.canopy = 0, e.cover = false, e.stage = {0, 0}, e.lake = -1e3f;
}

Page page(const ArenaDef& a) {
  constexpr float kBorder = 14, kTexels = 8;
  Page p;
  p.half = a.half + kBorder, p.reach = 2;
  p.width = int(std::ceil(2 * p.half.x * kTexels)), p.height = int(std::ceil(2 * p.half.y * kTexels));
  const glm::vec2 texel(2 * p.half.x / float(p.width), 2 * p.half.y / float(p.height));
  std::vector<glm::vec2> d(size_t(p.width) * size_t(p.height), glm::vec2(p.reach));
  const auto place = [&](int x, int y) { return -p.half + (glm::vec2(x, y) + .5f) * texel; };
  for (int y = 0; y < p.height; ++y) for (int x = 0; x < p.width; ++x) {     // everything outside is rock
    const glm::vec2 q = place(x, y), in = a.half - glm::abs(q);
    d[size_t(y) * size_t(p.width) + size_t(x)].x = std::min(p.reach, std::min(in.x, in.y));
  }
  for (const Wall& w : a.walls) {
    const float s = std::sin(w.angle), c = std::cos(w.angle), r = p.reach + (w.circle ? w.half.x : glm::length(w.half));
    const glm::ivec2 lo = glm::max(glm::ivec2(glm::floor((w.center - r + p.half) / texel)), glm::ivec2(0)), hi = glm::min(glm::ivec2(glm::ceil((w.center + r + p.half) / texel)), glm::ivec2(p.width, p.height));
    for (int y = lo.y; y < hi.y; ++y) for (int x = lo.x; x < hi.x; ++x) {
      const glm::vec2 q = place(x, y) - w.center;
      float far;
      if (w.circle) far = glm::length(q) - w.half.x;
      else {
        const glm::vec2 o = glm::abs(glm::vec2(q.x * c - q.y * s, q.x * s + q.y * c)) - w.half;
        far = glm::length(glm::max(o, glm::vec2(0))) + std::min(std::max(o.x, o.y), 0.f);
      }
      float& now = d[size_t(y) * size_t(p.width) + size_t(x)][w.low ? 1 : 0];
      now = std::min(now, far);
    }
  }
  p.walls.resize(d.size() * 4);
  const auto byte = [&](float far) { return uint8_t(std::lround(saturate(far / p.reach * .5f + .5f) * 255)); };
  for (size_t i = 0; i < d.size(); ++i) p.walls[4 * i] = byte(d[i].x), p.walls[4 * i + 1] = byte(d[i].y), p.walls[4 * i + 2] = 0, p.walls[4 * i + 3] = 255;
  p.bays = "arena/page/bays.png", p.rubble = "arena/page/rubble.jpg";
  return p;
}
}
