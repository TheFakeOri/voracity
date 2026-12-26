#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "roster.h"
#include "sim/sim.h"
#include "ui.h"
#include "view_camera.h"
namespace vor {
struct Kit;
const char* rarityName(int rarity);
glm::vec3 rarityColor(int rarity);
struct HudMode {
  bool versus = false, online = false;                 // versus: there is somebody who fights back, so the score counts
  std::string opponent;                                // "Bot", or the name of the other player
  int ping = 0;                                        // online, milliseconds
  float waiting = 0;                                   // online, seconds the game has stood still because nothing comes from the opponent
  std::string loading{};                               // the character that was chosen and still loads
  int held = -1;                                       // the slot whose choices the wheel turns through, while its key is down
  bool drafting = false;                               // choosing one of the new cards
  bool moves = false;                                  // lists the abilities
  int victor = -1;                                     // the camera shows this fighter, who has won
  bool numbers = true;                                 // damage as numbers
  bool queued[kInputSlots]{};                          // pressed already, and follows after the move that is going on
};
struct HealthView { float chip = 1, hold = 0; };       // the pale part of the bar that follows a hit after a moment

class Hud {
public:
  static constexpr float kEnding = 1.5f;               // seconds after the last blow until the camera goes to the winner
  void reset();
  void damage(glm::vec3 pos, float amount, DamageType, bool toPlayer, float side);   // side: 1 right of the health bar, -1 left
  void gain(glm::vec3 pos, float amount, bool shield);  // health or a shield
  void word(glm::vec3 pos, const char* text);          // rises like a number
  void note(const std::string& text, glm::vec3 color); // a line above the health for a while: what was found
  void refuse(int slot, const char* why);              // the key of this ability can do nothing now
  void broken(int slot);                               // its cast was interrupted
  void roundWon(int winningTeam, int playerTeam);      // -1 = draw
  void roundStarted();
  void update(float dt, const World&, int player);

  static glm::vec2 barRoom(glm::vec2 screen, const Fighter&);    // pixels a bar needs
  void bar(FrameScene&, glm::vec2 at, glm::vec2 screen, bool own, const World&, const Content&, const Fighter&, const HealthView&, const char* state) const;   // over a head; state replaces the name, or null
  void draw(FrameScene&, const ViewCamera&, glm::vec2 screen, const Content&, const Roster&, const World&, int player, const HudMode&) const;
private:
  struct Number { glm::vec3 pos; float amount, drift, age; bool toPlayer; float side; const char* text = nullptr; int gain = 0; DamageType type = DamageType::Physical; };       // gain: 1 health, 2 shield
  void numbers(Ui&, const ViewCamera&, glm::vec2 screen, const HudMode&) const;
  void abilities(Ui&, const Content&, const World&, const Fighter&, const HudMode&) const;
  void choices(Ui&, glm::vec2 bottom, const World&, const Fighter&, const CharacterLook&, int slot, float alpha) const;
  void state(Ui&, glm::vec2 centre, const Content&, const World&, const Fighter&) const;
  void finds(Ui&, const ViewCamera&, glm::vec2 screen, const World&, const Fighter&, const Kit*, const Box& taken) const;   // names of weapons on the ground, and the way to chests; taken: a place to keep clear of
  void cards(Ui&, const World&, const Fighter&, const CharacterLook&, const HudMode&) const;
  void card(Ui&, glm::vec2 pos, float width, int picture, float tone, glm::vec4 edge, float border) const;
  std::string price(const World&, const std::vector<std::string>& asked) const;
  void rage(Ui&, glm::vec2 bottom, const Fighter&, const CharacterLook&) const;
  void score(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void opening(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void ending(Ui&, const Content&, const World&, int player, const HudMode&) const;
  void banners(Ui&, const World&, int player) const;
  std::vector<Number> numbers_;
  struct Note { std::string text; glm::vec3 color; float age = 0; };
  std::vector<Note> notes_;
  struct Held { uint8_t code; float age = 0, x = -1; };  // x: its place in the hand, -1 = still in the deck
  std::vector<Held> held_, played_;                      // the hand in order, and cards that have just left it
  float ready_[SlotCount]{}, wasCooling_[SlotCount]{}, refused_[SlotCount]{};      // refused_: 1 when the key was pressed in vain, then falls
  const char* why_[SlotCount]{};
  int wasPick_[SlotCount]{};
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
