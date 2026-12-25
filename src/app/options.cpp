#include "options.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace vor {
const char* usage() {
  return "voracity [options]\n"
         "  --opponent dummy|bot   who to fight (default dummy)\n"
         "  --size WxH             window size (default 1600x900)\n"
         "  --seed N               seed for the simulation\n"
         "  --assets DIR           use this assets folder\n"
         "  --script FILE          play back timed input with fixed time steps\n"
         "  --draw-every N         with --script, draw only every Nth step\n"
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
    if (a == "--validation") { o.validation = true; continue; }
    if (a == "--help" || a == "-h") { o.help = true; continue; }
    if (a != "--script" && a != "--opponent" && a != "--size" && a != "--seed" && a != "--assets" && a != "--draw-every") {
      error = "Unknown option " + a + ".\n\n" + usage();
      return false;
    }
    if (i + 1 >= argc) { error = "Option " + a + " needs a value."; return false; }
    const char* v = argv[++i];
    unsigned long n = 0;
    if (a == "--script") o.script = v;
    else if (a == "--assets") o.assets = v;
    else if (a == "--opponent") {
      if (!std::strcmp(v, "bot")) o.versusBot = true;
      else if (!std::strcmp(v, "dummy")) o.versusBot = false;
      else { error = "--opponent must be dummy or bot."; return false; }
    } else if (a == "--size") {
      int w = 0, h = 0; char rest = 0;
      if (std::sscanf(v, "%dx%d%c", &w, &h, &rest) != 2 || w < 320 || h < 200 || w > 16384 || h > 16384) {
        error = "--size must look like 1280x720, at least 320x200."; return false;
      }
      o.width = w; o.height = h;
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
