#pragma once
#include "render/renderer.h"
namespace vor {
// Plays one clip at a time and crossfades from the previous one. A clip that is replaced while it still fades in goes on doing so underneath,
// so that a quick succession of moves never jumps from pose to pose.
class Animator {
public:
  static constexpr float kFade = .1f;
  // A new clip or a new key starts a crossfade of `fade` seconds; the same pair keeps playing.
  void play(int clip, int key, float duration, bool loop, float startTime = 0, float fade = kFade);
  void setTime(float t) { cur_.time = t; }
  void advance(float dt, float rate);          // rate applies to the current clip; the fading ones coast
  void snap() { fade_ = 1; }
  float time() const { return cur_.time; }
  int key() const { return key_; }
  void apply(Instance&) const;
private:
  struct Track { int clip = -1; float time = 0, duration = 0; bool loop = true; float shown() const; };
  Track cur_, old_, older_;                    // the clip, the one it replaces, and the one that was replacing
  int key_ = -1;
  float fade_ = 1, fadeFor_ = kFade, oldRate_ = 1, rate_ = 1;
  float under_ = 1, underFor_ = kFade;         // how far old_ has replaced older_
};
// Maps seconds since the cast started to clip time so that the blow lands exactly at `at`
// and the follow-through fills what is left of the ability.
float strikeWarp(float t, float at, float total, float strike, float duration);
}
