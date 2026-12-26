#pragma once
#include <glm/glm.hpp>
#include "render/renderer.h"
namespace vor {
// Fixed-angle camera looking down from +Z. Screen right is +X, screen up is -Z.
class ViewCamera {
public:
  void setBounds(glm::vec2 arenaHalf) { half_ = arenaHalf; }
  void setAspect(float aspect) { aspect_ = aspect; }
  void setShake(float strength) { strength_ = strength; }        // 0..1, how much of the shaking gets through
  // What it follows is this far above the ground, so it moves up as well. wide: 0 stays close, 1 shows the whole arena.
  void climb(float height, float wide) { climb_ = height, open_ = wide; }
  void setZoom(float zoom) { distance_ = 19.5f / zoom; }         // above 1 looks closer; for inspecting characters
  void snap(glm::vec2 player);
  void update(float dt, glm::vec2 player, glm::vec2 lean, glm::vec2 pointerNdc);  // pointer -1..1, y up
  void use(const Camera& c) { eyes_ = c, used_ = true; }         // looks out of somebody's eyes instead, until release()
  void release() { used_ = false; }
  void shake(float amount);                                      // 0..1, accumulates and decays
  void kick(glm::vec2 way, float amount) { push_ += way * (amount * 13.f); }      // a blow in this direction, 0..1: the view gives way once and swings back
  Camera camera() const;                                         // with shake, for drawing
  glm::vec2 groundPoint(glm::vec2 pointerNdc) const;             // without shake, for aiming
  bool project(glm::vec3 world, glm::vec2 screen, glm::vec2& out) const; // pixels, top-left origin
private:
  float distance() const { return distance_ + 1.15f * high_; }
  float reach() const { return distance() / 19.5f; }               // 1 at the normal distance
  Camera steady() const;
  Camera eyes_;
  bool used_ = false;
  Camera whole() const;                                          // everything between the borders, and what it follows
  glm::vec2 clamped(glm::vec2 focus) const;
  glm::vec2 keepInView(glm::vec2 focus, glm::vec2 player) const;
  glm::vec2 focus_{0}, half_{14, 10}, at_{0}, given_{0}, push_{0};      // given_: how far it has given way
  float aspect_ = 16.f / 9.f, distance_ = 19.5f, trauma_ = 0, time_ = 0, strength_ = 1, climb_ = 0, high_ = 0, open_ = 0, wide_ = 0;
};
}
