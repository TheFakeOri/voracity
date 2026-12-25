#include "game.h"
#include <cstdio>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include "input.h"
#include "mathx.h"
#include "platform.h"
namespace vor {
namespace {
constexpr float kDissolve = 0.65f, kAppear = 0.4f, kGhostLife = 0.26f;
constexpr size_t kMaxGhosts = 8;
enum Pose { PoseIdle = 1, PoseRun, PoseDead, PoseHit = 1000, PoseCast = 100000 };
}

Game::Game(Content& content, bool versusBot, uint32_t seed, bool log) : content_(content), versusBot_(versusBot), log_(log), seed_(seed) { newMatch(); }
glm::vec3 Game::teamColor(int team) const { return team == 0 ? glm::vec3(.16f, .62f, 1.f) : glm::vec3(1.f, .2f, .13f); }

void Game::newMatch() {
  for (int i : {character_, opponent_}) if (std::string problem; !content_.prepare(i, problem)) logLine(problem);
  world_ = std::make_unique<World>(content_.arena, content_.defs, seed_ + uint32_t(matches_++));
  world_->addFighter(character_, 0, Brain::Human, content_.arena.spawns[0]);
  world_->addFighter(opponent_, 1, versusBot_ ? Brain::Bot : Brain::Dummy, content_.arena.spawns[1]);
  views_.assign(world_->fighters().size(), {});
  for (size_t i = 0; i < views_.size(); ++i) {
    const Fighter& f = world_->fighters()[i];
    FighterView& v = views_[i];
    v.before = v.pos = f.pos;
    v.facingBefore = v.facing = f.facing;
    v.appear = 0;
    if (const Kit* k = kit(i)) { v.actor.reset(k, v.facing); v.actor.begin(k->enter, v.facing); }
  }
  props_.clear(); shots_.clear(); noises_.clear(); action_ = 0; reachFor_ = -1;
  hears_ = hearing_ = 0; echo_ = 1e3f;
  shotsBefore_.clear(); ghosts_.clear();
  effects_.reset(content_.arena);
  camera_.setBounds(content_.arena.half);
  camera_.snap(views_[kPlayer].pos);
  hud_.reset();
  hurt_ = 0;
  for (float& l : latched_) l = 0;
  if (log_) std::printf("%.2f match %s against %s (%s)\n", double(steps_) * World::kStep, content_.defs[size_t(character_)].name.c_str(),
                        content_.defs[size_t(opponent_)].name.c_str(), versusBot_ ? "bot" : "dummy");
}
void Game::choose(int character, int opponent) {
  if (!patient_ && !(content_.ready(character) && content_.ready(opponent))) {
    nextCharacter_ = character; nextOpponent_ = opponent;
    content_.begin({character, opponent});
    return;
  }
  nextCharacter_ = nextOpponent_ = -1;
  character_ = character; opponent_ = opponent;
  newMatch();
}
void Game::setCharacter(int index) {
  if (index < 0 || index >= int(content_.defs.size()) || index == character_ || nextCharacter_ >= 0) return;
  const int count = int(content_.defs.size());         // the first two fight each other, the others the next in line
  choose(index, index < 2 ? (index + 1) % std::min(2, count) : index + 1 < count ? index + 1 : std::min(2, count - 1));
}
void Game::setOpponent(int index) {
  if (index >= 0 && index < int(content_.defs.size()) && index != opponent_ && nextCharacter_ < 0) choose(character_, index);
}
void Game::setVersusBot(bool on) { if (on != versusBot_) { versusBot_ = on; newMatch(); } }

void Game::collectInput(const InputLayer& in, glm::vec2 pointerNdc) {
  glm::vec2 m(0);
  if (in.keyDown(GLFW_KEY_W) || in.keyDown(GLFW_KEY_UP)) m.y -= 1;
  if (in.keyDown(GLFW_KEY_S) || in.keyDown(GLFW_KEY_DOWN)) m.y += 1;
  if (in.keyDown(GLFW_KEY_A) || in.keyDown(GLFW_KEY_LEFT)) m.x -= 1;
  if (in.keyDown(GLFW_KEY_D) || in.keyDown(GLFW_KEY_RIGHT)) m.x += 1;
  input_.move = m == glm::vec2(0) ? m : glm::normalize(m);
  aim_ = input_.aim = camera_.groundPoint(pointerNdc);
  auto slot = [&](int s, bool held, bool pressed) { if (pressed) latched_[s] = s == Attack ? World::kStep : .25f; input_.hold[s] = held; };
  slot(Attack, in.buttonDown(GLFW_MOUSE_BUTTON_LEFT), in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT));
  slot(Skill, in.buttonDown(GLFW_MOUSE_BUTTON_RIGHT) || in.keyDown(GLFW_KEY_Q), in.buttonPressed(GLFW_MOUSE_BUTTON_RIGHT) || in.keyPressed(GLFW_KEY_Q));
  slot(Dash, in.keyDown(GLFW_KEY_SPACE) || in.keyDown(GLFW_KEY_LEFT_SHIFT) || in.keyDown(GLFW_KEY_RIGHT_SHIFT),
       in.keyPressed(GLFW_KEY_SPACE) || in.keyPressed(GLFW_KEY_LEFT_SHIFT) || in.keyPressed(GLFW_KEY_RIGHT_SHIFT));
  useKit(in);
}

// Weapons and the moves for show. The simulation only learns which weapon is in the hand and who the fighter has become.
void Game::useKit(const InputLayer& in) {
  const Kit* k = kit(kPlayer);
  if (!k) return;
  FighterView& v = views_[kPlayer];
  const Fighter& f = world_->fighters()[kPlayer];
  if (const int n = int(k->actions.size()); n > 0) {
    const auto group = [&](int i) -> const std::string& { return k->actions[size_t(i)].group; };
    int turn = int(in.keyPressed(GLFW_KEY_X)) - int(in.keyPressed(GLFW_KEY_Z)) - int(std::lround(in.wheelSteps()));
    for (; turn != 0; turn += turn > 0 ? -1 : 1) {
      const std::string& mine = group(action_);
      do action_ = (action_ + (turn > 0 ? 1 : n - 1)) % n; while (group(action_) != mine);
    }
    if (in.keyPressed(GLFW_KEY_C)) {                // the first action of the next group
      const std::string& mine = group(action_);
      for (int i = 1; i < n && group(action_) == mine; ++i) if (group((action_ + i) % n) != mine) action_ = (action_ + i) % n;
      while (action_ > 0 && group(action_ - 1) == group(action_)) --action_;
    }
  }
  if (in.keyPressed(GLFW_KEY_E)) wanted_ = steps_ + 24;    // a press that comes a little early still counts
  if (in.keyPressed(GLFW_KEY_F) && k->weapons.size() > 1) reachFor_ = ((reachFor_ >= 0 ? reachFor_ : f.weapon) + 1) % int(k->weapons.size());
  if (f.act == Act::Dead || reachFor_ == f.weapon || reachFor_ >= int(k->weapons.size())) reachFor_ = -1;
  if (f.act == Act::Dead || f.castSlot >= 0) return;
  if (reachFor_ >= 0 && !(v.actor.busy() && v.actor.nextWeapon() == reachFor_)) v.actor.swapTo(reachFor_);
  if (v.actor.busy() && !v.actor.doing(k->enter)) return;
  if (steps_ < wanted_ && size_t(action_) < k->actions.size()) { v.actor.begin(k->actions[size_t(action_)], aimOf(kPlayer)); wanted_ = 0; }
  if (in.keyPressed(GLFW_KEY_G) && size_t(f.weapon) < k->weapons.size()) v.actor.begin(k->weapons[size_t(f.weapon)].reload, aimOf(kPlayer), 1, k->weapons[size_t(f.weapon)].ownReload);
}
const Move* Game::moveOf(size_t index, int slot) const {
  const Kit* k = kit(index);
  if (!k || slot < 0) return nullptr;
  const Fighter& f = world_->fighters()[index];
  if (slot == Attack && size_t(f.weapon) < k->weapons.size()) return &k->weapons[size_t(f.weapon)].fire;
  return k->ability(world_->ability(f, slot).id);
}
float Game::aimOf(size_t index) const {
  const auto& fighters = world_->fighters();
  const Fighter& f = fighters[index];
  if (f.castSlot >= 0) return angleOf(f.castDir);
  if (index == size_t(kPlayer)) return angleOf(safeDir(aim_ - views_[index].pos, dirOf(f.facing)));
  if (f.brain == Brain::Bot && fighters[kPlayer].act != Act::Dead && world_->canSee(f, fighters[kPlayer])) return angleOf(safeDir(views_[kPlayer].pos - views_[index].pos, dirOf(f.facing)));
  return views_[index].facing;
}

void Game::step() {
  for (size_t i = 0; i < views_.size(); ++i) {
    views_[i].before = world_->fighters()[i].pos;
    views_[i].facingBefore = world_->fighters()[i].facing;
  }
  shotsBefore_.clear();
  for (const Projectile& p : world_->projectiles()) shotsBefore_.push_back({p.id, p.pos});
  Input in = input_;
  for (int s = 0; s < SlotCount; ++s) { in.hold[s] = in.hold[s] || latched_[s] > 0; latched_[s] = std::max(0.f, latched_[s] - World::kStep); }
  if (reachFor_ >= 0) in.hold[Attack] = false;   // holding fire doesn't keep the old weapon in the hands
  world_->step(in);
  ++steps_;
  for (const Event& e : world_->events()) { if (log_) logEvent(e); handle(e); }
}

FxStyle Game::eventStyle(const Event& e) const {
  if (e.fighter < 0) return {};
  const CharacterDef& def = world_->def(world_->fighters()[size_t(e.fighter)].def);
  EffectKind kind = EffectKind::MeleeCone;
  for (const AbilityDef& a : def.abilities) for (const Effect& f : a.effects) if (f.fx == e.fx) kind = f.kind;
  for (const AbilityDef& a : def.loadout) for (const Effect& f : a.effects) if (f.fx == e.fx) kind = f.kind;
  return styleFor(e.fx, kind, def.color);
}

bool Game::inView(glm::vec2 pos) const { return fog_ < .5f || world_->clearSight(world_->fighters()[kPlayer].pos, pos); }

void Game::handle(const Event& e) {
  const auto& fighters = world_->fighters();
  auto valid = [&](int id) { return id >= 0 && size_t(id) < fighters.size(); };
  if (e.kind == EventKind::RoundWon) {
    hud_.roundWon(int(e.amount), fighters[kPlayer].team);
    for (size_t i = 0; i < fighters.size(); ++i)
      if (const Kit* k = kit(i); k && fighters[i].act != Act::Dead && fighters[i].team == int(e.amount)) views_[i].actor.begin(k->win, views_[i].actor.facing());
    return;
  }
  if (e.kind == EventKind::RoundStart) { hud_.roundStarted(); return; }
  if (!valid(e.fighter)) return;
  FighterView& v = views_[size_t(e.fighter)];
  const CharacterDef& def = world_->def(fighters[size_t(e.fighter)].def);
  FxStyle style = eventStyle(e);
  const bool shown = e.fighter == kPlayer || inView(e.pos);   // what happens in the fog of war stays there
  if (e.kind == EventKind::EffectFired || e.kind == EventKind::DashStart || e.kind == EventKind::Death) noise(e.fighter, e.pos, e.kind == EventKind::DashStart ? .8f : 1.f);
  switch (e.kind) {
    case EventKind::CastStart: {
      const AbilityDef& a = world_->ability(fighters[size_t(e.fighter)], e.slot);
      if (e.fighter == kPlayer) latched_[e.slot] = 0;
      v.castSlot = e.slot; v.castShown = 0; v.fired = 0; ++v.castKey;
      v.castFor = a.castTime + a.recover;
      for (const Effect& f : a.effects) v.castFor = std::max(v.castFor, f.at + (f.kind == EffectKind::Dash ? f.duration : 0));
      v.target = fighters[size_t(e.fighter)].castPoint;
      if (e.slot != Dash) v.engaged = 1.4f;
      if (const Move* m = moveOf(size_t(e.fighter), e.slot)) {
        const float at = a.effects.empty() ? 0 : a.effects.front().at;
        const Kit& k = *kit(size_t(e.fighter));
        const int weapon = fighters[size_t(e.fighter)].weapon;
        const float pace = m->fit ? m->length / std::max(.05f, v.castFor) : m->strike <= 0 ? 1.f : at < .02f ? 0.f : m->strike / at;
        v.actor.begin(*m, angleOf(e.dir), pace, e.slot == Attack && size_t(weapon) < k.weapons.size() ? k.weapons[size_t(weapon)].ownFire : ClipRef{}, true);
      }
      break;
    }
    case EventKind::EffectFired: {
      // Which effect of the ability this is: the next one in order that carries the same fx id.
      const std::vector<Effect>& list = world_->ability(fighters[size_t(e.fighter)], std::max(0, e.slot)).effects;
      const Effect* effect = nullptr;
      for (size_t i = size_t(v.fired); i < list.size() && !effect; ++i)
        if (list[i].kind != EffectKind::Dash && list[i].fx == e.fx) { effect = &list[i]; v.fired = int(i) + 1; }
      if (!effect || !shown) break;
      if (effect->kind == EffectKind::MeleeCone) effects_.slash(e.fighter, e.pos, e.dir, e.amount, effect->halfAngle, style);
      else if (effect->kind == EffectKind::Projectile) effects_.muzzle(e.pos, e.dir, style);
      else {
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
      t.flash = 1; t.jolt = e.dir * (.1f + .16f * heavy); t.health.hold = .45f;
      noise(e.other, e.pos, .7f + .5f * heavy);
      t.stop = .045f + .05f * heavy; v.stop = .03f + .04f * heavy;
      if (fighters[size_t(e.other)].castSlot < 0) {
        t.hitAnim = .28f; ++t.hitKey;
        if (const Kit* k = kit(size_t(e.other)); k && !t.actor.busy()) t.actor.begin(k->hit, t.actor.facing());
      }
      hud_.damage(ground(e.pos, content_.looks[size_t(fighters[size_t(e.other)].def)].height + .6f), e.amount, e.other == kPlayer,
                  fighters[size_t(e.other)].pos.x < fighters[size_t(e.fighter)].pos.x ? -1.f : 1.f);   // on the side away from the attacker
      if (e.amount >= 13) camera_.shake(.22f + .4f * heavy);
      if (e.other == kPlayer) { hurt_ = std::min(1.f, hurt_ + .35f + .5f * heavy); camera_.shake(.18f); }
      break;
    }
    case EventKind::WallHit: noise(-1, e.pos, .6f); if (inView(e.pos)) effects_.wallHit(e.pos, e.dir, style); break;
    case EventKind::DashStart:
      v.dashDir = e.dir; v.dashStyle = style; v.streak = 0;
      if (shown) effects_.dashStart(e.pos, e.dir, style);
      break;
    case EventKind::DashEnd: if (shown) effects_.dashEnd(e.pos, e.dir); break;
    case EventKind::Death:
      v.dead = 0; v.castSlot = -1; v.hitAnim = 0;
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
      if (const Kit* k = kit(size_t(e.fighter))) { v.actor.reset(k, v.facing); v.actor.begin(k->enter, v.facing); }
      if (shown) effects_.respawn(e.pos, styleFor("", EffectKind::AreaBurst, teamColor(fighters[size_t(e.fighter)].team)));
      break;
    }
    default: break;
  }
}

void Game::animate(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  const ClipSet& clips = look.clips;
  FighterView& v = views_[index];
  auto duration = [&](int clip) { return clip >= 0 && size_t(clip) < look.info.size() ? look.info[size_t(clip)].duration : 0.f; };
  // Hit-stop holds the pose; the cast clock then catches up with the simulation, which never waits.
  v.stop = std::max(0.f, v.stop - dt);
  const float adt = v.stop > 0 ? dt * .05f : dt;
  v.hitAnim = std::max(0.f, v.hitAnim - dt);
  float rate = 1;
  if (f.act == Act::Dead) {
    v.anim.play(clips.death >= 0 ? clips.death : clips.idle, PoseDead, duration(clips.death), clips.death < 0);
    v.dead = std::max(0.f, v.dead) + dt;
  } else if (f.castSlot >= 0 && clips.ability[f.castSlot].clip >= 0) {
    const ClipSet::Action& action = clips.ability[f.castSlot];
    const std::vector<Effect>& list = world_->ability(f, f.castSlot).effects;
    const float target = std::max(0.f, f.castTime - (1 - alpha_) * World::kStep);
    if (v.stop <= 0) v.castShown = target - v.castShown < 2 * World::kStep ? target : std::min(target, v.castShown + dt * 3);
    v.anim.play(action.clip, PoseCast + v.castKey, action.duration, false);
    v.anim.setTime(strikeWarp(v.castShown, list.empty() ? 0 : list.front().at, v.castFor, action.strike, action.duration));
    rate = 0;
  } else if (f.stunned > 0 || v.hitAnim > 0) {
    v.anim.play(clips.hit, PoseHit + v.hitKey, duration(clips.hit), false);
    rate = 1.4f;
    if (f.stunned > .15f && v.anim.time() > duration(clips.hit) * .5f) rate = .05f;   // hang in the reeling pose until it wears off
  } else if (glm::length(f.vel) > .4f) {
    const float d = duration(clips.run);
    v.anim.play(clips.run, PoseRun, d, true);
    rate = d > 0 ? std::clamp(glm::length(f.vel) * d / clips.runStride, .5f, 2.2f) : 1.f;
    v.step += glm::length(f.vel) * dt;
    if (v.step > clips.runStride * .5f) { v.step = 0; noise(f.id, v.pos, .55f); if (v.seen > .5f) effects_.footstep(v.pos, f.vel); }
  } else {
    v.anim.play(clips.idle, PoseIdle, duration(clips.idle), true);
  }
  v.anim.advance(adt, rate);
}

// The same for characters with a kit, whose body the actor moves.
void Game::animateActor(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  const Kit& k = *kit(index);
  FighterView& v = views_[index];
  v.stop = std::max(0.f, v.stop - dt);
  v.engaged = std::max(0.f, v.engaged - dt);
  if (f.act == Act::Dead) { v.actor.hold(k.death, false); v.dead = std::max(0.f, v.dead) + dt; }
  else if (f.stunned > 0) v.actor.hold(k.stunned.length > 0 ? k.stunned : k.hit, true);
  else if (v.actor.doing(k.stunned)) v.actor.cancel();
  const float speed = glm::length(f.vel), stride = k.stances.front().stride[0];
  if (speed > .4f && f.act != Act::Dead) {
    v.step += speed * dt;
    if (v.step > stride * .5f) { v.step = 0; noise(f.id, v.pos, .55f); if (v.seen > .5f) effects_.footstep(v.pos, f.vel); }
  }
  cues_.clear();
  v.actor.update({f.act == Act::Dead ? glm::vec2(0) : f.vel, aimOf(index), k.watch || v.engaged > 0 || f.brain == Brain::Bot}, f.weapon, v.stop > 0 ? dt * .05f : dt, cues_);
  for (const Actor::Cue& c : cues_) perform(index, c);
}

void Game::perform(size_t index, const Actor::Cue& c) {
  FighterView& v = views_[index];
  const Fighter& f = world_->fighters()[index];
  const Kit& k = *kit(index);
  const glm::vec2 dir = dirOf(v.actor.facing());
  const auto handAt = [&](int node) {
    glm::mat4 at;
    return content_.renderer && content_.renderer->nodeTransform(fighterInstance(index), node, at) ? glm::vec3(at[3]) : ground(v.pos + dir * .4f, 1.2f);
  };
  switch (c.kind) {
    case Actor::Cue::SpawnProp: {
      const Spawn& s = c.move->spawns[size_t(c.index)];
      if (s.prop < 0) break;
      const float room = k.props[size_t(s.prop)].radius;
      glm::vec2 at = v.pos + dir * clearDistance(v.pos, dir, s.ahead, std::min(room, .5f)) + glm::vec2(dir.y, -dir.x) * s.side;
      float yaw = v.actor.facing() + s.yaw;
      if (s.atAim) {
        const glm::vec2 to = aim_ - v.pos, along = safeDir(to, dir);
        at = f.castSlot >= 0 ? v.target : v.pos + along * clearDistance(v.pos, along, std::clamp(glm::length(to), 1.f, 8.f), .2f);
      }
      if (s.inHand) { const glm::vec3 hand = handAt(k.handNode); at = {hand.x, hand.z}; }
      if (s.grid > 0) { at = glm::round(at / (s.grid * .5f)) * (s.grid * .5f); yaw = std::round(yaw / (kPi / 2)) * (kPi / 2); }
      props_.spawn(k, s.prop, f.id, glm::clamp(at, -content_.arena.half, content_.arena.half), yaw);
      break;
    }
    case Actor::Cue::ThrowLob: {
      const Lob& l = c.move->lobs[size_t(c.index)];
      const glm::vec2 to = aim_ - v.pos, along = safeDir(to, dir);
      const glm::vec2 at = f.castSlot >= 0 ? v.target : v.pos + along * clearDistance(v.pos, along, std::clamp(glm::length(to), 1.f, 8.f), .2f);
      props_.lob(k, l, f.id, handAt(l.node), ground(at, .08f));
      break;
    }
    case Actor::Cue::Glow: if (v.seen > .5f) effects_.aura(v.pos, c.move->glow); break;
    case Actor::Cue::Prompt: props_.prompt(k, c.move->prompts[size_t(c.index)], f.id); break;
    case Actor::Cue::Grab: {
      const ModelId found = props_.grab(v.pos + dir * .5f, 1.8f);
      if (found < 0) break;
      effects_.aura(v.pos, {1.4f, 1.1f, .6f});
      for (size_t i = 0; i < k.weapons.size(); ++i) if (k.weapons[i].model == found) world_->setWeapon(f.id, int(i));
      break;
    }
    case Actor::Cue::Hear:
      if (index != size_t(kPlayer)) break;
      hears_ = hears_ > 0 ? 0 : c.move->hears;
      echo_ = 0;
      break;
    case Actor::Cue::SwapWeapon: world_->setWeapon(f.id, c.index); break;
    case Actor::Cue::Become: {
      const float facing = v.actor.facing();
      if (!world_->changeForm(f.id, content_.find(c.move->becomes))) break;
      const Kit* now = kit(index);
      v.actor.reset(now, facing);
      if (now) v.actor.begin(now->arrive, facing);
      if (index == size_t(kPlayer)) hears_ = 0;
      v.facing = v.facingBefore = facing;
      if (index == size_t(kPlayer)) { action_ = 0; reachFor_ = -1; }
      break;
    }
  }
}

void Game::update(float dt, float alpha, glm::vec2 pointerNdc) {
  if (nextCharacter_ >= 0 && content_.proceed(std::max(.006f, dt * .5f))) {     // the files are in; what little is left happens at once
    for (int i : {nextCharacter_, nextOpponent_}) if (std::string problem; !content_.prepare(i, problem)) logLine(problem);
    if (content_.ready(nextCharacter_) && content_.ready(nextOpponent_)) choose(nextCharacter_, nextOpponent_);
    nextCharacter_ = nextOpponent_ = -1;
  }
  time_ += dt;
  alpha_ = alpha;
  hurt_ = std::max(0.f, hurt_ - dt * 2.4f);
  effects_.update(dt);
  const auto& fighters = world_->fighters();
  const bool lifted = world_->phase() == Phase::RoundOver || fighters[kPlayer].act == Act::Dead;
  fog_ += ((lifted ? 0.f : 1.f) - fog_) * damp(5, dt);
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    FighterView& v = views_[i];
    const bool visible = lifted || f.team == fighters[kPlayer].team || world_->canSee(fighters[kPlayer], f);
    v.seen = std::clamp(v.seen + (visible ? dt : -dt) / .12f, 0.f, 1.f);
    v.pos = glm::mix(v.before, f.pos, alpha);
    v.facing = lerpAngle(v.facingBefore, f.facing, alpha);
    v.vel = f.vel;
    const float speed = glm::length(f.vel);
    const glm::vec2 lean = f.act == Act::Dead ? glm::vec2(0) : f.vel / std::max(speed, 1.f) * (f.dashing ? .3f : std::min(speed, 6.f) * .016f);
    v.lean += (lean - v.lean) * damp(14, dt);
    v.jolt *= std::exp(-16.f * dt);
    v.flash = std::max(0.f, v.flash - dt * 7);
    v.appear = std::min(1.f, v.appear + dt / kAppear);
    v.health.hold = std::max(0.f, v.health.hold - dt);
    const float ratio = f.health / std::max(1.f, world_->def(f.def).health);
    if (v.health.chip < ratio) v.health.chip = ratio;
    else if (v.health.hold <= 0) v.health.chip = std::max(ratio, v.health.chip - dt * .9f);
    if (v.actor.ready()) animateActor(i, dt);
    else animate(i, dt);
    effects_.anchor(f.id, v.pos);
    if (f.dashing && v.seen > .5f) {
      effects_.dashStreak(f.id, v.pos, v.dashDir, v.dashStyle, dt);
      v.streak += dt;
      if (v.streak > .045f) { v.streak = 0; addGhost(i); }
    }
    if (f.castSlot >= 0 && f.castSlot != Dash && v.seen > .5f) {
      const AbilityDef& a = world_->ability(f, f.castSlot);
      if (!a.effects.empty() && f.castTime < a.effects.front().at)
        effects_.charge(v.pos, styleFor(a.effects.front().fx, a.effects.front().kind, world_->def(f.def).color), dt * (f.castSlot == Skill ? 1.f : .4f));
    }
  }
  props_.update(dt, *world_, effects_);
  shine(dt);
  hears_ = fighters[kPlayer].act == Act::Dead ? 0 : std::max(0.f, hears_ - dt);
  hearing_ = approach(hearing_, hears_ > 0 ? 1.f : 0.f, dt / .45f);
  echo_ += dt;
  if (hears_ > 0 && echo_ > 3.2f) echo_ = 0;
  for (Noise& n : noises_) n.age += dt;
  std::erase_if(noises_, [](const Noise& n) { return n.age >= n.life; });
  shots_.clear();
  for (const Projectile& p : world_->projectiles()) {
    glm::vec2 before = p.pos - p.vel * World::kStep;
    for (const ShotBefore& s : shotsBefore_) if (s.id == p.id) before = s.pos;
    const glm::vec3 color = world_->def(fighters[size_t(p.owner)].def).color;
    if (p.owner != kPlayer && !inView(p.pos)) continue;
    const glm::vec2 at = glm::mix(before, p.pos, alpha);
    const Move* m = moveOf(size_t(p.owner), p.slot);
    const bool model = m && m->shot >= 0;
    effects_.projectile(p.id, at, p.vel, p.radius, styleFor(p.effect.fx, EffectKind::Projectile, color), dt, model);
    if (!model) continue;
    Instance i;
    i.model = m->shot;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(at, 1.f)), angleOf(p.vel) + m->shotSpin * p.travelled, glm::vec3(0, 1, 0));
    i.transform = glm::scale(i.transform, glm::vec3(m->shotScale));
    shots_.push_back(i);
  }
  for (Ghost& g : ghosts_) g.age += dt;
  std::erase_if(ghosts_, [](const Ghost& g) { return g.age >= kGhostLife; });
  // Lean towards a living opponent, so a ranged one is rarely off screen.
  glm::vec2 lean(0);
  for (size_t i = 1; i < fighters.size(); ++i)
    if (views_[i].seen > .5f && fighters[i].act != Act::Dead && fighters[kPlayer].act != Act::Dead) lean = (views_[i].pos - views_[kPlayer].pos) * .2f;
  camera_.update(dt, views_[kPlayer].pos, lean, pointerNdc);
  hud_.update(dt, *world_, kPlayer);
}

void Game::noise(int fighter, glm::vec2 pos, float loud) {
  if (fighter == kPlayer) return;
  if (noises_.size() >= 24) noises_.erase(noises_.begin());
  const float lit = fighter >= 0 ? views_[size_t(fighter)].lit : 0.f;
  noises_.push_back({pos, loud * (1 + lit * .12f), 0, .9f + .5f * loud, std::fmod(time_ * 7.31f, 40.f), lit >= 1});
}
void Game::shine(float dt) {
  const auto& fighters = world_->fighters();
  for (size_t j = 0; j < fighters.size(); ++j) {
    const Fighter& t = fighters[j];
    FighterView& v = views_[j];
    bool on = false;
    for (size_t i = 0; i < fighters.size() && !on; ++i) {
      const Kit* k = kit(i);
      if (!k || fighters[i].team == t.team || fighters[i].act == Act::Dead || !views_[i].actor.lit()) continue;
      const glm::vec2 to = v.pos - views_[i].pos;
      const float gap = glm::length(to), widen = std::asin(std::min(1.f, world_->def(t.def).radius / std::max(gap, .01f)));
      on = gap < k->beamLength && std::abs(wrapAngle(angleOf(to) - views_[i].actor.looking())) < k->beamAngle + widen && world_->clearSight(views_[i].pos, v.pos);
    }
    const float before = v.lit;
    v.lit = t.act == Act::Dead ? 0 : std::clamp(v.lit + (on ? dt : -dt * .5f), 0.f, 7.f);
    if (before < 7 && v.lit >= 7 && v.seen > .5f) effects_.aura(v.pos, {2.6f, 1.9f, .9f});
    v.breath -= dt;
    if (v.breath <= 0 && t.act != Act::Dead) { v.breath = 1.1f; noise(t.id, v.pos, .4f); }
  }
}

Instance Game::fighterInstance(size_t index) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const CharacterLook& look = content_.looks[size_t(f.def)];
  Instance i;
  i.model = look.model;
  glm::mat4 m = glm::translate(glm::mat4(1), ground(v.pos + v.jolt, v.actor.height()));
  if (float l = glm::length(v.lean); l > 1e-3f) m = glm::rotate(m, l, glm::vec3(v.lean.y / l, 0, -v.lean.x / l));
  i.transform = glm::scale(glm::rotate(m, (v.actor.ready() ? v.actor.facing() : v.facing) + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
  if (v.actor.ready()) v.actor.pose(i);
  else v.anim.apply(i);
  return i;
}
void Game::addGhost(size_t index) {
  if (ghosts_.size() >= kMaxGhosts) return;
  Ghost g;
  g.instance = fighterInstance(index);
  const Fighter& f = world_->fighters()[index];
  const glm::vec3 c = styleFor("", EffectKind::Dash, world_->def(f.def).color).color;
  g.instance.tint = glm::vec4(c * .4f, 1);
  g.instance.flash = c * .12f;
  g.instance.castShadow = false;
  ghosts_.push_back(g);
}

float Game::clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const {
  if (!world_->blocked(from, from + dir * range, radius)) return range;
  float lo = 0, hi = range;
  for (int i = 0; i < 10; ++i) { float mid = (lo + hi) / 2; (world_->blocked(from, from + dir * mid, radius) ? hi : lo) = mid; }
  return lo;
}
void Game::telegraphs(FrameScene& scene, const Fighter& f, const FighterView& v) const {
  if (f.castSlot < 0 || f.act == Act::Dead) return;
  const CharacterDef& def = world_->def(f.def);
  const glm::vec3 team = teamColor(f.team);
  const float strength = f.id == kPlayer ? .5f : 1.f, now = f.castTime - (1 - alpha_) * World::kStep;
  const glm::vec2 dir = f.castDir;
  for (const Effect& e : world_->ability(f, f.castSlot).effects) {
    if (e.at <= 0 || f.castTime >= e.at) continue;
    const float fill = saturate(now / e.at);
    Decal d;
    d.pos = v.pos; d.angle = angleOf(dir); d.fill = fill;
    d.color = glm::vec4(team * 1.3f, .6f * strength * v.seen);
    switch (e.kind) {
      case EffectKind::MeleeCone: d.shape = DecalShape::Cone; d.size = {e.range, e.halfAngle}; break;
      case EffectKind::Projectile: d.shape = DecalShape::Line; d.size = {clearDistance(v.pos, dir, e.range, e.radius) + e.radius, e.radius * 2}; break;
      case EffectKind::Dash: d.shape = DecalShape::Arrow; d.size = {e.range, def.radius * 1.6f}; break;
      case EffectKind::AreaBurst: {
        if (e.range > 0) d.pos = f.castPoint;
        Decal edge = d;
        edge.shape = DecalShape::Ring; edge.size = {e.radius, .07f}; edge.fill = 1;
        edge.color = glm::vec4(team * 1.8f, .95f * strength * v.seen);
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
  const float playerHealth = fighters[kPlayer].health / std::max(1.f, world_->def(fighters[kPlayer].def).health);
  const float low = playerHealth > 0 && playerHealth < .28f ? .14f + .06f * std::sin(time_ * 5) : 0.f;
  // Late sun from the left through leaves, blue sky in the shade, fires doing the rest.
  scene.env.sunDir = {.62f, -.80f, .30f};
  scene.env.sunColor = glm::vec3(8.2f, 5.7f, 3.1f);
  scene.env.iblIntensity = .6f;
  scene.env.skyTint = {.86f, .95f, 1.10f};
  scene.env.canopy = .8f;
  scene.env.stage = content_.arena.half;
  scene.env.fogDensity = .006f; scene.env.fogColor = {.045f, .06f, .095f};
  scene.vision = {views_[kPlayer].pos, fog_};
  for (const Wall& w : content_.arena.walls) scene.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall()});
  scene.env.hurt = std::max(hurt_ * .42f, low);
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    const FighterView& v = views_[i];
    const glm::vec3 team = teamColor(f.team);
    Instance body = fighterInstance(i);
    body.rim = team * .45f;
    body.flash = glm::vec3(1.f, .93f, .85f) * (v.flash * v.flash * .4f);
    if (f.slowed > 0) body.tint = {.62f, .82f, 1.1f, 1};
    if (f.invulnerable > 0) body.rim = glm::vec3(.5f) + team * .5f;
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const float fallen = kit(i) ? kit(i)->death.length : look.clips.death >= 0 ? look.info[size_t(look.clips.death)].duration : 0.f;
    const float fall = fallen > 0 ? std::clamp(fallen, .6f, kit(i) ? 2.f : 1.2f) : .15f;
    if (f.act == Act::Dead) body.dissolve = saturate((v.dead - fall) / kDissolve);
    else body.dissolve = 1 - v.appear;
    if (v.seen < 1) { body.tint.a = v.seen; body.castShadow = false; }
    if (int(i) != kPlayer && hearing_ > 0) { body.tint.a *= 1 - hearing_; body.castShadow = false; }
    if (v.seen <= 0 || body.tint.a <= 0) continue;
    if (body.dissolve < 1) {
      scene.instances.push_back(body);
      v.actor.holding(scene.instances, int(scene.instances.size()) - 1);
    }
    if (f.act == Act::Dead) continue;
    const float r = world_->def(f.def).radius;
    scene.occluders.push_back({v.pos, glm::vec2(r * .75f), 0, 1.7f, true, false});   // soft shadows from fires and spells
    scene.decals.push_back({DecalShape::Disc, v.pos, 0, {r * 1.45f, 0}, glm::vec4(team * .6f, .26f * v.seen), 1});
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.5f, .075f}, glm::vec4(team * 1.5f, .9f * v.seen), 1});
    if (int(i) == kPlayer) {
      const glm::vec2 to = aim_ - v.pos, dir = safeDir(to, dirOf(v.facing));
      const float reach = std::min(glm::length(to), 3.2f);
      scene.decals.push_back({DecalShape::Cone, v.pos + dir * (r * 1.5f + .52f), angleOf(-dir), {.4f, .62f}, glm::vec4(team * 1.8f, .95f), 1});
      if (reach > 1.5f) scene.decals.push_back({DecalShape::Line, v.pos + dir * 1.2f, angleOf(dir), {reach - 1.2f, .05f}, glm::vec4(team, .3f), 1});
      scene.decals.push_back({DecalShape::Ring, aim_, 0, {.2f, .035f}, glm::vec4(.9f, .95f, 1.f, .5f), 1});
    }
    if (v.lit > .05f) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r * 1.95f, .07f}, glm::vec4(2.6f, 1.9f, .9f, std::min(1.f, v.lit) * v.seen), v.lit / 7});
    telegraphs(scene, f, v);
    if (v.actor.lit()) {                  // a hand light: a soft beam on the ground and a few soft lights along it
      const Kit& k = *kit(i);
      const float angle = v.actor.looking(), reach = clearDistance(v.pos, dirOf(angle), k.beamLength, .15f);
      scene.decals.push_back({DecalShape::Beam, v.pos, angle, {reach, k.beamAngle}, glm::vec4(k.beam, .22f * v.seen), 1});
      for (float at : {.3f, .6f, .9f}) scene.lights.push_back({ground(v.pos + dirOf(angle) * reach * at, 1.1f), 1.2f + reach * at * .42f, k.beam * v.seen});
    }
  }
  for (const Ghost& g : ghosts_) {
    if (g.age < .045f) continue;          // still inside its owner
    Instance i = g.instance;
    i.dissolve = .45f + .55f * g.age / kGhostLife;
    scene.instances.push_back(i);
  }
  props_.emit(scene, *world_, kPlayer, fog_ < .5f, hearing_ > .5f);
  if (hearing_ < .5f) scene.instances.insert(scene.instances.end(), shots_.begin(), shots_.end());
  scene.hearing.strength = hearing_;
  scene.hearing.pulse = echo_;
  if (hearing_ > 0) for (const Noise& n : noises_) {   // light clings to what it touched: gold; everything else is cold and faint
    const float left = 1 - n.age / n.life, k = saturate(n.age * 14) * left * left;
    scene.hearing.sounds.push_back({ground(n.pos, .9f), (n.gold ? 1.5f : 1.f) * n.loud * (1 + .5f * n.age), (n.gold ? glm::vec3(1.f, .80f, .46f) : glm::vec3(.42f, .55f, .66f) * .75f) * k, n.seed});
  }
  effects_.emit(scene);
  if (!showHud) return;
  std::vector<glm::vec2> placed;
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters[i];
    glm::vec2 at;
    if (f.act == Act::Dead || views_[i].seen < .5f || (int(i) != kPlayer && hearing_ > .3f) || !camera_.project(ground(views_[i].pos, content_.looks[size_t(f.def)].height + .6f), screen, at)) continue;
    const glm::vec2 room = Hud::barRoom(screen);          // bars of fighters standing together stack instead of covering each other
    for (size_t pass = 0; pass < placed.size(); ++pass)
      for (glm::vec2 other : placed) if (std::abs(at.x - other.x) < room.x && std::abs(at.y - other.y) < room.y) at.y = other.y - room.y;
    placed.push_back(at);
    const CharacterDef& def = world_->def(f.def);
    hud_.bar(scene, at, screen, def.name, f.health, def.health, views_[i].health, teamColor(f.team), f.stunned > 0);
  }
  KitView kitView;
  kitView.characters = int(content_.defs.size());
  if (nextCharacter_ >= 0) kitView.loading = content_.defs[size_t(nextCharacter_)].name;
  if (const Kit* k = kit(kPlayer)) {
    const int weapon = fighters[kPlayer].weapon;
    kitView.weapons = int(k->weapons.size());
    if (size_t(weapon) < k->weapons.size()) kitView.weapon = k->weapons[size_t(weapon)].name;
    if (size_t(action_) < k->actions.size()) kitView.action = k->actions[size_t(action_)].name, kitView.group = k->actions[size_t(action_)].group;
  }
  hud_.draw(scene, camera_, screen, measure, *world_, kPlayer, versusBot_, kitView);
}

void Game::logEvent(const Event& e) const {
  const double t = double(steps_) * World::kStep;
  auto name = [&](int id) { return id >= 0 ? world_->def(world_->fighters()[size_t(id)].def).name.c_str() : "nobody"; };
  switch (e.kind) {
    case EventKind::CastStart: std::printf("%.2f cast %s %s\n", t, name(e.fighter), world_->ability(world_->fighters()[size_t(e.fighter)], e.slot).name.c_str()); break;
    case EventKind::Hit: std::printf("%.2f hit %s -> %s %.0f (%.0f left)\n", t, name(e.fighter), name(e.other), double(e.amount), double(world_->fighters()[size_t(e.other)].health)); break;
    case EventKind::DashStart: std::printf("%.2f dash %s\n", t, name(e.fighter)); break;
    case EventKind::Death: std::printf("%.2f death %s by %s\n", t, name(e.fighter), name(e.other)); break;
    case EventKind::Respawn: std::printf("%.2f respawn %s\n", t, name(e.fighter)); break;
    case EventKind::RoundStart: std::printf("%.2f round start\n", t); break;
    case EventKind::RoundWon: std::printf("%.2f round won by %s, score %d:%d\n", t, name(e.fighter), world_->score(0), world_->score(1)); break;
    default: return;
  }
  std::fflush(stdout);
}
}
