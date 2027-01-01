#include "ops.h"
#include <algorithm>
#include <cmath>
// Objects of the arena that can be broken. What an attack does to one follows from its force and from what the object is made of, so a sword
// never gets through a stone wall however long it goes on, and a rocket does at once. Long walls break piece by piece.
namespace vor {
namespace {
constexpr float kPi = 3.14159265f;
constexpr float kNearBlast = .35f, kFarBlast = .35f;   // up to this share of its reach a blast does all its damage, and at the end this much of it is left
constexpr float kScrap = .02f;                          // with less of its health than this left it falls as well
}  // namespace

Force forceOf(const Effect& e) {
  if (e.force != Force::Auto) return e.force;
  if (e.splash > 0) return Force::Blast;
  switch (e.kind) {
    case EffectKind::MeleeCone: case EffectKind::Dash: case EffectKind::Touch: case EffectKind::Recall: return Force::Blade;
    case EffectKind::Projectile: return e.wielded ? Force::Blade : e.heavy ? Force::Blunt : e.type == DamageType::Physical ? Force::Bullet : Force::Magic;
    case EffectKind::Lob: case EffectKind::Detonate: return Force::Blast;
    default: return Force::Magic;
  }
}
float breaking(Force f, Stuff s) {
  static constexpr float kTable[kForces][kStuffs] = {
    //      -  wood  stone iron  bone
    /* auto   */ {0, 0, 0, 0, 0}, /* none */ {0, 0, 0, 0, 0},
    /* blade  */ {0, 1, 0, 0, .5f},
    /* bullet */ {0, .5f, 0, 0, .25f},
    /* blunt  */ {0, 2, 1.5f, .3f, 2},
    /* blast  */ {0, 4, 3, 1, 4},
    /* fire   */ {0, 1.5f, 0, 0, 0},
    /* magic  */ {0, .5f, 0, 0, .25f}};
  return kTable[size_t(f)][size_t(s)];
}
const char* nameOf(Stuff s) {
  static constexpr const char* kNames[kStuffs] = {"", "wood", "stone", "iron", "bone"};
  return kNames[size_t(s)];
}

// Every piece gets its number once and for all: the parts of the walls first, then what is in nobody's way.
void World::Ops::number(Fixed& f) {
  f.firstPiece.assign(f.arena.walls.size(), -1);
  for (size_t i = 0; i < f.arena.walls.size(); ++i) {
    const Wall& each = f.arena.walls[i];
    if (each.health <= 0 || each.stuff == Stuff::None) continue;
    f.firstPiece[i] = int(f.pieces.size());
    for (int k = 0; k < each.parts; ++k) f.pieces.push_back({int(i), k, -1, partOf(each, k, k + 1)});
  }
  f.loose = {};
  f.loose.half = f.arena.half;
  for (size_t i = 0; i < f.arena.props.size(); ++i) {
    const PropDef& p = f.arena.props[i];
    if (p.health <= 0 || p.stuff == Stuff::None || !p.on.empty()) continue;
    Wall at;
    at.center = {p.pos.x, p.pos.z}, at.half = glm::vec2(p.size), at.circle = true, at.low = true, at.height = 1.6f, at.stuff = p.stuff, at.health = p.health;
    f.looseFirst.push_back(int(f.pieces.size()));
    f.pieces.push_back({-1, 0, int(i), at});
    f.loose.walls.push_back(at);
  }
  f.looseMap.build(f.loose);
}

float World::whole(int piece) const {
  const auto at = std::lower_bound(damage_.begin(), damage_.end(), piece, [](const Damage& d, int n) { return int(d.piece) < n; });
  return at == damage_.end() || int(at->piece) != piece ? 1.f : at->left / pieces()[size_t(piece)].shape.health;
}

bool World::burns(const LightDef& l) const {
  if (l.of < 0 || damage_.empty()) return true;
  const std::vector<int>& on = arena().props[size_t(l.of)].on;
  int piece = -1;
  float best = 1e30f;
  for (const Damage& d : damage_) if (pieces()[d.piece].prop == l.of) return d.left > 0;
  for (const int wall : on) for (int k = 0; k < arena().walls[size_t(wall)].parts && fixed_->firstPiece[size_t(wall)] >= 0; ++k) {      // the closest of what holds it up
    glm::vec2 n;
    const float far = -penetration(pieces()[size_t(fixed_->firstPiece[size_t(wall)] + k)].shape, {l.pos.x, l.pos.z}, 0, n);
    if (far < best) best = far, piece = fixed_->firstPiece[size_t(wall)] + k;
  }
  return piece < 0 || whole(piece) > 0;
}
std::vector<Wall> World::standing() const {
  std::vector<Wall> out;
  const Ground here = terrain();
  for (size_t i = 0; i < arena().walls.size(); ++i) vor::standing(here, i, [&](const Wall& each, size_t) { out.push_back(each); return false; });
  return out;
}

void World::collapse() {
  holes_.clear(), cleared_.clear();
  for (const Damage& d : damage_) {
    const Piece& p = pieces()[d.piece];
    if (d.left > 0 || p.wall < 0) continue;
    if (holes_.empty()) holes_.assign(arena().walls.size(), 0);
    holes_[size_t(p.wall)] |= uint8_t(1u << unsigned(p.part));
  }
  if (holes_.empty()) return;
  const Ground here = terrain();
  const Fixed& f = *fixed_;
  for (const Damage& d : damage_) {              // where bots can walk now
    const Piece& p = pieces()[d.piece];
    if (d.left > 0 || p.wall < 0) continue;
    const glm::vec2 size = glm::vec2(p.shape.circle ? p.shape.half.x : glm::length(p.shape.half)) + f.gridRoom;
    const glm::vec2 lo = (p.shape.center - size + arena().half) / f.gridCell, hi = (p.shape.center + size + arena().half) / f.gridCell;
    for (int y = std::max(0, int(lo.y)); y <= std::min(f.gridH - 1, int(hi.y)); ++y)
      for (int x = std::max(0, int(lo.x)); x <= std::min(f.gridW - 1, int(hi.x)); ++x) {
        const int cell = y * f.gridW + x;
        if (!f.grid[size_t(cell)] && !overlaps(here, (glm::vec2(float(x), float(y)) + .5f) * f.gridCell - arena().half, f.gridRoom, true)) cleared_.push_back(cell);
      }
  }
  std::sort(cleared_.begin(), cleared_.end());
  cleared_.erase(std::unique(cleared_.begin(), cleared_.end()), cleared_.end());
}

bool World::Ops::batter(int piece, const Blow& b, float damage, glm::vec2 at, glm::vec2 dir) {
  if (w.phase_ != Phase::Fighting) return false;
  const Wall& shape = w.pieces()[size_t(piece)].shape;
  damage *= breaking(b.force, shape.stuff) * b.wreck;
  if (!(damage > 0)) return false;
  auto it = std::lower_bound(w.damage_.begin(), w.damage_.end(), piece, [](const Damage& d, int n) { return int(d.piece) < n; });
  if (it == w.damage_.end() || int(it->piece) != piece) it = w.damage_.insert(it, {uint16_t(piece), shape.health});
  if (it->left <= 0) return false;
  const float before = it->left;
  it->left = std::max(0.f, before - damage);
  if (it->left < shape.health * kScrap) it->left = 0;
  Event e;
  e.kind = it->left > 0 ? EventKind::Battered : EventKind::Crumbled, e.fighter = b.by, e.other = piece, e.slot = b.slot, e.pos = at, e.dir = dir;
  e.amount = (before - it->left) / shape.health, e.fx = nameOf(shape.stuff), e.pick = int(b.force);
  const bool gone = it->left <= 0;
  w.events_.push_back(std::move(e));
  if (gone && w.pieces()[size_t(piece)].wall >= 0) w.collapse();
  return true;
}

World::Ops::Blow World::Ops::blowOf(const Effect& e, int by, int slot) const { return {forceOf(e), e.wreck, by, slot}; }

// A single wall, where it was hit.
void World::Ops::batterWall(int wall, const Blow& b, float damage, glm::vec2 at, glm::vec2 dir) {
  if (wall < 0 || w.fixed_->firstPiece[size_t(wall)] < 0) return;
  const Wall& whole = w.arena().walls[size_t(wall)];
  const unsigned gone = w.holes_.empty() ? 0u : w.holes_[size_t(wall)];
  int best = -1;                                 // beside a gap the closest part may be the one that isn't there any more
  const int aim = partAt(whole, at);
  for (int k = 0; k < whole.parts; ++k) if (!(gone >> k & 1u) && (best < 0 || std::abs(k - aim) < std::abs(best - aim))) best = k;
  if (best >= 0) batter(w.fixed_->firstPiece[size_t(wall)] + best, b, damage, at, dir);
}

// Everything within `reach` for which `share` of the closest point is above zero gets that much of the damage. Walls in front protect what is behind them.
template <class Share> void World::Ops::batterAll(glm::vec2 c, float reach, const Blow& b, float damage, Share&& share) {
  if (w.phase_ != Phase::Fighting || damage <= 0 || (breaking(b.force, Stuff::Wood) <= 0 && breaking(b.force, Stuff::Stone) <= 0)) return;
  struct Found { int piece; float damage; glm::vec2 at, dir; };
  std::vector<Found> found;
  const auto look = [&](int piece) {
    const Piece& p = w.pieces()[size_t(piece)];
    glm::vec2 n;
    const float depth = penetration(p.shape, c, 0, n);
    const glm::vec2 near = depth < 0 ? c + n * depth : c;
    const float part = -depth > reach ? 0.f : share(near, std::max(0.f, -depth));
    if (part <= 0) return;
    if (depth < 0) {
      const Sweep first = sweepCircle(w.ground(), c, near, .01f, false);
      if (first.hit && (p.wall < 0 || first.wall != p.wall) && glm::distance(c + (near - c) * first.t, near) > .06f) return;
    }
    found.push_back({piece, damage * part, near, norm(depth < 0 ? near - c : p.shape.center - c, {0, 1})});
  };
  int last = -1;
  nearby(w.terrain(), c, c, reach, [&](const Wall&, size_t i) {
    if (int(i) == last || w.fixed_->firstPiece[i] < 0) return false;
    last = int(i);
    for (int k = 0; k < w.arena().walls[i].parts; ++k) if (w.holes_.empty() || !(w.holes_[i] >> k & 1)) look(w.fixed_->firstPiece[i] + k);
    return false;
  });
  nearby(Ground{w.fixed_->loose, nullptr, &w.fixed_->looseMap}, c, c, reach, [&](const Wall&, size_t i) { look(w.fixed_->looseFirst[i]); return false; });
  for (const Found& f : found) batter(f.piece, b, f.damage, f.at, f.dir);
  for (Crate& each : w.crates_) {
    const glm::vec2 to = each.pos - c, dir = norm(to, {0, 1});
    const float far = std::max(0.f, glm::length(to) - Crate::kRadius);
    if (each.gone || far > reach) continue;
    const float part = share(c + dir * far, far);
    if (part > 0 && !sweepCircle(w.terrain(), c, each.pos, .01f, false).hit) smash(each, b, damage * part, c + dir * far, dir);
  }
}
void World::Ops::blast(glm::vec2 c, float reach, const Blow& b, float damage) {
  batterAll(c, reach, b, damage, [&](glm::vec2, float far) { return 1 - (1 - kFarBlast) * std::clamp((far / reach - kNearBlast) / (1 - kNearBlast), 0.f, 1.f); });
}
void World::Ops::swing(glm::vec2 c, glm::vec2 dir, float reach, float halfAngle, const Blow& b, float damage) {
  batterAll(c, reach, b, damage, [&](glm::vec2 near, float far) { return far < .3f || std::abs(std::remainder(angleOf(near - c) - angleOf(dir), 2 * kPi)) <= halfAngle ? 1.f : 0.f; });
}
// A fence in the way gives in to somebody who runs into it hard enough, within a tenth of a second or so.
void World::Ops::ram(Fighter& f, glm::vec2 from) {
  constexpr float kPress = .1f;
  const Effect& e = w.memory_[size_t(f.id)].dash;
  const Blow b = blowOf(e, f.id, w.memory_[size_t(f.id)].dashSlot);
  const float radius = w.def(f.def).width(), damage = std::max(e.damage, e.slam);
  brush(from, f.pos, std::max(e.radius, radius), b, damage);
  const Sweep s = sweepCircle(w.ground(), f.pos, f.pos + f.castDir * .08f, radius - .01f, true);
  if (!s.hit || glm::dot(s.normal, f.castDir) >= -.35f) return;
  smashBuilt(s.built, b, damage, f.pos - s.normal * radius, f.castDir);
  if (s.wall >= 0) batterWall(s.wall, b, damage * kStep / kPress, f.pos - s.normal * radius, f.castDir);
}
// What something hits on its way without being held up. Each thing counts once, in the step that comes past its middle.
void World::Ops::brush(glm::vec2 from, glm::vec2 to, float radius, const Blow& b, float damage, float height) {
  if (w.phase_ != Phase::Fighting || damage <= 0 || from == to || breaking(b.force, Stuff::Wood) <= 0) return;
  const glm::vec2 way = to - from;
  int found[8], n = 0;
  nearby(Ground{w.fixed_->loose, nullptr, &w.fixed_->looseMap}, from, to, radius, [&](const Wall& each, size_t i) {
    const float t = glm::dot(each.center - from, way) / glm::dot(way, way);
    if (t >= 0 && t < 1 && height < each.height && glm::distance(from + way * t, each.center) < radius + each.half.x) found[n++] = w.fixed_->looseFirst[i];
    return n == 8;
  });
  for (int i = 0; i < n; ++i) batter(found[i], b, damage, w.pieces()[size_t(found[i])].shape.center, norm(way, {0, 1}));
  for (Crate& c : w.crates_) {
    const float t = glm::dot(c.pos - from, way) / glm::dot(way, way);
    if (!c.gone && t >= 0 && t < 1 && height < Crate::kHeight && glm::distance(from + way * t, c.pos) < radius + Crate::kRadius) smash(c, b, damage, c.pos, norm(way, {0, 1}));
  }
}

void Obstacles::take(const ArenaDef& arena, std::vector<Wall> walls) { left_.half = arena.half, left_.walls = std::move(walls), map_.build(left_); }
bool Obstacles::stops(glm::vec2 from, glm::vec2 to, float radius, bool low, glm::vec2& normal) const {
  const Sweep s = sweepCircle(Ground(left_, nullptr, &map_), from, to, radius, low);
  normal = s.normal;
  return s.hit;
}
float distanceTo(const Wall& w, glm::vec2 p) { glm::vec2 n; return -penetration(w, p, 0, n); }
}  // namespace vor
