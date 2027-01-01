#pragma once
#include <vector>
#include <glm/gtc/quaternion.hpp>
#include "content.h"
#include "effects.h"
#include "mathx.h"
namespace vor {
// What broken objects of the arena look like: their models fall apart into stones and planks that fly, tumble and come to rest as rubble. It follows the
// damage in the world whatever happened in between, and only takes from the events which way things fly.
class Wreckage {
public:
  void reset(const Content&, const World&);                 // whatever is broken already lies there
  void blow(const Event&);                                  // Battered and Crumbled, and for crates Dented and Smashed
  void update(const World&, Effects&, float dt);
  void emit(FrameScene&) const;
  void boxes(FrameScene&) const;                            // the crates that stand
  void page(Content&, const World&) const;                   // the same on the flat page, which shows no rubble
  const std::vector<Wall>& walls() const { return left_.walls(); }      // of the arena, as far as they stand
private:
  struct Blow { int piece; glm::vec2 pos, dir; float force; };
  struct Bit {                                               // one chunk of a model
    enum State : uint8_t { Stands, Waits, Flies, Lies, Gone } state = Stands;
    int piece = -1, other = -1;                              // goes with this piece of the arena, and with that one if it spans from one to the other
    glm::vec3 home{0}, half{0}, pos{0}, vel{0}, axis{0, 1, 0}, crack{0};
    glm::quat turn{1, 0, 0, 0}, rest{1, 0, 0, 0};
    float volume = 0, order = 0, spin = 0, age = 0, delay = 0, keep = 1e9f, size = 1, floor = 0;   // order: 0 is the first to fall while the rest still stands; keep: seconds it lies around
    int bounces = 0;
  };
  struct Ruin {                                              // a prop that isn't whole any more
    int prop = -1, stands = -1, crate = -1; Stuff stuff = Stuff::None; Instance shown; glm::mat4 back{1};
    std::vector<Bit> bits; std::vector<int> pieces; std::vector<float> share;      // share: of its health that each of the pieces had last time
    bool moving = true, topples = false; float lean = 0, swing = 0; glm::vec3 foot{0}; glm::vec2 over{0, 1};      // topples: goes over in one piece, around `foot`
    std::vector<float> heap; glm::vec2 corner{0}; int across = 0, down = 0;         // heap: how high the rubble lies, in squares
  };
  struct Box { Crate at; float age = 1, rock = 0; glm::vec2 way{0, 1}; };      // age: seconds since it turned up; rock: how much it still shakes from a blow
  Instance shown(const Box&) const;
  void fall(const Box&, const Blow*);
  void crates(const World&, float dt);
  void follow(const World&, Effects&, bool quiet);
  Ruin raise(const World&, int prop) const;
  void gather(Ruin&, const World&) const;                   // the bits of its model
  void loosen(Ruin&, const World&, bool quiet);
  void let(Ruin&, Bit&, const Blow*);
  void move(Ruin&, float dt, Effects*);
  void land(Ruin&, Bit&);
  float& height(Ruin&, glm::vec2);
  void pose(Ruin&) const;
  const Content* content_ = nullptr;
  std::vector<std::vector<int>> shows_;                      // of each piece: the props that show it or hang on it
  std::vector<Damage> seen_; std::vector<Ruin> ruins_; std::vector<Blow> blows_, knocks_; std::vector<Box> boxes_; int round_ = 0;      // knocks_: Blow::piece is the id of a crate
  std::vector<uint32_t> gone_;
  Obstacles left_;
  const World* world_ = nullptr;                             // only during update()
  float none_ = 0;
  mutable Random rng_{0x7a31c5u};
};
}
