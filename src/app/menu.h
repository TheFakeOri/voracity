#pragma once
#include <string>
#include <vector>
#include "pages.h"
namespace vor {
enum class MenuAction { None, Resume, Restart, GiveUp, Change, Match, Online, ToggleOpponent, Items, Skip, Settings, EndMatch, LeaveMatch, MainMenu };      // Settings stays in here
// The menu over a fight.
class PauseMenu {
public:
  struct Item { MenuAction action; std::string text; };
  bool open() const { return open_; }
  void show() { open_ = true; focus_ = {}; settings_ = false; age_ = 0; }
  void hide() { open_ = false; }
  void setItems(std::string title, std::string over, std::vector<Item>);  // every frame, their words may change
  MenuAction update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, Settings&, float dt);
  void draw(FrameScene&, glm::vec2 screen, const Content&, const RosterEntry& me, const Settings&, const World&, const Fighter&) const;      // the last two: for what the player's abilities do now
  const char* sound() const { return sound_; }
private:
  Box row(int i) const;
  std::string title_, over_;
  std::vector<Item> items_;
  bool open_ = false, settings_ = false;
  float age_ = 0;
  glm::vec2 pointer_{-1};
  Focus focus_;
  SettingsPage page_;
  const char* sound_ = nullptr;
};
}
