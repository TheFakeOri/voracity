#include "ops.h"
#include <algorithm>
// What can be heard. A blind fighter knows opponents by this alone, and so does a bot that plays one. The numbers are metres: how far a noise
// carries. Whoever listens (Fighter::hearing) hears everything, even breathing.
namespace vor {
namespace {
constexpr float kLouderLit = .05f;             // a noise carries this much farther with every stack of Lit on whoever makes it, up to kLitTold of them
constexpr float kStepLength = 1.7f, kStepReach = 8.5f, kStepSpeed = 5.f;    // steps at this speed carry that far; slower ones are quieter
constexpr float kBreath = 1.1f, kBreathReach = .55f;                       // breathing is only heard from those who are lit, this far for every stack
constexpr float kClink = 8;                    // the coins of a wild creature, whenever others would breathe
constexpr float kCrackle = .5f;                // burning ground
constexpr size_t kMostNoises = 32;
constexpr float kFar = 1000;
}  // namespace

void World::Ops::noise(const Fighter& who, glm::vec2 pos, float reach, float loud, bool body) {
  uint64_t ears = 0;
  const float lit = float(std::min(who.lit, kLitTold));
  reach *= 1 + kLouderLit * lit;
  for (const Fighter& o : w.fighters_)
    if (o.team != who.team && w.byEar(o) && (o.hearing > 0 || (reach > 0 && glm::distance(o.pos, pos) <= reach))) ears |= uint64_t(1) << unsigned(o.id);
  if (!ears) return;
  if (w.noises_.size() >= kMostNoises) w.noises_.erase(w.noises_.begin());
  w.noises_.push_back({who.id, pos, loud, 0, .9f + .5f * loud + .025f * lit, ears, who.lit, body});
}

void World::Ops::listen() {
  for (Noise& n : w.noises_) n.age += kStep;
  std::erase_if(w.noises_, [](const Noise& n) { return n.age >= n.life; });
  if (std::none_of(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& f) { return w.byEar(f); })) return;
  for (const Event& e : w.events_) {
    if (e.fighter < 0) continue;
    const Fighter& f = w.fighters_[size_t(e.fighter)];
    switch (e.kind) {
      case EventKind::CastStart: if (e.amount >= .15f) noise(f, e.pos, 9, .4f, true); break;
      case EventKind::EffectFired: {
        EffectKind kind = EffectKind::Aid;
        const AbilityDef& a = w.def(e.def >= 0 ? e.def : f.def).ability(std::max(0, e.slot), e.pick);
        if (e.item >= 0) for (const Effect& x : w.shop().items[size_t(e.item)].power.effects) if (x.fx == e.fx) { kind = x.kind; break; }
        for (const Effect& x : a.list(f.castRaged, f.castLast, f.charged >= 1)) if (e.item < 0 && x.fx == e.fx && x.kind != EffectKind::Dash) { kind = x.kind; break; }
        const bool here = glm::distance(e.pos, f.pos) < 1.5f;
        if (kind == EffectKind::Projectile) noise(f, f.pos, kFar, 1.f, true);           // a gun, a thrown knife: loud enough for the whole arena
        else if (kind == EffectKind::AreaBurst) noise(f, e.pos, kFar, 1.2f, here);
        else if (kind == EffectKind::MeleeCone) noise(f, f.pos, 14, .8f, true);
        else noise(f, f.pos, 10, .5f, true);
        break;
      }
      case EventKind::DashStart: noise(f, e.pos, 14, .75f, true); break;
      case EventKind::DashEnd: noise(f, e.pos, 9, .5f, true); break;
      case EventKind::Reload: noise(f, e.pos, 9, .4f, true); break;
      case EventKind::Hit: if (e.other >= 0) noise(w.fighters_[size_t(e.other)], e.pos, 14, .6f + .6f * std::min(1.f, e.amount / 20), true); break;
      case EventKind::RageFull: case EventKind::Death: noise(f, e.pos, kFar, 1.3f, true); break;
      case EventKind::Became: case EventKind::Summoned: case EventKind::ShieldBroke: noise(f, e.pos, 14, .8f, true); break;
      case EventKind::Aided: case EventKind::Purged: noise(f, e.pos, 9, .5f, true); break;
      case EventKind::WallHit: case EventKind::Landed: case EventKind::EchoStart: case EventKind::Struck: case EventKind::Reflected: case EventKind::Bounced: case EventKind::Stepped: noise(f, e.pos, 14, .5f, false); break;
      case EventKind::Placed: case EventKind::Sprung: case EventKind::Ordered: noise(f, e.pos, 12, .7f, false); break;
      case EventKind::Gone: if (e.amount == 2) noise(f, e.pos, 14, .8f, false); break;
      case EventKind::Detonated: noise(f, e.pos, kFar, 1.3f, false); break;
      default: break;
    }
  }
  for (const Zone& z : w.zones_)
    if (int(z.age / kCrackle) != int((z.age - kStep) / kCrackle)) noise(w.fighters_[size_t(z.owner)], z.pos, 14, .5f * z.radius, false);
  if (w.phase_ != Phase::Fighting) return;
  for (const Fighter& f : w.fighters_) {
    if (f.act == Act::Dead || f.entering > 0 || f.aloft() || f.slip > 0) continue;
    Memory& m = w.memory_[size_t(f.id)];
    const float speed = glm::length(f.vel);
    if (speed > .8f && !f.dashing && (m.stride += speed * kStep) >= kStepLength) {
      m.stride = 0;
      const float hard = std::clamp(speed / kStepSpeed, .35f, 1.3f);
      noise(f, f.pos, kStepReach * hard, .35f + .2f * hard, true);
    }
    if ((m.breath -= kStep) <= 0) m.breath = kBreath, noise(f, f.pos, f.wild() ? kClink : kBreathReach * float(std::min(f.lit, kLitTold)), .35f, true);
  }
}

// The latest noise that came from this fighter itself. Null if there is none in the air.
const Noise* World::Ops::heard(const Fighter& self, int owner, const Noise* before) const {
  const Noise* last = nullptr;
  for (const Noise& n : w.noises_)
    if (n.owner == owner && n.body && w.hears(self, n) && (!before || n.age > before->age) && (!last || n.age < last->age)) last = &n;
  return last;
}
}  // namespace vor
