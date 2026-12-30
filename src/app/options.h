#pragma once
#include <cstdint>
#include <string>
namespace vor {
struct Options {
  int width = 1600, height = 900;
  bool versusBot = false;
  bool menu = false;        // begin with the title screen even though other options or a script are given
  int level = -1;           // of the bot, as in BotLevel; -1 = the one chosen last
  int rounds = 0;           // rounds that win the match when starting straight in a fight; 0 = no end
  bool draft = false;       // with items to choose from instead of the shop
  bool camps = true;        // with wild creatures
  int mode = 0;             // of kModes in front.h
  std::string map;          // file name of an arena without its ending; empty = the large one
  bool direct = false;      // something was asked for that skips the title screen
  uint32_t seed = 1;
  std::string script;       // empty = live input
  std::string character, versus;   // ids; empty = the usual pair
  float zoom = 1;           // camera, to look at characters up close
  std::string portraits;    // instead of playing, write a picture of every fighter into this folder
  std::string speedTest;    // measure how fast the game runs at every quality, write it to this file and stop
  std::string assets;       // empty = search next to the executable, then the source tree
  std::string progress;     // script mode: the file of levels and challenges; without it there are none
  bool replays = false;     // script mode: the last blow of a round is shown again, as it is for a player
  bool realTime = false;    // script mode only: keep to the clock, as two games that play each other have to
  std::string soundOut;     // script mode only: the sound of the game goes to this .wav file
  bool selfPlay = false;    // script mode only: a bot plays the player's fighter, for playtests and pictures
  int drawEvery = 1;        // script mode only: draw every Nth step (screenshots always draw)
  uint16_t host = 0;        // open a lobby in the local network at this port
  std::string join;         // or enter the one at this address
  uint64_t lobby = 0;       // or a lobby of Steam, which it asks for when an invitation starts the game
  bool log = false, validation = false, help = false, mute = false;
};
bool parseOptions(int argc, char** argv, Options&, std::string& error);
const char* usage();
}
