#pragma once
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// What happened in a match, for the results. Index 0 is always the player, 1 the opponent.
struct MatchReport {
  struct Side { int def = 0, score = 0, hits = 0, casts = 0; std::string name; float dealt = 0, hardest = 0, mended = 0; };
  struct Round { int winner = -1; float seconds = 0; bool hunger = false; float left = 0; };     // left: the winner's share of health
  Side side[2];
  std::vector<Round> rounds;
  int target = 0;                               // rounds to win
  float seconds = 0;
  bool online = false;
  bool won() const { return side[0].score > side[1].score; }
};
class MatchStats {
public:
  void begin(const World&, int me, const std::string& opponent, bool online);
  void event(const World&, const Event&);
  void step(const World&);                      // once per step of the world
  const MatchReport& report() const { return report_; }
private:
  int sideOf(const World&, int fighter) const;
  MatchReport report_;
  int me_ = 0;
  bool hunger_ = false;
  float blow_[2]{}, since_[2]{};                // damage within a moment counts as one blow
};
}
