#include "effects.h"
// What music looks like: fronts of sound that run through the air, black water, falling bones and a great organ.
namespace vor {
namespace {
constexpr size_t kMostWires = 160;
glm::vec3 whiter(glm::vec3 c, float k) { return glm::mix(c, glm::vec3(1), k); }
}

void Effects::crescent(glm::vec3 middle, glm::vec2 dir, float half, float bend, glm::vec3 color, float width) {
  if (wires_.size() >= kMostWires) return;
  Trail t; t.color = glm::vec4(color, 1);
  const glm::vec2 side(-dir.y, dir.x);
  for (int k = 0; k <= 10; ++k) {
    const float q = float(k) / 5 - 1, thick = std::sqrt(std::max(0.f, 1 - q * q));
    t.points.push_back(glm::vec4(middle + ground(side * (half * q) - dir * (half * bend * q * q)), width * thick + .002f));
  }
  wires_.push_back(std::move(t));
}

// Air that is pushed out of the pipes over his shoulders: dust, a hard light and two waves.
void Effects::blast(glm::vec3 at, glm::vec2 dir, const FxStyle& s) {
  const float base = angleOf(dir), k = s.weight;
  const glm::vec2 p(at.x, at.z);
  for (int i = 0, n = int(16 * k); i < n; ++i) {
    const glm::vec2 v = dirOf(base + rng_.range(-.6f, .6f)) * rng_.range(3.f, 11.f) * k;
    spark(at, ground(v, rng_.range(-1.f, 1.6f)), whiter(s.color, i % 3 ? .1f : .7f) * 2.8f, .05f, .01f, rng_.range(.1f, .28f), 0, 5, .05f);
  }
  for (int i = 0; i < 4; ++i) puff(at + ground(dir * .2f), ground(dirOf(base + rng_.range(-.5f, .5f)) * rng_.range(1.f, 3.4f) * k, rng_.range(.1f, .7f)), glm::vec3(.42f, .38f, .33f), .30f * std::min(1.f, k), .12f, rng_.range(.35f, .7f) * k, rng_.range(.3f, .6f), .3f, 3);
  if (marks_.size() < 70) mark(DecalShape::Cone, p, base, {.6f, .62f}, {1.9f * k, .5f}, glm::vec4(s.color * 1.3f, .55f), .20f);
  glow(at, s.color * (9.f * k), 3.2f * k, .13f);
}

void Effects::tide(glm::vec2 pos, float radius, const FxStyle& s, float strength) {
  const float k = .35f + .65f * strength;
  mark(DecalShape::Ring, pos, 0, {radius * .22f, radius * .34f * k}, {radius, .07f}, glm::vec4(s.color * (1.1f + .9f * k), .85f * k), .55f);
  mark(DecalShape::Ring, pos, 0, {radius * .12f, radius * .10f}, {radius * .82f, .03f}, glm::vec4(s.core * 1.2f, .55f * k), .62f);
  mark(DecalShape::Disc, pos, 0, {radius * .5f, 0}, {radius, 0}, glm::vec4(s.color * .30f, .60f * k), .70f);
  for (int i = 0, n = int(radius * 11 * k); i < n; ++i) {               // spray along its edge
    const glm::vec2 d = dirOf(float(i) / float(n) * 2 * kPi + rng_.range(-.12f, .12f));
    spark(ground(pos + d * radius * rng_.range(.25f, .6f), .08f), ground(d * radius * rng_.range(1.2f, 2.2f), rng_.range(1.2f, 3.6f) * k), glm::mix(s.color, s.core, rng_.unit() * .7f) * 1.5f, rng_.range(.03f, .07f), .012f, rng_.range(.3f, .6f), -11, 1.6f, .04f);
  }
  for (int i = 0, n = int(radius * 3.4f * k); i < n; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * radius * rng_.range(.2f, .6f), .12f), ground(d * radius * rng_.range(.6f, 1.2f), rng_.range(.05f, .4f)), glm::vec3(.40f, .52f, .54f), .26f * k, .3f, rng_.range(.7f, 1.2f), rng_.range(.5f, .9f), 0, 2.2f);
  }
  glow(ground(pos, 1.f), s.color * (7.f * k), radius * 1.6f, .4f);
}

void Effects::clatter(glm::vec2 pos, float radius, const FxStyle& s) {
  const bool big = radius > 2;
  mark(DecalShape::Ring, pos, 0, {radius * .2f, radius * .2f}, {radius, .05f}, glm::vec4(s.color * 1.6f, .8f), .26f);
  if (big) mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(s.color * .7f, .5f), .4f);
  for (int i = 0, n = int(radius * (big ? 20 : 11)); i < n; ++i) {       // splinters that jump and fall
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * radius * .15f, .15f), ground(d * radius * rng_.range(1.f, 3.4f), rng_.range(1.8f, 6.f)), s.color * rng_.range(.5f, 1.1f), rng_.range(.04f, .10f), .03f, rng_.range(.35f, .75f), -16, 1, .035f);
  }
  for (int i = 0, n = int(radius * 5); i < n; ++i) dust(pos + dirOf(rng_.range(0, 2 * kPi)) * radius * rng_.range(.1f, .5f), dirOf(rng_.range(0, 2 * kPi)) * radius * rng_.range(.8f, 2.f), rng_.range(.45f, .9f), .5f);
  if (big) stain(art_.crater, pos, radius * .8f, glm::vec3(.10f, .08f, .06f), glm::vec3(.030f, .028f, .026f), .7f, .6f, 4);
  glow(ground(pos, .8f), s.color * (big ? 13.f : 4.f), radius * 2.f, big ? .24f : .14f);
}

void Effects::toll(glm::vec2 pos, float radius, const FxStyle& s) {
  for (int i = 0; i < 3; ++i) mark(DecalShape::Ring, pos, 0, {radius * .1f * float(i), .22f}, {radius * (1 - .22f * float(i)), .04f}, glm::vec4(whiter(s.color, .2f) * 2.2f, .9f - .25f * float(i)), .30f + .07f * float(i));
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(s.color * .9f, .45f), .30f);
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos, .7f), ground(d * radius * rng_.range(1.5f, 5.f), rng_.range(0.f, 4.f)), whiter(s.color, i % 4 ? .1f : .8f) * 2.8f, .07f, .01f, rng_.range(.18f, .42f), -4, 3, .05f);
  }
  for (int i = 0; i < 5; ++i) dust(pos, dirOf(rng_.range(0, 2 * kPi)) * radius * rng_.range(1.f, 2.2f), rng_.range(.5f, .9f), .45f);
  glow(ground(pos, 1.f), s.color * 14.f, radius * 2.6f, .2f);
}

void Effects::tremor(glm::vec2 pos, float strength) {
  mark(DecalShape::Ring, pos, 0, {1.2f, .10f + .10f * strength}, {4.5f + 5 * strength, .02f}, glm::vec4(glm::vec3(1.f, .55f, .16f) * (1.f + strength), .16f + .30f * strength), .50f);
  for (int i = 0, n = int(3 + 9 * strength); i < n; ++i) {               // sparks and dust jump off the ground all around
    const glm::vec2 at = pos + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(1.6f, 4.f + 4 * strength);
    spark(ground(at, .05f), glm::vec3(rng_.range(-.3f, .3f), rng_.range(1.2f, 2.4f + 1.6f * strength), rng_.range(-.3f, .3f)), glm::vec3(1.f, .58f, .20f) * 2.2f, .035f, .008f, rng_.range(.3f, .6f), -5, 1, .03f);
    if (i % 3 == 0) dust(at, dirOf(rng_.range(0, 2 * kPi)) * .5f, rng_.range(.3f, .6f), .22f * strength);
  }
}

void Effects::pipes(glm::vec2 pos, float radius, const FxStyle& s) {
  mark(DecalShape::Ring, pos, 0, {radius * .5f, radius * .4f}, {radius * 1.2f, .06f}, glm::vec4(s.color * 1.5f, .8f), .8f);
  for (int i = 0; i < 34; ++i) {
    const glm::vec2 d = dirOf(float(i) / 34 * 2 * kPi + rng_.range(-.1f, .1f));
    puff(ground(pos + d * radius * rng_.range(.8f, 1.05f), .1f), ground(d * rng_.range(.3f, 1.6f), rng_.range(.3f, 1.8f)), glm::vec3(.46f, .42f, .37f) * rng_.range(.8f, 1.15f), .6f, .3f, rng_.range(.7f, 1.3f), rng_.range(.7f, 1.4f), 0, 2);
    spark(ground(pos + d * radius, .1f), ground(d * rng_.range(.5f, 2.f), rng_.range(2.f, 6.f)), glm::vec3(.40f, .36f, .31f), rng_.range(.04f, .09f), .03f, rng_.range(.4f, .8f), -14, .8f, .02f);
  }
  glow(ground(pos, 1.2f), s.color * 10.f, radius * 2.5f, .7f);
}

// The last chord. Every pipe speaks: columns of light all around, wave after wave along the ground, and the dust of the whole place in the air.
void Effects::speak(glm::vec3 at, glm::vec3 color, float k) {
  spark(at, {0, .4f, 0}, whiter(color, .35f) * (2.4f * k), .22f * k + .06f, .05f, .16f, 0, 1);
  for (int i = 0, n = int(5 * k); i < n; ++i) spark(at + rng_.inSphere() * .05f, ground(dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.1f, .7f), rng_.range(1.4f, 3.6f) * k), whiter(color, i % 3 ? .1f : .7f) * 2.6f, .045f, .01f, rng_.range(.25f, .55f), .8f, 2.2f, .04f);
  puff(at, {rng_.range(-.2f, .2f), rng_.range(.7f, 1.2f), -.1f}, glm::mix(glm::vec3(.50f, .46f, .40f), color, .25f), .16f * k, .08f, .42f, .6f, .3f, 1.6f);
}
void Effects::rises(glm::vec2 pos, glm::vec3 color, float k) {
  mark(DecalShape::Ring, pos, 0, {.08f, .10f}, {.55f, .02f}, glm::vec4(color * 1.6f, .8f * k), .35f);
  for (int i = 0, n = int(9 * k); i < n; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * .1f, .08f), ground(d * rng_.range(.3f, 1.2f), rng_.range(1.5f, 4.f)), glm::mix(glm::vec3(.42f, .37f, .30f), color * 2.f, rng_.unit()), rng_.range(.03f, .06f), .015f, rng_.range(.3f, .6f), -10, 1, .03f);
  }
  dust(pos, dirOf(rng_.range(0, 2 * kPi)) * .5f, .5f, .35f * k);
}
// Steam out of every seam, soot, and a sour red light that goes out.
void Effects::choke(glm::vec2 pos) {
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * .2f, rng_.range(.8f, 1.7f)), ground(d * rng_.range(.8f, 3.4f), rng_.range(.2f, 1.8f)), i % 3 ? glm::vec3(.62f, .62f, .62f) : glm::vec3(.10f, .09f, .09f), .42f, .16f, rng_.range(.7f, 1.3f), rng_.range(.6f, 1.3f), .5f, 2.4f);
    spark(ground(pos, 1.4f), ground(d * rng_.range(1.f, 4.f), rng_.range(.5f, 4.f)), glm::vec3(1.f, .22f, .08f) * 1.8f, .05f, .01f, rng_.range(.25f, .6f), -9, 1.5f, .04f);
  }
  mark(DecalShape::Ring, pos, 0, {.4f, .3f}, {2.6f, .04f}, glm::vec4(.75f, .08f, .04f, .7f), .4f);
  glow(ground(pos, 1.3f), glm::vec3(1.f, .14f, .06f) * 9.f, 4.f, .35f);
}

void Effects::chord(glm::vec2 pos, float radius, const FxStyle& s) {
  for (int i = 0; i < 5; ++i) mark(DecalShape::Ring, pos, 0, {.4f + .3f * float(i), .7f}, {radius * (1 - .13f * float(i)), .08f}, glm::vec4(whiter(s.color, .25f) * (2.8f - .35f * float(i)), .95f), .42f + .11f * float(i));
  mark(DecalShape::Disc, pos, 0, {radius * .4f, 0}, {radius, 0}, glm::vec4(s.color * 1.5f, .7f), .6f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(s.color * .5f, .5f), 1.1f);
  for (int i = 0; i < 18; ++i) {
    const float a = float(i) / 18 * 2 * kPi, high = 3.2f + 2.6f * std::abs(std::sin(a * 1.5f));
    const glm::vec3 foot = ground(pos + dirOf(a) * 2.3f, .1f);
    strands_.push_back({foot, foot + ground(dirOf(a) * .5f, high), whiter(s.color, .2f) * 1.2f, .10f, 0, 1.2f, .55f, 0, true});
  }
  for (int i = 0; i < 110; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(.5f, 2.4f), rng_.range(.2f, 2.f)), ground(d * radius * rng_.range(.8f, 3.4f), rng_.range(.5f, 7.f)), whiter(s.color, i % 3 ? .1f : .8f) * 3.2f, .09f, .012f, rng_.range(.4f, 1.1f), -5, 2, .05f);
  }
  for (int i = 0; i < 26; ++i) dust(pos + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(1.f, radius * .5f), dirOf(rng_.range(0, 2 * kPi)) * radius * rng_.range(.8f, 1.8f), rng_.range(.8f, 1.6f), .5f);
  stain(art_.crater, pos, radius * .6f, s.color * 1.4f, glm::vec3(.032f, .028f, .026f), .85f, 1.4f, 7);
  spark(ground(pos, 1.3f), {}, s.core * 3.f, radius * .55f, radius * .2f, .10f);
  glow(ground(pos, 2.2f), s.color * 34.f, radius * 2.2f, .55f);
}
}
