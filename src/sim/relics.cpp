#include "ops.h"
#include <algorithm>
#include <cmath>
// What fused items do. Some of them put a thing into the world: those are the things of the hidden character "relics", and ShopDef::relics is its index.
namespace vor {
namespace { constexpr float kEps = 1e-4f; }

bool World::lasts(const Fighter& f, Trick kind) const {
  if (f.owner < 0) for (int i = 0; i < kItems; ++i) if (f.itemTime[i] > 0) if (const ItemDef* d = item(f, i); d && d->trick.kind == kind) return true;
  return false;
}
const Thing* World::relic(const Fighter& f, int place) const {
  const ItemDef* d = item(f, place);
  if (!d || d->trick.thing < 0) return nullptr;
  for (const Thing& t : things_) if (!t.gone && t.def == shop().relics && t.kind == d->trick.thing && (d->trick.kind == Trick::Doll ? t.by : t.owner) == f.id) return &t;
  return nullptr;
}

void World::Ops::begin(Fighter& f, int place, int other) {
  const TrickDef& t = w.item(f, place)->trick;
  if (other < 0) return;
  const Fighter& o = w.fighters_[size_t(other)];
  if (t.kind == Trick::Bell) f.itemMate[place] = other + 1, f.itemTime[place] = t.time, f.itemTally[place] = 0;
  if ((t.kind == Trick::Storm || t.kind == Trick::Eclipse) && t.thing >= 0) put(f, t.thing, o.pos, 0, -1, -1, w.shop().relics);
}

void World::Ops::lands(Fighter& by, Fighter& victim, float did, bool weapon, bool strikes, glm::vec2 dir, std::vector<PendingHit>& more) {
  if (did <= 0 || victim.team == by.team) return;
  const auto iced = [&](const Status& s, int frozen) { return s.kind == frozen; };
  for (int i = 0; i < kItems; ++i) {
    const ItemDef* d = w.item(by, i);
    if (!d) continue;
    const TrickDef& t = d->trick;
    if (t.kind == Trick::Bell && by.itemTime[i] > 0 && by.itemMate[i] == victim.id + 1) by.itemTally[i] += did;
    if (t.kind == Trick::Ghost && by.itemTime[i] > 0 && !victim.monster()) by.itemTally[i] += did;
    if (t.kind == Trick::Storm && weapon)
      if (Thing* cloud = made(by, i); cloud && cloud->since > .15f) {      // all pellets of a shot count once
        cloud->since = 0, cloud->extent.size = std::min(t.most, cloud->extent.size + t.amount);
        cloud->age = std::max(std::min(cloud->age, w.kind(*cloud).arm + kStep), cloud->age - 1.5f);
      }
    if (t.kind == Trick::Eclipse && strikes)
      for (const Apply& a : t.apply) {
        const int frozen = a.index >= 0 ? w.lasting(a.index).fullIndex : -1;
        if (frozen < 0 || std::none_of(victim.lasting.begin(), victim.lasting.end(), [&](const Status& s) { return iced(s, frozen); })) continue;
        std::erase_if(victim.lasting, [&](const Status& s) { return iced(s, frozen); });
        sum(victim);
        more.push_back({by.id, victim.id, -1, dir, t.does});
      }
  }
}

// It stands where its owner has dashed away, and has the same weapon.
void World::Ops::mimic(Fighter& f, const Effect& e) {
  const int place = trick(f, Trick::Twin);
  Thing* copy = place < 0 ? nullptr : made(f, place);
  if (!copy || e.damage <= 0 || e.wielded || e.trade || (e.kind != EffectKind::MeleeCone && e.kind != EffectKind::Projectile && e.kind != EffectKind::AreaBurst && e.kind != EffectKind::Lob)) return;
  const TrickDef& t = w.item(f, place)->trick;
  glm::vec2 aim = f.itemSpot[place];
  if (e.kind == EffectKind::MeleeCone || e.kind == EffectKind::AreaBurst) {      // there is no use in beating the air
    const Fighter* o = nullptr;
    for (const Fighter& each : w.fighters_)
      if (canHit(f.team, each) && !each.up() && glm::distance(each.pos, copy->pos) <= t.range && w.clearSight(copy->pos, each.pos) && (!o || glm::distance(each.pos, aim) < glm::distance(o->pos, aim))) o = &each;
    if (!o) return;
    aim = o->pos;
    const float close = w.def(f.def).radius + w.def(o->def).radius + .35f;
    if (glm::distance(copy->pos, o->pos) > close) copy->pos = freeSpot(w.ground(), o->pos + norm(copy->pos - o->pos, {0, 1}) * close, w.def(f.def).width());
  }
  copy->angle = angleOf(norm(aim - copy->pos, dirOf(copy->angle)));
  Again a{f.id, f.items[place] - 1, .05f, copy->pos, aim, e};
  Effect& x = a.effect;
  x.damage *= t.amount, x.knockback *= t.amount, x.bleed *= t.amount;
  x.stun = x.heal = x.shield = x.haste = x.boost = x.purge = x.hear = 0, x.light = x.cards = x.supply = 0;
  std::erase_if(x.apply, [](const Apply& one) { return one.self; });
  w.late_.push_back(std::move(a));
}

bool World::Ops::ashore(Fighter& f, int place) {
  const TrickDef& t = w.item(f, place)->trick;
  f.itemTime[place] = 0;
  const glm::vec2 half = w.arena().half - w.def(f.def).radius;
  f.pos = freeSpot(w.ground(), glm::clamp(f.pos, -half, half), w.def(f.def).width()), f.vel = f.knock = {0, 0};
  f.invulnerable = std::max(f.invulnerable, .25f);
  Event& e = emit(EventKind::ItemSprung, f, dirOf(f.facing));
  e.item = f.items[place] - 1, e.fx = w.item(f, place)->id, e.pick = 1;
  for (const Fighter& o : w.fighters_) if (o.id < 64 && (f.trod >> unsigned(o.id) & 1) && canHit(f.team, o)) hits.push_back({f.id, o.id, -1, norm(o.pos - f.pos, {0, 1}), t.does});
  f.trod = 0;
  return true;
}

float World::Ops::die(Fighter& f, int slot, int pick) {
  const int i = trick(f, Trick::Dice);
  if (i < 0) return 0;
  const ItemDef& d = *w.item(f, i);
  const int face = 1 + std::min(5, int(random() * 6));
  f.itemTally[i] = float(face * 10 + slot);              // twice() asks for a six
  Event& e = emit(EventKind::ItemSprung, f, f.castDir);
  e.item = f.items[i] - 1, e.fx = d.id, e.pick = face;
  const AbilityDef& a = w.def(f.def).ability(slot, pick);
  if (face == 1) f.cooldown[slot] *= 1 + d.trick.amount;
  else if (face == 6) {
    if (a.charges > 1) f.stock[slot] = std::min(float(w.charges(f, slot)), f.stock[slot] + 1);
    else f.cooldown[slot] = std::min(f.cooldown[slot], .4f);
    if (pick < kCarried) f.rack[slot][pick] = std::min(f.rack[slot][pick], .4f);
  } else aid(f, d.power.effects[face == 4 ? 1 : face == 5 ? 2 : 0]);
  return f.cooldown[slot];
}

void World::Ops::relic(Thing& t) {
  const ThingDef& k = w.kind(t);
  const TrickDef* trick = nullptr;
  for (const ItemDef& d : w.shop().items) if (d.trick.thing == t.kind) trick = &d.trick;
  if (!trick) return;
  const Fighter& owner = w.fighters_[size_t(t.owner)];
  const auto pulse = [&] { Event& e = emit(EventKind::Sprung, owner, dirOf(t.angle)); e.other = t.id, e.pos = t.pos, e.fx = k.id; };
  const auto under = [&](const Fighter& o, float reach) { return canHit(t.team, o) && !o.up() && glm::distance(w.flesh(o, t.pos), t.pos) <= reach + w.def(o.def).radius; };
  switch (trick->kind) {
    case Trick::Storm: {
      constexpr float kDrift = 3.8f;
      const Fighter* to = nullptr;
      for (const Fighter& o : w.fighters_) if (o.team != t.team && !o.wild() && o.act != Act::Dead && !w.walks(o) && glm::distance(o.pos, t.pos) < (to ? glm::distance(to->pos, t.pos) : trick->range)) to = &o;
      if (to) { const glm::vec2 way = to->pos - t.pos; const float far = glm::length(way); if (far > .05f) t.pos += way * (std::min(far, kDrift * kStep) / far); }
      t.rest = std::max(0.f, t.rest - kStep);
      const float reach = trick->does.radius * t.extent.size;
      if (t.rest > kEps || std::none_of(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& o) { return under(o, reach); })) break;
      t.rest = trick->every;
      pulse();
      for (const Fighter& o : w.fighters_) if (under(o, reach)) hits.push_back({t.owner, o.id, -1, norm(o.pos - t.pos, {0, 1}), trick->does});
      break;
    }
    case Trick::Twin: if (owner.act == Act::Dead) t.gone = 1; break;
    case Trick::Doll: if (owner.act == Act::Dead) t.gone = 1; break;
    case Trick::Eclipse:
      if ((t.rest -= kStep) > kEps) break;
      t.rest = trick->every;
      for (Fighter& o : w.fighters_) if (under(o, k.area)) for (const Apply& a : trick->apply) inflict(o, a, t.owner, -1, DamageType::Magical);
      break;
    case Trick::Tree: {
      for (Fighter& f : w.fighters_)
        if (f.team == t.team && f.act != Act::Dead && f.health > 0 && f.brain != Brain::Creature && !w.ghostly(f) && glm::distance(f.pos, t.pos) <= trick->range) f.health = std::max(f.health, std::min(w.most(f), f.health + trick->amount * kStep));
      if ((t.rest -= kStep) > kEps) break;
      const Fighter* to = nullptr;
      for (const Fighter& o : w.fighters_) if (under(o, trick->range) && w.clearSight(t.pos, o.pos) && (!to || glm::distance(o.pos, t.pos) < glm::distance(to->pos, t.pos))) to = &o;
      if (!to) break;
      t.rest = trick->every, t.taker = -1, t.angle = angleOf(norm(to->pos - t.pos, {0, 1}));
      pulse();
      hits.push_back({t.owner, to->id, -1, norm(t.pos - to->pos, {0, 1}), trick->does});
      break;
    }
    default: break;
  }
}
}  // namespace vor
