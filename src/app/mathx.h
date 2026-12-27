#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
namespace vor {
constexpr float kPi = 3.14159265f;
inline glm::vec2 dirOf(float angle) { return {std::sin(angle), std::cos(angle)}; }
inline float angleOf(glm::vec2 d) { return std::atan2(d.x, d.y); }
inline glm::vec3 ground(glm::vec2 p, float y = 0) { return {p.x, y, p.y}; }
inline float saturate(float v) { return std::clamp(v, 0.f, 1.f); }
// Frame-rate independent approach factor.
inline float damp(float rate, float dt) { return 1.f - std::exp(-rate * dt); }
inline float approach(float v, float target, float step) { return v < target ? std::min(v + step, target) : std::max(v - step, target); }
inline float wrapAngle(float a) { return a - 2 * kPi * std::floor((a + kPi) / (2 * kPi)); }
inline float lerpAngle(float a, float b, float t) { return a + wrapAngle(b - a) * t; }
inline glm::vec2 safeDir(glm::vec2 v, glm::vec2 fallback) { float l = glm::length(v); return l > 1e-4f ? v / l : fallback; }
// Smooth pseudo noise in -1..1 for shake and flicker.
inline float wobble(float t, float seed) {
  return (std::sin(t * 1.f + seed) + std::sin(t * 2.31f + seed * 1.7f) + std::sin(t * 4.73f + seed * 2.9f)) / 3.f;
}
class Random {
public:
  explicit Random(uint32_t seed = 0x9e3779b9u) : s_(seed ? seed : 1u) {}
  float unit() { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return float(s_ >> 8) / 16777216.f; }
  float range(float a, float b) { return a + (b - a) * unit(); }
  glm::vec3 inSphere() {
    float z = range(-1, 1), a = range(0, 2 * kPi), r = std::sqrt(std::max(0.f, 1 - z * z)), k = std::cbrt(unit());
    return glm::vec3(r * std::cos(a), z, r * std::sin(a)) * k;
  }
private:
  uint32_t s_;
};
// How far somebody's eyes are shut, 0..1: one blink every few seconds, now and then two in a row. who: tells people apart, so that they don't all blink at once.
inline float blinking(float time, uint32_t who) {
  constexpr float kEvery = 3.6f, kShuts = .06f, kStays = .04f, kOpens = .11f, kAgain = .27f;
  const float n = std::floor(time / kEvery);
  Random r(who * 0x9e3779b1u ^ uint32_t(int32_t(n)) * 0x85ebca6bu ^ 0x5bd1e995u);
  r.unit(), r.unit();
  float t = time - n * kEvery - r.range(.1f, kEvery - .6f);
  if (r.unit() < .18f && t > kAgain) t -= kAgain;
  if (t <= 0 || t >= kShuts + kStays + kOpens) return 0;
  const float k = std::clamp(t < kShuts ? t / kShuts : (kShuts + kStays + kOpens - t) / kOpens, 0.f, 1.f);
  return k * k * (3 - 2 * k);
}
}
