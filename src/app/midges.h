#pragma once
#include <vector>
#include "effects.h"
namespace vor {
// The cloud of tiny flies that goes wherever Vesna Cull's mind is: thick around the fly she flies, thin around the others, and over to the next one when she
// changes. Those she has frightened get some of their own. It is only a picture and knows nothing about the rules.
class Midges {
public:
  // Where some of them want to be. wild: 0 calm, 1 furious. burst: they were just blown away from here.
  struct Hive { int id = 0; glm::vec3 pos{0}; glm::vec2 vel{0}; float radius = .5f; int count = 0; float wild = 0; float bright = .14f; };      // bright: how many of them catch the light
  void reset() { all_.clear(); }
  void scatter(glm::vec3 from, float reach, float speed);        // whoever is that close gets blown away and has to find back
  void update(const std::vector<Hive>&, float share, float dt);  // share: how many of them a weak machine can show
  void emit(FrameScene&, int picture) const;
private:
  struct One { glm::vec3 pos, vel; int hive; float seed, age = 0, fade = 0, dazed = 0, bright = .14f; };
  std::vector<One> all_;
  float time_ = 0, next_ = 0;
};
}
