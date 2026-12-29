#pragma once
#include <glm/glm.hpp>
#include "render/renderer.h"
namespace vor {
glm::mat4 viewOf(const Camera&, float aspect);                   // from the world to the picture
// Fixed-angle camera looking down from +Z. Screen right is +X, screen up is -Z.
class ViewCamera {
public:
  void setBounds(glm::vec2 arenaHalf) { half_ = arenaHalf; }
  void setAspect(float aspect) { aspect_ = aspect; }
  void setShake(float strength) { strength_ = strength; }        // 0..1, how much of the shaking gets through
  // What it follows is this far above the ground, so it moves up as well. wide: 0 stays close, 1 shows the whole arena.
  void climb(float height, float wide) { climb_ = height, open_ = wide; }
  void flatten(bool on) { flat_ = on; }                          // from straight above, see flat_view.h
  bool flat() const { return flat_; }
  void setZoom(float zoom) { distance_ = 19.5f / zoom; }         // above 1 looks closer; for inspecting characters
  void snap(glm::vec2 player);
  void carry(glm::vec2 by, glm::vec2 player);                    // it went through a doorway: the view goes along without a cut
  void glide(float wait, float seconds);                         // what it follows is somewhere else now: it stays for a moment and then gets there in that time
  float wide() const { return wide_; }                           // 0 close, 1 the whole arena
  void update(float dt, glm::vec2 player, glm::vec2 lean, glm::vec2 pointerNdc);  // pointer -1..1, y up
  void use(const Camera& c) { eyes_ = c, used_ = true; }         // looks out of somebody's eyes instead, until release()
  void release() { used_ = false; }
  void shake(float amount);                                      // 0..1, accumulates and decays
  Camera camera() const;                                         // with shake, for drawing
  glm::vec2 groundPoint(glm::vec2 pointerNdc) const;             // without shake, for aiming
  bool project(glm::vec3 world, glm::vec2 screen, glm::vec2& out) const; // pixels, top-left origin
private:
  float distance() const { return distance_ + 1.15f * high_; }
  float reach() const { return distance() / 19.5f; }               // 1 at the normal distance
  Camera steady() const;
  Camera page() const;
  Camera eyes_;
  bool used_ = false, flat_ = false;
  Camera whole() const;                                          // everything between the borders, and what it follows
  glm::vec2 clamped(glm::vec2 focus) const;
  glm::vec2 keepInView(glm::vec2 focus, glm::vec2 player) const;
  glm::vec2 focus_{0}, half_{14, 10}, at_{0};
  float aspect_ = 16.f / 9.f, distance_ = 19.5f, trauma_ = 0, time_ = 0, strength_ = 1, climb_ = 0, high_ = 0, open_ = 0, wide_ = 0;
  glm::vec2 left_{0};
  float gliding_ = 0, glides_ = 0;                                // seconds of the way that are over, below 0 while it waits; of all of it, 0 = isn't on one
};
}
