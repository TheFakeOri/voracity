#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "roster.h"
#include "sim/sim.h"
#include "ui.h"
#include "view_camera.h"
namespace vor {
struct HudMode {
  bool versus = false, online = false;                 // versus: there is somebody who fights back, so the score counts
  std::string opponent;                                // "Bot", or the name of the other player
  int ping = 0;                                        // online, milliseconds
  float waiting = 0;                                   // online, seconds the game has stood still because nothing comes from the opponent
  std::string loading{};                               // the character that was chosen and still loads
  int held = -1;                                       // the slot whose choices the wheel turns through, while its key is down
  bool moves = false;                                  // lists the abilities
  int victor = -1;                                     // the camera shows this fighter, who has won
  bool numbers = true;                                 // damage as numbers
};
struct HealthView { float chip = 1, hold = 0; };       // the pale part of the bar that follows a hit after a moment

class Hud {
public:
  static constexpr float kEnding = 1.5f;               // seconds after the last blow until the camera goes to the winner
  void reset();
  void damage(glm::vec3 pos, float amount, bool toPlayer, float side);   // side: 1 right of the health bar, -1 left
  void gain(glm::vec3 pos, float amount, bool shield);  // health or a shield
  void word(glm::vec3 pos, const char* text);          // rises like a number
  void roundWon(int winningTeam, int playerTeam);      // -1 = draw
  void roundStarted();
  void update(float dt, const World&, int player);

  static float barRoom(int which, glm::vec2 screen);   // pixels a bar needs, 0 across, 1 down
  void bar(FrameScene&, glm::vec2 at, glm::vec2 screen, bool own, const CharacterDef&, const Fighter&, const HealthView&, const char* state) const;   // over a head; state replaces the name, or null
  void draw(FrameScene&, const ViewCamera&, glm::vec2 screen, const Content&, const Roster&, const World&, int player, const HudMode&) const;
private:
  struct Number { glm::vec3 pos; float amount, drift, age; bool toPlayer; float side; const char* text = nullptr; int gain = 0; };       // gain: 1 health, 2 shield
  void numbers(Ui&, const ViewCamera&, glm::vec2 screen, const HudMode&) const;
  void abilities(Ui&, const World&, const Fighter&, const CharacterLook&, const HudMode&) const;
  void choices(Ui&, glm::vec2 bottom, const World&, const Fighter&, const CharacterLook&, int slot, float alpha) const;
  void state(Ui&, glm::vec2 centre, const Fighter&) const;
  void rage(Ui&, glm::vec2 bottom, const Fighter&, const CharacterLook&) const;
  void score(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void opening(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void ending(Ui&, const Content&, const World&, int player, const HudMode&) const;
  void banners(Ui&, const World&, int player) const;
  std::vector<Number> numbers_;
  float ready_[SlotCount]{}, wasCooling_[SlotCount]{};
  float time_ = 0, flare_ = 0;                         // flare: the meter has just filled up
  bool wasEnraged_ = false;
  int weapon_ = 0; float turned_ = 0;                  // the weapon in hand, and how long its neighbours are still shown after changing it
  float fight_ = 0, banner_ = 0, hunger_ = -1;         // hunger_: seconds since it began
  float foe_ = 1, foeSeen_ = 1, foeChip_ = 1, mineChip_ = 1;             // the opponent's health when last seen; how clearly it is in view
  int bannerKind_ = 0;                                 // 1 won, 2 lost, 3 draw
  float clock_ = 0;                                    // what is left of the round, or was when it ended
  int spread_ = 0;
};
void drawSoundOff(FrameScene&, glm::vec2 screen);
void drawStats(FrameScene&, glm::vec2 screen, float frameMs, const std::string& device);
}
