// What one sees of the effects on a fighter, and what feet do to the ground. All of it is made of the small pieces that Effects has anyway, a few a second for each fighter.
#include "effects.h"
#include "game.h"
namespace vor {
namespace {
constexpr int kDazed = 1 << 27, kHurry = kDazed + 4096;
constexpr glm::vec3 kGreen(.36f, 1.f, .42f), kIce(.46f, .74f, 1.f), kGlass(.42f, .72f, 1.f);
}

void Effects::dazed(int key, glm::vec3 head, float dt) {
  for (int i = 0; i < 3; ++i) {
    const float a = time_ * 5.4f + float(i) * 2 * kPi / 3;
    const glm::vec3 at = head + glm::vec3(std::sin(a) * .27f, .13f + .05f * std::sin(a * 2 + 1), std::cos(a) * .27f);
    if (Ribbon* r = ribbon(kDazed + key * 8 + i, glm::vec3(1.f, .84f, .46f) * .75f, .030f, .20f)) addPoint(*r, at);
    if (rng_.unit() < dt * 9) spark(at, rng_.inSphere() * .25f, glm::vec3(1.f, .86f, .52f) * 2.6f, .055f, .01f, .22f, 0, 1);
    spark(at, {}, glm::vec3(1.f, .90f, .62f) * 1.7f, .06f, .05f, std::max(dt * 1.2f, .017f));
  }
}
void Effects::chill(glm::vec2 pos, float strength, float dt) {
  if (rng_.unit() < dt * 14 * strength) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * rng_.range(.1f, .4f), .10f), ground(d * .25f, .05f), glm::vec3(.56f, .70f, .86f), .50f, .22f, rng_.range(.42f, .62f), rng_.range(.5f, .8f), 0, 2);
  }
  if (rng_.unit() < dt * 26 * strength) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.18f, .5f);
    spark(ground(pos + d, rng_.range(.7f, 1.6f)), ground(-d * .3f, -.35f), kIce * 3.4f, .050f, .02f, rng_.range(.5f, .9f), -.5f, .6f);
  }
}
void Effects::aflame(glm::vec2 pos, float strength, float dt) {
  for (float n = dt * 52 * strength; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.10f, .34f);
    const float high = rng_.range(.1f, 1.35f);
    spark(ground(pos + d, high), {-d.x * .5f, rng_.range(1.f, 2.2f), -d.y * .5f}, glm::mix(glm::vec3(1.f, .28f, .05f), glm::vec3(1.f, .58f, .2f), rng_.unit()) * .95f, rng_.range(.12f, .20f) * (1.2f - .5f * high), .02f, rng_.range(.18f, .40f), .6f, .8f, .10f);
  }
  for (int i = 0; i < 5; ++i) {                  // and a few flames that stay with the body
    const float a = float(i) * 2.4f + pos.x * .1f, high = .25f + .27f * float(i);
    if (tongues_.size() < 60) tongues_.push_back({ground(pos + dirOf(a) * (.34f - .03f * float(i)), high), (.23f - .014f * float(i)) * (.85f + .3f * wobble(time_ * 5, float(i) * 3)), strength, float(i) * 5.3f});
  }
  if (rng_.unit() < dt * 6) puff(ground(pos, 1.6f), {rng_.range(-.2f, .2f), 1.1f, rng_.range(-.2f, .2f)}, glm::vec3(.14f, .13f, .12f), .34f, .16f, .6f, rng_.range(.6f, 1.f), .3f, 1);
  if (fires_.size() < 40) fires_.push_back({ground(pos, 1.f), 2.6f, glm::vec3(5.f, 1.9f, .5f) * strength * (.85f + .2f * wobble(time_ * 13, pos.x))});
}
void Effects::drip(glm::vec2 pos, bool pool) {
  drops(ground(pos + dirOf(rng_.range(0, 2 * kPi)) * .15f, rng_.range(.7f, 1.1f)), dirOf(rng_.range(0, 2 * kPi)) * .15f, 2);
  if (stains_.size() + 8 < 36) stain(art_.blood, pos + dirOf(rng_.range(0, 2 * kPi)) * .12f, pool ? rng_.range(.26f, .38f) : rng_.range(.13f, .22f), glm::vec3(.55f, .30f, .30f), glm::vec3(.17f, .11f, .11f), .75f, 2.f, 5);
}
void Effects::hurry(int key, glm::vec3 at, glm::vec2 side, glm::vec3 color, float dt) {
  for (int i = 0; i < 2; ++i) if (Ribbon* r = ribbon(kHurry + key * 8 + i, color * .38f, .036f, .30f)) addPoint(*r, at + ground(side * (i ? .27f : -.27f), i ? 0.f : -.18f));
  if (rng_.unit() < dt * 10) spark(at + rng_.inSphere() * .35f, {}, color * 2.f, .04f, .01f, .3f, 0, 1);
}
void Effects::vigour(glm::vec2 pos, float dt) {
  if (rng_.unit() > dt * 22) return;
  const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.2f, .42f);
  spark(ground(pos + d, rng_.range(.5f, 1.5f)), {0, rng_.range(.5f, 1.2f), 0}, glm::vec3(1.f, .46f, .13f) * 4.2f, .050f, .012f, rng_.range(.4f, .8f), .3f, .5f, .04f);
}
void Effects::marked(glm::vec3 chest, glm::vec3 color, float dt) {
  if (rng_.unit() > dt * 20) return;
  const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, 1e-3f, 0)) * rng_.range(.55f, .75f);      // it is drawn to where it hurts
  spark(chest + d, -d * 1.7f, color * 4.2f, .02f, .065f, .36f, 0, 0, .06f);
}
void Effects::mend(glm::vec2 pos, int motes) {
  for (int i = 0; i < motes; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.22f, .48f);
    spark(ground(pos + d, rng_.range(.2f, 1.2f)), ground(glm::vec2(-d.y, d.x) * .6f, rng_.range(.5f, 1.1f)), kGreen * 2.8f, .060f, .015f, rng_.range(.5f, .9f), .2f, .8f, .03f);
  }
}
void Effects::shell(glm::vec2 pos, bool breaks, glm::vec2 dir) {
  if (!breaks) {                               // it closes from below
    for (int i = 0; i < 20; ++i) {
      const glm::vec2 d = dirOf(float(i) / 20 * 2 * kPi);
      spark(ground(pos + d * .62f, .06f), ground(-d * .28f, 3.1f), kGlass * 1.5f, .036f, .012f, .42f, -2.5f, .8f, .09f);
    }
    return;
  }
  for (int i = 0; i < 22; ++i) {
    const glm::vec2 d = dirOf(float(i) / 22 * 2 * kPi + rng_.range(-.1f, .1f));
    spark(ground(pos + d * .5f, rng_.range(.3f, 1.8f)), ground(d * rng_.range(1.2f, 3.4f) + dir * 1.4f, rng_.range(.2f, 2.6f)), glm::mix(kGlass, glm::vec3(1), rng_.unit() * .5f) * 1.8f, rng_.range(.05f, .10f), .02f, rng_.range(.3f, .6f), -12, 1.2f, .02f);
  }
  mark(DecalShape::Ring, pos, 0, {.6f, .10f}, {1.5f, .02f}, glm::vec4(kGlass * 1.1f, .8f), .28f);
  glow(ground(pos, 1.2f), kGlass * 6.f, 3, .2f);
}
void Effects::token(int picture, glm::vec3 pos) {
  if (picture < 0) return;
  if (tokens_.size() >= 8) tokens_.erase(tokens_.begin());
  tokens_.push_back({picture, pos, 1.05f});
}
void Effects::splash(glm::vec2 pos, glm::vec2 vel, float strength) {
  const glm::vec3 water(.34f, .43f, .46f);
  for (int i = 0, n = 3 + int(9 * strength); i < n; ++i)
    spark(ground(pos + dirOf(rng_.range(0, 2 * kPi)) * .14f, .05f), ground(vel * rng_.range(.05f, .35f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.4f, 1.3f), rng_.range(1.1f, 2.2f + 1.6f * strength)), water * rng_.range(.8f, 1.5f), .026f, .012f, rng_.range(.25f, .45f), -11, .6f, .02f);
  for (int i = 0; i < 2; ++i) mark(DecalShape::Ring, pos, 0, {.06f, .05f}, {(.42f + .5f * strength) * (i ? .55f : 1.f), .015f}, glm::vec4(water * 1.15f, i ? .35f : .5f), .5f + .2f * float(i));
}
void Effects::rustle(glm::vec2 pos, glm::vec2 vel, float strength) {
  for (int i = 0, n = 1 + int(3 * strength * rng_.unit()); i < n; ++i)
    spark(ground(pos + dirOf(rng_.range(0, 2 * kPi)) * .2f, .05f), ground(vel * rng_.range(.05f, .25f) + dirOf(rng_.range(0, 2 * kPi)) * .7f, rng_.range(.8f, 1.9f)), (rng_.unit() < .7f ? glm::vec3(.10f, .15f, .045f) : glm::vec3(.20f, .13f, .06f)) * rng_.range(.8f, 1.5f), .034f, .024f, rng_.range(.45f, .8f), -4.5f, 2.2f, .012f);
}
void Effects::reward(glm::vec3 from, glm::vec2 to, glm::vec3 color, bool gold) {
  for (int i = 0; i < 34; ++i) {                 // thrown up, each so that it comes down with them
    const float t = rng_.range(.55f, 1.15f), g = -11;
    const glm::vec3 at = from + rng_.inSphere() * .3f, goal = ground(to + dirOf(rng_.range(0, 2 * kPi)) * .2f, rng_.range(.8f, 1.3f));
    spark(at, (goal - at - glm::vec3(0, .5f * g * t * t, 0)) / t, (gold ? glm::vec3(1.f, .72f, .26f) : color) * rng_.range(1.1f, 1.9f), gold ? rng_.range(.07f, .11f) : .06f, .05f, t, g, 0, gold ? .02f : .05f);
  }
  if (gold) coins(to, 10);
  else mend(to, 14);
  glow(from, (gold ? glm::vec3(1.f, .7f, .3f) : color) * 14.f, 6, .5f);
}
void Effects::skid(glm::vec2 pos, glm::vec2 way) {
  for (int i = 0; i < 4; ++i) dust(pos + way * (.12f * float(i)), way * rng_.range(1.f, 2.6f) + dirOf(rng_.range(0, 2 * kPi)) * .4f, rng_.range(.32f, .5f), .36f);
}

void Game::ail(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  FighterView& v = views_[index];
  const float most = std::max(1.f, world_->most(f)), ratio = f.health / most;
  v.shell = approach(v.shell, f.shield > 0 && f.act != Act::Dead ? 1.f : 0.f, dt / .18f);
  const float gained = v.wasHealth >= 0 && f.act != Act::Dead ? f.health - v.wasHealth : 0.f;
  v.wasHealth = f.health;
  if (f.act == Act::Dead || v.seen < .5f || world_->phase() != Phase::Fighting) { v.burns = 0; return; }
  if (int(index) == me_ && inEyes()) return;                  // it would all be right before the eyes
  const bool wings = world_->def(f.def).wings, person = v.manner.rig() && v.manner.rig()->person();
  const float tall = content_.looks[size_t(f.def)].height, speed = glm::length(f.vel);
  // Health that comes back in drops, from items and blows that heal. Whatever comes at once has a look of its own, see EventKind::Aided.
  if (gained > 0 && gained < 6) v.mended += gained;
  if (v.mended > 2.5f) effects_.mend(v.pos, 1 + int(v.mended / 2.5f)), v.mended = 0;
  if (f.stunned > .08f) effects_.dazed(f.id, ground(v.pos + v.jolt, risen(index) + tall * (person ? .90f : .8f)), dt);
  bool burning = false;
  for (const Zone& z : world_->zones()) burning |= z.team != f.team && !f.aloft() && !f.up() && glm::distance(z.pos, f.pos) < z.radius + .2f;
  v.burns = burning ? 1.f : std::max(0.f, v.burns - dt / .9f);
  if (v.burns > 0) effects_.aflame(v.pos, v.burns, dt);
  float slow = 0, haste = 0, boost = 0, worse = 0;
  bool bleeds = false, magical = false;
  for (const Status& s : f.lasting) {
    const LastingDef& l = world_->lasting(s.kind);
    const float n = s.power * float(s.stacks);
    if (!l.good && !l.anchor) slow += l.slow * n;
    if (l.good) haste += l.haste * n, boost += l.boost * n;
    if (!l.good) worse += l.frail * n + l.weak[0] * n + l.weak[1] * n, magical |= l.weak[size_t(DamageType::Magical)] > 0;
    bleeds |= l.damage > 0;
  }
  if (slow > .05f && !wings) effects_.chill(v.pos, std::min(1.f, .35f + slow), dt);
  if (haste > .08f && speed > 2.5f && !wings) effects_.hurry(f.id, ground(v.pos, risen(index) + tall * .72f), safeDir(glm::vec2(f.vel.y, -f.vel.x), {1, 0}), {.95f, .86f, .58f}, dt);
  if (boost > .08f) effects_.vigour(v.pos, dt);
  if (worse > .08f) effects_.marked(ground(v.pos, risen(index) + tall * .62f), magical ? glm::vec3(.60f, .26f, 1.f) : glm::vec3(1.f, .22f, .14f), dt);
  // Blood: a drop with every step, and slowly also of whoever stands still.
  if ((bleeds || ratio < .22f) && !wings && world_->def(f.def).summon.life <= 0) {
    v.bled -= speed * dt + dt * .5f;
    if (v.bled <= 0) effects_.drip(v.pos, speed < 1), v.bled = bleeds ? 1.f : 2.4f;
  }
}
}
