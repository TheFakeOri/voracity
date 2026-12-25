#pragma once
#include <functional>
#include <string>
#include <vector>
#include "render/renderer.h"
#include "sim/sim.h"
#include "view_camera.h"
namespace vor {
using TextMeasure = std::function<glm::vec2(const std::string&, float)>;
float uiScale(glm::vec2 screen);
struct CharacterLook;
struct Content;
struct Kit;
const char* rarityName(int rarity);
glm::vec3 rarityColor(int rarity);
struct HudMode {
  bool versus = false, online = false;                 // versus: there is somebody who fights back, so the score counts
  std::string opponent;
  int ping = 0;                                        // online, milliseconds
  float waiting = 0;                                   // online, seconds the game has stood still because nothing comes from the opponent
  std::string loading{};                               // the character that was chosen and still loads
  int held = -1;                                       // the slot whose choices the wheel turns through, while its key is down
  bool drafting = false;                               // choosing one of the new cards
};
struct HealthView { float chip = 1, hold = 0; };       // the pale part of the bar that follows a hit after a moment

class Hud {
public:
  void reset();
  void damage(glm::vec3 pos, float amount, DamageType, bool toPlayer, float side);   // side: 1 right of the health bar, -1 left
  void gain(glm::vec3 pos, float amount, bool shield);  // health or a shield
  void word(glm::vec3 pos, const char* text);          // rises like a number
  void note(const std::string& text, glm::vec3 color); // a line above the health for a while: what was found
  void roundWon(int winningTeam, int playerTeam);      // -1 = draw
  void roundStarted();
  void update(float dt, const World&, int player);

  static glm::vec3 sideColor(bool own);
  static glm::vec2 barRoom(glm::vec2 screen, const Fighter&);
  void bar(FrameScene&, glm::vec2 at, glm::vec2 screen, bool own, const World&, const Content&, const Fighter&, const HealthView&, const char* state) const;   // state replaces the name, or null
  void draw(FrameScene&, const ViewCamera&, glm::vec2 screen, const TextMeasure&, const World&, int player, const HudMode&, const Content&) const;
private:
  struct Number { glm::vec3 pos; float amount, drift, age; bool toPlayer; float side; const char* text = nullptr; int gain = 0; DamageType type = DamageType::Physical; };       // gain: 1 health, 2 shield
  void abilities(FrameScene&, glm::vec2 screen, const World&, const Fighter&, const Content&, const HudMode&, const TextMeasure&) const;
  void choices(FrameScene&, glm::vec2 bottom, float k, const World&, const Fighter&, const CharacterLook&, int slot, float alpha) const;
  struct Panel {                                       // a place that other marks keep clear of
    glm::vec2 pos{0}, size{0};
    bool covers(glm::vec2 at, glm::vec2 half) const { return size.x > 0 && at.x + half.x > pos.x && at.x - half.x < pos.x + size.x && at.y + half.y > pos.y && at.y - half.y < pos.y + size.y; }
  };
  void finds(FrameScene&, const ViewCamera&, glm::vec2 screen, float k, const TextMeasure&, const World&, const Fighter&, const Kit*, const Panel& help) const;   // names of weapons on the ground, and the way to chests
  void state(FrameScene&, glm::vec2 left, float k, const TextMeasure&, const World&, const Content&, const Fighter&) const;
  void rage(FrameScene&, glm::vec2 centre, float k, const Fighter&, const CharacterLook&) const;
  Panel hint(FrameScene&, glm::vec2 screen, const TextMeasure&, const CharacterDef&, const HudMode&) const;
  void cards(FrameScene&, glm::vec2 screen, float k, const TextMeasure&, const World&, const Fighter&, const CharacterLook&, const HudMode&) const;
  void card(FrameScene&, glm::vec2 pos, float width, int picture, float tone, float alpha, glm::vec4 edge, float border) const;
  std::string price(const World&, const std::vector<std::string>& asked) const;
  static float paragraph(FrameScene&, glm::vec2 pos, float width, float size, glm::vec4 color, const std::string&, const TextMeasure&);   // returns where the next line would go
  std::vector<Number> numbers_;
  struct Note { std::string text; glm::vec3 color; float age = 0; };
  std::vector<Note> notes_;
  struct Held { uint8_t code; float age = 0, x = -1; };  // x: its place in the hand, -1 = still in the deck
  std::vector<Held> held_, played_;                      // the hand in order, and cards that have just left it
  float ready_[SlotCount]{}, wasCooling_[SlotCount]{};
  float time_ = 0, flare_ = 0;                         // flare: the meter has just filled up
  bool wasEnraged_ = false;
  int weapon_ = 0; float turned_ = 0;                  // the weapon in hand, and how long its neighbours are still shown after changing it
  float hintTime_ = 0, fight_ = 0, banner_ = 0;
  bool left_ = true;                                   // the player starts on the left
  int bannerKind_ = 0;                                 // 1 won, 2 lost, 3 draw
  int spread_ = 0;
};
void drawSoundOff(FrameScene&, glm::vec2 screen);
void drawStats(FrameScene&, glm::vec2 screen, float frameMs, const std::string& device);
void label(FrameScene&, glm::vec2 pos, float size, glm::vec4 color, const std::string& text, int align = 0);
}
