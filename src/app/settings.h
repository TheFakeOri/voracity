#pragma once
#include <string>
namespace vor {
// What the player has chosen on this computer. Kept in settings.json in the folder of platform.h's settingsFolder().
struct Settings {
  int volume = 80;                         // percent, in steps of ten
  bool muted = false;
  bool changed = false;                    // since the last load or save
  void load();                             // keeps the defaults for whatever is missing or damaged
  void save();                             // only if something changed
  void turn(int steps, bool wrap);         // the volume. Also ends muted. wrap: from 100 on to 0
  float loudness() const;                  // 0..1 for the mixer; halfway sounds half as loud
  std::string words() const;               // for the menu
};
}
