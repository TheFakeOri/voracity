#include "ops.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
namespace vor {
namespace {
constexpr float kDt = World::kStep;
glm::vec2 turned(glm::vec2 v, float a) { return {v.x * std::cos(a) + v.y * std::sin(a), v.y * std::cos(a) - v.x * std::sin(a)}; }

// What an ability is good for, read from its effects, so that bots can play any character file.
struct Use {
  float reach = 0, delay = 0, speed = 0;
  bool needsSight = true, harms = false;
  float arrival(float dist) const { return delay + (speed > 0 ? dist / speed : 0); }
};
Use useOf(const AbilityDef& a) {
  Use u;
  for (const Effect& e : a.effects) {
    if (e.damage <= 0 && e.stun <= 0 && e.slow <= 0) continue;
    float reach = e.range;
    if (e.kind == EffectKind::MeleeCone) reach += .3f;
    if (e.kind == EffectKind::AreaBurst) reach += e.radius * .6f;
    if (e.kind == EffectKind::Dash && !e.hitOnPass) continue;
    if (u.harms && reach <= u.reach) continue;
    u = {reach, e.at, e.kind == EffectKind::Projectile ? e.speed : 0.f, e.kind != EffectKind::AreaBurst || e.range <= 0, true};
  }
  return u;
}
float dashRange(const AbilityDef& a) {
  float r = 0;
  for (const Effect& e : a.effects)
    if (e.kind == EffectKind::Dash) r = std::max(r, e.range);
  return r;
}
}  // namespace

void World::Ops::buildGrid() {
  float radius = .3f;
  for (const CharacterDef& d : w.defs_) radius = std::max(radius, d.radius);
  w.gridCell_ = std::max(.4f, std::max(w.arena_.half.x, w.arena_.half.y) / 64.f);
  w.gridW_ = std::max(1, int(std::ceil(2 * w.arena_.half.x / w.gridCell_)));
  w.gridH_ = std::max(1, int(std::ceil(2 * w.arena_.half.y / w.gridCell_)));
  w.grid_.assign(size_t(w.gridW_) * size_t(w.gridH_), 0);
  for (int y = 0; y < w.gridH_; ++y)
    for (int x = 0; x < w.gridW_; ++x) {
      const glm::vec2 c = (glm::vec2(float(x), float(y)) + .5f) * w.gridCell_ - w.arena_.half;
      w.grid_[size_t(y * w.gridW_ + x)] = !overlaps(w.arena_, c, radius + .04f, true);
    }
}

// Where to walk next to get to `to` around the cover: the farthest point of the grid path that can be reached in a line.
glm::vec2 World::Ops::waypoint(glm::vec2 from, glm::vec2 to, float radius) const {
  const int gw = w.gridW_, gh = w.gridH_;
  const auto centre = [&](int i) { return (glm::vec2(float(i % gw), float(i / gw)) + .5f) * w.gridCell_ - w.arena_.half; };
  const auto cellAt = [&](glm::vec2 p) {
    const glm::vec2 g = (p + w.arena_.half) / w.gridCell_;
    const int cx = std::clamp(int(g.x), 0, gw - 1), cy = std::clamp(int(g.y), 0, gh - 1);
    int best = -1;
    float bestD = 1e9f;
    for (int y = std::max(0, cy - 3); y <= std::min(gh - 1, cy + 3); ++y)
      for (int x = std::max(0, cx - 3); x <= std::min(gw - 1, cx + 3); ++x) {
        const int i = y * gw + x;
        if (!w.grid_[size_t(i)]) continue;
        float d = glm::distance(centre(i), p);
        if (sweepCircle(w.arena_, p, centre(i), radius * .5f, true).hit) d += 10;  // not through a wall
        if (d < bestD) best = i, bestD = d;
      }
    return best;
  };
  const int start = cellAt(from), goal = cellAt(to);
  if (start < 0 || goal < 0) return to;

  constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  const auto next = [&](int i, int k) {
    const int x = i % gw + kDx[k], y = i / gw + kDy[k];
    if (x < 0 || y < 0 || x >= gw || y >= gh || !w.grid_[size_t(y * gw + x)]) return -1;
    if (k >= 4 && (!w.grid_[size_t(i / gw * gw + x)] || !w.grid_[size_t(y * gw + i % gw)])) return -1;  // no cut corners
    return y * gw + x;
  };
  std::vector<int> cost(w.grid_.size(), 1 << 29);
  std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<>> open;
  cost[size_t(goal)] = 0;
  open.push({0, goal});
  while (!open.empty()) {
    const auto [c, i] = open.top();
    open.pop();
    if (i == start) break;
    if (c > cost[size_t(i)]) continue;
    for (int k = 0; k < 8; ++k) {
      const int n = next(i, k), nc = c + (k < 4 ? 10 : 14);
      if (n >= 0 && nc < cost[size_t(n)]) cost[size_t(n)] = nc, open.push({nc, n});
    }
  }
  if (cost[size_t(start)] >= 1 << 29) return to;
  glm::vec2 best = centre(start);
  for (int i = start, guard = 0; i != goal && guard < 40; ++guard) {
    int down = i;
    for (int k = 0; k < 8; ++k)
      if (const int n = next(i, k); n >= 0 && cost[size_t(n)] < cost[size_t(down)]) down = n;
    if (down == i) break;
    i = down;
    if (guard == 0 || !sweepCircle(w.arena_, from, centre(i), radius, true).hit) best = centre(i);
  }
  return best;
}

Input World::Ops::think(const Fighter& self) {
  Input in;
  in.aim = self.pos + dirOf(self.facing);
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting) return in;
  const CharacterDef& me = w.def(self.def);

  // Keep the current opponent unless another one is clearly closer.
  const Fighter* foe = nullptr;
  float foeScore = 1e9f;
  for (const Fighter& o : w.fighters_) {
    if (o.team == self.team || o.act == Act::Dead) continue;
    const float score = glm::distance(o.pos, self.pos) - (o.id == m.target ? 2.f : 0.f);
    if (score < foeScore) foe = &o, foeScore = score;
  }
  if (!foe) return m.target = -1, in;

  const Use attack = useOf(me.abilities[Slot::Attack]), skill = useOf(me.abilities[Slot::Skill]);
  const float dashLength = dashRange(me.abilities[Slot::Dash]);
  const bool ranged = attack.reach > 4;

  // The opponent is only looked at a few times a second and imagined to carry on in between: this is the reaction time.
  m.seenAge -= kDt;
  if (foe->id != m.target) {
    m.target = foe->id;
    m.seenPos = foe->home;               // everyone knows where the others start
    m.seenVel = {0, 0};
    m.seenAge = 0;
    m.visible = false;
    m.lost = 0;
  }
  if (m.seenAge <= 0) {
    m.seenAge = random(.16f, .3f);
    m.visible = w.canSee(self, *foe);
    if (m.visible) {
      m.seenVel = foe->dashing ? glm::vec2(0) : foe->vel;
      m.seenPos = foe->pos;
      m.aimError = (random() + random() + random() - 1.5f) * .2f;
      m.lead = random(.45f, 1.f);
      m.lost = 0;
    } else {
      m.seenVel = {0, 0};
    }
  } else if (m.visible) {
    m.seenPos += m.seenVel * kDt;
  }
  // Out of sight: go to where the opponent was last seen, then look around.
  if (!m.visible) {
    m.lost += kDt;
    if (glm::distance(self.pos, m.seenPos) < .9f || m.lost > 3.5f) {
      const glm::vec2 room = w.arena_.half - 1.5f;
      m.seenPos = freeSpot(w.arena_, {random(-room.x, room.x), random(-room.y, room.y)}, me.radius + .1f);
      m.lost = 0;
    }
  }
  const glm::vec2 to = m.seenPos - self.pos, dir = norm(to, dirOf(self.facing));
  const float dist = glm::length(to), foeRadius = w.def(foe->def).radius;
  const float body = me.radius - .03f;
  const bool sight = sees(self.pos, m.seenPos);
  const bool open = !sweepCircle(w.arena_, self.pos, m.seenPos, body, true).hit;

  // A change of mind now and then.
  m.think -= kDt;
  if (m.think <= 0) {
    m.think = random(.25f, .55f);
    m.attack = random() < .9f;
    m.skill = random() < .5f;
    m.dashIn = !ranged && random() < .3f;
    m.dashOut = random() < (ranged ? .4f : self.health < me.health * .3f ? .2f : 0.f);
    m.want = attack.reach * (ranged ? random(.5f, .75f) : random(.55f, .85f));
    if (!ranged && random() < .12f) m.want = attack.reach + 1.6f;  // step out of the brawl for a breath
  }
  m.strafeTime -= kDt;
  if (m.strafeTime <= 0) m.strafeTime = random(.45f, 1.4f), m.strafe = random() < .5f ? -1.f : 1.f;

  // Dangers, noticed late and not always.
  m.evade -= kDt;
  bool panic = false;
  constexpr float kNotice = .15f;
  for (const Projectile& p : w.projectiles_) {
    if (p.team == self.team || p.id <= m.dodged || p.travelled < p.effect.speed * kNotice || !w.clearSight(self.pos, p.pos)) continue;
    const glm::vec2 v = norm(p.vel, {0, 1}), rel = self.pos - p.pos, side{v.y, -v.x};
    const float along = glm::dot(rel, v), off = glm::dot(rel, side);
    if (along < 0 || along > p.effect.speed * .55f || std::abs(off) > p.radius + me.radius + .25f) continue;
    m.dodged = p.id;
    if (random() > .45f) continue;
    m.evadeDir = side * (off >= 0 ? 1.f : -1.f);
    m.evade = .28f;
    panic = random() < .3f;
  }
  for (const Fighter& o : w.fighters_) {
    if (o.team == self.team || o.castSlot < 0 || !w.canSee(self, o) || o.castTime < kNotice || o.castTime >= kNotice + kDt - 1e-5f) continue;
    for (const Effect& e : w.def(o.def).abilities[o.castSlot].effects) {
      const glm::vec2 centre = e.range > 0 ? o.castPoint : o.pos;
      if (e.kind != EffectKind::AreaBurst || e.at < o.castTime || glm::distance(centre, self.pos) > e.radius + me.radius) continue;
      if (random() > .6f) break;
      m.evadeDir = norm(self.pos - centre, -dir);
      m.evade = e.at - o.castTime + .05f;
      panic = random() < .3f;
      break;
    }
  }

  // Where to go.
  glm::vec2 desire{0};
  bool walkPath = false;
  if (m.evade > 0) {
    desire = m.evadeDir;
  } else if ((!open && (!sight || !ranged || dist > attack.reach)) || (!m.visible && !open)) {
    m.pathTime -= kDt;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) {
      m.pathTime = .2f;
      m.waypoint = waypoint(self.pos, m.seenPos, body);
    }
    desire = norm(m.waypoint - self.pos, dir);
    walkPath = true;
  } else {
    const float off = m.visible ? dist - m.want : dist;
    desire = dir * std::clamp(off, -1.f, 1.f) + glm::vec2(dir.y, -dir.x) * m.strafe * (std::abs(off) < 1.5f ? .8f : .35f);
    m.pathTime = 0;
  }
  // Try sixteen directions, sliding along walls as a real step would, and take the one that gets closest to the wish.
  // Ending up against a wall counts against it, so nobody stays backed into a corner.
  const auto steer = [&](glm::vec2 wish, float probe) {
    wish = norm(wish, dir);
    glm::vec2 best = wish;
    float bestScore = -1e9f;
    for (int i = 0; i < 16; ++i) {
      const glm::vec2 d = turned(wish, float(i) * 6.2831853f / 16.f);
      glm::vec2 end = self.pos;
      slide(w.arena_, end, d * probe, me.radius);
      const glm::vec2 moved = (end - self.pos) / probe;
      const float score = glm::dot(moved, wish) + .15f * glm::dot(d, m.heading) - (1 - std::min(1.f, glm::length(moved))) * .9f;
      if (score > bestScore + 1e-4f) best = d, bestScore = score;
    }
    return best;
  };
  if (glm::length(desire) > .15f) in.move = walkPath ? desire : steer(desire, .9f);
  m.heading = in.move;

  // Wanting to move without getting anywhere: go somewhere else for a moment.
  m.stuckTime += kDt;
  if (self.castSlot >= 0 || self.stunned > 0 || glm::length(in.move) < .1f || glm::distance(self.pos, m.stuckPos) > .3f)
    m.stuckTime = 0, m.stuckPos = self.pos;
  if (m.stuckTime > .5f) {
    m.stuckTime = 0;
    m.strafe = -m.strafe;
    m.evadeDir = dirOf(random(0, 6.2831853f));
    m.evade = .25f;
    m.pathTime = 0;
  }

  // What to press. Aim ahead of the opponent, a little wrong.
  const auto aimWith = [&](const Use& u) {
    const glm::vec2 ahead = m.seenPos + m.seenVel * u.arrival(dist) * m.lead;
    in.aim = self.pos + turned(ahead - self.pos, m.aimError);
  };
  const auto inReach = [&](const Use& u) { return m.visible && u.harms && dist - foeRadius < u.reach * .93f && (sight || !u.needsSight); };
  aimWith(attack);
  if (m.visible && m.dashOut && dist < (ranged ? attack.reach * .35f : attack.reach + 1.f) && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = steer(-dir, dashLength * .8f);
    m.dashOut = false;
  } else if (panic && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = steer(m.evadeDir, dashLength * .6f);
  } else if (m.visible && m.dashIn && open && dist > attack.reach + 1 && dist < attack.reach + dashLength && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = dir;
    m.dashIn = false;
  } else if (m.skill && self.cooldown[Slot::Skill] <= 0 && self.castSlot < 0 && inReach(skill)) {
    in.hold[Slot::Skill] = true;
    aimWith(skill);
  } else if (m.attack && inReach(attack)) {
    in.hold[Slot::Attack] = true;
  }
  return in;
}
}  // namespace vor
