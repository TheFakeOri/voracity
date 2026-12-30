#include "eyes.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "ui.h"
namespace vor {
using namespace tone;
namespace {
constexpr float kFov = .98f, kPixel = .0021f, kStickTurn = 3.1f, kStickPitch = 1.9f;       // radians: of the picture from top to bottom, for each pixel, each second
constexpr float kLow = .72f;                                                               // metres down in a slide
constexpr float kBlowLife = 1.3f;
float soft(float t) { t = saturate(t); return t * t * (3 - 2 * t); }
}

void Eyes::reset(const Content::Hands* own, float yaw) {
  *this = {};
  own_ = own, yaw_ = yaw;
  hands_.reset(own ? &own->kit : nullptr, 0);
}
void Eyes::turn(glm::vec2 pixels, float speed) {
  const glm::vec2 by = pixels * (kPixel * speed / zoom_);
  yaw_ = wrapAngle(yaw_ - by.x), pitch_ = std::clamp(pitch_ - by.y, -kSteepest, kSteepest);
  lag_ = glm::clamp(lag_ + glm::vec2(-by.y, by.x) * .35f, glm::vec2(-.075f), glm::vec2(.075f));
}
void Eyes::stick(glm::vec2 tilt, float speed, float dt) {
  const float far = glm::length(tilt);
  if (far < 1e-3f) return;
  const glm::vec2 by = tilt * (far * speed * dt / std::pow(zoom_, .8f));          // a light touch for aiming, all the way for looking around
  turn({by.x * kStickTurn * zoom_ / kPixel, by.y * kStickPitch * zoom_ / kPixel}, 1);
}

void Eyes::shot(int weapon) {
  bloom_ = 1;
  if (!own_ || size_t(weapon) >= own_->kit.weapons.size()) return;
  const Weapon& w = own_->kit.weapons[size_t(weapon)];
  side_ = side_ * 1664525u + 1013904223u;
  const float side = float(side_ >> 16 & 1023) / 511.5f - 1, less = 1 - .35f * sights_;
  kicked_ += glm::vec2(w.kick, w.kickSide * side) * less;
  backed_ = std::min(backed_ + w.kickBack * (1 - .45f * sights_), w.kickBack * 2.2f);
  jolt_ = std::min(jolt_ + .5f, 1.f);
  own_clip_ = w.ownFire, own_time_ = 0;
}
void Eyes::struck(bool head, bool killed) { head_ = head || (head_ && marked_ > .5f), killed_ = killed || (killed_ && marked_ > .3f), marked_ = 1; }
void Eyes::hurt(glm::vec2 towards, float strength) {
  for (Blow& b : blows_) if (glm::dot(b.towards, towards) > .96f) { b.age = 0, b.strength = std::max(b.strength, strength); return; }
  if (blows_.size() < 6) blows_.push_back({towards, strength});
}

void Eyes::update(const World& world, const Fighter& f, glm::vec2 pos, float up, float dt) {
  time_ += dt, cheer_ += dt;
  const AbilityDef& gun = world.ability(f, Attack);
  const CharacterDef& def = world.def(f.def);
  sights_ += (f.sights - sights_) * damp(45, dt);
  scope_ = gun.sights.scope;
  zoom_ = glm::mix(1.f, gun.sights.exists() ? gun.sights.zoom : 1.f, soft(scope_ ? (sights_ - .55f) / .45f : sights_));

  // What a shot leaves behind wears off.
  kick_ += (kicked_ - kick_) * damp(30, dt);
  kicked_ *= std::exp(-4.6f * dt);
  back_ += (backed_ - back_) * damp(60, dt), backed_ *= std::exp(-15.f * dt);
  jolt_ *= std::exp(-11.f * dt), lag_ *= std::exp(-9.f * dt);
  marked_ = std::max(0.f, marked_ - dt / (killed_ ? .6f : .26f)), bloom_ = std::max(0.f, bloom_ - dt * 5);
  for (Blow& b : blows_) b.age += dt;
  std::erase_if(blows_, [](const Blow& b) { return b.age >= kBlowLife; });

  const float speed = glm::length(f.vel), run = f.dashing ? 0.f : saturate(speed / std::max(.1f, def.speed));
  walk_ += (run - walk_) * damp(10, dt), step_ += speed * dt * (f.dashing ? 0.f : 1.f);
  low_ += ((f.dashing && f.castSlot == Dash ? 1.f : 0.f) - low_) * damp(f.dashing ? 16.f : 9.f, dt);
  if (gun.exists() && !gun.effects.empty()) {
    const Effect& e = gun.effects.front();
    const float want = (e.spread + e.moveSpread * saturate(speed / std::max(.1f, def.speed))) * (gun.sights.exists() ? 1 - (1 - gun.sights.steady) * f.sights : 1.f);
    spread_ += (want - spread_) * damp(18, dt);
  }

  const float calm = 1 - .8f * sights_, stride = step_ * kPi / 1.5f;           // two steps for a full swing
  const glm::vec2 side = right() * (std::sin(stride) * .011f * walk_ * calm);
  camera_.eye = ground(pos + side, up + def.eyes.height - kLow * low_ + std::abs(std::cos(stride)) * .022f * walk_ * calm - .011f * walk_ * calm);
  const float flat = std::cos(std::atan(rise())), high = std::sin(std::atan(rise()));
  camera_.target = camera_.eye + ground(forward() * flat, high) * 10.f;
  camera_.fovY = 2 * std::atan(std::tan(kFov / 2) / zoom_);
  camera_.nearZ = .05f, camera_.farZ = 170;

  if (!own_) return;
  own_time_ += dt;
  const Kit& kit = own_->kit;
  if (const int want = f.pick[Attack]; held_ != want && size_t(want) < kit.weapons.size()) {
    if (kit.swap.clips.empty()) held_ = want;
    else if (!(hands_.busy() && hands_.nextWeapon() == want) && f.castSlot < 0) hands_.swapTo(want);
  }
  if (f.reload > 0 && f.castSlot < 0 && f.stunned <= 0 && !hands_.busy() && size_t(held_) < kit.weapons.size() && held_ == f.pick[Attack])      // goes on where another move has got in the way
    if (const Weapon& w = kit.weapons[size_t(held_)]; !w.reload.clips.empty()) hands_.begin(w.reload, 0, w.reload.length / std::max(.1f, f.reloadFor), w.ownReload, false, f.reloadFor - f.reload);
  const glm::vec2 own = speed > 0 && !f.dashing ? glm::vec2(-glm::dot(f.vel, right()), glm::dot(f.vel, forward())) : glm::vec2(0);
  hands_.sights(soft(sights_) * (hands_.busy() ? .0f : 1.f));
  cues_.clear();
  hands_.update({own, 0, f.castSlot >= 0}, held_, dt, cues_);
  for (const Actor::Cue& c : cues_) if (c.kind == Actor::Cue::SwapWeapon) held_ = c.index;
}

// The hands are modelled around a camera at the height of the eyes that looks along +z.
glm::mat4 Eyes::place() const {
  const glm::vec3 look = glm::normalize(camera_.target - camera_.eye), side = glm::normalize(glm::cross(look, glm::vec3(0, 1, 0))), up = glm::cross(side, look);
  glm::mat4 m(1);
  m[0] = glm::vec4(-side, 0), m[1] = glm::vec4(up, 0), m[2] = glm::vec4(look, 0), m[3] = glm::vec4(camera_.eye, 1);
  const float calm = 1 - .88f * sights_, stride = step_ * kPi / 1.5f, breath = std::sin(time_ * 1.5f) * .0016f * calm;
  const glm::vec3 swing(std::sin(stride) * .0085f * walk_ * calm + lag_.y * .12f * calm, -std::abs(std::cos(stride)) * .0075f * walk_ * calm + breath - .05f * low_, -back_);
  m = glm::translate(m, swing);
  const glm::vec3 grip(-.10f, -.16f, .30f);                       // turns around where the hand holds it
  m = glm::translate(m, grip);
  m = glm::rotate(m, lag_.x * calm - (back_ * .9f + kick_.x * .35f) * (1 - .8f * sights_), glm::vec3(1, 0, 0));
  m = glm::rotate(m, -lag_.y * calm, glm::vec3(0, 1, 0));
  m = glm::rotate(m, lag_.y * .7f * calm + low_ * .32f + std::sin(stride) * .008f * walk_ * calm, glm::vec3(0, 0, 1));
  if (cheer_ < 1.9f) {                                            // up and tilted, two short thrusts, and down again
    const float up = smooth(cheer_ / .28f) * (1 - smooth((cheer_ - 1.4f) / .5f)), thrust = std::pow(std::max(0.f, std::sin((cheer_ - .2f) * 9.5f)), 2.f) * smooth((1.0f - cheer_) / .2f);
    m = glm::translate(m, glm::vec3(.03f, .035f + .03f * thrust, .02f) * up), m = glm::rotate(m, -(.62f + .10f * thrust) * up, glm::vec3(1, 0, 0)), m = glm::rotate(m, .30f * up, glm::vec3(0, 0, 1));
  }
  m = glm::translate(m, -grip);
  const float same = std::tan(camera_.fovY / 2) / std::tan(kFov / 2);           // looks as large as without the zoom
  return glm::scale(m, glm::vec3(same, same, 1));
}
void Eyes::emit(FrameScene& scene, uint32_t dye) const {
  if (!own_ || scoped()) return;
  const size_t first = scene.instances.size();
  Instance arms;
  arms.model = own_->model;
  arms.transform = glm::translate(place(), glm::vec3(0, -kEyeLevel, 0));
  arms.castShadow = false, arms.inHand = true, arms.dye = dye;
  hands_.pose(arms);
  scene.instances.push_back(arms);
  hands_.holding(scene.instances, int(first), {});
  const ModelId gun = size_t(held_) < own_->kit.weapons.size() ? own_->kit.weapons[size_t(held_)].model : -1;
  for (size_t i = first; i < scene.instances.size(); ++i) {
    Instance& in = scene.instances[i];
    in.castShadow = false, in.inHand = true;
    if (i > first && in.model == gun && in.clipA < 0 && own_clip_ && own_time_ < own_clip_.duration) in.clipA = own_clip_.clip, in.timeA = own_time_;
  }
}
bool Eyes::muzzle(const Renderer& r, glm::vec3& out) const {
  if (!own_ || size_t(held_) >= own_->kit.weapons.size() || hands_.bare()) return false;
  if (scoped()) { out = camera_.eye + glm::normalize(camera_.target - camera_.eye) * .9f - glm::vec3(0, .05f, 0); return true; }
  const Weapon& w = own_->kit.weapons[size_t(held_)];
  Instance arms;
  arms.model = own_->model, arms.transform = glm::translate(place(), glm::vec3(0, -kEyeLevel, 0));
  hands_.pose(arms);
  glm::mat4 hand;
  if (!r.nodeTransform(arms, own_->kit.handNode, hand)) return false;
  out = glm::vec3(hand * glm::vec4(w.offset + w.muzzle, 1));
  return true;
}

void Eyes::draw(FrameScene& scene, glm::vec2 screen, const World& world, const Fighter& f, const std::vector<glm::vec2>& behind) const {
  const float k = std::max(.6f, screen.y / 1080);
  const glm::vec2 mid = screen / 2.f;
  const auto rect = [&](glm::vec2 pos, glm::vec2 size, glm::vec4 color, float round = 0) { UiRect r; r.pos = pos, r.size = size, r.color = color, r.radius = round; scene.rects.push_back(r); };
  const auto dot = [&](glm::vec2 at, float size, glm::vec4 color) { rect(at - size / 2, glm::vec2(size), color, size / 2); };
  const auto stroke = [&](glm::vec2 pos, glm::vec2 size, glm::vec4 color, float a) { rect(pos - k, size + 2 * k, with(kInk, .55f * a)), rect(pos, size, with(color, a)); };

  if (scope_ && sights_ > .55f) {                                // through the glass: everything around it is dark
    const float in = soft((sights_ - .55f) / .3f), wide = screen.y * (.44f + .10f * (1 - in)), rim = glm::length(screen);
    const auto ring = [&](float inner, float width, glm::vec4 color, float blur) {
      UiRect r;
      r.pos = mid - (inner + width), r.size = glm::vec2(2 * (inner + width)), r.radius = inner + width, r.border = width, r.color = color, r.soft = blur;
      scene.rects.push_back(r);
    };
    ring(wide, rim, glm::vec4(.004f, .005f, .006f, in), 0);
    for (int i = 0; i < 6; ++i) ring(wide - screen.y * .011f * float(i + 1), screen.y * .011f * float(i + 1) + 2, glm::vec4(0, 0, 0, .20f * in), 0);       // the edge of the glass is dim
    ring(wide - 1.5f * k, 1.5f * k, glm::vec4(.30f, .42f, .38f, .35f * in), 0);
    const glm::vec4 line(.02f, .025f, .025f, .92f * in);
    const float gap = screen.y * .035f, thick = std::max(1.f, 1.4f * k), post = 5 * k, from = wide * .46f;
    for (const float s : {-1.f, 1.f}) {
      const auto bar = [&](float a, float b, float w, bool across) { const float lo = std::min(a * s, b * s), len = std::abs(b - a); across ? rect({mid.x + lo, mid.y - w / 2}, {len, w}, line) : rect({mid.x - w / 2, mid.y + lo}, {w, len}, line); };
      bar(gap, from, thick, true), bar(from, wide, post, true);
      if (s > 0) bar(gap, from, thick, false), bar(from, wide, post, false);
      else bar(gap, from * .7f, thick, false);
      for (int n = 1; n <= 4; ++n) { const float at = gap + (from - gap) * float(n) / 5; dot({mid.x + at * s, mid.y}, 4 * k, line); if (s > 0) dot({mid.x, mid.y + at}, 4 * k, line); }
    }
    dot(mid, 7 * k, glm::vec4(.95f, .20f, .10f, .22f * in)), dot(mid, 3.4f * k, glm::vec4(1.f, .30f, .16f, .95f * in));
  }

  const float seen = 1 - soft(sights_ * 2.2f - .2f);
  if (seen > .01f && f.act != Act::Dead) {                       // as wide as the shots go astray
    const bool boring = f.bore > 0, loading = f.reload > 0;
    const glm::vec4 color = boring ? glm::vec4(1.f, .62f, .26f, 1) : kBone;
    const float reach = std::max(5.f * k, std::tan(spread_) / std::tan(camera_.fovY / 2) * screen.y / 2) + 5 * k * bloom_, long_ = 9 * k, thick = std::max(1.f, 2 * k), a = seen * (loading ? .35f : .92f);
    const AbilityDef& gun = world.ability(f, Attack);
    if (gun.effects.front().count > 1) {                         // pellets: a broken circle
      for (int n = 0; n < 48; ++n) if (n % 12 >= 2 && n % 12 <= 10) { const float t = float(n) * 2 * kPi / 48; dot(mid + glm::vec2(std::sin(t), -std::cos(t)) * reach, 3.6f * k, with(kInk, .5f * a)); }
      for (int n = 0; n < 96; ++n) if (n % 24 >= 4 && n % 24 <= 20) { const float t = float(n) * 2 * kPi / 96; dot(mid + glm::vec2(std::sin(t), -std::cos(t)) * reach, 2.2f * k, with(color, a)); }
    } else {
      stroke({mid.x - reach - long_, mid.y - thick / 2}, {long_, thick}, color, a), stroke({mid.x + reach, mid.y - thick / 2}, {long_, thick}, color, a);
      stroke({mid.x - thick / 2, mid.y + reach}, {thick, long_}, color, a);
    }
    dot(mid, 4.4f * k, with(kInk, .5f * a)), dot(mid, 2.6f * k, with(color, a));
    if (loading) {                                               // how far the weapon is loaded
      const float full = 1 - saturate(f.reload / std::max(.01f, f.reloadFor));
      for (int n = 0; n < 60; ++n) { const float t = float(n) * 2 * kPi / 60; dot(mid + glm::vec2(std::sin(t), -std::cos(t)) * (26 * k), 3 * k, float(n) / 60 < full ? with(kGlow, seen) : with(kInk, .4f * seen)); }
    }
  }
  if (marked_ > 0) {                                             // four short strokes that point at it
    const glm::vec4 color = killed_ ? kBad : head_ ? glm::vec4(1.f, .76f, .30f, 1) : glm::vec4(1);
    const float a = soft(marked_ * 1.6f), in = (killed_ ? 11.f : 8.f) * k * (1.f + .5f * marked_), out = in + (killed_ ? 13.f : head_ ? 11.f : 8.f) * k;
    for (const float x : {-1.f, 1.f}) for (const float y : {-1.f, 1.f}) for (float d = in; d <= out; d += .8f * k) dot(mid + glm::vec2(x, y) * d * .7071f, (killed_ ? 3.4f : 2.6f) * k, with(color, a * .8f));
  }
  const auto arc = [&](glm::vec2 towards, float far, float half, float size, glm::vec4 color) {
    const float turn = -wrapAngle(angleOf(towards) - yaw());      // clockwise from straight ahead
    for (int n = -12; n <= 12; ++n) { const float t = turn + half * float(n) / 12, a = 1 - std::abs(float(n)) / 13; dot(mid + glm::vec2(std::sin(t), -std::cos(t)) * far, size * (.6f + .4f * a), with(color, a)); }
  };
  for (const Blow& b : blows_) {
    const float a = 1 - soft(b.age / kBlowLife);
    arc(b.towards, screen.y * .21f, .24f, 9 * k, with(kInk, .5f * a)), arc(b.towards, screen.y * .21f, .23f, 6.5f * k, with(kBad, (.55f + .45f * b.strength) * a));
  }
  for (const glm::vec2& to : behind) arc(to, screen.y * .245f, .09f, 4.5f * k, with(kFoe, .8f));
}
}
