#pragma once
#include <functional>
#include <vector>
#include "content.h"
namespace vor {
// How a long body lies: drawn as pieces of skin along a line, see CoilLook.
struct Lie {
  std::function<glm::vec3(float)> line;           // on the ground, metres behind the middle of the head
  float length = 4, thick = .3f, head = 1;        // thick: half its width; head: how large the head is
  float neck = 1.5f;                              // metres until the body has come down from the head to the ground
  std::function<float(float)> seen, gone, glow;   // by metres behind the neck; missing = all of it, nothing, 1
  glm::vec3 heat{0};                              // light on all of the skin
  std::vector<glm::vec2> gulps;                   // what it has swallowed: metres behind the neck, and how much it bulges
};
void emitBody(const Renderer&, const CoilLook&, const Instance& head, const Lie&, std::vector<Instance>& out);
void emitHood(const Renderer&, const CoilLook&, const Instance& head, float shut, std::vector<Instance>& out);
glm::vec3 orbColor(int look);

// What the picture remembers of a long body.
struct Coils {
  std::vector<float> seen;                        // every metre of it, 0 hidden .. 1 in view
  std::vector<glm::vec2> gulps;
  float head = 1, rise = 0, glow = 1, phase = 0, thick = .3f, length = 0, trailing = 0;
  float shut = 0, storm = 0;                      // how far the plates around its head are shut, and how strong its storm blows
  bool on = false;
  bool exists() const { return on; }
};
}
