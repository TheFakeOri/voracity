#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include "effects.h"
#include "game.h"
#include "mathx.h"
// What the items of the fifth tier put into the world or do to somebody, as one sees it. The rules are in src/sim/relics.cpp.
namespace vor {
namespace {
const glm::vec3 kRain(.30f, .36f, .44f), kIce(.42f, .58f, .68f), kRoot(.16f, .10f, .06f), kSap(.46f, .20f, .13f), kBrass(.70f, .50f, .22f), kPale(.56f, .68f, .70f), kHexThread(.40f, .24f, .42f);
}

void Game::relics(FrameScene& scene) const {
  const World& w = *world_;
  const auto& fighters = w.fighters();
  const int own = w.shop().relics;
  const auto ring = [&](glm::vec2 at, float radius, float wide, glm::vec3 color, float strong, float fill = 1) { scene.decals.push_back({DecalShape::Ring, at, 0, {radius, wide}, glm::vec4(color, strong), fill}); };
  const auto disc = [&](glm::vec2 at, float radius, glm::vec3 color, float strong) { scene.decals.push_back({DecalShape::Disc, at, 0, {radius, 0}, glm::vec4(color, strong), 1}); };
  const auto wavy = [&](glm::vec3 from, glm::vec3 to, glm::vec3 color, float wide, float strong, float bend, float seed) {
    Trail t;
    t.color = glm::vec4(color, strong);
    const glm::vec3 way = to - from, side = glm::vec3(way.z, 0, -way.x) / std::max(.01f, glm::length(way));
    for (int n = 0; n <= 16; ++n) {
      const float s = float(n) / 16, loose = 4 * s * (1 - s);
      t.points.push_back(glm::vec4(from + way * s + side * (bend * loose * std::sin(s * 11 + seed)), wide * (.6f + .4f * loose)));
    }
    scene.trails.push_back(std::move(t));
  };
  if (own >= 0) for (const Thing& t : w.things()) {
    if (t.gone || t.def != own || t.owner < 0) continue;
    const ThingDef& k = w.kind(t);
    const TrickDef* trick = nullptr;
    for (const ItemDef& d : w.shop().items) if (d.trick.thing == t.kind) trick = &d.trick;
    if (!trick) continue;
    const Trick kind = trick->kind;
    const bool mine = t.team == me().team;
    if (!mine && !inView(t.pos) && kind != Trick::Storm && kind != Trick::Ring) continue;
    const float grown = saturate(t.age / std::max(.15f, k.arm)), left = saturate((k.life - t.age) / .35f), there = grown * left;
    const glm::vec3 team = colorOf(fighters[size_t(kind == Trick::Doll && t.by >= 0 ? t.by : t.owner)]);
    switch (kind) {
      case Trick::Storm: {
        const float reach = trick->does.radius * t.extent.size;
        disc(t.pos, reach * 1.05f, {.02f, .025f, .035f}, .50f * there), ring(t.pos, reach, .07f, team, .8f * there, saturate((k.life - t.age) / k.life));
        for (int n = 0; n < 3; ++n) {                    // heaped up, each part drifting a little
          const float a = float(n) * 2.1f + time_ * .35f;
          Energy e;
          e.kind = Energy::Vapour, e.pos = ground(t.pos + dirOf(a) * reach * .32f, 3.9f + .22f * float(n)), e.half = {reach * (1.05f - .12f * float(n)), .9f}, e.seed = float(t.id % 17) + float(n) * 3.7f;
          e.amount = 1.25f * there, e.color = glm::vec4(.05f, .06f, .08f, 1), e.core = kRain * .8f;
          scene.energies.push_back(e);
        }
        for (int n = 0; n < 16; ++n) {                   // rain
          const float seed = float(n) * 1.37f + float(t.id), fall = std::fmod(time_ * 2.6f + seed * .61f, 1.f);
          Particle p;
          p.pos = ground(t.pos + dirOf(seed * 2.4f) * reach * std::sqrt(std::fmod(seed * .37f, 1.f)), 2.9f * (1 - fall)), p.vel = {0, -9, 0}, p.size = .022f, p.stretch = .05f, p.color = glm::vec4(kRain * 1.5f, .55f * there);
          scene.particles.push_back(p);
        }
        break;
      }
      case Trick::Eclipse: {
        disc(t.pos, k.area, {.03f, .06f, .10f}, .50f * there), ring(t.pos, k.area, .07f, team, .85f * there, saturate((k.life - t.age) / k.life));
        for (int n = 0; n < 9; ++n) scene.decals.push_back({DecalShape::Line, t.pos + dirOf(float(n) * 2 * kPi / 9 + .3f) * k.area * .35f, float(n) * 2 * kPi / 9 + .3f + .2f * std::sin(float(n) * 5), {k.area * .55f * grown, .05f}, glm::vec4(kIce, .35f * there), 1});      // frost creeps outwards
        const glm::vec3 at = ground(t.pos, 2.7f + .08f * std::sin(time_ * 1.7f));
        Energy e;
        e.kind = Energy::Orb, e.pos = at, e.half = glm::vec2(.85f * there), e.amount = there, e.seed = 5, e.color = glm::vec4(.012f, .016f, .024f, 1), e.core = kIce * .9f;
        scene.energies.push_back(e);
        scene.lights.push_back({at - glm::vec3(0, .8f, 0), k.area * 1.4f, kIce * (1.1f * there)});
        for (int n = 0; n < 12; ++n) {
          const float seed = float(n) * 1.91f, fall = std::fmod(time_ * .35f + seed * .43f, 1.f);
          Particle p;
          p.pos = ground(t.pos + dirOf(seed * 2.4f + time_ * .3f) * k.area * (.2f + .75f * std::fmod(seed * .31f, 1.f)), 2.2f * (1 - fall)), p.size = .03f, p.color = glm::vec4(kIce * 1.4f, .7f * there * std::sin(fall * kPi));
          scene.particles.push_back(p);
        }
        break;
      }
      case Trick::Ring: {
        if (content_.relicWall < 0) break;
        const float back = 1 - grown, high = 1 - back * back;
        for (size_t n = 0; n < k.walls.size(); ++n) {
          const Wall& each = k.walls[n];
          const glm::vec2 z = dirOf(t.angle), x(z.y, -z.x), at = t.pos + x * each.center.x + z * each.center.y;
          Instance i;
          i.model = content_.relicWall, i.fromAbove = true, i.seeThrough = glm::distance(at, me().pos) < 6;
          i.transform = glm::translate(glm::mat4(1), ground(at, -2.6f * (1 - high * left)));
          i.transform = glm::scale(glm::rotate(i.transform, t.angle + each.angle + (n & 1 ? kPi : 0.f), glm::vec3(0, 1, 0)), glm::vec3(each.half.x / 1.98f, each.height / 3.1f * (.94f + .06f * std::sin(float(n) * 2.3f)), .75f));
          i.rim = team * .05f;
          scene.instances.push_back(i);
        }
        ring(t.pos, k.area + .05f, .05f, team, .6f * there, saturate((k.life - t.age) / k.life));
        break;
      }
      case Trick::Tree: {
        if (content_.relicTree >= 0) {
          const float back = grown - 1, swell = 1 + 2.2f * back * back * back + 1.2f * back * back, hurt = k.health > 0 ? 1 - saturate(t.health / k.health) : 0.f;
          Instance i;
          i.model = content_.relicTree, i.fromAbove = true, i.seeThrough = glm::distance(t.pos, me().pos) < 5;
          i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), ground(t.pos)), float(t.id) * 1.7f, glm::vec3(0, 1, 0)), glm::vec3(.52f, .46f, .52f) * std::max(.05f, swell * left));
          i.tint = glm::vec4(glm::mix(glm::vec3(1.05f, .72f, .62f), glm::vec3(.5f, .36f, .33f), hurt), 1), i.flash = glm::vec3(1.f, .8f, .7f) * (.12f * saturate(1 - t.since / .15f));
          scene.instances.push_back(i);
        }
        const float beat = std::pow(std::max(0.f, std::sin(time_ * 5)), 6.f);
        scene.lights.push_back({ground(t.pos, .9f), 3.2f, kSap * (there * (1.2f + 1.3f * beat))});
        ring(t.pos, trick->range, .06f, team, .65f * there, saturate((k.life - t.age) / k.life)), disc(t.pos, trick->range, kSap, .07f * there);
        for (int n = 0; n < 7; ++n) { const float a = float(n) * 2 * kPi / 7 + float(t.id); wavy(ground(t.pos + dirOf(a) * .2f, .07f), ground(t.pos + dirOf(a) * (1.3f + .5f * std::sin(float(n) * 2.7f)) * grown, .02f), kRoot, .07f, .95f * there, .14f, float(n)); }
        for (const Fighter& f : fighters) for (const Status& s : f.lasting) if (w.lasting(s.kind).root && s.by == t.owner && !trick->does.apply.empty() && s.kind == trick->does.apply[0].index && inView(f.pos))
          for (int n = 0; n < 3; ++n) wavy(ground(t.pos, .06f), ground(views_[size_t(f.id)].pos + dirOf(float(n) * 2.1f) * .35f, .06f + .25f * float(n)), kRoot * 1.3f, .085f, saturate(s.left / .2f), .3f, float(n) * 2 + 1);
        for (const Fighter& f : fighters) if (f.team == t.team && f.act != Act::Dead && f.brain != Brain::Creature && glm::distance(f.pos, t.pos) < trick->range && f.health < w.most(f) - .5f) wavy(ground(t.pos, 1.2f), ground(views_[size_t(f.id)].pos, 1.f), kSap * 1.4f, .02f, .5f * there, .15f, time_ * 3);
        break;
      }
      case Trick::Doll: {
        const Fighter& f = fighters[size_t(t.owner)];
        const CharacterLook& look = content_.looks[size_t(f.self)];
        const Kit* kit = content_.kits[size_t(f.self)].get();
        const float shake = .22f * saturate(1 - t.since / .35f) * std::sin(time_ * 45);
        Instance i;
        i.model = look.model;
        if (size_t(f.id) < worn_.size()) i.dye = dyeOf(worn_[size_t(f.id)].dye);
        i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(t.pos, .25f + .04f * std::sin(time_ * 2.2f))), t.angle + look.yaw + .25f * std::sin(time_ * 1.3f), glm::vec3(0, 1, 0));
        i.transform = glm::scale(glm::rotate(i.transform, shake + .10f * std::sin(time_ * 1.9f), glm::vec3(0, 0, 1)), glm::vec3(look.scale * .58f * (.4f + .6f * saturate(t.age / .2f)) * (.3f + .7f * left)));
        if (kit && !kit->stances.empty() && kit->stances.front().idle) i.clipA = kit->stances.front().idle.clip, i.timeA = 0;      // nothing in it moves by itself
        if (kit) i.hidden = kit->hidden;
        i.tint = {.66f, .56f, .46f, 1}, i.rim = team * .10f, i.seeThrough = true, i.flash = glm::vec3(1.f, .8f, .7f) * (.14f * saturate(1 - t.since / .15f));
        scene.instances.push_back(i);
        ring(t.pos, k.radius + .25f, .07f, team, .9f * left, saturate((k.life - t.age) / k.life)), disc(t.pos, k.radius + .25f, kHexThread * .4f, .5f * left);
        if (f.act != Act::Dead && (mine || f.id == me_) && (f.id == me_ || views_[size_t(f.id)].seen > .5f)) {
          const glm::vec2 to = views_[size_t(f.id)].pos;
          for (int n = 0; n < 2; ++n) wavy(ground(t.pos, .8f), ground(to, 1.1f), kHexThread * (1.3f + 1.7f * saturate(1 - t.since / .35f)), .035f, .9f * left, .25f, time_ * 2 + float(n) * 3);
        }
        break;
      }
      default: break;
    }
  }
  for (size_t n = 0; n < views_.size(); ++n) {
    const Fighter& f = fighters[n];
    const FighterView& v = views_[n];
    if (f.act == Act::Dead || absent(f)) continue;
    const float r = w.def(f.def).radius;
    for (int k = 0; k < kItems; ++k) {
      const ItemDef* d = w.item(f, k);
      const float left = f.itemTime[k];
      if (!d || left <= 0) continue;
      const TrickDef& t = d->trick;
      if (t.kind == Trick::Bell && f.itemMate[k] > 0) {
        const size_t whom = size_t(f.itemMate[k] - 1);
        const FighterView& o = views_[whom];
        if (o.seen <= 0 || fighters[whom].act == Act::Dead) continue;
        const float pace = 2 + 6 * saturate(1 - left / t.time), high = content_.looks[size_t(fighters[whom].def)].height + 1.5f;      // it swings faster and faster
        if (content_.relicBell >= 0) {
          Instance i;
          i.model = content_.relicBell;
          i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(o.pos, high + .55f)), .45f * std::sin(time_ * pace), glm::vec3(0, 0, 1));
          i.transform = glm::scale(i.transform, glm::vec3(1.35f)), i.tint = {1.3f, 1.3f, 1.3f, o.seen}, i.castShadow = false, i.rim = kBrass * .25f;
          scene.instances.push_back(i);
        }
        ring(o.pos, r * 1.5f + .45f, .10f, kBrass, .95f * o.seen, left / t.time);
      } else if (t.kind == Trick::Ghost && v.seen > 0) {
        ring(v.pos, r * 1.5f + .30f, .12f, {.60f, .12f, .10f}, .9f * v.seen, left / t.time), ring(v.pos, r * 1.5f + .48f, .10f, kPale, .95f * v.seen, saturate(f.itemTally[k] / t.amount));      // the time that is left, and how near it is to coming back
        scene.lights.push_back({ground(v.pos, 1.f), 2.8f, kPale * (1.2f * v.seen)});
      } else if (t.kind == Trick::Walk && (f.team == me().team)) {
        ring(v.pos, r * 1.5f + .30f, .09f, {.40f, .34f, .52f}, .9f, left / t.time);
        for (const Fighter& o : fighters) if (o.id < 64 && (f.trod >> unsigned(o.id) & 1) && views_[size_t(o.id)].seen > .3f) ring(views_[size_t(o.id)].pos, .85f, .09f, {.40f, .34f, .52f}, .9f);      // whom it will strike
      } else if (t.kind == Trick::Debt && v.seen > 0) {
        ring(v.pos, r * 1.5f + .34f, .09f, kBrass, .9f * v.seen, left / t.time);
        for (int m = 0; m < 2; ++m) scene.decals.push_back({DecalShape::Line, v.pos, time_ * (m ? 9.f : 1.6f), {r * 1.5f + (m ? .30f : .10f), m ? .05f : .08f}, glm::vec4(kBrass, .8f * v.seen), 1});      // the hands of a clock that has gone mad
      }
    }
  }
}

bool Game::relicEvent(const Event& e, bool shown) {
  const World& w = *world_;
  if (e.kind == EventKind::Placed || e.kind == EventKind::Sprung || e.kind == EventKind::Gone) {
    if (!e.fx.starts_with("relic_")) return false;
    if (!inView(e.pos) && e.fighter != me_) return true;
    const bool starts = e.kind == EventKind::Placed, over = e.kind == EventKind::Gone;
    if (e.fx == "relic_storm" && e.kind == EventKind::Sprung) {
      const FxStyle bolt = styleFor("steel_stormcaller", EffectKind::AreaBurst, {.62f, .72f, .82f});
      for (const Thing& t : w.things()) if (t.id == e.other) for (const Fighter& o : w.fighters())
        if (o.team != t.team && o.act != Act::Dead && glm::distance(o.pos, t.pos) < t.extent.size * 2.6f) {
          const glm::vec2 foot = views_[size_t(o.id)].pos, top = t.pos + (foot - t.pos) * .3f;
          effects_.ray(ground(top, 3.1f), ground(glm::mix(top, foot, .5f) + dirOf(time_ * 7) * .4f, 1.9f), bolt), effects_.ray(ground(glm::mix(top, foot, .5f) + dirOf(time_ * 7) * .4f, 1.9f), ground(foot, .1f), bolt);
          effects_.thud(foot, .5f);
        }
      camera_.shake(.10f * nearness(e.pos));
    } else if (e.fx == "relic_tree" && e.kind == EventKind::Sprung) effects_.thud(e.pos, .8f);
    else if (e.fx == "relic_tree" && over) effects_.rubble(e.pos, e.dir, .6f, {.20f, .13f, .08f});
    else if (e.fx == "relic_rampart") { for (int n = 0; n < 8; ++n) effects_.thud(e.pos + dirOf(float(n) * kPi / 4) * 5.2f, 1.1f); camera_.shake((starts ? .35f : .15f) * nearness(e.pos)); }
    else if (e.fx == "relic_doll") effects_.aura(e.pos, kHexThread);
    else if (e.fx == "relic_self" && over) effects_.sinks(e.pos, {.16f, .16f, .18f});
    else if (e.fx == "relic_sun" && over) effects_.aura(e.pos, kIce);
    return true;
  }
  const ItemDef& d = w.shop().items[size_t(e.item)];
  const Fighter& f = w.fighters()[size_t(e.fighter)];
  const auto over = [&](const Fighter& o) { return ground(o.id == f.id ? e.pos : views_[size_t(o.id)].pos, content_.looks[size_t(o.def)].height + 1.1f); };
  const FxStyle style = styleFor(d.trick.does.fx, EffectKind::AreaBurst, w.def(f.def).color);
  switch (d.trick.kind) {
    case Trick::Dice: {
      static constexpr const char* kFaces[] = {"", "1 - slower", "2 - shield", "3 - shield", "4 - health", "5 - stronger", "6 - once more"};
      if (shown && e.pick >= 1 && e.pick <= 6) { hud_.word(over(f), kFaces[e.pick], e.pick > 1); if (e.pick > 1) effects_.aura(e.pos, kBrass); }
      return true;
    }
    case Trick::Bell:
      if (e.pick != 1 || e.other < 0 || views_[size_t(e.other)].seen <= 0) return true;
      effects_.toll(views_[size_t(e.other)].pos, 3.5f, styleFor("steel_last_bell", EffectKind::AreaBurst, kBrass)), camera_.shake(.25f * nearness(views_[size_t(e.other)].pos));
      hud_.word(over(w.fighters()[size_t(e.other)]), "The bell tolls", e.fighter == me_);
      return true;
    case Trick::Ghost:
      if (!shown) return true;
      if (e.pick != 1) { effects_.vanish(e.pos, kPale, e.fighter == me_), hud_.word(over(f), e.fighter == me_ ? "Hit them to come back" : "Ghost", f.team == me().team); return true; }
      effects_.respawn(e.pos, style), effects_.aura(e.pos, kPale), hud_.word(over(f), "Back alive", f.team == me().team);
      return true;
    case Trick::Walk:
      if (e.pick == 1 && inView(e.pos)) effects_.revealed(e.pos, {.40f, .34f, .52f}), effects_.burst(e.pos, 1.4f, style);
      else if (shown) effects_.vanish(e.pos, {.40f, .34f, .52f}, e.fighter == me_);
      return e.pick == 1;
    case Trick::Debt: if (shown && e.pick == 1) hud_.word(over(f), "The debt is due", false); return e.pick == 1;
    case Trick::Twin: if (shown) effects_.dashStart(e.pos, e.dir, style); return false;
    default: return false;
  }
}
}  // namespace vor
