#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "effects.h"
#include "game.h"
#include "mathx.h"
#include "sounds.h"
// How a swarm looks, and the moment in which its player sees the world slowed down. The rules are in src/sim/swarm.cpp.
namespace vor {
namespace {
constexpr float kFlies = .78f;                 // metres above the ground
constexpr float kModel = 1.12f;                // and that high the model hovers at its own size
const glm::vec3 kGrey(.50f, .53f, .56f), kAmber(1.f, .46f, .06f);
}

// ---- the slow second
// The true world never waits. Its steps are kept, and the picture goes through them a fifth as fast and then five times as fast, see SwarmDef. The fighter of
// the player is always taken from the newest one, so it answers at once.
void Game::take(const std::vector<Event>& events) {
  const Fighter& f = me();                       // of the true world
  if (lag_.on()) {
    std::vector<Event> now, later;
    for (const Event& e : events) (e.fighter == me_ ? now : later).push_back(e);
    show(now);
    lag_.past.push_back({truth(), std::move(later)});
    if (f.slip <= 0 || world_->phase() != Phase::Fighting) { inStep(); return; }
    if (lag_.view) lag_.view->graft(truth(), me_), world_ = &*lag_.view;
    return;
  }
  show(events);
  if (f.slip > 0 && world_->phase() == Phase::Fighting && !replaying()) lag_.past.push_back({truth(), {}});
}
void Game::behind(size_t step) {
  const World& before = lag_.past[step - 1].world;
  for (size_t i = 0; i < views_.size(); ++i) {
    if (int(i) == me_) continue;
    const Fighter& f = before.fighters()[i];
    views_[i].before = f.pos, views_[i].facingBefore = f.facing, views_[i].highBefore = f.height, views_[i].bobBefore = f.bob;
  }
  shotsBefore_.clear();
  for (const Projectile& p : before.projectiles()) shotsBefore_.push_back({p.id, p.pos});
  lag_.view.emplace(lag_.past[step].world);
  lag_.view->graft(truth(), me_);
  world_ = &*lag_.view;
  lag_.shown = int(step) - 1;
  const std::vector<Event> events = std::move(lag_.past[step].events);
  show(events);
}
void Game::inStep() {
  for (size_t step = size_t(lag_.shown + 2); step < lag_.past.size(); ++step) behind(step);
  world_ = &truth();
  lag_ = {};
}
float Game::lag(float dt, float alpha) {
  alpha_ = alpha;
  const Fighter* next = world_->swarms(me()) && me().act != Act::Dead && me().slip <= 0 && me().posting <= 0 ? world_->nextBody(me(), aim_) : nullptr;
  nextFly_ = next ? next->id : -1;
  slow_ = approach(slow_, lag_.on() ? 1.f : 0.f, dt / (lag_.on() ? .10f : .22f));
  const size_t steps = lag_.past.size();
  if (steps < 2) return dt;
  const SwarmDef& s = world_->def(me().self).swarm;
  const float now = float(steps - 2) + alpha, t = now * World::kStep;
  const float want = std::max(lag_.seen, std::min(now, (t < s.slow ? t / s.slows : s.slow / s.slows + (t - s.slow) * s.slows) / World::kStep));
  for (size_t step = size_t(lag_.shown + 2); step < steps && float(step - 1) <= want; ++step) behind(step);
  const float passed = (want - lag_.seen) * World::kStep;
  lag_.seen = want, lag_.rate = passed / std::max(dt, 1e-4f);
  alpha_ = saturate(want - float(lag_.shown));
  return passed;
}

// ---- what happens to the bodies
// A fly is drawn smaller than its model, and would be too close to the ground. A dead one lies on it.
float Game::hovers(const Fighter& f, float dead) const {
  const CharacterDef& d = world_->def(f.def);
  if (!d.wings) return 0;
  return (kFlies - kModel * content_.looks[size_t(f.def)].scale) * (dead < 0 ? 1.f : 1 - smooth(dead / .35f));
}
glm::vec3 Game::drifts(const Fighter& f, const FighterView& v) const {
  if (v.dead >= 0) return {0, 0, 0};
  const float t = time_ + float(f.id) * 7.31f, calm = 1 - .6f * saturate(glm::length(v.vel) / 4), stings = f.castSlot == Attack ? 1.f - saturate(std::abs(f.castTime - .1f) / .1f) : 0.f;
  const glm::vec2 aside = glm::vec2(std::sin(t * 1.9f) + .5f * std::sin(t * 4.7f + 1), std::sin(t * 2.3f + 2) + .5f * std::sin(t * 5.3f)) * (.045f * calm);
  return ground(aside, (.055f * std::sin(t * 2.7f) + .025f * std::sin(t * 6.1f)) * calm + .20f * std::sin(kPi * v.taken) - .10f * stings);
}
// Where the tiny ones want to be, as far as this player can see it.
void Game::midges(float dt) {
  // The player's flies, each in its place on the display, and what they watch.
  const auto gone = [&](int id) { const Fighter& f = world_->fighters()[size_t(id)]; return f.act == Act::Dead || (id == me_ ? f.bay == Bay::Gone : !f.fly || f.owner != me_); };
  for (Emptied& e : emptied_) e.time -= dt / .4f;
  std::erase_if(emptied_, [&](const Emptied& e) { return e.time <= 0 || !world_->swarms(me()) || me().act == Act::Dead; });
  for (size_t i = 0; i < bodies_.size(); ++i) if (const size_t id = size_t(bodies_[i]); id < views_.size() && gone(int(id)) && me().act != Act::Dead) emptied_.push_back({i, 1, !views_[id].bursts});
  std::erase_if(bodies_, [&](int id) { return size_t(id) >= views_.size() || gone(id); });
  if (world_->swarms(me())) for (const Fighter& f : world_->fighters()) if ((f.id == me_ || (f.fly && f.owner == me_)) && !gone(f.id) && std::find(bodies_.begin(), bodies_.end(), f.id) == bodies_.end()) bodies_.push_back(f.id);
  float night = 0;
  for (const Fighter& f : world_->fighters()) {
    FighterView& v = views_[size_t(f.id)];
    v.alert = std::max(0.f, v.alert - dt / 1.2f);
    if (const int eyes = f.act == Act::Dead ? 0 : world_->dread(f); eyes != v.eyes) {
      if (eyes >= 10 && v.eyes < 10 && v.seen > .5f) {
        v.drowned = 1, v.gaze = 1;
        if (f.id == me_ || world_->swarms(me())) hud_.word(ground(v.pos, content_.looks[size_t(f.def)].height + 2.f), f.id == me_ ? "All of them see you" : "All eyes are open"), camera_.shake(.22f);
      }
      v.eyes = eyes;
    }
    if (world_->swarms(f)) {
      const bool wakes = f.act != Act::Dead && (f.frenzy > 0 || (f.castSlot == Ult && f.castTime > 0));
      const bool here = f.id == me_ || (inView(v.pos) && glm::distance(v.pos, me().pos) < 15);
      if (!wakes && v.raves >= 1 && here && f.act != Act::Dead && sounds_) sounds_->cue("asleep", world_->def(f.self).id.c_str(), v.pos);
      v.raves = approach(v.raves, wakes ? 1.f : 0.f, dt / (wakes ? .35f : .5f));
      if (here) night = std::max(night, v.raves);
    }
    if (!f.fly || f.owner != me_ || f.act == Act::Dead || f.along) { v.prey = -1; continue; }
    int prey = -1;
    float best = world_->def(me().self).swarm.sight;
    for (const Fighter& o : world_->fighters())
      if (const float far = glm::distance(o.pos, f.pos); o.team != f.team && !o.wild() && !o.fly && o.act != Act::Dead && !absent(o) && far < best && world_->canSee(me(), o) && world_->clearSight(f.pos, o.pos)) prey = o.id, best = far;
    if (prey >= 0 && v.prey < 0 && v.alert <= 0 && glm::distance(f.pos, me().pos) > 7) {      // news only if it isn't in front of the player anyway
      v.alert = 1;
      if (sounds_) sounds_->flat("spotted", world_->def(me().self).id.c_str());
    }
    v.prey = prey;
  }
  night_ = approach(night_, night, dt / .3f);
  std::vector<Midges::Hive> hives;
  const float share = content_.renderer->quality() == Quality::Low ? .4f : 1.f;
  for (const Fighter& f : world_->fighters()) {
    const FighterView& v = views_[size_t(f.id)];
    if (f.act == Act::Dead && f.brain != Brain::Creature && v.dead > .5f && v.dead < 7 && v.seen > .3f)      // they come down on whoever has fallen to them
      for (const Fighter& o : world_->fighters()) if (world_->swarms(o) && o.team != f.team && o.act != Act::Dead) { hives.push_back({2000 + f.id, ground(v.pos, .30f), {0, 0}, .62f, 90, .1f}); break; }
    if (world_->swarms(f) && f.act != Act::Dead && f.bay == Bay::Gone && f.id == me_) {      // what is left of her gathers where the next one will hatch
      const float near = 1 - saturate(world_->hatchesIn(f) / 2.5f);
      hives.push_back({f.id, ground(f.landing, .30f), {0, 0}, .62f - .34f * near, 24 + int(56 * near), .4f + .6f * near, .8f});
    }
    if (f.act == Act::Dead || absent(f)) continue;
    if (v.dread > .4f && v.seen > .5f) hives.push_back({1000 + f.id, ground(v.pos, 1.2f), f.vel, .52f, int(3 * v.dread), .15f + .085f * v.dread});      // they crawl all over whoever is afraid of them
    const bool flown = world_->swarms(f), hidden = f.slip > 0 && f.team != me().team;
    if (!flown && !(f.fly && f.owner >= 0)) continue;
    if (hidden) { if (inView(f.slipFrom)) hives.push_back({f.id, ground(f.slipFrom, 1.f), {0, 0}, std::max(.7f, .85f * world_->slipReach(f)), 120, .8f, .35f}); continue; }
    if (v.seen < .5f) continue;
    const bool raving = world_->raving(f);
    hives.push_back({f.id, ground(v.pos, kFlies + .05f), f.vel, raving ? .85f : flown ? .55f : .36f, flown ? (raving ? 90 : 46) : (raving ? 26 : 9), raving ? 1.f : f.castSlot >= 0 ? .5f : 0.f, f.id == me_ ? .42f : .12f});
  }
  midges_.update(hives, share, dt);
}
// It leans the way it is pulled: far over when it sets off or stops, a little while it flies, and nose first into a sting.
glm::vec2 Game::banks(FighterView& v, const Fighter& f, float dt) const {
  if (dt <= 0) return v.lean;
  v.thrust += ((f.vel - v.flew) / std::max(dt, .004f) - v.thrust) * damp(13, dt), v.flew = f.vel;
  if (f.act == Act::Dead) return {0, 0};
  glm::vec2 lean = f.vel * .046f + v.thrust * .0075f;
  if (f.castSlot == Attack) lean += f.castDir * (f.castTime < .1f ? .42f : -.16f);
  const float far = glm::length(lean);
  return far > .55f ? lean * (.55f / far) : lean;
}
void Game::leaveSwarm(glm::vec2 pos, float facing, int def, int team) {
  const CharacterLook& look = content_.looks[size_t(def)];
  if (look.model < 0) return;
  Remains r;
  r.pos = pos, r.team = team;
  r.length = look.clips.death >= 0 ? look.info[size_t(look.clips.death)].duration : .1f;
  r.instance.model = look.model, r.instance.clipA = look.clips.death;
  r.instance.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), ground(pos)), facing + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  r.drop = kFlies - kModel * look.scale, r.place = r.instance.transform;
  remains_.push_back(r);
}
void Game::swarm(const Event& e, const FxStyle& style, bool shown) {
  const Fighter& f = world_->fighters()[size_t(e.fighter)];
  FighterView& v = views_[size_t(e.fighter)];
  switch (e.kind) {
    case EventKind::Flown: {                     // the two bodies have changed their seats, so their pictures do, too
      FighterView& to = views_[size_t(e.other)];
      std::swap(v, to);
      std::swap(v.health, to.health), std::swap(v.def, to.def), std::swap(v.castKey, to.castKey), std::swap(v.hitKey, to.hitKey);
      v.castSlot = to.castSlot = -1;
      if (e.fighter != me_) break;               // nobody else needs to know
      v.taken = 1;
      for (int& id : bodies_) id = id == e.fighter ? e.other : id == e.other ? e.fighter : id;
      camera_.glide(e.amount > 0 ? .13f : 0.f, std::min(.46f, .17f + .014f * glm::distance(e.pos, f.pos)));      // whoever has just burst wants to see it
      effects_.passOver(e.pos, f.pos, style), effects_.settle(f.pos, style);
      if (e.amount > 0) camera_.shake(.12f);
      break;
    }
    case EventKind::Fallen:
      if (e.amount <= 0 && shown) leaveSwarm(e.pos, angleOf(e.dir), f.def, f.team), effects_.squash(e.pos, kFlies, style), midges_.scatter(ground(e.pos, 1), 2.2f, 8);
      break;
    case EventKind::Emerged:
      v.before = v.pos = f.pos, v.facingBefore = v.facing = f.facing, v.off = {}, v.appear = 0, v.bursts = false, v.castSlot = -1;
      if (shown || inView(f.pos)) effects_.hatch(f.pos, style);
      break;
    case EventKind::Slipped:
      if (shown) effects_.vanish(e.pos, kGrey, e.fighter == me_);
      if (e.fighter == me_) camera_.shake(.10f);
      break;
    case EventKind::SlipOver:
      if (e.fighter == me_ || inView(f.pos)) effects_.revealed(f.pos, kGrey);
      if (e.fighter != me_) v.before = v.pos = f.pos, v.off = {};
      break;
    case EventKind::Startled: {
      if (e.other < 0 || size_t(e.other) >= views_.size() || !(shown || e.other == me_)) break;
      views_[size_t(e.other)].gaze = 1;
      effects_.startled(e.pos);
      if (e.fighter == me_ || e.other == me_) hud_.word(ground(e.pos, content_.looks[size_t(world_->fighters()[size_t(e.other)].def)].height + 2.4f), "Surprise");
      if (e.other == me_) camera_.shake(.16f);
      break;
    }
    case EventKind::Posted:
      if (e.fighter == me_) effects_.settle(e.pos, style);
      break;
    default: break;
  }
}

// ---- every frame
void Game::swarm(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const World& w = *world_;
  const bool mine = int(index) == me_, friendly = f.team == me().team;
  if (f.slip > 0 && w.swarms(f)) {
    const float since = f.slipFor - f.slip;
    if (!friendly && (inView(f.slipFrom) || inView(glm::mix(f.slipFrom, me().pos, .3f))))
      effects_.shroud(f.id, f.slipFrom, std::max(1.f, w.slipReach(f)), saturate(since / .07f) * saturate(f.slip / .10f + .25f), false, dt);
    else if (friendly) effects_.shroud(f.id, f.slipFrom, std::max(1.f, w.slipReach(f)), saturate(since / .07f) * saturate(f.slip / .10f), true, dt);
    if (mine || friendly) effects_.flit(f.id, ground(v.pos, kFlies), safeDir(f.vel, dirOf(f.facing)), glm::length(f.vel) / std::max(1.f, w.def(f.def).speed), dt);
  }
  if (f.act == Act::Dead || absent(f) || v.seen < .5f) return;
  const FxStyle style = styleFor("vesna_burst", EffectKind::AreaBurst, w.def(f.def).color);
  if (f.castSlot == Skill && !w.castEffects(f).empty()) effects_.fester(ground(v.pos, kFlies), style, saturate(f.castTime / std::max(.05f, w.castEffects(f).front().at)), dt);
  if (f.castSlot == Attack && f.castTime < .2f) effects_.dart(f.id, ground(v.pos, kFlies - .05f));
  if (w.raving(f)) effects_.raving(f.id, ground(v.pos, kFlies), dt);
}
// One eye in the ground for each stack of dread, around whoever has it. All of them look at the one in the middle.
void Game::dread(FrameScene& scene, size_t index, float r) const {
  const FighterView& v = views_[index];
  const Fighter& f = world_->fighters()[index];
  int most = 10;
  for (const Status& s : f.lasting) if (s.by >= 0 && world_->def(world_->fighters()[size_t(s.by)].self).swarm.dreadIndex == s.kind) most = world_->lasting(s.kind).most;
  const float all = v.dread / float(most), full = smooth((all - .75f) / .25f), beat = full * std::pow(.5f + .5f * std::sin(time_ * 9), 3.f);
  const float ring = r * 1.5f + .62f;
  if (v.drowned > 0) {                           // all of them are open: for a moment the ground is black water
    const float out = 1 - v.drowned, grown = 1 - (1 - out) * (1 - out) * (1 - out), wide = (ring + 1.6f) * grown;
    scene.decals.push_back({DecalShape::Disc, v.pos, 0, {wide, 0}, glm::vec4(.004f, .006f, .007f, .92f * smooth(v.drowned * 2.2f) * v.seen), 1});
    for (int k = 0; k < 3; ++k) if (const float t = out * 1.5f - .22f * float(k); t > 0 && t < 1) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {.4f + (ring + 2.2f) * t, .07f * (1 - t) + .02f}, glm::vec4(.75f, .06f, .025f, .9f * (1 - t) * v.seen), 1});
  }
  scene.decals.push_back({DecalShape::Disc, v.pos, 0, {ring + .42f, 0}, glm::vec4(glm::vec3(.05f + .16f * beat, .002f, .002f), (.35f + .75f * all) * v.seen), 1});
  for (int n = 0; n < most; ++n) {
    float open = smooth(v.dread - float(n));
    if (open <= .02f) continue;
    const float own = glm::fract(float(n) * .618034f), blink = glm::fract(time_ * (.13f + .07f * own) + own);     // each in its own time
    if (blink < .035f) open *= std::abs(blink / .0175f - 1);
    // Not one next to the other, so a few of them are all around already.
    const float place = float(n * (most % 3 ? 3 : 1) % most) / float(most), a = 2 * kPi * place + .15f * std::sin(time_ * .5f), out = ring + .10f * (own - .5f) + .05f * v.gaze;
    const float wide = (.25f + .05f * own) * (1 + .35f * v.gaze + .12f * beat);
    scene.decals.push_back({DecalShape::Eye, v.pos + dirOf(a) * out, a + kPi + .10f * std::sin(time_ * (1.1f + own) + own * 9), {wide, .10f}, glm::vec4(glm::vec3(1.f, .075f, .03f) * (1.0f + .9f * v.gaze + .8f * beat + .5f * all), (.80f + .2f * all) * v.seen), open * (.82f + .18f * std::max(v.gaze, full))});
  }
  if (all > .3f) scene.lights.push_back({ground(v.pos, .35f), 1.6f + all, glm::vec3(1.f, .07f, .02f) * (all * (.9f + 1.6f * beat + 2.f * v.gaze)) * v.seen});
}
void Game::swarm(FrameScene& scene, size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const World& w = *world_;
  const SwarmDef& s = w.def(f.self).swarm;
  const bool mine = int(index) == me_;
  const glm::vec3 team = colorOf(f), color = w.def(f.self).color;
  if (f.act == Act::Dead) {                      // the last eye of all looks once more, and closes
    const float open = smooth(v.dead / .22f) * (1 - smooth((v.dead - 1.3f) / .45f));
    if (v.dead < 0 || open <= .01f || v.seen <= 0) return;
    const float seen = open * v.seen;
    scene.decals.push_back({DecalShape::Disc, v.pos, 0, {2.3f, 0}, glm::vec4(.02f, .003f, .002f, .85f * seen), 1});
    scene.decals.push_back({DecalShape::Eye, v.pos, .35f * std::sin(v.dead * 5.f), {1.35f, .16f * saturate(v.dead * 2)}, glm::vec4(glm::vec3(1.f, .09f, .03f) * 1.7f, v.seen), open});
    scene.lights.push_back({ground(v.pos, .5f), 4.5f, glm::vec3(1.f, .08f, .02f) * (5.f * seen)});
    return;
  }
  if (v.raves > .01f) hundredEyes(scene, index);
  if (f.bay == Bay::Gone) {                      // for its player: where the next one hatches, and when
    if (!mine) return;
    const float t = 1 - saturate(w.hatchesIn(f) / std::max(.1f, w.cooldown(f, Skill2, 0) / 1.6f)), beat = glm::fract(time_ * 1.5f);
    scene.decals.push_back({DecalShape::Ring, f.pos, 0, {s.reach, .05f}, glm::vec4(team, .35f), 1});
    scene.decals.push_back({DecalShape::Ring, f.landing, 0, {.75f, .10f}, glm::vec4(color, .95f), t});
    scene.decals.push_back({DecalShape::Disc, f.landing, 0, {.75f, 0}, glm::vec4(color * .6f, .45f), 1});
    scene.decals.push_back({DecalShape::Ring, f.landing, 0, {.75f + .9f * (1 - beat), .04f}, glm::vec4(color, beat * .8f), 1});
    if (const float far = glm::distance(f.pos, f.landing); far > 1.2f) scene.decals.push_back({DecalShape::Line, f.pos, angleOf((f.landing - f.pos) / far), {far - .8f, .05f}, glm::vec4(team, .5f), 1});
    return;
  }
  if (f.slip > 0) {
    if (f.team == me().team) {                   // what is left of the slow second, around the one who has it, and how far the others see its cloud
      scene.decals.push_back({DecalShape::Ring, f.slipFrom, 0, {std::max(.6f, w.slipReach(f)), .06f}, glm::vec4(.80f, .86f, .92f, .75f), 1});
      const float whole = std::max(.1f, f.slipFor), left = f.slip / whole;
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {1.02f, .05f}, glm::vec4(.70f, .78f, .84f, .95f), left});
      scene.decals.push_back({DecalShape::Disc, v.pos, 0, {1.02f, 0}, glm::vec4(.42f, .50f, .56f, .30f), 1});
      for (int n = 0; n < 12; ++n) {             // the face of a clock
        const float a = float(n) * kPi / 6;
        scene.decals.push_back({DecalShape::Line, v.pos + dirOf(a) * 1.08f, a, {n % 3 ? .10f : .20f, .035f}, glm::vec4(.70f, .78f, .84f, .8f), 1});
      }
    } else if (inView(f.slipFrom) || inView(v.pos)) {
      const float reach = std::max(.6f, w.slipReach(f));
      scene.decals.push_back({DecalShape::Ring, f.slipFrom, 0, {reach, .17f}, glm::vec4(glm::mix(team * 1.5f, glm::vec3(1.1f), .25f), 1.f), 1});      // nobody has to guess how far it reaches
      scene.decals.push_back({DecalShape::Ring, f.slipFrom, 0, {reach + .30f, .05f}, glm::vec4(team, .55f + .35f * std::sin(time_ * 26)), 1});
      scene.decals.push_back({DecalShape::Disc, f.slipFrom, 0, {reach, 0}, glm::vec4(.055f, .062f, .072f, .72f), 1});
    }
  }
  if (mine && f.frenzy > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {.98f, .07f}, glm::vec4(glm::vec3(.95f, .36f, .08f) * (.9f + .1f * std::sin(time_ * 17)), .95f), saturate(f.frenzy / 6)});
}
// During the hunt the ground is full of eyes wherever she goes. They open as she comes, all of them look at her prey, and fewer are left the shorter it still lasts.
void Game::hundredEyes(FrameScene& scene, size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const float shows = index == size_t(me_) ? 1.f : v.seen;
  if (shows <= 0 || absent(f)) return;
  constexpr float kReach = 8.6f, kApart = 1.72f;
  const float left = f.frenzy > 0 ? saturate(f.frenzy / 6) : f.castSlot == Ult ? 1.f : 0.f, out = kReach * 1.15f * v.raves;
  const Fighter* prey = f.team != me().team ? &me() : nullptr;      // only somebody the player can see
  if (!prey) for (const Fighter& o : world_->fighters())
    if (o.team != f.team && !o.wild() && !o.fly && o.act != Act::Dead && !absent(o) && views_[size_t(o.id)].seen > .5f && (!prey || glm::distance(o.pos, f.pos) < glm::distance(prey->pos, f.pos))) prey = &o;
  scene.decals.push_back({DecalShape::Disc, v.pos, 0, {out + .8f, 0}, glm::vec4(.035f, .004f, .003f, .58f * v.raves * shows), 1});
  const auto chance = [](glm::ivec2 c, float n) { return glm::fract(std::sin(float(c.x) * 12.9898f + float(c.y) * 78.233f + n * 37.719f) * 43758.5453f); };
  const glm::ivec2 mid(glm::round(v.pos / kApart));
  for (int y = -5; y <= 5; ++y) for (int x = -5; x <= 5; ++x) {
    const glm::ivec2 c = mid + glm::ivec2(x, y);
    const glm::vec2 at = (glm::vec2(c) + glm::vec2(chance(c, 1) - .5f, chance(c, 2) - .5f) * .62f) * kApart;
    const float far = glm::distance(at, v.pos), own = chance(c, 3);
    float open = saturate((out - far) / 1.1f) * saturate((kReach - far) / 1.2f) * saturate((left - own * .72f) * 9);
    if (open <= .02f) continue;
    if (const float blink = glm::fract(time_ * (.16f + .10f * chance(c, 4)) + own); blink < .04f) open *= std::abs(blink / .02f - 1);
    const glm::vec2 look = prey ? views_[size_t(prey->id)].pos - at : glm::vec2(std::sin(time_ + own * 9), std::cos(time_ * .8f + own * 5));
    const float wide = .20f + .34f * chance(c, 5) * chance(c, 6);
    const glm::vec3 color = glm::mix(glm::vec3(1.f, .10f, .03f), glm::vec3(1.f, .42f, .07f), own * own) * (1.15f + .25f * std::sin(time_ * 6 + own * 20));
    scene.decals.push_back({DecalShape::Eye, at, angleOf(safeDir(look, {0, 1})), {wide, .10f}, glm::vec4(color, .92f * shows), smooth(open) * .9f});
  }
  for (int k = 0; k < 4; ++k) { const float a = float(k) * kPi / 2 + .3f; scene.lights.push_back({ground(v.pos + dirOf(a) * 4.2f, .5f), 5.f, glm::vec3(1.f, .10f, .03f) * (1.5f * v.raves * shows)}); }
}
// The ground under a fly that waits watches with it.
void Game::watches(FrameScene& scene, size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  if (f.along || glm::distance(f.pos, f.post) > .8f || me().frenzy > 0) return;
  const bool sees = v.prey >= 0 && size_t(v.prey) < views_.size();
  const float t = time_ * .5f + float(index) * 2.1f, blink = glm::fract(time_ * .21f + float(index) * .37f), open = (sees ? 1.f : .55f) * (blink < .04f ? std::abs(blink / .02f - 1) : 1.f);
  const float look = sees ? angleOf(safeDir(views_[size_t(v.prey)].pos - v.pos, {0, 1})) : v.facing + .7f * std::sin(t * 1.7f);
  const glm::vec3 color = sees ? glm::vec3(1.f, .12f, .04f) * (1.3f + v.alert) : world_->def(f.def).color * .85f;
  scene.decals.push_back({DecalShape::Eye, v.pos, look, {.46f + .14f * v.alert, .13f}, glm::vec4(color, .85f), open});
  if (v.alert > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {.5f + 3.2f * (1 - v.alert), .07f}, glm::vec4(1.f, .14f, .04f, v.alert), 1});
  if (sees) {                                    // the one it has seen gets a mark, too
    const glm::vec2 at = views_[size_t(v.prey)].pos, way = safeDir(at - v.pos, {0, 1});
    scene.decals.push_back({DecalShape::Line, v.pos + way * .7f, angleOf(way), {std::max(0.f, glm::distance(at, v.pos) - 1.5f), .03f}, glm::vec4(1.f, .16f, .05f, .22f + .5f * v.alert), 1});
  }
}
// Where the flies of the player wait or are going to, and a line from each to its place.
void Game::posts(FrameScene& scene) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (!world_->swarms(me) || me.act == Act::Dead || me.bay == Bay::Gone || me.frenzy > 0) return;
  const glm::vec3 color = glm::mix(colorOf(me), world_->def(me.self).color, .5f);
  const float strong = me.posting > 0 ? 1.f : .42f, big = 1 + 1.9f * camera_.wide();      // seen from far above
  const auto route = [&](glm::vec2 from, glm::vec2 to, glm::vec4 color) {      // dashes that move on towards the end
    const float far = glm::distance(from, to), pace = .8f * big;
    if (far < .6f) return;
    const glm::vec2 way = (to - from) / far;
    for (float at = glm::fract(time_ * 2.2f) * pace; at < far; at += pace) scene.decals.push_back({DecalShape::Line, from + way * at, angleOf(way), {std::min(.36f * big, far - at), .055f * big}, color * glm::vec4(1, 1, 1, saturate(at / .8f)), 1});
  };
  if (camera_.wide() > .05f) for (const Fighter& f : world_->fighters())
    if (f.act != Act::Dead && (f.id == me_ || (f.fly && f.owner == me_))) scene.decals.push_back({DecalShape::Disc, views_[size_t(f.id)].pos, 0, {.34f * big, 0}, glm::vec4(color * (f.id == me_ ? 1.3f : .8f), .85f * camera_.wide()), 1});
  for (const Fighter& f : world_->fighters()) {
    if (f.act == Act::Dead || !f.fly || f.owner != me_) continue;
    const glm::vec2 from = views_[size_t(f.id)].pos, way = f.post - from;
    const float far = glm::length(way);
    if (me.posting > 0 ? !f.told : f.along || far < .6f) continue;
    scene.decals.push_back({DecalShape::Ring, f.post, 0, {.40f * big, .05f * big}, glm::vec4(color, .9f * strong), 1});
    for (int k = 0; k < 4; ++k) { const float a = float(k) * kPi / 2 + kPi / 4; scene.decals.push_back({DecalShape::Line, f.post + dirOf(a) * (.34f * big), a, {.18f * big, .05f * big}, glm::vec4(color, .9f * strong), 1}); }
    if (me.posting > 0) scene.decals.push_back({DecalShape::Ring, f.post, 0, {world_->def(me.self).swarm.sight, .035f * big}, glm::vec4(color, .30f), 1});      // what it will see from there
    if (far > 1.2f) route(from + way / far * .5f, f.post - way / far * (.42f * big), glm::vec4(color, .75f * strong));
  }
  if (const Fighter* next = me.posting > 0 ? world_->toPost(me, aim_) : nullptr) {
    const glm::vec2 from = views_[size_t(next->id)].pos, way = aim_ - from;
    const float beat = .5f + .5f * std::sin(time_ * 9), far = glm::length(way);
    const glm::vec3 own = world_->def(me.self).color;
    scene.decals.push_back({DecalShape::Ring, from, 0, {(.62f + .10f * beat) * big, .07f * big}, glm::vec4(own, 1), 1});
    scene.decals.push_back({DecalShape::Ring, aim_, 0, {.52f * big, .07f * big}, glm::vec4(own, 1), 1});
    scene.decals.push_back({DecalShape::Disc, aim_, 0, {.52f * big, 0}, glm::vec4(own * .7f, .5f), 1});
    scene.decals.push_back({DecalShape::Ring, aim_, 0, {world_->def(me.self).swarm.sight, .045f * big}, glm::vec4(own, .45f), 1});
    if (far > 1.3f * big) route(from + way / far * (.7f * big), aim_ - way / far * (.55f * big), glm::vec4(own, .9f));
  }
}

// From far above a fly is only a speck, so each of them and each of its places gets a sign on the screen.
void Game::pins(FrameScene& scene, glm::vec2 screen) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  const float shows = smooth((camera_.wide() - .25f) / .5f);
  if (shows <= 0 || !world_->swarms(me) || me.act == Act::Dead) return;
  Ui ui(scene, screen, uiScale(screen));
  const glm::vec4 own(world_->def(me.self).color, shows), ink(.035f, .040f, .036f, .90f * shows), bone(.90f, .87f, .78f, shows);
  const Fighter* next = world_->toPost(me, aim_);
  const auto pin = [&](glm::vec2 at, float r, glm::vec4 edge, bool filled) {
    ui.rect({at - r - 2.f, glm::vec2(2 * r + 4)}, glm::vec4(0, 0, 0, .45f * shows), r + 2);
    ui.rect({at - r, glm::vec2(2 * r)}, filled ? edge * glm::vec4(.55f, .55f, .55f, 1) : ink, r);
    UiRect ring; ring.pos = (at - r) * ui.k, ring.size = glm::vec2(2 * r * ui.k), ring.radius = r * ui.k, ring.border = 2.4f * ui.k, ring.color = edge;
    scene.rects.push_back(ring);
  };
  const auto on = [&](glm::vec2 p, float high, glm::vec2& at) { const bool seen = camera_.project(ground(p, high), screen, at); at /= ui.k; return seen; };
  const int sign = content_.looks[size_t(me.self)].change;
  for (const Fighter& f : world_->fighters()) {
    if (f.act == Act::Dead || !(f.id == me_ || (f.fly && f.owner == me_))) continue;
    glm::vec2 at, to;
    const bool mine = f.id == me_, turn = next && next->id == f.id;
    if (f.fly && f.told && glm::distance(f.pos, f.post) > 1.5f && on(f.post, .1f, to)) pin(to, 6, own * glm::vec4(1, 1, 1, .9f), true);
    if (!on(views_[size_t(f.id)].pos, .8f, at)) continue;
    const float r = mine ? 17 : turn ? 15 + 1.5f * std::sin(time_ * 9) : 12;
    pin(at, r, mine ? bone : turn ? own : own * glm::vec4(.75f, .75f, .75f, .8f), false);
    if (sign >= 0) { UiRect icon; icon.pos = (at - r * .72f) * ui.k, icon.size = glm::vec2(1.44f * r * ui.k), icon.icon = sign, icon.color = glm::vec4(1, 1, 1, shows); scene.rects.push_back(icon); }
  }
}

// ---- effects
// Where a fly may be: a bank of grey, faintly glowing vapour that grows as fast as it can move.
void Effects::shroud(int key, glm::vec2 pos, float reach, float strength, bool own, float dt) {
  // The vapour is thin in its middle, so there are three banks of it, one inside the other.
  for (int k = 0; k < (own ? 1 : 3); ++k) {
    Energy e;
    e.kind = Energy::Vapour, e.amount = (own ? .35f : 1.f) * strength, e.special = 0;
    e.color = glm::vec4(glm::mix(glm::vec3(.46f, .50f, .56f), glm::vec3(.24f, .27f, .32f), float(k) * .5f), .97f), e.core = {.95f, 1.02f, 1.12f};
    e.pos = ground(pos, .5f), e.half = glm::vec2(reach * (1.10f - .36f * float(k)), 1.5f + .15f * float(k)), e.seed = float(key % 23) * 1.7f + 3.1f * float(k);
    energies_.push_back(e);
  }
  const auto each = [&](float rate, auto&& make) { for (float n = dt * rate * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) make(); };
  const auto anywhere = [&](float from) { return pos + dirOf(rng_.range(0, 2 * kPi)) * reach * std::sqrt(rng_.range(from, 1.f)); };
  if (own) { each(9 * reach, [&] { puff(ground(anywhere(.8f), rng_.range(.1f, .5f)), rng_.inSphere() * .3f, glm::vec3(.62f, .68f, .74f), .16f, .3f, rng_.range(.5f, .9f), rng_.range(.3f, .5f), .1f, 2.f); }); return; }
  each(40 + 13 * reach * reach, [&] { puff(ground(anywhere(0), rng_.range(.2f, 1.4f)), rng_.inSphere() * .5f, glm::mix(glm::vec3(.26f, .29f, .34f), glm::vec3(.74f, .79f, .86f), std::pow(rng_.unit(), 1.8f)), .55f, .5f, rng_.range(1.1f, 2.0f), rng_.range(.40f, .7f), .1f, 1.5f); });
  each(34 * reach, [&] { puff(ground(anywhere(.82f), rng_.range(.1f, .7f)), rng_.inSphere() * .4f, glm::vec3(.70f, .73f, .77f) * rng_.range(.8f, 1.1f), .42f, .35f, rng_.range(.7f, 1.2f), rng_.range(.3f, .55f), .1f, 2.f); });
  each(26 * reach, [&] { spark(ground(anywhere(0), rng_.range(.3f, 1.6f)), rng_.inSphere() * 2.6f, glm::vec3(.80f, .88f, .95f) * rng_.range(.8f, 2.4f), .035f, .012f, rng_.range(.2f, .5f), .3f, 1.2f, .05f); });
  fires_.push_back({ground(pos, 1.5f), reach * 1.5f + 2, glm::vec3(.62f, .70f, .80f) * 3.2f * strength});
}
// The other side of it: what a fly leaves in air that hardly moves.
void Effects::flit(int key, glm::vec3 at, glm::vec2 way, float speed, float dt) {
  const glm::vec3 pale(.62f, .74f, .84f), side = ground(glm::vec2(-way.y, way.x));
  for (int k = 0; k < 2; ++k)
    if (Ribbon* r = ribbon(key * 8 + 5 + k, pale * .55f, .035f, .55f)) addPoint(*r, at + side * (k ? .24f : -.24f) + glm::vec3(0, .10f + .05f * std::sin(time_ * 40 + float(k) * 2), 0));
  if (Ribbon* r = ribbon(key * 8 + 7, pale * .16f, .30f, .40f)) addPoint(*r, at);
  for (float n = dt * 60 * speed; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) spark(at + rng_.inSphere() * .35f, -ground(way) * rng_.range(.2f, .9f) + rng_.inSphere() * .3f, pale * rng_.range(.8f, 2.f), .03f, .01f, rng_.range(.3f, .6f), 0, 1, .03f);
  fires_.push_back({at + glm::vec3(0, .3f, 0), 3.2f, pale * 1.7f});
}
void Effects::vanish(glm::vec2 pos, glm::vec3 color, bool own) {
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(float(i) / 26 * 2 * kPi + rng_.range(-.1f, .1f));
    puff(ground(pos + d * .25f, rng_.range(.5f, 1.4f)), ground(d * rng_.range(2.f, own ? 5.f : 7.5f), rng_.range(-.2f, .5f)), color * rng_.range(1.f, 1.5f), .55f, .3f, rng_.range(.8f, 1.3f), rng_.range(.3f, .55f), 0, 2.6f);
    if (i % 2) spark(ground(pos, kFlies), ground(d * rng_.range(4.f, 9.f), rng_.range(-.5f, 1.f)), glm::vec3(.8f, .9f, 1.f) * 2.4f, .045f, .01f, rng_.range(.15f, .35f), 0, 3, .06f);
  }
  mark(DecalShape::Ring, pos, 0, {.3f, .10f}, {own ? 2.2f : 3.6f, .03f}, glm::vec4(.75f, .84f, .92f, .9f), .28f);
  glow(ground(pos, 1.3f), glm::vec3(.7f, .82f, 1.f) * 10.f, 5, .22f);
}
// The cloud falls together where the fly is.
void Effects::revealed(glm::vec2 pos, glm::vec3 color) {
  for (int i = 0; i < 40; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    const float far = rng_.range(1.2f, 3.4f), life = rng_.range(.16f, .30f);
    spark(ground(pos + d * far, rng_.range(.3f, 1.8f)), ground(-d * far / life * .9f, 0), glm::vec3(.78f, .88f, 1.f) * 2.2f, .06f, .012f, life, 0, .3f, .07f);
    if (i % 3 == 0) puff(ground(pos + d * far * .7f, rng_.range(.3f, 1.2f)), ground(-d * far * 2.2f, .1f), color * 1.3f, .45f, .7f, .2f, .26f, 0, .6f);
  }
  mark(DecalShape::Ring, pos, 0, {3.4f, .03f}, {.7f, .11f}, glm::vec4(.80f, .88f, .95f, .95f), .24f);
  spark(ground(pos, kFlies), {}, glm::vec3(.85f, .93f, 1.f) * 2.2f, .3f, 1.3f, .13f);
  glow(ground(pos, 1.4f), glm::vec3(.75f, .86f, 1.f) * 13.f, 5, .28f);
}
void Effects::settle(glm::vec2 pos, const FxStyle& s) {
  mark(DecalShape::Ring, pos, 0, {1.8f, .04f}, {.62f, .12f}, glm::vec4(s.color * 1.7f, .95f), .22f);
  for (int i = 0; i < 16; ++i) { const glm::vec2 d = dirOf(float(i) / 16 * 2 * kPi); spark(ground(pos + d * 1.5f, .1f), ground(-d * 5.f, .4f), s.core * 1.6f, .045f, .01f, .22f, 0, 1, .06f); }
  glow(ground(pos, 1.f), s.color * 5.f, 3, .2f);
}
// Sparks that all start now and get there one after the other, along a low arc.
void Effects::passOver(glm::vec2 from, glm::vec2 to, const FxStyle& s) {
  const glm::vec2 way = to - from;
  const float far = glm::length(way), seconds = .10f + .007f * far;
  if (far < .4f) return;
  const int count = std::min(56, 14 + int(far * 4));
  for (int i = 0; i < count; ++i) {
    const float at = float(i) / float(count), left = 1 - at, high = kFlies + .9f * 4 * at * left * saturate(far / 10);
    spark(ground(from + way * at, high) + rng_.inSphere() * .10f, ground(way * (.22f / seconds), 0), glm::mix(s.color, s.core, at) * (1.2f + 1.8f * at), .055f + .035f * at, .01f, .07f + .17f * at + rng_.range(0, .05f), 0, 2.4f, .05f);
  }
  mark(DecalShape::Ring, from, 0, {.55f, .06f}, {.12f, .02f}, glm::vec4(s.color * 1.2f, .7f), .18f);
}
void Effects::dart(int key, glm::vec3 at) {
  if (Ribbon* r = ribbon(key * 8 + 4, glm::vec3(.62f, .80f, .34f) * .5f, .040f, .10f)) addPoint(*r, at);
}
void Effects::prick(glm::vec2 pos, glm::vec2 dir, float reach, float high, const FxStyle& s) {
  const glm::vec3 tip = ground(pos + dir * reach * .75f, high);
  if (strands_.size() < 48) strands_.push_back({ground(pos + dir * .15f, high), tip, s.color * 1.8f, .045f, 0, 1.f, .10f, 0, true, true});
  spark(tip, ground(dir * 2.f, 0), s.tint * 2.2f, .16f, .03f, .07f, 0, 0, .06f);
  for (int i = 0; i < 7; ++i) spark(tip, ground(dirOf(angleOf(dir) + rng_.range(-.5f, .5f)) * rng_.range(3.f, 8.f), rng_.range(-.6f, 1.2f)), glm::mix(s.core, s.tint, rng_.unit()) * 2.2f, .03f, .006f, rng_.range(.08f, .18f), -6, 3, .04f);
  glow(tip, s.color * 3.5f, 2.f, .10f);
}
// What was in it is green, and its wings come down last.
void Effects::squash(glm::vec2 pos, float high, const FxStyle& s) {
  const glm::vec3 at = ground(pos, high);
  for (int i = 0; i < 34; ++i) {
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .15f, 0));
    spark(at + d * .08f, d * rng_.range(1.5f, 6.f), (i % 3 ? s.color * .8f : s.core) * rng_.range(.5f, 1.5f), .06f, .015f, rng_.range(.2f, .5f), -12, 1.6f, .04f);
  }
  for (int i = 0; i < 9; ++i) spark(at, ground(dirOf(rng_.range(0, 2 * kPi)) * rng_.range(1.f, 3.5f), rng_.range(1.f, 3.5f)), glm::vec3(.03f, .06f, .045f), rng_.range(.03f, .06f), .02f, rng_.range(.4f, .7f), -13, .9f, .01f);
  for (int i = 0; i < 6; ++i) { const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)); puff(at + ground(d * .1f), ground(d * rng_.range(.5f, 1.8f), rng_.range(.2f, .9f)), glm::vec3(.24f, .30f, .13f) * rng_.range(.7f, 1.2f), .6f, .15f, rng_.range(.4f, .7f), rng_.range(.3f, .6f), .2f, 2.6f); }
  spark(at, {}, s.core * 1.5f, .30f, .08f, .06f);
  stain(art_.smoke, pos + dirOf(rng_.range(0, 2 * kPi)) * .15f, .5f, s.color * .5f, glm::vec3(.035f, .05f, .015f), .75f, .7f, 7);
  glow(at, s.color * 6.f, 2.6f, .16f);
}
// Something wet comes apart, and a fly is in it.
void Effects::hatch(glm::vec2 pos, const FxStyle& s) {
  const glm::vec3 slime = glm::mix(s.color, glm::vec3(.5f, .42f, .2f), .4f);
  for (int i = 0; i < 30; ++i) {
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .35f, 0));
    spark(ground(pos, .35f) + d * .15f, d * rng_.range(1.5f, 5.f), (i % 3 ? slime : s.core) * rng_.range(.5f, 1.6f), .07f, .02f, rng_.range(.25f, .55f), -11, 1.2f, .04f);
  }
  for (int i = 0; i < 12; ++i) { const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)); puff(ground(pos + d * .2f, rng_.range(.1f, .6f)), ground(d * rng_.range(.4f, 1.8f), rng_.range(.3f, 1.3f)), glm::vec3(.30f, .34f, .20f) * rng_.range(.7f, 1.3f), .55f, .2f, rng_.range(.5f, .9f), rng_.range(.4f, .8f), .3f, 2.4f); }
  mark(DecalShape::Ring, pos, 0, {.2f, .14f}, {1.3f, .03f}, glm::vec4(s.color * 1.5f, .9f), .32f);
  stain(art_.smoke, pos, .8f, s.color * .5f, glm::vec3(.035f, .042f, .02f), .6f, .5f, 5);
  glow(ground(pos, .8f), s.color * 7.f, 3.2f, .32f);
}
// It fills with light before it bursts: everybody close by has that long to get away.
void Effects::fester(glm::vec3 at, const FxStyle& s, float full, float dt) {
  const glm::vec3 hot = glm::mix(s.color, kAmber, full);
  for (float n = dt * (40 + 150 * full); n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) {
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .01f, 0));
    const float far = rng_.range(.7f, 1.5f);
    spark(at + d * far, -d * far * 5.f, hot * 2.4f, .05f, .012f, .18f, 0, .2f, .06f);
  }
  Energy e;
  e.kind = Energy::Orb, e.pos = at - glm::vec3(0, .05f, 0), e.half = glm::vec2(.16f + .34f * full * full) * (1 + .10f * std::sin(time_ * (30 + 40 * full))), e.special = full;
  e.color = glm::vec4(hot, 1), e.core = glm::mix(s.color, glm::vec3(1.f, .62f, .18f), full) * 1.3f, e.seed = 3;
  energies_.push_back(e);
  fires_.push_back({at, 2.5f + 3.5f * full, hot * (2.f + 13.f * full * full)});
}
// And then it does: burning bile, bits of shell, wings that come down after everything else.
void Effects::putrid(glm::vec2 pos, float radius, const FxStyle& s) {
  const glm::vec3 at = ground(pos, 1.f), bile = s.color, hot = kAmber;
  const auto way = [&] { return dirOf(rng_.range(0, 2 * kPi)); };
  for (int i = 0; i < 95; ++i) {
    glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .08f, 0));
    d.y = std::abs(d.y) * .75f - .05f;
    const bool green = i % 3 == 1;
    spark(at + d * .2f, d * radius * rng_.range(2.4f, 6.6f), (green ? bile * .8f : hot * 1.3f) * rng_.range(.8f, 1.9f), green ? .075f : .06f, .012f, rng_.range(.2f, .65f), -9, 2.6f, .05f);
  }
  for (int i = 0; i < 22; ++i) {                 // black splinters of shell
    const glm::vec2 d = way();
    spark(at, ground(d * radius * rng_.range(1.f, 3.2f), rng_.range(1.5f, 6.f)), glm::vec3(.03f, .06f, .045f), rng_.range(.05f, .10f), .04f, rng_.range(.5f, .9f), -13, .9f, .01f);
  }
  // The ball of fire: a heart of flame, burning bile around it, and all of it turns to greasy smoke.
  for (int i = 0; i < 24; ++i) {
    const float far = float(i) / 24;
    const glm::vec2 d = way();
    puff(ground(pos + d * radius * .34f * far, rng_.range(.3f, 1.2f)), ground(d * radius * (.8f + 2.6f * far), rng_.range(.5f, 2.f) * (1.3f - far)), glm::mix(glm::vec3(.055f, .06f, .035f), glm::vec3(.20f, .23f, .11f), far * rng_.unit()), .82f, .4f, rng_.range(.9f, 1.6f), rng_.range(.55f, 1.2f), .5f, 2.8f);
  }
  for (int i = 0; i < 20; ++i) {
    const float far = float(i) / 20;
    const glm::vec2 d = way();
    puff(ground(pos + d * radius * .30f * far, rng_.range(.5f, 1.3f)), ground(d * radius * (.6f + 3.2f * far), rng_.range(.4f, 2.2f)), glm::mix(glm::vec3(2.6f, 1.05f, .16f), bile * glm::vec3(.75f, .85f, .6f), smooth((far - .35f) / .5f)) * rng_.range(.7f, 1.15f), .92f, .30f, rng_.range(.8f, 1.35f), rng_.range(.13f, .30f), .8f, 3.4f);
  }
  for (int i = 0; i < 6; ++i) { const glm::vec2 d = way() * radius * rng_.range(.25f, .85f); stain(art_.smoke, pos + d, rng_.range(.3f, .7f), bile * .7f, glm::vec3(.03f, .045f, .012f), .75f, .9f, 7); }
  stain(art_.smoke, pos, radius * .85f, glm::vec3(1.f, .45f, .08f), glm::vec3(.026f, .030f, .016f), .8f, .5f, 8);
  spark(at, {}, glm::vec3(1.f, .80f, .42f) * 1.7f, radius * .55f, radius * .2f, .055f);
  mark(DecalShape::Ring, pos, 0, {radius * .2f, radius * .16f}, {radius, .04f}, glm::vec4(glm::mix(bile, hot, .6f) * 1.6f, .85f), .22f);
  glow(ground(pos, 1.5f), glm::mix(bile, hot, .7f) * 20.f, radius * 4.f, .32f);
}
// Whoever is taken by surprise: for a moment something looks at them out of the dark.
void Effects::startled(glm::vec2 pos) {
  const glm::vec3 red(1.f, .10f, .03f);
  mark(DecalShape::Ring, pos, 0, {2.3f, .02f}, {.55f, .16f}, glm::vec4(red * 1.7f, .9f), .20f);
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(1.1f, 2.f), rng_.range(.1f, 1.6f)), ground(-d * rng_.range(5.f, 8.f), 0), (i % 3 ? red : kAmber) * 2.f, .05f, .012f, .20f, 0, .6f, .07f);
  }
  glow(ground(pos, 1.3f), red * 11.f, 3.6f, .30f);
}
void Effects::raving(int key, glm::vec3 at, float dt) {
  const glm::vec3 red(1.f, .20f, .04f);
  if (Ribbon* r = ribbon(key * 8 + 3, red * .8f, .07f, .28f)) addPoint(*r, at + glm::vec3(0, .05f, 0));
  for (float n = dt * 26; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) spark(at + rng_.inSphere() * .3f, rng_.inSphere() * 1.2f + glm::vec3(0, .6f, 0), glm::mix(red, kAmber, rng_.unit()) * 2.2f, .035f, .01f, rng_.range(.2f, .5f), 1, 1.5f, .04f);
  fires_.push_back({at, 2.6f, red * (3.f + .8f * std::sin(time_ * 23 + float(key)))});
}
}
