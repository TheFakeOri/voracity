#include "view_camera.h"
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kPitch = 60.f * kPi / 180.f, kFov = 0.6f, kMargin = 1.4f, kFarMargin = 3.4f, kLookAhead = 1.5f,
  kHudShift = 0.9f, kHudMargin = 1.2f, kPlayerRoom = 3.f;   // the ability bar covers the bottom edge, so the view sits a little lower there
}
Camera ViewCamera::steady() const {
  Camera c;
  c.fovY = kFov;
  c.target = ground(focus_, 0.4f + .5f * (1 - reach()));
  c.eye = c.target + glm::vec3(0, std::sin(kPitch), std::cos(kPitch)) * distance_;
  c.nearZ = 1.f;
  return c;
}
glm::vec2 ViewCamera::clamped(glm::vec2 f) const {
  // Ground footprint of the view relative to the focus point; the far edge is the widest.
  float eyeY = std::sin(kPitch) * distance_, eyeZ = std::cos(kPitch) * distance_, h = kFov / 2;
  float top = eyeY / std::tan(kPitch - h) - eyeZ, bottom = eyeZ - eyeY / std::tan(kPitch + h);
  float farDepth = eyeY / std::sin(kPitch - h) * std::cos(h);
  float side = farDepth * std::tan(h) * aspect_;
  glm::vec2 lo(-half_.x - kMargin + side, -half_.y - kFarMargin + top), hi(half_.x + kMargin - side, half_.y + kMargin + kHudMargin - bottom);
  for (int i = 0; i < 2; ++i) f[i] = lo[i] < hi[i] ? std::clamp(f[i], lo[i], hi[i]) : (lo[i] + hi[i]) / 2;
  return f;
}
glm::vec2 ViewCamera::keepInView(glm::vec2 f, glm::vec2 player) const {
  // Near the border the player matters more than hiding what lies outside.
  float eyeY = std::sin(kPitch) * distance_, eyeZ = std::cos(kPitch) * distance_;
  float back = eyeZ - (player.y - f.y), depth = eyeY * std::sin(kPitch) + back * std::cos(kPitch);   // of the player along the view
  float room = std::max(1.f, depth * std::tan(kFov / 2) * aspect_ - kPlayerRoom);
  f.x = std::clamp(f.x, player.x - room, player.x + room);
  f.y = std::clamp(f.y, player.y - 2.6f, player.y + 4.f);
  return f;
}
void ViewCamera::snap(glm::vec2 player) { focus_ = keepInView(clamped(player + glm::vec2(0, kHudShift * reach())), player); trauma_ = 0; }
void ViewCamera::update(float dt, glm::vec2 player, glm::vec2 lean, glm::vec2 pointer) {
  time_ += dt;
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
  glm::vec3 off(wobble(t, 1.f) * s, 0, wobble(t, 5.f) * s);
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
