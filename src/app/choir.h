#pragma once
#include <vector>
#include "effects.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// The pipes that stand up behind a musician while a song goes well: one more with every level, so that everybody can see from afar how dangerous the song has
// become. Each note that is hit makes one of them speak. When the wind runs out they break and fall over, and with the last chord they all go up at once.
// Before and during a swell of the music between the songs, three of them come up as well. Only for show.
class Choir {
public:
  void reset() { all_.clear(); }
  void event(const World&, const Event&, Effects&);
  void update(float dt, const World&, int fighter, glm::vec2 pos, float up, float beat, float seen, const std::vector<glm::vec2>& others, Effects&);      // beat: 0..1, since the last one
  float swing(int fighter) const;                            // 0..1, how much the place around plays along
  void emit(FrameScene&, ModelId pipe, int fighter) const;
private:
  static constexpr int kPipes = 10;
  struct Pipe { float up = 0, lit = 0, hop = 0, fall = 0, gone = 0, thin = 0; glm::vec2 at{0}, thrown{0}; glm::vec3 color{1}; };     // fall: seconds since it broke; gone: since it went up with the chord; thin: somebody stands behind it
  struct One { Pipe pipes[kPipes]; float seen = 0, high = 0, sour = 9, beat = 0, time = 0, swing = 0; int stand = 0; bool chord = false, trio = false; };      // chord: the last one of the song has sounded; trio: those of a swell
  void rise(One&, bool chord, Effects&);
  std::vector<One> all_;
  One& of(int fighter) { if (size_t(fighter) >= all_.size()) all_.resize(size_t(fighter) + 1); return all_[size_t(fighter)]; }
  static glm::vec2 spot(int i, bool trio);
  static float tall(int i, bool trio);
};
}
