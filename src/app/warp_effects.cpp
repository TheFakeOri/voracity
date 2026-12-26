#include "effects.h"
// Doorways, radiation and the orb: what Phase leaves in the world. The bodies of light are drawn by the renderer (see Energy), sparks and rings come on top.
namespace vor {
namespace {
glm::vec3 whiter(glm::vec3 c, float k) { return glm::mix(c, glm::vec3(1), k); }
}

void Effects::flashBall(glm::vec3 pos, float from, float to, glm::vec3 color, glm::vec3 core, float life, float wild) {
  if (balls_.size() >= 16) return;
  Energy e;
  e.kind = Energy::Orb, e.pos = pos, e.color = glm::vec4(color, 1), e.core = core, e.special = wild, e.seed = rng_.range(0, 9);
  balls_.push_back({e, from, to, life});
}

// A ball that flies. A wild one has been through a doorway: larger, with arcs around it, and it drags the colour of the doorway behind.
void Effects::orb(int id, glm::vec3 at, glm::vec2 vel, float radius, const FxStyle& s, glm::vec3 other, float wild, float dt) {
  const float beat = 1 + .05f * std::sin(time_ * 13 + float(id)), size = radius * beat;
  Energy e;
  e.kind = Energy::Orb, e.pos = at, e.half = {size, size}, e.special = wild, e.seed = float(id % 17);
  e.color = glm::vec4(s.color * 1.5f, 1), e.core = glm::mix(whiter(s.color, .28f) * 1.5f, whiter(other, .06f) * 2.4f, wild);        // its veins and rings take on the doorway's colour
  energies_.push_back(e);
  const glm::vec3 trail = glm::mix(s.color, other, .6f * wild);
  if (Ribbon* r = ribbon(id * 8 + 1, trail * .34f, size * .9f, .16f + .8f * size)) addPoint(*r, at);
  if (Ribbon* r = ribbon(id * 8 + 2, whiter(s.color, .4f) * .5f, size * .35f, .10f + .4f * size)) addPoint(*r, at);
  for (float n = dt * (40.f + 130.f * size) * (1 + wild); n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .001f, 0));
    if (rng_.unit() < .5f) spark(at + d * size, d * rng_.range(.3f, 1.4f) + ground(vel * .12f), (rng_.unit() < wild * .5f ? other : s.color) * 2.8f, .055f, .01f, rng_.range(.25f, .6f), s.lift, 1.5f);
    else spark(at + d * size * 2.1f, -d * size * 4.6f + ground(vel), s.color * 2.2f, .035f, .01f, .32f, 0, 0, .05f);
  }
  if (wild > 0 && rng_.unit() < dt * 16 && strands_.size() < 48) {
    const glm::vec3 a = glm::normalize(rng_.inSphere() + glm::vec3(0, .1f, 0)), b = glm::normalize(a + rng_.inSphere() * 1.6f);
    strands_.push_back({at + a * size, at + b * size * rng_.range(1.5f, 2.3f), whiter(other, .35f), .035f, rng_.range(-.2f, .2f), 1.3f, .09f});
  }
  fires_.push_back({at, 2.2f + size * 4.2f, trail * (2.6f + 7.f * size) * beat});
}

// The can that Phase's launcher throws: it leaks on its way.
void Effects::canister(int id, glm::vec3 at, glm::vec2 vel, const FxStyle& s, float dt) {
  if (Ribbon* r = ribbon(id * 8 + 1, s.color * .55f, .10f, .16f)) addPoint(*r, at);
  if (Ribbon* r = ribbon(id * 8 + 2, s.core * .8f, .035f, .09f)) addPoint(*r, at);
  spark(at, ground(vel), s.color * 1.1f, .17f, .10f, .03f);
  for (float n = dt * 80; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    if (rng_.unit() < .35f) puff(at, ground(vel * .08f, rng_.range(.0f, .4f)) + rng_.inSphere() * .2f, glm::vec3(.24f, .40f, .10f), .34f, .10f, rng_.range(.26f, .42f), rng_.range(.3f, .5f), .2f, 2);
    else spark(at + rng_.inSphere() * .08f, ground(vel * .18f) + rng_.inSphere() * .8f, s.color * 2.6f, .045f, .01f, rng_.range(.2f, .4f), .6f, 2);
  }
  fires_.push_back({at, 2.4f, s.color * 2.6f});
}
// It bursts, and the cloud wells up.
void Effects::leak(glm::vec2 pos, float radius, const FxStyle& s) {
  mark(DecalShape::Ring, pos, 0, {.2f, .3f}, {radius, .05f}, glm::vec4(s.color * 1.4f, .8f), .34f);
  for (int i = 0; i < 14; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * .15f, rng_.range(.2f, .7f)), ground(d * radius * rng_.range(1.2f, 3.f), rng_.range(.1f, .9f)), glm::vec3(.22f, .38f, .09f) * rng_.range(.8f, 1.2f), .42f, .18f, rng_.range(.5f, .85f), rng_.range(.45f, .8f), .1f, 3.4f);
    spark(ground(pos, .7f), ground(d * rng_.range(2.f, 6.f), rng_.range(.5f, 3.f)), s.color * 3.f, .06f, .01f, rng_.range(.2f, .5f), -4, 3, .04f);
  }
  glow(ground(pos, 1.f), s.color * 6.f, 3.4f, .24f);
}
void Effects::radiation(glm::vec2 pos, float radius, const FxStyle& s, float strength, float dt) {
  for (float n = dt * 13 * radius * strength; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 at = pos + dirOf(rng_.range(0, 2 * kPi)) * radius * std::sqrt(rng_.unit()) * .95f;
    if (rng_.unit() < .22f) spark(ground(at, rng_.range(.2f, .9f)), rng_.inSphere() * .2f, whiter(s.color, .55f) * 4.f, .03f, .03f, rng_.range(.04f, .09f));      // it ticks
    else spark(ground(at, .1f), {rng_.range(-.2f, .2f), rng_.range(.4f, 1.1f), rng_.range(-.2f, .2f)}, s.color * 2.2f, .038f, .01f, rng_.range(.7f, 1.4f), .2f, .8f);
  }
  fires_.push_back({ground(pos, .55f), radius * 1.9f, s.color * 2.7f * strength * (1 + .12f * wobble(time_ * 5, pos.x + pos.y))});
}

// A doorway at work: sparks run around the rim and are drawn in.
void Effects::doorway(glm::vec3 foot, glm::vec2 half, float angle, const FxStyle& s, float strength, bool linked, float dt) {
  const glm::vec2 z = dirOf(angle), x(z.y, -z.x);
  const glm::vec3 side = ground(x), rise = glm::normalize(ground(-z * .5f, .87f)), out = ground(z, .3f), middle = foot + rise * half.y * 1.02f;
  for (float n = dt * (linked ? 62.f : 26.f) * strength; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const float a = rng_.range(0, 2 * kPi);
    const glm::vec3 at = middle + (side * std::sin(a) * half.x + rise * std::cos(a) * half.y) * strength, run = side * std::cos(a) * half.x - rise * std::sin(a) * half.y;
    if (rng_.unit() < .6f) spark(at, run * rng_.range(1.1f, 2.4f) + (at - middle) * rng_.range(.2f, .8f), s.color * 2.8f, .05f, .01f, rng_.range(.25f, .55f), 0, 2.2f, .05f);
    else spark(middle + (at - middle) * rng_.range(1.4f, 1.9f) + out * rng_.range(.1f, .7f), (middle - at) * rng_.range(1.2f, 2.f), s.core * 1.8f, .035f, .01f, .45f, 0, .5f, .04f);
  }
  fires_.push_back({middle + out * .6f, 3.6f, s.color * 5.5f * strength * (1 + .1f * wobble(time_ * 7, foot.x))});
}
void Effects::doorOpens(glm::vec3 foot, glm::vec2 half, const FxStyle& s) {
  const glm::vec3 middle = foot + glm::vec3(0, half.y * .9f, -half.y * .3f);
  for (int i = 0; i < 34; ++i) {
    const float a = float(i) / 34 * 2 * kPi;
    spark(middle, glm::vec3(std::sin(a) * half.x, std::cos(a) * half.y * .9f, -std::cos(a) * half.y * .4f) * rng_.range(2.6f, 5.f), (i % 3 ? s.color : s.core) * 3.f, .08f, .01f, rng_.range(.2f, .42f), 0, 3.4f, .07f);
  }
  mark(DecalShape::Ring, {foot.x, foot.z}, 0, {.2f, .2f}, {half.x * 1.7f, .04f}, glm::vec4(s.color * 1.3f, .8f), .36f);
  glow(middle, s.color * 10.f, 4.5f, .26f);
}
// Something went through: the surface throws a ring towards the viewer.
void Effects::ripple(glm::vec2 pos, float height, const FxStyle& s, float size) {
  const glm::vec3 at = ground(pos, height);
  for (int i = 0; i < int(18 * size) + 8; ++i) {
    const float a = rng_.range(0, 2 * kPi);
    spark(at, glm::vec3(std::sin(a) * 3.6f, std::cos(a) * 3.2f + .4f, rng_.range(.2f, 2.4f)) * size, (i % 2 ? s.color : s.core) * 3.f, .07f, .01f, rng_.range(.16f, .34f), 0, 3, .06f);
  }
  flashBall(at, .15f, .55f * size, s.color * 1.8f, s.core * 2.f, .16f, 1);
  glow(at, s.color * 9.f * size, 3.6f, .18f);
}

// Somebody is gone here and there again.
void Effects::jump(glm::vec2 from, glm::vec2 to, const FxStyle& s) {
  for (const glm::vec2 at : {from, to}) {
    const bool there = at == to;
    for (int i = 0; i < 26; ++i) {
      const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
      const float high = rng_.range(.1f, 1.9f), life = rng_.range(.18f, .4f);
      if (there) spark(ground(at + d * .1f, high), ground(d * rng_.range(1.5f, 4.5f), rng_.range(-.4f, 1.6f)), s.color * 3.f, .075f, .01f, life, 0, 3.5f, .06f);
      else spark(ground(at + d * rng_.range(.6f, 1.1f), high), ground(-d * 3.4f, (1.f - high) * 3.f), s.color * 2.6f, .06f, .01f, .26f, 0, 0, .07f);
    }
    for (int i = 0; i < 4; ++i) {            // tall streaks where the body was
      const float x = rng_.range(-.3f, .3f), z = rng_.range(-.2f, .2f);
      if (strands_.size() < 48) strands_.push_back({ground(at + glm::vec2(x, z), .05f), ground(at + glm::vec2(x, z) * .6f, rng_.range(1.7f, 2.5f)), whiter(s.color, .3f), rng_.range(.03f, .07f), 0, 1.2f, rng_.range(.14f, .3f), there ? 0.f : -.02f});
    }
    flashBall(ground(at, 1.f), there ? .95f : .7f, there ? .25f : .02f, s.color * 1.6f, s.core * 2.f, there ? .24f : .18f, 1);
    mark(DecalShape::Ring, at, 0, {there ? .2f : 1.2f, .10f}, {there ? 1.5f : .1f, .03f}, glm::vec4(s.color * 1.6f, .9f), .32f);
    glow(ground(at, 1.2f), s.color * 9.f, 3.8f, .24f);
  }
  if (const float far = glm::distance(from, to); far > .8f && far < 24 && strands_.size() < 47) {
    strands_.push_back({ground(from, 1.f), ground(to, 1.f), s.color, .11f, 0, .8f, .26f});
    strands_.push_back({ground(from, 1.f), ground(to, 1.f), s.core, .03f, 0, 1.3f, .2f});
  }
}
// Everything around is pulled into one point, which then bursts.
void Effects::gathered(glm::vec2 pos, float radius, const FxStyle& s) {
  for (float at : {1.f, .72f}) mark(DecalShape::Ring, pos, 0, {radius * at, .07f}, {.1f, .30f}, glm::vec4(s.color * 1.8f, .95f), .30f * at + .06f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius * .3f, 0}, glm::vec4(s.color * .8f, .55f), .36f);
  for (int i = 0; i < 70; ++i) {
    const glm::vec2 d = dirOf(float(i) / 70 * 2 * kPi + rng_.range(-.05f, .05f)), round(-d.y, d.x);
    const float far = radius * rng_.range(.7f, 1.f), life = rng_.range(.2f, .34f);
    spark(ground(pos + d * far, rng_.range(.1f, 1.2f)), ground((-d + round * .35f) * (far / life), rng_.range(.2f, 1.2f)), (i % 4 ? s.color : s.core) * 2.8f, .075f, .012f, life, 0, 0, .07f);
  }
  for (int i = 0; i < 12; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * radius * .8f, .15f), ground(-d * radius * 2.2f, .3f), glm::vec3(.42f, .38f, .50f), .4f, .3f, .55f, rng_.range(.3f, .5f), 0, 1.4f);
  }
  flashBall(ground(pos, .9f), 1.25f, .1f, s.color * 1.7f, s.core * 2.2f, .30f, 1);
  glow(ground(pos, 1.2f), s.color * 12.f, radius * 1.9f, .36f);
}
// The orb goes off.
void Effects::meltdown(glm::vec2 pos, float radius, const FxStyle& s, glm::vec3 other, float wild) {
  burst(pos, radius, s);
  flashBall(ground(pos, 1.f), .7f, radius * .72f, glm::mix(s.color, other, .5f * wild) * 1.7f, whiter(s.color, .5f) * 2.4f, .34f, 1);
  mark(DecalShape::Ring, pos, 0, {.3f, .5f}, {radius * 1.35f, .04f}, glm::vec4(glm::mix(s.color, other, wild) * 1.6f, .85f), .5f);
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    const bool up = i % 3 == 0;
    puff(ground(pos + d * radius * rng_.range(.05f, .35f), rng_.range(.2f, .9f)), ground(d * radius * (up ? .5f : rng_.range(1.4f, 3.f)), up ? rng_.range(1.6f, 3.4f) : rng_.range(.1f, .6f)),
         glm::mix(glm::vec3(.20f, .34f, .09f), glm::vec3(.30f, .20f, .42f), wild * rng_.unit()) * rng_.range(.7f, 1.2f), .62f, .35f, rng_.range(.8f, 1.35f), rng_.range(.6f, 1.2f), .5f, 2.6f);
  }
  for (int i = 0; i < 7 && strands_.size() < 48; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    strands_.push_back({ground(pos, 1.f), ground(pos + d * radius * rng_.range(.7f, 1.2f), rng_.range(.1f, 1.8f)), whiter(glm::mix(s.color, other, wild), .3f), .05f, rng_.range(-.3f, .3f), 1.3f, rng_.range(.12f, .28f)});
  }
  stain(art_.crater, pos, radius * .95f, s.color * 1.6f, glm::vec3(.035f, .05f, .03f), .85f, 1.6f, 7);
  glow(ground(pos, 1.5f), glm::mix(s.color, other, .4f * wild) * 16.f, radius * 3.2f, .42f);
}
void Effects::parted(int id) { for (Ribbon& r : ribbons_) if (r.key >= id * 8 && r.key < id * 8 + 8) r.alive = false, r.key = -1 - (1 << 28); }
}  // namespace vor
