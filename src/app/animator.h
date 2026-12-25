#pragma once
#include "render/renderer.h"
namespace vor {
// Plays one clip at a time and crossfades from the previous one.
class Animator {
public:
  // A new clip or a new key starts a crossfade; the same pair keeps playing.
  void play(int clip, int key, float duration, bool loop, float startTime = 0);
  void setTime(float t) { cur_.time = t; }
  void advance(float dt, float rate);          // rate applies to the current clip; the fading one coasts
  void snap() { fade_ = 1; }
  float time() const { return cur_.time; }
  int key() const { return key_; }
  void apply(Instance&) const;
private:
  struct Track { int clip = -1; float time = 0, duration = 0; bool loop = true; float shown() const; };
  Track cur_, old_;
  int key_ = -1;
  float fade_ = 1, oldRate_ = 1, rate_ = 1;
};
// Maps seconds since the cast started to clip time so that the blow lands exactly at `at`
// and the follow-through fills what is left of the ability.
float strikeWarp(float t, float at, float total, float strike, float duration);
}
