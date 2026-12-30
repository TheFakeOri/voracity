#pragma once
#include <string>
#include <vector>
#include "content.h"
namespace vor {
// What the menu says about the fighters, from assets/ui/roster.json. A fighter that is missing there still gets its name and its abilities.
struct RosterMove { int slot = 0; std::string key, name, text; int icon = 0; glm::vec3 color{1}; bool special = false; };      // special: the right button, see describeSpecial()
struct RosterEntry {
  int def = 0;
  std::string title, role, about, note, against, win;    // against: a tip for whoever fights them; win: a clip to celebrate with, for characters without a kit
  int weight = 3, reach = 3, speed = 3, trick = 3;    // 1 to 5
  glm::vec3 face{0, 0, 0};                      // see Stage::face; 0 = guess
  float turn = 0;                               // for the portrait: how far the fighter turns for it
  int portrait = -1;                            // for UiRect::icon
  glm::vec3 close{.5f, .42f, .62f};             // where the face is in it, and how much around it a small portrait shows; parts of its size
  bool eyes = false;                            // has the keys of those with eyes, see Bindings
  std::vector<RosterMove> moves;
  std::string special;                          // what the right button does, for those who grow cards or give orders
};
struct Roster {
  std::vector<RosterEntry> list;                // in the order they are shown
  int at(int def) const { for (size_t i = 0; i < list.size(); ++i) if (list[i].def == def) return int(i); return 0; }
  const RosterEntry& of(int def) const { return list[size_t(at(def))]; }
};
Roster loadRoster(Content&);
const char* keyOf(const CharacterDef&, int slot);   // what the player presses for it, for Ui::key
}
