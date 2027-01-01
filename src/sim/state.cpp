#include "ops.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>
// Everything about a world that changes, listed once and used for comparing, saving and loading.
namespace vor {
namespace {
constexpr uint32_t kMost = 4096;      // of anything in a list, so a broken packet can't ask for all the memory

struct Hasher {
  uint64_t h = 1469598103934665603ull;
  static constexpr bool kWhole = false;          // whether the past is part of it
  static constexpr bool kLoading = false;
  void bytes(const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull; }
};
struct Saver {
  std::vector<uint8_t> out;
  static constexpr bool kWhole = true;
  static constexpr bool kLoading = false;
  void bytes(const void* p, size_t n) { const auto* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); }
};
struct Loader {
  const std::vector<uint8_t>& in;
  size_t at = 0;
  bool ok = true;
  static constexpr bool kWhole = true;
  static constexpr bool kLoading = true;
  void bytes(void* p, size_t n) {
    if (!ok || in.size() - at < n) { ok = false; std::memset(p, 0, n); return; }
    std::memcpy(p, in.data() + at, n);
    at += n;
  }
};

template <class A, class T> void one(A& a, T& v) {
  if constexpr (std::is_same_v<T, bool>) {
    uint8_t b = v;
    a.bytes(&b, 1);
    if constexpr (A::kLoading) v = b != 0;
  } else if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) {
    a.bytes(&v, sizeof v);
    if constexpr (A::kLoading && std::is_floating_point_v<T>) if (!std::isfinite(v)) a.ok = false, v = 0;
  } else if constexpr (std::is_same_v<T, glm::vec2>) {
    one(a, v.x), one(a, v.y);
  } else if constexpr (std::is_same_v<T, std::string>) {
    uint32_t n = uint32_t(v.size());
    one(a, n);
    if constexpr (A::kLoading) { if (n > 256) a.ok = false; v.resize(a.ok ? n : 0); }
    a.bytes(v.data(), v.size());
  } else if constexpr (std::is_array_v<T>) {
    for (auto& each : v) one(a, each);
  } else if constexpr (requires { v.push_back(v[0]); }) {
    uint32_t n = uint32_t(v.size());
    one(a, n);
    if constexpr (A::kLoading) { if (n > kMost) a.ok = false; v.resize(a.ok ? n : 0); }
    for (auto& each : v) one(a, each);
  } else {
    fields(a, v);
  }
}
template <class A, class... T> void each(A& a, T&... v) { (one(a, v), ...); }

template <class A> void fields(A& a, Apply& p) { each(a, p.what, p.index, p.stacks, p.time, p.power, p.chance, p.self); }
template <class A> void fields(A& a, Fighter::Mark& m) { each(a, m.pos, m.aim, m.move, m.keys); }
template <class A> void fields(A& a, Status& s) { each(a, s.kind, s.stacks, s.left, s.lasts, s.power, s.by, s.slot, s.next, s.type); }
template <class A> void fields(A& a, Damage& d) { each(a, d.piece, d.left); }
template <class A> void fields(A& a, Noise& n) { each(a, n.owner, n.pos, n.loud, n.age, n.life, n.ears, n.lit, n.body); }
template <class A> void fields(A& a, Drop& d) { each(a, d.from, d.to, d.least); }
template <class A> void fields(A& a, Effect& e) {
  each(a, e.kind, e.at, e.damage, e.type, e.knockback, e.stun, e.slow, e.slowTime, e.range, e.radius, e.halfAngle, e.speed, e.duration, e.pierce, e.invulnerable, e.hitOnPass,
       e.fx, e.spread, e.moveSpread, e.fuse, e.blind, e.burn, e.burnDamage, e.shots, e.model, e.count, e.fan, e.bleed, e.bleedTime, e.apply, e.execute, e.toAim, e.echo, e.purge,
       e.angle, e.splash, e.heal, e.healUpTo, e.shield, e.shieldTime, e.haste, e.hasteTime, e.hear, e.light, e.boost, e.boostTime, e.supply, e.material,
       e.what, e.index, e.amount, e.anywhere, e.lasts, e.tribute, e.over, e.cards, e.pack, e.wounded,
       e.lines, e.reach, e.size, e.step, e.open, e.once, e.apart, e.bounces, e.cleanse, e.mate, e.tempo,
       e.guard, e.guardReach, e.guardAngle, e.web, e.wielded, e.heavy, e.turn, e.blade, e.answer, e.bats, e.brittle, e.ring, e.carry, e.slam, e.slamStun,
       e.head, e.loads, e.bore, e.boreLeft, e.drop, e.through, e.gather, e.trade, e.warped, e.seek, e.there, e.spends, e.returns, e.vanish, e.madness, e.force, e.wreck);
}
template <class A> void fields(A& a, Fighter& f) {
  each(a, f.id, f.def, f.team, f.brain, f.pos, f.vel, f.knock, f.facing, f.health, f.lasting, f.stunned, f.slowed, f.slowAmount, f.invulnerable, f.act, f.actTime, f.castSlot, f.castTime, f.castDir,
       f.dashing, f.cooldown, f.respawn, f.home, f.castPoint, f.blinded, f.blindFor, f.swapped, f.shots, f.hops, f.air, f.hopMissed, f.rage, f.enraged, f.castRaged,
       f.shells, f.reload, f.reloadFor, f.heat, f.seized, f.wound);
  each(a, f.owner, f.life, f.entering, f.self, f.form, f.rest, f.pick, f.castPick, f.magazine, f.bag, f.stock, f.shield, f.shielded, f.haste, f.hasted, f.boost, f.boosted, f.frail,
       f.hearing, f.vivid, f.turned, f.lit, f.shown, f.material, f.supply, f.ground, f.power, f.quick, f.mud, f.cover);
  each(a, f.library, f.pile, f.hand, f.draw, f.draft, f.offer, f.marked, f.growing, f.perch, f.foothold, f.lift, f.again, f.castLast, f.rooted, f.sheathed, f.answer,
       f.charging, f.charged, f.chargeSlot, f.guard, f.guardReach, f.guardAngle, f.ward, f.wardReach, f.rack,
       f.items, f.itemWait, f.itemFor, f.itemTally, f.itemTime, f.itemSpot, f.itemMate, f.imbued, f.called, f.camp, f.worth, f.gold, f.done, f.choices, f.boons, f.quests, f.lunged, f.trod,
       f.rise, f.castRise, f.sights, f.bore, f.boreLeft, f.height, f.rift, f.through,
       f.bulk, f.trail, f.sprinting, f.spilt, f.grind, f.stung, f.hood, f.storm, f.wind, f.scoured,
       f.bay, f.bayTime, f.refits, f.refit, f.landing, f.fitted, f.nose,
       f.fly, f.spent, f.told, f.along, f.kept, f.charted, f.body, f.post, f.posting, f.frenzy, f.slip, f.slipFor, f.slipFrom, f.fresh, f.pounce, f.noticed, f.crowd, f.startled,
       f.twin, f.split, f.loan, f.planning, f.debt, f.axis, f.door, f.planned, f.recall, f.strayed, f.well, f.tried, f.poise, f.track, f.still, f.stillWide, f.stillAt, f.owed, f.owedTo,
       f.madness, f.unseen, f.undone, f.jolted, f.madBy, f.cue, f.masked, f.vanished, f.scripting, f.scriptFor,
       f.clapper, f.bob, f.bobVel, f.rope, f.bobTime, f.caught, f.rung, f.tolling, f.tolls, f.slung, f.slungWay, f.hook);
  each(a, f.pulse, f.beat, f.speed, f.touch, f.level, f.carry, f.run, f.calm, f.castBeat, f.songSlot, f.songPick, f.songPiece, f.heard, f.bellows, f.songPart, f.songAt, f.songBeat, f.songDone, f.songSharp, f.songNear, f.songWrong,
       f.songFaults, f.songGood, f.songChord, f.songs, f.sustained, f.jammed, f.hush);
}
template <class A> void fields(A& a, Projectile& p) { each(a, p.id, p.owner, p.team, p.pos, p.vel, p.radius, p.travelled, p.effect, p.hitMask, p.slot, p.side, p.bounced, p.shot, p.def, p.home, p.sent, p.level, p.height, p.climb, p.bore, p.through, p.last, p.warped, p.caught, p.met); }
template <class A> void fields(A& a, Lob& l) { each(a, l.id, l.owner, l.team, l.slot, l.from, l.to, l.time, l.flight, l.effect, l.def, l.sent, l.caught, l.met); }
template <class A> void fields(A& a, Echo& x) { each(a, x.id, x.owner, x.team, x.slot, x.from, x.to, x.time, x.duration, x.radius, x.effect, x.hitMask); }
template <class A> void fields(A& a, Thing& t) {
  each(a, t.id, t.owner, t.team, t.slot, t.def, t.kind, t.pos, t.angle, t.health, t.age, t.uses, t.since, t.by, t.next, t.loot, t.tick, t.from, t.gone, t.taker, t.rarity, t.level,
       t.goal, t.ride, t.rest, t.orders, t.hitMask, t.longer, t.extent.size, t.extent.range);
}
template <class A> void fields(A& a, Board& b) { each(a, b.id, b.owner, b.team, b.slot, b.pos, b.age, b.effect, b.cells, b.hitMask); }
template <class A> void fields(A& a, Crate& c) { each(a, c.id, c.pos, c.angle, c.health, c.gold, c.look, c.gone); }
template <class A> void fields(A& a, Orb& o) { each(a, o.pos, o.worth, o.age, o.look); }
template <class A> void fields(A& a, Again& l) { each(a, l.owner, l.item, l.left, l.pos, l.aim, l.effect, l.slot, l.pick, l.here, l.first); }
template <class A> void fields(A& a, World::Ring& r) { each(a, r.pos, r.radius); }
template <class A> void fields(A& a, Zone& z) { each(a, z.id, z.owner, z.team, z.slot, z.pos, z.radius, z.age, z.life, z.next, z.effect); }
}  // namespace

template <class A> void World::mind(A& a, Memory& m) {
  uint64_t next = m.nextEffect;
  each(a, m.buffer, m.queue, m.wish, m.held, m.spent, next, m.dashLeft, m.dashVel, m.dash, m.dashHits, m.dashSlot, m.castReach, m.flinch, m.hopQueued, m.grounded, m.lastHitBy, m.repaid, m.vain, m.vainPick,
       m.dashFrom, m.sinceShot, m.calm, m.peace, m.woundRate, m.inLight, m.stride, m.breath, m.stocked, m.chest,
       m.grow, m.grew, m.chose, m.drafted, m.goal, m.leapt, m.early, m.perched, m.order, m.used, m.beat, m.swing, m.nudge, m.aimed, m.boom, m.shy, m.keys, m.clicked, m.flown, m.series, m.flit, m.nth);
  each(a, m.target, m.dodged, m.think, m.seenAge, m.aimError, m.lead, m.strafe, m.strafeTime, m.pathTime, m.evade, m.stuckTime, m.want, m.seenPos, m.seenVel, m.evadeDir,
       m.waypoint, m.stuckPos, m.heading, m.visible, m.lost, m.avoided, m.pick, m.attack, m.skill, m.hopping, m.dashIn, m.dashOut,
       m.task, m.taskPick, m.taskTime, m.taskAim, m.arm, m.level, m.called, m.calledTo);
  m.nextEffect = size_t(next);
}

template <class A> bool World::all(A& a, World& w) {
  each(a, w.phase_, w.phaseTime_, w.score_, w.toWin_, w.round_, w.ahead_, w.limit_, w.rest_, w.market_, w.wild_, w.prizes_, w.prize_.kind, w.prize_.team, w.prize_.held, w.prize_.due, w.crated_, w.crates_, w.stowed_, w.nextCrate_, w.maw_.on, w.maw_.end, w.maw_.now, w.shopped_, w.lastWinner_, w.rng_, w.made_, w.damage_, w.fighters_, w.projectiles_, w.lobs_, w.zones_, w.echoes_, w.things_, w.noises_, w.late_, w.boards_, w.orbs_);
  uint32_t n = uint32_t(w.memory_.size());
  one(a, n);
  if (n != w.memory_.size()) return false;
  for (Memory& m : w.memory_) mind(a, m);
  // Time. Of the past only the first copy is kept, the others follow from it. None of it counts for a checksum: it is what has been compared before.
  each(a, w.tick_, w.window_.open, w.window_.owner, w.window_.pos, w.window_.angle, w.window_.half, w.window_.since, w.window_.until, w.window_.inside, w.window_.touched, w.window_.ready, w.window_.held, w.wanted_, w.course_);
  const auto inner = [&](std::shared_ptr<World>& other) {
    bool there = other != nullptr;
    one(a, there);
    if (!there) { other = nullptr; return true; }
    if constexpr (A::kLoading) { if (!a.ok || w.course_ != Course::Live) return false; other = std::shared_ptr<World>(w.bare()); }
    return all(a, *other);
  };
  if (!inner(w.then_) || !inner(w.again_)) return false;
  if constexpr (A::kWhole) {
    const auto list = [&](auto& v, uint32_t most) {
      uint32_t n = uint32_t(v.size());
      one(a, n);
      if constexpr (A::kLoading) { if (n > most) a.ok = false; v.clear(), v.resize(a.ok ? n : 0); }
    };
    list(w.passages_, 4096);
    for (Passage& p : w.passages_) each(a, p.tick, p.seat, p.body, p.shot), mind(a, p.mind);
    list(w.chapters_, 64);
    for (size_t i = 0; i < w.chapters_.size(); ++i) {
      Chapter c;
      if constexpr (!A::kLoading) c = *w.chapters_[i];
      one(a, c.first);
      if (i == 0) {
        std::shared_ptr<World> at;
        if constexpr (!A::kLoading) { at = std::make_shared<World>(*(c.at ? c.at : w.recall(c.first))); }
        if (!inner(at) || !at) return false;
        c.at = at;
      }
      list(c.moments, 64);
      for (Moment& m : c.moments) {
        each(a, m.before, m.after, m.bars.owner, m.bars.busy, m.bars.first);
        list(m.in, 64);
        for (Input& in : m.in) each(a, in.move, in.aim, in.hold, in.turn, in.grow, in.draft, in.use, in.order, in.rise, in.sights, in.refit, in.tune);
      }
      if constexpr (A::kLoading) w.chapters_[i] = std::make_shared<const Chapter>(std::move(c));
    }
  }
  return true;
}

uint32_t World::checksum() const {
  Hasher h;
  all(h, const_cast<World&>(*this));       // nothing but a loader writes
  return uint32_t(h.h ^ h.h >> 32);
}
std::vector<uint8_t> World::save() const {
  Saver s;
  all(s, const_cast<World&>(*this));
  return std::move(s.out);
}
bool World::load(const std::vector<uint8_t>& data) {
  World next = *this;
  Loader l{data};
  if (!all(l, next) || !l.ok || l.at != data.size() || next.fighters_.size() != fighters_.size() || next.course_ != Course::Live || next.made_.size() != made_.size()) return false;
  const auto played = [](const Fighter& f) { return f.brain == Brain::Human || f.brain == Brain::Bot; };      // a bot may have taken over
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter &f = next.fighters_[i], &now = fighters_[i];
    if (f.id != now.id || f.team != now.team || (f.brain != now.brain && !(played(f) && played(now))) || f.owner != now.owner || f.camp != now.camp || (f.owner < 0 && f.self != now.self)) return false;
  }
  if (!next.sane()) return false;
  next.events_.clear();
  next.pending_.clear();
  const auto follows = [](World& w) { w.events_.clear(), w.pending_.clear(), w.collapse(), w.rebuild(); };
  if (next.then_) follows(*next.then_);
  if (next.again_) follows(*next.again_);
  if (!next.chapters_.empty()) {
    Chapter first = *next.chapters_.front();
    World at = *first.at;
    if (at.fighters_.size() != fighters_.size() || !at.sane()) return false;
    follows(at);
    first.at = std::make_shared<const World>(std::move(at));
    next.chapters_.front() = std::make_shared<const Chapter>(std::move(first));
  }
  next.collapse();
  next.rebuild();
  *this = std::move(next);
  return true;
}

// Whatever is used as an index, a divisor or a count.
bool World::sane() const {
  const auto someone = [&](int id) { return id >= 0 && size_t(id) < fighters_.size(); };
  const auto slot = [](int s) { return s >= -1 && s < SlotCount; };
  const auto effect = [](const Effect& e) { return e.kind <= EffectKind::Toll && e.force <= Force::Magic && e.wreck >= 0 && e.type <= DamageType::Magical && e.count >= 1 && e.count <= 64 && e.speed >= 0 && e.duration >= 0 && e.radius >= 0 && e.reach >= 1 && e.reach <= Board::kReach && e.size > 0; };
  const int characters = int(fixed_->defs.size());
  if (phase_ > Phase::Shop || market_ > Market::Draft || (market_ != Market::Closed && shop().items.empty()) || lastWinner_ < -1 || lastWinner_ >= kTeams || toWin_ < 0 || round_ < 1 || ahead_ < 0 || ahead_ > 1000 || !std::isfinite(phaseTime_) || !(limit_ >= 0) || !(maw_.now.radius >= 0) || !(glm::length(maw_.end) <= glm::length(arena().half)) || (maw_.on && !(limit_ > 0)) || rng_ == 0) return false;
  if (prize_.kind > Prize::Shrine || prize_.team < -1 || prize_.team >= kTeams || !(prize_.held >= 0 && prize_.held <= Prize::kHold)) return false;
  for (const int n : made_) if (n < 0) return false;
  if (stowed_ < 0 || crates_.size() > 256) return false;
  for (const Crate& c : crates_) if (c.id < 0 || c.id >= stowed_ || !(c.health >= 0 && c.health <= Crate::kHealth)) return false;
  for (size_t i = 0; i < damage_.size(); ++i) if (const Damage& d = damage_[i]; size_t(d.piece) >= pieces().size() || (i && damage_[i - 1].piece >= d.piece) || !(d.left >= 0 && d.left <= pieces()[d.piece].shape.health)) return false;
  for (size_t i = 0; i < fighters_.size(); ++i) {
    const Fighter& f = fighters_[i];
    const Memory& m = memory_[i];
    if (f.def < 0 || f.def >= characters || f.self < 0 || f.self >= characters || f.shells < 0 || f.shells > kMostAmmo || !(f.heat >= 0 && f.heat <= 1) || f.chargeSlot < -1 || f.chargeSlot >= kInputSlots || !(f.charged >= 0) || !(f.charging >= 0) || (f.charging > 0 && f.chargeSlot < 0) || !(f.turned >= 0) || f.material < 0 || f.material > 2) return false;
    for (int s = 0; s < kInputSlots; ++s) if (int(f.pick[s]) >= def(f.def).choices(s)) return false;
    if (f.castSlot >= 0 && f.castSlot < kInputSlots && int(f.castPick) >= def(f.def).choices(f.castSlot)) return false;
    for (const uint8_t r : f.bag[Slot::Attack]) if (r > kRarities) return false;
    if (!(f.bulk >= 0 && f.bulk <= 10000) || f.trail.size() > 512 || f.stung.size() > 64 || f.scoured.size() > 64 || !(f.hood >= 0 && f.hood <= 60) || !(f.storm >= 0 && f.storm <= 60) || !(glm::length(f.wind) < 2) || (!def(f.def).coil.exists() && (!f.trail.empty() || f.sprinting || f.hood > 0 || (f.storm > 0 && !storm(f))))) return false;
    if (f.nose > 3) return false;
    if (!(f.madness >= 0 && f.madness <= 1) || !(f.scripting >= 0 && f.scripting <= 60) || !(f.masked >= 0 && f.masked <= 60) || int(f.cue) >= kInputSlots) return false;
    if (f.madBy < -1 || (f.madBy >= 0 && (!someone(f.madBy) || !def(fighters_[size_t(f.madBy)].self).court.exists())) || (f.madBy < 0 && (f.madness > 0 || f.undone)) || f.scriptFor < -1 || (f.scriptFor >= 0 && !someone(f.scriptFor)) || (f.scripting > 0 && (f.scriptFor < 0 || !def(f.self).court.exists()))) return false;
    if (f.clapper > Clapper::Moored || f.rung.size() > 64 || !(f.rope >= 0 && f.rope <= 100) || !(f.tolling >= 0 && f.tolling <= 60) || f.tolls < 0 || f.tolls > 1000 || !(f.slung >= 0 && f.slung <= 200)) return false;
    if ((f.fly && !someone(f.owner)) || !(f.body >= 0 && f.body <= 100000) || !(f.posting >= 0 && f.posting <= 100) || !(f.frenzy >= 0 && f.frenzy <= 100) || !(f.slip >= 0 && f.slip <= 10) || !(f.slipFor >= 0 && f.slipFor <= 10) || !(f.pounce >= 0 && f.pounce <= 10) || m.nth < 0) return false;
    if (const HangarDef& g = def(f.self).hangar; f.bay > Bay::Planning || (f.bay == Bay::Gone ? !swarms(f) : f.bay != Bay::Out && f.bay < Bay::Later && !g.exists()) || !(f.bayTime >= 0 && f.bayTime <= 100) || f.refit >= kOffered) return false;
    else {
      for (const uint8_t r : f.refits) if (r != kNoCard && size_t(r) >= g.refits.size()) return false;
      for (size_t r = 0; r < size_t(kRefits); ++r) if (f.fitted[r] && (r >= g.refits.size() || int(f.fitted[r]) > g.refits[r].most)) return false;
    }
    if (f.pulse < 0 || f.run < 0 || f.castBeat > Sharp || f.songSlot < -1 || f.songSlot >= kInputSlots || f.songSharp < 0 || f.songNear < 0 || f.songWrong < 0 || f.songFaults < 0 || !(f.songGood >= 0 && f.songGood <= 64) || !(f.carry >= 0 && f.carry <= 60) || !(f.bellows >= 0 && f.bellows <= 1)) return false;
    const MusicDef& music = def(f.def).music;
    const auto paces = [&](int beat) { return std::find(music.tempos.begin(), music.tempos.end(), beat) != music.tempos.end(); };
    if (music.exists() && (size_t(f.speed) >= music.speeds.size() || int(f.touch) >= MusicDef::kHands || size_t(f.level) >= music.levels.size() || (f.beat != 0 && !paces(f.beat)))) return false;
    if (f.playing()) {
      if (int(f.songPick) >= def(f.def).choices(f.songSlot)) return false;
      if (!music.exists() || size_t(f.songPiece) >= song(f).pieces.size() || int(f.songPart) >= int(piece(f).parts.size()) + music.encores || !paces(f.songBeat) || f.songAt < -100000 || f.songAt > 100000) return false;
      for (const uint8_t n : f.sustained) if (size_t(n) > sheet(f).notes.size()) return false;
    }
    if (!(f.height >= 0 && f.height <= 100) || !(f.rift >= 0 && f.rift <= 10)) return false;
    if (f.act > Act::Dead || !slot(f.castSlot) || (f.castSlot >= 0 && castEffects(f).empty()) || !effect(m.dash)) return false;
    for (const uint8_t i : f.items) if (size_t(i) > shop().items.size()) return false;
    for (const uint8_t i : f.choices) if (size_t(i) > shop().items.size()) return false;
    for (const uint8_t s : f.imbued) if (int(s) >= kInputSlots) return false;
    if (f.called < -1 || f.called >= kInputSlots) return false;
    for (const int i : f.itemMate) if (i < 0 || size_t(i) > fighters_.size()) return false;
    for (const int v : f.worth) if (v < 0 || v > 1000000) return false;
    if (f.gold < 0 || f.gold > 1000000) return false;
    for (const uint16_t b : f.boons) if (b > 4000) return false;
    for (const float q : f.quests) if (!(q >= 0 && q <= 100000)) return false;
    if (!(f.lunged >= 0 && f.lunged <= 100)) return false;
    if (f.swapped && (!def(f.def).abilities[Slot::AltAttack].exists() || !def(f.def).abilities[Slot::SwapBack].exists())) return false;
    for (const Status& s : f.lasting)
      if (s.kind < 0 || size_t(s.kind) >= fixed_->lasting.size() || s.stacks < 1 || s.stacks > lasting(s.kind).most || !someone(s.by) || !slot(s.slot) || s.type > DamageType::Magical) return false;
    const auto card = [&](uint8_t c) { return def(f.def).deck.card(c) != nullptr; };
    for (const std::vector<uint8_t>* list : {&f.library, &f.pile, &f.hand}) if (list->size() > 64 || !std::all_of(list->begin(), list->end(), card)) return false;
    int offered = 0;
    for (const uint8_t c : f.offer) { if (c != kNoCard && !card(c)) return false; offered += c != kNoCard; }
    if (offered && (f.marked >= offered || f.offer[0] == kNoCard)) return false;
    if (m.dashSlot < -1 || m.dashSlot >= SlotCount) return false;
    if (int(m.vainPick) >= kCarried) return false;
    if (m.lastHitBy != -1 && !someone(m.lastHitBy)) return false;
    if (m.target < -1 || m.target >= int(fighters_.size()) || m.task < -1 || m.task >= kInputSlots || m.taskPick < 0 || m.arm < 0 || m.level > BotLevel::Brutal) return false;
  }
  for (const Again& l : late_) if (!someone(l.owner) || l.item < 0 || size_t(l.item) >= shop().items.size() || !effect(l.effect) || l.slot < -1 || l.slot >= kInputSlots || (l.here && l.slot < 0) || !(l.pos.x > -1000 && l.pos.x < 1000)) return false;
  for (const Noise& n : noises_) if (!someone(n.owner)) return false;
  if (window_.owner < -1 || (window_.open && (!someone(window_.owner) || !then_ || !(window_.half > 0 && window_.half < 20))) || (window_.inside && !window_.open) || tick_ < 0) return false;
  for (const Passage& p : passages_) if (p.seat < -1 || p.seat >= int(fighters_.size())) return false;
  for (const std::shared_ptr<World>* other : {&then_, &again_}) if (*other && ((*other)->fighters_.size() != fighters_.size() || !(*other)->sane())) return false;
  const auto things = [&](const auto& list) {
    for (const auto& t : list) if (!someone(t.owner) || !slot(t.slot) || !effect(t.effect)) return false;
    return true;
  };
  for (const Thing& t : things_) {
    if (!someone(t.owner) || !slot(t.slot) || t.def < 0 || t.def >= characters || t.kind < 0 || size_t(t.kind) >= def(t.def).things.size()) return false;
    if (t.next < 0 || t.loot < 0 || t.orders < 0 || !(t.ride >= 0) || t.level < 1 || t.level > 16 || !(t.longer >= .1f && t.longer <= 20) || !(t.extent.size >= .5f && t.extent.size <= kMostExtent) || !(t.extent.range >= .5f && t.extent.range <= kMostExtent) || t.rarity > kRarities || (t.by != -1 && !someone(t.by)) || (t.taker != -1 && !someone(t.taker))) return false;
  }
  const auto thrown = [&](const auto& list) {
    for (const auto& p : list) if (p.def < 0 || p.def >= characters || p.effect.index >= int(def(p.def).things.size())) return false;
    return true;
  };
  if (!thrown(projectiles_) || !thrown(lobs_)) return false;
  // What an attack that will happen once more leaves behind, calls or looks for has to be there.
  const auto most = [&](EffectKind k, const CharacterDef& d) {
    return k == EffectKind::Summon || k == EffectKind::Become ? characters : k == EffectKind::Reap ? int(fixed_->lasting.size()) : k == EffectKind::Aid ? kInputSlots * kCarried : int(d.things.size());
  };
  for (const Again& l : late_) if (!someone(l.owner) || l.effect.index >= most(l.effect.kind, def(fighters_[size_t(l.owner)].self))) return false;
  return things(projectiles_) && things(lobs_) && things(zones_) && things(echoes_) && things(boards_);
}
}  // namespace vor
