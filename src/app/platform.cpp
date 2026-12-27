#include "platform.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <chrono>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
namespace fs = std::filesystem;
namespace vor {
#ifdef _WIN32
static std::wstring widen(const std::string& s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring w(size_t(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
  return w;
}
void attachParentConsole() {
  // Redirected output already has a valid handle; only a bare GUI launch from a terminal needs attaching.
  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (out && out != INVALID_HANDLE_VALUE && GetFileType(out) != FILE_TYPE_UNKNOWN) return;
  if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
  if (!std::freopen("CONOUT$", "w", stdout) || !std::freopen("CONOUT$", "w", stderr)) return;
}
void showError(const std::string& message) {
  std::fprintf(stderr, "voracity: %s\n", message.c_str());
  std::fflush(stderr);
  MessageBoxW(nullptr, widen(message).c_str(), L"voracity", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}
static fs::path executablePath() {
  std::vector<wchar_t> buf(1024);
  for (;;) {
    DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    if (n == 0) return {};
    if (n < buf.size()) return fs::path(std::wstring(buf.data(), n));
    buf.resize(buf.size() * 2);
  }
}
#else
void attachParentConsole() {}
void showError(const std::string& message) { std::fprintf(stderr, "voracity: %s\n", message.c_str()); std::fflush(stderr); }
static fs::path executablePath() {
#ifdef __APPLE__
  uint32_t n = 0; _NSGetExecutablePath(nullptr, &n);
  std::string s(n, 0); _NSGetExecutablePath(s.data(), &n);
  return fs::path(s.c_str());
#else
  std::error_code ec;
  return fs::read_symlink("/proc/self/exe", ec);
#endif
}
#endif
// The system may wake us late, so the last bit is waited out awake.
void rest(double seconds) {
  using Clock = std::chrono::steady_clock;
  if (!(seconds > 0)) return;
  const auto until = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
#ifdef _WIN32
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
  static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);      // ordinary waiting takes up to 16 ms
  constexpr double kAwake = .0008;
  LARGE_INTEGER soon;
  soon.QuadPart = -LONGLONG((seconds - kAwake) * 1e7);      // negative: from now on, in steps of 100 ns
  if (timer && seconds > kAwake && SetWaitableTimer(timer, &soon, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 1000);
#else
  constexpr double kAwake = .0003;
  if (seconds > kAwake) std::this_thread::sleep_for(std::chrono::duration<double>(seconds - kAwake));
#endif
  while (Clock::now() < until) std::this_thread::yield();
}
static std::ofstream logFile;
void logLine(const std::string& message) {
  static std::mutex one;
  const std::lock_guard<std::mutex> lock(one);
  std::fprintf(stderr, "voracity: %s\n", message.c_str()); std::fflush(stderr);
  if (logFile.is_open()) logFile << message << std::endl;
}

static std::string narrow(const fs::path& p) { auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
std::string settingsFolder() {
  fs::path base;
#ifdef _WIN32
  if (const wchar_t* p = _wgetenv(L"APPDATA")) base = p;
#else
  if (const char* p = std::getenv("XDG_CONFIG_HOME"); p && *p) base = p;
  else if (const char* home = std::getenv("HOME")) base = fs::path(home) / ".config";
#endif
  if (base.empty()) return {};
  std::error_code ec;
  fs::create_directories(base / "voracity", ec);
  return ec ? std::string() : narrow(base / "voracity");
}
void openLog() { if (const std::string folder = settingsFolder(); !folder.empty()) logFile.open(fs::path(folder) / "voracity.log"); }
std::string findAssets(const std::string& override, std::string& error) {
  std::error_code ec;
  if (!override.empty()) {
    if (fs::is_directory(fs::path(override), ec)) return override;
    error = "The assets folder " + override + " does not exist.";
    return {};
  }
  fs::path exe = executablePath();
  std::vector<fs::path> places;
  if (!exe.empty()) places.push_back(exe.parent_path() / "assets");
  places.push_back(fs::path(VOR_SOURCE_ASSETS));
  for (const fs::path& p : places) if (fs::is_directory(p / "characters", ec)) return narrow(p);
  error = "The assets folder is missing. It should be next to the game, at " + narrow(places.front()) +
          ". Please extract the whole download again.";
  return {};
}
}
