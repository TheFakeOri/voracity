#include "actor.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kSettles = .16f, kFadeIn = .07f, kFadeOut = .2f, kLoosen = .12f, kFollow = .55f, kTurnRate = 15.f, kMaxCycles = 3.6f, kMaxTwist = 1.75f, kAim = kPi / 2;
}

void Actor::reset(const Kit* kit, float facing) { *this = {}; kit_ = kit; facing_ = lock_ = facing; }

// A roll, a leap or a change of shape needs the whole body. Everything else goes on in the upper body while the legs run.
bool Actor::loosens(const Move& m) const { return kit_->upperNode >= 0 && !m.fit && !m.away && m.hop <= 0 && m.drop <= 0; }

void Actor::begin(const Move& m, float facing, float pace, ClipRef own, bool ability, float late) {
  if (!kit_ || m.clips.empty()) return;
  if (top_.move && top_.weight > .02f) {
    if (below_.size() == kBelow) {                             // the one that shows the least has to go
      size_t least = 0;
      float shows = 2, through = 1 - top_.weight;
      for (size_t i = below_.size(); i-- > 0; through *= 1 - below_[i].weight) if (const float s = below_[i].weight * through; s < shows) shows = s, least = i;
      below_.erase(below_.begin() + std::ptrdiff_t(least));
    }
    below_.push_back(top_);
    below_.back().leaving = true;
  }
  top_ = {};
  top_.move = &m;
  top_.first = m.clips.front();
  if (!m.either.empty() && uses_++ % 2) top_.first = m.either[size_t(uses_ / 2 - 1) % m.either.size()];
  top_.pace = pace > 0 ? pace : 1;
  top_.time = pace > 0 ? 0 : m.strike;                         // the blow lands at once: start in the strike
  if (late > 0) {
    const float before = std::min(late, m.strike > top_.time ? (m.strike - top_.time) / top_.pace : 0.f);      // on the way to its strike it plays at its pace
    top_.time += m.fit ? late * top_.pace : before * top_.pace + (late - before);
  }
  top_.ability = ability;
  own_ = own;
  lock_ = facing;
  fired_ = 0;
  nextWeapon_ = -1;
}
void Actor::swapTo(int weapon) {
  if (!kit_ || weapon < 0 || size_t(weapon) >= kit_->weapons.size()) return;
  begin(kit_->swap, lock_);
  nextWeapon_ = weapon;
}
void Actor::cancel() { if (top_.move) top_.leaving = true; }
void Actor::hold(const Move& m, bool repeat) {
  if (!kit_ || m.clips.empty() || doing(m)) return;
  begin(m, facing_);
  top_.repeat = repeat;
  top_.stay = true;
}
float Actor::height() const {
  if (!top_.move) return 0;
  const Move& m = *top_.move;
  if (m.hop > 0 && m.hopTo > m.hopFrom) { const float k = saturate((top_.time - m.hopFrom) / (m.hopTo - m.hopFrom)); return m.hop * 4 * k * (1 - k); }
  if (m.drop <= 0 || m.strike <= 0) return 0;
  const float k = saturate(top_.time / m.strike);
  return m.drop * (1 - k * k);
}
void Actor::fade(Track& t, float dt) const {
  if (!t.move) return;
  t.time += dt * (t.time < t.move->strike || t.move->fit ? t.pace : 1.f);
  if (t.repeat) t.time = std::fmod(t.time, std::max(t.move->length, .01f));
  else if (!t.stay && t.time > t.move->length - kFadeOut * .6f) t.leaving = true;
  t.weight = approach(t.weight, t.leaving ? 0.f : 1.f, dt / (t.leaving ? kFadeOut : kFadeIn));
}

void Actor::update(const Drive& in, int weapon, float dt, std::vector<Cue>& due) {
  if (!kit_) return;
  const bool moving = glm::length(in.vel) > .4f;
  // Once the ability is over the rest of its move is only a follow-through: it ends in the upper body while the legs already run.
  const bool casting = top_.ability && in.casting, whole = top_.move && !top_.move->upper && !top_.stay;
  top_.over = casting ? 0 : top_.over + dt;
  if (whole) {
    const bool splits = top_.ability && loosens(*top_.move);
    top_.loose = approach(top_.loose, splits && moving ? 1.f : 0.f, dt / kLoosen);
    if (!casting && moving && (splits ? top_.over > kFollow : top_.time > .15f)) top_.leaving = true;
  }
  stride(in, weapon, dt);
  if (in.under && !in.under->clips.empty() && under_.move != in.under) under_ = {in.under, in.under->clips.front(), 0, 1, under_.weight * .5f};
  if (under_.move) {
    under_.time = std::fmod(in.clock >= 0 ? in.clock : under_.time + dt, std::max(under_.move->length, .01f));
    under_.weight = approach(under_.weight, in.under ? 1.f : 0.f, dt / (in.under ? kSettles : kFadeOut));
    if (under_.weight <= 0) under_ = {};
  }

  // The move on top, and what is due in it.
  fade(top_, dt);
  for (Track& t : below_) fade(t, dt);
  std::erase_if(below_, [](const Track& t) { return t.weight <= 0; });
  if (top_.move && !(top_.leaving && top_.time < top_.move->length * .6f)) {
    const Move& m = *top_.move;
    uint32_t bit = 1;
    const auto cue = [&](float at, Cue::Kind kind, int index) { if (top_.time >= at && !(fired_ & bit)) { fired_ |= bit; due.push_back({kind, index, &m}); } bit <<= 1; };
    for (size_t i = 0; i < m.spawns.size(); ++i) cue(m.spawns[i].at, Cue::SpawnProp, int(i));
    if (m.glowAt >= 0) cue(m.glowAt, Cue::Glow, 0);
    if (nextWeapon_ >= 0) cue(m.strike, Cue::SwapWeapon, nextWeapon_);
  }
  if (top_.move && top_.leaving && top_.weight <= 0) { top_ = {}; own_ = {}; }
}
void Actor::reel(const Move& m) {
  if (!kit_ || m.clips.empty() || (top_.move && top_.ability && !top_.leaving)) return;      // nothing interrupts a cast
  const float shows = reel_.weight;
  reel_ = {}, reel_.move = &m, reel_.first = m.clips.front(), reel_.weight = shows;
}
void Actor::mimic(const Actor& lead, const Drive& in, float dt, const Move* alone) {
  if (!lead.kit_) return;
  const Actor was = kit_ ? *this : lead;
  *this = lead;
  facing_ = was.facing_, turn_ = was.turn_, moving_ = was.moving_, phase_ = was.phase_, idle_ = was.idle_;
  std::copy(std::begin(was.dir_), std::end(was.dir_), std::begin(dir_));
  lock_ = wrapAngle(in.aim + lead.lock_ - lead.looking());     // a move for the whole body goes the way it goes with the other one
  if (alone) {
    if (top_.move == alone) top_ = {};
    std::erase_if(below_, [&](const Track& t) { return t.move == alone; });
    reel_ = was.reel_;
    if (reel_.move) {
      reel_.loose = approach(reel_.loose, loosens(*reel_.move) && glm::length(in.vel) > .4f ? 1.f : 0.f, dt / kLoosen);
      fade(reel_, dt);
      if (reel_.leaving && reel_.weight <= 0) reel_ = {};
    }
  } else reel_ = {};
  stride(in, lead.weapon_, dt);
}
void Actor::stride(const Drive& in, int weapon, float dt) {
  const float speed = glm::length(in.vel), heading = angleOf(in.vel);
  const bool moving = speed > .4f;
  const Move* now = busy() ? top_.move : nullptr;
  const bool legs = !now || now->upper || top_.loose > .5f;    // are free to run

  // Where to look.
  bool backwards = false;
  float want = in.aim;
  if (!legs) want = lock_;
  else if (moving && kit_->strafe) {
    if (!kit_->torso.empty()) {                                // the hips meet the run halfway
      const float off = wrapAngle(heading - in.aim);
      want += .5f * (std::abs(off) > 1.9f ? wrapAngle(off + kPi) : off);
    }
  } else if (moving) {
    backwards = std::abs(wrapAngle(heading - in.aim)) > 1.9f;
    want = backwards ? heading + kPi : heading;
  }
  facing_ = wrapAngle(lerpAngle(facing_, want, damp(kTurnRate, dt)));
  const float twist = moving && !kit_->torso.empty() && legs ? std::clamp(wrapAngle(in.aim - facing_), -kMaxTwist, kMaxTwist) : 0.f;
  turn_ += (twist - turn_) * damp(kTurnRate, dt);

  // How the legs go.
  moving_ = approach(moving_, moving ? 1.f : 0.f, dt / .14f);
  const float along = wrapAngle(heading - facing_);
  weapon_ = weapon;
  const int stance = kit_->weapons.empty() ? 0 : kit_->weapons[size_t(std::clamp(weapon, 0, int(kit_->weapons.size()) - 1))].stance;
  if (stance != stance_) { oldStance_ = stance_; stance_ = stance; fadeStance_ = 0; }
  fadeStance_ = std::min(1.f, fadeStance_ + dt / .18f);
  const Stance& s = kit_->stances[size_t(stance_)];
  float length = 0;
  for (int i = 0; i < 4; ++i) {
    const float w = kit_->strafe ? std::max(0.f, 1 - std::abs(wrapAngle(along - float(i) * kAim)) / kAim) : i == 0 ? 1.f : 0.f;
    if (moving) dir_[i] += (w - dir_[i]) * damp(14, dt);
    length += dir_[i] * s.stride[i];
  }
  length = std::max(.2f, length);
  if (moving_ <= 0) phase_ = 0;
  phase_ += std::min(speed / length, kMaxCycles) * dt * (backwards ? -1.f : 1.f);
  phase_ -= std::floor(phase_);
  idle_ = in.clock >= 0 ? in.clock : idle_ + dt;
}

void Actor::addTrack(const Track& t, std::vector<ClipLayer>& out) const {
  if (!t.move || t.weight <= 0) return;
  float time = std::clamp(t.time, 0.f, t.move->length);
  ClipRef c = t.first;
  for (size_t i = 1; i < t.move->clips.size() && time > c.duration; ++i) { time -= c.duration; c = t.move->clips[i]; }
  time = std::min(time, c.duration * .999f);
  const float w = t.weight * t.weight * (3 - 2 * t.weight);
  // Standing still, the whole body joins in, and a move for the whole body has its legs until the fighter runs.
  const float legs = t.move->upper ? 1 - moving_ : 1 - t.loose;
  if (kit_->upperNode < 0 || legs >= 1) { out.push_back({c.clip, time, w, -1}); return; }
  const float all = w * std::max(0.f, legs);
  if (all > 0) out.push_back({c.clip, time, all, -1});
  if (all < 1) out.push_back({c.clip, time, (w - all) / (1 - all), kit_->upperNode});     // both together weigh w
}

void Actor::pose(Instance& in) const {
  if (!kit_) return;
  float total = 0;
  const auto mix = [&](ClipRef c, float time, float share) {   // shares add up to 1, however many clips there are
    if (!c || share <= .001f) return;
    total += share;
    in.layers.push_back({c.clip, time, share / total, -1});
  };
  const auto ground = [&](const Stance& s, float share) {
    mix(s.idle, s.idle.duration > 0 ? std::fmod(idle_, s.idle.duration) : 0, share * (1 - moving_));
    for (int i = 0; i < 4; ++i) mix(s.run[i], phase_ * s.run[i].duration, share * moving_ * dir_[i]);
  };
  if (fadeStance_ < 1) ground(kit_->stances[size_t(oldStance_)], 1 - fadeStance_);
  ground(kit_->stances[size_t(stance_)], fadeStance_);
  if (const ClipRef c = kit_->stances[size_t(stance_)].aim; c && sights_ > .001f) in.layers.push_back({c.clip, std::fmod(idle_, std::max(.01f, c.duration)), sights_, -1});
  addTrack(under_, in.layers);
  for (const Track& t : below_) addTrack(t, in.layers);
  addTrack(top_, in.layers);
  addTrack(reel_, in.layers);
  if (std::abs(turn_) > .01f) for (int n : kit_->torso) if (n >= 0) in.turns.push_back({n, turn_ / float(kit_->torso.size())});
  for (int n : kit_->hidden) if (!top_.move || top_.time < top_.move->shownFrom || std::find(top_.move->shown.begin(), top_.move->shown.end(), n) == top_.move->shown.end()) in.hidden.push_back(n);
}

void Actor::holding(std::vector<Instance>& scene, int body, const std::vector<uint8_t>& cards) const {
  if (!kit_) return;
  const auto add = [&](ModelId model, int node, const glm::mat4& offset, ClipRef clip, float time) {
    if (model < 0 || node < 0) return;
    const Instance& owner = scene[size_t(body)];
    Instance i;
    i.model = model;
    i.parent = body; i.parentNode = node;
    i.transform = offset;
    i.tint = owner.tint; i.flash = owner.flash; i.rim = owner.rim * .4f; i.dissolve = owner.dissolve; i.castShadow = owner.castShadow;
    if (clip) { i.clipA = clip.clip; i.timeA = std::clamp(time, 0.f, clip.duration * .999f); }
    scene.push_back(i);
  };
  const Move* m = top_.move;
  if (m && !top_.leaving) for (const HeldThing& h : m->held) if (top_.time >= h.from && top_.time < h.until) add(h.model, h.node, h.offset, h.clip, top_.time - h.from);
  if (!m || !m->away || top_.leaving) {
    const size_t places = kit_->carried.size(), from = kit_->cards.empty() || cards.size() >= places ? 0 : (places - cards.size()) / 2;    // fewer cards stay in the middle of the fan
    for (size_t i = 0; i < places; ++i) {
      const HeldThing& h = kit_->carried[i];
      if (kit_->cards.empty()) add(h.model, h.node, h.offset, h.clip, idle_);
      else if (i >= from && i - from < cards.size() && size_t(cards[i - from]) < kit_->cards.size()) add(kit_->cards[size_t(cards[i - from])], h.node, h.offset, {}, 0);
    }
  }
  if ((m && (m->bare || m->away) && !top_.leaving) || weapon_ < 0 || size_t(weapon_) >= kit_->weapons.size()) return;
  const Weapon& w = kit_->weapons[size_t(weapon_)];
  add(w.model, kit_->handNode, glm::translate(glm::mat4(1), w.offset), m ? own_ : ClipRef{}, top_.time);
}
}
