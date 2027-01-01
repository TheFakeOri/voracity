#include "ability_info.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
namespace vor {
namespace {
std::string plain(float v) { char t[24]; std::snprintf(t, sizeof t, "%g", double(std::round(v * 100) / 100)); return t; }
std::string percent(float v) { char t[24]; std::snprintf(t, sizeof t, "%d%%", int(std::lround(v * 100))); return t; }
std::string metres(float v) { return amountText(v) + " m"; }
std::string seconds(float v) { return plain(v) + " s"; }

std::string lower(std::string s) { if (!s.empty()) s[0] = char(std::tolower(static_cast<unsigned char>(s[0]))); return s; }

struct Teller {
  const std::vector<CharacterDef>& defs;
  const std::vector<LastingDef>& kinds;
  int def;
  const World* w;
  const Fighter* f;
  AbilityInfo out{};
  std::string before{};                          // goes in front of every `how`: "Second press: "
  const CharacterDef* by;                        // who deals it: the character, or a creature it calls
  bool creature = false, brisk = false;          // brisk: only its damage, no notes
  Stats has{};
  Extent extent{};                               // of the ability that is told about

  Teller(const std::vector<CharacterDef>& d, const std::vector<LastingDef>& k, int which, const World* world, const Fighter* fighter)
    : defs(d), kinds(k), def(which), w(world), f(world ? fighter : nullptr), by(&d[size_t(which)]) { if (f) has = w->stats(*f); }

  // The same factors as in World::Ops::applyHits, without those that depend on who is hit.
  float factor(DamageType type) const {
    float all = 1 + by->bonus[size_t(type)] + has.damage[size_t(type)];
    if (f && !creature) all += f->boost + f->power;
    return all;
  }
  void damage(DamageType type, float base, float strength, const std::string& how, bool perSecond = false) {
    if (base > 0) out.lines.push_back({AbilityInfo::Gives::Damage, type, base * strength * factor(type), base * (1 + by->bonus[size_t(type)]), perSecond, before + how});
  }
  void note(const std::string& text) { if (!creature && !brisk && std::find(out.notes.begin(), out.notes.end(), before + text) == out.notes.end()) out.notes.push_back(before + text); }

  // A lasting effect on somebody. Its bites count like any other damage of its type, but how rare the weapon is makes no difference to them.
  void lasting(int kind, int stacks, float time, float power, float chance, bool self, DamageType type) {
    if (kind < 0 || size_t(kind) >= kinds.size()) return;
    const LastingDef& k = kinds[size_t(kind)];
    const float usual = time > 0 ? time : k.time, lasts = usual * (1 + has.effects), n = float(std::min(stacks, k.most));
    if (f && !self && chance < 1) for (const Fighter& c : w->fighters()) if (c.owner == f->id && c.act != Act::Dead) chance += w->def(c.def).summon.cuts;
    const std::string maybe = chance < 1 ? percent(chance) + " chance: " : "";
    if (k.damage > 0) {
      const auto all = [&](float t) { return k.damage * power * n * std::floor(t / World::kLastingTick + 1e-3f) * World::kLastingTick; };
      std::string how = maybe + k.name + " for " + seconds(lasts) + ", " + plain(k.damage * power * factor(type)) + " a second";
      if (k.most > 1) how += k.limited() ? " for each of up to " + std::to_string(k.most) + " stacks" : " for each stack";
      out.lines.push_back({AbilityInfo::Gives::Damage, type, all(lasts) * factor(type), all(usual) * (1 + by->bonus[size_t(type)]), false, before + how});
    }
    const float strong = power * n;
    const auto tell = [&](const std::string& what) { note(maybe + what + " for " + seconds(lasts)); };
    if (k.stun) tell("Stuns");
    if (k.skip > 0) note("Whoever has " + std::to_string(k.most) + " " + lower(k.name) + " is gone for " + seconds(k.skip) + " and loses all of them. No time passes for them meanwhile");
    if (k.root) tell("Holds them in place");
    if (k.anchor) tell("Keeps them from using anything that moves them");
    if (k.blind) tell("Blinds");
    if (k.slow > 0) tell("Slows by " + percent(std::min(.95f, k.slow * strong)));
    if (k.haste > 0) tell("You run " + percent(k.haste * strong) + " faster");
    if (k.boost > 0) tell("You deal " + percent(k.boost * strong) + " more damage");
    if (k.frail > 0) note(maybe + k.name + ": " + percent(k.frail * power) + " more damage taken" + (!k.limited() ? " for each stack" : k.most > 1 ? ", up to " + std::to_string(k.most) + " times" : "") + ", for " + seconds(lasts));
    if (kind == Lit) note(std::to_string(stacks) + (stacks > 1 ? " stacks" : " stack") + " of light. Each lets in " + plain(k.weak[size_t(DamageType::Magical)] * 100) + "% more magical damage, and " + std::to_string(k.most) + " of them stun");
  }
  // Everything an effect does besides its damage.
  void rest(const Effect& e, bool own) {
    if (e.stun > 0) lasting(Stun, 1, e.stun, 1, 1, false, e.type);
    if (e.slow > 0) lasting(Slow, 1, e.slowTime, e.slow, 1, false, e.type);
    if (e.bleed > 0) lasting(Bleed, 1, e.bleedTime, e.bleed, 1, false, e.type);
    if (e.light > 0) lasting(Lit, e.light, 0, 1, 1, false, e.type);
    for (const Apply& a : e.apply) lasting(a.index, a.stacks, a.time, a.power, a.chance, a.self || (e.kind == EffectKind::Aid && own), e.type);
    if (e.blind > 0) note("Blinds for up to " + seconds(e.blind * (1 + has.effects)) + ", less from far off or looking away");
    if (e.heal > 0) out.lines.push_back({AbilityInfo::Gives::Health, e.type, e.heal * (1 + has.mend), e.heal, false, before + (creature ? "for you and for itself" : "for you")});
    if (e.shield > 0) out.lines.push_back({AbilityInfo::Gives::Shield, e.type, e.shield, e.shield, false, before + (e.pack ? "for you and your creatures" : creature ? "for you and for itself" : "for you") + ", for " + seconds(e.shieldTime * (creature ? 1 : 1 + has.abilities))});
    if (e.haste > 0) lasting(Haste, 1, e.hasteTime, e.haste, 1, true, e.type);
    if (e.boost > 0) lasting(Boost, 1, e.boostTime, e.boost, 1, true, e.type);
    if (e.hear > 0) note("You hear everybody through walls for " + seconds(e.hear * (1 + has.abilities)));
    if (e.head > 1) note(percent(e.head - 1) + " more damage in the head");
    if (e.loads > 0) note(e.loads > 1 ? "Loads all your guns" : "Loads the gun in your hands");
    if (e.bore > 0) note("For " + seconds(e.bore * (1 + has.abilities)) + " your bullets go through walls, and keep " + percent(e.boreLeft) + " of their damage behind them");
    if (e.cleanse) note("Takes everything bad off you");
    if (e.guard > 0 && e.guard < 1) note("A shot that meets the blade within " + seconds(e.guard) + " of the blow is sent back");
    if (e.guard >= 1) note("Sends shots back from every side for " + seconds(e.guard));
    if (e.answer > 0) {
      note("For " + seconds(e.answer) + " the first blow or shot does nothing to you, and you strike back at once");
      const CharacterDef& d = defs[size_t(def)];
      const std::string was = before;
      for (const std::vector<AbilityDef>& more : d.more) for (const AbilityDef& a : more) if (a.from == AbilityDef::From::Answer) before = was + "Striking back: ", effects(a.effects, 1, false);
      before = was;
    }
    if (e.blade == 1) note("Puts the sword away. While it is, you run " + percent(defs[size_t(def)].sheath.speed) + " faster and your next attack is a long, strong one");
    if (e.carry) note("Whoever you hit is carried along. Against a wall or a boulder: " + amountText(e.slam * factor(e.type)) + " more damage and a stun of " + seconds(e.slamStun * (1 + has.effects)));
    if (e.through) note("Goes through walls and everything else in its way");
    if (e.gather > 0) note("Everybody within " + metres(e.gather) + " of where it lands is moved there, you and your friends too");
    if (e.trade) note("You and whoever it hits change places, friend or enemy");
    if (e.warped > 0) note(percent(e.warped) + " more damage once it has gone through a portal");
    if (e.bats) note("Knocks your boulders away, towards the pointer");
    if (e.purge > 0) note("Wipes away " + percent(std::min(1.f, e.purge)) + " of the damage that has yet to arrive");
    if (e.cards > 0) note("Draws " + std::to_string(e.cards) + (e.cards > 1 ? " cards" : " card"));
    if (e.tempo > 0) note("Your pieces are ready " + seconds(e.tempo) + " sooner");
    if (e.wounded > 0) note(percent(e.wounded) + " more damage to anybody who is bleeding");
    if (e.execute > 0) {
      std::string text = "Kills whoever is left with " + percent(e.execute) + " of their health or less";
      if (e.mate > 0) for (const Apply& a : e.apply) if (a.index >= 0 && size_t(a.index) < kinds.size() && kinds[size_t(a.index)].frail > 0) text += ", and " + percent(e.mate) + " more for each stack of \"" + kinds[size_t(a.index)].name + "\"";
      note(text);
    }
    if (e.invulnerable && e.kind == EffectKind::Dash) note("Nothing can hit you on the way");
  }
  static bool alike(const Effect& a, const Effect& b) { return a.kind == b.kind && a.damage == b.damage && a.type == b.type && a.count == b.count && a.radius == b.radius && a.splash == b.splash; }

  void effects(const std::vector<Effect>& list, float strength, bool weapon) {
    for (size_t i = 0; i < list.size(); ++i) {
      const Effect e = scaled(list[i], extent);
      if (e.kind == EffectKind::Reap) { reap(e); continue; }
      size_t same = 1;
      while (i + same < list.size() && alike(list[i], list[i + same])) ++same;
      const int shots = int(same) * (e.kind == EffectKind::Projectile ? e.count : 1);
      const bool wide = e.kind == EffectKind::Projectile && shots > 1 && e.pierce && (e.apart > 0 || e.fan > 2);      // a wall or a ring of them: nobody can be hit by all
      const int times = wide ? 1 : shots;
      if (e.damage > 0 && (e.kind != EffectKind::Dash || e.hitOnPass)) {
        std::string how;
        const std::string each = std::to_string(times) + (e.kind == EffectKind::Projectile ? " shots" : " hits") + " of " + amountText(e.damage * strength * factor(e.type)) + ", if all of them land";
        switch (e.kind) {
          case EffectKind::MeleeCone: how = times > 1 ? each : creature ? "to every enemy in front of it" : "to every enemy in front of you"; break;
          case EffectKind::Projectile:
            how = times > 1 ? each : wide ? "for each of the " + std::to_string(shots) + " shots " + (e.apart > 0 ? "side by side" : "to all sides") : e.wielded ? "to every enemy in its way, each time it comes by" : e.pierce ? "to every enemy in its way" : "to whoever it hits";
            if (e.splash > 0) how = times > 1 ? each + ", " + metres(e.splash) + " around each" : "to every enemy within " + metres(e.splash) + " of where it lands";
            break;
          case EffectKind::Dash: how = "to every enemy you pass"; break;
          case EffectKind::Recall: how = "to every enemy on its way back to you"; break;
          case EffectKind::Swing: case EffectKind::Hurl: how = "to every enemy it hits at full speed"; break;
          case EffectKind::Moor: how = "to every enemy within " + metres(e.radius) + " of where it goes in"; break;
          case EffectKind::Beam: how = "to the first enemy in its way, for " + seconds(e.duration); break;
          case EffectKind::Rays: how = times > 1 ? each : "to every enemy the rays touch"; break;
          case EffectKind::Touch: how = "to whoever touches your body"; break;
          case EffectKind::Storm: how = "every " + seconds(World::kScour) + " to enemies it presses against something"; break;
          case EffectKind::Detonate: how = "to every enemy within " + metres(e.radius) + " of your rocket"; break;
          case EffectKind::Squares: how = e.once ? "to every enemy on the squares" : "for each square somebody steps on"; break;
          default: how = "to every enemy within " + metres(e.radius); break;
        }
        damage(e.type, e.damage * float(times), strength * (e.kind == EffectKind::Touch && w && f && f->def == def ? w->touch(*f) : 1.f), how, e.kind == EffectKind::Beam);
        if (e.echo > 0) damage(e.type, e.damage, strength, "again from your shadow, which follows " + seconds(e.echo) + " later");
      }
      if (e.drop.exists()) note("Full damage up to " + metres(e.drop.from) + ", then less and less: " + percent(e.drop.least) + " from " + metres(e.drop.to) + " on");
      if (e.returns) note("Turns back at the end of its way or at a wall, and can hit once more");
      if (e.vanish) note("Nobody can see you on the way");
      if (e.madness > 0) note(percent(e.madness) + " Madness" + (e.kind == EffectKind::Mask ? " for whoever hits you" : ""));
      if (e.seek > 0) note(e.seek < .8f ? "Bends a little towards enemies ahead of it" : "Turns towards enemies ahead of it");
      if (e.burn > 0) damage(e.type, e.burnDamage, 1, "to every enemy in the fire, for " + seconds(e.burn * (weapon ? 1 : 1 + has.abilities)), true);
      rest(e, true);
      switch (e.kind) {
        case EffectKind::Place: thing(e.index, false); break;
        case EffectKind::Swing: {
          const BellDef& b = defs[size_t(def)].bell;
          for (const float half : {.5f, .25f}) note(percent(b.share(b.full * half)) + " of that at " + (half > .3f ? "half speed" : "a quarter of it"));
          note("The chain is " + metres(b.chain) + " long, and " + metres(b.reeled) + " when you reel it in");
          break;
        }
        case EffectKind::Hurl: note("Flies the way the clapper is moving, not where you point"); break;
        case EffectKind::Moor: note("Hold the key for up to " + seconds(e.duration) + ". Let go of it and you fly on with that speed"); break;
        case EffectKind::Counter: note((e.range < kEndless ? "Reaches " + metres(e.range * extent.range) : std::string("Works from any distance")) + ". Both of you keep your speed"); break;
        case EffectKind::Ride: note("The faster the clapper, the farther it takes you"); break;
        case EffectKind::Toll: note("Lasts " + seconds(e.duration)), note("Every hit at full speed makes the next one " + percent(defs[size_t(def)].bell.louder) + " stronger"), note("A slower hit or a wall ends it"); break;
        case EffectKind::Projectile: if (e.heavy && e.index >= 0 && !defs[size_t(def)].things[size_t(e.index)].roll.empty()) note("Leaves a " + defs[size_t(def)].things[size_t(e.index)].name + " where it ends");
          else if (e.index >= 0 && !e.what.empty() && defs[size_t(def)].things[size_t(e.index)].damage > 0) note("Leaves a " + lower(defs[size_t(def)].things[size_t(e.index)].name) + " where it ends"), thing(e.index, false);
          break;
        case EffectKind::Lob: if (!e.what.empty()) thing(e.index, false); break;
        case EffectKind::Trigger: thing(e.index, true); break;
        case EffectKind::Summon: summoned(e.index, e.count); break;
        case EffectKind::Become:
          if (e.lasts > 0) note("Lasts " + seconds(e.lasts * (1 + has.abilities)));
          if (e.index >= 0) {
            const CharacterDef& next = defs[size_t(e.index)];
            const auto tell = [&](const float (&v)[kDamageTypes], const std::string& front, const std::string& back) {
              if (v[0] == v[1]) { if (v[0] > 0) note(front + percent(v[0]) + back + "damage"); return; }
              if (v[0] > 0) note(front + percent(v[0]) + back + "physical damage");
              if (v[1] > 0) note(front + percent(v[1]) + back + "magical damage");
            };
            tell(next.resist, "In that form you take ", " less ");
            tell(next.leech, "In that form you heal by ", " of your ");
          }
          break;
        case EffectKind::SwapWeapon: if (e.shots > 0) other(e.shots); break;
        case EffectKind::Touch: note(percent(defs[size_t(def)].coil.stronger) + " more damage when you are full-grown");
          if (defs[size_t(def)].coil.soft > 0) note("Your head takes " + percent(defs[size_t(def)].coil.soft) + " more damage");
          break;
        case EffectKind::Feed: note("Worth " + plain(float(e.amount)) + " small orbs. You are full-grown with " + plain(defs[size_t(def)].coil.most)); break;
        case EffectKind::Drag: note("Drags for " + seconds(e.duration)), note("Reaches " + metres(list[i].range * (1 + defs[size_t(def)].coil.farther)) + " when you are full-grown"); break;
        case EffectKind::Hood: note("Shuts for " + seconds(e.duration)); break;
        case EffectKind::Storm: note("Blows for " + seconds(e.duration) + (defs[size_t(def)].flat ? " the way the nose points, up to " : " towards the pointer, up to ") + metres(e.range) + " around you"); break;
        case EffectKind::Sprint: note(percent(e.speed - 1) + " faster"), note("Costs " + plain(float(e.amount)) + " size a second. " + percent(defs[size_t(def)].coil.left) + " of that stays behind as orbs"); break;
        case EffectKind::Refit: {
          const HangarDef& h = defs[size_t(def)].hangar;
          note(seconds(h.choose) + " to take one of " + std::to_string(kOffered) + " upgrades, then " + seconds(h.place) + " to choose where you come back. If you wait too long, it is chosen for you");
          if (h.charge > 0) note("Every 10 damage you deal make it ready " + seconds(h.charge * 10) + " sooner");
          if (h.keeps) note("Upgrades last for the whole match");
          break;
        }
        case EffectKind::AreaBurst: if (e.spends) note("Takes the fly with it, but none of your health"); break;
        case EffectKind::Slip: {
          const SwarmDef& s = defs[size_t(def)].swarm;
          note("The world is " + plain(s.slows) + " times slower for " + seconds(s.slow) + ", then as much faster for " + seconds(s.slow / s.slows));
          note("You fly " + percent(s.quick - 1) + " faster, and can do nothing else"), note("Nothing can hit this fly meanwhile. The others can be hit");
          break;
        }
        case EffectKind::Hatch: {
          const SwarmDef& s = defs[size_t(def)].swarm;
          note("Up to " + std::to_string(s.most) + " flies. Each has " + percent(s.body) + " of your health");
          note("Without any fly this gets ready 1.6 times as fast, and then one hatches within " + metres(s.reach) + " of where the last one fell");
          break;
        }
        case EffectKind::Post: note(seconds(e.duration) + " to choose"), note("They see " + metres(defs[size_t(def)].swarm.sight) + " around them for you"); break;
        case EffectKind::Frenzy: {
          const SwarmDef& s = defs[size_t(def)].swarm;
          note("For " + seconds(e.duration * (1 + has.abilities)) + " they hunt whoever comes within " + metres(s.hunts));
          note("All flies take " + percent(s.hard) + " less damage meanwhile");
          break;
        }
        case EffectKind::Window: {
          const ClockDef& c = defs[size_t(def)].clock;
          note("Leads " + seconds(c.back) + " back, and is there for " + seconds(c.back) + ". Who dies in the past is dead now, and the other way round");
          note("You deal " + percent(1 - c.then) + " less damage in the past"), note("Needs " + seconds(c.back) + " of the round behind it");
          break;
        }
        case EffectKind::Split: note(percent(1 - defs[size_t(def)].clock.doubled) + " less damage from the second of you"), note("If one of you falls, the other one is real"); break;
        case EffectKind::Borrow: {
          const ClockDef& c = defs[size_t(def)].clock;
          note("It deals " + percent(1 - c.share) + " less damage and takes " + percent(1 - c.worn) + " less"), note(seconds(c.due) + " to go to the window it came from. Never going costs " + percent(c.price) + " of your health");
          note("Every half second you don't follow costs " + percent(c.lapse) + ". This never kills you"), note("If it falls, there is nothing to repeat");
          break;
        }
        case EffectKind::Rehearse: note(seconds(e.duration) + " to show it"), note("Your other self deals " + percent(1 - defs[size_t(def)].clock.rehearsed) + " less damage and takes " + percent(1 - defs[size_t(def)].clock.worn) + " less"); break;
        case EffectKind::Still: {
          const ClockDef& c = defs[size_t(def)].clock;
          note("Lasts " + seconds(e.duration) + ". " + metres(e.radius) + " wide at first, up to " + metres(c.widest)), note("Enemies in it move " + percent(1 - c.drag) + " slower"), note("Enemy shots stop inside it, then fly on");
          break;
        }
        case EffectKind::Script: {
          const CourtDef& c = defs[size_t(def)].court;
          note(seconds(c.choose) + " to choose one of the abilities or the dash of the enemy you look at, up to " + metres(e.range) + " away");
          note("They can still use it, but within " + seconds(e.duration) + " that is what hurts them"), note("Nothing chosen: ready again after " + seconds(World::kShelved));
          break;
        }
        case EffectKind::Mask: note("Lasts " + seconds(e.duration)), note("Only against those in front of you. A burst counts once"); break;
        case EffectKind::Rift: note("Nothing can hit you until you are almost down"); break;
        default: break;
      }
      i += same - 1;
    }
  }
  // So much for every stack that is out there.
  void reap(const Effect& e) {
    if (e.index < 0 || size_t(e.index) >= kinds.size()) return;
    const LastingDef& k = kinds[size_t(e.index)];
    damage(e.type, e.damage, 1, "for each " + k.name + " on every enemy, wherever they are, up to " + std::to_string(k.most) + " each");
    if (e.heal > 0) out.lines.push_back({AbilityInfo::Gives::Health, e.type, e.heal * (1 + has.mend), e.heal, false, before + "for you, for each of them"});
    if (e.stun > 0) note("All " + std::to_string(k.most) + " on somebody: also stuns for " + seconds(e.stun * (1 + has.effects)));
    if (e.blade == 1) note("Puts the sword away. While it is, you run " + percent(defs[size_t(def)].sheath.speed) + " faster and your next attack is a long, strong one");
    int now = 0;
    if (f) for (const Fighter& t : w->fighters()) if (t.team != f->team) for (const Status& s : t.lasting) if (s.kind == e.index && s.by == f->id) now += s.stacks;
    if (now > 0) note("Right now: " + std::to_string(now) + (now > 1 ? " cuts, " : " cut, ") + amountText(e.damage * factor(e.type) * float(now)) + " damage");
  }
  // What it puts into the world. now: it is there already and goes off.
  void thing(int kind, bool now) {
    const CharacterDef& d = defs[size_t(def)];
    if (kind < 0 || size_t(kind) >= d.things.size()) return;
    if (f && !now && f->supply > 0 && f->material > 0) if (const int better = d.things[size_t(kind)].upgrade[(f->material - 1) & 1]; better >= 0) kind = better;
    const ThingDef& k = d.things[size_t(kind)];
    if (now)                                     // shots on their way that turn off to the side, see World::Ops::prompt
      for (int s = 0; s < kInputSlots; ++s) for (int i = 0; i < d.choices(s); ++i) for (const Effect& e : d.ability(s, i).effects)
        if (e.kind == EffectKind::Projectile && !e.what.empty() && e.index == kind) damage(e.type, e.damage, 1, "to every enemy in their way, once more");
    if (!k.loot.empty() || k.pickup) return;
    const std::string was = before;
    const bool itself = k.trigger > 0 || k.fuse > 0 || k.orders.exists();
    if (!now && !itself && !k.effects.empty()) before += "When it is set off: ";
    effects(k.effects, 1, false);
    if (!now && !k.roll.empty()) before = was + "Knocked away by Cleave or Iron Charge: ", effects(k.roll, 1, false);
    before = was;
    if (k.glare.exists()) {
      if (now) note("Stays on until you use it again. Each camera shows what is in front of it, and every enemy there gets " + plain(k.glare.rate) + (k.glare.rate == 1 ? " stack" : " stacks") + " of light a second");
      else note("You see its picture");
    }
    if (now) return;
    if (k.veil > 0) note(metres(2 * k.veil * extent.size) + " wide. Enemies can't see through it, your side can. Shots go through");
    if (k.stage) note("Enemies on it lose no Madness when they look away"), note("Your attacks also come from its edge, " + std::to_string(defs[size_t(def)].court.chorus) + " more each time");
    if (k.robes) note("Your robes stay behind and look like you");
    if (k.portal) {
      note("The second one is the other end. Anybody who steps into one comes out of the other, friend or enemy, and so does every shot");
      note("A third one takes the place of the oldest");
    }
    damage(k.type, k.damage, 1, (k.follows ? "to every enemy close to you, for " : k.pull > 0 ? "to every enemy it drags, for " : "to every enemy on it, for ") + seconds(k.fuse > 0 ? k.fuse : k.life * (1 + has.abilities)), true);
    if (k.pull > 0) note("Drags enemies within " + metres(k.area * extent.size) + " towards it and swallows their shots");
    if (k.slow > 0) note("Slows whoever is on it by " + percent(k.slow));
    if (k.haste > 0) note("You run " + percent(k.haste) + " faster on it");
    if (k.boost > 0) note("You deal " + percent(k.boost) + " more damage on it");
    if (k.sight > 0 && k.piercing) note("You see everybody within " + metres(k.sight * extent.size) + " of it, walls or not");
    if (k.own && k.trigger > 0 && k.arm > 1) note("Has to burn for " + seconds(k.arm) + " before you can use it");
    if (k.health <= 0 && !k.portal && (k.fuse > 0 || (k.trigger <= 0 && k.damage <= 0 && k.effects.empty() && k.area <= 0 && k.smoke <= 0))) return;      // over at once, or only there to be looked at
    const float stays = k.life * (1 + has.abilities);
    if (k.health > 0) note(k.life < 600 ? "Stays for " + seconds(stays) + " and breaks after " + amountText(k.health) + " damage" : "Stays until it has taken " + amountText(k.health) + " damage");
    else if (k.life < 600) note("Stays for up to " + seconds(stays));
  }
  void summoned(int index, int count) {
    if (index < 0 || size_t(index) >= defs.size()) return;
    const CharacterDef& c = defs[size_t(index)];
    if (count > 1) note("Calls " + std::to_string(count) + " of them at once");
    note(std::string(count > 1 ? "Each fights" : "Fights") + " for " + seconds(c.summon.life * (1 + has.abilities)) + " and has " + amountText(c.health) + " health");
    const std::string was = before;
    const CharacterDef* me = by;
    const Extent mine = extent;
    by = &c, creature = true, extent = {};
    for (const int s : {int(Attack), int(Skill), int(Skill2), int(Skill3), int(Ult)}) if (c.abilities[s].exists()) before = was + c.abilities[s].name + ": ", effects(c.abilities[s].effects, 1, false);
    before = was + "When it is killed: ";
    effects(c.summon.falls, 1, false);
    by = me, creature = false, before = was, extent = mine;
  }
  void other(int shots) {
    const AbilityDef& a = defs[size_t(def)].abilities[AltAttack];
    if (!a.exists()) return;
    const size_t first = out.lines.size();
    const Extent mine = extent;
    extent = {};
    effects(a.effects, attack(AltAttack, 0), true);
    extent = mine;
    for (size_t i = first; i < out.lines.size(); ++i) out.lines[i].how = "for each of " + std::to_string(shots) + " shots";
  }
  // What a weapon's own damage is multiplied by: its rarity, and an item that makes this very attack stronger.
  float attack(int slot, int pick) {
    if (!f || f->def != def) return 1;
    float all = w->strength(*f, slot, pick);
    if (slot != Attack && slot != AltAttack) return all;
    for (int i = 0; i < kItems; ++i) {
      const ItemDef* d = w->item(*f, i);
      if (!d) continue;
      if (d->trick.kind == Trick::Count && f->itemTally[i] == d->trick.most - 1) all *= 1 + d->trick.amount, note(d->name + ": your next attack hits harder");
      if (d->trick.kind == Trick::Arsenal && f->itemTime[i] > 0) note(d->name + ": " + amountText(d->trick.amount * factor(DamageType::Magical)) + " magical damage more with every shot");
      if (d->trick.kind == Trick::Giant) note(d->name + ": every bullet does " + percent(d->trick.amount) + " of the opponent's max health more, a shotgun shot at most " + percent(d->trick.amount * d->trick.most));
      if (d->trick.kind == Trick::Twin) note(d->name + " makes the same attack with " + percent(d->trick.amount) + " of the damage, while it is there");
      if (d->trick.kind == Trick::Bank) note(d->name + ": comes off walls " + plain(d->trick.most) + " times, each time with " + percent(d->trick.amount) + " more damage");
      if (d->trick.kind == Trick::Late) note(d->name + " repeats it after " + seconds(d->trick.time) + " with " + percent(d->trick.amount) + " of the damage");
    }
    return all;
  }
  // Items that are bound to this ability, see ItemDef::imbue.
  void sealed(int slot) {
    const Stats more = w->gift(*f, slot);
    for (int t = 0; t < kDamageTypes; ++t) has.damage[t] += more.damage[t], has.leech[t] += more.leech[t];
    has.effects += more.effects, has.abilities += more.abilities;
    for (int i = 0; i < kItems; ++i) {
      const ItemDef* d = w->item(*f, i);
      if (!d || !d->imbue || int(f->imbued[i]) != slot || f->owner >= 0) continue;
      if (d->twice) note(d->name + ": goes off a second time right afterwards");
      if (const float back = std::max(d->gift.leech[0], d->gift.leech[1]); back > 0) note(d->name + ": " + percent(back) + " of its damage comes back as health");
      if (d->trick.kind == Trick::Arsenal) note(d->name + ": " + percent(d->trick.stats.rate) + " faster attacks and " + amountText(d->trick.amount * factor(DamageType::Magical)) + " more magical damage with every shot, for " + seconds(d->trick.time));
      else if (d->power.exists()) {
        const std::string was = before;
        before = d->name + ": ";
        for (const Effect& e : d->power.effects) rest(e, true);
        if (d->power.strikes) damage(d->power.strike.type, d->power.strike.damage, 1, "with its hit"), rest(d->power.strike, false);
        before = was;
      } else if (!d->twice) note(d->name + (d->gift.size > 0 && d->gift.damage[0] <= 0 && d->gift.damage[1] <= 0 ? " makes it larger" : " makes it stronger"));
    }
  }
  // How much the choice of speed and notes makes of everything, and with it the level of the songs and the run of notes.
  float choice() const {
    const Fighter usual;
    const Fighter& who = f && f->def == def ? *f : usual;
    const MusicDef& m = defs[size_t(def)].music;
    return m.exists() ? m.power(who.speed, who.touch) : 1.f;
  }
  float flair() const { return f && f->def == def && defs[size_t(def)].music.exists() ? w->flair(*f) : choice(); }
  void stages(const MusicDef& music) {
    std::string row;
    for (const MusicDef::Stage& each : music.stages) row += (row.empty() ? "" : ", ") + std::to_string(each.run) + ": +" + percent(each.boost);
    if (!row.empty()) note("Damage for notes and blows in a row, from " + row + ". A mistake costs one step");
  }
  // What a press does that is not right on the beat.
  void beside(const AbilityDef& a, float strength, bool weapon) {
    Teller near(defs, kinds, def, w, f), off(defs, kinds, def, w, f);
    near.extent = off.extent = extent;
    near.effects(a.near.empty() ? a.effects : a.near, strength, weapon), off.effects(a.effects, strength, weapon);
    if (!off.out.lines.empty()) note("Close to the beat: " + brief(near.out) + " damage. Off the beat: " + brief(off.out));
    if (const MusicDef::Swell& swell = defs[size_t(def)].music.swell; weapon && swell.every > 0) note("When his music swells, for " + std::to_string(swell.beats) + " of every " + std::to_string(swell.every) + " beats, right on the beat does " + percent(swell.boost) + " more");
    for (const Effect& e : a.near) if (e.kind == EffectKind::Dash && e.invulnerable) note("Close to the beat is enough for nothing to hit you on the way");
  }
  // One part of a song in one line: what it does to them, and what it gives.
  void part(const std::vector<Effect>& list, float worth = 1) {
    const size_t from = out.lines.size();
    effects(list, flair() * worth, false);
    for (size_t i = from; i < out.lines.size(); ++i) {
      if (AbilityInfo::Line& l = out.lines[i]; l.usual *= choice() * worth, l.gives != AbilityInfo::Gives::Damage) l.amount *= flair() * worth;
    }
    const auto gift = [](const AbilityInfo::Line& l) { return l.gives != AbilityInfo::Gives::Damage; };
    if (from >= out.lines.size() || gift(out.lines[from])) return;
    for (size_t i = from + 1; i < out.lines.size(); ++i)
      if (const AbilityInfo::Line& l = out.lines[i]; gift(l)) out.lines[from].how += (l.gives == AbilityInfo::Gives::Health ? ". Heals you by " : ". Shield for you: ") + amountText(l.amount);
    out.lines.erase(std::remove_if(out.lines.begin() + std::ptrdiff_t(from), out.lines.end(), gift), out.lines.end());
  }
  void song(const SongDef& s, const MusicDef& music) {
    // Pieces with few notes do more with each of them, so this is one of the usual kind.
    const size_t hand = size_t(f && f->def == def ? f->touch : 0) * music.tempos.size();
    float every = 0;
    for (const SongDef::Piece& p : s.pieces) for (const uint8_t v : p.parts) every += float(p.verses[v].sheets[hand].notes.size()) / float(s.pieces.size());
    const float worth = s.notes / every;
    constexpr const char* kKey[] = {"First key: ", "Second key: ", "Third key: "};
    const auto same = [&](int a, int b) { return std::equal(s.keys[a].begin(), s.keys[a].end(), s.keys[b].begin(), s.keys[b].end(), [](const Effect& x, const Effect& y) { return alike(x, y) && x.fx == y.fx; }); };
    for (int k = 0; k < 3; ++k) {
      if (k > 0 && same(k, k - 1)) continue;
      const bool all = k == 0 && same(0, 1) && same(1, 2);
      before = all ? "Each note: " : k < 2 && same(k, k + 1) ? k == 0 ? "First and second key: " : "Second and third key: " : kKey[k];
      part(s.keys[k], worth);
      if (all) break;
    }
    const size_t told = out.notes.size();                    // that a long note slows as well is no news
    if (!s.sustain.empty()) before = "While you hold a long note, every half beat: ", part(s.sustain), out.notes.resize(told);
    if (!s.finale.empty()) before = "The last chord, after a perfect song: ", part(s.finale);
    before.clear();
    note("A note close to the beat does " + percent(World::kNearly) + " as much");
    const MusicDef::Hand& h = music.hands[f && f->def == def ? f->touch : 0];
    note("A note missed costs " + percent(h.miss) + " of the organ's wind, a wrong key " + percent(h.stray) + ". Without wind the song breaks down: no chord, and the whole wait");
    std::string row;
    note("Each part played well makes the rest faster, and stronger, up to +" + percent(music.levels[size_t(music.top())] / music.levels.front() - 1));
    note("End it early, and the chord is worth what you played and the wait is shorter" + (s.flawless > 0 ? ". Without a mistake: " + percent(s.flawless) + " shorter" : std::string()));
    if (music.encores > 0) note("Play " + percent(music.ovation) + " of it well and an encore follows, up to " + std::to_string(music.encores) + ": faster still, and the chord goes on growing. End it before you break down");
    const SongDef::Piece& p = s.pieces.front();
    if (s.pieces.size() > 1) out.facts.push_back("One of " + std::to_string(s.pieces.size()) + " songs, whichever comes");
    int beats = 0;
    for (const uint8_t v : p.parts) beats += p.verses[v].beats;
    out.facts.push_back("About " + std::to_string(beats) + " beats, up to " + std::to_string(int(std::lround(60 / World::kStep / float(music.speeds[f && f->def == def ? f->speed : 0].beats[size_t(music.top())])))) + " a minute");
  }
  AbilityInfo done() {
    for (AbilityInfo::Line& l : out.lines) if (!l.how.empty()) l.how[0] = char(std::toupper(static_cast<unsigned char>(l.how[0])));
    return std::move(out);
  }
  void ability(int slot, int pick) {
    const CharacterDef& d = defs[size_t(def)];
    const AbilityDef& a = d.ability(slot, pick);
    const bool weapon = slot == Attack || slot == AltAttack, here = f && f->def == def, raging = here && f->enraged;
    out.name = a.name, out.about = a.about;
    if (here) sealed(slot), extent = w->extent(*f, slot);
    const float strength = attack(slot, pick);
    if (here && slot == Attack && strength > 1 && pick < kCarried && a.found > 0 && f->bag[slot][pick] > Common) {
      constexpr const char* kNames[] = {"", "Common", "Rare", "Epic", "Mythic"};
      note(std::string(kNames[std::min(int(f->bag[slot][pick]), kRarities)]) + ": " + percent(w->strength(*f, slot, pick) - 1) + " more damage than a common one");
    }
    for (const int n : a.needed) if (n <= OfThing) note("Uses up a " + d.things[size_t(OfThing - n)].name + " within " + metres(kAtHand) + " of you");
    const std::vector<Effect>& list = a.list(raging, false, a.charge.exists(), a.keepsTime() ? Sharp : Unheard);
    if (a.keepsTime()) before = "Right on the beat: ";
    effects(list, strength * flair(), weapon);
    for (AbilityInfo::Line& l : out.lines) if (l.gives == AbilityInfo::Gives::Damage) l.usual *= choice();
    before.clear();
    if (a.keepsTime()) beside(a, strength * flair(), weapon);
    if (a.keepsTime() && weapon) stages(d.music);
    if (a.song.exists()) song(a.song, d.music);
    if (a.charge.exists()) {
      for (AbilityInfo::Line& l : out.lines) l.how += ", at full charge";
      Teller sooner(defs, kinds, def, w, f);       // let go at once, and just before it is full
      sooner.extent = extent;
      sooner.effects(a.effects, strength, weapon);
      const float most = sooner.out.lines.empty() ? 0.f : sooner.out.lines.front().amount;
      if (most > 0) note("Let go sooner: " + amountText(most * a.charge.weak) + " to " + amountText(most) + " damage");
    }
    if (a.sights.exists()) note((a.sights.scope ? "Through the scope: " : "Down the sights: ") + plain(a.sights.zoom) + " times closer, " + percent(1 - a.sights.steady) + " steadier, and you walk " + percent(1 - a.sights.move) + " slower");
    if (!a.last.empty()) before = "The last one: ", effects(a.last, strength, weapon), before.clear();
    if (a.free() && a.from == AbilityDef::From::OffCard && d.grow.stronger > 0) note(percent(d.grow.stronger) + " harder for every card above the first");
    if (!a.free() && slot < kInputSlots)         // what the same key does right afterwards, or from somewhere else
      for (const AbilityDef& m : d.more[slot]) {
        if (m.from != (a.again > 0 ? AbilityDef::From::Again : AbilityDef::From::OffCard)) continue;
        before = a.again > 0 ? "Second press: " : "Down from a card: ";
        effects(m.effects, 1, false);
        before.clear();
      }
    if (!raging && !a.raged.empty()) {
      Teller then(defs, kinds, def, w, f);
      then.extent = extent;
      then.effects(a.raged, strength, weapon);
      const std::string more = brief(then.out);
      note(more == brief(out) ? "Stronger at full rage" : "At full rage: " + more + " damage");
    }
    if (d.beam.hunts > 0 && std::any_of(out.lines.begin(), out.lines.end(), [](const AbilityInfo::Line& l) { return l.gives == AbilityInfo::Gives::Damage; }))
      note(percent(d.beam.hunts) + " more damage for every stack of light on them, up to " + percent(d.beam.hunts * float(kLitTold)));
    const float wait = here ? std::max(w->cooldown(*f, slot, pick), w->rest(*f, slot, pick)) : std::max(a.cooldown, a.rest);
    if (slot == Ult && d.beam.charge > 0 && d.beam.idle > 0) {
      out.facts.push_back("Charges in " + seconds(wait / d.beam.idle));
      note("Charges faster with every stack of light on an enemy, in " + seconds(wait / d.beam.most) + " at best");
    } else if (!a.free() && wait > 0 && list.front().kind != EffectKind::Sprint && list.front().kind != EffectKind::Swing) out.facts.push_back((weapon ? "Every " : "Cooldown ") + seconds(wait));
    if (a.struck < 1) note("If it hits: ready again after " + seconds(wait * a.struck));
    if (a.missed > 0) note("If it meets nothing: ready again after " + seconds(a.missed));
    float reach = 0;
    for (const Effect& e : list) if (!e.anywhere && e.kind != EffectKind::Summon) reach = std::max(reach, scaled(e, extent).range);
    if (reach >= kEndless) out.facts.push_back("No maximum range"); else if (reach > 0) out.facts.push_back("Range " + metres(reach));
    if (std::any_of(list.begin(), list.end(), [](const Effect& e) { return std::max(e.damage, e.slam) >= 5 && e.wreck > 0 && breaking(forceOf(e), Stuff::Stone) >= 1; })) out.facts.push_back("Breaks walls");
    if (a.ammo) out.facts.push_back("Max ammo " + std::to_string(here ? w->charges(*f, slot) : a.charges));
    else if (a.charges > 1) out.facts.push_back(std::to_string(a.charges) + " charges");
    if (a.heat.exists()) {
      out.facts.push_back("Too hot after " + seconds(a.heat.burst));
      out.facts.push_back("Then silent for " + seconds(a.heat.seize));
      note("Cools down within " + seconds(a.heat.cool) + " when it isn't fired");
    }
    if (a.shells > 0) {
      out.facts.push_back("Max ammo " + std::to_string(here ? w->ammo(*f, pick) : a.shells));
      out.facts.push_back("Reload " + seconds(here ? w->reloadTime(*f, pick) : a.reload));
    }
  }
};
}  // namespace

std::string amountText(float v) { char t[24]; std::snprintf(t, sizeof t, "%g", double(std::round(v * 10) / 10)); return t; }
const char* damageName(DamageType t) { return t == DamageType::Physical ? "physical" : "magical"; }

AbilityInfo describe(const std::vector<CharacterDef>& defs, const std::vector<LastingDef>& kinds, int def, int slot, int pick, const World* w, const Fighter* f) {
  Teller t(defs, kinds, def, w, f);
  t.ability(slot, pick);
  return t.done();
}
AbilityInfo describeSpecial(const std::vector<CharacterDef>& defs, const std::vector<LastingDef>& kinds, int def, const World* w, const Fighter* f) {
  Teller t(defs, kinds, def, w, f);
  const CharacterDef& d = defs[size_t(def)];
  if (d.grow.exists()) {
    t.out.name = "Grow card";
    t.effects(d.things[size_t(d.grow.kind)].effects, 1, false);
    t.out.facts.push_back("Stays " + seconds(d.things[size_t(d.grow.kind)].lingers));
    t.out.facts.push_back("Cooldown " + seconds(d.grow.cooldown));
    t.out.facts.push_back("Onto another one after " + seconds(d.grow.sooner));
    return t.done();
  }
  if (d.flat) { t.out.name = "Turn"; return t.done(); }
  if (d.swarm.exists()) {
    t.out.name = "Switch fly";
    t.note("The one next to the enemy who is closest to you. If nobody is near, the one closest to the pointer");
    t.note("Again right away: the next best. V or the wheel goes through all of them");
    return t.done();
  }
  t.out.name = "Order";
  for (const ThingDef& k : d.things) {
    if (!k.orders.exists()) continue;
    t.before = k.name + ": ";
    for (const Effect& e : k.orders.pass) t.damage(e.type, e.damage, 1, "to every enemy it passes"), t.rest(e, false);
    t.brisk = true;                                // the rest is told where the piece is set down
    t.effects(k.effects, 1, false);
    t.brisk = false;
  }
  return t.done();
}
std::string brief(const AbilityInfo& info) {
  std::string text;
  int told = 0;
  for (const AbilityInfo::Line& l : info.lines) {
    if (++told > 2) { text += " and more"; break; }
    text += (text.empty() ? "" : " + ") + amountText(l.amount) + (l.gives == AbilityInfo::Gives::Health ? " health" : l.gives == AbilityInfo::Gives::Shield ? " shield" : l.perSecond ? " a second" : "");
  }
  return text.empty() ? "No damage" : text;
}
}
