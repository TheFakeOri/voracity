#include "ops.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
namespace vor {
namespace {
constexpr float kPi = 3.14159265f, kEps = 1e-4f, kKnockKeep = .8607079764f /* exp(-9 * kStep) */, kMaxKnock = 24.f, kFlinch = .2f;
constexpr float kReloadIdle = 1.2f;   // a gun that isn't empty is topped up after this long without a shot
constexpr float kZoneTick = .25f, kLobRadius = .12f, kBlindSight = .3f, kAirTurn = 3.2f;
constexpr float kUnderRoof = 2.4f, kFormOver = .001f;
constexpr float kFollowThrough = .1f;      // seconds a fighter keeps facing its blow after it fell
constexpr float kBatted = 12;              // how far off the pointer counts for the way something is knocked
constexpr size_t kMaxFighters = 64;  // one bit each in the hit masks
uint64_t bit(int id) { return uint64_t(1) << unsigned(id); }
bool finite(glm::vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
void countDown(float& t, float rate = 1) { t = std::max(0.f, t - World::kStep * rate); if (t < kEps) t = 0; }
glm::vec2 approach(glm::vec2 v, glm::vec2 to, float by) {
  const glm::vec2 d = to - v;
  const float l = glm::length(d);
  return l <= by ? to : v + d * (by / l);
}
}  // namespace

World::World(ArenaDef arena, std::vector<CharacterDef> defs, uint32_t seed, ShopDef shop) {
  rng_ = seed * 2654435761u ^ 0x9e3779b9u;
  if (!rng_) rng_ = 1;
  auto fixed = std::make_shared<Fixed>();
  fixed->arena = std::move(arena);
  fixed->defs = std::move(defs);
  std::string ignored;
  link(fixed->defs, ignored);
  link(shop, fixed->defs, ignored);
  fixed->shop = std::move(shop);
  fixed->lasting = lastingOf(fixed->defs, fixed->shop);
  for (ArenaDef::Camp& c : fixed->arena.camps) {
    c.index.clear();
    for (const std::string& id : c.who) for (size_t i = 0; i < fixed->defs.size(); ++i) if (fixed->defs[i].id == id && fixed->defs[i].summon.life > 0) c.index.push_back(int(i));
  }
  const auto inOrder = [](std::vector<Effect>& list) { std::stable_sort(list.begin(), list.end(), [](const Effect& l, const Effect& r) { return l.at < r.at; }); };
  for (CharacterDef& d : fixed->defs) {
    for (AbilityDef& a : d.abilities) AbilityDef::lists(a, inOrder);
    for (std::vector<AbilityDef>& list : d.more) for (AbilityDef& a : list) AbilityDef::lists(a, inOrder);
    for (ThingDef& t : d.things) inOrder(t.effects);
  }
  fixed->walls.build(fixed->arena);
  Ops::buildGrid(*fixed);
  Ops::number(*fixed);
  fixed_ = std::move(fixed);
}

int World::newId(int owner) {
  constexpr int kEach = 1 << 20;
  int& n = made_[size_t(owner)];
  n = n % (kEach - 1) + 1;
  return owner * kEach + n;
}

int World::addFighter(int def, int team, Brain brain, glm::vec2 pos) {
  if (def < 0 || size_t(def) >= fixed_->defs.size() || fighters_.size() >= kMaxFighters || !finite(pos)) return -1;
  Fighter f;
  f.id = int(fighters_.size());
  f.def = f.self = def, f.team = team, f.brain = brain;
  f.home = freeSpot(arena(), pos, this->def(def).width());
  seated_ = false;
  fighters_.push_back(f);
  memory_.emplace_back();
  made_.push_back(0);
  Ops ops{*this};
  ops.toHome(fighters_.back());
  if (phase_ == Phase::Countdown)
    for (Fighter& each : fighters_) ops.faceEnemy(each);
  else
    ops.faceEnemy(fighters_.back());
  return f.id;
}

int World::sides() const {
  uint64_t there = 0;
  for (const Fighter& f : fighters_) if (f.brain != Brain::Dummy && f.brain != Brain::Creature) there |= bit(f.team & 63);
  return std::popcount(there);
}
std::vector<glm::vec2> World::places(const std::vector<int>& teams) const {
  const ArenaDef& a = arena();
  std::vector<int> all;
  for (const int t : teams) if (std::find(all.begin(), all.end(), t) == all.end()) all.push_back(t);
  std::vector<glm::vec2> out;
  std::vector<int> there(all.size(), 0);
  for (const int t : teams) {
    const size_t side = size_t(std::find(all.begin(), all.end(), t) - all.begin());
    const int mate = there[side]++;
    const float beside = float((mate + 1) / 2) * (mate % 2 ? 1.f : -1.f);      // 0, 1, -1, 2, -2: in a row next to each other
    if (all.size() <= 2 && a.spawns.size() > 1) { out.push_back(a.spawns[side] + glm::vec2(0, 2.6f * beside)); continue; }
    // As far from each other as the arena allows, the first one on the left.
    const float angle = kPi + 2 * kPi * float(side) / float(all.size());
    glm::vec2 at = a.half * glm::vec2(.66f, .66f) * glm::vec2(cosOf(angle), sinOf(angle)) + glm::vec2(2.6f * beside, 0);
    const glm::vec2* best = nullptr;                                            // only where one can walk to the others
    for (const glm::vec2& o : fixed_->open) if (!best || glm::distance(o, at) < glm::distance(*best, at)) best = &o;
    out.push_back(best ? *best : at);
  }
  return out;
}
void World::leaveTo(int fighter, BotLevel level) {
  if (fighter < 0 || size_t(fighter) >= fighters_.size() || fighters_[size_t(fighter)].brain != Brain::Human) return;
  fighters_[size_t(fighter)].brain = Brain::Bot;
  Memory& m = memory_[size_t(fighter)];
  m.level = level, m.target = -1;
  if (phase_ != Phase::Shop || fighters_[size_t(fighter)].done) return;
  Ops ops{*this};                                // nobody has to wait for its shopping
  Fighter& f = fighters_[size_t(fighter)];
  if (market_ == Market::Draft) ops.trade(f, kDone);
  else ops.furnish(f);
  f.done = true;
}

Ground World::ground() const { return {arena(), &built_, &fixed_->walls, &holes_}; }
Ground World::terrain() const { return {arena(), nullptr, &fixed_->walls, &holes_}; }
bool World::clearSight(glm::vec2 a, glm::vec2 b) const {
  return !nearby(ground(), a, b, 0, [&](const Wall& w, size_t) { return cutsSight(w, a, b); });
}
bool World::inBeam(const Fighter& f, glm::vec2 p, float radius) const {
  const BeamDef& b = def(f.def).beam;
  if (b.length <= 0 || f.act == Act::Dead || f.stunned > 0) return false;
  const glm::vec2 to = p - f.pos;
  const float d = glm::length(to), wide = d > .5f ? asinOf(std::min(1.f, radius / d)) : kPi;
  return d <= b.length && std::abs(std::remainder(angleOf(to) - f.facing, 2 * kPi)) <= b.halfAngle + wide * .5f;
}
bool World::covers(const Thing& t, glm::vec2 p, float radius) const {
  const ThingDef::Glare& g = kind(t).glare;
  if (!g.exists() || t.gone || t.age < kind(t).arm - kEps) return false;
  const glm::vec2 to = p - t.pos;
  const float d = glm::length(to), wide = d > .5f ? asinOf(std::min(1.f, radius / d)) : kPi;
  return d <= g.length && std::abs(std::remainder(angleOf(to) - t.angle, 2 * kPi)) <= g.halfAngle + wide * .5f && clearSight(t.pos, p);
}
bool World::vivid(const Thing& t) const {
  const ThingDef& k = kind(t);
  return k.glare.exists() && !t.gone && t.age >= k.arm - kEps && fighters_[size_t(t.owner)].vivid;
}
float World::switched(const Thing& t) const {
  const Fighter& f = fighters_[size_t(t.owner)];
  const float there = t.age - kind(t).arm;
  return f.vivid ? std::min(f.turned, there) : there > f.turned ? f.turned : 100.f;      // one that was set up in the dark never had its light on
}
bool World::litUp(int team, glm::vec2 p) const { return std::any_of(things_.begin(), things_.end(), [&](const Thing& t) { return vivid(t) && t.team == team && covers(t, p); }); }
float World::charging(const Fighter& f) const {
  const BeamDef& b = def(f.def).beam;
  if (b.charge <= 0) return 1;
  int all = 0;
  for (const Fighter& o : fighters_) if (o.team != f.team && o.act != Act::Dead && !o.wild()) all += o.lit;
  return std::min(b.most, b.idle + b.charge * float(all));
}

bool World::reaches(const Fighter& from, const Fighter& to) const {
  const glm::vec2 d = norm(to.pos - from.pos, {0, 1}), side = glm::vec2(-d.y, d.x) * (def(to.def).radius * .8f);
  return clearSight(from.pos, to.pos) || clearSight(from.pos, to.pos + side) || clearSight(from.pos, to.pos - side);
}
bool World::veiled(int team, glm::vec2 from, glm::vec2 to) const {
  for (const Thing& t : things_)
    if (const ThingDef& k = kind(t); k.veil > 0 && t.team != team && !t.gone && t.age >= k.arm) {
      const glm::vec2 ahead = dirOf(t.angle), side{ahead.y, -ahead.x}, a = from - t.pos, b = to - t.pos;
      const float da = glm::dot(a, ahead), db = glm::dot(b, ahead);
      if ((da > 0) == (db > 0) || std::abs(da - db) < 1e-6f) continue;
      if (std::abs(glm::dot(a + (b - a) * (da / (da - db)), side)) < k.veil * t.extent.size) return true;
    }
  return false;
}
bool World::canSee(const Fighter& viewer, const Fighter& target) const {
  if ((viewer.bay != Bay::Out && viewer.bay != Bay::Gone && viewer.bay != Bay::Planning) || target.bay != Bay::Out || ((target.slip > 0 || target.vanished > 0 || walks(target)) && target.team != viewer.team)) return false;
  if (def(viewer.def).blind) return false;              // knows the others by their noise, see hears()
  if (target.shown > 0) return true;
  if (viewer.blinded > kBlindSight) return false;       // shapes come back shortly before the last glare is gone
  if (viewer.height > Fighter::kHigh) return true;      // over the walls
  if (const BeamDef& b = def(viewer.def).beam; b.dark && glm::distance(viewer.pos, target.pos) > b.near + def(target.def).radius && !inBeam(viewer, target.pos, def(target.def).radius)) return false;
  if (target.height > Fighter::kHigh) return true;
  if (target.cover && target.castSlot < 0 && glm::distance(viewer.pos, target.pos) > kUnderRoof) return false;
  if (swarms(viewer) && swarmSees(viewer, target.pos, def(target.def).radius)) return true;
  if (veiled(viewer.team, viewer.pos, target.pos)) return false;
  for (const Thing& t : things_)                        // smoke hides whatever is more than a step behind its edge, from both sides
    if (const ThingDef& k = kind(t); k.smoke > 0 && t.age >= k.arm) {
      const float wide = k.smoke * t.extent.size;
      const glm::vec2 a = viewer.pos - t.pos, way = target.pos - viewer.pos;
      const float dd = glm::dot(way, way), b = glm::dot(a, way), c = glm::dot(a, a) - wide * wide, disc = b * b - dd * c;
      if (dd < 1e-6f || disc <= 0) continue;
      const float root = std::sqrt(disc), in = std::clamp((-b - root) / dd, 0.f, 1.f), out = std::clamp((-b + root) / dd, 0.f, 1.f);
      if ((out - in) * std::sqrt(dd) > 1.2f) return false;
    }
  constexpr float kAbove = 12;                          // what flies in a swarm looks over the walls, but not very far
  if (def(viewer.def).summon.hover > 0 && glm::distance(viewer.pos, target.pos) < kAbove) return true;
  return reaches(viewer, target);
}
bool World::blocked(glm::vec2 a, glm::vec2 b, float radius) const { return sweepCircle(ground(), a, b, radius, false).hit; }

void World::restart() {
  pending_.clear();  // announced by the next step
  Ops{*this}.resetRound(pending_);
}

Input World::botInput(const Fighter& f) {
  if (f.id < 0 || size_t(f.id) >= fighters_.size()) return {};
  Ops ops{*this};
  Input in = ops.think(f);
  ops.play(f, in);
  ops.press(f, in);
  ops.spare(f, in);
  return in;
}

void World::step(const Input& human) { seat(); step(std::vector<Input>(fighters_.size(), human).data(), fighters_.size()); }

void World::step(const Input* byFighter, size_t count) {
  seat();
  if (!clocked()) return play(byFighter, count);
  std::vector<glm::vec2> before;
  before.reserve(fighters_.size());
  for (const Fighter& f : fighters_) before.push_back(f.pos);
  chapter();
  play(byFighter, count);
  tide(byFighter, count, before);
}

void World::play(const Input* byFighter, size_t count) {
  ++tick_;
  if (script_ && script_->before) rng_ = script_->before;
  said_.bars = bars(), stepping_ = true;
  said_.before = rng_, said_.in.clear();
  bool everybody = false;                        // all players and bots have made up their minds
  const auto agreed = [&] {
    if (everybody) return;
    everybody = true;
    if (script_ && script_->after) rng_ = script_->after;
    said_.after = rng_;
  };
  events_.clear();
  events_.swap(pending_);
  Ops ops{*this};
  phaseTime_ += kStep;
  if (phase_ == Phase::Countdown && betweenRounds() && !shopped_ && phaseTime_ > -kEps) {
    ops.openShop();
  } else if (phase_ == Phase::Shop) {
    for (Fighter& f : fighters_) if (f.brain == Brain::Bot && !f.done) ops.trade(f, kDone);      // took over from a player in the middle of it
    if ((shopTime() > 0 && phaseTime_ >= shopTime()) || std::all_of(fighters_.begin(), fighters_.end(), [](const Fighter& f) { return f.done || (f.brain != Brain::Human && f.brain != Brain::Bot); })) ops.closeShop();
  } else if (phase_ == Phase::Countdown && phaseTime_ >= kCountdown - kEps) {
    phase_ = Phase::Fighting;
    phaseTime_ = 0;
    events_.push_back({EventKind::RoundStart, -1, -1, -1, {0, 0}, {0, 1}, 0, {}});
    for (Fighter& f : fighters_) ops.trigger(f, When::Start);
  } else if (phase_ == Phase::RoundOver && phaseTime_ >= rest_ - kEps && !matchOver()) {
    ++round_;
    ops.resetRound(events_);
    if (toWin_ > 0 && !betweenRounds()) phaseTime_ = -kBetween;
  }

  ops.knell();
  ops.prize();
  // Everyone decides on the same picture of the world, then everyone acts.
  std::vector<Input> inputs(fighters_.size());
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter& f = fighters_[i];
    inputs[i].aim = f.pos + dirOf(f.facing);
    if (f.brain == Brain::Creature) agreed();
    if (script_ && i < script_->in.size()) inputs[i] = script_->in[i];
    else if (f.brain == Brain::Human && i < count) inputs[i] = byFighter[i];
    else if (f.brain == Brain::Bot) inputs[i] = ops.decided(f);
    else if (f.brain == Brain::Creature) inputs[i] = f.twin == 1 && fighters_[size_t(f.owner)].split > 0 ? Ops::reflected(fighters_[size_t(f.owner)], inputs[size_t(f.owner)], fighters_[size_t(f.owner)].axis) : ops.serve(f);
    if (f.brain == Brain::Dummy && f.knock == glm::vec2(0)) {   // walks back after being knocked away, so it stays easy to train on
      const glm::vec2 back = f.home - f.pos;
      const float d = glm::length(back);
      if (d > .3f) inputs[i].move = back / d * std::min(1.f, d), inputs[i].aim = f.pos + back;
      else if (const Fighter* king = regentFor(f)) inputs[i].aim = king->pos;      // it can't help looking, or nobody could practise driving it mad
    }
    if (!finite(inputs[i].move)) inputs[i].move = {0, 0};
    if (!finite(inputs[i].aim)) inputs[i].aim = f.pos + dirOf(f.facing);
    if (!everybody) said_.in.push_back(inputs[i]);
  }
  agreed();
  ops.court();
  for (size_t i = 0; i < fighters_.size(); ++i) if (swarms(fighters_[i])) ops.swarm(fighters_[i], inputs[i]);
  ops.dread();
  for (size_t i = 0; i < fighters_.size(); ++i) ops.control(fighters_[i], inputs[i]);
  ops.separate();
  ops.portals();
  for (Fighter& f : fighters_) if (f.still > 0 && f.bay == Bay::Out) f.stillAt = f.pos;      // the bubble stays around whoever made it
  for (Fighter& f : fighters_) if (def(f.def).coil.exists()) ops.coil(f); else ops.blow(f);
  for (Fighter& f : fighters_) if (heaves(f)) ops.chain(f, inputs[size_t(f.id)]);
  ops.orbs();
  ops.beams();
  size_t kept = 0;
  for (size_t i = 0; i < projectiles_.size(); ++i) {
    if (ops.stops(projectiles_[i])) { if (kept != i) projectiles_[kept] = std::move(projectiles_[i]); ++kept; continue; }
    if (!ops.advance(projectiles_[i], ops.portalAhead(projectiles_[i], projectiles_[i].effect.speed * kStep))) continue;
    ops.passPortal(projectiles_[i]);
    if (kept != i) projectiles_[kept] = std::move(projectiles_[i]);
    ++kept;
  }
  projectiles_.erase(projectiles_.begin() + std::ptrdiff_t(kept), projectiles_.end());
  projectiles_.insert(projectiles_.end(), ops.rolls.begin(), ops.rolls.end());
  std::erase_if(lobs_, [&](Lob& l) { return !ops.stops(l) && !ops.fly(l); });
  std::erase_if(zones_, [&](Zone& z) { return !halted(z.pos, z.team) && !ops.burn(z); });
  std::erase_if(echoes_, [&](Echo& x) { return !halted(x.pos(), x.team) && !ops.retrace(x); });
  std::erase_if(boards_, [&](Board& b) { return !ops.board(b); });
  ops.things();
  ops.late();
  for (Fighter& f : fighters_) ops.bleed(f);
  ops.applyHits();
  ops.streaks();                                 // a shot doesn't count for itself yet
  ops.hunger();
  ops.deaths();
  ops.rounds();
  for (Fighter& f : fighters_) ops.animate(f, kStep);
  ops.listen();
  stepping_ = false;
}

float World::Ops::random() {
  uint32_t& s = w.rng_;
  s ^= s << 13, s ^= s >> 17, s ^= s << 5;
  return float(s >> 8) / 16777216.f;
}

Event& World::Ops::emit(EventKind kind, const Fighter& f, glm::vec2 dir, int slot) {
  Event e;
  e.kind = kind, e.fighter = f.id, e.slot = slot, e.pos = f.pos, e.dir = dir, e.item = item;
  w.events_.push_back(std::move(e));
  return w.events_.back();
}

bool World::Ops::canHit(int team, const Fighter& t) const {
  return w.phase_ == Phase::Fighting && t.team != team && t.act != Act::Dead && t.health > 0 && t.invulnerable <= 0 && t.bay != Bay::Then;      // whoever has gone through a window is not here
}

void World::Ops::face(Fighter& f, glm::vec2 dir, float rate) {
  const float diff = std::remainder(angleOf(dir) - f.facing, 2 * kPi), most = rate * kStep;
  f.facing = std::remainder(f.facing + std::clamp(diff, -most, most), 2 * kPi);
}

void World::Ops::faceEnemy(Fighter& f) {
  const Fighter* best = nullptr;
  for (const Fighter& o : w.fighters_)
    if (o.team != f.team && o.act != Act::Dead && (!best || glm::distance(o.pos, f.pos) < glm::distance(best->pos, f.pos))) best = &o;
  glm::vec2 dir = norm(best ? best->pos - f.pos : -f.pos, {0, 1});
  if (w.def(f.def).flat) f.nose = dir.x < 0 ? 2 : 0, dir = f.ahead();
  f.facing = angleOf(dir);
  f.castDir = dir;
}

void World::Ops::toHome(Fighter& f) {
  Fighter fresh;
  fresh.id = f.id, fresh.def = fresh.self = f.self, fresh.team = f.team, fresh.brain = f.brain, fresh.home = f.home, fresh.owner = f.owner, fresh.camp = f.camp, fresh.fly = f.fly, fresh.twin = f.twin;
  fresh.pos = fresh.castPoint = f.home;
  fresh.facing = f.facing, fresh.castDir = dirOf(f.facing);
  fresh.sheathed = w.def(f.self).sheath.exists();
  if (f.brain == Brain::Creature) fresh.act = Act::Dead, fresh.actTime = 1000;
  if (f.wild()) fresh.respawn = .8f + .15f * float(f.id % 7);      // one after the other, once the fight is on
  std::copy(std::begin(f.items), std::end(f.items), fresh.items), std::copy(std::begin(f.worth), std::end(f.worth), fresh.worth), std::copy(std::begin(f.imbued), std::end(f.imbued), fresh.imbued);
  fresh.gold = f.gold, fresh.vivid = f.vivid;
  fresh.speed = f.speed, fresh.touch = f.touch, fresh.songs = f.songs, std::copy(std::begin(f.heard), std::end(f.heard), fresh.heard);
  std::copy(std::begin(f.boons), std::end(f.boons), fresh.boons), std::copy(std::begin(f.quests), std::end(f.quests), fresh.quests);
  const HangarDef& hangar = w.def(f.self).hangar;
  if (hangar.keeps) std::copy(std::begin(f.fitted), std::end(f.fitted), fresh.fitted);
  for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i)) fresh.itemTally[i] = d->trick.kind == Trick::Ledger || d->trick.kind == Trick::Reaper || d->trick.kind == Trick::Egg ? f.itemTally[i] : d->trick.kind == Trick::Moths ? d->trick.most : 0.f;
  if (f.brain != Brain::Creature) fresh.health = w.most(fresh), fresh.body = w.swarms(fresh) ? w.bodyOf(fresh) : 0.f;
  if (f.def == f.self) std::copy(std::begin(f.pick), std::end(f.pick), fresh.pick);   // the player's choices outlast the round
  if (!hangar.keeps) for (const RefitDef& r : hangar.refits) if (r.pick > 0) fresh.pick[r.slot] = 0;
  fresh.library = std::move(f.library);                                               // and so does the deck
  f = fresh;
  Memory& m = w.memory_[size_t(f.id)];
  const BotLevel level = m.level;
  const uint8_t order = m.order;
  m = Memory{};
  m.level = level, m.order = order;
  if (f.brain == Brain::Creature) return;
  hang(f);
  f.bulk = w.def(f.def).coil.start, f.hood = f.storm = 0, f.scoured.clear();
  equip(f);
  for (int s = 0; s < SlotCount; ++s) f.cooldown[s] = w.def(f.def).abilities[s].warmup;
  m.think = random(.15f, .5f);  // nobody reacts to the gong instantly
}

// Full magazines and charges, and a fresh hand.
void World::Ops::equip(Fighter& f) {
  const CharacterDef& d = w.def(f.def);
  if (d.deck.exists()) {
    if (f.library.empty()) gather(f);
    shuffle(f);
  }
  for (int s = 0; s < kInputSlots; ++s) {
    if (int(f.pick[s]) >= d.choices(s)) f.pick[s] = 0;
    if (!w.owns(f, s, f.pick[s])) { f.pick[s] = 0; for (int i = d.choices(s); --i >= 0;) if (w.owns(f, s, i)) f.pick[s] = uint8_t(i); }
    f.stock[s] = float(w.charges(f, s));
  }
  fill(f);
}
void World::Ops::fill(Fighter& f) {
  for (int i = 0; i < int(std::size(f.magazine)); ++i) f.magazine[i] = i < w.def(f.def).choices(Slot::Attack) ? uint8_t(w.ammo(f, i)) : uint8_t(0);
  f.shells = f.magazine[f.pick[Slot::Attack]];
  f.reload = f.reloadFor = 0;
}

void World::Ops::resetRound(std::vector<Event>& out) {
  w.forget();
  w.projectiles_.clear();
  w.lobs_.clear();
  w.echoes_.clear();
  w.zones_.clear();
  w.things_.clear();
  w.noises_.clear();
  w.boards_.clear();
  w.orbs_.clear();
  w.late_.clear();
  w.prize_ = {};
  w.crates_.clear(), w.stowed_ = 0;
  w.damage_.clear();
  w.collapse();
  w.rebuild();
  w.phase_ = Phase::Countdown;
  w.phaseTime_ = 0;
  w.shopped_ = false;
  w.maw_ = {};
  if (w.sides() > 2) {                           // everybody starts where another one did, so that nobody has the best place for the whole match
    Fighter* last = nullptr;
    glm::vec2 first{0};
    for (Fighter& f : w.fighters_) {
      if (f.brain == Brain::Dummy || f.brain == Brain::Creature) continue;
      if (last) last->home = f.home; else first = f.home;
      last = &f;
    }
    last->home = first;
  }
  for (Fighter& f : w.fighters_) toHome(f);
  for (Fighter& f : w.fighters_) {
    if (f.brain == Brain::Creature) continue;
    faceEnemy(f), muster(f);
    Event e;
    e.kind = EventKind::Respawn, e.fighter = f.id, e.pos = f.pos, e.dir = dirOf(f.facing);
    out.push_back(e);
  }
}

void World::Ops::control(Fighter& f, const Input& given) {
  const Input in = w.def(f.self).clock.exists() ? allowed(f, given) : given;
  Memory& m = w.memory_[size_t(f.id)];
  if (in.order != m.order) {
    m.order = in.order;
    if (in.order == kGoThere || in.order == kHelpMe) ping(f, in.order == kHelpMe, in.aim); else trade(f, in.order);
  }
  const bool waiting = w.phase_ == Phase::Countdown || w.phase_ == Phase::Shop;
  if (f.act == Act::Dead) {
    if (f.wild()) return lurk(f);
    if (f.brain != Brain::Dummy || w.phase_ != Phase::Fighting) return;
    countDown(f.respawn);
    if (f.respawn > 0) return;
    toHome(f), muster(f);
    emit(EventKind::Respawn, f, dirOf(f.facing));
    return;
  }
  if (f.bay == Bay::Then) return;                // it is there, and not here
  if (f.bay == Bay::Later) return later(f, in);
  if (w.def(f.self).clock.exists() && !f.twin && w.phase_ == Phase::Fighting) {
    clockwork(f, given);
    if (f.act == Act::Dead || (f.bay != Bay::Out && f.bay != Bay::Planning)) return;
  }
  if (f.brain == Brain::Creature) {
    countDown(f.entering);
    if (f.wild()) graze(f);
    else if (w.phase_ == Phase::Fighting && !f.fly && !f.twin) f.life -= kStep;
    if (!f.wild() && (f.life <= 0 || w.fighters_[size_t(f.owner)].act == Act::Dead)) return dismiss(f);
  }
  const CharacterDef& d = w.def(f.def);
  const float hurry = w.hurry(f);
  keepTime(f, in);
  if (!waiting)
    for (int s = 0; s < SlotCount; ++s) {
      if (s == f.songSlot) continue;             // the wait for a song begins when it ends
      if (s != d.swap.slot || !f.swapped) countDown(f.cooldown[s], (1 + f.quick + hurry) * (s == Slot::Ult ? w.charging(f) : 1.f));   // what took the other weapon out recharges once that is put away
      countDown(f.rest[s]);
      const float most = s < kInputSlots ? float(w.charges(f, s)) : 1.f;
      if (most > 1 && f.stock[s] > most) f.stock[s] = most;              // sold what held the others
      if (most > 1 && f.stock[s] < most && f.cooldown[s] <= 0) {
        f.stock[s] += 1;
        if (f.stock[s] < most) f.cooldown[s] = w.cooldown(f, s, 0);
      }
    }
  for (float* t : {&f.invulnerable, &m.flinch, &f.shielded, &f.hearing, &f.shown, &f.guard, &f.ward, &f.answer, &f.bore}) countDown(*t);
  if (m.vain > 0) {                              // as long as the blade is out, a shot can still run into it
    countDown(m.vain);
    if (m.vain <= 0 && w.phase_ == Phase::Fighting) f.rack[Slot::Attack][m.vainPick] = w.def(f.def).ability(Slot::Attack, m.vainPick).missed;
  }
  if (!waiting) for (auto& row : f.rack) for (float& t : row) countDown(t, 1 + f.quick + hurry);
  for (float& t : f.again) countDown(t);
  if (f.shielded <= 0) f.shield = 0;
  wear(f);
  if (f.form > 0) f.form = std::max(kFormOver, f.form - (w.phase_ == Phase::Fighting ? kStep : 0.f));
  rage(f);
  if (f.bay == Bay::Gone) return unhatched(f, in);
  if (f.bay != Bay::Out && f.bay != Bay::Planning) return hangar(f, in);
  if (f.aloft() && f.bay != Bay::Planning) return glide(f, in);
  if (d.flat) heading(f, in);
  else if (in.turn != 0 && !in.draft) turn(f, in);
  cards(f, in);
  grow(f, in);
  command(f, in);
  if (d.eyes.exists()) {
    f.rise = in.rise;
    const AbilityDef& gun = w.ability(f, Slot::Attack);
    const bool up = in.sights && gun.sights.exists() && f.stunned <= 0 && !f.dashing && f.reload <= 0 && f.cooldown[Slot::Attack] < 4 && (f.castSlot < 0 || f.castSlot == Slot::Attack);
    f.sights = std::clamp(f.sights + (up ? kStep : -kStep * 1.4f) / gun.sights.time, 0.f, 1.f);
  }
  if (w.loadsByHand(f)) {                        // the player wants it loaded now. While the key is down that waits for the end of a shot or another move
    if (!in.grow) m.grew = false;
    else if (!m.grew && f.castSlot < 0 && !f.swapped) m.grew = true, m.sinceShot = f.shells < w.ammo(f, f.pick[Slot::Attack]) ? 100 : m.sinceShot;
  }

  // A press is remembered for a moment, and for as long as it is held. Only the attack repeats while held.
  // One that comes during another move or a stun waits for the end of it, so that nothing the player asked for gets lost.
  const bool hindered = f.castSlot >= 0 || f.stunned > 0 || f.slip > 0;
  if (f.scripting > 0) {
    const Fighter& whom = w.fighters_[size_t(f.scriptFor)];
    countDown(f.scripting);
    if (f.scripting <= 0 || whom.act == Act::Dead || whom.bay != Bay::Out || (in.grow && !m.grew)) shelve(f);
  }
  const bool leapPressed = in.hold[Slot::Dash] && !m.held[Slot::Dash];
  for (int s = 0; s < kInputSlots; ++s) {
    const bool old = m.spent[s];                 // the key was down for something else, and coming up it means nothing either
    if (!in.hold[s]) m.spent[s] = false;
    const bool pressed = in.hold[s] && !m.held[s];
    if (d.music.exists()) {
      const int key = s == Slot::Skill ? 0 : s == Slot::Skill2 ? 1 : s == Slot::Skill3 ? 2 : -1;
      if (pressed && (!f.playing() || key < 0)) {      // of several presses for one blow the worst counts, or hammering would find the beat by itself
        const uint8_t now = uint8_t(w.judged(f, w.toBeat(f)));
        m.beat[s] = m.beat[s] != Unheard && m.buffer[s] > 0 ? std::min(m.beat[s], now) : now;
      }
      if (key >= 0 && (f.playing() || f.hush > 0)) {       // they are the keys of the organ now
        if (f.playing() && !waiting) playKey(f, key, pressed, in);
        m.buffer[s] = m.queue[s] = 0, m.held[s] = m.spent[s] = in.hold[s];
        continue;
      }
    }
    if (f.scripting > 0 && s != Slot::Attack) {            // each key stands for the same one of the other fighter
      if (pressed && w.scriptable(w.fighters_[size_t(f.scriptFor)], s)) prescribe(f, s);
      m.buffer[s] = m.queue[s] = 0, m.held[s] = m.spent[s] = in.hold[s];
      continue;
    }
    const bool lets = w.ability(f, s).onRelease, wanted = lets ? m.held[s] && !in.hold[s] && !old : in.hold[s] && !m.spent[s];
    countDown(m.queue[s]);
    if (wanted) {
      m.buffer[s] = kBuffer;
      if (lets || !m.held[s]) m.queue[s] = kPatience;      // only the press itself waits: a key still down from the last blow is not a second one
      if (lets) m.wish[s] = in.aim;
    } else if (m.held[s] && m.queue[s] <= 0 && (s == Slot::Attack || w.ability(f, s).charge.exists())) {
      m.buffer[s] = 0;                           // it has had its blow or its charge
    } else if (!hindered || m.queue[s] <= 0) {
      countDown(m.buffer[s]);
    }
    m.held[s] = in.hold[s];
  }

  const bool canMove = f.stunned <= 0 && f.entering <= 0 && !waiting, canAct = canMove && f.slip <= 0 && !w.walks(f);
  items(f, in, canAct);
  if (f.castSlot >= 0) {
    const AbilityDef& a = w.casting(f);
    f.castTime += kStep * w.pace(f, f.castSlot);
    if (a.track && f.castTime < a.castTime) f.castDir = norm(in.aim - f.pos, f.castDir), f.castRise = f.rise;
    fireEffects(f);
    if (f.castSlot >= 0) beam(f, in);
    if (f.castSlot == Slot::Dash && a.hop.window > 0) hop(f, in, leapPressed);
    if (f.castSlot >= 0 && !f.dashing && f.castTime >= a.castTime + a.recover - kEps) f.castSlot = -1, f.castTime = 0, f.hops = 0;
  }
  if (f.aloft() && f.bay != Bay::Planning) return;
  if (w.ability(f, Slot::Attack).shells > 0) load(f);
  if (w.ability(f, Slot::Attack).heat.exists()) cool(f);
  charge(f, in, canAct);
  if (canAct && w.phase_ == Phase::Fighting) {
    if (f.swapped && f.shots <= 0 && f.castSlot < 0) {
      if (!in.hold[Slot::Attack]) m.buffer[Slot::Attack] = m.queue[Slot::Attack] = 0;      // the click of the last shot does not fire the other weapon as well
      startCast(f, Slot::SwapBack, in);
    }
    if (f.form == kFormOver && f.castSlot < 0) { if (w.def(f.def).abilities[Slot::Ult].exists()) startCast(f, Slot::Ult, in); else become(f, f.self, 0); }
    // A dash is an escape and goes first. The rest follows in the order it was pressed, and keys that are merely still down come last.
    std::array<int, 6> order{Slot::Dash, Slot::Ult, Slot::Skill, Slot::Skill2, Slot::Skill3, Slot::Attack};
    const auto waits = [&](int slot) { return m.queue[slot] > 0 ? m.queue[slot] : 2 * kPatience; };
    std::stable_sort(order.begin() + 1, order.end(), [&](int x, int y) { return waits(x) < waits(y); });
    for (const int pressed : order) {
      const int s = pressed == Slot::Attack && f.swapped ? int(Slot::AltAttack) : pressed;
      const AbilityDef& a = w.ability(f, s);
      if (d.coil.exists() && (pressed == Slot::Attack || pressed == Slot::Dash)) continue;      // both only make it sprint, see crawl()
      if (d.bell.exists() && pressed == Slot::Attack) continue;      // it only shortens the chain, see chain()
      if (m.buffer[pressed] <= 0 || !a.exists() || a.charge.exists() || !w.ready(f, s) || (f.charging > 0 && pressed == Slot::Attack)) continue;
      if (f.swapped && (s == d.swap.slot || (s == Slot::AltAttack && f.shots <= 0))) continue;
      if ((a.needsRage && !f.enraged) || (a.shells > 0 && f.shells <= 0)) continue;
      if (f.rooted > 0 && std::any_of(a.effects.begin(), a.effects.end(), [](const Effect& e) { return e.kind == EffectKind::Dash || e.kind == EffectKind::Ride || e.kind == EffectKind::Moor; })) continue;
      if (a.inLeap && f.castSlot == Slot::Dash && w.casting(f).hop.window > 0) {
        m.buffer[pressed] = m.queue[pressed] = 0;
        shootInLeap(f, in);
        break;
      }
      if (!(s == Slot::Dash && w.beam(f)) && !gives(f, s)) continue;        // a dash cuts a beam short
      m.buffer[pressed] = m.queue[pressed] = 0;
      m.spent[pressed] = pressed != Slot::Attack && !a.onRelease;      // that key may be down again already, for the next one
      Input to = in;
      if (a.onRelease) to.aim = m.wish[pressed];
      if (d.coil.exists() && s != Slot::Ult) to.aim = f.pos + dirOf(f.facing) * 4.f;      // the pointer only steers, and says where a storm goes
      startCast(f, s, to);
      break;
    }
  }
  if (d.coil.exists() && !f.dashing) crawl(f, in, canAct);
  else if (f.clapper == Clapper::Moored) orbit(f, in, canMove);
  else move(f, in, canMove);
}

// The part of a move after its blow only holds up the same move and further attacks: any ability flows out of it, and an attack flows
// out of a dash. What comes before the blow is never cut short by the fighter's own keys.
bool World::Ops::gives(const Fighter& f, int slot) const {
  if (f.castSlot < 0) return true;
  if (f.dashing || f.castSlot == Slot::SwapBack || f.castTime < w.casting(f).castTime - kEps) return false;
  if (f.castSlot == Slot::Dash) return slot != Slot::Dash || w.casting(f).hop.window > 0;
  return slot != Slot::Attack && slot != Slot::AltAttack && slot != f.castSlot;
}

// Stunned in the middle of it, or what it needs is gone. A cast that has done nothing yet costs nothing, but it has to be started anew.
void World::Ops::breakOff(Fighter& f) {
  if (f.castSlot < 0) return;
  Memory& m = w.memory_[size_t(f.id)];
  const int slot = f.castSlot;
  const AbilityDef& a = w.casting(f);
  if (m.nextEffect == 0) {
    if (a.shells > 0 && !a.perShot && slot == Slot::Attack && f.castPick == f.pick[slot]) f.shells = std::min(w.ammo(f, f.castPick), f.shells + 1);
    if (slot == Slot::AltAttack) ++f.shots;
    if (slot < kInputSlots) f.again[slot] = a.from == AbilityDef::From::Again ? kAgainAnew : 0;
    if (slot < kInputSlots && f.castPick < kCarried) f.rack[slot][f.castPick] = std::min(f.rack[slot][f.castPick], kAfterBreak);
    if (!m.early && !a.free()) {
      if (a.charges > 1) f.stock[slot] = std::min(float(w.charges(f, slot)), f.stock[slot] + 1);
      else f.cooldown[slot] = std::min(f.cooldown[slot], kAfterBreak);
    }
    Event& e = emit(EventKind::Broken, f, f.castDir, slot);
    e.def = f.def, e.pick = f.castPick;
  }
  f.castSlot = -1, f.castTime = 0, f.hops = 0;
}

// The meter drains once it was full, and slowly drops when there is no fighting.
void World::Ops::rage(Fighter& f) {
  const RageDef& r = w.def(f.def).rage;
  Memory& m = w.memory_[size_t(f.id)];
  if (!r.exists() || w.phase_ != Phase::Fighting) return;
  m.calm += kStep;
  if (f.enraged) {
    f.rage = std::max(0.f, f.rage - kStep / r.lasts);
    if (f.rage > kEps) return;
    f.rage = 0;
    f.enraged = false;
    emit(EventKind::RageOver, f, dirOf(f.facing));
  } else if (m.calm > r.calm) {
    f.rage = std::max(0.f, f.rage - r.decay * kStep);
  }
}

void World::Ops::enrage(Fighter& f, float damage) {
  const RageDef& r = w.def(f.def).rage;
  if (!r.exists() || damage <= 0 || f.act == Act::Dead || f.health <= 0) return;
  w.memory_[size_t(f.id)].calm = 0;
  f.rage = std::min(1.f, f.rage + damage / r.full * (f.enraged ? r.refill : 1.f));
  if (f.enraged || f.rage < 1 - kEps) return;
  f.enraged = true;
  emit(EventKind::RageFull, f, dirOf(f.facing));
}

// Loads by itself: at once when empty, after a pause when not. Other moves only hold it up.
void World::Ops::load(Fighter& f) {
  const int gun = f.pick[Slot::Attack], most = w.ammo(f, gun);
  Memory& m = w.memory_[size_t(f.id)];
  m.sinceShot += kStep;
  if (f.castSlot >= 0 || f.stunned > 0 || f.swapped) return;      // not with another weapon in the hands
  if (f.reload > 0) {
    countDown(f.reload);
    if (f.reload <= 0) f.shells = most;
  } else if (f.shells < most && (f.shells <= 0 || m.sinceShot > kReloadIdle)) {
    f.reload = f.reloadFor = w.reloadTime(f, gun);
    emit(EventKind::Reload, f, dirOf(f.facing), Slot::Attack).amount = f.reload;
  }
}

void World::Ops::cool(Fighter& f) {
  const AbilityDef::Heat& h = w.ability(f, Slot::Attack).heat;
  Memory& m = w.memory_[size_t(f.id)];
  m.sinceShot += kStep;
  if (f.heat <= 0 || (!f.seized && m.sinceShot <= h.rest)) return;
  f.heat = std::max(0.f, f.heat - kStep / (f.seized ? h.seize : h.cool));
  if (f.heat <= 0 && f.seized) f.seized = false, emit(EventKind::Cooled, f, dirOf(f.facing), Slot::Attack);
}

// A press close to the landing chains the next hop. One that comes too early spoils this landing, so mashing the key doesn't help.
void World::Ops::hop(Fighter& f, const Input& in, bool pressed) {
  Memory& m = w.memory_[size_t(f.id)];
  const HopDef& h = w.def(f.def).abilities[Slot::Dash].hop;
  if (!f.dashing) m.grounded += kStep;
  if (pressed) {
    m.buffer[Slot::Dash] = 0;
    m.spent[Slot::Dash] = true;
    if (f.dashing && m.dashLeft > h.window + kEps) {
      if (!f.hopMissed) emit(EventKind::HopMissed, f, f.castDir, Slot::Dash);
      f.hopMissed = true;
    } else if (f.dashing || m.grounded <= h.window + kEps) {
      m.hopQueued = !f.hopMissed;
    }
  }
  if (w.anchored(f) > 0) m.hopQueued = false;
  if (f.dashing || !m.hopQueued) return;
  const int hops = std::min(f.hops + 1, h.max);
  startCast(f, Slot::Dash, in, hops);
}

// The leap stays what the fighter is doing, so that the chain goes on. The shot leaves at once and in every other way is the usual one.
void World::Ops::shootInLeap(Fighter& f, const Input& in) {
  Memory& m = w.memory_[size_t(f.id)];
  const Fighter leap = f;
  const size_t next = m.nextEffect;
  m.peace = 0;
  --f.shots;
  f.cooldown[Slot::AltAttack] = w.cooldown(f, Slot::AltAttack, 0);
  f.castSlot = Slot::AltAttack, f.castPick = 0, f.castDir = norm(in.aim - f.pos, dirOf(f.facing)), f.castRise = f.rise;
  f.castRaged = f.enraged, f.castLast = false, f.castBeat = Unheard, f.charged = 0;
  f.castTime = w.casting(f).castTime, m.nextEffect = 0;      // so late in the cast that all of it is due
  tally(f);
  fireEffects(f);
  f.castSlot = leap.castSlot, f.castPick = leap.castPick, f.castDir = leap.castDir, f.castRise = leap.castRise;
  f.castRaged = leap.castRaged, f.castLast = leap.castLast, f.castBeat = leap.castBeat, f.charged = leap.charged;
  f.castTime = leap.castTime, m.nextEffect = decltype(m.nextEffect)(next);
}

void World::Ops::tally(Fighter& f) {
  const int i = trick(f, Trick::Count);
  if (i < 0) return;
  const float most = w.item(f, i)->trick.most;
  f.itemTally[i] = f.itemTally[i] >= most ? 1.f : f.itemTally[i] + 1;
  if (f.itemTally[i] >= most) { Event& ev = emit(EventKind::ItemSprung, f, f.castDir); ev.item = f.items[i] - 1, ev.fx = w.item(f, i)->id; }
}

void World::Ops::startCast(Fighter& f, int slot, const Input& in, int hops, int pick) {
  Memory& m = w.memory_[size_t(f.id)];
  if (pick < 0) pick = w.choice(f, slot);
  if (f.cue && !(slot == Slot::Ult && f.form == kFormOver) && w.def(f.def).ability(slot, pick).from != AbilityDef::From::Answer) offScript(f, slot);
  if (w.def(f.def).court.exists()) m.aimed = in.aim;
  const AbilityDef& a = w.def(f.def).ability(slot, pick);
  m.nextEffect = 0, m.repaid = false;
  m.hopQueued = f.hopMissed = false;
  if (slot != Slot::Dash) m.peace = 0;
  f.hops = hops;
  if (slot == Slot::AltAttack) --f.shots;
  if (a.shells > 0) f.shells -= !a.perShot, f.reload = 0, m.sinceShot = 0;
  if (a.heat.exists()) {                         // for as long as firing it takes, so that faster guns get more shots out of it
    f.heat = std::min(1.f, f.heat + w.cooldown(f, slot, pick) / a.heat.burst), m.sinceShot = 0;
    if (f.heat >= 1 - kEps) f.seized = true, emit(EventKind::Seized, f, f.castDir, slot).amount = a.heat.seize;
  }
  f.castRaged = f.enraged;
  f.castBeat = Unheard;
  if (a.keepsTime() && slot < kInputSlots) {
    f.castBeat = std::max(uint8_t(Off), m.beat[slot]);     // a key that is only held down never hits the beat
    if (m.beat[slot] >= Near || (m.beat[slot] == Off && slot == Slot::Attack)) inTime(f, m.beat[slot], slot);      // getting away is never a mistake
    m.beat[slot] = Unheard;
  }
  f.castLast = a.shells > 0 && !a.perShot && f.shells == 0;
  if (slot < kInputSlots) f.again[slot] = a.from == AbilityDef::From::Again ? 0 : a.again;
  f.charged = a.charge.exists() ? std::min(1.f, f.charging / a.charge.full + kEps) : 0;
  f.charging = 0, f.chargeSlot = -1;
  const std::vector<Effect>& effects = a.list(f.castRaged, f.castLast, f.charged >= 1, f.castBeat);
  const bool web = std::any_of(effects.begin(), effects.end(), [](const Effect& e) { return e.web; });
  m.early = !a.free() && w.wait(f, slot) > 0 && !a.sooner.empty();   // paid for in another way
  m.goal = a.from == AbilityDef::From::ToCard ? f.foothold : 0, m.leapt = f.lift;
  if (m.early || a.free()) {
  } else if (a.charges > 1) {
    if (f.stock[slot] >= float(w.charges(f, slot))) f.cooldown[slot] = w.cooldown(f, slot, pick);
    f.stock[slot] -= 1;
  } else {
    f.cooldown[slot] = w.cooldown(f, slot, pick);
  }
  if (a.rest > 0 && slot < kInputSlots && pick < kCarried) f.rack[slot][pick] = w.rest(f, slot, pick);
  f.castSlot = slot, f.castPick = uint8_t(pick), f.castTime = 0, f.actTime = 0;
  f.castRise = f.rise;
  const Thing* goal = hanging(f, m.goal);
  const glm::vec2 toAim = (goal ? goal->pos : in.aim) - f.pos;
  f.castDir = hops > 0 ? f.castDir : norm(toAim, dirOf(f.facing));
  if (a.forward) f.castDir = f.ahead();
  if (slot == Slot::Dash && !a.free() && !web && glm::length(in.move) > .1f) f.castDir = glm::normalize(in.move);  // dash where you run
  const float farther = w.extent(f, slot).range;
  float reach = 0;
  bool leaps = false, over = false;
  for (const Effect& e : effects) {
    if (e.kind == EffectKind::AreaBurst || e.kind == EffectKind::Lob || e.kind == EffectKind::Place || e.kind == EffectKind::Summon || e.kind == EffectKind::Window || e.kind == EffectKind::Moor || e.toAim) reach = std::max(reach, e.range * farther);
    if (e.bats) reach = std::max(reach, kBatted);
    leaps |= e.toAim && e.kind == EffectKind::Dash, over |= e.over;
  }
  if (a.from == AbilityDef::From::OffCard) reach += w.def(f.def).grow.farther * float(std::max(0, m.leapt - 1));
  if (goal) reach = std::max(reach, glm::length(toAim));
  m.castReach = std::min(reach, glm::length(toAim));
  if (leaps && !over) m.castReach *= sweepCircle(w.ground(), f.pos, f.pos + f.castDir * m.castReach, w.def(f.def).width(), !web).t;   // comes down in front of a wall
  f.castPoint = f.pos + f.castDir * m.castReach;
  if ((over || web) && !goal) {                  // comes down where there is room
    const glm::vec2 spot = freeSpot(w.ground(), glm::clamp(f.castPoint, -w.arena().half, w.arena().half), w.def(f.def).width());
    if (over || !sweepCircle(w.ground(), f.pos, spot, w.def(f.def).width() - .02f, false).hit) f.castPoint = spot;   // a line stays clear of tall walls; endDash() finds the room then
    m.castReach = glm::distance(f.castPoint, f.pos), f.castDir = norm(f.castPoint - f.pos, f.castDir);
  }
  if (a.lunge > 0) lunge(f, a);
  Event& e = emit(EventKind::CastStart, f, f.castDir, slot);
  e.fx = a.fx;
  e.def = f.def, e.pick = pick;
  e.amount = effects.empty() ? 0 : effects.front().at / w.pace(f, slot);
  const bool weapon = slot == Slot::Attack || slot == Slot::AltAttack;
  if (weapon) tally(f);
  if (slot == Slot::Skill || slot == Slot::Skill2 || slot == Slot::Skill3) die(f, slot, pick);
  fireEffects(f);
  if (slot == Slot::Dash) trigger(f, When::Dash);
  if (!weapon && slot < kInputSlots) trigger(f, When::Cast, -1, slot);
  if (const int i = slot == Slot::Skill || slot == Slot::Skill2 || slot == Slot::Skill3 ? trick(f, Trick::Coin) : -1; i >= 0 && random() < w.item(f, i)->trick.amount) {
    if (a.charges > 1) f.stock[slot] = std::min(float(w.charges(f, slot)), f.stock[slot] + 1);
    else f.cooldown[slot] = std::min(f.cooldown[slot], .4f);
    if (pick < kCarried) f.rack[slot][pick] = std::min(f.rack[slot][pick], .4f);
    Event& ev = emit(EventKind::ItemSprung, f, f.castDir);
    ev.item = f.items[i] - 1, ev.fx = w.item(f, i)->id;
  }
}

void World::Ops::fireEffects(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  const std::vector<Effect>& effects = w.castEffects(f);
  float strength = w.strength(f, f.castSlot, f.castPick), way = 1;
  if (f.castSlot >= 0) if (const AbilityDef::Charge& c = w.casting(f).charge; c.exists()) way = c.weak + (1 - c.weak) * f.charged;   // struck before it was full
  const bool rebuilt = w.rebuilt(f, f.castSlot);
  if (f.castSlot >= 0 && w.casting(f).from == AbilityDef::From::OffCard) strength *= 1 + w.def(f.def).grow.stronger * float(std::max(0, m.leapt - 1));
  const bool weapon = f.castSlot == Slot::Attack || f.castSlot == Slot::AltAttack;
  if (const MusicDef& music = w.def(f.def).music; music.exists()) {
    strength *= w.flair(f);
    if (weapon && f.castBeat == Sharp && w.swells(f)) strength *= 1 + music.swell.boost;
    if (weapon && f.castBeat >= Near) strength *= 1 + std::max(0.f, w.stats(f).rate);      // the beat can't come sooner, so quicker hands hit harder
  }
  const Extent extent = w.extent(f, f.castSlot);
  if (const int i = weapon ? trick(f, Trick::Count) : -1; i >= 0 && f.itemTally[i] >= w.item(f, i)->trick.most) strength *= 1 + w.item(f, i)->trick.amount;
  while (f.castSlot >= 0 && m.nextEffect < effects.size() && effects[m.nextEffect].at <= f.castTime + kEps) {
    if (m.nextEffect == 0 && !spend(f)) return;            // whoever is stunned before that keeps it
    const Effect& e = effects[m.nextEffect++];
    if (m.nextEffect == 1 && w.casting(f).song.exists()) openSong(f, f.castSlot, f.castPick);
    if (f.castSlot == Slot::Attack && e.kind == EffectKind::MeleeCone && w.casting(f).missed > 0) m.vain = std::max(kStep, e.guard), m.vainPick = f.castPick;
    if (f.castSlot == Slot::Attack && w.casting(f).perShot && e.kind == EffectKind::Projectile) {
      if (f.shells <= 0) continue;                         // the burst ends where the magazine does
      --f.shells, m.sinceShot = 0;
    }
    const float longer = weapon ? 1.f : 1 + w.stats(f).abilities + w.gift(f, f.castSlot).abilities;
    if (longer == 1 && way >= 1 && !rebuilt && extent.usual() && (strength == 1 || e.damage <= 0)) { if (!weapon) twice(f, e); fire(f, e); if (weapon) again(f, e), mimic(f, e); continue; }
    Effect better = w.refitted(f, f.castSlot, scaled(e, extent));
    better.damage *= strength * way, better.knockback *= way;
    if (e.kind == EffectKind::Dash) better.range *= way;
    better.shieldTime *= longer, better.burn *= longer, better.lasts *= longer, better.hear *= longer;
    if (!weapon) twice(f, better);                          // before that, because some moves end the cast
    fire(f, better);
    if (weapon) again(f, better), mimic(f, better);
  }
}

void World::Ops::fire(Fighter& f, const Effect& e) {
  Memory& m = w.memory_[size_t(f.id)];
  const float radius = w.def(f.def).radius;
  if (e.purge > 0 && f.wound > 0) {
    const float gone = f.wound * std::min(1.f, e.purge);
    f.wound -= gone;
    m.woundRate *= 1 - std::min(1.f, e.purge);
    emit(EventKind::Purged, f, f.castDir, f.castSlot).amount = gone;
  }
  if (e.guard > 0) {
    if (e.guardAngle > kPi - .01f) f.ward = e.guard, f.wardReach = e.guardReach;
    else f.guard = e.guard, f.guardReach = e.guardReach, f.guardAngle = e.guardAngle;
  }
  if (f.bay == Bay::Planning && e.kind != EffectKind::Dash) {      // nothing comes of it yet
    Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
    ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick;
    return;
  }
  if (e.answer > 0) f.answer = e.answer;
  if (e.blade) f.sheathed = e.blade == 1 && w.def(f.def).sheath.exists();
  if (e.kind == EffectKind::Reap) return reap(f, e);
  if (e.tempo > 0) for (Thing& t : w.things_) if (t.owner == f.id) t.rest = std::max(0.f, t.rest - e.tempo);
  aid(f, e);
  if (e.pack) for (Fighter& o : w.fighters_) if (o.owner == f.id) aid(o, e);
  for (int i = 0; i < e.cards; ++i) drawCard(f);
  if (f.owner >= 0 && !f.twin && (e.heal > 0 || e.shield > 0 || e.haste > 0)) aid(w.fighters_[size_t(f.owner)], e);
  switch (e.kind) {
    case EffectKind::Aid: { Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot); ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick; return; }
    case EffectKind::Place: return place(f, e);
    case EffectKind::Trigger: return prompt(f, e);
    case EffectKind::Summon: return summon(f, e);
    case EffectKind::Become: return become(f, e.index, e.lasts);
    case EffectKind::Squares: return squares(f.id, f.team, f.castSlot, f.pos, e);
    case EffectKind::Rays: case EffectKind::Touch: case EffectKind::Sprint: return;      // for things, and for a body that is always there
    case EffectKind::Hood: case EffectKind::Storm: {
      if (e.kind == EffectKind::Hood) f.hood = e.duration, f.invulnerable = std::max(f.invulnerable, f.hood + kStep);
      else f.storm = e.duration, f.wind = f.castDir, f.scoured.clear();
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.kind == EffectKind::Storm ? w.stormReach(f) : e.duration;
      return;
    }
    case EffectKind::Feed: case EffectKind::Drag: {
      glm::vec2 at = f.pos;
      if (e.kind == EffectKind::Feed) at += dirOf(f.facing) * (e.range * sweepCircle(w.ground(), f.pos, f.pos + dirOf(f.facing) * e.range, radius, true).t), drop(at, float(e.amount));
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.range, ev.pos = at;
      if (e.kind == EffectKind::Feed) return;
      Event& all = emit(EventKind::Dragged, f, f.castDir, f.castSlot);
      all.fx = e.fx, all.amount = e.range;
      return;
    }
    case EffectKind::Rift:
      f.rift = w.def(f.def).glide.inside, f.castSlot = -1, f.castTime = 0, f.vel = f.knock = {0, 0};
      f.invulnerable = std::max(f.invulnerable, f.rift + kStep);
      emit(EventKind::Rifted, f, f.castDir, Slot::Ult).fx = e.fx;
      return;
    case EffectKind::Detonate: return detonate(f, e);
    case EffectKind::Refit: return dock(f);
    case EffectKind::Slip: return slip(f);
    case EffectKind::Swing: return;              // it does that by itself
    case EffectKind::Hurl: case EffectKind::Moor: case EffectKind::Counter: case EffectKind::Ride: case EffectKind::Toll: {
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.kind == EffectKind::Toll ? e.duration : glm::length(f.bobVel);
      return clapper(f, e);
    }
    case EffectKind::Script: return script(f, e);
    case EffectKind::Mask: {
      f.masked = e.duration;
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.duration;
      return;
    }
    case EffectKind::Window: case EffectKind::Split: case EffectKind::Borrow: case EffectKind::Rehearse: case EffectKind::Still: {
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.duration;
      if (e.kind == EffectKind::Window) openWindow(f);
      else if (e.kind == EffectKind::Split) part(f, e);
      else if (e.kind == EffectKind::Borrow) borrow(f, e);
      else if (e.kind == EffectKind::Rehearse) rehearse(f, e);
      else still(f, e);
      return;
    }
    case EffectKind::Hatch: case EffectKind::Post: case EffectKind::Frenzy: {
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.duration;
      if (e.kind == EffectKind::Hatch) hatch(f, f.pos - f.castDir * (radius * 2), kHatching);
      else if (e.kind == EffectKind::Frenzy) f.frenzy = e.duration;
      else {
        f.posting = e.duration, f.charted = false;
        for (Fighter& o : w.fighters_) if (o.fly && o.owner == f.id) o.told = false;
      }
      return;
    }
    case EffectKind::Recall: case EffectKind::Beam: {
      Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
      ev.fx = e.fx, ev.def = f.def, ev.pick = f.castPick, ev.amount = e.range;
      if (e.kind == EffectKind::Recall) { if (w.heaves(f)) clapper(f, e); else recall(f); }
      return;
    }
    default: break;
  }
  if (e.kind == EffectKind::Dash && w.casting(f).from == AbilityDef::From::Answer && w.anchored(f) > 0) return;
  if (e.kind == EffectKind::Dash) {
    if (f.dashing) endDash(f);
    f.dashing = true;
    const HopDef& h = w.casting(f).hop;
    m.dash = e, m.dashLeft = e.duration, m.dashVel = f.castDir * ((e.toAim ? m.castReach : e.range) / e.duration * (1 + h.gain * float(f.hops))), m.dashHits = 0;
    if (e.web) {                                 // from where the fighter is by now
      const glm::vec2 way = f.castPoint - f.pos;
      f.castDir = norm(way, f.castDir);
      m.castReach = glm::length(way) * sweepCircle(w.ground(), f.pos, f.castPoint, w.def(f.def).width() - .01f, false).t;
    }
    if (e.web) m.dashLeft = e.duration * std::max(.35f, m.castReach / e.range), m.dashVel = f.castDir * (m.castReach / m.dashLeft);   // a short pull takes less time
    if (const float quick = 1 + w.hurry(f); quick > 1) m.dashLeft /= quick, m.dashVel *= quick;
    m.dashFrom = f.pos, m.dashSlot = int8_t(f.castSlot);
    m.grounded = 0;
    if (h.window > 0 || e.over || e.web) f.air = m.dashLeft;
    f.perch = 0, f.lift = 0;
    if (e.over) { const Thing* goal = hanging(f, m.goal); f.lift = goal ? goal->level : std::max(uint8_t(1), m.leapt); }
    if (e.invulnerable) f.invulnerable = std::max(f.invulnerable, e.duration);
    if (e.vanish) f.vanished = m.dashLeft + kVanished;
    Event& ev = emit(EventKind::DashStart, f, f.castDir, f.castSlot);
    ev.fx = e.fx, ev.amount = float(f.hops);
    return;
  }
  if (e.kind == EffectKind::SwapWeapon) {
    f.swapped = e.shots > 0, f.shots = e.shots;
    f.reload = f.reloadFor = 0;                            // starts again once the first weapon is back
    f.cooldown[Slot::AltAttack] = 0;
    Event& ev = emit(EventKind::WeaponSwap, f, f.castDir, f.castSlot);
    ev.fx = e.fx, ev.amount = float(e.shots);
    return;
  }
  if (w.def(f.self).clock.exists()) noteShot(f);
  const size_t told = w.events_.size();
  Event& ev = emit(EventKind::EffectFired, f, f.castDir, f.castSlot);
  ev.fx = e.fx;
  ev.def = f.def, ev.pick = f.castPick;
  ev.amount = e.radius;
  if (e.kind == EffectKind::MeleeCone) {
    ev.amount = e.range;
    bool any = false;
    for (Thing& t : w.things_) {
      const glm::vec2 near = nearest(t, f.pos), to = near - f.pos;
      if (glm::length(to) > e.range || (glm::length(to) > .3f && std::abs(std::remainder(angleOf(to) - angleOf(f.castDir), 2 * kPi)) > e.halfAngle)) continue;
      any |= strike(t, f, e.damage, near, f.castDir);
    }
    for (const Fighter& t : w.fighters_) {
      if (!canHit(f.team, t) || t.up()) continue;
      const float tr = w.def(t.def).radius;
      const glm::vec2 at = w.flesh(t, f.pos), to = at - f.pos;
      const float d = glm::length(to);
      if (d - tr > e.range) continue;
      // Touching the edge of the cone is enough: widen the angle by the size of the target.
      const float widen = d > tr ? asinOf(tr / d) : kPi;
      if (std::abs(std::remainder(angleOf(to) - angleOf(f.castDir), 2 * kPi)) > e.halfAngle + widen) continue;
      if (sees(f.pos, at)) any = true, hits.push_back({f.id, t.id, f.castSlot, norm(to, f.castDir), e});
    }
    if (any && f.castSlot == Slot::Attack) met(f);
    if (e.bats) bat(f, e);
    swing(f.pos, f.castDir, e.range, e.halfAngle, blowOf(e, f.id, f.castSlot), e.damage);
  } else if (e.kind == EffectKind::AreaBurst) {
    glm::vec2 c = f.pos;
    if (e.range > 0) {
      // castPoint is as far as the longest burst of the ability reaches; shorter ones fall short of it.
      c = f.castPoint - f.castDir * std::max(0.f, m.castReach - e.range);
      c = glm::clamp(c, -w.arena().half, w.arena().half);
    }
    ev.pos = c;
    for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, c); glm::distance(near, c) <= e.radius) strike(t, f, e.damage, near, norm(near - c, f.castDir));
    const bool buried = overlaps(w.ground(), c, 0, false);
    for (const Fighter& t : w.fighters_) {
      if (!canHit(f.team, t) || t.up() || glm::distance(w.flesh(t, c), c) > e.radius + w.def(t.def).radius) continue;
      if (buried || sees(c, t.pos)) hits.push_back({f.id, t.id, f.castSlot, norm(t.pos - c, f.castDir), e});
    }
    blast(c, e.radius, blowOf(e, f.id, f.castSlot), e.damage);
    if (e.spends) f.spent = true;
  } else if (e.kind == EffectKind::Lob) {
    glm::vec2 to = f.castPoint - f.castDir * std::max(0.f, m.castReach - e.range);
    to = glm::clamp(to, -w.arena().half + kLobRadius, w.arena().half - kLobRadius);
    Lob l;
    l.id = w.newId(f.id);
    l.owner = f.id, l.team = f.team, l.slot = f.castSlot, l.effect = e, l.def = int16_t(f.def);
    l.from = f.pos;
    l.to = f.pos + (to - f.pos) * sweepCircle(w.ground(), f.pos, to, kLobRadius, false).t;   // a tall wall drops it at its foot
    l.flight = std::max(.25f, glm::distance(l.from, l.to) / e.speed);
    ev.pos = f.pos + f.castDir * radius;
    w.lobs_.push_back(std::move(l));
  } else {
    // Starts at the body centre and flies to the hand at once, so it cannot begin behind a thin wall.
    // The event tells of the whole volley, so it points down its middle.
    const float running = std::min(1.f, glm::length(f.vel) / w.def(f.def).speed);
    const glm::vec2 from = e.there ? m.boom : f.pos;
    const bool weapon = f.castSlot == Slot::Attack && item < 0, level = !weapon || !w.def(f.def).eyes.exists();
    const AbilityDef::Sights none{}, &sights = level ? none : w.casting(f).sights;
    const float spread = (e.spread + e.moveSpread * running) * (sights.exists() ? 1 - (1 - sights.steady) * f.sights : 1.f);
    const bool streak = (f.castSlot == Slot::Attack || f.castSlot == Slot::AltAttack) && !e.wielded && trick(f, Trick::Streak) >= 0;
    const int bank = (f.castSlot == Slot::Attack || f.castSlot == Slot::AltAttack) && !e.wielded && !e.through ? trick(f, Trick::Bank) : -1;
    int shot = 0;
    for (int i = 0; i < e.count; ++i) {
      glm::vec2 dir = f.castDir;
      if (e.count > 1) dir = dirOf(angleOf(dir) + e.fan * (float(i) / float(e.count - 1) - .5f));
      if (e.angle != 0) dir = dirOf(angleOf(dir) + e.angle);
      float climb = f.castRise;
      if (e.spread > 0 || e.moveSpread > 0) dir = dirOf(angleOf(dir) + random(-1, 1) * spread);
      if (!level && spread > 0) climb += random(-1, 1) * spread;
      if (i == 0) {
        const glm::vec2 middle = e.count > 1 ? f.castDir : dir;
        w.events_[told].dir = middle;
        w.events_[told].pos = from + middle * (radius + e.radius);
      }
      Projectile p;
      p.id = w.newId(f.id);
      p.owner = f.id, p.team = f.team, p.pos = from, p.vel = dir * e.speed, p.radius = e.radius, p.effect = e, p.slot = f.castSlot, p.def = int16_t(f.def), p.shot = shot, p.through = f.through;
      if (e.through) p.bore = 2;
      if (!level) p.level = false, p.height = w.def(f.def).eyes.height, p.climb = climb;
      if (weapon && f.bore > 0) p.bore = 1, p.effect.boreLeft = f.boreLeft;
      if (bank >= 0) p.effect.bounces += int(w.item(f, bank)->trick.most);
      if (streak && i == 0) p.shot = shot = p.id;
      if (e.toAim) p.effect.range = std::min(e.range, std::max(1.f, m.castReach));
      if (e.wielded) f.guard = 0;
      if (e.apart > 0 && e.count > 1) {          // side by side, as far as there is room
        const float off = (float(i) - float(e.count - 1) * .5f) * e.apart;
        const glm::vec2 to = f.pos + glm::vec2(dir.y, -dir.x) * off;
        p.pos = f.pos + (to - f.pos) * sweepCircle(w.ground(), f.pos, to, e.radius, false).t;
        p.side = off < -kEps ? -1 : off > kEps ? 1 : 0;
      }
      if (advance(p, portalAhead(p, std::min(radius + e.radius, e.range)))) passPortal(p), w.projectiles_.push_back(std::move(p));
    }
    if (e.returns && weapon) chorus(f, e);
  }
}

float World::Ops::struck(const Projectile& p, const Fighter& t, glm::vec2 from, glm::vec2 dir) const {
  if (p.level) return 1;
  const CharacterDef& d = w.def(t.def);
  const glm::vec2 to = t.pos - from;
  const float height = p.height + p.climb * glm::dot(to, dir), off = std::abs(to.x * dir.y - to.y * dir.x);
  if (t.up() || d.summon.flies) return height > 0 ? 1.f : 0.f;       // how high up it is only shows
  if (height < -p.radius || height > d.tall + p.radius) return 0;
  return p.effect.head > 0 && height > d.tall * .84f && off < std::max(.24f, d.radius * .45f) + p.radius ? 2.f : 1.f;
}

void World::Ops::spend(Projectile& p) { p.effect.damage *= p.effect.drop.at(p.travelled), p.effect.drop = {}; }

bool World::Ops::advance(Projectile& p, float distance) {
  if (p.home) {                                  // through everything, faster and faster, into the hand
    Fighter& owner = w.fighters_[size_t(p.owner)];
    if (owner.act == Act::Dead) return false;
    const glm::vec2 from = p.pos, way = owner.pos - from;
    const float far = glm::length(way), step = distance * std::min(1.f, .3f + p.travelled * .35f);
    p.vel = norm(way, {0, 1}) * p.effect.speed, p.travelled += step;
    p.pos = far <= step ? owner.pos : from + way * (step / far);
    for (const Fighter& t : w.fighters_)
      if (float at = 0; !(p.hitMask & bit(t.id)) && canHit(p.team, t) && !t.up() && w.brushes(from, p.pos, p.radius, t, at)) p.hitMask |= bit(t.id), hits.push_back({p.owner, t.id, p.slot, norm(p.vel, {0, 1}), p.effect});
    if (glm::distance(p.pos, owner.pos) > w.def(owner.def).radius) return true;
    if (p.effect.returns) return false;
    for (float& t : owner.again) t = 0;
    emit(EventKind::Returned, owner, norm(p.vel, {0, 1}), p.slot);
    return false;
  }
  mirror(p);
  if (p.home) return true;
  if (p.effect.wielded) return roam(p, distance);
  if (p.effect.seek > 0) seek(p);
  distance = std::min(distance, p.effect.range - p.travelled);
  if (drag(p)) { if (p.shot) shots.push_back({p.owner, p.shot, Shot::Missed}); return false; }
  const glm::vec2 dir = norm(p.vel, {0, 1}), from = p.pos, to = from + dir * distance;
  if (w.phase_ == Phase::Fighting) {
    const int before = p.sent;
    parry(p, from, from + dir * (distance * sweepCircle(w.ground(), from, to, p.radius, false).t));
    if (p.sent != before || p.home) return true;   // it goes from there in the next step
  }
  if (p.sent) p.level = true;
  const float high = p.height, low = p.height + p.climb * distance;      // now, and at the end of this step
  Sweep wall = p.bore == 2 ? sweepBorder(w.arena(), from, to, p.radius) : p.level ? sweepCircle(w.ground(), from, to, p.radius, false) : sweepOver(w.ground(), from, to, p.radius, high, low);
  if (!p.level && low <= 0 && high > 0 && (!wall.hit || high / (high - low) < wall.t)) wall = {true, high / (high - low), {0, 0}, -1, true};     // into the ground
  Thing* thing = nullptr;                        // the first one in the way, be it a wall somebody built or something smaller
  for (Thing& t : w.things_) {
    if (t.gone) continue;
    if (wall.built >= 0 && w.builtBy_[size_t(wall.built)] == t.id) thing = &t;
    const ThingDef& k = w.kind(t);
    float at = 0;
    if (p.effect.trade ? k.health <= 0 || !loose(t) : p.effect.through && t.id == p.last) continue;
    if (k.health <= 0 || (t.team == p.team && !p.effect.trade) || !k.walls.empty() || !sweepHits(from, to, p.radius, t.pos, k.radius, at) || (wall.hit && at > wall.t)) continue;
    if (!p.level && high + (low - high) * at > std::max(1.2f, k.radius * 2)) continue;
    wall = {true, at, {0, 0}, -1}, thing = &t;
  }
  if (float at = 0; p.bore != 2)                 // a long body in the way stops it, unless it flies over
    if (glm::vec2 away{0}; const Fighter* body = w.scales(p.team, from, to, p.radius, at, away))
      if ((!wall.hit || at < wall.t) && (p.level || high + (low - high) * at < 2 * w.thickness(*body) + p.radius)) {
        wall = {true, at, away, -1}, thing = nullptr;
        if (Event& ev = emit(EventKind::Turned, w.fighters_[size_t(p.owner)], away, p.slot); true) ev.other = body->id, ev.pos = from + (to - from) * at, ev.fx = p.effect.fx;
      }
  const auto ends = [&](Shot::Ends end) { if (p.shot) shots.push_back({p.owner, p.shot, end}); };
  const auto left = [&](float t) { return p.effect.drop.at(p.travelled + distance * t); };      // of its damage, that part of this step on
  const auto hit = [&](const Fighter& t, float at) {
    p.hitMask |= bit(t.id);
    ends(Shot::Hit);
    hits.push_back({p.owner, t.id, p.slot, dir, p.effect});
    hits.back().effect.damage *= left(at);
    if (struck(p, t, from, dir) > 1) hits.back().head = true, hits.back().effect.damage *= p.effect.head;
  };
  const Fighter* first = nullptr;
  float firstT = 2;
  for (const Fighter& t : w.fighters_) {
    float at = 0;
    const bool friendly = p.effect.trade && t.team == p.team && t.id != p.owner && t.act != Act::Dead && !t.aloft() && t.entering <= 0;
    if ((p.hitMask & bit(t.id)) || (!canHit(p.team, t) && !friendly)) continue;
    if (!w.brushes(from, to, p.radius, t, at) || (wall.hit && at > wall.t && (p.bore != 1 || wall.border)) || struck(p, t, from, dir) <= 0) continue;
    if (p.bore == 1 && wall.hit && at > wall.t) p.bore = 2, p.effect.damage *= p.effect.boreLeft;
    if (p.effect.pierce) hit(t, at);
    else if (at < firstT) first = &t, firstT = at;
  }
  if (first) {
    p.pos = from + (to - from) * firstT;
    if (first->team != p.team) hit(*first, firstT);
    if (Fighter& shooter = w.fighters_[size_t(p.owner)]; p.effect.trade && shooter.act != Act::Dead && !shooter.aloft() && w.anchored(shooter) <= 0) change(shooter, w.fighters_[size_t(first->id)], p.slot, p.effect.fx);
    burst(p, first->id);
    return false;
  }
  const float blow = p.effect.damage * left(wall.t);      // what a thing in the way gets
  p.pos = from + (to - from) * wall.t;
  p.travelled += distance;
  p.height = high + (low - high) * wall.t;
  const Blow bash = blowOf(p.effect, p.owner, p.slot);
  if (p.effect.splash <= 0) {                    // a shell has all its force in the blast
    brush(from, p.pos, p.radius, bash, blow, p.level ? 0.f : p.height);
    if (wall.hit && !thing) batterWall(wall.wall, bash, blow, p.pos, dir), smashBuilt(wall.built, bash, blow, p.pos, dir);
  }
  const auto mark = [&] {
    Event e;
    e.kind = EventKind::WallHit, e.fighter = p.owner, e.pos = p.pos, e.dir = dir, e.fx = p.effect.fx, e.amount = p.level ? 0.f : std::max(.01f, p.height);
    w.events_.push_back(std::move(e));
  };
  const bool back = p.effect.returns && !p.sent;           // of its own accord. Whoever has sent it back is not the one it belongs to
  const auto turns = [&] { p.home = true, p.hitMask = 0, p.travelled = 0, p.level = true; };
  if (wall.hit && p.bore && !wall.border) {      // through it, and everything behind it
    if (thing) strike(*thing, w.fighters_[size_t(p.owner)], blow, p.pos, dir), ends(Shot::Struck), p.last = thing->id;
    if (p.bore == 1) p.bore = 2, p.effect.damage *= p.effect.boreLeft;
    mark();
    p.pos = to, p.height = low;
    if (p.travelled < p.effect.range - kEps) return true;
    ends(Shot::Missed);
    if (back) return turns(), true;
    if (p.effect.through && p.effect.index >= 0) settle(p);
    return false;
  }
  if (wall.hit) {
    if (thing && thing->owner == p.owner && p.effect.heavy && !w.kind(*thing).roll.empty()) { ends(Shot::Struck); return nudge(p, *thing, dir); }
    if (thing) strike(*thing, w.fighters_[size_t(p.owner)], thing->team == p.team ? 0.f : blow, p.pos, dir), ends(Shot::Struck);
    if (Fighter& shooter = w.fighters_[size_t(p.owner)]; thing && p.effect.trade && loose(*thing) && shooter.act != Act::Dead && !shooter.aloft() && w.anchored(shooter) <= 0) change(shooter, *thing, p.slot, p.effect.fx);
    if (p.travelled < p.effect.range - kEps && rebound(p, wall.normal)) return true;
    burst(p, -1);
    mark();
    if (p.effect.index >= 0 && !p.effect.brittle) settle(p);
    ends(Shot::Missed);
    if (back) return turns(), true;
    return false;
  }
  if (p.travelled < p.effect.range - kEps) return true;
  burst(p, -1);
  ends(Shot::Missed);
  if (back) return turns(), true;
  if (p.effect.index >= 0) settle(p);
  return false;
}

// A shell goes off where it ends. Whoever it struck has had its damage already.
void World::Ops::burst(const Projectile& p, int struck) {
  if (p.effect.gather > 0) collect(p);
  if (p.effect.splash <= 0) return;
  Event e;
  e.kind = EventKind::Detonated, e.fighter = p.owner, e.slot = p.slot, e.pos = p.pos, e.dir = norm(p.vel, {0, 1}), e.amount = p.effect.splash, e.fx = p.effect.fx;
  w.events_.push_back(std::move(e));
  const glm::vec2 c = p.pos - norm(p.vel, {0, 1}) * .1f;
  for (const Fighter& t : w.fighters_)
    if (t.id != struck && canHit(p.team, t) && glm::distance(w.flesh(t, c), c) <= p.effect.splash + w.def(t.def).radius && sees(c, t.pos))
    {
      hits.push_back({p.owner, t.id, p.slot, norm(t.pos - c, norm(p.vel, {0, 1})), p.effect});
      if (p.shot) shots.push_back({p.owner, p.shot, Shot::Hit});
    }
  for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, c); glm::distance(near, c) <= p.effect.splash && glm::distance(near, c) > .15f) strike(t, w.fighters_[size_t(p.owner)], p.effect.damage, near, norm(near - c, {0, 1}));
  blast(c, p.effect.splash, blowOf(p.effect, p.owner, p.slot), p.effect.damage);
}

bool World::Ops::fly(Lob& l) {
  const auto tell = [&](EventKind kind) {
    Event e;
    e.kind = kind, e.fighter = l.owner, e.slot = l.slot, e.pos = l.to, e.dir = norm(l.to - l.from, {0, 1}), e.amount = l.effect.radius, e.fx = l.effect.fx;
    w.events_.push_back(std::move(e));
  };
  if (parry(l)) return true;
  const bool before = l.landed();
  l.time += kStep;
  if (!before && l.landed()) tell(EventKind::Landed);
  if (l.time < l.flight + l.effect.fuse - kEps) return true;
  const Effect& e = l.effect;
  tell(EventKind::Detonated);
  if (e.index >= 0) put(w.fighters_[size_t(l.owner)], e.index, l.to, angleOf(norm(l.to - l.from, {0, 1})), l.slot, -1, l.def);
  for (Thing& t : w.things_) if (const glm::vec2 near = nearest(t, l.to); e.damage > 0 && glm::distance(near, l.to) <= e.radius) strike(t, w.fighters_[size_t(l.owner)], e.damage, near, norm(near - l.to, {0, 1}));
  for (Fighter& t : w.fighters_) {
    const glm::vec2 at = w.flesh(t, l.to);
    const float d = glm::distance(at, l.to);
    if (!canHit(l.team, t) || d > e.radius + w.def(t.def).radius || !w.clearSight(l.to, at)) continue;
    if (e.damage > 0 || e.stun > 0 || e.slow > 0 || !e.apply.empty()) hits.push_back({l.owner, t.id, l.slot, norm(t.pos - l.to, dirOf(t.facing)), e});
    if (e.blind > 0 && !w.def(t.def).blind) {
      const bool looking = d < .5f || glm::dot(dirOf(t.facing), (l.to - t.pos) / d) > -.2f;
      const float seconds = e.blind * (looking ? 1.f : .35f) * (1 - .4f * std::clamp(d / e.radius, 0.f, 1.f));
      if (seconds <= t.blinded) continue;
      inflict(t, Blind, 1, seconds, 1, l.owner, l.slot);
      Event& ev = emit(EventKind::Blinded, t, norm(l.to - t.pos, {0, 1}), l.slot);
      ev.fighter = l.owner, ev.other = t.id, ev.amount = seconds, ev.fx = e.fx;
    }
  }
  if (e.damage > 0) blast(l.to, e.radius, blowOf(e, l.owner, l.slot), e.damage);
  if (e.burn > 0) {
    Zone z;
    z.id = l.id, z.owner = l.owner, z.team = l.team, z.slot = l.slot, z.pos = l.to, z.radius = e.radius, z.life = e.burn, z.effect = e;
    z.effect.damage = e.burnDamage * kZoneTick;
    z.effect.knockback = z.effect.stun = z.effect.slow = z.effect.slowTime = z.effect.bleed = 0;   // those come with the blast alone
    z.effect.light = 0, z.effect.apply.clear(), z.effect.force = Force::Fire;
    w.zones_.push_back(std::move(z));
  }
  return false;
}

bool World::Ops::burn(Zone& z) {
  z.age += kStep;
  z.next -= kStep;
  if (z.next < kEps) {
    z.next += kZoneTick;
    for (const Fighter& t : w.fighters_)
      if (canHit(z.team, t) && t.air <= 0 && glm::distance(w.flesh(t, z.pos), z.pos) < z.radius + w.def(t.def).radius * .5f && w.clearSight(z.pos, w.flesh(t, z.pos)))   // hopping over it is safe
        hits.push_back({z.owner, t.id, z.slot, norm(t.pos - z.pos, {0, 1}), z.effect, false, false, true});
    blast(z.pos, z.radius, blowOf(z.effect, z.owner, z.slot), z.effect.damage);
  }
  return z.age < z.life - kEps;
}

// The shadow of a dash cuts whoever it passes, once each.
bool World::Ops::retrace(Echo& x) {
  const bool before = x.time <= 0;
  const glm::vec2 from = x.pos(), dir = norm(x.to - x.from, {0, 1});
  x.time += kStep;
  if (x.time <= 0) return true;
  if (before) {
    Event e;
    e.kind = EventKind::EchoStart, e.fighter = x.owner, e.slot = x.slot, e.pos = x.from, e.dir = dir, e.amount = x.duration, e.fx = x.effect.fx;
    w.events_.push_back(std::move(e));
  }
  const glm::vec2 to = x.pos();
  for (const Fighter& t : w.fighters_) {
    float at = 0;
    if ((x.hitMask & bit(t.id)) || !canHit(x.team, t) || t.up()) continue;
    if (!w.brushes(from, to, x.radius, t, at) || !sees(to, t.pos)) continue;
    x.hitMask |= bit(t.id);
    hits.push_back({x.owner, t.id, x.slot, dir, x.effect});
  }
  brush(from, to, x.radius, blowOf(x.effect, x.owner, x.slot), x.effect.damage);
  return x.time < x.duration - kEps;
}

// The delayed part of earlier blows.
void World::Ops::bleed(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  if (f.act == Act::Dead || w.phase_ != Phase::Fighting || f.bay == Bay::Then || f.bay == Bay::Later) return;
  if (f.wound <= 0) return;
  const float now = std::min(f.wound, m.woundRate * kStep);
  f.wound = f.wound - now < kEps ? 0 : f.wound - now;
  f.health = std::max(0.f, f.health - now);
}

void World::Ops::endDash(Fighter& f) {
  Memory& m = w.memory_[size_t(f.id)];
  if (!f.dashing) return;
  f.dashing = false;
  m.dashLeft = f.air = 0;
  f.lift = 0;
  f.vel = m.dash.toAim && !m.dash.web ? glm::vec2(0) : norm(m.dashVel, f.castDir) * w.def(f.def).speed;  // run on out of it
  if (m.dash.echo > 0 && f.health > 0 && glm::distance(m.dashFrom, f.pos) > .3f) {
    Echo x;
    x.id = w.newId(f.id);
    x.owner = f.id, x.team = f.team, x.slot = f.castSlot, x.from = m.dashFrom, x.to = f.pos, x.time = -m.dash.echo, x.duration = m.dash.duration;
    x.radius = std::max(m.dash.radius, w.def(f.def).radius), x.effect = m.dash;
    w.echoes_.push_back(std::move(x));
  }
  Event& ev = emit(EventKind::DashEnd, f, f.castDir, f.castSlot);
  ev.fx = m.dash.fx, ev.amount = float(f.hops);
  if (m.dash.web) {
    if (f.castSlot == Slot::Dash) f.castTime = std::max(f.castTime, w.casting(f).castTime);
    if (overlaps(w.ground(), f.pos, w.def(f.def).width() - .005f, true)) f.pos = freeSpot(w.ground(), f.pos, w.def(f.def).width());
  }
  if (!m.dash.over) return;
  if (const Thing* goal = f.health > 0 ? hanging(f, m.goal) : nullptr; goal && glm::distance(goal->pos, f.pos) < .8f) {
    f.perch = goal->id, f.lift = goal->level, f.pos = goal->pos, f.vel = {0, 0}, f.air = kStep;
    Event& on = emit(EventKind::Perched, f, f.castDir, f.castSlot);
    on.other = goal->id, on.amount = float(goal->level);
  } else if (overlaps(w.ground(), f.pos, w.def(f.def).width() - .005f, true)) {
    f.pos = freeSpot(w.ground(), f.pos, w.def(f.def).width());
  }
}

float World::Ops::gait(Fighter& f) {
  const CharacterDef& d = w.def(f.def);
  float speed = d.speed * (1 - std::max(f.slowAmount, f.mud)) * (f.swapped ? d.swap.speed : 1.f) * (f.enraged ? d.rage.speed : 1.f) * (1 + std::max(f.haste, f.ground) + w.stats(f).speed + (f.sheathed ? d.sheath.speed : 0.f)) * (1 + strides(f));
  if (f.castSlot >= 0 && f.castTime < w.casting(f).castTime - kEps) speed *= w.casting(f).moveScale;
  if (f.sights > 0) speed *= 1 - (1 - w.ability(f, Slot::Attack).sights.move) * f.sights;
  speed *= w.drag(f);
  if (f.slip > 0) speed *= d.swarm.quick;
  if (f.fly && f.along) speed *= 1 + .4f * glm::clamp(glm::distance(f.pos, w.fighters_[size_t(f.owner)].pos) - 1.2f, 0.f, 1.f);      // so that it never falls behind
  if (f.charging > 0 && f.chargeSlot >= 0) speed *= w.ability(f, f.chargeSlot).charge.move;
  return speed;
}

void World::Ops::move(Fighter& f, const Input& in, bool canAct) {
  Memory& m = w.memory_[size_t(f.id)];
  const CharacterDef& d = w.def(f.def);
  const float radius = d.radius;
  glm::vec2 want{0};
  if (canAct && f.rooted <= 0) {
    want = in.move;
    const float l = glm::length(want);
    if (l > 1) want /= l;
  }
  if (!f.dashing) perch(f);
  if (f.dashing) {
    if (f.air > 0 && !m.dash.over && !m.dash.web && glm::length(want) > .1f) {   // a leap can be steered a little in the air
      const float turn = std::clamp(std::remainder(angleOf(want) - angleOf(m.dashVel), 2 * kPi), -kAirTurn * kStep, kAirTurn * kStep);
      const float speed = glm::length(m.dashVel);
      f.castDir = dirOf(angleOf(m.dashVel) + turn);
      m.dashVel = f.castDir * speed;
    }
    if (m.dash.carry) haul(f);
    const glm::vec2 from = f.pos;
    if (m.dash.over || m.dash.web) f.pos = glm::clamp(f.pos + m.dashVel * std::min(kStep, m.dashLeft), -w.arena().half + radius, w.arena().half - radius);
    else slide(w.ground(), f.pos, m.dashVel * std::min(kStep, m.dashLeft) + f.knock * kStep, d.width(), nullptr, &f.knock);
    f.vel = m.dashVel;
    if (m.dash.hitOnPass) ram(f, from);
    if (m.dash.hitOnPass)
      for (const Fighter& t : w.fighters_) {
        float at = 0;
        if ((m.dashHits & bit(t.id)) || !canHit(f.team, t) || t.up()) continue;
        if (!w.brushes(from, f.pos, std::max(m.dash.radius, radius), t, at) || !sees(f.pos, t.pos)) continue;
        m.dashHits |= bit(t.id);
        hits.push_back({f.id, t.id, m.dashSlot, norm(f.castDir + .5f * norm(t.pos - from, f.castDir), f.castDir), m.dash});
      }
    m.dashLeft -= kStep;
    if (f.air > 0) f.air = std::max(kEps, m.dashLeft);
    if (m.dashLeft < kEps) endDash(f);
  } else if (f.perch == 0) {
    const glm::vec2 goal = want * gait(f);
    const bool braking = glm::dot(goal, goal) < glm::dot(f.vel, f.vel);
    const bool swift = d.bell.exists() && glm::length(f.vel) > gait(f) + .5f;      // flung through the air, and the feet have little say in it
    f.vel = approach(f.vel, goal, (swift ? d.bell.glide : d.speed * (braking ? 14.f : 11.f)) * kStep);
    if (d.summon.flies || w.walks(f)) f.pos = glm::clamp(f.pos + (f.vel + f.knock) * kStep, -w.arena().half + radius, w.arena().half - radius);
    else slide(w.ground(), f.pos, (f.vel + f.knock + darting(f)) * kStep, d.width(), &f.vel, &f.knock, !d.wings);
  }
  f.knock *= kKnockKeep;
  if (glm::length(f.knock) < .05f) f.knock = {0, 0};

  if (d.flat) {
    if (f.stunned <= 0 && f.entering <= 0) face(f, f.ahead(), 26.f);
    return;
  }
  // Everyone looks where they aim. Only a blow on its way, or a dash, holds its own direction.
  const bool committed = f.castSlot >= 0 && f.air <= 0 && (f.dashing || w.beam(f) || f.castTime < w.castEffects(f).back().at + kFollowThrough);
  if (committed) face(f, f.castDir, 30.f);
  else if (f.stunned <= 0 && f.entering <= 0) face(f, in.aim - f.pos, 30.f);
}

void World::Ops::separate() {
  // Bodies ease apart rather than bounce. Whoever dashes slips through.
  for (size_t i = 0; i < w.fighters_.size(); ++i)
    for (size_t j = i + 1; j < w.fighters_.size(); ++j) {
      Fighter &a = w.fighters_[i], &b = w.fighters_[j];
      if (a.act == Act::Dead || b.act == Act::Dead || a.dashing || b.dashing || a.up() || b.up() || a.bay == Bay::Then || b.bay == Bay::Then || a.bay == Bay::Later || b.bay == Bay::Later || a.bay == Bay::Planning || b.bay == Bay::Planning || w.walks(a) || w.walks(b)) continue;
      if (a.twin == 1 ? a.owner == b.id : b.twin == 1 && b.owner == a.id) continue;      // nobody is in their own way
      const CharacterDef &da = w.def(a.def), &db = w.def(b.def);
      if (da.wings || db.wings) {                // nor does a swarm push anybody around or hold them up
        const float close = da.radius + db.radius - glm::distance(a.pos, b.pos);
        if (!da.wings || !db.wings || close <= 0 || a.slip > 0 || b.slip > 0 || a.bay != Bay::Out || b.bay != Bay::Out) continue;
        const glm::vec2 aside = norm(b.pos - a.pos, dirOf(float(i + 3 * j))) * std::min(close * .3f, .06f);
        if (!(b.fly && b.owner == a.id)) slide(w.ground(), a.pos, -aside, da.width(), nullptr, nullptr, false);      // the one that is flown isn't pushed by its own
        if (!(a.fly && a.owner == b.id)) slide(w.ground(), b.pos, aside, db.width(), nullptr, nullptr, false);
        continue;
      }
      if (da.summon.flies || db.summon.flies) {  // in the air only a swarm keeps apart, and no wall is in its way
        if (da.summon.hover <= 0 || db.summon.hover <= 0) continue;
        const float close = da.radius + db.radius - glm::distance(a.pos, b.pos);
        if (close <= 0) continue;
        const glm::vec2 aside = norm(b.pos - a.pos, dirOf(float(i + 3 * j))) * std::min(close * .3f, .06f);
        a.pos -= aside, b.pos += aside;
        continue;
      }
      const auto wide = [&](const CharacterDef& d) { return d.coil.exists() ? d.radius * .55f : d.radius; };      // a head on the ground slips past, so that the body behind it can touch
      const glm::vec2 pa = w.flesh(a, b.pos), pb = w.flesh(b, pa);
      const float ra = wide(da), rb = wide(db), overlap = ra + rb - glm::distance(pa, pb);
      if (overlap <= 0) continue;
      const glm::vec2 push = norm(pb - pa, dirOf(float(i + 3 * j))) * std::min(overlap * .4f, .11f);
      const bool heavyA = da.summon.boss && !db.summon.boss, heavyB = db.summon.boss && !da.summon.boss;   // a boss doesn't budge
      if (!heavyA) slide(w.ground(), a.pos, -push, da.width());
      if (!heavyB) slide(w.ground(), b.pos, push, db.width());
    }
}

void World::Ops::applyHits() {
  const auto bleeds = [&](const Fighter& f) { return std::any_of(f.lasting.begin(), f.lasting.end(), [&](const Status& s) { return w.lasting(s.kind).damage > 0; }); };
  struct Told { int fighter; When when; int other, slot; };
  std::vector<PendingHit> shared;                // over a thread, and what an item adds to a shot
  std::vector<std::pair<int, int>> answers;      // who strikes back, and at whom
  // One blow that catches several flies costs whoever they belong to only as much as the worst of it.
  struct Paid { int by, who; float much; };
  std::vector<Paid> paid;
  const auto share = [&](int by, int who, float lost) {
    const auto it = std::find_if(paid.begin(), paid.end(), [&](const Paid& p) { return p.by == by && p.who == who; });
    Paid& p = it != paid.end() ? *it : paid.emplace_back(by, who, 0.f);
    const float more = std::max(0.f, lost - p.much);
    p.much += more;
    return more;
  };
  std::vector<int> afar;                         // whose weapon has hit from far away: all pellets of a shot are one hit
  std::vector<Told> told;                        // what items hear about, once all blows of this step have landed
  for (const PendingHit& h : hits) {
    Fighter& t = w.fighters_[size_t(h.victim)];
    if (!canHit(t.team + 1, t)) continue;  // already down, or gone invulnerable in this very step
    if (t.answer > 0 && t.stunned <= 0 && h.slot >= 0 && !h.bite && !h.ground && !h.exact) {
      t.answer = 0, t.invulnerable = std::max(t.invulnerable, .2f);
      answers.push_back({t.id, h.attacker});
      Event& ev = emit(EventKind::Answered, t, h.dir, t.castSlot);
      ev.other = h.attacker, ev.fx = h.effect.fx;
      continue;
    }
    Memory& m = w.memory_[size_t(h.victim)];
    const Effect& e = h.effect;
    const Fighter& by = w.fighters_[size_t(h.attacker)];
    const GritDef& grit = w.def(t.def).grit;
    Fighter& gains = w.fighters_[size_t(by.owner >= 0 ? by.owner : by.id)];      // whoever carries the items
    const int with = by.owner >= 0 && !by.twin ? by.called : h.slot;                         // the ability it comes from
    const Stats gift = w.gift(gains, with);
    const float self = !by.twin ? 1.f : by.twin == 2 ? w.def(by.self).clock.then : w.fighters_[size_t(by.owner)].loan <= 0 ? w.def(by.self).clock.doubled : w.fighters_[size_t(by.owner)].planned ? w.def(by.self).clock.rehearsed : w.def(by.self).clock.share;      // in the past, or from the future
    const SwarmDef& swarm = w.def(gains.self).swarm;
    const bool dreads = swarm.dreadIndex >= 0 && h.slot >= 0 && !h.bite && !h.exact;
    if (dreads) startle(t, by, gains, e, with, h.dir);
    const float damage = w.worn(t) * (h.exact ? e.damage : e.damage * self * (1 + by.boost + by.power + t.frail + (h.bite ? 0.f : w.def(t.def).coil.soft) + w.def(by.def).beam.hunts * float(std::min(t.lit, kLitTold)) + (e.wounded > 0 && bleeds(t) ? e.wounded : 0.f) + w.bonus(by, e.type) + (h.slot == Slot::Attack && !h.exact ? w.def(gains.self).clock.heavier * float(w.stacks(t, w.def(gains.self).clock.index)) : 0.f) + (dreads ? swarm.worse * float(w.stacks(t, swarm.dreadIndex)) : 0.f) + gift.damage[size_t(e.type)] + (t.monster() ? w.stats(gains).monsters : 0.f)) * (1 - w.resist(t, e.type))), taken = damage - std::min(damage, t.shield);
    if (t.shield > 0 && damage > 0) {
      t.shield = std::max(0.f, t.shield - damage);
      if (t.shield <= 0) t.shielded = 0, emit(EventKind::ShieldBroke, t, h.dir, h.slot);
    }
    const float later = taken * grit.share, before = t.health;
    if (const int i = trick(t, Trick::Kettle); i >= 0 && t.itemWait[i] <= 0) t.itemTally[i] = std::min(w.item(t, i)->trick.most, t.itemTally[i] + damage * w.item(t, i)->trick.amount);
    if (const int i = h.slot >= 0 && !h.bite && damage > 0 ? trick(t, Trick::Thread) : -1; i >= 0 && t.itemTime[i] > 0 && t.itemMate[i] > 0) {
      Effect pain;
      pain.damage = damage * w.item(t, i)->trick.amount, pain.fx = "blood_thread", pain.type = e.type;
      shared.push_back({t.id, t.itemMate[i] - 1, -1, -h.dir, std::move(pain), false, true});
    }
    if (later > 0) t.wound += later, m.woundRate = t.wound / grit.time;
    float lost = taken - later;
    float real = damage;                         // the number that is shown: of a small body only what it had
    if (w.swarms(t)) lost = std::min(lost, t.body), real = std::min(real, t.body), t.body -= lost, lost = share(h.attacker, t.id, lost);      // what is more than this body had left does nothing
    t.health = std::max(0.f, t.health - lost);
    float ends = e.execute;
    if (e.mate > 0) for (const Status& s : t.lasting) if (w.lasting(s.kind).frail > 0) ends += e.mate * float(s.stacks);
    const bool finished = ends > 0 && t.health > 0 && t.health <= ends * w.most(t) && saved(t) < 0;
    if (finished) t.health = 0;
    if (t.fly) {
      real = std::min(real, before);
      Fighter& all = w.fighters_[size_t(t.owner)];
      all.health = std::max(0.f, all.health - share(h.attacker, all.id, before - t.health));
      w.memory_[size_t(all.id)].lastHitBy = h.attacker, w.memory_[size_t(all.id)].peace = 0;
    }
    t.knock += h.dir * (e.knockback * (w.def(t.def).summon.boss ? .25f : 1.f));
    if (const float k = glm::length(t.knock); k > kMaxKnock) t.knock *= kMaxKnock / k;
    if (e.slowTime > 0 && e.slow > 0) inflict(t, Slow, 1, e.slowTime, e.slow, h.attacker, h.slot);
    if (e.stun > 0) inflict(t, Stun, 1, e.stun, 1, h.attacker, h.slot);
    if (e.bleed > 0) inflict(t, Bleed, 1, e.bleedTime, e.bleed, h.attacker, h.slot, e.type);
    if (e.light > 0) inflict(t, Lit, e.light, 0, 1, h.attacker, h.slot);
    for (const Apply& a : e.apply) if (!a.self) inflict(t, a, h.attacker, h.slot, e.type);
    if (e.madness > 0 && w.def(by.self).court.exists()) madden(t, by, e.madness);
    if (t.masked > 0) behold(h);
    if (!h.bite && (e.damage >= 5 || e.stun > 0)) m.flinch = kFlinch;   // bullets and burning don't stagger
    m.lastHitBy = h.attacker;
    m.peace = w.memory_[size_t(gains.id)].peace = 0;
    Event& ev = emit(EventKind::Hit, t, h.dir, h.slot);
    ev.fighter = h.attacker, ev.other = h.victim, ev.amount = finished ? std::max(before, damage) : real, ev.fx = e.fx, ev.type = e.type, ev.pick = h.head;
    if (Fighter& own = w.fighters_[size_t(h.attacker)]; own.castSlot >= 0 && own.castSlot == h.slot && !h.bite && !h.ground && w.casting(own).struck < 1 && !w.memory_[size_t(own.id)].repaid) {
      w.memory_[size_t(own.id)].repaid = true;
      own.cooldown[h.slot] = std::max(0.f, own.cooldown[h.slot] - (1 - w.casting(own).struck) * w.cooldown(own, h.slot, own.castPick));
    }
    if (finished) {
      Event& end = emit(EventKind::Executed, t, h.dir, h.slot);
      end.fighter = h.attacker, end.other = h.victim;
    }
    if (!t.wild()) enrage(w.fighters_[size_t(h.attacker)], damage);      // no ultimate from those who can hardly defend themselves
    if (const float sooner = w.def(gains.self).hangar.charge; sooner > 0 && !t.wild() && gains.bay == Bay::Out) {
      float& wait = gains.cooldown[Slot::Ult];             // but not sooner than the first ultimate of a round may come
      wait = std::max({0.f, std::min(wait, w.def(gains.self).abilities[Slot::Ult].warmup - w.phaseTime_), wait - sooner * std::min(before, damage)});
    }
    if (const float back = damage * (w.def(gains.def).leech[size_t(e.type)] + w.stats(gains).leech[size_t(e.type)] + gift.leech[size_t(e.type)]); back > 0 && gains.act != Act::Dead && gains.health > 0) {
      const float had = gains.health;
      gains.health = std::min(w.most(gains), gains.health + std::min(back, before));
      strive(gains, Quest::Healed, gains.health - had);
    }
    if (const float did = finished ? before : std::min(real, before); did > 0 && !t.monster() && t.team != gains.team) {      // for the quests of fusions
      const bool armed = (by.owner < 0 || by.twin || by.fly) && (h.slot == Slot::Attack || h.slot == Slot::AltAttack) && !h.bite;
      strive(gains, Quest::Harm, did), strive(t, Quest::Taken, did);
      if (e.type == DamageType::Magical) strive(gains, Quest::Magic, did);
      if (armed) strive(gains, Quest::Weapon, did);
      if (armed && !h.ground && std::find(afar.begin(), afar.end(), gains.id) == afar.end()) afar.push_back(gains.id), strive(gains, Quest::Far, 1, glm::distance(by.pos, t.pos));
      if (gains.lunged > 0 && h.slot >= 0 && !h.bite) strive(gains, Quest::Ambush, 1, kLunged - gains.lunged), gains.lunged = 0;
    }
    lands(gains, t, damage > 0 ? finished ? before : std::min(real, before) : 0.f, (by.owner < 0 || by.twin) && (h.slot == Slot::Attack || h.slot == Slot::AltAttack) && !h.bite, h.slot >= 0 && !h.bite, h.dir, shared);
    if (const int i = damage > 0 && e.type == DamageType::Magical ? trick(gains, Trick::Expose) : -1; i >= 0) {      // burning, items and creatures count as well
      const auto did = [&](int whom) { return std::any_of(exposed.begin(), exposed.end(), [&](const std::pair<int, int>& x) { return x.first == gains.id && (whom < 0 || x.second == whom); }); };
      if ((gains.itemWait[i] <= 0 || did(-1)) && !did(t.id)) {
        const ItemDef& d = *w.item(gains, i);
        if (!did(-1)) { Event& s = emit(EventKind::ItemSprung, gains, h.dir); s.item = gains.items[i] - 1, s.other = t.id, s.fx = d.id, s.amount = d.power.cooldown; }
        gains.itemWait[i] = gains.itemFor[i] = d.power.cooldown * (1 - std::clamp(w.stats(gains).items, 0.f, .5f));
        exposed.push_back({gains.id, t.id});
        for (const Apply& a : d.trick.apply) inflict(t, a, gains.id, -1, e.type);
      }
    }
    if (h.slot < 0 || h.bite || damage <= 0) continue;                  // nothing that an item did sets off another one
    const bool weapon = (by.owner < 0 || by.twin) && (h.slot == Slot::Attack || h.slot == Slot::AltAttack);
    if (weapon && e.type == DamageType::Physical) for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(by, i); d && d->trick.kind == Trick::Mark) for (const Apply& a : d->trick.apply) inflict(t, a, by.id, h.slot, e.type);
    if (weapon && e.kind == EffectKind::Projectile) if (const int i = trick(by, Trick::Arsenal); i >= 0 && by.itemTime[i] > 0) {
      Effect more;                                // a shot of many pellets shares it out among them
      more.damage = w.item(by, i)->trick.amount / float(std::max(1, e.count) * (e.returns ? 2 : 1)), more.fx = "hex_arsenal", more.type = DamageType::Magical;
      shared.push_back({by.id, t.id, -1, h.dir, std::move(more)});
    }
    if (weapon && e.kind == EffectKind::Projectile && w.def(by.def).loads()) if (const int i = trick(by, Trick::Giant); i >= 0) {
      Effect more;
      const TrickDef& giant = w.item(by, i)->trick;
      more.damage = giant.amount * w.most(t) * std::min(1.f, giant.most / float(std::max(1, e.count) * (e.returns ? 2 : 1))), more.fx = "giant_killer", more.type = e.type;
      shared.push_back({by.id, t.id, -1, h.dir, std::move(more)});
    }
    told.push_back({gains.id, weapon ? When::Blow : When::Spell, t.id, with}), told.push_back({gains.id, When::Hit, t.id, with});
    if (t.owner < 0 || t.fly) told.push_back({t.fly ? t.owner : t.id, When::Hurt, by.id, -1});
  }
  hits.clear();
  hits.swap(shared);
  for (const Told& each : told) trigger(w.fighters_[size_t(each.fighter)], each.when, each.other, each.slot);
  for (const auto& [who, whom] : answers) answer(w.fighters_[size_t(who)], w.fighters_[size_t(whom)]);
  if (!hits.empty()) applyHits();
}

void World::Ops::deaths() {
  for (Fighter& f : w.fighters_) {
    if (f.act != Act::Dead && f.health <= 0 && (f.twin == 1 || f.split > 0) && spared(f)) continue;
    if (f.act != Act::Dead && f.health > 0 && f.bay != Bay::Gone && w.swarms(f) && (f.body <= 0 || f.spent)) { fallen(f); continue; }
    if (f.fly && f.spent && f.act != Act::Dead) { f.spent = false, dismiss(f); continue; }
    if (f.act == Act::Dead || f.health > 0) continue;
    if (const int by = saved(f); by >= 0 && w.item(f, by)->trick.kind == Trick::Ghost) { f.health = 1, f.wound = 0, f.itemTime[by] = w.item(f, by)->trick.time, f.itemTally[by] = 0, f.invulnerable = .1f; cure(f), release(f, by, f.pos + dirOf(f.facing), -1); continue; }
    if (const int by = saved(f); by >= 0) { f.health = std::max(1.f, w.item(f, by)->power.share * w.most(f)); f.wound = 0; strive(f, Quest::Saved, 1), release(f, by, f.pos + dirOf(f.facing), -1); continue; }
    endDash(f);
    f.act = Act::Dead, f.actTime = 0;
    f.vel = f.knock = {0, 0};
    f.castSlot = -1, f.castTime = 0;
    f.invulnerable = 0;
    cure(f);
    f.swapped = f.hopMissed = f.enraged = false, f.shots = f.hops = 0;
    f.rage = f.reload = f.wound = 0;
    f.charging = f.guard = f.ward = f.answer = 0, f.chargeSlot = -1;
    f.madness = f.masked = f.vanished = f.scripting = 0, f.undone = false, f.cue = 0;
    f.shield = f.shielded = f.hearing = f.form = f.entering = f.air = 0;
    f.perch = f.foothold = 0, f.lift = 0;
    f.height = f.rift = 0;
    if (f.clapper != Clapper::Held && f.clapper != Clapper::Loose) f.clapper = Clapper::Loose;
    f.bobVel *= .3f, f.tolling = f.slung = 0;
    f.bay = Bay::Out, f.bayTime = 0;
    f.split = f.loan = f.debt = f.planning = 0, f.recall = -1, f.track.clear();
    if (f.still > 0) f.still = 0, emit(EventKind::Stirred, f, dirOf(f.facing), Slot::Skill3).pos = f.stillAt;
    f.slip = f.posting = f.frenzy = f.pounce = 0, f.spent = false;
    std::fill(std::begin(f.again), std::end(f.again), 0.f);
    f.respawn = f.brain == Brain::Dummy ? kDummyRespawn : 0;
    emit(EventKind::Death, f, dirOf(f.facing)).other = w.memory_[size_t(f.id)].lastHitBy;
    if (f.wild()) bounty(f);
    if (const int by = w.memory_[size_t(f.id)].lastHitBy; by >= 0 && f.owner < 0 && !f.monster() && w.fighters_[size_t(by)].team != f.team) reap(w.fighters_[size_t(by)]);
    if (f.owner < 0) continue;
    for (const Effect& e : w.def(f.def).summon.falls) {      // some take others with them
      Event& ev = emit(EventKind::Detonated, f, dirOf(f.facing));
      ev.fighter = f.owner, ev.amount = e.radius, ev.fx = e.fx;
      for (const Fighter& o : w.fighters_)
        if (canHit(f.team, o) && !o.up() && glm::distance(w.flesh(o, f.pos), f.pos) <= e.radius + w.def(o.def).radius && w.clearSight(f.pos, o.pos))
          hits.push_back({f.owner, o.id, -1, norm(o.pos - f.pos, dirOf(f.facing)), e});
    }
  }
  if (!hits.empty()) applyHits(), deaths();
}

// On a large arena nobody can hide for long.
void World::Ops::knell() {
  const float every = w.arena().knell;
  if (every <= 0 || w.phase_ != Phase::Fighting || w.phaseTime_ < every - kStep || std::fmod(w.phaseTime_ + kEps, every) >= kStep) return;
  Event e;
  e.kind = EventKind::Knell;
  w.events_.push_back(e);
  for (Fighter& f : w.fighters_) if (f.brain != Brain::Creature && f.act != Act::Dead) f.shown = std::max(f.shown, kKnell);
  for (const Fighter& f : w.fighters_) if (Memory& m = w.memory_[size_t(f.id)]; f.brain == Brain::Bot && m.target >= 0) m.seenPos = w.fighters_[size_t(m.target)].pos, m.seenVel = {0, 0}, m.lost = 0;
}
// How much faster somebody runs who has neither fought nor seen an opponent close by for a while.
float World::Ops::strides(Fighter& f) {
  constexpr float kNear = 15, kAfter = 2.5f, kGrows = 1;
  if (w.arena().stride <= 0 || f.brain == Brain::Creature) return 0;
  Memory& m = w.memory_[size_t(f.id)];
  if (w.phase_ == Phase::Fighting) m.peace += kStep;
  for (const Fighter& o : w.fighters_)
    if (m.peace > 0 && o.team != f.team && !o.wild() && o.act != Act::Dead && glm::distance(o.pos, f.pos) < kNear && w.canSee(f, o)) m.peace = 0;
  const float t = std::clamp((m.peace - kAfter) / kGrows, 0.f, 1.f);
  return w.arena().stride * t * t * (3 - 2 * t);
}

void World::Ops::rounds() {
  if (w.phase_ != Phase::Fighting || w.course_ != Course::Live) return;      // only the present decides
  // Dummies are furniture here: only teams with a real fighter can win or lose.
  const Fighter* winner = nullptr;
  bool more = false;                             // two teams or more still stand
  for (const Fighter& f : w.fighters_) {
    if (f.brain == Brain::Dummy || f.brain == Brain::Creature || f.act == Act::Dead) continue;
    if (!winner) winner = &f;
    else more |= f.team != winner->team;
  }
  if (more || (winner && w.sides() < 2)) return;
  w.phase_ = Phase::RoundOver;
  w.phaseTime_ = 0;
  w.lastWinner_ = winner ? int8_t(winner->team) : int8_t(-1);
  Event e;
  e.kind = EventKind::RoundWon, e.amount = -1;
  if (winner) {
    if (winner->team >= 0 && winner->team < kTeams) ++w.score_[winner->team];
    won(winner->team);
    e.fighter = winner->id, e.pos = winner->pos, e.dir = dirOf(winner->facing), e.amount = float(winner->team);
  }
  w.events_.push_back(e);
}

void World::Ops::animate(Fighter& f, float dt) {
  f.actTime += dt;
  if (f.act == Act::Dead) return;
  const bool moving = glm::length(f.vel) > .4f;
  Act next = moving ? Act::Run : Act::Idle;
  if (f.castSlot >= 0) next = Act::Cast;
  else if (f.stunned > 0 || (w.memory_[size_t(f.id)].flinch > 0 && !moving)) next = Act::Hit;
  if (next != f.act) f.act = next, f.actTime = 0;
}
}  // namespace vor
