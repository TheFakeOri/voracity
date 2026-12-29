#pragma once
#include <array>
#include <vector>
#include <glm/glm.hpp>
namespace vor {
// What there is to press on a controller, named after where an Xbox controller has it. The first ones are numbered like GLFW_GAMEPAD_BUTTON_*; the triggers count as buttons too.
enum class Pad : int { A, B, X, Y, LB, RB, View, Menu, Guide, LeftStick, RightStick, Up, Right, Down, Left, LT, RT, Count };
enum class PadKind { Letters, Shapes, Nintendo };          // what is printed on the controller, for the prompts
struct PadState {                                          // as the controller reports it. Sticks: right and down are positive
  std::array<bool, 15> buttons{};
  glm::vec2 left{0}, right{0};
  float lt = 0, rt = 0;                                    // 0..1
  PadKind kind = PadKind::Letters;
  bool active() const;                                     // somebody is doing something with it, more than a worn stick does by itself
};
// One place where key, button, pointer and controller events arrive, whether from the OS or from a script.
class InputLayer {
public:
  void key(int key, bool down);
  void repeat(int key);                                // it is still held, and counts once more for writing
  void letter(char32_t);                               // what a key means on this keyboard
  void button(int button, bool down);
  void mouse(glm::vec2 windowPos);
  void wheel(float steps) { wheel_ += steps; padded_ = false; }                       // up is positive
  void focus(bool gained);
  void pad(const PadState&, float dt);                 // once per frame, while there is a controller
  void padGone();                                      // it was unplugged, or its battery is empty

  bool keyDown(int key) const { return valid(key) && keyDown_[size_t(key)]; }
  bool keyPressed(int key) const { return valid(key) && keyPressed_[size_t(key)]; }   // since the last endFrame
  bool anyPressed() const;                             // any key, or any button of a controller
  bool buttonDown(int b) const { return b >= 0 && b < kButtons && buttonDown_[size_t(b)]; }
  bool buttonPressed(int b) const { return b >= 0 && b < kButtons && buttonPressed_[size_t(b)]; }
  // Keys and buttons under one number, for keys that the player chooses: buttons begin at kMouse.
  static constexpr int kMouse = 1000;
  bool down(int code) const { return code >= kMouse ? buttonDown(code - kMouse) : keyDown(code); }
  bool pressed(int code) const { return code >= kMouse ? buttonPressed(code - kMouse) : keyPressed(code); }
  int newest() const;                                  // one that was pressed since the last endFrame, or -1
  void put(int code, bool down, bool pressed);         // as if it were so
  glm::vec2 mousePos() const { return mouse_; }        // window coordinates
  bool mouseMoved() const { return mouseMoved_; }
  glm::vec2 travel() const { return travel_; }         // how far the mouse went since the last endFrame, also with a captured pointer
  void jump() { jumps_ = true; travel_ = {0, 0}; }     // the pointer is about to be somewhere else without anybody having moved it there
  float wheelSteps() const { return wheel_; }          // since the last endFrame
  bool focusLost() const { return focusLost_; }

  bool padDown(Pad b) const { return padDown_[size_t(b)]; }
  bool padPressed(Pad b) const { return padPressed_[size_t(b)]; }
  glm::vec2 leftStick() const { return left_; }        // length 0..1, without the dead zone in the middle
  glm::vec2 rightStick() const { return right_; }
  bool padded() const { return padded_; }              // the controller was used last, not the keyboard or the mouse
  PadKind padKind() const { return kind_; }
  bool padLost() const { return padLost_; }            // the controller in use has gone since the last endFrame

  // For fields that somebody writes in: letters, and the keys that were pressed or repeat, in the order in which they came since the last endFrame.
  struct Stroke { int key = -1; char32_t letter = 0; };
  const std::vector<Stroke>& strokes() const { return strokes_; }
  void hush();                                         // somebody is writing: keys with letters and signs, Space and the ones that move the cursor sideways do nothing else

  // What the menus understand, from whichever device it comes.
  bool confirmed() const;                              // Enter, Space or A
  bool back() const;                                   // Esc or B
  bool readied() const;                                // R or Y: goes on from anywhere on the screen, without a way to its big button
  glm::ivec2 way() const;                              // arrow keys, WASD, the D-pad and the left stick, which repeat while they are held

  void releaseAll();                                   // also forgets presses, so a menu click never becomes an attack. What is held counts again once it was let go
  void endFrame();
private:
  static constexpr int kKeys = 349, kButtons = 8;      // GLFW_KEY_LAST + 1
  static constexpr size_t kPads = size_t(Pad::Count);
  bool echo() const { return padded_ && sinceTurn_ < .15f; }
  static bool valid(int k) { return k >= 0 && k < kKeys; }
  std::array<bool, kKeys> keyDown_{}, keyPressed_{};
  std::array<bool, kButtons> buttonDown_{}, buttonPressed_{};
  std::array<bool, kPads> padRaw_{}, padDown_{}, padPressed_{};
  std::vector<Stroke> strokes_;
  glm::vec2 mouse_{0}, rested_{0}, left_{0}, right_{0};    // rested_: where the mouse was left when the controller took over
  glm::ivec2 pushed_{0}, steps_{0};                    // the way the D-pad or the stick points, and the step it makes in this frame
  float wheel_ = 0, held_ = 0, sincePad_ = 10;         // held_: seconds until the next step
  float sinceTurn_ = 10;                               // seconds since a button of the controller, or the way a stick points, changed
  glm::ivec4 tilted_{0};
  PadKind kind_ = PadKind::Letters;
  glm::vec2 travel_{0};
  bool jumps_ = false, mouseMoved_ = false, focusLost_ = false, padded_ = false, padLost_ = false;
};
}
