#pragma once
#include <string>
#include <vector>
#include "pages.h"
namespace vor {
enum class MenuAction { None, Resume, Restart, Change, Match, Online, ToggleOpponent, Items, Settings, EndMatch, LeaveMatch, MainMenu };      // Settings stays in here
// The menu over a fight.
class PauseMenu {
public:
  struct Item { MenuAction action; std::string text; };
  bool open() const { return open_; }
  void show() { open_ = true; focus_ = {}; settings_ = false; age_ = 0; }
  void hide() { open_ = false; }
  void setItems(std::string title, std::string over, std::vector<Item>);  // every frame, their words may change
  MenuAction update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, Settings&, float dt);
  void draw(FrameScene&, glm::vec2 screen, const RosterEntry& me, const std::string& name, const Settings&) const;
  const char* sound() const { return sound_; }
private:
  Box row(int i) const;
  std::string title_, over_;
  std::vector<Item> items_;
  bool open_ = false, settings_ = false;
  float age_ = 0;
  Focus focus_;
  SettingsPage page_;
  const char* sound_ = nullptr;
};
}
