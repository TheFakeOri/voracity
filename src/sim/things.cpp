#include "ops.h"
#include <algorithm>
#include <cmath>
// What fighters put into the world, whom they call, and what they turn into.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f, kTick = .25f, kReveal = .2f;
bool armed(const Thing& t, const ThingDef& k) { return t.age >= k.arm - kEps; }
glm::vec2 local(const Thing& t, glm::vec2 p) {
  const glm::vec2 d = p - t.pos, z = dirOf(t.angle), x{z.y, -z.x};
  return {glm::dot(d, x), glm::dot(d, z)};
}
bool inside(const Thing& t, const ThingDef& k, glm::vec2 p, float radius) {
  if (k.area > 0) return glm::distance(p, t.pos) <= k.area * t.extent.size + radius;
  if (k.half.x <= 0) return false;
  const glm::vec2 l = glm::abs(local(t, p));
  return l.x <= k.half.x && l.y <= k.half.y;
}
const Effect* placing(const AbilityDef& a) {
  for (const Effect& e : a.effects) if (e.kind == EffectKind::Place && e.index >= 0) return &e;
  return nullptr;
}
}  // namespace

bool link(std::vector<CharacterDef>& defs, std::string& error) {
  error.clear();
  const std::vector<LastingDef> lasting = lastingOf(defs);
  int own = SharedCount;                         // where the lasting effects of this character begin
  const auto character = [&](const std::string& id) { for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return int(i); return -1; };
  std::vector<std::string> kinds;                // of creatures
  for (CharacterDef& c : defs) {
    if (c.summon.kind.empty()) continue;
    const auto it = std::find(kinds.begin(), kinds.end(), c.summon.kind);
    c.summon.tribe = int(it - kinds.begin());
    if (it == kinds.end()) kinds.push_back(c.summon.kind);
  }
  for (CharacterDef& c : defs) {
    const auto thing = [&](const std::string& id) { for (size_t i = 0; i < c.things.size(); ++i) if (c.things[i].id == id) return int(i); return -1; };
    const auto miss = [&](const std::string& what, const char* kind) { if (error.empty()) error = "The character \"" + c.id + "\" asks for the " + kind + " \"" + what + "\", which doesn't exist."; };
    const auto lasts = [&](const std::string& id) {     // its own come first, then the common ones, then anybody's
      for (size_t i = 0; i < c.lasting.size(); ++i) if (c.lasting[i].id == id) return own + int(i);
      for (size_t i = 0; i < lasting.size(); ++i) if (lasting[i].id == id) return int(i);
      return -1;
    };
    const auto effects = [&](std::vector<Effect>& list) {
      for (Effect& e : list) {
        for (Apply& a : e.apply) if ((a.index = lasts(a.what)) < 0) miss(a.what, "lasting effect");
        if (e.what.empty()) { e.index = -1; continue; }
        if (e.kind == EffectKind::Reap) { if ((e.index = lasts(e.what)) < 0) miss(e.what, "lasting effect"); continue; }
        if (e.kind == EffectKind::Aid) {
          e.index = -1;
          for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < std::min(kCarried, c.choices(s)); ++i)
            if (c.ability(s, i).id == e.what && c.ability(s, i).found > 0) e.index = s * kCarried + i;
          if (e.index < 0) miss(e.what, "ability to be found");
          continue;
        }
        const bool someone = e.kind == EffectKind::Summon || e.kind == EffectKind::Become;
        e.index = someone ? character(e.what) : thing(e.what);
        if (e.index < 0 || (e.kind == EffectKind::Summon && defs[size_t(e.index)].summon.life <= 0)) e.index = -1, miss(e.what, someone ? "character" : "thing");
      }
    };
    const auto prices = [&](const std::vector<std::string>& from, std::vector<int>& to) {
      to.clear();
      for (const std::string& n : from) {
        const auto kind = std::find(kinds.begin(), kinds.end(), n);
        to.push_back(n == "any" ? int(AnyCreature) : n == "trap" ? int(OneTrap) : n == "card" ? int(OneCard) : kind != kinds.end() ? int(OfKind) - int(kind - kinds.begin()) : thing(n) >= 0 ? int(OfThing) - thing(n) : character(n));
        if (n != "any" && to.back() == -1) miss(n, "character");
      }
    };
    const auto ability = [&](AbilityDef& a) { AbilityDef::lists(a, effects), prices(a.needs, a.needed), prices(a.early, a.sooner); };
    for (AbilityDef& a : c.abilities) ability(a);
    if (c.clock.exists() && (c.clock.index = lasts(c.clock.counter)) < 0) miss(c.clock.counter, "lasting effect");
    if (c.court.exists() && (c.court.index = lasts(c.court.script)) < 0) miss(c.court.script, "lasting effect");
    if (c.court.exists() && (c.court.gauge = lasts(c.court.madness)) < 0) miss(c.court.madness, "lasting effect");
    if (c.swarm.exists()) {
      c.swarm.index = character(c.swarm.fly);
      if (c.swarm.index < 0 || defs[size_t(c.swarm.index)].summon.life <= 0 || !defs[size_t(c.swarm.index)].abilities[Slot::Skill].exists()) miss(c.swarm.fly, "creature with a skill");
      if (!c.swarm.dread.empty() && (c.swarm.dreadIndex = lasts(c.swarm.dread)) < 0) miss(c.swarm.dread, "lasting effect");
    }
    effects(c.summon.falls);
    for (std::vector<AbilityDef>& list : c.more) for (AbilityDef& a : list) ability(a);
    for (int i = 0; i < c.choices(Slot::Attack); ++i)
      for (const std::vector<Effect>* list : {&c.ability(Slot::Attack, i).effects, &c.ability(Slot::Attack, i).raged, &c.ability(Slot::Attack, i).last, &c.ability(Slot::Attack, i).charge.peak})
        for (const Effect& e : *list) if (e.index >= 0 && (e.kind == EffectKind::Projectile || e.kind == EffectKind::Place || e.kind == EffectKind::Lob)) c.things[size_t(e.index)].type = e.type;
    if (c.grow.exists() && (c.grow.kind = thing(c.grow.thing)) < 0) miss(c.grow.thing, "thing");
    for (ThingDef& t : c.things) {
      effects(t.effects), effects(t.orders.pass), effects(t.roll);
      for (ThingDef::Loot& l : t.loot) {
        l.index.clear();
        for (const std::string& each : l.things) { l.index.push_back(thing(each)); if (l.index.back() < 0) miss(each, "thing"); }
      }
      for (int i = 0; i < 2; ++i) if (!t.better[i].empty() && (t.upgrade[i] = thing(t.better[i])) < 0) miss(t.better[i], "thing");
    }
    for (FindsDef::Chest& f : c.finds.chests) if ((f.index = thing(f.thing)) < 0) miss(f.thing, "thing");
    if (!c.chased.what.empty() && (c.chased.index = lasts(c.chased.what)) < 0) miss(c.chased.what, "lasting effect");
    for (LastingDef& k : c.lasting) if (!k.full.empty() && ((k.fullIndex = lasts(k.full)) < 0 || k.full == k.id)) k.fullIndex = -1, miss(k.full, "lasting effect");
    own += int(c.lasting.size());
  }
  return error.empty();
}

// ---- choices, forms and creatures
int World::choice(const Fighter& f, int slot) const {
  if (slot >= kInputSlots) return 0;
  if (f.again[slot] > 0) {
    const std::vector<AbilityDef>& more = def(f.def).more[slot];
    for (size_t i = 0; i < more.size(); ++i) if (more[i].from == AbilityDef::From::Again) return int(i) + 1;
  }
  if (f.sheathed) {
    const std::vector<AbilityDef>& more = def(f.def).more[slot];
    for (size_t i = 0; i < more.size(); ++i) if (more[i].from == AbilityDef::From::Sheathed) return int(i) + 1;
  }
  if (def(f.def).more[slot].size() > 0 && away(f)) {
    const std::vector<AbilityDef>& more = def(f.def).more[slot];
    for (size_t i = 0; i < more.size(); ++i) if (more[i].from == AbilityDef::From::Away) return int(i) + 1;
  }
  if (slot == Slot::Dash && (f.foothold > 0 || f.perch > 0)) {       // near a card that hangs there, or on it
    const std::vector<AbilityDef>& more = def(f.def).more[slot];
    const AbilityDef::From from = f.foothold > 0 ? AbilityDef::From::ToCard : AbilityDef::From::OffCard;
    for (size_t i = 0; i < more.size(); ++i) if (more[i].from == from) return int(i) + 1;
  }
  return f.pick[slot];
}
bool World::owns(const Fighter& f, int slot, int pick) const {
  return def(f.def).ability(slot, pick).found <= 0 || (slot < kInputSlots && pick >= 0 && pick < kCarried && f.bag[slot][pick] > 0);
}
float World::strength(const Fighter& f, int slot, int pick) const {
  if (slot != Slot::Attack || pick < 0 || pick >= kCarried || def(f.def).ability(slot, pick).found <= 0 || f.bag[slot][pick] < Common) return 1;
  return def(f.def).finds.damage[std::min(int(f.bag[slot][pick]), kRarities) - 1];
}
bool World::opens(const Fighter& f, const Thing& t) const {
  const ThingDef& k = kind(t);
  return !k.loot.empty() && k.trigger > 0 && t.uses < k.uses && !t.gone && f.def == t.def && f.brain != Brain::Dummy && f.brain != Brain::Creature && (k.anyone || (f.team == t.team) == k.own);
}
float World::wait(const Fighter& f, int slot, int pick) const {
  const AbilityDef& a = def(f.def).ability(slot, pick);
  if (a.free()) return 0;
  if (!a.effects.empty() && a.effects.front().kind == EffectKind::Window) return std::max(f.cooldown[slot], untold(f));
  const float key = slot < kInputSlots && a.charges > 1 && f.stock[slot] >= 1 ? 0.f : f.cooldown[slot];
  if (slot == Slot::Attack && f.seized) return std::max(key, f.heat * a.heat.seize);
  return slot < kInputSlots && pick < kCarried ? std::max(key, f.rack[slot][pick]) : key;
}
bool World::queued(const Fighter& f, int slot) const {
  if (slot == Slot::AltAttack) slot = Slot::Attack;
  if (slot < 0 || slot >= kInputSlots || f.act == Act::Dead || (f.castSlot < 0 && f.stunned <= 0)) return false;
  const Memory& m = memory_[size_t(f.id)];
  return m.buffer[slot] > 0 && m.queue[slot] > 0 && ready(f, slot);
}
const Fighter* World::creature(int owner, bool boss) const {
  const Fighter* c = nullptr;
  for (const Fighter& f : fighters_) if (f.owner == owner && !f.twin && f.act != Act::Dead && def(f.def).summon.boss == boss && (!c || f.life < c->life)) c = &f;
  return c;
}
int World::creatures(int owner, bool boss) const {
  return int(std::count_if(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return f.owner == owner && !f.twin && f.act != Act::Dead && def(f.def).summon.boss == boss; }));
}

void World::seat() {
  if (seated_) return;
  seated_ = true;
  // Everybody who can call creatures, as themselves or in another form, gets seats for as many as they may have and one for a boss.
  const auto called = [&](int d, bool boss) {
    for (const int form : {d, -1}) {
      std::vector<int> look{form};
      if (form < 0) {
        look.clear();
        for (const AbilityDef& a : def(d).abilities) for (const Effect& e : a.effects) if (e.kind == EffectKind::Become && e.index >= 0) look.push_back(e.index);
      }
      for (const int l : look) for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < def(l).choices(s); ++i)
        for (const Effect& e : def(l).ability(s, i).effects) if (e.kind == EffectKind::Summon && e.index >= 0 && def(e.index).summon.boss == boss) return e.index;
    }
    return -1;
  };
  const size_t before = fighters_.size();
  for (size_t i = 0; i < before; ++i) {          // the bodies of a swarm that its player doesn't fly
    if (!swarms(fighters_[i]) || fighters_[i].brain == Brain::Creature) continue;
    const SwarmDef& s = def(fighters_[i].self).swarm;
    int there = int(std::count_if(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return f.fly && f.owner == fighters_[i].id; }));
    const bool fresh = there == 0;
    for (; there < s.most - 1 && fighters_.size() < 64; ++there) {
      Fighter f;
      f.id = int(fighters_.size()), f.def = f.self = s.index, f.team = fighters_[i].team, f.brain = Brain::Creature, f.owner = fighters_[i].id, f.home = fighters_[i].home, f.fly = true;
      fighters_.push_back(f);
      memory_.emplace_back();
      made_.push_back(0);
      Ops{*this}.toHome(fighters_.back());
    }
    if (fresh) Ops{*this}.muster(fighters_[i]);
  }
  for (size_t i = 0; i < before; ++i) {          // the other selves of whoever plays with time
    if (!def(fighters_[i].self).clock.exists() || fighters_[i].brain == Brain::Creature || std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return f.twin && f.owner == fighters_[i].id; })) continue;
    for (const int which : {1, 2}) {
      if (fighters_.size() >= 64) break;
      Fighter f;
      f.id = int(fighters_.size()), f.def = f.self = fighters_[i].self, f.team = fighters_[i].team, f.brain = Brain::Creature, f.owner = fighters_[i].id, f.home = fighters_[i].home, f.twin = uint8_t(which);
      fighters_.push_back(f);
      memory_.emplace_back();
      made_.push_back(0);
      Ops{*this}.toHome(fighters_.back());
    }
  }
  for (size_t i = 0; i < before; ++i)
    for (const bool boss : {false, true}) {
      if (fighters_[i].brain == Brain::Creature) continue;
      const int d = called(fighters_[i].self, boss), owner = fighters_[i].id;
      if (d < 0) continue;
      int there = int(std::count_if(fighters_.begin(), fighters_.end(), [&](const Fighter& f) { return f.owner == owner && !f.twin && def(f.def).summon.boss == boss; }));
      for (const int most = boss ? 1 : def(fighters_[i].self).pack; there < most && fighters_.size() < 64; ++there) {
        Fighter f;
        f.id = int(fighters_.size()), f.def = f.self = d, f.team = fighters_[i].team, f.brain = Brain::Creature, f.owner = owner, f.home = fighters_[i].home;
        fighters_.push_back(f);
        memory_.emplace_back();
        made_.push_back(0);
        Ops{*this}.toHome(fighters_.back());
      }
    }
  if (wild_ && std::none_of(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return f.wild(); })) Ops{*this}.settleCamps();
}

void World::Ops::turn(Fighter& f, const Input& in) {
  const CharacterDef& d = w.def(f.def);
  int slot = -1;
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) if (in.hold[s] && d.choices(s) > 1) slot = s;
  if (slot < 0 && d.choices(Slot::Attack) > 1 && !f.swapped) slot = Slot::Attack;
  if (slot < 0 && d.clock.exists()) for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3)}) if (d.choices(s) > 1) slot = s;      // the only thing there is to turn
  if (slot < 0) return;
  if (cycle(f, slot, in.turn)) emit(EventKind::Picked, f, dirOf(f.facing), slot).amount = float(f.pick[slot]);
}
bool World::Ops::cycle(Fighter& f, int slot, int by) {
  if (slot < 0 || slot >= kInputSlots) return false;
  const CharacterDef& d = w.def(f.def);
  const int n = d.choices(slot);
  const int old = f.pick[slot] < n ? f.pick[slot] : 0;
  for (int i = 1; i < n; ++i) {
    const int now = (old + (by > 0 ? i : n - i)) % n;
    if (!w.owns(f, slot, now) || !d.ability(slot, now).chosen()) continue;
    f.pick[slot] = uint8_t(now);
    if (slot == Slot::Attack) draw(f, now, old);
    return true;
  }
  return false;
}
void World::Ops::draw(Fighter& f, int now, int old) {
  f.magazine[old & 7] = uint8_t(f.shells);
  f.pick[Slot::Attack] = uint8_t(now);
  f.shells = f.magazine[now & 7];
  f.reload = f.reloadFor = 0;
  f.cooldown[Slot::Attack] = std::max(f.cooldown[Slot::Attack], kPullOut);
}

void World::Ops::aid(Fighter& f, const Effect& e, int def, int rarity) {
  if (f.act == Act::Dead || f.health <= 0) return;
  const bool own = def < 0 || def == f.def;
  if (e.kind == EffectKind::Aid && e.index >= 0 && own) return find(f, e, rarity);
  const auto tell = [&](const char* what, float amount) { Event& ev = emit(EventKind::Aided, f, dirOf(f.facing)); ev.fx = what, ev.amount = amount; };
  if (e.cleanse) cleanse(f);
  if (e.heal > 0) if (const float given = std::min(e.heal * (1 + w.stats(f).mend), w.most(f) * e.healUpTo - f.health); given > .5f) f.health += given, strive(f, Quest::Healed, given), tell("heal", given);
  if (e.shield > 0) f.shield = std::max(f.shield, e.shield), f.shielded = e.shieldTime, tell("shield", e.shield);
  if (e.haste > 0) inflict(f, Haste, 1, e.hasteTime, e.haste, f.id, f.castSlot), tell("haste", e.haste);
  if (e.boost > 0) inflict(f, Boost, 1, e.boostTime, e.boost, f.id, f.castSlot), tell("boost", e.boost);
  for (const Apply& a : e.apply) if (a.self || e.kind == EffectKind::Aid) inflict(f, a, f.id, f.castSlot, e.type);
  if (e.loads > 0 && own && w.ability(f, Slot::Attack).shells > 0) {
    if (e.loads > 1) fill(f); else f.shells = w.ammo(f, f.pick[Slot::Attack]), f.reload = f.reloadFor = 0;
    tell("loaded", float(f.shells));
  }
  if (e.bore > 0) f.bore = e.bore, f.boreLeft = e.boreLeft, tell("bore", e.bore);
  if (e.hear > 0) f.hearing = std::max(f.hearing, e.hear), tell("hear", e.hear);
  if (e.supply > 0 && own) f.material = e.material, f.supply = e.supply, tell("supply", float(e.supply));
}

// Into the bag. Whoever has nothing better than what everyone starts with takes a new weapon in hand at once.
void World::Ops::find(Fighter& f, const Effect& e, int rarity) {
  const int slot = e.index / kCarried, pick = e.index % kCarried;
  const AbilityDef& a = w.def(f.def).ability(slot, pick);
  uint8_t& have = f.bag[slot][pick];
  if (slot == Slot::Attack) {
    have = uint8_t(std::max(int(have), std::clamp(rarity, int(Common), kRarities)));
    const int old = f.pick[slot];
    f.magazine[pick] = uint8_t(w.ammo(f, pick));
    if (old == pick) f.shells = w.ammo(f, pick), f.reload = f.reloadFor = 0;
    else if (w.def(f.def).ability(slot, old).found <= 0 && !f.swapped) draw(f, pick, old);
  } else {
    have = uint8_t(std::clamp(int(have) + e.amount, 0, a.found));
    if (!w.owns(f, slot, f.pick[slot])) f.pick[slot] = uint8_t(pick);
  }
  Event& ev = emit(EventKind::Aided, f, dirOf(f.facing), slot);
  ev.fx = "found", ev.amount = float(have), ev.def = f.def, ev.pick = pick;
}
bool World::Ops::spend(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  const int slot = f.castSlot, pick = f.castPick;
  const AbilityDef& a = w.casting(f);
  std::vector<int> needed = a.needed;
  if (m.early) needed.insert(needed.end(), a.sooner.begin(), a.sooner.end());
  if (!needed.empty()) {
    World::Price price;
    if (!w.pays(f, needed, a.found > 0 ? slot * kCarried + pick : int(kNoCard), &price)) {      // it died during the cast
      m.nextEffect = 0;
      breakOff(f);
      return false;
    }
    const bool there = std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.tribute; });
    if (there && !price.creatures.empty()) f.castPoint = w.fighters_[size_t(price.creatures.front())].pos, m.castReach = 0;
    for (const int id : price.creatures) dismiss(w.fighters_[size_t(id)], true);
    for (Thing& t : w.things_) if (std::find(price.things.begin(), price.things.end(), t.id) != price.things.end()) t.gone = 1;
    for (const uint8_t c : price.cards) discard(f, c, false);
  }
  if (slot <= Slot::Attack || slot >= kInputSlots || pick >= kCarried || a.found <= 0 || f.bag[slot][pick] == 0) return true;
  if (w.def(f.def).deck.exists()) discard(f, uint8_t(slot * kCarried + pick), true);
  else if (--f.bag[slot][pick] == 0 && f.pick[slot] == pick) cycle(f, slot, 1);
  return true;
}

void World::Ops::become(Fighter& f, int index, float lasts) {
  if (index < 0 || size_t(index) >= w.fixed_->defs.size() || f.act == Act::Dead) return;
  Memory& m = w.memory_[size_t(f.id)];
  endDash(f);
  const float share = f.health / w.most(f);
  std::swap(f.cooldown, f.rest);
  f.def = index;
  const CharacterDef& d = w.def(index);
  f.health = share * w.most(f);
  f.form = lasts;
  f.hearing = 0;
  f.castSlot = -1, f.castTime = 0, f.hops = 0;
  std::fill(std::begin(f.pick), std::end(f.pick), uint8_t(0));
  equip(f);
  if (index == f.self) f.cooldown[Slot::Ult] = w.cooldown(f, Slot::Ult, 0);   // the way there only recharges from the way back
  for (int s = 0; s < kInputSlots; ++s) m.spent[s] = m.held[s] && s != Slot::Attack, m.buffer[s] = m.queue[s] = 0;   // a key that is still down means the move of the old form
  if (overlaps(w.ground(), f.pos, d.width() - .02f, true)) f.pos = freeSpot(w.ground(), f.pos, d.width());
  emit(EventKind::Became, f, dirOf(f.facing)).amount = float(index);
}

void World::Ops::summon(Fighter& f, const Effect& e) {
  // Several at once come out all around the caster, one after the other.
  for (int i = 0; e.index >= 0 && i < e.count; ++i) summon(f, e, i);
}
void World::Ops::summon(Fighter& f, const Effect& e, int nth) {
  constexpr float kTurns = .11f;                 // seconds between two of a group
  const CharacterDef& d = w.def(e.index);
  Fighter* seat = nullptr;                       // a free one, or the one whose time is over first
  const auto left = [](const Fighter& o) { return o.act == Act::Dead ? -1.f : o.life; };
  for (Fighter& o : w.fighters_) if (o.owner == f.id && !o.twin && w.def(o.def).summon.boss == d.summon.boss && (!seat || left(o) < left(*seat))) seat = &o;
  if (!seat) return;
  const glm::vec2 out = e.count > 1 ? dirOf(angleOf(f.castDir) + 2 * kPi * float(nth) / float(e.count)) : f.castDir;
  const glm::vec2 at = e.count > 1 ? f.pos + out * e.range : f.castPoint - f.castDir * std::max(0.f, w.memory_[size_t(f.id)].castReach - e.range);
  if (seat->act != Act::Dead) emit(EventKind::Expired, *seat, dirOf(seat->facing)).amount = float(seat->def);
  Fighter c;
  c.id = seat->id, c.owner = f.id, c.team = f.team, c.brain = Brain::Creature, c.def = c.self = e.index, c.home = f.home, c.called = int8_t(f.castSlot);
  c.pos = c.castPoint = d.summon.flies ? glm::clamp(at, -w.arena().half + d.radius, w.arena().half - d.radius) : freeSpot(w.ground(), at, d.width());
  c.castDir = out, c.facing = angleOf(out);
  c.health = d.health, c.life = d.summon.life * (1 + w.stats(f).abilities), c.entering = c.invulnerable = d.summon.enter + kTurns * float(nth);
  *seat = c;
  Memory& m = w.memory_[size_t(c.id)];
  m = Memory{};
  equip(*seat);
  for (int s = 0; s < SlotCount; ++s) seat->cooldown[s] = d.abilities[s].warmup;
  emit(EventKind::Summoned, *seat, c.castDir, f.castSlot).other = f.id;
}

void World::Ops::dismiss(Fighter& f, bool given) {
  endDash(f);
  f.act = Act::Dead, f.actTime = 0, f.health = 0;
  cure(f);
  f.vel = f.knock = {0, 0};
  f.castSlot = -1;
  emit(given ? EventKind::Tribute : EventKind::Expired, f, dirOf(f.facing)).amount = float(f.def);
}

// ---- things
bool World::spot(const Fighter& f, int slot, glm::vec2 aim, Spot& out) const {
  const Effect* e = placing(ability(f, slot));
  if (e) spot(f, scaled(*e, extent(f, slot)), aim, out), out.extent = extent(f, slot);
  return e != nullptr;
}
void World::spot(const Fighter& f, const Effect& e, glm::vec2 aim, Spot& out) const {
  const CharacterDef& d = def(f.def);
  int index = e.index;
  if (f.supply > 0 && f.material > 0) if (const int better = d.things[size_t(index)].upgrade[(f.material - 1) & 1]; better >= 0) index = better;
  const ThingDef& k = d.things[size_t(index)];
  const glm::vec2 dir = norm(aim - f.pos, dirOf(f.facing));
  out = {f.pos + dir * std::min(e.range, glm::length(aim - f.pos)), angleOf(dir) + e.angle, f.def, index};
  if (k.follows) { out.pos = f.pos; return; }
  if (k.portal) out.angle = 0;                   // all of them stand the same way, so that whoever goes through goes on the way they went
  if (k.grid > 0) {
    const float quarter = kPi / 2;
    out.angle = std::round(out.angle / quarter) * quarter;
    out.pos = glm::clamp(glm::round(out.pos / k.grid) * k.grid, -arena().half, arena().half);
    return;
  }
  if (!k.walls.empty()) out.pos = f.pos + dir * std::max(glm::distance(out.pos, f.pos), std::min(e.range, d.width() + k.radius + .15f));   // not on the builder's own toes
  out.pos = f.pos + (out.pos - f.pos) * sweepCircle(ground(), f.pos, out.pos, .05f, false).t;   // not through a wall
  out.pos = freeSpot(ground(), out.pos, std::min(k.radius, .5f));
}

void World::Ops::place(Fighter& f, const Effect& e) {
  Spot at;
  if (e.index < 0) return;
  if (e.ring > 0) return ring(f, e);
  w.spot(f, e, f.castPoint, at);         // of the cast, not of what is in hand by now
  if (e.anywhere) at.pos = anywhere(w.def(f.def).things[size_t(at.kind)].radius, &f), at.angle = random(-.5f, .5f);   // its front to the camera
  if (at.kind != e.index) f.supply = std::max(0, f.supply - 1);
  if (f.supply == 0) f.material = 0;
  put(f, at.kind, at.pos, at.angle, f.castSlot);
}

Thing* World::Ops::put(const Fighter& owner, int kind, glm::vec2 pos, float angle, int slot, int from, int def) {
  if (def < 0) def = owner.def;
  if (kind < 0 || size_t(kind) >= w.def(def).things.size()) return nullptr;
  const ThingDef& k = w.def(def).things[size_t(kind)];
  // What stands in this very place gives way, and so does the oldest one when there are too many.
  Thing* oldest = nullptr;
  int count = 0;
  for (Thing& t : w.things_) {
    if (t.gone || t.owner != owner.id || t.def != def || w.kind(t).group != k.group || (from >= 0 && t.from == from)) continue;
    if (k.grid > 0 && glm::distance(t.pos, pos) < .1f && std::abs(std::remainder(t.angle - angle, kPi)) < .1f) { t.gone = 1; continue; }
    ++count;
    if (!oldest || t.age > oldest->age) oldest = &t;
  }
  if (count >= k.limit && oldest) oldest->gone = 1;
  Thing t;
  t.id = w.newId(owner.id), t.owner = owner.id, t.team = owner.team, t.slot = slot, t.def = int16_t(def), t.kind = int16_t(kind);
  t.pos = pos, t.angle = angle, t.health = k.health, t.from = from;
  if (slot >= 0 && k.loot.empty() && !k.pickup) t.extent = w.extent(owner, slot);
  if (slot >= 0 && k.loot.empty()) t.longer = 1 + w.stats(owner).abilities;
  w.things_.push_back(t);
  Event& ev = emit(EventKind::Placed, owner, dirOf(angle), slot);
  ev.other = t.id, ev.pos = pos, ev.fx = k.id;
  return &w.things_.back();
}

void World::Ops::prompt(Fighter& f, const Effect& e) {
  Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
  ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick;
  for (Projectile& p : w.projectiles_) {        // those on their way turn off to their side and go as far again
    if (p.owner != f.id || p.def != f.def || p.effect.index != e.index || p.side == 0) continue;
    p.vel = glm::vec2(p.vel.y, -p.vel.x) * float(p.side);
    p.travelled = 0, p.side = 0, p.hitMask = 0;
  }
  if (w.def(f.def).things[size_t(e.index)].glare.exists()) {      // a switch for all of them, and for those that are still to come
    f.vivid = !f.vivid, f.turned = 0;
    for (const Thing& t : w.things_) {
      if (t.gone || t.owner != f.id || t.def != f.def || t.kind != e.index || !armed(t, w.kind(t))) continue;
      Event& on = emit(EventKind::Sprung, f, dirOf(t.angle), -1);
      on.other = t.id, on.pos = t.pos, on.fx = w.kind(t).id;
    }
    return;
  }
  for (Thing& t : w.things_)
    if (!t.gone && t.owner == f.id && t.def == f.def && t.kind == e.index && armed(t, w.kind(t)) && t.uses < w.kind(t).uses) spring(t, f.id);
}

void World::Ops::spring(Thing& t, int by) {
  ++t.uses;
  t.since = 0, t.next = 0, t.by = by;
  Event& ev = emit(EventKind::Sprung, w.fighters_[size_t(t.owner)], dirOf(t.angle), -1);
  ev.other = t.id, ev.pos = t.pos, ev.fx = w.kind(t).id;
}

void World::Ops::goOff(Thing& t, const Effect& does) {
  const Effect e = scaled(does, t.extent);
  Fighter& by = w.fighters_[size_t(t.by >= 0 ? t.by : t.owner)];
  switch (e.kind) {
    case EffectKind::AreaBurst: {
      Event ev;
      ev.kind = EventKind::Detonated, ev.fighter = t.owner, ev.slot = t.slot, ev.pos = t.pos, ev.dir = dirOf(t.angle), ev.amount = e.radius, ev.fx = e.fx;
      w.events_.push_back(std::move(ev));
      for (const Fighter& f : w.fighters_)
        if (canHit(t.team, f) && !f.up() && glm::distance(w.flesh(f, t.pos), t.pos) <= e.radius + w.def(f.def).radius && w.clearSight(t.pos, f.pos))
          hits.push_back({t.owner, f.id, t.slot, norm(f.pos - t.pos, dirOf(t.angle)), e});
      if (e.damage > 0) blast(t.pos, e.radius, blowOf(e, t.owner, t.slot), e.damage);
      break;
    }
    case EffectKind::Dash: {
      if (by.act == Act::Dead || by.stunned > 0) break;
      endDash(by);
      Memory& m = w.memory_[size_t(by.id)];
      const glm::vec2 dir = norm(glm::length(by.vel) > .5f ? by.vel : dirOf(by.facing), dirOf(by.facing));
      by.castSlot = -1, by.castTime = 0;
      by.dashing = true, by.castDir = dir;
      m.dash = e, m.dashLeft = e.duration, m.dashVel = dir * (e.range / e.duration), m.dashHits = 0, m.dashFrom = by.pos, m.dashSlot = int8_t(by.castSlot);
      by.air = e.duration;
      if (e.invulnerable) by.invulnerable = std::max(by.invulnerable, e.duration);
      emit(EventKind::DashStart, by, dir).fx = e.fx;
      break;
    }
    case EffectKind::Squares: squares(t.owner, t.team, t.slot, t.pos, e); break;
    case EffectKind::Rays: rays(t, e); break;
    default: aid(by, e, t.def, t.rarity); break;
  }
}

// Whether somebody has a reason to pick this up.
bool World::Ops::useful(const Thing& t, const Fighter& f) const {
  if (f.brain == Brain::Creature || f.brain == Brain::Dummy) return false;
  for (const Effect& e : w.kind(t).effects) {
    if (e.kind == EffectKind::Aid && e.index >= 0 && f.def == t.def) {
      const int slot = e.index / kCarried, pick = e.index % kCarried, have = f.bag[slot][pick];
      if (slot == Slot::Attack ? have < std::max(int(Common), int(t.rarity)) : have < w.def(f.def).ability(slot, pick).found) return true;
      continue;
    }
    if (e.heal > 0 && f.health < w.most(f) * e.healUpTo - 1) return true;
    if (e.shield > 0 || e.loads > 0) return true;
    if (e.supply > 0 && f.def == t.def && (e.material > f.material || (e.material == f.material && f.supply < e.supply))) return true;
  }
  return false;
}

// One of them, by weight.
int World::Ops::roll(const float* weights, int count) {
  float all = 0;
  for (int i = 0; i < count; ++i) all += weights[i];
  float at = random() * all;
  for (int i = 0; i < count; ++i) if ((at -= weights[i]) < 0 && weights[i] > 0) return i;
  for (int i = count - 1; i > 0; --i) if (weights[i] > 0) return i;
  return 0;
}

// Somewhere that can be walked to, not on top of anybody and not next to another chest. On a large arena not too far from who it is for, if it is for anybody.
constexpr float kWalk = 34;
glm::vec2 World::Ops::anywhere(float radius, const Fighter* near) {
  const std::vector<glm::vec2>& open = w.fixed_->open;
  if (open.empty()) return freeSpot(w.ground(), {0, 0}, radius);
  glm::vec2 best = open.front();
  float most = -1e9f;
  for (int i = 0; i < 16; ++i) {
    const glm::vec2 p = open[std::min(open.size() - 1, size_t(random() * float(open.size())))];
    float room = 1;                                          // of what it should keep away from others; 1 = all of it
    for (const Thing& t : w.things_) if (!t.gone && !w.kind(t).loot.empty()) room = std::min(room, glm::distance(t.pos, p) / 5.f);
    for (const Fighter& f : w.fighters_) if (f.act != Act::Dead) room = std::min(room, glm::distance(f.pos, p) / 3.f);
    if (near && glm::distance(p, near->pos) > kWalk) room = std::min(room, 0.f) - .5f;
    if (overlaps(w.ground(), p, radius, true)) room = -2;
    if (room > most) most = room, best = p;
    if (room >= 1) break;
  }
  return freeSpot(w.ground(), best, radius);
}

// Two players of such a character share the chests: the first of them brings them along.
void World::Ops::stock() {
  Fighter* f = nullptr;
  for (Fighter& each : w.fighters_) if (!f && w.def(each.self).finds.exists() && (each.brain == Brain::Human || each.brain == Brain::Bot)) f = &each;
  if (!f || w.phase_ == Phase::RoundOver || f->def != f->self) return;
  Memory& m = w.memory_[size_t(f->id)];
  const FindsDef& d = w.def(f->def).finds;
  std::vector<const Fighter*> all;               // whoever they are for
  for (const Fighter& each : w.fighters_) if (w.def(each.self).finds.exists() && each.act != Act::Dead && (each.brain == Brain::Human || each.brain == Brain::Bot)) all.push_back(&each);
  if (all.empty()) all.push_back(f);
  int closed = 0, everywhere = 0;                // those that were left far behind don't keep others from coming
  for (const Thing& t : w.things_) {
    if (t.owner != f->id || t.slot >= 0 || w.kind(t).loot.empty() || t.uses > 0) continue;
    ++everywhere;
    closed += std::any_of(all.begin(), all.end(), [&](const Fighter* o) { return glm::distance(o->pos, t.pos) < kWalk + 8; });
  }
  int placed = 0;
  const auto one = [&](bool far = false) {
    std::vector<float> weights;
    for (const FindsDef::Chest& c : d.chests) weights.push_back(c.weight);
    const int kind = d.chests[size_t(roll(weights.data(), int(weights.size())))].index;
    if (kind < 0) return;
    const glm::vec2 at = anywhere(w.def(f->def).things[size_t(kind)].radius, far ? nullptr : all[size_t(everywhere + placed) % all.size()]);
    put(*f, kind, at, random(-.5f, .5f), -1), ++placed;
  };
  if (!m.stocked) {
    m.stocked = true, m.chest = d.every;
    for (int i = 0; i < d.start; ++i) one();
    constexpr float kMore = 1500;                // square metres for each one that is worth a long way
    for (int i = 1; i < int(w.arena().half.x * w.arena().half.y * 4 / kMore) && i < d.most * 2; ++i) one(true);
  } else if (w.phase_ == Phase::Fighting && closed < d.most && everywhere < 3 * d.most && (m.chest -= kStep) <= 0) {
    m.chest = d.every;
    one();
  }
}

glm::vec2 World::Ops::nearest(const Thing& t, glm::vec2 p) const {
  const ThingDef& k = w.kind(t);
  glm::vec2 best = t.pos + norm(p - t.pos, {0, 1}) * std::min(k.radius, glm::distance(p, t.pos));
  if (k.walls.empty()) return best;
  float least = 1e9f;
  for (const Wall& each : k.walls) {
    const Wall at = placed(each, t.pos, t.angle);
    glm::vec2 n;
    const float depth = penetration(at, p, 0, n);
    if (-depth < least) least = -depth, best = depth < 0 ? p + n * depth : p;
  }
  return best;
}

bool World::Ops::strike(Thing& t, const Fighter& by, float damage, glm::vec2 at, glm::vec2 dir) {
  const ThingDef& k = w.kind(t);
  if (k.health <= 0 || t.gone || t.team == by.team || damage <= 0 || w.phase_ != Phase::Fighting) return false;
  const TrickDef* trick = nullptr;
  if (t.def == w.shop().relics) for (const ItemDef& d : w.shop().items) if (d.trick.kind == Trick::Doll && d.trick.thing == t.kind) trick = &d.trick;
  if (trick) {                                   // nothing breaks a doll; somebody else feels it
    Effect pain = trick->does;
    pain.damage = damage * trick->amount;
    hits.push_back({by.id, t.owner, -1, dir, std::move(pain)});
    t.since = 0;
  } else
  t.health -= damage;
  Event& ev = emit(EventKind::Struck, by, dir);
  ev.fighter = t.owner, ev.other = t.id, ev.pos = at, ev.amount = damage, ev.fx = k.id;
  if (t.health <= 0) t.gone = 2, t.taker = by.id;
  return true;
}

// Sends an opponent's shot back to where it came from.
void World::Ops::mirror(Projectile& p) {
  if (p.home || p.effect.heavy) return;
  for (Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (k.mirror <= 0 || t.gone || t.team == p.team || !armed(t, k)) continue;
    const float d = glm::distance(p.pos, t.pos);
    if (t.uses < k.uses && d < k.trigger * t.extent.size && glm::dot(t.pos - p.pos, p.vel) > 0) spring(t, t.owner);
    if (t.uses <= 0 || t.since > k.mirror || d > k.area * t.extent.size) continue;
    if (p.effect.wielded) return returning(p);   // nobody keeps the weapon of somebody else
    const Fighter& shooter = w.fighters_[size_t(p.owner)];
    spend(p);
    p.vel = norm(shooter.pos - p.pos, -p.vel) * glm::length(p.vel);
    p.owner = t.owner, p.team = t.team, p.slot = t.slot, p.travelled = 0, p.hitMask = 0;
    Event& ev = emit(EventKind::Reflected, w.fighters_[size_t(t.owner)], norm(p.vel, {0, 1}));
    ev.other = t.id, ev.pos = p.pos, ev.fx = k.id;
    return;
  }
}

void World::Ops::live(Thing& t, std::vector<Thing>& fresh) {
  const ThingDef& k = w.kind(t);
  const Fighter& owner = w.fighters_[size_t(t.owner)];
  if (t.gone) return;
  const bool before = armed(t, k), fighting = w.phase_ == Phase::Fighting;
  t.age += kStep;
  t.since += kStep;
  if (k.follows) {
    if (owner.act == Act::Dead) { t.gone = 1; return; }
    t.pos = owner.pos;
  }
  if (!armed(t, k)) return;
  if (!before && !k.walls.empty()) solid = true;
  if (k.orders.exists()) {
    if (!before) spring(t, t.owner), t.rest = k.orders.cooldown * .5f;
    ride(t);
  }
  while (size_t(t.loot) < k.loot.size() && (k.trigger > 0 ? t.uses > 0 && t.since >= k.loot[size_t(t.loot)].at : t.age - k.arm >= k.loot[size_t(t.loot)].at)) {
    const std::vector<int>& any = k.loot[size_t(t.loot)].index;
    // A fan towards whoever opened it, or in front of the lid.
    const glm::vec2 to = t.by >= 0 ? w.fighters_[size_t(t.by)].pos - t.pos : glm::vec2(0);
    const float a = (glm::length(to) > .1f ? angleOf(to) : t.angle + kPi) + float((t.loot + 1) / 2) * (t.loot & 1 ? .62f : -.62f);    // the first one straight ahead
    Thing one;
    one.id = w.newId(t.owner), one.owner = t.owner, one.team = t.team, one.slot = t.slot, one.def = t.def, one.from = t.id;
    one.kind = int16_t(any[any.size() < 2 ? 0 : std::min(any.size() - 1, size_t(random() * float(any.size())))]);
    for (const Effect& e : w.kind(one).effects) if (e.kind == EffectKind::Aid && e.index >= 0 && e.index / kCarried == Slot::Attack) one.rarity = uint8_t(1 + roll(k.odds, kRarities));
    const glm::vec2 way = dirOf(a) * (1.3f + .3f * float(t.loot & 1));
    one.pos = freeSpot(w.ground(), t.pos + way * sweepCircle(w.ground(), t.pos, t.pos + way, .05f, false).t, .35f);
    one.health = w.kind(one).health;
    fresh.push_back(one);
    ++t.loot;
  }
  while (t.uses > 0 && size_t(t.next) < k.effects.size() && k.effects[size_t(t.next)].at <= t.since + kEps) goOff(t, k.effects[size_t(t.next++)]);
  const bool idle = t.uses == 0 || (size_t(t.next) >= k.effects.size() && t.since >= k.rearm);
  if (fighting && idle && t.uses < k.uses) {
    int by = -1;
    float closest = k.trigger * t.extent.size;
    if (k.trigger > 0)
      for (const Fighter& f : w.fighters_) {
        if (f.act == Act::Dead || f.entering > 0 || f.aloft() || f.slip > 0 || (!k.anyone && (f.team == t.team) != k.own) || (k.pickup && !useful(t, f)) || (!k.loot.empty() && !w.opens(f, t))) continue;
        if (f.team == t.team && f.brain == Brain::Creature && !f.fly) continue;
        if (f.team != t.team && (f.invulnerable > 0 || f.air > 0)) continue;             // rolled or jumped over
        if (const float d = glm::distance(f.pos, t.pos) - w.def(f.def).radius * .5f; d < closest && w.clearSight(t.pos, f.pos)) by = f.id, closest = d;
      }
    if (by < 0 && k.fuse > 0 && t.age - k.arm >= k.fuse) by = t.owner;
    if (by >= 0) {
      spring(t, by);
      while (size_t(t.next) < k.effects.size() && k.effects[size_t(t.next)].at <= 0) goOff(t, k.effects[size_t(t.next++)]);
      if (k.pickup) { t.gone = 3, t.taker = by; return; }
    }
  }
  if (t.def == w.shop().relics && fighting) relic(t);
  t.tick -= kStep;
  const bool tick = t.tick < kEps;
  if (tick) t.tick += kTick;
  if (fighting)
    for (Fighter& f : w.fighters_) {
      if (f.act == Act::Dead) continue;
      const bool mine = f.team == t.team, in = vor::inside(t, k, f.pos, mine ? 0.f : w.def(f.def).radius * .5f);
      if (mine && in) {
        f.ground = std::max(f.ground, k.haste), f.power = std::max(f.power, k.boost), f.quick = std::max(f.quick, k.quick);
        f.cover |= k.hides;
      }
      if (!mine && in && k.pull > 0 && !f.up() && !f.dashing && canHit(t.team, f) && !w.def(f.def).summon.boss && w.clearSight(t.pos, f.pos)) {   // the closer, the stronger
        const glm::vec2 way = t.pos - f.pos;
        const float far = glm::length(way);
        if (far > .25f) slide(w.ground(), f.pos, way * (std::min(far, k.pull * (1.25f - .5f * std::min(1.f, far / (k.area * t.extent.size))) * kStep) / far), w.def(f.def).width());
      }
      if (!mine && in && !f.up() && canHit(t.team, f)) {
        f.mud = std::max(f.mud, k.slow);
        if (tick && k.damage > 0) {
          Effect e;
          e.damage = k.damage * kTick, e.fx = k.id, e.type = k.type;
          hits.push_back({t.owner, f.id, t.slot, norm(f.pos - t.pos, {0, 1}), std::move(e), false, false, true});
        }
      }
      if (!mine && k.sight > 0 && glm::distance(f.pos, t.pos) < k.sight * t.extent.size && (k.piercing || w.clearSight(t.pos, f.pos))) f.shown = std::max(f.shown, kReveal);
    }
  const float rest = std::max({k.effects.empty() ? 0.f : k.effects.back().at, k.loot.empty() ? 0.f : k.loot.back().at, k.mirror, k.lingers});
  const bool done = t.uses >= k.uses && (k.trigger > 0 || k.fuse > 0) && size_t(t.next) >= k.effects.size() && t.since > rest;
  if (done || (t.age >= k.life * t.longer && t.since > rest && t.ride <= 0)) {
    t.gone = 1;
  }
}

void World::Ops::things() {
  for (Fighter& f : w.fighters_) f.ground = f.power = f.quick = f.mud = 0, f.cover = false;
  stock();
  crates();
  if (w.things_.empty() && w.built_.empty() && w.crates_.empty()) return;
  std::vector<Thing> fresh;
  for (Thing& t : w.things_) if (!w.halted(t.pos, t.team)) live(t, fresh);
  for (const Thing& t : w.things_) {
    if (!t.gone) continue;
    Event& ev = emit(EventKind::Gone, w.fighters_[size_t(t.owner)], dirOf(t.angle), t.taker);
    ev.other = t.id, ev.pos = t.pos, ev.amount = float(t.gone), ev.fx = w.kind(t).id;
  }
  std::erase_if(w.things_, [](const Thing& t) { return t.gone != 0; });
  for (const Thing& t : fresh) {
    Event& ev = emit(EventKind::Placed, w.fighters_[size_t(t.owner)], dirOf(t.angle), t.slot);
    ev.other = t.id, ev.pos = t.pos, ev.fx = w.kind(t).id;
    w.things_.push_back(t);
  }
  w.rebuild();
  if (solid)                                     // nobody is left standing inside a wall that was finished just now
    for (Fighter& f : w.fighters_)
      if (const float width = w.def(f.def).width(); f.act != Act::Dead && !w.def(f.def).summon.flies && !w.def(f.def).wings && overlaps(w.ground(), f.pos, width - .02f, true)) f.pos = freeSpot(w.ground(), f.pos, width);
}

// The walls that stand now. A function of the things alone, so it needn't be saved.
void World::rebuild() {
  built_.clear();
  builtBy_.clear();
  for (const Thing& t : things_) {
    const ThingDef& k = kind(t);
    if (t.gone || !armed(t, k)) continue;
    for (const Wall& each : k.walls) built_.push_back(placed(each, t.pos, t.angle)), builtBy_.push_back(t.id);
  }
  for (const Crate& c : crates_) {
    if (c.gone) continue;
    Wall box;
    box.center = c.pos, box.half = glm::vec2(Crate::kRadius), box.circle = box.low = true, box.height = Crate::kHeight;
    built_.push_back(box), builtBy_.push_back(~c.id);
  }
}
}  // namespace vor
