#include "midges.h"
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor {
namespace {
constexpr size_t kMost = 340;
constexpr float kAppears = .35f, kGoes = 1.1f;      // those that nobody wants any more drop out of the air and lie there for a moment
float hashed(float n) { return glm::fract(std::sin(n * 78.233f) * 43758.5453f); }
}

void Midges::scatter(glm::vec3 from, float reach, float speed) {
  for (One& m : all_) {
    const glm::vec3 way = m.pos - from;
    const float far = glm::length(way);
    if (far > reach) continue;
    m.vel = (far > .01f ? way / far : glm::vec3(0, 1, 0)) * speed * (1.2f - .6f * far / reach) + glm::vec3(hashed(m.seed) - .5f, .5f * hashed(m.seed + 1), hashed(m.seed + 2) - .5f) * speed * .8f;
    m.dazed = .18f + .30f * hashed(m.seed + 3);
  }
}

void Midges::update(const std::vector<Hive>& hives, float share, float dt) {
  if (dt <= 0) return;
  time_ += dt;
  all_.reserve(kMost);                           // `spare` points into it
  const auto hive = [&](int id) { for (const Hive& h : hives) if (h.id == id) return &h; return static_cast<const Hive*>(nullptr); };
  // Who has too many sends them to the closest one who has too few, so a change of mind is seen as a stream from one body to the next.
  std::vector<int> has(hives.size(), 0), wants(hives.size());
  for (size_t i = 0; i < hives.size(); ++i) wants[i] = int(std::ceil(float(hives[i].count) * share));
  std::vector<One*> spare;
  for (One& m : all_) {
    const Hive* h = hive(m.hive);
    const size_t i = h ? size_t(h - hives.data()) : hives.size();
    if (h && has[i] < wants[i]) ++has[i]; else spare.push_back(&m);
  }
  for (size_t i = 0; i < hives.size(); ++i)
    while (has[i] < wants[i]) {
      One* best = nullptr;
      for (One*& m : spare) if (m && m->hive >= 0 && (!best || glm::distance(m->pos, hives[i].pos) < glm::distance(best->pos, hives[i].pos))) best = m;
      if (best && glm::distance(best->pos, hives[i].pos) < 34) {
        best->hive = hives[i].id;
        std::erase(spare, best);
      } else {
        if (all_.size() >= kMost) break;
        const float s = next_ += 1.37f;
        const glm::vec3 d(hashed(s) - .5f, hashed(s + .3f) - .3f, hashed(s + .6f) - .5f);
        all_.push_back({hives[i].pos + d * (hives[i].radius * 3), d * 2.f, hives[i].id, s});
      }
      ++has[i];
    }
  for (One* m : spare) m->hive = -1;             // nobody wants them any more

  for (One& m : all_) {
    m.age += dt;
    const Hive* h = hive(m.hive);
    m.fade = approach(m.fade, h ? 1.f : 0.f, dt / (h ? kAppears : kGoes));
    m.dazed = std::max(0.f, m.dazed - dt);
    if (h) m.bright = approach(m.bright, h->bright, dt * 2);
    if (!h) {
      m.vel = m.vel * std::exp(-1.6f * dt) - glm::vec3(0, 9 * dt, 0), m.pos += m.vel * dt;
      if (m.pos.y < .04f) m.pos.y = .04f, m.vel = {0, 0, 0};
      continue;
    }
    if (m.dazed > 0) {
      m.vel *= std::exp(-2.2f * dt), m.pos += m.vel * dt;
      continue;
    }
    // Each on a round of its own that never closes, and more of them on the outside when they are angry.
    const float a = hashed(m.seed), b = hashed(m.seed + 5), c = hashed(m.seed + 9), quick = (3.2f + 4.5f * a) * (1 + .9f * h->wild), t = time_ * quick * (b < .5f ? 1.f : -1.f) + m.seed * 6;
    const float out = h->radius * (.45f + .75f * c) * (1 + .25f * std::sin(time_ * (1.3f + b) + m.seed)), tilt = (a - .5f) * 2.4f;
    glm::vec3 round(std::cos(t) * out, std::sin(t) * out * std::sin(tilt) + .30f * h->radius * std::sin(time_ * (2.1f + 2 * c) + m.seed * 3), std::sin(t) * out * std::cos(tilt));
    const glm::vec3 way = h->pos + round - m.pos;
    const float far = glm::length(way), stiff = 58.f + 60 * h->wild, eases = 9.f + 5 * a;
    m.vel += (way * stiff + (ground(h->vel) - m.vel) * eases) * std::min(dt, .033f);
    const float most = 9 + far * 5;
    if (const float v = glm::length(m.vel); v > most) m.vel *= most / v;
    m.pos += m.vel * std::min(dt, .033f);
    m.pos.y = std::max(m.pos.y, .06f);
  }
  std::erase_if(all_, [](const One& m) { return m.hive < 0 && m.fade <= 0; });
}

void Midges::emit(FrameScene& scene, int picture) const {
  if (picture < 0) return;
  for (const One& m : all_) {
    const float size = .062f + .046f * hashed(m.seed + 11);
    scene.particles.push_back({m.pos, size, glm::vec4(1, 1, 1, .92f * m.fade), 0, glm::vec3(0), picture, m.seed * 5 + .6f * std::sin(time_ * 3 + m.seed)});
    if (hashed(m.seed + 13) < m.bright)          // light caught in a wing
      scene.particles.push_back({m.pos, m.bright > .3f ? .027f : .020f, glm::vec4(glm::vec3(.55f, .80f, .30f) * (1.1f + .8f * std::sin(time_ * 31 + m.seed * 9)), m.fade * .8f), .016f, m.vel});
  }
}
}
