#include "ops.h"
#include <algorithm>
#include <cmath>
// Music: a beat that never stops, blows that want to land on it, and songs that are played key by key.
namespace vor {
namespace {
constexpr float kEps = 1e-4f;
constexpr int kKeys = 3, kLastSkill[kKeys] = {Slot::Skill, Slot::Skill2, Slot::Skill3};
constexpr uint8_t kHush = 8;                   // steps
constexpr float kFades = 1.5f;                 // seconds between two stages of a run that fades
uint64_t bit(int n) { return uint64_t(1) << unsigned(n); }
// Always the same for the same numbers, so that a bot can look at a note again without changing its mind.
uint32_t mixed(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u ^ (c + 77u) * 3266489917u;
  h ^= h >> 15, h *= 2246822519u, h ^= h >> 13, h *= 3266489917u;
  return h ^ h >> 16;
}
}  // namespace

int World::toBeat(const Fighter& f) const {
  const int beat = def(f.def).music.beat, past = f.pulse % beat;
  return past * 2 > beat ? beat - past : -past;
}
Verdict World::judged(const Fighter& f, int off) const {
  const MusicDef& m = def(f.def).music;
  const int by = off < 0 ? std::max(0, -off - m.late) : off;
  return by <= m.sharp ? Sharp : by <= m.near ? Near : Off;
}
float World::melody(const Fighter& f) const {
  if (!f.playing()) return 0;
  const int notes = int(verse(f).notes.size());
  int over = 0;
  for (int i = 0; i < notes; ++i) over += f.songDone >> unsigned(i) & 1;
  const int sour = std::max(0, f.songWrong - (over - f.songSharp - f.songNear));      // the other mistakes are notes that went by
  return std::clamp((float(f.songSharp) + kNearly * float(f.songNear) - .3f * float(sour)) / float(std::max(1, notes)), 0.f, 1.f);
}

void World::Ops::inTime(Fighter& f, uint8_t verdict, int slot) {
  Event& e = emit(EventKind::Noted, f, dirOf(f.facing), slot);
  e.amount = float(verdict);
  if (verdict < Near) return falter(f);
  f.run = std::min(f.run + 1, 9999), f.calm = 0;
}
// Down to where the stage below begins, so that one mistake never costs everything.
void World::Ops::falter(Fighter& f) {
  const MusicDef& m = w.def(f.def).music;
  const int stage = m.stage(f.run);
  f.run = stage > 1 ? m.stages[size_t(stage - 2)].run : 0;
}

void World::Ops::keepTime(Fighter& f) {
  const MusicDef& music = w.def(f.def).music;
  if (!music.exists()) return;
  ++f.pulse;
  if (f.hush > 0) --f.hush;
  for (uint8_t& j : f.jammed) if (j > 0) --j;
  f.calm += kStep;
  if (f.calm > music.calm && f.run > 0) falter(f), f.calm = music.calm - kFades;
  if (!f.playing()) return;
  ++f.songAt;
  const SongDef::Verse& v = w.verse(f);
  for (size_t i = 0; i < v.notes.size(); ++i) {
    if (f.songDone & bit(int(i)) || f.songAt <= v.notes[i].at + music.near + music.late) continue;
    f.songDone |= bit(int(i));
    if (w.phase_ != Phase::Fighting) continue;             // whoever has won may play on, or let it be
    ++f.songWrong;
    falter(f);
    Event& e = emit(EventKind::Missed, f, dirOf(f.facing), f.songSlot);
    e.def = f.def, e.pick = v.notes[i].key, e.note = int(i);
  }
  if (f.songAt >= v.length) closeSong(f, true);
}

void World::Ops::openSong(Fighter& f, int slot, int pick) {
  if (f.playing()) closeSong(f, false);
  const MusicDef& music = w.def(f.def).music;
  const SongDef& song = w.def(f.def).ability(slot, pick).song;
  const int first = f.pulse + song.lead, begins = (first + music.beat - 1) / music.beat * music.beat;      // the next beat that leaves enough time
  f.songSlot = int8_t(slot), f.songPick = uint8_t(pick), f.songVerse = uint8_t(f.verses[slot] % song.verses.size());
  f.verses[slot] = uint8_t((f.songVerse + 1u) % song.verses.size());
  f.songAt = f.pulse - begins, f.songDone = 0, f.songSharp = f.songNear = f.songWrong = 0;
  for (int k = 0; k < kKeys; ++k) f.sustained[k] = f.jammed[k] = 0;
}

void World::Ops::closeSong(Fighter& f, bool ended) {
  if (!f.playing()) return;
  const SongDef& song = w.def(f.def).ability(f.songSlot, f.songPick).song;
  Event& e = emit(EventKind::Sung, f, dirOf(f.facing), f.songSlot);
  e.def = f.def, e.pick = f.songPick, e.amount = ended ? w.melody(f) : 0, e.note = f.songWrong;
  if (ended && f.songWrong == 0) f.cooldown[f.songSlot] *= 1 - song.encore;
  f.songSlot = -1, f.hush = kHush;
  for (uint8_t& s : f.sustained) s = 0;
}

// What a note does: like a cast, but it never holds the fighter up.
void World::Ops::sing(Fighter& f, const std::vector<Effect>& effects, float strength, glm::vec2 aim) {
  const Extent extent = w.extent(f, f.songSlot);
  const float longer = 1 + w.stats(f).abilities + w.gift(f, f.songSlot).abilities;
  strength *= 1 + w.def(f.def).music.boost(f.run);
  for (const Effect& e : effects) {
    Effect now = scaled(e, extent);
    now.damage *= strength, now.knockback *= std::min(1.f, strength), now.heal *= strength, now.shield *= strength;
    now.shieldTime *= longer, now.burn *= longer;
    perform(f, now, aim, f.songSlot, f.songPick);
  }
}

void World::Ops::playKey(Fighter& f, int key, bool pressed, const Input& in) {
  const MusicDef& music = w.def(f.def).music;
  const SongDef& song = w.def(f.def).ability(f.songSlot, f.songPick).song;
  const SongDef::Verse& v = w.verse(f);
  const bool able = f.stunned <= 0 && f.entering <= 0;
  if (uint8_t& held = f.sustained[key]; held > 0) {        // an organ sounds for as long as the key is down
    const SongDef::Note& n = v.notes[size_t(held - 1)];
    const int since = f.songAt - n.at;
    if (!in.hold[kLastSkill[key]] || !able || since > n.held) held = 0;
    else if (since > 0 && since % std::max(1, music.beat / 2) == 0) sing(f, song.sustain, 1, in.aim);
  }
  if (!pressed || !able || f.jammed[key] > 0) return;
  int best = -1, off = 0, left = 0;
  for (size_t i = 0; i < v.notes.size(); ++i) {
    if (f.songDone & bit(int(i))) continue;
    ++left;
    const int ahead = v.notes[i].at - f.songAt;
    if (v.notes[i].key == key && (best < 0 || std::abs(ahead) < std::abs(off))) best = int(i), off = ahead;
  }
  if (left == 0) return;                                   // the last note is over, nothing can go wrong any more
  const Verdict verdict = best < 0 ? Off : w.judged(f, off);
  if (verdict == Off) {                                    // a wrong note. The key sticks for a moment, so that hammering on all of them leads nowhere
    ++f.songWrong;
    f.jammed[key] = uint8_t(music.jam);
    inTime(f, Off, f.songSlot);
    Event& e = w.events_.back();
    e.def = f.def, e.pick = key;
    return;
  }
  const SongDef::Note& n = v.notes[size_t(best)];
  f.songDone |= bit(best);
  ++(verdict == Sharp ? f.songSharp : f.songNear);
  if (n.held > 0) f.sustained[key] = uint8_t(best + 1);
  inTime(f, verdict, f.songSlot);
  Event& e = w.events_.back();
  e.def = f.def, e.pick = key, e.note = best, e.fx = n.tone;
  sing(f, song.keys[key], verdict == Sharp ? 1.f : kNearly, in.aim + glm::vec2(song.spread * float(key - 1), 0));      // left is left on the screen as well
  if (left == 1) sing(f, song.finale, w.melody(f), in.aim);
}

// ---- bots
void World::Ops::accompany(const Fighter& self, Input& in) {
  const MusicDef& music = w.def(self.def).music;
  if (!music.exists() || self.act == Act::Dead || (w.phase_ != Phase::Fighting && !self.playing())) return;
  constexpr float kLoose[4] = {9.5f, 7.f, 4.2f, 1.8f}, kForgets[4] = {.22f, .11f, .04f, .0f};    // by BotLevel: steps it is off, and how often it leaves a note out
  Memory& m = w.memory_[size_t(self.id)];
  const auto off = [&](uint32_t seed) {                    // between -1.5 and 1.5, mostly close to 0
    const auto part = [&](unsigned shift) { return float(seed >> shift & 255) / 255.f - .5f; };
    return int(std::lround((part(0) + part(8) + part(16)) * kLoose[size_t(m.level)]));
  };
  if (!self.playing()) {
    if (self.pulse % music.beat == music.beat / 2) m.swing = off(uint32_t(random() * 16777215.f));
    if (in.hold[Slot::Attack]) in.hold[Slot::Attack] = (self.pulse + 1 - m.swing) % music.beat == 0;
    return;
  }
  const SongDef::Verse& v = w.verse(self);
  in.hold[Slot::Attack] = in.hold[Slot::Ult] = false;
  for (const int s : kLastSkill) in.hold[s] = false;
  const uint32_t which = uint32_t(self.id * 64 + w.round_ * 1024 + (self.pulse - self.songAt) * 7);
  for (size_t i = 0; i < v.notes.size(); ++i) {
    const SongDef::Note& n = v.notes[i];
    const uint32_t luck = mixed(which, uint32_t(i), uint32_t(self.songVerse));
    if (float(luck >> 24) / 256.f < kForgets[size_t(m.level)]) continue;
    const int at = self.songAt + 1 - n.at;                 // where the song will be once the key goes down
    if (self.songDone & bit(int(i)) ? int(self.sustained[n.key]) == int(i) + 1 && at <= n.held + 1 : at == off(luck) || (n.held > 0 && at > off(luck) && at <= music.near)) in.hold[kLastSkill[n.key]] = true;
  }
}
}  // namespace vor
