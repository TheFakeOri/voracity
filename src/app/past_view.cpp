#include <algorithm>
#include <cmath>
#include "effects.h"
#include "game.h"
#include "look.h"
#include "mathx.h"
#include "pages.h"
#include "roster.h"
#include "ui.h"
// What makes the window into the past plain to whoever opened it: the ways that everybody went since then, the way back, and at the end what is different now.
// The window itself and the outlines of the other time are in clock_view.cpp.
namespace vor {
namespace {
const glm::vec3 kPale(.80f, .88f, 1.f), kIvory(1.f, .90f, .66f), kBlow(1.f, .30f, .16f);
constexpr float kReport = 6;                   // seconds that the report stays
constexpr float kLeap = 1.5f;                  // metres: nobody walks that far between two marks
}

// ---- where everybody was
void Game::annal(const World& w) {
  const size_t all = w.fighters().size();
  if (annals_.size() != all || w.phase() != Phase::Fighting) annals_.assign(w.phase() == Phase::Fighting ? all : 0, {});
  if (annals_.empty() || !world_->def(me().self).clock.exists()) return;
  const int kept = int(std::lround(2 * world_->def(me().self).clock.back / World::kStep)) + 60;
  for (size_t i = 0; i < all; ++i) {
    const Fighter& f = w.fighters()[i];
    std::deque<Mark>& line = annals_[i];
    while (!line.empty() && line.back().tick >= w.tick()) line.pop_back();         // told again
    const bool strikes = f.castSlot >= 0 && f.castTime < World::kStep * 1.5f && !w.casting(f).effects.empty() && w.casting(f).effects.front().damage > 0;
    line.push_back({w.tick(), f.pos, dirOf(angleOf(f.castDir)), f.act != Act::Dead && f.bay == Bay::Out && !f.twin, strikes});
    while (line.size() > 1 && line.front().tick < w.tick() - kept) line.pop_front();
  }
}
// The way that each of them is going to go once more, up to the moment in which the window was opened, and where it will strike.
void Game::fates(FrameScene& scene) const {
  const World::Window& v = truth().window();
  if (!v.open || v.owner != me_ || !truth().then() || opened_ < .02f) return;
  constexpr int kEvery = 9;                    // steps
  const int now = truth().then()->tick(), to = v.since;
  const auto& then = truth().then()->fighters();
  const float strong = past_ ? 1.f : .55f;
  for (size_t i = 0; i < annals_.size() && i < then.size(); ++i) {
    if (int(i) == me_ || then[i].team == me().team || then[i].act == Act::Dead || then[i].fly || annals_[i].empty()) continue;
    const std::deque<Mark>& line = annals_[i];
    const int first = std::max(0, now - line.front().tick), last = std::min(int(line.size()) - 1, to - line.front().tick);
    const float shown = float(last - first) * saturate(opened_ * 1.4f);              // it is drawn from the present back to then
    glm::vec2 before{0};
    bool has = false;
    int n = 0;
    for (int k = last; k >= first && float(last - k) <= shown; k -= kEvery, ++n) {
      const Mark& m = line[size_t(k)];
      if (!m.there) { has = false; continue; }
      const float soon = 1 - saturate(float(k - first) * World::kStep / 5);
      if (const float far = has ? glm::distance(before, m.pos) : 0.f; far > .02f && far < kLeap) {
        const float a = angleOf(before - m.pos);
        scene.decals.push_back({DecalShape::Line, m.pos, a, {far, .045f}, glm::vec4(kPale, (.25f + .55f * soon) * strong), 1});
        if (n % 4 == 0 && far > .3f) scene.decals.push_back({DecalShape::Cone, before, a + kPi, {.34f, .5f}, glm::vec4(kPale, (.4f + .5f * soon) * strong), 1});
      }
      before = m.pos, has = true;
    }
    int marks = 0;
    for (int k = first; k <= last && marks < 6; ++k) {
      const Mark& m = line[size_t(k)];
      if (!m.strikes || !m.there) continue;
      const float wait = float(k - first) * World::kStep, near = 1 - saturate(wait / 2.5f);
      if (near <= 0) break;
      scene.decals.push_back({DecalShape::Arrow, m.pos + m.way * .6f, angleOf(m.way), {1.5f, .34f}, glm::vec4(kBlow, .85f * near * strong), 1});
      k += 20, ++marks;
    }
  }
  // Whoever is in there sees the way out, and more of it the later it gets.
  if (!past_) return;
  const glm::vec2 pos = views_[size_t(me_)].pos, way = v.pos - pos;
  const float far = glm::length(way), late = 1 - saturate((world_->windowLeft() - .8f) / 1.4f);
  if (far < 2.2f) return;
  const glm::vec2 d = way / far;
  const float run = glm::fract(time_ * (1.2f + 1.6f * late));
  for (float at = 1.1f + run; at < far - 1; at += 1) scene.decals.push_back({DecalShape::Cone, pos + d * (at + .2f), angleOf(-d), {.22f, .55f}, glm::vec4(kIvory, .30f + .5f * late), 1});
}

// ---- what came of it
void Hud::reports(int owner) { report_ = {}, report_.owner = owner, report_.age = 0, report_.open = true; }
void Hud::changes(int fighter, float amount, int fate) {
  for (Report::Line& l : report_.lines) if (l.fighter == fighter) { l.amount += amount, l.fate = fate ? fate : l.fate; return; }
  if (report_.lines.size() < 6) report_.lines.push_back({fighter, amount, fate});
}
void Hud::told() { if (report_.open) report_.open = false, report_.age = 0; }
void Hud::report(Ui& ui, const Content& content, const Roster& roster, const World& w, int player) const {
  using namespace tone;
  if (report_.owner < 0 || report_.open || report_.age > kReport) return;
  const float in = smooth(report_.age / .25f), out = 1 - smooth((report_.age - kReport + .6f) / .6f), show = in * out;
  std::vector<Report::Line> lines;
  for (const Report::Line& l : report_.lines) if (size_t(l.fighter) < w.fighters().size() && (l.fate || std::abs(l.amount) >= 1)) lines.push_back(l);
  const float wide = 330, row = 38, tall = 62 + row * float(std::max<size_t>(1, lines.size()));
  const glm::vec2 at(ui.room.x / 2, ui.room.y * .115f - 14 * (1 - in));
  ui.shade({{at.x - wide, at.y}, {wide, tall}}, with(kInk, 0), with(kInk, .84f * show), {1, 0}), ui.shade({{at.x, at.y}, {wide, tall}}, with(kInk, .84f * show), with(kInk, 0), {1, 0});
  const bool own = report_.owner == player;
  if (!own && lines.empty()) return;              // nobody else has to know
  ui.text({at.x, at.y + 24}, lines.empty() ? "The present is as it was" : own ? "The present has changed" : w.def(w.fighters()[size_t(report_.owner)].self).name + " has changed the past", {27, with(kBone, show), kTitle, .05f, 1});
  if (lines.empty()) { ui.text({at.x, at.y + 58}, "Hit somebody in there, or let nobody hit you", {17, with(kDim, show), kPlain, .01f, 1}); return; }
  float y = at.y + 48;
  for (size_t n = 0; n < lines.size(); ++n, y += row) {
    const Report::Line& l = lines[n];
    const float each = saturate((report_.age - .18f - .16f * float(n)) / .22f) * out;
    if (each <= 0) break;
    const Fighter& f = w.fighters()[size_t(l.fighter)];
    const bool good = (f.team == w.fighters()[size_t(player)].team) == (l.fate == 1 || (l.fate == 0 && l.amount > 0));
    const float x = at.x - 150 + 24 * (1 - each);
    drawPortrait(ui, content, roster.of(f.self), {{x, y}, {32, 32}}, each);
    ui.frame({{x, y}, {32, 32}}, with(f.team == w.fighters()[size_t(player)].team ? kGood : kBad, .7f * each), 1, 3);
    ui.text({x + 44, y + 16}, l.fighter == player ? "You" : w.def(f.self).name, {20, with(kBone, each), kNarrow, .03f});
    const std::string what = l.fate == 1 ? "never fell" : l.fate == 2 ? "fell" : (l.amount > 0 ? "+" : "-") + std::to_string(int(std::lround(std::abs(l.amount)))) + " health";
    ui.text({at.x + 150 - 24 * (1 - each), y + 16}, what, {21, with(good ? kGood : kBad, each), kNarrow, .03f, 2});
  }
}
}
