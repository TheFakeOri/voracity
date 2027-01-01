#pragma once
#include <vector>
#include "kit.h"
namespace vor {
// The body of a fighter that has a kit: runs in any direction, turns to its aim, layers moves on top and holds things.
class Actor {
public:
  struct Drive { glm::vec2 vel{0}; float aim = 0; bool casting = false; const Move* under = nullptr; float clock = -1; };          // under: goes on beneath all other moves, such as playing a song; clock: seconds that this and standing still go by instead of their own, to keep to a beat; casting: an ability is still going on, so its move stays when the feet move
  struct Cue { enum Kind { SpawnProp, Glow, SwapWeapon } kind; int index = 0; const Move* move = nullptr; };

  void reset(const Kit*, float facing);
  // `pace` stretches the move until its strike and then runs on at normal speed. A null `own` leaves the weapon still.
  // late: seconds since it really began, for a move that is only heard of afterwards.
  void begin(const Move&, float facing, float pace = 1, ClipRef own = {}, bool ability = false, float late = 0);
  void swapTo(int weapon);                                    // the cue arrives when the hands reach the new weapon
  void cancel();                                              // lets go of the current move
  void hold(const Move&, bool repeat);                        // stays in this until something else begins
  void sights(float up) { sights_ = up; }                     // 0..1, how far the weapon is up at the eye
  void update(const Drive&, int weapon, float dt, std::vector<Cue>& due);
  // Instead of that: does the moves of another one, with legs of its own. alone: a move it does not share with the other one but does when it is told to, see reel().
  void mimic(const Actor& lead, const Drive&, float dt, const Move* alone = nullptr);
  void reel(const Move&);

  bool ready() const { return kit_ != nullptr; }
  bool busy() const { return top_.move && !top_.leaving; }
  bool doing(const Move& m) const { return top_.move == &m && !top_.leaving; }
  int nextWeapon() const { return nextWeapon_; }
  float facing() const { return facing_; }
  float looking() const { return facing_ + turn_; }           // where its upper body faces
  int idles() const { return kit_ && size_t(stance_) < kit_->stances.size() ? kit_->stances[size_t(stance_)].idle.clip : -1; }      // the clip in which it stands
  bool whole() const { return top_.move && !top_.leaving && !top_.move->upper; }       // a move has all of its body
  bool emptyHanded() const { return top_.move && top_.move->away && !top_.leaving; }      // what it always carries is put away
  bool bare() const { return top_.move && (top_.move->bare || top_.move->away) && !top_.leaving; }      // the weapon is put away
  float sweep() const { return !top_.move || top_.move->clips.empty() ? 0.f : float(top_.move->sweep) * (top_.first.clip == top_.move->clips.front().clip ? 1 : -1); }      // which way the blade goes
  float height() const;                                       // metres above the ground
  void pose(Instance&) const;
  void holding(std::vector<Instance>& scene, int body, const std::vector<uint8_t>& cards) const; // adds what it holds, on the hand of the instance `body`; cards: Fighter::hand
private:
  // loose: 0..1, how far a move for the whole body has let go of the legs, because the fighter runs meanwhile
  struct Track { const Move* move = nullptr; ClipRef first; float time = 0, pace = 1, weight = 0, loose = 0, over = 0; bool leaving = false, repeat = false, stay = false, ability = false; };
  static constexpr size_t kBelow = 6;
  bool loosens(const Move&) const;                             // whether its legs can run on their own
  void fade(Track&, float dt) const;
  void stride(const Drive&, int weapon, float dt);             // where it looks, and how the legs go
  void addTrack(const Track&, std::vector<ClipLayer>&) const;
  const Kit* kit_ = nullptr;
  Track under_;                                                // see Drive::under
  Track top_;                                                  // the move
  Track reel_;                                                 // see mimic()
  std::vector<Track> below_;                                   // those it has replaced, oldest first, until they have faded
  ClipRef own_;
  float facing_ = 0, turn_ = 0, lock_ = 0, moving_ = 0, phase_ = 0, idle_ = 0, fadeStance_ = 1, dir_[4]{1, 0, 0, 0};
  int stance_ = 0, oldStance_ = 0, weapon_ = 0, nextWeapon_ = -1, uses_ = 0;
  float sights_ = 0;
  uint32_t fired_ = 0;                                         // cues of the move that are done, one bit each
};
}
