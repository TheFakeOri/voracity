#include "match_stats.h"
#include <algorithm>
namespace vor {
namespace { constexpr float kBlow = .12f; }
const MatchReport::Side& MatchReport::best() const {
  const Side* best = &sides.front();
  if (!won()) for (const Side& s : sides) if (s.score > best->score || (s.score == best->score && !own(s.team) && s.dealt > best->dealt)) best = &s;
  return *best;
}
void MatchStats::begin(const World& w, int me, const std::vector<std::string>& names, bool online) {
  *this = {};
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
  blow_.assign(w.fighters().size(), 0), since_.assign(w.fighters().size(), 0);
}
MatchReport::Side* MatchStats::sideOf(const World& w, int id) {        // what creatures do counts for whoever called them
  if (id < 0 || size_t(id) >= w.fighters().size()) return nullptr;
  if (const Fighter& f = w.fighters()[size_t(id)]; f.brain == Brain::Creature) id = f.owner;
  for (MatchReport::Side& s : report_.sides) if (s.id == id) return &s;
  return nullptr;
}
void MatchStats::event(const World& w, const Event& e) {
  MatchReport::Side* s = sideOf(w, e.fighter);
  switch (e.kind) {
    case EventKind::Hit: {
      const MatchReport::Side* other = sideOf(w, e.other);
      if (!s || (other && other->team == s->team) || w.fighters()[size_t(e.other)].wild()) break;
      float &blow = blow_[size_t(s->id)], &since = since_[size_t(s->id)];
      s->dealt += e.amount, ++s->hits;
      blow = since < kBlow ? blow + e.amount : e.amount;
      since = 0;
      s->hardest = std::max(s->hardest, blow);
      break;
    }
    case EventKind::Death: {
      if (!s || s->id != e.fighter) break;
      ++s->falls;
      if (MatchReport::Side* by = sideOf(w, e.other); by && by->team != s->team) ++by->kills;
      break;
    }
    case EventKind::CastStart: if (s && e.slot != Attack && e.slot != AltAttack && e.slot != SwapBack) ++s->casts; break;
    case EventKind::Aided: if (s && (e.fx == "heal" || e.fx == "shield")) s->mended += e.amount; break;
    case EventKind::Purged: if (s) s->mended += e.amount; break;
    case EventKind::Hunger: hunger_ = hunger_ || (e.pick == 3 && e.amount > 0); break;   // the last circle has begun to close
    case EventKind::RoundWon: {
      MatchReport::Round r;
      r.team = int(e.amount);
      for (const MatchReport::Round& other : report_.rounds) r.seconds -= other.seconds;
      r.seconds += report_.seconds;
      r.hunger = hunger_;
      if (e.fighter >= 0) { const Fighter& f = w.fighters()[size_t(e.fighter)]; r.left = std::clamp(f.health / std::max(1.f, w.most(f)), 0.f, 1.f); }
      report_.rounds.push_back(r);
      hunger_ = false;
      for (MatchReport::Side& each : report_.sides) each.score = w.score(each.team);
      break;
    }
    default: break;
  }
}
void MatchStats::step(const World& w) {
  for (float& s : since_) s += World::kStep;
  if (w.phase() == Phase::Fighting) report_.seconds += World::kStep;
}
}
