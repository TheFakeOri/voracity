#include "song_view.h"
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kCircle = 1.62f, kFar = 2.9f;             // metres: of the circle, and how much farther out a note appears
constexpr float kShare = .285f;                           // of the circle, for each key
constexpr float kBeats = 2.25f;                           // from which on a note can be seen
constexpr float kFades = .55f;
constexpr const char* kKeys[3] = {"1", "2", "3"};
constexpr float kWay[3] = {-kPi / 2, 0, kPi / 2};         // left, below and right on the screen
constexpr glm::vec3 kColor[3] = {{1.f, .40f, .035f}, {.04f, .62f, .56f}, {.95f, .085f, .06f}};
constexpr glm::vec4 kInks[3] = {{1.f, .73f, .27f, 1}, {.36f, .87f, .82f, 1}, {1.f, .42f, .35f, 1}};      // the same for the display
constexpr glm::vec3 kGold{1.f, .62f, .20f};
void arc(FrameScene& s, glm::vec2 pos, int key, float radius, float thick, glm::vec3 color, float a, float share = kShare) {
  if (a > .004f) s.decals.push_back({DecalShape::Arc, pos, kWay[key], {radius, thick}, glm::vec4(color, a), share});
}
// Steps until the next beat, and since the last one.
float until(const World& w, const Fighter& f, float ahead) { const float beat = float(w.def(f.def).music.beat); return beat - std::fmod(std::max(0.f, float(f.pulse) + ahead), beat); }
}

glm::vec2 SongView::way(int key) { return dirOf(kWay[key]); }
glm::vec2 SongView::place(int i) {
  if (i < 3) return dirOf(kWay[i]) * kCircle;
  return i == 3 ? glm::vec2(2.15f, -1.75f) : glm::vec2(0, -3.1f);
}

void SongView::event(const World& w, const Event& e) {
  if (e.kind == EventKind::Noted) {
    if (e.def >= 0 && e.pick < 3) lanes_[e.pick] = {int(e.amount), 0, false};
    else if (e.def < 0) blow_ = {int(e.amount), 0, false};
    if (int(e.amount) >= Near) run_ = 0;
  } else if (e.kind == EventKind::Missed && e.pick < 3) lanes_[e.pick] = {Off, 0, true};
  else if (e.kind == EventKind::Sung && e.amount > 0) endAge_ = 0, well_ = e.amount, flawless_ = e.note == 0;
  (void)w;
}
void SongView::update(float dt, const World& w, const Fighter& f) {
  for (Lane& l : lanes_) l.age += dt;
  blow_.age += dt, stageAge_ += dt, endAge_ += dt, run_ += dt;
  const int stage = w.def(f.def).music.stage(f.run);
  if (stage > stage_) stageAge_ = 0;
  stage_ = stage, shown_ = f.run;
  open_ = approach(open_, f.playing() ? 1.f : 0.f, dt / (f.playing() ? .14f : .30f));
}

void SongView::ground(FrameScene& s, const World& w, const Fighter& f, glm::vec2 pos, float ahead) const {
  const MusicDef& m = w.def(f.def).music;
  const float beat = float(m.beat), left = until(w, f, ahead), off = std::min(left, beat - left);
  const float hit = saturate(1 - off / float(m.near + 1));                                    // 1 right on the beat
  // Between the songs: the ring of the beat closes in, and the circle lights up while a blow would be in time.
  if (const float quiet = 1 - open_; quiet > 0) {
    const float t = 1 - left / beat, r = kCircle * .80f;
    s.decals.push_back({DecalShape::Ring, pos, 0, {r + (1 - t) * 1.25f, .030f + .03f * t}, glm::vec4(kGold, quiet * t * t * .55f), 1});
    s.decals.push_back({DecalShape::Ring, pos, 0, {r, .035f + .05f * hit}, glm::vec4(glm::mix(glm::vec3(.42f, .38f, .32f), kGold * 1.25f, hit * hit), quiet * (.34f + .5f * hit * hit)), 1});
    if (blow_.age < kFades && blow_.verdict >= 0) {
      const float k = blow_.age / kFades, a = quiet * (1 - k) * (1 - k);
      const glm::vec3 c = blow_.verdict == Sharp ? kGold * 1.3f : blow_.verdict == Near ? glm::vec3(.62f, .60f, .55f) : glm::vec3(.42f, .06f, .04f);
      s.decals.push_back({DecalShape::Ring, pos, 0, {r + ease(k) * (blow_.verdict == Sharp ? 1.1f : .35f), .10f * (1 - k) + .02f}, glm::vec4(c, a), 1});
      if (blow_.verdict == Sharp) s.decals.push_back({DecalShape::Disc, pos, 0, {r, 0}, glm::vec4(kGold, a * .35f), 1});
    }
  }
  if (open_ <= 0) return;
  // The circle in three parts, one for each key.
  s.decals.push_back({DecalShape::Disc, pos, 0, {kCircle + kFar * open_, 0}, glm::vec4(.010f, .011f, .016f, .95f * open_), 1});         // darkens the ground, so that notes stand out on anything
  for (int k = 0; k < 3; ++k) {
    const Lane& l = lanes_[k];
    const float fresh = saturate(1 - l.age / kFades), stuck = f.jammed[k] > 0 ? 1.f : 0.f, held = f.sustained[k] > 0 ? 1.f : 0.f;
    const glm::vec3 idle = glm::mix(glm::mix(kColor[k] * .42f, kColor[k] * 1.5f, std::max(held, hit * .25f)), glm::vec3(.24f, .03f, .02f), stuck);
    arc(s, pos, k, kCircle, .10f + .05f * held, idle, .92f * open_);
    if (fresh > 0 && l.verdict == Sharp) {
      const float t = 1 - fresh;
      arc(s, pos, k, kCircle + ease(t) * .75f, .30f * fresh, glm::mix(kColor[k], glm::vec3(1), .18f) * 1.6f, fresh * fresh);
      s.decals.push_back({DecalShape::Cone, pos, kWay[k], {kCircle, kShare * kPi}, glm::vec4(kColor[k] * 1.1f, .60f * fresh * fresh), 1});
    } else if (fresh > 0 && l.verdict == Near) arc(s, pos, k, kCircle + .10f, .20f * fresh, kColor[k] * 1.1f, fresh * .8f);
    else if (fresh > 0 && l.verdict == Off) arc(s, pos, k, kCircle, .22f, {.70f, .05f, .03f}, fresh * fresh);
  }
  if (!f.playing()) return;
  const std::vector<SongDef::Note>& notes = w.verse(f).notes;
  const float now = float(f.songAt) + ahead, seen = kBeats * beat;
  const auto far = [&](float steps) { return kCircle + kFar * steps / seen; };
  for (size_t i = notes.size(); i-- > 0;) {                      // the next one lies on top
    const SongDef::Note& n = notes[i];
    const float in = float(n.at) - now, ends = in + float(n.held);
    const bool over = f.songDone >> i & 1, sounding = f.sustained[n.key] == i + 1;
    if (in > seen || (over && !sounding)) continue;
    const float a = open_ * saturate((seen - in) / (seen * .22f)) * (in < 0 && !sounding ? saturate(1 + in / float(m.near + m.late + 1)) : 1.f);
    if (n.held > 0) {                                           // a long note has a body, which runs into the circle while the key is down
      const float from = far(std::max(0.f, in)), to = far(std::min(std::max(0.f, ends), seen));
      if (to > from + .02f) arc(s, pos, n.key, (from + to) / 2, to - from, kColor[n.key] * (sounding ? 1.1f : .55f), a * (sounding ? .85f : .60f), kShare * .55f);
    }
    if (sounding) continue;
    const bool together = std::any_of(notes.begin(), notes.end(), [&](const SongDef::Note& o) { return &o != &n && o.at == n.at; });
    if (together) s.decals.push_back({DecalShape::Ring, pos, 0, {far(std::max(0.f, in)), .03f}, glm::vec4(kGold, a * .45f), 1});       // both hands
    const float close = saturate(1 - in / beat);
    arc(s, pos, n.key, far(std::max(0.f, in)), .15f + .07f * close, kColor[n.key] * (.95f + .75f * close * close), a);
  }
}

void SongView::beat(FrameScene& s, const World& w, const Fighter& f, glm::vec2 pos, float ahead, glm::vec3 color, float seen) {
  const MusicDef& m = w.def(f.def).music;
  const float beat = float(m.beat), since = beat - until(w, f, ahead), a = std::exp(-since * .16f) * seen;
  s.decals.push_back({DecalShape::Ring, pos, 0, {1.05f + since / beat * (f.playing() ? 1.3f : .5f), .05f}, glm::vec4(color * 2.2f, a * (f.playing() ? .9f : .4f)), 1});
  if (!f.playing()) return;
  const std::vector<SongDef::Note>& notes = w.verse(f).notes;
  for (size_t i = 0; i < notes.size(); ++i) if (const float in = float(notes[i].at - f.songAt) - ahead; !(f.songDone >> i & 1) && in >= 0 && in < beat)
    arc(s, pos, notes[i].key, 1.2f + 1.3f * in / beat, .09f, color * 2.6f, seen * .7f * (1 - in / beat));
}

void SongView::draw(Ui& ui, const World& w, const Fighter& f, float ahead, const glm::vec2 (&spots)[kPlaces], const std::function<glm::vec2(int, float)>& heads) const {
  using namespace tone;
  const auto units = [&](glm::vec2 pixels) { return pixels / ui.k - ui.origin; };
  const MusicDef& m = w.def(f.def).music;
  // The heads of the notes, which nothing in the arena covers.
  if (f.playing()) {
    const std::vector<SongDef::Note>& notes = w.verse(f).notes;
    const float now = float(f.songAt) + ahead, seen = kBeats * float(m.beat);
    for (size_t i = notes.size(); i-- > 0;) {
      const SongDef::Note& n = notes[i];
      const float in = float(n.at) - now;
      if (in > seen || in < -float(m.near) || f.songDone >> i & 1) continue;
      const float a = open_ * saturate((seen - in) / (seen * .22f)), close = saturate(1 - in / float(m.beat)), r = 6 + 5 * close;
      const glm::vec2 at = units(heads(n.key, kCircle + kFar * std::max(0.f, in) / seen));
      ui.sign(Sign::Disc, at, r + 3, with(kInk, .8f * a)), ui.sign(Sign::Disc, at, r, with(kInks[n.key], a));
      if (n.held > 0) ui.sign(Sign::Disc, at, r * .45f, with(kInk, a));      // hollow: hold it
    }
  }
  for (int k = 0; k < 3; ++k) {
    const Lane& l = lanes_[k];
    glm::vec2 at = units(spots[k]);
    if (open_ > 0) {
      const float stuck = f.jammed[k] > 0 ? 1.f : 0.f, wide = Ui::keyWidth(kKeys[k], 26);
      const glm::vec2 cap = at + glm::vec2(stuck * std::sin(ahead * 2.4f + float(f.jammed[k]) * 2.4f) * 3, 0);
      const float before = ui.alpha;
      ui.alpha *= open_;
      ui.soft({cap - glm::vec2(17), glm::vec2(34)}, with(kInks[k], .30f + .6f * saturate(1 - l.age / .25f) * float(l.verdict >= Near)), 9, 17);
      ui.key({cap.x - wide / 2, cap.y}, kKeys[k], 26, stuck > 0 ? .35f : 1.f);
      ui.alpha = before;
    }
    if (l.verdict < 0 || l.age > .7f) continue;
    const float a = saturate((.7f - l.age) / .3f), rise = ease(saturate(l.age / .4f)) * 16;
    const char* word = l.missed ? "Missed" : l.verdict == Sharp ? "Perfect" : l.verdict == Near ? "Good" : "Wrong";
    const glm::vec4 c = l.verdict == Sharp ? kGlow : l.verdict == Near ? kBone : kBad;
    ui.text(at + glm::vec2(k == 0 ? -34 : k == 2 ? 34 : 0, (k == 1 ? 32 : -4) - rise * float(k != 1) + rise * .4f * float(k == 1)), word, {l.verdict == Sharp ? 21.f + 5 * saturate(1 - l.age / .1f) : 17.f, with(c, a), kNarrow, .05f, k == 0 ? 2 : k == 2 ? 0 : 1});
  }
  if (open_ <= 0 && blow_.verdict >= Near && blow_.age < .45f) {
    const float a = saturate((.45f - blow_.age) / .25f);
    ui.text(units(spots[1]) + glm::vec2(0, 14), blow_.verdict == Sharp ? "On the beat" : "Close", {blow_.verdict == Sharp ? 18.f : 15.f, with(blow_.verdict == Sharp ? kGlow : kDim, a), kNarrow, .05f, 1});
  }
  // The run: how many in a row, and how far the next stage is.
  if (shown_ >= 2) {
    const glm::vec2 at = units(spots[3]);
    const float a = saturate((m.calm + .4f - f.calm) / .8f) * .35f + .65f, pop = saturate(1 - run_ / .12f), up = saturate(1 - stageAge_ / .6f);
    if (up > 0) ui.soft({at - glm::vec2(26, 24), {52, 48}}, with(kGlow, .55f * up), 18, 24);
    ui.text(at, std::to_string(shown_), {30.f + 5 * pop + 10 * up + 3 * float(stage_), with(stage_ > 0 ? glm::mix(kBrass, kGlow, float(stage_) / float(std::max<size_t>(1, m.stages.size()))) : kBone, a), kNarrow, 0, 1});
    if (stage_ > 0) ui.text(at + glm::vec2(0, 27), "+" + std::to_string(int(std::lround(m.boost(f.run) * 100))) + "%", {17, with(kGlow, a), kNarrow, .03f, 1});
    const int from = stage_ > 0 ? m.stages[size_t(stage_ - 1)].run : 0;
    if (size_t(stage_) < m.stages.size()) {
      const float part = saturate(float(f.run - from) / float(std::max(1, m.stages[size_t(stage_)].run - from)));
      const Box b{at + glm::vec2(-22, stage_ > 0 ? 41.f : 23.f), {44, 3}};
      ui.rect(b.grown(1), with(kInk, .7f * a)), ui.rect({b.pos, {b.size.x * part, b.size.y}}, with(kBrass, a));
    }
  }
  if (endAge_ < 1.5f) {
    const float in = saturate(endAge_ / .12f), a = in * saturate((1.5f - endAge_) / .4f);
    char word[32];
    if (flawless_) std::snprintf(word, sizeof word, "FLAWLESS"); else std::snprintf(word, sizeof word, "%d%% PLAYED", int(std::lround(well_ * 100)));
    ui.text(units(spots[4]) - glm::vec2(0, 10 * ease(saturate(endAge_ / .8f))), word, {flawless_ ? 34.f + 12 * (1 - in) : 22.f, with(flawless_ ? kGlow : kBone, a), flawless_ ? int(kTitle) : int(kNarrow), .14f, 1});
  }
}
}
