#include "band.h"
#include <algorithm>
#include <cmath>
#include "sim/json_reader.h"
#include "sim/notation.h"
namespace vor {
namespace {
float loud(float db) { return std::pow(10.f, db / 20); }
int within(int tone, int low) { return low + ((tone - low) % 12 + 12) % 12; }        // the same tone, in the octave from `low` on
}
std::pair<std::string, float> Band::closest(const Audio& audio, const char* kind, const std::string& stop, int tone) {
  for (int d = 0; d <= 12; ++d) for (const int at : {tone - d, tone + d})
    if (std::string name = stop + "_" + std::to_string(at); audio.has(kind, name)) return {std::move(name), std::pow(2.f, float(tone - at) / 12)};
  return {stop, 1.f};
}

void Band::init(const std::string& assetDir, const Audio& audio) {
  using namespace jsonio;
  bands_.clear(), tones_.clear();
  try {
    const Json json = readFile(assetDir + "/songs/bands.json");
    const Node all = Node{&json, ""}.object();
    for (const auto& item : json.items()) {
      const Node b = all.at(item.key()).object();
      b.known({"hall", "tail", "dark", "volume", "layers"});
      One one;
      b.get("hall", one.hall, 0, 2), b.get("tail", one.tail, .2f, 8), b.get("dark", one.dark, 0, 1);
      one.volume = loud(b.at("volume").number(-60, 20));
      each(b, "layers", [&](const Node& n) {
        n.object().known({"play", "tone", "when", "on", "of", "length", "low", "from", "to", "step", "volume", "pan", "wide", "attack", "release"});
        Layer l;
        l.play = n.at("play").string();
        if (n.has("tone")) {
          const std::string t = n.at("tone").string();
          l.tone = t == "bass" ? Layer::Bass : t == "chord" ? Layer::Chord : t == "arp" ? Layer::Arp : t == "tune" ? Layer::Tune : Layer::None;
          if (l.tone == Layer::None) n.at("tone").fail("must be bass, chord, arp or tune");
          for (int at = 0; at < 128; ++at) if (audio.has("band", l.play + "_" + std::to_string(at))) if (std::vector<int>& known = tones_[l.play]; std::find(known.begin(), known.end(), at) == known.end()) known.push_back(at);
          if (tones_[l.play].empty()) n.at("play").fail("is no stop that has tones");
        }
        if (n.has("when")) {
          const std::string t = n.at("when").string();
          l.when = t == "swells" ? Layer::Swells : t == "calm" ? Layer::Calm : Layer::Always;
          if (l.when == Layer::Always) n.at("when").fail("must be swells or calm");
        }
        each(n, "on", [&](const Node& at) { l.on.push_back(double(at.number(0, 64))); });
        if (l.on.empty()) l.on = {0};
        if (n.has("of")) l.of = double(n.at("of").number(.25f, 64));
        if (n.has("length")) { if (n.at("length").j->is_string()) l.held = true; else l.length = double(n.at("length").number(.01f, 64)); }
        if (n.has("low")) l.low = int(n.at("low").number(12, 100));
        if (n.has("from")) l.from = int(n.at("from").number(0, 99));
        if (n.has("to")) l.to = int(n.at("to").number(0, 99));
        if (n.has("step")) l.step = int(n.at("step").number(-48, 48));
        l.volume = loud(n.at("volume").number(-80, 20));
        n.get("pan", l.pan, 0, 1), n.get("wide", l.wide, 0, 1), n.get("attack", l.attack, 0, 10), n.get("release", l.release, 0, 10);
        one.layers.push_back(std::move(l));
      });
      bands_[item.key()] = std::move(one);
    }
    MusicDef any;                                                // only its tune and its chords matter
    any.tempos = {60}, any.hands[0].near = any.hands[1].near = 1;
    std::vector<std::string> files;
    std::vector<SongDef::Piece> pieces = readPieces(assetDir + "/songs/theme", any, 1, files);
    if (!pieces.empty()) between_ = std::move(pieces.front());
  } catch (const std::exception& e) { std::fprintf(stderr, "voracity: the band stays silent: %s\n", e.what()); bands_.clear(); }
}

int Band::levels(const std::string& band) const {
  int most = 0;
  if (const auto b = bands_.find(band); b != bands_.end()) for (const Layer& l : b->second.layers) most = std::max({most, l.from, l.to < 99 ? l.to + 1 : 0});
  return most;
}

Score Band::score(const SongDef::Piece& piece, int verse, int beat, int level, int hand, bool swells) const {
  Score s;
  const auto found = bands_.find(piece.band);
  if (found == bands_.end()) return s;
  const One& band = found->second;
  const SongDef::Verse& v = piece.verses[size_t(verse)];
  const double step = double(World::kStep), second = double(beat) * step;
  s.seconds = double(v.beats) * second, s.hall = band.hall, s.tail = band.tail, s.dark = band.dark, s.volume = band.volume;
  const auto stroke = [&](const Layer& l, double at, double length, int tone, float volume, float pan) {
    Score::Stroke k;
    k.sound = l.play, k.at = at, k.length = length, k.volume = l.volume * volume, k.pan = pan, k.attack = l.attack, k.release = l.release;
    if (tone >= 0) {
      tone += l.step;
      int best = 0;
      for (const int at2 : tones_.at(l.play)) if (best == 0 || std::abs(at2 - tone) < std::abs(best - tone)) best = at2;
      k.sound += "_" + std::to_string(best), k.pitch = std::pow(2.f, float(tone - best) / 12);
    }
    s.strokes.push_back(std::move(k));
  };
  for (const Layer& l : band.layers) {
    if (level < l.from || level > l.to || l.when == (swells ? Layer::Calm : Layer::Swells)) continue;
    if (l.tone == Layer::Tune) {                                 // the first and the last half of the sheets are those of the two hands, see SongDef::Verse
      const size_t half = v.sheets.size() / 2;
      size_t pace = half;
      for (size_t i = 0; i < half; ++i) if (v.sheets[i].length == v.beats * beat) pace = i;
      const bool own = pace < half;                              // not for what is heard between the songs: that has only one pace
      const std::vector<SongDef::Note>&easy = v.sheets[own ? pace : 0].notes, &hard = v.sheets[half + (own ? pace : 0)].notes;
      const double scale = own ? 1 : double(beat * v.beats) / double(v.sheets[0].length);
      if (hand == 1) continue;                                   // the player has all of them
      for (const SongDef::Note& n : hard) {
        if (hand == 0 && std::any_of(easy.begin(), easy.end(), [&](const SongDef::Note& e) { return std::abs(e.at - n.at) <= 1; })) continue;
        double next = double(v.beats * beat);
        for (const SongDef::Note& o : hard) if (o.at > n.at) { next = double(o.at) * scale; break; }
        stroke(l, double(n.at) * scale * step, std::min(l.length > 0 ? l.length * second : 1e9, (next - double(n.at) * scale) * step * .92), n.tone, 1, l.pan);
      }
      continue;
    }
    int nth = 0;
    for (double round = 0; round < double(v.beats) - 1e-6; round += l.of) for (const double on : l.on) {
      const double at = round + on;
      if (at >= double(v.beats) - 1e-6) continue;
      const size_t here = size_t(at + 1e-6);
      const SongDef::Chord& c = v.chords[here];
      double length = l.length * second;
      if (l.held) {
        if (here > 0 && v.chords[here - 1] == c) continue;       // it is sounding already
        size_t end = here;
        while (end < v.chords.size() && v.chords[end] == c) ++end;
        length = double(end - here) * second;
      }
      if (l.tone == Layer::None) { stroke(l, at * second, length, -1, 1, l.pan); continue; }
      if (l.tone == Layer::Bass) { stroke(l, at * second, length, within(c.bass, l.low), 1, l.pan); continue; }
      std::vector<int> tones;
      for (int t = 0; t < 12; ++t) if (c.tones >> t & 1) tones.push_back(within(c.root + t, l.low));
      std::sort(tones.begin(), tones.end());
      if (l.tone == Layer::Arp) {                                // up and down again
        const int n = int(tones.size()), turn = std::max(1, 2 * n - 2), k = nth++ % turn;
        stroke(l, at * second, length, tones[size_t(k < n ? k : turn - k)], 1, l.pan + l.wide * (float(k % 3) / 2 - .5f));
      } else for (size_t k = 0; k < tones.size(); ++k) stroke(l, at * second, length, tones[k], 1 / std::sqrt(float(tones.size())), l.pan + l.wide * (float(k) / float(std::max<size_t>(1, tones.size() - 1)) - .5f));
    }
  }
  return s;
}
}
