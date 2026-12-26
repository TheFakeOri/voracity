#include "ops.h"
#include <algorithm>
#include <cmath>
// Somebody with a long body, see CoilDef: how it crawls, what its body does, the orbs it lives on, and how a bot plays it.
namespace vor {
namespace {
constexpr float kStep = World::kStep, kEps = 1e-4f, kTwoPi = 6.2831853f, kLink = Fighter::kLink;
constexpr float kNeck = .8f;          // the first metres behind the head neither hurt nor shield, so that the head can be hit from the side
constexpr float kBreath = 1.5f;       // orbs it has to have to begin a sprint
constexpr float kLeap = 1.6f;         // a head that is this far from its body was moved there by something
constexpr float kOrbSpeed = 9, kGrind = .5f;
constexpr size_t kMostOrbs = 1200;
glm::vec2 closest(glm::vec2 a, glm::vec2 b, glm::vec2 p) {
  const glm::vec2 ab = b - a;
  const float l = glm::dot(ab, ab);
  return l < 1e-8f ? a : a + ab * std::clamp(glm::dot(p - a, ab) / l, 0.f, 1.f);
}
// The place on the body, neck aside, that is closest to p. False if there is no body yet.
bool nearestScale(const Fighter& f, glm::vec2 p, glm::vec2& at) {
  float best = 1e9f, far = glm::distance(f.pos, f.trail.front());
  for (size_t i = 0; i + 1 < f.trail.size(); ++i, far += kLink) {
    if (far < kNeck) continue;
    const glm::vec2 c = closest(f.trail[i], f.trail[i + 1], p);
    if (const float d = glm::dot(p - c, p - c); d < best) best = d, at = c;
  }
  return best < 1e9f;
}
}  // namespace

float World::length(const Fighter& f) const {
  if (f.trail.empty()) return 0;
  const CoilDef& c = def(f.def).coil;
  return std::min(c.at(c.length, f.bulk), glm::distance(f.pos, f.trail.front()) + float(f.trail.size() - 1) * kLink);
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
    const float thick = thickness(f);
    float far = glm::distance(f.pos, f.trail.front());
    for (const glm::vec2& p : f.trail) {
      if (far >= kNeck && glm::dot(to - from, p - from) > 0)       // what flies away from it is let go
        if (float t = 0; sweepHits(from, to, radius, p, thick, t) && t < at) at = t, first = &f, normal = norm(from + (to - from) * t - p, norm(from - to, {0, 1}));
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
  f.sprinting = can && w.phase_ == Phase::Fighting && (in.hold[Slot::Dash] || in.hold[Slot::Attack]) && f.bulk > (was ? 0.f : kBreath);
  if (f.sprinting) {
    const float cost = std::min(f.bulk, float(sprint.amount) * kStep * (1 - std::clamp(w.stats(f).dash, 0.f, .6f)));
    f.bulk -= cost, f.spilt += cost * c.left;
    if (f.spilt >= 1) f.spilt -= 1, drop(World::along(f, 1000), 1);
  }
  if (f.sprinting != was) emit(EventKind::Sprinted, f, dirOf(f.facing), Slot::Dash).amount = float(f.sprinting);
  if (f.sprinting && !was) trigger(f, When::Dash);
  if (can) {
    const glm::vec2 to = glm::length(in.move) > .1f ? in.move : in.aim - f.pos;
    if (glm::length(in.move) > .1f || glm::length(to) > .4f) face(f, to, c.at(c.turn, f.bulk));      // a pointer on the head itself says nothing
  }
  const float fast = can ? gait(f) * (f.sprinting ? sprint.speed : 1.f) : 0.f, now = glm::length(f.vel);
  const float next = now + std::clamp(fast - now, -d.speed * 9 * kStep, d.speed * 7 * kStep);
  f.vel = dirOf(f.facing) * next;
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
  f.grind = std::max(0.f, f.grind - kStep);
  if (w.phase_ != Phase::Fighting || f.aloft()) return;

  Effect touch = w.def(f.def).abilities[Slot::Attack].effects.front();
  touch.damage *= w.touch(f);
  const float thick = w.thickness(f), again = c.again / (1 + w.stats(f).rate);
  for (Fighter& t : w.fighters_) {
    if (t.team == f.team || t.act == Act::Dead || t.up() || t.aloft() || t.entering > 0 || w.def(t.def).summon.flies) continue;
    const float wide = w.def(t.def).radius + thick;
    glm::vec2 at{0};
    if (!nearestScale(f, t.pos, at) || glm::distance(at, t.pos) >= wide) continue;
    const glm::vec2 out = norm(t.pos - at, dirOf(f.facing));
    if (float& wait = f.stung[size_t(t.id)]; wait <= 0 && canHit(f.team, t)) wait = again, hits.push_back({f.id, t.id, Slot::Attack, out, touch});
    // Nobody can stand in it, but whoever is quick enough gets over it.
    if (!t.dashing && !w.def(t.def).summon.boss) slide(w.ground(), t.pos, out * std::min(wide - glm::distance(at, t.pos), .12f), w.def(t.def).width());
  }
  if (f.grind > 0) return;                       // what others have built gives way
  for (Thing& t : w.things_) {
    if (t.gone || t.team == f.team || w.kind(t).health <= 0) continue;
    const glm::vec2 head = nearest(t, f.pos);
    glm::vec2 at = f.pos;
    bool met = glm::distance(head, f.pos) < w.def(f.def).radius + .12f;
    if (!met && nearestScale(f, t.pos, at)) met = glm::distance(nearest(t, at), at) < thick + .05f;
    if (met && strike(t, f, touch.damage, nearest(t, at), norm(t.pos - at, dirOf(f.facing)))) f.grind = kGrind;
  }
}

void World::Ops::drag(Fighter& f) {
  if (f.castSlot < 0 || w.phase_ != Phase::Fighting) return;
  for (const Effect& each : w.castEffects(f)) {
    if (each.kind != EffectKind::Drag || f.castTime < each.at - kEps || f.castTime >= each.at + each.duration - kEps) continue;
    const Effect e = scaled(each, w.extent(f, f.castSlot));
    for (Fighter& t : w.fighters_) {
      if (!canHit(f.team, t) || t.up() || t.aloft() || t.dashing || w.def(t.def).summon.boss) continue;
      const glm::vec2 way = f.pos - t.pos;
      const float far = glm::length(way), gap = far - w.def(f.def).radius - w.def(t.def).radius;
      if (gap <= 0 || far > e.range + w.def(t.def).radius || !w.clearSight(f.pos, t.pos)) continue;
      const glm::vec2 step = way * (std::min(gap, e.speed * kStep) / far);
      if (w.def(t.def).summon.flies) t.pos += step; else slide(w.ground(), t.pos, step, w.def(t.def).width());
      w.memory_[size_t(t.id)].lastHitBy = f.id;
    }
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
    std::erase_if(w.orbs_, [&](Orb& o) {
      const glm::vec2 way = f.pos - o.pos;
      const float far = glm::length(way), wide = mouth + .12f * std::sqrt(o.worth);
      if (far > c.reach + wide || o.age < .12f) return false;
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
  const float full = self.bulk / me.coil.most, body = me.width() - .03f, dist = glm::distance(m.seenPos, self.pos);
  const glm::vec2 ahead = dirOf(self.facing);
  glm::vec2 want = ahead;
  const bool hunts = m.visible && dist < (full > .3f ? 14.f : 7.f);
  const auto clear = [&](glm::vec2 to) { return !sweepCircle(w.ground(), self.pos, to, body, true).hit; };
  if (hunts && clear(m.seenPos)) {
    m.pathTime = 0;
    float blade = 0;                             // the head stays out of its reach
    for (const Effect& e : w.ability(foe, Slot::Attack).effects) if (e.kind == EffectKind::MeleeCone) blade = std::max(blade, e.range);
    const glm::vec2 foePos = m.seenPos + m.seenVel * (.25f * m.lead), off = self.pos - foePos, out = norm(off, -ahead);
    const float far = glm::length(off), ring = blade > 0 ? std::clamp(w.length(self) / 6.6f, blade + .5f, blade + 1.3f) : std::clamp(w.length(self) / 7.2f, 1.3f, 2.4f);
    glm::vec2 round{out.y, -out.x};
    if (const float turns = glm::dot(round, ahead); std::abs(turns) > .15f ? turns < 0 : m.strafe < 0) round = -round;
    want = round + out * std::clamp((ring - far) * .8f, -2.2f, 1.2f);
    in.hold[Slot::Dash] = m.attack && full > .2f && (self.sprinting || full > .35f) && far > ring + .4f && far < 9;
  } else if (m.visible || full > .42f) {         // big enough to go looking for somebody
    m.pathTime -= kStep;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .6f) m.pathTime = .25f, m.waypoint = waypoint(self.pos, m.seenPos, body);
    want = m.waypoint - self.pos;
  }
  if (!hunts || full < .5f) {                    // food on the way, and any food at all while it is small
    const Orb* best = nullptr;
    float least = hunts ? 2.2f : full > .42f ? 4.f : 16.f;
    for (const Orb& o : w.orbs_) {
      const glm::vec2 to = o.pos - self.pos;
      const float d = glm::length(to), cost = d * (1.6f - .6f * glm::dot(norm(to, ahead), ahead)) - o.worth * .5f;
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
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3)}) {
    if (!me.abilities[s].exists() || !w.ready(self, s) || m.held[s]) continue;
    const Effect& e = me.abilities[s].effects.front();
    if (e.kind == EffectKind::Feed && full < .9f && clear(self.pos + ahead * e.range)) return void(in.hold[s] = true);
    if (e.kind == EffectKind::Drag && m.visible && foe.height <= 0 && dist > 1.8f && dist < e.range * w.extent(self, s).range * .92f && w.clearSight(self.pos, m.seenPos)) return void(in.hold[s] = true);
  }
}
}  // namespace vor
