#include "ops.h"
#include <algorithm>
// Lasting effects: who gets one, how the stacks count, and how they wear off. The list on the fighter is what counts; the plain numbers next
// to it, like Fighter::slowAmount, are added up from it here.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kMostSlow = .95f, kPi = 3.14159265f, kPerSecond = 4, kLitUp = .2f;   // kPerSecond: stacks of Lit in the light of a hand; kLitUp: seconds somebody stays in view after a camera saw them

const std::vector<LastingDef>& common() {        // in the order of enum Shared
  static const std::vector<LastingDef> all = [] {
    std::vector<LastingDef> c(SharedCount);
    const auto one = [&](Shared kind, const char* id, const char* name) -> LastingDef& { c[kind].id = id, c[kind].name = name, c[kind].icon = std::string("ui/lasting/") + id + ".png"; return c[kind]; };
    one(Stun, "stun", "Stunned").stun = true, c[Stun].time = 1;
    one(Slow, "slow", "Slowed").slow = 1;
    one(Blind, "blind", "Blinded").blind = true, c[Blind].time = 2;
    one(Bleed, "bleed", "Bleeding").damage = 1, c[Bleed].most = kNoLimit, c[Bleed].time = 8;
    one(Lit, "lit", "Lit").most = 40, c[Lit].weak[size_t(DamageType::Magical)] = .005f, c[Lit].time = 3, c[Lit].wear = Wear::OneByOne, c[Lit].full = "stun", c[Lit].fullIndex = Stun, c[Lit].fullTime = 2;
    one(Haste, "haste", "Faster").haste = 1, c[Haste].good = true;
    one(Boost, "boost", "Stronger").boost = 1, c[Boost].good = true;
    return c;
  }();
  return all;
}
}  // namespace

std::vector<LastingDef> lastingOf(const std::vector<CharacterDef>& defs) {
  std::vector<LastingDef> all = common();
  for (const CharacterDef& d : defs) all.insert(all.end(), d.lasting.begin(), d.lasting.end());
  return all;
}

std::vector<LastingDef> lastingOf(const std::vector<CharacterDef>& defs, const ShopDef& shop) {
  std::vector<LastingDef> all = lastingOf(defs);
  all.insert(all.end(), shop.lasting.begin(), shop.lasting.end());
  return all;
}

// Without a new stack it only renews what is already there.
void World::Ops::inflict(Fighter& f, int kind, int stacks, float time, float power, int by, int slot, DamageType type) {
  if (kind < 0 || size_t(kind) >= w.fixed_->lasting.size() || power <= 0 || f.act == Act::Dead) return;
  const LastingDef& k = w.lasting(kind);
  if (k.blind && w.def(f.def).blind) return;             // nothing to take away
  if (time <= 0) time = k.time;
  const Fighter& from = w.fighters_[size_t(by)];
  const float longer = std::max(.2f, 1 + w.stats(from).effects + (slot >= 0 ? w.gift(from, slot).effects : 0.f) - (from.team != f.team ? w.stats(f).tough : 0.f));
  time *= longer;
  auto s = std::find_if(f.lasting.begin(), f.lasting.end(), [&](const Status& each) { return each.kind == kind; });
  if (s == f.lasting.end()) {
    if (stacks <= 0) return;
    s = f.lasting.insert(s, Status{kind, 0, 0, time, power, by, slot, kLastingTick, type});
  }
  const bool sets = k.fullIndex >= 0;
  if (sets && s->stacks >= k.most) return;                // it has gone off already
  const int before = s->stacks, now = std::min(k.most, before + std::max(0, stacks));
  s->stacks = now;
  if (now > before && from.team != f.team && !f.monster()) {
    Fighter& own = w.fighters_[size_t(by)];
    strive(own, Quest::Stacks, float(now - before), float(kind));
    if (k.stun && before == 0) strive(own, Quest::Stuns, 1);
  }
  s->power = std::max(s->power, power);
  if (time >= s->left) s->left = s->lasts = time;
  if (sets && now >= k.most) s->left = s->lasts = k.fullTime * longer;
  if (stacks > 0) s->by = by, s->slot = slot, s->type = type;
  sum(f);
  if (k.root && stacks > 0 && f.dashing) {
    if (f.castSlot == Slot::Dash) f.castSlot = -1, f.castTime = 0, f.hops = 0;
    endDash(f);
    f.vel = {0, 0};
  }
  if (k.stun && stacks > 0) {
    endDash(f);
    f.guard = f.charging = f.answer = 0;
    breakOff(f);
  }
  if (now <= before) return;
  Event& e = emit(EventKind::Afflicted, f, dirOf(f.facing), slot);
  e.fighter = by, e.other = f.id, e.amount = float(now), e.fx = k.id;
  if (sets && now >= k.most) inflict(f, k.fullIndex, 1, k.fullTime, 1, by, slot);
  if (k.skip > 0 && now >= k.most) {
    std::erase_if(f.lasting, [&](const Status& each) { return each.kind == kind; });
    sum(f);
    skip(f, k.skip, by);
    if (f.bay == Bay::Later) f.owed = k.strike, f.owedTo = by;
  }
}

void World::Ops::inflict(Fighter& f, const Apply& a, int by, int slot, DamageType type) {
  if (a.chance < 1) {
    float chance = a.chance;
    for (const Fighter& c : w.fighters_) if (c.owner == by && c.act != Act::Dead) chance += w.def(c.def).summon.cuts;
    if (random() >= chance) return;
  }
  inflict(f, a.index, a.stacks, a.time, a.power, by, slot, type);
}

// One step of everything that is on a fighter.
void World::Ops::wear(Fighter& f) {
  if (f.lasting.empty()) return;
  for (Status& s : f.lasting) {
    const LastingDef& k = w.lasting(s.kind);
    if (k.damage > 0 && w.phase_ == Phase::Fighting && (s.next -= kStep) < kEps) {
      s.next += kLastingTick;
      Effect bite;
      bite.damage = k.damage * s.power * float(s.stacks) * kLastingTick, bite.fx = k.id, bite.type = s.type;
      hits.push_back({s.by, f.id, s.slot, dirOf(f.facing), std::move(bite), true});
    }
    if (k.time >= kForever) continue;                    // that one stays
    s.left -= kStep;
    if (s.left >= kEps) continue;
    s.left = 0;
    if (k.wear == Wear::OneByOne && s.stacks > 1 && (k.fullIndex < 0 || s.stacks < k.most)) --s.stacks, s.left = s.lasts;
    else s.stacks = 0;
  }
  std::erase_if(f.lasting, [](const Status& s) { return s.stacks <= 0; });
  sum(f);
}

void World::Ops::cure(Fighter& f) { f.lasting.clear(), sum(f); }
void World::Ops::cleanse(Fighter& f) {
  std::erase_if(f.lasting, [&](const Status& s) { return !w.lasting(s.kind).good; });
  sum(f);
  f.madness = 0;                                 // the effect went with the others
  if (f.undone) wake(f);
}

// Of several slows only the strongest counts, and the same goes for whatever makes faster or stronger.
void World::Ops::sum(Fighter& f) {
  f.stunned = f.slowed = f.slowAmount = f.blinded = f.blindFor = f.haste = f.hasted = f.boost = f.boosted = f.frail = f.rooted = 0, f.lit = 0;
  for (const Status& s : f.lasting) {
    const LastingDef& k = w.lasting(s.kind);
    const float n = s.power * float(s.stacks);
    if (k.stun) f.stunned = std::max(f.stunned, s.left);
    if (k.root) f.rooted = std::max(f.rooted, s.left);
    if (k.blind && !w.def(f.def).blind && s.left > f.blinded) f.blinded = s.left, f.blindFor = s.lasts;
    if (k.slow > 0) f.slowAmount = std::max(f.slowAmount, std::min(kMostSlow, k.slow * n)), f.slowed = std::max(f.slowed, s.left);
    if (k.haste > 0) f.haste = std::max(f.haste, k.haste * n), f.hasted = std::max(f.hasted, s.left);
    if (k.boost > 0) f.boost = std::max(f.boost, k.boost * n), f.boosted = std::max(f.boosted, s.left);
    f.frail += k.frail * n;
    if (s.kind == Lit) f.lit = s.stacks;
  }
}

// Whoever stands in somebody's light gets lit: kPerSecond stacks a second, and none wears off before they step out of it. Cameras add theirs,
// but several of them on the same spot count only once.
void World::Ops::beams() {
  for (Fighter& f : w.fighters_) f.turned = std::min(100.f, f.turned + kStep);
  if (w.phase_ != Phase::Fighting) return;
  for (Fighter& o : w.fighters_) {
    if (o.act == Act::Dead || o.rift > 0 || o.height > Fighter::kHigh) continue;       // no light reaches that high
    const float radius = w.def(o.def).radius;
    float hands = 0, eyes = 0;
    int by = -1;
    for (const Thing& t : w.things_)
      if (const ThingDef::Glare& g = w.kind(t).glare; t.team != o.team && w.vivid(t) && w.covers(t, o.pos, radius)) {
        o.shown = std::max(o.shown, kLitUp);
        if (g.rate > eyes) eyes = g.rate, by = t.owner;
      }
    for (const Fighter& f : w.fighters_)
      if (f.team != o.team && w.inBeam(f, o.pos, radius) && w.canSee(f, o) && w.reaches(f, o)) hands += kPerSecond, by = f.id;
    float& light = w.memory_[size_t(o.id)].inLight;
    if (by < 0) { light = std::max(0.f, light - kPerSecond * kStep); continue; }
    light += (hands + eyes) * kStep;
    const int more = int(light + kEps);
    light = std::max(0.f, light - float(more));
    inflict(o, Lit, more, 0, 1, by, -1);
  }
  for (Fighter& f : w.fighters_) {
    const ChasedDef& c = w.def(f.def).chased;
    if (c.index < 0 || f.act == Act::Dead) continue;
    for (const Fighter& o : w.fighters_) {
      if (o.team == f.team || o.act == Act::Dead || o.wild() || o.lit <= 0) continue;
      if (std::abs(std::remainder(angleOf(o.pos - f.pos) - f.facing, 2 * kPi)) < kPi - c.halfAngle) continue;
      inflict(f, c.index, 1, 0, 1, f.id, -1);
      break;
    }
  }
}
}  // namespace vor
