#include "manner.h"
#include <cctype>
#include <iterator>
namespace vor {
namespace {
constexpr float kPerson = 1.68f;             // height of the head joint of a grown person
constexpr float kStep = .19f, kLift = .085f, kFar = .15f, kTurned = .50f, kSpun = 1.25f;      // a step of somebody who turns on the spot: seconds, metres; how far off a foot may be before it takes one
float smoothly(float k) { k = saturate(k); return k * k * (3 - 2 * k); }

// A lean towards a direction of the model, for things that stand up and for those that hang down.
glm::vec3 upright(glm::vec2 d) { return {d.y, 0, -d.x}; }
glm::vec3 hanging(glm::vec2 d) { return {-d.y, 0, d.x}; }
glm::quat turnBy(glm::vec3 v) { const float l = glm::length(v); return l > 1e-5f ? glm::angleAxis(l, v / l) : glm::quat(1, 0, 0, 0); }
// First to the side, then ahead, then around.
glm::quat turned(glm::vec3 a) { return glm::angleAxis(a.y, glm::vec3(0, 1, 0)) * glm::angleAxis(a.x, glm::vec3(1, 0, 0)) * glm::angleAxis(-a.z, glm::vec3(0, 0, 1)); }

using Pose = Manner::Pose;
struct Key { float t; Pose pose; };
// Beside the chest: x to the left, y up, z ahead, metres on a grown person. The mouth is .10 above and .13 ahead of the joint of the head.
constexpr glm::vec3 kMouth{.05f, -.05f, .20f}, kBrow{.07f, .15f, .19f}, kEyes{.05f, .10f, .24f}, kNape{.05f, -.02f, -.13f}, kSide{.17f, -.13f, .15f}, kHeart{-.03f, .13f, .24f};
Pose hold(int hand, glm::vec3 to, int from, float grip, glm::vec3 spine = {}, glm::vec3 head = {}, glm::vec3 shift = {}) {
  Pose p;
  p.to[hand] = to, p.from[hand] = from, p.grip[hand] = grip, p.spine = spine, p.head = head, p.shift = shift;
  return p;
}
Pose stand(glm::vec3 spine, glm::vec3 head = {}, glm::vec3 shift = {}, float left = 0, float right = 0) {
  Pose p;
  p.spine = spine, p.head = head, p.shift = shift, p.shrug[0] = left, p.shrug[1] = right;
  return p;
}
const std::vector<Key>& keysOf(Gesture g) {
  static const std::vector<Key> all[size_t(Gesture::Count)] = {
    {},
    // Drink: a flask goes up, the head back
    {{0, {}}, {.16f, hold(0, {.16f, .10f, .30f}, 0, 1)}, {.30f, hold(0, kMouth, 1, 1, {-.10f, 0, 0}, {-.38f, 0, 0})}, {.62f, hold(0, kMouth + glm::vec3(0, .05f, 0), 1, 1, {-.16f, 0, 0}, {-.52f, 0, 0})}, {.80f, hold(0, {.24f, -.05f, .28f}, 0, .8f, {.05f, 0, 0}, {.06f, 0, 0})}, {1.05f, {}}},
    // Toss: over the shoulder and out
    {{0, {}}, {.10f, hold(0, {.34f, .30f, -.14f}, 0, 1, {-.12f, .34f, 0}, {0, -.25f, 0})}, {.21f, hold(0, {.14f, .20f, .56f}, 0, 1, {.20f, -.30f, 0}, {0, .22f, 0}, {0, -.03f, .04f})}, {.34f, hold(0, {.08f, -.02f, .48f}, 0, .9f, {.22f, -.34f, 0}, {-.05f, .25f, 0}, {0, -.03f, .04f})}, {.62f, {}}},
    // Raise: straight up, for everybody to see
    {{0, {}}, {.12f, hold(0, {.20f, -.02f, .30f}, 0, 1, {.14f, 0, 0}, {.12f, 0, 0}, {0, -.06f, 0})}, {.30f, hold(0, {.16f, .74f, .14f}, 0, 1, {-.14f, 0, 0}, {-.30f, 0, 0}, {0, .015f, 0})}, {.62f, hold(0, {.16f, .74f, .14f}, 0, 1, {-.14f, 0, 0}, {-.26f, 0, 0}, {0, .015f, 0})}, {.90f, {}}},
    // Clasp: a hand on the heart
    {{0, {}}, {.15f, hold(0, kHeart, 0, 1, {.10f, 0, 0}, {.14f, 0, 0})}, {.46f, hold(0, kHeart, 0, 1, {-.08f, 0, 0}, {-.10f, 0, 0})}, {.75f, {}}},
    // Press: something is broken open between the hands and thrown down
    {{0, {}}, {.12f, hold(0, {.10f, .34f, .30f}, 0, 1, {-.14f, 0, 0}, {-.10f, 0, 0})}, {.24f, hold(0, {.12f, -.36f, .40f}, 0, 1, {.38f, 0, 0}, {-.10f, 0, 0}, {0, -.13f, .02f})}, {.40f, hold(0, {.14f, -.34f, .38f}, 0, .9f, {.34f, 0, 0}, {-.14f, 0, 0}, {0, -.11f, .02f})}, {.75f, {}}},
    // Point: the arm goes where `beside` says, see posed()
    {{0, {}}, {.16f, hold(0, {0, .22f, .60f}, 0, 1)}, {.75f, hold(0, {0, .22f, .60f}, 0, 1)}, {1.0f, {}}},
    // Cheer: the fist with whatever is in it goes up, twice
    {{0, {}}, {.13f, hold(1, {-.26f, -.02f, .22f}, 0, .9f, {.14f, 0, 0}, {.10f, 0, 0}, {0, -.07f, 0})}, {.28f, hold(1, {-.22f, .62f, .16f}, 0, 1, {-.16f, 0, -.05f}, {-.24f, 0, 0}, {0, .02f, 0})}, {.44f, hold(1, {-.24f, .42f, .22f}, 0, 1, {-.04f, 0, 0}, {-.10f, 0, 0}, {0, -.03f, 0})}, {.60f, hold(1, {-.22f, .64f, .16f}, 0, 1, {-.16f, 0, -.05f}, {-.24f, 0, 0}, {0, .02f, 0})}, {.82f, hold(1, {-.22f, .62f, .16f}, 0, 1, {-.14f, 0, -.05f}, {-.20f, 0, 0})}, {1.15f, {}}},
    // Nod: that one is done
    {{0, {}}, {.14f, stand({.02f, 0, 0}, {-.16f, 0, 0})}, {.30f, stand({.05f, 0, 0}, {.26f, 0, 0})}, {.55f, {}}},
    // Shake: it doesn't work
    {{0, {}}, {.10f, stand({.04f, 0, 0}, {.08f, .34f, 0})}, {.22f, stand({.04f, 0, 0}, {.08f, -.34f, 0})}, {.34f, stand({.03f, 0, 0}, {.06f, .22f, 0})}, {.50f, {}}},
    // Shiver: something harmful is shaken off
    {{0, {}}, {.06f, stand({.10f, .16f, 0}, {.05f, -.20f, 0}, {}, .2f, .2f)}, {.14f, stand({.10f, -.18f, 0}, {.05f, .24f, 0}, {}, .2f, .2f)}, {.22f, stand({.06f, .14f, 0}, {0, -.18f, 0}, {}, .1f, .1f)}, {.30f, stand({0, -.08f, 0}, {-.08f, .08f, 0})}, {.50f, {}}},
    // Ready: a deep breath, and down into the knees
    {{0, {}}, {.36f, stand({-.13f, 0, 0}, {-.14f, 0, 0}, {0, .012f, 0}, .16f, .16f)}, {.62f, stand({-.10f, 0, 0}, {-.10f, 0, 0}, {0, .010f, 0}, .10f, .10f)}, {.92f, stand({.17f, .06f, 0}, {-.10f, 0, 0}, {0, -.075f, .02f}, -.08f, -.08f)}, {1.30f, stand({.16f, .05f, 0}, {-.10f, 0, 0}, {0, -.07f, .02f}, -.06f, -.06f)}, {1.65f, {}}},
    // Neck: to one side, to the other, and a hand on the nape
    {{0, {}}, {.35f, stand({.03f, 0, 0}, {.05f, .12f, .34f})}, {.60f, stand({.03f, 0, 0}, {.05f, .12f, .36f})}, {1.0f, stand({.03f, 0, 0}, {.10f, -.12f, -.32f})}, {1.25f, stand({.03f, 0, 0}, {.10f, -.12f, -.34f})}, {1.65f, {}}},
    // Look: over one shoulder, and then the other
    {{0, {}}, {.32f, stand({0, .20f, 0}, {.02f, .72f, 0})}, {.95f, stand({0, .20f, 0}, {-.04f, .80f, 0})}, {1.45f, stand({0, -.18f, 0}, {.02f, -.66f, 0})}, {2.0f, stand({0, -.18f, 0}, {.03f, -.74f, 0})}, {2.4f, {}}},
    // Shoulders: rolled back, one and then the other
    {{0, {}}, {.30f, stand({.06f, -.08f, .02f}, {.05f, .06f, 0}, {}, .30f, 0)}, {.62f, stand({-.06f, .10f, 0}, {-.05f, -.06f, 0}, {}, -.10f, .10f)}, {.95f, stand({.04f, .08f, -.02f}, {.05f, -.06f, 0}, {}, 0, .30f)}, {1.30f, stand({-.08f, 0, 0}, {-.08f, 0, 0}, {}, -.08f, -.08f)}, {1.70f, {}}},
    // Brow: the back of the hand wipes it
    {{0, {}}, {.34f, hold(0, kBrow, 1, 1, {.04f, 0, 0}, {.16f, .08f, .06f})}, {.80f, hold(0, kBrow + glm::vec3(-.13f, .01f, 0), 1, 1, {.04f, 0, 0}, {.14f, -.10f, .02f})}, {1.05f, hold(0, {.34f, -.16f, .26f}, 0, .8f, {.02f, 0, 0}, {.04f, 0, 0})}, {1.35f, {}}},
    // Weight: from one leg to the other, and a deep breath
    {{0, {}}, {.45f, stand({0, 0, -.05f}, {.03f, .10f, .04f}, {.055f, -.018f, 0})}, {1.5f, stand({-.03f, 0, -.05f}, {-.03f, .14f, .04f}, {.055f, -.018f, 0}, .06f, .06f)}, {2.2f, stand({0, 0, .04f}, {.02f, -.10f, -.03f}, {-.045f, -.014f, 0})}, {3.0f, {}}},
  };
  return all[size_t(g)];
}
Pose mixed(const Pose& a, const Pose& b, float k) {
  Pose p;
  p.spine = glm::mix(a.spine, b.spine, k), p.head = glm::mix(a.head, b.head, k), p.shift = glm::mix(a.shift, b.shift, k);
  for (int i = 0; i < 2; ++i) {
    // A hand that is let go or taken up doesn't change its place meanwhile.
    p.grip[i] = glm::mix(a.grip[i], b.grip[i], k), p.shrug[i] = glm::mix(a.shrug[i], b.shrug[i], k);
    p.to[i] = a.grip[i] <= 0 ? b.to[i] : b.grip[i] <= 0 ? a.to[i] : a.to[i], p.from[i] = a.grip[i] <= 0 ? b.from[i] : a.from[i];
  }
  return p;
}
}

Rig Rig::of(const std::vector<Renderer::NodeInfo>& nodes) {
  Rig r;
  std::vector<std::string> names;
  for (const auto& n : nodes) {
    std::string s;
    for (const char c : n.name) s += c == '.' ? '_' : char(std::tolower(static_cast<unsigned char>(c)));
    names.push_back(s);
  }
  const auto find = [&](std::initializer_list<const char*> each) {
    for (const char* name : each) for (size_t i = 0; i < names.size(); ++i) if (names[i] == name) return int(i);
    return -1;
  };
  const auto under = [&](int node, int above) { for (; node >= 0; node = nodes[size_t(node)].parent) if (node == above) return true; return false; };
  r.hips = find({"pelvis", "hips"});
  r.head = find({"head"});
  r.neck = find({"neck", "neck_01", "neck1"});
  for (const char* s : {"waist", "spine", "chest", "spine_01", "spine_02", "spine_03", "spine1", "spine2"}) if (const int n = find({s}); n >= 0 && under(n, r.hips) && under(r.head, n)) r.spine.push_back(n);
  std::sort(r.spine.begin(), r.spine.end());         // parents come first
  for (int side = 0; side < 2; ++side) {
    const std::string s = side ? "_r" : "_l";
    const auto one = [&](std::initializer_list<const char*> each) { for (const char* n : each) if (const int i = find({(n + s).c_str()}); i >= 0) return i; return -1; };
    r.clavicle[side] = one({"clavicle", "clav"}), r.upper[side] = one({"upperarm", "uparm"}), r.lower[side] = one({"lowerarm", "forearm", "foarm"}), r.hand[side] = one({"hand"});
    if (const Leg leg{one({"thigh"}), one({"calf", "shin"}), one({"foot"}), {}, side}; leg.upper >= 0 && leg.lower >= 0 && leg.end >= 0) r.legs.push_back(leg);
    for (int n = 1; n <= 4; ++n) {                   // somebody with eight of them
      const std::string k = s + std::to_string(n);
      if (const Leg leg{find({("femur" + k).c_str()}), find({("shin" + k).c_str()}), find({("needle" + k).c_str()}), {}, (n + side) % 2}; leg.upper >= 0 && leg.lower >= 0 && leg.end >= 0) r.legs.push_back(leg);
    }
  }
  for (Leg& l : r.legs) l.at = nodes[size_t(l.end)].at;
  if (r.head < 0 || r.hips < 0) return r;
  r.tall = nodes[size_t(r.head)].at.y;
  const glm::vec3 middle = nodes[size_t(r.hips)].at;
  for (size_t i = 0; i < nodes.size(); ++i) {
    const std::string& n = names[i];
    const auto is = [&](std::initializer_list<const char*> each) { for (const char* w : each) if (n.starts_with(w)) return true; return false; };
    if (!under(int(i), r.hips) && !is({"spool"})) continue;
    Loose l{int(i), {}, .5f, 7};
    if (is({"coat", "skirt"})) {
      const glm::vec2 out(nodes[i].at.x - middle.x, nodes[i].at.z - middle.z);
      l.out = safeDir(out, {0, -1}), l.most = .36f, l.swings = 7.5f, r.coated = true;
    } else if (is({"ponytail", "plait"})) l.most = .55f, l.swings = 8.5f;
    else if (is({"tail_"})) l.most = .60f, l.swings = 7;
    else if (is({"tail"}) && n != "tail") l.most = .30f, l.swings = 6;
    else if (is({"mane"})) l.most = .16f, l.swings = 12;
    else if (is({"backpack", "reliquary", "scabbard", "metro"}) && !is({"metronome"})) l.most = .14f, l.swings = 13;
    else if (is({"ear_l", "ear_r"}) && !is({"ear_in"})) l.most = .25f, l.swings = 14;
    else continue;
    r.loose.push_back(l);
  }
  return r;
}

void Rig::measure(const Renderer& r, ModelId model, int idle) {
  Instance i;
  i.model = model;
  glm::mat4 a, b;
  if (i.clipA = idle; idle >= 0) for (Leg& l : legs) if (r.nodeTransform(i, l.end, a)) l.at = glm::vec3(a[3]);
  if (!person() || !apart.empty()) return;
  for (size_t c = 0; c < r.info(model).clips.size(); ++c) {
    i.clipA = int(c);
    apart.push_back(r.nodeTransform(i, hand[0], a) && r.nodeTransform(i, hand[1], b) ? glm::distance(glm::vec3(a[3]), glm::vec3(b[3])) : 1.f);
  }
}

float Manner::length(Gesture g) { const auto& k = keysOf(g); return k.empty() ? 0.f : k.back().t; }
Manner::Pose Manner::posed(Gesture g, float t, float beside) {
  const auto& keys = keysOf(g);
  if (keys.empty() || t <= 0 || t >= keys.back().t) return {};
  size_t i = 1;
  while (i + 1 < keys.size() && keys[i].t < t) ++i;
  const float k = smoothly((t - keys[i - 1].t) / (keys[i].t - keys[i - 1].t));
  Pose p = mixed(keys[i - 1].pose, keys[i].pose, k);
  if (keys[i - 1].pose.grip[0] > 0 && keys[i].pose.grip[0] > 0) {
    // From one place to the next. Beside the head and beside the chest are nearly the same on somebody who holds the head up, but for its height.
    const auto place = [](const Pose& q, int from) { return q.to[0] + (q.from[0] == from ? glm::vec3(0) : glm::vec3(0, q.from[0] ? .40f : -.40f, q.from[0] ? .04f : -.04f)); };
    p.from[0] = keys[i].pose.from[0], p.to[0] = glm::mix(place(keys[i - 1].pose, p.from[0]), keys[i].pose.to[0], k);
  }
  if (keys[i - 1].pose.grip[1] > 0 && keys[i].pose.grip[1] > 0) p.to[1] = glm::mix(keys[i - 1].pose.to[1], keys[i].pose.to[1], k);
  if (g == Gesture::Point) {
    const float a = std::clamp(beside, -1.5f, 1.9f);
    p.to[0] = {.18f + .50f * std::sin(a), .24f, .50f * std::cos(a)};
    p.spine.y += .25f * p.grip[0] * a, p.head.y += .45f * p.grip[0] * std::clamp(a, -1.f, 1.f);
  }
  return p;
}

void Manner::reset(const Rig* rig, uint32_t who) {
  *this = {};
  rig_ = rig && rig->head >= 0 && rig->hips >= 0 ? rig : nullptr;
  random_ = Random(who * 0x9e3779b1u + 77);
  for (int i = 0; i < 4; ++i) random_.unit();
  bored_ = random_.range(2.5f, 7);
  time_ = random_.range(0, 20);
  if (rig_) feet_.resize(rig_->legs.size()), loose_.resize(rig_->loose.size());
}
void Manner::blow(glm::vec2 way, float strength) {
  const glm::vec2 m(way.x * std::cos(facing_) - way.y * std::sin(facing_), way.x * std::sin(facing_) + way.y * std::cos(facing_));
  body_.speed += m * (1.6f + 3.6f * strength), head_.speed -= m * (2.2f + 4.2f * strength);      // the head stays behind first
  for (Swing& s : loose_) s.speed += m * (1.5f + 4 * strength);
  kneesSpeed_ -= .25f + .7f * strength;
  if (strength > .2f) letGo_ = 0;
}
void Manner::recoil(glm::vec2 way, float strength) {
  const glm::vec2 m(way.x * std::cos(facing_) - way.y * std::sin(facing_), way.x * std::sin(facing_) + way.y * std::cos(facing_));
  body_.speed -= m * (1.4f * strength), head_.speed += m * (.9f * strength);
  for (Swing& s : loose_) s.speed -= m * (1.2f * strength);
}
void Manner::land(float strength) { kneesSpeed_ -= 1.1f + 1.3f * strength, body_.speed.y += .9f * strength; }
void Manner::begin(Gesture g, float beside) {
  if (!rig_ || !rig_->person()) return;
  gesture_ = last_ = g, gestureTime_ = 0, beside_ = beside, letGo_ = 1, bored_ = std::max(bored_, 4.f);
}

void Manner::update(const Now& n, float dt) {
  if (!rig_ || dt <= 0) return;
  dt = std::min(dt, .05f);
  const float large = rig_->tall / kPerson;
  time_ += dt, stepped_ = false, scale_ = std::max(.01f, n.scale);
  if (gesture_ == Gesture::None) lefty_ = n.lefty;
  if (fresh_) fresh_ = false, facing_ = n.facing, vel_ = n.vel;
  const float turn = wrapAngle(n.facing - facing_);
  facing_ = n.facing;
  turning_ += (turn / dt - turning_) * damp(20, dt);
  const float s = std::sin(facing_), c = std::cos(facing_);
  const auto inside = [&](glm::vec2 w) { return glm::vec2(w.x * c - w.y * s, w.x * s + w.y * c); };
  const glm::vec2 speed = inside(n.vel);
  glm::vec2 push = inside(n.vel - vel_);            // thrown about: what doesn't sit tight stays behind
  if (const float l = glm::length(push); l > 8) push *= 8 / l;
  body_.speed -= push * .42f, head_.speed += push * .34f;
  for (Swing& w : loose_) w.speed -= push * .68f;
  vel_ = n.vel, at_ = n.pos;

  down_ = n.down;
  hurt_ += ((n.down ? 0.f : smoothly((.40f - n.health) / .28f)) - hurt_) * damp(3, dt);
  stunned_ = approach(stunned_, n.down ? 0.f : n.stunned, dt / .14f), blinded_ = approach(blinded_, n.down ? 0.f : n.blinded, dt / .12f);
  cold_ = approach(cold_, n.down ? 0.f : n.cold, dt / .25f), held_ = approach(held_, n.down ? 0.f : n.held, dt / .12f), winded_ += ((n.down ? 0.f : n.winded) - winded_) * damp(n.winded > winded_ ? 6.f : .55f, dt);
  breath_ += dt * (1.7f + 2.6f * std::max(hurt_, winded_));
  stands_ = n.still ? stands_ + dt : 0;

  // Springs. A few small steps, so that a slow machine sees the same.
  const int steps = std::max(1, int(std::ceil(dt / .009f)));
  const float h = dt / float(steps);
  for (int k = 0; k < steps; ++k) {
    const auto spring = [&](Swing& w, glm::vec2 to, float swings, float eases) { w.speed += ((to - w.lean) * swings * swings - w.speed * (2 * eases * swings)) * h, w.lean += w.speed * h; };
    spring(body_, speed * .006f, 15, .42f), spring(head_, {}, 13, .45f);
    kneesSpeed_ += (-knees_ * 210 - kneesSpeed_ * 19) * h, knees_ += kneesSpeed_ * h;
    for (size_t i = 0; i < loose_.size(); ++i) {
      const Rig::Loose& l = rig_->loose[i];
      // It lags behind, streams back while its owner runs, and is flung out by a turn.
      const float air = .5f + .5f * std::sin(time_ * (1.1f + .13f * float(i % 5)) + float(i) * 1.9f);
      glm::vec2 to = speed * -.020f + glm::vec2(.012f, .02f) * air;
      const glm::vec2 out = l.out != glm::vec2(0) ? l.out : glm::vec2(0, -1);
      to += out * std::min(.35f, turning_ * turning_ * .0035f) + glm::vec2(-out.y, out.x) * std::clamp(turning_ * .018f, -.25f, .25f);
      spring(loose_[i], to, l.swings, .22f);
      if (const float far = glm::length(loose_[i].lean); far > l.most) loose_[i].lean *= l.most / far;
      if (l.out != glm::vec2(0)) if (const float in = glm::dot(loose_[i].lean, l.out); in < -.05f) loose_[i].lean -= l.out * (in + .05f), loose_[i].speed -= l.out * std::min(0.f, glm::dot(loose_[i].speed, l.out));     // not into the legs
    }
  }
  body_.lean = glm::clamp(body_.lean, glm::vec2(-.34f), glm::vec2(.34f)), head_.lean = glm::clamp(head_.lean, glm::vec2(-.42f), glm::vec2(.42f)), knees_ = std::clamp(knees_, -.17f, .05f);

  // Who it looks at. What is behind its back it doesn't notice.
  float beside = 0, sees = 0;
  if (n.looksAt && !n.down) {
    beside = wrapAngle(angleOf(*n.looksAt - n.pos) - n.chest);
    sees = 1 - smoothly((std::abs(beside) - 1.5f) / .5f);
  }
  looks_ += (sees * (1 - stunned_) * (1 - blinded_) - looks_) * damp(5, dt);
  if (sees > 0) look_ += (std::clamp(beside, -1.05f, 1.05f) - look_) * damp(9, dt);

  // Gestures. Whatever the hands are needed for comes first.
  const bool bored = gesture_ >= Gesture::Neck;
  letGo_ = approach(letGo_, n.down || n.stunned > 0 || !n.free || (bored && !n.still) ? 0.f : 1.f, dt / (letGo_ > 0 && n.free ? .16f : .09f));
  if (gesture_ != Gesture::None) {
    gestureTime_ += dt;
    if (gestureTime_ >= length(gesture_) || letGo_ <= 0) gesture_ = Gesture::None;
  } else letGo_ = 1;
  if (!n.still || !n.free || n.stunned > 0 || n.down) bored_ = std::max(bored_, random_.range(2.2f, 4));
  else if (n.idles > 0 && gesture_ == Gesture::None && (bored_ -= dt * n.idles) <= 0) {
    const Gesture some[] = {Gesture::Neck, Gesture::Look, Gesture::Shoulders, Gesture::Brow, Gesture::Weight, Gesture::Weight};
    Gesture g = last_;
    for (int tries = 0; tries < 8 && (g == last_ || (g == Gesture::Brow && n.joined)); ++tries) g = some[std::min(size_t(random_.unit() * float(std::size(some))), std::size(some) - 1)];
    begin(g);
    bored_ = length(g) + random_.range(3.5f, 9);
  }
  side_ = approach(side_, hurt_ > .55f && !n.joined && n.free && gesture_ == Gesture::None && stunned_ <= 0 && blinded_ <= 0 && glm::length(n.vel) < 6.5f ? 1.f : 0.f, dt / (n.free ? .3f : .1f));

  // Feet. They stay where they are while the body turns above them, until they have to step.
  const bool plants = n.still && !n.down && !rig_->legs.empty() && stands_ > .16f;
  const auto wanted = [&](const Rig::Leg& l) { return n.pos + glm::vec2(l.at.x * c + l.at.z * s, -l.at.x * s + l.at.z * c) * scale_; };
  if (plants && planted_ <= 0) for (size_t i = 0; i < feet_.size(); ++i) feet_[i] = {wanted(rig_->legs[i]), {}, facing_, 0, 1, 0};
  planted_ = approach(planted_, plants ? 1.f : 0.f, dt / (plants ? .12f : .09f));
  if (plants) {
    bool busy = false, both = false;
    for (const Foot& f : feet_) busy |= f.t < 1;
    for (int kind = 0; kind < 2 && !busy; ++kind) {
      const int which = (next_ + kind) % 2;
      bool must = false;
      for (size_t i = 0; i < feet_.size(); ++i) if (rig_->legs[i].turn == which) {
        const float off = std::abs(wrapAngle(facing_ - feet_[i].facing));
        must |= off > kTurned || glm::distance(wanted(rig_->legs[i]), feet_[i].at) > kFar * large * scale_, both |= off > kSpun;
      }
      if (!must) continue;
      for (size_t i = 0; i < feet_.size(); ++i) if (rig_->legs[i].turn == which) feet_[i].from = feet_[i].at, feet_[i].turned = feet_[i].facing, feet_[i].t = 0;
      next_ = 1 - which;
      if (!both) break;
    }
    for (size_t i = 0; i < feet_.size(); ++i) {
      Foot& f = feet_[i];
      if (f.t >= 1) { f.lift = 0; continue; }
      f.t = std::min(1.f, f.t + dt / kStep);
      const float k = smoothly(f.t);
      f.at = glm::mix(f.from, wanted(rig_->legs[i]), k), f.facing = lerpAngle(f.turned, facing_, k), f.lift = kLift * large * 4 * f.t * (1 - f.t);
      if (f.t >= 1) stepped_ = true;
    }
  }
}

void Manner::apply(Instance& in) const {
  if (!rig_ || down_) {
    if (rig_) for (size_t i = 0; i < loose_.size(); ++i) if (glm::length(loose_[i].lean) > .01f) in.bends.push_back({rig_->loose[i].node, turnBy(hanging(loose_[i].lean))});
    return;
  }
  const Rig& r = *rig_;
  const float large = r.tall / kPerson, tired = std::max(hurt_, winded_);
  Pose p = posed(gesture_, gestureTime_, beside_);
  const float shown = smoothly(letGo_);
  p.spine *= shown, p.head *= shown, p.shift *= shown;
  for (int i = 0; i < 2; ++i) p.grip[i] *= shown, p.shrug[i] *= shown;

  // Breath: the chest rises, the shoulders with it, and the harder it is the more of it one sees.
  const float air = std::sin(breath_), deep = .014f + .050f * tired;
  p.spine.x -= air * deep * .8f, p.shrug[0] += air * deep, p.shrug[1] += air * deep, p.head.x += air * deep * .5f;
  p.shift.y -= (.004f + .010f * tired) * (.5f - .5f * air);
  p.spine.x += .15f * hurt_ + .05f * winded_, p.spine.z += .05f * hurt_, p.head.x += .06f * hurt_, p.shift.y -= .025f * hurt_;
  p.head.y += look_ * looks_ * .75f, p.spine.y += look_ * looks_ * .10f;

  // Reeling: the head goes round and the knees are soft.
  const float round = time_ * 5.2f;
  p.head += glm::vec3(.30f + .20f * std::sin(round), .16f * std::sin(round * .5f), .30f * std::cos(round)) * stunned_;
  p.spine += glm::vec3(.12f + .07f * std::sin(round - .9f), 0, .10f * std::cos(round - .9f)) * stunned_;
  p.shift += glm::vec3(.03f * std::cos(round - 1.4f), -.055f - .015f * std::sin(round), 0) * stunned_;
  // Dazzled: turned away, an arm before the eyes.
  p.spine += glm::vec3(.14f, -.22f, 0) * blinded_, p.head += glm::vec3(.30f, -.30f, 0) * blinded_, p.shift.y -= .03f * blinded_;
  // Cold and heavy: hunched, and it trembles.
  p.spine += glm::vec3(.10f, .018f * std::sin(time_ * 47), 0) * cold_, p.head += glm::vec3(.10f, .03f * std::sin(time_ * 53 + 1), 0) * cold_, p.shift.y -= .03f * cold_;
  for (float& u : p.shrug) u += .10f * cold_;
  // Held by the feet: it pulls.
  const float pull = std::sin(time_ * 9.5f);
  p.spine += glm::vec3(.12f + .06f * std::sin(time_ * 19), .24f * pull, .05f * pull) * held_, p.head += glm::vec3(.12f, -.14f * pull, 0) * held_, p.shift += glm::vec3(.025f * pull, -.05f, 0) * held_;

  const glm::vec2 lean = body_.lean, nod = head_.lean;
  p.shift.y += knees_;
  if (r.coated && p.shift.y < 0) p.shift.y *= .65f;                                                   // or the knees come out through it
  in.hips = r.hips, in.shift = p.shift * large;
  const auto bend = [&](int node, const glm::quat& q) { if (node >= 0 && std::abs(q.w) < .99999f) in.bends.push_back({node, q}); };
  if (!r.spine.empty()) {
    const float share = 1 / float(r.spine.size());
    for (const int n : r.spine) bend(n, turned(p.spine * share) * turnBy(upright(lean * share)));
  }
  const glm::quat head = turned(p.head) * turnBy(upright(nod - lean * .5f));                           // the head tries to stay level
  if (r.neck >= 0 && r.head >= 0) { const glm::quat half = glm::slerp(glm::quat(1, 0, 0, 0), head, .45f); bend(r.neck, half), bend(r.head, head * glm::inverse(half)); }
  else bend(r.head, head);
  for (int side = 0; side < 2; ++side) if (std::abs(p.shrug[side]) > .002f) bend(r.clavicle[side], glm::angleAxis(p.shrug[side] * (side ? -1.f : 1.f), glm::vec3(0, 0, 1)));
  for (size_t i = 0; i < loose_.size(); ++i) {
    const Rig::Loose& l = r.loose[i];
    const glm::vec2 lies = loose_[i].lean + glm::vec2(l.out.x * .4f, std::max(0.f, l.out.y)) * std::min(.45f, std::max(0.f, -p.shift.y) * 5);      // a coat lies on the knees
    if (glm::length(lies) > .004f) bend(l.node, turnBy(hanging(lies)));
  }

  if (r.person()) {
    const auto grasp = [&](int side, glm::vec3 to, int from, float weight, glm::vec3 elbow) {
      if (weight <= .01f) return;
      if (lefty_ && side == 0) side = 1, to.x = -to.x, elbow.x = -elbow.x;
      Reach a;
      a.upper = r.upper[side], a.lower = r.lower[side], a.end = r.hand[side];
      a.from = from ? r.head : r.spine.back(), a.to = to * large, a.weight = smoothly(weight), a.elbow = elbow;
      if (side == 1 && r.upright) a.keep = .8f;
      in.reaches.push_back(a);
    };
    const glm::vec3 out(.75f, -.75f, -.1f);
    if (blinded_ > 0) grasp(0, kEyes, 1, blinded_, {.8f, -.1f, .5f});
    else if (p.grip[0] > 0) grasp(0, p.to[0], p.from[0], p.grip[0], out);
    else if (side_ > 0) grasp(0, kSide + glm::vec3(0, .006f * air, 0), 0, side_ * .95f, {.9f, -.25f, -.45f});
    if (p.grip[1] > 0) grasp(1, p.to[1], p.from[1], p.grip[1], {-out.x, out.y, out.z});
  }
  if (planted_ > 0 || glm::length(p.shift) > .004f) for (size_t i = 0; i < feet_.size(); ++i) {
    const Rig::Leg& l = r.legs[i];
    const Foot& f = feet_[i];
    // Where the foot is, seen from the model as it stands now.
    const float s = std::sin(facing_), c = std::cos(facing_), a = wrapAngle(f.facing - facing_);
    const glm::vec2 now = at_ / scale_ + glm::vec2(l.at.x * c + l.at.z * s, -l.at.x * s + l.at.z * c), off = f.at / scale_ - now;
    Reach step;
    step.upper = l.upper, step.lower = l.lower, step.end = l.end;
    const float there = smoothly(planted_);
    if (there > 0) step.to = glm::vec3(off.x * c - off.y * s, f.lift, off.x * s + off.y * c) * there, step.turn = a * there;
    if (const float far = glm::length(step.to); far > .55f * large) step.to *= .55f * large / far;
    in.reaches.push_back(step);
  }
}
}
