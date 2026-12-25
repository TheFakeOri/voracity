#include "script.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <GLFW/glfw3.h>
namespace vor {
static int keyCode(std::string s) {
  for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
  if (s.size() == 1 && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9'))) return s[0]; // GLFW codes match ASCII here
  static const struct { const char* name; int code; } named[] = {
    {"SPACE", GLFW_KEY_SPACE}, {"SHIFT", GLFW_KEY_LEFT_SHIFT}, {"RSHIFT", GLFW_KEY_RIGHT_SHIFT}, {"TAB", GLFW_KEY_TAB}, {"BACKSPACE", GLFW_KEY_BACKSPACE},
    {"ESC", GLFW_KEY_ESCAPE}, {"ESCAPE", GLFW_KEY_ESCAPE}, {"ENTER", GLFW_KEY_ENTER}, {"RETURN", GLFW_KEY_ENTER},
    {"PGUP", GLFW_KEY_PAGE_UP}, {"PGDN", GLFW_KEY_PAGE_DOWN},
    {"UP", GLFW_KEY_UP}, {"DOWN", GLFW_KEY_DOWN}, {"LEFT", GLFW_KEY_LEFT}, {"RIGHT", GLFW_KEY_RIGHT}};
  for (const auto& n : named) if (s == n.name) return n.code;
  if (s.size() >= 2 && s.size() <= 3 && s[0] == 'F' && std::all_of(s.begin() + 1, s.end(), [](unsigned char c) { return std::isdigit(c); })) {
    int n = std::stoi(s.substr(1));
    if (n >= 1 && n <= 12) return GLFW_KEY_F1 + n - 1;
  }
  return -1;
}
bool Script::load(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) { error = "Could not open the script " + path + "."; return false; }
  std::string line;
  for (int number = 1; std::getline(in, line); ++number) {
    if (size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
    std::istringstream s(line);
    std::string what, a, b;
    ScriptCommand c;
    if (!(s >> std::ws) || s.eof()) continue;
    bool ok = bool(s >> c.time >> what);
    if (ok && what == "key") {
      c.kind = ScriptCommand::Key;
      ok = bool(s >> a >> b) && (c.code = keyCode(a)) >= 0 && (b == "down" || b == "up");
      c.down = b == "down";
    } else if (ok && what == "button") {
      c.kind = ScriptCommand::Button;
      ok = bool(s >> a >> b) && (a == "left" || a == "right" || a == "middle") && (b == "down" || b == "up");
      c.code = a == "left" ? GLFW_MOUSE_BUTTON_LEFT : a == "right" ? GLFW_MOUSE_BUTTON_RIGHT : GLFW_MOUSE_BUTTON_MIDDLE;
      c.down = b == "down";
    } else if (ok && what == "wheel") {
      c.kind = ScriptCommand::Wheel;
      ok = bool(s >> c.pos.y);
    } else if (ok && (what == "mouse" || what == "resize")) {
      c.kind = what == "mouse" ? ScriptCommand::Mouse : ScriptCommand::Resize;
      ok = bool(s >> c.pos.x >> c.pos.y);
      if (c.kind == ScriptCommand::Resize) ok = ok && c.pos.x >= 1 && c.pos.y >= 1;
    } else if (ok && what == "shot") {
      c.kind = ScriptCommand::Shot;
      ok = bool(s >> c.path);
    } else if (ok && what == "focus") {
      c.kind = ScriptCommand::Focus;
      ok = bool(s >> a) && (a == "lost" || a == "gained");
      c.down = a == "gained";
    } else if (ok && what == "quit") c.kind = ScriptCommand::Quit;
    else ok = false;
    if (!ok) { error = path + ", line " + std::to_string(number) + " is not a valid script command."; return false; }
    commands_.push_back(std::move(c));
  }
  std::stable_sort(commands_.begin(), commands_.end(), [](const ScriptCommand& x, const ScriptCommand& y) { return x.time < y.time; });
  return true;
}
std::vector<ScriptCommand> Script::advance(double time, InputLayer& input) {
  std::vector<ScriptCommand> rest;
  for (; next_ < commands_.size() && commands_[next_].time <= time + 1e-6; ++next_) {
    const ScriptCommand& c = commands_[next_];
    switch (c.kind) {
      case ScriptCommand::Key: input.key(c.code, c.down); break;
      case ScriptCommand::Button: input.button(c.code, c.down); break;
      case ScriptCommand::Mouse: input.mouse(c.pos); break;
      case ScriptCommand::Wheel: input.wheel(c.pos.y); break;
      case ScriptCommand::Focus: input.focus(c.down); break;
      default: rest.push_back(c);
    }
  }
  return rest;
}
}
