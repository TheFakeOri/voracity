// How the bodies of the fighters carry themselves: what Manner needs to know about them, every frame, and which gesture goes with what.
#include <algorithm>
#include "game.h"
#include "mathx.h"
namespace vor {
void Game::bear(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  FighterView& v = views_[index];
  const Rig* rig = v.manner.rig();
  if (!rig) return;
  const CharacterLook& look = content_.looks[size_t(f.def)];
  const CharacterDef& def = world_->def(f.def);
  const Kit* k = kit(index);
  const float speed = glm::length(f.vel);
  const bool dead = f.act == Act::Dead, acts = f.castSlot >= 0 || f.dashing || f.charging > 0 || f.playing() || f.answer > 0;
  if (f.dashing) v.puffed = std::min(1.f, v.puffed + dt * 1.5f);
  else v.puffed = std::max(0.f, v.puffed - dt * .22f);
  Manner::Now n;
  n.pos = v.pos + v.jolt, n.vel = dead ? glm::vec2(0) : f.vel, n.scale = look.scale;
  n.facing = (v.actor.ready() ? v.actor.facing() : v.facing + v.legs) + look.yaw;
  n.chest = v.actor.ready() ? v.actor.looking() : v.facing;
  n.health = f.health / std::max(1.f, world_->most(f));
  n.down = dead || f.gliding() || f.rift > 0 || f.aloft() || f.entering > 0;
  n.still = !n.down && speed < .4f && !f.dashing && !v.jump.on && v.landed <= 0 && (v.actor.ready() ? !v.actor.whole() : f.castSlot < 0 && v.hitAnim <= 0 && v.roar <= 0);
  n.free = !acts && f.reload <= 0 && f.stunned <= 0 && v.roar <= 0 && v.shot < 0 && !(v.actor.ready() && v.actor.busy());
  const int idle = v.actor.ready() ? v.actor.idles() : clipsOf(f).idle;
  n.lefty = k && !k->carried.empty();
  n.joined = n.lefty || (size_t(idle) < rig->apart.size() && rig->apart[size_t(idle)] < .36f * rig->tall / 1.68f);
  n.stunned = f.stunned > 0 ? 1.f : 0.f, n.blinded = f.blinded > .15f ? 1.f : 0.f;
  for (const Status& s : f.lasting) if (const LastingDef& l = world_->lasting(s.kind); !l.good && l.slow > 0) n.cold = std::max(n.cold, std::min(1.f, l.slow * s.power * float(s.stacks) * 2.2f));
  n.held = f.rooted > 0 ? 1.f : 0.f;
  n.winded = v.puffed;
  // Only those who can be seen are looked at, or a turned head would tell where the others are.
  const Fighter* whom = nullptr;
  float closest = 13;
  if (!dead && v.seen > .5f) for (const Fighter& o : world_->fighters()) {
    if (o.id == f.id || o.team == f.team || o.act == Act::Dead || absent(o) || o.cover || views_[size_t(o.id)].seen < .9f) continue;
    if (const float far = glm::distance(o.pos, f.pos); far < closest) closest = far, whom = &o;
  }
  if (whom) n.looksAt = &views_[size_t(whom->id)].pos;
  n.idles = f.brain == Brain::Creature || def.flat || world_->phase() == Phase::Shop ? 0.f : closest < 8 ? .35f : 1.f;
  v.manner.update(n, dt);
  if (v.manner.stepped() && v.seen > .5f && f.id != me_) effects_.footstep(v.pos, {});

  if (f.dashing && v.seen > .5f && f.hops <= 0 && !def.wings && (v.puffs -= dt) <= 0) v.puffs = .07f, step(index, f.vel * .6f, true);      // through leaves and water
  // Somebody who was fast and stops, or turns round, slides a little.
  if (!dead && !f.dashing && !f.aloft() && !def.wings && !def.flat && v.seen > .5f && f.act != Act::Dead) {
    const glm::vec2 was = v.flew;
    if (glm::length(was) > 3.6f && glm::distance(was, f.vel) > .75f * glm::length(was) && v.ran > .35f) effects_.skid(v.pos, safeDir(was, {0, 1})), v.ran = 0;
    v.ran = speed > 3.f ? v.ran + dt : 0;
    if (!def.hangar.exists()) v.flew = f.vel;
  }
}

void Game::step(size_t index, glm::vec2 way, bool heavy) { tread(views_[index].pos, views_[index].up, way, heavy); }
void Game::tread(glm::vec2 pos, float up, glm::vec2 way, bool heavy) {
  if (up < .15f) life_.stir(pos, way, heavy ? 1.6f : .8f);
  if (up < .15f && content_.covered && pos != glm::vec2(0)) {
    const glm::vec4 ground = content_.renderer->coverAt(pos, content_.arena.look.coverHalf);      // moss, water, mist
    if (ground.y > .45f) { effects_.splash(pos, way, heavy ? 1.f : .35f + .4f * ground.y); return; }
    if (ground.x > .42f) effects_.rustle(pos, way, heavy ? 1.f : ground.x);
  }
  effects_.footstep(pos, way);
}

void Game::gesture(size_t index, const ItemDef& item, int other) {
  FighterView& v = views_[index];
  const Fighter& f = world_->fighters()[index];
  if (f.castSlot >= 0 || f.dashing || f.playing() || f.act == Act::Dead) return;      // the hands are busy
  const PowerDef& p = item.power;
  if (p.when != When::Key && p.when != When::Low && p.when != When::Fatal) return;
  const auto has = [&](EffectKind kind) { return std::any_of(p.effects.begin(), p.effects.end(), [&](const Effect& e) { return e.kind == kind; }); };
  Gesture g = Gesture::Clasp;
  if (p.when == When::Low) g = Gesture::Drink;
  else if (p.when == When::Fatal) g = Gesture::Shiver;
  else if (p.stunned) g = Gesture::Shiver;                                              // breaks free
  else if (item.trick.kind == Trick::Lantern || item.trick.kind == Trick::Kettle) g = Gesture::Press;
  else if (item.trick.kind == Trick::Coat) g = Gesture::Shoulders;
  else if (has(EffectKind::Dash)) return;
  else if (has(EffectKind::Projectile) || p.strikes || other >= 0) g = Gesture::Toss;
  else if (has(EffectKind::AreaBurst)) g = std::any_of(p.effects.begin(), p.effects.end(), [](const Effect& e) { return e.range > 0; }) ? Gesture::Toss : Gesture::Raise;
  else if (std::any_of(p.effects.begin(), p.effects.end(), [](const Effect& e) { return e.heal > 0; })) g = Gesture::Drink;
  else if (has(EffectKind::Aid)) g = Gesture::Raise;
  v.manner.begin(g);
}
}
