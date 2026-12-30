#include "life.h"
#include <algorithm>
#include <cmath>
namespace vor {
namespace {
constexpr size_t kCrows = 26, kLeaves = 56, kWorms = 18;
constexpr float kHigh = 8.5f, kAppears = .4f;
constexpr float kPeck = 1.6f, kIdle = 4, kFly = .30f;            // how long its clips are, see tools/make_life.py
glm::vec3 lift(glm::vec2 p, float y = 0) { return {p.x, y, p.y}; }
glm::vec2 flat(glm::vec3 p) { return {p.x, p.z}; }
float smooth(float k) { k = saturate(k); return k * k * (3 - 2 * k); }
float hashed(float n) { return glm::fract(std::sin(n * 78.233f) * 43758.5453f); }
}

void Life::reset(const Content& c, const World& w) {
  crows_.clear(), leaves_.clear(), worms_.clear(), drops_.clear(), litter_.clear(), crowns_.clear(), flames_.clear();
  const ArenaDef& a = w.arena();
  half_ = a.half;
  for (const PropDef& p : a.props) {
    const std::string name = p.model.substr(p.model.rfind('/') + 1);
    if (name.starts_with("fallen_leaves")) litter_.push_back(flat(p.pos));
    else if (name.starts_with("tree_")) crowns_.push_back({p.pos.x, 4.6f, p.pos.z});
  }
  for (const LightDef& l : a.lights) if (l.flicker) flames_.push_back(l.pos);
  if (c.crow < 0) return;
  // Two or three together, all over the place.
  const size_t most = std::clamp(size_t(half_.x * half_.y * 4 / 80), size_t(5), kCrows);
  const glm::vec2 from = w.fighters().empty() ? glm::vec2(0) : w.fighters()[0].pos;
  for (int tries = 0; tries < 200 && crows_.size() < most; ++tries) {
    glm::vec2 at;
    if (!perch(c, w, from, 5, 42, at)) continue;
    for (int n = random_.unit() < .35f ? 1 : random_.unit() < .6f ? 2 : 3; n > 0 && crows_.size() < most; --n) {
      Crow crow;
      glm::vec2 by = at + dirOf(random_.range(-kPi, kPi)) * random_.range(.5f, 1.4f);
      if (!free(w, at, by)) by = at;
      crow.pos = lift(by), crow.facing = random_.range(-kPi, kPi), crow.until = random_.range(.5f, 4), crow.clip = random_.range(0, 4), crow.wary = random_.range(2.4f, 4.2f);
      crows_.push_back(crow);
    }
  }
}

bool Life::free(const World& w, glm::vec2 from, glm::vec2 at) const { return std::abs(at.x) < half_.x - 1.5f && std::abs(at.y) < half_.y - 1.5f && !w.blocked(from, at, .35f); }
bool Life::perch(const Content& c, const World& w, glm::vec2 around, float near, float far, glm::vec2& out) {
  for (int tries = 0; tries < 8; ++tries) {
    const glm::vec2 at = around + dirOf(random_.range(-kPi, kPi)) * random_.range(near, far);
    if (!free(w, at, at + glm::vec2(.01f, 0))) continue;
    if (c.covered && c.renderer->coverAt(at, w.arena().look.coverHalf).y > .3f) continue;      // no feet in the water
    return out = at, true;
  }
  return false;
}
void Life::leave(Crow& c, glm::vec2 threat) {
  c.does = Crow::Does::Leaves, c.time = c.clip = 0, c.from = c.pos;
  const glm::vec2 away = safeDir(flat(c.pos) - threat, dirOf(c.facing));
  if (glm::distance(flat(c.pos), around_) < kSight) flewAt_ = flat(c.pos), ++flew_;
  c.way = dirOf(angleOf(away) + random_.range(-.6f, .6f)), c.gone = random_.range(7, 16);
}
void Life::startle(glm::vec2 pos, float radius) {
  for (Crow& c : crows_) if (c.does < Crow::Does::Leaves && glm::distance(flat(c.pos), pos) < radius) c.until = std::min(c.until, 0.f), leave(c, pos), c.time = -random_.range(0, .22f);
}
void Life::drop(glm::vec3 pos, glm::vec3 vel) {
  if (leaves_.size() >= kLeaves) leaves_.erase(leaves_.begin());
  leaves_.push_back({pos, vel, 0, random_.range(5, 8), random_.range(.055f, .095f), random_.range(-kPi, kPi), random_.range(-3, 3), random_.range(0, 50), false});
}
void Life::stir(glm::vec2 pos, glm::vec2 vel, float strength) {
  if (std::none_of(litter_.begin(), litter_.end(), [&](glm::vec2 l) { return glm::distance(l, pos) < 1.15f; })) return;
  for (int i = 0, n = 1 + int(strength * share_ * random_.range(1.5f, 4)); i < n; ++i)
    drop(lift(pos + dirOf(random_.range(-kPi, kPi)) * random_.range(.1f, .4f), .06f), lift(vel * random_.range(.15f, .45f) + dirOf(random_.range(-kPi, kPi)) * random_.range(.5f, 1.4f), random_.range(1.1f, 2.4f)));
}

void Life::update(const Content& c, const World& w, glm::vec2 around, const std::vector<Walker>& walkers, const Sees& sees, float share, float dt) {
  flew_ = 0;
  if (dt <= 0) return;
  dt = std::min(dt, .1f);
  time_ += dt, around_ = around, share_ = share;
  for (Crow& b : crows_) {
    const glm::vec2 at = flat(b.pos);
    b.time += dt, b.clip += dt;
    if (b.does < Crow::Does::Leaves) {
      if (glm::distance(at, around) > kSight + 6) {              // out of sight, and those left far behind settle down closer again
        glm::vec2 goal;
        if (glm::distance(at, around) > 44 && random_.unit() < dt && perch(c, w, around, 29, 40, goal)) b.pos = lift(goal), b.does = Crow::Does::Stands, b.time = 0;
        continue;
      }
      const Walker* scares = nullptr;
      for (const Walker& s : walkers) if (const float speed = glm::length(s.vel); glm::distance(s.pos + s.vel * .25f, at) < (speed > 1 ? b.wary + .25f * std::min(speed, 8.f) : b.wary * .45f)) scares = &s;
      if (scares) { leave(b, scares->pos), b.time = -random_.range(0, .15f); continue; }
      switch (b.does) {
        case Crow::Does::Hops: {
          const float t = std::min(1.f, b.time / .26f);
          b.pos = lift(glm::mix(flat(b.from), b.to, t), .16f * 4 * t * (1 - t));
          if (t >= 1) b.does = Crow::Does::Stands, b.time = 0, b.until = random_.range(.4f, 2.5f);
          break;
        }
        case Crow::Does::Pecks:
          if (b.clip >= kPeck) b.does = Crow::Does::Stands, b.time = b.clip = 0, b.until = random_.range(.5f, 3);
          break;
        default:
          if (b.time < b.until) break;
          b.time = 0;
          if (random_.unit() < .55f) { b.does = Crow::Does::Pecks, b.clip = 0; break; }
          b.facing = wrapAngle(b.facing + random_.range(-1.4f, 1.4f)), b.to = at + dirOf(b.facing) * random_.range(.25f, .55f), b.from = b.pos, b.until = random_.range(.5f, 2);
          if (free(w, at, b.to)) b.does = Crow::Does::Hops;
          break;
      }
    } else if (b.does == Crow::Does::Leaves) {
      if (b.time < 0) continue;                                  // it takes them a moment
      const float t = b.time, turn = wrapAngle(angleOf(b.way) - b.facing);
      b.facing += turn * damp(7, dt), b.bank = std::clamp(turn, -.7f, .7f);
      const float speed = 2.2f + 6 * smooth(t / 1.3f);
      b.pos += lift(dirOf(b.facing) * speed * dt, (3.4f - 1.1f * smooth(t / 2)) * dt);
      if (b.pos.y > kHigh) b.does = Crow::Does::Away, b.time = 0;
    } else if (b.does == Crow::Does::Away) {
      if (b.time < b.gone) continue;
      // Down again somewhere else, not where anybody would have to step aside.
      glm::vec2 goal;
      b.time = 0, b.gone = 3;
      if (!perch(c, w, around, 7, 26, goal) || std::any_of(walkers.begin(), walkers.end(), [&](const Walker& s) { return glm::distance(s.pos, goal) < 6; })) continue;
      b.facing = random_.range(-kPi, kPi), b.to = goal, b.does = Crow::Does::Lands, b.from = lift(goal - dirOf(b.facing) * 13.f, kHigh), b.pos = b.from, b.bank = 0;
    } else {
      const float t = std::min(1.f, b.time / 2.6f), k = 1 - (1 - t) * (1 - t);
      b.pos = lift(glm::mix(flat(b.from), b.to, k), kHigh * std::pow(1 - t, 1.7f));
      if (t >= 1) b.does = Crow::Does::Stands, b.time = b.clip = 0, b.until = random_.range(1, 3);
    }
  }
  // Leaves out of the trees, a few at a time.
  if ((falls_ -= dt * share) <= 0) {
    falls_ = random_.range(.35f, 1.3f);
    std::vector<glm::vec3> near;
    for (const glm::vec3& t : crowns_) if (glm::distance(flat(t), around) < 17) near.push_back(t);
    if (!near.empty()) {
      const glm::vec3 t = near[size_t(random_.unit() * float(near.size())) % near.size()];
      const glm::vec2 by = dirOf(random_.range(-kPi, kPi)) * random_.range(.5f, 3.2f);
      drop(t + glm::vec3(by.x, random_.range(-.8f, .4f), by.y), {.25f, -.4f, .1f});
    }
  }
  for (Leaf& l : leaves_) {
    l.age += dt;
    if (l.lies) continue;
    const float sway = time_ * 2.6f + l.seed;
    l.vel += (glm::vec3(.35f + .8f * std::sin(sway), -.75f - .3f * std::cos(sway * 2), .12f + .7f * std::cos(sway * .83f)) - l.vel) * damp(2.4f, dt);
    l.pos += l.vel * dt, l.turn += l.spin * dt;
    if (l.pos.y < .03f && l.vel.y < 0) l.pos.y = .03f, l.lies = true, l.life = std::min(l.life, l.age + 2.5f);
  }
  // These shine by themselves, so in the fog they would stand out. Each is asked about every eighth time.
  ++turn_;
  const auto look = [&](auto& each) { for (size_t i = 0; i < each.size(); ++i) { auto& o = each[i]; if ((int(i) + turn_) % 8 == 0 || o.age <= dt * 1.5f) o.open = sees(flat(o.pos)); o.shown = approach(o.shown, o.open ? 1.f : 0.f, dt / .25f); } };
  look(leaves_), look(worms_);
  std::erase_if(leaves_, [&](const Leaf& l) { return l.age >= l.life; });
  if (!c.covered) return;
  const glm::vec2 half = w.arena().look.coverHalf;
  if ((glows_ -= dt * share) <= 0 && worms_.size() < kWorms) {
    glows_ = .22f;
    const glm::vec2 at = around + dirOf(random_.range(-kPi, kPi)) * random_.range(3, 15);
    if (c.renderer->coverAt(at, half).x > .45f && free(w, at, at + glm::vec2(.01f, 0)) && std::none_of(flames_.begin(), flames_.end(), [&](const glm::vec3& f) { return glm::distance(flat(f), at) < 3; }))
      worms_.push_back({lift(at, random_.range(.35f, 1.3f)), 0, random_.range(4, 8), random_.range(0, 60)});
  }
  for (Worm& g : worms_) {
    g.age += dt;
    g.pos += glm::vec3(std::sin(time_ * .9f + g.seed), .35f * std::sin(time_ * 1.3f + g.seed * 2), std::cos(time_ * .7f + g.seed * 3)) * (.32f * dt);
    for (const Walker& s : walkers) if (const glm::vec2 off = flat(g.pos) - s.pos; glm::length(off) < 1.3f) g.pos += lift(safeDir(off, {1, 0}) * (1.6f * dt), .8f * dt), g.life = std::min(g.life, g.age + 1.2f);
  }
  std::erase_if(worms_, [](const Worm& g) { return g.age >= g.life; });
  if ((rings_ -= dt * share) <= 0) {
    rings_ = .16f;
    const glm::vec2 at = around + dirOf(random_.range(-kPi, kPi)) * random_.range(1, 15);
    if (c.renderer->coverAt(at, half).y > .6f && sees(at)) drops_.push_back({at, 0, random_.range(1.1f, 1.8f), random_.range(.22f, .6f)});
  }
  for (Drop& d : drops_) d.age += dt;
  std::erase_if(drops_, [](const Drop& d) { return d.age >= d.life; });
}

void Life::emit(FrameScene& s, const Content& c) const {
  for (const Crow& b : crows_) {
    if (b.does == Crow::Does::Away || glm::distance(flat(b.pos), around_) > kSight) continue;
    const bool flies = b.does > Crow::Does::Leaves || (b.does == Crow::Does::Leaves && b.time > 0), glides = b.does == Crow::Does::Lands && b.time > .5f && b.time < 1.9f;
    Instance i;
    i.model = c.crow;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), b.pos), b.facing, glm::vec3(0, 1, 0));
    if (flies) i.transform = glm::rotate(glm::rotate(i.transform, b.does == Crow::Does::Lands ? .14f : -.30f, glm::vec3(1, 0, 0)), -b.bank * .8f, glm::vec3(0, 0, 1));
    i.transform = glm::scale(i.transform, glm::vec3(1.25f));
    i.clipA = flies ? (glides ? c.crowClips[3] : c.crowClips[2]) : b.does == Crow::Does::Pecks ? c.crowClips[1] : c.crowClips[0];
    i.timeA = flies ? std::fmod(b.clip, glides ? 1.f : kFly) : b.does == Crow::Does::Pecks ? std::min(b.clip, kPeck) : std::fmod(b.clip, kIdle);
    i.hidden = flies ? c.crowFolded : c.crowSpread;
    if (flies) i.dissolve = saturate((b.pos.y - kHigh + 1.6f) / 1.6f);
    s.instances.push_back(i);
  }
  for (const glm::vec3& f : flames_) {
    if (glm::distance(flat(f), around_) > 16) continue;
    for (int k = 0, n = share_ < 1 ? 2 : 3; k < n; ++k) {        // round and round, now close, now far, and lit from where the flame is
      const float id = f.x * 3.1f + f.z * 1.7f + float(k) * 11.3f, a = time_ * (2.1f + 1.3f * hashed(id)) * (hashed(id + 5) < .5f ? -1.f : 1.f) + id, r = .32f + .22f * std::sin(time_ * 1.9f + id) + .10f * std::sin(time_ * 7.3f + id * 2);
      if (hashed(id + 9 + std::floor(time_ / 23)) < .3f) continue;      // it has flown off for a while
      const glm::vec3 at = f + glm::vec3(std::sin(a) * r, .12f + .20f * std::sin(time_ * 3.1f + id) + .05f * std::sin(time_ * 13 + id), std::cos(a) * r);
      const float beat = .5f + .5f * std::sin(time_ * 46 + id * 7);
      s.particles.push_back({at, .036f + .022f * beat, glm::vec4(glm::vec3(1.f, .78f, .50f) * (.55f + .75f * beat), .9f)});
    }
  }
  for (const Leaf& l : leaves_) {
    const float flutter = l.lies ? 0.f : std::abs(std::sin(l.age * (4 + 2 * hashed(l.seed)) + l.seed));
    Particle p;
    p.pos = l.pos, p.size = l.size, p.angle = l.turn, p.picture = c.leaves[l.lies || flutter < .45f ? 0 : flutter < .85f ? 1 : 2];
    p.color = glm::vec4(glm::mix(glm::vec3(.80f, .30f, .14f), glm::vec3(.78f, .46f, .16f), hashed(l.seed + 2)) * (.75f + .4f * hashed(l.seed + 4)), l.shown * saturate(l.age / kAppears) * saturate((l.life - l.age) / .8f));
    if (p.picture >= 0) s.particles.push_back(p);
  }
  for (const Worm& g : worms_) {
    const float on = g.shown * saturate(g.age / .8f) * saturate((g.life - g.age) / .8f) * std::pow(.5f + .5f * std::sin(time_ * 1.8f + g.seed), 2.f);
    s.particles.push_back({g.pos, .13f, glm::vec4(glm::vec3(.42f, .62f, .16f) * .5f, on * .6f)});
    s.particles.push_back({g.pos, .034f, glm::vec4(glm::vec3(.80f, 1.f, .38f) * 2.2f, on)});
  }
  for (const Drop& d : drops_) {
    const float t = d.age / d.life;
    s.decals.push_back({DecalShape::Ring, d.pos, 0, {.05f + d.size * t, .018f}, glm::vec4(.36f, .44f, .47f, .34f * (1 - t) * saturate(t * 8)), 1});
  }
}
}
