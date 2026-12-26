#pragma once
#include <array>
#include <atomic>
#include <string>
#include "input.h"
namespace vor {
struct PadReport {
  bool there = false, usable = false;          // usable: it is known which of its buttons is which
  PadState state;
  char name[64]{}, id[40]{};                   // id: the maker's and the model's number among others, as in assets/controllers.txt
};
using Pads = std::array<PadReport, 16>;
bool anyUsable(const Pads&);

void learnControllers(const std::string& assets);      // adds assets/controllers.txt to what GLFW knows. After glfwInit
void readPads(Pads&);                                  // through GLFW, in the process that calls it

// One process writes, another one reads, and nobody waits. The reader never gets half of a change.
struct SharedPads {
  std::atomic<uint32_t> version{0}, beats{0}, stop{0};     // version is odd while pads is being written
  Pads pads{};
  void write(const Pads&);
  bool read(Pads&) const;                      // false: nothing written yet, or no luck this time
};

// Steam puts itself between a game and the controllers as soon as the game starts using it, and then hands out only what the settings of the game's
// Steam page allow. Without a page of its own the game gets nothing at all. So on Windows a second, invisible voracity.exe, which has nothing to do
// with Steam, reads the controllers and passes them on through shared memory. It must be started before Steam. Elsewhere this does nothing.
class PadReader {
public:
  PadReader();
  ~PadReader();                                // ends the other process
  bool read(Pads&, float dt);                  // false while the other process has nothing to say
  static constexpr const char* kOption = "--read-controllers";
  static int serve(int argc, char** argv);     // what the other process does, until the game is gone
private:
  void* memory_ = nullptr;
  void* process_ = nullptr;
  SharedPads* shared_ = nullptr;
  uint32_t beats_ = 0;
  float silent_ = 0;
};
}
