#include "view_camera.h"
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include "flat_view.h"
#include "mathx.h"
namespace vor {
namespace {
constexpr float kPitch = 60.f * kPi / 180.f, kFov = 0.6f, kMargin = 1.4f, kFarMargin = 3.4f, kLookAhead = 1.5f,
  kHudShift = 0.9f, kHudMargin = 1.2f, kPlayerRoom = 3.f;   // the ability bar covers the bottom edge, so the view sits a little lower there
glm::vec3 upOf(const Camera& c) { return std::abs(c.eye.x - c.target.x) + std::abs(c.eye.z - c.target.z) < 1e-3f * std::abs(c.eye.y - c.target.y) ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0); }
}
glm::mat4 viewOf(const Camera& c, float aspect) { return glm::perspective(c.fovY, aspect, c.nearZ, c.farZ) * glm::lookAt(c.eye, c.target, upOf(c)); }

Camera ViewCamera::page() const {
  const float near = flat::kTall * reach(), all = std::max(2 * half_.y + 9, (2 * half_.x + 5) / aspect_), tall = near * std::pow(all / near, wide_);
  Camera c;
  c.target = ground(glm::mix(focus_, glm::vec2(0, 1.5f), all > near ? (tall - near) / (all - near) : wide_));
  c.eye = c.target + glm::vec3(0, flat::kEye, 0);
  c.fovY = 2 * std::atan(tall / 2 / flat::kEye), c.nearZ = flat::kEye - 40, c.farZ = flat::kEye + 40;
  c.passing = wide_ > 0;
  return c;
}
Camera ViewCamera::steady() const {
  if (flat_) return page();
  Camera c;
  c.fovY = kFov;
  c.target = ground(focus_, 0.4f + .5f * std::max(0.f, 1 - reach()) + .55f * high_);
  c.eye = c.target + glm::vec3(0, std::sin(kPitch), std::cos(kPitch)) * distance();
  c.nearZ = 1.f;
  if (wide_ <= 0) return c;
  c.passing = true;
  const Camera all = whole();
  const float near = distance(), far = glm::distance(all.eye, all.target), now = near * std::pow(far / near, wide_);     // so that it grows evenly
  c.farZ = std::max(c.farZ, now * 2.2f);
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
  if (flat_) {                                                 // a little of the rock around it may be seen, more of it below, where the abilities are
    const glm::vec2 room = glm::vec2(aspect_, 1) * (flat::kTall * reach() / 2), lo = -half_ - 1.5f + room, hi = half_ + glm::vec2(1.5f, 3.f) - room;
    for (int i = 0; i < 2; ++i) f[i] = lo[i] < hi[i] ? std::clamp(f[i], lo[i], hi[i]) : (lo[i] + hi[i]) / 2;
    return f;
  }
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
  if (flat_) {
    const glm::vec2 room = glm::max(glm::vec2(aspect_, 1) * (flat::kTall * reach() / 2) - glm::vec2(3.f, 2.6f), glm::vec2(1));
    return glm::clamp(f, player - room, player + room);
  }
  float eyeY = std::sin(kPitch) * distance(), eyeZ = std::cos(kPitch) * distance();
  float back = eyeZ - (player.y - f.y), depth = eyeY * std::sin(kPitch) + back * std::cos(kPitch) - high_ * std::sin(kPitch);   // of the player along the view
  float room = std::max(1.f, depth * std::tan(kFov / 2) * aspect_ - kPlayerRoom - std::min(1.5f, .3f * high_));
  f.x = std::clamp(f.x, player.x - room, player.x + room);
  f.y = std::clamp(f.y, player.y - 2.6f, player.y + 4.f);
  return f;
}
void ViewCamera::snap(glm::vec2 player) { high_ = climb_, wide_ = open_, at_ = player; focus_ = keepInView(clamped(player + glm::vec2(0, kHudShift * reach())), player); trauma_ = glides_ = 0; }
void ViewCamera::glide(float wait, float seconds) { left_ = focus_, gliding_ = -wait, glides_ = seconds; }
void ViewCamera::carry(glm::vec2 by, glm::vec2 player) { at_ = player; focus_ = keepInView(clamped(focus_ + by), player); }
void ViewCamera::update(float dt, glm::vec2 player, glm::vec2 lean, glm::vec2 pointer) {
  time_ += dt;
  at_ = player;
  wide_ += (open_ - wide_) * damp(open_ > wide_ ? 7.f : 4.f, dt);
  if (std::abs(open_ - wide_) < 1e-3f) wide_ = open_;
  high_ += (climb_ - high_) * damp(climb_ > high_ ? 6.5f : 2.6f, dt);
  trauma_ = std::max(0.f, trauma_ - dt * 2.2f);
  // The offset uses the pointer's screen position, not the aimed world point, which would feed back into itself.
  pointer = glm::clamp(pointer, glm::vec2(-1), glm::vec2(1));
  glm::vec2 want = keepInView(clamped(player + (lean + glm::vec2(pointer.x, -pointer.y) * kLookAhead + glm::vec2(0, kHudShift)) * reach()), player);
  if (glides_ > 0) {
    const float k = saturate((gliding_ += dt) / glides_);
    focus_ = glm::mix(left_, want, k * k * k * (k * (k * 6 - 15) + 10));
    if (k >= 1) glides_ = 0;
    return;
  }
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
  glm::vec3 f = glm::normalize(c.target - c.eye), r = glm::normalize(glm::cross(f, upOf(c))), u = glm::cross(r, f);
  float t = std::tan(c.fovY / 2);
  glm::vec3 d = f + r * (ndc.x * t * aspect_) + u * (ndc.y * t);
  float k = d.y < -1e-3f ? -c.eye.y / d.y : 200.f;
  return {c.eye.x + d.x * k, c.eye.z + d.z * k};
}
bool ViewCamera::project(glm::vec3 world, glm::vec2 screen, glm::vec2& out) const {
  Camera c = camera();
  if (flat_ && !used_) world = flat::laid(world);
  glm::vec4 p = viewOf(c, aspect_) * glm::vec4(world, 1);
  if (p.w <= 0.01f) return false;
  out = {(p.x / p.w * .5f + .5f) * screen.x, (.5f - p.y / p.w * .5f) * screen.y};
  return true;
}
}
