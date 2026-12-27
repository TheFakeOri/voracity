#include "song_view.h"
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kCircle = 1.62f;                          // metres
constexpr float kShare = .285f;                           // of the circle, for each key
constexpr float kBeats = 3.f, kNotice = 78;               // from which on a note can be seen, and in steps at least
constexpr float kLane = 92, kHigh = 330, kFoot = 232, kNote = 20;      // units of the display: a lane, how high it is, how far its line is above the lower edge, a note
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
float until(const World& w, const Fighter& f, float ahead) { const float beat = float(w.beat(f)); return beat - std::fmod(std::max(0.f, float(f.pulse) + ahead), beat); }
// The notes that can be seen, the closest last: those of this part, and the first ones of the next.
struct Coming { const SongDef::Note* note; float in; bool sounding, together; };      // in: steps until its key has to go down
float notice(const World& w, const Fighter& f) { return std::max(kNotice, kBeats * float(w.beat(f))); }
std::vector<Coming> coming(const World& w, const Fighter& f, float ahead, float seen) {
  std::vector<Coming> all;
  const float now = float(f.songAt) + ahead;
  const auto add = [&](const SongDef::Sheet& sheet, float begins, bool here) {
    for (size_t i = 0; i < sheet.notes.size(); ++i) {
      const SongDef::Note& n = sheet.notes[i];
      const float in = begins + float(n.at);
      const bool sounding = here && f.sustained[n.key] == i + 1;
      if (in > seen || (here && f.songDone >> i & 1 && !sounding)) continue;
      all.push_back({&n, in, sounding, (i > 0 && sheet.notes[i - 1].at == n.at) || (i + 1 < sheet.notes.size() && sheet.notes[i + 1].at == n.at)});
    }
  };
  add(w.sheet(f), -now, true);
  const MusicDef& m = w.def(f.def).music;
  if (size_t(f.songPart) + 1 < w.song(f).parts.size()) add(m.sheet(w.song(f), f.songPart + 1, f.touch, m.speeds[f.speed].beats[std::min(size_t(f.level) + 1, m.levels.size() - 1)]), float(w.sheet(f).length) - now, false);
  std::reverse(all.begin(), all.end());
  return all;
}
}

glm::vec2 SongView::place(int i) {
  return i == 0 ? glm::vec2(-2.4f, -1.2f) : i == 1 ? glm::vec2(2.15f, -1.75f) : glm::vec2(0, -3.1f);
}

void SongView::event(const World& w, const Event& e) {
  if (e.kind == EventKind::Noted) {
    if (e.def >= 0 && e.pick < 3) lanes_[e.pick] = {int(e.amount), 0, false};
    else if (e.def < 0) blow_ = {int(e.amount), 0, false};
    if (int(e.amount) >= Near) run_ = 0;
  } else if (e.kind == EventKind::Missed && e.pick < 3) lanes_[e.pick] = {Off, 0, true};
  else if (e.kind == EventKind::Sung && e.amount > 0) endAge_ = 0, levelAge_ = 9, well_ = e.amount, flawless_ = e.note == 0;
  (void)w;
}
void SongView::update(float dt, const World& w, const Fighter& f) {
  for (Lane& l : lanes_) l.age += dt;
  blow_.age += dt, stageAge_ += dt, levelAge_ += dt, endAge_ += dt, run_ += dt;
  const int stage = w.def(f.def).music.stage(f.run);
  if (stage > stage_) stageAge_ = 0;
  if (int(f.level) > level_) levelAge_ = 0;
  stage_ = stage, level_ = f.level, shown_ = f.run;
  seen_ = seen_ <= 0 || open_ <= 0 ? notice(w, f) : approach(seen_, notice(w, f), dt * 14);      // when the pace changes, nothing jumps
  open_ = approach(open_, f.playing() ? 1.f : 0.f, dt / (f.playing() ? .14f : .30f));
}

void SongView::ground(FrameScene& s, const World& w, const Fighter& f, glm::vec2 pos, float ahead) const {
  const float beat = float(w.beat(f)), left = until(w, f, ahead), off = std::min(left, beat - left);
  const float hit = saturate(1 - off / float(w.hand(f).near + 1));                          // 1 right on the beat
  // The ring of the beat closes in, and the circle lights up while a blow would be in time.
  const float quiet = 1 - .35f * open_, t = 1 - left / beat, r = kCircle * .80f;
  s.decals.push_back({DecalShape::Ring, pos, 0, {r + (1 - t) * 1.25f, .030f + .03f * t}, glm::vec4(kGold, quiet * t * t * .55f), 1});
  s.decals.push_back({DecalShape::Ring, pos, 0, {r, .035f + .05f * hit}, glm::vec4(glm::mix(glm::vec3(.42f, .38f, .32f), kGold * 1.25f, hit * hit), quiet * (.34f + .5f * hit * hit)), 1});
  if (blow_.age < kFades && blow_.verdict >= 0) {
    const float k = blow_.age / kFades, a = quiet * (1 - k) * (1 - k);
    const glm::vec3 c = blow_.verdict == Sharp ? kGold * 1.3f : blow_.verdict == Near ? glm::vec3(.62f, .60f, .55f) : glm::vec3(.42f, .06f, .04f);
    s.decals.push_back({DecalShape::Ring, pos, 0, {r + ease(k) * (blow_.verdict == Sharp ? 1.1f : .35f), .10f * (1 - k) + .02f}, glm::vec4(c, a), 1});
    if (blow_.verdict == Sharp) s.decals.push_back({DecalShape::Disc, pos, 0, {r, 0}, glm::vec4(kGold, a * .35f), 1});
  }
  if (open_ <= 0) return;
  // Each note that is hit flares up around the feet, in the colour of its lane.
  for (int k = 0; k < 3; ++k) {
    const Lane& l = lanes_[k];
    const float fresh = saturate(1 - l.age / kFades) * open_;
    if (f.sustained[k] > 0) arc(s, pos, k, kCircle, .12f, kColor[k] * 1.4f, .8f * open_);
    if (fresh <= 0 || l.verdict < Near) continue;
    arc(s, pos, k, kCircle + ease(1 - fresh) * .75f, (l.verdict == Sharp ? .28f : .16f) * fresh, glm::mix(kColor[k], glm::vec3(1), .18f) * 1.5f, fresh * fresh);
    if (l.verdict == Sharp) s.decals.push_back({DecalShape::Cone, pos, kWay[k], {kCircle, kShare * kPi}, glm::vec4(kColor[k] * 1.1f, .35f * fresh * fresh), 1});
  }
}

void SongView::beat(FrameScene& s, const World& w, const Fighter& f, glm::vec2 pos, float ahead, glm::vec3 color, float seen) {
  const float beat = float(w.beat(f)), since = beat - until(w, f, ahead), a = std::exp(-since * .16f) * seen;
  s.decals.push_back({DecalShape::Ring, pos, 0, {1.05f + since / beat * (f.playing() ? 1.3f : .5f), .05f}, glm::vec4(color * 2.2f, a * (f.playing() ? .9f : .4f)), 1});
  if (!f.playing()) return;
  for (const Coming& c : coming(w, f, ahead, beat)) if (!c.sounding && c.in >= 0 && c.in < beat) arc(s, pos, c.note->key, 1.2f + 1.3f * c.in / beat, .09f, color * 2.6f, seen * .7f * (1 - c.in / beat));
}

// The lanes stand over the lower middle of the screen: close to the fighter, and right above the keys.
void SongView::lanes(Ui& ui, const World& w, const Fighter& f, float ahead) const {
  using namespace tone;
  const float wide = kLane * 3, left = (ui.room.x - wide) / 2, line = ui.room.y - kFoot, top = line - kHigh, beat = float(w.beat(f));
  const auto high = [&](float steps) { return line - kHigh * steps / seen_; };
  const auto seen = [&](float y) { return saturate((y - top) / (kHigh * .30f)); };           // comes out of nothing at the top
  const float hit = saturate(1 - std::min(until(w, f, ahead), beat - until(w, f, ahead)) / 7);
  ui.shade({{left, top}, {wide, kHigh}}, with(kInk, 0), with(kInk, .74f), {0, 1});
  ui.rect({{left, line}, {wide, 44}}, with(kInk, .80f), 4);
  for (int k = 0; k < 3; ++k) {
    const float x = left + kLane * float(k), held = f.sustained[k] > 0 ? 1.f : 0.f, fresh = lanes_[k].verdict >= Near ? saturate(1 - lanes_[k].age / .30f) : 0.f;
    ui.shade({{x, line - kHigh * .55f}, {kLane, kHigh * .55f}}, with(kInks[k], 0), with(f.jammed[k] > 0 ? kBad : kInks[k], .10f + .22f * std::max(held, fresh) + (f.jammed[k] > 0 ? .20f : 0.f)), {0, 1});
  }
  for (int k = 0; k <= 3; ++k) ui.shade({{left + kLane * float(k) - 1, top}, {2, kHigh}}, with(kBone, 0), with(kBone, .30f), {0, 1});
  // A line for each beat, and a stronger one where a part begins.
  const int length = w.sheet(f).length;
  for (float in = until(w, f, ahead); in < seen_; in += beat) {
    const float y = high(in);
    const bool begins = std::abs(float(f.songAt) + ahead + in - float(length)) < beat / 2 || std::abs(float(f.songAt) + ahead + in) < beat / 2;
    ui.rect({{left, y - (begins ? 1.f : .5f)}, {wide, begins ? 2.f : 1.f}}, with(begins ? kGlow : kBone, (begins ? .60f : .20f) * seen(y)));
  }
  ui.soft({{left, line - 3}, {wide, 6}}, with(kGlow, .25f + .45f * hit), 10, 3);
  ui.rect({{left, line - 2}, {wide, 4}}, glm::mix(kBrass, kGlow, hit), 2);
  for (const Coming& c : coming(w, f, ahead, seen_)) {
    const int k = c.note->key;
    const float x = left + kLane * float(k) + 6, y = c.sounding ? line : std::min(high(c.in), line + 16), a = seen(y) * (c.in < 0 && !c.sounding ? saturate(1 + c.in / float(w.hand(f).near + w.hand(f).late + 1)) : 1.f);
    const float close = saturate(1 - c.in / beat);
    if (c.note->held > 0) {                                  // a long one has a tail, for as long as the key stays down
      const float end = std::max(top, high(c.in + float(c.note->held)));
      if (end < y) ui.shade({{x + 12, end}, {kLane - 36, y - end}}, with(kInks[k], (c.sounding ? .55f : .30f) * seen(end)), with(kInks[k], (c.sounding ? .95f : .60f) * a), {0, 1}, 6);
    }
    if (c.sounding) { ui.soft({{x, line - 6}, {kLane - 12, 12}}, with(kInks[k], .9f), 12, 6); continue; }
    if (c.together) ui.rect({{left + 8, y - 2}, {wide - 16, 4}}, with(kGlow, .45f * a), 2);
    const Box note{{x, y - kNote / 2}, {kLane - 12, kNote}};
    ui.soft(note, with(kInks[k], (.20f + .55f * close * close) * a), 9, 7);
    ui.shade(note, glm::mix(with(kInks[k], a), with(kBone, a), .35f), with(kInks[k], a), {0, 1}, 7);
    ui.rect({{note.pos.x + 8, note.pos.y + 4}, {note.size.x - 16, 2}}, with(kBone, .65f * a), 1);
  }
  for (int k = 0; k < 3; ++k) {
    const Lane& l = lanes_[k];
    const float stuck = f.jammed[k] > 0 ? 1.f : 0.f, name = Ui::keyWidth(kKeys[k], 28), fresh = l.verdict >= Near ? saturate(1 - l.age / .28f) : 0.f;
    const glm::vec2 cap(left + kLane * (float(k) + .5f) + stuck * std::sin(ahead * 2.4f + float(f.jammed[k]) * 2.4f) * 3, line + 23);
    if (fresh > 0) ui.soft({{left + kLane * float(k) + 6, line - 10}, {kLane - 12, 20}}, with(l.verdict == Sharp ? kInks[k] : kBone, (l.verdict == Sharp ? 1.f : .5f) * fresh), 16 + 14 * (1 - fresh), 10);
    ui.key({cap.x - name / 2, cap.y}, kKeys[k], 28, stuck > 0 ? .35f : 1.f);
    if (l.verdict < 0 || l.age > .7f) continue;
    const char* word = l.missed ? "Missed" : l.verdict == Sharp ? "Perfect" : l.verdict == Near ? "Good" : "Wrong";
    const glm::vec4 c = l.verdict == Sharp ? kGlow : l.verdict == Near ? kBone : kBad;
    ui.text({cap.x, line - 30 - ease(saturate(l.age / .4f)) * 14}, word, {l.verdict == Sharp ? 22.f + 5 * saturate(1 - l.age / .1f) : 18.f, with(c, saturate((.7f - l.age) / .3f)), kNarrow, .05f, 1});
  }
}

void SongView::draw(Ui& ui, const World& w, const Fighter& f, float ahead, const glm::vec2 (&spots)[kPlaces]) const {
  using namespace tone;
  const auto units = [&](glm::vec2 pixels) { return pixels / ui.k - ui.origin; };
  const MusicDef& m = w.def(f.def).music;
  if (f.playing() && open_ > 0) {
    const float before = ui.alpha;
    ui.alpha *= open_;
    lanes(ui, w, f, ahead);
    ui.alpha = before;
  }
  if (blow_.verdict >= Near && blow_.age < .45f) {
    const float a = saturate((.45f - blow_.age) / .25f);
    ui.text(units(spots[0]) + glm::vec2(0, 14), blow_.verdict == Sharp ? "On the beat" : "Close", {blow_.verdict == Sharp ? 18.f : 15.f, with(blow_.verdict == Sharp ? kGlow : kDim, a), kNarrow, .05f, 1});
  }
  // The run: how many in a row, and how far the next stage is.
  if (shown_ >= 2) {
    const glm::vec2 at = units(spots[1]);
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
  if (levelAge_ < 1.6f && level_ > 0) {                       // the part went well
    const float in = saturate(levelAge_ / .12f), a = in * saturate((1.6f - levelAge_) / .5f);
    char word[32];
    std::snprintf(word, sizeof word, "FASTER  +%d%%", int(std::lround((m.levels[size_t(level_)] / m.levels[0] - 1) * 100)));
    ui.text(units(spots[2]) - glm::vec2(0, 10 * ease(saturate(levelAge_ / .8f))), word, {25.f + 8 * (1 - in), with(kGlow, a), kNarrow, .12f, 1});
  }
  if (endAge_ < 1.5f) {
    const float in = saturate(endAge_ / .12f), a = in * saturate((1.5f - endAge_) / .4f);
    char word[32];
    if (flawless_) std::snprintf(word, sizeof word, "FLAWLESS"); else std::snprintf(word, sizeof word, "%d%% PLAYED", int(std::lround(well_ * 100)));
    ui.text(units(spots[2]) - glm::vec2(0, 10 * ease(saturate(endAge_ / .8f))), word, {flawless_ ? 34.f + 12 * (1 - in) : 22.f, with(flawless_ ? kGlow : kBone, a), flawless_ ? int(kTitle) : int(kNarrow), .14f, 1});
  }
}
}
