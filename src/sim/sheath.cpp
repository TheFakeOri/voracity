#include "ops.h"
#include <algorithm>
#include <cmath>
// A blade that does its work when it goes back into the sheath, and how bots play the two fighters whose tricks need a plan: this one, and
// whoever knocks boulders about.
namespace vor {
namespace {
constexpr float kPi = 3.14159265f, kCloseIn = 1.15f;   // kCloseIn: strikes back from this far away
constexpr float kSense[] = {.10f, .30f, .55f, .8f};    // by BotLevel: how often a bot waits for a blow that it sees coming
constexpr float kSees[] = {.27f, .15f, .10f, .06f};    // and how long it takes to see it
}  // namespace

float World::due(const Fighter& f, const Fighter& by) const {
  const CharacterDef& d = def(by.def);
  for (int s = Skill; s < Ult; ++s)
    for (const Effect& e : d.abilities[s].effects) {
      if (e.kind != EffectKind::Reap) continue;
      for (const Status& each : f.lasting) if (each.kind == e.index && each.by == by.id) return e.damage * float(each.stacks) * (1 + by.boost + by.power + f.frail + bonus(by, e.type)) * (1 - resist(f, e.type));
      return 0;
    }
  return 0;
}

void World::Ops::reap(Fighter& f, const Effect& e) {
  Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
  ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick;
  if (e.index < 0) return;
  int all = 0;
  for (Fighter& t : w.fighters_) {
    if (!canHit(f.team, t)) continue;
    const auto s = std::find_if(t.lasting.begin(), t.lasting.end(), [&](const Status& each) { return each.kind == e.index && each.by == f.id; });
    if (s == t.lasting.end()) continue;
    const int n = s->stacks;
    t.lasting.erase(s);
    sum(t);
    all += n;
    Effect cut = e;
    cut.damage *= float(n), cut.heal = 0, cut.index = -1;
    if (n < w.lasting(e.index).most) cut.stun = 0;
    Event& told = emit(EventKind::Reaped, f, f.castDir, f.castSlot);
    told.other = t.id, told.pos = t.pos, told.amount = float(n), told.fx = e.fx;
    hits.push_back({f.id, t.id, f.castSlot, norm(t.pos - f.pos, f.castDir), std::move(cut)});
  }
  if (all == 0 || e.heal <= 0) return;
  Effect back;
  back.kind = EffectKind::Aid, back.heal = e.heal * float(all);
  aid(f, back);
}

void World::Ops::answer(Fighter& f, const Fighter& to) {
  if (f.act == Act::Dead || f.health <= 0 || f.stunned > 0 || f.dashing) return;
  const CharacterDef& d = w.def(f.def);
  for (int s = 0; s < kInputSlots; ++s)
    for (int i = 1; i < d.choices(s); ++i) {
      if (d.ability(s, i).from != AbilityDef::From::Answer) continue;
      const glm::vec2 way = to.pos - f.pos;
      const float far = glm::length(way);
      Input in;
      in.aim = f.pos + norm(way, dirOf(f.facing)) * std::max(.05f, far - kCloseIn);
      startCast(f, s, in, 0, i);
      return;
    }
}

void World::Ops::scheme(const Fighter& self, Input& in) {
  const CharacterDef& me = w.def(self.def);
  Memory& m = w.memory_[size_t(self.id)];
  if (self.castSlot >= 0 || self.stunned > 0 || self.dashing) return;
  const Fighter& foe = w.fighters_[size_t(m.target)];
  const glm::vec2 to = m.seenPos - self.pos, dir = norm(to, dirOf(self.facing));
  const float dist = glm::length(to), health = self.health / w.most(self);
  const auto lead = [&](float seconds) { return m.seenPos + m.seenVel * (seconds * m.lead); };
  const auto press = [&](int slot, glm::vec2 aim) {
    for (bool& key : in.hold) key = false;
    in.hold[slot] = true, in.aim = aim;
  };
  const auto effect = [&](int slot, auto&& is) -> const Effect* {
    if (!me.abilities[slot].exists() || !w.ready(self, slot)) return nullptr;
    for (const Effect& e : w.ability(self, slot).effects) if (is(e)) return &e;
    return nullptr;
  };

  if (me.sheath.exists()) {
    const auto reaps = [](const Effect& e) { return e.kind == EffectKind::Reap; };
    for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) {
      const bool last = s == Slot::Ult;
      const Effect* e = effect(s, reaps);
      if (e && last) {
        const Effect& dash = w.ability(self, s).effects.front();
        if (m.skill && dist < dash.range * .85f && !w.blocked(self.pos, m.seenPos, .3f) && (w.stacks(foe, e->index) >= 2 || foe.health < w.most(foe) * .5f)) return press(s, lead(dash.at + .1f));
      } else if (e) {
        for (const Status& on : foe.lasting) {
          if (on.kind != e->index || on.by != self.id) continue;
          const int most = w.lasting(e->index).most;
          const bool kills = foe.health < e->damage * float(on.stacks) * .95f, late = on.left < 1.f && on.stacks >= 2, many = on.stacks >= std::max(3, most * 5 / 8) && m.skill;
          if ((kills || late || many) && foe.invulnerable <= 0) return press(s, m.seenPos);
        }
        if (!self.sheathed && dist > 7 && w.stacks(foe, e->index) == 0) return press(s, m.seenPos);      // on the way there the blade is better put away
      }
      if (!effect(s, [](const Effect& each) { return each.answer > 0; })) continue;
      const float sees = kSees[size_t(m.level)], often = kSense[size_t(m.level)];
      bool comes = false;
      if (foe.castSlot >= 0 && m.visible && foe.castTime >= sees && foe.castTime < sees + kStep - 1e-5f) {
        float reach = 0;
        for (const Effect& each : w.castEffects(foe)) if (each.damage > 0) reach = std::max(reach, each.range + each.radius);
        comes = dist < reach + .6f && random() < often;
      }
      for (const Projectile& p : w.projectiles_) {
        if (comes || p.team == self.team || p.effect.damage < 4 || p.travelled < p.effect.speed * sees) continue;
        const glm::vec2 v = norm(p.vel, {0, 1}), rel = self.pos - p.pos;
        const float along = glm::dot(rel, v), off = std::abs(rel.x * v.y - rel.y * v.x);
        comes = along > 0 && along < p.effect.speed * .45f && off < p.radius + me.radius && float(uint32_t(p.id) * 2654435761u >> 16 & 255) / 255.f < often;
      }
      if (comes) return press(s, m.seenPos);
    }
  }

  // Boulders: knocked at whoever is in line, pulled up when there is none, eaten when it hurts.
  if (std::none_of(me.things.begin(), me.things.end(), [](const ThingDef& k) { return !k.roll.empty(); })) return;
  const AbilityDef& blow = w.ability(self, Slot::Attack);
  const Thing* best = nullptr;
  float closest = 4.5f;
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (t.gone || t.owner != self.id || k.roll.empty()) continue;
    const glm::vec2 way = m.seenPos - t.pos;
    const float far = glm::distance(t.pos, self.pos);
    if (glm::length(way) > k.roll[0].range * .8f || sweepCircle(Ground{w.arena(), nullptr, &w.fixed_->walls}, t.pos, m.seenPos, k.roll[0].radius * .9f, false).hit) continue;
    if (far < closest && glm::dot(way, t.pos - self.pos) > -.2f * glm::length(way) * far) best = &t, closest = far;
  }
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) {
    const AbilityDef& a = w.ability(self, s);
    if (!a.exists() || !w.ready(self, s)) continue;
    const Effect& last = a.effects.back();
    if (!a.needed.empty() && a.needed.front() <= OfThing && ((health < .75f && self.shield <= 0) || health < .35f)) return press(s, m.seenPos);
    if (last.kind != EffectKind::Place) continue;
    if (last.ring > 0) { if (m.skill && dist < last.range + 1.f) return press(s, lead(last.at)); }
    else if (m.skill && !best && dist > 2.2f && dist < 9 && !w.blocked(self.pos, m.seenPos, .4f)) return press(s, m.seenPos);
  }
  if (const Effect* e = effect(Slot::Dash, [](const Effect& each) { return each.carry; }); e && m.skill && dist < e->range * .8f && self.rooted <= 0) {
    const float left = e->range - dist + 1;       // whether something solid stands behind them
    if (!w.blocked(self.pos, m.seenPos, .3f) && sweepCircle(w.ground(), m.seenPos, m.seenPos + dir * left, .4f, true).hit) { press(Slot::Dash, m.seenPos), in.move = dir; return; }
  }
  if (!best || m.evade > 0) return;
  const Effect& swing = blow.effects.front();
  const float speed = w.kind(*best).roll[0].speed, reach = swing.range + w.kind(*best).radius * .8f;
  if (closest < reach) {
    if (dist > swing.range + .5f || glm::distance(best->pos, m.seenPos) < dist) press(Slot::Attack, best->pos + norm(lead(swing.at + glm::distance(best->pos, m.seenPos) / speed) - best->pos, dir) * 12.f);
    // The pointer lies far beyond them, so the blow has to reach the stone from there.
    if (std::abs(std::remainder(angleOf(in.aim - self.pos) - angleOf(best->pos - self.pos), 2 * kPi)) > swing.halfAngle + .2f) in.aim = best->pos;
  } else if (dist > 3) {
    in.move = norm(best->pos - self.pos, dir);
  }
}
}  // namespace vor
