#include <algorithm>
#include <cmath>
#include <utility>
#include <glm/gtc/matrix_transform.hpp>
#include "effects.h"
#include "game.h"
#include "look.h"
#include "mathx.h"
#include "sounds.h"
#include "ui.h"
// How time looks when somebody plays with it: another time as white outlines, a window that one can look through, a shell in which shots stand still, and
// the way that has to be gone once more. The rules are in src/sim/clock.cpp.
namespace vor {
namespace {
const glm::vec3 kPale(.80f, .88f, 1.f), kGold(1.f, .70f, .26f), kIvory(1.f, .90f, .66f), kWrong(.95f, .22f, .10f);
constexpr int kLead = 24;                      // steps that the self from the future is ahead of whoever repeats it
constexpr float kGate = .75f;                  // seconds that a small window stands open
constexpr float kTall = 1.35f;                 // half the height of the large one
// Looks towards the camera, whichever side it shows.
float faced(float angle) { return std::cos(angle) < 0 ? angle + kPi : angle; }
}

// ---- which time it is
template <class Do> void Game::among(Shades& s, Do&& act) {
  std::swap(views_, s.views);
  const World* world = std::exchange(world_, &*s.world);
  Sounds* sounds = std::exchange(sounds_, nullptr);
  shading_ = true;
  act();
  shading_ = false, sounds_ = sounds, world_ = world;
  std::swap(views_, s.views);
}
bool Game::settle() {
  const World& t = truth();
  const bool in = t.inside(t.fighters()[size_t(me_)]), was = past_.has_value();
  if (in) past_.emplace(t.thenFor(me_));
  else past_.reset();
  world_ = in ? &*past_ : &t;
  if (in == was) return false;
  // The bodies on the other side have been moving all the time, so the two sets change places. Only the player's goes along.
  if (other_.on()) {
    std::swap(views_, other_.views);
    std::swap(views_[size_t(me_)], other_.views[size_t(me_)]);
    if (const int spare = t.stranger(me_); in && spare >= 0) views_[size_t(spare)] = other_.views[size_t(me_)];      // who the player was then
  }
  other_.world.reset(), other_.bodies.clear();
  for (size_t i = 0; i < views_.size(); ++i) {
    if (int(i) == me_) continue;
    const Fighter& f = world_->fighters()[i];
    FighterView& v = views_[i];
    v.before = v.pos = f.pos, v.facingBefore = v.facing = f.facing, v.highBefore = f.height, v.off = {}, v.offTurn = 0, v.appear = 1, v.stop = v.owed = 0;
    v.seen = f.act != Act::Dead && (f.team == me().team || world_->canSee(me(), f)) ? 1.f : 0.f;
    if (f.act != Act::Dead) v.dead = -1;
    else if (v.dead < 0) v.dead = 10;           // fell long ago
    v.health.chip = f.health / std::max(1.f, world_->most(f));
  }
  shotsBefore_.clear(), ghosts_.clear();
  for (const Projectile& p : world_->projectiles()) shotsBefore_.push_back({p.id, p.pos});
  return true;
}
void Game::tidings(const std::vector<Event>& events) {
  const bool in = past_.has_value();
  std::vector<Event> here;
  for (const Event& e : events) {
    const bool both = e.kind == EventKind::Opened || e.kind == EventKind::Shut || e.kind == EventKind::Crossed || e.kind == EventKind::Rewritten;
    if (e.then == in || (in && both)) here.push_back(e);
    else if (!e.then) stats_.event(truth(), e);         // somebody else's business, but it counts
  }
  take(here);
}
void Game::arrive(const std::vector<Event>& events) {
  if (lag_.on()) { take(events); return; }
  settle();
  tidings(events);
  if (!lag_.on()) annal(truth()), glimpse();
}

// ---- those who are in another time
void Game::follow(Shades& s, std::optional<World> now) {
  if (!now) { s = {}; return; }
  const size_t all = now->fighters().size();
  const bool anew = s.views.size() != all;
  if (anew) s.views.assign(all, {});
  for (size_t i = 0; i < all; ++i) {
    const Fighter &f = now->fighters()[i], &b = s.world && s.world->fighters().size() == all ? s.world->fighters()[i] : f;
    FighterView& v = s.views[i];
    const bool jumped = glm::distance(b.pos, f.pos) > 1.5f;
    v.before = jumped ? f.pos : b.pos, v.facingBefore = jumped ? f.facing : b.facing, v.highBefore = f.height;
  }
  s.world = std::move(now);
  if (s.bodies.size() != all) s.bodies.assign(all, {});
  if (anew) among(s, [&] { for (size_t i = 0; i < all; ++i) enter(i), views_[i].dead = world_->fighters()[i].act == Act::Dead ? 10.f : -1.f; });
}
void Game::pose(Shades& s, float dt) {
  if (!s.on()) return;
  among(s, [&] {
    for (size_t i = 0; i < views_.size(); ++i) {
      const Fighter& f = world_->fighters()[i];
      FighterView& v = views_[i];
      std::vector<Instance>& body = s.bodies[i];
      body.clear();
      v.seen = 0;
      if (absent(f) || Rifts::gone(f) || (f.act == Act::Dead && v.dead > 1.2f)) { v.castSlot = -1; continue; }
      if (v.def != f.def) enter(i);
      if (f.act != Act::Dead) v.dead = -1;
      v.pos = glm::mix(v.before, f.pos, alpha_), v.facing = lerpAngle(v.facingBefore, f.facing, alpha_), v.vel = f.vel, v.appear = 1;
      v.up = f.gliding() ? f.height : f.perch > 0 ? props_.height(f.perch) : props_.rise(v.pos);
      const float speed = glm::length(f.vel);
      v.lean += (f.vel / std::max(speed, 1.f) * (f.dashing ? .3f : std::min(speed, 6.f) * .016f) - v.lean) * damp(14, dt);
      if (f.castSlot >= 0 && (v.castSlot != f.castSlot || f.castTime < v.castAt)) begin(i, f.castSlot, f.castPick, angleOf(f.castDir));
      v.castAt = f.castTime;
      if (v.actor.ready()) animateActor(i, dt); else { animate(i, dt); if (f.castSlot < 0) v.castSlot = -1; }
      if (world_->coils(f)) coil(i, dt);
      Instance one = fighterInstance(i);
      if (world_->coils(f)) { FrameScene rest; coil(rest, i, one); body = std::move(rest.instances); }
      body.insert(body.begin(), one);
      for (size_t n = 1; n < body.size(); ++n) if (body[n].parent >= 0) ++body[n].parent;
      v.actor.holding(body, 0, f.hand);
    }
  });
}
void Game::glimpse() {
  const World& t = truth();
  const Fighter& me = t.fighters()[size_t(me_)];
  const bool fights = t.phase() == Phase::Fighting && !replaying();
  // The window: the past for whoever is here, the present for whoever is there.
  if (!fights || !t.then()) follow(other_, {});
  else if (past_) follow(other_, t);
  else follow(other_, *t.then());
  const Fighter& own = this->me();
  const bool clocked = fights && world_->def(own.self).clock.exists() && own.act != Act::Dead;
  // What the one from the future does is kept, everybody around it as well, until it has been repeated.
  if (!clocked || past_ || me.track.empty() || me.planned || me.bay == Bay::Planning) { tomorrow_.clear(), follow(lent_, {}); return; }
  const size_t at = me.track.size();
  if (me.loan > 0) {
    if (at == 1) tomorrow_.clear();
    if (tomorrow_.size() >= at) tomorrow_.erase(tomorrow_.begin() + long(at) - 1, tomorrow_.end());
    tomorrow_.push_back(t);
    follow(lent_, {});
  } else if (!tomorrow_.empty()) follow(lent_, tomorrow_[std::min(tomorrow_.size() - 1, me.recall < 0 ? size_t(0) : size_t(me.recall + std::max(0, kLead - int(me.poise / World::kStep))))]);
}

// It is where its owner is drawn, or it would lag behind.
glm::vec2 Game::middleOf(const Fighter& f) const { return f.still > 0 && f.bay == Bay::Out && f.act != Act::Dead ? views_[size_t(f.id)].pos : f.stillAt; }

// The name of a second self that isn't a riddle: of one that could be the real one nobody is told.
const char* Game::secondOf(const Fighter& f) const {
  if (f.twin == 2 && past_ && f.owner == me_) return "You, back then";
  if (f.twin != 1 || f.owner < 0) return nullptr;
  const Fighter& o = world_->fighters()[size_t(f.owner)];
  return o.loan <= 0 ? nullptr : o.planned ? "Second self" : "From tomorrow";
}

// ---- what has happened
void Game::clockwork(const Event& e, bool shown) {
  const auto& fighters = world_->fighters();
  const bool there = e.other >= 0 && size_t(e.other) < fighters.size(), mine = e.fighter == me_;
  FighterView& v = views_[size_t(e.fighter)];
  const Fighter& f = fighters[size_t(e.fighter)];
  const auto above = [&](glm::vec2 p) { return ground(p, content_.looks[size_t(f.def)].height + 1.35f); };
  const auto emerge = [&](FighterView& o, const Fighter& who) {      // is somewhere without having gone there
    const int hits = o.hitKey, casts = o.castKey;
    const HealthView health = o.health;
    const size_t index = size_t(&o - views_.data());
    o = {}, o.hitKey = hits + 1, o.castKey = casts + 1, o.health = health;
    o.before = o.pos = who.pos, o.facingBefore = o.facing = who.facing, o.seen = shown || inView(who.pos) ? 1.f : 0.f;
    enter(index);
  };
  switch (e.kind) {
    case EventKind::Skipped:
      if (shown) effects_.unmade(e.pos, kIvory, true), hud_.word(above(e.pos), mine ? "Two seconds are gone" : "Thrown ahead", true);
      if (mine) camera_.shake(.25f), hud_.note("You will be back in 2 seconds, and for you no time will have passed", {.95f, .88f, .70f});
      break;
    case EventKind::Rejoined:
      emerge(v, f);
      if (!mine && !inView(f.pos)) break;
      effects_.made(f.pos, kIvory);
      if (e.amount > 0) effects_.strikes(f.pos, kIvory), camera_.shake((mine ? .6f : .4f) * nearness(f.pos)), hud_.word(above(f.pos), "The hour strikes", !mine);
      break;
    case EventKind::Opened: std::fill(std::begin(altered_), std::end(altered_), 0.f); hud_.reports(e.fighter), opened_ = std::max(opened_, .02f); effects_.made(e.pos, kPale); camera_.shake(.22f * nearness(e.pos)); break;
    case EventKind::Shut: {                      // whatever has changed by it comes out of it once more, all at once
      if (shown || inView(e.pos)) effects_.unmade(e.pos, kPale, false);
      for (const Fighter& o : fighters) {
        const float all = size_t(o.id) < std::size(altered_) ? altered_[o.id] : 0.f, much = saturate(std::abs(all) / 30);
        if (std::abs(all) < 1 || o.act == Act::Dead || absent(o) || views_[size_t(o.id)].seen < .3f) continue;
        effects_.reaches(e.pos, o.pos, all > 0 ? kIvory : kWrong, .4f + .6f * much), effects_.strikes(o.pos, all > 0 ? kIvory : kWrong);
        views_[size_t(o.id)].stop = std::max(views_[size_t(o.id)].stop, .06f + .06f * much), camera_.shake((.18f + .4f * much) * nearness(o.pos));
      }
      break;
    }
    case EventKind::Crossed: {
      const float to = angleOf(e.dir);
      if (e.other >= 0) { effects_.crossed(e.pos, 1.15f, to, kPale, .45f); break; }
      effects_.crossed(e.pos, 1.0f, to, kPale, 1.f), camera_.shake(mine ? .30f : .10f * nearness(e.pos));
      if (!mine && e.amount <= 0) emerge(v, f);
      if (mine) torn_ = 1;
      break;
    }
    case EventKind::Rewritten: {
      if (e.pick == 1) {                         // it never fell
        emerge(v, f);
        v.appear = 0, v.dead = -1, v.health.chip = 0;
        hud_.word(above(f.pos), "That never happened", true);
        if (mine) down_ = 0, eye_ = me_, killer_ = -1;
        hud_.changes(e.fighter, 0, 1);
      } else if (f.act == Act::Dead) { hud_.changes(e.fighter, 0, 2); break; }       // a Death follows
      else hud_.changes(e.fighter, e.amount, 0);
      const glm::vec2 way = e.pos - f.pos;
      if (inView(f.pos) || inView(e.pos) || mine) {
        if (e.pick != 1 && glm::length(way) > .35f && ghosts_.size() < 24) {       // where it was in what isn't true any more
          Ghost g;
          g.instance = fighterInstance(size_t(e.fighter)), g.life = .9f;
          g.instance.transform[3] += glm::vec4(ground(e.pos - v.pos), 0);
          g.instance.throughWalls = true, g.instance.castShadow = false, g.instance.rim = kPale * 1.1f;
          ghosts_.push_back(g);
        }
        effects_.rewritten(e.pos, f.pos, kPale);
        if (e.pick == 1) effects_.strikes(f.pos, kIvory);
        else if (size_t(e.fighter) < std::size(altered_)) altered_[e.fighter] += e.amount;
        if (e.pick != 1 && std::abs(e.amount) >= 1) {
          if (e.amount > 0) hud_.gain(above(f.pos), e.amount, false); else hud_.damage(above(f.pos), -e.amount, DamageType::Magical, mine, mine ? -1.f : 1.f);
        }
      }
      v.before = f.pos, v.facingBefore = f.facing;
      v.off = glm::length(way) < 3 ? way : glm::vec2(0), v.offTurn = 0;
      break;
    }
    case EventKind::Parted: case EventKind::Enacted: case EventKind::Lent: {
      if (!there) break;
      const Fighter& o = fighters[size_t(e.other)];
      FighterView& twin = views_[size_t(e.other)];
      emerge(twin, o);
      if (e.kind == EventKind::Enacted) emerge(v, f);
      twin.seen = v.seen, twin.health = v.health, twin.facing = twin.facingBefore = v.facing;
      if (e.kind == EventKind::Lent) {
        gates_.push_back({e.pos, faced(std::clamp(std::remainder(angleOf(e.dir), kPi), -.45f, .45f)), kGate});
        twin.appear = .2f;
        if (shown) effects_.crossed(e.pos, 1.f, angleOf(e.dir), kGold, .8f), hud_.word(above(o.pos), "From tomorrow", true);
      } else {
        twin.before = f.pos;                       // out of the same body
        if (shown) effects_.made(e.kind == EventKind::Enacted ? f.pos : o.pos, kIvory), camera_.shake(.14f * nearness(e.pos));
        if (mine && e.kind == EventKind::Enacted) hud_.note("Now it happens", {1.f, .84f, .55f});
      }
      break;
    }
    case EventKind::Chosen:
      if (shown || inView(e.pos)) effects_.unmade(e.pos, kPale, false);
      if (e.pick == 1) std::swap(v, views_[size_t(e.other)]), v.def = -1, enter(size_t(e.fighter));
      if (e.pick == 1) v.before = v.pos = f.pos;
      if (mine) hud_.word(above(f.pos), e.amount >= 1 ? "That never happened" : "This one is real", true);
      if (mine && e.amount >= 1) hud_.gain(above(f.pos) + glm::vec3(0, .9f, 0), e.amount, false);
      if (mine && glm::distance(e.pos, f.pos) > .4f) effects_.reaches(e.pos, f.pos, kIvory, .4f);
      break;
    case EventKind::Left:
      if (shown || inView(e.pos)) effects_.unmade(e.pos, kGold, false);
      if (e.pick == 0) gates_.push_back({e.pos, faced(std::clamp(std::remainder(angleOf(e.dir), kPi), -.45f, .45f)), kGate});
      break;
    case EventKind::Retracing: strayed_ = false; if (shown) effects_.crossed(e.pos, 1.f, v.facing, kGold, .8f); break;
    case EventKind::Lapsed:
      if (shown) effects_.unmade(f.pos, kWrong, false);
      if (mine) { hud_.damage(above(f.pos), e.amount, DamageType::Magical, true, -1); if (e.pick || !strayed_) hud_.word(above(f.pos), e.pick ? "It was never paid back" : "That is not what happened"); strayed_ = true; hurt_ = 1; camera_.shake(e.pick ? .4f : .16f); }
      break;
    case EventKind::Repaid: if (mine) {
      const bool all = e.amount > .99f, most = e.amount > .6f;
      if (all) effects_.strikes(f.pos, kGold);
      if (most) effects_.aura(f.pos, kGold);
      hud_.word(above(f.pos), all ? "Exactly so" : most ? "Paid back" : "Paid in health", most);
    }
    break;
    case EventKind::Rehearsing: if (shown) effects_.unmade(e.pos, kGold, false); break;
    case EventKind::Stilled: if (shown || inView(e.pos)) effects_.stops(e.pos, f.stillWide, kPale); camera_.shake(.16f * nearness(e.pos)); break;
    case EventKind::Caught: if (shown || inView(e.pos)) effects_.sticks(ground(e.pos, 1.1f), ground(e.dir), kPale); break;
    case EventKind::Stirred: if (shown || inView(e.pos)) effects_.stirs(e.pos, f.stillWide, kPale); break;
    default: break;
  }
}
void Game::clockwork(float dt) {
  const World::Window& w = world_->window();
  opened_ = approach(opened_, w.open ? 1.f : 0.f, dt / (w.open ? .35f : .20f));
  pose(other_, dt), pose(lent_, dt);
  pastness_ = approach(pastness_, past_ ? 1.f : 0.f, dt / (past_ ? .70f : .45f));
  if (truth().window().owner < 0) hud_.told();
  if (w.open && opened_ > .3f) effects_.pane(ground(w.pos), {w.half, kTall}, faced(w.angle), kPale, opened_, dt);
  for (Gate& g : gates_) g.age += dt;
  std::erase_if(gates_, [](const Gate& g) { return g.age >= g.life; });
  for (const Fighter& f : world_->fighters()) {
    if (size_t(f.id) >= std::size(bubbled_)) break;
    float& wide = bubbled_[f.id];
    const bool on = f.still > 0 && f.act != Act::Dead;
    wide = on ? wide + (f.stillWide - wide) * damp(16, dt) : 0.f;
    if (on && f.still < .5f) wide *= 1 + .012f * std::sin(time_ * 70) * (1 - f.still * 2);      // it can hardly hold any more
    if (float& wait = syrup_[f.id]; world_->drag(f) < 1 && f.act != Act::Dead && glm::length(f.vel) > .5f && views_[size_t(f.id)].seen > .5f) {      // it drags its own past behind it
      if ((wait -= dt) <= 0 && ghosts_.size() < 24) {
        Ghost g;
        g.instance = fighterInstance(size_t(f.id)), g.life = .38f;
        g.instance.transform[3] -= glm::vec4(ground(safeDir(f.vel, {0, 1}) * .30f), 0);
        g.instance.castShadow = false, g.instance.rim = glm::vec3(.38f, .56f, .95f) * .22f;
        ghosts_.push_back(g), wait = .26f;
      }
    } else wait = 0;
    if (float& wait = fleet_[f.id]; world_->hurry(f) > .45f && f.act != Act::Dead && !absent(f) && glm::length(f.vel) > .5f && views_[size_t(f.id)].seen > .5f) {      // faster than its own picture
      if ((wait -= dt) <= 0 && ghosts_.size() < 24) {
        Ghost g;
        g.instance = fighterInstance(size_t(f.id)), g.life = .26f;
        g.instance.castShadow = false, g.instance.rim = kGold * world_->hurry(f) * .9f;
        ghosts_.push_back(g), wait = .085f;
      }
    } else wait = 0;
    if (on && inView(middleOf(f))) effects_.hanging(middleOf(f), wide, kPale, dt);
    if (f.id == me_ && f.planning > 0) effects_.hanging(views_[size_t(f.id)].pos, .8f, kGold, dt);
  }
}

// ---- the picture
void Game::outline(FrameScene& scene, const Shades& s, size_t index, glm::vec3 color) const {
  if (!s.on() || s.bodies[index].empty()) return;
  const int first = int(scene.instances.size());
  for (Instance i : s.bodies[index]) {
    if (i.parent >= 0) i.parent += first;
    i.throughWalls = true, i.castShadow = false, i.rim = color, i.tint = glm::vec4(1), i.dissolve = 0, i.seeThrough = false;
    scene.instances.push_back(std::move(i));
  }
}
Energy Game::windowLook() const {
  const World::Window& w = world_->window();
  const float back = opened_ - 1;
  Energy e;
  e.kind = Energy::Window, e.id = kWindow, e.pos = ground(w.pos, .06f), e.angle = faced(w.angle), e.half = {w.half, kTall}, e.amount = std::max(.02f, 1 + 2.2f * back * back * back + 1.2f * back * back);
  e.color = glm::vec4(glm::vec3(.42f, .60f, 1.f) * .9f, 1), e.core = glm::vec3(.90f, .95f, 1.f), e.seed = 3.1f;
  const float whole = std::max(1.f, float(w.until - w.since)) * World::kStep;
  e.special = w.open ? saturate((world_->windowLeft() - alpha_ * World::kStep) / whole) : 0.f;
  return e;
}
// The other world from the same place. Only what stands behind the window belongs into it.
void Game::through(FrameScene& scene, const Energy& window) const {
  scene.time = time_, scene.scenery = true, scene.sceneryThins = true;
  scene.decals = content_.scenery2d;
  wreckage_.emit(scene);
  scene.env = placeLight(content_.arena, content_.covered);
  const glm::vec2 at{window.pos.x, window.pos.z}, way = dirOf(window.angle);
  scene.vision = {}, scene.vision.eye = at;
  for (const Wall& w : wreckage_.walls()) scene.occluders.push_back({w.center, w.half * w.core, w.angle, w.height, w.circle, w.tall()});
  const World& world = *other_.world;
  const bool in = past_.has_value();
  for (size_t i = 0; i < other_.bodies.size(); ++i) {
    const Fighter& f = world.fighters()[i];
    const glm::vec2 pos = other_.views[i].pos;
    if (other_.bodies[i].empty() || glm::dot(pos - at, way) > .15f) continue;
    const int first = int(scene.instances.size());
    const glm::vec3 team = teamColor(f.team);
    for (Instance body : other_.bodies[i]) {
      if (body.parent >= 0) body.parent += first;
      body.castShadow = true, body.rim = glm::vec3(.05f) + team * .12f;
      scene.instances.push_back(std::move(body));
    }
    const float r = world.def(f.def).radius;
    scene.decals.push_back({DecalShape::Ring, pos, 0, {r * 1.5f, .075f}, glm::vec4(team, .8f), 1});
  }
  for (const Projectile& p : world.projectiles()) {
    if (glm::dot(p.pos - at, way) > 0) continue;
    const glm::vec3 color = world.def(p.def >= 0 ? p.def : world.fighters()[size_t(p.owner)].def).color;
    scene.particles.push_back({ground(p.pos + p.vel * (alpha_ - 1) * World::kStep, 1.1f), p.radius * 2.2f, glm::vec4(color * 2.5f, 1), .05f, ground(p.vel)});
  }
  scene.env.sunColor *= in ? 1.f : .9f;
}
void Game::clockwork(FrameScene& scene) const {
  const World& w = *world_;
  const Fighter& me = this->me();
  const auto& fighters = w.fighters();
  const auto line = [&](glm::vec2 a, glm::vec2 b, float width, glm::vec4 color) { if (const float far = glm::distance(a, b); far > .01f) scene.decals.push_back({DecalShape::Line, a, angleOf(b - a), {far, width}, color, 1}); };
  const auto dial = [&](glm::vec2 at, float r, int lit, int of, glm::vec4 on, glm::vec4 off, float turn) {
    for (int n = 0; n < of; ++n) {
      const float a = kPi - 2 * kPi * float(n) / float(of) + turn;         // from the top of the screen, clockwise
      const bool hour = n * 12 % of == 0 && n * 4 % of == 0;
      scene.decals.push_back({DecalShape::Line, at + dirOf(a) * r, a, {hour ? .22f : .15f, hour ? .07f : .05f}, n < lit ? on : off, 1});
    }
  };
  if (w.window().open || opened_ > .02f) {
    const Energy e = windowLook();
    scene.energies.push_back(e);
    scene.lights.push_back({e.pos + ground(dirOf(e.angle) * .7f, 1.2f), 4.5f, kPale * (3.f * opened_)});
    // Its foot on the ground is what has to be touched, from either side.
    const World::Window& v = w.window();
    const glm::vec2 out = dirOf(v.angle), along{out.y, -out.x};
    const float beat = .5f + .5f * std::sin(time_ * 5), wide = v.half * opened_;
    if (v.open) {
      line(v.pos - along * wide, v.pos + along * wide, .16f, glm::vec4(kPale * 1.5f, .95f));
      if (v.owner == me_ && v.ready)
        for (const float side : {-1.f, 1.f}) for (int n = 0; n < 2; ++n) {
          const float run = glm::fract(time_ * .9f + float(n) * .5f);
          scene.decals.push_back({DecalShape::Cone, v.pos + out * side * (.35f + 1.1f * (1 - run)), angleOf(out * side), {.42f, .75f}, glm::vec4(kIvory, (.45f + .4f * beat) * std::sin(run * kPi) * opened_), 1});
        }
    }
  }
  for (const Gate& g : gates_) {
    Energy e;
    const float t = g.age / g.life;
    e.kind = Energy::Window, e.pos = ground(g.pos, .05f), e.angle = g.angle, e.half = {.62f, 1.08f}, e.amount = saturate(g.age / .14f) * saturate((g.life - g.age) / .20f);
    e.color = glm::vec4(kGold * .8f, 1), e.core = kIvory * .9f, e.special = 1 - t, e.seed = float(int(g.pos.x * 7) % 11);
    scene.energies.push_back(e);
    scene.lights.push_back({e.pos + glm::vec3(0, 1.1f, .5f), 3.2f, kGold * 3.f * e.amount});
  }
  for (const Fighter& f : fighters) {
    const FighterView& v = views_[size_t(f.id)];
    const glm::vec2 heart = middleOf(f);
    if (size_t(f.id) < std::size(bubbled_) && bubbled_[f.id] > .05f && (f.id == me_ || inView(heart) || inView(heart + safeDir(this->me().pos - heart, {0, 1}) * bubbled_[f.id]))) {
      const float r = bubbled_[f.id];
      Energy e;
      e.kind = Energy::Dome, e.pos = ground(heart), e.half = {r, std::min(3.f, r * .72f)}, e.amount = 1, e.seed = float(f.id) + 2.f;
      e.special = saturate(f.still / 5.f), e.color = glm::vec4(glm::vec3(.38f, .56f, .95f), 1), e.core = glm::vec3(.86f, .92f, 1.f);
      scene.energies.push_back(e);
      scene.decals.push_back({DecalShape::Disc, heart, 0, {r, 0}, glm::vec4(.30f, .40f, .60f, .20f), 1});
      scene.decals.push_back({DecalShape::Ring, heart, 0, {r, .07f}, glm::vec4(kPale * .9f, .9f), saturate(f.still / 5.f)});
      if (f.id == me_ && f.stillWide < w.def(f.self).clock.widest) scene.decals.push_back({DecalShape::Ring, heart, 0, {w.def(f.self).clock.widest, .03f}, glm::vec4(kPale * .7f, .28f), 1});
    }
    // Somebody who isn't here now will be here again.
    if (f.bay == Bay::Later && (f.id == me_ || inView(f.pos))) {
      const float left = saturate((f.bayTime - alpha_ * World::kStep) / 2);
      scene.decals.push_back({DecalShape::Ring, f.pos, 0, {.95f, .07f}, glm::vec4(kIvory, .95f), 1 - left});
      scene.decals.push_back({DecalShape::Disc, f.pos, 0, {.95f, 0}, glm::vec4(kIvory * .5f, .30f), 1});
      dial(f.pos, 1.04f, int((1 - left) * 12), 12, glm::vec4(kIvory, .9f), glm::vec4(kIvory * .4f, .5f), 0);
      const float hand = kPi - 2 * kPi * (1 - left);
      line(f.pos, f.pos + dirOf(hand) * .80f, .06f, glm::vec4(kIvory, .95f));
      if (const float soon = 1 - saturate(left * 2 / .7f); soon > 0 && f.bayTime < 2) {      // now is the time to aim here
        const float near = soon * soon, beat = .7f + .3f * std::sin(time_ * 34);
        scene.decals.push_back({DecalShape::Ring, f.pos, 0, {.95f + .5f * (1 - near), .06f + .14f * near}, glm::vec4(glm::mix(kIvory, kGold, near) * 1.6f * beat, .95f), 1});
        for (int n = 0; n < 12; ++n) { const float a = float(n) * kPi / 6; scene.decals.push_back({DecalShape::Line, f.pos + dirOf(a) * (1.15f + 1.8f * (1 - near)), a, {.55f, .07f}, glm::vec4(kIvory * 1.3f, .85f * soon), 1}); }
        Instance body = fighterInstance(size_t(f.id));
        body.throughWalls = true, body.castShadow = false, body.rim = kIvory * near * .9f, body.dissolve = 0;
        scene.instances.push_back(std::move(body));
        scene.lights.push_back({ground(f.pos, 1.3f), 4.f, kIvory * 6.f * near});
      }
    }
    // The seconds that his shots have left on somebody: the hours of a dial around the feet.
    if (f.act != Act::Dead && !absent(f) && v.seen > .1f && !f.lasting.empty())
      for (const Fighter& o : fighters) {
        const ClockDef& c = w.def(o.self).clock;
        if (!c.exists() || o.twin || o.team == f.team) continue;
        if (const int n = w.stacks(f, c.index); n > 0) {
          const int most = w.lasting(c.index).most;
          const float near = float(n) / float(most), beat = near > .7f ? .75f + .25f * std::sin(time_ * 18) : 1.f, r = w.def(f.def).radius * 1.5f + .16f;
          dial(v.pos, r, n, most, glm::vec4(glm::mix(kGold, kIvory, near) * beat, .95f * v.seen), glm::vec4(kGold * .25f, .5f * v.seen), 0);
          if (near > .7f) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r + .30f, .03f}, glm::vec4(kIvory * beat, .7f * v.seen), 1});
        }
        break;
      }
  }
  if (onPage()) return;
  caught(scene);
  fates(scene);
  // Another time, in white.
  if (other_.on())
    for (size_t i = 0; i < other_.bodies.size(); ++i) {
      const Fighter& f = other_.world->fighters()[i];
      const bool owner = w.window().owner == me_;
      if (int(i) == me_ && past_) continue;
      if (f.act == Act::Dead) continue;
      const bool traveller = !past_ && f.twin == 2;
      if (!owner && !(traveller && world_->clearSight(me.pos, f.pos))) continue;       // everybody else sees only whoever has gone there
      outline(scene, other_, i, traveller ? kIvory * .75f : kPale * (.62f * opened_));
      const glm::vec2 at = other_.views[i].pos;
      scene.decals.push_back({DecalShape::Ring, at, 0, {w.def(f.def).radius * 1.5f, .035f}, glm::vec4(glm::mix(teamColor(f.team), kPale, .6f), .8f * opened_), 1});
    }
  if (other_.on() && w.window().owner == me_)
    for (const Projectile& p : other_.world->projectiles()) scene.particles.push_back({ground(p.pos, 1.1f), p.radius * 1.3f, glm::vec4(kPale * .5f, 1), .06f, ground(p.vel)});
  if (me.act == Act::Dead) return;
  const ClockDef& c = w.def(me.self).clock;
  const glm::vec2 pos = views_[size_t(me_)].pos;
  if (c.exists() && me.bay != Bay::Later && w.phase() == Phase::Fighting) {              // how far a shot goes, and whether anybody is that close
    const float reach = w.def(me.def).ability(Attack, 0).effects.front().range, to = angleOf(safeDir(aim_ - pos, dirOf(me.facing)));
    const bool near = std::any_of(fighters.begin(), fighters.end(), [&](const Fighter& f) {
      const glm::vec2 off = views_[size_t(f.id)].pos - pos;
      return f.team != me.team && f.act != Act::Dead && !absent(f) && views_[size_t(f.id)].seen > .5f && glm::length(off) < reach + w.def(f.def).radius && std::abs(std::remainder(angleOf(off) - to, 2 * kPi)) < .45f;
    });
    for (int n = -3; n <= 3; ++n) {
      const float a = to + float(n) * .075f;
      scene.decals.push_back({DecalShape::Line, pos + dirOf(a) * reach - dirOf(a + kPi / 2) * .14f, a + kPi / 2, {.28f, near ? .09f : .055f}, glm::vec4(near ? kGold * 1.5f : kPale, (near ? .95f : .60f) * (1 - std::abs(float(n)) * .22f)), 1});
    }
  }
  if (const Fighter* o = w.other(me); o && me.split > 0) {      // which one it will be
    const glm::vec2 twin = views_[size_t(o->id)].pos;
    const bool second = glm::distance(o->pos, aim_) < glm::distance(me.pos, aim_);
    const float r = w.def(me.def).radius * 1.5f + .14f, left = saturate(me.split / 3.f);
    for (int n = 0; n < 2; ++n) {
      const bool chosen = second == (n == 1);
      const glm::vec2 at = n ? twin : pos;
      scene.decals.push_back({DecalShape::Ring, at, 0, {r, chosen ? .08f : .03f}, glm::vec4(chosen ? kIvory : kPale * .5f, chosen ? .95f : .6f), left});
      if (chosen) for (int k = 0; k < 4; ++k) { const float a = float(k) * kPi / 2 + kPi / 4; scene.decals.push_back({DecalShape::Line, at + dirOf(a) * (r + .06f), a, {.20f, .08f}, glm::vec4(kIvory, .95f), 1}); }
    }
    const glm::vec2 middle = (pos + twin) * .5f;                // they are mirror images in this line
    line(middle - me.axis * 3.2f, middle + me.axis * 3.2f, .05f, glm::vec4(kPale, .75f));
    for (int n = 0; n < 6; ++n) {                               // and it runs along the line as in glass
      const float run = glm::fract(time_ * .35f + float(n) / 6);
      scene.particles.push_back({ground(middle + me.axis * (run * 6.4f - 3.2f), .10f + .9f * run), .05f, glm::vec4(kPale * 2.f * std::sin(run * kPi), 1)});
    }
  }
  if (me.bay == Bay::Planning) {
    for (size_t n = 4; n < me.track.size(); n += 4) line(me.track[n - 4].pos, me.track[n].pos, .06f, glm::vec4(kIvory, .75f));
    const int apart = std::max(4, int(std::lround(w.def(me.def).ability(Attack, 0).cooldown / World::kStep)));
    int since = apart;
    for (const Fighter::Mark& m : me.track) {
      if (++since; !(m.keys & Fighter::Mark::kShoot) || since < apart) continue;
      since = 0;
      const glm::vec2 d = safeDir(m.aim - m.pos, {0, 1});
      scene.decals.push_back({DecalShape::Arrow, m.pos + d * .5f, angleOf(d), {1.7f, .34f}, glm::vec4(kGold, .8f), 1});
    }
    scene.decals.push_back({DecalShape::Ring, pos, 0, {.95f, .07f}, glm::vec4(kIvory, .95f), saturate(me.planning / 3.f)});
  }
  // The way back, and then the way that has to be gone once more: some moments ahead, with every shot on it.
  if (me.loan <= 0 && me.debt > 0 && !me.track.empty() && !me.planned) {
    const int size = int(me.track.size()), from = std::max(0, me.recall), to = std::min(size - 1, from + 84);
    if (me.recall < 0) {
      const float left = saturate(me.debt / c.due);
      Energy e;
      e.kind = Energy::Window, e.pos = ground(me.door, .05f), e.angle = 0, e.half = {.62f, 1.08f}, e.special = left, e.amount = 1, e.color = glm::vec4(kGold * .8f, 1), e.core = kIvory * .9f, e.seed = 5;
      scene.energies.push_back(e);
      scene.lights.push_back({e.pos + glm::vec3(0, 1.1f, .5f), 3.5f, kGold * 3.5f});
      scene.decals.push_back({DecalShape::Ring, me.door, 0, {c.door, .08f}, glm::vec4(kGold, .95f), left});
      const glm::vec2 way = me.door - pos;
      if (const float far = glm::length(way); far > 1.6f) {
        const glm::vec2 d = way / far;
        const float run = glm::fract(time_ * 1.6f);
        line(pos + d * .8f, me.door - d * c.door, .04f, glm::vec4(kGold, .45f));
        for (float at = .8f + run; at < far - c.door; at += 1) scene.decals.push_back({DecalShape::Cone, pos + d * (at + .25f), angleOf(-d), {.25f, .6f}, glm::vec4(kGold, .8f), 1});
      }
    }
    for (int n = from; n + 4 <= to; n += 4) {
      const float fade = 1 - float(n - from) / 88;
      line(me.track[size_t(n)].pos, me.track[size_t(n + 4)].pos, .10f, glm::vec4(kIvory, .85f * fade));
    }
    for (int n = from; n <= to; ++n) {
      const Fighter::Mark& m = me.track[size_t(n)];
      if (!(m.keys & Fighter::Mark::kShot)) continue;
      const float fade = 1 - float(n - from) / 88;
      const glm::vec2 d = safeDir(m.aim - m.pos, {0, 1});
      scene.decals.push_back({DecalShape::Arrow, m.pos + d * .5f, angleOf(d), {1.7f, .34f}, glm::vec4(kGold * (.6f + .6f * fade), .9f * fade), 1});
    }
    if (me.recall >= 0) {
      const glm::vec2 due = me.track[size_t(std::min(me.recall, size - 1))].pos;
      const bool well = glm::distance(me.pos, due) <= c.leash;
      scene.decals.push_back({DecalShape::Ring, due, 0, {c.leash, me.poise > 0 ? .09f : .05f}, glm::vec4(me.poise > 0 ? kGold : well ? kIvory : kWrong, well ? .7f : 1.f), me.poise > 0 ? 1 - saturate(me.poise / c.wait) : 1});
      scene.decals.push_back({DecalShape::Disc, due, 0, {.16f, 0}, glm::vec4(well ? kIvory : kWrong, .9f), 1});
    }
    if (lent_.on())
      for (size_t i = 0; i < lent_.bodies.size(); ++i) {
        const Fighter& f = lent_.world->fighters()[i];
        if (int(i) == me_ || f.act == Act::Dead) continue;
        const bool self = f.twin == 1 && f.owner == me_;
        if (self) outline(scene, lent_, i, kIvory * .95f);
        else if (f.team != me.team && me.recall >= 0) outline(scene, lent_, i, kPale * .28f);
      }
  }
}

// Whatever hangs in a bubble. Shots that hang close together are one heap, with one arrow that shows where all of them will go then.
// The edge draws back in steps, and a shot that follows it is free for a moment now and then: that still looks like hanging.
template <class Shot> uint8_t Game::hangs(const Shot& s) const {
  if (s.caught || !s.met) return s.caught;
  const Fighter& f = world_->fighters()[size_t(s.met - 1)];
  glm::vec2 at;
  if constexpr (requires { s.vel; }) at = s.pos; else at = s.pos();
  return f.still > 0 && f.act != Act::Dead && glm::distance(at, f.stillAt) < f.stillWide + .4f ? s.met : uint8_t(0);
}
uint8_t Game::hanging(const Projectile& p) const { return hangs(p); }
void Game::caught(FrameScene& scene) const {
  const auto& fighters = world_->fighters();
  struct Heap { glm::vec2 pos, way; float left, still; glm::vec3 color; int many; };
  std::vector<Heap> heaps;
  const auto each = [&](int id, uint8_t by, int team, glm::vec2 pos, glm::vec2 way, float high, float size, bool flies) {
    if (!by || !inView(pos)) return;
    const Fighter& owner = fighters[size_t(by - 1)];
    const glm::vec3 color = teamColor(team);
    const float soon = 1 - saturate(owner.still);
    glm::vec3 at = ground(pos, high);
    if (soon > 0) at += glm::vec3(std::sin(time_ * 90 + float(id)), 0, std::cos(time_ * 77 + float(id) * 2)) * .035f * soon;      // it wants to go
    scene.decals.push_back({DecalShape::Disc, pos, 0, {.10f + size * .5f, 0}, glm::vec4(.02f, .03f, .06f, .45f), 1});                    // its shadow says that it is up there
    const glm::vec3 along = ground(way);
    scene.particles.push_back({at, .085f + size * .25f, glm::vec4(glm::mix(glm::vec3(1), color, .35f) * 1.7f, 1)});
    if (flies) for (int n = 1; n < 3; ++n) scene.particles.push_back({at - along * (.10f * float(n)), (.085f + size * .25f) * (1 - .28f * float(n)), glm::vec4(color * 1.3f, 1)});
    for (Heap& h : heaps) if (glm::distance(h.pos, pos) < .8f && glm::dot(h.way, way) > .7f) {
      h.pos = (h.pos * float(h.many) + pos) / float(h.many + 1), h.way = safeDir(h.way * float(h.many) + way, h.way), ++h.many;
      return;
    }
    heaps.push_back({pos, way, saturate(owner.still / 5.f), owner.still, color, 1});
  };
  for (const Projectile& p : world_->projectiles()) each(p.id, hangs(p), p.team, p.pos, safeDir(p.vel, {0, 1}), 1.1f, p.radius, true);
  for (const Lob& l : world_->lobs()) each(l.id, hangs(l), l.team, l.pos(), safeDir(l.to - l.from, {0, 1}), 1.1f, .1f, false);
  for (const Heap& h : heaps) {
    const float soon = 1 - saturate(h.still), beat = soon > 0 ? .6f + .4f * std::sin(time_ * 22) : 1.f, much = std::min(1.f, float(h.many - 1) / 7), r = .28f + .22f * much;
    scene.decals.push_back({DecalShape::Ring, h.pos, 0, {r, .05f}, glm::vec4(glm::mix(kPale, h.color, soon) * beat, .95f), h.left});
    scene.decals.push_back({DecalShape::Arrow, h.pos + h.way * (r + .08f), angleOf(h.way), {.9f + .5f * much + 1.4f * soon, .30f + .30f * much}, glm::vec4(h.color * (.8f + .9f * soon * beat), .60f + .35f * soon), 1});
  }
  // Whoever wades through it: a hand goes round far too slowly.
  for (const Fighter& f : fighters) {
    const FighterView& v = views_[size_t(f.id)];
    if (f.act == Act::Dead || absent(f) || v.seen < .1f || world_->drag(f) >= 1) continue;
    const float r = world_->def(f.def).radius * 1.5f + .20f, a = kPi - time_ * .9f;
    scene.decals.push_back({DecalShape::Ring, v.pos, 0, {r, .10f}, glm::vec4(.34f, .52f, .95f, .75f * v.seen), 1});
    scene.decals.push_back({DecalShape::Line, v.pos, a, {r, .05f}, glm::vec4(kPale, .9f * v.seen), 1});
  }
}

// ---- what the player has to know
bool Hud::time(Ui& ui, const World& w, const Fighter& f) const {
  using namespace tone;
  if (w.phase() != Phase::Fighting || f.act == Act::Dead) return false;
  const ClockDef& c = w.def(f.self).clock;
  const World::Window& v = w.window();
  std::string what, line, key;
  float left = -1, alarm = 0;
  if (f.bay == Bay::Later) what = "Two seconds ahead", line = "", left = f.bayTime / 2;
  else if (f.planning > 0) what = "Dress rehearsal", line = "Your second self copies this", left = f.planning / 3;
  else if (f.split > 0) what = "Which one is real?", line = "The one near your pointer", key = "1", left = f.split / 3;
  else if (v.open && v.owner == f.id) {
    const float whole = std::max(1.f, float(v.until - v.since)) * World::kStep;
    left = w.windowLeft() / whole, alarm = left < .25f ? 1.f : 0.f, key = "R";
    what = v.inside ? "Five seconds ago" : "A window into the past";
    line = v.inside ? (alarm > 0 ? "It closes" : "Return. Hits here count now") : "Step in, or shoot through";
  } else if (f.loan > 0 && !f.planned) what = "From tomorrow", line = "Remember what it does", left = f.loan / 4;
  else if (f.debt > 0 && f.recall < 0 && f.loan <= 0) what = "Pay it back", line = "Go to the window it came from", left = f.debt / std::max(.1f, c.due), alarm = f.debt < 2 ? 1.f : 0.f;
  else if (f.recall >= 0 && f.poise > 0) what = "Get ready", line = "Follow the line, shoot at arrows", left = 1 - f.poise / std::max(.1f, c.wait);
  else if (f.recall >= 0) {
    const int size = std::max(1, int(f.track.size()));
    what = "Do it again", line = "Follow and shoot with it", left = 1 - float(f.recall) / float(size);
    alarm = glm::distance(f.pos, f.track[size_t(std::min(f.recall, size - 1))].pos) > c.leash ? 1.f : 0.f;
    if (alarm > 0) line = "You are off the track";
  }
  else if (f.still > 0) {
    const auto hangs = [&](const auto& s) { return s.caught == f.id + 1; };
    const auto n = std::count_if(w.projectiles().begin(), w.projectiles().end(), hangs) + std::count_if(w.lobs().begin(), w.lobs().end(), hangs);
    what = "Stopped minute", left = f.still / 5, alarm = f.still < 1 ? 1.f : 0.f;
    if (f.stillWide < c.widest - .01f && alarm <= 0) key = "3", line = "Hold to widen";
    else line = n > 0 ? std::string() : "Enemy shots hang";
    if (n > 0) line += (line.empty() ? "" : ".  ") + std::to_string(n) + (n == 1 ? " shot" : " shots") + (alarm > 0 ? n == 1 ? " flies on" : " fly on" : " stopped");
  }
  if (what.empty()) return false;
  const bool news = hunger_ < 0 && (closes_ < 4 || (knells_ > 0 && knells_ <= 2 && knell_ < World::kKnell) || (herald_.age < 4 && !herald_.what.empty()));      // these stand in the same place
  const glm::vec2 at(ui.room.x / 2, news ? 246.f : ui.room.y * .115f);
  const float beat = .5f + .5f * std::sin(time_ * 14);
  ui.shade({{at.x - 240, at.y - 22}, {240, 76}}, with(kInk, 0), with(kInk, .62f), {1, 0}), ui.shade({{at.x, at.y - 22}, {240, 76}}, with(kInk, .62f), with(kInk, 0), {1, 0});
  ui.text(at, what, {24, kBone, kTitle, .05f, 1});
  const Letters small{18, alarm > 0 ? glm::mix(kGlow, kBad, beat) : kDim, kPlain, .01f, 1};
  if (key.empty()) ui.text({at.x, at.y + 25}, line, small);
  else {
    const float wide = Ui::keyWidth(key, 22) + 10 + Ui::width(line, small), x = at.x - wide / 2;
    Letters after = small;
    after.align = 0;
    ui.key({x, at.y + 25}, key, 22, 1), ui.text({x + Ui::keyWidth(key, 22) + 10, at.y + 25}, line, after);
  }
  const Box bar{{at.x - 150, at.y + 43}, {300, 4}};
  ui.rect(bar.grown(1), with(kInk, .8f)), ui.rect({bar.pos, {bar.size.x * saturate(left), bar.size.y}}, alarm > 0 ? glm::mix(kGlow, kBad, beat) : kGlow);
  return true;
}

// ---- effects
// Somebody or something is gone from this time: it comes apart into splinters, which stand in the air for a moment before they fade.
void Effects::unmade(glm::vec2 pos, glm::vec3 color, bool strong) {
  for (int i = 0; i < (strong ? 90 : 55); ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    const float high = rng_.range(.05f, 1.9f), out = .34f * std::sqrt(rng_.unit());
    spark(ground(pos + d * out, high), ground(d * rng_.range(.6f, strong ? 7.f : 4.f), rng_.range(-.3f, .8f)), color * rng_.range(.8f, 2.6f), rng_.range(.03f, .07f), .015f, rng_.range(.4f, 1.1f), .15f, 6.5f, .03f);
  }
  mark(DecalShape::Ring, pos, 0, {.2f, .16f}, {strong ? 1.9f : 1.2f, .02f}, glm::vec4(color * 1.4f, .9f), .35f);
  if (strong) for (int n = 0; n < 12; ++n) mark(DecalShape::Line, pos + dirOf(float(n) * kPi / 6) * .9f, float(n) * kPi / 6, {.30f, .07f}, {.12f, .02f}, glm::vec4(color, .9f), .7f);
  glow(ground(pos, 1.1f), color * (strong ? 13.f : 7.f), strong ? 5.f : 3.4f, .28f);
}
// The same the other way round.
void Effects::made(glm::vec2 pos, glm::vec3 color) {
  for (int i = 0; i < 60; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    const float far = rng_.range(.7f, 2.2f), life = rng_.range(.16f, .32f), high = rng_.range(.1f, 1.8f);
    spark(ground(pos + d * far, high), ground(-d * far / life * .95f, 0), color * rng_.range(1.f, 2.4f), .05f, .012f, life, 0, .3f, .06f);
  }
  mark(DecalShape::Ring, pos, 0, {2.f, .03f}, {.5f, .10f}, glm::vec4(color * 1.4f, .95f), .26f);
  glow(ground(pos, 1.1f), color * 9.f, 4.f, .3f);
}
// Through a window: a wave runs along its surface.
void Effects::crossed(glm::vec2 pos, float height, float angle, glm::vec3 color, float size) {
  const glm::vec2 way = dirOf(angle), side(way.y, -way.x);
  for (int i = 0; i < int(50 * size) + 6; ++i) {
    const float a = rng_.range(0, 2 * kPi), r = rng_.range(.2f, .9f) * size;
    const glm::vec3 rim = ground(side * std::cos(a), 0) + glm::vec3(0, std::sin(a), 0);
    spark(ground(pos, height) + rim * r * .5f, rim * rng_.range(1.5f, 5.f) * size + ground(way * rng_.range(-.5f, 1.8f)), color * rng_.range(1.2f, 3.f), .055f, .012f, rng_.range(.18f, .45f), 0, 3.f, .05f);
  }
  if (size > .6f) mark(DecalShape::Ring, pos, 0, {.3f, .14f}, {2.4f, .02f}, glm::vec4(color * 1.3f, .85f), .4f);
  glow(ground(pos, height), color * 12.f * size, 4.f, .22f);
}
// What was there isn't true any more, and somebody has been over here all the time.
void Effects::rewritten(glm::vec2 from, glm::vec2 to, glm::vec3 color) {
  const float far = glm::distance(from, to);
  for (int i = 0; i < 26; ++i) spark(ground(from + dirOf(rng_.range(0, 2 * kPi)) * .3f, rng_.range(.1f, 1.8f)), ground((to - from) * rng_.range(.2f, 1.6f), rng_.range(.0f, .5f)), color * rng_.range(1.f, 2.2f), .04f, .012f, rng_.range(.3f, .7f), 0, 2.f, .04f);
  if (far > .4f && strands_.size() < 46) for (const float high : {.5f, 1.3f}) strands_.push_back({ground(from, high), ground(to, high), color * .8f, .03f, 0, 1.f, .55f});
  mark(DecalShape::Ring, to, 0, {1.6f, .03f}, {.5f, .10f}, glm::vec4(color * 1.4f, .95f), .30f);
  glow(ground(to, 1.1f), color * 8.f, 3.6f, .28f);
}
// A window at work: dust drifts through it from one side to the other.
void Effects::pane(glm::vec3 foot, glm::vec2 half, float angle, glm::vec3 color, float strength, float dt) {
  const glm::vec2 z = dirOf(angle), x(z.y, -z.x);
  const glm::vec3 side = ground(x), rise = glm::normalize(ground(-z * .5f, .87f)), out = ground(z), middle = foot + rise * half.y;
  for (float n = dt * 30 * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n)
    spark(middle + side * rng_.range(-half.x, half.x) * .95f + rise * rng_.range(-half.y, half.y) * .95f, out * rng_.range(.15f, .7f) + glm::vec3(0, rng_.range(.0f, .25f), 0), color * rng_.range(.6f, 1.8f), .03f, .01f, rng_.range(.7f, 1.5f), 0, .6f);
  for (float n = dt * 14 * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n)
    spark(middle + side * half.x * (rng_.unit() < .5f ? -1.05f : 1.05f) + rise * rng_.range(-half.y, half.y), glm::vec3(0, -rng_.range(.3f, 1.f), 0), color * 2.f, .035f, .01f, rng_.range(.4f, .8f), -1.f, .4f, .04f);
}
// What was done in another time arrives: threads out of the window, and light that runs along them.
void Effects::reaches(glm::vec2 from, glm::vec2 to, glm::vec3 color, float strength) {
  const glm::vec2 way = to - from;
  for (int n = 0; n < 5 && strands_.size() < 46; ++n) strands_.push_back({ground(from, .5f + .4f * float(n)), ground(to, .9f + .1f * float(n)), color * (.8f + 1.4f * strength), .025f + .03f * strength, 0, 1.f, .55f});
  for (int i = 0; i < int(70 * strength); ++i) spark(ground(from + way * rng_.unit(), rng_.range(.6f, 1.6f)), ground(way * rng_.range(.8f, 2.4f)), color * rng_.range(1.2f, 3.f), .05f, .012f, rng_.range(.2f, .5f), 0, 2.f, .05f);
}
// Dust that has stopped where it was.
void Effects::hanging(glm::vec2 pos, float radius, glm::vec3 color, float dt) {
  for (float n = dt * 7 * radius * radius; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) {
    const glm::vec2 at = pos + dirOf(rng_.range(0, 2 * kPi)) * radius * .96f * std::sqrt(rng_.unit());
    spark(ground(at, rng_.range(.1f, 1.f) * std::min(2.2f, radius * .6f)), glm::vec3(0), color * rng_.range(.35f, 1.2f), .028f, .028f, rng_.range(.7f, 1.4f), 0, 0);
  }
}
// A shot runs into it and is stuck.
void Effects::sticks(glm::vec3 pos, glm::vec3 way, glm::vec3 color) {
  for (int i = 0; i < 9; ++i) spark(pos, -way * rng_.range(.5f, 3.f) + glm::vec3(rng_.range(-1.5f, 1.5f), rng_.range(-.6f, 1.4f), rng_.range(-1.5f, 1.5f)), color * rng_.range(1.f, 2.6f), .04f, .01f, rng_.range(.14f, .34f), 0, 5.f, .04f);
  mark(DecalShape::Ring, {pos.x, pos.z}, 0, {.12f, .10f}, {.75f, .02f}, glm::vec4(color * 1.3f, .9f), .22f);
  glow(pos, color * 5.f, 1.6f, .12f);
}
void Effects::stops(glm::vec2 pos, float radius, glm::vec3 color) {
  for (int n = 0; n < 60; ++n) mark(DecalShape::Line, pos + dirOf(float(n) * kPi / 30) * radius * .2f, float(n) * kPi / 30, {radius * .15f, .04f}, {radius * .8f, .015f}, glm::vec4(color * .8f, .5f), .30f);
  mark(DecalShape::Ring, pos, 0, {.3f, .22f}, {radius, .05f}, glm::vec4(color * 1.5f, 1), .28f);
  glow(ground(pos, 1.2f), color * 12.f, radius * 2.4f, .35f);
}
// Twelve strokes fall inwards on whoever comes back, and the last one is heard far away.
void Effects::strikes(glm::vec2 pos, glm::vec3 color) {
  for (int n = 0; n < 12; ++n) {
    const float a = float(n) * kPi / 6;
    mark(DecalShape::Line, pos + dirOf(a) * .55f, a, {1.7f, .13f}, {.25f, .03f}, glm::vec4(color * 1.6f, 1), .34f + .012f * float(n));
    for (int i = 0; i < 5; ++i) spark(ground(pos + dirOf(a) * .3f, rng_.range(.2f, 1.6f)), ground(dirOf(a + rng_.range(-.2f, .2f)) * rng_.range(3.f, 9.f), rng_.range(.2f, 2.6f)), color * rng_.range(1.5f, 3.4f), .06f, .012f, rng_.range(.25f, .6f), -5, 3.f, .05f);
  }
  mark(DecalShape::Ring, pos, 0, {.3f, .30f}, {3.4f, .02f}, glm::vec4(color * 1.5f, 1), .42f);
  mark(DecalShape::Ring, pos, 0, {2.6f, .04f}, {.6f, .12f}, glm::vec4(color * 1.3f, .9f), .20f);
  glow(ground(pos, 1.3f), color * 22.f, 7.f, .30f);
}
// The shell breaks outwards, and what hung in it is free.
void Effects::stirs(glm::vec2 pos, float radius, glm::vec3 color) {
  mark(DecalShape::Ring, pos, 0, {radius, .10f}, {radius + 1.6f, .02f}, glm::vec4(color * 1.6f, 1), .32f);
  mark(DecalShape::Ring, pos, 0, {radius, .05f}, {radius * .5f, .02f}, glm::vec4(color, .7f), .25f);
  glow(ground(pos, 1.2f), color * 10.f, radius * 2.f, .2f);
  for (int i = 0; i < int(26 * radius); ++i) {                // splinters of the shell, all around
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    const float rise = rng_.range(0, 1.35f);
    spark(ground(pos + d * radius * std::cos(rise), .1f + std::min(3.f, radius * .72f) * std::sin(rise)), ground(d * rng_.range(1.5f, 6.f), rng_.range(-.5f, 2.5f)), color * rng_.range(1.f, 2.8f), rng_.range(.04f, .09f), .012f, rng_.range(.3f, .7f), -7, 2.f, .03f);
  }
  for (int i = 0; i < int(8 * radius); ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * radius * std::sqrt(rng_.unit()), rng_.range(.1f, 1.6f)), ground(d * rng_.range(0, .3f), rng_.range(-.4f, .1f)), color * rng_.range(.5f, 1.2f), .035f, .01f, rng_.range(.3f, .7f), -2, 1.4f, .04f);
  }
}
}
