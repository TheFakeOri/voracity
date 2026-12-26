#pragma once
#include "roster.h"
#include "settings.h"
#include "ui.h"
namespace vor {
// Parts that the main menu and the menu during a fight share. Positions are in the units of a Ui with menuScale().

class SettingsPage {
public:
  static constexpr glm::vec2 kSize{620, 540};
  bool update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, glm::vec2 at, Settings&, float dt);        // false once the player wants back
  void draw(Ui&, glm::vec2 at, const Settings&) const;
  void reset() { focus_ = {}; }
  const char* sound() const { return sound_; }
private:
  Focus focus_;
  const char* sound_ = nullptr;
  bool sliding_ = false;
};

// The abilities of a fighter one below the other. Returns the height.
struct MoveList {
  static std::vector<Box> layout(const RosterEntry&, glm::vec2 at, float width);
  static void draw(Ui&, const RosterEntry&, const std::vector<Box>&, int on, float lit, bool dark);     // dark: on sheets of their own
};
void drawControls(Ui&, glm::vec2 at, float width);                                                       // the keys that are the same for everybody, or the buttons of the controller in use
void drawPortrait(Ui&, const Content&, const RosterEntry&, Box, float bright = 1, float radius = 2);
}
