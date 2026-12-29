#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "sim/sim.h"
#include "ui.h"
namespace vor {
// The notes of a song. They fall down three lanes, one for each key, and reach the line at the bottom at the moment their key has to go down. Around the
// feet of the fighter a thin ring closes in on every beat, for blows and steps. Only reads the world: `ahead` says how many steps the picture is ahead
// of the last step of the simulation.
class SongView {
public:
  void reset() { *this = {}; }
  void event(const World&, const Event&);                       // those of the fighter that is shown
  void update(float dt, const World&, const Fighter&);
  void ground(FrameScene&, const World&, const Fighter&, glm::vec2 pos, float ahead) const;
  // The lanes, how each press was, and the run. at: turns a place on the ground into pixels.
  // foes: where the opponents stand that can be seen.
  template <class At> void over(Ui& ui, const World& w, const Fighter& f, glm::vec2 pos, float ahead, const std::vector<glm::vec2>& foes, At&& at) const {
    glm::vec2 spots[kPlaces];
    for (int i = 0; i < kPlaces; ++i) if (!at(pos + place(i), spots[i])) return;
    float veiled = 0;                                           // the board lets those behind it shine through
    for (const glm::vec2 foe : foes) if (glm::vec2 on; at(foe, on)) veiled = std::max(veiled, covers(ui, on));
    draw(ui, w, f, ahead, spots, veiled, !foes.empty());
  }
  // Somebody else's: a ring that beats with them, and the arcs of their song only as light.
  static glm::vec4 ink(int key);                               // the colour of a lane
  static void beat(FrameScene&, const World&, const Fighter&, glm::vec2 pos, float ahead, glm::vec3 color, float seen);
private:
  static constexpr int kPlaces = 3;                             // of the word for a blow, the run and the verdict on a song
  static glm::vec2 place(int);
  static float covers(const Ui&, glm::vec2 feet);              // 0..1, how much of somebody standing there the lanes hide
  void draw(Ui&, const World&, const Fighter&, float ahead, const glm::vec2 (&spots)[kPlaces], float veiled, bool watched) const;
  void lanes(Ui&, const World&, const Fighter&, float ahead, float veiled) const;
  struct Lane { int verdict = -1; float age = 9; bool missed = false; } lanes_[3], blow_;       // blow_: an attack or a step in time
  float stageAge_ = 9, endAge_ = 9, levelAge_ = 9, open_ = 0, run_ = 0, seen_ = 0;        // open_: 0..1, how far the lanes have come up for a song; seen_: steps from the top of a lane to its line; run_: since the last note of the run
  int stage_ = 0, shown_ = 0, level_ = 0; float well_ = 0; bool flawless_ = false;
  float hurtAge_ = 9, chokeAge_ = 9, againAge_ = 9, beginAge_ = 9;       // since a wrong key, the end of the wind, an encore, and the beginning of the song
  float bellows_ = 1, lost_ = 1, heat_ = 0, pace_ = 0;                    // the wind as it is shown, and what ran out just now; 0..1, how hot the board glows; steps to the beat
  float apartAge_ = 9, toldAge_ = 9;                                      // since a song fell apart, and since two wrong keys in a row
  int song_ = -1; bool was_ = false, chord_ = false; std::string name_, by_;             // the piece; chord_: its last chord has sounded
  float shake() const;
};
}
