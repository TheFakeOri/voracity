#include "input.h"
#include <algorithm>
#include <iterator>
#include <utility>
#include <GLFW/glfw3.h>
namespace vor {
static_assert(GLFW_KEY_LAST + 1 == 349);
static_assert(int(Pad::A) == GLFW_GAMEPAD_BUTTON_A && int(Pad::RB) == GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER && int(Pad::View) == GLFW_GAMEPAD_BUTTON_BACK && int(Pad::Menu) == GLFW_GAMEPAD_BUTTON_START
              && int(Pad::RightStick) == GLFW_GAMEPAD_BUTTON_RIGHT_THUMB && int(Pad::Up) == GLFW_GAMEPAD_BUTTON_DPAD_UP && int(Pad::Left) == GLFW_GAMEPAD_BUTTON_LAST && int(Pad::LT) == 15);
namespace {
constexpr float kDead = .20f, kFull = .94f;            // of a stick's way: below the first nothing happens, from the second on it counts as all the way
constexpr float kPull = .35f, kLetGo = .22f;           // of a trigger: pressed and let go again
constexpr float kAwake = .40f;                         // a stick pushed this far takes over from the mouse
constexpr float kNudge = 8, kSettle = .35f;            // the mouse takes over after this many units, and not this soon after the controller was used
constexpr float kFirst = .38f, kNext = .12f;           // seconds until a held direction repeats, and then between its steps
glm::vec2 cleaned(glm::vec2 s) {
  const float far = glm::length(s);
  return far <= kDead ? glm::vec2(0) : s / far * std::min(1.f, (far - kDead) / (kFull - kDead));
}
// Steam can turn a controller into a keyboard and a mouse. Then each press arrives twice, and these are the keys that come with it.
constexpr int kEchoes[] = {GLFW_KEY_ENTER, GLFW_KEY_ESCAPE, GLFW_KEY_TAB, GLFW_KEY_SPACE, GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_PAGE_UP, GLFW_KEY_PAGE_DOWN};
glm::ivec4 tilt(const PadState& s) {
  const auto way = [](float v) { return int(v > kAwake) - int(v < -kAwake); };
  return {way(s.left.x), way(s.left.y), way(s.right.x), way(s.right.y)};
}
}
bool PadState::active() const { return std::any_of(buttons.begin(), buttons.end(), [](bool b) { return b; }) || lt > kPull || rt > kPull || glm::length(left) > kAwake || glm::length(right) > kAwake; }

void InputLayer::key(int k, bool down) {
  if (!valid(k) || (down && echo() && std::find(std::begin(kEchoes), std::end(kEchoes), k) != std::end(kEchoes))) return;
  if (down && !keyDown_[size_t(k)]) keyPressed_[size_t(k)] = true, padded_ = false;
  if (down) strokes_.push_back({k, 0});
  keyDown_[size_t(k)] = down;
}
void InputLayer::repeat(int k) { if (keyDown(k)) strokes_.push_back({k, 0}); }
void InputLayer::letter(char32_t c) { strokes_.push_back({-1, c}); }
void InputLayer::hush() {
  for (int k = GLFW_KEY_SPACE; k <= GLFW_KEY_WORLD_2; ++k) keyPressed_[size_t(k)] = false;      // all that print something
  for (int k = GLFW_KEY_KP_0; k <= GLFW_KEY_KP_EQUAL; ++k) if (k != GLFW_KEY_KP_ENTER) keyPressed_[size_t(k)] = false;
  keyPressed_[size_t(GLFW_KEY_LEFT)] = keyPressed_[size_t(GLFW_KEY_RIGHT)] = false;
}
void InputLayer::button(int b, bool down) {
  if (b < 0 || b >= kButtons || (down && echo())) return;
  if (down && !buttonDown_[size_t(b)]) buttonPressed_[size_t(b)] = true, padded_ = false;
  buttonDown_[size_t(b)] = down;
}
void InputLayer::mouse(glm::vec2 at) {
  if (!std::exchange(jumps_, false)) travel_ += at - mouse_;
  mouse_ = at;
  if (padded_ && (sincePad_ < kSettle || glm::distance(at, rested_) < kNudge)) {     // a table that shakes is nobody using the mouse
    if (sincePad_ < kSettle) rested_ = at;
    return;
  }
  padded_ = false, mouseMoved_ = true;
}
void InputLayer::pad(const PadState& s, float dt) {
  kind_ = s.kind;
  sincePad_ += dt, sinceTurn_ += dt;
  bool turned = false;
  if (s.active()) {
    if (!padded_) rested_ = mouse_;
    padded_ = true, sincePad_ = 0;
  }
  for (size_t i = 0; i < kPads; ++i) {
    const float pull = i == size_t(Pad::LT) ? s.lt : i == size_t(Pad::RT) ? s.rt : 0.f;
    const bool now = i < s.buttons.size() ? s.buttons[i] : pull > (padRaw_[i] ? kLetGo : kPull);
    if (now && !padRaw_[i]) padDown_[i] = padPressed_[i] = true;
    if (!now) padDown_[i] = false;
    turned |= now != padRaw_[i];
    padRaw_[i] = now;
  }
  if (const glm::ivec4 now = tilt(s); now != tilted_) tilted_ = now, turned = true;
  if (turned && padded_) {
    sinceTurn_ = 0;                                    // and the echo may have come first
    for (int k : kEchoes) if (keyPressed_[size_t(k)]) keyDown_[size_t(k)] = keyPressed_[size_t(k)] = false;
    for (size_t i = 0; i < buttonDown_.size(); ++i) if (buttonPressed_[i]) buttonDown_[i] = buttonPressed_[i] = false;
  }
  left_ = cleaned(s.left), right_ = cleaned(s.right);
  // One step at once, more while it is held. A stick counts for the way it mostly points.
  glm::ivec2 push(int(padRaw_[size_t(Pad::Right)]) - int(padRaw_[size_t(Pad::Left)]), int(padRaw_[size_t(Pad::Down)]) - int(padRaw_[size_t(Pad::Up)]));
  const float enough = pushed_ == glm::ivec2(0) ? .6f : .35f;
  if (push == glm::ivec2(0) && glm::length(left_) > enough) push = std::abs(left_.x) > std::abs(left_.y) ? glm::ivec2(left_.x > 0 ? 1 : -1, 0) : glm::ivec2(0, left_.y > 0 ? 1 : -1);
  if (push != pushed_) steps_ = pushed_ = push, held_ = kFirst;
  else if (push != glm::ivec2(0) && (held_ -= dt) <= 0) steps_ = push, held_ = kNext;
}
void InputLayer::padGone() {
  if (padded_) padLost_ = true;
  padRaw_.fill(false), padDown_.fill(false), padPressed_.fill(false);
  left_ = right_ = glm::vec2(0);
  pushed_ = steps_ = glm::ivec2(0);
  padded_ = false;
}
void InputLayer::focus(bool gained) {
  if (gained) { focusLost_ = false; return; }   // gone and back between two frames: nothing to pause for
  releaseAll();
  focusLost_ = true;
}
bool InputLayer::anyPressed() const {
  const auto yes = [](bool p) { return p; };
  return std::any_of(keyPressed_.begin(), keyPressed_.end(), yes) || std::any_of(padPressed_.begin(), padPressed_.end(), yes);
}
int InputLayer::newest() const {
  for (int k = 0; k < kKeys; ++k) if (keyPressed_[size_t(k)]) return k;
  for (int b = 0; b < kButtons; ++b) if (buttonPressed_[size_t(b)]) return kMouse + b;
  return -1;
}
void InputLayer::put(int code, bool down, bool pressed) {
  if (code >= kMouse && code < kMouse + kButtons) buttonDown_[size_t(code - kMouse)] = down, buttonPressed_[size_t(code - kMouse)] = pressed;
  else if (valid(code)) keyDown_[size_t(code)] = down, keyPressed_[size_t(code)] = pressed;
}
bool InputLayer::confirmed() const { return keyPressed(GLFW_KEY_ENTER) || keyPressed(GLFW_KEY_KP_ENTER) || keyPressed(GLFW_KEY_SPACE) || padPressed(Pad::A); }
bool InputLayer::readied() const { return keyPressed(GLFW_KEY_R) || padPressed(Pad::Y); }
bool InputLayer::back() const { return keyPressed(GLFW_KEY_ESCAPE) || padPressed(Pad::B); }
glm::ivec2 InputLayer::way() const {
  const auto one = [&](int a, int b) { return int(keyPressed(a) || keyPressed(b)); };
  const glm::ivec2 keys(one(GLFW_KEY_RIGHT, GLFW_KEY_D) - one(GLFW_KEY_LEFT, GLFW_KEY_A), one(GLFW_KEY_DOWN, GLFW_KEY_S) - one(GLFW_KEY_UP, GLFW_KEY_W));
  return keys != glm::ivec2(0) ? keys : steps_;
}
void InputLayer::releaseAll() {
  keyDown_.fill(false); keyPressed_.fill(false);
  buttonDown_.fill(false); buttonPressed_.fill(false);
  padDown_.fill(false); padPressed_.fill(false);
  strokes_.clear();
  steps_ = glm::ivec2(0);
}
void InputLayer::endFrame() {
  keyPressed_.fill(false); buttonPressed_.fill(false); padPressed_.fill(false);
  strokes_.clear();
  mouseMoved_ = focusLost_ = padLost_ = false;
  steps_ = glm::ivec2(0);
  travel_ = {0, 0};
  wheel_ = 0;
}
}
