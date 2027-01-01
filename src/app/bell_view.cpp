#include <algorithm>
#include <cmath>
#include <cstdio>
#include "effects.h"
#include "game.h"
#include "mathx.h"
#include "sounds.h"
// The clapper of a ringer in the game: where it hangs, what it leaves in the air, what it rings against, and for its player how much is in it. The rules are in src/sim/bell.cpp.
namespace vor {
namespace {
const glm::vec3 kIron(.80f, .76f, .70f), kHot(1.f, .70f, .34f), kBoneGrey(.66f, .63f, .57f), kVerdigris(.46f, .66f, .56f), kDull(.34f, .30f, .26f);
}
bool Game::inWall(const Fighter& f) const {
  const glm::vec2 way = safeDir(f.bob - f.pos, {0, 1});
  return world_->blocked(f.bob - way * .2f, f.bob + way * .3f, .05f);
}
Pendulum::Drive Game::hangs(size_t index, float at) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  Pendulum::Drive d;
  d.hand = ground(v.pos + dirOf(v.facing) * .4f, v.up + 1.15f);
  if (glm::mat4 m; kit(index) && content_.renderer->nodeTransform(fighterInstance(index), kit(index)->handNode, m)) d.hand = glm::vec3(m[3]);
  d.pos = v.pos, d.looks = v.actor.looking();
  d.bob = glm::mix(v.bobBefore, f.bob, at) + v.off, d.vel = f.bobVel;
  d.state = f.clapper, d.rope = f.rope, d.momentum = world_->momentum(f), d.low = v.up;
  d.wall = (f.clapper == Clapper::Moored || f.clapper == Clapper::Sinking) && inWall(f);
  d.holds = f.act != Act::Dead && f.stunned <= 0 && !f.aloft();
  return d;
}
void Game::bell(size_t index, float dt, float between) {
  const Fighter& f = world_->fighters()[index];
  FighterView& v = views_[index];
  const Kit* k = kit(index);
  if (!k || k->bell.clapper < 0) return;
  const Pendulum::Drive d = hangs(index, between);
  const glm::vec3 was = v.pendulum.at();
  const bool there = v.pendulum.there();
  v.pendulum.update(d, dt);
  v.bobSeen = approach(v.bobSeen, f.team == me().team || inView(d.bob) || fog_ < .5f ? 1.f : 0.f, dt / .12f);
  if (v.bobSeen < .5f || !there || f.act == Act::Dead) return;
  const glm::vec3 at = v.pendulum.at();
  const float speed = glm::length(f.bobVel), m = d.momentum;
  if (at.y - v.up < .55f && speed > 1.5f && (f.clapper == Clapper::Held || f.clapper == Clapper::Loose)) {      // it ploughs through the dirt
    v.ploughs += glm::distance(was, at);
    if (v.ploughs > .55f) v.ploughs = 0, effects_.skid({at.x, at.z}, f.bobVel * .25f);
  }
  if (f.clapper == Clapper::Moored && f.slung > 6) { v.ploughs += f.slung * dt; if (v.ploughs > 1.1f) v.ploughs = 0, effects_.skid(v.pos, f.vel * .35f); }
  if (const bool full = m >= 1 && f.clapper != Clapper::Moored; full != v.full) {
    v.full = full;
    if (full && int(index) == me_ && f.clapper == Clapper::Held) effects_.ready(at, styleFor("gold", EffectKind::MeleeCone, kHot));
  }
  if (f.tolling > 0) effects_.edge(900 + f.id, {at - glm::vec3(0, .12f, 0), at + glm::vec3(0, .12f, 0)}, styleFor("ember", EffectKind::MeleeCone, kHot), saturate(.25f + .25f * float(f.tolls)), dt);
}
void Game::bell(FrameScene& scene, size_t index, const Instance& body) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const Kit* k = kit(index);
  if (!k || k->bell.clapper < 0 || !v.pendulum.there() || f.aloft()) return;
  const float alpha = f.act == Act::Dead ? v.bobSeen : std::max(v.bobSeen, v.seen), m = world_->momentum(f);
  const size_t first = scene.instances.size();
  Instance like = body;
  const float fierce = f.act == Act::Dead || f.clapper == Clapper::Moored ? 0.f : saturate((m - .8f) / .2f);
  v.pendulum.emit(k->bell, scene.instances, like, alpha);
  if (first < scene.instances.size()) scene.instances[first].rim += kHot * (.30f * fierce + (f.tolling > 0 ? .25f + .12f * float(f.tolls) : 0.f));
  if (f.act == Act::Dead) return;
  v.pendulum.trail(scene, glm::mix(kIron, kHot, .25f + .5f * fierce), alpha);
}
// What only its player needs to know, on the ground around the feet: how much is in it, and how far the chain reaches.
void Game::gauge(FrameScene& scene, size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const BellDef& b = world_->def(f.def).bell;
  if (!b.exists() || f.act == Act::Dead) return;
  constexpr float kAt = 1.12f, kWide = .085f;
  if (f.clapper == Clapper::Held || f.clapper == Clapper::Moored) {
    const float m = world_->momentum(f), full = saturate(m);
    const glm::vec3 color = m >= 1 ? kHot * (1.15f + .15f * std::sin(time_ * 16)) : m < b.slow / b.full ? kDull : glm::mix(kBoneGrey, kHot, .5f * full * full);
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {kAt, .018f}, glm::vec4(kBoneGrey * .5f, .30f), 1});
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {kAt, kWide}, glm::vec4(color, m >= 1 ? .95f : .75f), full});
    if (f.clapper == Clapper::Held) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {f.rope, .022f}, glm::vec4(kBoneGrey * .6f, .16f), 1});
    if (f.clapper == Clapper::Moored) scene.decals.push_back({DecalShape::Arrow, v.pos, angleOf(safeDir(f.vel, {0, 1})), {1.2f + .16f * f.slung, .30f}, glm::vec4(kVerdigris, .45f), 1});
  } else if (f.clapper == Clapper::Loose) {       // that is where it lies
    scene.decals.push_back({DecalShape::Ring, f.bob, 0, {.62f + .05f * std::sin(time_ * 5), .05f}, glm::vec4(kVerdigris, .7f), 1});
  }
}
void Game::bell(const Event& e, bool shown) {
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  FighterView& v = views_[size_t(e.fighter)];
  const bool own = e.fighter == me_;
  const glm::vec3 above = ground(f.pos, content_.looks[size_t(f.def)].height + 1.1f);
  switch (e.kind) {
    case EventKind::Clanged: {
      const float heavy = saturate(e.amount / world_->def(f.def).bell.full);
      if (!shown) break;
      effects_.wallHit(e.pos, e.dir, styleFor("steel", EffectKind::MeleeCone, {1, 1, 1}), .95f);
      effects_.wallHit(e.pos, e.dir, styleFor("dust", EffectKind::MeleeCone, {1, 1, 1}), .8f);
      if (heavy > .5f) effects_.thud(e.pos - e.dir * .3f, .5f);
      camera_.shake((.06f + .26f * heavy * heavy) * (own ? 1.f : .6f) * nearness(e.pos));
      if (f.clapper == Clapper::Held) v.sway += e.dir * (2.6f * heavy), v.manner.recoil(-e.dir, .5f * heavy);
      if (own && heavy > .6f) v.stop = .03f;
      break;
    }
    case EventKind::Moored:
      if (!shown) break;
      effects_.thud(e.pos, e.amount), effects_.burst(e.pos, e.amount, styleFor("pit_slam", EffectKind::AreaBurst, {1, 1, 1}));
      camera_.shake(.24f * nearness(e.pos));
      break;
    case EventKind::Launched:
      if (!shown) break;
      effects_.leap(e.pos, e.dir, 0);
      if (own && e.amount > 12) camera_.shake(.12f);
      break;
    case EventKind::Tolled: {
      if (!shown && e.other != me_) break;
      effects_.ripple(e.pos, 1.f, styleFor("gold", EffectKind::AreaBurst, kHot), 1.2f + .4f * std::min(e.amount, 6.f));
      effects_.tremor(e.pos, saturate(.25f + .15f * e.amount));
      char text[32];
      std::snprintf(text, sizeof text, "Toll %d", int(e.amount));
      if (own || e.other == me_) hud_.word(ground(e.pos, content_.looks[size_t(f.def)].height + 1.3f), text);
      camera_.shake((.20f + .05f * e.amount) * nearness(e.pos));
      break;
    }
    case EventKind::TollOver:
      if (own && e.pick == 1) hud_.word(above, "The knell is broken");
      break;
    default: break;
  }
}
}
