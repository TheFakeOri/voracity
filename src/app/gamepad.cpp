#include "gamepad.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <GLFW/glfw3.h>
#include "platform.h"
namespace vor {
namespace {
bool read(int id, PadState& out) {
  GLFWgamepadstate s;
  if (!glfwJoystickIsGamepad(id) || !glfwGetGamepadState(id, &s)) return false;
  for (size_t i = 0; i < out.buttons.size(); ++i) out.buttons[i] = s.buttons[i] == GLFW_PRESS;
  out.left = {s.axes[GLFW_GAMEPAD_AXIS_LEFT_X], s.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]}, out.right = {s.axes[GLFW_GAMEPAD_AXIS_RIGHT_X], s.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]};
  out.lt = (s.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] + 1) / 2, out.rt = (s.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] + 1) / 2;
  return true;
}
PadKind kindOf(int id) {
  std::string name;
  for (const char* part : {glfwGetGamepadName(id), glfwGetJoystickName(id)}) if (part) name += std::string(part) + " ";
  std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  const auto has = [&](std::initializer_list<const char*> words) { return std::any_of(words.begin(), words.end(), [&](const char* w) { return name.find(w) != std::string::npos; }); };
  if (has({"ps3", "ps4", "ps5", "playstation", "dualshock", "dualsense", "sony"})) return PadKind::Shapes;
  if (has({"nintendo", "switch", "joy-con", "joycon"})) return PadKind::Nintendo;
  return PadKind::Letters;
}
}
void Gamepads::poll(InputLayer& in, bool listening, float dt) {
  if (!listening) { if (id_ >= 0) { PadState still; still.kind = in.padKind(); in.pad(still, dt); } return; }
  PadState now;
  const bool there = id_ >= 0 && read(id_, now);
  if (!there || !now.active())
    for (int i = GLFW_JOYSTICK_1; i <= GLFW_JOYSTICK_LAST; ++i) {
      PadState other;
      if (i == id_ || !read(i, other) || (there && !other.active())) continue;
      if (id_ >= 0 && !there) in.padGone();
      id_ = i, now = other;
      logLine(std::string("controller: ") + glfwGetGamepadName(i));
      now.kind = kindOf(id_);
      in.pad(now, dt);
      return;
    }
  if (there) { now.kind = kindOf(id_); in.pad(now, dt); }
  else if (id_ >= 0) id_ = -1, in.padGone();
}
}
