#include "menu.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include "input.h"
namespace vor {
void PauseMenu::setItems(std::string title, std::vector<Item> items) {
  title_ = std::move(title);
  items_ = std::move(items);
  selected_ = std::clamp(selected_, 0, std::max(0, int(items_.size()) - 1));
}
PauseMenu::Box PauseMenu::panel(glm::vec2 screen) const {
  const float k = uiScale(screen);
  const glm::vec2 size(420 * k, (120 + 70 * float(items_.size())) * k);
  return {glm::round((screen - size) / 2.f), size};
}
PauseMenu::Box PauseMenu::item(int i, glm::vec2 screen) const {
  const float k = uiScale(screen);
  const Box p = panel(screen);
  return {p.pos + glm::vec2(30 * k, (98 + 70 * float(i)) * k), {p.size.x - 60 * k, 56 * k}};
}
MenuAction PauseMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen) {
  sound_ = nullptr;
  if (in.keyPressed(GLFW_KEY_ESCAPE) || items_.empty()) { sound_ = "press"; return MenuAction::Resume; }
  const int count = int(items_.size()), before = selected_;
  if (in.keyPressed(GLFW_KEY_DOWN) || in.keyPressed(GLFW_KEY_S)) selected_ = (selected_ + 1) % count;
  if (in.keyPressed(GLFW_KEY_UP) || in.keyPressed(GLFW_KEY_W)) selected_ = (selected_ + count - 1) % count;
  bool chosen = in.keyPressed(GLFW_KEY_ENTER) || in.keyPressed(GLFW_KEY_KP_ENTER) || in.keyPressed(GLFW_KEY_SPACE);
  for (int i = 0; i < count; ++i) {
    const Box b = item(i, screen);
    const bool over = pointer.x >= b.pos.x && pointer.y >= b.pos.y && pointer.x < b.pos.x + b.size.x && pointer.y < b.pos.y + b.size.y;
    if (over && in.mouseMoved()) selected_ = i;       // a resting pointer does not fight the arrow keys
    if (over && in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) { selected_ = i; chosen = true; }
  }
  const bool less = in.keyPressed(GLFW_KEY_LEFT) || in.keyPressed(GLFW_KEY_A), more = in.keyPressed(GLFW_KEY_RIGHT) || in.keyPressed(GLFW_KEY_D);
  MenuAction action = items_[size_t(selected_)].action;
  if (!chosen && (less || more)) {
    if (action == MenuAction::Sound) action = less ? MenuAction::SoundLess : MenuAction::SoundMore, chosen = true;
    else chosen = action == MenuAction::ToggleOpponent;
  }
  sound_ = chosen ? "press" : selected_ != before ? "move" : nullptr;
  return chosen ? action : MenuAction::None;
}
void PauseMenu::draw(FrameScene& s, glm::vec2 screen) const {
  const float k = uiScale(screen);
  auto rect = [&](glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius) { UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius; s.rects.push_back(r); };
  rect({0, 0}, screen, {.01f, .012f, .02f, .55f}, 0);
  const Box p = panel(screen);
  rect(p.pos - 2 * k, p.size + 4 * k, {.3f, .34f, .42f, .7f}, 16 * k);
  rect(p.pos, p.size, {.045f, .054f, .078f, .97f}, 14 * k);
  label(s, {screen.x / 2, p.pos.y + 32 * k}, 34 * k, {.94f, .96f, .98f, 1}, title_, 1);
  for (int i = 0; i < int(items_.size()); ++i) {
    const Box b = item(i, screen);
    const bool on = i == selected_;
    if (on) rect(b.pos - 2 * k, b.size + 4 * k, {1.f, .72f, .32f, 1}, 11 * k);
    rect(b.pos, b.size, on ? glm::vec4(.17f, .15f, .13f, 1) : glm::vec4(.085f, .1f, .14f, 1), 9 * k);
    label(s, {screen.x / 2, b.pos.y + b.size.y / 2 - 13 * k}, 22 * k, on ? glm::vec4(1.f, .88f, .62f, 1) : glm::vec4(.85f, .88f, .93f, 1), items_[size_t(i)].text, 1);
  }
}
}
