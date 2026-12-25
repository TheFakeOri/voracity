#include "effects.h"
#include <cctype>
namespace vor {
namespace {
constexpr size_t kMaxSparks = 2200, kMaxGlows = 10, kMaxMarks = 48, kMaxSlashes = 12, kMaxRibbons = 40, kMaxRibbonPoints = 22, kEmbers = 46;
constexpr float kSlashSweep = 0.085f, kChest = 1.0f;
glm::vec3 unitColor(glm::vec3 c) { float m = std::max(c.x, std::max(c.y, c.z)); return m > 1e-4f ? c / m : glm::vec3(1); }
glm::vec3 whiter(glm::vec3 c, float k) { return glm::mix(c, glm::vec3(1), k); }
}

FxStyle styleFor(const std::string& fx, EffectKind kind, glm::vec3 characterColor) {
  std::string id = "_" + fx;      // words are matched at their start, so "slice" is not "ice"
  for (char& c : id) c = std::isalnum(static_cast<unsigned char>(c)) ? char(std::tolower(static_cast<unsigned char>(c))) : '_';
  auto has = [&](std::initializer_list<const char*> words) {
    for (const char* w : words) if (id.find(std::string("_") + w) != std::string::npos) return true;
    return false;
  };
  FxStyle s;
  // Character colours are picked on screen (sRGB); additive light needs a deeper base or it burns out to cream.
  s.color = unitColor(glm::pow(glm::max(characterColor, glm::vec3(0)), glm::vec3(2.f)));
  switch (kind) {
    case EffectKind::MeleeCone: s.lift = -6; break;
    case EffectKind::Projectile: s.lift = 0; s.weight = .9f; break;
    case EffectKind::Dash: s.weight = .8f; break;
    case EffectKind::AreaBurst: s.lift = -4; s.weight = 1.25f; break;
  }
  if (has({"marrow", "bone"})) { s.color = glm::mix(s.color, glm::vec3(1.f, .74f, .42f), .55f); s.weight = 1.15f; }
  else if (has({"hollow", "star"})) { s.color = glm::mix(s.color, glm::vec3(.72f, .24f, 1.f), .5f); s.lift = 1.5f; }
  else if (has({"fire", "flame", "ember", "burn", "lava"})) { s.color = {1.f, .36f, .07f}; s.lift = 4; }
  else if (has({"frost", "ice", "snow", "chill"})) s.color = {.35f, .78f, 1.f};
  else if (has({"storm", "lightning", "thunder", "volt"})) s.color = {.45f, .6f, 1.f};
  else if (has({"shadow", "void", "dark", "hex", "curse"})) { s.color = {.58f, .2f, 1.f}; s.lift = 2; }
  else if (has({"blood", "crimson"})) s.color = {1.f, .08f, .1f};
  else if (has({"holy", "sun", "light", "gold"})) { s.color = {1.f, .78f, .3f}; s.lift = 2; }
  else if (has({"poison", "venom", "acid"})) s.color = {.35f, 1.f, .2f};
  else if (has({"sand", "stone", "earth", "quake"})) s.color = {1.f, .46f, .16f};
  if (has({"heavy", "hammer", "slam", "quake", "smash", "nova", "crush", "hollow"})) s.weight = 1.5f;
  else if (has({"quick", "stab", "dagger", "jab", "dart"})) s.weight = .75f;
  s.core = whiter(s.color, .45f);
  return s;
}

void Effects::reset(const ArenaDef& arena) {
  sparks_.clear(); glows_.clear(); marks_.clear(); slashes_.clear(); ribbons_.clear(); shots_.clear();
  half_ = arena.half; lights_ = arena.lights; flameDebt_.assign(lights_.size(), 0.f);
  if (embers_.empty())
    for (size_t i = 0; i < kEmbers; ++i)
      embers_.push_back({{rng_.range(-half_.x, half_.x), rng_.range(.2f, 4.5f), rng_.range(-half_.y, half_.y)},
                         {rng_.range(-.12f, .3f), rng_.range(.12f, .4f), rng_.range(-.15f, .15f)}, rng_.range(0, 20)});
}
void Effects::spark(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float s0, float s1, float life, float lift, float drag, float stretch) {
  if (sparks_.size() < kMaxSparks) sparks_.push_back({pos, vel, color, s0, s1, life, lift, drag, stretch});
}
void Effects::glow(glm::vec3 pos, glm::vec3 color, float radius, float life) {
  if (glows_.size() < kMaxGlows) { glows_.push_back({pos, color, radius, life}); return; }
  auto oldest = std::max_element(glows_.begin(), glows_.end(), [](const Glow& a, const Glow& b) { return a.age / a.life < b.age / b.life; });
  *oldest = {pos, color, radius, life};
}
void Effects::mark(DecalShape shape, glm::vec2 pos, float angle, glm::vec2 from, glm::vec2 to, glm::vec4 color, float life) {
  if (marks_.size() < kMaxMarks) marks_.push_back({shape, pos, angle, from, to, color, life});
}

void Effects::slash(int fighter, glm::vec2 pos, glm::vec2 dir, float range, float halfAngle, const FxStyle& s) {
  side_ = -side_;
  if (slashes_.size() < kMaxSlashes) slashes_.push_back({fighter, pos, angleOf(dir), range, std::max(halfAngle, .2f), side_, s, .24f + .05f * s.weight});
  float base = angleOf(dir);
  for (int i = 0; i < int(14 * s.weight); ++i) {
    float a = base + rng_.range(-halfAngle, halfAngle);
    glm::vec2 out = dirOf(a), along = dirOf(a + side_ * kPi / 2);
    glm::vec2 v = out * rng_.range(1.f, 3.5f) + along * rng_.range(2.f, 6.f);
    spark(ground(pos + out * range * rng_.range(.65f, 1.f), kChest + rng_.range(-.25f, .3f)), ground(v, rng_.range(0.f, 2.f)),
          s.color * 3.f, .07f, .01f, rng_.range(.15f, .35f), s.lift, 4, .05f);
  }
  glow(ground(pos + dir * range * .6f, 1.3f), s.color * 5.f * s.weight, range * 1.8f, .16f);
}
void Effects::muzzle(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 16; ++i) {
    glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-.6f, .6f)) * rng_.range(2.f, 8.f);
    spark(ground(pos, kChest), ground(v, rng_.range(-.5f, 1.5f)), s.color * 3.f, .1f, .01f, rng_.range(.12f, .3f), 0, 5, .05f);
  }
  spark(ground(pos, kChest), {}, s.core * 3.f, .8f, .2f, .09f);
  mark(DecalShape::Ring, pos, 0, {.2f, .1f}, {.9f, .03f}, glm::vec4(s.color * 1.2f, .55f), .22f);
  glow(ground(pos, 1.2f), s.color * 7.f, 4, .14f);
}
void Effects::wallHit(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 26; ++i) {
    glm::vec2 v = -dir * rng_.range(.5f, 5.f) + glm::vec2(-dir.y, dir.x) * rng_.range(-4.5f, 4.5f);
    bool ember = i % 2 == 0;
    spark(ground(pos - dir * .1f, kChest + rng_.range(-.1f, .1f)), ground(v, rng_.range(0.f, 5.f)), ember ? s.color * 3.f : glm::vec3(.5f, .42f, .34f),
          ember ? .08f : .22f, ember ? .01f : .45f, rng_.range(.2f, .5f), ember ? -14.f : -1.f, 3, ember ? .05f : 0.f);
  }
  spark(ground(pos, kChest), {}, s.core * 3.f, 1.0f, .3f, .1f);
  mark(DecalShape::Ring, pos, 0, {.15f, .12f}, {1.1f, .02f}, glm::vec4(s.color, .5f), .3f);
  glow(ground(pos - dir * .3f, 1.1f), s.color * 7.f, 4, .2f);
}
void Effects::burst(glm::vec2 pos, float radius, const FxStyle& s) {
  mark(DecalShape::Ring, pos, 0, {radius * .25f, radius * .22f}, {radius, .05f}, glm::vec4(s.color * 2.2f, .95f), .36f);
  mark(DecalShape::Ring, pos, 0, {radius * .1f, radius * .1f}, {radius * .75f, .03f}, glm::vec4(s.core * 1.5f, .6f), .26f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(s.color * 1.1f, .55f), .5f);
  int n = std::min(70, int(26 * radius * s.weight));
  for (int i = 0; i < n; ++i) {
    glm::vec2 d = dirOf(float(i) / float(n) * 2 * kPi + rng_.range(-.1f, .1f));
    float v = radius * rng_.range(2.2f, 4.6f);
    spark(ground(pos + d * radius * .2f, rng_.range(.15f, .6f)), ground(d * v, rng_.range(.5f, 4.5f)), s.color * 3.2f, .13f, .01f,
          rng_.range(.25f, .55f), s.lift - 3, 4, .06f);
  }
  for (int i = 0; i < 14; ++i) {
    glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * radius * rng_.range(.1f, .8f), .1f), ground(d * .4f, rng_.range(2.f, 5.f)), s.color * 1.2f, .22f, .02f, rng_.range(.25f, .5f), 0, 2, .08f);
  }
  spark(ground(pos, .7f), {}, s.core * 1.1f, radius * .7f, radius * .3f, .1f);
  glow(ground(pos, 1.6f), s.color * 8.f * s.weight, radius * 2.8f, .3f);
}
void Effects::hit(glm::vec2 pos, glm::vec2 dir, const FxStyle& s, float strength) {
  int n = 12 + int(26 * strength);
  for (int i = 0; i < n; ++i) {
    glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-.9f, .9f)) * rng_.range(2.f, 7.f + 7.f * strength);
    spark(ground(pos, kChest + rng_.range(-.2f, .3f)), ground(v, rng_.range(-.5f, 4.f)), (i % 3 ? s.color : s.core) * 3.6f, .1f, .01f, rng_.range(.15f, .4f), -12, 4, .06f);
  }
  spark(ground(pos, 1.1f), {}, s.core * 2.2f, .55f + .7f * strength, .15f, .08f);
  // A bright cross-streak reads as the point of contact.
  glm::vec2 side(-dir.y, dir.x);
  for (float k : {-1.f, 1.f}) spark(ground(pos, 1.1f), ground(side * k * 9.f, 0), s.core * 4.f, .16f, .02f, .12f, 0, 6, .12f);
  glow(ground(pos, 1.4f), s.color * (6.f + 9.f * strength), 3.5f + 2 * strength, .18f);
}
void Effects::dashStart(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 16; ++i) {
    glm::vec2 v = -dir * rng_.range(.5f, 3.5f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.3f, 1.8f);
    spark(ground(pos, .12f), ground(v, rng_.range(.2f, 1.1f)), glm::vec3(.036f, .032f, .027f), .22f, .6f, rng_.range(.3f, .55f), 0, 4);
  }
  mark(DecalShape::Ring, pos, 0, {.3f, .1f}, {1.15f, .02f}, glm::vec4(s.color, .5f), .28f);
  glow(ground(pos, .8f), s.color * 4.f, 3, .15f);
}
void Effects::dashEnd(glm::vec2 pos, glm::vec2 dir) {
  for (int i = 0; i < 9; ++i) {
    glm::vec2 v = dir * rng_.range(.5f, 3.f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.2f, 1.4f);
    spark(ground(pos, .1f), ground(v, rng_.range(.2f, .8f)), glm::vec3(.034f, .03f, .025f), .2f, .5f, rng_.range(.25f, .45f), 0, 4);
  }
}
void Effects::death(glm::vec2 pos, const FxStyle& s) {
  for (int i = 0; i < 90; ++i) {
    glm::vec3 d = rng_.inSphere();
    d.y = std::abs(d.y);
    spark(ground(pos, .9f) + d * .3f, d * rng_.range(3.f, 9.f) + glm::vec3(0, 1.5f, 0), (i % 4 ? s.color : s.core) * 3.f, .15f, .01f, rng_.range(.35f, .95f), -7, 2.5f, .05f);
  }
  for (int i = 0; i < 26; ++i)
    spark(ground(pos + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(0, .5f), rng_.range(.1f, 1.2f)), {rng_.range(-.3f, .3f), rng_.range(.8f, 2.6f), rng_.range(-.3f, .3f)},
          s.color * 1.3f, .2f, .03f, rng_.range(.7f, 1.5f), .5f, 1);
  mark(DecalShape::Ring, pos, 0, {.3f, .3f}, {3.f, .04f}, glm::vec4(s.color * 2.f, .9f), .5f);
  spark(ground(pos, 1), {}, s.core * 2.f, 1.7f, .5f, .13f);
  glow(ground(pos, 1.5f), s.color * 11.f, 7, .45f);
}
void Effects::respawn(glm::vec2 pos, const FxStyle& s) {
  for (int i = 0; i < 40; ++i) {
    glm::vec2 d = dirOf(float(i) / 40.f * 2 * kPi);
    spark(ground(pos + d * .75f, .05f), ground(glm::vec2(-d.y, d.x) * 1.4f, rng_.range(1.5f, 4.5f)), s.color * 2.2f, .1f, .01f, rng_.range(.4f, .8f), 0, 1.5f, .08f);
  }
  mark(DecalShape::Ring, pos, 0, {1.8f, .04f}, {.5f, .12f}, glm::vec4(s.color * 1.6f, .8f), .4f);
  glow(ground(pos, 1.4f), s.color * 8.f, 5, .4f);
}
void Effects::charge(glm::vec2 pos, const FxStyle& s, float dt) {
  if (rng_.unit() > dt * 55.f) return;
  glm::vec3 d = rng_.inSphere() * 1.1f, c = ground(pos, 1.1f);
  spark(c + d, -d * 4.5f, s.color * 2.4f, .02f, .1f, .2f, 0, 0, .04f);
}
void Effects::footstep(glm::vec2 pos, glm::vec2 vel) {
  for (int i = 0; i < 2; ++i)
    spark(ground(pos, .06f), ground(-vel * .12f + dirOf(rng_.range(0, 2 * kPi)) * .35f, rng_.range(.15f, .5f)), glm::vec3(.05f, .044f, .038f), .12f, .34f, .38f, 0, 3);
}
void Effects::smoke(glm::vec2 pos, float spread) {
  const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
  const float r = spread * 2.1f * std::sqrt(rng_.unit()), shade = rng_.range(.05f, .085f);
  spark(ground(pos + d * r, rng_.range(.2f, 1.3f)), ground(d * rng_.range(.1f, .5f), rng_.range(.1f, .4f)), glm::vec3(shade, shade * 1.03f, shade * 1.08f), .5f, 1.35f, rng_.range(1.1f, 1.9f), .1f, 1);
}
void Effects::aura(glm::vec2 pos, glm::vec3 color) {
  const glm::vec3 c = unitColor(color);
  for (int i = 0; i < 34; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(.35f, .7f), rng_.range(.1f, 1.f)), ground(glm::vec2(-d.y, d.x) * .5f, rng_.range(1.f, 2.6f)), c * 2.2f, .07f, .01f, rng_.range(.4f, .9f), 0, 1.5f, .06f);
  }
  mark(DecalShape::Ring, pos, 0, {.4f, .1f}, {1.3f, .03f}, glm::vec4(c * 1.5f, .8f), .45f);
  glow(ground(pos, 1.3f), color * 5.f, 4, .5f);
}
void Effects::anchor(int fighter, glm::vec2 pos) { for (Slash& s : slashes_) if (s.fighter == fighter) s.pos = pos; }

Effects::Ribbon* Effects::ribbon(int key, glm::vec3 color, float width, float keep) {
  for (Ribbon& r : ribbons_) if (r.key == key && r.alive) return &r;
  if (ribbons_.size() >= kMaxRibbons) return nullptr;
  Ribbon r{};
  r.key = key; r.color = color; r.width = width; r.keep = keep;
  ribbons_.push_back(std::move(r));
  return &ribbons_.back();
}
void Effects::addPoint(Ribbon& r, glm::vec3 p) {
  r.fed = true;
  // The newest point rides along with its owner; it is only committed once far enough from the previous one.
  if (r.points.size() >= 2 && glm::distance(r.points[r.points.size() - 2], p) < .14f) { r.points.back() = p; r.ages.back() = 0; return; }
  if (r.points.size() >= kMaxRibbonPoints) { r.points.erase(r.points.begin()); r.ages.erase(r.ages.begin()); }
  r.points.push_back(p); r.ages.push_back(0);
}
void Effects::projectile(int id, glm::vec2 pos, glm::vec2 vel, float radius, const FxStyle& s, float dt, bool hasModel) {
  glm::vec3 p = ground(pos, kChest);
  if (shots_.size() < 32) shots_.push_back({p, ground(vel), radius, s, hasModel});
  if (Ribbon* r = ribbon(id * 8 + 1, s.color * 1.5f, radius * .95f, .2f)) { addPoint(*r, p); }
  if (Ribbon* r = ribbon(id * 8 + 2, s.core * 1.3f, radius * .4f, .12f)) { addPoint(*r, p); }
  if (rng_.unit() < dt * 70.f)
    spark(p + rng_.inSphere() * radius, ground(vel * .15f) + rng_.inSphere() * .9f, s.color * 2.4f, .09f, .01f, rng_.range(.2f, .45f), s.lift, 2);
}
void Effects::dashStreak(int fighter, glm::vec2 pos, glm::vec2 dir, const FxStyle& s, float dt) {
  glm::vec2 side(-dir.y, dir.x);
  const glm::vec3 offsets[3] = {{0, 1.05f, 0}, {.28f, .55f, 0}, {-.28f, .7f, 0}};
  for (int i = 0; i < 3; ++i)
    if (Ribbon* r = ribbon(-(fighter * 8 + i + 1), s.color * (i ? 1.1f : 1.6f), i ? .06f : .2f, .24f)) { addPoint(*r, ground(pos + side * offsets[i].x, offsets[i].y)); }
  if (rng_.unit() < dt * 60.f)
    spark(ground(pos + side * rng_.range(-.3f, .3f), rng_.range(.1f, 1.4f)), ground(dir * 1.5f), s.color * 2.f, .08f, .01f, .3f, 0, 2, .1f);
}

void Effects::update(float dt) {
  time_ += dt;
  shots_.clear();
  auto expire = [&](auto& pool) { std::erase_if(pool, [&](auto& x) { x.age += dt; return x.age >= x.life; }); };
  expire(sparks_); expire(glows_); expire(marks_); expire(slashes_);
  for (Spark& s : sparks_) {
    s.vel.y += s.lift * dt;
    s.vel *= std::exp(-s.drag * dt);
    s.pos += s.vel * dt;
    if (s.pos.y < .03f) { s.pos.y = .03f; s.vel.y = std::abs(s.vel.y) * .3f; }
  }
  for (Ribbon& r : ribbons_) {
    for (float& a : r.ages) a += dt;
    size_t drop = 0;
    while (drop < r.ages.size() && r.ages[drop] > r.keep) ++drop;
    r.ages.erase(r.ages.begin(), r.ages.begin() + long(drop));
    r.points.erase(r.points.begin(), r.points.begin() + long(drop));
    if (!r.fed) r.alive = false;   // nothing touched it last frame: its owner is gone
    r.fed = false;
  }
  std::erase_if(ribbons_, [](const Ribbon& r) { return r.points.empty(); });
  // Braziers and embers
  for (size_t i = 0; i < lights_.size(); ++i) {
    if (!lights_[i].flicker) continue;
    glm::vec3 tint = unitColor(lights_[i].color);
    for (flameDebt_[i] += dt * 30; flameDebt_[i] >= 1; flameDebt_[i] -= 1) {
      glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(0, .2f);
      glm::vec3 p = lights_[i].pos + glm::vec3(d.x, rng_.range(-.3f, -.1f), d.y);
      if (rng_.unit() < .1f) spark(p, {rng_.range(-.5f, .5f), rng_.range(1.5f, 3.f), rng_.range(-.5f, .5f)}, tint * 3.f, .05f, .01f, rng_.range(.6f, 1.2f), .5f, .6f);
      else spark(p, {-d.x * 1.3f, rng_.range(.9f, 1.9f), -d.y * 1.3f}, whiter(tint, rng_.range(0, .12f)) * glm::vec3(1.1f, .85f, .7f), rng_.range(.24f, .34f), .04f, rng_.range(.35f, .65f), .6f, .8f);
    }
  }
  for (Ember& e : embers_) {
    e.pos += (e.vel + glm::vec3(wobble(time_ * .6f, e.phase), 0, wobble(time_ * .5f, e.phase + 3)) * .25f) * dt;
    if (e.pos.y > 5 || std::abs(e.pos.x) > half_.x + 1 || std::abs(e.pos.z) > half_.y + 1)
      e.pos = {rng_.range(-half_.x, half_.x), .1f, rng_.range(-half_.y, half_.y)};
  }
}

void Effects::emit(FrameScene& scene) const {
  for (const Spark& s : sparks_) {
    float k = s.age / s.life;
    scene.particles.push_back({s.pos, glm::mix(s.size0, s.size1, k), glm::vec4(s.color, 1 - k * k), s.stretch, s.vel});
  }
  for (const Shot& s : shots_) {
    float beat = 1 + .1f * std::sin(time_ * 45);
    if (!s.hasModel) {
      scene.particles.push_back({s.pos, s.radius * 2.8f * beat, glm::vec4(s.style.color * 1.3f, .8f), 0, {}});
      scene.particles.push_back({s.pos, s.radius * 1.25f, glm::vec4(s.style.core * 2.4f, 1), 0, {}});
    }
    scene.lights.push_back({s.pos, 4.5f, s.style.color * 7.f});
    scene.decals.push_back({DecalShape::Disc, {s.pos.x, s.pos.z}, 0, {s.radius * 2.2f, 0}, glm::vec4(s.style.color, .28f), 1});
  }
  for (const Ember& e : embers_) {
    float k = .55f + .45f * wobble(time_ * 1.4f, e.phase);
    scene.particles.push_back({e.pos, .035f, glm::vec4(glm::vec3(1.f, .45f, .16f) * 1.6f, std::max(0.f, k)), 0, {}});
  }
  for (const Mark& m : marks_) {
    float k = m.age / m.life, out = 1 - (1 - k) * (1 - k);
    scene.decals.push_back({m.shape, m.pos, m.angle, glm::mix(m.from, m.to, out), glm::vec4(glm::vec3(m.color), m.color.a * (1 - k)), 1});
  }
  for (const Slash& s : slashes_) {
    float head = saturate(s.age / kSlashSweep), after = saturate((s.age - kSlashSweep) / (s.life - kSlashSweep));
    head = 1 - (1 - head) * (1 - head);
    float tail = after * after * .85f, fade = 1 - after;
    auto arc = [&](float radius, float width, glm::vec3 color) {
      Trail t; t.color = glm::vec4(color, fade);
      constexpr int n = 18;
      for (int i = 0; i <= n; ++i) {
        float k = float(i) / n, u = glm::mix(tail, head, k), a = s.angle + s.side * (u * 2 - 1) * s.half;
        glm::vec2 p = s.pos + dirOf(a) * radius;
        float w = width * std::pow(k, .8f) * std::min(1.f, (1 - k) * 7 + .15f) * (.45f + .55f * fade);
        t.points.push_back({p.x, kChest + .3f - .5f * u, p.y, w});
      }
      scene.trails.push_back(std::move(t));
    };
    float w = s.range * .2f * std::sqrt(s.style.weight);
    arc(s.range - w, w, s.style.color * 1.7f);
    arc(s.range - w * .45f, w * .28f, s.style.core * 1.6f);
  }
  for (const Ribbon& r : ribbons_) {
    if (r.points.size() < 2) continue;
    Trail t; t.color = glm::vec4(r.color, r.alive ? 1.f : saturate(1 - r.ages.back() / r.keep));
    for (size_t i = 0; i < r.points.size(); ++i) t.points.push_back(glm::vec4(r.points[i], r.width * saturate(1 - r.ages[i] / r.keep)));
    scene.trails.push_back(std::move(t));
  }
  for (const Glow& g : glows_) scene.lights.push_back({g.pos, g.radius, g.color * (1 - g.age / g.life)});
  for (size_t i = 0; i < lights_.size(); ++i) {
    const LightDef& l = lights_[i];
    float f = l.flicker ? 1 + .16f * wobble(time_ * 7, float(i) * 5.3f) : 1.f;
    scene.lights.push_back({l.pos, l.radius * (l.flicker ? .97f + .03f * f : 1.f), l.color * f});
  }
}
}
