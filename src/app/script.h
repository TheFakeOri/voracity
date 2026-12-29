#pragma once
#include <string>
#include <vector>
#include "input.h"
namespace vor {
// Timed input for automated checks. One command per line, '#' starts a comment:
//   1.0 key W down      1.2 mouse 800 300     1.3 button left down     1.4 wheel -1
//   1.0 type hello there           (as if it were written on a keyboard)
//   1.0 pad rt down     1.5 pad a up         1.7 stick left .5 -1  (a controller; right and down are positive)
//   0.0 prints shapes   (what is on its buttons: letters, shapes or nintendo)
//   2.0 shot out.png    3.0 focus lost        4.0 resize 1280 720     5.0 quit
struct ScriptCommand {
  enum Kind { Key, Mouse, Button, Wheel, Shot, Focus, Resize, Type, PadButton, PadStick, PadPrint, Quit } kind = Quit;
  double time = 0;
  int code = 0;
  bool down = false;
  glm::vec2 pos{0};
  std::string path;                          // also what is written
};
class Script {
public:
  bool load(const std::string& path, std::string& error);
  // Feeds input that is due into the layer; returns the other commands that are due.
  std::vector<ScriptCommand> advance(double time, InputLayer&, float step);         // step: seconds since the last call
private:
  std::vector<ScriptCommand> commands_;
  size_t next_ = 0;
  PadState pad_;                             // as the script has left it
  bool usesPad_ = false;
};
}
