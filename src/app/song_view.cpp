#include "song_view.h"
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kCircle = 1.62f;                          // metres
constexpr float kShare = .285f;                           // of the circle, for each key
constexpr float kBeats = 3.f, kNotice = 78;               // from which on a note can be seen, and in steps at least
constexpr float kLane = 82, kHigh = 306, kFoot = 232, kNote = 20;      // units of the display: a lane, how high it is, how far its line is above the lower edge, a note
constexpr float kFades = .55f;
constexpr const char *kKeys[3] = {"1", "2", "3"}, *kPads[3] = {"3", "2", "1"};             // on a controller the outer two change places, see Game::play
const char* const* keysOf() { return controllerPrompts() ? kPads : kKeys; }
constexpr float kWay[3] = {-kPi / 2, 0, kPi / 2};         // left, below and right on the screen
constexpr glm::vec3 kColor[3] = {{1.f, .40f, .035f}, {.04f, .62f, .56f}, {.95f, .085f, .06f}};
constexpr glm::vec4 kInks[3] = {{1.f, .73f, .27f, 1}, {.36f, .87f, .82f, 1}, {1.f, .42f, .35f, 1}};      // the same for the display
constexpr glm::vec3 kGold{1.f, .62f, .20f}, kSwell{1.f, .30f, .07f};
constexpr float kWarns = 4;                               // beats before a swell from which on it is announced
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
  if (size_t(f.songPart) + 1 < w.piece(f).parts.size() || w.again(f)) {
    const bool more = !w.again(f) || w.applauded(f);
    if (more) add(m.sheet(w.piece(f), f.songPart + 1, f.touch, m.speeds[f.speed].beats[size_t(std::min(int(f.level) + 1, w.again(f) ? int(m.levels.size()) - 1 : std::max(int(f.level), m.top())))]), float(w.sheet(f).length) - now + (w.again(f) ? float(World::kOvation * w.beat(f)) : 0.f), false);
  }
  std::reverse(all.begin(), all.end());
  return all;
}
}

glm::vec4 SongView::ink(int key) { return kInks[key]; }
float SongView::covers(const Ui& ui, glm::vec2 feet) {
  const glm::vec2 at = feet / ui.k - ui.origin - glm::vec2(ui.room.x / 2, ui.room.y - kFoot);
  const float aside = std::max(0.f, std::abs(at.x) - kLane * 1.5f - 20), above = std::max(0.f, -at.y - kHigh), below = std::max(0.f, at.y - 110);
  return saturate(1 - std::max({aside, above, below}) / 45);
}
glm::vec2 SongView::place(int i) {
  return i == 0 ? glm::vec2(-2.4f, -1.2f) : i == 1 ? glm::vec2(2.15f, -1.75f) : glm::vec2(0, -3.1f);
}

void SongView::event(const World& w, const Event& e) {
  if (e.kind == EventKind::Noted) {
    if (e.def >= 0 && e.pick < 3) lanes_[e.pick] = {int(e.amount), 0, false};
    else if (e.def < 0) blow_ = {int(e.amount), 0, false};
    if (int(e.amount) >= Near) run_ = 0;
    else if (e.def >= 0) { if (hurtAge_ < .6f) toldAge_ = 0; hurtAge_ = 0; }
  } else if (e.kind == EventKind::Missed && e.pick < 3) lanes_[e.pick] = {Off, 0, true}, hurtAge_ = std::min(hurtAge_, .12f);
  else if (e.kind == EventKind::Sung && e.note == -2) chokeAge_ = 0, levelAge_ = againAge_ = 9;
  else if (e.kind == EventKind::Sung && e.note == -3 && e.amount < .02f) apartAge_ = 0, levelAge_ = againAge_ = 9;
  else if (e.kind == EventKind::Sung && e.amount > 0 && !chord_) endAge_ = 0, levelAge_ = againAge_ = 9, well_ = e.amount, flawless_ = e.note == 0;
  (void)w;
}
void SongView::update(float dt, const World& w, const Fighter& f) {
  for (Lane& l : lanes_) l.age += dt;
  blow_.age += dt, stageAge_ += dt, levelAge_ += dt, endAge_ += dt, run_ += dt, hurtAge_ += dt, chokeAge_ += dt, againAge_ += dt, beginAge_ += dt, apartAge_ += dt, toldAge_ += dt;
  const MusicDef& m = w.def(f.def).music;
  const int stage = m.stage(f.run);
  if (stage > stage_) stageAge_ = 0;
  if (int(f.level) > level_) { levelAge_ = 0; if (w.again(f)) againAge_ = 0; }
  stage_ = stage, level_ = f.level, shown_ = f.run;
  if (f.playing() && (!was_ || int(f.songs) != song_)) beginAge_ = 0, endAge_ = apartAge_ = chokeAge_ = 9, name_ = w.piece(f).name, by_ = w.piece(f).by, bellows_ = lost_ = 1;
  if (f.playing() && f.songChord && !chord_) endAge_ = 0, levelAge_ = againAge_ = 9, well_ = w.earned(f), flawless_ = f.songFaults + f.songWrong == 0;      // at once, while its last part still runs out
  chord_ = f.playing() && f.songChord;
  was_ = f.playing(), song_ = f.songs;
  if (f.playing()) bellows_ = approach(bellows_, f.bellows, dt * 1.6f), lost_ = bellows_ > lost_ ? bellows_ : approach(lost_, f.bellows, dt * .28f);
  else bellows_ = approach(bellows_, f.bellows, dt * 3);
  heat_ = approach(heat_, f.playing() ? std::min(1.f, float(f.level) / float(std::max(1, m.top()))) : 0.f, dt * .8f);
  pace_ = approach(pace_ <= 0 ? float(w.beat(f)) : pace_, float(w.beat(f)), dt * 6);
  seen_ = seen_ <= 0 || open_ <= 0 ? notice(w, f) : approach(seen_, notice(w, f), dt * 14);      // when the pace changes, nothing jumps
  open_ = approach(open_, f.playing() ? 1.f : 0.f, dt / (f.playing() ? .14f : chokeAge_ < 1 ? .55f : .30f));
}

float SongView::shake() const { return 9 * saturate(1 - hurtAge_ / .28f) * std::sin(hurtAge_ * 70); }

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
  // The swell of his own music: a second ring comes closer during the beats before it, and burns while blows in time are at their strongest.
  if (const float in = w.untilSwell(f); in >= 0 && in <= kWarns) {
    const float near = 1 - in / kWarns, slow = (1 - t) * (1 - t);
    if (in > 0) s.decals.push_back({DecalShape::Ring, pos, 0, {r + .22f + 1.9f * in / kWarns, .05f + .05f * near}, glm::vec4(kSwell, quiet * near * .75f), 1});
    else {
      s.decals.push_back({DecalShape::Ring, pos, 0, {r + .22f, .10f + .10f * slow}, glm::vec4(kSwell * 1.4f, quiet * (.55f + .45f * slow)), 1});
      s.decals.push_back({DecalShape::Disc, pos, 0, {r + .22f, 0}, glm::vec4(kSwell, quiet * (.10f + .30f * slow)), 1});
    }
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
void SongView::lanes(Ui& ui, const World& w, const Fighter& f, float ahead, float veiled) const {
  using namespace tone;
  const float full = 1 - .78f * smooth(veiled);
  const float wide = kLane * 3, left = (ui.room.x - wide) / 2 + shake(), line = ui.room.y - kFoot, top = line - kHigh, beat = float(w.beat(f));
  const auto high = [&](float steps) { return line - kHigh * steps / seen_; };
  const auto seen = [&](float y) { return saturate((y - top) / (kHigh * .30f)); };           // comes out of nothing at the top
  const float hit = saturate(1 - std::min(until(w, f, ahead), beat - until(w, f, ahead)) / 7);
  const bool again = w.again(f), rests = f.songAt < 0 && (f.songPart == 0 || again), weak = f.bellows < .35f;
  const float throb = .5f + .5f * std::sin(ahead * .0f + float(f.pulse) * .28f), sour = saturate(1 - hurtAge_ / .35f);
  ui.soft({{left - 8, top + kHigh * .35f}, {wide + 16, kHigh * .65f + 40}}, with(kInk, .50f * full), 34, 10);
  ui.shade({{left, top}, {wide, kHigh}}, with(kInk, 0), with(kInk, .76f * full), {0, 1});
  // The better the song goes, the hotter the board glows from below. Out of wind it goes red.
  const glm::vec4 fire = glm::mix(kBrass, kGlow, heat_);
  if (heat_ > 0) ui.shade({{left, line - kHigh * (.25f + .55f * heat_)}, {wide, kHigh * (.25f + .55f * heat_)}}, with(fire, 0), with(fire, (.06f + .16f * heat_) * (.6f + .4f * hit) * (.4f + .6f * full)), {0, 1});
  if (again) for (const float x : {left - 5, left + wide + 1}) ui.shade({{x, top}, {4, kHigh}}, with(kGlow, 0), with(kGlow, .55f + .45f * hit), {0, 1});
  if (weak || sour > 0) ui.shade({{left, line - kHigh * .5f}, {wide, kHigh * .5f}}, with(kBad, 0), with(kBad, std::max(.34f * sour, weak ? .10f + .14f * throb : 0.f)), {0, 1});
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
  for (int k = 0; k < 3; ++k) {                              // how each press was, behind the notes that come next
    const Lane& l = lanes_[k];
    if (l.verdict < 0 || l.age > .5f) continue;
    const char* word = l.missed ? "Missed" : l.verdict == Sharp ? "Perfect" : l.verdict == Near ? "Good" : "Wrong";
    const glm::vec4 c = l.verdict == Sharp ? kGlow : l.verdict == Near ? kBone : kBad;
    ui.text({left + kLane * (float(k) + .5f), line - 30 - ease(saturate(l.age / .4f)) * 14}, word, {l.verdict == Sharp ? 21.f + 5 * saturate(1 - l.age / .1f) : 18.f, with(c, .9f * saturate((.5f - l.age) / .25f)), kNarrow, .05f, 1});
  }
  ui.layer();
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
  const char* const* keys = keysOf();
  for (int k = 0; k < 3; ++k) {
    const Lane& l = lanes_[k];
    const float stuck = f.jammed[k] > 0 ? 1.f : 0.f, name = Ui::keyWidth(keys[k], 28), fresh = l.verdict >= Near ? saturate(1 - l.age / .28f) : 0.f;
    const glm::vec2 cap(left + kLane * (float(k) + .5f) + stuck * std::sin(ahead * 2.4f + float(f.jammed[k]) * 2.4f) * 3, line + 23);
    if (fresh > 0) ui.soft({{left + kLane * float(k) + 6, line - 10}, {kLane - 12, 20}}, with(l.verdict == Sharp ? kInks[k] : kBone, (l.verdict == Sharp ? 1.f : .5f) * fresh), 16 + 14 * (1 - fresh), 10);
    if (rests) ui.soft({cap - glm::vec2(26, 18), {52, 36}}, with(kInks[k], .25f + .55f * hit), 14, 8);      // these are the keys
    ui.key({cap.x - name / 2, cap.y}, keys[k], 28 + (rests ? 5 * hit : 0.f), stuck > 0 ? .35f : 1.f);
  }
  // The bellows, to the left: what mistakes have let out runs away in red.
  const float tall = kHigh * .62f, gx = left - 30, gy = line + 6;
  const glm::vec4 air = glm::mix(kBad, kBone, saturate((bellows_ - .2f) / .4f));
  ui.rect({{gx - 3, gy - tall - 3}, {16, tall + 6}}, with(kInk, .82f), 4);
  if (lost_ > bellows_) ui.rect({{gx, gy - tall * lost_}, {10, tall * (lost_ - bellows_)}}, with(kBad, .85f), 2);
  if (bellows_ > .004f) ui.shade({{gx, gy - tall * bellows_}, {10, tall * bellows_}}, with(air, 1), with(glm::mix(air, kBrass, .45f), 1), {0, 1}, 2);
  if (weak) ui.frame({{gx - 4, gy - tall - 4}, {18, tall + 8}}, with(kBad, .4f + .6f * throb), 2, 5);
  ui.text({gx + 5, gy + 17}, "Wind", {16, weak ? kBad : kBone, kNarrow, .05f, 1});
  if (toldAge_ < 1.8f) {                                      // two wrong ones right after each other: somebody is guessing
    const float a = ease(saturate(toldAge_ / .15f)) * saturate((1.8f - toldAge_) / .5f), big = saturate(1 - toldAge_ / .3f);
    ui.frame({{gx - 6 - 4 * big, gy - tall - 6 - 4 * big}, {22 + 8 * big, tall + 12 + 8 * big}}, with(kBad, a), 2.5f, 5);
    const Letters l{19, with(kBone, a), kNarrow, .03f, 2};
    ui.soft({{gx - 178, gy - tall * .5f - 26}, {166, 52}}, with(kInk, .62f * a), 22, 12);
    ui.text({gx - 20, gy - tall * .5f - 11}, "Wrong keys let", l), ui.text({gx - 20, gy - tall * .5f + 11}, "the wind out", l);
  }
  // The pace, to the right: a rung for each part that went well, and the last ones for the encores.
  const MusicDef& m = w.def(f.def).music;
  const float rx = left + wide + 20, up = saturate(1 - levelAge_ / .7f);
  const int rungs = again ? int(m.levels.size()) : m.top() + 1;
  for (int i = 0; i < rungs; ++i) {
    const bool on = i <= int(f.level), extra = i > m.top();
    const float y = gy - 6 - (tall - 6) * float(i) / float(rungs - 1), long_ = 14 + 16 * float(i) / float(rungs - 1);
    if (i == int(f.level) && up > 0) ui.soft({{rx - 2, y - 4}, {long_ + 4, 10}}, with(kGlow, up), 12, 4);
    ui.rect({{rx, y - 1.5f}, {long_, 4}}, on ? with(extra ? kGlow : glm::mix(kBrass, kGlow, float(i) / float(rungs)), 1) : with(kBone, .18f), 1.5f);
  }
  ui.text({rx, gy + 17}, std::to_string(int(std::lround(3600 / pace_))) + " a minute", {15.f + 5 * up, glm::mix(kBone, kGlow, up), kNarrow, .03f});
  if (levelAge_ < 1.6f && level_ > 0) {                       // the part went well
    const float in = ease(saturate(levelAge_ / .15f)), a = in * saturate((1.6f - levelAge_) / .5f);
    const float y = gy - 6 - (tall - 6) * float(f.level) / float(rungs - 1);
    ui.text({rx + 40 + 10 * in, y}, "LOUDER", {24, with(kGlow, a), kNarrow, .10f});
    if (level_ <= 2) ui.text({rx + 40 + 10 * in, y + 21}, "Stronger and faster", {16, with(kBone, .85f * a), kNarrow, .03f});
  }
  // Before the first note, and in the rest before an encore, the board is empty but for a few words and the beats that are left.
  if (rests && !f.songChord) {
    const float left_ = -(float(f.songAt) + ahead) / beat, a = saturate((left_ + .1f) * 4), word = a * saturate((left_ - 1.4f) * 2.5f), mid = left + wide / 2, y = top + kHigh * .40f;
    const int count = std::clamp(int(std::ceil(left_)), 1, World::kOvation);
    const float tick = saturate(float(count) - left_);                     // 0..1 through this beat
    if (again) {
      ui.soft({{left - 20, y - 60}, {wide + 40, 150}}, with(kInk, .55f * word), 40, 20);
      ui.text({mid, y - 26}, "ENCORE", {50.f + 14 * saturate(1 - againAge_ / .14f), with(kGlow, word), kTitle, .10f, 1});
      const Letters l{19, with(kBone, word), kNarrow, .03f};
      const std::string take = "takes the chord now";
      const float key = Ui::keyWidth("G", 23), all = key + 8 + Ui::width(take, l);
      ui.key({mid - all / 2, y + 86}, "G", 23, word), ui.text({mid - all / 2 + key + 8, y + 86}, take, l);
    } else ui.text({mid, y - 22}, "Get ready", {26, with(kBone, a), kNarrow, .08f, 1});
    ui.text({mid, y + 30}, std::to_string(count), {52.f + 20 * (1 - ease(saturate(tick * 3))), with(kGlow, a * (1 - .45f * tick)), kTitle, 0, 1});
  }
  // What is being played, and by whom.
  if (beginAge_ < 3.4f) {
    const float in = ease(saturate(beginAge_ / .35f)), a = in * saturate((3.4f - beginAge_) / .8f);
    const glm::vec2 at(46 - 22 * (1 - in), ui.room.y - 390);      // above the map, where nothing of the fight is hidden
    ui.soft({at - glm::vec2(60, 40), {470, 96}}, with(kInk, .62f * a), 60, 30);
    ui.rect({{at.x - 16, at.y - 24}, {3, 64 * in}}, with(kBrass, a));
    const float room = left - 74 - at.x, needs = Ui::width(name_, {42, kBone, kTitle, .02f}), size = std::clamp(42 * room / needs, 24.f, 42.f);      // a long name gets smaller instead of running into the lanes
    ui.text(at, Ui::fit(name_, room, {size, kBone, kTitle, .02f}), {size, with(kBone, a), kTitle, .02f + .05f * (1 - in) * (size >= 42 ? 1.f : 0.f)});
    ui.text(at + glm::vec2(1, 30), by_, {19, with(kBrass, a), kNarrow, .08f});
  }
}

void SongView::draw(Ui& ui, const World& w, const Fighter& f, float ahead, const glm::vec2 (&spots)[kPlaces], float veiled, bool watched) const {
  using namespace tone;
  const auto units = [&](glm::vec2 pixels) { return pixels / ui.k - ui.origin; };
  const MusicDef& m = w.def(f.def).music;
  if (f.playing() && open_ > 0) {
    const float before = ui.alpha;
    ui.alpha *= open_;
    lanes(ui, w, f, ahead, veiled);
    ui.alpha = before;
  }
  if (blow_.verdict >= Near && blow_.age < .45f) {
    const float a = saturate((.45f - blow_.age) / .25f);
    ui.text(units(spots[0]) + glm::vec2(0, 14), blow_.verdict == Sharp ? "On the beat" : "Close", {blow_.verdict == Sharp ? 18.f : 15.f, with(blow_.verdict == Sharp ? kGlow : kDim, a), kNarrow, .05f, 1});
  }
  // Four marks above him fill up before the swell and burn down while it lasts.
  if (const float in = w.untilSwell(f); in >= 0 && in <= kWarns && open_ <= 0) {
    const bool on = in == 0;
    const int every = m.swell.every * w.beat(f), at = (f.pulse + w.beat(f) / 2) % every, burnt = on ? (at - (m.swell.every - m.swell.beats) * w.beat(f)) / w.beat(f) : 0;
    const float hit = saturate(1 - std::min(until(w, f, ahead), float(w.beat(f)) - until(w, f, ahead)) / 8);
    const glm::vec2 mid = units(spots[2]) + glm::vec2(0, 6);
    const int marks = on ? m.swell.beats : int(kWarns);
    for (int i = 0; i < marks; ++i) {
      const bool lit = on ? i >= burnt : float(i) < kWarns - in;
      const glm::vec2 c = mid + glm::vec2((float(i) - float(marks - 1) / 2) * 17, 0);
      const float size = lit && on ? 10.f + 3 * hit : 8.f;
      if (lit) ui.soft({c - glm::vec2(size), glm::vec2(2 * size)}, with(on ? kBad : kBrass, on ? .35f + .45f * hit : .25f), 8, size);
      ui.rect({c - glm::vec2(size / 2), glm::vec2(size)}, lit ? with(on ? glm::mix(kGlow, kBone, hit) : kBrass, 1) : with(kInk, .7f), size / 2);
      if (!lit) ui.frame({c - glm::vec2(size / 2), glm::vec2(size)}, with(kBone, .35f), 1, size / 2);
    }
    if (on && watched) ui.soft({mid - glm::vec2(78, 36), {156, 34}}, with(kInk, .72f), 16, 10), ui.text(mid - glm::vec2(0, 20), "STRIKE  +" + std::to_string(int(std::lround(m.swell.boost * 100))) + "%", {21.f + 4 * hit, with(kGlow, 1), kNarrow, .10f, 1});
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
  const glm::vec2 board(ui.room.x / 2, ui.room.y - kFoot - kHigh * .55f);      // where the lanes have just been
  if (chokeAge_ < 1.9f) {                                     // no wind left
    const float in = saturate(chokeAge_ / .10f), a = in * saturate((1.9f - chokeAge_) / .5f);
    const glm::vec2 at = board + glm::vec2(6 * std::sin(chokeAge_ * 60) * saturate(1 - chokeAge_ / .3f), 12 * ease(saturate(chokeAge_ / 1.6f)));
    ui.soft({at - glm::vec2(150, 20), {300, 58}}, with(kInk, .5f * a), 40, 20);
    ui.text(at, "OUT OF WIND", {34.f + 10 * (1 - in), with(kBad, a), kTitle, .12f, 1});
    ui.text(at + glm::vec2(0, 27), "Too many mistakes let it all out", {17, with(kBone, .9f * a), kNarrow, .03f, 1});
  }
  if (apartAge_ < 2.2f) {                                     // hardly anything of it was played
    const float in = saturate(apartAge_ / .15f), a = in * saturate((2.2f - apartAge_) / .5f);
    ui.soft({board - glm::vec2(200, 22), {400, 62}}, with(kInk, .5f * a), 40, 20);
    ui.text(board, "THE SONG FELL APART", {30, with(kBone, a), kTitle, .08f, 1});
    const Letters l{18, with(kBone, .9f * a), kNarrow, .03f};
    const char* const* keys = keysOf();
    const std::string before = "Press", after = "when the notes reach the line";
    float all = Ui::width(before, l) + Ui::width(after, l) + 22;
    for (int k = 0; k < 3; ++k) all += Ui::keyWidth(keys[k], 22) + 5;
    float x = board.x - all / 2;
    x += ui.text({x, board.y + 30}, before, l) + 9;
    for (int k = 0; k < 3; ++k) x += ui.key({x, board.y + 30}, keys[k], 22, a) + 5;
    ui.text({x + 6, board.y + 30}, after, l);
  }
  if (endAge_ < 1.9f) {                                       // the last chord
    const float in = saturate(endAge_ / .10f), a = in * saturate((1.9f - endAge_) / .5f), slam = 1 - ease(saturate(endAge_ / .22f));
    const std::string worth = std::to_string(int(std::lround(well_ * 100))) + "%";
    ui.soft({board - glm::vec2(170, 34), {340, 84}}, with(kInk, .50f * a), 44, 24);
    if (flawless_) ui.soft({board - glm::vec2(150, 14), {300, 28}}, with(kGlow, .35f * a * saturate(1 - endAge_ / .8f)), 34, 14);
    ui.text(board, flawless_ ? "FLAWLESS" : well_ >= .8f ? "SUPERB" : well_ >= .5f ? "WELL PLAYED" : "PLAYED", {(flawless_ ? 50.f : well_ >= .5f ? 38.f : 26.f) + 26 * slam, with(flawless_ || well_ >= .8f ? kGlow : kBone, a), kTitle, .10f, 1});
    ui.text(board + glm::vec2(0, 34), "The chord sounds at " + worth, {19, with(kBone, .9f * a), kNarrow, .04f, 1});
  }
}
}
