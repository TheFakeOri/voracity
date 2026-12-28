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

namespace {
constexpr float kBorder = 14, kTexels = 8, kReach = 2;
struct Grid { glm::vec2 half, texel; glm::ivec2 size; };
Grid gridOf(const ArenaDef& a) {
  Grid g;
  g.half = a.half + kBorder, g.size = glm::ivec2(glm::ceil(2.f * g.half * kTexels)), g.texel = 2.f * g.half / glm::vec2(g.size);
  return g;
}
// The bytes of Page::walls for the places from `first` up to but without `last`.
std::vector<uint8_t> plan(const ArenaDef& a, const Grid& g, const std::vector<Wall>& walls, glm::ivec2 first, glm::ivec2 last) {
  const glm::ivec2 size = last - first;
  std::vector<glm::vec2> d(size_t(size.x) * size_t(size.y), glm::vec2(kReach));
  const auto at = [&](int x, int y) { return size_t(y - first.y) * size_t(size.x) + size_t(x - first.x); };
  const auto place = [&](int x, int y) { return -g.half + (glm::vec2(x, y) + .5f) * g.texel; };
  for (int y = first.y; y < last.y; ++y) for (int x = first.x; x < last.x; ++x) {     // everything outside is rock
    const glm::vec2 q = place(x, y), in = a.half - glm::abs(q);
    d[at(x, y)].x = std::min(kReach, std::min(in.x, in.y));
  }
  for (const Wall& w : walls) {
    const float s = std::sin(w.angle), c = std::cos(w.angle), r = kReach + (w.circle ? w.half.x : glm::length(w.half));
    const glm::ivec2 lo = glm::max(glm::ivec2(glm::floor((w.center - r + g.half) / g.texel)), first), hi = glm::min(glm::ivec2(glm::ceil((w.center + r + g.half) / g.texel)), last);
    for (int y = lo.y; y < hi.y; ++y) for (int x = lo.x; x < hi.x; ++x) {
      const glm::vec2 q = place(x, y) - w.center;
      float far;
      if (w.circle) far = glm::length(q) - w.half.x;
      else {
        const glm::vec2 o = glm::abs(glm::vec2(q.x * c - q.y * s, q.x * s + q.y * c)) - w.half;
        far = glm::length(glm::max(o, glm::vec2(0))) + std::min(std::max(o.x, o.y), 0.f);
      }
      float& now = d[at(x, y)][w.low ? 1 : 0];
      now = std::min(now, far);
    }
  }
  std::vector<uint8_t> out(d.size() * 4);
  const auto byte = [&](float far) { return uint8_t(std::lround(saturate(far / kReach * .5f + .5f) * 255)); };
  for (size_t i = 0; i < d.size(); ++i) out[4 * i] = byte(d[i].x), out[4 * i + 1] = byte(d[i].y), out[4 * i + 2] = 0, out[4 * i + 3] = 255;
  return out;
}
}

Page page(const ArenaDef& a) {
  const Grid g = gridOf(a);
  Page p;
  p.half = g.half, p.reach = kReach, p.width = g.size.x, p.height = g.size.y;
  p.walls = plan(a, g, a.walls, {0, 0}, g.size);
  p.bays = "arena/page/bays.png", p.rubble = "arena/page/rubble.jpg";
  return p;
}
void redraw(Renderer& r, const ArenaDef& a, const std::vector<Wall>& walls, const Wall& around) {
  const Grid g = gridOf(a);
  const float far = kReach + (around.circle ? around.half.x : glm::length(around.half));
  const glm::ivec2 lo = glm::max(glm::ivec2(glm::floor((around.center - far + g.half) / g.texel)), glm::ivec2(0)), hi = glm::min(glm::ivec2(glm::ceil((around.center + far + g.half) / g.texel)), g.size);
  if (lo.x < hi.x && lo.y < hi.y) r.patchPage(lo, hi - lo, plan(a, g, walls, lo, hi));
}
}
