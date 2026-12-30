#pragma once
#include "ability_info.h"
#include "match_stats.h"
#include "roster.h"
#include "settings.h"
#include "ui.h"
#include <utility>
namespace vor {
// Parts that the main menu and the menu during a fight share. Positions are in the units of a Ui with menuScale().

class SettingsPage {
public:
  static constexpr glm::vec2 kSize{620, 460};
  enum Tab { Game, Display, Keys, Picture, Sound, kTabs };
  bool update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, glm::vec2 at, Settings&, float dt);        // false once the player wants back
  void draw(Ui&, glm::vec2 at, const Settings&) const;
  void reset() { focus_ = {}, tab_ = Game, catching_ = -1; }
  const char* sound() const { return sound_; }
  static bool caught() { return std::exchange(asks_, false); }                // the next key is meant for a list of keys, and nothing else
private:
  static inline bool asks_ = false;
  Focus focus_;
  const char* sound_ = nullptr;
  int tab_ = Game, catching_ = -1;      // catching_: the action that waits for its new key
  bool eyes_ = false;                   // shows the keys of fighters with eyes
  bool sliding_ = false;
};

// The abilities of a fighter one below the other. Returns the height.
struct MoveList {
  static std::vector<Box> layout(const RosterEntry&, glm::vec2 at, float width);
  static void draw(Ui&, const RosterEntry&, const std::vector<Box>&, int on, float lit, bool dark);     // dark: on sheets of their own
};
// A sheet about one ability: the type of its damage, how much it does now, and what it is. foot: the middle of its lower edge; it moves aside
// to stay on the screen.
void drawAbility(Ui&, const AbilityInfo&, const std::string& key, glm::vec2 foot);
// The same beside a line of a MoveList, for the line under the pointer. For a key with several choices it lists them all. fighter: who has
// these abilities in that world, for the numbers of the moment; both may be null.
void drawMoveDetails(Ui&, const Content&, const RosterEntry&, const std::vector<Box>&, glm::vec2 pointer, const World*, const Fighter*, bool words = false);      // pointer: in pixels. words: what the line says too, for lists that leave it out
void drawControls(Ui&, glm::vec2 at, float width, const CharacterDef* own = nullptr, float pitch = 45);                      // the keys, or the buttons of the controller in use. own: leaves out what only others have
// What damage came from, for the results and for whoever has just fallen.
std::string sourceName(const Content&, const Roster&, const Source&);
void drawSource(Ui&, const Content&, const Roster&, const Source&, Box);
void drawPortrait(Ui&, const Content&, const RosterEntry&, Box, float bright = 1, float radius = 2);
}
