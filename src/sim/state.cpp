#include "ops.h"
#include <cmath>
#include <cstring>
#include <type_traits>
// Everything about a world that changes, listed once and used for comparing, saving and loading.
namespace vor {
namespace {
constexpr uint32_t kMost = 4096;      // of anything in a list, so a broken packet can't ask for all the memory

struct Hasher {
  uint64_t h = 1469598103934665603ull;
  static constexpr bool kLoading = false;
  void bytes(const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull; }
};
struct Saver {
  std::vector<uint8_t> out;
  static constexpr bool kLoading = false;
  void bytes(const void* p, size_t n) { const auto* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); }
};
struct Loader {
  const std::vector<uint8_t>& in;
  size_t at = 0;
  bool ok = true;
  static constexpr bool kLoading = true;
  void bytes(void* p, size_t n) {
    if (!ok || in.size() - at < n) { ok = false; std::memset(p, 0, n); return; }
    std::memcpy(p, in.data() + at, n);
    at += n;
  }
};

template <class A, class T> void one(A& a, T& v) {
  if constexpr (std::is_same_v<T, bool>) {
    uint8_t b = v;
    a.bytes(&b, 1);
    if constexpr (A::kLoading) v = b != 0;
  } else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) {
    a.bytes(&v, sizeof v);
    if constexpr (A::kLoading && std::is_floating_point_v<T>) if (!std::isfinite(v)) a.ok = false, v = 0;
  } else if constexpr (std::is_same_v<T, glm::vec2>) {
    one(a, v.x), one(a, v.y);
  } else if constexpr (std::is_same_v<T, std::string>) {
    uint32_t n = uint32_t(v.size());
    one(a, n);
    if constexpr (A::kLoading) { if (n > 256) a.ok = false; v.resize(a.ok ? n : 0); }
    a.bytes(v.data(), v.size());
  } else if constexpr (std::is_array_v<T>) {
    for (auto& each : v) one(a, each);
  } else if constexpr (requires { v.push_back(v[0]); }) {
    uint32_t n = uint32_t(v.size());
    one(a, n);
    if constexpr (A::kLoading) { if (n > kMost) a.ok = false; v.resize(a.ok ? n : 0); }
    for (auto& each : v) one(a, each);
  } else {
    fields(a, v);
  }
}
template <class A, class... T> void each(A& a, T&... v) { (one(a, v), ...); }

template <class A> void fields(A& a, Effect& e) {
  each(a, e.kind, e.at, e.damage, e.knockback, e.stun, e.slow, e.slowTime, e.range, e.radius, e.halfAngle, e.speed, e.duration, e.pierce, e.invulnerable, e.hitOnPass,
       e.fx, e.spread, e.moveSpread, e.fuse, e.blind, e.burn, e.burnDamage, e.shots, e.model, e.count, e.fan, e.bleed, e.bleedTime, e.execute, e.toAim, e.echo, e.purge);
}
template <class A> void fields(A& a, Fighter& f) {
  each(a, f.id, f.def, f.team, f.brain, f.pos, f.vel, f.knock, f.facing, f.health, f.stunned, f.slowed, f.slowAmount, f.invulnerable, f.act, f.actTime, f.castSlot, f.castTime, f.castDir,
       f.dashing, f.cooldown, f.respawn, f.home, f.castPoint, f.blinded, f.blindFor, f.swapped, f.shots, f.hops, f.air, f.hopMissed, f.rage, f.enraged, f.castRaged,
       f.shells, f.reload, f.reloadFor, f.wound, f.bleeds, f.bleed);
}
template <class A> void fields(A& a, Projectile& p) { each(a, p.id, p.owner, p.team, p.pos, p.vel, p.radius, p.travelled, p.effect, p.hitMask, p.slot); }
template <class A> void fields(A& a, Lob& l) { each(a, l.id, l.owner, l.team, l.slot, l.from, l.to, l.time, l.flight, l.effect); }
template <class A> void fields(A& a, Echo& x) { each(a, x.id, x.owner, x.team, x.slot, x.from, x.to, x.time, x.duration, x.radius, x.effect, x.hitMask); }
template <class A> void fields(A& a, Zone& z) { each(a, z.id, z.owner, z.team, z.slot, z.pos, z.radius, z.age, z.life, z.next, z.effect); }
}  // namespace

template <class A> bool World::all(A& a, World& w) {
  each(a, w.phase_, w.phaseTime_, w.score_, w.toWin_, w.rng_, w.made_, w.fighters_, w.projectiles_, w.lobs_, w.zones_, w.echoes_);
  uint32_t n = uint32_t(w.memory_.size());
  one(a, n);
  if (n != w.memory_.size()) return false;
  for (Memory& m : w.memory_) {
    uint64_t next = m.nextEffect;
    each(a, m.buffer, m.held, m.spent, next, m.dashLeft, m.dashVel, m.dash, m.dashHits, m.castReach, m.flinch, m.hopQueued, m.grounded, m.lastHitBy,
         m.dashFrom, m.sinceShot, m.calm, m.woundRate, m.bleedRate, m.bleedNext, m.bleedBy, m.bleedSlot);
    each(a, m.target, m.dodged, m.think, m.seenAge, m.aimError, m.lead, m.strafe, m.strafeTime, m.pathTime, m.evade, m.stuckTime, m.want, m.seenPos, m.seenVel, m.evadeDir,
         m.waypoint, m.stuckPos, m.heading, m.visible, m.lost, m.avoided, m.pick, m.attack, m.skill, m.hopping, m.dashIn, m.dashOut, m.detour);
    m.nextEffect = size_t(next);
  }
  return true;
}

uint32_t World::checksum() const {
  Hasher h;
  all(h, const_cast<World&>(*this));       // nothing but a loader writes
  return uint32_t(h.h ^ h.h >> 32);
}
std::vector<uint8_t> World::save() const {
  Saver s;
  all(s, const_cast<World&>(*this));
  return std::move(s.out);
}
bool World::load(const std::vector<uint8_t>& data) {
  World next = *this;
  Loader l{data};
  if (!all(l, next) || !l.ok || l.at != data.size() || next.fighters_.size() != fighters_.size() || next.made_.size() != made_.size()) return false;
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter &f = next.fighters_[i], &now = fighters_[i];
    if (f.id != now.id || f.def != now.def || f.team != now.team || f.brain != now.brain) return false;
  }
  if (!next.sane()) return false;
  next.events_.clear();
  next.pending_.clear();
  *this = std::move(next);
  return true;
}

// Whatever is used as an index, a divisor or a count.
bool World::sane() const {
  const auto someone = [&](int id) { return id >= 0 && size_t(id) < fighters_.size(); };
  const auto slot = [](int s) { return s >= -1 && s < SlotCount; };
  const auto effect = [](const Effect& e) { return e.kind <= EffectKind::SwapWeapon && e.count >= 1 && e.count <= 64 && e.speed >= 0 && e.duration >= 0 && e.radius >= 0; };
  if (phase_ > Phase::RoundOver || toWin_ < 0 || rng_ == 0) return false;
  for (const int n : made_) if (n < 0) return false;
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter& f = fighters_[i];
    const Memory& m = memory_[i];
    if (f.act > Act::Dead || !slot(f.castSlot) || (f.castSlot >= 0 && castEffects(f).empty()) || !effect(m.dash)) return false;
    if (f.bleed > 0 && (!someone(m.bleedBy) || !slot(m.bleedSlot))) return false;
    if (m.lastHitBy != -1 && !someone(m.lastHitBy)) return false;
  }
  const auto things = [&](const auto& list) {
    for (const auto& t : list) if (!someone(t.owner) || !slot(t.slot) || !effect(t.effect)) return false;
    return true;
  };
  return things(projectiles_) && things(lobs_) && things(zones_) && things(echoes_);
}
}  // namespace vor
