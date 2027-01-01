#include "ops.h"
#include <algorithm>
#include <cmath>
// A deck of cards: how it is put together, drawn and added to, what a card asks for, and the thrown cards that grow in the air.
namespace vor {
namespace {
constexpr float kEps = 1e-4f, kGrowPress = .3f, kToss = 9;   // kToss: a push this hard throws somebody off a card
constexpr float kLeapTurn = .45f;                            // radians: this close to the way they run counts as running towards a card
}

// ---- what a card asks for
bool World::pays(const Fighter& f, const std::vector<int>& needed, int keep, Price* what) const {
  Price p;
  const auto give = [&](bool (*of)(const World&, const Fighter&, int), int which) {   // of several the one that will be gone first anyway
    const Fighter* best = nullptr;
    for (const Fighter& c : fighters_) {
      if (c.owner != f.id || c.act == Act::Dead || c.entering > 0 || def(c.def).summon.boss || !of(*this, c, which)) continue;
      if (std::find(p.creatures.begin(), p.creatures.end(), c.id) != p.creatures.end()) continue;
      if (!best || c.life < best->life) best = &c;
    }
    if (best) p.creatures.push_back(best->id);
    return best != nullptr;
  };
  for (const int n : needed) if (n >= 0 && !give([](const World&, const Fighter& c, int d) { return c.def == d; }, n)) return false;   // the exact ones first
  for (const int n : needed) if (n <= OfThing) {
    const Thing* t = atHand(f, OfThing - n);
    if (!t) return false;
    p.things.push_back(t->id);
  }
  for (const int n : needed) if (n <= OfKind && n > OfThing && !give([](const World& w, const Fighter& c, int d) { return w.def(c.def).summon.tribe == OfKind - d; }, n)) return false;
  for (const int n : needed) {
    if (n == AnyCreature && !give([](const World&, const Fighter&, int) { return true; }, 0)) return false;
    if (n == OneTrap) {
      const Thing* oldest = nullptr;
      for (const Thing& t : things_)
        if (!t.gone && t.owner == f.id && t.uses == 0 && kind(t).group == "trap" && std::find(p.things.begin(), p.things.end(), t.id) == p.things.end() && (!oldest || t.age > oldest->age)) oldest = &t;
      if (!oldest) return false;
      p.things.push_back(oldest->id);
    }
  }
  const auto cards = std::count(needed.begin(), needed.end(), int(OneCard));
  bool kept = false;
  for (const uint8_t c : f.hand) {
    if (int(p.cards.size()) >= cards) break;
    if (c == keep && !kept) { kept = true; continue; }
    p.cards.push_back(c);
  }
  if (int(p.cards.size()) < cards) return false;
  if (what) *what = std::move(p);
  return true;
}
bool World::affords(const Fighter& f, int slot, int pick) const {
  const AbilityDef& a = def(f.def).ability(slot, pick);
  if (std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Detonate; }) && !std::any_of(projectiles_.begin(), projectiles_.end(), [&](const Projectile& p) { return bursts(f, p); })) return false;
  if (swarms(f) && std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Hatch; }) && bodies(f) >= def(f.self).swarm.most) return false;
  if (swarms(f) && std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Post; }) && bodies(f) < 2) return false;      // nobody to send
  return a.needed.empty() || pays(f, a.needed, a.found > 0 ? slot * kCarried + pick : int(kNoCard));
}
bool World::sooner(const Fighter& f, int slot) const {
  const AbilityDef& a = ability(f, slot);
  return !a.sooner.empty() && pays(f, a.sooner);
}

// ---- the deck
// Not more copies than allowed, and nothing whose own creature isn't in the deck.
bool World::fits(const Fighter& f, int code) const {
  const CharacterDef& d = def(f.def);
  if (std::count(f.library.begin(), f.library.end(), uint8_t(code)) >= d.deck.copies) return false;
  for (const int n : d.ability(code / kCarried, code % kCarried).needed) {
    if ((n < 0 && n > OfKind) || n <= OfThing) continue;
    const bool there = std::any_of(f.library.begin(), f.library.end(), [&](uint8_t c) {
      const std::vector<Effect>& e = d.ability(c / kCarried, c % kCarried).effects;
      return std::any_of(e.begin(), e.end(), [&](const Effect& each) { return each.kind == EffectKind::Summon && each.index >= 0 && (each.index == n || (n <= OfKind && def(each.index).summon.tribe == OfKind - n)); });
    });
    if (!there) return false;
  }
  return true;
}
int World::Ops::another(const Fighter& f, int slot, const uint8_t* besides, int count) {
  const DeckDef& d = w.def(f.def).deck;
  float weights[64]{};
  const int n = std::min(int(d.cards.size()), int(std::size(weights)));
  float all = 0;
  for (int i = 0; i < n; ++i) {
    const DeckDef::Card& c = d.cards[size_t(i)];
    const bool taken = std::any_of(besides, besides + count, [&](uint8_t each) { return each == c.code; });
    weights[i] = taken || (slot >= 0 && c.code / kCarried != slot) || !w.fits(f, c.code) ? 0.f : c.weight;
    all += weights[i];
  }
  return all > 0 ? d.cards[size_t(roll(weights, n))].code : -1;
}
void World::Ops::gather(Fighter& f) {
  const DeckDef& d = w.def(f.def).deck;
  f.library.clear();
  for (int s = 0; s < kInputSlots; ++s)
    for (int i = 0; i < d.start[s]; ++i) if (const int c = another(f, s); c >= 0) f.library.push_back(uint8_t(c));
}
void World::Ops::shuffle(Fighter& f) {
  const CharacterDef& d = w.def(f.def);
  f.hand.clear();
  for (int s = Slot::Skill; s < kInputSlots; ++s) for (uint8_t& n : f.bag[s]) n = 0;
  f.pile = f.library;
  const auto mix = [&] { for (size_t i = f.pile.size(); i > 1; --i) std::swap(f.pile[i - 1], f.pile[std::min(i - 1, size_t(random() * float(i)))]); };
  mix();
  // Nobody has to start without a creature they can call at once.
  const auto plain = [&](uint8_t c) { const AbilityDef& a = d.ability(c / kCarried, c % kCarried); return a.needed.empty() && a.effects.front().kind == EffectKind::Summon; };
  const size_t top = f.pile.size() - std::min(f.pile.size(), size_t(d.deck.opening));
  if (std::none_of(f.pile.begin() + std::ptrdiff_t(top), f.pile.end(), plain))
    if (const auto it = std::find_if(f.pile.begin(), f.pile.end(), plain); it != f.pile.end()) std::iter_swap(it, f.pile.end() - 1);
  for (int i = 0; i < d.deck.opening; ++i) drawCard(f);
  f.draw = d.deck.every, f.draft = d.deck.first, f.marked = 0;
  std::fill(std::begin(f.offer), std::end(f.offer), kNoCard);
}
void World::Ops::drawCard(Fighter& f) {
  const CharacterDef& d = w.def(f.def);
  if (int(f.hand.size()) >= d.deck.hand) return;
  if (f.pile.empty()) {                          // what isn't in the hand is shuffled again
    f.pile = f.library;
    for (const uint8_t c : f.hand) if (const auto it = std::find(f.pile.begin(), f.pile.end(), c); it != f.pile.end()) f.pile.erase(it);
    for (size_t i = f.pile.size(); i > 1; --i) std::swap(f.pile[i - 1], f.pile[std::min(i - 1, size_t(random() * float(i)))]);
  }
  if (f.pile.empty()) return;
  const uint8_t c = f.pile.back();
  const int slot = c / kCarried, pick = c % kCarried;
  f.pile.pop_back();
  f.hand.push_back(c);
  ++f.bag[slot][pick];
  if (!w.owns(f, slot, f.pick[slot])) f.pick[slot] = uint8_t(pick);
  Event& ev = emit(EventKind::Drew, f, dirOf(f.facing), slot);
  ev.def = f.def, ev.pick = pick, ev.amount = float(f.hand.size());
}
void World::Ops::discard(Fighter& f, uint8_t c, bool used) {
  const int slot = c / kCarried, pick = c % kCarried;
  const auto it = std::find(f.hand.begin(), f.hand.end(), c);
  if (it == f.hand.end()) return;
  f.hand.erase(it);
  if (f.bag[slot][pick] > 0) --f.bag[slot][pick];
  if (!w.owns(f, slot, f.pick[slot])) cycle(f, slot, 1);
  if (used) return;
  Event& ev = emit(EventKind::Discarded, f, dirOf(f.facing), slot);
  ev.def = f.def, ev.pick = pick, ev.amount = float(f.hand.size());
}

// Drawing goes on while there is room in the hand. An offer waits for a while, then the marked card is taken.
void World::Ops::cards(Fighter& f, const Input& in) {
  const DeckDef& d = w.def(f.def).deck;
  Memory& m = w.memory_[size_t(f.id)];
  if (!d.exists()) return;
  const bool let = m.drafted && !in.draft;
  m.drafted = in.draft;
  if (f.offered()) {
    int n = 0;
    while (n < kOffered && f.offer[n] != kNoCard) ++n;
    if (in.draft && in.turn != 0) f.marked = uint8_t((f.marked + n + (in.turn > 0 ? 1 : -1)) % n);
    if (w.phase_ == Phase::Fighting) f.draft -= kStep;
    if (let || f.draft <= 0) {
      const uint8_t c = f.offer[f.marked];
      if (int(f.library.size()) < d.most) f.library.push_back(c), f.pile.push_back(c);   // the very next one to be drawn
      std::fill(std::begin(f.offer), std::end(f.offer), kNoCard);
      f.draft = d.offer, f.marked = 0;
      Event& ev = emit(EventKind::Drafted, f, dirOf(f.facing), c / kCarried);
      ev.def = f.def, ev.pick = c % kCarried, ev.amount = float(f.library.size());
    }
  } else if (int(f.library.size()) < d.most && w.phase_ != Phase::RoundOver && w.phase_ != Phase::Shop && (f.draft -= kStep) <= 0) {
    uint8_t found[kOffered];
    int n = 0;
    for (; n < kOffered; ++n) { const int c = another(f, -1, found, n); if (c < 0) break; found[n] = uint8_t(c); }
    f.draft = n > 0 ? d.decide : d.offer;
    std::copy(found, found + n, f.offer);
    if (n > 0) emit(EventKind::Offered, f, dirOf(f.facing)).amount = float(n);
  }
  if (w.phase_ != Phase::Fighting || int(f.hand.size()) >= d.hand) return;
  if ((f.draw -= kStep) > 0) return;
  f.draw += d.every;
  drawCard(f);
}

// ---- cards that hang in the air
Thing* World::Ops::hanging(const Fighter& f, int id) const {
  const GrowDef& g = w.def(f.def).grow;
  if (id > 0 && g.exists()) for (Thing& t : w.things_) if (t.id == id && !t.gone && t.owner == f.id && t.def == f.def && t.kind == g.kind) return &t;
  return nullptr;
}
bool World::piles(const Fighter& f) const {
  const GrowDef& g = def(f.def).grow;
  return f.growing <= g.cooldown - g.sooner && std::any_of(things_.begin(), things_.end(), [&](const Thing& t) { return t.owner == f.id && t.def == f.def && t.kind == g.kind && !t.gone && t.level < g.most; });
}
void World::Ops::grow(Fighter& f, const Input& in) {
  const GrowDef& g = w.def(f.def).grow;
  Memory& m = w.memory_[size_t(f.id)];
  if (!g.exists() || g.kind < 0) { f.foothold = 0; return; }
  f.growing = std::max(0.f, f.growing - kStep);
  if (in.grow && !m.grew) m.grow = kGrowPress; else m.grow = std::max(0.f, m.grow - kStep);
  m.grew = in.grow;
  if (m.grow > 0 && (f.growing <= 0 || w.piles(f)) && w.phase_ == Phase::Fighting && f.stunned <= 0) {
    Projectile* last = nullptr;                  // the newest that has left the hand
    for (Projectile& p : w.projectiles_) if (p.owner == f.id && p.slot == Slot::Attack && p.travelled > .9f) last = &p;
    if (last) {
      Thing* under = nullptr;
      for (Thing& t : w.things_)
        if (hanging(f, t.id) == &t && t.level < g.most && glm::distance(t.pos, last->pos) <= g.stack && (!under || glm::distance(t.pos, last->pos) < glm::distance(under->pos, last->pos))) under = &t;
      if (!under && f.growing > 0) return foothold(f, in);      // so soon only onto another one
      if (under) {
        ++under->level;
        under->health = w.kind(*under).health, under->age = w.kind(*under).arm, under->uses = 0;
        spring(*under, f.id);
      } else {
        under = put(f, g.kind, last->pos, angleOf(norm(last->vel, dirOf(f.facing))), Slot::Attack);
      }
      w.projectiles_.erase(w.projectiles_.begin() + (last - w.projectiles_.data()));
      m.grow = 0, f.growing = g.cooldown;
      Event& ev = emit(EventKind::Grown, f, dirOf(f.facing), Slot::Attack);
      ev.other = under->id, ev.pos = under->pos, ev.amount = float(under->level);
    }
  }
  foothold(f, in);
}
// Where a jump would lead.
void World::Ops::foothold(Fighter& f, const Input& in) {
  const GrowDef& g = w.def(f.def).grow;
  f.foothold = 0;
  float best = 1e9f;
  for (const Thing& t : w.things_) {
    if (t.id == f.perch || hanging(f, t.id) != &t) continue;
    const glm::vec2 to = t.pos - f.pos;
    const float far = glm::length(to), off = glm::distance(in.aim, t.pos);
    const bool towards = f.perch == 0 && glm::length(in.move) > .1f && far > .2f && glm::dot(in.move / glm::length(in.move), to / far) > cosOf(kLeapTurn);
    if (far > g.reach || (off > g.near && !towards)) continue;
    if (const float score = off > g.near ? 100 + far : off; score < best) best = score, f.foothold = t.id;
  }
}
// What a bot does with new cards and with the ones that hang in the air. The rest of its moves come from think().
void World::Ops::play(const Fighter& self, Input& in) {
  const CharacterDef& me = w.def(self.def);
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting) return;
  if (self.offered() && self.draft < me.deck.decide - 1.2f) {      // after a look: the one it has the fewest of
    int want = 0;
    const auto copies = [&](int i) { return std::count(self.library.begin(), self.library.end(), self.offer[i]); };
    for (int i = 1; i < kOffered; ++i) if (self.offer[i] != kNoCard && copies(i) < copies(want)) want = i;
    in.draft = self.marked != want || !m.drafted;
    in.turn = self.marked != want ? 1 : 0;
  }
  if (self.stunned > 0 || m.target < 0 || me.coil.exists()) return;      // slither() does it all
  if (me.bell.exists()) return toll(self, in);
  if (m.task < 0) fence(self, in);
  if (m.visible && m.task < 0) direct(self, in), scheme(self, in);
  if (!me.grow.exists()) return;
  const glm::vec2 to = m.seenPos - self.pos;
  const float dist = glm::length(to), health = self.health / w.most(self);
  if (self.perch > 0) {                          // throws from up there for a while, then comes down on somebody
    const Thing* on = hanging(self, self.perch);
    const bool ends = !on || on->health < w.kind(*on).health * .4f || on->since > w.kind(*on).lingers - .3f;
    if (m.task < 0 && self.castSlot < 0 && (ends || (m.perched > 1.f && m.visible && dist < 6.5f))) in.aim = m.seenPos + m.seenVel * .4f, in.hold[Slot::Dash] = !m.held[Slot::Dash];
    return;
  }
  if (self.growing <= 0 && m.visible)
    for (const Projectile& p : w.projectiles_) {
      if (p.owner != self.id || p.slot != Slot::Attack || p.travelled < 1.f) continue;
      const bool shoves = dist < 3.2f && glm::distance(p.pos, m.seenPos) < 2.2f, climbs = m.skill && dist > 3 && p.travelled > 1.8f && p.travelled < 3.6f;
      if (shoves || climbs) in.grow = !m.grew;
    }
  if (self.castSlot >= 0 || m.task >= 0 || !m.visible || (dist > 5 && health > .5f && !m.skill)) return;
  for (const Thing& t : w.things_)
    if (hanging(self, t.id) == &t && glm::distance(t.pos, self.pos) < me.grow.reach * .9f && t.since < 3) { in.aim = t.pos, in.hold[Slot::Dash] = !m.held[Slot::Dash]; break; }
}

void World::Ops::perch(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  if (f.perch == 0) { m.perched = 0; return; }
  Thing* t = hanging(f, f.perch);
  if (t && glm::length(f.knock) < kToss) {
    f.pos = t->pos, f.vel = {0, 0}, f.lift = t->level, f.air = kStep;
    t->since += kStep;                           // it wears out twice as fast under somebody's weight
    m.perched += kStep;
    return;
  }
  f.perch = 0, f.lift = 0, f.air = 0;
  if (const float width = w.def(f.def).width(); overlaps(w.ground(), f.pos, width - .02f, true)) f.pos = freeSpot(w.ground(), f.pos, width);
}
}  // namespace vor
