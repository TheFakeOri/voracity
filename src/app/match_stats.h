#pragma once
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// What happened in a match, for the results.
struct MatchReport {
  struct Side { int id = 0, def = 0, team = 0, score = 0, hits = 0, casts = 0, kills = 0, falls = 0; std::string name; float dealt = 0, hardest = 0, mended = 0; };    // of one fighter; score: of its team
  struct Round { int team = -1; float seconds = 0; bool hunger = false; float left = 0; };     // left: the share of health of whoever was left
  std::vector<Side> sides;                      // the player comes first, then their team, then the others
  std::vector<Round> rounds;
  int target = 0;                               // rounds to win
  float seconds = 0;
  bool online = false;
  bool crowd() const { return sides.size() > 2; }
  bool own(int team) const { return !sides.empty() && team == sides[0].team; }
  bool teams() const { return crowd() && own(sides[1].team); }
  bool won() const { for (const Side& s : sides) if (s.score > sides[0].score) return false; return !sides.empty() && sides[0].score > 0; }
  const Side& best() const;                     // of those who won: the player, or whoever dealt the most
};
class MatchStats {
public:
  void begin(const World&, int me, const std::vector<std::string>& names, bool online);       // names: by fighter
  void event(const World&, const Event&);
  void step(const World&);                      // once per step of the world
  const MatchReport& report() const { return report_; }
private:
  MatchReport::Side* sideOf(const World&, int fighter);
  MatchReport report_;
  bool hunger_ = false;
  std::vector<float> blow_, since_;             // by fighter: damage within a moment counts as one blow
};
}
