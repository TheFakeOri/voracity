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
struct HealthView { float chip = 1, hold = 0; };       // the pale part of the bar that follows a hit after a moment

struct KitView { std::string weapon, action, group, loading; int weapons = 0, characters = 2; };   // what the kit keys do right now; empty = no such key
class Hud {
public:
  void reset();
  void damage(glm::vec3 pos, float amount, bool toPlayer, float side);   // side: 1 right of the health bar, -1 left
  void roundWon(int winningTeam, int playerTeam);      // -1 = draw
  void roundStarted();
  void update(float dt, const World&, int player);

  static glm::vec2 barRoom(glm::vec2 screen);
  void bar(FrameScene&, glm::vec2 at, glm::vec2 screen, const std::string& name, float health, float maxHealth,
           const HealthView&, glm::vec3 color, bool stunned) const;
  void draw(FrameScene&, const ViewCamera&, glm::vec2 screen, const TextMeasure&, const World&, int player, bool versusBot, const KitView&) const;
private:
  struct Number { glm::vec3 pos; float amount, drift, age; bool toPlayer; float side; };
  void abilities(FrameScene&, glm::vec2 screen, const World&, const Fighter&) const;
  void hint(FrameScene&, glm::vec2 screen, const TextMeasure&, const World&, const Fighter&, bool versusBot, const KitView&) const;
  void kitPanel(FrameScene&, glm::vec2 screen, const TextMeasure&, const KitView&) const;
  std::vector<Number> numbers_;
  float ready_[SlotCount]{}, wasCooling_[SlotCount]{};
  float hintTime_ = 0, fight_ = 0, banner_ = 0;
  int bannerKind_ = 0;                                 // 1 won, 2 lost, 3 draw
  int spread_ = 0;
};
void drawStats(FrameScene&, glm::vec2 screen, float frameMs, const std::string& device);
void label(FrameScene&, glm::vec2 pos, float size, glm::vec4 color, const std::string& text, int align = 0);
}
