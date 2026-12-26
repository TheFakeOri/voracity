#pragma once
#include <vector>
#include <glm/glm.hpp>
namespace vor {
// Turns the right stick into a point on the ground, as the mouse would give one: the way it is pushed is the direction, how far is the distance.
class PadAim {
public:
  struct Foe { glm::vec2 pos{0}; float radius = .45f; };                      // whom the player can see
  struct Want {
    glm::vec2 stick{0}, move{0};
    float reach = 0;                                       // of the ability in use, metres; 0 = none in particular
    bool exact = false;                                    // it puts something down, so nothing may pull at the point
    bool help = true;                                      // bends the aim towards a foe close to its line
  };
  void reset(glm::vec2 dir);
  glm::vec2 update(glm::vec2 me, const Want&, const std::vector<Foe>&, float dt);       // the point
  glm::vec2 look() const { return look_; }                 // how far the camera looks ahead, length 0..1
private:
  glm::vec2 dir_{0, 1}, look_{0};
  float tilt_ = .6f, idle_ = 10, reach_ = 0, kept_ = 0;    // idle_: seconds without the stick; kept_: seconds the last ability still counts after its button was let go
  bool exact_ = false;
};
}
