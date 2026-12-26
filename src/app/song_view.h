#pragma once
#include <functional>
#include <string>
#include <vector>
#include "render/renderer.h"
#include "sim/sim.h"
#include "ui.h"
namespace vor {
// The notes of a song around the fighter who plays it. Each key has a third of the circle at the feet: the first on the left, the second below, the
// third on the right. A note is an arc that closes in on the circle and touches it at the moment its key has to go down. Between the songs a thin
// ring does the same for every beat. Only reads the world: `ahead` says how many steps the picture is ahead of the last step of the simulation.
class SongView {
public:
  void reset() { *this = {}; }
  void event(const World&, const Event&);                       // those of the fighter that is shown
  void update(float dt, const World&, const Fighter&);
  void ground(FrameScene&, const World&, const Fighter&, glm::vec2 pos, float ahead) const;
  // The keys on the circle, how each press was, and the run. at: turns a place on the ground into pixels.
  template <class At> void over(Ui& ui, const World& w, const Fighter& f, glm::vec2 pos, float ahead, At&& at) const {
    glm::vec2 spots[kPlaces];
    for (int i = 0; i < kPlaces; ++i) if (!at(pos + place(i), spots[i])) return;
    draw(ui, w, f, ahead, spots, [&](int key, float far) { glm::vec2 out(-1e3f); at(pos + way(key) * far, out); return out; });
  }
  // Somebody else's: a ring that beats with them, and the arcs of their song only as light.
  static void beat(FrameScene&, const World&, const Fighter&, glm::vec2 pos, float ahead, glm::vec3 color, float seen);
private:
  static constexpr int kPlaces = 5;                             // of the three keys, the run and the verdict on a song
  static glm::vec2 place(int), way(int key);
  void draw(Ui&, const World&, const Fighter&, float ahead, const glm::vec2 (&spots)[kPlaces], const std::function<glm::vec2(int, float)>& heads) const;
  struct Lane { int verdict = -1; float age = 9; bool missed = false; } lanes_[3], blow_;       // blow_: an attack or a step in time
  float stageAge_ = 9, endAge_ = 9, open_ = 0, run_ = 0;        // open_: 0..1, how far the circle has come up for a song; run_: since the last note of the run
  int stage_ = 0, shown_ = 0; float well_ = 0; bool flawless_ = false;
};
}
