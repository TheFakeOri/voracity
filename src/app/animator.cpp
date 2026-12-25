#include "animator.h"
#include "mathx.h"
namespace vor {
namespace { constexpr float kFade = 0.1f; }
float Animator::Track::shown() const {
  if (duration <= 0) return 0;
  return loop ? time - duration * std::floor(time / duration) : std::clamp(time, 0.f, duration * 0.999f);
}
void Animator::play(int clip, int key, float duration, bool loop, float startTime) {
  if (clip == cur_.clip && key == key_) return;
  if (key_ != -1) {
    if (fade_ > 0.5f || old_.clip < 0) { old_ = cur_; oldRate_ = rate_; }  // mid-fade, keep whichever pose dominates
    fade_ = 0;
  }
  cur_ = {clip, startTime, duration, loop};
  key_ = key;
}
void Animator::advance(float dt, float rate) {
  rate_ = rate;
  cur_.time += dt * rate;
  old_.time += dt * oldRate_;
  fade_ = std::min(1.f, fade_ + dt / kFade);
}
void Animator::apply(Instance& i) const {
  if (fade_ >= 1 || old_.clip < 0) { i.clipA = cur_.clip; i.timeA = cur_.shown(); i.clipB = -1; i.blend = 0; return; }
  i.clipA = old_.clip; i.timeA = old_.shown();
  i.clipB = cur_.clip; i.timeB = cur_.shown();
  i.blend = fade_ * fade_ * (3 - 2 * fade_);
}
float strikeWarp(float t, float at, float total, float strike, float duration) {
  if (duration <= 0) return 0;
  // An instant blow starts just before the strike pose; a normal one starts with the wind-up.
  if (at < 0.02f) { at = 0; }
  if (t < at) {
    float k = t / at;
    return strike * (at < 0.12f ? 0.45f + 0.55f * k : k);     // very short wind-ups skip the slow beginning of the clip
  }
  float rest = std::max(total - at, 0.12f), speed = std::clamp((duration - strike) / rest, 0.6f, 2.6f);
  return std::min(strike + (t - at) * speed, duration * 0.999f);
}
}
