#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
namespace vor {
// Watches how fast the game runs and puts it into words, for F3 and for the speed test.
class Speed {
public:
  void frame(float ms, float waited);         // once per frame: how long it took, and how much of that was only waiting for the graphics card or the screen
  void clear();
  std::string words(const Renderer&, bool automatic, int limit) const;     // a few lines, the important ones first. limit: see Settings
private:
  std::vector<float> last_;                   // milliseconds of the latest frames, a ring
  size_t at_ = 0;
  float processor_ = 0;
};

// Plays the same fight at every quality, as fast as the PC can, and writes down how that went.
class SpeedTest {
public:
  bool update(Renderer&, float ms, float waited);               // once per frame; false when it is over
  const std::string& report() const { return report_; }
private:
  int level_ = -1;
  float time_ = 0, processor_ = 0;
  std::vector<float> frames_;
  std::string report_;
};
}
