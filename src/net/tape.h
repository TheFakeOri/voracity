#pragma once
#include <deque>
#include <vector>
#include "rollback.h"
namespace vor::net {
// The last seconds of a match, kept so that they can be seen again: a copy of the world now and then, and what everybody pressed since.
// The simulation always comes to the same result, so that is all it takes, and it costs next to nothing.
class Tape {
public:
  static constexpr int kEvery = 60, kMarks = 8;            // steps between two copies, and how many are kept
  static constexpr float kWait = 1.f, kRest = 5.2f;        // seconds after the last blow until it is shown again, and for the pause between two rounds online, which has to hold it
  void clear() { marks_.clear(), taken_.clear(), first_ = next_ = 0, told_ = -1; }
  void add(const World& before, Rollback::Taken);     // what happens in the next step, and the world before it
  void follow(const Rollback&);                       // online: all steps that are certain by now
  // The world some seconds before a round was decided in this step, or at its beginning. False if there is nothing to be shown. step: the next one to be played.
  bool from(int decided, World& start, int& step) const;
  bool play(World&, int& step) const;                      // one step; false = that was all
  const Input* pressed(int step, int fighter) const;       // null if that isn't known
  int steps() const { return next_; }
private:
  struct Mark { int step; World world; };
  std::deque<Mark> marks_;
  std::deque<Rollback::Taken> taken_;                 // from step first_ to next_
  int first_ = 0, next_ = 0, told_ = -1;                   // told_: Rollback::loads() when we last looked
};
}
