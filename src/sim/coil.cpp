#include "ops.h"
#include <algorithm>
#include <cmath>
// Somebody with a long body, see CoilDef: how it crawls, what its body does, the orbs it lives on, and how a bot plays it.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kEps = 1e-4f, kTwoPi = 6.2831853f, kLink = Fighter::kLink;
constexpr float kNeck = .3f;          // the first metres behind the skull neither hurt nor shield
constexpr float kGrown = 80;          // a bot dares more from this size on
constexpr float kSnout = .72f;        // how thick a long head is at its tip, of its radius
constexpr float kShut = .15f;         // the plates around the head when it is shut
constexpr float kOver = .6f;          // seconds that anybody has at least to climb over the body once it has hurt them
constexpr float kBreath = 1.5f;       // orbs it has to have to begin a sprint
constexpr float kLeap = 1.6f;         // a head that is this far from its body was moved there by something
constexpr float kOrbSpeed = 9, kGrind = .5f;
constexpr size_t kMostOrbs = 1200;
glm::vec2 closest(glm::vec2 a, glm::vec2 b, glm::vec2 p) {
  const glm::vec2 ab = b - a;
  const float l = glm::dot(ab, ab);
  return l < 1e-8f ? a : a + ab * std::clamp(glm::dot(p - a, ab) / l, 0.f, 1.f);
}
glm::vec2 turned(glm::vec2 v, float a) { return {v.x * cosOf(a) - v.y * sinOf(a), v.y * cosOf(a) + v.x * sinOf(a)}; }
// The place on the body, neck aside, that is closest to p, and how far behind the head it is. Below zero if there is no body yet.
float nearestScale(const Fighter& f, glm::vec2 p, glm::vec2& at, float neck) {
  float where = -1, best = 1e9f, far = glm::distance(f.pos, f.trail.front());
  for (size_t i = 0; i + 1 < f.trail.size(); ++i, far += kLink) {
    if (far < neck) continue;
    const glm::vec2 c = closest(f.trail[i], f.trail[i + 1], p);
    if (const float d = glm::dot(p - c, p - c); d < best) best = d, at = c, where = far;
  }
  return where;
}
}  // namespace

float World::length(const Fighter& f) const {
  if (f.trail.empty()) return 0;
  const CoilDef& c = def(f.def).coil;
  return std::min(c.at(c.length, f.bulk), glm::distance(f.pos, f.trail.front()) + float(f.trail.size() - 1) * kLink);
}
World::Skull World::skull(const Fighter& f) const {
  const CoilDef& c = def(f.def).coil;
  if (c.ahead[1] <= 0 && c.behind[1] <= 0) return {f.pos, f.pos};
  const auto to = [&](float far) { const glm::vec2 end = f.pos + dirOf(f.facing) * far; return f.pos + (end - f.pos) * sweepCircle(ground(), f.pos, end, .1f, false).t; };
  return {to(-c.at(c.behind, f.bulk)), to(c.at(c.ahead, f.bulk))};
}
glm::vec2 World::flesh(const Fighter& f, glm::vec2 p) const {
  if (!def(f.def).coil.exists()) return f.pos;
  const Skull s = skull(f);
  const glm::vec2 at = closest(s.back, s.front, p);
  return at - norm(p - at, {0, 0}) * (def(f.def).radius - cheek(f, at));      // the head is slimmer than what everybody takes for the radius
}
bool World::brushes(glm::vec2 a, glm::vec2 b, float radius, const Fighter& f, float& t, float share) const {
  if (!def(f.def).coil.exists()) return sweepHits(a, b, radius, f.pos, def(f.def).radius * share, t);
  const Skull s = skull(f);
  const int n = std::max(1, int(std::ceil(glm::distance(s.back, s.front) / .15f)));
  bool any = false;
  for (int i = 0; i <= n; ++i) {
    const glm::vec2 p = s.back + (s.front - s.back) * (float(i) / float(n));
    if (float at = 0; sweepHits(a, b, radius, p, cheek(f, p) * share, at) && (!any || at < t)) t = at, any = true;
  }
  return any;
}
// From the middle line of the head to its side, at a point of that line.
float World::cheek(const Fighter& f, glm::vec2 at) const {
  const CharacterDef& d = def(f.def);
  const float wide = d.coil.head[1] > 0 ? d.coil.at(d.coil.head, f.bulk) : d.radius;
  return wide * (1 - (1 - kSnout) * std::clamp(glm::dot(at - f.pos, dirOf(f.facing)) / std::max(.1f, d.coil.at(d.coil.ahead, f.bulk)), 0.f, 1.f));
}
float World::thickness(const Fighter& f, float far) const {
  const CoilDef& c = def(f.def).coil;
  const float behind = c.at(c.behind, f.bulk);
  return thickness(f) * coilShape((far - behind) / std::max(.1f, length(f) - behind));
}
glm::vec2 World::along(const Fighter& f, float far) {
  glm::vec2 from = f.pos;
  for (const glm::vec2& p : f.trail) {
    const float d = glm::distance(from, p);
    if (far <= d) return d > 1e-5f ? from + (p - from) * (far / d) : p;
    far -= d, from = p;
  }
  return from;
}
const Fighter* World::scales(int team, glm::vec2 from, glm::vec2 to, float radius, float& at, glm::vec2& normal) const {
  const Fighter* first = nullptr;
  at = 1;
  for (const Fighter& f : fighters_) {
    if (f.trail.empty() || f.team == team || f.act == Act::Dead || f.aloft()) continue;
    const float neck = f.hood > 0 ? 0.f : def(f.def).coil.at(def(f.def).coil.behind, f.bulk) + kNeck;
    float far = glm::distance(f.pos, f.trail.front());
    const auto meets = [&](glm::vec2 p, float wide) {
      if (glm::dot(to - from, p - from) > 0)                       // what flies away from it is let go
        if (float t = 0; sweepHits(from, to, radius, p, wide, t) && t < at) at = t, first = &f, normal = norm(from + (to - from) * t - p, norm(from - to, {0, 1}));
    };
    if (float t = 0; f.hood > 0 && brushes(from, to, radius + kShut, f, t)) {
      const glm::vec2 way = from + (to - from) * t, p = flesh(f, way);
      if (glm::dot(to - from, p - from) > 0 && t < at) at = t, first = &f, normal = norm(way - p, norm(from - to, {0, 1}));
    }
    for (const glm::vec2& p : f.trail) {
      if (far >= neck) meets(p, thickness(f, far));
      far += kLink;
    }
  }
  return first;
}

// Always onwards. The aim, or the move keys if any is down, only says which way it turns.
void World::Ops::crawl(Fighter& f, const Input& in, bool canAct) {
  const CharacterDef& d = w.def(f.def);
  const CoilDef& c = d.coil;
  const bool can = canAct && f.rooted <= 0, was = f.sprinting;
  const Effect& sprint = d.abilities[Slot::Dash].effects.front();
  blow(f);
  f.sprinting = can && w.anchored(f) <= 0 && w.phase_ == Phase::Fighting && (in.hold[Slot::Dash] || in.hold[Slot::Attack]) && f.bulk > (was ? 0.f : kBreath);
  if (f.sprinting) {
    const float cost = std::min(f.bulk, float(sprint.amount) * kStep * (1 - std::clamp(w.stats(f).dash, 0.f, .6f)));
    f.bulk -= cost, f.spilt += cost * c.left;
    if (f.spilt >= 1) f.spilt -= 1, drop(World::along(f, 1000), 1);
  }
  if (f.sprinting != was) emit(EventKind::Sprinted, f, dirOf(f.facing), Slot::Dash).amount = float(f.sprinting);
  if (f.sprinting && !was) trigger(f, When::Dash);
  if (f.sprinting && !was && f.cue) offScript(f, Slot::Dash);
  if (can) {
    const glm::vec2 to = glm::length(in.move) > .1f ? in.move : in.aim - f.pos;
    if (glm::length(in.move) > .1f || glm::length(to) > .4f) face(f, to, c.at(c.turn, f.bulk));      // a pointer on the head itself says nothing
  }
  const float fast = can ? gait(f) * (f.sprinting ? sprint.speed : 1.f) : 0.f, now = glm::length(f.vel);
  const float next = now + std::clamp(fast - now, -d.speed * 9 * kStep, d.speed * 7 * kStep);
  f.vel = dirOf(f.facing) * next;
  if (const glm::vec2 snout = f.pos + dirOf(f.facing) * c.at(c.ahead, f.bulk); c.ahead[1] > 0)      // it doesn't push its snout into a wall, but slides along
    if (const Sweep s = sweepCircle(w.ground(), f.pos, snout, w.cheek(f, snout), true); s.hit) f.vel -= s.normal * std::min(0.f, glm::dot(f.vel, s.normal));
  glm::vec2 ran = f.vel;                         // a wall takes the way, not the will
  slide(w.ground(), f.pos, (f.vel + f.knock) * kStep, d.width(), &ran, &f.knock);
  f.knock *= .8607079764f;                       // as in move()
  if (glm::length(f.knock) < .05f) f.knock = {0, 0};
  drag(f);
}

// Backwards from where it stands, along walls and with a few bends.
void World::Ops::uncoil(Fighter& f) {
  const CoilDef& c = w.def(f.def).coil;
  f.trail.assign(1, f.pos);
  float angle = f.facing + kTwoPi * .5f;
  glm::vec2 p = f.pos;
  for (int n = int(std::ceil(c.at(c.length, f.bulk) / kLink)); n > 0; --n) {
    const float bend = .11f * sinOf(std::remainder(float(f.trail.size()) * .27f, kTwoPi));
    glm::vec2 best = p;
    for (const float off : {0.f, .5f, -.5f, 1.f, -1.f, 1.7f, -1.7f, 2.4f, -2.4f}) {
      glm::vec2 to = p;
      slide(w.ground(), to, dirOf(angle + bend + off) * kLink, .3f);
      if (glm::distance(to, p) > glm::distance(best, p) + .02f) best = to;
      if (glm::distance(best, p) > kLink * .9f) break;
    }
    if (glm::distance(best, p) < kLink * .5f) break;       // the rest follows as soon as it crawls
    angle = angleOf(norm(best - p, dirOf(angle)));
    p += dirOf(angle) * kLink;
    f.trail.push_back(p);
  }
}

void World::Ops::coil(Fighter& f) {
  const CoilDef& c = w.def(f.def).coil;
  if (f.act == Act::Dead) {
    if (f.actTime <= kStep * 1.5f && !f.trail.empty()) for (float far = .5f; far < w.length(f); far += 1.f) drop(World::along(f, far), .5f);      // food for another one like it
    return;
  }
  if (f.trail.empty() || glm::distance(f.pos, f.trail.front()) > kLeap) uncoil(f);
  while (glm::distance(f.pos, f.trail.front()) >= kLink) f.trail.insert(f.trail.begin(), f.trail.front() + norm(f.pos - f.trail.front(), {0, 1}) * kLink);
  if (const size_t most = size_t(std::ceil(c.at(c.length, f.bulk) / kLink)) + 1; f.trail.size() > most) f.trail.resize(most);
  f.stung.resize(w.fighters_.size(), 0.f);
  for (float& t : f.stung) t = std::max(0.f, t - kStep);
  f.grind = std::max(0.f, f.grind - kStep), f.hood = std::max(0.f, f.hood - kStep);
  if (w.phase_ != Phase::Fighting || f.aloft()) return;

  Effect touch = w.def(f.def).abilities[Slot::Attack].effects.front();
  touch.damage *= w.touch(f);
  const float neck = c.at(c.behind, f.bulk) + kNeck;
  const float again = std::max(kOver, c.again / (1 + w.stats(f).rate));
  for (Fighter& t : w.fighters_) {
    if (t.team == f.team || t.act == Act::Dead || t.up() || t.aloft() || t.entering > 0 || w.def(t.def).summon.flies) continue;
    // Whoever has paid for it may climb over: it holds nobody up, so that it can't lock anybody in.
    float& wait = f.stung[size_t(t.id)];
    if (wait > 0 || !canHit(f.team, t)) continue;
    const float wide = w.def(t.def).radius;
    glm::vec2 at = f.pos;
    bool met = f.hood > 0 && glm::distance(at = w.flesh(f, t.pos), t.pos) < wide + w.def(f.def).radius + kShut;
    if (!met) if (const float far = nearestScale(f, t.pos, at, neck); far >= 0) met = glm::distance(at, t.pos) < wide + w.thickness(f, far);
    if (met) wait = again, hits.push_back({f.id, t.id, Slot::Attack, norm(t.pos - at, dirOf(f.facing)), touch});
  }
  if (f.grind > 0) return;                       // what others have built gives way
  for (Thing& t : w.things_) {
    if (t.gone || t.team == f.team || w.kind(t).health <= 0) continue;
    glm::vec2 at = w.skull(f).front;
    bool met = glm::distance(nearest(t, at), at) < w.def(f.def).radius + .12f || glm::distance(nearest(t, f.pos), at = f.pos) < w.def(f.def).radius + .12f;
    if (!met) if (const float far = nearestScale(f, t.pos, at, neck); far >= 0) met = glm::distance(nearest(t, at), at) < w.thickness(f, far) + .05f;
    if (met && strike(t, f, touch.damage, nearest(t, at), norm(t.pos - at, dirOf(f.facing)))) f.grind = kGrind;
  }
  for (Crate& c : w.crates_) {
    const auto meets = [&](glm::vec2 at, float wide) { return glm::distance(at, c.pos) < wide + Crate::kRadius + .12f; };
    glm::vec2 at = w.skull(f).front;
    const float wide = w.def(f.def).radius;
    if (!c.gone && (meets(at, wide) || meets(at = f.pos, wide)) && smash(c, {Force::Blade, 1, f.id, Slot::Attack}, touch.damage, at, norm(c.pos - at, dirOf(f.facing)))) f.grind = kGrind;
  }
}

void World::Ops::drag(Fighter& f) {
  if (f.castSlot < 0 || w.phase_ != Phase::Fighting) return;
  for (const Effect& each : w.castEffects(f)) {
    if (each.kind != EffectKind::Drag || f.castTime < each.at - kEps || f.castTime >= each.at + each.duration - kEps) continue;
    const Effect e = scaled(each, w.extent(f, f.castSlot));
    for (Fighter& t : w.fighters_) {
      if (!canHit(f.team, t) || t.up() || t.aloft() || t.dashing || w.def(t.def).summon.boss) continue;
      const glm::vec2 way = w.flesh(f, t.pos) - t.pos;           // the nearest part of the head
      const float far = glm::length(way), gap = far - w.def(f.def).radius - w.def(t.def).radius;
      if (gap <= 0 || glm::distance(f.pos, t.pos) > e.range + w.def(t.def).radius || !w.clearSight(f.pos, t.pos)) continue;
      const glm::vec2 step = way * (std::min(gap, e.speed * kStep) / far);
      if (w.def(t.def).summon.flies) t.pos += step; else slide(w.ground(), t.pos, step, w.def(t.def).width());
      w.memory_[size_t(t.id)].lastHitBy = f.id;
    }
  }
}

const Effect* World::storm(const Fighter& f, int* slot) const {
  for (int s = 0; s < kInputSlots; ++s) for (const Effect& e : def(f.def).ability(s, f.pick[s]).effects) if (e.kind == EffectKind::Storm) { if (slot) *slot = s; return &e; }
  return nullptr;
}
float World::stormReach(const Fighter& f) const { int slot = 0; const Effect* e = storm(f, &slot); return e ? scaled(*e, extent(f, slot)).range : 0.f; }
const Fighter* World::stormOver(const Fighter& f) const {
  for (const Fighter& o : fighters_) if (o.storm > 0 && o.team != f.team && glm::distance(o.pos, f.pos) < stormReach(o) + def(f.def).radius) return &o;
  return nullptr;
}
// It blows one way, for its owner as well. Who can't give way any more is ground against whatever stands there.
void World::Ops::blow(Fighter& f) {
  if (f.storm <= 0) return;
  int slot = Slot::Ult;
  const Effect* blows = w.storm(f, &slot);
  if (f.act == Act::Dead || w.phase_ != Phase::Fighting || !blows || f.bay != Bay::Out) return void(f.storm = 0);
  f.storm = std::max(0.f, f.storm - kStep);
  f.scoured.resize(w.fighters_.size(), 0.f);
  const Effect& e = *blows;
  const bool carried = w.def(f.def).coil.exists();         // who has no such body flies against its own wind
  const float reach = w.stormReach(f);
  const glm::vec2 step = f.wind * (e.speed * kStep);
  for (Fighter& t : w.fighters_) {
    if (t.id == f.id ? !carried || f.dashing || f.aloft() || f.rooted > 0 : !canHit(f.team, t) || t.up() || t.aloft() || t.dashing || t.entering > 0 || w.def(t.def).summon.boss) continue;
    if (t.id != f.id && glm::distance(t.pos, f.pos) > reach + w.def(t.def).radius) continue;
    if (w.def(t.def).summon.flies) { t.pos += step; continue; }
    const glm::vec2 before = t.pos;
    slide(w.ground(), t.pos, step, w.def(t.def).width());
    if (t.id == f.id) continue;
    w.memory_[size_t(t.id)].lastHitBy = f.id;
    float& pressed = f.scoured[size_t(t.id)];
    if (glm::dot(t.pos - before, f.wind) > .35f * glm::length(step)) continue;
    pressed += kStep;
    if (pressed >= kScour) pressed -= kScour, hits.push_back({f.id, t.id, slot, f.wind, e, false, false, true});
  }
}

void World::Ops::drop(glm::vec2 pos, float worth) {
  if (w.orbs_.size() >= kMostOrbs * 2) return;
  Orb o;
  o.pos = pos, o.worth = worth, o.look = uint8_t(random() * 255.f);
  w.orbs_.push_back(o);
}

// They lie everywhere from the start, and eaten ones turn up again somewhere else after a while.
void World::Ops::orbs() {
  float apart = 0;
  for (const Fighter& f : w.fighters_) if (const CoilDef& c = w.def(f.def).coil; c.exists() && f.brain != Brain::Creature) apart = c.apart;
  const std::vector<glm::vec2>& open = w.fixed_->open;
  if (apart <= 0 || open.empty()) return;
  const float cell = w.fixed_->gridCell;
  const size_t wanted = std::clamp(size_t(float(open.size()) * cell * cell / (apart * apart)), size_t(12), kMostOrbs);
  const auto add = [&] {
    const size_t i = std::min(open.size() - 1, size_t(random() * float(open.size())));
    const float x = random(-.5f, .5f), y = random(-.5f, .5f);
    drop(open[i] + glm::vec2(x, y) * cell, 1);
  };
  if (w.orbs_.empty()) {
    w.orbs_.reserve(wanted + 32);
    while (w.orbs_.size() < wanted) add();
    for (Orb& o : w.orbs_) o.age = 10;
  } else if (w.phase_ == Phase::Fighting && w.orbs_.size() < wanted && random() < float(wanted - w.orbs_.size()) * .0014f) {
    add();                                       // each comes back after about twelve seconds
  }
  for (Orb& o : w.orbs_) o.age += kStep;
  if (w.phase_ != Phase::Fighting) return;
  for (Fighter& f : w.fighters_) {
    const CoilDef& c = w.def(f.def).coil;
    if (!c.exists() || f.act == Act::Dead || f.aloft()) continue;
    const float mouth = w.def(f.def).radius;
    const glm::vec2 jaws = w.skull(f).front;
    std::erase_if(w.orbs_, [&](Orb& o) {
      const glm::vec2 way = jaws - o.pos;          // it comes from anywhere around the head, and is eaten at the front
      const float far = glm::length(way), wide = mouth + .12f * std::sqrt(o.worth);
      if (o.age < .12f || (far > wide && glm::distance(w.flesh(f, o.pos), o.pos) > c.reach + wide)) return false;
      if (far > wide) { o.pos += way * (std::min(far, (kOrbSpeed + glm::length(f.vel)) * kStep) / far); return false; }
      f.bulk = std::min(c.most, f.bulk + o.worth);
      Event& e = emit(EventKind::Ate, f, dirOf(f.facing));
      e.pos = o.pos, e.amount = o.worth;
      return true;
    });
  }
}

// Eats while nobody is near, then circles the opponent so that its body closes around them, and drags in whoever keeps away.
void World::Ops::slither(const Fighter& self, const Fighter& foe, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const float full = self.bulk / std::min(me.coil.most, kGrown), body = me.width() - .03f, dist = glm::distance(m.seenPos, self.pos), snout = me.coil.at(me.coil.ahead, self.bulk);
  const glm::vec2 ahead = dirOf(self.facing);
  glm::vec2 want = ahead;
  const glm::vec2 apart = norm(self.pos - m.seenPos, ahead);
  const bool shy = m.visible && full < .9f && dist < 10 && self.storm <= 0;       // not large enough yet to risk its long head: it eats with its back to them, as shots stop at the body
  const bool hunts = m.visible && !shy && dist < 14;
  const auto clear = [&](glm::vec2 to) { return !sweepCircle(w.ground(), self.pos, to, body, true).hit; };
  if (hunts && clear(m.seenPos)) {
    m.pathTime = 0;
    float blade = 0;                             // the head stays out of its reach
    for (const Effect& e : w.ability(foe, Slot::Attack).effects) if (e.kind == EffectKind::MeleeCone) blade = std::max(blade, e.range);
    const glm::vec2 foePos = m.seenPos + m.seenVel * (.25f * m.lead), off = self.pos - foePos, out = norm(off, -ahead);
    const float far = glm::length(off), ring = blade > 0 ? std::clamp(w.length(self) / 6.6f, blade + .9f + snout * .7f, blade + 2.f + snout * .7f) : std::clamp(w.length(self) / 7.2f, 1.f, 1.8f);
    glm::vec2 round{out.y, -out.x};
    if (const float turns = glm::dot(round, ahead); std::abs(turns) > .15f ? turns < 0 : m.strafe < 0) round = -round;
    want = round + out * std::clamp((ring - far) * .8f, -2.2f, 1.2f);
    in.hold[Slot::Dash] = m.attack && full > .2f && (self.sprinting || full > .35f) && far > ring + .4f && far < 9;
  } else if (shy) {
    want = apart + ahead * .4f;
    in.hold[Slot::Dash] = dist < 4;
  } else if (m.visible || full > .8f) {         // big enough to go looking for somebody
    m.pathTime -= kStep;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .6f) m.pathTime = .25f, m.waypoint = waypoint(self.pos, m.seenPos, body);
    want = m.waypoint - self.pos;
  }
  if (!hunts || full < .5f) {                    // food on the way, and any food at all while it is small
    const Orb* best = nullptr;
    float least = hunts ? 2.2f : full > .8f ? 4.f : 16.f;
    for (const Orb& o : w.orbs_) {
      const glm::vec2 to = o.pos - self.pos;
      const float d = glm::length(to), cost = d * (1.6f - .6f * glm::dot(norm(to, ahead), ahead)) - o.worth * .5f;
      if (shy && glm::dot(norm(to, ahead), apart) < (dist < 5 ? .5f : 0.f)) continue;
      if (cost < least && (d > 2.2f || glm::dot(to, ahead) > 0) && clear(o.pos)) best = &o, least = cost;
    }
    if (best) want = best->pos - self.pos;
  }
  // The way closest to that which doesn't lead into a wall.
  const float angle = angleOf(norm(want, ahead));
  glm::vec2 way = dirOf(angle);
  for (const float off : {0.f, .35f, -.35f, .7f, -.7f, 1.05f, -1.05f, 1.5f, -1.5f, 2.1f, -2.1f}) {
    const glm::vec2 d = dirOf(angle + off * m.strafe);
    if (clear(self.pos + d * 1.3f)) { way = d; break; }
  }
  in.move = way, in.aim = self.pos + way * 4.f;
  if (self.castSlot >= 0 || !m.skill) return;
  // Shut in time: for a shot that is about to arrive, or a blow that has begun.
  const auto threatened = [&] {
    for (const Projectile& p : w.projectiles_) if (p.team != self.team && glm::length(p.vel) > 1 && p.travelled > glm::length(p.vel) * .18f) {
      const glm::vec2 way = self.pos - p.pos, dir = norm(p.vel, ahead);
      const float along = glm::dot(way, dir);
      if (along > 0 && along < glm::length(p.vel) * .4f && std::abs(way.x * dir.y - way.y * dir.x) < me.radius + p.radius + .3f + snout * .5f) return true;
    }
    if (!m.visible || foe.castSlot < 0 || foe.castTime < .1f || foe.castTime > w.casting(foe).castTime) return false;
    for (const Effect& e : w.castEffects(foe)) if ((e.kind == EffectKind::MeleeCone && dist < e.range + me.radius + .5f + snout * .5f) || (e.kind == EffectKind::Dash && e.hitOnPass && dist < e.range)) return true;
    return false;
  };
  // Where a storm would press the opponent against something soonest.
  const auto lee = [&](glm::vec2& best) {
    float least = 7;
    for (int i = 0; i < 12; ++i) {
      const glm::vec2 d = turned(ahead, (float(i) - 5.5f) * kTwoPi / 12);
      if (const float far = 7 * sweepCircle(w.ground(), m.seenPos, m.seenPos + d * 7.f, w.def(foe.def).width(), true).t; far < least - .01f) least = far, best = d;
    }
    return least < 5;
  };
  for (const int s : {int(Slot::Skill3), int(Slot::Ult), int(Slot::Skill), int(Slot::Skill2)}) {
    if (!me.abilities[s].exists() || !w.ready(self, s) || m.held[s]) continue;
    const Effect& e = me.abilities[s].effects.front();
    if (e.kind == EffectKind::Hood && threatened()) return void(in.hold[s] = true);
    if (glm::vec2 d = ahead; e.kind == EffectKind::Storm && m.visible && foe.height <= 0 && dist < 12 && lee(d)) { in.hold[s] = true, in.aim = self.pos + d * 4.f; return; }
    if (e.kind == EffectKind::Feed && self.bulk < me.coil.most * .9f && clear(self.pos + ahead * e.range)) return void(in.hold[s] = true);
    if (e.kind == EffectKind::Drag && m.visible && foe.height <= 0 && dist > 1.4f + snout && dist < e.range * w.extent(self, s).range * .92f && w.clearSight(self.pos, m.seenPos)) return void(in.hold[s] = true);
  }
}
}  // namespace vor
