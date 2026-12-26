#include "pad_aim.h"
#include "mathx.h"
namespace vor {
namespace {
constexpr float kNear = .9f, kUsual = 7.f;             // metres: the closest point, and the farthest without an ability that says more
constexpr float kRests = .7f;                          // seconds without the stick until the fighter looks where it runs
constexpr float kKept = .25f, kStays = .08f, kDwell = .3f;      // kKept: see kept_; kStays: how much of it a spot stays for, if the stick is still pushed; kDwell: seconds a thumb may take from the stick to a button until it counts as resting for whatever the button does
constexpr float kCone = .42f, kPart = .65f;            // of the foe that is meant: cosine to either side; and where a spot goes without one, as a share of the reach
constexpr float kHelp = .15f, kSticks = .8f, kSees = 16.f;    // the help: radians to either side of a foe, how much of the error goes, and metres
}
void PadAim::reset(glm::vec2 dir) { *this = {}; dir_ = safeDir(dir, {0, 1}); }
bool PadAim::resting() const { return idle_ > kRests; }
const PadAim::Foe* PadAim::meant(glm::vec2 me, const std::vector<Foe>& foes, float reach) const {
  const Foe* best = nullptr;
  float least = 1e9f;
  for (const Foe& f : foes) {
    const glm::vec2 to = f.pos - me;
    const float d = glm::length(to), along = d > .2f ? glm::dot(to / d, dir_) : 1;
    if (d > reach || (!resting() && along < kCone)) continue;
    if (const float cost = resting() ? d : d * .3f + (1 - along) * 12; cost < least) least = cost, best = &f;
  }
  return best;
}
glm::vec2 PadAim::slide(glm::vec2 off, glm::vec2 stick, float reach, bool slow, float dt) {
  const float push = std::min(1.f, glm::length(stick));
  if (push > 0) off += stick / glm::length(stick) * (push * std::sqrt(push) * std::max(9.f, reach * 1.7f) * (slow ? .5f : 1.f) * dt);
  const float far = glm::length(off);
  return far > reach ? off * (reach / far) : off;
}
// Where a spot is before anybody has moved it.
glm::vec2 PadAim::start(glm::vec2 me, const Want& w, const std::vector<Foe>& foes) const {
  const bool aimed = idle_ <= kDwell;                          // the thumb has only just gone to the button
  if (w.way == Way::Wall) {
    const Foe* foe = w.help && resting() ? meant(me, foes, kSees) : nullptr;
    return (foe ? safeDir(foe->pos - me, dir_) : dir_) * (aimed ? glm::mix(kNear, w.reach, tilt_) : w.reach);
  }
  if (const Foe* foe = w.help && w.lands ? meant(me, foes, w.reach * 1.25f) : nullptr) {
    const glm::vec2 to = foe->pos + foe->off - me;
    return to * std::min(1.f, w.reach / std::max(.01f, glm::length(to)));
  }
  if (aimed) return dir_ * glm::mix(std::min(kNear, w.reach), w.reach, tilt_);
  if (w.way == Way::Leap) return (glm::length(w.move) > .1f ? glm::normalize(w.move) : dir_) * w.reach;
  return dir_ * w.reach * (w.reach < kFar ? 1.f : kPart);
}
glm::vec2 PadAim::update(glm::vec2 me, const Want& w, const std::vector<Foe>& foes, float dt) {
  const bool pushed = glm::length(w.stick) > 0, own = w.reach > 0 && w.way != Way::Free, slides = own && w.held && w.reach >= kFar;
  // An ability that starts when its button comes up is aimed with its own reach until then, and for a moment longer.
  if (w.reach > 0) {
    if (kept_ < kKept || id_ != w.id) spot_ = Spot::None;      // another press
    reach_ = w.reach, exact_ = w.exact, kept_ = kKept, id_ = w.id;
  } else if ((kept_ -= dt) <= 0 || (pushed && kept_ < kKept - kStays)) reach_ = kept_ <= 0 ? 0 : reach_, exact_ = exact_ && kept_ > 0, spot_ = Spot::None;
  if (own && !pushed && spot_ != Spot::Set) {
    if (spot_ == Spot::None) off_ = start(me, w, foes);
    spot_ = Spot::Set;
  } else if (own && pushed && !slides) spot_ = Spot::None;
  if (spot_ == Spot::Set) {
    if (slides && pushed) {
      bool slow = false;
      if (w.help) for (const Foe& f : foes) slow |= glm::distance(me + off_, f.pos + f.off) < 1;
      off_ = slide(off_, w.stick, w.reach, slow, dt);
    }
    const float far = glm::length(off_);
    if (far > .3f) dir_ = off_ / far;
    tilt_ = saturate((far - kNear) / std::max(.1f, reach_ - kNear)), idle_ = 0;
    look_ = dir_ * std::min(1.f, far / kUsual);
    return me + off_;
  }
  if (const float push = glm::length(w.stick); push > 0) {
    idle_ = 0;
    if (push > .12f) dir_ = w.stick / push;            // on its way back to the middle a stick points anywhere
    tilt_ += (push - tilt_) * damp(push > tilt_ ? 30.f : 7.f, dt);       // and it must not pull the point along when it is let go
  } else {
    idle_ += dt;
    if (resting() && glm::length(w.move) > .1f) dir_ = dirOf(lerpAngle(angleOf(dir_), angleOf(w.move), damp(14, dt)));
  }
  look_ = resting() ? glm::vec2(0) : dir_ * tilt_;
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
  if (slides) off_ = dir * far, spot_ = Spot::Drawn;
  return me + dir * far;
}
}
