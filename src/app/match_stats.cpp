#include "match_stats.h"
#include <algorithm>
namespace vor {
namespace { constexpr float kBlow = .12f; }
void MatchStats::begin(const World& w, int me, const std::string& opponent, bool online) {
  *this = {};
  me_ = me;
  report_.online = online;
  report_.target = w.roundsToWin();
  for (int i = 0; i < 2; ++i) report_.side[i].def = w.fighters()[size_t(i ? 1 - me : me)].self;
  report_.side[0].name = "You", report_.side[1].name = opponent;
}
int MatchStats::sideOf(const World& w, int id) const {        // what creatures do counts for whoever called them
  if (id < 0 || size_t(id) >= w.fighters().size()) return -1;
  return w.fighters()[size_t(id)].team == w.fighters()[size_t(me_)].team ? 0 : 1;
}
void MatchStats::event(const World& w, const Event& e) {
  const int side = sideOf(w, e.fighter);
  switch (e.kind) {
    case EventKind::Hit: {
      if (side < 0 || sideOf(w, e.other) == side) break;
      MatchReport::Side& s = report_.side[side];
      s.dealt += e.amount, ++s.hits;
      blow_[side] = since_[side] < kBlow ? blow_[side] + e.amount : e.amount;
      since_[side] = 0;
      s.hardest = std::max(s.hardest, blow_[side]);
      break;
    }
    case EventKind::CastStart: if (side >= 0 && e.slot != Attack && e.slot != AltAttack && e.slot != SwapBack) ++report_.side[side].casts; break;
    case EventKind::Aided: if (side >= 0 && (e.fx == "heal" || e.fx == "shield")) report_.side[side].mended += e.amount; break;
    case EventKind::Purged: if (side >= 0) report_.side[side].mended += e.amount; break;
    case EventKind::Hunger: hunger_ = true; break;
    case EventKind::RoundWon: {
      MatchReport::Round r;
      r.winner = sideOf(w, e.fighter);
      r.seconds = 0;
      for (const MatchReport::Round& other : report_.rounds) r.seconds -= other.seconds;
      r.seconds += report_.seconds;
      r.hunger = hunger_;
      if (e.fighter >= 0) { const Fighter& f = w.fighters()[size_t(e.fighter)]; r.left = std::clamp(f.health / std::max(1.f, w.def(f.def).health), 0.f, 1.f); }
      report_.rounds.push_back(r);
      hunger_ = false;
      const int mine = w.fighters()[size_t(me_)].team;
      report_.side[0].score = w.score(mine), report_.side[1].score = w.score(1 - mine);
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
