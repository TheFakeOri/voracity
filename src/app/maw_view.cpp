#include "maw_view.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
namespace vor::maw {
Maw edge(const World& w) {
  if (!w.shrinks()) return {};
  const World::Ring &now = w.safe(), &next = w.safeNext();
  const bool fights = w.phase() == Phase::Fighting;
  return {now.pos, now.radius, next.pos, fights ? next.radius : 0.f, 1, fights && w.closesIn() <= 0 ? 1.f : 0.f};
}

void teeth(FrameScene& s, ModelId fang, glm::vec2 around) {
  constexpr float kApart = 1.15f, kSight = 27, kFirst = -.15f, kLast = 3.4f;        // metres: between two, as far as they are drawn, and where they begin and end behind the edge
  const Maw& now = s.maw;
  if (fang < 0 || now.amount <= 0) return;
  const float off = glm::distance(around, now.pos) - now.radius;
  if (off < -kSight - kLast || off > kSight + kLast) return;
  const float time = s.time;
  const bool gnaws = now.closing > .5f;
  const auto dice = [](int x, int y, uint32_t salt) { uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + salt * 2246822519u; h = (h ^ h >> 13) * 1274126177u; return float((h ^ h >> 16) & 0xffff) / 65535.f; };
  const glm::ivec2 lo(glm::floor((around - kSight) / kApart)), hi(glm::ceil((around + kSight) / kApart));
  for (int y = lo.y; y <= hi.y; ++y) for (int x = lo.x; x <= hi.x; ++x) {
    const glm::vec2 at = (glm::vec2(x, y) + .5f + .38f * (glm::vec2(dice(x, y, 1), dice(x, y, 2)) * 2.f - 1.f)) * kApart, in = now.pos - at;
    const float far = glm::length(in) - now.radius, own = dice(x, y, 3);
    if (far < kFirst || far > kLast || glm::distance(at, around) > kSight) continue;
    const auto smooth = [](float t) { return t * t * (3 - 2 * t); };
    const float up = smooth(saturate((far - kFirst) / .8f)) * (1 - smooth(saturate((far - 1.6f - own) / .8f)));
    if (up <= .02f) continue;
    const float size = glm::mix(.19f, .37f, own * own) * (far < 1.2f ? 1.f : .85f), beat = (gnaws ? .07f : .025f) * std::sin(time * (gnaws ? 5.f : 1.3f) + 6.28f * dice(x, y, 4));
    Instance i;
    i.model = fang;
    const float yaw = std::atan2(in.x, in.y) + .7f * (dice(x, y, 5) - .5f);          // they bend inwards
    i.transform = glm::translate(glm::mat4(1), {at.x, -(1 - up) * 4.7f * size, at.y}) * glm::rotate(glm::mat4(1), yaw, {0, 1, 0}) * glm::rotate(glm::mat4(1), .10f + beat, {1, 0, 0}) * glm::scale(glm::mat4(1), glm::vec3(size * .92f, size, size * .92f));
    i.tint = {2.5f, 2.25f, 1.95f, 1}, i.flash = glm::vec3(.16f, .055f, .02f) * (1.3f - .3f * far);       // pale enough to show in the dark behind the edge
    i.seeThrough = true;
    s.instances.push_back(i);
  }
}
}
