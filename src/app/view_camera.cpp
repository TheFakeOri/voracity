#include "view_camera.h"
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kPitch = 60.f * kPi / 180.f, kFov = 0.6f, kMargin = 1.4f, kFarMargin = 3.4f, kLookAhead = 1.5f,
  kHudShift = 0.9f, kHudMargin = 1.2f, kPlayerRoom = 3.f;   // the ability bar covers the bottom edge, so the view sits a little lower there
}
Camera ViewCamera::steady() const {
  Camera c;
  c.fovY = kFov;
  c.target = ground(focus_, 0.4f + .5f * std::max(0.f, 1 - reach()) + .55f * high_);
  c.eye = c.target + glm::vec3(0, std::sin(kPitch), std::cos(kPitch)) * distance();
  c.nearZ = 1.f;
  if (wide_ <= 0) return c;
  c.passing = true;
  const Camera all = whole();
  const float near = distance(), far = glm::distance(all.eye, all.target), now = near * std::pow(far / near, wide_);     // so that it grows evenly
  c.target = glm::mix(c.target, all.target, far > near ? (now - near) / (far - near) : wide_);
  c.eye = c.target + glm::vec3(0, std::sin(kPitch), std::cos(kPitch)) * now;
  return c;
}
Camera ViewCamera::whole() const {
  constexpr float kSide = .96f, kTop = .90f, kUnderScore = .82f, kBottom = .74f;   // how much of the picture it may fill; the abilities are at the bottom
  const glm::vec3 ahead(0, -std::sin(kPitch), -std::cos(kPitch)), up(0, std::cos(kPitch), -std::sin(kPitch));
  const float tall = std::tan(kFov / 2);
  std::vector<glm::vec3> points{ground(at_, high_ + 5)};
  for (int i = 0; i < 4; ++i) points.push_back(ground(half_ * glm::vec2(i & 1 ? 1 : -1, i & 2 ? 1 : -1), 0));
  // The nearest place from which all of them are inside. It moves along the picture's upright to make the most of it.
  float lo = 5, hi = 400, shift = 0;
  for (int i = 0; i < 24; ++i) {
    const float d = (lo + hi) / 2;
    float least = -1e9f, most = 1e9f;
    bool fits = true;
    for (const glm::vec3& p : points) {
      const float depth = d + glm::dot(p, ahead), y = glm::dot(p, up);
      fits &= depth > 1 && std::abs(p.x) <= depth * tall * aspect_ * kSide;
      least = std::max(least, y - depth * tall * (&p == &points[0] ? kUnderScore : kTop)), most = std::min(most, y + depth * tall * kBottom);
    }
    if (fits && least <= most) hi = d, shift = (least + most) / 2; else lo = d;
  }
  Camera c;
  c.target = up * shift, c.eye = c.target - ahead * hi;
  return c;
}
glm::vec2 ViewCamera::clamped(glm::vec2 f) const {
  // Ground footprint of the view relative to the focus point; the far edge is the widest.
  float eyeY = std::sin(kPitch) * distance(), eyeZ = std::cos(kPitch) * distance(), h = kFov / 2;
  float top = eyeY / std::tan(kPitch - h) - eyeZ, bottom = eyeZ - eyeY / std::tan(kPitch + h);
  float farDepth = eyeY / std::sin(kPitch - h) * std::cos(h);
  float side = farDepth * std::tan(h) * aspect_;
  glm::vec2 lo(-half_.x - kMargin + side, -half_.y - kFarMargin + top), hi(half_.x + kMargin - side, half_.y + kMargin + kHudMargin - bottom);
  for (int i = 0; i < 2; ++i) f[i] = lo[i] < hi[i] ? std::clamp(f[i], lo[i], hi[i]) : (lo[i] + hi[i]) / 2;
  return f;
}
glm::vec2 ViewCamera::keepInView(glm::vec2 f, glm::vec2 player) const {
  // Near the border the player matters more than hiding what lies outside.
  float eyeY = std::sin(kPitch) * distance(), eyeZ = std::cos(kPitch) * distance();
  float back = eyeZ - (player.y - f.y), depth = eyeY * std::sin(kPitch) + back * std::cos(kPitch) - high_ * std::sin(kPitch);   // of the player along the view
  float room = std::max(1.f, depth * std::tan(kFov / 2) * aspect_ - kPlayerRoom - std::min(1.5f, .3f * high_));
  f.x = std::clamp(f.x, player.x - room, player.x + room);
  f.y = std::clamp(f.y, player.y - 2.6f, player.y + 4.f);
  return f;
}
void ViewCamera::snap(glm::vec2 player) { high_ = climb_, wide_ = open_, at_ = player; focus_ = keepInView(clamped(player + glm::vec2(0, kHudShift * reach())), player); trauma_ = 0, given_ = push_ = {0, 0}; }
void ViewCamera::update(float dt, glm::vec2 player, glm::vec2 lean, glm::vec2 pointer) {
  time_ += dt;
  at_ = player;
  wide_ += (open_ - wide_) * damp(open_ > wide_ ? 7.f : 4.f, dt);
  if (std::abs(open_ - wide_) < 1e-3f) wide_ = open_;
  high_ += (climb_ - high_) * damp(climb_ > high_ ? 6.5f : 2.6f, dt);
  for (int i = 0; i < 4; ++i) {                      // a stiff spring that barely swings past its rest
    const float step = std::min(dt, .1f) / 4;
    push_ += (given_ * -430.f - push_ * 30.f) * step, given_ += push_ * step;
  }
  if (glm::length(given_) > .5f) given_ *= .5f / glm::length(given_);
  trauma_ = std::max(0.f, trauma_ - dt * 2.2f);
  // The offset uses the pointer's screen position, not the aimed world point, which would feed back into itself.
  pointer = glm::clamp(pointer, glm::vec2(-1), glm::vec2(1));
  glm::vec2 want = keepInView(clamped(player + (lean + glm::vec2(pointer.x, -pointer.y) * kLookAhead + glm::vec2(0, kHudShift)) * reach()), player);
  focus_ += (want - focus_) * damp(6.f, dt);
}
void ViewCamera::shake(float amount) { trauma_ = std::min(1.f, trauma_ + amount); }
Camera ViewCamera::camera() const {
  Camera c = used_ ? eyes_ : steady();
  float s = trauma_ * trauma_ * 0.32f * strength_, t = time_ * 38.f;
  glm::vec3 off(wobble(t, 1.f) * s + given_.x * strength_, 0, wobble(t, 5.f) * s + given_.y * strength_);
  if (used_) { c.target += glm::vec3(off.x, .6f * wobble(t, 9.f) * s, off.z) * 2.2f * std::tan(c.fovY / 2); return c; }      // turns instead of moving
  c.eye += off; c.target += off;
  return c;
}
glm::vec2 ViewCamera::groundPoint(glm::vec2 ndc) const {
  Camera c = steady();
  glm::vec3 f = glm::normalize(c.target - c.eye), r = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0))), u = glm::cross(r, f);
  float t = std::tan(c.fovY / 2);
  glm::vec3 d = f + r * (ndc.x * t * aspect_) + u * (ndc.y * t);
  float k = d.y < -1e-3f ? -c.eye.y / d.y : 200.f;
  return {c.eye.x + d.x * k, c.eye.z + d.z * k};
}
bool ViewCamera::project(glm::vec3 world, glm::vec2 screen, glm::vec2& out) const {
  Camera c = camera();
  glm::vec4 p = glm::perspective(c.fovY, aspect_, c.nearZ, c.farZ) * glm::lookAt(c.eye, c.target, glm::vec3(0, 1, 0)) * glm::vec4(world, 1);
  if (p.w <= 0.01f) return false;
  out = {(p.x / p.w * .5f + .5f) * screen.x, (.5f - p.y / p.w * .5f) * screen.y};
  return true;
}
}
