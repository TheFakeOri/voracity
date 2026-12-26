#pragma once
#include <vector>
#include <glm/glm.hpp>
namespace vor {
// Turns the right stick into a point on the ground, as the mouse would give one: the way it is pushed is the direction, how far is the distance.
// An ability with a place of its own, which is aimed while its button is held, starts at a sensible spot. From there the stick moves the spot
// instead, and it stays where it is while nobody pushes.
class PadAim {
public:
  struct Foe { glm::vec2 pos{0}; float radius = .45f; glm::vec2 off{0}, vel{0}; };      // whom the player can see. off: from there to where the ability in use does the most
  enum class Way { Free, Spot, Leap, Wall };               // Spot: goes to a place, Leap: takes the fighter along, Wall: stands between two people
  struct Want {
    glm::vec2 stick{0}, move{0};
    float reach = 0;                                       // of the ability in use, metres; 0 = none in particular
    bool exact = false;                                    // it puts something down close by, so nothing may pull at the point
    bool help = true;                                      // bends the aim towards a foe close to its line, and starts at one
    Way way = Way::Free;
    bool held = false;                                     // it waits until its button is let go
    int id = 0;                                            // of the ability
    bool lands = true;                                     // a leap that means to come down on somebody
  };
  static constexpr float kFar = 4;                         // metres: spots closer than that are aimed with the tilt alone
  void reset(glm::vec2 dir);
  glm::vec2 update(glm::vec2 me, const Want&, const std::vector<Foe>&, float dt);       // the point
  glm::vec2 look() const { return look_; }                 // how far the camera looks ahead, length 0..1
  bool resting() const;                                    // the stick has been let go for a while
  glm::vec2 dir() const { return dir_; }
  // The foe that is meant: close to the line of the aim, or while the stick rests the closest one. Null without one within reach.
  const Foe* meant(glm::vec2 me, const std::vector<Foe>&, float reach) const;
  // One step of a spot that the stick moves, slower next to a foe. off: from the middle of what it can reach.
  static glm::vec2 slide(glm::vec2 off, glm::vec2 stick, float reach, bool slow, float dt);
private:
  glm::vec2 start(glm::vec2 me, const Want&, const std::vector<Foe>&) const;
  glm::vec2 dir_{0, 1}, look_{0}, off_{0};                 // off_: of the spot, from the fighter
  float tilt_ = .6f, idle_ = 10, reach_ = 0, kept_ = 0;    // idle_: seconds without the stick; kept_: seconds the last ability still counts after its button was let go
  int id_ = -1;
  bool exact_ = false;
  enum class Spot { None, Drawn, Set } spot_ = Spot::None;     // Drawn: the way the stick is pushed since the button went down. Set: it was let go, so now it moves off_
};
}
