#include "props.h"
#include "hud.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
namespace vor {
namespace {
constexpr float kDissolve = .4f, kAppear = .2f, kFlight = .4f, kTaken = .18f, kBlend = .12f;
constexpr size_t kMaxProps = 24;
// A pair of doorways has two colours, so that nobody mixes them up.
glm::vec3 doorColor(int tone) { return tone ? glm::vec3(.02f, .78f, .95f) : glm::vec3(.60f, .13f, 1.f); }
glm::vec3 doorCore(int tone) { return tone ? glm::vec3(.62f, 1.f, 1.f) : glm::vec3(1.f, .62f, 1.f); }
FxStyle doorStyle(int tone) { FxStyle s; s.color = doorColor(tone), s.core = doorCore(tone); return s; }
glm::vec2 doorHalf(const ThingDef& d, float size) { return d.half * size; }
glm::vec3 arc(glm::vec3 a, glm::vec3 b, float t) { return glm::mix(a, b, t) + glm::vec3(0, 4 * t * (1 - t) * (.5f + .16f * glm::distance(a, b)), 0); }
}

void Props::spawn(const Kit& kit, int kind, int owner, glm::vec2 pos, float yaw) {
  if (kind < 0 || kit.props[size_t(kind)].model < 0 || props_.size() >= kMaxProps) return;
  props_.push_back({&kit, kind, owner, pos, yaw});
}

void Props::event(const Event& e, const World& world) {
  for (ThingView& v : things_) {
    if (v.thing.id != e.other || v.ending >= 0) continue;
    if (e.kind == EventKind::Struck) v.flash = 1;
    if (e.kind == EventKind::Rolled) v.why = 5, v.ending = 0;    // it is a shot from now on
    if (e.kind != EventKind::Gone) continue;
    v.why = std::max(1, int(e.amount)), v.ending = 0;
    if (e.slot >= 0 && size_t(e.slot) < world.fighters().size()) v.taker = world.fighters()[size_t(e.slot)].pos;
  }
}

float Props::armTime(const ThingView& v) { return v.def->arm >= .25f || !v.look->arm ? v.def->arm : v.look->arm.duration; }
float Props::length(const ThingView& v) {
  if (v.why == 3) return kTaken;
  if (v.why == 2 && v.look->destroyed) return v.look->destroyed.duration;
  const float trigger = v.thing.uses > 0 ? std::max(0.f, v.look->triggerLength() - (v.since - v.ending)) : 0.f;    // it is gone at once for the simulation
  return trigger + (v.why == 1 ? v.look->expire.duration : 0.f);
}
Props::Pose Props::pose(const ThingView& v) {
  const ThingLook& k = *v.look;
  const auto held = [](ClipRef c, float t, float rate = 1) { return Pose{c.clip, std::clamp(t, 0.f, c.duration * .999f) * rate}; };
  if (v.ending >= 0 && v.why == 2 && k.destroyed) return held(k.destroyed, v.ending);
  if (v.def->glare.exists() && k.trigger.size() > 1 && v.ending < 0 && v.age >= armTime(v)) {      // its shutter stays open for as long as the light is on
    const ClipRef &open = k.trigger.front(), &shut = k.trigger.back();
    if (v.vivid) return held(open, v.turned, k.rate);
    if (v.turned < shut.duration) return held(shut, v.turned, k.rate);
  }
  if (v.thing.uses > 0 && !k.trigger.empty()) {
    float t = v.since;
    for (const ClipRef& c : k.trigger) { if (t < c.duration) return held(c, t, k.rate); t -= c.duration; }
    if (v.ending >= 0 && k.expire) return held(k.expire, t);
    if (v.ending >= 0 || v.thing.uses >= v.def->uses) return held(k.trigger.back(), 1e9f, k.rate);      // an open chest stays open
  } else if (v.ending >= 0 && k.expire) return held(k.expire, v.ending);
  if (!k.trigger.empty() && !k.arm && !k.idle) return held(k.trigger.front(), 0);
  if (k.strike && v.stood < k.strike.duration && v.thing.ride <= 0 && v.ending < 0) return held(k.strike, v.stood);
  const float arm = armTime(v);
  if (k.arm && (v.age < arm || !k.idle)) return held(k.arm, arm > 0 ? v.age / arm * k.arm.duration : 1e9f);
  return k.idle ? Pose{k.idle.clip, std::fmod(std::max(0.f, v.age - arm), std::max(.01f, k.idle.duration))} : Pose{};
}

void Props::update(float dt, const World& world, const Content& content, const std::vector<glm::vec2>& fighters, Effects& effects) {
  for (ThingView& v : things_) v.there = false;
  for (const Thing& t : world.things()) {
    const Kit* kit = content.kits[size_t(t.def)].get();
    if (!kit || size_t(t.kind) >= kit->things.size()) continue;
    auto it = std::find_if(things_.begin(), things_.end(), [&](const ThingView& v) { return v.thing.id == t.id && v.ending < 0; });
    if (it == things_.end()) {
      ThingView v{t, &kit->things[size_t(t.kind)], &world.kind(t), kit};
      v.age = t.age;
      if (t.from >= 0) for (const ThingView& o : things_) if (o.thing.id == t.from) v.from = o.pos, v.thrown = true;
      if (v.def->portal) {
        for (const ThingView& o : things_) if (o.def == v.def && o.ending < 0 && o.thing.owner == t.owner) v.tone = 1 - o.tone;
        if (t.age < .3f) effects.doorOpens(ground(t.pos), doorHalf(*v.def, t.extent.size), doorStyle(v.tone));
      }
      things_.push_back(v);
      it = things_.end() - 1;
    }
    ThingView& v = *it;
    v.there = true;
    if (t.level != v.thing.level) v.grown = 0;
    if (t.ride > 0 && v.thing.ride <= 0) v.riding = t.ride, effects.thud(t.pos, v.def->radius);
    if (t.ride <= 0 && v.thing.ride > 0) v.stood = 0, effects.thud(t.pos, v.def->radius * 1.6f);
    v.thing = t;
    // A piece on its way is somewhere between two steps of the simulation.
    if (v.def->orders.exists() && glm::distance(v.pos, t.pos) < 3) v.pos += (t.pos - v.pos) * damp(45, dt);
    else v.pos = v.def->follows && size_t(t.owner) < fighters.size() ? fighters[size_t(t.owner)] : t.pos;
    v.age += dt, v.since += dt, v.turned += dt;            // smooth between the steps of the simulation
    if (std::abs(v.age - t.age) > .05f) v.age = t.age;
    if (std::abs(v.since - t.since) > .05f) v.since = t.since;
    v.vivid = world.vivid(t);
    if (const float turned = world.switched(t); std::abs(v.turned - turned) > .05f) v.turned = turned;
  }
  for (ThingView& v : things_) {
    if (!v.there && v.ending < 0) v.why = 4, v.ending = 0;       // online it may turn out that it never was
    if (v.ending >= 0) v.ending += dt, v.age += dt * float(!v.there), v.since += dt * float(!v.there);
    v.flash = std::max(0.f, v.flash - dt * 6);
    v.grown += dt, v.stood += dt;
    if (v.look->storey > 0) {
      const bool stood = std::any_of(world.fighters().begin(), world.fighters().end(), [&](const Fighter& f) { return f.perch == v.thing.id; });
      v.sag += ((stood ? .16f : 0.f) - v.sag) * damp(9, dt);
      const float up = v.look->lift + v.look->storey * float(v.thing.level - 1) - v.sag + .05f * std::sin(v.age * 1.7f);
      v.top = v.top <= 0 ? up : v.top + (up - v.top) * damp(14, dt);
    }
    if (v.look->drop > 0 && !v.landed && v.age >= v.def->arm) v.landed = true, v.stood = 0, effects.thud(v.pos, v.def->radius * (v.look->drop > 3 ? 2.2f : 1.2f));
    const Pose p = pose(v);
    if (p.clip != v.now.clip) v.before = v.now, v.blend = v.now.clip < 0 ? 1.f : 0.f;
    v.now = p;
    v.blend = std::min(1.f, v.blend + dt / kBlend);
    if (v.look->model >= 0 && v.kit->edged == v.look->model && v.ending < 0) {      // a weapon that sticks in the ground goes on burning
      const glm::mat4 m = place(*v.look, ground(v.pos), v.thing.angle);
      std::vector<glm::vec3> along;
      for (const glm::vec3& p : v.kit->edge) along.push_back(glm::vec3(m * glm::vec4(p, 1)));
      effects.edge(v.thing.owner, along, styleFor("", EffectKind::MeleeCone, content.defs[size_t(v.thing.def)].color), .25f, dt);
    }
    if (v.look->flare != glm::vec3(0) && v.ending < 0) effects.flare(ground(v.pos, .16f), v.look->flare, saturate(v.age / .3f) * saturate((v.def->life - v.age) / 1.5f), dt);
    if (v.def->portal) {
      const bool pair = v.ending < 0 && world.mate(v.thing);
      v.linked = approach(v.linked, pair ? 1.f : 0.f, dt / (pair ? .45f : .15f));
      if (v.ending < 0) effects.doorway(ground(v.pos), doorHalf(*v.def, v.thing.extent.size), v.thing.angle, doorStyle(v.tone), saturate(v.age / std::max(.01f, v.def->arm)), pair, dt);
    }
    if (v.look->radiant && v.ending < 0) effects.radiation(v.pos, v.def->area * v.thing.extent.size, styleFor(v.def->id, EffectKind::AreaBurst, {1, 1, 1}), saturate(v.age / .3f) * saturate((v.def->life - v.age) / .5f + .3f), dt);
    if (v.def->smoke > 0 && v.age > v.def->arm) {
      const float left = v.ending >= 0 ? 0.f : v.def->life - v.age;
      for (v.debt += dt * 34 * saturate((left - .9f) * 2); v.debt >= 1; v.debt -= 1) effects.smoke(v.pos, v.def->smoke * v.thing.extent.size * saturate(v.age / .8f));
    }
  }
  std::erase_if(things_, [](const ThingView& v) { return v.ending >= 0 && v.ending >= length(v) + (v.why == 3 || v.why == 5 ? 0.f : kDissolve); });
  for (Prop& p : props_) {
    const std::vector<PropStep>& steps = p.def().steps;
    p.time += dt;
    if (p.gone >= 0) { p.gone += dt; continue; }
    if (steps.empty()) { p.gone = 0; continue; }
    const PropStep& s = steps[p.step];
    if (p.time < (s.seconds > 0 ? s.seconds : s.clip.duration)) continue;
    if (p.step + 1 < steps.size()) ++p.step, p.time = 0;
    else p.gone = 0;
  }
  std::erase_if(props_, [](const Prop& p) { return p.gone >= kDissolve; });
}

float Props::rise(glm::vec2 pos) const {
  float up = 0;
  for (const ThingView& v : things_) {
    if (v.look->rise <= 0 || v.ending >= 0 || v.def->half.y <= 0) continue;
    const glm::vec2 d = pos - v.pos, z = dirOf(v.thing.angle), l(glm::dot(d, {z.y, -z.x}), glm::dot(d, z));
    if (std::abs(l.x) <= v.def->half.x && std::abs(l.y) <= v.def->half.y) up = std::max(up, v.look->rise * (l.y / v.def->half.y * .5f + .5f) * saturate(v.age / std::max(.01f, armTime(v))));
  }
  return up;
}

float Props::height(const ThingView& v) {
  if (!v.def->orders.leaps || v.thing.ride <= 0 || v.riding <= 0) return 0;
  const float t = 1 - saturate(v.thing.ride / v.riding);
  return 4 * t * (1 - t) * (1.2f + 1.6f * v.riding);
}
Instance Props::rolling(const ThingLook& k, glm::vec2 pos, float yaw, float time) {
  Instance i;
  i.model = k.model;
  i.transform = place(k, ground(pos), yaw + time * 5);          // upright, and turning like a barrel that is walked along
  if (k.idle) i.clipA = k.idle.clip;
  i.transform = glm::rotate(i.transform, .09f, glm::vec3(1, 0, 0));
  return i;
}
Instance Props::tumbling(const ThingLook& k, const Renderer& r, glm::vec2 pos, glm::vec2 dir, float way) {
  const float middle = r.info(k.model).boundsMax.y * .5f, size = middle * k.scale * k.tall;
  Instance i;
  i.model = k.model;
  i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(pos, size)), way / std::max(.1f, size), glm::vec3(dir.y, 0, -dir.x));
  i.transform = glm::translate(glm::scale(glm::rotate(i.transform, angleOf(dir) + k.yaw, glm::vec3(0, 1, 0)), glm::vec3(1, k.tall, 1) * k.scale), glm::vec3(0, -middle, 0));
  if (k.idle) i.clipA = k.idle.clip;
  return i;
}
void Props::wreck(const World& world, const Content& content, int def, int kind, int owner, glm::vec2 pos, float yaw) {
  const Kit* kit = content.kits[size_t(def)].get();
  if (!kit || size_t(kind) >= kit->things.size() || kit->things[size_t(kind)].model < 0 || !kit->things[size_t(kind)].destroyed) return;
  Thing t;
  t.id = -1, t.owner = owner, t.team = world.fighters()[size_t(owner)].team, t.def = int16_t(def), t.kind = int16_t(kind), t.pos = pos, t.angle = yaw;
  ThingView v{t, &kit->things[size_t(kind)], &world.kind(t), kit};
  v.pos = pos, v.age = v.def->arm + kAppear, v.why = 2, v.ending = 0;
  v.now = pose(v), v.blend = 1;
  things_.push_back(v);
}
float Props::height(int thing) const {
  for (const ThingView& v : things_) if (v.thing.id == thing && v.ending < 0) return v.top;
  return 0;
}
float Props::height(glm::vec2 pos) const {
  for (const ThingView& v : things_) if (v.look->storey > 0 && v.ending < 0 && glm::distance(v.pos, pos) < .3f) return v.top;
  return 0;
}

glm::mat4 Props::place(const ThingLook& k, glm::vec3 pos, float yaw, float size) {
  return glm::scale(glm::rotate(glm::translate(glm::mat4(1), pos + glm::vec3(0, k.lift, 0)), yaw + k.yaw, glm::vec3(0, 1, 0)) * glm::rotate(glm::mat4(1), k.tilt, glm::vec3(1, 0, 0)), glm::vec3(1, k.tall, 1) * (k.scale * size));
}
bool Props::shown(const World& world, const ThingView& v, int viewer) {
  const Fighter& eye = world.fighters()[size_t(viewer)];
  if (world.def(eye.def).blind && v.thing.team != eye.team) return !v.def->walls.empty();     // feels its way along walls and nothing else
  if (v.thing.team == eye.team || world.clearSight(eye.pos, v.pos) || world.litUp(eye.team, v.pos) || world.opens(eye, v.thing)) return true;
  if (v.look->flare != glm::vec3(0)) return true;
  if (v.def->walls.empty()) return false;
  // A wall hides its own middle, so look at the side of it that is turned here.
  const glm::vec2 along = dirOf(v.thing.angle + kPi / 2), face = dirOf(v.thing.angle) * (glm::dot(dirOf(v.thing.angle), eye.pos - v.pos) < 0 ? -.35f : .35f);
  for (float at : {-1.4f, 0.f, 1.4f}) if (world.clearSight(eye.pos, v.pos + along * at + face)) return true;
  return false;
}

void Props::emit(FrameScene& scene, const World& world, int viewer, bool seeAll, glm::vec3 own, glm::vec3 other) const {
  const Fighter& eye = world.fighters()[size_t(viewer)];
  for (const ThingView& v : things_) {
    const ThingLook& k = *v.look;
    const ThingDef& d = *v.def;
    if (!seeAll && !shown(world, v, viewer)) continue;
    const float over = v.ending < 0 ? 0.f : v.why == 3 ? 0.f : saturate((v.ending - length(v)) / kDissolve);
    const float there = (1 - over) * saturate(v.age / kAppear);
    const glm::vec3 team = v.thing.team == eye.team ? own : other;
    if (v.ending < 0) {
      // Whose it is, and how far it reaches.
      const bool works = v.age >= d.arm, trap = d.trigger > 0 && !d.own && !d.anyone;
      const float wide = v.thing.extent.size, reach = d.area > 0 ? d.area * wide : trap ? d.trigger * wide + .3f : d.own && d.trigger > 0 && k.flare != glm::vec3(0) ? d.trigger * wide : 0.f;
      if (d.piercing && works && v.thing.team == eye.team) {      // listens: a wave runs outwards, again and again
        const float t = std::fmod((v.age - d.arm) / 1.6f, 1.f);
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {d.sight * v.thing.extent.size, .05f}, glm::vec4(team, .45f * there), 1});
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {d.sight * v.thing.extent.size * t, .10f + .10f * t}, glm::vec4(glm::mix(team, glm::vec3(.55f, .95f, .42f), .5f), .75f * there * (1 - t)), 1});
      }
      if (reach > 0) {
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {reach, .05f}, glm::vec4(team, (works ? .8f : .4f) * there), 1});
        scene.decals.push_back({DecalShape::Disc, v.pos, 0, {reach, 0}, glm::vec4(team, .16f * there), saturate(v.age / std::max(.01f, d.arm))});
      } else if (d.portal) scene.decals.push_back({DecalShape::Line, v.pos - glm::vec2(d.half.x * wide, 0) + dirOf(v.thing.angle) * .12f, v.thing.angle + kPi / 2, {2 * d.half.x * wide, .07f}, glm::vec4(team, .8f * there), 1});
      else if (!d.pickup && d.walls.empty() && d.half.x <= 0 && d.radius < 1 && d.loot.empty() && d.veil <= 0 && k.model >= 0)
        scene.decals.push_back({DecalShape::Ring, v.pos, 0, {d.radius + .18f, .05f}, glm::vec4(team, .8f * there), 1});
    }
    if (d.portal) {
      const float t = saturate(v.age / std::max(.05f, d.arm)), back = t - 1;
      Energy e;
      e.kind = Energy::Doorway, e.pos = ground(v.pos, .03f), e.half = doorHalf(d, v.thing.extent.size), e.angle = v.thing.angle;
      e.amount = (1 + 2.2f * back * back * back + 1.2f * back * back) * (1 - over * over), e.seed = float(v.thing.id % 23), e.special = v.linked, e.id = v.thing.id;
      e.color = glm::vec4(doorColor(v.tone) * 1.3f, 1), e.core = doorCore(v.tone) * 1.5f;
      scene.energies.push_back(e);
    } else if (k.radiant) {
      const float r = d.area * v.thing.extent.size, grow = saturate(v.age / .45f);
      Energy e;
      e.kind = Energy::Vapour, e.pos = ground(v.pos, .5f), e.half = {r * 1.34f * (.55f + .45f * std::sqrt(grow)), 1.1f}, e.seed = float(v.thing.id % 23) * 1.7f;
      e.amount = there * (.35f + .65f * grow), e.color = glm::vec4(.16f, .52f, .04f, 1), e.core = {.62f, 1.6f, .16f};
      scene.energies.push_back(e);
    }
    if (k.model < 0) continue;
    Instance i;
    i.model = k.model;
    glm::vec3 at = ground(v.pos);
    if (v.thrown && v.age < kFlight) at = arc(ground(v.from, .3f), at, saturate(v.age / kFlight));
    float size = 1;
    if (v.ending >= 0 && v.why == 3) {                // into the hands of whoever takes it
      const float t = saturate(v.ending / kTaken);
      at = glm::mix(at, ground(v.taker, 1.f), t * t), size = 1 - .7f * t;
    }
    if (const float t = saturate(v.age / std::max(.01f, d.arm)); k.drop > 0 && t < 1) at.y += k.drop * (1 - t * t);
    at.y += height(v);
    if (k.spin != 0) at.y += .05f * std::sin(v.age * 2.4f);
    i.transform = place(k, at, (k.front ? 0.f : v.thing.angle) + k.spin * v.age, size);
    i.clipA = v.now.clip, i.timeA = v.now.time;
    if (v.blend < 1) i.clipB = i.clipA, i.timeB = i.timeA, i.blend = v.blend, i.clipA = v.before.clip, i.timeA = v.before.time;
    i.dissolve = std::max(over, k.fade && !v.thrown ? 1 - saturate(v.age / kAppear) : 0.f);
    i.flash = glm::vec3(1.f, .9f, .8f) * (v.flash * v.flash * .16f);
    if (d.health > 0) i.tint = glm::vec4(glm::vec3(.62f + .38f * saturate(v.thing.health / d.health * 1.25f)), 1);     // damage shows
    i.hidden = k.hidden, i.fromAbove = !d.walls.empty();
    if (d.veil > 0 && v.thing.team == eye.team) i.tint = {1, 1, 1, .5f};      // who drew it looks through it
    if (k.storey > 0) {                          // one above the other; the newest has yet to unfold
      for (int l = 0; l < v.thing.level; ++l) {
        const bool newest = l + 1 == v.thing.level;
        const float t = newest ? saturate(v.grown / .24f) : 1.f, back = t - 1, swell = 1 + 2.2f * back * back * back + 1.2f * back * back;    // a little too large at first
        const float turn = float((l * 5) % 3 - 1) * .32f + (1 - t) * 2.6f + .03f * std::sin(v.age * 1.1f + float(l));
        const float high = (newest ? v.top : k.lift + k.storey * float(l) - v.sag * .5f) - (v.ending >= 0 ? over * over * .9f : 0.f);
        i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(v.pos, high)), v.thing.angle + k.yaw + turn, glm::vec3(0, 1, 0));
        i.transform = glm::scale(glm::rotate(i.transform, .035f * std::sin(v.age * 1.4f + 2 * float(l)), glm::vec3(1, 0, 0)), glm::vec3(k.scale * std::max(.08f, swell)));
        i.seeThrough = false;
        scene.instances.push_back(i);
      }
      continue;
    }
    i.seeThrough = d.veil <= 0 && glm::distance(v.pos, eye.pos) < 7;  // a wall never hides the player
    if (k.glow != glm::vec3(0)) scene.lights.push_back({at + glm::vec3(0, k.lift + .4f, 0), 2.6f, k.glow * (there * (.88f + .12f * std::sin(v.age * 3)))});
    scene.instances.push_back(i);
    const int rarity = v.thing.rarity;
    const ModelId under = rarity > 0 && rarity <= kRarities && v.kit->rings[rarity - 1] >= 0 ? v.kit->rings[rarity - 1] : k.under;
    if (under < 0 || (v.thrown && v.age < kFlight) || v.why == 3) continue;
    if (rarity >= Epic) scene.lights.push_back({at + glm::vec3(0, .3f, 0), 1.7f, rarityColor(rarity) * (1.1f * there)});
    i.model = under, i.clipA = i.clipB = -1, i.blend = 0, i.castShadow = false, i.flash = {}, i.tint = glm::vec4(1);
    i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(v.pos, .02f)), -.35f * k.spin * v.age, glm::vec3(0, 1, 0));
    scene.instances.push_back(i);
  }
  for (const Prop& p : props_) {
    const PropKind& def = p.def();
    if (!seeAll && p.owner != viewer && (world.def(eye.def).blind || !world.clearSight(eye.pos, p.pos))) continue;
    Instance i;
    i.model = def.model;
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), ground(p.pos, def.lift + .02f)), p.yaw + def.yaw, glm::vec3(0, 1, 0)), glm::vec3(def.scale));
    size_t at = p.step;                                  // a step without a clip keeps the last pose of the step before it
    while (at > 0 && !def.steps[at].clip) --at;
    if (!def.steps.empty() && def.steps[at].clip) {
      const ClipRef c = def.steps[at].clip;
      const float t = at != p.step || p.gone >= 0 ? c.duration * .999f : def.steps[at].seconds > c.duration ? std::fmod(p.time, c.duration) : std::min(p.time, c.duration * .999f);
      i.clipA = c.clip, i.timeA = t * def.steps[at].rate;          // the durations are already divided by it
    }
    if (p.gone >= 0) i.dissolve = saturate(p.gone / kDissolve);
    i.seeThrough = true;
    scene.instances.push_back(i);
  }
}

void Props::ghost(FrameScene& scene, const Content& content, const World::Spot& spot, bool fits) const {
  if (spot.def < 0 || spot.kind < 0) return;
  const ThingDef& d = content.defs[size_t(spot.def)].things[size_t(spot.kind)];
  const glm::vec3 color = fits ? glm::vec3(.30f, .46f, .56f) : glm::vec3(.56f, .16f, .11f);
  const float wide = spot.extent.size, reach = d.area > 0 ? d.area * wide : d.sight > 0 ? d.sight * wide : d.trigger > 0 ? d.trigger * wide + .3f : 0.f;
  if (reach > 0) scene.decals.push_back({DecalShape::Ring, spot.pos, 0, {reach, .05f}, glm::vec4(color, .7f), 1});
  if (d.glare.exists()) scene.decals.push_back({DecalShape::Cone, spot.pos, spot.angle, {d.glare.length, d.glare.halfAngle}, glm::vec4(color, .30f), 1});      // what it will see
  if (d.grid <= 0) scene.decals.push_back({DecalShape::Ring, spot.pos, 0, {std::max(.35f, d.half.x > 0 ? d.half.x : d.radius), .05f}, glm::vec4(color, .8f), 1});
  for (const Wall& w : d.walls) {
    const glm::vec2 z = dirOf(spot.angle), x(z.y, -z.x), middle = spot.pos + x * w.center.x + z * w.center.y;
    scene.decals.push_back({DecalShape::Line, middle - x * w.half.x, angleOf(x), {w.half.x * 2, w.half.y * 2 + .12f}, glm::vec4(color, .7f), 1});
  }
  const Kit* kit = content.kits[size_t(spot.def)].get();
  if (!kit || size_t(spot.kind) >= kit->things.size() || kit->things[size_t(spot.kind)].model < 0) return;
  const ThingLook& k = kit->things[size_t(spot.kind)];
  Instance i;
  i.model = k.model;
  i.transform = place(k, ground(spot.pos), spot.angle);
  const ClipRef c = k.idle ? k.idle : k.arm;
  i.clipA = c.clip, i.timeA = k.idle ? 0.f : c.duration * .999f;
  i.tint = glm::vec4(fits ? glm::vec3(.75f, .95f, 1.1f) : glm::vec3(1.2f, .5f, .4f), .42f);
  i.castShadow = false;
  scene.instances.push_back(i);
}
}
