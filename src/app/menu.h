#pragma once
#include "hud.h"
namespace vor {
class InputLayer;
enum class MenuAction { None, Resume, ToggleOpponent, Quit };
class PauseMenu {
public:
  bool open() const { return open_; }
  void show() { open_ = true; selected_ = 0; }
  void hide() { open_ = false; }
  MenuAction update(const InputLayer&, glm::vec2 pointerPixels, glm::vec2 screen);
  void draw(FrameScene&, glm::vec2 screen, bool versusBot) const;
private:
  static constexpr int kItems = 3;
  struct Box { glm::vec2 pos, size; };
  static Box panel(glm::vec2 screen);
  static Box item(int i, glm::vec2 screen);
  bool open_ = false;
  int selected_ = 0;
};
}
