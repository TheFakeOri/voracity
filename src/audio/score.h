#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace vor {
struct Clip;
// Music as a list of strokes, each a sound of its own at a certain moment. The game puts its music together from them while it runs, so that one song can be
// played at any pace and as large or as small as the fight asks for, see Audio::compose(). It is a loop: whatever rings on over the end comes in again at the beginning.
struct Score {
  struct Stroke {
    std::string sound;                       // a cue of the kind "band"
    double at = 0, length = 0;               // seconds; length 0 = as long as the recording. A looped one needs a length
    float pitch = 1, volume = 1, pan = .5f;  // pan: 0 left .. 1 right
    float attack = .004f, release = .06f;    // seconds; release comes after `length`
  };
  double seconds = 0;
  float hall = .2f, tail = 1.6f, dark = .5f;  // how much echo there is, how long it rings, and how fast its treble goes, 0..1
  float volume = 1;
  std::vector<Stroke> strokes;
};
struct Take { const Clip* clip = nullptr; bool loop = false; double at = 0, length = 0, rate = 1; float left = 1, right = 1, attack = .004f, release = .06f; };
// Stereo, and exactly as long as the loop.
std::vector<int16_t> mixDown(const std::vector<Take>&, double seconds, float hall, float tail, float dark, float volume);
}
