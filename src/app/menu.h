#pragma once
#include <vector>
#include "hud.h"
namespace vor {
class InputLayer;
enum class MenuAction { None, Resume, Online, ToggleOpponent, Sound, SoundLess, SoundMore, LeaveMatch, Quit };   // Less and More: the arrow keys on Sound
class PauseMenu {
public:
  struct Item { MenuAction action; std::string text; };
  bool open() const { return open_; }
  void show() { open_ = true; selected_ = 0; }
  void hide() { open_ = false; }
  void setItems(std::string title, std::vector<Item>);  // every frame, their words may change
  MenuAction update(const InputLayer&, glm::vec2 pointerPixels, glm::vec2 screen);
  void draw(FrameScene&, glm::vec2 screen) const;
  const char* sound() const { return sound_; }          // what the last update should sound like: "move", "press" or null
private:
  struct Box { glm::vec2 pos, size; };
  Box panel(glm::vec2 screen) const;
  Box item(int i, glm::vec2 screen) const;
  std::string title_;
  std::vector<Item> items_;
  bool open_ = false;
  int selected_ = 0;
  const char* sound_ = nullptr;
};
}
