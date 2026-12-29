#include "choir.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor {
namespace {
float smooth(float t) { t = saturate(t); return t * t * (3 - 2 * t); }
constexpr float kFalls = 1.1f, kGoes = .7f;                  // seconds
constexpr glm::vec3 kLight[3] = {{1.f, .46f, .07f}, {.10f, .80f, .70f}, {1.f, .16f, .09f}}, kGold{1.f, .60f, .20f};
}
// The front of an organ, always turned to the camera so that it never hides whoever plays: the first ones close to the middle, the later ones to both sides, and taller.
glm::vec2 Choir::spot(int i, bool trio) {
  if (trio && i == 2) return {0, -1.22f};                     // of three the tall one stands in the middle
  const float a = (i % 2 ? 1.f : -1.f) * (.27f + .29f * float(i / 2));
  return glm::vec2(std::sin(a) * 1.75f, -std::cos(a) * 1.05f - .05f);
}
float Choir::tall(int i, bool trio) { return trio && i == 2 ? 2.35f : 1.75f + .20f * float(i / 2) + .07f * std::sin(float(i) * 2.4f); }

void Choir::event(const World& w, const Event& e, Effects& fx) {
  One& o = of(e.fighter);
  const auto top = [&](int i) { const Pipe& p = o.pipes[i]; return ground(p.at, o.high + (.25f + tall(i, o.trio)) * p.up); };
  if (e.kind == EventKind::Noted && e.def >= 0) {
    if (int(e.amount) < Near) { o.sour = 0; return; }
    if (o.stand <= 0) return;
    const int i = (int(e.item) * 5 + e.pick) % o.stand;
    Pipe& p = o.pipes[i];
    p.lit = int(e.amount) == Sharp ? 1.f : .55f, p.hop = p.lit, p.color = kLight[std::min(int(e.pick), 2)];
    if (o.seen > .5f) fx.speak(top(i), p.color, p.lit);
  } else if (e.kind == EventKind::Missed) o.sour = 0;
  else if (e.kind == EventKind::Sung) {
    if (e.note != -2) return rise(o, e.amount > 0, fx);
    for (int i = 0; i < kPipes; ++i)
      if (Pipe& p = o.pipes[i]; p.up > .05f && p.fall <= 0 && p.gone <= 0) p.fall = .001f + .05f * float(i), p.thrown = glm::normalize(spot(i, o.trio)) * (1.2f + .5f * std::sin(float(i) * 3.1f));
    if (o.seen > .5f) fx.choke(e.pos);
    o.stand = 0;
  }
  (void)w;
}

void Choir::rise(One& o, bool chord, Effects& fx) {
  for (int i = 0; i < kPipes; ++i) {
    Pipe& p = o.pipes[i];
    if (p.up <= .05f || p.fall > 0 || p.gone > 0) continue;
    p.gone = .001f + (chord ? .02f * float(i) : 0.f);
    if (!chord) continue;
    p.lit = 1, p.color = kGold;
    if (o.seen > .5f) fx.speak(ground(p.at, o.high + (.25f + tall(i, o.trio)) * p.up), kGold, 1.5f);
  }
  o.stand = 0;
}

void Choir::update(float dt, const World& w, int fighter, glm::vec2 pos, float up, float beat, float seen, const std::vector<glm::vec2>& others, Effects& fx) {
  One& o = of(fighter);
  const Fighter& f = w.fighters()[size_t(fighter)];
  const float swell = f.act == Act::Dead || w.phase() != Phase::Fighting ? -1 : w.untilSwell(f);
  const int before = o.stand;
  const bool struck = beat < o.beat - .3f;
  o.time += dt, o.sour += dt, o.seen = seen, o.high = up, o.beat = beat;
  if (f.playing() && f.songChord && !o.chord) rise(o, true, fx);
  o.chord = f.playing() && f.songChord;
  if (const bool trio = !f.playing(); trio != o.trio && (o.stand == 0 || !trio)) o.trio = trio;
  o.stand = f.act == Act::Dead || o.chord ? 0 : f.playing() ? std::min(kPipes, int(f.level) + 1) : swell >= 0 && swell < 2.5f ? 3 : 0;
  if (!f.playing() && before > 0 && o.stand == 0) for (Pipe& p : o.pipes) if (p.up > 0 && p.fall <= 0 && p.gone <= 0) p.gone = .001f;
  const bool strikes = swell == 0;
  const float loud = o.stand == 0 ? 0.f : f.playing() ? saturate(.15f + .85f * float(f.level) / 7) : strikes ? .55f : .15f;
  o.swing = approach(o.swing, loud, dt * 1.2f);
  if (struck && seen > .5f && f.playing() && f.level >= 3 && !o.chord && f.songAt >= 0) fx.tremor(pos, saturate(float(f.level - 2) / 6));
  for (int i = 0; i < kPipes; ++i) {
    Pipe& p = o.pipes[i];
    if (p.fall > 0) { if ((p.fall += dt) > kFalls) p = {}; else p.at += p.thrown * dt * std::max(0.f, 1 - p.fall), p.lit = 0; continue; }
    if (p.gone > 0) { if ((p.gone += dt) > kGoes) p = {}; continue; }
    const glm::vec2 want = pos + spot(i, o.trio);
    const bool covers = std::any_of(others.begin(), others.end(), [&](glm::vec2 at) { return std::abs(at.x - p.at.x) < .8f && at.y < p.at.y + .3f && at.y > p.at.y - 2.4f; });
    p.thin = approach(p.thin, covers ? 1.f : 0.f, dt * 4);
    if (i >= o.stand) { p.up = 0; continue; }
    if (p.up <= 0) { p.at = want, p.lit = 1, p.color = kGold; if (o.seen > .5f) fx.rises(want, kGold, f.playing() ? 1.f : .5f); }
    p.up = approach(p.up, 1, dt * 3.2f);
    if (glm::distance(p.at, want) > 6) p.at = want;
    p.at += (want - p.at) * damp(11.f - .5f * float(i), dt);             // the outer ones trail behind
    p.lit = std::max(strikes ? .75f * (1 - beat) * (1 - beat) : 0.f, approach(p.lit, 0, dt * 2.6f)), p.hop = approach(p.hop, 0, dt * 5);
    if (strikes) p.color = kGold;
  }
}

float Choir::swing(int fighter) const { return size_t(fighter) < all_.size() ? all_[size_t(fighter)].swing : 0; }
void Choir::emit(FrameScene& scene, ModelId pipe, int fighter) const {
  if (pipe < 0 || size_t(fighter) >= all_.size() || all_[size_t(fighter)].seen <= .02f) return;
  const One& o = all_[size_t(fighter)];
  const float heat = saturate(float(o.stand - 1) / 7), flinch = saturate(1 - o.sour / .35f), pulse = (1 - o.beat) * (1 - o.beat);
  float light = 0;
  glm::vec3 shine(0);
  for (int i = 0; i < kPipes; ++i) {
    const Pipe& p = o.pipes[i];
    if (p.up <= 0) continue;
    const float size = tall(i, o.trio), rise = smooth(p.up), gone = saturate(p.gone / kGoes), fall = saturate(p.fall / kFalls), side = spot(i, o.trio).x;
    Instance n;
    n.model = pipe;
    float y = o.high + .16f - (1 - rise) * (size + .3f) + .035f * std::sin(o.time * 1.7f + float(i) * 1.3f) + .05f * pulse + .16f * p.hop * p.hop + 1.9f * gone * gone;
    glm::mat4 m = glm::translate(glm::mat4(1), ground(p.at, y - .9f * fall * fall));
    m = glm::rotate(m, -.13f * side + flinch * .10f * std::sin(o.time * 55 + float(i) * 2), glm::vec3(0, 0, 1));            // they lean outwards, like the pipes on his back
    if (fall > 0) { const glm::vec2 d = glm::normalize(p.thrown); m = glm::rotate(m, 1.7f * fall * fall, glm::vec3(d.y, 0, -d.x)); }
    n.transform = glm::scale(m, glm::vec3(1.9f, size, 1.9f));
    n.tint = glm::vec4(glm::mix(glm::vec3(.62f, .56f, .48f), glm::vec3(1.25f, .74f, .30f), heat), 1);
    n.glow = 1.2f + 2.5f * heat + 9 * p.lit;
    n.flash = p.color * (.012f + .03f * heat + .42f * p.lit * p.lit);
    n.rim = glm::mix(kGold, p.color, p.lit) * (.6f + .8f * heat + 2.f * p.lit) * (1 - fall);
    n.dissolve = std::max({(1 - rise) * .5f, gone, fall * fall, 1 - o.seen, .62f * p.thin});
    if (n.dissolve >= 1) continue;
    n.castShadow = p.lit < 2 && fall <= 0 && gone <= 0;
    scene.instances.push_back(n);
    light += rise * (1 - std::max(gone, fall)), shine += p.color * p.lit;
  }
  if (light <= 0) return;
  const Pipe& first = o.pipes[0];
  scene.lights.push_back({ground(first.at, o.high + 1.3f), 4.2f + .25f * light, (kGold * (.35f + .22f * light) * (.6f + .8f * pulse) + shine * 1.4f) * o.seen});
}
}
