#include "ops.h"
#include <algorithm>
#include <cmath>
#include <functional>
namespace vor {
namespace {
constexpr float kDt = World::kStep;
constexpr float kFresh = .7f, kGuess = 6;       // by ear: a noise older than this many seconds says little; nobody is thought to run faster than this
glm::vec2 turned(glm::vec2 v, float a) { return {v.x * cosOf(a) + v.y * sinOf(a), v.y * cosOf(a) - v.x * sinOf(a)}; }

// What an ability is good for, read from its effects, so that bots can play any character file.
struct Use {
  float reach = 0, delay = 0, speed = 0;
  bool needsSight = true, harms = false;
  float arrival(float dist) const { return delay + (speed > 0 ? dist / speed : 0); }
};
// Moves that are more than a blow, and when they are good.
enum class Purpose { Blow, Wall, Perch, Hide, Trap, Ring, Watch, Hurry, Chest, Call, Change, Flash, Mend, Listen, Draw, Piece, Shot, Rouse, Bore, Own, Flight, Gate, Switch };   // Own: has a moment of its own, see Ops::scheme; Gate: a portal; Switch: takes out another weapon
// How far a bot thinks an effect gets. A shot that only gets weaker is good until it has lost half of what it can lose.
float goodFor(const Effect& e) { return e.drop.exists() ? std::min(e.range, (e.drop.from + e.drop.to) * .5f) : e.range; }
// What counts of an ability: of a song that is what its keys do, not how it begins.
std::vector<Effect> gist(const AbilityDef& a) {
  std::vector<Effect> all;
  for (const std::vector<Effect>& key : a.song.keys) all.insert(all.end(), key.begin(), key.end());
  return all;
}
struct Special { Purpose purpose = Purpose::Blow; float range = 0, amount = 0; int thing = -1; bool heals = false; };
Special specialOf(const CharacterDef& d, const AbilityDef& a) {
  float range = 0;
  if (a.song.exists()) {
    float heals = 0;
    const std::vector<Effect> all = gist(a);
    for (const Effect& e : all) range = std::max(range, goodFor(e) + (e.kind == EffectKind::AreaBurst ? e.radius : 0.f)), heals += e.heal;
    return heals > 0 ? Special{Purpose::Mend, 0, heals / 3 * a.song.notes / 8, -1, true} : Special{Purpose::Blow, range, 0, -1};
  }
  for (const Effect& e : a.effects) if (e.kind == EffectKind::Reap || e.kind == EffectKind::Script || e.kind == EffectKind::Mask || e.answer > 0) return {Purpose::Own, e.range, 0, -1};
  if (!a.needed.empty() && a.needed.front() <= OfThing) return {Purpose::Own, 0, 0, -1};
  for (const Effect& e : a.effects) {
    range = std::max(range, goodFor(e));
    const int thing = e.kind == EffectKind::Place || e.kind == EffectKind::Trigger || e.kind == EffectKind::Lob ? e.index : -1;
    if (e.kind == EffectKind::Summon) return {Purpose::Call, e.range, 0, -1};
    if (e.kind == EffectKind::Become) return {Purpose::Change, 0, 0, -1};
    if (e.kind == EffectKind::Rift) return {Purpose::Flight, 0, 0, -1};
    if (e.kind == EffectKind::SwapWeapon && &a != &d.abilities[Slot::Ult]) return {Purpose::Switch, 0, 0, -1};
    if (e.kind == EffectKind::Trigger) return {Purpose::Flash, 0, 0, thing};
    if (thing >= 0) {
      const ThingDef& k = d.things[size_t(thing)];
      if (!k.roll.empty()) return {Purpose::Own, e.range, 0, thing};
      if (k.veil > 0 || k.stage) return {Purpose::Own, e.range, 0, thing};
      if (k.portal) return {Purpose::Gate, e.range, 0, thing};
      if (k.orders.exists()) return {Purpose::Piece, e.range, 0, thing};
      if (k.smoke > 0) return {Purpose::Hide, e.range, 0, thing};
      if (!k.walls.empty()) return {Purpose::Wall, e.range, 0, thing};
      if (!k.loot.empty()) return {Purpose::Chest, e.range, 0, thing};
      if (k.sight > 0 || k.glare.exists()) return {Purpose::Watch, e.range, 0, thing};
      if (k.quick > 0 && k.damage <= 0) return {Purpose::Hurry, e.range, 0, thing};
      if (k.effects.empty() && k.damage <= 0 && k.slow <= 0 && k.haste <= 0 && k.boost <= 0 && !k.hides && !k.own) continue;   // only there to be looked at
      if (k.follows) return {Purpose::Ring, k.area, 0, thing};
      if (k.haste > 0 || k.boost > 0 || k.hides || k.own) return {Purpose::Perch, e.range, 0, thing};
      return {Purpose::Trap, e.range, 0, thing};
    }
    if (e.kind == EffectKind::Aid && e.cards > 0) return {Purpose::Draw, 0, 0, -1};
    if (e.kind == EffectKind::Aid && (e.heal > 0 || e.shield > 0)) return {Purpose::Mend, 0, e.heal > 0 ? e.heal : e.shield, -1, e.heal > 0};
    if (e.kind == EffectKind::Aid && e.bore > 0) return {Purpose::Bore, 0, 0, -1};
    if (e.kind == EffectKind::Aid && e.damage <= 0 && !e.apply.empty()) return {Purpose::Rouse, 0, 0, -1};
    if (e.kind == EffectKind::Aid && e.hear > 0) return {Purpose::Listen, 0, 0, -1};
  }
  return {a.rest > 0 ? Purpose::Shot : Purpose::Blow, range, 0, -1};
}
Use useOf(const AbilityDef& a, bool enraged = false, const Extent& by = {}) {
  Use u;
  float leap = 0;                              // how far the fighter itself goes first
  const std::vector<Effect> song = gist(a);
  for (const Effect& e : a.song.exists() ? song : a.keepsTime() ? a.sharp : a.list(enraged)) {
    if (e.toAim && e.kind == EffectKind::Dash) leap = e.range * by.range;
    if (e.damage <= 0 && e.stun <= 0 && e.slow <= 0 && e.blind <= 0 && e.burn <= 0) continue;
    float reach = goodFor(e) * by.range;
    if (e.kind == EffectKind::Lob) reach += e.radius * by.size * .4f;
    if (e.kind == EffectKind::MeleeCone) reach += .3f;
    if (e.kind == EffectKind::AreaBurst) reach += e.radius * by.size * .6f + leap;
    if (e.count > 1 && e.apart <= 0) reach *= .6f;             // a spread of pellets only counts from close by
    if (e.kind == EffectKind::Dash && !e.hitOnPass) continue;
    if (u.harms && reach <= u.reach) continue;
    const bool flies = e.kind == EffectKind::Projectile || e.kind == EffectKind::Lob;
    u = {reach, e.at + e.fuse, flies ? e.speed : 0.f, (e.kind != EffectKind::AreaBurst || e.range <= 0) && !e.through, true};
  }
  return u;
}
float dashRange(const AbilityDef& a) {
  float r = 0;
  for (const Effect& e : a.effects)
    if (e.kind == EffectKind::Dash) r = std::max(r, e.range);
  return r;
}
}  // namespace

void World::Ops::buildGrid(Fixed& f) {
  float radius = .3f;
  for (const CharacterDef& d : f.defs) if (!d.summon.flies) radius = std::max(radius, d.width());
  f.gridCell = std::max(.4f, std::max(f.arena.half.x, f.arena.half.y) / 128.f);
  f.gridW = std::max(1, int(std::ceil(2 * f.arena.half.x / f.gridCell)));
  f.gridH = std::max(1, int(std::ceil(2 * f.arena.half.y / f.gridCell)));
  f.grid.assign(size_t(f.gridW) * size_t(f.gridH), 0);
  for (int y = 0; y < f.gridH; ++y)
    for (int x = 0; x < f.gridW; ++x) {
      const glm::vec2 c = (glm::vec2(float(x), float(y)) + .5f) * f.gridCell - f.arena.half;
      f.gridRoom = radius + .04f;
      f.grid[size_t(y * f.gridW + x)] = !overlaps({f.arena, nullptr, &f.walls}, c, radius + .04f, true);
    }
  // Where one can get to from the first spawn, in the order of the grid.
  if (f.arena.spawns.empty()) return;
  const auto centre = [&](int i) { return (glm::vec2(float(i % f.gridW), float(i / f.gridW)) + .5f) * f.gridCell - f.arena.half; };
  int start = -1;
  for (int i = 0; i < int(f.grid.size()); ++i)
    if (f.grid[size_t(i)] && (start < 0 || glm::distance(centre(i), f.arena.spawns[0]) < glm::distance(centre(start), f.arena.spawns[0]))) start = i;
  if (start < 0) return;
  std::vector<uint8_t> seen(f.grid.size(), 0);
  std::vector<int> todo{start};
  seen[size_t(start)] = 1;
  while (!todo.empty()) {
    const int i = todo.back(), x = i % f.gridW, y = i / f.gridW;
    todo.pop_back();
    for (const auto& [nx, ny] : {std::pair{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}}) {
      if (nx < 0 || ny < 0 || nx >= f.gridW || ny >= f.gridH) continue;
      if (const size_t n = size_t(ny * f.gridW + nx); f.grid[n] && !seen[n]) seen[n] = 1, todo.push_back(int(n));
    }
  }
  for (size_t i = 0; i < seen.size(); ++i) if (seen[i]) f.open.push_back(centre(int(i)));
}

// Where to walk next to get to `to` around the cover: the farthest point of the grid path that can be reached in a line.
glm::vec2 World::Ops::waypoint(glm::vec2 from, glm::vec2 to, float radius) const {
  const int gw = w.fixed_->gridW, gh = w.fixed_->gridH;
  const std::vector<uint8_t>& arena = w.fixed_->grid;
  // Kept from call to call, as clearing it all would take longer than the search. Only what bears the number of this one counts.
  struct Cell { uint32_t seen = 0, shut = 0, cleared = 0; int cost = 0, to = -1; };
  thread_local std::vector<Cell> cells;
  thread_local uint32_t now = 0;
  if (cells.size() != arena.size() || now == ~0u) cells.assign(arena.size(), {}), now = 0;
  ++now;
  const auto centre = [&](int i) { return (glm::vec2(float(i % gw), float(i / gw)) + .5f) * w.fixed_->gridCell - w.arena().half; };
  // The grid knows the arena; what was built since is added here.
  for (const Wall& each : w.built_) {
    const float size = (each.circle ? each.half.x : glm::length(each.half)) + radius + .06f;
    const glm::vec2 lo = (each.center - size + w.arena().half) / w.fixed_->gridCell, hi = (each.center + size + w.arena().half) / w.fixed_->gridCell;
    glm::vec2 n;
    for (int y = std::max(0, int(lo.y)); y <= std::min(gh - 1, int(hi.y)); ++y)
      for (int x = std::max(0, int(lo.x)); x <= std::min(gw - 1, int(hi.x)); ++x)
        if (penetration(each, centre(y * gw + x), radius + .06f, n) > 0) cells[size_t(y * gw + x)].shut = now;
  }
  for (const int i : w.cleared_) cells[size_t(i)].cleared = now;       // and where a wall has been broken
  const auto free = [&](int i) { return (arena[size_t(i)] || cells[size_t(i)].cleared == now) && cells[size_t(i)].shut != now; };
  const auto cellAt = [&](glm::vec2 p) {
    const glm::vec2 g = (p + w.arena().half) / w.fixed_->gridCell;
    const int cx = std::clamp(int(g.x), 0, gw - 1), cy = std::clamp(int(g.y), 0, gh - 1);
    int best = -1;
    float bestD = 1e9f;
    for (int y = std::max(0, cy - 3); y <= std::min(gh - 1, cy + 3); ++y)
      for (int x = std::max(0, cx - 3); x <= std::min(gw - 1, cx + 3); ++x) {
        const int i = y * gw + x;
        if (!free(i)) continue;
        float d = glm::distance(centre(i), p);
        if (d >= bestD) continue;
        if (sweepCircle(w.ground(), p, centre(i), radius * .5f, true).hit) d += 10;  // not through a wall
        if (d < bestD) best = i, bestD = d;
      }
    return best;
  };
  const int start = cellAt(from), goal = cellAt(to);
  if (start < 0 || goal < 0) return to;

  constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  const auto next = [&](int i, int k) {
    const int x = i % gw + kDx[k], y = i / gw + kDy[k];
    if (x < 0 || y < 0 || x >= gw || y >= gh || !free(y * gw + x)) return -1;
    if (k >= 4 && (!free(i / gw * gw + x) || !free(y * gw + i % gw))) return -1;  // no cut corners
    return y * gw + x;
  };
  // Whoever is shut in, by things that were built around them for example, would have the whole arena searched in vain: a look around from there first.
  constexpr size_t kPocket = 96;
  int pocket[kPocket + 8] = {start};
  size_t known = 1;
  for (size_t at = 0; at < known && known < kPocket; ++at)
    for (int k = 0; k < 4; ++k)
      if (const int n = next(pocket[at], k); n >= 0 && std::find(pocket, pocket + known, n) == pocket + known) pocket[known++] = n;
  if (known < kPocket && std::find(pocket, pocket + known, goal) == pocket + known) return to;
  // From the goal, so that every cell on the way knows the next one. The ones towards the start come first.
  const int sx = start % gw, sy = start / gw;
  const auto ahead = [&](int i) { const int x = std::abs(i % gw - sx), y = std::abs(i / gw - sy); return 10 * std::max(x, y) + 4 * std::min(x, y); };
  const auto later = std::greater<std::pair<int, int>>();
  thread_local std::vector<std::pair<int, int>> open;
  open.clear();
  cells[size_t(goal)].seen = now, cells[size_t(goal)].cost = 0, cells[size_t(goal)].to = -1;
  open.push_back({ahead(goal), goal});
  bool found = false;
  while (!open.empty()) {
    std::pop_heap(open.begin(), open.end(), later);
    const auto [all, i] = open.back();
    open.pop_back();
    if (i == start) { found = true; break; }
    const int c = cells[size_t(i)].cost;
    if (all > c + ahead(i)) continue;
    for (int k = 0; k < 8; ++k) {
      const int n = next(i, k), nc = c + (k < 4 ? 10 : 14);
      if (n < 0) continue;
      Cell& cell = cells[size_t(n)];
      if (cell.seen == now && nc >= cell.cost) continue;
      cell.seen = now, cell.cost = nc, cell.to = i;
      open.push_back({nc + ahead(n), n}), std::push_heap(open.begin(), open.end(), later);
    }
  }
  if (!found) return to;
  glm::vec2 best = centre(start);
  for (int i = start, guard = 0; i != goal && guard < 40; ++guard) {
    i = cells[size_t(i)].to;
    if (i < 0) break;
    if (guard == 0 || !sweepCircle(w.ground(), from, centre(i), radius, true).hit) best = centre(i);
  }
  return best;
}

// The weapon that does the most from this far away.
int World::Ops::favourite(const Fighter& self, float dist) {
  const CharacterDef& me = w.def(self.def);
  int best = self.pick[Slot::Attack];
  float most = 0;
  for (int i = 0; i < me.choices(Slot::Attack); ++i) {
    const AbilityDef& a = me.ability(Slot::Attack, i);
    const Use u = useOf(a);
    const int left = i == self.pick[Slot::Attack] ? self.shells : self.magazine[i & 7];
    if (!u.harms || (a.shells > 0 && left <= 0) || !w.owns(self, Slot::Attack, i) || !a.chosen()) continue;
    float damage = 0;
    for (const Effect& e : a.effects) damage += e.damage * float(e.count) * w.strength(self, Slot::Attack, i);
    float worth = damage / std::max(a.cooldown, a.castTime + a.recover) / (1 + 1.5f * u.arrival(dist));
    worth *= dist < u.reach * .9f ? 1.f : dist < u.reach * 1.4f ? .45f : .1f;
    if (u.reach > 6 && dist < 2.5f) worth *= .7f;
    worth *= i == self.pick[Slot::Attack] ? 1.15f : random(.75f, 1.1f);
    if (worth > most) most = worth, best = i;
  }
  return best;
}

// Whether now is the time for one of the moves that aren't blows, and where.
void World::Ops::plan(const Fighter& self, const Fighter& foe, float dist, bool sight) {
  Memory& m = w.memory_[size_t(self.id)];
  const CharacterDef& me = w.def(self.def);
  const float health = self.health / me.health;
  const glm::vec2 dir = norm(m.seenPos - self.pos, dirOf(self.facing));
  int busy = 0;
  for (const int s : {int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3), int(Slot::Ult)}) busy += self.cooldown[s] > 2.5f;
  float most = .5f;
  for (const int s : {int(Slot::Ult), int(Slot::Skill), int(Slot::Skill2), int(Slot::Skill3)}) {
    if (!me.abilities[s].exists()) continue;
    const int now = w.choice(self, s);
    if (me.ability(s, now).free()) continue;     // a second press has its own moment, see play()
    for (int i = 0; i < me.choices(s); ++i) {
      const AbilityDef& a = me.ability(s, i);
      const bool waits = w.wait(self, s, i) > 0;
      if (!a.chosen() || (a.wields && w.away(self)) || (now >= me.choices(s) && i != now) || !w.owns(self, s, i) || !w.affords(self, s, i)) continue;
      if (waits && (a.sooner.empty() || !w.pays(self, a.sooner))) continue;
      const Extent by = w.extent(self, s);
      Special p = specialOf(me, a);
      p.range *= p.purpose == Purpose::Ring ? by.size : by.range;
      const ThingDef* k = p.thing >= 0 ? &me.things[size_t(p.thing)] : nullptr;
      float worth = 0;
      glm::vec2 aim = self.pos + dir * std::min(p.range, dist);
      switch (p.purpose) {
        case Purpose::Blow: case Purpose::Own: break;
        case Purpose::Shot: {
          const Use u = useOf(a, false, by);
          if (m.visible && sight && dist < u.reach * .8f && dist > 2) worth = .85f, aim = m.seenPos + m.seenVel * (u.arrival(dist) * m.lead);
          break;
        }
        case Purpose::Wall: if (m.visible && sight && dist > 4) { worth = (health < .5f ? .9f : .55f) + (self.reload > 0 ? .25f : 0.f) - (k->walls.front().low ? .1f : 0.f); aim = self.pos + dir * std::min(p.range, 2.2f); } break;
        case Purpose::Perch:
          if (k->own) { if (dist > 6) worth = .6f, aim = self.pos + dir * 1.2f; }
          else if (k->hides) { if (health < .55f && dist > 4) worth = .65f, aim = self.pos; }
          else if (k->boost > 0) { if (m.visible && dist > 4) worth = .7f, aim = self.pos + dir * .6f; }
          else if (dist > 6) worth = .6f, aim = self.pos + dir * 1.5f;
          break;
        case Purpose::Hide: if (m.visible && health < .5f && dist > 2.5f) worth = .8f, aim = self.pos + dir * std::min(p.range, dist * .5f); break;
        case Purpose::Trap:
          if (m.visible && dist < p.range + 2.5f) worth = .85f;
          if (k->fuse > 0) aim = m.seenPos + m.seenVel * .6f; else aim = self.pos + dir * std::min(p.range, std::max(1.2f, dist * .6f));
          break;
        case Purpose::Ring: if (m.visible && dist < 4) worth = .9f; break;
        case Purpose::Watch: {
          int mine = 0;
          for (const Thing& t : w.things_) mine += t.owner == self.id && t.def == self.def && t.kind == p.thing;
          if (mine < k->limit) worth = m.visible ? .55f : .8f;
          break;
        }
        case Purpose::Hurry: if (busy >= 2) worth = .75f, aim = self.pos + dir; break;
        case Purpose::Chest: if (dist > 4 || !m.visible) worth = .9f, aim = self.pos + dir * 1.2f; break;
        case Purpose::Rouse: if (m.visible && self.boost <= 0 && self.haste <= 0 && dist < 13) worth = i % 2 ? .75f : .65f; break;
        case Purpose::Bore: if (foe.shown > 0 && !sees(self.pos, foe.pos)) worth = 1.1f;
          else if (m.visible && sight && dist < 10 && self.reload <= 0) worth = .55f;
          break;
        case Purpose::Draw: if (int(self.hand.size()) <= me.deck.hand - 1) worth = .8f; break;
        case Purpose::Call:
          if (s == Slot::Ult && w.creature(self.id, true)) break;
          if (s == Slot::Ult && a.effects.front().count > 1) { if (m.visible && dist < 9) worth = 1; break; }     // a swarm is short-lived
          if (w.phaseTime_ > 1.f || m.visible) worth = w.creatures(self.id, false) >= me.pack && a.needed.empty() && s != Slot::Ult ? .3f : 1.f; break;
        case Purpose::Change: if (self.form <= 0 && m.visible && dist < 9 && w.phaseTime_ > 2) worth = foe.lit > 40 ? .3f : foe.lit > 5 ? 1.f : .7f; break;    // close to the stun, the light is worth more
        case Purpose::Flash:
          for (const Thing& t : w.things_) if (t.owner == self.id && t.def == self.def && t.kind == p.thing && (k->glare.exists() ? !self.vivid : glm::distance(t.pos, foe.pos) < k->effects.front().radius * t.extent.size && foe.shown > 0)) worth = 1;
          break;
        case Purpose::Piece: {
          int mine = 0;
          for (const Thing& t : w.things_) mine += t.owner == self.id && t.def == self.def && t.kind == p.thing;
          if (s == Slot::Ult ? m.visible && dist < p.range + 1 : mine < k->limit) worth = s == Slot::Ult ? 1.f : m.visible ? .9f : .55f;
          aim = m.seenPos + m.seenVel * (k->arm * m.lead);
          break;
        }
        case Purpose::Mend: if (dist > 3 || !m.visible || a.again > 0) worth = p.heals ? (me.health - self.health > p.amount * .8f ? .9f : 0.f) : self.shield <= 0 ? .75f : 0.f; break;
        case Purpose::Flight: {                  // away from a fight that is being lost, or to a chest that is far away
          float chest = 99;
          for (const Thing& t : w.things_) if (w.opens(self, t)) chest = std::min(chest, glm::distance(t.pos, self.pos));
          if (health < .5f && m.visible && dist > 2 && dist < 9) worth = 1;
          else if ((!m.visible || dist > 8 || self.pick[Slot::Attack] == 0) && chest > 6 && chest < 99) worth = .8f;
          break;
        }
        case Purpose::Gate: {                    // one in front of it and one close to the opponent, for the shot that gains from the way through
          const bool gains = std::any_of(me.abilities[Slot::Ult].effects.begin(), me.abilities[Slot::Ult].effects.end(), [](const Effect& e) { return e.warped > 0; });
          if (!gains || !m.visible || !sight || dist < 5 || dist > p.range + 2 || self.cooldown[Slot::Ult] > (self.stock[s] >= 2 ? .1f : 1.5f)) break;
          const Thing* first = nullptr;
          int standing = 0;
          for (const Thing& t : w.things_) if (!t.gone && t.owner == self.id && t.def == self.def && t.kind == p.thing && t.age < 4) first = &t, ++standing;
          if (standing >= 2 || (standing == 0 && self.stock[s] < 2)) break;
          worth = 1.3f, aim = self.pos + dir * (first ? dist - 2.4f : 1.9f) + glm::vec2(0, me.things[size_t(p.thing)].half.y - .5f);      // what counts lies behind its foot
          break;
        }
        case Purpose::Switch: if (m.visible && sight && !self.swapped && dist > 4 && dist < 11) worth = health < .45f || dist > 8 ? .75f : .5f; break;
        case Purpose::Listen: if (!m.visible) worth = .9f; break;
      }
      if (worth <= 0) continue;
      worth *= random(.8f, 1.15f);
      if (worth > most) most = worth, m.task = s, m.taskPick = i, m.taskAim = aim, m.taskTime = 0;
    }
  }
}

// How well a bot plays. Every level fights by the same rules, with the same health and damage: only eyes, hands and judgement differ.
struct Habits {
  float look[2], aim, lead[2];                   // seconds between two looks at the opponent, how far off the aim is, how much of a movement is foreseen: opponents change direction, so all of it is too much
  float think[2], attack, skill;                 // seconds between two decisions, how often it means to strike and to use the other abilities
  float notice, shot, burst, lob, panic;         // seconds until a danger is seen, how often each kind is dodged, and how often with a dash
  float swing;                                   // how often it steps out of a slow swing it can still escape
  int blindTo;                                   // every so many-th trap goes unnoticed, 0 = none
  float hop, rhythm, dashIn, dashOut, dashLow;   // leaping, keeping its rhythm, dashing in, out of reach with a gun, and away when badly hurt
};
constexpr Habits kHabits[] = {
  {{.30f, .50f}, .36f, {.2f, .7f}, {.4f, .8f}, .70f, .22f, .27f, .12f, .20f, .30f, .1f, 0.f, 1, .25f, .5f, .12f, .1f, 0.f},
  {{.16f, .30f}, .20f, {.45f, 1.f}, {.25f, .55f}, .90f, .50f, .15f, .45f, .60f, .70f, .3f, 0.f, 3, .60f, .75f, .30f, .4f, .2f},
  {{.09f, .16f}, .10f, {.40f, .9f}, {.15f, .35f}, .97f, .78f, .10f, .72f, .85f, .90f, .45f, .5f, 0, .80f, .88f, .40f, .5f, .4f},
  {{.03f, .06f}, .03f, {.25f, .65f}, {.08f, .18f}, 1.f, .95f, .06f, .93f, .97f, 1.f, .6f, .9f, 0, .95f, .97f, .50f, .6f, .6f},
};

Input World::Ops::think(const Fighter& self) {
  Input in;
  in.aim = self.pos + dirOf(self.facing);
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting) return in;
  if (self.bay == Bay::Gone) return in.aim = self.pos + norm(self.pos - m.seenPos, {0, 1}) * 6.f, in;      // hatches away from where it was killed
  if (self.bay == Bay::Later || self.bay == Bay::Then) return in;
  if (self.bay != Bay::Out) return choose(self, in), in;
  if (self.aloft()) return steer(self, in), in;
  const Habits& h = kHabits[size_t(m.level)];
  const CharacterDef& me = w.def(self.def);

  // Keep the current opponent unless another one is clearly closer.
  const Fighter* foe = nullptr;
  float foeScore = 1e9f;
  for (const Fighter& o : w.fighters_) {
    if (o.team == self.team || o.act == Act::Dead || (o.brain == Brain::Creature && o.entering > 0)) continue;
    float away = glm::distance(o.pos, self.pos);
    if (me.blind) {                              // it only knows who made a noise where
      const Noise* n = heard(self, o.id);
      away = n ? glm::distance(n->pos, self.pos) : o.id == m.target ? glm::distance(m.seenPos, self.pos) : 50.f;
    }
    const float more = o.wild() ? worthwhile(self, o) : o.brain == Brain::Creature && !o.twin ? 6.f : 0.f;      // a second self is worth as much as the first
    if (more < 0) continue;
    const float score = away - (o.id == m.target ? 2.f : 0.f) + more;
    if (score < foeScore) foe = &o, foeScore = score;
  }
  if (!foe) return m.target = -1, in;

  const Use attack = useOf(w.ability(self, self.swapped ? Slot::AltAttack : Slot::Attack), self.enraged);
  constexpr int kSkills[3] = {Slot::Skill, Slot::Skill2, Slot::Skill3};
  // A skill that only wipes away the bot's own wounds has its own moment.
  const auto heals = [&](int slot) { const std::vector<Effect>& l = me.abilities[slot].effects; return std::any_of(l.begin(), l.end(), [](const Effect& e) { return e.purge > 0; }); };
  int skillSlot = kSkills[m.pick], healSlot = -1;
  for (const int s : kSkills) if (me.abilities[s].exists() && heals(s)) healSlot = s;
  if (!me.abilities[skillSlot].exists() || skillSlot == healSlot || !w.owns(self, skillSlot)) skillSlot = Slot::Skill;
  const Use skill = useOf(me.abilities[skillSlot], self.enraged, w.extent(self, skillSlot));
  const AbilityDef& last = me.abilities[Slot::Ult];
  const Use finisher = last.needsRage ? useOf(last, true, w.extent(self, Slot::Ult)) : Use{};
  const HopDef& hop = me.abilities[Slot::Dash].hop;
  const float dashLength = dashRange(me.abilities[Slot::Dash]) * w.extent(self, Slot::Dash).range;
  const bool ranged = attack.reach > 4;

  // The opponent is only looked at a few times a second and imagined to carry on in between: this is the reaction time.
  m.seenAge -= kDt;
  if (foe->id != m.target) {
    m.target = foe->id;
    m.seenPos = foe->brain == Brain::Creature ? foe->pos : foe->home;   // everyone knows where the others start
    m.seenVel = {0, 0};
    m.seenAge = 0;
    m.visible = false;
    m.lost = 0;
  }
  if (m.seenAge <= 0) {
    m.seenAge = random(h.look[0], h.look[1]);
    const Thing* robes = me.blind ? nullptr : w.robes(*foe);              // an empty robe is taken for its owner, for a while
    constexpr float kFooled[] = {3, 1.6f, .8f, .35f};
    const bool fooled = robes && robes->age < kFooled[size_t(m.level)] && w.clearSight(self.pos, robes->pos), seen = !fooled && w.canSee(self, *foe);
    const Noise* n = seen || !w.byEar(self) ? nullptr : heard(self, foe->id);
    m.visible = seen || fooled || (n && n->age < kFresh);
    if (m.visible) {
      if (seen) {
        m.seenVel = foe->dashing ? glm::vec2(0) : foe->vel;
        m.seenPos = foe->pos;
      } else if (fooled) {
        m.seenVel = {0, 0}, m.seenPos = robes->pos;
      } else {                                   // where the noise was, and from the one before it, where they are going
        const Noise* before = heard(self, foe->id, n);
        const float between = before ? before->age - n->age : 0;
        m.seenVel = between > .05f ? (n->pos - before->pos) / between : glm::vec2(0);
        if (const float speed = glm::length(m.seenVel); speed > kGuess) m.seenVel *= kGuess / speed;
        m.seenPos = n->pos + m.seenVel * n->age;
      }
      m.aimError = (random() + random() + random() - 1.5f) * h.aim;
      m.lead = random(h.lead[0], h.lead[1]);
      m.lost = 0;
    } else {
      m.seenVel = {0, 0};
    }
  } else if (m.visible) {
    m.seenPos += m.seenVel * kDt;
  }
  const bool blind = self.blinded > .3f;
  if (blind) m.visible = false;
  m.called = std::max(0.f, m.called - kDt);
  // Out of sight: go to where a teammate or the prize calls, or to where the opponent was last seen, then look around.
  const bool called = m.called > 0 && glm::distance(self.pos, m.calledTo) > 1;
  if (called && glm::distance(self.pos, m.seenPos) > 9) m.visible = false;       // whoever is that far away can wait
  if (glm::vec2 to; !m.visible && (called || prizeCalls(self, to))) {
    m.seenPos = called ? m.calledTo : to;
    m.seenVel = {0, 0}, m.lost = 0;
  } else if (!m.visible) {
    m.lost += kDt;
    constexpr float kSearch = 24;                // not farther than this from the last idea
    if (glm::distance(self.pos, m.seenPos) < .9f || m.lost > 3.5f + std::max(0.f, w.arena().half.x - 20) * .12f) {
      const glm::vec2 room = w.arena().half - 1.5f, lo = glm::max(-room, m.seenPos - kSearch), hi = glm::min(room, m.seenPos + kSearch);
      m.seenPos = freeSpot(w.ground(), {random(lo.x, hi.x), random(lo.y, hi.y)}, me.radius + .1f);
      m.lost = 0;
    }
    // Nobody waits outside the safe area for long, so there is no use in looking there.
    if (const Ring next = w.safeIn(15); w.shrinks() && next.radius > 0 && (w.outside(m.seenPos) || (m.lost <= 0 && glm::distance(m.seenPos, next.pos) > next.radius)))
      m.seenPos = freeSpot(w.ground(), next.pos + norm(m.seenPos - next.pos, {0, 1}) * (next.radius * random(.2f, .9f)), me.radius + .1f);
  }
  const glm::vec2 to = m.seenPos - self.pos, dir = norm(to, dirOf(self.facing));
  const float dist = glm::length(to), foeRadius = w.def(foe->def).radius;
  const float body = me.radius - .03f;
  float upTo = 1; glm::vec2 beside{0};
  const bool sight = self.bore > 0 || (sees(self.pos, m.seenPos) && !w.scales(self.team, self.pos, m.seenPos, .1f, upTo, beside));      // nothing is in the way of a shot
  const bool open = !sweepCircle(w.ground(), self.pos, m.seenPos, body, true).hit;

  // A change of mind now and then.
  m.think -= kDt;
  if (m.think <= 0) {
    m.think = random(h.think[0], h.think[1]);
    m.attack = random() < h.attack;
    m.skill = random() < h.skill;
    if (me.abilities[Slot::Skill2].exists()) m.pick = std::min(2, int(random() * 3));
    if (hop.window > 0) m.hopping = random() < h.hop;
    if (me.choices(Slot::Attack) > 1) m.arm = favourite(self, dist);
    m.dashIn = !ranged && random() < h.dashIn;
    m.dashOut = random() < (ranged ? h.dashOut : self.health < w.most(self) * .3f ? h.dashLow : 0.f);
    m.want = me.bell.exists() ? me.bell.chain * random(.8f, 1.f) : attack.reach * (ranged ? random(.5f, .75f) : random(.55f, .85f));
    if (!ranged && random() < .12f) m.want = attack.reach + 1.6f;  // step out of the brawl for a breath
  }
  m.strafeTime -= kDt;
  if (m.strafeTime <= 0) m.strafeTime = random(.45f, 1.4f), m.strafe = random() < .5f ? -1.f : 1.f;

  // Dangers, noticed late and not always.
  m.evade -= kDt;
  bool panic = false;
  for (const Projectile& p : w.projectiles_) {
    if (me.blind || p.team == self.team || p.id <= m.dodged || p.travelled < p.effect.speed * h.notice || !w.clearSight(self.pos, p.pos)) continue;
    const glm::vec2 v = norm(p.vel, {0, 1}), rel = self.pos - p.pos, side{v.y, -v.x};
    const float along = glm::dot(rel, v), off = glm::dot(rel, side);
    if (along < 0 || along > p.effect.speed * .55f || std::abs(off) > p.radius + me.radius + .25f) continue;
    m.dodged = p.id;
    if (random() > h.shot) continue;
    m.evadeDir = side * (off >= 0 ? 1.f : -1.f);
    m.evade = .28f;
    panic = random() < h.panic;
  }
  for (const Fighter& o : w.fighters_) {
    if (o.team == self.team || o.castSlot < 0 || !w.canSee(self, o) || o.castTime < h.notice || o.castTime >= h.notice + kDt - 1e-5f) continue;
    const std::vector<Effect>& coming = w.castEffects(o);
    const Extent by = w.extent(o, o.castSlot);
    const bool leaps = std::any_of(coming.begin(), coming.end(), [](const Effect& e) { return e.toAim && e.kind == EffectKind::Dash; });
    for (const Effect& e : coming) {
      if (h.swing > 0 && e.kind == EffectKind::MeleeCone && !leaps && self.castSlot < 0) {
        const float left = e.at - o.castTime, out = e.range * by.range + me.radius - glm::distance(o.pos, self.pos);
        if (left <= 0 || out < 0 || out > left * me.speed || random() > h.swing) continue;
        m.evadeDir = norm(self.pos - o.pos, -dir), m.evade = left + kDt;
        break;
      }
      const glm::vec2 centre = e.range > 0 || leaps ? o.castPoint : o.pos;
      if (e.kind != EffectKind::AreaBurst || e.at < o.castTime || glm::distance(centre, self.pos) > e.radius * by.size + me.radius) continue;
      if (random() > h.burst) break;
      m.evadeDir = norm(self.pos - centre, -dir);
      m.evade = e.at - o.castTime + .05f;
      panic = random() < h.panic;
      break;
    }
  }

  for (const Lob& l : w.lobs_) {
    if (l.team == self.team || l.id <= m.avoided || l.time < h.notice || (me.blind ? !l.landed() : !w.clearSight(self.pos, l.pos()))) continue;   // the blind hear it land
    if ((l.effect.damage <= 0 && l.effect.burn <= 0) || glm::distance(l.to, self.pos) > l.effect.radius + me.radius) continue;
    m.avoided = l.id;
    if (random() > h.lob) continue;
    m.evadeDir = norm(self.pos - l.to, -dir);
    m.evade = std::min(.7f, l.flight + l.effect.fuse - l.time + .05f);
    panic = random() < h.panic + .1f;
  }
  if (h.swing > 0)                               // out of the line of a beam
    for (const Fighter& o : w.fighters_) {
      const std::optional<Effect> e = o.team == self.team || me.blind ? std::nullopt : w.beam(o);
      if (!e || !w.canSee(self, o)) continue;
      const glm::vec2 rel = self.pos - o.pos, side{o.castDir.y, -o.castDir.x};
      const float off = glm::dot(rel, side);
      if (glm::dot(rel, o.castDir) > 0 && glm::length(rel) < e->range + 1 && std::abs(off) < 1.2f) m.evadeDir = side * (off >= 0 ? 1.f : -1.f), m.evade = std::max(m.evade, kDt);
    }
  struct Danger { glm::vec2 pos; float radius; };
  std::vector<Danger> dangers;
  for (const Zone& z : w.zones_) if (z.team != self.team) dangers.push_back({z.pos, z.radius});
  for (const Thing& t : w.things_) {
    const ThingDef& k = w.kind(t);
    if (me.blind || t.team == self.team || k.pickup || k.own || (h.blindTo && t.id % h.blindTo == 0 && t.uses == 0) || (t.uses >= k.uses && t.since > .5f)) continue;
    if (!k.effects.empty() && k.effects.front().kind == EffectKind::Rays) {      // step out of the next line
      const size_t next = t.uses > 0 ? size_t(t.next) : 0;
      const float until = next >= k.effects.size() ? 9.f : t.uses > 0 ? k.effects[next].at - t.since : k.arm + k.fuse - t.age;
      if (until > .55f - h.notice || m.evade > 0) continue;
      const Effect e = scaled(k.effects[next], t.extent);
      const glm::vec2 rel = self.pos - t.pos;
      for (int i = 0; i < e.lines; ++i) {
        const glm::vec2 d = dirOf(t.angle + e.angle + 6.2831853f * float(i) / float(e.lines)), side{d.y, -d.x};
        const float off = glm::dot(rel, side);
        if (glm::dot(rel, d) < 0 || glm::dot(rel, d) > e.range + me.radius || std::abs(off) > e.radius + me.radius + .1f) continue;
        m.evadeDir = side * (off >= 0 ? 1.f : -1.f), m.evade = .16f;
        break;
      }
      continue;
    }
    if (k.damage > 0 || k.slow > 0) dangers.push_back({t.pos, k.area * t.extent.size});
    else if ((k.trigger > 0 || k.fuse > 0) && !k.effects.empty()) dangers.push_back({t.pos, std::max(k.trigger, k.fuse > 0 ? k.effects.front().radius : 0.f) * t.extent.size});
  }
  for (const Board& b : w.boards_) {              // squares that are open or about to be
    if (me.blind || b.team == self.team || (h.blindTo && b.id % h.blindTo == 0) || (b.effect.once && (b.hitMask >> unsigned(self.id) & 1))) continue;
    for (int n = 0; n < Board::kCells; ++n) if (b.has(n) && b.age > h.notice && b.age < b.opens(n) + b.effect.open) dangers.push_back({b.cell(n), b.effect.size * .5f - .05f});
  }
  for (const Thing& t : w.things_)                // and where a piece is about to come down
    if (const ThingDef& k = w.kind(t); !me.blind && t.team != self.team && k.orders.exists() && !k.effects.empty() && (t.age < k.arm || (k.orders.leaps && t.ride > 0)) && !(h.blindTo && t.id % h.blindTo == 0))
      if (k.effects.front().kind == EffectKind::AreaBurst) dangers.push_back({t.ride > 0 ? t.goal : t.pos, k.effects.front().radius * t.extent.size});
  if (!me.blind) {                               // nobody touches a long body if they can help it, but who has just been hurt by it gets across
    for (const Fighter& o : w.fighters_) if (o.team != self.team && o.act != Act::Dead && !o.trail.empty() && !(size_t(self.id) < o.stung.size() && o.stung[size_t(self.id)] > .2f) && glm::distance(o.pos, self.pos) < 24)
      for (size_t i = 3; i < o.trail.size(); i += 2) if (glm::distance(o.trail[i], self.pos) < 4) dangers.push_back({o.trail[i], w.thickness(o) + .15f});
  }
  const auto burning = [&](glm::vec2 p, float margin) -> const Danger* {
    for (const Danger& z : dangers) if (glm::distance(z.pos, p) < z.radius + margin) return &z;
    return nullptr;
  };
  bool fleeing = false;
  if (const Danger* z = burning(self.pos, me.radius)) {
    // The shortest way that really leads out: straight away from the middle may end in a corner.
    const glm::vec2 away = norm(self.pos - z->pos, -dir);
    float shortest = 1e9f;
    for (int i = 0; i < 16; ++i) {
      const glm::vec2 d = turned(away, float(i) * 6.2831853f / 16.f);
      glm::vec2 end = self.pos;
      float walked = 0;
      while (walked < 3 * z->radius && burning(end, me.radius)) slide(w.ground(), end, d * .3f, me.radius), walked += .3f;
      const float cost = walked + (burning(end, me.radius) ? 20.f : 0.f) - .25f * glm::dot(d, m.heading);
      if (cost < shortest - 1e-4f) shortest = cost, m.evadeDir = d;
    }
    m.evade = std::max(m.evade, .12f);
    fleeing = true;
  }
  else if (blind) m.evadeDir = turned(-dir, m.strafe * .7f), m.evade = std::max(m.evade, .1f);   // back off until the eyes recover

  // Into the safe area: at once when its edge comes close, otherwise as soon as nobody is there to be fought.
  glm::vec2 haven{0};
  bool hurry = false;
  const bool leaves = this->haven(self, haven, hurry) && (hurry || !m.visible);
  const auto homewards = [&] {
    m.pathTime -= kDt;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) m.pathTime = .2f, m.waypoint = waypoint(self.pos, haven, body);
    return norm(m.waypoint - self.pos, norm(haven - self.pos, dir));
  };
  if (me.coil.exists()) {
    slither(self, *foe, in);
    if (fleeing || blind) in.move = m.evadeDir;
    else if (leaves) in.move = homewards();
    return in;
  }
  if (me.swarm.exists()) {
    if (m.evade > 0) in.move = m.evadeDir;
    lead(self, *foe, in, sight);
    if (leaves && m.evade <= 0) in.move = homewards();
    if (blind) in.hold[Slot::Attack] = in.hold[Slot::Skill] = false;
    if (panic && w.ready(self, Slot::Dash) && self.castSlot < 0) in.hold[Slot::Dash] = !m.held[Slot::Dash];
    return in;
  }
  if (me.flat) {
    if (m.evade > 0) in.move = m.evadeDir;
    pilot(self, *foe, in, sight);
    if (leaves && m.evade <= 0) in.move = homewards();
    if (blind) in.hold[Slot::Attack] = in.hold[Slot::Skill] = false;
    if (self.cooldown[Slot::Dash] <= 0 && self.castSlot < 0 && glm::length(in.move) > .1f && (panic || (m.dashOut && m.visible && dist < 2.6f))) in.hold[Slot::Dash] = !m.held[Slot::Dash], m.dashOut = false;
    return in;
  }

  // Loot lying about is worth a detour when nobody is close. Whoever needs things that have to be found looks for them, at first above all.
  const Thing* want = nullptr;
  if (!leaves) {
    const bool forages = me.finds.exists(), armed = !forages || std::any_of(std::begin(self.bag[Slot::Attack]), std::end(self.bag[Slot::Attack]), [](uint8_t r) { return r > 0; });
    const float danger = m.visible ? dist : 99.f;
    const float most = !forages ? (danger > 4 ? 5.f : 0.f) : !armed ? (danger > 3 ? 60.f : 2.5f) : danger > 9 ? 16.f : danger > 5 ? 9.f : 2.5f;
    float least = most;
    for (const Thing& t : w.things_) {
      const ThingDef& k = w.kind(t);
      const bool chest = w.opens(self, t);
      if (t.gone || w.outside(t.pos) || !(chest || (k.pickup && (k.anyone || t.team == self.team) && useful(t, self)))) continue;
      const float far = glm::distance(t.pos, self.pos) + (chest ? 1.f : 0.f);
      if (far < least && (forages || !sweepCircle(w.ground(), self.pos, t.pos, body, true).hit)) want = &t, least = far;
    }
  }

  // So is a crate, as long as nobody is in sight.
  const Crate* box = !want && !leaves && !m.visible && !called && !blind && attack.harms && m.evade <= 0 ? crateFor(self, body) : nullptr;

  // Its own way out: there when it opens, or as soon as things go badly.
  if (!want && !leaves && me.eyes.exists())
    for (const Thing& t : w.things_)
      if (const ThingDef& k = w.kind(t); t.owner == self.id && k.own && k.trigger > 0 && t.uses < k.uses && (k.arm - t.age) * me.speed < glm::distance(t.pos, self.pos) + 2) want = &t;

  // Where to go.
  glm::vec2 desire{0};
  bool walkPath = false;
  if (m.evade > 0) {
    desire = m.evadeDir;
  } else if (leaves) {
    desire = homewards();
    walkPath = true;
  } else if (box) {
    const float off = glm::distance(box->pos, self.pos) - std::min(attack.reach * .7f, 5.f) - Crate::kRadius;
    desire = norm(box->pos - self.pos, dir) * std::clamp(off, 0.f, 1.f);
    m.pathTime = 0;
  } else if (want && sweepCircle(w.ground(), self.pos, want->pos, body, true).hit) {
    m.pathTime -= kDt;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) m.pathTime = .2f, m.waypoint = waypoint(self.pos, want->pos, body);
    desire = norm(m.waypoint - self.pos, dir);
    walkPath = true;
  } else if (want) {
    desire = norm(want->pos - self.pos, dir);
    m.pathTime = 0;
  } else if ((!open && (!sight || !ranged || dist > attack.reach)) || (!m.visible && !open)) {
    m.pathTime -= kDt;
    if (m.pathTime <= 0 || glm::distance(self.pos, m.waypoint) < .25f) {
      m.pathTime = .2f;
      m.waypoint = waypoint(self.pos, m.seenPos, body);
    }
    desire = norm(m.waypoint - self.pos, dir);
    walkPath = true;
  } else {
    const float off = m.visible ? dist - m.want - (self.reload > 0 ? 1.2f : 0.f) : dist;   // a little room while the gun is empty
    desire = dir * std::clamp(off, -1.f, 1.f) + glm::vec2(dir.y, -dir.x) * m.strafe * (std::abs(off) < 1.5f ? .8f : .35f);
    m.pathTime = 0;
  }
  // Try sixteen directions, sliding along walls as a real step would, and take the one that gets closest to the wish.
  // Ending up against a wall counts against it, so nobody stays backed into a corner.
  const auto steer = [&](glm::vec2 wish, float probe) {
    wish = norm(wish, dir);
    glm::vec2 best = wish;
    float bestScore = -1e9f;
    for (int i = 0; i < 16; ++i) {
      const glm::vec2 d = turned(wish, float(i) * 6.2831853f / 16.f);
      glm::vec2 end = self.pos;
      slide(w.ground(), end, d * probe, me.radius);
      const glm::vec2 moved = (end - self.pos) / probe;
      float score = glm::dot(moved, wish) + .15f * glm::dot(d, m.heading) - (1 - std::min(1.f, glm::length(moved))) * .9f;
      if (burning(end, me.radius) && !burning(self.pos, 0)) score -= 1.6f;
      if (w.outside(end) && !w.outside(self.pos) && !w.hunger()) score -= 1.6f;
      if (score > bestScore + 1e-4f) best = d, bestScore = score;
    }
    return best;
  };
  if (glm::length(desire) > .15f) in.move = fleeing || (walkPath && !burning(self.pos, 1.6f)) ? desire : steer(desire, .9f);
  m.heading = in.move;

  // Wanting to move without getting anywhere: go somewhere else for a moment.
  m.stuckTime += kDt;
  if (self.castSlot >= 0 || self.stunned > 0 || glm::length(in.move) < .1f || glm::distance(self.pos, m.stuckPos) > .3f)
    m.stuckTime = 0, m.stuckPos = self.pos;
  if (m.stuckTime > .5f) {
    m.stuckTime = 0;
    m.strafe = -m.strafe;
    m.evadeDir = dirOf(random(0, 6.2831853f));
    m.evade = .25f;
    m.pathTime = 0;
  }

  // What to press. Aim ahead of the opponent, a little wrong.
  const auto aimWith = [&](const Use& u) {
    const glm::vec2 ahead = m.seenPos + m.seenVel * u.arrival(dist) * m.lead;
    in.aim = self.pos + turned(ahead - self.pos, m.aimError);
  };
  const auto inReach = [&](const Use& u) { return m.visible && u.harms && foe->height < Fighter::kHigh && dist - foeRadius < u.reach * .93f && (sight || !u.needsSight); };
  aimWith(attack);
  if (self.pick[Slot::Attack] != m.arm && me.choices(Slot::Attack) > m.arm && self.castSlot < 0 && m.task < 0) {
    const int n = me.choices(Slot::Attack), up = (m.arm - self.pick[Slot::Attack] + n) % n;
    in.turn = up * 2 <= n ? 1 : -1;
  }
  if (m.task < 0 && m.skill && self.castSlot < 0 && !blind) plan(self, *foe, dist, sight);
  if (const int task = m.task; task >= 0 && task < kInputSlots) {   // hold the key, turn to the right choice, then let go
    m.taskTime += kDt;
    in.aim = m.taskAim;
    if (self.castSlot == task || m.taskTime > .7f) { m.task = -1; return in; }
    const int have = self.pick[task], n = me.choices(task);
    if (n > 1 && have != m.taskPick) in.hold[task] = true, in.turn = (m.taskPick - have + n) % n * 2 <= n ? 1 : -1;
    else in.hold[task] = !(w.ability(self, task).onRelease && m.held[task]);
    return in;
  }
  if (box && self.castSlot != Slot::Dash && glm::distance(box->pos, self.pos) - Crate::kRadius < std::min(attack.reach * .85f, 6.f)) {
    in.aim = box->pos, in.hold[Slot::Attack] = true;
    return in;
  }
  // Something the other side built is in the line of fire: shoot it down.
  if (!sight && m.attack && attack.harms)
    if (const Sweep s = sweepCircle(w.ground(), self.pos, self.pos + dir * std::min(dist, attack.reach * .9f), .1f, false); s.built >= 0)
      for (const Thing& t : w.things_) if (t.id == w.builtBy_[size_t(s.built)] && t.team != self.team) { in.aim = self.pos + dir * attack.reach; in.hold[Slot::Attack] = true; return in; }
  const bool travelling = walkPath || !m.visible || dist > m.want + 2.5f || m.evade > 0;
  if (hop.window > 0 && self.castSlot == Slot::Dash) {
    // Bots keep a rhythm too, and sometimes lose it.
    if (self.air > 0 && self.air <= hop.window * .6f && m.hopping && travelling) in.hold[Slot::Dash] = !m.held[Slot::Dash];
    if (self.air > 0 && self.air <= kDt * 1.5f) m.hopping = random() < h.rhythm;
    if (self.swapped && w.ability(self, Slot::AltAttack).inLeap && m.attack && inReach(attack)) in.hold[Slot::Attack] = true;
  } else if (hop.window > 0 && m.hopping && travelling && !blind && dist > 5 && glm::length(in.move) > .1f && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
  } else if (m.visible && m.dashOut && dist < (ranged ? attack.reach * .35f : attack.reach + 1.f) && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = steer(-dir, dashLength * .8f);
    m.dashOut = false;
  } else if (panic && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = steer(m.evadeDir, dashLength * .6f);
  } else if (m.visible && m.dashIn && open && dist > attack.reach + 1 && dist < attack.reach + dashLength && self.cooldown[Slot::Dash] <= 0) {
    in.hold[Slot::Dash] = true;
    in.move = dir;
    m.dashIn = false;
  } else if (m.skill && m.visible && last.exists() && !last.needsRage && specialOf(me, last).purpose == Purpose::Blow && (!self.swapped || me.swap.slot != Slot::Ult) && self.cooldown[Slot::Ult] <= 0 && self.castSlot < 0 && dist > 3.5f) {
    in.hold[Slot::Ult] = true;
  } else if (last.needsRage && self.enraged && self.cooldown[Slot::Ult] <= 0 && self.castSlot < 0 && inReach(finisher) &&
             (foe->health < w.most(*foe) * .32f || (m.skill && self.rage < .3f))) {   // saved for the kill, or used before the rage is gone
    in.hold[Slot::Ult] = true;
    aimWith(finisher);
  } else if (healSlot >= 0 && m.skill && self.cooldown[healSlot] <= 0 && self.castSlot < 0 && self.wound > me.health * .07f) {
    in.hold[healSlot] = true;
  } else if (m.skill && specialOf(me, me.abilities[skillSlot]).purpose != Purpose::Own && self.cooldown[skillSlot] <= 0 && self.castSlot < 0 && w.owns(self, skillSlot) && inReach(skill)) {
    in.hold[skillSlot] = true;
    aimWith(skill);
  } else if (m.attack && inReach(attack)) {
    in.hold[Slot::Attack] = true;
  }
  if (!m.visible && glm::length(in.move) > .1f) {   // nobody to look at: watch the way, and sweep the light about in the dark
    const float sweep = me.beam.dark ? .9f * sinOf(std::remainder(w.phaseTime_ * 2.6f, 6.2831853f)) : 0.f;
    in.aim = self.pos + turned(in.move, sweep) * 3.f;
  }
  return in;
}

// How the weapon itself is used: held back for a full charge, thrown and called home through the opponent, and swung at what comes flying.
void World::Ops::fence(const Fighter& self, Input& in) {
  Memory& m = w.memory_[size_t(self.id)];
  if (self.act == Act::Dead || w.phase_ != Phase::Fighting) return;
  const Habits& h = kHabits[size_t(m.level)];
  const CharacterDef& me = w.def(self.def);
  const glm::vec2 to = m.seenPos - self.pos;
  const float dist = glm::length(to);
  const AbilityDef& dash = w.ability(self, Slot::Dash);
  const bool web = std::any_of(dash.effects.begin(), dash.effects.end(), [](const Effect& e) { return e.web; });
  if (web) {
    const float reach = dashRange(dash) * w.extent(self, Slot::Dash).range;
    if (!in.hold[Slot::Dash] && m.dashIn && self.castSlot < 0 && self.charging <= 0 && w.ready(self, Slot::Dash) && self.stock[Slot::Dash] >= 2 && dist > 7 && m.evade <= 0)
      in.hold[Slot::Dash] = !m.held[Slot::Dash] && sweepCircle(w.ground(), self.pos, self.pos + to * std::min(1.f, reach / dist), me.width(), false).t > .8f, in.aim = m.seenPos, m.dashIn = false;
    else if (in.hold[Slot::Dash] && glm::length(in.move) > .1f) {
      const bool closer = glm::dot(glm::normalize(in.move), norm(to, {0, 1})) > .9f;
      in.aim = self.pos + glm::normalize(in.move) * (closer ? std::clamp(dist - 1.2f, 1.f, reach) : reach * .6f);
    }
  }
  if (self.charging > 0 && self.chargeSlot >= 0) {
    const AbilityDef& a = w.ability(self, self.chargeSlot);
    float reach = 0;
    for (const Effect& e : a.effects) reach += e.range * w.extent(self, self.chargeSlot).range;
    const bool full = self.charging >= a.charge.full, close = dist < reach * .5f && self.charging > a.charge.full * .35f;
    const bool now = m.visible && ((full && dist < reach * .95f) || (close && w.phaseTime_ * 7 - std::floor(w.phaseTime_ * 7) < .1f));
    const Crate* box = m.visible ? nullptr : crateFor(self, me.width() - .03f);
    for (bool& key : in.hold) key = false;
    if (box) in.aim = box->pos; else if (dist > 1e-3f) in.aim = m.seenPos + m.seenVel * (.2f * m.lead);
    in.hold[self.chargeSlot] = !now && !(box && full);
    return;
  }
  bool wields = false;
  for (int s = 0; s < kInputSlots; ++s) {
    const AbilityDef& a = w.ability(self, s);
    wields |= a.wields;
    if (in.hold[s] && dist < 3.2f && std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.wielded; })) in.hold[s] = false;   // it does more in the hand
    if (a.charge.exists() && !in.hold[s] && m.skill && m.visible && dist < 7 && dist > 2.5f && self.castSlot < 0 && m.task < 0 && w.ready(self, s)) in.hold[s] = true;
    if (a.from != AbilityDef::From::Again || a.effects.front().kind != EffectKind::Recall || self.castSlot >= 0) continue;
    for (const Projectile& p : w.projectiles_) {
      if (p.owner != self.id || !p.effect.wielded || p.home) continue;
      float at = 0;                              // when it would cut through them, when it is needed, or when it has been around long enough
      const bool through = m.visible && sweepHits(p.pos, self.pos, a.effects.front().radius, m.seenPos, .35f, at), had = p.travelled > p.effect.range * .5f;
      if ((through && had) || (dist < 4 ? had : p.travelled > 55)) in.hold[s] = !m.held[s];
    }
  }
  const AbilityDef& swing = w.ability(self, Slot::Attack);
  const Effect& cut = swing.effects.front();
  const float until = cut.at / w.pace(self, Slot::Attack);         // from the press to the blow
  if (in.hold[Slot::Attack] && swing.missed > 0) {                  // a blow into the air would cost it the next ones
    const Fighter* foe = m.visible && m.target >= 0 ? &w.fighters_[size_t(m.target)] : nullptr;
    const glm::vec2 there = m.seenPos + m.seenVel * (until + kDt) - self.pos, look = norm(in.aim - self.pos, dirOf(self.facing));
    const auto within = [&](glm::vec2 way, float radius) {
      const float far = glm::length(way);
      return far - radius < cut.range - .15f && (far < .3f + radius || std::abs(std::remainder(angleOf(way) - angleOf(look), 6.2831853f)) < cut.halfAngle);
    };
    bool meets = foe && !foe->dashing && !foe->up() && foe->invulnerable <= until && within(there, w.def(foe->def).radius) && sees(self.pos, m.seenPos);
    for (const Thing& t : w.things_) meets |= t.team != self.team && !t.gone && w.kind(t).health > 0 && within(nearest(t, self.pos) - self.pos, 0);
    in.hold[Slot::Attack] = meets;
  }
  if (!wields || !swing.wields || cut.guard <= 0 || self.castSlot >= 0 || w.wait(self, Slot::Attack) > 0 || self.stunned > 0 || m.task >= 0) return;
  for (const Projectile& p : w.projectiles_) {
    if (p.team == self.team || p.home || p.effect.heavy || p.travelled < p.effect.speed * h.notice) continue;
    if (float(uint32_t(p.id) * 2654435761u >> 16 & 255) / 255.f > h.shot * .75f) continue;      // this one isn't seen coming
    const glm::vec2 v = norm(p.vel, {0, 1}), rel = self.pos - p.pos;
    const float along = glm::dot(rel, v), off = std::abs(rel.x * v.y - rel.y * v.x);
    if (along < 0 || off > p.radius + me.radius + .15f || along - cut.guardReach > p.effect.speed * (until + .05f) || !w.clearSight(self.pos, p.pos)) continue;
    if (swing.missed > 0 && (along - me.radius < p.effect.speed * (until + kDt) || p.effect.range - p.travelled < along - cut.guardReach + .3f)) continue;   // it is here before the blade, or never comes
    for (bool& key : in.hold) key = false;
    in.hold[Slot::Attack] = true, in.aim = p.pos;
    return;
  }
}

// At the chest. Better bots try for the head now and then, and all of them are off by as much as they are to the side.
void World::Ops::level(const Fighter& self, Input& in) {
  const CharacterDef& me = w.def(self.def);
  const Memory& m = w.memory_[size_t(self.id)];
  if (!me.eyes.exists() || m.target < 0) return;
  const Fighter& foe = w.fighters_[size_t(m.target)];
  const float dist = std::max(1.f, glm::distance(m.seenPos, self.pos)), tall = w.def(foe.def).tall;
  const bool head = m.level >= BotLevel::Hard && m.skill && std::abs(m.aimError) < .03f;
  in.rise = (tall * (head ? .92f : .62f) - me.eyes.height) / dist + m.aimError * .4f;
  in.sights = m.visible && dist > 6.5f && self.castSlot != Slot::Dash && m.evade <= 0;
}
}  // namespace vor
