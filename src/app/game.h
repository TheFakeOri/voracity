#pragma once
#include <memory>
#include <string>
#include <vector>
#include "animator.h"
#include "content.h"
#include "effects.h"
#include "hud.h"
#include "net/rollback.h"
#include "view_camera.h"
namespace vor {
class InputLayer;
class Sounds;
// Runs the simulation and turns its state and events into a scene.
class Game {
public:
  Game(const Content& content, bool versusBot, uint32_t seed, bool log, Sounds* sounds = nullptr);
  void newMatch();
  void nextCharacter();
  void nextOpponent();                   // any character can face any other, itself included
  void setVersusBot(bool);
  bool versusBot() const { return versusBot_; }
  int character() const { return character_; }

  // Online the world belongs to the match, which both players' commands move on.
  void startOnline(net::Rollback&, const std::string& opponent);
  void endOnline();                      // back to an offline match
  bool online() const { return match_ != nullptr; }
  void catchUp();                        // once per frame, when the opponent's commands have been read
  void setLine(int ping, float waiting) { mode_.ping = ping; mode_.waiting = waiting; }     // for the display: milliseconds, seconds without a word

  void collectInput(const InputLayer&, glm::vec2 pointerNdc);   // once per frame, before the steps
  void idle();                                                  // instead of it while a menu is open: hands off the controls
  bool step();                                                  // one fixed simulation step; false = the opponent's commands are missing, try again later
  void update(float dt, float alpha, glm::vec2 pointerNdc);     // visuals; alpha = position between the last two steps
  void setAspect(float aspect) { camera_.setAspect(aspect); }
  void build(FrameScene&, glm::vec2 screen, const TextMeasure&, bool showHud) const;
private:
  struct FighterView {
    glm::vec2 before{0}, pos{0}, vel{0};      // before = previous step, pos = interpolated
    float facingBefore = 0, facing = 0;
    glm::vec2 off{0};                         // online: how far the picture still is from a corrected position
    float offTurn = 0;
    float legs = 0, stride = 0, running = 0;  // how far the legs turn away from the facing, their place in the run cycle, 1 = legs run on their own
    bool backwards = false;
    Animator anim;
    int castKey = 0;                          // changes with every cast so repeated attacks restart their clip
    float castShown = 0, castFor = 0;         // visual cast clock and the length of the cast it follows
    int castSlot = -1;
    float stop = 0, flash = 0, dead = -1, appear = 1, hitAnim = 0, step = 0, streak = 0;
    int hitKey = 0, fired = 0;
    float landed = 0;                         // touching down after a leap
    float roar = 0, glow = 0, cycle = 0;      // seconds of the roar left, how much the rage shows, length of the run clip in use
    float pelted = 0;                         // damage of the last moment by pellets, which only stagger together
    glm::vec2 lean{0}, jolt{0}, dashDir{0, 1};
    FxStyle dashStyle;
    HealthView health;
    float seen = 1;                           // 0 hidden in the fog of war, 1 in view
  };
  struct Ghost { Instance instance; float age = 0; };
  struct ShotBefore { int id; glm::vec2 pos; };
  void begin();                               // a new world: everything seen until now is gone
  void remember();                            // positions before a step
  void show(const std::vector<Event>&);
  void handle(const Event&);
  bool inView(glm::vec2 pos) const;           // for the player
  void animate(size_t index, float dt);
  void addGhost(size_t index);
  Instance fighterInstance(size_t index) const;
  const ClipSet& clipsOf(const Fighter&) const;
  glm::vec2 shotPos(const Projectile&) const;
  void echoes(FrameScene&) const;             // shadows that repeat a dash
  glm::vec2 muzzleOf(int fighter) const;
  glm::vec3 lobPos(const Lob&) const;
  void throws(FrameScene&) const;             // things in the air, their landing marks and burning ground
  void telegraphs(FrameScene&, const Fighter&, const FighterView&) const;
  float clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const;
  FxStyle eventStyle(const Event&) const;
  void logEvent(const Event&) const;
  glm::vec3 teamColor(int team) const;        // your own team is always the blue one

  const Content& content_;
  std::unique_ptr<World> offline_;
  net::Rollback* match_ = nullptr;
  const World* world_ = nullptr;              // whichever is being played
  std::vector<FighterView> views_;
  std::vector<ShotBefore> shotsBefore_;
  std::vector<Ghost> ghosts_;
  Effects effects_;
  ViewCamera camera_;
  Hud hud_;
  Sounds* sounds_ = nullptr;
  Input input_;
  float latched_[SlotCount]{};                // seconds a press still counts as held, so a tap during a swing is not lost
  int character_ = 0, opponent_ = 1;
  bool versusBot_, log_;
  HudMode mode_;
  uint32_t seed_;
  int matches_ = 0;
  uint64_t steps_ = 0;
  float fog_ = 1;                             // fog of war lifts between rounds
  float alpha_ = 1, time_ = 0, hurt_ = 0;
  glm::vec2 aim_{0, 1};
  int me_ = 0;                                // the fighter of this player
};
}
