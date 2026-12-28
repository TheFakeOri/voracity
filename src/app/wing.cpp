#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "effects.h"
#include "game.h"
#include "mathx.h"
// What a flat ship leaves in the air: its exhaust, the storm it turns in, and the way it comes and goes. See flat_view.h for what its own player sees.
namespace vor {
namespace {
constexpr float kHull = 1.05f, kTail = .78f;
constexpr float kSky = 4.8f, kSoarRound = 1.7f, kSoarTurn = 1.6f, kRise = 1.1f, kFaint = .40f;      // how high it waits, the circle it flies there, radians per second, seconds until it is up, and what is left of it there
}

Game::Soar Game::soar(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const bool page = world_->def(f.def).flat && onPage();
  const auto up = [&](float s) {                 // x and y on the ground, z the height
    const float k = smooth(s / kRise), a = v.leftFor + kSoarTurn * s;
    const glm::vec2 p = page ? glm::vec2((v.side < 0 ? -1.f : 1.f) * kSoarRound * std::sin(kSoarTurn * s) * k, 0) : dirOf(a) * (kSoarRound * k);
    return glm::vec3(v.left + p, kSky * k);
  };
  const float s = std::max(0.f, v.sky), arrive = std::max(.01f, world_->def(f.self).hangar.arrive);
  const auto down = [&](float t) {               // steep at first, and level again at the end
    const glm::vec3 from = up(s);
    return glm::vec3(glm::mix(glm::vec2(from), f.landing, smooth(t)), from.z * (1 - t) * (1 - t));
  };
  const bool back = f.bay == Bay::Arriving;
  const float t = saturate(1 - (f.bayTime - alpha_ * World::kStep) / arrive), e = back ? .02f : .03f;
  const glm::vec3 at = back ? down(t) : up(s), move = back ? down(std::min(1.f, t + e)) - down(std::max(0.f, t - e)) : up(s + e) - up(std::max(0.f, s - e));
  Soar o;
  o.pos = glm::vec2(at), o.height = at.z;
  const float far = glm::length(glm::vec2(move)), level = back ? smooth((t - .55f) / .45f) : 0.f;
  const float turn = lerpAngle(far > 1e-4f ? angleOf(glm::vec2(move)) : back ? f.facing : v.leftFor, f.facing, level);
  o.way = dirOf(turn);
  o.pitch = std::clamp(std::atan2(move.z, std::max(far, .02f)), -1.1f, 1.1f) * (1 - level);
  o.bank = back ? 0.f : .5f * smooth(s / kRise);
  o.there = back ? glm::mix(kFaint, 1.f, smooth(t / .6f)) : glm::mix(1.f, kFaint, smooth(s / kRise));
  if (page) {                                    // there only quarters: up, along, down, and at the end as it will be
    const bool steep = std::abs(o.pitch) > .45f, settled = back && !steep;
    o.way = dirOf(settled ? v.side : o.way.x < 0 ? -kPi / 2 : kPi / 2);
    o.pitch = settled ? v.climb : !steep ? 0.f : o.pitch > 0 ? kPi / 2 : -kPi / 2, o.bank = 0;
  }
  return o;
}
Instance Game::soaring(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  const Soar o = soar(index);
  Instance i = fighterInstance(index);
  glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1), ground(o.pos, o.height + kHull)), angleOf(o.way), glm::vec3(0, 1, 0));
  m = glm::rotate(glm::rotate(m, -o.pitch, glm::vec3(1, 0, 0)), -o.bank, glm::vec3(0, 0, 1));
  i.transform = glm::scale(glm::rotate(glm::translate(m, glm::vec3(0, -kHull, 0)), look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  i.rim = glm::vec3(.05f) + colorOf(f) * .3f;
  i.tint.a = std::min(o.there, .995f);
  i.dissolve = 0;
  return i;
}

void Game::wing(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  if (soars(f)) {
    const Soar o = soar(index);
    const float push = f.bay == Bay::Arriving ? 1.6f : 2.2f * (1 - smooth((v.sky - .5f) / .8f));        // it burns to get up there and on the way back, and glides in between
    const glm::vec3 nose = ground(o.way * std::cos(o.pitch), std::sin(o.pitch));
    if (o.there > .5f || push > .1f) effects_.exhaust(f.id, ground(o.pos, kHull + o.height) - nose * kTail, nose, push * saturate(o.there * 1.3f), dt);
    return;
  }
  if (f.act == Act::Dead || v.seen < .5f) return;
  const float up = onPage() ? v.climb : 0.f;
  const glm::vec3 nose = ground(dirOf(onPage() ? v.side : v.actor.ready() ? v.actor.facing() : v.facing) * std::cos(up), std::sin(up));
  const float speed = glm::length(f.vel) / std::max(.1f, world_->def(f.def).speed);
  effects_.exhaust(f.id, ground(v.pos, kHull + v.up) - nose * kTail, nose, f.dashing ? 2.4f : f.stunned > 0 ? 0.f : .35f + .65f * std::min(1.f, speed), dt);
  if (f.heat > .55f || f.seized) effects_.fumes(ground(v.pos, kHull + v.up) - nose * .95f, -nose, f.seized ? 1.f : (f.heat - .55f) * .9f, f.seized, dt);
  if (f.storm <= 0) return;
  int slot = Skill2;
  const Effect* e = world_->storm(f, &slot);
  const float whole = e ? e->duration : 2.f, age = whole - f.storm + alpha_ * World::kStep, strength = smooth(age / .2f) * smooth(f.storm / .35f);
  effects_.gale(f.id, v.pos, world_->stormReach(f), f.wind, age, strength, dt);
  if (glm::distance(views_[size_t(me_)].pos, v.pos) < world_->stormReach(f)) camera_.shake(.030f * strength);
}
void Game::wing(FrameScene& scene, size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const glm::vec3 color = world_->def(f.def).color, team = colorOf(f);
  if (docked(f)) return;
  if (f.bay == Bay::Arriving) {                  // whoever stands there can get out of the way
    const float whole = world_->def(f.self).hangar.arrive, t = saturate(1 - (f.bayTime - alpha_ * World::kStep) / std::max(.01f, whole));
    scene.decals.push_back({DecalShape::Ring, f.pos, 0, {glm::mix(2.6f, .85f, t), .05f + .05f * t}, glm::vec4(team, .4f + .5f * t), 1});
    scene.decals.push_back({DecalShape::Disc, f.pos, 0, {.85f, 0}, glm::vec4(color, .55f), t});
    return;
  }
  if (f.storm > 0) {
    const float a = .5f * smooth(f.storm / .4f) * v.seen;
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {world_->stormReach(f), .07f}, glm::vec4(glm::mix(team, glm::vec3(.70f, .84f, .92f), .5f), a), 1});
  }
}

void Effects::exhaust(int key, glm::vec3 at, glm::vec3 dir, float power, float dt) {
  if (power <= 0) return;
  const bool burns = power > 1.2f;
  const glm::vec3 hot = burns ? glm::vec3(1.f, .56f, .20f) : glm::vec3(1.f, .46f, .15f);
  const glm::vec3 back = -dir;
  const float flicker = .85f + .15f * std::sin(time_ * 47 + float(key) * 2.1f);
  Trail t; t.color = glm::vec4(hot * (burns ? 2.2f : .8f) * flicker, 1);
  const float length = (burns ? 1.5f : .16f + .34f * power) * flicker;
  for (int k = 0; k <= 6; ++k) { const float q = float(k) / 6; t.points.push_back(glm::vec4(at + back * (length * q), (burns ? .17f : .075f) * std::sqrt(1 - q) * (.6f + .8f * q * (1 - q) * 2))); }
  wires_.push_back(t);
  t.color = glm::vec4(glm::mix(hot, glm::vec3(1), .7f) * (burns ? 3.6f : 1.3f) * flicker, 1);
  for (glm::vec4& p : t.points) p = glm::vec4(glm::mix(at, glm::vec3(p), .55f), p.w * .45f);
  wires_.push_back(std::move(t));
  fires_.push_back({at + back * .3f, burns ? 3.4f : 1.5f, hot * (burns ? 9.f : 1.6f) * flicker});
  const auto each = [&](float rate, auto&& make) { for (float n = dt * rate; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) make(); };
  each(burns ? 90.f : 9.f * power, [&] { spark(at + rng_.inSphere() * .06f, back * rng_.range(2.f, burns ? 9.f : 4.f) + rng_.inSphere() * .8f, hot * 3.f, .035f, .008f, rng_.range(.14f, .34f), 0, 1.6f, .03f); });
  each(burns ? 34.f : 13.f * power, [&] { puff(at + back * .2f, back * rng_.range(.8f, burns ? 3.f : 1.6f) + rng_.inSphere() * .2f, glm::vec3(.42f, .42f, .43f) * rng_.range(.7f, 1.1f), burns ? .30f : .13f, .09f, burns ? .5f : .30f, rng_.range(.35f, .8f), .35f); });
}

// An engine that gets too hot: thin grey smoke at first, and thick with sparks in it once the guns have stopped.
void Effects::fumes(glm::vec3 at, glm::vec3 back, float strength, bool seized, float dt) {
  const auto each = [&](float rate, auto&& make) { for (float n = dt * rate * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) make(); };
  const glm::vec3 grey = seized ? glm::vec3(.34f, .32f, .31f) : glm::vec3(.46f, .45f, .44f);
  each(46, [&] { puff(at + rng_.inSphere() * .10f, back * rng_.range(1.2f, 3.2f) + glm::vec3(0, rng_.range(.5f, 1.3f), 0) + rng_.inSphere() * .3f, grey * rng_.range(.8f, 1.2f), seized ? .62f : .36f, .14f, seized ? .8f : .5f, rng_.range(.5f, 1.1f), .1f, .6f); });
  if (seized) each(16, [&] { spark(at + rng_.inSphere() * .25f, back * rng_.range(1.f, 4.f) + rng_.inSphere() * 2.f, glm::vec3(3.4f, 1.1f, .3f), .035f, .008f, rng_.range(.2f, .45f), -3, 1.6f, .04f); });
}

// The air itself: long streaks that run with the wind, and in front of them a wall of it that shoves everything along.
void Effects::gale(int key, glm::vec2 pos, float reach, glm::vec2 wind, float age, float strength, float dt) {
  const glm::vec2 side(-wind.y, wind.x);
  const glm::vec3 air(.66f, .82f, .92f);
  for (int i = 0; i < 26 && wires_.size() < 90; ++i) {
    const float turn = age * 1.9f + float(i) * .618f, run = turn - std::floor(turn), row = std::fmod(float(i) * .618f + std::floor(turn) * .381f + float(key) * .21f, 1.f) * 2 - 1;
    const float fade = std::sin(run * kPi);
    Trail t; t.color = glm::vec4(air * (.34f * strength * fade * (i % 3 ? .7f : 1.4f)), 1);
    for (int k = 0; k <= 14; ++k) {
      const float q = float(k) / 14, along = reach * (-1.15f + 2.4f * run - .55f * q);
      const glm::vec2 p = pos + wind * along + side * (row * reach + .22f * std::sin(along * .9f + float(i) * 2 + age * 3));
      if (glm::distance(p, pos) < reach) t.points.push_back(glm::vec4(ground(p, .5f + .9f * std::fmod(float(i) * .37f, 1.f)), (.018f + .030f * float(i % 3)) * std::sin(q * kPi)));
    }
    if (t.points.size() > 2) wires_.push_back(std::move(t));
  }
  for (int i = 0; i < 3; ++i) {                  // the ship drills through it: rings that open behind the roll
    const float turn = age * 2.6f + float(i) / 3, run = turn - std::floor(turn), r = glm::mix(.35f, 1.5f, run);
    Trail t; t.color = glm::vec4(glm::mix(air, glm::vec3(1), .3f) * (.9f * strength * (1 - run)), 1);
    for (int k = 0; k <= 22; ++k) {
      const float a = float(k) / 22 * 2 * kPi + age * 14;
      t.points.push_back(glm::vec4(ground(pos + wind * (.9f - 2.6f * run + .05f * std::cos(a * 2)) + side * (std::cos(a) * r), kHull + std::sin(a) * r * .9f), .045f * (.35f + .65f * std::abs(std::sin(a * .5f)))));
    }
    wires_.push_back(std::move(t));
  }
  const auto each = [&](float rate, auto&& make) { for (float n = dt * rate * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) make(); };
  const auto anywhere = [&] { return pos + dirOf(rng_.range(0, 2 * kPi)) * reach * std::sqrt(rng_.unit()); };
  each(150, [&] { spark(ground(anywhere(), rng_.range(.1f, 2.f)), ground(wind * rng_.range(9.f, 17.f) + side * rng_.range(-.8f, .8f), rng_.range(-.4f, .6f)), glm::mix(air, glm::vec3(1), .4f) * rng_.range(.5f, 1.3f), rng_.range(.012f, .026f), .006f, rng_.range(.2f, .45f), 0, .6f, .055f); });
  each(26, [&] { puff(ground(anywhere(), rng_.range(.2f, 1.5f)), ground(wind * rng_.range(5.f, 9.f), rng_.range(0.f, .4f)), glm::vec3(.62f, .68f, .72f) * rng_.range(.8f, 1.1f), .10f, .5f, 1.5f, rng_.range(.5f, .9f), .1f, .6f); });
}

void Effects::fold(glm::vec2 pos, glm::vec3 color, bool away) {
  const glm::vec3 c = glm::mix(glm::pow(color, glm::vec3(2.f)), glm::vec3(1.f, .86f, .66f), .55f), at = ground(pos, kHull);
  for (int i = 0; i < 4; ++i) {                  // a sheet that closes to a line, or opens out of one
    const float a = float(i) * kPi / 4 + .3f;
    cut(pos, dirOf(a), away ? 1.6f : 2.3f, .05f, c * 2.6f, .16f + .05f * float(i));
  }
  for (int i = 0; i < 40; ++i) {
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .1f, 0));
    if (away) spark(at + d * rng_.range(.9f, 1.7f), -d * rng_.range(3.f, 6.f), c * 2.6f, .045f, .008f, rng_.range(.18f, .32f), 0, .4f, .05f);
    else spark(at, d * rng_.range(3.f, 9.f), c * 3.f, .05f, .008f, rng_.range(.2f, .5f), -2, 2.4f, .05f);
  }
  spark(at, {}, c * 4.f, away ? .9f : .3f, away ? .05f : 2.2f, .20f);
  glow(at, c * 18.f, 5.f, .32f);
  mark(DecalShape::Ring, pos, 0, {away ? 1.6f : .3f, .05f}, {away ? .2f : 2.6f, .03f}, glm::vec4(c * 1.4f, .9f), .34f);
  dust(pos, {0, 0}, .8f, .3f);
}
}
