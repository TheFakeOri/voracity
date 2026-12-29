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
  const int every = beat(f), past = f.pulse % every;
  return past * 2 > every ? every - past : -past;
}
Verdict World::judged(const Fighter& f, int off) const {
  const MusicDef::Hand& h = hand(f);
  const int by = off < 0 ? std::max(0, -off - h.late) : off;
  return by <= h.sharp ? Sharp : by <= h.near ? Near : Off;
}
float World::melody(const Fighter& f) const {
  if (!f.playing()) return 0;
  const int notes = int(sheet(f).notes.size());
  int over = 0;
  for (int i = 0; i < notes; ++i) over += f.songDone >> unsigned(i) & 1;
  const int sour = std::max(0, f.songWrong - (over - f.songSharp - f.songNear));      // the other mistakes are notes that went by
  return std::clamp((float(f.songSharp) + kNearly * float(f.songNear) - .3f * float(sour)) / float(std::max(1, notes)), 0.f, 1.f);
}
float World::earned(const Fighter& f) const { return f.playing() ? (f.songGood + melody(f)) / float(piece(f).parts.size()) : 0; }
bool World::applauded(const Fighter& f) const {
  if (!f.playing()) return false;
  const int over = f.songPart + 1, whole = int(piece(f).parts.size());
  const MusicDef& m = def(f.def).music;
  return over >= whole && over < whole + m.encores && f.songGood + melody(f) >= m.ovation * float(over);
}
float World::played(const Fighter& f) const {
  if (!f.playing()) return 0;
  return std::clamp((float(f.songPart) + float(f.songAt) / float(sheet(f).length)) / float(piece(f).parts.size()), 0.f, 1.f);
}
float World::untilSwell(const Fighter& f) const {
  const MusicDef::Swell& s = def(f.def).music.swell;
  if (s.every <= 0 || f.playing()) return -1;
  const int half = beat(f) / 2, round = s.every * beat(f), at = (f.pulse + half) % round, begins = (s.every - s.beats) * beat(f);
  return at >= begins ? 0.f : float(begins - at) / float(beat(f));
}
float World::flair(const Fighter& f) const {
  const MusicDef& m = def(f.def).music;
  return m.power(f.speed, f.touch) * m.levels[f.level] * (1 + m.boost(f.run));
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

void World::Ops::leak(Fighter& f, float wind) {
  if (w.phase_ != Phase::Fighting || (f.bellows -= wind) > kEps) return;
  // Nothing is left in the bellows. No chord, the whole wait, and the organ has to draw breath before anything else is played.
  const MusicDef& music = w.def(f.def).music;
  Event& e = emit(EventKind::Sung, f, dirOf(f.facing), f.songSlot);
  e.def = f.def, e.pick = f.songPick, e.note = -2;
  silence(f);
  f.songSlot = -1, f.hush = kHush, f.bellows = 0, f.run = f.level = 0, f.carry = 0;
  for (uint8_t& s : f.sustained) s = 0;
  for (int s = 0; s < kInputSlots; ++s) if (w.def(f.def).abilities[s].song.exists()) f.cooldown[s] = std::max(f.cooldown[s], music.breath);
}

void World::Ops::keepTime(Fighter& f, const Input& in) {
  const MusicDef& music = w.def(f.def).music;
  if (!music.exists()) return;
  if (f.beat == 0) f.beat = w.beat(f);
  ++f.pulse;
  if (f.hush > 0) --f.hush;
  for (uint8_t& j : f.jammed) if (j > 0) --j;
  f.calm += kStep;
  if (f.calm > music.calm && f.run > 0) falter(f), f.calm = music.calm - kFades;
  if (f.playing() && in.tune == kEndSong && f.stunned <= 0) {
    chord(f, in.aim);
    closeSong(f);
  }
  if (!f.playing()) {
    if (in.tune > 0 && int(in.tune) <= music.choices()) f.speed = uint8_t((in.tune - 1) / MusicDef::kHands), f.touch = uint8_t((in.tune - 1) % MusicDef::kHands);
    if (f.level > 0 && w.phase_ == Phase::Fighting && (f.carry -= kStep) <= 0) f.level = 0, f.carry = 0;
    // The pace only changes on a beat, so that no choice can bring one closer.
    if (const int next = music.speeds[f.speed].beats[f.level]; f.beat != next && f.pulse % f.beat == 0) f.beat = next, f.pulse = 0;
    return;
  }
  if (++f.songAt == 0) f.beat = f.songBeat, f.pulse = 0;
  const SongDef::Sheet& v = w.sheet(f);
  const MusicDef::Hand& hand = w.hand(f);
  for (size_t i = 0; i < v.notes.size(); ++i) {
    if (f.songDone & bit(int(i)) || f.songAt <= v.notes[i].at + hand.near + hand.late) continue;
    f.songDone |= bit(int(i));
    if (w.phase_ != Phase::Fighting) continue;             // whoever has won may play on, or let it be
    ++f.songWrong;
    falter(f);
    Event& e = emit(EventKind::Missed, f, dirOf(f.facing), f.songSlot);
    e.def = f.def, e.pick = v.notes[i].key, e.note = int(i);
    leak(f, hand.miss);
    if (!f.playing()) return;
  }
  const bool last = size_t(f.songPart) + 1 >= w.piece(f).parts.size() && !w.applauded(f);
  // The next part begins a moment before its first beat, as a key may be early as well.
  if (f.songAt < v.length - (last ? 0 : hand.near + 1)) return;
  const float well = w.melody(f);
  if (last || (well < music.poor && w.phase_ == Phase::Fighting)) {
    chord(f, in.aim);
    return closeSong(f, w.earned(f) <= 0 || !last);
  }
  f.songGood += well, f.songFaults += f.songWrong;
  if (++f.songPart; w.again(f)) f.level = uint8_t(std::min(size_t(f.level) + 1, music.levels.size() - 1));
  else if (well >= music.good) f.level = uint8_t(std::min(int(f.level) + 1, std::max(int(f.level), music.top())));
  f.songAt -= v.length + (w.again(f) ? kOvation * w.beat(f) : 0), f.songBeat = music.speeds[f.speed].beats[f.level];
  f.songDone = 0, f.songSharp = f.songNear = f.songWrong = 0;
  for (uint8_t& s : f.sustained) s = 0;
}

void World::Ops::openSong(Fighter& f, int slot, int pick) {
  if (f.playing()) chord(f, f.castPoint), closeSong(f);
  const MusicDef& music = w.def(f.def).music;
  const int beat = w.beat(f), first = f.pulse + (w.def(f.def).ability(slot, pick).song.lead + w.hand(f).lead) * beat;
  f.songSlot = int8_t(slot), f.songPick = uint8_t(pick), f.songPart = 0, f.bellows = 1, ++f.songs;
  // Any piece but those that came since all of them did, and never the same twice in a row.
  const uint32_t all = uint32_t((uint64_t(1) << w.song(f).pieces.size()) - 1);
  uint32_t& heard = f.heard[slot];
  if ((heard & all) == all) heard = 0;
  int left = 0;
  for (size_t i = 0; i < w.song(f).pieces.size(); ++i) left += !(heard >> i & 1);
  int nth = std::min(left - 1, int(random() * float(left)));
  for (f.songPiece = 0; heard >> f.songPiece & 1 || nth-- > 0;) ++f.songPiece;
  heard |= uint32_t(1) << f.songPiece;
  if (heard == all) heard = w.song(f).pieces.size() > 1 ? uint32_t(1) << f.songPiece : 0;
  f.songAt = f.pulse - (first + beat - 1) / beat * beat;   // the next beat that leaves enough time
  f.songBeat = music.speeds[f.speed].beats[f.level], f.carry = music.carry;
  f.songDone = 0, f.songSharp = f.songNear = f.songWrong = f.songFaults = 0, f.songGood = 0, f.songChord = false;
  for (int k = 0; k < kKeys; ++k) f.sustained[k] = f.jammed[k] = 0;
}

// What the song has brought up goes down again with it.
void World::Ops::silence(const Fighter& f) {
  if (f.songSlot == Slot::Ult) for (Thing& t : w.things_) if (t.owner == f.id && t.slot == Slot::Ult) t.age = std::max(t.age, w.kind(t).life * t.longer);
}
void World::Ops::closeSong(Fighter& f, bool apart) {
  if (!f.playing()) return;
  const MusicDef& music = w.def(f.def).music;
  const float far = w.played(f);
  const int faults = f.songFaults + f.songWrong;
  Event& e = emit(EventKind::Sung, f, dirOf(f.facing), f.songSlot);
  e.def = f.def, e.pick = f.songPick, e.amount = w.earned(f), e.note = apart ? -3 : far >= 1 ? faults : -1;
  f.cooldown[f.songSlot] *= (music.cut + (1 - music.cut) * far) * (far >= 1 && faults == 0 ? 1 - w.song(f).flawless : 1.f);
  silence(f);
  f.level = uint8_t((std::min(int(f.level), music.top()) + 1) / 2);      // half of the way is kept for the next song, if it begins soon enough
  f.songSlot = -1, f.hush = kHush, f.carry = music.carry;
  for (uint8_t& s : f.sustained) s = 0;
}

void World::Ops::chord(Fighter& f, glm::vec2 aim) {
  if (f.songChord || !f.playing()) return;
  f.songChord = true;
  if (const float worth = w.earned(f); worth > 0) sing(f, w.song(f).finale, worth, aim);
}

// What a note does: like a cast, but it never holds the fighter up.
void World::Ops::sing(Fighter& f, const std::vector<Effect>& effects, float strength, glm::vec2 aim) {
  const Extent extent = w.extent(f, f.songSlot);
  const float longer = 1 + w.stats(f).abilities + w.gift(f, f.songSlot).abilities, less = std::min(1.f, strength);
  strength *= w.flair(f);
  for (const Effect& e : effects) {
    Effect now = scaled(e, extent);
    now.damage *= strength, now.knockback *= less, now.stun *= less, now.heal *= strength, now.shield *= strength;
    now.shieldTime *= longer, now.burn *= longer;
    perform(f, now, aim, f.songSlot, f.songPick);
  }
}

void World::Ops::playKey(Fighter& f, int key, bool pressed, const Input& in) {
  const MusicDef& music = w.def(f.def).music;
  const SongDef& song = w.song(f);
  const SongDef::Sheet& v = w.sheet(f);
  const bool able = f.stunned <= 0 && f.entering <= 0;
  if (uint8_t& held = f.sustained[key]; held > 0) {        // an organ sounds for as long as the key is down
    const SongDef::Note& n = v.notes[size_t(held - 1)];
    const int since = f.songAt - n.at;
    if (!in.hold[kLastSkill[key]] || !able || since > n.held) held = 0;
    else if (since > 0 && since % (f.songBeat / 2) == 0) sing(f, song.sustain, 1, in.aim);
  }
  if (!pressed || !able || f.jammed[key] > 0) return;
  int best = -1, off = 0, left = 0;
  for (size_t i = 0; i < v.notes.size(); ++i) {
    if (f.songDone & bit(int(i))) continue;
    ++left;
    const int ahead = v.notes[i].at - f.songAt;
    if (v.notes[i].key == key && (best < 0 || std::abs(ahead) < std::abs(off))) best = int(i), off = ahead;
  }
  if (left == 0) return;                                   // the last note of the part is over, nothing can go wrong any more
  const Verdict verdict = best < 0 ? Off : w.judged(f, off);
  if (verdict == Off) {                                    // a wrong note. The key sticks for a moment, so that hammering on all of them leads nowhere
    ++f.songWrong;
    f.jammed[key] = uint8_t(music.jam);
    inTime(f, Off, f.songSlot);
    Event& e = w.events_.back();
    e.def = f.def, e.pick = key;
    return leak(f, w.hand(f).stray);
  }
  const SongDef::Note& n = v.notes[size_t(best)];
  f.songDone |= bit(best);
  ++(verdict == Sharp ? f.songSharp : f.songNear);
  f.bellows = std::min(1.f, f.bellows + w.hand(f).mend * (verdict == Sharp ? 1.f : .5f));
  if (n.held > 0) f.sustained[key] = uint8_t(best + 1);
  inTime(f, verdict, f.songSlot);
  Event& e = w.events_.back();
  e.def = f.def, e.pick = key, e.note = best, e.item = n.tone;
  sing(f, song.keys[key], v.worth * (verdict == Sharp ? 1.f : kNearly), in.aim + glm::vec2(song.spread * float(key - 1), 0));      // left is left on the screen as well
  if (left == 1 && size_t(f.songPart) + 1 >= w.piece(f).parts.size() && !w.applauded(f)) chord(f, in.aim);
}

// ---- bots
void World::Ops::accompany(const Fighter& self, Input& in) {
  const MusicDef& music = w.def(self.def).music;
  if (!music.exists() || self.act == Act::Dead || (w.phase_ != Phase::Fighting && !self.playing())) return;
  // By BotLevel: steps it is off, how often it leaves a note out, the speed and the notes it chooses, whether it goes on striking during a song, and how many encores it gives.
  struct Habit { float loose, forgets; int speed, hand; bool strikes; int encores; };
  constexpr Habit kHabits[4] = {{7.f, .15f, 0, 0, false, 0}, {6.f, .10f, 1, 0, false, 0}, {3.6f, .04f, 1, 1, true, 1}, {1.7f, .0f, 2, 1, true, 2}};
  Memory& m = w.memory_[size_t(self.id)];
  const Habit& habit = kHabits[size_t(m.level)];
  const auto off = [&](uint32_t seed) {                    // between -1.5 and 1.5, mostly close to 0
    const auto part = [&](unsigned shift) { return float(seed >> shift & 255) / 255.f - .5f; };
    return int(std::lround((part(0) + part(8) + part(16)) * habit.loose));
  };
  const auto strike = [&] {
    const int beat = w.beat(self);
    if (self.pulse % beat == beat / 2) m.swing = off(uint32_t(random() * 16777215.f));
    if (in.hold[Slot::Attack]) in.hold[Slot::Attack] = (self.pulse + 1 - m.swing) % beat == 0;
  };
  if (!self.playing()) {
    in.tune = uint8_t(1 + std::min(habit.speed, int(music.speeds.size()) - 1) * MusicDef::kHands + habit.hand);
    return strike();
  }
  in.hold[Slot::Ult] = false;
  for (const int s : kLastSkill) in.hold[s] = false;
  if (habit.strikes) strike(); else in.hold[Slot::Attack] = false;
  // A song is long. Between two parts it is given up for the great organ, though not before it has come far enough for a chord that counts, or for the lullaby by whoever is badly hurt.
  const bool greater = self.songSlot != Slot::Ult && self.cooldown[Slot::Ult] <= 0 && w.earned(self) >= .5f, hurt = self.songSlot != Slot::Ult && self.songSlot != Slot::Skill2 && self.cooldown[Slot::Skill2] <= 0 && self.health < w.most(self) * .4f;
  if (self.songPart > 0 && self.songAt == 0 && (greater || hurt || idles(self) || int(self.songPart) >= int(w.piece(self).parts.size()) + habit.encores)) in.tune = kEndSong;
  const SongDef::Sheet& v = w.sheet(self);
  const uint32_t which = uint32_t(self.id * 64 + w.round_ * 1024 + self.songs * 7);
  const int near = w.hand(self).near;
  for (size_t i = 0; i < v.notes.size(); ++i) {
    const SongDef::Note& n = v.notes[i];
    const uint32_t luck = mixed(which, uint32_t(i), uint32_t(self.songPart));
    if (float(luck >> 24) / 256.f < habit.forgets) continue;
    const int at = self.songAt + 1 - n.at;                 // where the song will be once the key goes down
    if (self.songDone & bit(int(i)) ? int(self.sustained[n.key]) == int(i) + 1 && at <= n.held + 1 : at == off(luck) || (n.held > 0 && at > off(luck) && at <= near)) in.hold[kLastSkill[n.key]] = true;
  }
}
// Whether the song does nobody any good: nobody is close enough to be hit, or there is nothing left to heal.
bool World::Ops::idles(const Fighter& self) const {
  const SongDef& song = w.song(self);
  float reach = 0, heals = 0;
  for (const std::vector<Effect>& key : song.keys) for (const Effect& e : key) reach = std::max(reach, e.range + e.radius), heals += e.heal;
  if (heals > 0 && self.health < w.most(self) * .95f) return false;
  for (const Fighter& o : w.fighters_) if (o.team != self.team && o.act != Act::Dead && glm::length(o.pos - self.pos) < reach + 1) return false;
  return true;
}
}  // namespace vor
