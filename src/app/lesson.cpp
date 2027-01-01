#include "lesson.h"
#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>
namespace vor {
namespace {
constexpr float kPause = .7f;                    // seconds between two steps, so that what has just been done can be seen
constexpr std::pair<const char*, int> kSlots[] = {{"attack", Attack}, {"skill", Skill}, {"dash", Dash}, {"skill2", Skill2}, {"skill3", Skill3}, {"ult", Ult}, {"alt_attack", AltAttack}};
constexpr std::pair<const char*, EventKind> kKinds[] = {{"dashed", EventKind::DashStart}, {"reload", EventKind::Reload}, {"rage", EventKind::RageFull}, {"reaped", EventKind::Reaped}, {"rolled", EventKind::Rolled},
  {"blinded", EventKind::Blinded}, {"placed", EventKind::Placed}, {"became", EventKind::Became}, {"drew", EventKind::Drew}, {"grown", EventKind::Grown}, {"perched", EventKind::Perched}, {"drafted", EventKind::Drafted},
  {"ordered", EventKind::Ordered}, {"returned", EventKind::Returned}, {"swapped", EventKind::WeaponSwap}, {"ate", EventKind::Ate}, {"sprinted", EventKind::Sprinted}, {"noted", EventKind::Noted}, {"sung", EventKind::Sung},
  {"passed", EventKind::Passed}, {"moved", EventKind::Moved}, {"arrived", EventKind::Arrived}, {"picked", EventKind::Picked}, {"summoned", EventKind::Summoned}, {"flown", EventKind::Flown}, {"posted", EventKind::Posted}, {"startled", EventKind::Startled},
  {"skipped", EventKind::Skipped}, {"chosen", EventKind::Chosen}, {"repaid", EventKind::Repaid}, {"enacted", EventKind::Enacted},
  {"maddened", EventKind::Maddened}, {"entranced", EventKind::Entranced}, {"scripted", EventKind::Scripted}, {"offscript", EventKind::OffScript},
  {"moored", EventKind::Moored}, {"launched", EventKind::Launched}, {"tolled", EventKind::Tolled}};
template <size_t N, class T> bool find(const std::pair<const char*, T> (&list)[N], const std::string& name, T& to) { for (const auto& [n, v] : list) if (name == n) { to = v; return true; } return false; }
}
LessonStep readStep(const jsonio::Json& j) {
  LessonStep s;
  s.count = j.value("count", 1.f), s.least = j.value("least", -1.f), s.sum = j.value("sum", false), s.head = j.value("head", false);
  std::string slot;
  if (j.contains("walk")) s.what = LessonStep::What::Walk, s.count = j["walk"].get<float>();
  else if (j.contains("cast")) s.what = LessonStep::What::Cast, slot = j["cast"].get<std::string>();
  else if (j.contains("hit")) s.what = LessonStep::What::Hit, slot = j["hit"].get<std::string>();
  else if (s.what = LessonStep::What::Event; !find(kKinds, j.at("event").get<std::string>(), s.kind)) throw std::runtime_error("unknown event " + j["event"].get<std::string>());
  if (j.contains("slot")) slot = j["slot"].get<std::string>();
  if (!slot.empty() && !find(kSlots, slot, s.slot)) throw std::runtime_error("unknown slot " + slot);
  if (j.contains("pick")) s.pick = j["pick"].is_string() ? LessonStep::kOther : j["pick"].get<int>();
  return s;
}
bool Lessons::load(const std::string& file, const std::vector<CharacterDef>& defs, std::string& error) {
  steps_.assign(defs.size(), {});
  try {
    const jsonio::Json all = jsonio::readFile(file);
    for (const auto& [id, list] : all.items()) {
      const auto d = std::find_if(defs.begin(), defs.end(), [&](const CharacterDef& c) { return c.id == id; });
      if (d == defs.end()) { error = "there is no character " + id; return false; }
      for (const auto& j : list) {
        LessonStep s = readStep(j);
        s.say = j.at("say").get<std::string>(), s.why = j.value("why", std::string());
        steps_[size_t(d - defs.begin())].push_back(std::move(s));
      }
    }
  } catch (const std::exception& e) { error = e.what(); steps_.assign(defs.size(), {}); return false; }
  return true;
}

float LessonStep::counts(const World& w, const Event& e, int me) const {
  const auto& all = w.fighters();
  const auto there = [&](int id) { return id >= 0 && size_t(id) < all.size(); };
  int by = e.kind == EventKind::Skipped || e.kind == EventKind::Maddened || e.kind == EventKind::Entranced ? e.other : e.fighter;      // of who is thrown ahead or goes mad the event says who did it as well
  if (there(by) && all[size_t(by)].brain == Brain::Creature && all[size_t(by)].owner >= 0) by = all[size_t(by)].owner;      // what it has called
  if (by != me || !there(by) || what == What::Walk) return 0;
  if (e.kind != (what == What::Cast ? EventKind::CastStart : what == What::Hit ? EventKind::Hit : kind)) return 0;
  if (what == What::Hit && (!there(e.other) || all[size_t(e.other)].team == all[size_t(me)].team || all[size_t(e.other)].wild() || (head && e.pick == 0))) return 0;
  if (slot >= 0 && e.slot != slot) return 0;
  const int chose = what == What::Hit && slot >= 0 && slot < kInputSlots ? all[size_t(me)].pick[slot] : e.pick;      // of a hit the event says something else there
  if (pick == kOther ? chose == 0 : pick >= 0 && chose != pick) return 0;
  return e.amount < least ? 0 : sum ? std::max(0.f, e.amount) : 1;
}
void Lesson::event(const World& w, const Event& e, int me) { if (on() && !done() && got_ < now().count) got_ += now().counts(w, e, me); }
void Lesson::step(const World& w, int me) {
  if (!on() || done()) return;
  const glm::vec2 at = w.fighters()[size_t(me)].pos;
  if (const float far = glm::distance(at, was_); known_ && far < 1 && now().what == LessonStep::What::Walk && got_ < now().count) got_ += far;
  was_ = at, known_ = true;
  since_ += World::kStep;
  if (got_ < now().count) return;
  got_ = now().count;
  if ((pause_ += World::kStep) >= kPause) pause_ = 0, next();
}
}
