#include "pad_reader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <set>
#include <type_traits>
#include <GLFW/glfw3.h>
#include "platform.h"
#ifdef _WIN32
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
extern "C" void _glfwDetectJoystickConnectionWin32(void);      // GLFW only looks when Windows reports a new device, which is too early for some wireless ones
#endif
namespace vor {
static_assert(std::is_trivially_copyable_v<PadReport> && std::atomic<uint32_t>::is_always_lock_free);
namespace {
PadKind kindOf(std::string name) {
  std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  const auto has = [&](std::initializer_list<const char*> words) { return std::any_of(words.begin(), words.end(), [&](const char* w) { return name.find(w) != std::string::npos; }); };
  if (has({"ps3", "ps4", "ps5", "playstation", "dualshock", "dualsense", "sony"})) return PadKind::Shapes;
  if (has({"nintendo", "switch", "joy-con", "joycon"})) return PadKind::Nintendo;
  return PadKind::Letters;
}
// Nobody has told GLFW about this one. Most such controllers follow one of two orders. Anything that rests off centre is a throttle, a wheel or pedals.
void guess(int id) {
  static std::set<std::string> tried;
  const char* guid = glfwGetJoystickGUID(id);
  int axes = 0, buttons = 0, hats = 0;
  const float* at = glfwGetJoystickAxes(id, &axes);
  glfwGetJoystickButtons(id, &buttons), glfwGetJoystickHats(id, &hats);
  buttons -= 4 * hats;                                         // GLFW counts the ways of a hat as buttons too, after the real ones
  if (!guid || !at || axes < 4 || buttons < 10 || tried.contains(guid)) return;
  const int up = axes >= 6 ? 5 : 3;                            // with six axes, the two in between are the triggers
  for (int i : {0, 1, 2, up}) if (std::abs(at[i]) > .35f) return;
  tried.insert(guid);
  std::string line = std::string(guid) + ",Controller,x:b0,a:b1,b:b2,y:b3,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,back:b8,start:b9,leftx:a0,lefty:a1,rightx:a2,righty:a" + std::to_string(up);
  if (buttons >= 12) line += ",leftstick:b10,rightstick:b11";
  if (hats > 0) line += ",dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8";
#ifdef _WIN32
  line += ",platform:Windows,";
#elif defined(__APPLE__)
  line += ",platform:Mac OS X,";
#else
  line += ",platform:Linux,";
#endif
  glfwUpdateGamepadMappings(line.c_str());
}
}
bool anyUsable(const Pads& pads) { return std::any_of(pads.begin(), pads.end(), [](const PadReport& p) { return p.usable; }); }

void learnControllers(const std::string& assets) {
  std::ifstream in(assets + "/controllers.txt", std::ios::binary);
  const std::string all{std::istreambuf_iterator<char>(in), {}};
  if (all.empty() || !glfwUpdateGamepadMappings(all.c_str())) logLine("assets/controllers.txt is missing or damaged, so fewer controllers are known");
}

void readPads(Pads& out) {
  for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST; ++id) {
    PadReport& r = out[size_t(id)] = {};
    if (!glfwJoystickPresent(id)) continue;
    r.there = true;
    if (!glfwJoystickIsGamepad(id)) guess(id);
    const char *model = glfwGetJoystickName(id), *known = glfwGetGamepadName(id), *guid = glfwGetJoystickGUID(id);
    std::snprintf(r.name, sizeof r.name, "%s", known && !std::strncmp(known, "XInput", 6) ? "Xbox controller" : known ? known : model ? model : "Controller");
    std::snprintf(r.id, sizeof r.id, "%s", guid ? guid : "");
    GLFWgamepadstate s;
    if (!known || !glfwGetGamepadState(id, &s)) continue;
    r.usable = true;
    for (size_t i = 0; i < r.state.buttons.size(); ++i) r.state.buttons[i] = s.buttons[i] == GLFW_PRESS;
    r.state.left = {s.axes[GLFW_GAMEPAD_AXIS_LEFT_X], s.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]}, r.state.right = {s.axes[GLFW_GAMEPAD_AXIS_RIGHT_X], s.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]};
    r.state.lt = (s.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] + 1) / 2, r.state.rt = (s.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] + 1) / 2;
    r.state.kind = kindOf(std::string(known) + " " + (model ? model : ""));
  }
}

void SharedPads::write(const Pads& now) {
  const uint32_t v = version.load(std::memory_order_relaxed);
  version.store(v + 1, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);
  std::memcpy(static_cast<void*>(&pads), &now, sizeof pads);
  version.store(v + 2, std::memory_order_release);
}
bool SharedPads::read(Pads& out) const {
  for (int tries = 0; tries < 100; ++tries) {
    const uint32_t v = version.load(std::memory_order_acquire);
    if (v == 0) return false;
    if (v & 1) continue;
    Pads copy;
    std::memcpy(static_cast<void*>(&copy), &pads, sizeof copy);
    std::atomic_thread_fence(std::memory_order_acquire);
    if (version.load(std::memory_order_relaxed) == v) { out = copy; return true; }
  }
  return false;
}

#ifdef _WIN32
PadReader::PadReader() {
  SECURITY_ATTRIBUTES handedDown{sizeof handedDown, nullptr, TRUE};
  HANDLE game = nullptr;
  memory_ = CreateFileMappingW(INVALID_HANDLE_VALUE, &handedDown, PAGE_READWRITE, 0, sizeof(SharedPads), nullptr);
  if (memory_) shared_ = static_cast<SharedPads*>(MapViewOfFile(memory_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedPads)));
  if (!shared_ || !DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &game, SYNCHRONIZE, TRUE, 0)) { logLine("no second reader for controllers: no memory"); return; }
  new (shared_) SharedPads;
  wchar_t exe[4096];
  const DWORD n = GetModuleFileNameW(nullptr, exe, DWORD(std::size(exe)));
  std::wstring line = L"\"" + std::wstring(exe, n) + L"\" --read-controllers " + std::to_wstring(reinterpret_cast<uintptr_t>(memory_)) + L" " + std::to_wstring(reinterpret_cast<uintptr_t>(game));
  STARTUPINFOW start{};
  start.cb = sizeof start, start.dwFlags = STARTF_FORCEOFFFEEDBACK;
  PROCESS_INFORMATION child{};
  if (n > 0 && n < std::size(exe) && CreateProcessW(exe, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &child)) process_ = child.hProcess, CloseHandle(child.hThread);
  else logLine("no second reader for controllers: error " + std::to_string(GetLastError()));
  CloseHandle(game);
}
PadReader::~PadReader() {
  if (shared_) shared_->stop = 1, UnmapViewOfFile(shared_);
  if (process_) CloseHandle(process_);
  if (memory_) CloseHandle(memory_);
}
bool PadReader::read(Pads& out, float dt) {
  if (!process_) return false;
  const uint32_t beats = shared_->beats;
  silent_ = beats == beats_ ? silent_ + dt : 0;                // it was stopped, or hangs: what it said last no longer counts
  beats_ = beats;
  return silent_ < 1 && shared_->read(out);
}
int PadReader::serve(int argc, char** argv) {
  if (argc < 4) return 2;
  const auto handle = [&](int i) { return reinterpret_cast<HANDLE>(uintptr_t(std::strtoull(argv[i], nullptr, 10))); };
  const HANDLE memory = handle(2), game = handle(3);
  SharedPads* shared = static_cast<SharedPads*>(MapViewOfFile(memory, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedPads)));
  if (!shared || !glfwInit()) return 1;
  std::string error;
  learnControllers(findAssets("", error));
  HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);      // ordinary waiting takes up to 16 ms
  Pads pads;
  double looked = glfwGetTime();
  while (!shared->stop) {
    glfwPollEvents();
    readPads(pads);
    if (!anyUsable(pads) && glfwGetTime() - looked > 1.5) _glfwDetectJoystickConnectionWin32(), looked = glfwGetTime();      // takes a while, so not while somebody plays
    shared->write(pads);
    ++shared->beats;
    LARGE_INTEGER soon;
    soon.QuadPart = -30000;                                    // 3 ms
    if (timer && SetWaitableTimer(timer, &soon, 0, nullptr, nullptr, FALSE)) {
      const HANDLE both[] = {game, timer};
      if (WaitForMultipleObjects(2, both, FALSE, 100) == WAIT_OBJECT_0) break;
    } else if (WaitForSingleObject(game, 3) == WAIT_OBJECT_0) break;
  }
  glfwTerminate();
  return 0;
}
#else
PadReader::PadReader() = default;
PadReader::~PadReader() = default;
bool PadReader::read(Pads&, float) { return false; }
int PadReader::serve(int, char**) { return 2; }
#endif
}
