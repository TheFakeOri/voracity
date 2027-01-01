#include "wreckage.h"
#include "flat_view.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
namespace vor {
namespace {
constexpr float kSquare = .35f, kHighest = .30f;   // of a heap of rubble: nobody gets lost in it
constexpr float kFall = 13, kStub = .24f;          // kStub: stones at the foot of a wall that are lower than this stay
constexpr float kLying = .18f, kGoing = .7f;       // seconds: to settle, and to disappear

float powerOf(int force) {
  switch (Force(force)) {
    case Force::Blast: return 1;
    case Force::Blunt: return .6f;
    case Force::Magic: return .45f;
    case Force::Blade: return .38f;
    case Force::Bullet: return .30f;
    default: return .05f;
  }
}
glm::quat towards(glm::vec3 a, glm::vec3 b) {        // the shortest turn from one direction to another
  const glm::vec3 c = glm::cross(a, b);
  const float d = glm::dot(a, b);
  if (d < -.9999f) return glm::angleAxis(kPi, glm::vec3(1, 0, 0));
  return glm::normalize(glm::quat(1 + d, c.x, c.y, c.z));
}
float reachDown(const glm::mat3& r, glm::vec3 half) { return std::fabs(r[0].y) * half.x + std::fabs(r[1].y) * half.y + std::fabs(r[2].y) * half.z; }
glm::quat baseOf(const glm::mat4& m) { return glm::quat_cast(glm::mat3(glm::normalize(glm::vec3(m[0])), glm::normalize(glm::vec3(m[1])), glm::normalize(glm::vec3(m[2])))); }
}  // namespace

void Wreckage::reset(const Content& content, const World& w) {
  content_ = &content;
  ruins_.clear(), blows_.clear(), gone_.clear(), seen_.clear(), knocks_.clear(), boxes_.clear();
  left_.take(w.arena(), w.arena().walls);
  shows_.assign(w.pieces().size(), {});
  const std::vector<PropDef>& props = w.arena().props;
  std::vector<std::vector<int>> of(w.arena().walls.size());
  for (size_t i = 0; i < props.size(); ++i) for (const int wall : props[i].on) of[size_t(wall)].push_back(int(i));
  for (size_t i = 0; i < shows_.size(); ++i) { const Piece& p = w.pieces()[i]; if (p.prop >= 0) shows_[i] = {p.prop}; else shows_[i] = of[size_t(p.wall)]; }
}

void Wreckage::blow(const Event& e) {
  const bool crate = e.kind == EventKind::Dented || e.kind == EventKind::Smashed;
  (crate ? knocks_ : blows_).push_back({e.other, crate ? e.pos - e.dir * .6f : e.pos, e.dir, powerOf(e.pick)});
}

Wreckage::Ruin Wreckage::raise(const World& w, int prop) const {
  Ruin r;
  r.prop = prop;
  r.stands = size_t(prop) < content_->stands.size() ? content_->stands[size_t(prop)] : -1;
  if (r.stands < 0) return r;
  const PropDef& def = w.arena().props[size_t(prop)];
  r.stuff = def.stuff, r.shown = content_->scenery[size_t(r.stands)], r.shown.still = false;
  for (size_t i = 0; i < w.pieces().size(); ++i) {
    const Piece& p = w.pieces()[i];
    if (p.prop == prop || (p.wall >= 0 && std::find(def.on.begin(), def.on.end(), p.wall) != def.on.end())) r.pieces.push_back(int(i)), r.share.push_back(1);
  }
  gather(r, w);
  return r;
}
void Wreckage::gather(Ruin& r, const World& w) const {
  const glm::mat4& at = r.shown.transform;
  r.back = glm::inverse(at);
  const std::vector<Chunk>& chunks = content_->renderer->info(r.shown.model).chunks;
  const glm::vec3 scale(glm::length(glm::vec3(at[0])), glm::length(glm::vec3(at[1])), glm::length(glm::vec3(at[2])));
  float low = 1e9f, high = -1e9f;
  for (const Chunk& c : chunks) { const float y = (at * glm::vec4(c.centre, 1)).y; low = std::min(low, y), high = std::max(high, y); }
  glm::vec2 lo(1e9f), hi(-1e9f);
  size_t big = 0;
  for (const Chunk& c : chunks) {
    Bit b;
    b.home = b.pos = glm::vec3(at * glm::vec4(c.centre, 1)), b.half = c.half * scale, b.volume = c.volume * scale.x * scale.y * scale.z;
    float near = 1e9f, next = 1e9f;
    int second = -1;
    for (const int i : r.pieces) {
      const Piece& p = w.pieces()[size_t(i)];
      const float far = p.prop >= 0 ? 0.f : distanceTo(p.shape, {b.home.x, b.home.z});
      const bool same = b.piece >= 0 && w.pieces()[size_t(b.piece)].wall == p.wall;
      if (far < near) { if (!same) next = near, second = b.piece; near = far, b.piece = i; }
      else if (far < next && !same) next = far, second = i;
    }
    if (near > .2f && next < 6) b.other = second;           // between two pillars
    b.order = .75f * (1 - (b.home.y - low) / std::max(high - low, .1f)) + .25f * rng_.unit();
    lo = glm::min(lo, glm::vec2(b.home.x, b.home.z)), hi = glm::max(hi, glm::vec2(b.home.x, b.home.z));
    if (r.bits.empty() || b.volume > r.bits[big].volume) big = r.bits.size();
    r.bits.push_back(b);
  }
  if (r.bits.empty()) return;
  const Bit& trunk = r.bits[big];
  r.topples = (r.stuff == Stuff::Wood || r.stuff == Stuff::Iron) && r.pieces.size() == 1 && trunk.half.y > .8f && trunk.half.y > 1.3f * std::max(trunk.half.x, trunk.half.z);
  r.foot = {trunk.home.x, std::max(0.f, trunk.home.y - trunk.half.y), trunk.home.z};
  constexpr float kAround = 3.5f;
  r.corner = lo - kAround, r.across = int((hi.x - lo.x + 2 * kAround) / kSquare) + 1, r.down = int((hi.y - lo.y + 2 * kAround) / kSquare) + 1;
  r.heap.assign(size_t(r.across) * size_t(r.down), 0.f);
}

// ---- crates
Instance Wreckage::shown(const Box& b) const {
  constexpr float kComes = .35f;                 // seconds: it drops out of nowhere, which hardly anybody sees
  Instance i;
  i.model = content_->boxes[b.at.look & 1];
  const float size = .96f + .08f * float(b.at.look >> 1) / 127, t = saturate(b.age / kComes), come = t * t * (3 - 2 * t);
  glm::mat4 m = glm::translate(glm::mat4(1), ground(b.at.pos, .25f * (1 - come)));
  if (b.rock > 0) m = glm::rotate(m, .16f * b.rock * b.rock * std::sin(b.rock * 21), glm::vec3(b.way.y, 0, -b.way.x));
  i.transform = glm::scale(glm::rotate(m, b.at.angle, glm::vec3(0, 1, 0)), glm::vec3(size * std::max(come, .01f)));
  return i;
}
void Wreckage::fall(const Box& b, const Blow* blow) {
  constexpr float kLies = 14;                    // others will stand there one day
  Ruin r;
  r.crate = b.at.id, r.stuff = Stuff::Wood, r.shown = shown({b.at});
  if (r.shown.model < 0) return;
  gather(r, *world_);
  if (r.bits.empty()) return;
  r.topples = false;
  for (Bit& bit : r.bits) let(r, bit, blow), bit.keep = std::min(bit.keep, kLies * rng_.range(.7f, 1.2f));
  ruins_.push_back(std::move(r));
}
void Wreckage::crates(const World& w, float dt) {
  const bool fresh = w.round() != round_ || w.phase() == Phase::Countdown || w.phase() == Phase::Shop;      // another round, with others
  round_ = w.round(), world_ = &w;
  if (fresh) std::erase_if(ruins_, [](const Ruin& r) { return r.crate >= 0; });
  std::erase_if(ruins_, [&](const Ruin& r) {     // it never happened after all
    return r.crate >= 0 && (std::any_of(w.boxes().begin(), w.boxes().end(), [&](const Crate& c) { return c.id == r.crate && !c.gone; }) ||
                            std::all_of(r.bits.begin(), r.bits.end(), [](const Bit& b) { return b.state == Bit::Gone; }));
  });
  std::vector<Box> now;
  for (const Crate& c : w.boxes()) {
    if (c.gone) continue;
    const auto was = std::find_if(boxes_.begin(), boxes_.end(), [&](const Box& b) { return b.at.id == c.id && b.at.pos == c.pos; });
    Box b = was == boxes_.end() ? Box{c, fresh || boxes_.empty() ? 1.f : 0.f} : *was;
    b.at = c, b.age += dt, b.rock = std::max(0.f, b.rock - dt / .45f);
    for (const Blow& k : knocks_) if (k.piece == c.id) b.rock = 1, b.way = k.dir;
    now.push_back(b);
  }
  if (!fresh) for (const Box& b : boxes_) {
    if (std::any_of(now.begin(), now.end(), [&](const Box& o) { return o.at.id == b.at.id; })) continue;
    const Blow* blow = nullptr;
    for (const Blow& k : knocks_) if (k.piece == b.at.id) blow = &k;
    fall(b, blow);
  }
  boxes_ = std::move(now), knocks_.clear();
}
void Wreckage::boxes(FrameScene& s) const { for (const Box& b : boxes_) if (const Instance i = shown(b); i.model >= 0) s.instances.push_back(i); }
float& Wreckage::height(Ruin& r, glm::vec2 p) {
  const glm::ivec2 c((p - r.corner) / kSquare);
  if (c.x < 0 || c.y < 0 || c.x >= r.across || c.y >= r.down) return none_ = 0;
  return r.heap[size_t(c.y) * size_t(r.across) + size_t(c.x)];
}

// Which bits can't hold on any longer.
void Wreckage::loosen(Ruin& r, const World& w, bool quiet) {
  for (size_t k = 0; k < r.pieces.size(); ++k) {
    const int piece = r.pieces[k];
    const float share = w.whole(piece);
    if (share == r.share[k]) continue;
    r.share[k] = share, r.moving = true;
    const Blow* blow = nullptr;
    for (const Blow& b : blows_) if (b.piece == piece) blow = &b;
    if (quiet) blow = nullptr;
    std::vector<Bit*> mine;
    size_t gone = 0;
    for (Bit& b : r.bits) if (b.piece == piece || (share <= 0 && b.other == piece)) { if (b.state == Bit::Stands) mine.push_back(&b); else ++gone; }
    if (share <= 0 && r.topples) {
      if (r.swing == 0) r.over = blow ? safeDir(blow->dir, {0, 1}) : dirOf(rng_.range(-kPi, kPi)), r.lean = .02f, r.swing = blow ? .25f + .9f * blow->force : .2f;
      continue;
    }
    const size_t all = mine.size() + gone;
    const size_t want = share <= 0 ? all : all < 6 ? 0 : size_t(float(all) * .38f * (1 - share));
    std::sort(mine.begin(), mine.end(), [](const Bit* a, const Bit* b) { return a->order < b->order; });
    for (size_t i = 0; i < mine.size(); ++i) {
      Bit& b = *mine[i];
      if (i + gone < want) {
        if (share <= 0 && (r.stuff == Stuff::Stone || r.stuff == Stuff::Bone) && b.home.y + b.half.y < kStub) { b.state = Bit::Lies, b.age = 1, b.rest = b.turn; continue; }
        let(r, b, blow);
      } else {                                               // the rest has come loose: gaps open between the stones
        const float loose = 1 - share;
        b.crack = rng_.inSphere() * glm::vec3(.045f, .008f, .045f) * loose;
        b.pos = b.home + b.crack;
        b.turn = b.rest = glm::angleAxis(rng_.range(-.07f, .07f) * loose, glm::vec3(0, 1, 0));
      }
    }
  }
}
void Wreckage::let(Ruin& r, Bit& b, const Blow* blow) {
  const float force = blow ? blow->force : 0;
  const glm::vec3 from = blow ? ground(blow->pos, 1.f) : b.home, away = b.home - from;
  const float far = glm::length(away), light = 1 / (1 + 7 * b.volume);
  glm::vec3 way = (far > .05f ? away / far : glm::vec3(0)) * .7f + (blow ? ground(blow->dir, .1f) : glm::vec3(0));
  b.vel = way * (force * 6.5f / (.7f + .8f * far) * rng_.range(.55f, 1.35f) * light);
  b.vel.y = b.vel.y * .6f + force * rng_.range(.3f, 3.2f) / (1 + .6f * far) * light;
  b.vel += ground(dirOf(rng_.range(-kPi, kPi)) * (rng_.range(.15f, .8f) * (.5f + .55f * std::max(0.f, b.home.y))));      // nothing comes down on the same spot
  b.axis = glm::normalize(rng_.inSphere() + glm::vec3(1e-3f, 0, 0));
  b.spin = rng_.range(.8f, 2.f) * (1 + 5 * force) / (.6f + 2 * std::max({b.half.x, b.half.y, b.half.z}));
  b.delay = far * rng_.range(.02f, .09f) * (1.4f - force), b.state = Bit::Waits, b.bounces = 0, b.age = 0;
  const bool scrap = b.volume < .0035f || (r.stuff == Stuff::Wood && b.volume < .006f);
  b.keep = scrap ? rng_.range(4.f, 8.f) : 1e9f;
}
void Wreckage::land(Ruin& r, Bit& b) {
  const glm::quat base = baseOf(r.shown.transform);
  const glm::mat3 now = glm::mat3_cast(b.turn * base);
  int down = 0;
  float best = 1e9f;
  for (int k = 0; k < 3; ++k) if (const float cost = b.half[k] * (1.7f - std::fabs(now[k].y)); cost < best) best = cost, down = k;
  b.rest = towards(now[down], {0, now[down].y < 0 ? -1.f : 1.f, 0}) * b.turn;
  const glm::vec2 at(b.pos.x, b.pos.z);
  const float reach = std::max(b.half[(down + 1) % 3], b.half[(down + 2) % 3]) * .6f;
  b.floor = height(r, at) + b.half[down] * .92f;
  for (float x = -reach; x <= reach + .01f; x += std::max(reach, kSquare)) for (float z = -reach; z <= reach + .01f; z += std::max(reach, kSquare)) {
    float& h = height(r, at + glm::vec2(x, z));
    h = std::min(kHighest, std::max(h, b.floor + b.half[down] * .3f));
  }
  b.state = Bit::Lies, b.age = 0, b.vel = {0, 0, 0};
}

void Wreckage::move(Ruin& r, float dt, Effects* effects) {
  bool moving = false;
  if (r.swing > 0) {                                         // it goes over like a tree
    r.swing += (3.4f * std::sin(r.lean)) * dt, r.lean += r.swing * dt, moving = true;
    const bool down = r.lean > kPi * .47f;
    const glm::vec3 axis(r.over.y, 0, -r.over.x);
    const glm::quat q = glm::angleAxis(r.lean, axis);
    const float most = std::max_element(r.bits.begin(), r.bits.end(), [](const Bit& a, const Bit& b) { return a.volume < b.volume; })->volume;
    for (Bit& b : r.bits) {
      if (b.state != Bit::Stands) continue;
      b.pos = r.foot + q * (b.home - r.foot), b.turn = q;
      if (!down) continue;
      const glm::vec3 v = glm::cross(axis * r.swing, b.pos - r.foot);
      let(r, b, nullptr);
      b.delay = 0, b.vel = v * (b.volume > .5f * most ? .3f : rng_.range(.3f, .7f)) + ground(dirOf(rng_.range(-kPi, kPi)) * rng_.range(0.f, .8f), .4f), b.spin *= b.volume > .5f * most ? .05f : 1;
      if (effects && b.half.y > .4f) for (float s : {.35f, .7f, 1.f}) effects->landed(r.foot + (b.pos - r.foot) * (2 * s), .6f);
    }
    if (down) r.swing = 0, r.lean = 0, r.topples = false;
  }
  const glm::quat base = baseOf(r.shown.transform);
  int dusty = 0;
  for (Bit& b : r.bits) {
    if (b.state == Bit::Stands || b.state == Bit::Gone) continue;
    b.age += dt;
    if (b.state == Bit::Waits) { moving = true; if (b.age >= b.delay) b.state = Bit::Flies, b.age = 0; continue; }
    if (b.state == Bit::Lies) {
      if (b.age - dt < kLying && b.floor > 0) {
        const float k = saturate(b.age / kLying);
        b.turn = glm::normalize(glm::slerp(b.turn, b.rest, k)), b.pos.y = glm::mix(b.pos.y, b.floor, k);
        moving = true;
      }
      if (b.age > b.keep) b.size = 1 - (b.age - b.keep) / kGoing, moving = true;
      if (b.size <= 0) b.size = 0, b.state = Bit::Gone;
      continue;
    }
    moving = true;
    b.vel.y -= kFall * dt;
    const glm::vec3 to = b.pos + b.vel * dt;
    if (glm::vec2 n; b.pos.y < 3 && left_.stops({b.pos.x, b.pos.z}, {to.x, to.z}, .06f, b.pos.y < .9f, n)) {
      const float in = b.vel.x * n.x + b.vel.z * n.y;
      if (in < 0) b.vel.x -= 1.25f * in * n.x, b.vel.z -= 1.25f * in * n.y;
    }
    b.pos += b.vel * dt;
    b.turn = glm::normalize(glm::angleAxis(b.spin * dt, b.axis) * b.turn);
    const float reach = reachDown(glm::mat3_cast(b.turn * base), b.half), floor = height(r, {b.pos.x, b.pos.z});
    if (b.pos.y - reach > floor || b.vel.y > 0) continue;
    if (b.bounces == 0 && b.volume > .02f && effects && ++dusty <= 3) effects->landed(b.pos, std::min(.8f, .3f + std::cbrt(b.volume)));
    b.pos.y = floor + reach;
    const float hard = -b.vel.y;
    b.vel.y = hard * .24f, b.vel.x *= .5f, b.vel.z *= .5f, b.spin *= .5f;
    if (++b.bounces >= 3 || hard < 1.6f) land(r, b);
  }
  r.moving = moving;
}
void Wreckage::pose(Ruin& r) const {
  r.shown.bones.resize(r.bits.size());
  for (size_t i = 0; i < r.bits.size(); ++i) {
    const Bit& b = r.bits[i];
    glm::mat4 m = glm::translate(glm::mat4(1), b.pos) * glm::mat4_cast(b.turn);
    m = glm::scale(m, glm::vec3(b.size)) * glm::translate(glm::mat4(1), -b.home);
    r.shown.bones[i] = r.back * m * r.shown.transform;
  }
  r.shown.still = !r.moving;
  if (std::all_of(r.share.begin(), r.share.end(), [](float s) { return s <= 0; })) r.shown.glow = 0;
}

void Wreckage::follow(const World& w, Effects& effects, bool quiet) {
  const std::vector<Damage>& now = w.damage();
  if (now.size() == seen_.size() && std::equal(now.begin(), now.end(), seen_.begin(), [](const Damage& a, const Damage& b) { return a.piece == b.piece && a.left == b.left; })) return;
  // Something is whole again: a new round, or it never happened after all.
  for (const Damage& d : seen_) {
    const float share = w.whole(d.piece);
    if (share * w.pieces()[d.piece].shape.health <= d.left + 1e-4f) continue;
    quiet = true;
    std::erase_if(ruins_, [&](const Ruin& r) { return r.crate < 0 && std::find(r.pieces.begin(), r.pieces.end(), int(d.piece)) != r.pieces.end(); });
  }
  std::vector<int> props;
  for (const Damage& d : now) for (const int p : shows_[d.piece]) props.push_back(p);
  std::sort(props.begin(), props.end());
  props.erase(std::unique(props.begin(), props.end()), props.end());
  seen_ = now;
  left_.take(w.arena(), w.standing());
  for (const int p : props) {
    auto it = std::find_if(ruins_.begin(), ruins_.end(), [&](const Ruin& r) { return r.crate < 0 && r.prop == p; });
    const bool fresh = it == ruins_.end();
    if (fresh) {
      Ruin r = raise(w, p);
      if (r.stands < 0 || r.bits.empty()) continue;
      ruins_.push_back(std::move(r)), it = ruins_.end() - 1;
    }
    loosen(*it, w, quiet);
    if (quiet) for (int i = 0; i < 180 && it->moving; ++i) move(*it, 1 / 30.f, nullptr);
    if (quiet) it->moving = true;                            // posed once more
  }
  gone_.clear();
  for (const Ruin& r : ruins_) if (r.stands >= 0) gone_.push_back(uint32_t(r.stands));
  std::sort(gone_.begin(), gone_.end());
  const std::vector<LightDef>& lights = w.arena().lights;
  for (size_t i = 0; i < lights.size(); ++i) effects.lit(i, w.burns(lights[i]));
}
void Wreckage::update(const World& w, Effects& effects, float dt) {
  if (!content_ || shows_.size() != w.pieces().size()) return;
  follow(w, effects, false);
  blows_.clear();
  crates(w, dt);
  for (Ruin& r : ruins_) {
    const bool before = r.moving;
    for (float left = std::min(dt, .1f); left > 1e-5f; left -= 1 / 60.f) move(r, std::min(left, 1 / 60.f), &effects);
    if (before || r.moving) pose(r);
  }
}
void Wreckage::page(Content& c, const World& w) const {
  std::vector<int> now, changed;
  for (const Damage& d : w.damage()) if (d.left <= 0 && w.pieces()[d.piece].wall >= 0) now.push_back(d.piece);
  if (now == c.paged) return;
  std::set_symmetric_difference(now.begin(), now.end(), c.paged.begin(), c.paged.end(), std::back_inserter(changed));
  for (const int i : changed) flat::redraw(*c.renderer, w.arena(), left_.walls(), w.pieces()[size_t(i)].shape);
  c.paged = std::move(now);
}
void Wreckage::emit(FrameScene& s) const {
  s.gone = gone_;
  for (const Ruin& r : ruins_) if (!r.shown.bones.empty()) s.instances.push_back(r.shown);
}
}  // namespace vor
