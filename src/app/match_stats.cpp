#include "match_stats.h"
#include <algorithm>
namespace vor {
namespace { constexpr float kBlow = .12f; }
const MatchReport::Side& MatchReport::best() const {
  const Side* best = &sides.front();
  if (!won()) for (const Side& s : sides) if (s.score > best->score || (s.score == best->score && !own(s.team) && s.dealt > best->dealt)) best = &s;
  return *best;
}
int MatchReport::place(const Side& s) const {
  int before = 0;
  std::vector<int> seen;
  for (const Side& o : sides) {
    if (o.team == s.team || std::find(seen.begin(), seen.end(), o.team) != seen.end()) continue;
    if (o.score > s.score || (o.score == s.score && !teams() && o.dealt > s.dealt)) ++before, seen.push_back(o.team);
  }
  return before + 1;
}
void MatchStats::begin(const World& w, int me, const std::vector<std::string>& names, bool online) {
  *this = {};
  me_ = me;
  report_.online = online;
  report_.target = w.roundsToWin();
  const int team = w.fighters()[size_t(me)].team;
  for (const Fighter& f : w.fighters()) {
    if (f.brain == Brain::Creature) continue;
    MatchReport::Side s;
    s.id = f.id, s.def = f.self, s.team = f.team;
    s.name = f.id == me ? "You" : size_t(f.id) < names.size() ? names[size_t(f.id)] : "";
    report_.sides.push_back(s);
  }
  const auto place = [&](const MatchReport::Side& s) { return s.id == me ? 0 : s.team == team ? 1 : 2; };
  std::stable_sort(report_.sides.begin(), report_.sides.end(), [&](const auto& a, const auto& b) { return place(a) < place(b); });
  felledBy_.assign(w.fighters().size(), -2), blow_.assign(w.fighters().size(), 0), since_.assign(w.fighters().size(), 0);
}
MatchReport::Side* MatchStats::sideOf(const World& w, int id) {        // what creatures do counts for whoever called them
  if (id < 0 || size_t(id) >= w.fighters().size()) return nullptr;
  if (const Fighter& f = w.fighters()[size_t(id)]; f.brain == Brain::Creature) id = f.owner;
  for (MatchReport::Side& s : report_.sides) if (s.id == id) return &s;
  return nullptr;
}
Source MatchStats::sourceOf(const World& w, const Event& e) const {
  const Fighter& by = w.fighters()[size_t(e.fighter)];
  Source s;
  if (by.wild()) { s.def = by.def, s.slot = Source::kWild; return s; }
  const auto& items = w.shop().items;
  if (e.slot < 0) {
    if (e.item >= 0) s.item = e.item;
    else for (size_t i = 0; i < items.size() && !e.fx.empty(); ++i) if (items[i].id == e.fx || items[i].power.strike.fx == e.fx) { s.item = int(i); break; }
  }
  const bool called = by.brain == Brain::Creature && by.owner >= 0 && !by.twin;
  s.def = called ? w.fighters()[size_t(by.owner)].self : by.self;
  if (s.item < 0) s.slot = called ? by.called : e.slot;
  if (called) s.called = by.def;
  const auto lasts = [&](int def) { const auto& own = w.def(def).lasting; return std::any_of(own.begin(), own.end(), [&](const LastingDef& l) { return l.id == e.fx; }); };
  s.lasts = !e.fx.empty() && (e.fx == "bleed" || lasts(by.self) || lasts(by.def));
  if (s.slot == AltAttack || s.slot == SwapBack) s.slot = Attack;
  return s;
}
// Everything of the last seconds, put together by where it came from.
void MatchStats::fell(const World& w, int by) {
  recap_ = {};
  recap_.there = true, recap_.held = held_;
  float first = now_;
  for (const Blow& b : blows_) {
    if (now_ - b.at > Recap::kBack) continue;
    first = std::min(first, b.at), recap_.total += b.from.source.amount;
    const auto it = std::find_if(recap_.blows.begin(), recap_.blows.end(), [&](const Recap::By& o) { return o.fighter == b.from.fighter && o.source.same(b.from.source); });
    if (it == recap_.blows.end()) recap_.blows.push_back(b.from); else it->source.amount += b.from.source.amount, ++it->source.hits, it->source.lasts |= b.from.source.lasts;
  }
  recap_.seconds = now_ - first;
  std::stable_sort(recap_.blows.begin(), recap_.blows.end(), [](const auto& a, const auto& b) { return a.source.amount > b.source.amount; });
  if (by >= 0 && w.fighters()[size_t(by)].wild()) recap_.creature = w.fighters()[size_t(by)].def;
  else if (const MatchReport::Side* s = sideOf(w, by)) recap_.by = s->id == me_ ? -1 : s->id;
  if (report_.crowd() && !report_.teams()) {
    int left = 0;
    for (const MatchReport::Side& s : report_.sides) left += s.id != me_ && w.fighters()[size_t(s.id)].act != Act::Dead;
    recap_.place = left + 1, recap_.of = int(report_.sides.size());
  }
}
namespace {
void add(std::vector<Recap::By>& to, const Recap::By& b) {
  const auto it = std::find_if(to.begin(), to.end(), [&](const Recap::By& o) { return o.fighter == b.fighter && o.source.same(b.source); });
  if (it == to.end()) to.push_back(b); else it->source.amount += b.source.amount, it->source.hits += b.source.hits, it->source.lasts |= b.source.lasts;
}
}
void MatchStats::event(const World& w, const Event& e) {
  // Behind a window the last seconds happen once more. Only what the one who went through does there is new, and falls count once it is back in the present.
  if (e.then && (e.kind == EventKind::Death || (e.fighter != w.window().owner && e.other != w.window().owner))) return;
  if (e.kind == EventKind::RoundStart) recap_ = {}, blows_.clear(), held_ = 0, std::fill(felledBy_.begin(), felledBy_.end(), -2);
  if (e.kind == EventKind::Hit && e.fighter >= 0 && e.other >= 0) {
    const Fighter& victim = w.fighters()[size_t(e.other)];
    if ((e.other == me_ || victim.owner == me_) && victim.brain != Brain::Creature && e.fighter != e.other && blows_.size() < 4000) {
      Source s = sourceOf(w, e);
      s.amount = e.amount, s.hits = 1, struck_ += e.amount;
      const MatchReport::Side* by = sideOf(w, e.fighter);
      blows_.push_back({now_, {s, by ? by->id : -1}});
      add(report_.taken, blows_.back().from);
    }
  }
  MatchReport::Side* s = sideOf(w, e.fighter);
  switch (e.kind) {
    case EventKind::Hit: {
      const MatchReport::Side* other = sideOf(w, e.other);
      if (!s || (other && other->team == s->team) || w.fighters()[size_t(e.other)].wild()) break;
      float &blow = blow_[size_t(s->id)], &since = since_[size_t(s->id)];
      s->dealt += e.amount, ++s->hits;
      {
        Source from = sourceOf(w, e);
        const auto it = std::find_if(s->sources.begin(), s->sources.end(), [&](const Source& o) { return o.same(from); });
        Source& to = it == s->sources.end() ? s->sources.emplace_back(from) : *it;
        to.amount += e.amount, ++to.hits, to.lasts |= from.lasts;
      }
      blow = since < kBlow ? blow + e.amount : e.amount;
      since = 0;
      s->hardest = std::max(s->hardest, blow);
      break;
    }
    case EventKind::Death: {
      if (!s || s->id != e.fighter) break;
      ++s->falls;
      felledBy_[size_t(s->id)] = -1;
      if (MatchReport::Side* by = sideOf(w, e.other); by && by->team != s->team) ++by->kills, felledBy_[size_t(s->id)] = by->id;
      if (s->id == me_) fell(w, e.other);
      break;
    }
    case EventKind::Rewritten: {                 // somebody has changed the past, and this one never fell
      if (!s || s->id != e.fighter || e.pick != 1 || felledBy_[size_t(s->id)] < -1) break;
      if (MatchReport::Side* by = sideOf(w, felledBy_[size_t(s->id)])) by->kills = std::max(0, by->kills - 1);
      s->falls = std::max(0, s->falls - 1), felledBy_[size_t(s->id)] = -2;
      if (s->id == me_) recap_ = {}, blows_.clear();
      break;
    }
    case EventKind::CastStart: if (s && e.slot != Attack && e.slot != AltAttack && e.slot != SwapBack) ++s->casts; break;
    case EventKind::Aided: if (s && (e.fx == "heal" || e.fx == "shield")) s->mended += e.amount; break;
    case EventKind::Purged: if (s) s->mended += e.amount; break;
    case EventKind::Hunger: hunger_ = hunger_ || e.pick == 1; break;   // nothing was safe any more
    case EventKind::RoundWon: {
      MatchReport::Round r;
      r.team = int(e.amount);
      for (const MatchReport::Round& other : report_.rounds) r.seconds -= other.seconds;
      r.seconds += report_.seconds;
      r.hunger = hunger_;
      if (e.fighter >= 0) { const Fighter& f = w.fighters()[size_t(e.fighter)]; r.left = std::clamp(f.health / std::max(1.f, w.most(f)), 0.f, 1.f); }
      report_.rounds.push_back(r);
      hunger_ = false;
      std::stable_sort(report_.taken.begin(), report_.taken.end(), [](const Recap::By& a, const Recap::By& b) { return a.source.amount > b.source.amount; });
      for (MatchReport::Side& each : report_.sides) {
        each.score = w.score(each.team);
        std::stable_sort(each.sources.begin(), each.sources.end(), [](const Source& a, const Source& b) { return a.amount > b.amount; });
        each.items.clear();
        for (const uint8_t i : w.fighters()[size_t(each.id)].items) if (i) each.items.push_back(i - 1);
      }
      break;
    }
    default: break;
  }
}
void MatchStats::step(const World& w) {
  for (float& s : since_) s += World::kStep;
  now_ += World::kStep;
  {
    const Fighter& me = w.fighters()[size_t(me_)];
    if (const float lost = had_ - me.health - struck_; w.phase() == Phase::Fighting && lost > 0 && w.bitten(me)) {
      Source bite;
      bite.amount = lost, bite.hits = 1, bite.lasts = true;
      const auto it = std::find_if(blows_.rbegin(), blows_.rend(), [](const Blow& b) { return b.from.source.same({}); });
      if (it != blows_.rend() && now_ - it->at < .5f) it->from.source.amount += lost;        // a little every step
      else blows_.push_back({now_, {bite, -1}});
      add(report_.taken, {bite, -1});
    }
    had_ = me.health, struck_ = 0;
  }
  if (const Fighter& me = w.fighters()[size_t(me_)]; me.stunned > 0) held_ += World::kStep; else if (blows_.empty() || now_ - blows_.back().at > Recap::kBack) held_ = 0;
  if (blows_.size() > 256) std::erase_if(blows_, [&](const Blow& b) { return now_ - b.at > Recap::kBack; });
  if (w.phase() == Phase::Fighting) report_.seconds += World::kStep;
}
}
