#pragma once
#include <cstdint>
#include <string>
namespace vor {
struct Options {
  int width = 1600, height = 900;
  bool versusBot = false;
  uint32_t seed = 1;
  std::string script;       // empty = live input
  std::string character, versus;   // ids; empty = the usual pair
  std::string assets;       // empty = search next to the executable, then the source tree
  float zoom = 1;           // camera, to look at characters up close
  int drawEvery = 1;        // script mode only: draw every Nth step (screenshots always draw)
  bool log = false, validation = false, help = false;
};
bool parseOptions(int argc, char** argv, Options&, std::string& error);
const char* usage();
}
