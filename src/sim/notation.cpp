#include "notation.h"
#include <algorithm>
#include <cmath>
#include <map>
// Music as a text: chords beat by beat, and tunes as tones, which find their keys by themselves.
namespace vor {
namespace {
using namespace jsonio;
constexpr int kHalves[7] = {9, 11, 0, 2, 4, 5, 7};                  // half tones from C, for a to g

std::vector<std::string> split(const std::string& text, const char* at) {
  std::vector<std::string> all;
  for (size_t i = text.find_first_not_of(at); i != std::string::npos;) {
    const size_t end = text.find_first_of(at, i);
    all.push_back(text.substr(i, end - i));
    i = text.find_first_not_of(at, end);
  }
  return all;
}
// A letter and what is sharp or flat about it. Takes both from the front of `s`; -1 = there is none.
int letter(std::string& s) {
  if (s.empty()) return -1;
  const char c = char(s[0] | 32);
  if (c < 'a' || c > 'g') return -1;
  int tone = kHalves[c - 'a'];
  s.erase(0, 1);
  if (!s.empty() && s[0] == '#') ++tone, s.erase(0, 1);
  else if (!s.empty() && s[0] == 'b') --tone, s.erase(0, 1);
  return (tone + 12) % 12;
}
SongDef::Chord chordOf(const Node& n, std::string s) {
  static const std::map<std::string, std::vector<int>> kinds = {{"", {0, 4, 7}}, {"m", {0, 3, 7}}, {"7", {0, 4, 7, 10}}, {"m7", {0, 3, 7, 10}}, {"maj7", {0, 4, 7, 11}}, {"dim", {0, 3, 6}}, {"dim7", {0, 3, 6, 9}},
    {"m7b5", {0, 3, 6, 10}}, {"aug", {0, 4, 8}}, {"sus4", {0, 5, 7}}, {"sus2", {0, 2, 7}}, {"5", {0, 7}}, {"6", {0, 4, 7, 9}}, {"m6", {0, 3, 7, 9}}};
  const std::string whole = s;
  SongDef::Chord c;
  const int root = letter(s);
  if (root < 0) n.fail("has the chord \"" + whole + "\", which must begin with a letter from A to G");
  std::string bass;
  if (const size_t slash = s.find('/'); slash != std::string::npos) bass = s.substr(slash + 1), s.resize(slash);
  const auto kind = kinds.find(s);
  if (kind == kinds.end()) n.fail("has the chord \"" + whole + "\"; after the letter there can be m, 7, m7, maj7, dim, dim7, m7b5, aug, sus4, sus2, 5, 6 or m6");
  c.root = c.bass = uint8_t(root);
  for (const int t : kind->second) c.tones |= uint16_t(1 << t);
  if (!bass.empty()) {
    const std::string was = bass;
    const int tone = letter(bass);
    if (tone < 0 || !bass.empty()) n.fail("has the bass \"" + was + "\", which must be a letter from A to G");
    c.bass = uint8_t(tone);
  }
  return c;
}

struct Tap { double at = 0, held = 0; int key = -1, tone = 0; };    // in beats

// Beats are apart by spaces. What a beat holds is split evenly by commas: tones that sound together are joined by "+", "-" is a rest and "~" goes on holding the tone before.
std::vector<Tap> tune(const Node& n, int beats) {
  std::vector<Tap> all;
  const std::vector<std::string> words = split(n.string(), " |\n\t");
  if (int(words.size()) != beats) n.fail("has " + std::to_string(words.size()) + " beats, but there are " + std::to_string(beats) + " chords");
  for (size_t b = 0; b < words.size(); ++b) {
    const std::vector<std::string> bits = split(words[b], ",");
    for (size_t i = 0; i < bits.size(); ++i) {
      if (bits[i] == "-") continue;
      const double at = double(b) + double(i) / double(bits.size()), end = double(b) + double(i + 1) / double(bits.size());
      if (bits[i] == "~") {
        if (all.empty()) n.fail("begins with \"~\", but there is nothing to hold yet");
        for (size_t k = all.size(); k-- > 0 && all[k].at == all.back().at;) all[k].held = end - all[k].at;
        continue;
      }
      for (std::string s : split(bits[i], "+")) {
        const std::string was = s;
        Tap t; t.at = at;
        if (s[0] >= '1' && s[0] <= '3') t.key = s[0] - '1', s.erase(0, 1);
        const int tone = letter(s);
        if (tone < 0 || s.size() != 1 || s[0] < '1' || s[0] > '7') n.fail("has the note \"" + was + "\" in beat " + std::to_string(b + 1) + ", which must be a letter from a to g, # or b if it needs one, and an octave from 1 to 7");
        t.tone = tone + 12 * (s[0] - '0' + 1);
        all.push_back(t);
      }
    }
  }
  // A held note is let go a little before the next one. What is too short to be held is only a tap.
  for (Tap& t : all) if (t.held > 0) t.held = t.held > .9 ? t.held - .3 : 0;
  return all;
}

// The keys: up goes to the right, down to the left, and the same tone stays where it is. A leap goes to the outer key.
void lay(std::vector<Tap>& notes) {
  int lowest = 127, highest = 0;
  for (const Tap& t : notes) lowest = std::min(lowest, t.tone), highest = std::max(highest, t.tone);
  double last[3] = {-9, -9, -9};                                     // when each key was let go
  int before = -1, tone = 0;
  for (size_t i = 0; i < notes.size();) {
    size_t end = i;
    while (end < notes.size() && notes[end].at == notes[i].at) ++end;
    if (end - i > 1) {                                               // together: from the left to the right, as high as they are
      std::sort(notes.begin() + std::ptrdiff_t(i), notes.begin() + std::ptrdiff_t(end), [](const Tap& a, const Tap& b) { return a.tone < b.tone; });
      int from = 0, to = 2;                                          // two of them leave out a key that was only just let go
      if (end - i == 2) { if (notes[i].at - last[0] < .45) from = 1; else if (notes[i].at - last[2] < .45) to = 1; }
      for (size_t k = i; k < end; ++k) if (notes[k].key < 0) notes[k].key = k == i ? from : k + 1 == end ? to : 1;
    } else if (Tap& t = notes[i]; t.key < 0) {
      int key = before < 0 ? (highest - lowest < 3 ? 1 : std::clamp((t.tone - lowest) * 3 / (highest - lowest + 1), 0, 2)) : t.tone > tone ? before + 1 : t.tone < tone ? before - 1 : before;
      if (before >= 0 && std::abs(t.tone - tone) > 4) key = t.tone > tone ? 2 : 0;       // a leap goes all the way
      if (key > 2 || key < 0) key = key < 0 ? 2 : 0;                 // past the edge a step comes in again from the other side
      for (int tries = 0; tries < 2 && t.at - last[key] < .45; ++tries) key = (key + 1) % 3;
      t.key = key;
    }
    for (size_t k = i; k < end; ++k) last[notes[k].key] = notes[k].at + notes[k].held;
    before = notes[end - 1].key, tone = notes[end - 1].tone;
    i = end;
  }
}

// The easy notes, if a piece doesn't say what they are: the tune of the hard ones as far as it falls on a beat, one at a time.
std::vector<Tap> simpler(const std::vector<Tap>& hard) {
  std::vector<Tap> easy;
  for (const Tap& t : hard) {
    if (t.at != std::floor(t.at)) continue;
    if (!easy.empty() && easy.back().at == t.at) { if (t.tone > easy.back().tone) easy.back() = t; continue; }
    if (!easy.empty() && easy.back().at + easy.back().held + .3 > t.at) continue;
    easy.push_back(t);
  }
  for (Tap& t : easy) t.key = -1;
  return easy;
}

SongDef::Sheet write(const Node& n, const std::vector<Tap>& notes, const MusicDef::Hand& hand, bool easy, int beats, int beat) {
  if (notes.empty() || notes.size() > 64) n.fail("must hold between one and 64 notes");
  SongDef::Sheet sheet;
  sheet.length = beats * beat;
  int free[3] = {-1000, -1000, -1000}, alone = -1000;
  for (const Tap& t : notes) {
    const auto wrong = [&](const std::string& what) { n.fail("has a note in beat " + std::to_string(int(t.at) + 1) + " that " + what); };
    SongDef::Note to;
    to.at = int(std::lround(t.at * beat)), to.key = uint8_t(t.key), to.tone = uint8_t(t.tone), to.held = int(std::lround(t.held * beat));
    if (to.at < free[to.key]) wrong("comes too soon after the last one on its key");
    if (easy && to.at <= alone) wrong("sounds together with another one, which is too much for the easy version");
    free[to.key] = to.at + to.held + hand.near + 2, alone = to.at + to.held;
    if (to.at + std::max(to.held, hand.near + hand.late) >= sheet.length - hand.near - 1) wrong("doesn't end before the verse does");
    sheet.notes.push_back(to);
  }
  return sheet;
}
}  // namespace

SongDef::Piece readPiece(const Node& n, const MusicDef& music, float worth) {
  n.object().known({"name", "by", "band", "verses", "parts", "encore"});
  SongDef::Piece p;
  p.name = n.at("name").string(), p.by = n.at("by").string(), p.band = n.at("band").string();
  const Node verses = n.at("verses").object();
  std::string names;
  std::vector<size_t> many;
  for (const auto& item : verses.j->items()) {
    const Node one = verses.at(item.key()).object();
    if (item.key().size() != 1) one.fail("must have a single letter for a name");
    one.known({"chords", "easy", "hard"});
    names += item.key();
    SongDef::Verse v;
    const Node chords = one.at("chords");
    for (const std::string& c : split(chords.string(), " |\n\t")) {
      if (c == "." && v.chords.empty()) chords.fail("must begin with a chord");
      v.chords.push_back(c == "." ? v.chords.back() : chordOf(chords, c));
    }
    v.beats = int(v.chords.size());
    if (v.beats < 2 || v.beats > 32) chords.fail("must be between two and 32, one for each beat; \".\" goes on with the one before");
    const Node hard = one.at("hard"), easy = one.has("easy") ? one.at("easy") : hard;
    std::vector<Tap> hands[2] = {{}, tune(hard, v.beats)};
    hands[0] = one.has("easy") ? tune(easy, v.beats) : simpler(hands[1]);
    for (int h = 0; h < MusicDef::kHands; ++h) {
      lay(hands[h]);
      for (const int beat : music.tempos) v.sheets.push_back(write(h ? hard : easy, hands[h], music.hands[h], h == 0, v.beats, beat));      // the same notes, at every pace
    }
    many.push_back(hands[1].size());
    p.verses.push_back(std::move(v));
  }
  if (p.verses.empty()) verses.fail("must not be empty");
  int beats = 0;
  for (const char c : n.at("parts").string()) {
    if (c == ' ') continue;
    const size_t i = names.find(c);
    if (i == std::string::npos) n.at("parts").fail("names the verse " + std::string(1, c) + ", which there is not");
    p.parts.push_back(uint8_t(i)), beats += p.verses[i].beats;
  }
  if (p.parts.empty() || p.parts.size() > 32) n.at("parts").fail("must name between one and 32 verses");
  p.encore = uint8_t(std::max_element(many.begin(), many.end()) - many.begin());      // the one with the most to play
  if (n.has("encore")) {
    const size_t i = names.find(n.at("encore").string());
    if (i == std::string::npos) n.at("encore").fail("names a verse which there is not");
    p.encore = uint8_t(i);
  }
  // However long a piece is and however many notes it has, a whole song does as much.
  for (SongDef::Verse& v : p.verses) for (SongDef::Sheet& s : v.sheets) s.worth = worth * float(v.beats) / float(beats) / float(s.notes.size());
  return p;
}

std::vector<SongDef::Piece> readPieces(const std::string& folder, const MusicDef& music, float worth, std::vector<std::string>& files) {
  namespace fs = std::filesystem;
  std::vector<SongDef::Piece> all;
  std::vector<std::string> names;
  std::error_code ec;
  const fs::path at(std::u8string(folder.begin(), folder.end()));
  for (fs::directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec)) if (it->path().extension() == ".json") { const std::u8string s = it->path().filename().u8string(); names.emplace_back(s.begin(), s.end()); }
  std::sort(names.begin(), names.end());
  for (const std::string& name : names) {
    const std::string path = folder + "/" + name;
    try {
      const Json json = readFile(path);
      all.push_back(readPiece(Node{&json, ""}, music, worth));
    } catch (const std::exception& e) { throw std::runtime_error("the song " + name + ": " + e.what()); }
    all.back().id = name.substr(0, name.size() - 5);
    files.push_back(path);
  }
  return all;
}
}  // namespace vor
