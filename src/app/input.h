#pragma once
#include <array>
#include <glm/glm.hpp>
namespace vor {
// One place where key, button and pointer events arrive, whether from the OS or from a script.
class InputLayer {
public:
  void key(int key, bool down);
  void button(int button, bool down);
  void mouse(glm::vec2 windowPos) { mouse_ = windowPos; mouseMoved_ = true; }
  void wheel(float steps) { wheel_ += steps; }         // up is positive
  void focus(bool gained);

  bool keyDown(int key) const { return valid(key) && keyDown_[size_t(key)]; }
  bool keyPressed(int key) const { return valid(key) && keyPressed_[size_t(key)]; }   // since the last endFrame
  bool anyPressed() const;                             // any key
  bool buttonDown(int b) const { return b >= 0 && b < kButtons && buttonDown_[size_t(b)]; }
  bool buttonPressed(int b) const { return b >= 0 && b < kButtons && buttonPressed_[size_t(b)]; }
  glm::vec2 mousePos() const { return mouse_; }        // window coordinates
  bool mouseMoved() const { return mouseMoved_; }
  float wheelSteps() const { return wheel_; }          // since the last endFrame
  bool focusLost() const { return focusLost_; }
  void releaseAll();                                   // also forgets presses, so a menu click never becomes an attack
  void endFrame();
private:
  static constexpr int kKeys = 349, kButtons = 8;      // GLFW_KEY_LAST + 1
  static bool valid(int k) { return k >= 0 && k < kKeys; }
  std::array<bool, kKeys> keyDown_{}, keyPressed_{};
  std::array<bool, kButtons> buttonDown_{}, buttonPressed_{};
  glm::vec2 mouse_{0};
  float wheel_ = 0;
  bool mouseMoved_ = false, focusLost_ = false;
};
}
