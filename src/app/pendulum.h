#pragma once
#include <vector>
#include "kit.h"
#include "sim/sim.h"
namespace vor {
// The clapper on its chain as it is seen, and how the body of whoever holds it hangs in that chain. Where it is comes from the simulation, see BellDef; what the
// chain does in between is only for the eye.
class Pendulum {
public:
  struct Drive {
    glm::vec3 hand{0};                         // where the chain begins
    glm::vec2 pos{0}; float looks = 0;         // of its owner: where, and where the chest faces
    glm::vec2 bob{0}, vel{0};
    Clapper state = Clapper::Held;
    float rope = 3, momentum = 0, low = 0;     // low: height of the ground there
    bool wall = false;                         // it is stuck in one, not in the ground
    bool holds = true;                         // the arms are free for it
  };
  void reset() { *this = {}; }
  void update(const Drive&, float dt);
  void drape(const Drive&);                    // as it hangs when nothing has moved for a while
  void hold(const Kit&, Instance& body) const; // turns the chest to it and puts both hands on the chain
  void emit(const BellLook&, std::vector<Instance>&, const Instance& like, float alpha) const;     // like: tint, rim and the rest of its owner
  void trail(FrameScene&, glm::vec3 color, float alpha) const;     // what it leaves in the air when it is fast
  glm::vec3 at() const { return bob_; }
  bool there() const { return !chain_.empty(); }
private:
  static constexpr int kPoints = 15;
  void hands(const Drive&, float dt);
  void place(const Drive&, float dt);
  struct Past { glm::vec3 at; float half, age, heat; };
  std::vector<glm::vec3> chain_, was_;         // from the hand to the ring of the clapper
  std::vector<Past> past_;
  glm::vec3 bob_{0}, way_{0, 0, 1}, centre_{0}, right_{-.1f, 0, .45f}, left_{.15f, -.1f, .25f};      // way_: from the ring to the bulb. right_, left_: where the hands are, beside the chest
  float twist_ = 0, held_ = 1, high_ = .3f, spin_ = 0, owed_ = 0;
};
}
