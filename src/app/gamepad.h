#pragma once
#include <memory>
#include <string>
#include <vector>
#include "input.h"
#include "pad_reader.h"
namespace vor {
// Chooses among the controllers that somebody reads. The one that was used last counts, so it doesn't matter which of them is the first.
class PadChoice {
public:
  // own: read by the game itself. other: read by the helper, see PadReader. Both may show the same controller, so only one of the two lists is
  // used at a time: the helper's while it has something, and the other one only once a controller there has been in use for a while alone.
  const PadReport* choose(const Pads& own, const Pads& other, float dt);      // null without a controller
  bool changed() const { return changed_; }                                   // the last choose() found another controller than the one before
private:
  int id_ = -1;
  bool helped_ = false, changed_ = false;
  float alone_ = 0;
  std::string name_;
};
// The controllers plugged into this computer.
class Gamepads {
public:
  Gamepads();
  ~Gamepads();
  void begin(const std::string& assets);                   // before Steam starts, see PadReader
  void poll(InputLayer&, bool listening, float dt);        // listening: false while another window has the focus, as controllers don't care about windows
  const std::string& name() const { return name_; }        // of the one in use, empty without one
  std::string notice() const { return shown_ > 0 ? notice_ : ""; }      // what just changed, for the player
  std::string report() const;                              // what was found and how, to look for mistakes
private:
  void tell(const std::string&);
  std::unique_ptr<PadReader> reader_;
  Pads own_{}, other_{};
  PadChoice choice_;
  std::string name_, notice_, assets_, told_;
  float shown_ = 0, since_ = 0;
  bool mapped_ = false, there_ = false;
};
}
