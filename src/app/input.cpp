#include "input.h"
#include <GLFW/glfw3.h>
namespace vor {
static_assert(GLFW_KEY_LAST + 1 == 349);
void InputLayer::key(int k, bool down) {
  if (!valid(k)) return;
  if (down && !keyDown_[size_t(k)]) keyPressed_[size_t(k)] = true;
  keyDown_[size_t(k)] = down;
}
void InputLayer::button(int b, bool down) {
  if (b < 0 || b >= kButtons) return;
  if (down && !buttonDown_[size_t(b)]) buttonPressed_[size_t(b)] = true;
  buttonDown_[size_t(b)] = down;
}
void InputLayer::focus(bool gained) {
  if (gained) { focusLost_ = false; return; }   // gone and back between two frames: nothing to pause for
  releaseAll();
  focusLost_ = true;
}
bool InputLayer::anyPressed() const { for (const bool p : keyPressed_) if (p) return true; return false; }
void InputLayer::releaseAll() {
  keyDown_.fill(false); keyPressed_.fill(false);
  buttonDown_.fill(false); buttonPressed_.fill(false);
}
void InputLayer::endFrame() {
  keyPressed_.fill(false); buttonPressed_.fill(false);
  mouseMoved_ = focusLost_ = false;
  wheel_ = 0;
}
}
