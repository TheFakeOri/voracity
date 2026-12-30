#pragma once
#include <array>
#include <vector>
#include "actor.h"
#include "animator.h"
#include "content.h"
#include "mathx.h"
namespace vor {
// A fighter outside of a fight: stands there, shows its moves and celebrates.
class Performer {
public:
  void set(int def) { if (def != def_) wanted_ = def; }       // comes in once its models are there
  void clear() { *this = {}; }
  void dye(glm::vec3 color) { dye_ = color; }                 // for clothes and metal; black = as they are
  int def() const { return def_; }
  int wanted() const { return wanted_ >= 0 ? wanted_ : def_; }
  bool here() const { return def_ >= 0; }
  void enter() { cue_ = Cue::Enter; }
  void win(const std::string& clip) { cue_ = Cue::Win, clip_ = clip; }      // clip: if the character has no such move of its own
  void fall() { cue_ = Cue::Fall; }
  void show(int slot, int pick) { cue_ = Cue::Ability, slot_ = slot, pick_ = pick; }
  bool busy(const Content&) const;
  void update(const Content&, float dt, float facing);
  void emit(const Content&, std::vector<Instance>&, glm::vec3 at, glm::vec3 rim) const;
private:
  enum class Cue { None, Enter, Win, Fall, Ability };
  void perform(const Content&);
  void play(int clip, float duration, bool stay = false);
  int def_ = -1, wanted_ = -1, slot_ = 0, pick_ = 0, key_ = 1, clipNow_ = -1;
  Cue cue_ = Cue::None;
  std::string clip_;
  glm::vec3 dye_{0};
  Actor actor_;
  Manner manner_;
  Animator anim_;
  float facing_ = 0, shown_ = 0, idle_ = 0, left_ = 0, glow_ = 0;
  float cheers_ = 0;                             // seconds until it celebrates once more, after it has won
  bool stay_ = false, fell_ = false, won_ = false;
  uint32_t eyes_ = 0;                            // for blinking(): another one every time somebody comes in
};

// The place behind the menus: a round slab in a ring of stone teeth, lit by a few fires that nobody sees.
class Stage {
public:
  enum class Shot { Title, Menu, Pick, Versus, Results, Lobby, Portrait };
  void load(Content&);
  void shot(Shot, bool cut = false, bool roomy = false);      // roomy: from farther away, for somebody who loops
  Shot shot() const { return shot_; }
  void own(bool mine) { mine_ = mine; }          // results: whether the one in front is the player
  void update(const Content&, float dt, glm::vec2 pointerNdc);
  void build(FrameScene&, const Content&, glm::vec2 screen) const;
  Performer one, two;                            // two: only in shots of a pair
  struct Place { Performer who; float x = 0, aim = 0; int seat = 0; glm::vec3 rim{0}; };      // metres to the right of the middle, now and soon; whose place it is, 0 = nobody's
  std::array<Place, 6> crew;                     // everybody in a lobby, side by side
  static constexpr float kPerMetre = 900 / 5.436f, kFeet = 92;      // Shot::Lobby in units of a menu: what a metre is, and how far below the middle they stand
  glm::vec3 face{0, 1.6f, .62f};                 // for portraits: to the side, height and size of what they show, metres
  float turn = 0;                                // the player turns the fighter around
private:
  struct View { glm::vec3 eye, target; float fov, side; };     // side: how far to the right of the middle the target stands, as a share of the height of the picture
  View viewOf(Shot) const;
  bool pair() const { return shot_ == Shot::Versus; }
  struct Ember { glm::vec3 pos, vel; float age, life, size; };
  Shot shot_ = Shot::Title;
  bool roomy_ = false;
  View from_{}, now_{};
  float moved_ = 1, time_ = 0, pairShown_ = 0, crewShown_ = 0;
  glm::vec2 sway_{0};
  bool mine_ = true;
  std::vector<Ember> embers_;
  Random random_{77};
  std::vector<Instance> set_;
};
}
