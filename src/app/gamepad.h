#pragma once
#include "input.h"
namespace vor {
// The controllers plugged into this computer. The one that was used last counts, so it doesn't matter which of them is the first.
class Gamepads {
public:
  void poll(InputLayer&, bool listening, float dt);        // listening: false while another window has the focus, as controllers don't care about windows
private:
  int id_ = -1;
};
}
