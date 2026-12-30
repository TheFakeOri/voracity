#include "options.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace vor {
const char* usage() {
  return "voracity [options]\n"
         "  --menu                 begin with the title screen, whatever else is given\n"
         "  --rounds N             against the bot: whoever wins N rounds wins the match\n"
         "  --draft                with --rounds: choose one of four items before each round instead of buying them\n"
         "  --no-camps             without the wild creatures that carry gold\n"
         "  --mode N               with --rounds, who fights whom: 0 a duel, 1 to 4 three to six on their own, 5 two teams of two, 6 of three\n"
         "  --map NAME             where: knellwater or ruins\n"
         "  --level NAME           how well the bot plays: easy, normal, hard or brutal\n"
         "  --opponent dummy|bot   who to fight (default dummy)\n"
         "  --character ID         start as this character, for example tack\n"
         "  --versus ID            fight against this character\n"
         "  --zoom N               camera distance, 1 to 6 times closer\n"
         "  --host PORT            open a lobby in the local network, usually at port 27965\n"
         "  --join ADDRESS         enter the lobby of a PC in the local network\n"
         "  --size WxH             window size (default 1600x900)\n"
         "  --seed N               seed for the simulation\n"
         "  --assets DIR           use this assets folder\n"
         "  --script FILE          play back timed input with fixed time steps\n"
         "  --replays              with --script, show the last blow of a round again\n"
         "  --progress FILE        with --script, read and keep levels and challenges here\n"
         "  --real-time            with --script, keep to the clock and use Steam\n"
         "  --self-play            with --script, a bot plays your fighter\n"
         "  --draw-every N         with --script, draw only every Nth step\n"
         "  --sound-out FILE       with --script, write the sound to this .wav file\n"
         "  --portraits DIR        write pictures of every fighter into this folder and stop, for tools/cut_portraits.py\n"
         "  --speed-test FILE      play a fight at every picture quality, write how fast each was and stop\n"
         "  --mute                 play without sound\n"
         "  --log                  print hits, deaths and rounds to stdout\n"
         "  --validation           enable Vulkan validation layers\n";
}
static bool toNumber(const char* s, unsigned long& out) {
  if (*s < '0' || *s > '9') return false;
  char* end = nullptr;
  out = std::strtoul(s, &end, 10);
  return *end == 0;
}
bool parseOptions(int argc, char** argv, Options& o, std::string& error) {
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--log") { o.log = true; continue; }
    if (a == "--self-play") { o.selfPlay = true; continue; }
    if (a == "--replays") { o.replays = true; continue; }
    if (a == "--real-time") { o.realTime = true; continue; }
    if (a == "--validation") { o.validation = true; continue; }
    if (a == "--draft") { o.draft = true; continue; }
    if (a == "--no-camps") { o.camps = false; continue; }
    if (a == "--menu") { o.menu = true; continue; }
    if (a == "--mute") { o.mute = true; continue; }
    if (a == "--help" || a == "-h") { o.help = true; continue; }
    if (a != "--script" && a != "--progress" && a != "--mode" && a != "--map" && a != "--opponent" && a != "--size" && a != "--seed" && a != "--assets" && a != "--draw-every" && a != "--sound-out" && a != "--host" && a != "--join" && a != "--character" && a != "--versus" && a != "--zoom" && a != "--rounds" && a != "--level" && a != "--portraits" && a != "--speed-test" && a != "+connect_lobby") {
      error = "Unknown option " + a + ".\n\n" + usage();
      return false;
    }
    if (i + 1 >= argc) { error = "Option " + a + " needs a value."; return false; }
    const char* v = argv[++i];
    unsigned long n = 0;
    o.direct |= a == "--script" || a == "--character" || a == "--versus" || a == "--opponent" || a == "--zoom" || a == "--rounds" || a == "--level";
    if (a == "--script") o.script = v;
    else if (a == "--progress") o.progress = v;
    else if (a == "--assets") o.assets = v;
    else if (a == "--portraits") o.portraits = v, o.width = o.height = 1024;
    else if (a == "--speed-test") o.speedTest = v, o.direct = o.versusBot = o.mute = true;
    else if (a == "--join") o.join = v;
    else if (a == "--character") o.character = v;
    else if (a == "--versus") o.versus = v;
    else if (a == "--map") o.map = v;
    else if (a == "--sound-out") o.soundOut = v;
    else if (a == "+connect_lobby") o.lobby = std::strtoull(v, nullptr, 10);
    else if (a == "--host") {
      if (!toNumber(v, n) || n < 1 || n > 65535) { error = "--host must be a port between 1 and 65535."; return false; }
      o.host = uint16_t(n);
    } else if (a == "--opponent") {
      if (!std::strcmp(v, "bot")) o.versusBot = true;
      else if (!std::strcmp(v, "dummy")) o.versusBot = false;
      else { error = "--opponent must be dummy or bot."; return false; }
    } else if (a == "--size") {
      int w = 0, h = 0; char rest = 0;
      if (std::sscanf(v, "%dx%d%c", &w, &h, &rest) != 2 || w < 320 || h < 200 || w > 16384 || h > 16384) {
        error = "--size must look like 1280x720, at least 320x200."; return false;
      }
      o.width = w; o.height = h;
    } else if (a == "--zoom") {
      char* end = nullptr;
      o.zoom = std::strtof(v, &end);
      if (*end || !(o.zoom >= 1 && o.zoom <= 6)) { error = "--zoom must be between 1 and 6."; return false; }
    } else if (a == "--rounds") {
      if (!toNumber(v, n) || n < 1 || n > 10) { error = "--rounds must be between 1 and 10."; return false; }
      o.rounds = int(n), o.versusBot = true;
    } else if (a == "--mode") {
      if (!toNumber(v, n) || n > 6) { error = "--mode must be between 0 and 6."; return false; }
      o.mode = int(n);
    } else if (a == "--level") {
      constexpr const char* kNames[] = {"easy", "normal", "hard", "brutal"};
      for (int i = 0; i < 4; ++i) if (!std::strcmp(v, kNames[i])) o.level = i;
      if (o.level < 0) { error = "--level must be easy, normal, hard or brutal."; return false; }
      o.versusBot = true;
    } else if (a == "--seed") {
      if (!toNumber(v, n)) { error = "--seed must be a whole number."; return false; }
      o.seed = uint32_t(n);
    } else {
      if (!toNumber(v, n) || n < 1 || n > 600) { error = "--draw-every must be between 1 and 600."; return false; }
      o.drawEvery = int(n);
    }
  }
  return true;
}
}
