#include "tape.h"
#include <algorithm>
#include <cmath>
namespace vor::net {
namespace {
constexpr float kLead = 2.6f;                    // seconds of the fight that are shown before the last blow
}
void Tape::add(const World& before, Rollback::Taken taken) {
  if (taken_.empty()) first_ = next_;
  if (next_ % kEvery == 0 || marks_.empty()) {
    marks_.push_back({next_, before});
    while (int(marks_.size()) > kMarks) marks_.pop_front();
    for (; first_ < marks_.front().step; ++first_) taken_.pop_front();
  }
  taken_.push_back(std::move(taken)), ++next_;
}
void Tape::follow(const Rollback& match) {
  const World* before = nullptr;
  if (told_ != match.loads()) clear(), told_ = match.loads(), next_ = match.final();       // the host has set the world right, so what we have no longer leads there
  while (next_ < match.final()) {
    if (!(before = match.before(next_))) { const int at = told_; clear(), told_ = at, next_ = match.final(); return; }
    add(*before, match.taken(next_));
  }
}
bool Tape::from(int decided, World& start, int& step) const {
  if (marks_.empty()) return false;
  const int want = decided - int(std::lround(kLead / World::kStep));
  const Mark* best = &marks_.front();
  for (const Mark& m : marks_) if (m.step <= want) best = &m;
  start = best->world, step = best->step;
  while (step < want || start.phase() != Phase::Fighting) if (step >= decided || !play(start, step)) return false;
  return true;
}
bool Tape::play(World& world, int& step) const {
  if (step < first_ || step >= next_) return false;
  const Rollback::Taken& t = taken_[size_t(step - first_)];
  for (const int gone : t.gone) world.leaveTo(gone, Rollback::kStandIn);
  world.step(t.in.data(), t.in.size());
  ++step;
  return true;
}

const Input* Tape::pressed(int step, int fighter) const {
  if (step < first_ || step >= next_ || size_t(fighter) >= taken_[size_t(step - first_)].in.size()) return nullptr;
  return &taken_[size_t(step - first_)].in[size_t(fighter)];
}
}
