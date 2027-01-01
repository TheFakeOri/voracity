#include "pendulum.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
#include "ui.h"
namespace vor {
namespace {
constexpr float kStem = 1.02f;                 // metres from the middle of the bulb to the ring
constexpr float kBulb = .31f;                  // half of how thick it is: it lies on the ground with that
constexpr float kPair = .23f;                  // two links of the chain
constexpr float kLong = 1.9f;                  // of chain that goes along when he has let go
constexpr float kTick = 1 / 120.f, kFalls = 15, kKeeps = .22f;
constexpr float kMost = .85f;                  // radians the chest turns after it
glm::vec3 unit(glm::vec3 v, glm::vec3 fallback) { const float l = glm::length(v); return l > 1e-4f ? v / l : fallback; }
// Where the right hand is, beside the chest, by where the clapper is from there: behind on the right, right, ahead, left, behind on the left.
constexpr float kAngles[] = {-2.4f, -1.57f, -.8f, 0, .8f, 1.57f, 2.4f};
const glm::vec3 kRight[] = {{-.44f, .14f, -.06f}, {-.50f, .04f, .12f}, {-.40f, .00f, .36f}, {-.10f, .00f, .50f}, {.14f, .00f, .44f}, {.28f, .02f, .30f}, {.28f, .08f, .22f}};
glm::vec3 handAt(float angle) {
  if (angle <= kAngles[0]) return kRight[0];
  for (int i = 1; i < 7; ++i) if (angle <= kAngles[i]) return glm::mix(kRight[i - 1], kRight[i], (angle - kAngles[i - 1]) / (kAngles[i] - kAngles[i - 1]));
  return kRight[6];
}
}

void Pendulum::hands(const Drive& d, float dt) {
  const bool chained = d.state == Clapper::Held || d.state == Clapper::Sinking || d.state == Clapper::Moored;
  held_ = approach(held_, d.holds && chained ? 1.f : 0.f, dt / .12f);
  const float off = wrapAngle(angleOf(d.bob - d.pos) - d.looks), fast = std::min(1.f, d.momentum * 1.4f);
  twist_ += (std::clamp(off * .75f, -kMost, kMost) * (.35f + .65f * fast) * held_ - twist_) * damp(13, dt);
  const float rest = wrapAngle(off - twist_);
  glm::vec3 right = handAt(rest);
  right *= glm::vec3(.80f + .20f * fast, 1, .80f + .20f * fast);
  right.y -= .16f * (1 - fast);
  const glm::vec3 left = glm::mix(right, glm::vec3(.17f, -.20f, .24f), .55f);
  const float k = damp(17, dt);
  right_ += (right - right_) * k, left_ += (left - left_) * k;
}

void Pendulum::place(const Drive& d, float dt) {
  const float speed = glm::length(d.vel), fast = smooth(saturate(speed / 9));
  float high = glm::mix(kBulb, 1.02f, fast), quick = 14;
  glm::vec3 way = way_;
  const glm::vec2 on = safeDir(d.vel, {way_.x, way_.z});
  switch (d.state) {
    case Clapper::Held: way = unit(ground(d.bob, d.low + high_) - d.hand, way_); break;
    case Clapper::Loose: spin_ += speed * .55f * dt, way = {std::sin(angleOf(on) + spin_), -.18f, std::cos(angleOf(on) + spin_)}, high = glm::mix(kBulb, .80f, fast), quick = 30; break;
    case Clapper::Home: way = unit(ground(d.bob, 1.1f) - d.hand, way_), high = 1.1f; break;
    case Clapper::Sinking: way = {on.x * .7f, -.7f, on.y * .7f}, high = d.wall ? 1.05f : .5f, quick = 30; break;
    case Clapper::Moored: {
      const glm::vec2 out = safeDir(d.bob - d.pos, {0, 1});
      way = d.wall ? glm::vec3(out.x, -.15f, out.y) : glm::vec3(out.x * .5f, -.86f, out.y * .5f), high = d.wall ? 1.05f : .10f, quick = 40;
    } break;
  }
  if (d.state != Clapper::Loose) spin_ = 0;
  high_ += (high - high_) * damp(quick * .8f, dt);
  way_ = unit(way_ + (unit(way, way_) - way_) * damp(quick, dt), way_);
  bob_ = ground(d.bob, d.low + high_);
}

void Pendulum::drape(const Drive& d) {
  twist_ = 0, spin_ = 0, past_.clear(), owed_ = 0, centre_ = ground(d.pos, 1);
  high_ = d.state == Clapper::Held ? glm::mix(kBulb, 1.02f, smooth(saturate(glm::length(d.vel) / 9))) : .8f;
  way_ = unit(ground(d.bob, d.low + high_) - d.hand, {0, 0, 1});
  if (d.state == Clapper::Held && glm::length(d.vel) < 1) way_ = unit(glm::vec3(way_.x, -.04f, way_.z), way_);
  bob_ = ground(d.bob, d.low + high_);
  const glm::vec3 to = bob_ - way_ * kStem;
  chain_.resize(kPoints);
  const float slack = std::max(0.f, d.rope - .4f - glm::distance(d.hand, to));
  for (int i = 0; i < kPoints; ++i) {
    const float t = float(i) / (kPoints - 1);
    chain_[size_t(i)] = glm::mix(d.hand, to, t) - glm::vec3(0, (.10f + .45f * slack) * 4 * t * (1 - t), 0);
    chain_[size_t(i)].y = std::max(chain_[size_t(i)].y, d.low + .035f);
  }
  was_ = chain_;
}

void Pendulum::update(const Drive& d, float dt) {
  if (chain_.empty() || glm::distance(glm::vec2(bob_.x, bob_.z), d.bob) > 6) { drape(d); return; }
  hands(d, dt);
  place(d, dt);
  // The chain: points that fall, and keep their distance to the next one.
  const bool tied = d.state != Clapper::Loose;
  const glm::vec3 ring = bob_ - way_ * kStem;
  const float apart = tied ? glm::distance(d.hand, ring) : 0.f;
  const float length = tied ? std::max(apart, std::clamp(d.rope - .35f - kStem, .25f, apart + .9f)) : kLong, link = length / (kPoints - 1);
  owed_ = std::min(owed_ + dt, .05f);
  for (; owed_ >= kTick; owed_ -= kTick) {
    for (size_t i = 0; i < chain_.size(); ++i) {
      const glm::vec3 now = chain_[i];
      chain_[i] += (now - was_[i]) * .985f - glm::vec3(0, kFalls * kTick * kTick, 0);
      was_[i] = now;
    }
    for (int n = 0; n < 12; ++n) {
      chain_.back() = ring;
      if (tied) chain_.front() = d.hand;
      for (size_t i = 1; i < chain_.size(); ++i) {
        const glm::vec3 to = chain_[i] - chain_[i - 1];
        const float l = glm::length(to);
        if (l < 1e-4f) continue;
        const float a = i == 1 && tied ? 0.f : 1.f, b = i + 1 == chain_.size() ? 0.f : 1.f;
        if (a + b <= 0) continue;
        const glm::vec3 fix = to * ((l - link) / l / (a + b));
        chain_[i - 1] += fix * a, chain_[i] -= fix * b;
      }
    }
    for (size_t i = 0; i < chain_.size(); ++i) if (chain_[i].y < d.low + .035f) chain_[i].y = d.low + .035f, was_[i] = glm::mix(was_[i], chain_[i], .35f);
  }
  centre_ = ground(d.pos, bob_.y);
  for (Past& p : past_) p.age += dt;
  std::erase_if(past_, [](const Past& p) { return p.age > kKeeps; });
  const float heat = saturate((d.momentum - .22f) / .78f);
  if (d.state == Clapper::Moored || d.state == Clapper::Sinking) past_.clear();
  else if (past_.empty() || glm::distance(past_.back().at, bob_) > .10f) past_.push_back({bob_, .30f * (.55f + .45f * heat), 0, heat});
  if (past_.size() > 28) past_.erase(past_.begin());
}

void Pendulum::hold(const Kit& kit, Instance& body) const {
  const BellLook& look = kit.bell;
  if (chain_.empty() || held_ <= 0 || kit.torso.empty() || look.arm[0][0] < 0 || look.arm[1][0] < 0) return;
  const float w = smooth(held_);
  for (int n : kit.torso) if (n >= 0) body.turns.push_back({n, twist_ / float(kit.torso.size())});
  if (look.head >= 0) body.turns.push_back({look.head, -.85f * twist_});       // the eyes stay on the pointer
  std::erase_if(body.reaches, [&](const Reach& r) { return r.upper == look.arm[0][0] || r.upper == look.arm[1][0]; });
  for (int side = 0; side < 2; ++side) {
    Reach r;
    r.upper = look.arm[side][0], r.lower = look.arm[side][1], r.end = look.arm[side][2];
    r.from = kit.torso.back(), r.to = side ? left_ : right_, r.weight = w, r.elbow = {side ? .75f : -.75f, -.7f, -.1f};
    body.reaches.push_back(r);
  }
}

void Pendulum::emit(const BellLook& look, std::vector<Instance>& out, const Instance& like, float alpha) const {
  if (chain_.empty() || alpha <= 0) return;
  Instance i;
  i.tint = like.tint, i.tint.a = alpha, i.rim = like.rim * .5f, i.dissolve = like.dissolve, i.castShadow = alpha >= 1;
  const auto along = [&](ModelId model, glm::vec3 at, glm::vec3 way, float roll) {     // its +Z goes that way
    if (model < 0) return;
    const glm::vec3 z = unit(way, {0, 0, 1}), x = unit(glm::cross(std::abs(z.y) > .97f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0), z), {1, 0, 0}), y = glm::cross(z, x);
    i.model = model, i.transform = glm::rotate(glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(at, 1)), roll, glm::vec3(0, 0, 1));
    out.push_back(i);
  };
  along(look.clapper, bob_, way_, 0);
  // Pairs of links, one after the other from the ring back to the hand.
  float walked = .03f;
  size_t k = chain_.size() - 1;
  for (int n = 0; n < 16; ++n) {
    float left = n ? kPair : walked;
    static thread_local glm::vec3 at;
    if (n == 0) at = chain_.back();
    while (k > 0) {
      const float l = glm::distance(at, chain_[k - 1]);
      if (l >= left) { at += (chain_[k - 1] - at) * (left / std::max(l, 1e-5f)); left = 0; break; }
      left -= l, at = chain_[--k];
    }
    if (left > 0) break;
    along(look.link, at, at - chain_[k - 1], float(n) * .55f);
  }
}

void Pendulum::trail(FrameScene& scene, glm::vec3 color, float alpha) const {
  if (past_.size() < 3 || past_.back().heat <= 0 || alpha <= 0) return;
  Trail t;
  const float heat = past_.back().heat;
  t.cut = true, t.centre = centre_, t.worn = .25f * (1 - heat), t.cover = .10f + .28f * heat, t.tint = glm::vec3(.40f, .37f, .33f), t.seed = 3;
  t.color = glm::vec4(color * (.25f + 1.15f * heat * heat), alpha * (.25f + .75f * heat));
  for (const Past& p : past_) { const float k = 1 - p.age / kKeeps; t.points.push_back(glm::vec4(p.at, p.half * k)); }
  t.points.push_back(glm::vec4(bob_, .30f));
  scene.trails.push_back(std::move(t));
}
}
