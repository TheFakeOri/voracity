#include "court_view.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include "effects.h"
#include "game.h"
#include "look.h"
#include "mathx.h"
#include "sounds.h"
// What one sees of somebody nobody should look at: the script and its cards, the meter around the feet of whoever has looked, copies that aren't there, the mask,
// and clothes that stand by themselves. The rules are in src/sim/court.cpp.
namespace vor {
namespace {
const glm::vec3 kSallow(.80f, .62f, .20f), kPallid(.86f, .82f, .72f), kInkwell(.10f, .085f, .06f);      // his robes, his mask, and what is behind it
}
namespace court_view {
using namespace tone;
namespace {
constexpr float kWide = 112, kHigh = 134, kGap = 10, kTop = 574;           // on a screen of 1600 x 900
constexpr std::pair<int, const char*> kKeys[] = {{Skill, "1"}, {Skill2, "2"}, {Skill3, "3"}, {Dash, "Space"}, {Ult, "R"}};
struct Page { int slots[kInputSlots]{}; const char* keys[kInputSlots]{}; int count = 0; };
Page pageOf(const World& w, const Fighter& f) {
  Page p;
  if (f.scripting <= 0 || f.scriptFor < 0) return p;
  for (const auto& [slot, key] : kKeys) if (w.scriptable(w.fighters()[size_t(f.scriptFor)], slot)) p.slots[p.count] = slot, p.keys[p.count++] = key;
  return p;
}
Box card(int i, int of) { return {{800 - (float(of) * (kWide + kGap) - kGap) / 2 + float(i) * (kWide + kGap), kTop}, {kWide, kHigh}}; }
}
int cardAt(glm::vec2 ndc, float aspect, const World& w, const Fighter& f) {
  const float k = std::min(aspect * 900 / 1600, 1.f);                       // see menuScale
  const glm::vec2 at(800 + ndc.x * 450 * aspect / k, 450 - ndc.y * 450 / k);
  const Page p = pageOf(w, f);
  for (int i = 0; i < p.count; ++i) if (card(i, p.count).grown(kGap / 2).has(at)) return p.slots[i];      // no gaps between them: a click in one would be a shot
  return 0;
}
void draw(Ui& over, const Content& content, const World& w, const Fighter& f, float time, glm::vec2 pointer, const std::string& whom) {
  const Page p = pageOf(w, f);
  if (p.count == 0) return;
  const CourtDef& c = w.def(f.self).court;
  const Fighter& other = w.fighters()[size_t(f.scriptFor)];
  const CharacterDef& d = w.def(other.def);
  const CharacterLook& look = content.looks[size_t(other.def)];
  const glm::vec2 screen = over.room * over.k;
  Ui ui(over.s, screen, menuScale(screen));
  ui.layer();
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  const float since = c.choose - f.scripting, beat = .5f + .5f * std::sin(time * 6);
  ui.alpha = ease(since / .14f);
  const float half = (float(p.count) * (kWide + kGap) - kGap) / 2 + 26;
  const glm::vec4 paper(.80f, .72f, .52f, 1), ink(.13f, .10f, .07f, 1);
  // A sheet of dark cloth behind it, no larger than it has to be: the fight goes on.
  const Box sheet{{800 - half, kTop - 62}, {2 * half, kHigh + 104}};
  ui.soft(sheet, with(kInk, .55f), 30, 10);
  ui.shade(sheet, {.075f, .062f, .040f, .93f}, {.030f, .027f, .024f, .93f}, {0, 1}, 6);
  ui.frame(sheet, with(kBrass, .45f), 1, 6);
  const std::string title = "What may " + (whom.empty() ? d.name : whom) + " not do?";
  Letters l{27, kBone, kTitle, .03f, 1};
  l.size *= std::min(1.f, (2 * half - 40) / Ui::width(title, l));
  ui.text({800, kTop - 36}, title, l);
  const float left = saturate(f.scripting / std::max(.01f, c.choose)), wide = 2 * half - 52;
  ui.rect({{800 - wide / 2 - 2, kTop - 16}, {wide + 4, 6}}, with(kInk, .9f), 3);
  ui.shade({{800 - wide / 2, kTop - 15}, {wide * left, 4}}, kBrass, f.scripting < 1 ? kBad : kGlow, {1, 0}, 1);
  const glm::vec2 at = pointer / ui.k - ui.origin / ui.k;
  for (int i = 0; i < p.count; ++i) {
    const int s = p.slots[i], pick = w.choice(other, s);
    const AbilityDef& a = d.ability(s, pick);
    const bool on = pointer.x >= 0 && card(i, p.count).grown(kGap / 2).has(at);
    const float in = ease((since - .03f * float(i)) / .20f);
    Box b = card(i, p.count);
    b.pos.y += 26 * (1 - in) - (on ? 7.f : 0.f);
    ui.alpha = in;
    if (on) ui.soft(b, with(kGlow, .30f + .08f * beat), 18, 4);
    ui.soft(b, with(kInk, .7f), 8, 4);
    ui.shade(b, paper, paper * glm::vec4(.78f, .74f, .66f, 1), {0, 1}, 4);      // a page of the play
    const Box art{{b.mid().x - 34, b.pos.y + 10}, {68, 68}};
    ui.rect(art.grown(3), ink, 4);
    ui.picture(look.iconOf(s, pick), art, on ? glm::vec4(1) : glm::vec4(.86f, .86f, .86f, 1), 3);
    if (on) ui.leaning({{art.mid().x - 5, art.pos.y + 7}, {10, art.size.y - 14}}, with(kInk, .8f), art.size.x - 16), ui.leaning({{art.mid().x - 3.5f, art.pos.y + 8}, {7, art.size.y - 16}}, kBad, art.size.x - 18);      // struck out
    ui.frame(b, on ? kGlow : with(ink, .55f), on ? 2.5f : 1.f, 4);
    Letters name{17, ink, kNarrow, .01f, 1, 0};
    const std::vector<std::string> lines = Ui::wrap(a.name, kWide - 12, name);
    if (lines.size() > 1) for (size_t n = 0; n < 2; ++n) ui.text({b.mid().x, b.pos.y + 89 + 15 * float(n)}, n == 1 && lines.size() > 2 ? Ui::fit(lines[1] + " " + lines[2], kWide - 10, name) : lines[n], {15, ink, kNarrow, .01f, 1, 0});
    else name.size *= std::min(1.f, (kWide - 12) / Ui::width(a.name, name)), ui.text({b.mid().x, b.pos.y + 95}, a.name, name);
    ui.key({b.mid().x - Ui::keyWidth(p.keys[i], 20) / 2, b.bottom() - 15}, p.keys[i], 20);
  }
  ui.alpha = ease(since / .3f);
  ui.text({800, kTop + kHigh + 24}, controllerPrompts() ? "Press the button of the one you forbid" : "Press its key or click on it. Doing it anyway will hurt", {16, kDim, kNarrow, .03f, 1});
}
}  // namespace court_view

// ---- what happens
void Game::playhouse(const Event& e, bool shown) {
  const auto& fighters = world_->fighters();
  const Fighter& f = fighters[size_t(e.fighter)];
  const bool there = e.other >= 0 && size_t(e.other) < fighters.size(), mine = e.fighter == me_, me = e.other == me_;
  const auto above = [&](const Fighter& o) { return ground(views_[size_t(o.id)].pos, content_.looks[size_t(o.def)].height + 1.35f); };
  const FxStyle style = styleFor("aldane", EffectKind::AreaBurst, kSallow);
  switch (e.kind) {
    case EventKind::Maddened:                    // fighter is who has seen too much
      if (shown) hud_.word(above(f), e.pick >= 2 ? "Act II" : "Act I", !mine), effects_.madness(views_[size_t(f.id)].pos, kSallow, .45f * float(e.pick));
      if (mine) hud_.note(e.pick >= 2 ? "Act II: he isn't where you see him, and your eyes begin to lie" : "Act I: not every one of them is real, and magic hurts you more. Look away", kPallid), camera_.shake(.10f * float(e.pick)), jolt_ = std::max(jolt_, e.pick >= 2 ? .85f : .6f);
      break;
    case EventKind::Entranced:
      if (shown) hud_.word(above(f), "Act III", !mine), effects_.madness(views_[size_t(f.id)].pos, kSallow, 1.3f);
      if (mine) hud_.note("Act III: the mask is off. Believe nothing on this screen", kPallid), jolt_ = 1, surge_ = 1, wrench_ = 1;
      camera_.shake((mine ? .45f : .25f) * nearness(f.pos));
      break;
    case EventKind::Woken: if (mine) hud_.note("The mask is on again. What you see is true", kPallid); break;
    case EventKind::Shelved: if (mine) hud_.word(above(f), "Nothing written"); break;
    case EventKind::Scripted: {
      if (!there) break;
      const Fighter& whom = fighters[size_t(e.other)];
      const std::string what = world_->def(whom.def).ability(e.pick, world_->choice(whom, e.pick)).name;
      if (me) hud_.note("Not in the script: " + what, {.95f, .52f, .36f}), camera_.shake(.15f), jolt_ = std::max(jolt_, .4f);
      if (shown || inView(whom.pos)) effects_.madness(views_[size_t(whom.id)].pos, kPallid, .5f), hud_.word(above(whom), me || mine ? ("No " + what).c_str() : "Scripted", mine);
      break;
    }
    case EventKind::OffScript:                   // other has done it anyway
      if (!there) break;
      if (me || inView(e.pos)) effects_.burst(e.pos, 1.2f, style), hud_.word(above(fighters[size_t(e.other)]), "Off script", mine);
      camera_.shake((me ? .4f : .2f) * nearness(e.pos));
      if (me) jolt_ = std::max(jolt_, .7f);
      break;
    case EventKind::Beheld:
      if (shown) effects_.sendBack(e.pos + safeDir(e.dir, {0, 1}) * .7f, safeDir(e.dir, {0, 1}), styleFor("pallid", EffectKind::MeleeCone, kPallid));
      if (there && inView(fighters[size_t(e.other)].pos)) effects_.madness(views_[size_t(e.other)].pos, kPallid, .5f);
      if (me) jolt_ = std::max(jolt_, .5f);
      break;
    default: break;
  }
}

// Only the player's own screen lies, and only while there is something to win.
float Game::lied() const {
  const Fighter& me = this->me();
  if (replaying() || posing() || eye_ != me_ || me.act == Act::Dead || world_->phase() != Phase::Fighting) return 0;
  const CourtDef* c = world_->court(me);
  return !c ? 0.f : me.undone ? 1.f : calm_ ? 0.f : .9f * saturate((me.madness - c->acts[1]) / (1 - c->acts[1]) + .1f) * float(world_->act(me) == 2);
}
// He is a step away from where he is, every now and then, for whoever is far enough gone.
glm::vec2 Game::flickers(const Fighter& king) const {
  const Fighter& me = this->me();
  if (me.madBy != king.id || me.team == king.team || king.act == Act::Dead || world_->act(me) < 2 || posing() || replaying()) return {0, 0};
  constexpr float kEvery = .42f, kFor = .13f;
  const float turn = std::floor(time_ / kEvery), in = time_ - turn * kEvery;
  if (in > kFor) return {0, 0};
  const float a = turn * 2.399963f;              // never twice the same way
  return dirOf(a) * ((calm_ ? .35f : .95f) * std::sin(in / kFor * kPi));
}

// Each copy walks as somebody with a keyboard and a grudge would: a few steps one way, a few another, a halt, never far from the distance the real one keeps, and around walls. When the real
// one stands still, so do they, more or less. What they do with their hands is what it does, at the same moment, or one would only have to wait for the first blow.
// Where they come from must not be seen. So whenever there is a new one, and every now and then anyway, all of them and the real one are gone for a blink, and some are elsewhere afterwards.
void Game::wander(const Fighter& king, float dt) {
  constexpr float kBlink = .27f, kApart = 1.8f;
  const Fighter& me = this->me();
  FighterView& v = views_[size_t(king.id)];
  Feint& all = feints_[size_t(king.id)];
  dt = std::min(dt, .05f);
  const int count = posing() || replaying() ? 0 : std::min(kFeints, world_->figments(me, king));
  const glm::vec2 mine = views_[size_t(me_)].pos, flicker = flickers(king), real = v.pos - flicker;
  const float r = world_->def(king.def).radius, speed = glm::length(king.vel), far = std::clamp(glm::distance(mine, real), 2.3f, 8.5f);
  const bool gone = king.act == Act::Dead || king.vanished > 0 || king.dashing, rooted = king.stunned > 0 || (v.actor.whole() && speed < .4f && !(kit(size_t(king.id)) && v.actor.doing(kit(size_t(king.id))->hit)));
  if (all.pace <= 0) all.pace = world_->def(king.def).speed;
  if (speed > .4f && !king.dashing) all.pace += (std::min(speed, 9.f) - all.pace) * damp(speed > all.pace ? 9.f : 1.2f, dt);      // as fast as it can, not as it starts and turns
  all.busy += ((speed > .4f ? 1.f : 0.f) - all.busy) * damp(1.8f, dt);
  // The blink.
  bool lacks = false;
  for (int n = 0; n < kFeints; ++n) {
    Feint::Walk& w = all.walk[n];
    if (gone || n >= count) w.lost += dt;
    if (gone || w.lost > (n < count ? 2.5f : 1.f)) w.on = false;
    lacks |= n < count && !w.on;
  }
  all.hidden = std::max(0.f, all.hidden - dt);
  if (count > 0 && all.hidden <= 0 && ((all.blink -= dt) <= 0 || (lacks && v.seen > .3f && all.blink < 90))) {
    all.hidden = kBlink, all.moved = false;
    all.blink = (me.undone ? 4.5f : 7.f) + (me.undone ? 3.5f : 6.f) * whim();
  }
  const auto apart = [&](glm::vec2 p, int n) {           // from the closest of the others
    float d = glm::distance(p, real);
    for (int o = 0; o < kFeints; ++o) if (o != n && all.walk[o].on) d = std::min(d, glm::distance(p, all.walk[o].pos));
    return d;
  };
  const float bearing = angleOf(safeDir(real - mine, {0, 1})), wide = me.undone ? kPi : 1.15f;      // in the third act they are on all sides
  const float averted = wrapAngle(v.facing - angleOf(safeDir(mine - real, {0, 1})));                  // how far it looks past the player
  const auto place = [&](Feint::Walk& w, int n) {
    for (int t = 0; t < 40; ++t) {
      const glm::vec2 p = mine + dirOf(bearing + wide * (2 * whim() - 1)) * std::clamp(far * (.7f + .6f * whim()), 2.f, 10.f);
      if (!world_->roomFor(p, r + .1f) || !world_->clearSight(mine, p) || apart(p, n) < (t < 28 ? kApart : 1.2f)) continue;
      w.pos = p, w.on = true, w.wait = 0, w.lost = 0, w.vel = w.go = w.knock = {0, 0}, w.facing = angleOf(safeDir(mine - p, {0, 1})) + averted, w.actor = v.actor;
      return;
    }
  };
  if (count > 0 && v.seen <= (all.hidden > 0 ? .01f : .3f) && !gone) {      // nobody sees it: now
    for (int n = 0; n < count; ++n) if (!all.walk[n].on || (all.hidden > 0 && !all.moved && whim() < .65f)) place(all.walk[n], n);
    all.moved = true;
  }

  const bool each = bleeds(king) && king.stunned <= 0;    // a blow is felt by the one it has met and by no other
  const float stepsAt = v.actor.ready() && kit(size_t(king.id)) ? kit(size_t(king.id))->stances.front().stride[0] * .5f : 2.f;
  for (int n = 0; n < kFeints; ++n) {
    Feint::Walk& w = all.walk[n];
    if (!w.on) { all.there[n] = 0; continue; }
    if ((w.wait -= dt) <= 0) {                           // where to next
      if (whim() < glm::mix(.86f, .04f, all.busy)) w.go = {0, 0}, w.wait = .12f + (.25f + 2.2f * (1 - all.busy)) * whim();
      else {
        float best = -1e9f;
        glm::vec2 go(0);
        for (int k = 0; k < 8; ++k) {
          const glm::vec2 d = dirOf(float(k) * kPi / 4), p = w.pos + d * (all.pace * .55f);
          const float from = glm::distance(p, mine), least = std::max(1.6f, far * .72f), most = std::min(10.5f, far * 1.12f + .5f);
          float good = 2.4f * whim() + .1f * glm::dot(d, w.go) - 1.2f * std::max(0.f, least - from) - 1.2f * std::max(0.f, from - most) - 1.3f * std::max(0.f, 2.2f - apart(p, n));
          if (world_->blocked(w.pos, p, r)) good -= 3;
          if (!world_->clearSight(mine, p)) good -= 2;
          if (!me.undone) good -= 2 * std::max(0.f, std::abs(wrapAngle(angleOf(safeDir(p - mine, {0, 1})) - bearing)) - 1.2f);
          if (good > best) best = good, go = d;
        }
        w.go = go, w.wait = .12f + .6f * whim() * (.3f + whim());
      }
    }
    // It starts, stops and goes along a wall as a fighter does, and makes way for the others.
    const glm::vec2 change = (rooted ? glm::vec2(0) : w.go * all.pace) - w.vel;
    w.vel += change * std::min(1.f, all.pace * 12 * dt / std::max(.01f, glm::length(change)));
    world_->walk(w.pos, w.vel, dt, r);
    if (w.knock != glm::vec2(0)) {                       // thrown back, as far as the real one would be
      world_->walk(w.pos, w.knock, dt, r), w.knock *= std::exp(-9 * dt);
      if (glm::length(w.knock) < .05f) w.knock = {0, 0};
    }
    const auto yield = [&](glm::vec2 to, float room) {
      const glm::vec2 off = w.pos - to;
      if (const float d = glm::length(off); d < room) { glm::vec2 push = safeDir(off, dirOf(float(n) * 2.4f)) * (std::min(room - d, .5f) * 9); world_->walk(w.pos, push, dt, r); }
    };
    yield(real, 2 * r + .1f), yield(mine, 2 * r);
    for (int o = 0; o < kFeints; ++o) if (o != n && all.walk[o].on) yield(all.walk[o].pos, 2 * r + .1f);
    if (w.go != glm::vec2(0) && !rooted && glm::length(w.vel) < all.pace * .35f && w.wait > .12f && all.walk[n].step > 0) w.wait = .12f;      // ran into something
    w.facing = lerpAngle(w.facing, angleOf(safeDir(mine - w.pos, {0, 1})) + averted, damp(20, dt));

    const bool sight = world_->clearSight(mine, w.pos);
    w.lost = sight && n < count ? 0.f : w.lost + (n < count ? dt : 0.f);
    all.there[n] = approach(all.there[n], sight && n < count ? 1.f : 0.f, dt / .12f);
    // It is not where one sees it either, from the second act on.
    const glm::vec2 shift = flicker == glm::vec2(0) ? flicker : dirOf(angleOf(flicker) + float(n + 1) * 1.9f) * glm::length(flicker);
    all.off[n] = w.pos + shift - v.pos, all.turn[n] = wrapAngle(w.facing - v.facing);
    if (v.actor.ready()) w.actor.mimic(v.actor, {w.vel, w.facing, king.castSlot >= 0}, dt, each && kit(size_t(king.id)) ? &kit(size_t(king.id))->hit : nullptr);
    if (bleeds(king)) {                                  // as in Game::pose
      w.jolt *= std::exp(-16.f * dt), w.flash = std::max(0.f, w.flash - dt * 7);
      for (int k = 0; k < 4; ++k) w.sway += (w.tilt * -240.f - w.sway * 21.f) * (dt / 4), w.tilt += w.sway * (dt / 4);
      if (const float much = glm::length(w.tilt); much > .3f) w.tilt *= .3f / much;
    } else w.jolt = v.jolt, w.flash = v.flash, w.sway = v.sway, w.tilt = v.tilt;
    if (const float going = glm::length(w.vel); going > .4f && (w.step += going * dt) > stepsAt) {
      w.step = 0;
      if (all.there[n] > .5f && v.seen > .5f) { tread(w.pos, 0, w.vel, false); if (sounds_) sounds_->step(*world_, king.id, w.pos, true); }
    }
  }

  // What it throws comes from each of them, at the player, and goes back to each of them.
  for (const Projectile& p : world_->projectiles()) {
    if (p.owner != king.id || p.sent) continue;
    auto at = std::find_if(volleys_.begin(), volleys_.end(), [&](const Volley& o) { return o.id == p.id; });
    if (at == volleys_.end()) {
      Volley fresh{p.id, real};
      for (int n = 0; n < kFeints; ++n) fresh.on[n] = all.walk[n].on && all.there[n] > .5f && glm::distance(p.pos, real) < 2.6f, fresh.off[n] = all.walk[n].pos - real, fresh.turn[n] = all.turn[n];
      at = volleys_.insert(volleys_.end(), fresh);
    }
    if (!p.home) at->far = std::max(1.f, glm::distance(p.pos, real));
  }
}
std::optional<glm::vec3> Game::astray(const Projectile& p, int n) const {
  const auto at = std::find_if(volleys_.begin(), volleys_.end(), [&](const Volley& o) { return o.id == p.id; });
  if (at == volleys_.end() || !at->on[n] || p.sent) return {};
  const Feint& all = feints_[size_t(p.owner)];
  const FighterView& v = views_[size_t(p.owner)];
  const glm::vec2 shot = shotPos(p), way = shot - at->from;
  const float turn = at->turn[n];
  glm::vec2 pos = at->from + at->off[n] + (way == glm::vec2(0) ? way : dirOf(angleOf(way) + turn) * glm::length(way));
  if (p.home && all.walk[n].on) pos = glm::mix(pos, all.walk[n].pos, smooth(1 - glm::distance(shot, v.pos) / at->far));
  return glm::vec3(pos, turn);
}

// ---- blows against what isn't there
namespace {
// Whether something this wide meets a body on its way from a to b, and how much of the way is behind it then.
bool meets(glm::vec2 a, glm::vec2 b, float radius, glm::vec2 body, float wide, float& t) {
  const glm::vec2 way = b - a, off = a - body;
  const float reach = radius + wide, c = glm::dot(off, off) - reach * reach, l = glm::dot(way, way), ahead = -glm::dot(off, way);
  t = 0;
  if (c <= 0) return true;
  const float d = ahead * ahead - l * c;
  if (l < 1e-9f || ahead <= 0 || d < 0) return false;
  t = (ahead - std::sqrt(d)) / l;
  return t <= 1;
}
}
bool Game::bleeds(const Fighter& king) const {
  return lied() >= 1 && me().undone && size_t(king.id) < feints_.size() && world_->def(king.self).court.exists() && king.team != me().team && king.act != Act::Dead && king.invulnerable <= 0 && king.vanished <= 0 && !king.dashing;
}
bool Game::spent(int id) const { return std::any_of(flown_.begin(), flown_.end(), [&](const Flown& s) { return s.spent && s.shot.id == id; }); }
bool Game::swallowed(const Event& e) const {
  if (e.kind != EventKind::WallHit && e.kind != EventKind::Detonated && e.kind != EventKind::Hit) return false;
  if (e.kind == EventKind::Hit && (e.other < 0 || !bleeds(world_->fighters()[size_t(e.other)]))) return false;
  return std::any_of(flown_.begin(), flown_.end(), [&](const Flown& s) {
    float t = 0;
    return s.spent && s.over && s.shot.owner == e.fighter && s.shot.effect.fx == e.fx && meets(s.from, s.from + s.way, s.shot.radius, e.pos, e.kind == EventKind::Hit ? world_->def(world_->fighters()[size_t(e.other)].def).radius + .2f : .4f, t);
  });
}
void Game::wound(const Fighter& king, int n, Event e, float push) {
  Feint::Walk& w = feints_[size_t(king.id)].walk[n];
  const FighterView& v = views_[size_t(king.id)];
  e.kind = EventKind::Hit, e.other = king.id, e.pos = w.pos, e.pick = 0;
  e.amount *= std::max(0.f, 1 - world_->resist(king, e.type));
  if (e.amount < .05f) return;
  if (log_) std::printf("%.2f copy %d of %s seems hit, %.1f %s\n", double(world_->phaseTime()), n + 1, world_->def(king.def).name.c_str(), double(e.amount), e.fx.c_str());
  const FxStyle style = eventStyle(e);
  const float heavy = saturate(e.amount / 24.f);
  const bool light = e.amount < 5, bleeding = style.stuff == FxStyle::Blood;
  if (sounds_) sounds_->event(*world_, e, me_, true);
  effects_.hit(e.pos, e.dir, style, heavy);
  if (inEyes() && e.fighter == me_) { eyes_.struck(false, false); if (sounds_) sounds_->struck(false); }
  w.flash = std::max(w.flash, bleeding ? .3f : light ? .55f : 1.f);
  if (!bleeding) w.jolt = e.dir * (light ? .04f : .1f + .16f * heavy), w.sway += e.dir * (light ? .7f : (2.4f + 4.6f * heavy) * (king.castSlot >= 0 ? 1.f : .3f));
  w.knock += e.dir * push;
  if (const Kit* k = kit(size_t(king.id)); k && !light && king.castSlot < 0) w.actor.reel(k->hit);
  hud_.damage(ground(e.pos, content_.looks[size_t(king.def)].height + .6f), e.amount, e.type, false, e.fighter >= 0 && w.pos.x < world_->fighters()[size_t(e.fighter)].pos.x ? -1.f : 1.f);
  hud_.hurt(king.id, n + 1, e.amount / std::max(1.f, world_->most(king)));
  if (e.amount >= 13) camera_.shake((.22f + .4f * heavy) * std::max(0.f, 1 - glm::distance(e.pos, v.pos) / 24));
}
void Game::graze(const std::vector<Event>& events) {
  const auto& fighters = world_->fighters();
  std::vector<const Fighter*> kings;
  for (const Fighter& f : fighters) if (bleeds(f)) kings.push_back(&f);
  if (kings.empty()) { flown_.clear(), fires_.clear(); return; }
  std::erase_if(flown_, [](const Flown& s) { return s.over; });
  const auto each = [&](int team, auto&& what) {         // all copies that somebody of that side could hit
    for (const Fighter* king : kings) if (king->team != team) for (int n = 0; n < kFeints; ++n)
      if (Feint& all = feints_[size_t(king->id)]; all.walk[n].on && all.there[n] > .5f) what(*king, n, all.walk[n], world_->def(king->def).radius);
  };
  const auto blowOf = [&](int by, int slot, const Effect& x, float damage, glm::vec2 dir) {
    Event e;
    e.fighter = by, e.slot = slot, e.dir = dir, e.amount = damage, e.fx = x.fx, e.type = x.type;
    return e;
  };
  const auto blast = [&](glm::vec2 c, float radius, int by, int slot, const Effect& x, float damage, const Feint::Walk* but = nullptr) {
    each(fighters[size_t(by)].team, [&](const Fighter& king, int n, const Feint::Walk& w, float r) {
      if (&w != but && glm::distance(w.pos, c) <= radius + r && world_->clearSight(c, w.pos)) wound(king, n, blowOf(by, slot, x, damage, safeDir(w.pos - c, {0, 1})), x.knockback);
    });
  };

  // The shots.
  const auto& shots = world_->projectiles();
  for (const Projectile& p : shots) if (std::none_of(flown_.begin(), flown_.end(), [&](const Flown& s) { return s.shot.id == p.id; })) {
    Flown fresh{p};
    const glm::vec2 hand = fighters[size_t(p.owner)].pos;
    if (!p.home && glm::distance(hand, p.pos) < 3.5f) fresh.shot.pos = hand;
    flown_.push_back(std::move(fresh));
  }
  std::vector<std::pair<Event, const Feint::Walk*>> shells;
  for (Flown& s : flown_) {
    const auto now = std::find_if(shots.begin(), shots.end(), [&](const Projectile& p) { return p.id == s.shot.id; });
    s.over = now == shots.end();
    const float step = glm::length(s.shot.vel) * World::kStep;
    const glm::vec2 ahead = safeDir(s.shot.vel, {0, 1});
    glm::vec2 from = s.shot.pos, to = s.over ? from + ahead * step : now->pos;
    if (!s.over && now->home != s.shot.home) s.met = 0;          // on its way back it may hit everybody once more
    if (!s.over && glm::distance(from, to) > step * 2 + 3.6f) to = from = now->pos;      // through a portal
    s.from = from, s.way = to - from;
    if (s.over) for (const Event& e : events) {                  // not beyond what has stopped it
      if (e.fighter != s.shot.owner || e.fx != s.shot.effect.fx || (e.kind != EventKind::Hit && e.kind != EventKind::WallHit && e.kind != EventKind::Detonated)) continue;
      const float along = glm::dot(e.pos - from, ahead);
      if (along < -1 || along > step + 1 || glm::distance(e.pos, from + ahead * along) > 1) continue;
      to = from + ahead * std::clamp(along, 0.f, step);
      break;
    }
    const Effect& x = s.shot.effect;
    const float damage = x.damage * x.drop.at(s.shot.travelled);
    if (!s.spent && damage > 0 && !x.trade && (s.shot.level || s.shot.height < 1.9f)) {
      const bool stays = x.pierce || x.wielded || x.returns || x.through || s.shot.home || x.bounces > 0 || !x.what.empty();      // goes on, or leaves something behind that is really there
      const Fighter* whom = nullptr;
      int which = -1;
      float first = 2;
      each(s.shot.team, [&](const Fighter& king, int n, const Feint::Walk& w, float r) {
        float t = 0;
        if ((s.met >> n & 1) || !meets(from, to, s.shot.radius, w.pos, r, t)) return;
        if (stays) s.met |= 1u << n, wound(king, n, blowOf(s.shot.owner, s.shot.slot, x, damage, ahead), x.knockback);
        else if (t < first) whom = &king, which = n, first = t;
      });
      if (whom) {
        const Feint::Walk& w = feints_[size_t(whom->id)].walk[which];
        s.spent = true;
        wound(*whom, which, blowOf(s.shot.owner, s.shot.slot, x, damage, ahead), x.knockback);
        if (x.splash > 0) {
          Event e = blowOf(s.shot.owner, s.shot.slot, x, x.splash, ahead);
          e.kind = EventKind::Detonated, e.pos = from + (to - from) * first;
          shells.push_back({e, &w});
        }
      }
    }
    if (!s.over) s.shot = *now;
  }
  for (const auto& [e, but] : shells) if (const Effect* x = effectOf(e)) handle(e), blast(e.pos, e.amount, e.fighter, e.slot, *x, x->damage, but);

  // Blows, explosions, and what eats at the real one from within: that they all feel.
  for (const Event& e : events) {
    if (e.fighter < 0 || size_t(e.fighter) >= fighters.size()) continue;
    const Fighter& by = fighters[size_t(e.fighter)];
    if (e.kind == EventKind::Hit && e.other >= 0 && std::any_of(kings.begin(), kings.end(), [&](const Fighter* k) { return k->id == e.other; }) && eventStyle(e).stuff == FxStyle::Blood) {
      const Fighter& king = fighters[size_t(e.other)];
      Event same = e;
      same.amount /= std::max(.05f, 1 - world_->resist(king, e.type));
      each(by.team, [&](const Fighter& k, int n, const Feint::Walk&, float) { if (k.id == king.id) wound(king, n, same); });
      continue;
    }
    if ((e.kind != EventKind::EffectFired && e.kind != EventKind::Detonated) || swallowed(e)) continue;
    const Effect* x = effectOf(e);
    if (!x || x->damage <= 0) continue;
    if (e.kind == EventKind::Detonated || x->kind == EffectKind::AreaBurst) blast(e.pos, e.amount, e.fighter, e.slot, *x, x->damage);
    else if (x->kind == EffectKind::MeleeCone) each(by.team, [&](const Fighter& king, int n, const Feint::Walk& w, float r) {
      const glm::vec2 way = w.pos - e.pos;
      const float far = glm::length(way), half = e.item >= 0 ? x->halfAngle : scaled(*x, world_->extent(by, e.slot)).halfAngle;
      if (far - r > e.amount || std::abs(wrapAngle(angleOf(safeDir(way, e.dir)) - angleOf(e.dir))) > half + (far > r ? std::asin(r / far) : kPi) || !world_->clearSight(e.pos, w.pos)) return;
      wound(king, n, blowOf(e.fighter, e.slot, *x, x->damage, safeDir(way, e.dir)), x->knockback);
    });
  }
  // Whoever dashes through them.
  for (const Fighter& f : fighters) {
    const uint64_t bit = uint64_t(1) << unsigned(f.id & 63);
    const Effect* ram = nullptr;
    if (f.dashing && f.act != Act::Dead) for (const Effect& x : f.castSlot >= 0 ? world_->castEffects(f) : world_->ability(f, Dash).effects) if (x.kind == EffectKind::Dash && x.hitOnPass && x.damage > 0) ram = &x;
    each(f.team, [&](const Fighter& king, int n, Feint::Walk& w, float r) {
      float t = 0;
      if (!ram) w.rammed &= ~bit;
      else if (!(w.rammed & bit) && meets(views_[size_t(f.id)].before, f.pos, std::max(ram->radius, world_->def(f.def).radius), w.pos, r, t) && world_->clearSight(f.pos, w.pos))
        w.rammed |= bit, wound(king, n, blowOf(f.id, f.castSlot, *ram, ram->damage, safeDir(w.pos - views_[size_t(f.id)].before, {0, 1})), ram->knockback);
    });
  }
  // Burning ground.
  std::erase_if(fires_, [&](const auto& o) { return std::none_of(world_->zones().begin(), world_->zones().end(), [&](const Zone& z) { return z.id == o.first; }); });
  for (const Zone& z : world_->zones()) {
    auto at = std::find_if(fires_.begin(), fires_.end(), [&](const auto& o) { return o.first == z.id; });
    if (at == fires_.end()) at = fires_.insert(at, std::pair<int, float>(z.id, z.next));
    const bool burns = z.next > at->second;
    at->second = z.next;
    if (burns) each(z.team, [&](const Fighter& king, int n, const Feint::Walk& w, float r) {
      if (glm::distance(w.pos, z.pos) < z.radius + r * .5f && world_->clearSight(z.pos, w.pos)) wound(king, n, blowOf(z.owner, z.slot, z.effect, z.effect.damage, safeDir(w.pos - z.pos, {0, 1})));
    });
  }
}

void Game::playhouse(float dt) {
  const auto& fighters = world_->fighters();
  const Fighter& me = this->me();
  feints_.resize(fighters.size());
  float dark = 0;
  for (const Thing& t : world_->things()) if (const ThingDef& k = world_->kind(t); k.stage && !t.gone) dark = std::max(dark, saturate(1.35f - .35f * glm::distance(t.pos, views_[size_t(me_)].pos) / std::max(.1f, k.area * t.extent.size)) * saturate(t.age / std::max(.05f, k.arm)) * saturate((k.life - t.age) / .5f));
  carcosa_ = approach(carcosa_, posing() ? 0.f : dark, dt / .5f);
  const bool here = me.act != Act::Dead && !posing();
  // It creeps up and down, even where the meter leaps.
  mad_ += ((here ? me.madness : 0.f) - mad_) * damp(here ? .9f : 4, dt);
  if (mad_ < .002f) mad_ = 0;
  const bool undone = here && me.undone && world_->phase() == Phase::Fighting;
  trance_ = approach(trance_, undone ? 1.f : 0.f, dt / (undone ? .5f : 2.4f));
  surge_ = here ? std::max(0.f, surge_ - dt / 2.6f) : 0.f;
  if (undone && !calm_ && std::fmod(time_, 5.3f) < dt) wrench_ = 1;
  wrench_ = here ? std::max(0.f, wrench_ - dt / .9f) : 0.f;
  jolt_ = here ? std::max(0.f, jolt_ - dt * 1.7f) : 0.f;
  std::erase_if(volleys_, [&](const Volley& o) { return std::none_of(world_->projectiles().begin(), world_->projectiles().end(), [&](const Projectile& p) { return p.id == o.id; }); });
  for (const Fighter& king : fighters) {
    if (!world_->def(king.self).court.exists()) continue;
    FighterView& v = views_[size_t(king.id)];
    wander(king, dt);
    if (king.masked > 0 && v.seen > .5f) effects_.gather(ground(v.pos + dirOf(v.facing) * .75f, 1.35f), styleFor("pallid", EffectKind::AreaBurst, kPallid), .35f, dt);
    if (king.vanished > 0 && king.id == me_) v.streak = 0;
  }
}

// ---- the picture
// The player itself, and everybody else for those who did it to them and for those who only watch.
bool Game::raves(const Fighter& f) const {
  const auto& fighters = world_->fighters();
  return f.madBy >= 0 && f.madness > .005f && f.act != Act::Dead && !posing() && (f.id == me_ || fighters[size_t(f.madBy)].team == me().team || eye_ != me_);
}
// Whoever is losing its mind comes apart: what it was a moment ago and what it is about to be stand beside it.
void Game::stagger(FrameScene& scene, size_t index, size_t first) const {
  const Fighter& f = world_->fighters()[index];
  if (!raves(f) || world_->act(f) < 1) return;
  const float much = saturate((f.madness - .20f) / .5f) * (calm_ ? .5f : 1.f);
  const size_t end = scene.instances.size();
  for (int n = 0, many = f.undone ? 4 : world_->act(f) + 1; n < many; ++n) {
    const float turn = time_ * (n & 1 ? 2.3f : -1.7f) + float(f.id) * 2.1f + float(n) * 2.6f;
    const glm::vec2 off = dirOf(turn) * (.14f + .46f * much) * (.7f + .3f * std::sin(time_ * 5.1f + float(n)));
    const int shift = int(scene.instances.size() - first);
    for (size_t k = first; k < end; ++k) {
      Instance i = scene.instances[k];
      if (i.parent >= 0) i.parent += shift;
      else i.transform = glm::translate(glm::mat4(1), ground(off, .10f * much * std::sin(turn * 1.3f) + .06f)) * i.transform;
      i.tint *= glm::vec4(.95f, .84f, .58f, .16f + .20f * much), i.castShadow = false;
      scene.instances.push_back(std::move(i));
    }
  }
}
namespace {
// An eye in the ground that opens, looks at somebody, and closes to open elsewhere. Its place follows from `n` and from how often it has done so.
void peer(FrameScene& scene, glm::vec2 middle, float least, float most, int n, float time, glm::vec2 at, float seen) {
  const float turns = time * .19f + float(n) * .381966f, life = turns - std::floor(turns), k = std::floor(turns) * 7 + float(n);
  const auto chance = [&](float salt) { const float v = std::sin(k * 12.9898f + salt * 78.233f) * 43758.547f; return v - std::floor(v); };
  const float open = saturate(life / .07f) * saturate((.86f - life) / .06f) * (std::abs(life - .45f) < .012f ? .15f : 1.f);
  const glm::vec2 p = middle + dirOf(2 * kPi * chance(1)) * std::sqrt(glm::mix(least * least, most * most, chance(2)));
  if (open > .01f && seen > .02f) scene.decals.push_back({DecalShape::Eye, p, angleOf(safeDir(at - p, {0, 1})), {.15f + .17f * chance(3) * chance(4), -.30f}, glm::vec4(kPallid * .92f, .95f * seen), open});
}
}
// Copies of somebody and of all it holds, for whoever sees them: the instances from `first` on belong to the real one.
void Game::feign(FrameScene& scene, size_t index, size_t first) const {
  if (index >= feints_.size()) return;
  const FighterView& v = views_[index];
  const Fighter& f = world_->fighters()[index];
  const float r = world_->def(f.def).radius;
  const size_t end = scene.instances.size();
  for (int n = 0; n < kFeints; ++n) {
    const float there = feints_[index].there[n];
    if (there <= .02f) continue;
    const glm::vec2 off = feints_[index].off[n];
    const Actor& own = feints_[index].walk[n].actor;
    const float about = own.ready() ? wrapAngle(own.facing() - v.actor.facing()) : feints_[index].turn[n];      // its hips, which go their own way
    const Feint::Walk& w = feints_[index].walk[n];
    // It leans as the real one does, seen from where it looks itself, and gives way to the blows it has got and to no others.
    const auto leans = [](glm::vec2 over) { const float l = glm::length(over); return l > 1e-3f ? glm::rotate(glm::mat4(1), l, glm::vec3(over.y / l, 0, -over.x / l)) : glm::mat4(1); };
    const float lean = glm::length(v.lean);
    const glm::vec2 turned = lean > 1e-3f ? dirOf(angleOf(v.lean) + about) * lean : glm::vec2(0);
    const glm::mat4 moved = glm::translate(glm::mat4(1), ground(v.pos + off + w.jolt)) * leans(turned + w.tilt) * glm::rotate(glm::mat4(1), about, glm::vec3(0, 1, 0)) * glm::inverse(leans(v.lean + v.tilt)) * glm::translate(glm::mat4(1), -ground(v.pos + v.jolt));
    const glm::vec3 flash = glm::vec3(1.f, .93f, .85f) * ((w.flash * w.flash - v.flash * v.flash) * (calm_ ? .07f : .22f));
    const int shift = int(scene.instances.size() - first);
    for (size_t k = first; k < end; ++k) {
      Instance i = scene.instances[k];
      if (i.parent >= 0) i.parent += shift;
      else i.transform = moved * i.transform;
      if (k == first && own.ready()) {             // the body, on legs of its own
        const std::vector<int> hidden = i.hidden;
        i.layers.clear(), i.turns.clear();
        own.pose(i), v.manner.apply(i);
        i.hidden = hidden;
      }
      i.flash = glm::max(i.flash + flash, glm::vec3(0));
      i.dissolve = std::max(i.dissolve, 1 - there), i.shadowOnly = false;
      scene.instances.push_back(std::move(i));
    }
    const glm::vec3 team = colorOf(f);           // nothing gives them away but what they do not do
    scene.decals.push_back({DecalShape::Disc, v.pos + off, 0, {r * 1.45f, 0}, glm::vec4(team * .6f, .26f * v.seen * there), 1});
    scene.decals.push_back({DecalShape::Ring, v.pos + off, 0, {r * 1.5f, .075f}, glm::vec4(team, .9f * v.seen * there), 1});
    FighterView shown = v;
    shown.pos += off, shown.facing += feints_[index].turn[n];
    if (f.shield > 0) scene.decals.push_back({DecalShape::Ring, v.pos + off, 0, {r * 1.5f + .09f, .05f}, glm::vec4(.55f, .66f, .74f, .85f * v.seen * there), 1});
    scene.occluders.push_back({v.pos + off, glm::vec2(r * .75f), 0, 1.7f, true, false});
    telegraphs(scene, f, shown);
  }
}
void Game::playhouse(FrameScene& scene) const {
  const World& w = *world_;
  const Fighter& me = this->me();
  if (carcosa_ > .01f) scene.env.sunColor *= glm::mix(glm::vec3(1), glm::vec3(.46f, .40f, .27f), carcosa_), scene.env.iblIntensity *= 1 - .36f * carcosa_, scene.env.vignette += .12f * carcosa_;
  // The picture falls into itself as the third act begins. What is left of that afterwards comes and goes, and one can fight in it.
  const float fall = .44f + .14f * std::sin(time_ * .8f) + .08f * std::sin(time_ * 2.1f);
  scene.env.mad = mad_, scene.env.trance = trance_ * glm::mix(fall, 1.f, smooth(surge_ * 1.6f)) * (calm_ ? .4f : 1.f), scene.env.jolt = jolt_ * (calm_ ? .3f : 1.f), scene.env.steady = calm_;
  scene.env.bent = std::max(trance_, .28f * saturate((mad_ - .45f) / .4f)), scene.env.wrench = calm_ ? 0.f : trance_ * std::sin(kPi * std::sqrt(wrench_));
  const auto wind = [&](glm::vec3 at, float radius, float turn) { if (std::abs(turn) > .02f) scene.env.twists.push_back({at, radius, turn}); };
  if (mad_ > .02f) scene.env.stills.push_back(glm::vec4(ground(views_[size_t(me_)].pos, .9f), 1.9f));       // one's own hands can still be found
  if (me.madBy >= 0 && mad_ > .02f && !absent(w.fighters()[size_t(me.madBy)]) && views_[size_t(me.madBy)].seen > .3f) {
    const glm::vec2 at = views_[size_t(me.madBy)].pos + flickers(w.fighters()[size_t(me.madBy)]);
    scene.env.madBy = ground(at, 1.45f);
    // He and those that are nobody get the very same, or the picture would tell them apart.
    const auto around = [&](glm::vec2 p, float there) { scene.env.stills.push_back(glm::vec4(ground(p, 1), 2.3f * there)), wind(ground(p, 1.f), 2.3f + 2.4f * mad_, there * mad_ * (1.6f + .8f * std::sin(time_ * .9f))); };
    around(at, 1);
    if (size_t(me.madBy) < feints_.size()) for (int n = 0; n < kFeints; ++n) if (const Feint& all = feints_[size_t(me.madBy)]; all.there[n] > .02f) around(views_[size_t(me.madBy)].pos + all.off[n], all.there[n]);
  }
  for (const Thing& t : w.things()) if (const ThingDef& k = w.kind(t); k.stage && !t.gone && inView(t.pos)) {      // the city by the lake lies in a whirl, and all of it watches
    const float there = saturate(t.age / std::max(.05f, k.arm)) * saturate((k.life - t.age) / .5f), wide = k.area * t.extent.size;
    wind(ground(t.pos), wide * 1.15f, .75f * there * std::sin(time_ * .55f));
    glm::vec2 look = t.pos;
    float near = 1e9f;
    for (const Fighter& f : w.fighters()) if (f.team != t.team && f.act != Act::Dead && views_[size_t(f.id)].seen > .5f && glm::distance(f.pos, t.pos) < near) near = glm::distance(f.pos, t.pos), look = views_[size_t(f.id)].pos;
    for (int n = 0; n < 16; ++n) peer(scene, t.pos, .6f, wide * .93f, n + t.id * 3, time_, look, there);
  }
  for (const Fighter& f : w.fighters()) {
    const FighterView& v = views_[size_t(f.id)];
    if (f.act == Act::Dead || absent(f) || v.seen < .05f) continue;
    const float r = w.def(f.def).radius;
    // How much it has seen: for itself and for whoever did it.
    if (const CourtDef* c = w.court(f); c && raves(f)) {
      const bool gone = f.undone;
      const float much = f.madness;
      if (f.id != me_) scene.env.stills.push_back(glm::vec4(ground(v.pos, 1.1f), 1.5f)), wind(ground(v.pos, .9f), 1.5f + 1.7f * much, v.seen * much * (2.4f + 1.1f * std::sin(time_ * (1.6f + 1.8f * much) + float(f.id))));      // the world turns around whoever is going mad
      for (int n = 0, many = w.act(f) * 5; n < many; ++n) peer(scene, v.pos, r + .55f, r + 1.5f + .5f * float(w.act(f)), n + f.id * 5, time_, v.pos, v.seen);
      const float full = f.madness, wide = r * 1.5f + .36f, beat = gone ? .75f + .25f * std::sin(time_ * 13) : 1.f;
      const glm::vec3 color = glm::mix(kSallow * .85f, glm::vec3(.95f, .82f, .45f), w.act(f) * .34f);
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {wide, .13f}, glm::vec4(kInkwell, .55f * v.seen), 1});
      scene.decals.push_back({DecalShape::Ring, v.pos, 0, {wide, .09f}, glm::vec4(color, .92f * beat * v.seen), full});
      for (const float act : {c->acts[0], c->acts[1], 1.f}) {
        const float a = kPi - 2 * kPi * act;
        const bool past = full >= act - .001f;
        scene.decals.push_back({DecalShape::Line, v.pos + dirOf(a) * (wide - .11f), a, {.22f, past ? .07f : .05f}, glm::vec4(past ? kPallid : kPallid * .45f, .95f * v.seen), 1});
      }
    }
    if (!w.def(f.self).court.exists()) continue;
    if (f.masked > 0) {                          // whoever strikes it from here has looked too closely
      float half = 1.3f;
      for (const AbilityDef& a : w.def(f.def).abilities) for (const Effect& e : a.effects) if (e.kind == EffectKind::Mask) half = e.halfAngle;
      const auto holds = [&](glm::vec2 pos, float facing, float there) {
        scene.decals.push_back({DecalShape::Cone, pos, facing, {2.0f, half}, glm::vec4(kPallid, .20f * there), 1});
        scene.decals.push_back({DecalShape::Arc, pos, facing, {2.0f, .07f}, glm::vec4(kPallid, .85f * there), half / kPi});
        if (const Kit* k = kit(size_t(f.id)); k && k->mask >= 0) {
          Instance i;
          i.model = k->mask;
          i.transform = glm::rotate(glm::translate(glm::mat4(1), ground(pos + dirOf(facing) * .95f, v.up + 1.25f + .04f * std::sin(time_ * 3))), facing, glm::vec3(0, 1, 0));
          i.transform = glm::scale(glm::rotate(i.transform, -.35f, glm::vec3(1, 0, 0)), glm::vec3(.6f + .4f * there)), i.dissolve = 1 - there, i.rim = kPallid * .12f;
          scene.instances.push_back(i);
        }
      };
      const float there = saturate(f.masked / .2f) * v.seen;
      holds(v.pos, v.facing, there);
      if (const Feint* all = size_t(f.id) < feints_.size() ? &feints_[size_t(f.id)] : nullptr) for (int n = 0; n < kFeints; ++n) if (all->there[n] > .02f) holds(v.pos + all->off[n], v.facing + all->turn[n], there * all->there[n]);
    }
  }
  // Its clothes, standing there as if somebody were in them. The side of their owner sees that nobody is.
  for (const Thing& t : w.things()) {
    const ThingDef& k = w.kind(t);
    if (!k.robes || t.gone || t.owner < 0) continue;
    const Fighter& f = w.fighters()[size_t(t.owner)];
    const bool own = t.team == me.team;
    if (!own && !inView(t.pos)) continue;
    const CharacterLook& look = content_.looks[size_t(f.def)];
    const Kit* kit = content_.kits[size_t(f.def)].get();
    Instance i;
    i.model = look.model;
    if (size_t(f.id) < worn_.size()) i.dye = dyeOf(worn_[size_t(f.id)].dye);
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), ground(t.pos)), t.angle + look.yaw, glm::vec3(0, 1, 0)), glm::vec3(look.scale));
    if (kit && !kit->stances.empty() && kit->stances.front().idle) i.clipA = kit->stances.front().idle.clip, i.timeA = std::fmod(t.age, kit->stances.front().idle.duration);
    if (kit) i.hidden = kit->hidden;
    const float left = saturate((k.life - t.age) / .25f);
    i.dissolve = 1 - left;
    const glm::vec3 team = colorOf(f);
    i.rim = glm::vec3(.05f) + team * .12f;
    if (own) i.tint = {.72f, .72f, .76f, .55f};
    i.seeThrough = true;
    scene.instances.push_back(i);
    const float r = w.def(f.def).radius, strong = own ? .4f : 1.f;
    scene.decals.push_back({DecalShape::Disc, t.pos, 0, {r * 1.45f, 0}, glm::vec4(team * .6f, .26f * strong * left), 1});
    scene.decals.push_back({DecalShape::Ring, t.pos, 0, {r * 1.5f, .075f}, glm::vec4(team, .9f * strong * left), 1});
  }
}
}
