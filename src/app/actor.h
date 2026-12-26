#pragma once
#include <vector>
#include "kit.h"
namespace vor {
// The body of a fighter that has a kit: runs in any direction, turns to its aim, layers moves on top and holds things.
class Actor {
public:
  struct Drive { glm::vec2 vel{0}; float aim = 0; bool casting = false; };          // casting: an ability is still going on, so its move stays when the feet move
  struct Cue { enum Kind { SpawnProp, Glow, SwapWeapon } kind; int index = 0; const Move* move = nullptr; };

  void reset(const Kit*, float facing);
  // `pace` stretches the move until its strike and then runs on at normal speed. A null `own` leaves the weapon still.
  void begin(const Move&, float facing, float pace = 1, ClipRef own = {}, bool ability = false);
  void swapTo(int weapon);                                    // the cue arrives when the hands reach the new weapon
  void cancel();                                              // lets go of the current move
  void hold(const Move&, bool repeat);                        // stays in this until something else begins
  void update(const Drive&, int weapon, float dt, std::vector<Cue>& due);

  bool ready() const { return kit_ != nullptr; }
  bool busy() const { return top_.move && !top_.leaving; }
  bool doing(const Move& m) const { return top_.move == &m && !top_.leaving; }
  int nextWeapon() const { return nextWeapon_; }
  float facing() const { return facing_; }
  float looking() const { return facing_ + turn_; }           // where its upper body faces
  bool emptyHanded() const { return top_.move && top_.move->away && !top_.leaving; }      // what it always carries is put away
  bool bare() const { return top_.move && (top_.move->bare || top_.move->away) && !top_.leaving; }      // the weapon is put away
  float height() const;                                       // metres above the ground
  void pose(Instance&) const;
  void holding(std::vector<Instance>& scene, int body, const std::vector<uint8_t>& cards) const; // adds what it holds, on the hand of the instance `body`; cards: Fighter::hand
private:
  struct Track { const Move* move = nullptr; ClipRef first; float time = 0, pace = 1, weight = 0; bool leaving = false, repeat = false, stay = false, ability = false; };
  void fade(Track&, float dt) const;
  void addTrack(const Track&, std::vector<ClipLayer>&) const;
  const Kit* kit_ = nullptr;
  Track top_, below_;                                          // the move, and the one it replaces
  ClipRef own_;
  float facing_ = 0, turn_ = 0, lock_ = 0, moving_ = 0, phase_ = 0, idle_ = 0, fadeStance_ = 1, dir_[4]{1, 0, 0, 0};
  int stance_ = 0, oldStance_ = 0, weapon_ = 0, nextWeapon_ = -1, uses_ = 0;
  uint32_t fired_ = 0;                                         // cues of the move that are done, one bit each
};
}
