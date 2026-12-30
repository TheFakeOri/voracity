#pragma once
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// Where damage came from: an ability of a character, an item, a wild creature, or the hunger outside the safe area (nothing of these). What a called creature does counts for the ability that called it.
struct Source {
  static constexpr int kWild = -2;              // as `slot`: a wild creature, which is `def`
  int def = -1, slot = -1, item = -1, called = -1;      // called: the creature that did it, by character
  bool lasts = false;                           // a wound that goes on, so the hits are no blows
           // def: whose ability; slot -1 without an item: something else that this character did
  float amount = 0; int hits = 0;
  bool same(const Source& o) const { return def == o.def && slot == o.slot && item == o.item && called == o.called; }
};
// Why somebody fell: everything that hit them in the last seconds, the worst first.
struct Recap {
  static constexpr float kBack = 8;             // seconds
  struct By { Source source; int fighter = -1; };      // fighter: whose it was, -1 = nobody's
  std::vector<By> blows;
  float total = 0, seconds = 0, held = 0;       // seconds: from the first of those blows to the last; held: of them stunned
  int by = -1, creature = -1;                   // who struck the last blow; or the wild creature, by character
  int place = 0, of = 0;                        // the how manyeth to fall counts from the end: 2 = only one was left. 0 = in a duel or in teams
  bool there = false;
};
// What happened in a match, for the results.
struct MatchReport {
  struct Side { std::vector<Source> sources; std::vector<int> items;      // the damage by where it came from, the most first; what they carried at the end, by number in the shop
 int id = 0, def = 0, team = 0, score = 0, hits = 0, casts = 0, kills = 0, falls = 0; std::string name; float dealt = 0, hardest = 0, mended = 0; };    // of one fighter; score: of its team
  struct Round { int team = -1; float seconds = 0; bool hunger = false; float left = 0; };     // left: the share of health of whoever was left
  std::vector<Recap::By> taken;                 // what hurt the player, the most first
  std::vector<Side> sides;                      // the player comes first, then their team, then the others
  std::vector<Round> rounds;
  int target = 0;                               // rounds to win
  float seconds = 0;
  bool online = false;
  bool crowd() const { return sides.size() > 2; }
  bool own(int team) const { return !sides.empty() && team == sides[0].team; }
  bool teams() const { return crowd() && own(sides[1].team); }
  bool won() const { for (const Side& s : sides) if (s.score > sides[0].score) return false; return !sides.empty() && sides[0].score > 0; }
  int place(const Side&) const;                 // 1 = first, by rounds and then by damage. In teams that of the team
  const Side& best() const;                     // of those who won: the player, or whoever dealt the most
};
class MatchStats {
public:
  void begin(const World&, int me, const std::vector<std::string>& names, bool online);       // names: by fighter
  void event(const World&, const Event&);
  void step(const World&);                      // once per step of the world
  const MatchReport& report() const { return report_; }
  const Recap& recap() const { return recap_; } // how the player fell in this round
private:
  MatchReport::Side* sideOf(const World&, int fighter);
  Source sourceOf(const World&, const Event&) const;
  void fell(const World&, int by);
  MatchReport report_;
  Recap recap_;
  struct Blow { float at; Recap::By from; };
  std::vector<Blow> blows_;                     // that hit the player lately
  std::vector<int> felledBy_;                   // by fighter: who struck its last blow, -1 = nobody it counts for, -2 = it hasn't fallen
  float now_ = 0, held_ = 0, had_ = 0, struck_ = 0;                    // seconds since the match began; how long the player has just been stunned; its health a step ago, and what blows took of it since
  int me_ = 0;
  bool hunger_ = false;
  std::vector<float> blow_, since_;             // by fighter: damage within a moment counts as one blow
};
}
