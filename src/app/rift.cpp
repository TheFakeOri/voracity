#include "rift.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
namespace vor {
namespace {
constexpr float kOpen = .4f, kClose = .35f;    // seconds a tear takes to open and to close
constexpr float kSink = .3f, kDeep = 2.3f;     // the last seconds before the rift lets nobody go, and how far down the body is by then
constexpr float kFold = .4f, kUnfold = .32f;   // the glider
const glm::vec3 kUp(0, 1, 0);
float smooth(float k) { k = saturate(k); return k * k * (3 - 2 * k); }
float overshoot(float k) { k = saturate(k) - 1; return 1 + 2.6f * k * k * k + 1.6f * k * k; }
const Effect* opening(const World& w, const Fighter& f) {
  if (f.castSlot != Ult || f.act == Act::Dead) return nullptr;
  for (const Effect& e : w.castEffects(f)) if (e.kind == EffectKind::Rift) return &e;
  return nullptr;
}
}

float Rifts::sunk(const World& w, const Fighter& f) {
  const Effect* e = opening(w, f);
  const float k = e ? saturate(1 - (e->at - f.castTime) / kSink) : 0;
  return kDeep * k * k;
}

void Rifts::update(float dt, const World& w, const std::vector<Body>& bodies, Effects& effects) {
  time_ += dt;
  riders_.resize(bodies.size());
  const FxStyle light = styleFor("rift", EffectKind::Rift, glm::vec3(1));
  for (size_t i = 0; i < riders_.size(); ++i) {
    const Fighter& f = w.fighters()[i];
    const Body& b = bodies[i];
    Rider& r = riders_[i];
    const bool alive = f.act != Act::Dead, opens = opening(w, f), inside = alive && f.rift > 0, glides = alive && f.gliding();
    if ((opens || inside) && r.ground <= 0) r.from = b.pos, r.yaw = b.facing;
    if (inside) r.at = f.pos, r.top = w.def(f.def).glide.height, r.age = 0;
    if (glides) r.age += dt, r.last = b.at;
    r.ground = approach(r.ground, opens || inside ? 1.f : 0.f, dt / (opens ? kOpen : kClose));
    r.sky = approach(r.sky, inside || (glides && r.age < .3f) ? 1.f : 0.f, dt / kClose);
    r.glider = approach(r.glider, glides ? 1.f : 0.f, dt / (glides ? kUnfold : kFold));
    if (b.seen < .5f) continue;
    if (r.ground > .1f) effects.gather(ground(r.from, .2f), light, r.ground, dt);
    if (r.sky > .1f) effects.gather(ground(r.at, r.top + 1.f), light, r.sky, dt);
  }
}

void Rifts::emit(FrameScene& scene, const World& w, const std::vector<Body>& bodies, int me, const glm::vec2* goal) const {
  const glm::vec3 shine = styleFor("rift", EffectKind::Rift, glm::vec3(1)).color;
  for (size_t n = 0; n < riders_.size() && n < bodies.size(); ++n) {
    const Rider& r = riders_[n];
    const Body& b = bodies[n];
    const Fighter& f = w.fighters()[n];
    if (!b.kit || b.seen <= 0) continue;
    const auto tear = [&](glm::vec3 pos, float yaw, float lean, float open) {
      if (open <= 0) return;
      if (b.kit->tear >= 0) {
        Instance i;
        i.model = b.kit->tear;
        i.transform = glm::rotate(glm::translate(glm::mat4(1), pos), lean, glm::vec3(1, 0, 0)) * glm::rotate(glm::mat4(1), yaw, kUp);
        i.transform = glm::scale(i.transform, {.35f + .65f * smooth(open * 1.6f), 1, std::max(.02f, overshoot(open))});
        i.castShadow = false;
        scene.instances.push_back(i);
      }
      scene.lights.push_back({pos + glm::vec3(0, .7f, .2f), 5, shine * (9.f * open * (.85f + .15f * std::sin(time_ * 23)))});
    };
    tear(ground(r.from, .05f), r.yaw + kPi / 2, 0, r.ground);
    tear(ground(r.at + glm::vec2(0, -.55f), r.top + 1.5f), 0, .62f, r.sky);
    const bool glides = f.gliding() && f.act != Act::Dead;
    if (r.glider > 0 && b.kit->glider >= 0) {
      Instance g;
      g.model = b.kit->glider;
      g.transform = glides ? b.at : glm::translate(r.last, glm::vec3(0, .4f + 2.f * (1 - r.glider), -1.6f * (1 - r.glider)));      // let go, it flies on a little
      const float k = glides ? overshoot(r.glider) : 1;
      g.transform = glm::scale(glm::translate(g.transform, glm::vec3(0, 2.05f * (1 - k), .2f * (1 - k))), glm::vec3(std::max(.05f, k)));
      if (!glides) g.dissolve = 1 - r.glider;
      g.rim = b.color * .3f;
      if (b.seen < 1) g.tint.a = b.seen, g.castShadow = false;
      scene.instances.push_back(g);
    }
    if (!glides || b.up < .3f) continue;         // where it comes down
    const float k = saturate(b.up / 1.5f) * b.seen, size = .7f + .05f * b.up;
    scene.decals.push_back({DecalShape::Ring, b.pos, 0, {size, .09f}, glm::vec4(b.color * 2.4f, k), 1});
    scene.decals.push_back({DecalShape::Disc, b.pos, 0, {size, 0}, glm::vec4(b.color * .5f, .34f * k), 1});
    if (int(n) == me && goal && b.up > Fighter::kHigh) {
      const glm::vec2 at = glm::clamp(*goal, -w.arena().half, w.arena().half);
      const float beat = std::fmod(time_ * 1.1f, 1.f), far = saturate((glm::distance(at, b.pos) - 1.5f) / 2);
      scene.decals.push_back({DecalShape::Ring, at, 0, {.55f + .02f * b.up, .12f}, glm::vec4(shine * 1.4f, .95f * far), 1});
      scene.decals.push_back({DecalShape::Ring, at, 0, {.6f + (1.2f + .05f * b.up) * beat, .08f}, glm::vec4(shine * 1.4f, .8f * far * (1 - beat)), 1});
    }
    if (int(n) == me) for (int j = 0; j < 18; ++j) {
      const float y = (float(j) + std::fmod(time_ * 1.6f, 1.f)) / 18.f;
      scene.particles.push_back({ground(b.pos, y * b.up), .055f, glm::vec4(b.color * 2.2f, .9f * (1 - y * .6f)), .08f, {0, 1.5f, 0}});
    }
  }
}
}
