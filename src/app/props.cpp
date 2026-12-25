#include "props.h"
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
namespace vor {
namespace {
constexpr float kGone = .55f, kGrow = .22f, kCloudLife = 6.f;
constexpr size_t kMaxProps = 96;
bool hunts(const PropKind& def) { return std::any_of(def.steps.begin(), def.steps.end(), [](const PropStep& s) { return s.speed > 0; }); }
glm::vec3 arc(glm::vec3 a, glm::vec3 b, float t) { return glm::mix(a, b, t) + glm::vec3(0, 4 * t * (1 - t) * (.5f + .16f * glm::distance(a, b)), 0); }
}

void Props::next(Prop& p) {
  p.time = 0;
  if (p.step < p.def().steps.size() && p.def().steps[p.step].last) p.gone = 0;
  else if (++p.step >= p.def().steps.size()) { p.step = p.def().steps.empty() ? 0 : p.def().steps.size() - 1; p.gone = 0; }
}

void Props::spawn(const Kit& kit, int kind, int owner, glm::vec2 pos, float yaw) {
  if (kind < 0 || kit.props[size_t(kind)].model < 0 || props_.size() >= kMaxProps) return;
  const PropKind& def = kit.props[size_t(kind)];
  int alive = 0;
  Prop* oldest = nullptr;
  for (Prop& p : props_) if (p.kit == &kit && p.kind == kind && p.owner == owner && p.gone < 0 && (p.step + 1 < def.steps.size() || def.steps.size() < 2)) { ++alive; if (!oldest) oldest = &p; }
  if (oldest && alive >= def.limit) {   // the oldest plays its last step early: a monster falls, a wall fades
    if (def.steps.size() > 1) { oldest->step = def.steps.size() - 1; oldest->time = 0; }
    else oldest->gone = 0;
  }
  if (!def.fills.empty()) for (Prop& p : props_)
    if (p.def().fills == def.fills && p.gone < 0 && glm::distance(glm::vec2(p.pos.x, p.pos.z), pos) < .5f && std::abs(std::sin(p.yaw - yaw)) < .3f) p.gone = 0;
  Prop p{};
  p.kit = &kit; p.kind = kind; p.owner = owner; p.pos = ground(pos); p.yaw = yaw; p.gone = -1;
  props_.push_back(p);
}
void Props::lob(const Kit& kit, const Lob& l, int owner, glm::vec3 from, glm::vec3 to) { lobs_.push_back({&kit, l, owner, from, to}); }

ModelId Props::grab(glm::vec2 from, float reach) {
  Prop* best = nullptr;
  const auto away = [&](const Prop& p) { return glm::distance(from, glm::vec2(p.pos.x, p.pos.z)); };
  for (Prop& p : props_) if (p.def().spin != 0 && p.gone < 0 && away(p) < reach && (!best || away(p) < away(*best))) best = &p;
  if (!best) return -1;
  best->gone = 0;
  return best->def().model;
}
void Props::prompt(const Kit& kit, const Prompt& ask, int owner) {
  for (Prop& p : props_)
    if (p.kit == &kit && p.kind == ask.prop && p.owner == owner && p.gone < 0 && ask.step < p.def().steps.size() && p.step != ask.step) { p.step = ask.step; p.time = 0; }
}

void Props::update(float dt, const World& world, Effects& effects) {
  struct Drop { const Kit* kit; int kind, owner; glm::vec3 from, to; };
  std::vector<Drop> drops;
  for (Prop& p : props_) {
    const PropKind& def = p.def();
    p.age += dt; p.time += dt;
    if (p.gone >= 0) { p.gone += dt; continue; }
    for (size_t i = 0; i < def.loot.size() && i < 32; ++i) if (p.age >= def.loot[i].at && !(p.looted >> i & 1)) {
      p.looted |= 1u << i;
      const float spread = def.loot.size() > 1 ? (float(i) / float(def.loot.size() - 1) - .5f) * 2.4f : 0.f;
      const glm::vec2 out = dirOf(p.yaw + spread) * rng_.range(1.25f, 1.6f);
      drops.push_back({p.kit, def.loot[i].prop, p.owner, p.pos + glm::vec3(0, .45f, 0), p.pos + ground(out)});
    }
    if (def.steps.empty()) { p.gone = 0; continue; }
    const PropStep& s = def.steps[p.step];
    if (def.follow) p.pos = ground(world.fighters()[size_t(p.owner)].pos);
    const Fighter* prey = nullptr;
    const glm::vec2 at(p.pos.x, p.pos.z);
    for (const Fighter& f : world.fighters())
      if (f.team != world.fighters()[size_t(p.owner)].team && f.act != Act::Dead && (!prey || glm::distance(f.pos, at) < glm::distance(prey->pos, at))) prey = &f;
    const glm::vec2 to = prey ? prey->pos - at : glm::vec2(0);
    const float gap = prey ? glm::length(to) - world.def(prey->def).radius : 1e9f;
    if (gap < s.until) { next(p); continue; }
    if (prey && hunts(def) && p.step > 0 && p.step + 1 < def.steps.size()) p.yaw = lerpAngle(p.yaw, angleOf(safeDir(to, dirOf(p.yaw))), damp(s.speed > 0 ? 6.f : 3.f, dt));
    if (s.speed > 0) {
      const glm::vec2 stepTo = at + safeDir(to, dirOf(p.yaw)) * s.speed * dt;
      if (gap - def.radius < .35f || world.blocked(at, stepTo, std::min(def.radius, .6f))) { next(p); continue; }
      p.pos = ground(stepTo);
    }
    if (p.time >= (s.seconds > 0 ? s.seconds : s.clip.duration)) next(p);
  }
  for (const Drop& d : drops) { Lob l; l.model = d.kit->props[size_t(d.kind)].model; l.prop = d.kind; l.flight = .5f; lob(*d.kit, l, d.owner, d.from, d.to); }
  for (size_t i = 0; i < lobs_.size(); ++i) {
    Flight& f = lobs_[i];
    f.age += dt;
    if (f.age < f.lob.flight) continue;
    const glm::vec2 at(f.to.x, f.to.z);
    if (f.lob.prop >= 0) spawn(*f.kit, f.lob.prop, f.owner, at, angleOf({f.to.x - f.from.x, f.to.z - f.from.z}));
    if (f.lob.smoke) clouds_.push_back({at});
  }
  std::erase_if(lobs_, [](const Flight& f) { return f.age >= f.lob.flight; });
  for (Cloud& c : clouds_) {
    c.age += dt;
    for (c.debt += dt * 26 * saturate((kCloudLife - 1.5f - c.age) * 2); c.debt >= 1; c.debt -= 1) effects.smoke(c.pos, saturate(c.age / .8f));
  }
  std::erase_if(clouds_, [](const Cloud& c) { return c.age >= kCloudLife; });
  std::erase_if(props_, [](const Prop& p) { return p.gone >= kGone; });
}

void Props::emit(FrameScene& scene, const World& world, int viewer, bool seeAll, bool quiet) const {
  const Fighter& eye = world.fighters()[size_t(viewer)];
  const auto shown = [&](int owner, glm::vec3 pos) { return seeAll || owner == viewer || world.clearSight(eye.pos, {pos.x, pos.z}); };
  for (const Prop& p : props_) {
    const PropKind& def = p.def();
    if (!shown(p.owner, p.pos) || (quiet && hunts(def))) continue;
    Instance i;
    i.model = def.model;
    const float bob = def.spin != 0 ? .06f * std::sin(p.age * 2.4f) : 0;
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), p.pos + glm::vec3(0, def.lift + bob, 0)), p.yaw + def.yaw + def.spin * p.age, glm::vec3(0, 1, 0)), glm::vec3(def.scale));
    // A step without a clip keeps the last pose of the step before it.
    size_t at = p.step;
    while (at > 0 && !def.steps[at].clip) --at;
    if (!def.steps.empty() && def.steps[at].clip) {
      const ClipRef c = def.steps[at].clip;
      const bool rests = at != p.step || p.gone >= 0;
      const float rate = def.steps[at].rate;                 // the durations are already divided by it
      i.clipA = c.clip;
      i.timeA = rate * (rests ? c.duration * .999f : p.time > c.duration && def.steps[at].seconds > c.duration ? std::fmod(p.time, c.duration) : std::min(p.time, c.duration * .999f));
      if (at > 0 && !rests && p.time < .14f && def.steps[at - 1].clip) {      // ease into the step
        const ClipRef before = def.steps[at - 1].clip;
        const float length = def.steps[at - 1].seconds;
        i.clipB = i.clipA; i.timeB = i.timeA; i.blend = p.time / .14f;
        i.clipA = before.clip; i.timeA = def.steps[at - 1].rate * (length > 0 ? std::fmod(length, before.duration) : before.duration * .999f);
      }
    } else i.dissolve = 1 - saturate(p.age / kGrow);
    if (p.gone >= 0) i.dissolve = saturate(p.gone / kGone);
    i.seeThrough = glm::distance(glm::vec2(p.pos.x, p.pos.z), eye.pos) < 7;     // a wall or a monster never hides the player
    if (def.glow != glm::vec3(0)) {
      const float k = (1 - i.dissolve) * (.85f + .15f * std::sin(p.age * 3));
      scene.lights.push_back({p.pos + glm::vec3(0, def.lift + .5f, 0), 2.4f + def.radius, def.glow * k});
    }
    if (const PropStep* s = def.steps.empty() ? nullptr : &def.steps[p.step]; s && s->area > 0) {
      const float k = (1 - i.dissolve) * saturate(p.time * 4);
      scene.decals.push_back({DecalShape::Disc, {p.pos.x, p.pos.z}, 0, {s->area, 0}, glm::vec4(s->light * .3f, .3f * k), 1});
      scene.decals.push_back({DecalShape::Ring, {p.pos.x, p.pos.z}, 0, {s->area, .05f}, glm::vec4(s->light, .8f * k), 1});
      scene.lights.push_back({p.pos + glm::vec3(0, .9f, 0), s->area * 1.3f, s->light * k});
    }
    scene.instances.push_back(i);
    if (def.under < 0) continue;
    i.model = def.under; i.clipA = i.clipB = -1; i.castShadow = false;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), p.pos + glm::vec3(0, .02f, 0)), -.35f * def.spin * p.age, glm::vec3(0, 1, 0));
    scene.instances.push_back(i);
  }
  if (quiet) return;
  for (const Flight& f : lobs_) {
    const float t = saturate(f.age / f.lob.flight);
    const glm::vec3 pos = arc(f.from, f.to, t);
    if (f.lob.model < 0 || !shown(f.owner, pos)) continue;
    Instance i;
    i.model = f.lob.model;
    i.transform = glm::rotate(glm::translate(glm::mat4(1), pos), t * 9.f, glm::normalize(glm::vec3(f.to.z - f.from.z, .001f, f.from.x - f.to.x)));
    scene.instances.push_back(i);
  }
}
}
