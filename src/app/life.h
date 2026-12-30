#pragma once
#include <functional>
#include <vector>
#include "content.h"
#include "mathx.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// What lives in the arena and belongs to nobody: crows that fly up, moths around the fires, glow-worms over the moss, leaves that fall and are kicked up, rings on
// the water. Only a picture. It knows only of those fighters whom the player can see, so nothing here ever tells where somebody hides.
class Life {
public:
  struct Walker { glm::vec2 pos{0}, vel{0}; };                   // a fighter in sight
  void reset(const Content&, const World&);
  void startle(glm::vec2 pos, float radius);                     // something loud, in sight
  void stir(glm::vec2 pos, glm::vec2 vel, float strength);       // somebody goes through the leaves, if there are any
  using Sees = std::function<bool(glm::vec2)>;
  void update(const Content&, const World&, glm::vec2 around, const std::vector<Walker>&, const Sees&, float share, float dt);      // around: where the player looks; sees: whether the fog leaves that place open; share: how much of it a weak machine can show
  const glm::vec2* scared() const { return flew_ > 0 ? &flewAt_ : nullptr; }      // where crows have just been frightened, if any since the last update
  void emit(FrameScene&, const Content&) const;
  static constexpr float kSight = 24;                            // metres from there, beyond which nothing goes on
private:
  struct Crow {
    enum class Does : uint8_t { Stands, Pecks, Hops, Leaves, Away, Lands } does = Does::Stands;
    glm::vec3 pos{0}, from{0}; glm::vec2 to{0}, way{0, 1};
    float facing = 0, time = 0, until = 2, clip = 0, bank = 0, wary = 3, gone = 0;
  };
  struct Leaf { glm::vec3 pos, vel; float age, life, size, turn, spin, seed; bool lies; float shown = 0; bool open = false; };
  struct Worm { glm::vec3 pos; float age, life, seed, shown = 0; bool open = false; };
  struct Drop { glm::vec2 pos; float age, life, size; };
  bool free(const World&, glm::vec2 from, glm::vec2 at) const;
  bool perch(const Content&, const World&, glm::vec2 around, float near, float far, glm::vec2& out);
  void leave(Crow&, glm::vec2 threat);
  void drop(glm::vec3 pos, glm::vec3 vel);
  std::vector<Crow> crows_;
  std::vector<Leaf> leaves_;
  std::vector<Worm> worms_;
  std::vector<Drop> drops_;
  std::vector<glm::vec2> litter_;                                // where fallen leaves lie
  std::vector<glm::vec3> crowns_;                                // of the trees; y: how high
  std::vector<glm::vec3> flames_;
  glm::vec2 around_{0}, half_{0}, flewAt_{0};
  int flew_ = 0;
  int turn_ = 0;
  float time_ = 0, share_ = 1, falls_ = 0, glows_ = 0, rings_ = 0;
  Random random_{911};
};
}
