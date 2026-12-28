// Somebody with a long body, as it looks: the body behind the head, the orbs it eats, and what flies about around it.
#include "serpent.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "game.h"
namespace vor {
namespace {
constexpr float kDissolve = .65f, kGulp = 7.5f, kStep = .12f;        // kGulp: how fast food goes down; kStep: metres between two points of the line
float waves(float thick) { return 2 + 8 * thick; }                 // metres from one bend to the next but one
constexpr int kJoints = 5;                       // of a piece
glm::vec3 mixed(const std::vector<glm::vec3>& p, const std::vector<float>& far, float at) {
  if (at <= 0) return p.front();
  if (at >= far.back()) return p.back();
  const size_t i = size_t(std::upper_bound(far.begin(), far.end(), at) - far.begin());
  return glm::mix(p[i - 1], p[i], (at - far[i - 1]) / std::max(1e-5f, far[i] - far[i - 1]));
}
}

// The rows follow each other from the neck to the snout, each sliding out from under the one behind it.
void emitHood(const Renderer& renderer, const CoilLook& look, const Instance& head, float shut, std::vector<Instance>& out) {
  glm::mat4 skull;
  if (look.hood < 0 || shut <= 0 || !renderer.nodeTransform(head, look.skull, skull)) return;
  Instance rest;                                 // both as they were made
  rest.model = head.model;
  glm::mat4 made;
  if (!renderer.nodeTransform(rest, look.skull, made)) return;
  Instance i = head;
  i.layers.clear(), i.turns.clear(), i.hidden.clear(), i.clipA = i.clipB = i.clipOld = i.clipLegs = -1, i.twist = 0;
  i.model = look.hood, i.transform = glm::mat4(1), i.glow = .5f + 7.f * std::exp(-shut * 3.2f) * shut, i.flash = head.flash;
  const glm::mat4 to = skull * glm::inverse(made);
  rest.model = look.hood;
  for (int k = 0; k < CoilLook::kPlates; ++k) {
    glm::mat4 row;
    if (!renderer.nodeTransform(rest, renderer.node(look.hood, "row" + std::to_string(k)), row)) return;
    const float t = saturate(shut * (1 + .5f * float(CoilLook::kPlates - 1)) - .5f * float(k)), wide = t <= 0 ? .001f : .55f + .45f * smooth(t) + .16f * std::sin(t * kPi);
    row = glm::translate(glm::mat4(1), glm::vec3(0, 0, -.34f * (1 - smooth(t)))) * row;
    i.bones.push_back(to * row * glm::scale(glm::mat4(1), glm::vec3(wide, wide, t <= 0 ? .001f : .4f + .6f * smooth(t))));
  }
  out.push_back(std::move(i));
}

glm::vec3 orbColor(int look) {                   // the lights of a drowned abbey: candles, stained glass, lamps under water
  static const glm::vec3 all[] = {{1.f, .56f, .15f}, {1.f, .74f, .34f}, {.24f, .80f, .56f}, {.26f, .58f, 1.f}, {.86f, .24f, .30f}, {.66f, .44f, .95f}};
  return all[size_t(look) % std::size(all)];
}

void emitBody(const Renderer& renderer, const CoilLook& look, const Instance& head, const Lie& lie, std::vector<Instance>& out) {
  glm::mat4 neck;
  if (look.pieces.empty() || !renderer.nodeTransform(head, look.neck, neck)) return;
  const glm::vec3 from = glm::vec3(neck[3]), back = -glm::normalize(glm::vec3(neck[2])), top = glm::normalize(glm::vec3(neck[1]));
  const glm::vec3 middle = glm::vec3(head.transform[3]);
  const float behind = glm::length(glm::vec2(from.x - middle.x, from.z - middle.z));
  if (lie.length <= behind + .1f) return;
  const auto radius = [&](float at, float all) {               // of the skin at that place, metres
    float r = glm::mix(lie.head * look.radius * .97f, lie.thick * coilShape(at / all), smooth(at / (.3f + 1.2f * lie.head)));      // it begins under the crown of the head
    for (const glm::vec2& g : lie.gulps) { const float d = (at - g.x) / (.30f + .25f * lie.thick); r *= 1 + g.y * std::exp(-d * d); }
    return r;
  };
  // The line it lies on, from the neck down to the ground and on to the tip.
  std::vector<glm::vec3> line;
  std::vector<float> far;
  const glm::vec3 start = lie.line(behind), off(from.x - start.x, 0, from.z - start.z);
  const float all = lie.length - behind;
  for (float at = 0;; at = std::min(all, at + kStep)) {
    glm::vec3 p = lie.line(behind + at);
    const float hold = 1 - smooth(at / lie.neck);
    p += off * hold;
    p.y = glm::mix(p.y + radius(at, all) * .90f, from.y, hold);
    if (const float straight = 1 - smooth(at / (lie.head * .9f)); straight > 0) p = glm::mix(p, from + back * at, straight);      // it leaves the head the way that points
    far.push_back(line.empty() ? 0.f : far.back() + glm::distance(line.back(), p));
    line.push_back(p);
    if (at >= all) break;
  }
  const float tip = far.back(), piece = look.length * lie.thick / look.radius, reach = std::max(.10f, lie.thick * .5f);
  const auto place = [&](float at) {             // where a ring of the skin is
    const glm::vec3 p = mixed(line, far, at);
    const glm::vec3 way = mixed(line, far, at - reach) - mixed(line, far, at + reach);
    glm::vec3 z = glm::length(way) > 1e-4f ? glm::normalize(way) : -back;
    const float held = 1 - smooth(at / (lie.head * .8f));
    z = glm::normalize(glm::mix(z, -back, held));
    glm::vec3 y = glm::mix(glm::vec3(0, 1, 0), top, 1 - smooth(at / lie.head));
    y -= z * glm::dot(y, z);
    y = glm::length(y) > 1e-3f ? glm::normalize(y) : top;
    const float r = at > tip ? .001f : radius(at, tip) / look.radius;
    return glm::mat4(glm::vec4(glm::cross(y, z) * r, 0), glm::vec4(y * r, 0), glm::vec4(z * r, 0), glm::vec4(p, 1));
  };
  Instance base = head;
  base.layers.clear(), base.turns.clear(), base.hidden.clear(), base.clipA = base.clipB = base.clipOld = base.clipLegs = -1, base.twist = 0;
  base.transform = glm::mat4(1);
  const auto dress = [&](Instance& i, float at) {
    const float seen = lie.seen ? lie.seen(at) : 1.f;
    i.tint.a *= seen;
    if (seen < 1) i.castShadow = false;
    if (lie.gone) i.dissolve = lie.gone(at);
    if (lie.glow) i.glow = lie.glow(at);
    i.flash = head.flash * std::exp(-at * .5f) + lie.heat;
    return i.tint.a > .01f && i.dissolve < 1;
  };
  for (int n = 0; float(n) * piece < tip; ++n) {
    Instance i = base;
    i.model = look.pieces[size_t(n) % look.pieces.size()];
    if (!dress(i, std::min(tip, (float(n) + .5f) * piece))) continue;
    for (int k = 0; k < kJoints; ++k) i.bones.push_back(place((float(n) + float(k) / float(kJoints - 1)) * piece));
    out.push_back(std::move(i));
  }
  if (Instance i = base; look.tail >= 0 && dress(i, tip)) {
    i.model = look.tail;
    glm::mat4 m = place(tip - .02f);
    const float size = std::max(.62f, lie.thick / look.radius);
    for (int c = 0; c < 3; ++c) m[c] = glm::vec4(glm::normalize(glm::vec3(m[c])) * size, 0);
    i.transform = m;
    out.push_back(std::move(i));
  }
}

void Game::coil(size_t index, float dt) {
  const Fighter& f = world_->fighters()[index];
  FighterView& v = views_[index];
  Coils& c = v.coils;
  const Kit* k = kit(index);
  if (!k || k->coil.pieces.empty()) { c.on = false; return; }
  const CoilDef& def = world_->def(f.def).coil;
  const bool fresh = !c.on, dead = f.act == Act::Dead, runs = f.sprinting && !dead;
  const auto follow = [&](float& x, float to, float speed) { x = fresh ? to : x + (to - x) * damp(speed, dt); };
  c.on = true;
  follow(c.thick, world_->thickness(f), 5);
  if (!dead) c.phase = std::remainder(c.phase + 2 * kPi / waves(c.thick) * glm::length(f.vel) * dt, 2 * kPi);
  follow(c.length, world_->length(f), 9);
  follow(c.head, glm::mix(k->coil.head.x, k->coil.head.y, saturate(f.bulk / std::max(1.f, def.most))), 5);
  follow(c.rise, dead ? 0.f : runs ? k->coil.low : k->coil.lift, 6);
  follow(c.glow, dead ? .15f : runs ? 13.f + 1.5f * std::sin(time_ * 21) : f.castSlot == Skill2 ? 2.6f : .5f, runs ? 9.f : 4.f);
  for (glm::vec2& g : c.gulps) g.x += kGulp * dt, g.y *= std::exp(-dt * .9f);
  std::erase_if(c.gulps, [&](const glm::vec2& g) { return g.x > c.length || g.y < .02f; });
  const float was = c.shut;
  c.shut = dead ? 0.f : approach(c.shut, f.hood > .12f ? 1.f : 0.f, dt / (f.hood > .12f ? .14f : .18f));
  if (was >= 1 && c.shut < 1 && !dead && !shading_ && v.seen > .5f) effects_.shut(ground(v.pos, .7f), c.head, false);
  if (shading_) { c.seen.assign(size_t(std::max(1.f, std::ceil(c.length))) + 1, 1.f); return; }
  c.storm = approach(c.storm, f.storm > .5f ? 1.f : 0.f, dt / (f.storm > .5f ? .45f : .9f));
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (c.storm > 0) {                             // it can be felt by everybody in it, whether they see where it comes from or not
    const float reach = world_->stormReach(f), far = glm::distance(views_[size_t(me_)].pos, v.pos);
    sand_ = std::max(sand_, c.storm * (1 - smooth((far - reach + 2) / 4)));
    effects_.sandstorm(v.pos, reach, f.wind, views_[size_t(me_)].pos, c.storm, dt);
    if (far < reach) camera_.shake(.035f * c.storm);
  }
  const bool open = f.team == me.team || fog_ < .5f;
  c.seen.resize(size_t(std::max(1.f, std::ceil(c.length))) + 1, 0.f);
  for (size_t i = 0; i < c.seen.size(); ++i) {
    const bool shows = open || inView(World::along(f, float(i)));
    c.seen[i] = fresh ? float(shows) : approach(c.seen[i], shows ? 1.f : 0.f, dt / .14f);
  }
  if (dead) return;
  if (runs) for (float at = 1; at < c.length; at += 2.2f) if (c.seen[size_t(at)] > .5f) effects_.sprint(World::along(f, at + std::fmod(time_ * 9, 2.2f)), c.thick, dt);
  if (f.castSlot == Skill2) for (const Effect& each : world_->castEffects(f)) if (each.kind == EffectKind::Drag && v.seen > .5f) {
    const float since = f.castTime - each.at;
    if (since < 0 || since > each.duration) continue;
    const Effect e = scaled(each, world_->extent(f, f.castSlot));
    const FxStyle style = styleFor("", EffectKind::AreaBurst, world_->def(f.def).color);
    effects_.whirlpool(v.pos, e.range, style, saturate(since / .12f) * saturate((each.duration - since) / .2f), dt);
    for (const Fighter& t : world_->fighters())
      if (t.team != f.team && t.act != Act::Dead && !absent(t) && !t.dashing && glm::distance(t.pos, f.pos) < e.range + world_->def(t.def).radius && world_->clearSight(f.pos, t.pos) && views_[size_t(t.id)].seen > .5f) effects_.caught(v.pos, views_[size_t(t.id)].pos, style);
    camera_.shake((f.id == me_ ? .05f : .03f) * nearness(f.pos));
  }
}

void Game::coil(FrameScene& scene, size_t index, const Instance& head) const {
  const Fighter& f = world_->fighters()[index];
  const FighterView& v = views_[index];
  const Coils& c = v.coils;
  const Kit* k = kit(index);
  if (!c.on || !k) return;
  // The way it took doesn't change any more, only how far the head has got on it. So the picture between two steps lies on the same line.
  const float late = f.act == Act::Dead ? 0.f : (1 - alpha_) * glm::distance(v.before, f.pos);
  const glm::vec2 off = v.pos - World::along(f, late);
  Lie lie;
  // It winds from side to side as it goes. The bends stay where they are on the ground and the body runs through them.
  const float bend = .26f * c.thick, wave = 2 * kPi / waves(c.thick);
  lie.line = [&, bend, wave](float at) {
    const glm::vec2 way = World::along(f, std::max(0.f, at - .3f) + late) - World::along(f, at + .3f + late), p = World::along(f, at + late) + off * std::exp(-at * 1.5f);
    const float l = glm::length(way), much = bend * smooth((at - 1.1f * c.head) / 2.5f) * std::sin(c.phase - wave * at);
    return ground(l > 1e-3f ? p + glm::vec2(way.y, -way.x) * (much / l) : p, 0);
  };
  lie.length = c.length, lie.thick = c.thick, lie.head = c.head, lie.gulps = c.gulps;
  lie.neck = 2.6f * c.head;
  lie.seen = [&](float at) { const float x = std::clamp(at, 0.f, float(c.seen.size() - 1)); const size_t i = std::min(size_t(x), c.seen.size() - 1); return glm::mix(c.seen[i], c.seen[std::min(i + 1, c.seen.size() - 1)], x - float(i)); };
  const float fall = std::clamp(k->death.length, .6f, 1.6f);
  if (f.act == Act::Dead) lie.gone = [&, fall](float at) { return saturate((v.dead - fall * (.95f - .75f * at / std::max(1.f, c.length))) / kDissolve); };      // from the tail to the head
  else lie.gone = [&](float) { return 1 - v.appear; };
  lie.glow = [&](float at) { return c.glow * (.80f + .28f * std::sin(time_ * (f.sprinting ? 16.f : 2.4f) - at * 1.1f)); };      // light runs down the body
  const float burn = saturate((c.glow - 1.2f) / 10);
  lie.heat = glm::vec3(1.f, .36f, .07f) * (.13f * burn);
  const size_t first = scene.instances.size();
  emitBody(*content_.renderer, k->coil, head, lie, scene.instances);
  if (v.seen > .02f) emitHood(*content_.renderer, k->coil, head, c.shut, scene.instances);
  for (size_t n = first; n < scene.instances.size(); ++n) scene.instances[n].fromAbove = true;
  if (f.act == Act::Dead || first == scene.instances.size() || posing()) return;
  const glm::vec3 team = colorOf(f);
  if (c.storm > 0) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {world_->stormReach(f), .10f}, glm::vec4(.86f, .60f, .30f, .45f * c.storm), 1});
  if (f.castSlot == Ult && f.storm <= 0 && f.castTime < world_->casting(f).castTime) scene.decals.push_back({DecalShape::Arrow, v.pos, angleOf(f.castDir), {5.5f, .8f}, glm::vec4(.95f, .66f, .32f, .8f), saturate(f.castTime / .4f)});
  if (c.shut > 0) scene.lights.push_back({ground(v.pos, 1.1f), 2.8f, glm::vec3(1.f, .55f, .18f) * 4.f * c.shut * (1.3f - c.shut)});
  const CoilDef& def = world_->def(f.def).coil;
  for (float at = def.at(def.behind, f.bulk) + .5f; at + .5f < c.length; at += 1) {           // whose it is, and where it hurts
    const float seen = lie.seen(at);
    if (seen <= .02f) continue;
    const glm::vec2 a = World::along(f, at + late), b = World::along(f, at + late + 1.02f), way = b - a;
    if (glm::length(way) < .05f) continue;
    scene.decals.push_back({DecalShape::Line, a, angleOf(way), {glm::length(way), c.thick * 2 + .26f}, glm::vec4(team * .8f, .26f * seen), 1});
  }
  if (burn > .02f) for (float at = .2f; at < c.length; at += .55f)      // the air around it glows, too
    if (const float seen = lie.seen(at); seen > .02f) scene.particles.push_back({ground(World::along(f, at + late), c.thick), c.thick * (3.1f + .4f * std::sin(time_ * 13 - at * 2)), glm::vec4(glm::vec3(1.f, .42f, .10f) * .34f, burn * seen)});
  if (c.glow > 1) for (float at = 1.2f; at < c.length; at += 3) if (lie.seen(at) > .5f) scene.lights.push_back({ground(World::along(f, at + late), .7f), 3.2f, glm::vec3(1.f, .46f, .12f) * std::min(c.glow - .8f, 4.5f) * .9f});
  if (int(index) == me_ && world_->ready(f, Skill2) && f.castSlot < 0) for (const Effect& e : world_->ability(f, Skill2).effects) if (e.kind == EffectKind::Drag) {      // who is near can see whether it would reach them
    const float range = scaled(e, world_->extent(f, Skill2)).range;
    float near = 1e9f;
    for (const Fighter& t : world_->fighters()) if (t.team != f.team && t.act != Act::Dead && !absent(t) && views_[size_t(t.id)].seen > .5f) near = std::min(near, glm::distance(t.pos, f.pos) - world_->def(t.def).radius);
    if (near < range * 1.5f) scene.decals.push_back({DecalShape::Ring, v.pos, 0, {range, near < range ? .07f : .04f}, glm::vec4(.95f, .62f, .26f, near < range ? .75f : .30f), 1});
  }
}

void Game::orbs(FrameScene& scene) const {
  const Fighter& me = world_->fighters()[size_t(me_)];
  if (!world_->def(me.def).coil.exists()) return;
  const glm::vec2 middle(scene.camera.target.x, scene.camera.target.z);
  size_t lights = 0;
  for (const Orb& o : world_->orbs()) {
    if (glm::distance(o.pos, middle) > 27) continue;
    const bool near = inView(o.pos);
    if (!near && o.age < 4) continue;                          // what somebody hidden has just dropped would give them away
    const float grown = smooth(std::min(1.f, (o.age + alpha_ * World::kStep) / .35f)), big = std::sqrt(o.worth), phase = float(o.look) * .41f;
    const float beat = .86f + .14f * std::sin(time_ * 3.1f + phase), dim = (near ? 1.f : .30f) * grown;
    const glm::vec3 c = orbColor(o.look);
    const glm::vec3 at = ground(o.pos, .26f + .16f * big + .05f * std::sin(time_ * 1.9f + phase));
    const float size = .105f * big * grown;
    scene.particles.push_back({at, size * 3.4f * beat, glm::vec4(c * .55f, dim)});              // haze, the light itself, its kernel
    scene.particles.push_back({at, size * 1.35f, glm::vec4(c * 2.6f * beat, dim)});
    scene.particles.push_back({at + glm::vec3(0, size * .1f, 0), size * .62f, glm::vec4(glm::mix(c, glm::vec3(1, .93f, .80f), .7f) * 5.f, dim)});
    for (int n = 0; n < (o.worth > 3 ? 6 : 1); ++n) {          // sparks that circle it
      const float a = time_ * (1.4f + .3f * float(n)) + phase + float(n) * 1.05f, tilt = .5f * std::sin(phase + float(n));
      scene.particles.push_back({at + glm::vec3(std::cos(a), std::sin(a) * tilt, std::sin(a)) * size * 2.1f, .022f + .008f * big, glm::vec4(glm::mix(c, glm::vec3(1), .4f) * 3.f, dim)});
    }
    scene.decals.push_back({DecalShape::Disc, o.pos, 0, {.26f + .30f * big, 0}, glm::vec4(c * .5f, .26f * dim * beat), 1});
    if (o.worth > 3 && lights < 4) ++lights, scene.lights.push_back({at, 3.6f, c * 3.4f * beat * dim});
  }
}

void Effects::swallow(glm::vec3 mouth, glm::vec3 color, float worth) {
  const int count = worth > 3 ? 26 : 5;
  for (int i = 0; i < count; ++i) spark(mouth + rng_.inSphere() * .22f, rng_.inSphere() * (worth > 3 ? 3.4f : 1.5f), glm::mix(color, glm::vec3(1), .3f) * 2.6f, .05f, .01f, rng_.range(.16f, .36f), 1.2f, 3);
  spark(mouth, {}, color * (worth > 3 ? 3.f : 1.1f), worth > 3 ? .9f : .34f, .06f, worth > 3 ? .26f : .14f);
  glow(mouth, color * (worth > 3 ? 14.f : 2.6f), worth > 3 ? 4.5f : 2.f, .28f);
}
void Effects::shut(glm::vec3 pos, float size, bool closes) {
  const glm::vec3 c(1.f, .60f, .22f);
  for (int i = 0, n = closes ? 34 : 14; i < n; ++i) {
    const glm::vec3 d = glm::normalize(rng_.inSphere() + glm::vec3(0, .2f, 0));
    spark(pos + d * size * .55f, d * rng_.range(1.5f, closes ? 6.f : 3.f), c * 4.f, .045f, .008f, rng_.range(.16f, .42f), -7, 2.f, .05f);
  }
  if (closes) spark(pos, {}, c * 2.6f, .5f, 1.9f, .16f), glow(pos, c * 16.f, 4.5f, .24f), mark(DecalShape::Ring, {pos.x, pos.z}, 0, {.6f, .10f}, {1.7f, .03f}, glm::vec4(c * 1.5f, .9f), .28f);
  dust({pos.x, pos.z}, {0, 0}, .8f, .3f);
}
void Effects::sandstorm(glm::vec2 pos, float reach, glm::vec2 wind, glm::vec2 middle, float strength, float dt) {
  const glm::vec2 side(-wind.y, wind.x);
  const auto inside = [&](glm::vec2 p) { return glm::distance(p, pos) < reach; };
  const auto each = [&](float rate, auto&& make) { for (float n = dt * rate * strength; n > 0; n -= 1) if (n >= 1 || rng_.unit() < n) make(); };
  const auto anywhere = [&] { return middle + wind * rng_.range(-15.f, 9.f) + side * rng_.range(-15.f, 15.f); };
  each(165, [&] {                                // sheets of dust that roll over the ground
    const glm::vec2 p = anywhere();
    if (!inside(p)) return;
    const float high = rng_.unit() * rng_.unit();
    puff(ground(p, .25f + 2.4f * high), ground(wind * rng_.range(6.f, 10.f) + side * rng_.range(-.8f, .8f), rng_.range(-.1f, .4f)), glm::vec3(.74f, .53f, .30f) * (rng_.unit() < .3f ? rng_.range(.45f, .6f) : rng_.range(.8f, 1.25f)), rng_.range(.34f, .56f) + .14f * (1 - high), rng_.range(.7f, 1.2f), rng_.range(1.8f, 3.4f), rng_.range(.9f, 1.4f), 0, .1f);
  });
  each(850, [&] {                                // grains
    const glm::vec2 p = anywhere();
    if (inside(p)) spark(ground(p, rng_.range(.05f, 2.6f)), ground(wind * rng_.range(11.f, 19.f) + side * rng_.range(-1.f, 1.f), rng_.range(-.5f, .7f)), glm::vec3(1.f, .72f, .40f) * rng_.range(.5f, 1.7f), rng_.range(.014f, .034f), .010f, rng_.range(.35f, .7f), 0, .2f, .075f);
  });
  each(45, [&] {                                 // its edge, where one can see that it ends
    const glm::vec2 p = pos + dirOf(rng_.range(0, 2 * kPi)) * reach * rng_.range(.95f, 1.03f);
    if (glm::distance(p, middle) < 18) puff(ground(p, rng_.range(.3f, 1.6f)), ground(wind * rng_.range(2.f, 5.f), rng_.range(.2f, .7f)), glm::vec3(.60f, .42f, .24f) * rng_.range(.7f, 1.2f), .55f, 1.f, rng_.range(2.f, 3.f), rng_.range(.7f, 1.1f), 0, .5f);
  });
  for (int i = 0; i < 16 && wires_.size() < 60; ++i) {           // gusts that snake along the ground
    const float turn = time_ * .85f + float(i) * .618f, run = turn - std::floor(turn), row = std::fmod((float(i) * .618f + std::floor(turn) * .381f), 1.f) * 26 - 13;
    const float fade = std::sin(run * kPi);
    Trail t; t.color = glm::vec4(glm::vec3(.95f, .66f, .36f) * (.11f * strength * fade), 1);
    for (int k = 0; k <= 16; ++k) {
      const float q = float(k) / 16, along = -17 + 30 * run - 6.5f * q;
      const glm::vec2 p = middle + wind * along + side * (row + .28f * std::sin(along * .42f + float(i) * 2));
      if (inside(p)) t.points.push_back(glm::vec4(ground(p, .12f + .10f * float(i % 4)), (.05f + .05f * float(i % 3)) * std::sin(q * kPi)));
    }
    if (t.points.size() > 2) wires_.push_back(std::move(t));
  }
}
void Effects::grind(glm::vec2 pos, glm::vec2 wind) {
  const glm::vec2 side(-wind.y, wind.x);
  for (int i = 0; i < 26; ++i) spark(ground(pos + side * rng_.range(-.4f, .4f), rng_.range(.2f, 1.7f)), ground(side * rng_.range(-6.f, 6.f) - wind * rng_.range(0.f, 2.5f), rng_.range(-.5f, 4.f)), glm::vec3(1.f, .68f, .34f) * 2.2f, .034f, .008f, rng_.range(.2f, .5f), -6, 2, .05f);
  for (int i = 0; i < 6; ++i) puff(ground(pos + wind * .3f, rng_.range(.3f, 1.5f)), ground(side * rng_.range(-3.f, 3.f), rng_.range(.2f, 1.2f)), glm::vec3(.60f, .43f, .25f), .42f, .35f, rng_.range(.9f, 1.4f), rng_.range(.4f, .7f), .3f, 2);
  drops(ground(pos, 1.f), wind, 4);
}
void Effects::sprint(glm::vec2 pos, float thick, float dt) {
  for (float n = dt * 24.f; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 side = dirOf(rng_.range(0, 2 * kPi)) * thick;
    spark(ground(pos + side * .9f, rng_.range(.1f, thick * 1.6f)), ground(side * 1.6f, rng_.range(.3f, 1.3f)), glm::vec3(1.f, .48f, .13f) * 2.8f, .042f, .008f, rng_.range(.35f, .8f), 1.4f, 1.6f);
  }
}
void Effects::windfall(glm::vec2 pos) {
  const glm::vec3 c(1.f, .62f, .24f);
  for (int i = 0; i < 34; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(1.f, 1.9f), rng_.range(.1f, 1.6f)), ground(d * rng_.range(-4.8f, -2.6f), rng_.range(-.4f, .6f)), c * 2.8f, .05f, .012f, rng_.range(.22f, .42f), 0, .5f, .05f);
  }
  spark(ground(pos, .8f), {}, c * 3.4f, .2f, 1.6f, .22f);
  mark(DecalShape::Ring, pos, 0, {1.9f, .04f}, {.35f, .30f}, glm::vec4(c * 1.6f, .9f), .34f);
  glow(ground(pos, .9f), c * 20.f, 5.f, .4f);
  dust(pos, {0, 0}, .7f, .35f);
}
void Effects::scrape(glm::vec2 pos, glm::vec2 dir, float strength) {
  const glm::vec2 along(-dir.y, dir.x);
  for (int i = 0, n = 10 + int(16 * strength); i < n; ++i)     // off the scales, as from a grindstone
    spark(ground(pos + along * rng_.range(-.3f, .3f), rng_.range(.3f, .8f)), ground(along * rng_.range(-7.f, 7.f) + dir * rng_.range(1.f, 4.f), rng_.range(.5f, 4.f)), glm::vec3(1.f, .62f, .26f) * 4.f, .04f, .008f, rng_.range(.16f, .4f), -9, 1.5f, .05f);
  cut(pos, along, 1.f + .5f * strength, .07f, glm::vec3(1.f, .70f, .36f) * 2.f, .16f);
  drops(ground(pos, .8f), dir, 3 + int(4 * strength));
}
void Effects::deflect(glm::vec2 pos, glm::vec2 dir, glm::vec3 color) {
  for (int i = 0; i < 12; ++i) spark(ground(pos, rng_.range(.4f, .7f)), ground(dir * rng_.range(1.f, 5.f) + glm::vec2(-dir.y, dir.x) * rng_.range(-4.f, 4.f), rng_.range(.5f, 4.f)), (i % 3 ? glm::vec3(1.f, .70f, .34f) : color) * 3.4f, .04f, .008f, rng_.range(.14f, .34f), -8, 1.5f, .05f);
  spark(ground(pos, .55f), {}, glm::vec3(1.f, .80f, .5f) * 2.4f, .34f, .05f, .09f);
  glow(ground(pos, .6f), glm::vec3(1.f, .66f, .3f) * 4.f, 1.8f, .12f);
}
}
