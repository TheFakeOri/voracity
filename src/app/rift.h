#pragma once
#include <vector>
#include "effects.h"
#include "kit.h"
namespace vor {
// Draws the way through a rift: the tear that opens in the ground, the one high above, the glider under it, and where it will come down.
// The simulation knows only how long somebody is gone and how high they are.
class Rifts {
public:
  struct Body { const Kit* kit = nullptr; glm::vec2 pos{0}; float up = 0, facing = 0, seen = 0; glm::mat4 at{1}; glm::vec3 color{1}; };   // of every fighter, as it is drawn
  static float sunk(const World&, const Fighter&);       // metres below the ground, while the rift takes the fighter in
  static bool gone(const Fighter& f) { return f.rift > 0; }
  void clear() { riders_.clear(); }
  void update(float dt, const World&, const std::vector<Body>&, Effects&);
  void emit(FrameScene&, const World&, const std::vector<Body>&, int me, const glm::vec2* goal) const;     // goal: where the player sends the glider
private:
  // How far each of them is open, 0..1. from: where it went in, at and top: where it came out; last: the glider when it was let go.
  struct Rider { float ground = 0, sky = 0, glider = 0, age = 0; glm::vec2 from{0}, at{0}; float top = 0, yaw = 0; glm::mat4 last{1}; };
  std::vector<Rider> riders_;
  float time_ = 0;
};
}
