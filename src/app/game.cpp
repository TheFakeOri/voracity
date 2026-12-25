#include "game.h"
#include <cstdio>
#include <initializer_list>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include "input.h"
#include "mathx.h"
#include "sounds.h"
namespace vor {
namespace {
constexpr float kMostTwist = 1.25f;       // radians between legs and upper body
constexpr float kDissolve = 0.65f, kAppear = 0.4f, kGhostLife = 0.26f;
constexpr size_t kMaxGhosts = 8;
constexpr float kRoarSkip = .25f, kEchoWait = .22f;   // the roar starts a little into its clip; how long before it runs a shadow can be seen
constexpr int kEchoKey = 1000;            // slashes of shadows, apart from those of the fighters
enum Pose { PoseIdle = 1, PoseRun, PoseDead, PoseLand, PoseReload, PoseRoar, PoseHit = 1000, PoseCast = 100000 };
}

Game::Game(const Content& content, bool versusBot, uint32_t seed, bool log, Sounds* sounds) : content_(content), sounds_(sounds), versusBot_(versusBot), log_(log), seed_(seed) {
  opponent_ = content.defs.size() > 1 ? 1 : 0;
  newMatch();
}
glm::vec3 Game::teamColor(int team) const { return team == world_->fighters()[size_t(me_)].team ? glm::vec3(.13f, .30f, .48f) : glm::vec3(.48f, .11f, .065f); }

void Game::newMatch() {
  if (match_) return;
  offline_ = std::make_unique<World>(content_.arena, content_.defs, seed_ + uint32_t(matches_++));
  offline_->addFighter(character_, 0, Brain::Human, content_.arena.spawns[0]);
  offline_->addFighter(opponent_, 1, versusBot_ ? Brain::Bot : Brain::Dummy, content_.arena.spawns[1]);
  world_ = offline_.get();
  me_ = 0;
  mode_ = {versusBot_, false, "Bot"};
  begin();
  if (log_) std::printf("%.2f match %s against %s (%s)\n", double(steps_) * World::kStep, content_.defs[size_t(character_)].name.c_str(),
                        content_.defs[size_t(opponent_)].name.c_str(), versusBot_ ? "bot" : "dummy");
}
void Game::startOnline(net::Rollback& match, const std::string& opponent) {
  match_ = &match;
  world_ = &match.world();
  me_ = match.me();
  character_ = world_->fighters()[size_t(me_)].def;
  mode_ = {true, true, opponent};
  begin();
  if (log_) std::printf("%.2f online match %s against %s (%s)\n", double(steps_) * World::kStep, content_.defs[size_t(character_)].name.c_str(),
                        content_.defs[size_t(world_->fighters()[size_t(1 - me_)].def)].name.c_str(), opponent.c_str());
}
void Game::endOnline() {
  match_ = nullptr;
  newMatch();
}
void Game::begin() {
  views_.assign(world_->fighters().size(), {});
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    FighterView& v = views_[i];
    v.before = v.pos = f.pos;
    v.facingBefore = v.facing = f.facing;
    v.appear = 0;
  }
  shotsBefore_.clear(); ghosts_.clear();
  effects_.reset(content_.arena, content_.art);
  camera_.setBounds(content_.arena.half);
  camera_.snap(views_[me_].pos);
  hud_.reset();
  if (sounds_) sounds_->newMatch(*world_);
  hurt_ = 0;
  for (float& l : latched_) l = 0;
  input_ = {};
  input_.aim = aim_ = world_->fighters()[size_t(1 - me_)].pos;
}
void Game::nextCharacter() { character_ = (character_ + 1) % int(content_.defs.size()); newMatch(); }
void Game::nextOpponent() { opponent_ = (opponent_ + 1) % int(content_.defs.size()); newMatch(); }
void Game::setVersusBot(bool on) { if (on != versusBot_) { versusBot_ = on; newMatch(); } }

void Game::collectInput(const InputLayer& in, glm::vec2 pointerNdc) {
  glm::vec2 m(0);
  if (in.keyDown(GLFW_KEY_W) || in.keyDown(GLFW_KEY_UP)) m.y -= 1;
  if (in.keyDown(GLFW_KEY_S) || in.keyDown(GLFW_KEY_DOWN)) m.y += 1;
  if (in.keyDown(GLFW_KEY_A) || in.keyDown(GLFW_KEY_LEFT)) m.x -= 1;
  if (in.keyDown(GLFW_KEY_D) || in.keyDown(GLFW_KEY_RIGHT)) m.x += 1;
  input_.move = m == glm::vec2(0) ? m : glm::normalize(m);
  aim_ = input_.aim = camera_.groundPoint(pointerNdc);
  // A leap is all about timing, so its presses reach the simulation as they are.
  const bool hops = content_.defs[size_t(character_)].abilities[Dash].hop.window > 0;
  auto slot = [&](int s, bool held, bool pressed) { if (pressed) latched_[s] = s == Attack || (s == Dash && hops) ? World::kStep : .25f; input_.hold[s] = held; };
  auto keys = [&](int s, std::initializer_list<int> list, int button = -1) {
    bool held = button >= 0 && in.buttonDown(button), pressed = button >= 0 && in.buttonPressed(button);
    for (int k : list) held |= in.keyDown(k), pressed |= in.keyPressed(k);
    slot(s, held, pressed);
  };
  slot(Attack, in.buttonDown(GLFW_MOUSE_BUTTON_LEFT), in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT));
  keys(Skill, {GLFW_KEY_1, GLFW_KEY_Q}, GLFW_MOUSE_BUTTON_RIGHT);
  keys(Skill2, {GLFW_KEY_2, GLFW_KEY_E});
  keys(Skill3, {GLFW_KEY_3, GLFW_KEY_F});
  keys(Ult, {GLFW_KEY_4, GLFW_KEY_R});
  keys(Dash, {GLFW_KEY_SPACE, GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT});
}

void Game::idle() {
  input_.move = {0, 0};
  for (int s = 0; s < SlotCount; ++s) latched_[s] = 0;
  for (bool& h : input_.hold) h = false;
}

void Game::remember() {
  for (size_t i = 0; i < views_.size(); ++i) {
    views_[i].before = world_->fighters()[i].pos;
    views_[i].facingBefore = world_->fighters()[i].facing;
  }
  shotsBefore_.clear();
  for (const Projectile& p : world_->projectiles()) shotsBefore_.push_back({p.id, p.pos});
}
void Game::show(const std::vector<Event>& events) { for (const Event& e : events) { if (log_) logEvent(e); handle(e); } }

// The opponent did something else than expected, so the world is another one now. The picture glides over to it instead of jumping.
void Game::catchUp() {
  if (!match_) return;
  constexpr float kJump = 3;                  // metres: a leap or a new round is shown as it is
  std::vector<std::pair<glm::vec2, float>> was;
  for (const Fighter& f : world_->fighters()) was.push_back({f.pos, f.facing});
  std::vector<Event> late;
  if (match_->correct(late))
    for (size_t i = 0; i < views_.size(); ++i) {
      const Fighter& f = world_->fighters()[i];
      FighterView& v = views_[i];
      const glm::vec2 moved = f.pos - was[i].first;
      const float turned = std::remainder(f.facing - was[i].second, 2 * kPi);
      v.before += moved, v.facingBefore += turned;
      v.off -= moved, v.offTurn -= turned;
      if (glm::length(v.off) > kJump) v.off = {0, 0}, v.offTurn = 0;
    }
  show(late);
}

bool Game::step() {
  if (match_ && !match_->canStep()) return false;
  remember();
  Input in = input_;
  for (int s = 0; s < SlotCount; ++s) { in.hold[s] = in.hold[s] || latched_[s] > 0; latched_[s] = std::max(0.f, latched_[s] - World::kStep); }
  ++steps_;
  if (match_) {
    std::vector<Event> fresh;
    match_->step(net::pack(in), fresh);
    show(fresh);
  } else {
    offline_->step(in);
    show(offline_->events());
  }
  return true;
}

FxStyle Game::eventStyle(const Event& e) const {
  if (e.fighter < 0) return {};
  const CharacterDef& def = world_->def(world_->fighters()[size_t(e.fighter)].def);
  EffectKind kind = EffectKind::MeleeCone;
  for (const AbilityDef& a : def.abilities) for (const auto* list : {&a.effects, &a.raged}) for (const Effect& f : *list) if (f.fx == e.fx) kind = f.kind;
  return styleFor(e.fx, kind, def.color);
}

bool Game::inView(glm::vec2 pos) const { return fog_ < .5f || world_->clearSight(world_->fighters()[me_].pos, pos); }

void Game::handle(const Event& e) {
  const auto& fighters = world_->fighters();
  auto valid = [&](int id) { return id >= 0 && size_t(id) < fighters.size(); };
  if (sounds_) sounds_->event(*world_, e, me_, e.fighter == me_ || e.other == me_ || inView(e.pos));   // what the fog hides is not heard either
  if (e.kind == EventKind::RoundWon) { hud_.roundWon(int(e.amount), fighters[me_].team); return; }
  if (e.kind == EventKind::RoundStart) { hud_.roundStarted(); return; }
  if (!valid(e.fighter)) return;
  FighterView& v = views_[size_t(e.fighter)];
  const CharacterDef& def = world_->def(fighters[size_t(e.fighter)].def);
  FxStyle style = eventStyle(e);
  const bool shown = e.fighter == me_ || inView(e.pos);   // what happens in the fog of war stays there
  switch (e.kind) {
    case EventKind::CastStart: {
      const AbilityDef& a = def.abilities[e.slot];
      if (e.fighter == me_) latched_[e.slot < kInputSlots ? e.slot : int(Attack)] = 0;
      v.landed = v.roar = 0;
      v.castSlot = e.slot; v.castShown = 0; v.fired = 0; ++v.castKey;
      v.castFor = a.castTime + a.recover;
      for (const Effect& f : a.list(fighters[size_t(e.fighter)].castRaged)) v.castFor = std::max(v.castFor, f.at + (f.kind == EffectKind::Dash ? f.duration : 0));
      break;
    }
    case EventKind::EffectFired: {
      // Which effect of the ability this is: the next one in order that carries the same fx id.
      const std::vector<Effect>& list = def.abilities[std::max(0, e.slot)].list(fighters[size_t(e.fighter)].castRaged);
      const Effect* effect = nullptr;
      for (size_t i = size_t(v.fired); i < list.size() && !effect; ++i)
        if (list[i].kind != EffectKind::Dash && list[i].fx == e.fx) { effect = &list[i]; v.fired = int(i) + 1; }
      if (!effect || !shown) break;
      if (effect->kind == EffectKind::MeleeCone) effects_.slash(e.fighter, e.pos, e.dir, e.amount, effect->halfAngle, style);
      else if (effect->kind == EffectKind::Projectile) {
        effects_.muzzle(style.gun ? fighters[size_t(e.fighter)].pos : e.pos, e.dir, muzzleOf(e.fighter), style);   // a gun is measured from the body
        if (style.gun && e.fighter == me_) camera_.shake(style.gun == 2 ? .28f : style.gun == 3 ? .16f : .05f);
      } else if (effect->kind == EffectKind::AreaBurst) {
        effects_.burst(e.pos, e.amount, style);
        camera_.shake(.22f * style.weight);
      }
      break;
    }
    case EventKind::Hit: {
      if (!valid(e.other)) break;
      FighterView& t = views_[size_t(e.other)];
      const float heavy = saturate(e.amount / 24.f);
      if (shown) effects_.hit(e.pos, e.dir, style, heavy);
      const bool light = e.amount < 5;       // bullets and burning come many times a second and must not freeze the pose
      const bool bleeding = style.stuff == FxStyle::Blood;
      t.flash = std::max(t.flash, bleeding ? .3f : light ? .55f : 1.f); t.health.hold = .45f;
      if (!bleeding) t.jolt = e.dir * (light ? .04f : .1f + .16f * heavy);
      if (style.gun == 3) {                  // one pellet is nothing, a chest full of them is
        const float before = t.pelted;
        t.pelted += e.amount;
        if (before < 8 && t.pelted >= 8) {
          t.stop = .05f; t.jolt = e.dir * .18f;
          if (fighters[size_t(e.other)].castSlot < 0) { t.hitAnim = .28f; ++t.hitKey; }
          if (e.fighter == me_ || e.other == me_) camera_.shake(.2f);
        }
      }
      if (!light) {
        t.stop = .045f + .05f * heavy;
        if (!style.gun && e.slot != Skill3) v.stop = .03f + .04f * heavy;
        if (fighters[size_t(e.other)].castSlot < 0) { t.hitAnim = .28f; ++t.hitKey; }
      }
      hud_.damage(ground(e.pos, content_.looks[size_t(fighters[size_t(e.other)].def)].height + .6f), e.amount, e.other == me_,
                  fighters[size_t(e.other)].pos.x < fighters[size_t(e.fighter)].pos.x ? -1.f : 1.f);   // on the side away from the attacker
      if (e.amount >= 13) camera_.shake(.22f + .4f * heavy);
      if (e.other == me_) { hurt_ = std::min(1.f, hurt_ + (light ? .12f : .35f) + .5f * heavy); if (!bleeding) camera_.shake(light ? .05f : .18f); }
      break;
    }
    case EventKind::WallHit: if (inView(e.pos)) effects_.wallHit(e.pos, e.dir, style); break;
    case EventKind::DashStart:
      v.dashDir = e.dir; v.dashStyle = style; v.streak = 0;
      if (!shown) break;
      if (def.abilities[Dash].hop.window > 0) effects_.leap(e.pos, e.dir, int(e.amount));
      else effects_.dashStart(e.pos, e.dir, style);
      if (const std::vector<Effect>& list = def.abilities[e.slot].list(fighters[size_t(e.fighter)].castRaged); style.stuff == FxStyle::Steel && list.front().hitOnPass)
        effects_.slash(e.fighter, e.pos, e.dir, list.front().radius + .75f, 1.9f, style);     // the blade goes round while he runs
      break;
    case EventKind::EchoStart:
      if (shown) for (const Echo& x : world_->echoes()) if (x.owner == e.fighter && x.from == e.pos) effects_.slash(kEchoKey + x.id, e.pos, e.dir, x.radius + .75f, 1.9f, style);
      break;
    case EventKind::RageFull:
      v.roar = content_.looks[size_t(fighters[size_t(e.fighter)].def)].clips.roar.duration - kRoarSkip;
      if (shown) { effects_.roar(e.pos); camera_.shake(e.fighter == me_ ? .3f : .12f); }
      break;
    case EventKind::RageOver: if (shown) effects_.calm(e.pos); break;
    case EventKind::Reload: if (shown) effects_.shells(e.pos, e.dir, muzzleOf(e.fighter).y, def.abilities[Attack].shells - fighters[size_t(e.fighter)].shells); break;
    case EventKind::Executed:
      if (!valid(e.other)) break;
      hud_.word(ground(e.pos, content_.looks[size_t(fighters[size_t(e.other)].def)].height + 1.1f), "Executed");
      camera_.shake(.5f);
      break;
    case EventKind::DashEnd:
      if (def.abilities[Dash].hop.window > 0) v.landed = .25f;
      if (shown) effects_.dashEnd(e.pos, e.dir);
      break;
    case EventKind::Detonated: {
      if (!inView(e.pos) && e.fighter != me_) break;
      const Effect& effect = def.abilities[e.slot].effects.front();
      const float near = std::max(0.f, 1 - glm::distance(e.pos, fighters[me_].pos) / 12);
      if (effect.blind > 0) { effects_.flash(e.pos); camera_.shake(.2f * near); }
      else if (effect.burn > 0) { effects_.ignite(e.pos, e.amount); camera_.shake(.15f * near); }
      else { effects_.explosion(e.pos, e.amount); camera_.shake(.75f * near); }
      break;
    }
    case EventKind::Death:
      v.dead = std::max(v.dead, 0.f); v.castSlot = -1; v.hitAnim = 0;     // online the body may have fallen already
      effects_.death(e.pos, styleFor("", EffectKind::AreaBurst, def.color));
      camera_.shake(.6f);
      break;
    case EventKind::Respawn: {
      HealthView fresh;
      int castKey = v.castKey, hitKey = v.hitKey;
      v = {};
      v.castKey = castKey; v.hitKey = hitKey; v.health = fresh; v.appear = 0;
      v.seen = shown;
      v.before = v.pos = e.pos;
      v.facingBefore = v.facing = fighters[size_t(e.fighter)].facing;
      if (shown) effects_.respawn(e.pos, styleFor("", EffectKind::AreaBurst, teamColor(fighters[size_t(e.fighter)].team)));
      break;
    }
    default: break;
  }
}

void Game::animate(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  const ClipSet& clips = clipsOf(f);
  const AbilityDef& dash = world_->def(f.def).abilities[Dash];
  const bool leaping = f.castSlot == Dash && dash.hop.window > 0;
  FighterView& v = views_[index];
  auto duration = [&](int clip) { return clip >= 0 && size_t(clip) < look.info.size() ? look.info[size_t(clip)].duration : 0.f; };
  // Hit-stop holds the pose; the cast clock then catches up with the simulation, which never waits.
  v.stop = std::max(0.f, v.stop - dt);
  const float adt = v.stop > 0 ? dt * .05f : dt;
  v.hitAnim = std::max(0.f, v.hitAnim - dt);
  v.landed = std::max(0.f, v.landed - dt);
  // The legs run where the fighter goes while the body looks where it aims; past a quarter turn they run backwards.
  const float speed = glm::length(f.vel), cycle = duration(clips.run);
  if (v.cycle > 0 && cycle > 0) v.stride *= cycle / v.cycle;    // another run clip goes on with the same foot
  v.cycle = cycle;
  const bool moving = speed > .4f && f.act != Act::Dead && !f.dashing;
  float wanted = 0;
  if (moving) {
    const float away = std::remainder(angleOf(f.vel) - v.facing, 2 * kPi), edge = kPi / 2 + (v.backwards ? -.2f : .2f);
    v.backwards = std::abs(away) > edge;
    wanted = std::clamp(v.backwards ? std::remainder(away + kPi, 2 * kPi) : away, -kMostTwist, kMostTwist);
    if (cycle > 0) v.stride += (v.backwards ? -1.f : 1.f) * adt * std::clamp(speed * cycle / clips.runStride, .5f, 2.2f);
    if (cycle > 0) v.stride -= cycle * std::floor(v.stride / cycle);
    v.step += speed * dt;
    if (v.step > clips.runStride * .5f) {
      v.step = 0;
      if (v.seen > .5f) effects_.footstep(v.pos, f.vel);
      if (sounds_) sounds_->step(*world_, f.id, v.pos, v.seen > .5f);
    }
  }
  v.legs += (wanted - v.legs) * damp(16, dt);
  float rate = 1;
  if (f.act == Act::Dead) {
    v.anim.play(clips.death >= 0 ? clips.death : clips.idle, PoseDead, duration(clips.death), clips.death < 0);
    v.dead = std::max(0.f, v.dead) + dt;
  } else if (v.landed > 0 && clips.land.clip >= 0 && (leaping ? !f.dashing : f.castSlot < 0 && glm::length(f.vel) < .4f)) {
    v.anim.play(clips.land.clip, PoseLand, clips.land.duration, false);
  } else if (f.castSlot >= 0 && clips.ability[f.castSlot].clip >= 0) {
    const ClipSet::Action& action = leaping && f.hops > 0 ? clips.chain : clips.ability[f.castSlot];
    const std::vector<Effect>& list = world_->castEffects(f);
    const float target = std::max(0.f, f.castTime - (1 - alpha_) * World::kStep);
    if (v.stop <= 0) v.castShown = target - v.castShown < 2 * World::kStep ? target : std::min(target, v.castShown + dt * 3);
    v.anim.play(action.clip, PoseCast + v.castKey, action.duration, false);
    if (leaping) v.anim.setTime(std::min(.999f, v.castShown / std::max(.05f, list.front().duration)) * action.duration);
    else v.anim.setTime(strikeWarp(v.castShown, list.empty() ? 0 : list.front().at, v.castFor, action.strike, action.duration));
    rate = 0;
  } else if (f.stunned > 0 || v.hitAnim > 0) {
    v.anim.play(clips.hit, PoseHit + v.hitKey, duration(clips.hit), false);
    rate = 1.4f;
    if (f.stunned > .15f && v.anim.time() > duration(clips.hit) * .5f) rate = .05f;   // hang in the reeling pose until it wears off
  } else if (v.roar > 0 && clips.roar.clip >= 0) {
    v.anim.play(clips.roar.clip, PoseRoar, clips.roar.duration, false, kRoarSkip);
    v.roar -= adt;
  } else if (f.reload > 0 && clips.reload.clip >= 0) {
    v.anim.play(clips.reload.clip, PoseReload, clips.reload.duration, false);
    v.anim.setTime((1 - saturate((f.reload + (1 - alpha_) * World::kStep) / std::max(.05f, f.reloadFor))) * clips.reload.duration);
    rate = 0;
  } else if (moving) {
    v.anim.play(clips.run, PoseRun, cycle, true);
    v.anim.setTime(v.stride);
    rate = 0;
  } else {
    v.anim.play(clips.idle, PoseIdle, duration(clips.idle), true);
  }
  v.anim.advance(adt, rate);
  v.running += ((moving ? saturate(speed / 2.5f) : 0.f) - v.running) * damp(18, dt);
}

void Game::update(float dt, float alpha, glm::vec2 pointerNdc) {
  time_ += dt;
  alpha_ = alpha;
  hurt_ = std::max(0.f, hurt_ - dt * 2.4f);
  effects_.update(dt);
  const auto& fighters = world_->fighters();
  const bool lifted = world_->phase() == Phase::RoundOver || fighters[me_].act == Act::Dead;
  fog_ += ((lifted ? 0.f : 1.f) - fog_) * damp(5, dt);
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    FighterView& v = views_[i];
    const bool visible = lifted || f.team == fighters[me_].team || world_->canSee(fighters[me_], f);
    v.seen = std::clamp(v.seen + (visible ? dt : -dt) / .12f, 0.f, 1.f);
    v.off *= std::exp(-13.f * dt), v.offTurn *= std::exp(-13.f * dt);
    v.pos = glm::mix(v.before, f.pos, alpha) + v.off;
    v.facing = lerpAngle(v.facingBefore, f.facing, alpha) + v.offTurn;
    if (f.act != Act::Dead) v.dead = -1;
    v.vel = f.vel;
    const float speed = glm::length(f.vel);
    const glm::vec2 lean = f.act == Act::Dead ? glm::vec2(0) : f.vel / std::max(speed, 1.f) * (f.dashing ? .3f : std::min(speed, 6.f) * .016f);
    v.lean += (lean - v.lean) * damp(14, dt);
    v.jolt *= std::exp(-16.f * dt);
    v.flash = std::max(0.f, v.flash - dt * 7);
    v.pelted = std::max(0.f, v.pelted - dt * 60);
    const float rage = f.act == Act::Dead ? 0.f : f.enraged ? .8f + .12f * std::sin(time_ * 5.5f) : f.rage * f.rage * .3f;
    v.glow += (rage - v.glow) * damp(f.enraged ? 9.f : 4.f, dt);
    if (f.enraged && f.act != Act::Dead && v.seen > .5f) effects_.rage(v.pos, 1, dt);
    v.appear = std::min(1.f, v.appear + dt / kAppear);
    v.health.hold = std::max(0.f, v.health.hold - dt);
    const float ratio = f.health / std::max(1.f, world_->def(f.def).health);
    if (v.health.chip < ratio) v.health.chip = ratio;
    else if (v.health.hold <= 0) v.health.chip = std::max(ratio, v.health.chip - dt * .9f);
    animate(i, dt);
    effects_.anchor(f.id, v.pos);
    if (f.dashing && v.seen > .5f && (f.hops > 0 || f.air <= 0)) {
      effects_.dashStreak(f.id, v.pos, v.dashDir, v.dashStyle, dt);
      v.streak += dt;
      if (v.streak > .045f) { v.streak = 0; addGhost(i); }
    }
    if (f.castSlot >= 0 && f.castSlot != Dash && v.seen > .5f) {
      const AbilityDef& a = world_->def(f.def).abilities[f.castSlot];
      const EffectKind kind = a.effects.front().kind;
      const FxStyle style = styleFor(a.effects.front().fx, kind, {1, 1, 1});
      if (f.castTime < a.effects.front().at && kind != EffectKind::Lob && kind != EffectKind::SwapWeapon && !style.gun && style.stuff == FxStyle::Light)
        effects_.charge(v.pos, styleFor(a.effects.front().fx, a.effects.front().kind, world_->def(f.def).color), dt * (f.castSlot == Skill ? 1.f : .4f));
    }
  }
  for (const Projectile& p : world_->projectiles()) {
    const glm::vec3 color = world_->def(fighters[size_t(p.owner)].def).color;
    if (p.owner != me_ && !inView(p.pos)) continue;
    const FxStyle style = styleFor(p.effect.fx, EffectKind::Projectile, color);
    const glm::vec2 gun = muzzleOf(p.owner);
    if (style.gun && p.travelled < gun.x) continue;      // still inside the barrel
    effects_.projectile(p.id, shotPos(p), p.vel, p.radius, glm::mix(gun.y, 1.15f, saturate((p.travelled - gun.x) / 5.f)), style, dt);
  }
  for (const Lob& l : world_->lobs())
    if (l.owner == me_ || inView(l.pos())) effects_.thrown(l.id, lobPos(l), l.effect.burn > 0, !l.landed(), dt);
  for (const Zone& z : world_->zones())
    if (z.owner == me_ || inView(z.pos)) effects_.fire(z.pos, z.radius, saturate((z.life - z.age) / .7f), dt);
  for (const Echo& x : world_->echoes()) effects_.anchor(kEchoKey + x.id, x.pos());
  for (Ghost& g : ghosts_) g.age += dt;
  std::erase_if(ghosts_, [](const Ghost& g) { return g.age >= kGhostLife; });
  // Lean towards a living opponent, so a ranged one is rarely off screen.
  glm::vec2 lean(0);
  for (size_t i = 0; i < fighters.size(); ++i)
    if (int(i) != me_ && views_[i].seen > .5f && fighters[i].act != Act::Dead && fighters[me_].act != Act::Dead) lean = (views_[i].pos - views_[me_].pos) * .2f;
  camera_.update(dt, views_[me_].pos, lean, pointerNdc);
  hud_.update(dt, *world_, me_);
  if (sounds_) sounds_->frame(*world_, me_, views_[me_].pos, dt, [&](glm::vec2 p) { return inView(p); });
}

glm::vec2 Game::muzzleOf(int fighter) const {
  return clipsOf(world_->fighters()[size_t(fighter)]).muzzle;
}
const ClipSet& Game::clipsOf(const Fighter& f) const {
  const CharacterLook& look = content_.looks[size_t(f.def)];
  return f.swapped ? look.swapped : f.enraged ? look.raged : look.clips;
}
glm::vec2 Game::shotPos(const Projectile& p) const {
  glm::vec2 before = p.pos - p.vel * World::kStep;
  for (const ShotBefore& s : shotsBefore_) if (s.id == p.id) before = s.pos;
  return glm::mix(before, p.pos, alpha_);
}
Instance Game::fighterInstance(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  Instance i;
  i.model = look.model;
  float up = 0;
  if (f.air > 0 && !look.clips.leaps) {        // this model has no leap of its own
    const float t = 1 - (f.air + (1 - alpha_) * World::kStep) / world_->def(f.def).abilities[Dash].effects.front().duration;
    up = std::max(0.f, 2.f * t * (1 - t));
  }
  glm::mat4 m = glm::translate(glm::mat4(1), ground(v.pos + v.jolt, up));
  if (float l = glm::length(v.lean); l > 1e-3f) m = glm::rotate(m, l, glm::vec3(v.lean.y / l, 0, -v.lean.x / l));
  i.transform = glm::scale(glm::rotate(m, v.facing + v.legs + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  i.twist = -v.legs;
  v.anim.apply(i);
  if (world_->def(f.def).rage.exists()) i.glow = v.glow;
  if (const ClipSet& clips = clipsOf(f); v.running > .01f && clips.run >= 0)
    i.clipLegs = clips.run, i.timeLegs = v.stride, i.legs = v.running;
  return i;
}
void Game::addGhost(size_t index) {
  if (ghosts_.size() >= kMaxGhosts) return;
  Ghost g;
  g.instance = fighterInstance(index);
  const Fighter& f = world_->fighters()[index];
  const glm::vec3 c = styleFor("", EffectKind::Dash, world_->def(f.def).color).color;
  g.instance.tint = glm::vec4(glm::mix(c, glm::vec3(1), .5f), 1);
  g.instance.castShadow = false;
  ghosts_.push_back(g);
}

float Game::clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const {
  if (!world_->blocked(from, from + dir * range, radius)) return range;
  float lo = 0, hi = range;
  for (int i = 0; i < 10; ++i) { float mid = (lo + hi) / 2; (world_->blocked(from, from + dir * mid, radius) ? hi : lo) = mid; }
  return lo;
}
glm::vec3 Game::lobPos(const Lob& l) const {
  const float t = l.flight > 0 ? saturate((l.time - (1 - alpha_) * World::kStep) / l.flight) : 1.f, far = glm::distance(l.from, l.to);
  return ground(glm::mix(l.from, l.to, t), glm::mix(1.35f, .07f, t) + (.5f + .16f * far) * 4 * t * (1 - t));
}
void Game::echoes(FrameScene& scene) const {
  for (const Echo& x : world_->echoes()) {
    const float t = x.time - (1 - alpha_) * World::kStep;
    if (t < -kEchoWait || (x.owner != me_ && !inView(x.pos()))) continue;
    const Fighter& f = world_->fighters()[size_t(x.owner)];
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const ClipSet::Action& cut = look.raged.ability[Dash];
    const float along = saturate(t / x.duration);
    Instance i;
    i.model = look.model;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(glm::mix(x.from, x.to, along))), angleOf(safeDir(x.to - x.from, {0, 1})) + look.yaw, glm::vec3(0, 1, 0));
    i.transform = glm::scale(i.transform, glm::vec3(look.scale));
    i.clipA = cut.clip; i.timeA = std::min(.8f * along + .1f, .999f) * cut.duration;
    i.tint = glm::vec4(.42f, .17f, .13f, .62f * saturate((t + kEchoWait) / kEchoWait) * (1 - .6f * along * along));
    i.rim = glm::vec3(.34f, .10f, .05f);
    i.castShadow = false;
    scene.instances.push_back(i);
  }
}
void Game::throws(FrameScene& scene) const {
  const auto& fighters = world_->fighters();
  for (const Projectile& p : world_->projectiles()) {
    const auto model = p.effect.model.empty() ? content_.thrown.end() : content_.thrown.find(p.effect.model);
    if (model == content_.thrown.end() || (p.owner != me_ && !inView(p.pos))) continue;
    Instance i;
    i.model = model->second;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(shotPos(p), 1.05f)), angleOf(p.vel), glm::vec3(0, 1, 0));
    i.transform = glm::scale(glm::rotate(i.transform, p.travelled * 2.4f, glm::vec3(0, 0, 1)), glm::vec3(1.7f));    // turns about its own length
    i.glow = .25f; i.rim = teamColor(p.team) * .3f;
    scene.instances.push_back(i);
  }
  for (const Lob& l : world_->lobs()) {
    if (l.owner != me_ && !inView(l.pos())) continue;
    const glm::vec3 p = lobPos(l), team = teamColor(l.team);
    const float left = saturate(l.time / (l.flight + l.effect.fuse));
    const float reach = l.effect.blind > 0 ? .7f : l.effect.radius;     // a flash reaches so far that its full circle would only confuse
    scene.decals.push_back({DecalShape::Ring, l.to, 0, {reach, .06f}, glm::vec4(team, .85f), 1});
    scene.decals.push_back({DecalShape::Disc, l.to, 0, {reach, 0}, glm::vec4(team, .32f), left});
    const auto model = content_.thrown.find(l.effect.model);
    if (model == content_.thrown.end()) { scene.particles.push_back({p, .14f, glm::vec4(1.f, .9f, .7f, 1), 0, {}}); continue; }
    Instance i;
    i.model = model->second;
    const glm::vec2 dir = safeDir(l.to - l.from, {0, 1});
    const float spin = l.landed() ? 0.f : l.time * 13;
    i.transform = glm::rotate(glm::rotate(glm::translate(glm::mat4(1), p), angleOf(dir), glm::vec3(0, 1, 0)), spin + (l.landed() ? 1.5f : 0.f), glm::vec3(1, 0, 0));
    i.transform = glm::scale(i.transform, glm::vec3(1.7f));             // a little larger than life, or nobody would see it from up here
    if (l.landed() && std::fmod(l.time, .16f) < .08f) i.flash = glm::vec3(.6f, .16f, .08f);
    scene.instances.push_back(i);
  }
  for (const Zone& z : world_->zones()) {
    if (z.owner != me_ && !inView(z.pos)) continue;
    const float k = saturate((z.life - z.age) / .7f) * saturate(z.age / .15f);
    scene.decals.push_back({DecalShape::Disc, z.pos, 0, {z.radius, 0}, glm::vec4(.10f, .035f, .012f, .75f * k), 1});
    scene.decals.push_back({DecalShape::Ring, z.pos, 0, {z.radius, .06f}, glm::vec4(teamColor(z.team), .8f * k), 1});
  }
  // The sniper's laser warns whoever it points at.
  for (size_t n = 0; n < fighters.size(); ++n) {
    const Fighter& f = fighters[n];
    const FighterView& v = views_[n];
    if (!f.swapped || f.shots <= 0 || f.act == Act::Dead || v.seen <= .5f || f.castSlot == Ult || f.castSlot == Dash) continue;
    const glm::vec2 dir = int(n) == me_ ? safeDir(aim_ - v.pos, dirOf(v.facing)) : dirOf(v.facing);
    const float reach = clearDistance(v.pos, dir, world_->def(f.def).abilities[AltAttack].effects.front().range, .05f);
    scene.decals.push_back({DecalShape::Line, v.pos + dir * .8f, angleOf(dir), {std::max(.1f, reach - .8f), .035f}, glm::vec4(.70f, .13f, .09f, .7f * v.seen), 1});
  }
}
void Game::telegraphs(FrameScene& scene, const Fighter& f, const FighterView& v) const {
  if (f.castSlot < 0 || f.act == Act::Dead) return;
  const CharacterDef& def = world_->def(f.def);
  const glm::vec3 team = teamColor(f.team);
  const float strength = f.id == me_ ? .5f : 1.f, now = f.castTime - (1 - alpha_) * World::kStep;
  const glm::vec2 dir = f.castDir;
  bool leaps = false;
  for (const Effect& e : world_->castEffects(f)) {
    leaps |= e.toAim;
    if (e.at < .1f || f.castTime >= e.at || (f.castSlot == Attack && e.kind == EffectKind::Projectile)) continue;     // too quick for a warning
    const float fill = saturate(now / e.at);
    Decal d;
    d.pos = v.pos; d.angle = angleOf(dir); d.fill = fill;
    d.color = glm::vec4(team, .6f * strength * v.seen);
    switch (e.kind) {
      case EffectKind::MeleeCone: d.shape = DecalShape::Cone; d.size = {e.range, e.halfAngle}; break;
      case EffectKind::Projectile:
        d.shape = DecalShape::Line;
        for (int n = 0; n < e.count; ++n) {
          d.angle = angleOf(dir) + (e.count > 1 ? e.fan * (float(n) / float(e.count - 1) - .5f) : 0.f);
          d.size = {clearDistance(v.pos, dirOf(d.angle), e.range, e.radius) + e.radius, e.radius * 2};
          scene.decals.push_back(d);
        }
        continue;
      case EffectKind::Dash:
        if (e.toAim) continue;                          // where it comes down says more
        d.shape = DecalShape::Arrow; d.size = {e.range, def.radius * 1.6f}; break;
      case EffectKind::SwapWeapon: continue;
      case EffectKind::Lob:
        d.shape = DecalShape::Ring; d.pos = f.castPoint; d.size = {e.blind > 0 ? .7f : e.radius, .05f};
        break;
      case EffectKind::AreaBurst: {
        if (e.range > 0 || leaps) d.pos = f.castPoint;
        Decal edge = d;
        edge.shape = DecalShape::Ring; edge.size = {e.radius, .07f}; edge.fill = 1;
        edge.color = glm::vec4(team, .95f * strength * v.seen);
        scene.decals.push_back(edge);
        d.shape = DecalShape::Disc; d.size = {e.radius, 0};
        break;
      }
    }
    scene.decals.push_back(d);
  }
}

void Game::build(FrameScene& scene, glm::vec2 screen, const TextMeasure& measure, bool showHud) const {
  scene.time = time_;
  scene.camera = camera_.camera();
  scene.instances = content_.scenery;
  scene.decals = content_.scenery2d;
  const auto& fighters = world_->fighters();
  const float playerHealth = fighters[me_].health / std::max(1.f, world_->def(fighters[me_].def).health);
  const float low = playerHealth > 0 && playerHealth < .28f ? .14f + .06f * std::sin(time_ * 5) : 0.f;
  // Late sun from the left through leaves, blue sky in the shade, fires doing the rest.
  scene.env.sunDir = {.62f, -.80f, .30f};
  scene.env.sunColor = glm::vec3(7.6f, 5.8f, 3.7f);
  scene.env.iblIntensity = .6f;
  scene.env.skyTint = {.93f, .97f, 1.03f};
  scene.env.canopy = .8f;
  scene.env.stage = content_.arena.half;
  scene.env.fogDensity = .006f; scene.env.fogColor = {.045f, .06f, .095f};
  scene.vision = {views_[me_].pos, fog_};
  for (const Wall& w : content_.arena.walls) scene.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall()});
  scene.env.hurt = std::max(hurt_ * .3f, low);
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    const FighterView& v = views_[i];
    const glm::vec3 team = teamColor(f.team);
    Instance body = fighterInstance(i);
    body.rim = glm::vec3(.05f) + team * .12f;
    body.flash = glm::vec3(1.f, .93f, .85f) * (v.flash * v.flash * .22f);
    if (f.slowed > 0) body.tint = {.62f, .82f, 1.1f, 1};
    if (f.invulnerable > 0) body.rim = glm::vec3(.22f) + team * .2f;
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const float fall = look.clips.death >= 0 ? std::clamp(look.info[size_t(look.clips.death)].duration, .6f, 1.2f) : .15f;
    if (f.act == Act::Dead) body.dissolve = saturate((v.dead - fall) / kDissolve);
    else body.dissolve = 1 - v.appear;
    if (v.seen < 1) { body.tint.a = v.seen; body.castShadow = false; }
    if (v.seen <= 0) continue;
    if (body.dissolve < 1) scene.instances.push_back(body);
    if (f.act == Act::Dead) continue;
    const float r = world_->def(f.def).radius;
    scene.occluders.push_back({v.pos, glm::vec2(r * .75f), 0, 1.7f, true, false});   // soft shadows from fires and spells
    scene.decals.push_back({DecalShape::Disc, v.pos, 0, {r * 1.45f, 0}, glm::vec4(team * .6f, .26f * v.seen), 1});
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f, .075f}, glm::vec4(team, .9f * v.seen), 1});
    if (int(i) == me_) {
      const glm::vec2 to = aim_ - v.pos, dir = safeDir(to, dirOf(v.facing));
      const float reach = std::min(glm::length(to), 3.2f);
      scene.decals.push_back({DecalShape::Cone, v.pos + dir * (r * 1.5f + .52f), angleOf(-dir), {.4f, .62f}, glm::vec4(team, .85f), 1});
      if (reach > 1.5f) scene.decals.push_back({DecalShape::Line, v.pos + dir * 1.2f, angleOf(dir), {reach - 1.2f, .05f}, glm::vec4(team, .3f), 1});
      scene.decals.push_back({DecalShape::Ring, aim_, 0, {.2f, .035f}, glm::vec4(.75f, .76f, .76f, .55f), 1});
      if (const AbilityDef& leap = world_->def(f.def).abilities[Dash]; f.air > 0 && leap.hop.window > 0) {
        // A circle closes on the feet: press again when it turns green.
        const float left = std::max(0.f, f.air + (1 - alpha_) * World::kStep), t = left / leap.effects.front().duration;
        const glm::vec3 c = f.hopMissed ? glm::vec3(.55f, .16f, .1f) : left <= leap.hop.window ? glm::vec3(.32f, .75f, .34f) : glm::vec3(.62f, .64f, .66f);
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f + 1.5f * t, .06f}, glm::vec4(c, f.hopMissed ? .5f : .9f), 1});
      }
    }
    telegraphs(scene, f, v);
  }
  throws(scene);
  echoes(scene);
  for (const Ghost& g : ghosts_) {
    if (g.age < .045f) continue;          // still inside its owner
    Instance i = g.instance;
    i.tint.a = .34f * (1 - g.age / kGhostLife);
    scene.instances.push_back(i);
  }
  effects_.emit(scene);
  if (const Fighter& me = fighters[me_]; me.blinded > 0 && me.act != Act::Dead) {
    UiRect glare; glare.pos = {0, 0}; glare.size = screen; glare.color = {.93f, .94f, .95f, saturate(me.blinded / .95f)};
    scene.rects.push_back(glare);
  }
  if (!showHud) return;
  std::vector<glm::vec2> placed;
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    glm::vec2 at;
    if (f.act == Act::Dead || views_[i].seen < .5f || !camera_.project(ground(views_[i].pos, content_.looks[size_t(f.def)].height + .6f), screen, at)) continue;
    const glm::vec2 room = Hud::barRoom(screen);          // bars of fighters standing together stack instead of covering each other
    for (size_t pass = 0; pass < placed.size(); ++pass)
      for (glm::vec2 other : placed) if (std::abs(at.x - other.x) < room.x && std::abs(at.y - other.y) < room.y) at.y = other.y - room.y;
    placed.push_back(at);
    const CharacterDef& def = world_->def(f.def);
    hud_.bar(scene, at, screen, f.team == fighters[size_t(me_)].team, def, f, views_[i].health, f.stunned > 0 ? "Stunned" : f.blinded > .3f ? "Blinded" : nullptr);
  }
  hud_.draw(scene, camera_, screen, measure, *world_, me_, mode_, content_.looks[size_t(fighters[me_].def)]);
}

void Game::logEvent(const Event& e) const {
  const double t = double(steps_) * World::kStep;
  auto name = [&](int id) { return id >= 0 ? world_->def(world_->fighters()[size_t(id)].def).name.c_str() : "nobody"; };
  switch (e.kind) {
    case EventKind::CastStart: std::printf("%.2f cast %s %s\n", t, name(e.fighter), world_->def(world_->fighters()[size_t(e.fighter)].def).abilities[e.slot].name.c_str()); break;
    case EventKind::Hit: std::printf("%.2f hit %s -> %s %.0f (%.0f left)\n", t, name(e.fighter), name(e.other), double(e.amount), double(world_->fighters()[size_t(e.other)].health)); break;
    case EventKind::DashStart: std::printf("%.2f dash %s, %.0f chained\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::HopMissed: std::printf("%.2f pressed too early %s\n", t, name(e.fighter)); break;
    case EventKind::Detonated: std::printf("%.2f went off %s %s\n", t, name(e.fighter), e.fx.c_str()); break;
    case EventKind::Blinded: std::printf("%.2f blinded %s for %.2f s\n", t, name(e.other), double(e.amount)); break;
    case EventKind::WeaponSwap: std::printf("%.2f swap %s, %.0f shots\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::RageFull: std::printf("%.2f full rage %s\n", t, name(e.fighter)); break;
    case EventKind::RageOver: std::printf("%.2f calm again %s\n", t, name(e.fighter)); break;
    case EventKind::Reload: std::printf("%.2f reload %s, %.2f s\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::EchoStart: std::printf("%.2f shadow of %s\n", t, name(e.fighter)); break;
    case EventKind::Purged: std::printf("%.2f shrugged off %s %.0f\n", t, name(e.fighter), double(e.amount)); break;
    case EventKind::Executed: std::printf("%.2f executed %s\n", t, name(e.other)); break;
    case EventKind::Death: std::printf("%.2f death %s by %s\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Respawn: std::printf("%.2f respawn %s\n", t, name(e.fighter)); break;
    case EventKind::RoundStart: std::printf("%.2f round start\n", t); break;
    case EventKind::RoundWon: std::printf("%.2f round won by %s, score %d:%d\n", t, name(e.fighter), world_->score(0), world_->score(1)); break;
    default: return;
  }
  std::fflush(stdout);
}
}
