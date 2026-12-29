#include "ops.h"
#include <algorithm>
#include <cmath>
// Somebody who plays with time, see ClockDef. Three things here rest on the same fact, that the same presses in the same world always lead to the same end:
//  - A window leads into the world as it was some seconds ago. That world (`then_`) runs on beside the present, step by step, from the presses that are known,
//    and whoever goes through is really in it.
//  - Whenever something has gone in, a copy of that past plays all presses since once more, many steps at a time (`again_`), and what it arrives at takes the place of
//    the present (`retell`). As the presses don't change, only what they lead to, there is nothing that could contradict itself.
// What has gone through the window is outside of all this: the replay takes it from `passages_` as it was then. No window is ever opened in a replay.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kPi = 3.14159265f;
constexpr int kCatchUp = 16;                     // steps of a replay for each step of the present
constexpr float kStride = 1.5f;                  // metres: nobody walks farther in one step, so whoever is that far away was put there
constexpr float kTouch = .45f, kClear = .8f;    // metres from the foot of a window: goes through it, is away from it
constexpr float kApart = 1.1f;                    // metres between the two at first
constexpr float kBeside = 1.3f;                  // and to the one from the future
void count(float& t) { t = t > kStep * 1.001f ? t - kStep : 0; }
// Whether the way from a to b goes through it.
bool passes(const World::Window& v, glm::vec2 a, glm::vec2 b, float margin = 0) {
  const glm::vec2 n = dirOf(v.angle), side{n.y, -n.x};
  const float from = glm::dot(a - v.pos, n), to = glm::dot(b - v.pos, n);
  if (from == 0 || from * to > 0 || glm::distance(a, b) > kStride) return false;
  return std::abs(glm::dot(a + (b - a) * (from / (from - to)) - v.pos, side)) <= v.half + margin;
}
bool passes(const World::Window& v, const Projectile& p) {
  if (p.home || p.effect.wielded) return false;
  const glm::vec2 dir = norm(p.vel, {0, 1});
  return passes(v, p.pos - dir * std::min(p.travelled, p.effect.speed * kStep), p.pos);
}
// The ids of the two worlds are counted apart, so that nothing on the screen is taken for something else.
void rename(Projectile& p) { p.id ^= 1 << 19; if (p.shot) p.shot ^= 1 << 19; }
// How far a body is from the foot of the window.
float apart(const World::Window& v, glm::vec2 p) {
  const glm::vec2 n = dirOf(v.angle), side{n.y, -n.x}, to = p - v.pos;
  return glm::distance(to, side * std::clamp(glm::dot(to, side), -v.half, v.half));
}
}  // namespace

// ---- what is known of the past
bool World::clocked() const { return std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return !f.twin && f.owner < 0 && def(f.self).clock.exists(); }); }
World& World::own(std::shared_ptr<World>& w) {
  if (w.use_count() > 1) w = std::make_shared<World>(*w);
  return *w;
}
// What a bot has in mind. Nothing else follows from it: in a replay its presses are known.
void World::thoughts(Memory& to, const Memory& m) {
  to.level = m.level, to.target = m.target, to.dodged = m.dodged, to.think = m.think, to.seenAge = m.seenAge, to.aimError = m.aimError, to.lead = m.lead, to.strafe = m.strafe, to.strafeTime = m.strafeTime;
  to.pathTime = m.pathTime, to.evade = m.evade, to.stuckTime = m.stuckTime, to.want = m.want, to.seenPos = m.seenPos, to.seenVel = m.seenVel, to.evadeDir = m.evadeDir, to.waypoint = m.waypoint, to.stuckPos = m.stuckPos;
  to.heading = m.heading, to.task = m.task, to.taskPick = m.taskPick, to.arm = m.arm, to.taskTime = m.taskTime, to.taskAim = m.taskAim, to.called = m.called, to.calledTo = m.calledTo, to.perched = m.perched;
  to.visible = m.visible, to.lost = m.lost, to.avoided = m.avoided, to.pick = m.pick, to.attack = m.attack, to.skill = m.skill, to.hopping = m.hopping, to.dashIn = m.dashIn, to.dashOut = m.dashOut, to.swing = m.swing;
}
std::unique_ptr<World> World::bare() const {
  auto w = std::make_unique<World>(*this);
  w->chapters_.clear(), w->passages_.clear(), w->then_ = w->again_ = nullptr;
  w->window_ = {}, w->wanted_ = false, w->script_ = nullptr, w->said_ = {};
  w->events_.clear(), w->pending_.clear();
  return w;
}
void World::chapter() {
  if (phase_ != Phase::Fighting) return;
  if (!chapters_.empty() && int(chapters_.back()->moments.size()) < kChapter) return;
  auto next = std::make_shared<Chapter>();
  std::unique_ptr<World> now = bare();
  for (Memory& m : now->memory_) if (now->fighters_[size_t(&m - now->memory_.data())].brain != Brain::Creature) { const BotLevel level = m.level; thoughts(m, Memory{}), m.level = level; }
  next->first = tick_, next->at = std::move(now);
  chapters_.push_back(std::move(next));
  float back = 0;
  for (const Fighter& f : fighters_) back = std::max(back, def(f.self).clock.exists() ? def(f.self).clock.back : 0.f);
  const int needed = tick_ - int(std::lround(back / kStep)) - 1;      // as many as lead there
  while (chapters_.size() > 1 && chapters_[1]->first <= needed) {
    if (!chapters_[1]->at) { Chapter c = *chapters_[1]; c.at = recall(c.first); chapters_[1] = std::make_shared<const Chapter>(std::move(c)); }
    chapters_.erase(chapters_.begin());
  }
}
const World::Moment* World::moment(int tick) const {
  for (size_t i = chapters_.size(); i-- > 0;)
    if (const Chapter& c = *chapters_[i]; tick >= c.first) return tick - c.first < int(c.moments.size()) ? &c.moments[size_t(tick - c.first)] : nullptr;
  return nullptr;
}
std::shared_ptr<World> World::recall(int tick) const {
  const Chapter* from = nullptr;
  for (const auto& c : chapters_) if (c->at && c->first <= tick) from = c.get();
  if (!from) return nullptr;
  auto w = std::make_shared<World>(*from->at);
  w->course_ = Course::Then;
  while (w->tick_ < tick) {
    const Moment* m = moment(w->tick_);
    if (!m) return nullptr;
    w->script_ = m, w->play(nullptr, 0), w->script_ = nullptr;
  }
  w->events_.clear();
  return w;
}
const Input* World::pressed(int fighter) const { return fighter >= 0 && size_t(fighter) < said_.in.size() ? &said_.in[size_t(fighter)] : nullptr; }
float World::untold(const Fighter& f) const {
  if (course_ != Course::Live) return 0;
  const float back = def(f.self).clock.back;
  return chapters_.empty() ? back : std::max(0.f, back - float(tick_ - chapters_.front()->first) * kStep);
}

// ---- asking
int World::stranger(int fighter) const {
  for (const Fighter& f : fighters_) if (f.twin == 2 && f.owner == fighter) return f.id;
  for (const Fighter& f : fighters_) if (f.twin == 2 && f.owner < 0 && f.team == fighters_[size_t(fighter)].team && f.self == fighters_[size_t(fighter)].self) return f.id;      // it is in there, and nobody's then
  return -1;
}
const Fighter* World::other(const Fighter& f) const {
  for (const Fighter& o : fighters_) if (o.twin == 1 && o.owner == f.id && o.act != Act::Dead) return &o;
  return nullptr;
}
float World::hurry(const Fighter& f) const {
  const ClockDef& c = def(f.self).clock;
  if (!c.exists()) return 0;
  int all = 0;
  for (const Fighter& o : fighters_) if (o.team != f.team && o.act != Act::Dead) {
    if (o.bay == Bay::Later && o.owed > 0 && o.owedTo == f.id) return c.most;      // somebody is gone because of it: that is when to find the best place to wait
    if (!o.lasting.empty()) all += stacks(o, c.index);
  }
  return std::min(c.most, c.faster * float(all));
}
float World::worn(const Fighter& f) const {
  if (f.twin != 1) return 1;
  const Fighter& owner = fighters_[size_t(f.owner)];
  return owner.loan > 0 ? def(owner.self).clock.worn : 1;
}
bool World::timely(const Fighter& f, int slot, int pick) const {
  if (!def(f.self).clock.exists()) return true;
  const std::vector<Effect>& effects = def(f.def).ability(slot, pick).effects;
  const bool one = !f.twin && !other(f) && f.debt <= 0 && !(window_.open && window_.owner == f.id);      // its second seat is free, and it won't leave the world just now
  for (const Effect& e : effects) {
    if (e.kind == EffectKind::Window && f.twin) return false;
    if (e.kind == EffectKind::Window && course_ == Course::Live && (window_.open || again_ || wanted_ || !one || untold(f) > 0)) return false;
    if ((e.kind == EffectKind::Split || e.kind == EffectKind::Borrow || e.kind == EffectKind::Rehearse) && !one) return false;
    if (e.kind == EffectKind::Still && f.still > 0) return false;
  }
  return true;
}
int World::halted(glm::vec2 p, int team) const {
  if (phase_ == Phase::Fighting)
    for (const Fighter& f : fighters_) if (f.still > 0 && f.team != team && f.act != Act::Dead && glm::distance(p, f.stillAt) < f.stillWide) return f.id + 1;
  return 0;
}
float World::drag(const Fighter& f) const {
  if (f.bay == Bay::Then || f.bay == Bay::Later || f.bay == Bay::Planning) return 1;
  const int by = halted(f.pos, f.team);
  return by ? def(fighters_[size_t(by - 1)].self).clock.drag : 1;
}
// For the eyes only. Whatever belongs to one of the two seats belongs to the other one then.
World World::thenFor(int fighter) const {
  World w = *then_;
  const int spare = stranger(fighter);
  if (spare < 0) return w;
  const auto to = [&](int& id) { id = id == fighter ? spare : id == spare ? fighter : id; };
  const auto bits = [&](uint64_t& mask) {
    const uint64_t a = mask >> unsigned(fighter) & 1, b = mask >> unsigned(spare) & 1;
    mask = (mask & ~(uint64_t(1) << unsigned(fighter) | uint64_t(1) << unsigned(spare))) | b << unsigned(fighter) | a << unsigned(spare);
  };
  Fighter &me = w.fighters_[size_t(fighter)], &was = w.fighters_[size_t(spare)];
  std::swap(me, was), std::swap(w.memory_[size_t(fighter)], w.memory_[size_t(spare)]);
  me.id = fighter, me.twin = 0, me.owner = -1, me.brain = fighters_[size_t(fighter)].brain;
  was.id = spare, was.twin = 2, was.owner = fighter, was.brain = Brain::Creature;
  for (Fighter& f : w.fighters_) for (Status& s : f.lasting) to(s.by);
  for (Projectile& p : w.projectiles_) to(p.owner), bits(p.hitMask);
  for (Lob& l : w.lobs_) to(l.owner);
  for (Zone& z : w.zones_) to(z.owner);
  for (Echo& x : w.echoes_) to(x.owner), bits(x.hitMask);
  for (Thing& t : w.things_) to(t.owner);
  for (Board& b : w.boards_) to(b.owner);
  w.events_.clear();
  if (size_t(spare) < w.said_.in.size() && size_t(fighter) < w.said_.in.size()) std::swap(w.said_.in[size_t(fighter)], w.said_.in[size_t(spare)]);
  w.window_ = window_;                           // it can be seen from both sides
  w.window_.inside = true;
  w.tick_ = tick_;
  return w;
}

// ---- the present, the past beside it, and the way from there to here
void World::tide(const Input* byFighter, size_t players, const std::vector<glm::vec2>& before) {
  if (phase_ != Phase::Fighting) return forget();
  if (chapters_.empty()) return;                 // the round has only just begun
  Chapter now = *chapters_.back();
  now.moments.push_back(said_);
  chapters_.back() = std::make_shared<const Chapter>(std::move(now));

  const auto enters = [&](Projectile p, World& to, int owner) {
    rename(p), p.caught = 0;
    if (owner >= 0) p.owner = owner;
    to.projectiles_.push_back(std::move(p));
  };
  const auto tell = [&](EventKind kind, glm::vec2 pos, glm::vec2 dir, float amount, int other) {
    Event e;
    e.kind = kind, e.fighter = window_.owner, e.slot = Slot::Ult, e.pos = pos, e.dir = dir, e.amount = amount, e.other = other;
    events_.push_back(std::move(e));
  };
  if (wanted_) {
    wanted_ = false;
    const int length = int(std::lround(def(fighters_[size_t(window_.owner)].self).clock.back / kStep));
    then_ = recall(tick_ - length);
    passages_.clear();
    if (then_) window_.open = true, window_.since = tick_, window_.until = tick_ + length, tell(EventKind::Opened, window_.pos, dirOf(window_.angle), float(length) * kStep, -1);
    else window_ = {};
  } else if (window_.open) {
    World& then = own(then_);
    const int me = window_.owner, spare = then.stranger(me);
    Fighter& f = fighters_[size_t(me)];
    // From here to there. What has gone in is there from now on, and nowhere else.
    for (Projectile& p : projectiles_)
      if (passes(window_, p)) enters(p, then, -1), window_.touched = true, tell(EventKind::Crossed, p.pos, norm(p.vel, {0, 1}), 1, p.id);
    std::erase_if(projectiles_, [&](const Projectile& p) { return passes(window_, p); });
    // Whoever touches it goes through, and has to step back from it before it takes them again. The key that opened it does the same from anywhere.
    const bool holds = size_t(me) < said_.in.size() && said_.in[size_t(me)].hold[Slot::Ult];
    bool asks = holds && !window_.held;
    window_.held = holds;
    const auto goes = [&](glm::vec2 from, glm::vec2 to) {
      if (asks) return !(asks = false);
      const float far = apart(window_, to);
      if (far > kClear) window_.ready = true;
      return window_.ready && (far < kTouch || passes(window_, from, to, .2f));
    };
    if (!window_.inside && spare >= 0 && f.act != Act::Dead && f.health > 0 && f.bay == Bay::Out && goes(before[size_t(me)], f.pos)) {
      Fighter& there = then.fighters_[size_t(spare)];
      there = f, then.memory_[size_t(spare)] = memory_[size_t(me)];
      there.id = spare, there.owner = -1, there.twin = 2, there.brain = Brain::Human;
      tell(EventKind::Crossed, f.pos, norm(f.pos - before[size_t(me)], dirOf(f.facing)), 1, -1);
      f.bay = Bay::Then, f.vel = f.knock = {0, 0}, f.dashing = false, f.castSlot = -1, f.castTime = 0, f.act = Act::Idle;
      window_.inside = window_.touched = true, window_.ready = false;
      passages_.push_back({tick_, me, f, memory_[size_t(me)], {}});
    }
    // A step of the past, from the same presses as the first time.
    const Moment* m = moment(then.tick_);
    std::vector<Input> in(fighters_.size());
    glm::vec2 was{0};
    if (window_.inside) {
      was = then.fighters_[size_t(spare)].pos;
      if (f.brain == Brain::Bot) in[size_t(spare)] = Ops{then}.decided(then.fighters_[size_t(spare)]);
      else if (size_t(me) < players) in[size_t(spare)] = byFighter[me];
    }
    if (!m) return forget();
    then.script_ = m, then.play(in.data(), in.size()), then.script_ = nullptr;
    if (window_.inside)
      for (Event e : then.events_) {             // as they look to whoever is in there, see thenFor()
        const auto to = [&](int& id) { id = id == me ? spare : id == spare ? me : id; };
        to(e.fighter), to(e.other), e.then = true;
        events_.push_back(std::move(e));
      }
    // And back.
    const bool over = tick_ >= window_.until;
    for (const Projectile& p : then.projectiles_) if (passes(window_, p)) {
      enters(p, *this, p.owner == spare ? me : -1);
      passages_.push_back({tick_, -1, {}, {}, {projectiles_.back()}});
      window_.touched = true;
      tell(EventKind::Crossed, p.pos, norm(p.vel, {0, 1}), 0, projectiles_.back().id);
    }
    std::erase_if(then.projectiles_, [&](const Projectile& p) { return passes(window_, p); });
    if (window_.inside) {
      Fighter& there = then.fighters_[size_t(spare)];
      const bool dead = there.act == Act::Dead || there.health <= 0;
      if (dead || over || (there.bay == Bay::Out && goes(was, there.pos))) {
        const Fighter seat = f;
        const uint8_t order = memory_[size_t(me)].order;
        f = there, memory_[size_t(me)] = then.memory_[size_t(spare)];
        f.id = me, f.owner = -1, f.twin = 0, f.brain = seat.brain, f.home = seat.home;
        memory_[size_t(me)].order = order;
        if (dead) f.health = 0, f.act = Act::Idle;           // and falls here
        else if (overlaps(ground(), f.pos, def(f.def).width() - .005f, true)) f.pos = freeSpot(ground(), f.pos, def(f.def).width());
        passages_.push_back({tick_, me, f, memory_[size_t(me)], {}});
        tell(EventKind::Crossed, f.pos, norm(f.pos - was, dirOf(f.facing)), 0, -1);
        there.act = Act::Dead, there.actTime = 1000, there.owner = me, there.brain = Brain::Creature, there.lasting.clear(), there.bay = Bay::Out;
        window_.inside = window_.ready = false;
      }
    }
    if (over) tell(EventKind::Shut, window_.pos, dirOf(window_.angle), 0, -1);
    if (window_.touched && (!again_ || over)) {
      again_ = then.bare();
      World& a = *again_;
      a.course_ = Course::Again;
      if (spare >= 0) a.fighters_[size_t(spare)].act = Act::Dead, a.fighters_[size_t(spare)].owner = me, a.fighters_[size_t(spare)].brain = Brain::Creature, a.fighters_[size_t(spare)].bay = Bay::Out;
    }
    if (over) window_.open = false, then_ = nullptr;
  }

  if (!again_) return;
  World& a = own(again_);
  for (int n = 0; n < kCatchUp && a.tick_ < tick_; ++n) {
    const Moment* m = moment(a.tick_);
    if (!m) return forget();
    a.script_ = m, a.play(nullptr, 0), a.script_ = nullptr;
    if (a.tick_ > window_.since && a.tick_ <= window_.until) std::erase_if(a.projectiles_, [&](const Projectile& p) { return passes(window_, p); });
    for (const Passage& p : passages_) {
      if (p.tick != a.tick_) continue;
      if (p.seat >= 0) a.fighters_[size_t(p.seat)] = p.body, a.memory_[size_t(p.seat)] = p.mind;
      a.projectiles_.insert(a.projectiles_.end(), p.shot.begin(), p.shot.end());
    }
  }
  if (a.tick_ < tick_) return;
  const std::shared_ptr<World> done = std::move(again_);
  again_ = nullptr;
  retell(*done);
  if (window_.open) return;
  chapters_.clear(), passages_.clear();          // what led to the old present is of no use any more
  window_ = {};
}

// Everything is as if it had always been like that. What the bots have in mind stays, as it is about the present, and so does the score.
void World::retell(const World& changed) {
  const int by = window_.owner;
  std::vector<Event> news;
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter &f = fighters_[i], &g = changed.fighters_[i];
    if ((f.act == Act::Dead && g.act == Act::Dead) || f.bay == Bay::Then || g.bay == Bay::Then || f.def != g.def) continue;
    const bool fell = f.act != Act::Dead && g.act == Act::Dead, rose = f.act == Act::Dead && g.act != Act::Dead;
    if (f.brain == Brain::Creature && (fell || rose)) continue;                // whoever called it sees that by itself
    const float more = std::max(0.f, g.health) - (rose ? 0.f : f.health);
    if (!fell && !rose && std::abs(more) < .5f && glm::distance(f.pos, g.pos) < .2f) continue;
    Event e;
    e.kind = EventKind::Rewritten, e.fighter = f.id, e.other = by, e.slot = Slot::Ult, e.pos = f.pos, e.dir = norm(g.pos - f.pos, dirOf(f.facing)), e.amount = more, e.pick = rose;
    news.push_back(e);
    if (!fell) continue;
    e.kind = EventKind::Death, e.other = changed.memory_[i].lastHitBy, e.pos = g.pos, e.dir = dirOf(g.facing);
    if (e.other >= 0 && fighters_[size_t(e.other)].twin) e.other = by;
    news.push_back(e);
  }
  std::vector<Fighter> fighters = changed.fighters_;
  std::vector<Memory> memory = changed.memory_;
  for (size_t i = 0; i < fighters.size(); ++i) {
    const Fighter& f = fighters_[i];
    if (f.bay == Bay::Then) { fighters[i] = f, memory[i] = memory_[i]; continue; }
    fighters[i].brain = f.brain;
    if (f.brain == Brain::Creature) continue;
    thoughts(memory[i], memory_[i]);
  }
  fighters_ = std::move(fighters), memory_ = std::move(memory);
  projectiles_ = changed.projectiles_, lobs_ = changed.lobs_, zones_ = changed.zones_, echoes_ = changed.echoes_, things_ = changed.things_, noises_ = changed.noises_, late_ = changed.late_;
  boards_ = changed.boards_, orbs_ = changed.orbs_, damage_ = changed.damage_, prize_ = changed.prize_, made_ = changed.made_, rng_ = changed.rng_;
  built_ = changed.built_, builtBy_ = changed.builtBy_, holes_ = changed.holes_, cleared_ = changed.cleared_;
  if (Fighter& f = fighters_[size_t(by)]; f.act != Act::Dead && !f.aloft() && !f.dashing && overlaps(ground(), f.pos, def(f.def).width() - .005f, true)) f.pos = freeSpot(ground(), f.pos, def(f.def).width());      // a wall that he walked through the gap of may never have been broken
  events_.insert(events_.end(), news.begin(), news.end());
}

void World::forget() {
  if (window_.open) {
    if (window_.inside) {                        // the round is over, and everybody stands where they are
      const int me = window_.owner, spare = then_->stranger(me);
      Fighter& f = fighters_[size_t(me)];
      const Fighter seat = f;
      f = then_->fighters_[size_t(spare)], memory_[size_t(me)] = then_->memory_[size_t(spare)];
      f.id = me, f.owner = -1, f.twin = 0, f.brain = seat.brain, f.home = seat.home, f.health = std::max(1.f, f.health);
      f.pos = freeSpot(ground(), f.pos, def(f.def).width());
    }
    Event e;
    e.kind = EventKind::Shut, e.fighter = window_.owner, e.slot = Slot::Ult, e.pos = window_.pos, e.dir = dirOf(window_.angle);
    events_.push_back(std::move(e));
  }
  chapters_.clear(), passages_.clear(), then_ = again_ = nullptr;
  window_ = {}, wanted_ = false;
}

// ---- thrown ahead
void World::Ops::skip(Fighter& f, float seconds, int by) {
  if (f.act == Act::Dead || f.health <= 0 || f.aloft() || w.phase_ != Phase::Fighting) return;
  endDash(f);
  breakOff(f);
  f.vel = f.knock = {0, 0}, f.charging = 0, f.chargeSlot = -1;
  f.bay = Bay::Later, f.bayTime = seconds, f.landing = f.pos;
  f.invulnerable = std::max(f.invulnerable, 2 * kStep);
  Event& e = emit(EventKind::Skipped, f, dirOf(f.facing));
  e.other = by, e.amount = seconds;
}
// No time passes for it: nothing cools down, heals or wears off until it is there again.
void World::Ops::later(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  for (int s = 0; s < kInputSlots; ++s) m.held[s] = m.spent[s] = in.hold[s], m.buffer[s] = m.queue[s] = 0;
  f.vel = f.knock = {0, 0};
  f.invulnerable = std::max(f.invulnerable, 2 * kStep);
  f.bayTime -= kStep;
  if (f.bayTime > kStep / 2 && w.phase_ == Phase::Fighting) return;
  f.bay = Bay::Out, f.bayTime = 0;
  const float width = w.def(f.def).width();
  if (!w.def(f.def).summon.flies && overlaps(w.ground(), f.pos, width - .005f, true)) f.pos = freeSpot(w.ground(), f.pos, width);
  f.invulnerable = std::max(f.invulnerable, .2f);
  emit(EventKind::Rejoined, f, dirOf(f.facing)).amount = f.owed;
  if (f.owed > 0 && f.owedTo >= 0) {             // the two seconds catch up with it
    Effect blow;
    blow.damage = f.owed, blow.type = DamageType::Magical, blow.fx = "paradox_strike", blow.knockback = 2;
    f.invulnerable = 0;
    hits.push_back({f.owedTo, f.id, -1, -dirOf(f.facing), std::move(blow)});
  }
  f.owed = 0, f.owedTo = -1;
}

// ---- its own abilities
Fighter* World::Ops::other(const Fighter& f) {
  for (Fighter& o : w.fighters_) if (o.twin == 1 && o.owner == f.id) return &o;
  return nullptr;
}
Fighter* World::Ops::twin(Fighter& f) {
  Fighter* o = f.twin ? nullptr : other(f);
  if (!o || o->act != Act::Dead) return nullptr;
  const int id = o->id;
  *o = f;
  o->id = id, o->owner = f.id, o->twin = 1, o->brain = Brain::Creature, o->castSlot = -1, o->castTime = 0, o->life = 100, o->act = Act::Idle;
  o->split = o->loan = o->debt = o->planning = o->still = 0, o->recall = -1, o->track.clear();
  w.memory_[size_t(id)] = Memory{};
  return o;
}
void World::Ops::openWindow(Fighter& f) {
  if (w.course_ != Course::Live || w.window_.open || w.again_ || w.wanted_) return;
  const ClockDef& c = w.def(f.self).clock;
  const float far = sweepCircle(w.ground(), f.pos, f.castPoint, .3f, false).t;
  // Everybody looks at the arena from the same side, so it never stands edge on.
  glm::vec2 leaning = f.castDir;
  if (std::abs(leaning.x) > .55f) leaning = norm(glm::vec2(leaning.x < 0 ? -.55f : .55f, leaning.y < 0 ? -.835f : .835f), {0, 1});
  w.window_ = {};
  w.window_.owner = f.id, w.window_.half = c.wide / 2, w.window_.angle = angleOf(leaning);
  w.window_.pos = f.pos + f.castDir * std::max(1.1f, glm::distance(f.pos, f.castPoint) * far);
  w.wanted_ = true;
}
// As long as there is another one of it, or while it is planning, it has only its legs, the weapon and at times the dash.
Input World::Ops::allowed(const Fighter& f, Input in) const {
  const bool two = f.split > 0 || (f.twin == 1 && w.fighters_[size_t(f.owner)].split > 0), planning = f.bay == Bay::Planning;
  if (!two && !planning && f.twin != 1) return in;
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) in.hold[s] = false;
  if (two) in.hold[Slot::Dash] = false;
  std::fill(std::begin(in.use), std::end(in.use), false);
  in.turn = 0;
  return in;
}
void World::Ops::clockwork(Fighter& f, const Input& in) {
  const ClockDef& c = w.def(f.self).clock;
  Memory& m = w.memory_[size_t(f.id)];
  const bool chooses = in.hold[Slot::Skill] && !m.chose;
  m.chose = in.hold[Slot::Skill];
  if (f.still > 0) {
    count(f.still);
    if (in.hold[Slot::Skill3]) f.stillWide = std::max(f.stillWide, std::min(c.widest, f.stillWide + c.grows * kStep));
    if (f.still <= 0) {
      const auto hangs = [&](const auto& s) { return s.caught == f.id + 1; };
      Event& e = emit(EventKind::Stirred, f, dirOf(f.facing), Slot::Skill3);
      e.pos = f.stillAt, e.amount = float(std::count_if(w.projectiles_.begin(), w.projectiles_.end(), hangs) + std::count_if(w.lobs_.begin(), w.lobs_.end(), hangs));
    }
  }
  if (f.split > 0) {
    count(f.split);
    if (f.split <= 0 || chooses) decide(f, in.aim);
  }
  if (f.planning > 0) {
    m.lastHitBy = -1;
    f.invulnerable = std::max(f.invulnerable, 2 * kStep);
    f.track.push_back({f.pos, in.aim, in.move, uint8_t((in.hold[Slot::Attack] ? Fighter::Mark::kShoot : 0) | (in.hold[Slot::Dash] ? Fighter::Mark::kDash : 0))});
    count(f.planning);
    if (f.planning <= 0) enact(f);
  } else if (f.loan > 0) {
    if (const Fighter* o = other(f); !f.planned && o) f.track.push_back({o->pos, o->pos + dirOf(o->facing) * 4.f, o->vel, uint8_t(o->dashing ? Fighter::Mark::kDash : 0)});
    count(f.loan);
    if (f.loan <= 0) giveBack(f);
  } else if (f.debt > 0) {
    retrace(f);
  }
}

// ---- Crossroads
void World::Ops::part(Fighter& f, const Effect& e) {
  Fighter* o = twin(f);
  if (!o) return;
  const glm::vec2 side{f.castDir.y, -f.castDir.x};
  slide(w.ground(), o->pos, side * kApart, w.def(f.def).width());
  f.split = e.duration, f.axis = f.castDir;
  Event& ev = emit(EventKind::Parted, f, f.castDir, f.castSlot);
  ev.other = o->id, ev.amount = e.duration, ev.fx = e.fx;
}
Input World::Ops::reflected(const Fighter& f, const Input& in, glm::vec2 axis) {
  Input out;
  out.move = mirrored(in.move, axis), out.aim = in.aim;
  out.hold[Slot::Attack] = in.hold[Slot::Attack] && f.act != Act::Dead;
  return out;
}
void World::Ops::decide(Fighter& f, glm::vec2 aim) {
  const Fighter* o = w.other(f);
  decide(f, o && glm::distance(o->pos, aim) < glm::distance(f.pos, aim));
}
// Only the body of the other one is gone, with all that happened to it. What it hit stays hit.
void World::Ops::decide(Fighter& f, bool second) {
  Fighter* o = other(f);
  f.split = 0;
  if (!o || o->act == Act::Dead) return;
  const glm::vec2 gone = second ? f.pos : o->pos;
  const float spared = second ? o->health - f.health : f.health - o->health;
  if (second) {
    f.pos = o->pos, f.vel = o->vel, f.knock = o->knock, f.facing = o->facing, f.health = o->health, f.shield = o->shield, f.shielded = o->shielded, f.wound = o->wound;
    f.lasting = o->lasting, f.castSlot = -1, f.castTime = 0;
    sum(f);
  }
  o->act = Act::Dead, o->actTime = 1000, o->health = 0, o->lasting.clear(), o->castSlot = -1, o->dashing = false;
  Memory& m = w.memory_[size_t(f.id)];
  m.held[Slot::Skill] = m.spent[Slot::Skill] = true, m.buffer[Slot::Skill] = m.queue[Slot::Skill] = 0;      // that press was for this
  Event& e = emit(EventKind::Chosen, f, dirOf(f.facing), Slot::Skill);
  e.other = o->id, e.pos = gone, e.pick = second, e.amount = spared;
}
bool World::Ops::spared(Fighter& f) {
  if (!f.twin) {
    const Fighter* o = other(f);
    if (!o || o->act == Act::Dead || o->health <= 0) return false;
    decide(f, true);
    return true;
  }
  Fighter& whose = w.fighters_[size_t(f.owner)];
  if (whose.split > 0 && whose.act != Act::Dead && whose.health > 0) decide(whose, false);
  else if (whose.loan > 0) {                     // it won't come back, so there is nothing to repeat
    whose.loan = whose.debt = 0, whose.track.clear();
    Event& e = emit(EventKind::Left, whose, dirOf(f.facing), Slot::Skill2);
    e.other = f.id, e.pos = f.pos, e.pick = 1;
  }
  f.act = Act::Dead, f.actTime = 1000, f.lasting.clear(), f.castSlot = -1, f.dashing = false;
  return true;
}

// ---- Loan from Tomorrow
void World::Ops::borrow(Fighter& f, const Effect& e) {
  Fighter* o = twin(f);
  if (!o) return;
  const glm::vec2 side{f.castDir.y, -f.castDir.x};
  o->health = std::max(f.health, w.most(f) * .6f), o->lasting.clear(), o->cooldown[Slot::Attack] = 0;
  o->pos = freeSpot(w.ground(), f.pos + (side + f.castDir * .4f) * kBeside, w.def(f.def).width());
  if (w.blocked(f.pos, o->pos, .05f)) o->pos = f.pos;
  sum(*o);
  w.memory_[size_t(o->id)].level = BotLevel::Normal;
  f.loan = e.duration, f.debt = w.def(f.self).clock.due, f.door = o->pos, f.planned = false, f.recall = -1, f.track.clear();
  Event& ev = emit(EventKind::Lent, f, f.castDir, f.castSlot);
  ev.other = o->id, ev.pos = f.door, ev.amount = e.duration, ev.fx = e.fx;
}
// A shot of its weapon: of the one from the future it is noted, and of whoever repeats them it is compared with that.
void World::Ops::noteShot(Fighter& f) {
  if (f.castSlot != Slot::Attack) return;
  if (f.twin == 1) {
    if (Fighter& whose = w.fighters_[size_t(f.owner)]; whose.loan > 0 && !whose.planned && !whose.track.empty()) whose.track.back().keys |= Fighter::Mark::kShot, whose.track.back().aim = f.pos + f.castDir * 4.f;
    return;
  }
  if (f.recall < 0) return;
  for (int i = std::max(0, f.recall - 24); i < std::min(int(f.track.size()), f.recall + 24); ++i) {
    const Fighter::Mark& then = f.track[size_t(i)];
    if (then.keys & Fighter::Mark::kShot && glm::dot(norm(then.aim - then.pos, f.castDir), f.castDir) > .75f) { f.tried = 0; return; }
  }
}
void World::Ops::giveBack(Fighter& f) {
  Fighter* o = other(f);
  if (f.planned) f.debt = 0, f.track.clear();
  if (!o || o->act == Act::Dead) return;
  Event& e = emit(EventKind::Left, f, dirOf(o->facing), Slot::Skill2);
  e.other = o->id, e.pos = o->pos, e.pick = f.planned;
  o->act = Act::Dead, o->actTime = 1000, o->health = 0, o->lasting.clear(), o->castSlot = -1, o->dashing = false;
}
void World::Ops::lapse(Fighter& f, float share, bool never) {
  const float lost = std::clamp(share * w.most(f), 0.f, std::max(0.f, f.health - 1));       // that alone kills nobody
  f.health -= lost;
  Event& e = emit(EventKind::Lapsed, f, dirOf(f.facing), Slot::Skill2);
  e.amount = lost, e.pick = never;
}
// It is in the present all the while: only the way it has to take comes from then.
void World::Ops::retrace(Fighter& f) {
  constexpr int kJudged = 30;                    // steps
  const ClockDef& c = w.def(f.self).clock;
  if (f.recall < 0) {
    count(f.debt);
    if (glm::distance(f.pos, f.door) < c.door && !f.aloft() && !f.track.empty()) {
      f.recall = f.strayed = f.well = 0, f.tried = 100, f.poise = c.wait;
      emit(EventKind::Retracing, f, dirOf(f.facing), Slot::Skill2).amount = float(f.track.size()) * kStep;
    } else if (f.debt <= 0) {
      f.track.clear();
      lapse(f, c.price, true);
    }
    return;
  }
  if (f.poise > 0) return count(f.poise);
  const int n = int(f.track.size());
  const Fighter::Mark& now = f.track[size_t(std::min(f.recall, n - 1))];
  if (glm::distance(f.pos, now.pos) > c.leash) ++f.strayed;
  f.tried = std::min(100.f, f.tried + kStep);
  ++f.recall;
  if (f.recall % kJudged == 0 || f.recall >= n) {
    const int from = (f.recall - 1) / kJudged * kJudged;
    int shots = 0;
    for (int i = from; i < std::min(f.recall, n); ++i) shots += (f.track[size_t(i)].keys & Fighter::Mark::kShot) != 0;
    if (f.recall - from >= kJudged / 2) {
      if (f.strayed <= (f.recall - from) * 2 / 5 && (shots == 0 || f.tried < .8f)) ++f.well;
      else lapse(f, c.lapse, false);
    }
    f.strayed = 0;
  }
  if (f.recall < n) return;
  Event& e = emit(EventKind::Repaid, f, dirOf(f.facing), Slot::Skill2);
  e.amount = float(f.well) / float(std::max(1, (n + kJudged / 2) / kJudged)), e.pos = f.track.back().pos;
  f.debt = 0, f.recall = -1, f.track.clear();
}

// ---- the same the other way round: first the plan, then the second self that does it
void World::Ops::rehearse(Fighter& f, const Effect& e) {
  Fighter* o = twin(f);                          // it keeps what they both begin with
  if (!o) return;
  o->bay = Bay::Later, o->bayTime = e.duration + 1;
  f.bay = Bay::Planning, f.planning = e.duration, f.door = f.pos, f.planned = true, f.track.clear();
  emit(EventKind::Rehearsing, f, dirOf(f.facing), f.castSlot).amount = e.duration;
}
void World::Ops::enact(Fighter& f) {
  Fighter* o = other(f);
  f.planning = 0, f.bay = Bay::Out;
  if (!o || o->act == Act::Dead) return;
  Memory& m = w.memory_[size_t(f.id)];
  o->bay = Bay::Out, o->bayTime = 0, o->invulnerable = .2f;
  endDash(f), breakOff(f);
  f.pos = o->pos, f.vel = f.knock = {0, 0}, f.facing = o->facing, f.invulnerable = .2f, f.act = Act::Idle;
  std::copy(std::begin(o->cooldown), std::end(o->cooldown), f.cooldown), std::copy(std::begin(o->stock), std::end(o->stock), f.stock);
  std::fill(std::begin(m.buffer), std::end(m.buffer), 0.f), std::fill(std::begin(m.queue), std::end(m.queue), 0.f);
  f.loan = float(f.track.size()) * kStep;
  emit(EventKind::Enacted, f, dirOf(f.facing), Slot::Skill2).other = o->id;
}

// ---- Stopped Minute
void World::Ops::still(Fighter& f, const Effect& e) {
  f.still = e.duration, f.stillWide = e.radius, f.stillAt = f.pos;
  Event& ev = emit(EventKind::Stilled, f, f.castDir, f.castSlot);
  ev.pos = f.stillAt, ev.amount = e.duration, ev.fx = e.fx;
}
// Whatever has been stopped hangs there until that bubble is over, even if the bubble has moved off it. So one look tells what still comes, and all of it comes at once.
bool World::Ops::holds(uint8_t& caught, int owner, int team, int slot, glm::vec2 pos, glm::vec2 way) {
  if (caught) {
    const Fighter& by = w.fighters_[size_t(caught - 1)];
    if (by.still > 0 && by.act != Act::Dead && w.phase_ == Phase::Fighting) return true;
    caught = 0;
  }
  const int by = w.halted(pos, team);
  if (!by) return false;
  caught = uint8_t(by);
  Event& e = emit(EventKind::Caught, w.fighters_[size_t(owner)], way, slot);
  e.pos = pos, e.other = by - 1;
  return true;
}
bool World::Ops::stops(Projectile& p) {
  const int by = p.caught;
  if (p.home) return false;
  if (holds(p.caught, p.owner, p.team, p.slot, p.pos, norm(p.vel, {0, 1}))) return true;
  if (const Fighter* f = unwinds(by); f && !p.effect.wielded) {
    p.vel = -p.vel, p.climb = -p.climb, p.effect.range = p.travelled + 2.5f, p.travelled = 0, p.hitMask = 0, p.side = 0, p.shot = 0;
    p.effect.damage *= w.def(f->self).clock.returned, p.effect.execute = p.effect.mate = 0;
    p.owner = f->id, p.team = f->team, p.slot = Slot::Skill3, p.id = w.newId(f->id), p.sent = uint8_t(std::min(250, p.sent + 1));
  }
  return false;
}
bool World::Ops::stops(Lob& l) {
  const int by = l.caught;
  const glm::vec2 at = l.pos();
  if (holds(l.caught, l.owner, l.team, l.slot, at, norm(l.to - l.from, {0, 1}))) return true;
  if (const Fighter* f = unwinds(by)) {
    const float share = w.def(f->self).clock.returned;
    l.to = l.from, l.from = at, l.time = 0, l.flight = std::max(.3f, glm::distance(l.from, l.to) / l.effect.speed);
    l.effect.damage *= share, l.effect.burnDamage *= share;
    l.owner = f->id, l.team = f->team, l.slot = Slot::Skill3, l.id = w.newId(f->id), l.sent = uint8_t(std::min(250, l.sent + 1));
  }
  return false;
}
// Whose bubble it was, if that has run its course: then everything in it goes back the way it came, and is theirs.
const Fighter* World::Ops::unwinds(int caught) const {
  if (!caught || w.phase_ != Phase::Fighting) return nullptr;
  const Fighter& by = w.fighters_[size_t(caught - 1)];
  return by.act != Act::Dead && w.def(by.self).clock.returned > 0 ? &by : nullptr;
}

// What a second self does by itself: what was planned, or else what a bot does that plays its fighter.
Input World::Ops::lent(const Fighter& self, const Fighter& owner) {
  Input in;
  in.aim = self.pos + dirOf(self.facing);
  if (owner.loan <= 0 || self.bay != Bay::Out) return in;
  if (owner.planned) {
    const int n = int(owner.track.size()), at = std::clamp(n - int(std::lround(owner.loan / kStep)), 0, n - 1);
    if (n == 0) return in;
    const Fighter::Mark& now = owner.track[size_t(at)];
    in.move = now.move, in.aim = now.aim;
    in.hold[Slot::Attack] = now.keys & Fighter::Mark::kShoot, in.hold[Slot::Dash] = now.keys & Fighter::Mark::kDash;
    return in;
  }
  in = think(self);
  play(self, in), press(self, in);
  return in;
}

// ---- a bot
Input World::Ops::decided(const Fighter& f) {
  Input in = think(f);
  play(f, in), press(f, in), accompany(f, in), level(f, in);
  if (w.def(f.self).clock.exists()) wind(f, in);
  spare(f, in);
  return in;
}
void World::Ops::wind(const Fighter& self, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting || self.bay != Bay::Out) return;
  const float dist = glm::distance(m.seenPos, self.pos), width = w.def(self.def).width() - .03f;
  const auto press = [&](int s) { in.hold[s] = !m.held[s]; };
  const auto can = [&](int s) { return self.castSlot < 0 && w.ability(self, s).exists() && w.ready(self, s) && !m.held[s]; };
  const auto walk = [&](glm::vec2 goal) {
    if (!sweepCircle(w.ground(), self.pos, goal, width, true).hit) m.waypoint = goal, m.pathTime = 0;
    else if ((m.pathTime -= kStep) <= 0 || glm::distance(self.pos, m.waypoint) < .3f) m.pathTime = .2f, m.waypoint = waypoint(self.pos, goal, width);
    in.move = norm(m.waypoint - self.pos, in.move), in.hold[Slot::Dash] = false;
  };
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) in.hold[s] = false;
  if (const Window& v = w.window_; v.open && v.owner == self.id && !v.inside && w.windowLeft() > 1.2f && m.evade <= 0) {
    const glm::vec2 n = dirOf(v.angle);
    walk(v.pos - n * (glm::dot(self.pos - v.pos, n) > 0 ? .8f : -.8f));
    return;
  }
  if (self.split > 0) {
    const Fighter* o = w.other(self);
    if (!o) return;
    const bool better = o->health > self.health, clear = std::abs(o->health - self.health) > w.most(self) * .2f;
    if (self.split < .25f || clear) in.aim = better ? o->pos : self.pos + norm(self.pos - o->pos, {0, 1}), in.hold[Slot::Skill] = !m.chose;
    return;
  }
  if (self.recall >= 0) {                        // does it all again
    if (self.poise > 0) return walk(self.track.front().pos);
    const int n = int(self.track.size());
    const Fighter::Mark& next = self.track[size_t(std::min(self.recall + 6, n - 1))];
    const glm::vec2 to = next.pos - self.pos;
    in.move = glm::length(to) > .12f ? norm(to, {0, 1}) * std::min(1.f, glm::length(to) * 2) : glm::vec2(0);
    in.hold[Slot::Dash] = glm::length(to) > 1.6f && can(Slot::Dash);
    for (int i = self.recall; i < std::min(self.recall + 20, n); ++i) if (self.track[size_t(i)].keys & Fighter::Mark::kShot) in.hold[Slot::Attack] = true;
    return;
  }
  if (self.debt > 0 && self.loan <= 0 && (self.debt < 3.2f || !m.visible) && m.evade <= 0) return walk(self.door);
  if (self.still > 0) {                          // wider, if that gets hold of somebody
    if (const float off = glm::distance(m.seenPos, self.stillAt); off > self.stillWide - .5f && off < self.stillWide + 1.5f) in.hold[Slot::Skill3] = true;
  }
  if (!m.visible || !m.skill || self.blinded > .3f || self.planning > 0 || self.still > 0) return;
  if (can(Slot::Ult) && dist < 10) return press(Slot::Ult);
  if (can(Slot::Skill3) && dist < w.ability(self, Slot::Skill3).effects.front().radius + 2 && m.pick == 2) return press(Slot::Skill3);
  if (const int choices = w.def(self.def).choices(Slot::Skill2); choices > 1 && self.castSlot < 0 && self.debt <= 0 && self.rack[Slot::Skill2][self.pick[Slot::Skill2]] > 0) {      // the other one may be ready
    if (const int next = (self.pick[Slot::Skill2] + 1) % choices; self.rack[Slot::Skill2][next] <= 0) in.turn = 1;
  }
  if (can(Slot::Skill2) && dist < 9 && m.pick != 0) return press(Slot::Skill2);
  if (can(Slot::Skill) && dist < 8 && m.pick != 1) return press(Slot::Skill);
}
}  // namespace vor
