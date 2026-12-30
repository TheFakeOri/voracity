#include "bindings.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include "input.h"
namespace vor {
namespace {
constexpr int kLeft = InputLayer::kMouse + GLFW_MOUSE_BUTTON_LEFT, kRight = InputLayer::kMouse + GLFW_MOUSE_BUTTON_RIGHT, kMiddle = InputLayer::kMouse + GLFW_MOUSE_BUTTON_MIDDLE;
}
int FightKeys::now = -1;
const Bindings* FightKeys::bindings = nullptr;
std::string FightKeys::shown(const std::string& key) {
  if (!key.empty() && key[0] == '=') return key.substr(1);
  return now < 0 || !bindings || bindings->standard() ? key : bindings->shown(key, now == 1);
}

const std::vector<Bindings::Action>& Bindings::actions() {
  static const std::vector<Action> kActions{
    {"up", "Move up", GLFW_KEY_W, {GLFW_KEY_UP}, Everybody, "W"},
    {"left", "Move left", GLFW_KEY_A, {GLFW_KEY_LEFT}, Everybody, "A"},
    {"down", "Move down", GLFW_KEY_S, {GLFW_KEY_DOWN}, Everybody, "S"},
    {"right", "Move right", GLFW_KEY_D, {GLFW_KEY_RIGHT}, Everybody, "D"},
    {"attack", "Attack", kLeft, {}, Everybody, "LMB"},
    {"dash", "Dash or leap", GLFW_KEY_SPACE, {GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT}, Everybody, "Space"},
    {"item_1", "Item 1", GLFW_KEY_Z, {}, Everybody, "Z"},
    {"item_2", "Item 2", GLFW_KEY_X, {}, Everybody, "X"},
    {"item_3", "Item 3", GLFW_KEY_C, {}, Everybody, "C"},
    {"next", "Next weapon, tempo", GLFW_KEY_V, {}, Everybody, "V"},
    {"abilities", "List abilities", GLFW_KEY_H, {}, Everybody, "H"},
    {"skill_1", "Skill 1", GLFW_KEY_1, {GLFW_KEY_Q}, Usual, "1"},
    {"skill_2", "Skill 2", GLFW_KEY_2, {GLFW_KEY_E}, Usual, "2"},
    {"skill_3", "Skill 3", GLFW_KEY_3, {GLFW_KEY_F}, Usual, "3"},
    {"ultimate", "Ultimate", GLFW_KEY_R, {GLFW_KEY_4}, Usual, "R"},
    {"second", "Grow, order", kRight, {}, Usual, "RMB"},              // for everybody else one more key for the first skill
    {"card", "New card, notes", GLFW_KEY_G, {}, Usual, "G"},
    {"camera", "Camera view", GLFW_KEY_T, {kMiddle}, Usual, "T"},
    {"scores", "Hold for the scores", GLFW_KEY_TAB, {}, Everybody, "Tab"},
    {"go", "Call: go here", GLFW_KEY_B, {}, Everybody, "B"},
    {"help", "Call: help", GLFW_KEY_N, {}, Everybody, "N"},
    {"eyes_sights", "Sights", kRight, {}, Eyes, "Sights"},
    {"eyes_skill_1", "Skill 1", GLFW_KEY_Q, {}, Eyes, "Q"},
    {"eyes_skill_2", "Skill 2", GLFW_KEY_E, {}, Eyes, "E"},
    {"eyes_skill_3", "Skill 3", GLFW_KEY_F, {}, Eyes, "F"},
    {"eyes_ultimate", "Ultimate", GLFW_KEY_T, {}, Eyes, "T"},
    {"eyes_reload", "Reload", GLFW_KEY_R, {}, Eyes, "R"},
  };
  return kActions;
}

bool Bindings::meet(int a, int b) { const auto& all = actions(); return a != b && (all[size_t(a)].who == all[size_t(b)].who || all[size_t(a)].who == Everybody || all[size_t(b)].who == Everybody); }
int Bindings::of(int action) const { const auto it = chosen_.find(action); return it == chosen_.end() ? actions()[size_t(action)].standard : it->second; }
bool Bindings::allowed(int code) {
  if (code >= InputLayer::kMouse) return code < InputLayer::kMouse + 8;
  constexpr int kTaken[] = {GLFW_KEY_ESCAPE, GLFW_KEY_ENTER, GLFW_KEY_KP_ENTER, GLFW_KEY_M, GLFW_KEY_F3, GLFW_KEY_F4, GLFW_KEY_F11, GLFW_KEY_LEFT_SUPER, GLFW_KEY_RIGHT_SUPER, GLFW_KEY_MENU, GLFW_KEY_PRINT_SCREEN};
  return code >= GLFW_KEY_SPACE && code <= GLFW_KEY_LAST && std::find(std::begin(kTaken), std::end(kTaken), code) == std::end(kTaken);
}
void Bindings::set(int action, int code) {
  if (!allowed(code) || action < 0 || size_t(action) >= actions().size()) return;
  const int old = of(action), count = int(actions().size());
  const auto put = [&](int a, int key) { if (key == actions()[size_t(a)].standard) chosen_.erase(a); else chosen_[a] = key; };
  const auto taken = [&](int a, int key) { for (int o = 0; o < count; ++o) if (meet(a, o) && of(o) == key) return true; return false; };
  put(action, code);
  for (int o = 0; o < count; ++o) {
    if (!meet(action, o) || of(o) != code) continue;
    chosen_[o] = kNone;
    for (const int key : {old, actions()[size_t(o)].standard}) if (key != kNone && of(o) == kNone && !taken(o, key)) put(o, key);
  }
}

InputLayer Bindings::translate(const InputLayer& in, bool eyes) const {
  InputLayer out = in;
  if (standard()) return out;
  const auto& all = actions();
  std::vector<int> here, wanted;
  for (int a = 0; a < int(all.size()); ++a) if (all[size_t(a)].who & (Everybody | (eyes ? Eyes : Usual))) here.push_back(a), wanted.push_back(of(a));
  for (const int a : here) {
    const Action& it = all[size_t(a)];
    for (const int key : it.also) out.put(key, false, false);
    out.put(it.standard, false, false);
    if (of(a) != kNone) out.put(of(a), false, false);
  }
  for (const int a : here) {
    const Action& it = all[size_t(a)];
    bool down = in.down(of(a)), pressed = in.pressed(of(a));
    for (const int key : it.also) if (std::find(wanted.begin(), wanted.end(), key) == wanted.end()) down |= in.down(key), pressed |= in.pressed(key);
    out.put(it.standard, down, pressed);
  }
  return out;
}

std::string Bindings::name(int code) {
  if (code == kNone) return "None";
  if (code >= InputLayer::kMouse) {
    const int b = code - InputLayer::kMouse;
    return b == GLFW_MOUSE_BUTTON_LEFT ? "LMB" : b == GLFW_MOUSE_BUTTON_RIGHT ? "RMB" : b == GLFW_MOUSE_BUTTON_MIDDLE ? "Wheel" : "Mouse " + std::to_string(b + 1);
  }
  if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) return std::string(1, char(code));
  if (code >= GLFW_KEY_F1 && code <= GLFW_KEY_F25) return "F" + std::to_string(code - GLFW_KEY_F1 + 1);
  if (code >= GLFW_KEY_KP_0 && code <= GLFW_KEY_KP_9) return "Num " + std::to_string(code - GLFW_KEY_KP_0);
  switch (code) {
    case GLFW_KEY_SPACE: return "Space";
    case GLFW_KEY_TAB: return "Tab";
    case GLFW_KEY_BACKSPACE: return "Back";
    case GLFW_KEY_CAPS_LOCK: return "Caps";
    case GLFW_KEY_LEFT_SHIFT: return "Shift";
    case GLFW_KEY_RIGHT_SHIFT: return "R Shift";
    case GLFW_KEY_LEFT_CONTROL: return "Ctrl";
    case GLFW_KEY_RIGHT_CONTROL: return "R Ctrl";
    case GLFW_KEY_LEFT_ALT: return "Alt";
    case GLFW_KEY_RIGHT_ALT: return "R Alt";
    case GLFW_KEY_UP: return "Up";
    case GLFW_KEY_DOWN: return "Down";
    case GLFW_KEY_LEFT: return "Left";
    case GLFW_KEY_RIGHT: return "Right";
    case GLFW_KEY_INSERT: return "Ins";
    case GLFW_KEY_DELETE: return "Del";
    case GLFW_KEY_HOME: return "Home";
    case GLFW_KEY_END: return "End";
    case GLFW_KEY_PAGE_UP: return "PgUp";
    case GLFW_KEY_PAGE_DOWN: return "PgDn";
    case GLFW_KEY_MINUS: return "-";
    case GLFW_KEY_EQUAL: return "=";
    case GLFW_KEY_LEFT_BRACKET: return "[";
    case GLFW_KEY_RIGHT_BRACKET: return "]";
    case GLFW_KEY_SEMICOLON: return ";";
    case GLFW_KEY_APOSTROPHE: return "'";
    case GLFW_KEY_COMMA: return ",";
    case GLFW_KEY_PERIOD: return ".";
    case GLFW_KEY_SLASH: return "/";
    case GLFW_KEY_BACKSLASH: return "\\";
    case GLFW_KEY_GRAVE_ACCENT: return "`";
    default: return "Key " + std::to_string(code);
  }
}
std::string Bindings::shown(const std::string& key, bool eyes) const {
  const auto& all = actions();
  if (key == "WASD") {
    std::string out;
    for (int a = 0; a < 4; ++a) { const std::string each = name(of(a)); out += each.size() > 1 && a ? " " + each : each; }
    return out;
  }
  for (int a = 0; a < int(all.size()); ++a)
    if (all[size_t(a)].who & (Everybody | (eyes ? Eyes : Usual)) && key == all[size_t(a)].shown) return of(a) == all[size_t(a)].standard ? key : name(of(a));
  return key;
}
std::map<std::string, int> Bindings::chosen() const {
  std::map<std::string, int> out;
  for (const auto& [action, code] : chosen_) out[actions()[size_t(action)].id] = code;
  return out;
}
void Bindings::take(const std::map<std::string, int>& from) {
  chosen_.clear();
  const auto& all = actions();
  for (int a = 0; a < int(all.size()); ++a) if (const auto it = from.find(all[size_t(a)].id); it != from.end() && (it->second == kNone || allowed(it->second)) && it->second != all[size_t(a)].standard) chosen_[a] = it->second;
  for (int a = 0; a < int(all.size()); ++a) for (int b = a + 1; b < int(all.size()); ++b) if (meet(a, b) && of(a) == of(b) && of(a) != kNone) { chosen_.clear(); return; }      // somebody has been in the file
}
}
