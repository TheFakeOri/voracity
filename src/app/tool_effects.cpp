#include "effects.h"
// What the weaver's tools look like at work: a beam and how it gathers, a shell, a hole, a snare, a star, and the thrown blade.
// All of it is a few ribbons, marks and sparks and never more than three lights at once.
namespace vor {
namespace {
constexpr size_t kMostStrands = 72, kMostWires = 64;
glm::vec3 whiter(glm::vec3 c, float k) { return glm::mix(c, glm::vec3(1), k); }
}

// Light is drawn together from all around, faster and faster, and a thin line shows where it will go.
void Effects::windUp(glm::vec3 at, glm::vec3 to, const FxStyle& s, float full, float dt) {
  const glm::vec3 way = to - at;
  for (float n = dt * (90.f + 260.f * full); n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .01f, 0)) * rng_.range(.5f, 1.5f - .5f * full);
    const float life = rng_.range(.14f, .26f);
    spark(at + d, -d / life, glm::mix(s.color, s.core, full) * 2.6f, .055f, .014f, life, 0, 0, .06f);
  }
  const float beat = 1 + .25f * std::sin(time_ * (30 + 50 * full));
  spark(at, {}, whiter(s.color, .35f + .4f * full) * (1.2f + 1.8f * full), (.12f + .34f * full) * beat, .08f, .035f);
  for (int i = 0; i < 3 && wires_.size() < kMostWires; ++i) {          // three threads wind themselves up around it
    Trail t; t.color = glm::vec4(whiter(s.color, .3f) * (.4f + .8f * full), 1);
    const float turn = time_ * (9 + 16 * full) + float(i) * 2.094f, tilt = .5f + .4f * float(i);
    for (int k = 0; k <= 14; ++k) {
      const float q = float(k) / 14, a = turn + q * 4.4f, r = (.62f - .30f * full) * (1 - .55f * q);
      const glm::vec3 p(std::cos(a) * r, std::sin(a) * r * std::sin(tilt), std::sin(a) * r * std::cos(tilt));
      t.points.push_back(glm::vec4(at + p, .028f * q));
    }
    wires_.push_back(std::move(t));
  }
  if (full > .35f && strands_.size() < kMostStrands) strands_.push_back({at, at + way, s.color, .02f + .02f * full, 0, .5f * full * beat, 0, 0, false});
  fires_.push_back({at, 2.f + 2.6f * full, s.color * (2.f + 9.f * full * beat)});
}
void Effects::ignition(glm::vec3 at, glm::vec2 dir, const FxStyle& s) {
  const float base = angleOf(dir);
  for (int i = 0; i < 40; ++i) {
    const glm::vec2 v = dirOf(base + rng_.range(-.75f, .75f)) * rng_.range(3.f, 15.f);
    spark(at, ground(v, rng_.range(-1.5f, 3.f)), whiter(s.color, i % 3 ? .1f : .8f) * 3.4f, .08f, .01f, rng_.range(.14f, .4f), -5, 4, .06f);
  }
  const glm::vec2 side(-dir.y, dir.x);
  for (float k : {-1.f, 1.f}) for (float out : {.3f, 1.f}) spark(at, ground(side * k * 9.f * out + dir * 3.f * (1 - out)) + glm::vec3(0, (1 - out) * 7.f, 0), s.core * 4.f, .15f, .02f, .16f, 0, 6, .16f);
  spark(at, {}, s.core * 4.f, 1.25f, .2f, .12f);
  const glm::vec2 p(at.x, at.z);
  mark(DecalShape::Ring, p, 0, {.3f, .3f}, {2.6f, .04f}, glm::vec4(s.color * 2.4f, .95f), .3f);
  mark(DecalShape::Cone, p, base, {1.2f, .35f}, {4.2f, .5f}, glm::vec4(s.color * 1.4f, .6f), .3f);
  glow(at, s.color * 26.f, 6.5f, .28f);
}
void Effects::lance(glm::vec3 from, glm::vec3 to, const FxStyle& s, float width, float strength, float dt) {
  beam(from, to, s, width, strength, dt);
  const glm::vec3 way = to - from;
  const float far = std::max(.1f, glm::length(way));
  if (strands_.size() + 1 < kMostStrands) strands_.push_back({from, to, s.color * .55f, width * (2.1f + .5f * std::sin(time_ * 41)), 0, .5f * strength});
  for (int i = 0; i < 4 && wires_.size() < kMostWires; ++i) {          // knots of light that run along it
    const float q = std::fmod(time_ * 26.f / far + float(i) * .25f, 1.f), l = std::min(.10f, .9f / far);
    Trail t; t.color = glm::vec4(s.core * (2.2f * strength), 1);
    for (int k = 0; k <= 4; ++k) t.points.push_back(glm::vec4(from + way * std::min(1.f, q + l * float(k) / 4), width * 1.7f * std::sin(kPi * float(k) / 4)));
    wires_.push_back(std::move(t));
  }
  const glm::vec2 end(to.x, to.z), dir = glm::normalize(glm::vec2(way.x, way.z) + glm::vec2(0, 1e-5f));
  const float beat = std::fmod(time_ * 5, 1.f);
  if (marks_.size() < 40 && beat < dt * 5) mark(DecalShape::Ring, end, 0, {.2f, .16f}, {1.5f, .03f}, glm::vec4(s.color * 2.2f, .9f), .3f);
  if (stains_.empty() || glm::distance(stains_.back().pos, end) > .55f) stain(art_.crater, end, .8f, s.color * 1.8f, glm::vec3(.03f, .026f, .034f), .8f, .9f, 4);
  for (float n = dt * 60 * strength; n > 0; n -= 1) {                  // what it burns off flies back at whoever holds it
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 v = dirOf(angleOf(-dir) + rng_.range(-1.2f, 1.2f)) * rng_.range(2.f, 8.f);
    spark(to, ground(v, rng_.range(.5f, 5.f)), whiter(s.color, .5f) * 3.6f, .07f, .01f, rng_.range(.2f, .5f), -12, 2, .05f);
  }
  if (rng_.unit() < dt * 16) puff(to + rng_.inSphere() * .2f, ground(-dir * 1.2f, rng_.range(.6f, 1.6f)), glm::vec3(.20f, .17f, .24f), .5f, .2f, rng_.range(.5f, .9f), rng_.range(.4f, .7f), .4f, 2);
  spark(from, {}, s.core * 2.4f, .44f * (1 + .2f * std::sin(time_ * 50)), .2f, .035f);
}

void Effects::cannon(glm::vec3 at, glm::vec2 dir, const FxStyle& s) {
  const float base = angleOf(dir);
  for (int i = 0; i < 34; ++i) {
    const glm::vec2 v = dirOf(base + rng_.range(-.4f, .4f)) * rng_.range(4.f, 17.f);
    spark(at, ground(v, rng_.range(-1.f, 3.5f)), whiter(s.color, i % 4 ? .1f : .7f) * 3.6f, .09f, .012f, rng_.range(.1f, .34f), -8, 5, .05f);
  }
  for (int i = 0; i < 16; ++i) {                                      // a ring of smoke rolls out of the mouth, the rest follows the shell
    const float a = float(i) / 10 * 2 * kPi;
    const glm::vec2 side(-dir.y, dir.x);
    if (i < 10) puff(at, ground(dir * 2.6f + side * std::cos(a) * 2.2f, std::sin(a) * 2.2f), glm::vec3(.46f, .40f, .34f), .6f, .16f, .6f, .55f, 0, 3.2f);
    else puff(at, ground(dir * rng_.range(3.f, 8.f), rng_.range(0.f, .8f)), glm::vec3(.42f, .37f, .32f), .55f, .2f, rng_.range(.5f, .8f), rng_.range(.4f, .7f), .3f, 3);
  }
  spark(at + ground(dir * .3f), {}, s.core * 4.f, 1.15f, .3f, .08f);
  const glm::vec2 p(at.x, at.z);
  mark(DecalShape::Ring, p - dir * .8f, 0, {.4f, .3f}, {2.2f, .04f}, glm::vec4(.62f, .55f, .45f, .8f), .32f);
  glow(at, s.color * 24.f, 6.f, .2f);
}
void Effects::shell(int id, glm::vec3 at, glm::vec2 dir, const FxStyle& s, float dt) {
  if (Ribbon* r = ribbon(id * 8 + 5, s.color * .8f, .17f, .20f)) addPoint(*r, at);
  if (Ribbon* r = ribbon(id * 8 + 6, s.core * 1.2f, .06f, .12f)) addPoint(*r, at);
  for (float n = dt * 46; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    puff(at - ground(dir * rng_.range(.1f, .5f)), rng_.inSphere() * .4f, glm::vec3(.40f, .36f, .33f), .5f, .12f, rng_.range(.34f, .55f), rng_.range(.45f, .85f), .3f, 2);
    spark(at, ground(-dir * rng_.range(1.f, 4.f), rng_.range(-.4f, 1.f)) + rng_.inSphere(), s.color * 3.f, .06f, .01f, rng_.range(.2f, .45f), -5, 2, .03f);
  }
  fires_.push_back({at, 3.6f, s.color * 7.f});
}
void Effects::shellBurst(glm::vec2 pos, float radius, const FxStyle& s) {
  explosion(pos, radius);
  const glm::vec3 brass(1.f, .70f, .34f);
  for (int i = 0; i < 26; ++i) {                                      // the brass itself flies about
    const glm::vec2 d = dirOf(float(i) / 26 * 2 * kPi + rng_.range(-.1f, .1f));
    spark(ground(pos, .5f), ground(d * radius * rng_.range(3.5f, 7.f), rng_.range(1.f, 6.f)), brass * 3.f, .06f, .02f, rng_.range(.3f, .7f), -14, 1.6f, .07f);
  }
  for (int i = 0; i < 18; ++i) {
    const glm::vec2 d = dirOf(float(i) / 18 * 2 * kPi);
    puff(ground(pos + d * radius * .35f, .15f), ground(d * radius * rng_.range(2.2f, 3.4f), rng_.range(.1f, .6f)), glm::vec3(.50f, .44f, .37f), .75f, .35f, rng_.range(.7f, 1.1f), rng_.range(.5f, .9f), 0, 3.6f);
    if (i % 3 == 0) puff(ground(pos + d * .3f, .6f), ground(d * .8f, rng_.range(1.8f, 3.4f)), glm::vec3(.16f, .14f, .13f), .8f, .5f, rng_.range(1.f, 1.5f), rng_.range(.8f, 1.3f), .6f, 1.6f);
  }
  mark(DecalShape::Ring, pos, 0, {radius * .4f, radius * .3f}, {radius * 1.35f, .06f}, glm::vec4(s.core * 1.6f, .8f), .34f);
  stain(art_.crater, pos, radius * .95f, glm::vec3(1.6f, .66f, .30f), glm::vec3(.05f, .035f, .03f), .95f, 1.6f, 8);
}

// The hole: arms of light that run down into it, and a thread to everybody who is caught.
void Effects::whirlpool(glm::vec2 pos, float radius, const FxStyle& s, float strength, float dt) {
  drawIn(pos, radius, s, dt * .7f);
  for (int i = 0; i < 6 && wires_.size() < kMostWires; ++i) {
    Trail t; t.color = glm::vec4((i % 2 ? s.color * .5f : whiter(s.color, .35f) * .42f) * strength, 1);
    const float turn = -time_ * 3.4f + float(i) * kPi / 3, long_ = i % 2 ? 1.f : .78f;
    for (int k = 0; k <= 18; ++k) {
      const float q = float(k) / 18, r = glm::mix(radius * long_, .35f, std::pow(q, .72f)), a = turn - 3.1f * q * q - 1.2f * q;
      t.points.push_back(glm::vec4(ground(pos + dirOf(a) * r, .10f + .85f * q * q), (.03f + .12f * q) * std::min(1.f, 4 * q)));
    }
    wires_.push_back(std::move(t));
  }
  const float ring = std::fmod(time_ * 1.3f, 1.f);                    // rings that close in on it
  if (marks_.size() < 40 && ring < dt * 1.3f) mark(DecalShape::Ring, pos, 0, {radius, .03f}, {.5f, .22f}, glm::vec4(s.color * 1.5f, .9f * strength), .75f);
}
void Effects::caught(glm::vec2 pos, glm::vec2 who, const FxStyle& s) {
  for (int i = 0; i < 3 && strands_.size() < kMostStrands; ++i) {
    const glm::vec2 off = dirOf(time_ * 2 + float(i) * 2.1f) * .25f;
    strands_.push_back({ground(pos, .75f), ground(who + off, .55f + .4f * float(i)), s.color, .026f, -.10f + .12f * float(i), .8f, 0, 0, true});
  }
}
void Effects::implode(glm::vec2 pos, float radius, const FxStyle& s) {
  collapse(pos, radius, s);
  for (int i = 0; i < 12 && strands_.size() < kMostStrands; ++i) {    // the threads that held it tear and fly outwards
    const glm::vec2 d = dirOf(float(i) / 12 * 2 * kPi + rng_.range(-.2f, .2f));
    strands_.push_back({ground(pos + d * .2f, rng_.range(.5f, 1.f)), ground(pos + d * radius * rng_.range(.9f, 1.5f), rng_.range(.1f, 1.6f)), s.color, .05f, rng_.range(-.3f, .3f), 1.1f, rng_.range(.22f, .42f), 0, false});
  }
  for (int i = 0; i < 24; ++i) spark(ground(pos, .8f), ground(dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.2f, 1.6f), rng_.range(5.f, 14.f)), whiter(s.color, .4f) * 3.4f, .10f, .012f, rng_.range(.2f, .5f), -9, 2.4f, .08f);
  spark(ground(pos, .8f), {}, s.core * 4.5f, radius * 1.3f, .1f, .16f);
  mark(DecalShape::Ring, pos, 0, {.2f, .3f}, {radius * 1.7f, .05f}, glm::vec4(s.core * 2.f, .95f), .38f);
  stain(art_.crater, pos, radius * .8f, s.color * 1.6f, glm::vec3(.03f, .022f, .036f), .9f, 1.2f, 6);
  glow(ground(pos, 1.2f), s.color * 30.f, radius * 3.6f, .34f);
}

void Effects::snare(glm::vec2 pos, float radius, const FxStyle& s) {
  const glm::vec3 silk = s.color;
  for (int i = 0; i < 14 && strands_.size() < kMostStrands; ++i) {    // hooks on lines shoot out of the knot and fall
    const glm::vec2 d = dirOf(float(i) / 14 * 2 * kPi + rng_.range(-.12f, .12f));
    strands_.push_back({ground(pos, .15f), ground(pos + d * radius * rng_.range(.8f, 1.f), rng_.range(.05f, .5f)), silk, .036f, -rng_.range(.35f, .8f), 1.2f, rng_.range(.3f, .5f), 0, false});
    spark(ground(pos, .3f), ground(d * radius * rng_.range(3.f, 5.f), rng_.range(1.f, 4.f)), glm::vec3(.9f, .92f, 1.f) * 2.6f, .07f, .015f, rng_.range(.2f, .4f), -14, 2, .08f);
  }
  for (int i = 0; i < 10; ++i) puff(ground(pos, .1f), ground(dirOf(float(i) * .628f) * radius * 1.8f, .4f), glm::vec3(.52f, .46f, .38f), .7f, .25f, .7f, rng_.range(.35f, .6f), 0, 3.4f);
  mark(DecalShape::Ring, pos, 0, {.2f, .2f}, {radius, .06f}, glm::vec4(silk * 2.2f, .95f), .28f);
  glow(ground(pos, .8f), silk * 16.f, radius * 2.4f, .26f);
}
void Effects::bound(glm::vec2 pos, const FxStyle& s, float strength) {      // tied down: lines from the ground up to the body, and two around it
  for (int i = 0; i < 6 && strands_.size() < kMostStrands; ++i) {
    const glm::vec2 d = dirOf(float(i) * 1.047f + .4f);
    const float pull = .04f * std::sin(time_ * 21 + float(i) * 2);
    strands_.push_back({ground(pos + d * 1.05f, .02f), ground(pos + d * .22f, .55f + .16f * float(i % 4) + pull), s.color, .028f, .05f, .95f * strength, 0, 0, false});
  }
  for (float high : {.62f, 1.05f}) if (wires_.size() < kMostWires) {
    Trail t; t.color = glm::vec4(whiter(s.color, .25f) * strength, 1);
    for (int k = 0; k <= 12; ++k) { const float a = float(k) / 12 * 2 * kPi; t.points.push_back(glm::vec4(ground(pos + dirOf(a) * .42f, high + .07f * std::sin(a * 2 + high * 9)), .024f)); }
    wires_.push_back(std::move(t));
  }
}

void Effects::starRay(glm::vec3 from, glm::vec3 to, const FxStyle& s) {
  ray(from, to, s);
  if (strands_.size() < kMostStrands) strands_.push_back({from, to, whiter(s.color, .2f), .15f, 0, 1.1f, .16f});
  const glm::vec2 a(from.x, from.z), b(to.x, to.z);
  const float far = glm::distance(a, b);
  mark(DecalShape::Line, a, angleOf(b - a), {far, .34f}, {far, .05f}, glm::vec4(s.color * 1.8f, .8f), .55f);
  mark(DecalShape::Ring, b, 0, {.1f, .1f}, {.75f, .03f}, glm::vec4(s.core * 2.f, .9f), .24f);
  spark(to, {}, s.core * 3.6f, .6f, .1f, .10f);
}
void Effects::starFlare(glm::vec3 at, const FxStyle& s) {
  for (int i = 0; i < 8; ++i) { const glm::vec2 d = dirOf(float(i) * kPi / 4 + time_); spark(at, ground(d * 7.f, i % 2 ? 4.f : -1.f), s.core * 3.6f, .14f, .02f, .2f, 0, 5, .15f); }
  spark(at, {}, s.core * 4.4f, 1.3f, .2f, .13f);
  mark(DecalShape::Ring, {at.x, at.z}, 0, {.3f, .3f}, {2.f, .04f}, glm::vec4(s.color * 2.f, .9f), .3f);
  glow(at, s.color * 22.f, 6.f, .26f);
}

// The thrown blade goes round so fast that it is a wheel of light.
void Effects::wheel(int id, glm::vec3 at, float radius, const FxStyle& s, bool home, float dt) {
  const float turn = time_ * (home ? 34.f : 25.f);
  for (int i = 0; i < 2 && wires_.size() < kMostWires; ++i) {
    Trail t; t.color = glm::vec4((i ? s.color * .55f : whiter(s.color, .5f) * .75f), 1);
    for (int k = 0; k <= 16; ++k) { const float q = float(k) / 16, a = turn + float(i) * kPi - q * 2.5f; t.points.push_back(glm::vec4(at + ground(dirOf(a) * radius * (i ? .82f : 1.f), .03f * std::sin(a * 2)), .15f * (1 - q))); }
    wires_.push_back(std::move(t));
  }
  if (Ribbon* r = ribbon(id * 8 + 7, s.color * (home ? .55f : .32f), radius * .55f, home ? .22f : .30f)) addPoint(*r, at);
  for (float n = dt * 60; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const float a = rng_.range(0, 2 * kPi);
    spark(at + ground(dirOf(a) * radius), ground(dirOf(a - 1.5f) * rng_.range(2.f, 5.f), rng_.range(-.5f, 1.f)), s.color * 3.2f, .055f, .01f, rng_.range(.15f, .4f), -4, 2, .05f);
  }
  fires_.push_back({at, 3.4f, s.color * 6.f});
}
void Effects::ricochet(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 22; ++i) spark(ground(pos, 1.1f), ground(dirOf(angleOf(dir) + rng_.range(-1.1f, 1.1f)) * rng_.range(2.f, 9.f), rng_.range(-1.f, 4.f)), whiter(s.color, i % 2 ? .7f : .1f) * 3.4f, .065f, .01f, rng_.range(.15f, .4f), -12, 2.4f, .05f);
  spark(ground(pos, 1.1f), {}, s.core * 3.f, .55f, .1f, .08f);
  glow(ground(pos, 1.2f), s.color * 10.f, 3.2f, .16f);
}

void Effects::unwind(glm::vec2 pos, const FxStyle& s, bool out) {
  const glm::vec3 at = ground(pos, 1.05f);
  for (int i = 0; i < 7 && strands_.size() < kMostStrands; ++i) {
    const glm::vec2 d = dirOf(float(i) * .898f + rng_.range(-.3f, .3f));
    strands_.push_back({at, ground(pos + d * rng_.range(.7f, 1.2f), out ? rng_.range(.9f, 1.9f) : .05f), s.color, .035f, rng_.range(-.3f, .3f), .95f, rng_.range(.2f, .4f), 0, false});
  }
  for (int i = 0; i < 12; ++i) spark(at, ground(dirOf(rng_.range(0, 2 * kPi)) * rng_.range(1.f, 4.5f), rng_.range(0.f, 4.f)), whiter(s.color, i % 3 ? .1f : .7f) * 3.f, .07f, .012f, rng_.range(.2f, .45f), -9, 2.4f, .06f);
  spark(at, {}, s.core * 3.f, out ? .8f : .5f, .1f, .12f);
  mark(DecalShape::Ring, pos, 0, {.15f, .25f}, {out ? 1.f : .7f, .04f}, glm::vec4(s.color * 1.8f, .8f), .3f);
}
void Effects::dart(glm::vec2 from, glm::vec2 dir, float far, const FxStyle& s) {
  const glm::vec3 a = ground(from, 1.02f), b = ground(from + dir * far, .92f);
  if (strands_.size() < kMostStrands) strands_.push_back({a, b, whiter(s.color, .35f), .075f, 0, 1.1f, .22f});
  mark(DecalShape::Line, from, angleOf(dir), {far, .16f}, {far, .02f}, glm::vec4(s.color * 1.2f, .6f), .24f);
  spark(a, {}, s.core * 2.6f, .4f, .05f, .09f);
}
}  // namespace vor
