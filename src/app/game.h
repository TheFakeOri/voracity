#pragma once
#include <memory>
#include <string>
#include <vector>
#include "actor.h"
#include "animator.h"
#include "content.h"
#include "effects.h"
#include "hud.h"
#include "props.h"
#include "view_camera.h"
namespace vor {
class InputLayer;
// Runs the simulation and turns its state and events into a scene.
class Game {
public:
  Game(Content& content, bool versusBot, uint32_t seed, bool log);
  void newMatch();
  void setCharacter(int index);          // ignored when there is no such character
  void setOpponent(int index);
  void loadInBackground() { patient_ = false; }                 // keep playing while the models of a new choice load
  void setVersusBot(bool);
  bool versusBot() const { return versusBot_; }

  void collectInput(const InputLayer&, glm::vec2 pointerNdc);   // once per frame, before the steps
  void step();                                                  // one fixed simulation step
  void update(float dt, float alpha, glm::vec2 pointerNdc);     // visuals; alpha = position between the last two steps
  void setAspect(float aspect) { camera_.setAspect(aspect); }
  void setZoom(float zoom) { camera_.setZoom(zoom); camera_.snap(views_[kPlayer].pos); }
  void build(FrameScene&, glm::vec2 screen, const TextMeasure&, bool showHud) const;
private:
  struct FighterView {
    glm::vec2 before{0}, pos{0}, vel{0};      // before = previous step, pos = interpolated
    float facingBefore = 0, facing = 0;
    Animator anim;
    int castKey = 0;                          // changes with every cast so repeated attacks restart their clip
    float castShown = 0, castFor = 0;         // visual cast clock and the length of the cast it follows
    int castSlot = -1;
    float stop = 0, flash = 0, dead = -1, appear = 1, hitAnim = 0, step = 0, streak = 0;
    int hitKey = 0, fired = 0;
    glm::vec2 lean{0}, jolt{0}, dashDir{0, 1};
    FxStyle dashStyle;
    HealthView health;
    float seen = 1;                           // 0 hidden in the fog of war, 1 in view
    Actor actor;                              // in charge of the body when the character has a kit
    float engaged = 0;                        // seconds it still watches its aim
    glm::vec2 target{0};                      // where its last ability was aimed
    float lit = 0;                            // seconds a hand light has been on it, up to 7; only for show
    float breath = 0;                         // until it can be heard again while it stands still
  };
  struct Noise { glm::vec2 pos; float loud, age, life, seed; bool gold; };
  struct Ghost { Instance instance; float age = 0; };
  struct ShotBefore { int id; glm::vec2 pos; };
  const Move* moveOf(size_t index, int slot) const;   // null without a kit
  void choose(int character, int opponent);
  void handle(const Event&);
  bool inView(glm::vec2 pos) const;           // for the player
  void animate(size_t index, float dt);
  void animateActor(size_t index, float dt);
  void perform(size_t index, const Actor::Cue&);
  void useKit(const InputLayer&);             // the player's kit keys
  const Kit* kit(size_t index) const { return content_.kits[size_t(world_->fighters()[index].def)].get(); }
  float aimOf(size_t index) const;
  void addGhost(size_t index);
  void noise(int fighter, glm::vec2 pos, float loud);   // something the player's hearing could pick up
  void shine(float dt);                       // hand lights on the fighters they reach
  Instance fighterInstance(size_t index) const;
  void telegraphs(FrameScene&, const Fighter&, const FighterView&) const;
  float clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const;
  FxStyle eventStyle(const Event&) const;
  void logEvent(const Event&) const;
  glm::vec3 teamColor(int team) const;

  Content& content_;
  std::unique_ptr<World> world_;
  std::vector<FighterView> views_;
  std::vector<ShotBefore> shotsBefore_;
  std::vector<Instance> shots_;               // projectiles with a model
  std::vector<Actor::Cue> cues_;
  std::vector<Ghost> ghosts_;
  std::vector<Noise> noises_;
  Effects effects_;
  Props props_;
  ViewCamera camera_;
  Hud hud_;
  Input input_;
  float latched_[SlotCount]{};                // seconds a press still counts as held, so a tap during a swing is not lost
  int character_ = 0, opponent_ = 1, action_ = 0;
  int nextCharacter_ = -1, nextOpponent_ = -1;                  // chosen, but still loading
  bool versusBot_, log_, patient_ = true;
  uint32_t seed_;
  int matches_ = 0;
  uint64_t steps_ = 0, wanted_ = 0;            // wanted_: until when a press of E waits for its turn
  int reachFor_ = -1;                          // the weapon the player is changing to
  float hears_ = 0, hearing_ = 0, echo_ = 1e3f;   // seconds left of seeing by ear, how far it has faded in, time since the last echo
  float fog_ = 1;                             // fog of war lifts between rounds
  float alpha_ = 1, time_ = 0, hurt_ = 0;
  glm::vec2 aim_{0, 1};
  static constexpr int kPlayer = 0;
};
}
