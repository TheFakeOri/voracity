#include "ops.h"
#include <algorithm>
#include <cmath>
#include <utility>
// Somebody nobody should look at, see CourtDef: who looks, what that does to them, the scripts, the mask, the curtain and the stage.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kPi = 3.14159265f, kStep = World::kStep;
void down(float& t) { t = std::max(0.f, t - kStep); }
// Any number out of others, the same on every PC. For what may not use up the random numbers of the world, because a picture asks for it as well.
uint32_t blend(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u ^ (c + 0x85EBCA6Bu) * 3266489917u;
  h ^= h >> 15, h *= 2246822519u, h ^= h >> 13, h *= 3266489917u;
  return h ^ h >> 16;
}
}  // namespace

// ---- what one sees
float World::beholds(const Fighter& viewer, const Fighter& king) const {
  const CourtDef& c = def(king.self).court;
  if (!c.exists() || viewer.team == king.team || king.act == Act::Dead || viewer.act == Act::Dead || king.bay != Bay::Out || king.vanished > 0) return 0;
  const glm::vec2 to = king.pos - viewer.pos;
  const float d = glm::length(to);
  if (d > c.far) return 0;
  const float wide = d > .5f ? asinOf(std::min(1.f, def(king.def).radius / d)) : kPi;
  if (std::abs(std::remainder(angleOf(to) - viewer.facing, 2 * kPi)) > c.wide + wide * .5f) return 0;
  if (def(viewer.def).blind) return viewer.bay == Bay::Out && reaches(viewer, king) ? .5f : 0.f;      // hears the play, and that is bad enough
  return canSee(viewer, king) ? 1.f : 0.f;
}
const Fighter* World::regentFor(const Fighter& f) const {
  const Fighter* best = nullptr;
  for (const Fighter& o : fighters_) if (const CourtDef& c = def(o.self).court; c.exists() && o.brain != Brain::Creature && o.team != f.team && o.act != Act::Dead && o.vanished <= 0 && glm::distance(o.pos, f.pos) < (best ? glm::distance(best->pos, f.pos) : c.far)) best = &o;
  return best;
}
int World::figments(const Fighter& viewer, const Fighter& king) const {
  const CourtDef& c = def(king.self).court;
  if (!c.exists() || viewer.madBy != king.id || viewer.team == king.team || act(viewer) < 1 || def(viewer.def).blind || king.act == Act::Dead || !canSee(viewer, king)) return 0;
  return c.copies[act(viewer) - 1];
}
// Where bots take them to be. They stand in a row with the real one, at a right angle to the way the viewer looks at it, and in the third act in a circle around the viewer. Every now and then all of them change places,
// so that the real one isn't always in the middle.
glm::vec2 World::figment(const Fighter& viewer, const Fighter& king, int n) const {
  constexpr int kTurn = 150;                     // steps
  constexpr float kSwap = .45f;                  // seconds
  const CourtDef& c = def(king.self).court;
  const int now = tick_ + 37 * viewer.id, turn = now / kTurn, many = c.copies[std::max(1, act(viewer)) - 1];
  const auto place = [&](int t) {                // in the row, counted from the real one
    const int real = int(blend(uint32_t(t), uint32_t(king.id), uint32_t(viewer.id)) % uint32_t(many + 1));
    return float((n < real ? n : n + 1) - real);
  };
  const float in = std::min(1.f, float(now % kTurn) * kStep / kSwap), at = place(turn - 1) + (place(turn) - place(turn - 1)) * (in * in * (3 - 2 * in));
  const glm::vec2 way = norm(king.pos - viewer.pos, {0, 1}), side{way.y, -way.x};
  const float sway = float(now % 1200) / 1200 * 2 * kPi;
  if (viewer.undone) return viewer.pos + dirOf(angleOf(way) + at * 2 * kPi / float(many + 1) + .10f * sinOf(sway * 3 + float(n) * 2.1f)) * std::max(1.6f, glm::distance(king.pos, viewer.pos) + .35f * sinOf(sway * 4 + float(n) * 1.3f + 1));
  return king.pos + side * (at * c.apart + .22f * sinOf(sway * 5 + float(n) * 2.1f)) + way * (.35f * sinOf(sway * 4 + float(n) * 1.3f + 1));
}
bool World::roomFor(glm::vec2 p, float radius) const { return !overlaps(ground(), p, radius, true); }
void World::walk(glm::vec2& p, glm::vec2& vel, float dt, float radius) const { slide(ground(), p, vel * dt, radius, &vel); }
const Thing* World::robes(const Fighter& f) const {
  const Thing* best = nullptr;
  for (const Thing& t : things_) if (t.owner == f.id && !t.gone && kind(t).robes && (!best || t.age < best->age)) best = &t;
  return best;
}
bool World::staged(const Fighter& f) const {
  return f.madBy >= 0 && std::any_of(things_.begin(), things_.end(), [&](const Thing& t) { const ThingDef& k = kind(t); return k.stage && t.owner == f.madBy && !t.gone && t.age >= k.arm - kEps && glm::distance(t.pos, f.pos) <= k.area * t.extent.size + def(f.def).radius; });
}

// ---- madness
void World::Ops::court() {
  if (std::none_of(w.fighters_.begin(), w.fighters_.end(), [&](const Fighter& f) { return w.def(f.self).court.exists(); })) return;
  for (Fighter& f : w.fighters_) {
    for (float* t : {&f.jolted, &f.masked, &f.vanished}) down(*t);
    if (f.cue && w.scripted(f) == 0) f.cue = 0;
    gauge(f);
    if (f.act == Act::Dead || f.brain == Brain::Creature || w.phase_ != Phase::Fighting) continue;
    const Fighter* king = nullptr;
    float most = 0;
    for (const Fighter& o : w.fighters_) if (o.brain != Brain::Creature && w.def(o.self).court.exists()) if (const float much = w.beholds(f, o); much > most) king = &o, most = much;
    if (king) {
      f.unseen = 0;
      madden(f, *king, w.def(king->self).court.grows * most * kStep);
    } else if (f.madness > 0) {
      f.unseen = std::min(100.f, f.unseen + kStep);
      const CourtDef& c = *w.court(f);
      if (f.unseen > c.after && !w.staged(f)) f.madness = std::max(0.f, f.madness - c.fades * kStep);
    }
    if (f.undone && (f.madness < w.court(f)->sane || w.fighters_[size_t(f.madBy)].act == Act::Dead)) wake(f);
    gauge(f);
  }
}
void World::Ops::madden(Fighter& f, const Fighter& by, float much) {
  if (f.act == Act::Dead || f.brain == Brain::Creature || f.team == by.team || much <= 0 || w.phase_ != Phase::Fighting) return;
  const float lasts = std::clamp(1 + w.stats(by).effects - w.stats(f).tough, .4f, 2.f);
  const int before = w.act(f);
  f.madBy = by.id, f.madness = std::min(1.f, f.madness + much * lasts);
  if (f.madness >= 1 - kEps) f.madness = 1;
  gauge(f);
  if (f.madness < 1) {
    if (const int now = w.act(f); now > before) { Event& ev = emit(EventKind::Maddened, f, dirOf(f.facing)); ev.other = by.id, ev.pick = now; }
    return;
  }
  if (std::exchange(f.undone, true)) return;
  emit(EventKind::Entranced, f, norm(by.pos - f.pos, dirOf(f.facing))).other = by.id;
}
// The meter itself is Fighter::madness, which grows and fades much finer than stacks could. This only puts it where everybody can see it: a stack for every hundredth, so an act begins with exactly its number on the icon.
void World::Ops::gauge(Fighter& f) {
  const int kind = f.madness > 0 && f.act != Act::Dead ? w.court(f)->gauge : -1;
  if (!f.lasting.empty()) std::erase_if(f.lasting, [&](const Status& s) { return s.kind != kind && w.lasting(s.kind).gauge; });
  if (kind < 0) return;
  auto s = std::find_if(f.lasting.begin(), f.lasting.end(), [&](const Status& each) { return each.kind == kind; });
  if (s == f.lasting.end()) s = f.lasting.insert(s, Status{kind});
  s->stacks = std::clamp(int(f.madness * 100 + .001f), 1, 100), s->by = f.madBy, s->left = f.madness, s->lasts = 1;
}
void World::Ops::wake(Fighter& f) { f.undone = false, emit(EventKind::Woken, f, dirOf(f.facing)).other = f.madBy; }

// ---- scripts
int World::scripted(const Fighter& f) const { return f.cue && scriptLeft(f) > 0 ? int(f.cue) : 0; }
float World::scriptLeft(const Fighter& f) const {
  for (const Status& s : f.lasting) if (s.by >= 0 && def(fighters_[size_t(s.by)].self).court.exists() && def(fighters_[size_t(s.by)].self).court.index == s.kind) return s.left;
  return 0;
}
const Fighter* World::audience(const Fighter& f) const {
  float reach = 0;
  for (int s = Slot::Skill; s < kInputSlots; ++s) for (const Effect& e : def(f.def).abilities[s].effects) if (e.kind == EffectKind::Script) reach = e.range * extent(f, s).range;
  const Fighter* best = nullptr;
  float least = 1e9f;
  for (const Fighter& o : fighters_) {
    const float d = glm::distance(o.pos, f.pos);
    if (o.team == f.team || o.act == Act::Dead || o.brain == Brain::Creature || d > reach || !canSee(f, o)) continue;
    const float score = d * .15f + 4 * std::abs(std::remainder(angleOf(o.pos - f.pos) - f.facing, 2 * kPi));      // the one it looks at
    if (score < least) best = &o, least = score;
  }
  return best;
}
bool World::cues(const Fighter& f, int slot, int pick) const {
  if (!def(f.def).court.exists()) return true;
  const std::vector<Effect>& all = def(f.def).ability(slot, pick).effects;
  return std::none_of(all.begin(), all.end(), [](const Effect& e) { return e.kind == EffectKind::Script; }) || audience(f);
}
void World::Ops::script(Fighter& f, const Effect& e) {
  const Fighter* whom = w.audience(f);
  Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
  ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.duration;
  if (!whom) return shelve(f);
  f.scripting = w.def(f.self).court.choose, f.scriptFor = whom->id;
  Event& list = emit(EventKind::Scripting, f, f.castDir, f.castSlot);
  list.other = whom->id, list.amount = f.scripting;
}
void World::Ops::shelve(Fighter& f) {
  f.scripting = 0;
  for (int s = Slot::Skill; s < kInputSlots; ++s)
    for (const Effect& e : w.def(f.def).abilities[s].effects) if (e.kind == EffectKind::Script) f.cooldown[s] = std::min(f.cooldown[s], World::kShelved);
  emit(EventKind::Shelved, f, dirOf(f.facing), Slot::Skill).other = f.scriptFor;
}
void World::Ops::prescribe(Fighter& f, int slot) {
  Fighter& whom = w.fighters_[size_t(f.scriptFor)];
  const CharacterDef& d = w.def(f.def);
  for (int s = Slot::Skill; s < kInputSlots; ++s)
    for (const Effect& e : d.abilities[s].effects) {
      if (e.kind != EffectKind::Script) continue;
      f.scripting = 0;
      std::erase_if(whom.lasting, [&](const Status& each) { return each.kind == d.court.index; });      // the last one that was written is the one that counts
      whom.cue = uint8_t(slot);
      inflict(whom, d.court.index, 1, e.duration, 1, f.id, s);
      Event& ev = emit(EventKind::Scripted, f, norm(whom.pos - f.pos, dirOf(f.facing)), s);
      ev.other = whom.id, ev.pick = slot, ev.amount = w.scriptLeft(whom);
      return;
    }
}
void World::Ops::offScript(Fighter& f, int slot) {
  if (slot == Slot::Attack || w.scripted(f) != slot) return;
  const Status* mark = nullptr;
  for (const Status& s : f.lasting) if (s.by >= 0 && w.def(w.fighters_[size_t(s.by)].self).court.exists() && w.def(w.fighters_[size_t(s.by)].self).court.index == s.kind) mark = &s;
  const Fighter& by = w.fighters_[size_t(mark->by)];
  const int kind = mark->kind;
  f.cue = 0;
  std::erase_if(f.lasting, [&](const Status& s) { return s.kind == kind; });
  sum(f);
  Event& ev = emit(EventKind::OffScript, by, norm(f.pos - by.pos, dirOf(f.facing)), slot);
  ev.other = f.id, ev.pos = f.pos;
  for (int s = Slot::Skill; s < kInputSlots; ++s)
    for (const Effect& e : w.def(by.self).abilities[s].effects) if (e.kind == EffectKind::Script) hits.push_back({by.id, f.id, s, norm(f.pos - by.pos, dirOf(f.facing)), scaled(e, w.extent(by, s)), false, false, true});      // nobody can answer that
}

// ---- the mask and the stage
void World::Ops::behold(const PendingHit& h) {
  constexpr float kAgain = .8f;                  // seconds until the same one is touched again: a burst is one blow
  const Fighter& f = w.fighters_[size_t(h.victim)];
  Fighter& by = w.fighters_[size_t(h.attacker)];
  if (h.slot < 0 || h.bite || h.ground || h.exact || by.jolted > 0 || by.brain == Brain::Creature || by.act == Act::Dead) return;
  for (int s = Slot::Skill; s < kInputSlots; ++s)
    for (const Effect& e : w.def(f.def).abilities[s].effects) {
      if (e.kind != EffectKind::Mask || std::abs(std::remainder(angleOf(-h.dir) - f.facing, 2 * kPi)) > e.halfAngle) continue;
      by.jolted = kAgain;
      Event& ev = emit(EventKind::Beheld, f, -h.dir, s);
      ev.other = by.id, ev.amount = e.madness;
      madden(by, f, e.madness);
      return;
    }
}
// While its stage stands, more strips come from the edge of it with every attack, towards the pointer, right across and through whatever is there.
void World::Ops::chorus(Fighter& f, const Effect& e) {
  const Memory& m = w.memory_[size_t(f.id)];
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (!k.stage || t.owner != f.id || t.gone || t.age < k.arm - kEps) continue;
    const float wide = k.area * t.extent.size, first = random(0, 2 * kPi);
    glm::vec2 to = m.aimed - t.pos;
    if (const float far = glm::length(to); far > wide * .7f) to *= wide * .7f / far;
    to += t.pos;
    const int many = w.def(f.self).court.chorus;
    for (int i = 0; i < many; ++i) {
      Projectile p;
      p.id = w.newId(f.id), p.owner = f.id, p.team = f.team, p.slot = f.castSlot, p.def = int16_t(f.def), p.radius = e.radius, p.effect = e;
      p.pos = glm::clamp(t.pos + dirOf(first + 2 * kPi * float(i) / float(many)) * wide, -w.arena().half + .3f, w.arena().half - .3f);
      p.vel = norm(to - p.pos, {0, 1}) * e.speed;
      p.effect.returns = false, p.effect.range = wide * 1.9f, p.effect.count = 1, p.bore = 2;
      w.projectiles_.push_back(std::move(p));
    }
  }
}

// ---- bots
void World::Ops::doubt(const Fighter& self, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting || self.bay != Bay::Out) return;
  const size_t level = size_t(m.level);
  if (w.def(self.self).court.exists() && m.target >= 0) preside(self, w.fighters_[size_t(m.target)], in);
  if (const int slot = w.scripted(self)) {       // most of them do as they are told
    constexpr float kObeys[] = {0, .7f, .95f, 1};
    const uint32_t begun = uint32_t(w.tick_ + int(std::lround(w.scriptLeft(self) / kStep)));      // the same number for as long as it lasts
    if (float(blend(begun, uint32_t(self.id), 5) & 1023) / 1023 < kObeys[level]) in.hold[slot] = false;
  }
  if (self.madBy < 0 || self.madness <= 0 || w.def(self.def).coil.exists()) return;
  const Fighter& king = w.fighters_[size_t(self.madBy)];
  if (m.target != king.id || king.act == Act::Dead) { m.shy = false; return; }
  constexpr float kTricked[] = {.55f, .42f, .28f, .14f}, kFooled[] = {.65f, .5f, .38f, .26f};
  if (self.undone) for (int s = Slot::Skill; s < kInputSlots; ++s)       // its screen would tell it that this one isn't ready
    if (float(blend(uint32_t(w.tick_ / 80), uint32_t(self.id), uint32_t(11 + s)) & 1023) / 1023 < kFooled[level]) in.hold[s] = false;
  const bool keys = std::any_of(std::begin(in.hold), std::end(in.hold), [](bool b) { return b; });
  if (const int copies = w.figments(self, king); copies > 0 && keys)
    if (const uint32_t luck = blend(uint32_t(w.tick_ / 45), uint32_t(self.id), 9); float(luck & 1023) / 1023 < kTricked[level]) in.aim += w.figment(self, king, int(luck >> 12) % copies) - king.pos;
  if (level == 0) return;                        // never notices what it is that harms it
  constexpr float kLook[] = {2, .4f, .3f, .2f}, kFlinch[] = {2, .95f, .92f, .88f}, kBack[] = {0, .80f, .74f, .68f};
  if (self.madness > kFlinch[level]) m.shy = true;
  if (self.madness < kBack[level]) m.shy = false;
  const float dist = glm::distance(self.pos, king.pos);
  float reach = 0;
  for (const Effect& e : w.ability(self, Slot::Attack).effects) reach = std::max(reach, e.range);
  const bool shy = m.shy && dist > 2.5f && reach > 4 && king.health > w.most(king) * .2f && !w.staged(self);      // whoever fights hand to hand had better be quick
  if (shy) in.hold[Slot::Attack] = in.hold[Slot::Skill] = in.hold[Slot::Skill2] = in.hold[Slot::Skill3] = false;
  const bool idle = self.castSlot < 0 && self.charging <= 0 && std::none_of(std::begin(in.hold), std::end(in.hold), [](bool b) { return b; });
  const bool pauses = w.wait(self, Slot::Attack) > .12f || self.reload > .12f || !in.hold[Slot::Attack];
  if (self.madness < kLook[level] || !(shy || idle) || !(shy || pauses) || w.def(self.def).flat) return;
  const glm::vec2 way = norm(king.pos - self.pos, {0, 1});
  in.aim = self.pos + (glm::vec2(way.y, -way.x) * m.strafe - way * .25f) * 5.f;
}
void World::Ops::preside(const Fighter& self, const Fighter& foe, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const uint32_t luck = blend(uint32_t(w.tick_ / 20), uint32_t(self.id), 3);
  if (self.scripting > 0) {                      // what the other one could do next is worth the most
    for (int s = Slot::Skill; s < kInputSlots; ++s) in.hold[s] = false;
    const Fighter& whom = w.fighters_[size_t(self.scriptFor)];
    constexpr float kReads[] = {1.4f, .8f, .5f, .25f};                 // seconds
    if (self.scripting > me.court.choose - kReads[size_t(m.level)]) return;
    int best = 0;
    float most = -1;
    for (int s = Slot::Skill; s < kInputSlots; ++s) {
      if (!w.scriptable(whom, s)) continue;
      const float worth = (w.ready(whom, s) ? 1.f : std::max(0.f, .5f - w.wait(whom, s) * .1f)) + (s == Slot::Dash ? .15f : s == Slot::Ult ? .25f : 0.f) + float(blend(luck, uint32_t(s), 1) & 255) / 255 * .6f;
      if (worth > most) most = worth, best = s;
    }
    if (best) in.hold[best] = !m.held[best];
    return;
  }
  if (self.castSlot >= 0 || !m.visible || self.stunned > 0) return;
  const float dist = glm::distance(self.pos, foe.pos), health = self.health / w.most(self);
  const glm::vec2 to = norm(m.seenPos - self.pos, dirOf(self.facing));
  for (int s = Slot::Skill; s < kInputSlots; ++s) {
    const AbilityDef& a = w.ability(self, s);
    if (!a.exists() || !w.ready(self, s) || m.held[s] || in.hold[Slot::Dash]) continue;
    for (const Effect& e : a.effects) {
      bool now = false;
      glm::vec2 aim = m.seenPos;
      if (e.kind == EffectKind::Script) now = m.skill && dist < e.range * .85f && foe.id == m.target && w.scripted(foe) == 0;
      if (e.kind == EffectKind::Mask) {          // for a blow that is on its way
        now = foe.castSlot == Slot::Attack && dist < 9 && w.beholds(foe, self) > 0;
        for (const Projectile& p : w.projectiles_) now |= p.team != self.team && glm::distance(p.pos, self.pos) < p.effect.speed * .3f && glm::dot(p.vel, self.pos - p.pos) > 0;
        now &= m.skill;
      }
      const ThingDef* k = e.kind == EffectKind::Place && e.index >= 0 ? &me.things[size_t(e.index)] : nullptr;
      if (k && k->veil > 0) now = m.skill && dist > 3.5f && (health < .6f || self.reload > 0) && (luck & 3) == 0, aim = self.pos + to * std::min(e.range, dist * .45f);
      if (k && k->stage) now = m.skill && dist < e.range + 2 && (foe.madness > .3f || health < .5f), aim = self.pos + to * std::min(e.range, dist * .8f);
      if (!now) continue;
      in.hold[s] = true, in.aim = aim;
      return;
    }
  }
}
}  // namespace vor
