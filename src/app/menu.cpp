#include "menu.h"
#include <GLFW/glfw3.h>
#include "input.h"
namespace vor {
PauseMenu::Box PauseMenu::panel(glm::vec2 screen) {
  const float k = uiScale(screen);
  const glm::vec2 size(420 * k, 330 * k);
  return {glm::round((screen - size) / 2.f), size};
}
PauseMenu::Box PauseMenu::item(int i, glm::vec2 screen) {
  const float k = uiScale(screen);
  const Box p = panel(screen);
  return {p.pos + glm::vec2(30 * k, (98 + 70 * float(i)) * k), {p.size.x - 60 * k, 56 * k}};
}
MenuAction PauseMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen) {
  if (in.keyPressed(GLFW_KEY_ESCAPE)) return MenuAction::Resume;
  if (in.keyPressed(GLFW_KEY_DOWN) || in.keyPressed(GLFW_KEY_S)) selected_ = (selected_ + 1) % kItems;
  if (in.keyPressed(GLFW_KEY_UP) || in.keyPressed(GLFW_KEY_W)) selected_ = (selected_ + kItems - 1) % kItems;
  bool chosen = in.keyPressed(GLFW_KEY_ENTER) || in.keyPressed(GLFW_KEY_KP_ENTER) || in.keyPressed(GLFW_KEY_SPACE);
  for (int i = 0; i < kItems; ++i) {
    const Box b = item(i, screen);
    const bool over = pointer.x >= b.pos.x && pointer.y >= b.pos.y && pointer.x < b.pos.x + b.size.x && pointer.y < b.pos.y + b.size.y;
    if (over && in.mouseMoved()) selected_ = i;       // a resting pointer does not fight the arrow keys
    if (over && in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) { selected_ = i; chosen = true; }
  }
  const bool sideways = in.keyPressed(GLFW_KEY_LEFT) || in.keyPressed(GLFW_KEY_RIGHT) || in.keyPressed(GLFW_KEY_A) || in.keyPressed(GLFW_KEY_D);
  if (selected_ == 1 && (chosen || sideways)) return MenuAction::ToggleOpponent;
  if (!chosen) return MenuAction::None;
  return selected_ == 0 ? MenuAction::Resume : MenuAction::Quit;
}
void PauseMenu::draw(FrameScene& s, glm::vec2 screen, bool versusBot) const {
  const float k = uiScale(screen);
  auto rect = [&](glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius) { UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius; s.rects.push_back(r); };
  rect({0, 0}, screen, {.01f, .012f, .02f, .55f}, 0);
  const Box p = panel(screen);
  rect(p.pos - 2 * k, p.size + 4 * k, {.3f, .34f, .42f, .7f}, 16 * k);
  rect(p.pos, p.size, {.045f, .054f, .078f, .97f}, 14 * k);
  label(s, {screen.x / 2, p.pos.y + 32 * k}, 34 * k, {.94f, .96f, .98f, 1}, "Paused", 1);
  const std::string names[kItems] = {"Resume", versusBot ? "Opponent: bot" : "Opponent: training dummy", "Quit"};
  for (int i = 0; i < kItems; ++i) {
    const Box b = item(i, screen);
    const bool on = i == selected_;
    if (on) rect(b.pos - 2 * k, b.size + 4 * k, {1.f, .72f, .32f, 1}, 11 * k);
    rect(b.pos, b.size, on ? glm::vec4(.17f, .15f, .13f, 1) : glm::vec4(.085f, .1f, .14f, 1), 9 * k);
    label(s, {screen.x / 2, b.pos.y + b.size.y / 2 - 13 * k}, 22 * k, on ? glm::vec4(1.f, .88f, .62f, 1) : glm::vec4(.85f, .88f, .93f, 1), names[i], 1);
  }
}
}
