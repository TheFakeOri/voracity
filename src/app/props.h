#pragma once
#include <vector>
#include "effects.h"
#include "kit.h"
namespace vor {
// Things that moves leave in the world: walls, traps, chests, summoned monsters. They act out their steps and are only for show:
// nothing here blocks, hurts or is known to the simulation.
class Props {
public:
  void clear() { props_.clear(); lobs_.clear(); clouds_.clear(); }
  void spawn(const Kit&, int kind, int owner, glm::vec2 pos, float yaw);
  void lob(const Kit&, const Lob&, int owner, glm::vec3 from, glm::vec3 to);
  ModelId grab(glm::vec2 from, float reach);                   // takes the nearest loot away and says what it was; -1 = nothing near
  void prompt(const Kit&, const Prompt&, int owner);
  void update(float dt, const World&, Effects&);
  void emit(FrameScene&, const World&, int viewer, bool seeAll, bool quiet = false) const;   // quiet: only what stands still
private:
  struct Prop { const Kit* kit; int kind, owner; glm::vec3 pos; float yaw; size_t step = 0; float time = 0, age = 0, gone = -1; uint32_t looted = 0; const PropKind& def() const { return kit->props[size_t(kind)]; } };
  struct Flight { const Kit* kit; Lob lob; int owner; glm::vec3 from, to; float age = 0; };
  struct Cloud { glm::vec2 pos; float age = 0, debt = 0; };
  void next(Prop&);
  std::vector<Prop> props_; std::vector<Flight> lobs_; std::vector<Cloud> clouds_;
  Random rng_{0x7a11u};
};
}
