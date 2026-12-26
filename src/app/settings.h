#pragma once
#include <string>
namespace vor {
// What the player has chosen on this computer. Kept in settings.json in the folder of platform.h's settingsFolder().
struct Settings {
  int volume = 80;                         // percent, in steps of ten
  bool muted = false;
  bool fullscreen = false;
  int quality = -1;                        // of the picture: 0 low, 1 medium, 2 high, -1 whatever suits the graphics card
  int suits = -1;                          // what turned out to suit this graphics card, for -1 above; -1 = not known yet
  std::string card;                        // its name: another card is measured again
  int shake = 100;                         // percent of the camera's shaking: 0, 50 or 100
  bool numbers = true;                     // damage as numbers
  bool frames = false;                     // shows how long a frame takes
  int look = 100;                          // percent: how fast the view of a fighter with eyes turns with the mouse or the stick, 20 to 300
  bool aimHelp = true;                     // a controller's aim bends towards an opponent close to it
  int beat = 0;                            // milliseconds that the picture and the music run ahead of the notes, for slow screens and speakers, -100 to 150
  int rounds = 3, level = 1;               // the last choice for a match against the bot
  bool draft = false;                      // and how one gets items in it
  bool camps = true;                       // and whether wild creatures are about
  std::string fighter, rival;              // ids of the last ones chosen
  bool changed = false;                    // since the last load or save
  void load();                             // keeps the defaults for whatever is missing or damaged
  void save();                             // only if something changed
  void turn(int steps, bool wrap);         // the volume. Also ends muted. wrap: from 100 on to 0
  float loudness() const;                  // 0..1 for the mixer; halfway sounds half as loud
};
}
