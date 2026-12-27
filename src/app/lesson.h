#pragma once
#include <string>
#include <vector>
#include "sim/json_reader.h"
#include "sim/sim.h"
namespace vor {
// A short practice for each fighter, from assets/ui/lessons.json: "do this, now this". What counts as done is read from the events of the world,
// so nothing in the simulation knows of it. "say" names keys in braces, {skill} or {second}, see lesson_view.cpp.
struct LessonStep {
  enum class What { Walk, Cast, Hit, Event } what = What::Cast;      // Walk: metres. Hit: of an opponent. Event: `kind` with this fighter as its `fighter`
  std::string say, why;
  int slot = -1, pick = -1;                      // pick: which choice of that key, kOther = any but the first
  EventKind kind = EventKind::CastStart;
  float count = 1, least = -1;                   // least: Event::amount has to be this much
  bool sum = false, head = false;                // for challenges: adds up Event::amount; only hits on the head
  static constexpr int kOther = -2;
  float counts(const World&, const Event&, int me) const;      // how much this event is worth, 0 = nothing
};
// From an entry of lessons.json or mastery.json. Throws if it makes no sense.
LessonStep readStep(const jsonio::Json&);
class Lessons {
public:
  bool load(const std::string& file, const std::vector<CharacterDef>&, std::string& error);
  const std::vector<LessonStep>* of(int def) const { return def >= 0 && size_t(def) < steps_.size() && !steps_[size_t(def)].empty() ? &steps_[size_t(def)] : nullptr; }
private:
  std::vector<std::vector<LessonStep>> steps_;   // by character
};
class Lesson {
public:
  void begin(const std::vector<LessonStep>* steps) { *this = {}, steps_ = steps; }
  void event(const World&, const Event&, int me);
  void step(const World&, int me);               // once per step of the world, after its events
  bool on() const { return steps_ != nullptr; }
  bool done() const { return steps_ && at_ >= steps_->size(); }
  bool advanced() { const bool was = news_; news_ = false; return was; }      // a step has just been done
  void skip() { if (on() && !done()) next(); }
  size_t at() const { return at_; }
  size_t size() const { return steps_ ? steps_->size() : 0; }
  const LessonStep& now() const { return (*steps_)[at_]; }
  const LessonStep* past() const { return steps_ && at_ > 0 ? &(*steps_)[at_ - 1] : nullptr; }
  float part() const { return done() ? 1.f : got_ / now().count; }      // 0..1 of this step
  float got() const { return got_; }
  float since() const { return since_; }         // seconds this step has been on
private:
  void next() { ++at_, got_ = since_ = 0, news_ = true; }
  const std::vector<LessonStep>* steps_ = nullptr;
  size_t at_ = 0;
  float got_ = 0, since_ = 0, pause_ = 0;        // pause_: since it was done
  bool news_ = false;
  glm::vec2 was_{0}; bool known_ = false;
};
}
