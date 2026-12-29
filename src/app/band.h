#pragma once
#include <map>
#include <string>
#include <vector>
#include "audio/audio.h"
#include "sim/sim.h"
namespace vor {
// Those who play along. assets/songs/bands.json says which sounds a band has and when it uses them; which tones they play follows from the chords of a
// song. So every song brings its own music with it, at any pace, and with more and more of the band the better it goes.
class Band {
public:
  void init(const std::string& assetDir, const Audio&);
  // One verse, `beat` steps from one beat to the next. level: how far the song has come, 0 = only the first of the band. tune: the notes that nobody
  // plays, softly: those the easy version leaves out, or all of them (hand -1). swells: the strong end of the music between the songs belongs to this verse, see MusicDef::Swell.
  Score score(const SongDef::Piece&, int verse, int beat, int level, int hand, bool swells = false) const;
  int levels(const std::string& band) const;                   // from which one on nothing more is added
  // The recording of a stop that is closest to a tone, and how much it has to be bent.
  static std::pair<std::string, float> closest(const Audio&, const char* kind, const std::string& stop, int tone);
  bool plays(const std::string& band) const { return bands_.contains(band); }
  const SongDef::Piece& between() const { return between_; }   // what is heard between the songs
private:
  struct Layer {
    enum Tone : uint8_t { None, Bass, Chord, Arp, Tune } tone = None;
    std::string play; std::vector<double> on; double of = 1, length = 0;      // beats: when, in a pattern that comes again after `of`; how long
    enum When : uint8_t { Always, Swells, Calm } when = Always;   // only in verses with a swell, or only in the others
    bool held = false;                                          // for as long as the chord stays the same
    int low = 48, from = 0, to = 99, step = 0;                   // low: the tones lie in the octave from here on; from, to: levels; step: half tones, on top
    float volume = 1, pan = .5f, wide = 0, attack = .006f, release = .08f;  // wide: how far apart the tones of a chord are
  };
  struct One { float hall = .2f, tail = 1.6f, dark = .5f, volume = .5f; std::vector<Layer> layers; };
  std::map<std::string, One> bands_;
  std::map<std::string, std::vector<int>> tones_;               // the recordings of each stop
  SongDef::Piece between_;
};
}
