#pragma once
#include <string>
#include "bindings.h"
namespace vor {
// What the player has chosen on this computer. Kept in settings.json in the folder of platform.h's settingsFolder().
struct Settings {
  int volume = 80;                         // percent, in steps of ten
  bool muted = false;
  int fight = 100, around = 100, menus = 100, music = 80;      // percent of the volume, in steps of ten: what happens in the fight, the surroundings, the menus, the music of a fight
  bool fullscreen = false;
  int quality = -1;                        // of the picture: 0 low, 1 medium, 2 high, -1 whatever suits the graphics card
  int suits = -1;                          // what turned out to suit this graphics card, for -1 above; -1 = not known yet
  std::string card;                        // its name: another card is measured again
  int scale = 0;                           // percent of the window's width and height that the fight is drawn in, 50 to 100 in steps of ten; 0 = less only while the card can't keep up
  bool vsync = true;                       // pictures wait for the screen
  int limit = 0;                           // most pictures a second, one of kLimits; 0 = as many as there are
  int shake = 100;                         // percent of the camera's shaking: 0, 50 or 100
  int hud = 100;                           // percent: the size of what lies over the fight, 80 to 120
  int sides = 0;                           // which colours tell the sides apart, see sides() in ui.h
  bool calm = false;                       // weaker flashes
  bool numbers = true;                     // damage as numbers
  bool replays = true;                     // the last blow of a round is shown again
  bool picks = false;                      // lobbies that the player opens begin with "Ban and pick" on
  bool frames = false;                     // shows how long a frame takes
  int look = 100;                          // percent: how fast the view of a fighter with eyes turns with the mouse or the stick, 20 to 300
  Bindings keys;                           // what the player presses in a fight
  bool aimHelp = true;                     // a controller's aim bends towards an opponent close to it
  int beat = 0;                            // milliseconds that the picture and the music run ahead of the notes, for slow screens and speakers, -100 to 150
  int songs = 2;                           // how somebody who plays songs likes them, see Game::setSongs
  int rounds = 3, level = 1;               // the last choice for a match against the bot
  bool draft = false;                      // and how one gets items in it
  bool camps = true;                       // and whether wild creatures are about
  int mode = 0, map = 0;                   // who fights whom (kModes in front.h) and where
  std::string fighter, rival;              // ids of the last ones chosen
  bool changed = false;                    // since the last load or save
  static constexpr int kLimits[] = {0, 30, 60, 75, 90, 120, 144, 165, 240};
  void load();                             // keeps the defaults for whatever is missing or damaged
  void save();                             // only if something changed
  void turn(int steps, bool wrap);         // the volume. Also ends muted. wrap: from 100 on to 0
  float loudness() const;                  // 0..1 for the mixer; halfway sounds half as loud
  static float loudness(int percent) { return float(percent) * float(percent) / 1e4f; }
};
}
