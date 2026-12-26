#include "ops.h"
#include <algorithm>
#include <cmath>
// Items: what they add up to, the shop between the rounds, and their powers.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kMostCut = .5f;      // waits never get shorter than this share
float cut(float wait, float by) { return wait * (1 - std::clamp(by, -1.f, kMostCut)); }

void add(Stats& to, const Stats& s, float times = 1) {
  const auto one = [times](float& all, float more) { all += more * times; };
  one(to.health, s.health), one(to.regen, s.regen), one(to.speed, s.speed), one(to.rate, s.rate), one(to.ammo, s.ammo);
  for (int t = 0; t < kDamageTypes; ++t) one(to.damage[t], s.damage[t]), one(to.resist[t], s.resist[t]), one(to.leech[t], s.leech[t]);
  one(to.cooldown, s.cooldown), one(to.dash, s.dash), one(to.items, s.items), one(to.effects, s.effects), one(to.abilities, s.abilities), one(to.tough, s.tough), one(to.mend, s.mend);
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
}  // namespace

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
    effect(i.power.strike);
    i.part = i.from.empty() ? -1 : shop.find(i.from);
    if (!i.from.empty() && (i.part < 0 || shop.items[size_t(i.part)].tier >= i.tier)) i.part = -1, miss(i.id, i.from + "\" of a lower tier, \"" + i.from);
  }
  return error.empty();
}

// ---- numbers
Stats World::stats(const Fighter& f) const {
  Stats all;
  const Fighter& whose = f.owner >= 0 ? fighters_[size_t(f.owner)] : f;
  float ruin = 0;
  const TrickDef* ruined = nullptr;
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = item(whose, i);
    if (!d) continue;
    add(all, d->stats);
    switch (d->trick.kind) {
      case Trick::Ledger: add(all, d->trick.stats, whose.itemTally[i]); break;
      case Trick::Root: if (whose.itemTally[i] >= d->trick.time) add(all, d->trick.stats); break;
      case Trick::Coat: add(all, whose.itemTally[i] > 0 ? d->trick.other : d->trick.stats); break;
      case Trick::Ruin: ruined = &d->trick; break;
      default: break;
    }
  }
  if (ruined) ruin = std::clamp(1 - whose.health / std::max(1.f, def(whose.def).health + all.health), 0.f, 1.f), add(all, ruined->stats, ruin);   // none of these change the health
  if (f.owner < 0) return all;
  Stats passed;
  std::copy(std::begin(all.damage), std::end(all.damage), passed.damage), std::copy(std::begin(all.resist), std::end(all.resist), passed.resist);
  passed.effects = all.effects;
  return passed;
}
float World::cooldown(const Fighter& f, int slot, int pick) const {
  const float usual = def(f.def).ability(slot, pick).cooldown;
  if (slot == Slot::SwapBack) return usual;
  const Stats s = stats(f);
  return slot == Slot::Attack || slot == Slot::AltAttack ? usual / (1 + s.rate) : cut(usual, slot == Slot::Dash ? s.dash : s.cooldown);
}
float World::rest(const Fighter& f, int slot, int pick) const { return cut(def(f.def).ability(slot, pick).rest, stats(f).cooldown); }
int World::ammo(const Fighter& f, int pick) const {
  const int usual = def(f.def).ability(Slot::Attack, pick).shells;
  return usual <= 0 ? 0 : std::clamp(int(std::ceil(float(usual) * (1 + stats(f).ammo) - .001f)), 1, kMostAmmo);      // rounded up, so that a gun with two shells gets something out of it as well
}
float World::reloadTime(const Fighter& f, int pick) const {
  const CharacterDef& d = def(f.def);
  return d.ability(Slot::Attack, pick).reload / (f.enraged ? d.rage.reload : 1.f) / pace(f, Slot::Attack);
}

// ---- the shop
float World::shopTime() const {
  const float seconds = market_ == Market::Draft ? shop().draftSeconds : shop().seconds;
  return std::count_if(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return f.brain == Brain::Human; }) > 1 ? seconds * (round_ <= 1 ? 1.5f : 1.f) : 0.f;   // nobody waits for you but a bot
}
int World::price(const Fighter& f, int item) const {
  if (market_ == Market::Open || market_ == Market::Draft) return 0;
  const ItemDef& d = shop().items[size_t(item)];
  const int part = d.part >= 0 ? placeOf(f, d.part) : -1;
  return std::max(0, shop().price[d.tier - 1] - (part >= 0 ? shop().price[shop().items[size_t(d.part)].tier - 1] : 0));
}
Deal World::deal(const Fighter& f, int item) const {
  if (!trading() || item < 0 || size_t(item) >= shop().items.size() || f.brain == Brain::Creature) return Deal::Closed;
  if (market_ == Market::Draft && (f.done || std::find(std::begin(f.choices), std::end(f.choices), uint8_t(item + 1)) == std::end(f.choices))) return placeOf(f, item) >= 0 ? Deal::Owned : Deal::Closed;
  if (const Deal d = takes(f, item); d != Deal::Fine) return d;
  return price(f, item) > f.gold ? Deal::Poor : Deal::Fine;
}
Deal World::takes(const Fighter& f, int item) const {
  if (placeOf(f, item) >= 0) return Deal::Owned;
  const int place = placeFor(f, item);
  int keys = 0;
  for (int i = 0; i < kItems; ++i) if (const ItemDef* has = this->item(f, i); has && i != place) keys += has->power.when == When::Key;
  if (shop().items[size_t(item)].power.when == When::Key && keys >= kItemKeys) return Deal::Keys;
  return place < 0 ? Deal::Full : Deal::Fine;
}
int World::placeFor(const Fighter& f, int item) const {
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
  if (w.market_ == Market::Draft && order >= kSell) {      // nothing is sold. Whoever doesn't choose gets what suits it, or keeps what it has once there is no room
    const int best = order == kDone && !f.done ? suited(f) : -1;
    f.done |= order == kDone || (order == kNotDone && f.items[kItems - 1]);
    if (best < 0) return;
    f.done = false, order = buying(best);
  }
  if (order == kDone || order == kNotDone) { f.done = order == kDone && w.phase_ == Phase::Shop; return; }
  const float before = w.most(f), held = w.stats(f).ammo;
  const auto forget = [&](int place) { f.itemWait[place] = f.itemFor[place] = f.itemTally[place] = f.itemTime[place] = 0, f.itemMate[place] = 0; };
  const auto tell = [&](EventKind kind, int item, int gold) { Event& e = emit(kind, f, dirOf(f.facing)); e.item = item, e.amount = float(gold), e.fx = w.shop().items[size_t(item)].id; };
  if (order >= kSell && order < kSell + kItems) {
    const int place = order - kSell;
    if (!w.item(f, place)) return;
    const int item = f.items[place] - 1;
    f.gold += f.worth[place];
    tell(EventKind::Sold, item, f.worth[place]);
    f.items[place] = 0, f.worth[place] = 0;
    forget(place);
  } else {
    const int item = int(order) - 1;
    if (w.deal(f, item) != Deal::Fine) return;
    const int price = w.price(f, item), place = w.placeFor(f, item);
    if (!f.items[place] || w.market_ == Market::Draft) f.worth[place] = 0;
    f.items[place] = uint8_t(item + 1);
    f.gold -= price, f.worth[place] += price;          // the whole price comes back for as long as the shop stays open
    forget(place);
    tell(EventKind::Bought, item, price);
    f.done |= w.market_ == Market::Draft;
  }
  if (w.stats(f).ammo != held) fill(f);
  if (f.act == Act::Dead) return;
  const float now = w.most(f);
  f.health = w.phase_ == Phase::Shop ? now : std::clamp(f.health + std::max(0.f, now - before), 1.f, now);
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
      if (f.brain == Brain::Bot || !f.choices[0]) trade(f, kDone);
      continue;
    }
    f.gold += w.round_ <= 1 ? s.start : std::min(s.most, s.round + (w.round_ - 2) * s.more) + (w.lastWinner_ >= 0 && w.lastWinner_ != f.team ? s.lost : 0);
    if (f.brain == Brain::Bot) furnish(f), f.done = true;
  }
}

void World::Ops::closeShop() {
  const ShopDef& s = w.shop();
  if (w.market_ == Market::Draft) for (Fighter& f : w.fighters_) if (!f.done && (f.brain == Brain::Human || f.brain == Brain::Bot)) trade(f, kDone);   // out of time
  w.phase_ = Phase::Countdown;
  w.phaseTime_ = w.round_ > 1 && w.toWin_ > 0 ? -kBetween : 0.f;
  for (Fighter& f : w.fighters_) {
    f.done = false;
    std::fill(std::begin(f.choices), std::end(f.choices), uint8_t(0));
    for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i)) f.worth[i] = int(s.back * float(s.price[d->tier - 1]));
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
  for (int t = tier; t >= 1; --t) while (n < kChoices && add(t, -1)) {}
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
    liked.push_back(fits * random(.6f, 1.4f) * float(w.suits(f, int(liked.size()))));
  }
  return liked;
}

// The best things it can pay for.
void World::Ops::furnish(Fighter& f) {
  const std::vector<ItemDef>& all = w.shop().items;
  const std::vector<float> liked = taste(f);
  for (int tries = 0; tries < 12; ++tries) {
    int best = -1;
    float most = 0;
    for (int i = 0; i < int(all.size()); ++i) {
      if (w.deal(f, i) != Deal::Fine) continue;
      const float worth = liked[size_t(i)] * float(w.price(f, i));
      if (worth > most) most = worth, best = i;
    }
    if (best >= 0) { trade(f, buying(best)); continue; }
    // All places taken: the cheapest one goes if that pays for something of a higher tier.
    int least = -1;
    for (int i = 0; i < kItems; ++i) {
      if (!f.items[i]) return;
      if (least < 0 || w.item(f, i)->tier < w.item(f, least)->tier) least = i;
    }
    if (const int next = w.item(f, least)->tier + 1; next > kTiers || f.gold + f.worth[least] < w.shop().price[next - 1]) return;
    trade(f, selling(least));
  }
}

// ---- powers
void World::Ops::items(Fighter& f, const Input& in, bool canAct) {
  if (f.owner >= 0) return;
  Memory& m = w.memory_[size_t(f.id)];
  const bool fighting = w.phase_ == Phase::Fighting;
  if (std::all_of(std::begin(f.items), std::end(f.items), [](uint8_t i) { return i == 0; })) return;
  if (fighting) {
    for (float& t : f.itemWait) if ((t = std::max(0.f, t - kStep)) < kEps) t = 0;
    if (const float full = w.most(f); f.health > 0 && f.health < full) f.health = std::min(full, f.health + w.stats(f).regen * kStep);
    trigger(f, When::Low);
    tricks(f, in);
  }
  for (int k = 0; k < kItemKeys; ++k) {
    if (!in.use[k]) { m.used[k] = false; continue; }
    if (m.used[k] || !fighting || f.entering > 0 || f.aloft()) continue;
    const int place = w.keyed(f, k);
    if (place < 0 || f.itemWait[place] > 0 || !(canAct || w.item(f, place)->power.stunned)) continue;
    if (w.item(f, place)->trick.kind != Trick::None) { m.used[k] = pull(f, place, in.aim); continue; }
    m.used[k] = true;                                  // once for each press; one that comes too early waits for as long as the key is held
    release(f, place, in.aim, -1);
  }
}

void World::Ops::trigger(Fighter& f, When when, int other) {
  if (w.phase_ != Phase::Fighting || f.owner >= 0 || f.act == Act::Dead || f.health <= 0) return;
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = w.item(f, i);
    if (!d || d->power.when != when || f.itemWait[i] > 0) continue;
    if (when == When::Low && f.health >= d->power.share * w.most(f)) continue;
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
  f.itemWait[place] = f.itemFor[place] = cut(p.cooldown, w.stats(f).items);
  Event& e = emit(p.when == When::Key ? EventKind::ItemUsed : EventKind::ItemSprung, f, norm(aim - f.pos, dirOf(f.facing)));
  e.other = other, e.amount = f.itemWait[place], e.fx = w.shop().items[size_t(item)].id;
  if (w.item(f, place)->trick.kind == Trick::Kettle) {
    for (Effect each : p.effects) each.damage = f.itemTally[place], perform(f, each, aim);
    f.itemTally[place] = 0;
  } else for (const Effect& each : p.effects) perform(f, each, aim);
  if (p.strikes && other >= 0) {
    const glm::vec2 at = w.fighters_[size_t(other)].pos;
    for (const Fighter& t : w.fighters_)
      if (canHit(f.team, t) && (t.id == other || (p.strike.radius > 0 && !t.up() && glm::distance(t.pos, at) <= p.strike.radius + w.def(t.def).radius && w.clearSight(at, t.pos))))
        hits.push_back({f.id, t.id, -1, norm(t.pos - f.pos, dirOf(f.facing)), p.strike});
  }
  item = before;
}

// ---- items with a rule of their own
int World::Ops::trick(const Fighter& f, Trick kind) const {
  if (f.owner < 0) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i); d && d->trick.kind == kind) return i;
  return -1;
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
      endDash(f), endDash(*o);
      const glm::vec2 here = f.pos;
      f.pos = freeSpot(w.ground(), o->pos, w.def(f.def).width()), o->pos = freeSpot(w.ground(), here, w.def(o->def).width());
      f.vel = f.knock = o->vel = o->knock = {0, 0}, f.perch = o->perch = 0, f.lift = o->lift = 0;
      other = o->id;
      break;
    }
    case Trick::Thread: {
      const Fighter* o = mark(f, aim, t.range);
      if (!o) return false;
      other = o->id, f.itemMate[place] = o->id + 1, f.itemTime[place] = t.time;
      break;
    }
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

void World::Ops::late() {
  for (size_t i = 0; i < w.late_.size(); ++i) {
    if ((w.late_[i].left -= kStep) >= kEps) continue;
    const Again a = std::move(w.late_[i]);
    w.late_.erase(w.late_.begin() + std::ptrdiff_t(i--));
    Fighter& f = w.fighters_[size_t(a.owner)];
    if (f.act == Act::Dead || w.phase_ != Phase::Fighting) continue;
    const glm::vec2 here = f.pos;
    f.pos = a.pos, item = a.item;
    perform(f, a.effect, a.aim);
    f.pos = here, item = -1;
  }
}

void World::Ops::won(int team) {
  for (Fighter& f : w.fighters_) if (const int i = f.team == team ? trick(f, Trick::Ledger) : -1; i >= 0) f.itemTally[i] = std::min(w.item(f, i)->trick.most, f.itemTally[i] + 1);
}

// Besides whatever the fighter is casting, which goes on. Only a leap ends it.
void World::Ops::perform(Fighter& f, const Effect& e, glm::vec2 aim) {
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
    m.dash = e, m.dashLeft = e.duration, m.dashVel = dir * ((e.toAim ? reach : e.range) / e.duration), m.dashHits = 0, m.dashFrom = f.pos;
    if (e.invulnerable) f.invulnerable = std::max(f.invulnerable, e.duration);
    emit(EventKind::DashStart, f, dir).fx = e.fx;
    return;
  }
  const int slot = f.castSlot;
  const uint8_t pick = f.castPick;
  const glm::vec2 castDir = f.castDir, castPoint = f.castPoint;
  const float castReach = m.castReach;
  f.castSlot = -1, f.castPick = 0, f.castDir = dir, f.castPoint = f.pos + dir * reach, m.castReach = reach;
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
    else switch (p.bot) {
      case PowerDef::Bot::Near: wants = near && m.skill && dist < p.range; break;
      case PowerDef::Bot::Far: wants = near && m.skill && dist > p.range && self.castSlot < 0; break;
      case PowerDef::Bot::Hurt: wants = m.skill && self.health < w.most(self) * .45f && (near || m.lost < 2); break;
      case PowerDef::Bot::Held: wants = m.skill && (self.stunned > .25f || self.slowAmount > .3f); break;
    }
    if (!wants) continue;
    in.use[k] = true;
    if (near) in.aim = m.seenPos + m.seenVel * .15f;
  }
}
}  // namespace vor
