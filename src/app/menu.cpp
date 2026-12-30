#include "menu.h"
namespace vor {
using namespace tone;
namespace { constexpr float kEdge = 88; }
void PauseMenu::setItems(std::string title, std::string over, std::vector<Item> items) { title_ = std::move(title), over_ = std::move(over), items_ = std::move(items); }
Box PauseMenu::row(int i) const { return {{kEdge, 262 + 58 * float(i)}, {430, 52}}; }

MenuAction PauseMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, Settings& settings, float dt) {
  sound_ = nullptr;
  pointer_ = in.padded() ? glm::vec2(-1) : pointer;
  age_ += dt;
  if (settings_) {
    if (!page_.update(in, pointer, screen, {kEdge, 230}, settings, dt)) settings_ = false;
    sound_ = page_.sound();
    return MenuAction::None;
  }
  if (in.back() || in.padPressed(Pad::Menu) || items_.empty()) { sound_ = "closes"; return MenuAction::Resume; }
  const float k = menuScale(screen);
  std::vector<Choice> list;
  for (int i = 0; i < int(items_.size()); ++i) { const Box b = row(i); list.push_back({i, {b.pos * k, b.size * k}}); }
  const Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  sound_ = did.pressed >= 0 ? "press" : did.moved ? "move" : nullptr;
  if (did.pressed < 0) return MenuAction::None;
  const MenuAction action = items_[size_t(did.pressed)].action;
  if (action != MenuAction::Settings) return action;
  settings_ = true;
  page_.reset();
  return MenuAction::None;
}

void PauseMenu::draw(FrameScene& s, glm::vec2 screen, const Content& content, const RosterEntry& me, const Settings& settings, const World& world, const Fighter& fighter) const {
  s.layer();
  Ui ui(s, screen, menuScale(screen));
  const float in = ease(age_ / .28f);
  ui.rect({{0, 0}, ui.room}, {.006f, .007f, .010f, .58f * in});
  ui.shade({{0, 0}, {ui.room.x * .60f, ui.room.y}}, {.006f, .007f, .010f, .88f * in}, {.006f, .007f, .010f, 0}, {1, 0});
  ui.alpha = in;
  const float x = kEdge - 30 * (1 - in);
  heading(ui, {x, 150}, settings_ ? "SETTINGS" : upper(title_), over_);
  if (settings_) page_.draw(ui, {kEdge, 230}, settings);
  else for (int i = 0; i < int(items_.size()); ++i) item(ui, row(i), items_[size_t(i)].text, focus_.on == i, focus_.lit);
  constexpr float kWidth = 440;
  const glm::vec2 at(ui.room.x - kEdge - kWidth, 158);
  ui.shade({{at.x - 220, 0}, {ui.room.x - at.x + 220, ui.room.y}}, {.006f, .007f, .010f, 0}, {.006f, .007f, .010f, .80f}, {1, 0});
  if (settings_) {
    ui.text({at.x, 118}, "CONTROLS", {17, kBrass, kNarrow, .28f});
    drawControls(ui, at + glm::vec2(0, 16), kWidth, &content.defs[size_t(me.def)]);
  } else {
    ui.text({at.x, 118}, upper(content.defs[size_t(me.def)].name), {30, kBone, kTitle, .06f});
    const std::vector<Box> rows = MoveList::layout(me, at, kWidth);
    MoveList::draw(ui, me, rows, -1, 0, true);
    drawMoveDetails(ui, content, me, rows, pointer_, &world, &fighter);
    if (!controllerPrompts()) ui.text({ui.room.x - kEdge, 122}, "Point at one for its numbers", {15, kDim, kNarrow, .04f, 2});
  }
  hints(ui, {ui.room.x - kEdge, ui.room.y - 44}, {{"Esc", settings_ ? "Back" : "Resume"}});
  ui.alpha = 1;
}
}
