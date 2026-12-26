#include "pad_aim.h"
#include "mathx.h"
namespace vor {
namespace {
constexpr float kNear = .9f, kUsual = 7.f;             // metres: the closest point, and the farthest without an ability that says more
constexpr float kRests = .7f;                          // seconds without the stick until the fighter looks where it runs
constexpr float kKept = .25f;
constexpr float kHelp = .15f, kSticks = .8f, kSees = 16.f;    // the help: radians to either side of a foe, how much of the error goes, and metres
}
void PadAim::reset(glm::vec2 dir) { *this = {}; dir_ = safeDir(dir, {0, 1}); }
glm::vec2 PadAim::update(glm::vec2 me, const Want& w, const std::vector<Foe>& foes, float dt) {
  // An ability that starts when its button comes up is aimed with its own reach until then.
  if (w.reach > 0) reach_ = w.reach, exact_ = w.exact, kept_ = kKept;
  else if ((kept_ -= dt) <= 0) reach_ = 0, exact_ = false;
  if (const float push = glm::length(w.stick); push > 0) {
    idle_ = 0;
    if (push > .12f) dir_ = w.stick / push;            // on its way back to the middle a stick points anywhere
    tilt_ += (push - tilt_) * damp(push > tilt_ ? 30.f : 7.f, dt);       // and it must not pull the point along when it is let go
  } else if ((idle_ += dt) > kRests && glm::length(w.move) > .1f) {
    const float to = angleOf(w.move), now = angleOf(dir_);
    dir_ = dirOf(lerpAngle(now, to, damp(14, dt)));
  }
  look_ = idle_ > kRests ? glm::vec2(0) : dir_ * tilt_;
  glm::vec2 dir = dir_;
  float far = glm::mix(kNear, std::max(kNear, reach_ > 0 ? reach_ : kUsual), tilt_);
  if (w.help && !exact_) {
    const float angle = angleOf(dir_);
    float least = 1, off = 0, away = 0;                // least: the error as a share of what is allowed
    for (const Foe& f : foes) {
      const glm::vec2 to = f.pos - me;
      const float d = glm::length(to);
      if (d < .2f || d > kSees) continue;
      const float error = wrapAngle(angleOf(to) - angle), share = std::abs(error) / (kHelp + std::atan2(f.radius, d));
      if (share < least) least = share, off = error, away = d;
    }
    if (least < 1) {
      const float t = 1 - least, pull = t * t * (3 - 2 * t);
      dir = dirOf(angle + off * kSticks * pull);
      far = glm::mix(far, away, std::min(1.f, 2 * pull));
    }
  }
  return me + dir * far;
}
}
