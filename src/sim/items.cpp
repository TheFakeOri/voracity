#include "ops.h"
#include <algorithm>
#include <cmath>
// Items: what they add up to, the shop between the rounds, and their powers.
namespace vor {
namespace {
uint64_t bit(int n) { return uint64_t(1) << unsigned(n); }
constexpr float kEps = 1e-4f, kMostCut = .5f, kSpent = 1000;      // kSpent: for the rest of the round. Waits never get shorter than this share
float cut(float wait, float by) { return wait * (1 - std::clamp(by, -1.f, kMostCut)); }

void add(Stats& to, const Stats& s, float times = 1) {
  const auto one = [times](float& all, float more) { all += more * times; };
  one(to.health, s.health), one(to.vigor, s.vigor), one(to.regen, s.regen), one(to.speed, s.speed), one(to.rate, s.rate), one(to.ammo, s.ammo);
  for (int t = 0; t < kDamageTypes; ++t) one(to.damage[t], s.damage[t]), one(to.resist[t], s.resist[t]), one(to.leech[t], s.leech[t]);
  one(to.cooldown, s.cooldown), one(to.dash, s.dash), one(to.items, s.items), one(to.effects, s.effects), one(to.abilities, s.abilities), one(to.size, s.size), one(to.range, s.range), one(to.tough, s.tough), one(to.mend, s.mend), one(to.monsters, s.monsters);
}

// How much of what a character deals comes from its weapon, 0..1. Only a guess, for bots that have to choose.
float armed(const CharacterDef& c) {
  float sum[2]{};
  for (int s = 0; s < kInputSlots; ++s) {
    const AbilityDef& a = c.abilities[s];
    float damage = 0;
    for (const Effect& e : a.effects) damage += e.damage * float(e.count) + e.bleed * e.bleedTime + e.burn * e.burnDamage * .5f + (e.kind == EffectKind::Summon || e.kind == EffectKind::Place || e.kind == EffectKind::Become ? 25.f : 0.f);
    sum[s == Slot::Attack ? 0 : 1] += damage / std::max(.1f, std::max(a.cooldown, a.castTime + a.recover));
  }
  return sum[0] + sum[1] > 0 ? sum[0] / (sum[0] + sum[1]) : .5f;
}
bool harms(const CharacterDef& c, const Effect& e) {
  if (e.damage > 0 || e.burn > 0 || e.bleed > 0 || e.kind == EffectKind::Summon) return true;
  if (e.kind != EffectKind::Place && e.kind != EffectKind::Lob && e.kind != EffectKind::Trigger && e.kind != EffectKind::Projectile) return false;
  if (e.index < 0 || size_t(e.index) >= c.things.size()) return false;
  const ThingDef& k = c.things[size_t(e.index)];
  return k.damage > 0 || (!k.roll.empty() && k.roll[0].damage > 0) || std::any_of(k.effects.begin(), k.effects.end(), [](const Effect& x) { return x.damage > 0 || x.burn > 0 || x.bleed > 0; });
}
// Whether it can call a creature.
bool calls(const CharacterDef& c) {
  for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects) if (e.kind == EffectKind::Summon) return true;
  return false;
}
// Whether doing it twice does more than doing it once. Shields and haste only start anew, and there is one of whoever turns into something.
bool doubles(const CharacterDef& c, const Effect& e) {
  if (e.wielded || e.over || e.web) return false;
  switch (e.kind) {
    case EffectKind::MeleeCone: case EffectKind::AreaBurst: case EffectKind::Projectile: case EffectKind::Lob: case EffectKind::Squares: return e.damage > 0 || e.burn > 0 || e.purge > 0 || e.gather > 0;
    case EffectKind::Dash: return true;
    case EffectKind::Aid: return e.heal > 0 || e.cards > 0 || e.purge > 0;
    case EffectKind::Summon: case EffectKind::Feed: return true;
    case EffectKind::Place: return harms(c, e) && c.things[size_t(e.index)].limit > 1 && !c.things[size_t(e.index)].follows;
    default: return false;
  }
}
// Whether it gets anything out of being larger, or of reaching farther.
bool grows(const CharacterDef& c, const Effect& e, bool size) {
  const bool aimed = e.range > 0 && e.range < kEndless && !e.anywhere;
  if (e.kind == EffectKind::Place && e.index >= 0) {
    const ThingDef& k = c.things[size_t(e.index)];
    if (size && (e.ring > 0 || k.area > 0 || k.trigger > 0 || k.smoke > 0 || k.sight > 0)) return true;
    if (!size && k.orders.exists()) return true;
    return (!size && aimed) || std::any_of(k.effects.begin(), k.effects.end(), [&](const Effect& x) { return x.kind != EffectKind::Aid && (size ? x.radius > 0 : x.range > 0); });
  }
  switch (e.kind) {
    case EffectKind::MeleeCone: case EffectKind::Projectile: case EffectKind::Lob: case EffectKind::Beam: return size || aimed;
    case EffectKind::AreaBurst: return size || aimed;
    case EffectKind::Dash: return size ? e.hitOnPass : aimed;
    case EffectKind::Moor: return size || aimed;
    case EffectKind::Squares: case EffectKind::Detonate: return size;
    case EffectKind::Summon: case EffectKind::Drag: case EffectKind::Storm: case EffectKind::Counter: return !size && aimed;
    default: return false;
  }
}
}  // namespace

Effect scaled(Effect e, const Extent& by) {
  if (by.usual()) return e;
  e.radius *= by.size, e.splash *= by.size, e.gather *= by.size, e.ring *= by.size, e.size *= by.size;
  if (e.kind == EffectKind::MeleeCone) e.halfAngle = std::min(3.1415927f, e.halfAngle * by.size);
  if (e.range < kEndless) e.range *= by.range, e.drop.from *= by.range, e.drop.to *= by.range;
  return e;
}

bool link(ShopDef& shop, const std::vector<CharacterDef>& defs, std::string& error) {
  error.clear();
  const std::vector<LastingDef> lasting = lastingOf(defs, shop);
  const size_t own = lasting.size() - shop.lasting.size();
  const auto lasts = [&](const std::string& id) {       // its own come first
    for (size_t i = own; i < lasting.size(); ++i) if (lasting[i].id == id) return int(i);
    for (size_t i = 0; i < own; ++i) if (lasting[i].id == id) return int(i);
    return -1;
  };
  const auto miss = [&](const std::string& who, const std::string& what) { if (error.empty()) error = "The item \"" + who + "\" asks for \"" + what + "\", which doesn't exist."; };
  for (LastingDef& k : shop.lasting) if (!k.full.empty() && ((k.fullIndex = lasts(k.full)) < 0 || k.full == k.id)) k.fullIndex = -1, miss(k.id, k.full);
  for (ItemDef& i : shop.items) {
    const auto effect = [&](Effect& e) { e.index = -1; for (Apply& a : e.apply) if ((a.index = lasts(a.what)) < 0) miss(i.id, a.what); };
    for (Effect& e : i.power.effects) effect(e);
    effect(i.power.strike), effect(i.trick.does);
    for (Apply& a : i.trick.apply) if ((a.index = lasts(a.what)) < 0) miss(i.id, a.what);
    i.part = i.from.empty() ? -1 : shop.find(i.from);
    if (!i.from.empty() && (i.part < 0 || shop.items[size_t(i.part)].tier >= i.tier)) i.part = -1, miss(i.id, i.from + "\" of a lower tier, \"" + i.from);
  }
  shop.relics = -1;
  for (size_t d = 0; d < defs.size(); ++d) if (defs[d].id == "relics") shop.relics = int(d);
  for (ItemDef& i : shop.items) {
    i.trick.thing = -1;
    if (i.trick.relic.empty() || shop.relics < 0) continue;      // without them such a trick does nothing
    const std::vector<ThingDef>& all = defs[size_t(shop.relics)].things;
    for (size_t k = 0; k < all.size(); ++k) if (all[k].id == i.trick.relic) i.trick.thing = int(k);
    if (i.trick.thing < 0) miss(i.id, i.trick.relic);
  }
  shop.fused.clear();
  for (size_t n = 0; n < shop.items.size(); ++n) {
    ItemDef& i = shop.items[n];
    FuseDef& f = i.fuse;
    f.parts.clear();
    for (const std::string& id : f.from) if (const int part = shop.find(id); part >= 0 && shop.items[size_t(part)].tier < kFused) f.parts.push_back(part); else miss(i.id, id);
    if (!f.what.empty() && (f.index = lasts(f.what)) < 0) miss(i.id, f.what);
    if (f.from.empty()) continue;
    f.place = int(shop.fused.size()), shop.fused.push_back(int(n));
    if (shop.fused.size() > size_t(kFusions) && error.empty()) error = "There can't be more than " + std::to_string(kFusions) + " items with \"fuse\".";
  }
  return error.empty();
}

int ShopDef::value(int item) const {
  const ItemDef& d = items[size_t(item)];
  if (d.tier <= kTiers) return price[d.tier - 1];
  int all = 0;
  for (const int part : d.fuse.parts) all += value(part);
  return all;
}

// ---- numbers
Stats World::stats(const Fighter& f) const {
  Stats all;
  const Fighter& whose = f.owner >= 0 ? fighters_[size_t(f.owner)] : f;
  const TrickDef *ruined = nullptr, *scarred = nullptr;
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = item(whose, i);
    if (!d) continue;
    add(all, d->stats);
    switch (d->trick.kind) {
      case Trick::Ledger: case Trick::Reaper: add(all, d->trick.stats, whose.itemTally[i]); break;
      case Trick::Root: if (whose.itemTally[i] >= d->trick.time) add(all, d->trick.stats); break;
      case Trick::Coat: add(all, whose.itemTally[i] > 0 ? d->trick.other : d->trick.stats); break;
      case Trick::Ruin: ruined = &d->trick; break;
      case Trick::Scars: scarred = &d->trick; break;
      case Trick::Streak: add(all, d->trick.stats, whose.itemTally[i]); break;
      case Trick::Arsenal: case Trick::Ghost: case Trick::Walk: if (whose.itemTime[i] > 0) add(all, d->trick.stats); break;
      default: break;
    }
  }
  const std::vector<RefitDef>& refits = def(whose.self).hangar.refits;
  for (size_t r = 0; r < refits.size(); ++r) if (whose.fitted[r]) add(all, refits[r].stats, float(whose.fitted[r]));
  for (size_t b = 0; b < shop().boons.size(); ++b) if (whose.boons[b]) add(all, shop().boons[b].stats, float(whose.boons[b]) / 4);
  if (ruined || scarred) {                               // none of these change the full health
    const float missing = std::clamp(1 - whose.health / whole(whose, all), 0.f, 1.f);
    constexpr size_t kMagic = size_t(DamageType::Magical);
    if (ruined) add(all, ruined->stats, missing);
    if (scarred) all.resist[kMagic] += std::min(missing, scarred->most), all.bound[kMagic] = std::max(all.bound[kMagic], std::min(missing, scarred->most));
  }
  for (const Status& s : whose.lasting) if (const LastingDef& k = lasting(s.kind); k.rate > 0) all.rate += k.rate * s.power * float(s.stacks);
  all.rate = std::max(all.rate, -.75f);
  if (f.owner < 0 || f.twin) return all;
  Stats passed;
  std::copy(std::begin(all.bound), std::end(all.bound), passed.bound);
  std::copy(std::begin(all.damage), std::end(all.damage), passed.damage), std::copy(std::begin(all.resist), std::end(all.resist), passed.resist);
  passed.effects = all.effects;
  if (f.fly) passed.speed = all.speed;
  return passed;
}
float World::cooldown(const Fighter& f, int slot, int pick) const {
  const float usual = def(f.def).ability(slot, pick).cooldown;
  if (slot == Slot::SwapBack) return usual;
  const Stats s = stats(f);
  return slot == Slot::Attack || slot == Slot::AltAttack ? usual / (1 + s.rate) : cut(cut(usual, slot == Slot::Dash ? s.dash : s.cooldown), gift(f, slot).cooldown);
}
float World::rest(const Fighter& f, int slot, int pick) const { return cut(cut(def(f.def).ability(slot, pick).rest, stats(f).cooldown), gift(f, slot).cooldown); }
int World::ammo(const Fighter& f, int pick) const {
  const int usual = def(f.def).ability(Slot::Attack, pick).shells;
  return usual <= 0 ? 0 : std::clamp(int(std::ceil(float(usual) * (1 + stats(f).ammo) - .001f)), 1, kMostAmmo);      // rounded up, so that a gun with two shells gets something out of it as well
}
int World::charges(const Fighter& f, int slot) const {
  const AbilityDef& a = def(f.def).abilities[slot];
  return a.ammo ? std::clamp(int(std::ceil(float(a.charges) * (1 + stats(f).ammo) - .001f)), 1, kMostAmmo) : a.charges;
}
float World::reloadTime(const Fighter& f, int pick) const {
  const CharacterDef& d = def(f.def);
  return d.ability(Slot::Attack, pick).reload / (f.enraged ? d.rage.reload : 1.f) / std::max(1.f, pace(f, Slot::Attack));      // a slower trigger doesn't make for slower hands
}
bool World::moves(int def, int slot, int pick) const {
  const CharacterDef& d = this->def(def);
  const AbilityDef& a = d.ability(slot, pick);
  const std::vector<Effect>& other = d.abilities[Slot::AltAttack].effects;
  const bool trades = std::any_of(other.begin(), other.end(), [](const Effect& e) { return e.trade; });
  for (const std::vector<Effect>* list : {&a.effects, &a.raged, &a.last, &a.charge.peak, &a.near, &a.sharp})
    for (const Effect& e : *list) if (e.kind == EffectKind::Dash || e.kind == EffectKind::Rift || e.kind == EffectKind::Refit || e.kind == EffectKind::Slip || e.kind == EffectKind::Sprint || e.kind == EffectKind::Ride || e.kind == EffectKind::Moor || e.kind == EffectKind::Counter || (e.kind == EffectKind::SwapWeapon && e.shots > 0 && trades)) return a.from != AbilityDef::From::Answer;      // that one strikes back where it stands
  return false;
}
bool World::stuck(const Fighter& f, int place) const {
  const ItemDef* d = item(f, place);
  if (!d || anchored(f) <= 0) return false;
  return d->trick.kind == Trick::Mirror || d->trick.kind == Trick::Twin || (d->trick.kind == Trick::Walk && f.itemTime[place] <= 0) || (d->trick.kind == Trick::Lantern && f.itemTime[place] > 0) || std::any_of(d->power.effects.begin(), d->power.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Dash; });
}
int World::burden(const Fighter& f) const {
  int n = 0;
  for (const Status& s : f.lasting) if (const LastingDef& k = lasting(s.kind); !k.good && !k.gauge && k.most > 1) n += s.stacks;
  return n;
}

// ---- items that are bound to an ability
Stats World::gift(const Fighter& f, int slot) const {
  Stats all;
  if (slot <= Slot::Attack || slot >= kInputSlots || f.owner >= 0 || f.def != f.self) return all;       // the keys of another form do other things
  for (int i = 0; i < kItems; ++i) if (const ItemDef* d = item(f, i); d && d->imbue && int(f.imbued[i]) == slot) add(all, d->gift);
  const std::vector<RefitDef>& refits = def(f.self).hangar.refits;
  for (size_t r = 0; r < refits.size(); ++r) if (f.fitted[r] && refits[r].slot == slot) add(all, refits[r].gift, float(f.fitted[r]));
  return all;
}
Extent World::extent(const Fighter& f, int slot) const {
  if (slot <= Slot::Attack || slot >= kInputSlots || f.owner >= 0) return {};
  const Stats all = slot == Slot::Dash ? Stats{} : stats(f), own = gift(f, slot);
  if (const CoilDef& c = def(f.def).coil; c.exists() && ability(f, slot).exists() && ability(f, slot).effects.front().kind == EffectKind::Drag)       // the larger the body, the stronger the pull
    return {std::clamp(1 + all.size + own.size, .5f, kMostExtent), std::clamp((1 + all.range + own.range) * (1 + c.farther * f.bulk / c.most), .5f, kMostExtent)};
  return {std::clamp(1 + all.size + own.size, .5f, kMostExtent), std::clamp(1 + all.range + own.range, .5f, kMostExtent)};
}
int World::twice(const Fighter& f, int slot) const {
  if (slot > Slot::Attack && slot < kInputSlots && f.owner < 0 && f.def == f.self) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = item(f, i); d && ((d->twice && int(f.imbued[i]) == slot) || (d->trick.kind == Trick::Dice && int(f.itemTally[i]) == 60 + slot))) return i;
  return -1;
}
bool World::suits(const Fighter& f, int item) const {
  const ItemDef& d = shop().items[size_t(item)];
  if (d.trick.kind == Trick::Egg && market_ == Market::Draft) return false;
  if (const Trick t = d.trick.kind; def(f.self).coil.exists() && (t == Trick::Count || t == Trick::Late || t == Trick::Root || t == Trick::Arsenal || t == Trick::Twin || t == Trick::Walk)) return false;      // a body that touches makes no single attacks, and never stands still
  if (const Trick t = d.trick.kind; def(f.self).bell.exists() && (t == Trick::Late || t == Trick::Arsenal || t == Trick::Twin || t == Trick::Walk)) return false;      // nor can a swing be repeated
  if (d.trick.kind == Trick::Walk && def(f.self).swarm.exists()) return false;      // it has a way of its own
  if (d.stats.size > 0 || d.stats.range > 0) {             // not for somebody whose abilities stay the same
    const CharacterDef& c = def(f.self);
    bool any = false;
    for (int s = Slot::Skill; s < kInputSlots && !any; ++s) if (s != Slot::Dash) for (int i = 0; i < c.choices(s); ++i) for (const Effect& e : c.ability(s, i).effects) any |= (d.stats.size > 0 && grows(c, e, true)) || (d.stats.range > 0 && grows(c, e, false));
    if (!any) return false;
  }
  return ((d.stats.ammo <= 0 && d.trick.kind != Trick::Streak && d.trick.kind != Trick::Giant) || def(f.self).loads()) && (!d.imbue || bestFor(f, item) > 0) && (d.stats.monsters <= 0 || prey(f));
}
bool World::prey(const Fighter& f) const {
  if (camps() && market_ == Market::Rounds) return true;
  return std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& o) { return !o.wild() && o.team != f.team && !o.monster() && calls(def(o.self)); });
}
int World::brood(const Fighter& f, int place) const {
  const ItemDef* d = item(f, place);
  return d && d->trick.kind == Trick::Egg && f.itemTally[place] > 0 ? int((std::min(5000.f, f.itemTally[place]) + kEps * 100) / d->trick.most) : 0;
}
int World::laid(const Fighter& f, int place) const {
  const ItemDef* d = item(f, place);
  return d && d->trick.kind == Trick::Egg ? int(d->trick.start * float(shop().value(f.items[place] - 1))) + (f.itemTally[place] > 0 ? int(std::min(5000.f, f.itemTally[place]) + kEps * 100) : 0) : 0;
}
bool World::imbues(const Fighter& f, int item, int slot) const {
  const CharacterDef& c = def(f.self);
  if (item < 0 || size_t(item) >= shop().items.size() || slot <= Slot::Attack || slot >= kInputSlots || !c.abilities[slot].exists() || (slot == Slot::Dash && c.coil.exists())) return false;      // a sprint has no wait and no blow of its own
  const ItemDef& d = shop().items[size_t(item)];
  if (!d.imbue) return false;
  if (d.twice) {                                           // whatever the player turns to with this key has to gain from it
    bool all = true;
    for (int i = 0; i < c.choices(slot) && all; ++i) if (const AbilityDef& a = c.ability(slot, i); a.chosen()) all = std::any_of(a.effects.begin(), a.effects.end(), [&](const Effect& e) { return doubles(c, e); });
    return all;
  }
  const bool hits = d.power.when == When::Spell || d.gift.damage[0] > 0 || d.gift.damage[1] > 0 || d.gift.leech[0] > 0 || d.gift.leech[1] > 0;
  if (d.gift.size > 0 || d.gift.range > 0) {
    bool all = true;                                       // each of its choices, for there is only one item
    for (int i = 0; i < c.choices(slot) && all; ++i) if (const AbilityDef& a = c.ability(slot, i); a.chosen()) all = std::any_of(a.effects.begin(), a.effects.end(), [&](const Effect& e) { return (d.gift.size > 0 && grows(c, e, true)) || (d.gift.range > 0 && grows(c, e, false)); });
    if (!all) return false;
  }
  if (!hits) return true;
  for (int i = 0; i < c.choices(slot); ++i) {              // something in it has to do harm
    const AbilityDef& a = c.ability(slot, i);
    bool any = false;
    AbilityDef::lists(a, [&](const std::vector<Effect>& list) { for (const Effect& e : list) any |= harms(c, e); });
    if (any) return true;
  }
  return false;
}
int World::bestFor(const Fighter& f, int item) const {
  const CharacterDef& c = def(f.self);
  const bool often = shop().items[size_t(item)].power.exists();        // what goes off with each use wants an ability that is used a lot, anything else a big one
  int best = 0;
  float most = 0;
  for (int s = Slot::Attack + 1; s < kInputSlots; ++s) {
    if (!imbues(f, item, s)) continue;
    const float wait = std::max({.5f, c.abilities[s].cooldown, c.abilities[s].rest}), worth = often ? 1 / wait : wait * (s == Slot::Dash ? .3f : s == Slot::Ult ? .4f : 1.f);
    if (worth > most) most = worth, best = s;
  }
  return best;
}
bool World::drafted(const Fighter& f) const { return market_ == Market::Draft && std::any_of(std::begin(f.choices), std::end(f.choices), [&](uint8_t c) { return c > 0 && placeOf(f, c - 1) >= 0; }); }

// ---- the shop
float World::shopTime() const {
  const float seconds = market_ == Market::Draft ? shop().draftSeconds : shop().seconds;
  return std::count_if(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return f.brain == Brain::Human; }) > 1 ? seconds * (round_ <= 1 ? 1.5f : 1.f) : 0.f;   // nobody waits for you but a bot
}
int World::price(const Fighter& f, int item) const {
  if (market_ == Market::Open || market_ == Market::Draft) return 0;
  const ItemDef& d = shop().items[size_t(item)];
  if (fuses(item)) return 0;                               // its parts are the price
  const int part = d.part >= 0 ? placeOf(f, d.part) : -1;
  return std::max(0, shop().price[d.tier - 1] - (part >= 0 ? shop().price[shop().items[size_t(d.part)].tier - 1] : 0));
}
bool World::parts(const Fighter& f, int item) const {
  const std::vector<int>& all = shop().items[size_t(item)].fuse.parts;
  return !all.empty() && std::all_of(all.begin(), all.end(), [&](int part) { return placeOf(f, part) >= 0; });
}
float World::quest(const Fighter& f, int item) const {
  const FuseDef& d = shop().items[size_t(item)].fuse;
  return d.place < 0 ? 0.f : std::min(d.amount, f.quests[d.place]);
}
int World::meant(const Fighter& f, int item) const {
  for (const int i : shop().fused) if (const std::vector<int>& all = shop().items[size_t(i)].fuse.parts; std::find(all.begin(), all.end(), item) != all.end() && parts(f, i) && suits(f, i)) return i;
  return -1;
}
Deal World::deal(const Fighter& f, int item) const {
  if (!trading() || item < 0 || size_t(item) >= shop().items.size() || f.brain == Brain::Creature) return Deal::Closed;
  if (fuses(item) && market_ == Market::Draft && f.done) return placeOf(f, item) >= 0 ? Deal::Owned : Deal::Closed;
  if (!fuses(item) && market_ == Market::Draft && (f.done || drafted(f) || std::find(std::begin(f.choices), std::end(f.choices), uint8_t(item + 1)) == std::end(f.choices))) return placeOf(f, item) >= 0 ? Deal::Owned : Deal::Closed;
  if (const Deal d = takes(f, item); d != Deal::Fine) return d;
  return price(f, item) > f.gold ? Deal::Poor : Deal::Fine;
}
Deal World::takes(const Fighter& f, int item) const {
  if (placeOf(f, item) >= 0) return Deal::Owned;
  if (shop().items[size_t(item)].imbue && !bestFor(f, item)) return Deal::Useless;
  const int place = placeFor(f, item);
  const std::vector<int>& gone = shop().items[size_t(item)].fuse.parts;
  if (fuses(item) && !parts(f, item)) return Deal::Parts;
  if (fuses(item) && quest(f, item) < shop().items[size_t(item)].fuse.amount) return Deal::Quest;
  int keys = 0;
  for (int i = 0; i < kItems; ++i) if (const ItemDef* has = this->item(f, i); has && i != place && !(fuses(item) && std::find(gone.begin(), gone.end(), f.items[i] - 1) != gone.end())) keys += has->power.when == When::Key;
  if (shop().items[size_t(item)].power.when == When::Key && keys >= kItemKeys) return Deal::Keys;
  return place < 0 ? Deal::Full : Deal::Fine;
}
int World::placeFor(const Fighter& f, int item) const {
  if (fuses(item)) return placeOf(f, shop().items[size_t(item)].fuse.parts.front());
  const bool draft = market_ == Market::Draft;
  const int part = shop().items[size_t(item)].part;          // in a draft nothing is built from anything, one keeps both
  if (const int place = part >= 0 && !draft ? placeOf(f, part) : -1; place >= 0) return place;
  int weakest = -1;
  for (int i = 0; i < kItems; ++i) {
    if (!f.items[i]) return i;
    if (weakest < 0 || this->item(f, i)->tier < this->item(f, weakest)->tier) weakest = i;
  }
  return draft ? weakest : -1;
}

void World::Ops::trade(Fighter& f, uint8_t order) {
  if (!w.trading() || order == 0) return;
  if (order >= kImbue && order < kSell) {                  // as often as the player likes, for as long as the shop is open
    const int place = (order - kImbue) / (kInputSlots - 1), slot = (order - kImbue) % (kInputSlots - 1) + 1;
    if (place >= kItems || !f.items[place] || !w.imbues(f, f.items[place] - 1, slot)) return;
    f.imbued[place] = uint8_t(slot);
    f.done |= w.drafted(f);
    return;
  }
  if (w.market_ == Market::Draft && order >= kSell) {      // nothing is sold. Whoever doesn't choose gets what suits it, or keeps what it has once there is no room
    const int best = order == kDone && !f.done && !w.drafted(f) ? suited(f) : -1;
    f.done |= order == kDone || (order == kNotDone && f.items[kItems - 1]);
    if (best < 0) return;
    f.done = false, order = buying(best);
  }
  if (order == kDone || order == kNotDone) { f.done = order == kDone && w.phase_ == Phase::Shop; return; }
  const float before = w.most(f), held = w.stats(f).ammo;
  const auto forget = [&](int place) { f.itemWait[place] = f.itemFor[place] = f.itemTally[place] = f.itemTime[place] = 0, f.itemMate[place] = 0, f.imbued[place] = 0; };
  const auto tell = [&](EventKind kind, int item, int gold) { Event& e = emit(kind, f, dirOf(f.facing)); e.item = item, e.amount = float(gold), e.fx = w.shop().items[size_t(item)].id; };
  if (order >= kSell && order < kSell + kItems) {
    const int place = order - kSell;
    if (!w.item(f, place)) return;
    const int item = f.items[place] - 1;
    tell(EventKind::Sold, item, f.worth[place]);
    if (w.brood(f, place) > 0) hatch(f, place);
    else f.gold += f.worth[place], f.items[place] = 0, f.worth[place] = 0;
    forget(place);
  } else {
    const int item = int(order) - 1;
    if (w.deal(f, item) != Deal::Fine) return;
    const int price = w.price(f, item), place = w.placeFor(f, item);
    if (w.fuses(item)) {                                   // nothing is left of its parts
      const FuseDef& d = w.shop().items[size_t(item)].fuse;
      int worth = 0;
      for (const int part : d.parts) { const int i = w.placeOf(f, part); worth += f.worth[i], f.items[i] = 0, f.worth[i] = 0, forget(i); }
      f.items[place] = uint8_t(item + 1), f.worth[place] = worth, f.quests[d.place] = 0;
      tell(EventKind::Fused, item, 0);
    } else {
    if (!f.items[place] || w.market_ == Market::Draft) f.worth[place] = 0;
    f.items[place] = uint8_t(item + 1);
    f.gold -= price, f.worth[place] += price;          // the whole price comes back for as long as the shop stays open
    forget(place);
    tell(EventKind::Bought, item, price);
    if (w.shop().items[size_t(item)].imbue) f.imbued[place] = uint8_t(w.bestFor(f, item));
    f.done |= w.market_ == Market::Draft && !(f.imbued[place] && f.brain == Brain::Human);      // whoever has to say yet which ability it is for isn't done
    }
  }
  if (w.stats(f).ammo != held) fill(f);
  if (f.act == Act::Dead) return;
  tougher(f, before, w.phase_ == Phase::Shop);
}
// After its full health has changed. What is gained is there at once, and in the shop everybody is well anyway. A swarm carries it in its bodies.
void World::Ops::tougher(Fighter& f, float before, bool well) {
  const float now = w.most(f), more = well ? now : std::max(0.f, now - before);
  f.health = std::clamp(f.health + more, 1.f, now);
  if (!w.swarms(f)) return;
  const float body = w.bodyOf(f), each = more * w.def(f.self).swarm.body;
  if (f.body > 0) f.body = std::min(f.body + each, body);
  for (Fighter& o : w.fighters_) if (o.fly && o.owner == f.id && o.act != Act::Dead && o.health > 0) o.health = std::min(o.health + each, body);
}

void World::Ops::openShop() {
  const ShopDef& s = w.shop();
  w.phase_ = Phase::Shop, w.phaseTime_ = 0, w.shopped_ = true;
  Event e;
  e.kind = EventKind::ShopOpened, e.amount = w.shopTime();
  w.events_.push_back(e);
  for (Fighter& f : w.fighters_) {
    f.done = false;
    if (f.brain != Brain::Human && f.brain != Brain::Bot) continue;
    if (w.market_ == Market::Draft) {
      offer(f);
      if (f.brain == Brain::Bot) forge(f);
      if (f.brain == Brain::Bot || !f.choices[0]) trade(f, kDone);
      continue;
    }
    f.gold += w.round_ <= 1 ? s.start : std::min(s.most, s.round + (w.round_ - 2) * s.more) + (w.lastWinner_ >= 0 && w.lastWinner_ != f.team ? s.lost : 0);
    if (f.brain != Brain::Bot) continue;
    constexpr int kPlenty = 4;                        // a bot waits for that many, unless this may be the last round
    if (const int egg = trick(f, Trick::Egg); egg >= 0 && (w.brood(f, egg) >= kPlenty || w.deciding())) trade(f, selling(egg));
    furnish(f), f.done = true;
  }
}

void World::resume(int rounds, int fighter, const uint8_t (&items)[kItems], const uint8_t (&imbued)[kItems], const float* quests) {
  if (market_ != Market::Draft || fighter < 0 || size_t(fighter) >= fighters_.size()) return;
  Ops ops{*this};
  Fighter& own = fighters_[size_t(fighter)];
  for (int i = 0; i < kItems; ++i) {
    const bool known = items[i] > 0 && size_t(items[i]) <= shop().items.size();
    own.items[i] = known ? items[i] : uint8_t(0), own.imbued[i] = known ? imbued[i] : uint8_t(0);
  }
  if (quests) for (int i = 0; i < kFusions; ++i) own.quests[i] = quests[i] > 0 && quests[i] < 100000 ? quests[i] : 0.f;
  const Phase before = phase_;
  phase_ = Phase::Shop;                          // or nobody would trade with them
  for (ahead_ = 0; ahead_ < std::max(0, rounds); ++ahead_)
    for (Fighter& f : fighters_) {
      if (f.brain != Brain::Bot || f.id == fighter) continue;
      f.done = false, ops.offer(f), ops.trade(f, kDone), f.done = false;
      std::fill(std::begin(f.choices), std::end(f.choices), uint8_t(0));
    }
  phase_ = before;
  for (Fighter& f : fighters_) if (f.brain == Brain::Bot || f.id == fighter) ops.tougher(f, 0, true), ops.fill(f);
  events_.clear();
}
void World::Ops::closeShop() {
  const ShopDef& s = w.shop();
  if (w.market_ == Market::Draft) for (Fighter& f : w.fighters_) if (!f.done && (f.brain == Brain::Human || f.brain == Brain::Bot)) trade(f, kDone);   // out of time
  w.phase_ = Phase::Countdown;
  w.phaseTime_ = w.round_ > 1 && w.toWin_ > 0 ? -kBetween : 0.f;
  for (Fighter& f : w.fighters_) {
    f.done = false;
    std::fill(std::begin(f.choices), std::end(f.choices), uint8_t(0));
    for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i)) f.worth[i] = d->trick.kind == Trick::Egg ? w.laid(f, i) : int(s.back * float(s.value(f.items[i] - 1)));
  }
  Event e;
  e.kind = EventKind::ShopClosed;
  w.events_.push_back(e);
}

// One for the weapon, one for the body, one for the abilities and one of any kind, all of the tier of this round. Only if there aren't enough
// of those that the fighter could carry, weaker ones fill the gaps.
void World::Ops::offer(Fighter& f) {
  const std::vector<ItemDef>& all = w.shop().items;
  std::fill(std::begin(f.choices), std::end(f.choices), uint8_t(0));
  int n = 0;
  const auto add = [&](int tier, int group) {
    std::vector<int> some;
    for (int i = 0; i < int(all.size()); ++i)
      if (all[size_t(i)].tier == tier && (group < 0 || all[size_t(i)].group == group) && w.suits(f, i) && w.takes(f, i) == Deal::Fine && std::find(f.choices, f.choices + n, uint8_t(i + 1)) == f.choices + n) some.push_back(i);
    if (some.empty()) return false;
    f.choices[n++] = uint8_t(some[std::min(some.size() - 1, size_t(random() * float(some.size())))] + 1);
    return true;
  };
  const int tier = w.draftTier();
  for (int g = 0; g < kItemGroups && n < kChoices; ++g) add(tier, g);
  // Whoever has a part of something that can be fused gets the chance to find the rest of it, every other time.
  if (std::vector<int> rest = lacks(f); n < kChoices && !rest.empty() && random() < .5f) {
    std::erase_if(rest, [&](int i) { return all[size_t(i)].tier > tier || !w.suits(f, i) || w.takes(f, i) != Deal::Fine || std::find(f.choices, f.choices + n, uint8_t(i + 1)) != f.choices + n; });
    if (!rest.empty()) f.choices[n++] = uint8_t(rest[std::min(rest.size() - 1, size_t(random() * float(rest.size())))] + 1);
  }
  for (int t = tier; t >= 1; --t) while (n < kChoices && add(t, -1)) {}
}
// What it still needs for the fusions that it has begun to collect for.
std::vector<int> World::Ops::lacks(const Fighter& f) const {
  std::vector<int> all;
  for (const int i : w.shop().fused) {
    const std::vector<int>& parts = w.shop().items[size_t(i)].fuse.parts;
    if (w.placeOf(f, i) >= 0 || !w.suits(f, i) || std::none_of(parts.begin(), parts.end(), [&](int p) { return w.placeOf(f, p) >= 0; })) continue;
    for (const int p : parts) if (w.placeOf(f, p) < 0 && std::find(all.begin(), all.end(), p) == all.end()) all.push_back(p);
  }
  return all;
}
int World::Ops::suited(const Fighter& f) {
  const std::vector<float> liked = taste(f);
  int best = -1;
  float most = 0;
  for (const uint8_t c : f.choices) {
    if (!c) continue;
    const ItemDef& d = w.shop().items[size_t(c - 1)];
    const ItemDef* old = w.item(f, w.placeFor(f, c - 1));    // what would have to go for it
    const float worth = liked[size_t(c - 1)] * float(w.shop().price[d.tier - 1]);
    if ((!old || old->tier < d.tier) && w.deal(f, c - 1) == Deal::Fine && worth > most) most = worth, best = c - 1;
  }
  return best;
}

// Somebody who fights with a weapon wants other things than somebody who lives off abilities. And everybody has a taste of their own.
std::vector<float> World::Ops::taste(const Fighter& f) {
  const float weapon = armed(w.def(f.self));
  std::vector<float> liked;
  for (const ItemDef& d : w.shop().items) {
    const float fits = d.group == 0 ? .35f + 1.3f * weapon : d.group == 2 ? .35f + 1.3f * (1 - weapon) : 1.3f;
    liked.push_back(fits * random(.6f, 1.4f) * float(w.suits(f, int(liked.size())) && !(d.trick.kind == Trick::Egg && w.deciding())));      // no time left to sit on an egg
  }
  for (const int i : lacks(f)) liked[size_t(i)] *= 1.6f;
  return liked;
}

// What a bot can fuse, it fuses.
void World::Ops::forge(Fighter& f) {
  for (const int i : w.shop().fused) if (w.fuses(i) && w.suits(f, i) && w.deal(f, i) == Deal::Fine) trade(f, buying(i));
}
// The best things it can pay for.
void World::Ops::furnish(Fighter& f) {
  const std::vector<ItemDef>& all = w.shop().items;
  forge(f);
  const std::vector<float> liked = taste(f);
  for (int tries = 0; tries < 12; ++tries) {
    int best = -1;
    float most = 0;
    for (int i = 0; i < int(all.size()); ++i) {
      if (w.deal(f, i) != Deal::Fine || (all[size_t(i)].part >= 0 && w.meant(f, all[size_t(i)].part) >= 0)) continue;      // what waits for its quest stays as it is
      const float worth = liked[size_t(i)] * float(w.price(f, i));
      if (worth > most) most = worth, best = i;
    }
    if (best >= 0) { trade(f, buying(best)); continue; }
    // All places taken: the cheapest one goes if that pays for something of a higher tier.
    int least = -1;
    for (int i = 0; i < kItems; ++i) {
      if (!f.items[i]) return;
      if (w.meant(f, f.items[i] - 1) < 0 && (least < 0 || w.item(f, i)->tier < w.item(f, least)->tier)) least = i;
    }
    if (least < 0) return;
    if (const int next = w.item(f, least)->tier + 1; next > kTiers || f.gold + f.worth[least] < w.shop().price[next - 1]) return;
    trade(f, selling(least));
  }
}

// ---- powers
void World::Ops::items(Fighter& f, const Input& in, bool canAct) {
  if (f.owner >= 0) return;
  Memory& m = w.memory_[size_t(f.id)];
  const bool fighting = w.phase_ == Phase::Fighting;
  if (std::all_of(std::begin(f.items), std::end(f.items), [](uint8_t i) { return i == 0; }) && std::all_of(std::begin(f.boons), std::end(f.boons), [](uint16_t b) { return b == 0; })) return;
  if (fighting) {
    for (float& t : f.itemWait) if ((t = std::max(0.f, t - kStep)) < kEps) t = 0;
    if (const float full = w.most(f), before = f.health; f.health > 0 && f.health < full) f.health = std::min(full, f.health + w.stats(f).regen * kStep), strive(f, Quest::Healed, f.health - before);
    f.lunged = std::max(0.f, f.lunged - kStep);
    if (f.act != Act::Dead && !f.dashing && !f.up()) strive(f, Quest::Walk, glm::length(f.vel) * kStep);
    trigger(f, When::Low);
    tricks(f, in);
  }
  for (int k = 0; k < kItemKeys; ++k) {
    if (!in.use[k]) { m.used[k] = false; continue; }
    if (m.used[k] || !fighting || f.entering > 0 || f.aloft()) continue;
    const int place = w.keyed(f, k);
    if (place >= 0 && w.item(f, place)->trick.kind == Trick::Walk && f.itemTime[place] > 0) { m.used[k] = ashore(f, place); continue; }
    if (place < 0 || f.itemWait[place] > 0 || !(canAct || w.item(f, place)->power.stunned) || w.stuck(f, place)) continue;
    if (w.item(f, place)->trick.kind != Trick::None) { m.used[k] = pull(f, place, in.aim); continue; }
    m.used[k] = true;                                  // once for each press; one that comes too early waits for as long as the key is held
    release(f, place, in.aim, -1);
  }
}

void World::Ops::strive(Fighter& who, Quest what, float amount, float with) {
  Fighter& f = who.owner >= 0 ? w.fighters_[size_t(who.owner)] : who;
  if (w.phase_ != Phase::Fighting || amount <= 0 || (f.brain != Brain::Human && f.brain != Brain::Bot)) return;
  for (const int i : w.shop().fused) {
    const ItemDef& d = w.shop().items[size_t(i)];
    float& done = f.quests[d.fuse.place];
    if (d.fuse.quest != what || done >= d.fuse.amount || (what == Quest::Far && with < d.fuse.range) || (what == Quest::Ambush && with > d.fuse.range) || (what == Quest::Stacks && int(with) != d.fuse.index) || !w.parts(f, i)) continue;
    if ((done += amount) < d.fuse.amount - kEps * 10) continue;
    done = d.fuse.amount;
    Event& e = emit(EventKind::Quested, f, dirOf(f.facing));
    e.item = i, e.fx = d.id;
  }
}

void World::Ops::trigger(Fighter& f, When when, int other, int slot) {
  if (w.phase_ != Phase::Fighting || f.owner >= 0 || f.act == Act::Dead || f.health <= 0) return;
  if (when == When::Dash) {
    f.lunged = kLunged;
    if (const int i = trick(f, Trick::Twin); i >= 0) put(f, w.item(f, i)->trick.thing, f.pos, f.facing, -1, -1, std::max(0, w.shop().relics));
  }
  if (when == When::Low && w.ghostly(f)) return;
  if (when == When::Cast && slot != Slot::Dash) strive(f, Quest::Casts, 1);
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = w.item(f, i);
    if (!d || d->power.when != when || f.itemWait[i] > 0) continue;
    if (d->imbue ? f.def != f.self || slot != int(f.imbued[i]) : when == When::Cast && slot == Slot::Dash) continue;      // a dash is no skill, but it can be bound to
    if (when == When::Low && f.health >= d->power.share * w.most(f)) continue;
    // One that only heals up to a point waits, ready, until there is something to heal.
    if (const std::vector<Effect>& all = d->power.effects; !all.empty() && !d->power.strikes && std::all_of(all.begin(), all.end(), [&](const Effect& e) { return e.healUpTo < 1 && f.health >= w.most(f) * e.healUpTo - .5f; })) continue;
    release(f, i, other >= 0 ? w.fighters_[size_t(other)].pos : f.pos + dirOf(f.facing), other);
  }
}

int World::Ops::saved(const Fighter& f) const {
  if (f.owner < 0) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i); d && d->power.when == When::Fatal && f.itemWait[i] <= 0) return i;
  return -1;
}

void World::Ops::release(Fighter& f, int place, glm::vec2 aim, int other) {
  const int before = item;
  item = f.items[place] - 1;
  const PowerDef& p = w.shop().items[size_t(item)].power;
  f.itemWait[place] = f.itemFor[place] = p.when == When::Fatal ? kSpent : cut(p.cooldown, w.stats(f).items);
  Event& e = emit(p.when == When::Key ? EventKind::ItemUsed : EventKind::ItemSprung, f, norm(aim - f.pos, dirOf(f.facing)));
  e.other = other, e.amount = f.itemWait[place], e.fx = w.shop().items[size_t(item)].id;
  if (w.item(f, place)->trick.kind == Trick::Arsenal) f.itemTime[place] = w.item(f, place)->trick.time;
  if (w.item(f, place)->trick.kind == Trick::Kettle) {
    for (Effect each : p.effects) each.damage = f.itemTally[place], perform(f, each, aim);
    f.itemTally[place] = 0;
  } else for (const Effect& each : p.effects) perform(f, each, aim);
  begin(f, place, other);
  if (p.strikes && other >= 0) {
    const glm::vec2 at = w.fighters_[size_t(other)].pos;
    for (const Fighter& t : w.fighters_)
      if (canHit(f.team, t) && (t.id == other || (p.strike.radius > 0 && !t.up() && glm::distance(w.flesh(t, at), at) <= p.strike.radius + w.def(t.def).radius && w.clearSight(at, t.pos))))
        hits.push_back({f.id, t.id, -1, norm(t.pos - f.pos, dirOf(f.facing)), p.strike});
  }
  item = before;
}

// ---- items with a rule of their own
int World::Ops::trick(const Fighter& f, Trick kind) const {
  int best = -1;
  if (f.owner < 0) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i); d && d->trick.kind == kind && (best < 0 || d->tier > w.item(f, best)->tier)) best = i;
  return best;
}

Fighter* World::Ops::mark(const Fighter& f, glm::vec2 aim, float range) {
  Fighter* best = nullptr;
  for (Fighter& t : w.fighters_) {
    if (!canHit(f.team, t) || t.up() || glm::distance(t.pos, f.pos) > range) continue;
    if (!(w.def(f.def).blind ? w.clearSight(f.pos, t.pos) : w.canSee(f, t))) continue;
    if (!best || glm::distance(t.pos, aim) < glm::distance(best->pos, aim)) best = &t;
  }
  return best;
}

bool World::Ops::pull(Fighter& f, int place, glm::vec2 aim) {
  const ItemDef& d = *w.item(f, place);
  const TrickDef& t = d.trick;
  constexpr float kLeastKept = 8;
  int other = -1;
  switch (t.kind) {
    case Trick::Kettle: if (f.itemTally[place] < kLeastKept) return false; break;
    case Trick::Coat: f.itemTally[place] = f.itemTally[place] > 0 ? 0.f : 1.f; break;
    case Trick::Egg: {                                 // tricks() does the rest
      if (f.itemTime[place] > 0 || f.castSlot >= 0 || w.brood(f, place) == 0) return false;
      f.itemTime[place] = t.time;
      Event& e = emit(EventKind::ItemUsed, f, dirOf(f.facing));
      e.item = f.items[place] - 1, e.fx = d.id;
      return true;
    }
    case Trick::Lantern: {
      if (f.itemTime[place] <= 0) {                    // leaves it here; the wait only begins once it is gone
        f.itemTime[place] = t.time, f.itemSpot[place] = f.pos, f.itemTally[place] = f.health;
        Event& e = emit(EventKind::ItemUsed, f, dirOf(f.facing));
        e.item = f.items[place] - 1, e.fx = d.id;
        return true;
      }
      const float back = std::max(0.f, f.itemTally[place] - f.health) * t.amount;
      endDash(f);
      f.pos = freeSpot(w.ground(), f.itemSpot[place], w.def(f.def).width()), f.vel = f.knock = {0, 0}, f.perch = 0, f.lift = 0;
      f.health = std::min(w.most(f), f.health + back), f.itemTime[place] = 0;
      break;
    }
    case Trick::Mirror: {
      Fighter* o = mark(f, aim, t.range);
      if (!o) return false;
      change(f, *o, -1, d.id);
      other = o->id;
      break;
    }
    case Trick::Thread: {
      const Fighter* o = mark(f, aim, t.range);
      if (!o) return false;
      other = o->id, f.itemMate[place] = o->id + 1, f.itemTime[place] = t.time;
      break;
    }
    case Trick::Double: {
      Fighter* o = mark(f, aim, t.range);
      if (!o || w.burden(*o) == 0) return false;
      const std::vector<Status> all = o->lasting;
      for (const Status& s : all) if (const LastingDef& k = w.lasting(s.kind); !k.good && !k.gauge && k.most > 1) inflict(*o, s.kind, int(std::ceil(float(s.stacks) * t.amount - kEps)), kStep, s.power, s.by, s.slot, s.type);      // so short that it doesn't last any longer for it
      other = o->id;
      break;
    }
    case Trick::Hex: {
      Fighter* o = mark(f, aim, t.range);
      if (!o) return false;
      for (const Apply& a : t.apply) inflict(*o, a, f.id, -1, DamageType::Magical);
      other = o->id;
      break;
    }
    case Trick::Twin: {
      Thing* copy = made(f, place);
      if (!copy) return false;
      endDash(f), change(f, *copy, -1, d.id);
      break;
    }
    case Trick::Walk: endDash(f), breakOff(f), f.charging = 0, f.chargeSlot = -1, f.perch = 0, f.lift = 0, f.trod = 0, f.itemTime[place] = t.time; break;
    case Trick::Debt: f.itemTime[place] = t.time; break;
    case Trick::Ring: if (!put(f, t.thing, f.pos, 0, -1, -1, std::max(0, w.shop().relics))) return false; break;
    case Trick::Tree: case Trick::Doll: {
      const Fighter* o = t.kind == Trick::Doll ? mark(f, aim, t.range) : &f;
      if (!o) return false;
      const glm::vec2 way = aim - f.pos, to = f.pos + norm(way, dirOf(f.facing)) * std::clamp(glm::length(way), 1.2f, t.kind == Trick::Doll ? 3.5f : std::max(1.2f, t.start));
      const glm::vec2 at = freeSpot(w.ground(), f.pos + (to - f.pos) * sweepCircle(w.ground(), f.pos, to, .5f, true).t, .5f);
      Thing* made = put(*o, t.thing, at, angleOf(norm(f.pos - at, {0, 1})), -1, -1, std::max(0, w.shop().relics));
      if (!made) return false;
      made->by = f.id, made->rest = t.every;
      if (t.kind == Trick::Doll) other = o->id;
      break;
    }
    case Trick::Hour:
      for (int s = Slot::Attack + 1; s < kInputSlots; ++s) {
        if (s == Slot::Ult || !w.def(f.def).abilities[s].exists()) continue;
        f.cooldown[s] = 0, f.stock[s] = float(w.charges(f, s));
        for (float& wait : f.rack[s]) wait = 0;
      }
      break;
    default: break;
  }
  release(f, place, aim, other);
  return true;
}

void World::Ops::tricks(Fighter& f, const Input& in) {
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = w.item(f, i);
    if (!d || d->trick.kind == Trick::None) continue;
    const TrickDef& t = d->trick;
    float &tally = f.itemTally[i], &time = f.itemTime[i];
    switch (t.kind) {
      case Trick::Root: tally = glm::length(in.move) < .1f && glm::length(f.vel) < .3f && !f.dashing && f.air <= 0 ? std::min(t.time, tally + kStep) : 0.f; if (t.time - tally < kEps) tally = t.time; break;
      case Trick::Lantern:
        if (time > 0 && (time -= kStep) < kEps) time = 0, f.itemWait[i] = f.itemFor[i] = cut(d->power.cooldown, w.stats(f).items);
        break;
      case Trick::Arsenal: if (time > 0 && (time -= kStep) < kEps) time = 0; break;
      case Trick::Bell: {
        if (time <= 0) break;
        if (f.itemMate[i] <= 0 || w.fighters_[size_t(f.itemMate[i] - 1)].act == Act::Dead) { time = 0; break; }
        if ((time -= kStep) >= kEps) break;
        time = 0;
        Fighter& o = w.fighters_[size_t(f.itemMate[i] - 1)];
        Effect toll = t.does;
        toll.damage = tally * t.amount;
        Event& e = emit(EventKind::ItemSprung, f, norm(o.pos - f.pos, {0, 1}));
        e.item = f.items[i] - 1, e.fx = d->id, e.other = o.id, e.pick = 1, e.amount = toll.damage;
        if (toll.damage <= 0) break;
        const bool kills = toll.damage >= o.health && canHit(f.team, o) && saved(o) < 0;
        for (const Fighter& each : w.fighters_)
          if (canHit(f.team, each) && (each.id == o.id || (kills && glm::distance(each.pos, o.pos) <= t.range))) hits.push_back({f.id, each.id, -1, norm(each.pos - f.pos, {0, 1}), toll, false, true});
        break;
      }
      case Trick::Twin: f.itemSpot[i] = in.aim; break;
      case Trick::Ghost:
        if (time <= 0) break;
        time -= kStep, f.health = std::min(f.health, 1.f), f.invulnerable = std::max(f.invulnerable, 2.5f * kStep);
        for (Fighter& o : w.fighters_) if (o.owner == f.id && o.fly) o.invulnerable = std::max(o.invulnerable, 2.5f * kStep);
        if (tally >= t.amount) {
          time = 0, f.health = std::max(1.f, d->power.share * w.most(f)), f.invulnerable = std::max(f.invulnerable, .6f);
          Event& e = emit(EventKind::ItemSprung, f, dirOf(f.facing));
          e.item = f.items[i] - 1, e.fx = d->id, e.pick = 1;
        } else if (time < kEps) time = 0, f.health = 0, f.invulnerable = 0;
        break;
      case Trick::Walk:
        if (time <= 0) break;
        if (f.stunned > 0 || (time -= kStep) < kEps) { ashore(f, i); break; }
        f.invulnerable = std::max(f.invulnerable, 2.5f * kStep);
        for (const Fighter& o : w.fighters_) if (o.id < 64 && canHit(f.team, o) && !o.up() && glm::distance(w.flesh(o, f.pos), f.pos) < w.def(f.def).radius + w.def(o.def).radius + .25f) f.trod |= bit(o.id);
        break;
      case Trick::Debt: {
        if (time <= 0) break;
        const bool over = (time -= kStep) < kEps;
        if (over) time = 0;
        for (int s = Slot::Attack + 1; s < kInputSlots; ++s) {
          if (s == Slot::Ult || !w.def(f.def).abilities[s].exists()) continue;
          const float most = float(w.charges(f, s));
          if (over) {
            f.cooldown[s] = std::max(f.cooldown[s], t.amount), f.stock[s] = most > 1 ? 0.f : f.stock[s];
            for (float& wait : f.rack[s]) wait = std::max(wait, t.amount);
          } else {
            f.cooldown[s] = std::min(f.cooldown[s], t.every), f.stock[s] = std::max(f.stock[s], most > 1 ? 1.f : f.stock[s]);
            for (float& wait : f.rack[s]) wait = std::min(wait, t.every);
          }
        }
        if (over) { Event& e = emit(EventKind::ItemSprung, f, dirOf(f.facing)); e.item = f.items[i] - 1, e.fx = d->id, e.pick = 1; }
        break;
      }
      case Trick::Egg:
        tally = std::min(5000.f, tally + t.amount * kStep), f.worth[i] = w.laid(f, i);
        if (time <= 0) break;
        if (f.stunned > 0 || f.castSlot >= 0 || f.dashing) time = 0;                  // it has to be kept warm
        else if ((time -= kStep) < kEps) hatch(f, i);
        break;
      case Trick::Thread: {
        if (time <= 0 || f.itemMate[i] <= 0) break;
        Fighter& o = w.fighters_[size_t(f.itemMate[i] - 1)];
        const glm::vec2 to = f.pos - o.pos;
        const float far = glm::length(to);
        if ((time -= kStep) < kEps || o.act == Act::Dead || far > t.range + t.most) { time = 0, f.itemMate[i] = 0; break; }
        if (far > t.most) if (const glm::vec2 dir = to / far; glm::dot(o.knock, dir) < 7) o.knock += dir * 1.2f;
        break;
      }
      case Trick::Moths: {
        if (tally < t.most && (time -= kStep) < kEps) { tally += 1; time = t.time; }
        if (tally < 1 || f.itemWait[i] > 0) break;
        if (const Fighter* o = mark(f, f.pos, t.range)) { tally -= 1; if (tally >= t.most - 1) time = t.time; release(f, i, o->pos, o->id); }
        break;
      }
      default: break;
    }
  }
}

// What became of the shots of a streak in this step. Those that were fired together count as one, and one of them is enough.
void World::Ops::streaks() {
  for (size_t i = 0; i < shots.size(); ++i) {
    const Shot s = shots[i];
    if (std::any_of(shots.begin(), shots.begin() + std::ptrdiff_t(i), [&](const Shot& o) { return o.id == s.id; })) continue;
    Shot::Ends end = s.end;
    for (const Shot& o : shots) if (o.id == s.id) end = std::max(end, o.end);
    bool flying = false;
    for (Projectile& p : w.projectiles_) if (p.shot == s.id) flying = true, p.shot = end == Shot::Missed ? p.shot : 0;
    if (end == Shot::Struck || (end == Shot::Missed && flying)) continue;
    Fighter& f = w.fighters_[size_t(s.owner)];
    if (const int place = trick(f, Trick::Streak); place >= 0) f.itemTally[place] = end == Shot::Hit ? std::min(w.item(f, place)->trick.most, f.itemTally[place] + 1) : std::floor(f.itemTally[place] * w.item(f, place)->trick.start);
  }
  shots.clear();
}

void World::Ops::earn(Fighter& f, int gold, glm::vec2 where) {
  gold = std::clamp(gold, 0, 1000000 - f.gold);
  f.gold += gold;
  Event& e = emit(EventKind::Earned, f, dirOf(f.facing));
  e.pos = where, e.amount = float(gold);
}
void World::Ops::hatch(Fighter& f, int place) {
  const std::vector<Boon>& all = w.shop().boons;
  const int item = f.items[place] - 1, gold = w.laid(f, place), strength = 4 + std::clamp(w.round_ - 1, 0, 4);      // a quarter more with every round, up to twice as much
  const float before = w.most(f);
  const int count = w.brood(f, place);
  f.items[place] = 0, f.worth[place] = 0, f.itemWait[place] = f.itemFor[place] = f.itemTally[place] = f.itemTime[place] = 0;
  earn(f, gold, f.pos);
  const auto odds = [&](const Boon& b) { return b.stats.ammo > 0 && !w.def(f.self).loads() ? 0.f : b.odds; };
  float sum = 0;
  for (const Boon& b : all) sum += odds(b);
  for (int n = 0; n < count && sum > 0; ++n) {
    float at = random() * sum;
    int which = -1;
    for (size_t b = 0; b < all.size(); ++b) if (const float o = odds(all[b]); o > 0) { which = int(b); if ((at -= o) < 0) break; }
    f.boons[which] = uint16_t(std::min(4000, int(f.boons[which]) + strength));
    Event& e = emit(EventKind::Hatched, f, dirOf(f.facing));
    e.item = item, e.pick = which, e.other = n, e.amount = float(strength) / 4, e.fx = w.shop().items[size_t(item)].id;
  }
  if (f.act != Act::Dead && f.health > 0) tougher(f, before, false);
}

void World::Ops::again(const Fighter& f, const Effect& e) {
  const int place = trick(f, Trick::Late);
  if (place < 0 || e.damage <= 0 || (e.kind != EffectKind::MeleeCone && e.kind != EffectKind::Projectile && e.kind != EffectKind::AreaBurst && e.kind != EffectKind::Lob)) return;
  const TrickDef& t = w.item(f, place)->trick;
  Again a{f.id, f.items[place] - 1, t.time, f.pos, f.castPoint, e};
  if (e.kind == EffectKind::MeleeCone || e.kind == EffectKind::Projectile) a.aim = f.pos + f.castDir;
  Effect& x = a.effect;
  x.damage *= t.amount, x.knockback *= t.amount, x.bleed *= t.amount;
  x.stun = x.heal = x.shield = x.haste = x.boost = x.purge = x.hear = 0, x.light = x.cards = x.supply = 0;
  std::erase_if(x.apply, [](const Apply& one) { return one.self; });
  w.late_.push_back(std::move(a));
}

// The whole of an ability once more: every effect as long after its first time as the ability takes, and a moment.
void World::Ops::twice(const Fighter& f, const Effect& e) {
  const int place = f.castSlot < kInputSlots && w.casting(f).chosen() ? w.twice(f, f.castSlot) : -1;
  if (place < 0) return;
  const std::vector<Effect>& all = w.castEffects(f);
  float begins = 100, ends = 0;
  for (const Effect& x : all) begins = std::min(begins, x.at), ends = std::max(ends, x.at + (x.kind == EffectKind::Dash ? x.duration + .06f : 0.f));
  Again a{f.id, f.items[place] - 1, std::max(.3f, ends - begins + .15f), {w.memory_[size_t(f.id)].castReach, 0}, f.castDir, e, f.castSlot, f.castPick, true, w.memory_[size_t(f.id)].nextEffect == 1};
  if (e.spends) a.pos = f.pos;                   // the body that did it is gone by then, so it happens where that was
  w.late_.push_back(std::move(a));
}

void World::Ops::late() {
  for (size_t i = 0; i < w.late_.size(); ++i) {
    if ((w.late_[i].left -= kStep) >= kEps) continue;
    const Again a = std::move(w.late_[i]);
    w.late_.erase(w.late_.begin() + std::ptrdiff_t(i--));
    Fighter& f = w.fighters_[size_t(a.owner)];
    if (f.act == Act::Dead || w.phase_ != Phase::Fighting) continue;
    if (a.here && a.effect.spends) {             // the next body has nothing to do with it, and lives
      const glm::vec2 now = f.pos;
      f.pos = a.pos;
      if (a.first) { Event& e = emit(EventKind::ItemSprung, f, a.aim); e.item = a.item, e.fx = w.shop().items[size_t(a.item)].id; }
      perform(f, a.effect, f.pos + a.aim, a.slot, a.pick);
      f.pos = now;
      continue;
    }
    if (a.here) {
      if (f.stunned > 0 || (a.effect.kind == EffectKind::Dash && w.anchored(f) > 0) || f.def != f.self || int(a.pick) >= w.def(f.def).choices(a.slot)) continue;
      const glm::vec2 way = a.effect.kind == EffectKind::Dash ? a.aim : dirOf(f.facing);
      if (a.first) { Event& e = emit(EventKind::ItemSprung, f, way); e.item = a.item, e.fx = w.shop().items[size_t(a.item)].id; }
      perform(f, a.effect, f.pos + way * std::max(.1f, a.pos.x), a.slot, a.pick);
      continue;
    }
    if (a.effect.index >= 0 && f.def != f.self) continue;      // it has other things now
    const glm::vec2 here = f.pos;
    f.pos = a.pos, item = a.item;
    perform(f, a.effect, a.aim);
    f.pos = here, item = -1;
  }
}

void World::Ops::reap(Fighter& by) {
  Fighter& f = by.owner >= 0 ? w.fighters_[size_t(by.owner)] : by;
  strive(f, Quest::Kills, 1);
  for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i); d && d->trick.kind == Trick::Reaper) f.itemTally[i] = std::min(d->trick.most, f.itemTally[i] + 1);
}
void World::Ops::won(int team) {
  for (Fighter& f : w.fighters_) if (const int i = f.team == team ? trick(f, Trick::Ledger) : -1; i >= 0) f.itemTally[i] = std::min(w.item(f, i)->trick.most, f.itemTally[i] + 1);
}

// Besides whatever the fighter is casting, which goes on. Only a leap ends it.
void World::Ops::perform(Fighter& f, const Effect& e, glm::vec2 aim, int as, uint8_t with) {
  if (e.spends) {                                // what an item repeats costs no body
    Effect free = e;
    free.spends = false;
    return perform(f, free, aim, as, with);
  }
  Memory& m = w.memory_[size_t(f.id)];
  const glm::vec2 to = aim - f.pos, dir = norm(to, dirOf(f.facing));
  float reach = std::min(e.range, glm::length(to));
  if (e.kind == EffectKind::Dash) {
    if (f.aloft()) return;
    endDash(f);
    if (e.toAim) reach *= sweepCircle(w.ground(), f.pos, f.pos + dir * reach, w.def(f.def).width(), true).t;
    breakOff(f);                                       // what it had not done yet costs nothing
    f.charging = 0, f.chargeSlot = -1, f.perch = 0, f.lift = 0;
    f.dashing = true, f.castDir = dir;
    m.dash = e, m.dashLeft = e.duration, m.dashVel = dir * ((e.toAim ? reach : e.range) / e.duration), m.dashHits = 0, m.dashFrom = f.pos, m.dashSlot = int8_t(as);
    if (e.invulnerable) f.invulnerable = std::max(f.invulnerable, e.duration);
    emit(EventKind::DashStart, f, dir).fx = e.fx;
    return;
  }
  const int slot = f.castSlot;
  const uint8_t pick = f.castPick;
  const glm::vec2 castDir = f.castDir, castPoint = f.castPoint;
  const float castReach = m.castReach;
  f.castSlot = as, f.castPick = with, f.castDir = dir, f.castPoint = f.pos + dir * reach, m.castReach = reach;
  fire(f, e);
  if (f.stunned <= 0) f.castSlot = slot;
  f.castPick = pick, f.castDir = castDir, f.castPoint = castPoint, m.castReach = castReach;
}

// When a bot presses the keys of its items. Somebody who only gets a bot's inputs has bought nothing and is done at once.
void World::Ops::press(const Fighter& self, Input& in) {
  const Memory& m = w.memory_[size_t(self.id)];
  if (w.phase_ == Phase::Shop && self.brain == Brain::Human && !self.done) in.order = m.order == kDone ? uint8_t(0) : kDone;
  if (w.phase_ != Phase::Fighting || self.act == Act::Dead) return;
  const float dist = glm::distance(m.seenPos, self.pos);
  if (const int i = trick(self, Trick::Doll); i >= 0) if (const Thing* doll = w.relic(self, i); doll && (!m.visible || dist > 7) && glm::distance(doll->pos, self.pos) < 9 && w.clearSight(self.pos, doll->pos)) {      // the next best thing to strike
    in.aim = doll->pos, in.hold[Slot::Attack] = true;
    if (glm::distance(doll->pos, self.pos) > 1.6f && !w.def(self.self).loads()) in.move = norm(doll->pos - self.pos, {0, 1});
  }
  for (int k = 0; k < kItemKeys; ++k) {
    const int place = w.keyed(self, k);
    if (place < 0) return;
    if (self.itemWait[place] > 0 || m.used[k]) continue;
    const PowerDef& p = w.item(self, place)->power;
    const TrickDef& t = w.item(self, place)->trick;
    const float tally = self.itemTally[place], left = self.itemTime[place];
    const bool near = m.target >= 0 && m.visible;
    bool wants = false;
    if (t.kind == Trick::Lantern && left > 0) wants = tally - self.health > 30 || (left < .5f && tally > self.health + 5);
    else if (t.kind == Trick::Coat) wants = near && m.skill && (tally > 0) == (self.health < w.most(self) * .5f);     // the soft side when hurt, the sharp one otherwise
    else if (t.kind == Trick::Kettle) wants = near && dist < p.range && tally > t.most * .5f;
    else if (t.kind == Trick::Egg) wants = false;                                    // it does that in the shop, where nobody disturbs it
    else if (t.kind == Trick::Double) wants = near && m.skill && dist < t.range && w.burden(w.fighters_[size_t(m.target)]) >= 5;
    else if (t.kind == Trick::Twin) { const Thing* copy = w.relic(self, place); wants = copy && m.skill && self.health < w.most(self) * .4f && near && glm::distance(copy->pos, m.seenPos) > dist + 2; }
    else if (t.kind == Trick::Walk && left > 0) wants = near && dist > 2.5f && self.trod;
    else if (t.kind == Trick::Hex) wants = near && m.skill && dist < t.range && w.anchored(w.fighters_[size_t(m.target)]) <= 0;
    else switch (p.bot) {
      case PowerDef::Bot::Near: wants = near && m.skill && dist < p.range; break;
      case PowerDef::Bot::Far: wants = near && m.skill && dist > p.range && self.castSlot < 0; break;
      case PowerDef::Bot::Hurt: wants = m.skill && self.health < w.most(self) * .45f && (near || m.lost < 2); break;
      case PowerDef::Bot::Held: wants = m.skill && (self.stunned > .25f || self.slowAmount > .3f || w.burden(self) >= 15); break;
    }
    if (!wants) continue;
    in.use[k] = true;
    if (near) in.aim = m.seenPos + m.seenVel * .15f;
    if (const glm::vec2 way = norm(m.seenPos - self.pos, {0, 1}); t.kind == Trick::Tree || (t.kind == Trick::Doll && w.def(self.self).loads())) in.aim = self.pos + glm::vec2(way.y, -way.x) * 2.5f;      // out of its own line of fire
  }
}
}  // namespace vor
