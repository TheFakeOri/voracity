#pragma once
#include <array>
#include <string>
#include <vector>
#include "band.h"
#include "sim/sim.h"
namespace vor {
class Audio;
// Turns what happens in the fight into cues for the audio library. Reads the world and never changes it.
// The names of the cues come from the character files, so a new character only needs entries in assets/sounds/sounds.json:
//  cast.<ability id>, fire.<fx>, dash.<fx>, echo.<fx>, dashend.<fx>, hit.<fx>, wall.<fx>, landed.<fx>, boom.<fx>, reload.<ability id>,
//  step.<character id>, hurt.<character id>, death.<character id>, rage.<character id>, calm.<character id>,
//  charging.<ability id>, charged.<ability id>, rays.<fx>, returned.<character id>, swallowed.<thing id>, reflected.<character id>,
//  rift.<character id>, rifted.<character id> (out of it, up there), alighted.<character id>,
//  note.<song>_<tone> and sharp.<song>_<tone> for the notes of a song (the closest one there is gets bent), sour.<character id> for a wrong one, missed.<character id>, flawless.<character id>,
//  collapse.<character id>, encore.<character id>, stage.<character id>_<n> for a run of notes, band.<name> for what the music of a musician is put together from, see band.h,
//  triumph.<character id> for a round that this character has won,
//  and loops: theme.<character id>_<calm, pulse, drive or last>, the music of a fight, or theme.<character id>_menu if there is only one for the menus, sustain.<song>_<tone> while a note is held, leak.<character id> for an organ that loses its wind, gliding.<character id>, holding.<ability id>, beam.<fx>, pull.<thing id>, fly.<fx> while a shot or throw is in the air, zone.<fx> for burning ground, raging.<character id>
class Sounds {
public:
  explicit Sounds(Audio& audio) : audio_(audio) {}
  void load(const std::string& assetDir) { band_.init(assetDir, audio_); }      // once the audio library knows its sounds
  void newMatch(const World&);
  void event(const World&, const Event&, int me, bool heard);           // each event once. heard: false for what the fog of war hides
  void menu(const char* what);                                         // "move", "press", "back", "lock", "victory", "defeat" or null for nothing
  void flat(const char* cue, const char* what);                        // news for the player, from nowhere in particular
  void cue(const char* cue, const char* what, glm::vec2 pos);          // something that happens there
  void struck(bool head);                                              // the player's own shot has hit somebody
  void refused();                                                      // a key that can do nothing now
  // Instead of frame() while no fight is on. whose: the fighter whose music is played, or nothing for that of the menu; grand: all of it, instead of only its quiet part.
  // audible: the player hasn't turned the music off.
  void menuFrame(float dt, const std::string& whose, bool grand, bool audible);
  void step(const World&, int fighter, glm::vec2 pos, bool heard);      // a foot touches the ground
  // Once per frame: loops and the listener. right: which way its right ear points; inView: whether the player can see a place.
  // ahead: steps that the picture is ahead of the last step, for music.
  template <class InView> void frame(const World& w, int me, glm::vec2 ear, glm::vec2 right, float dt, float ahead, InView&& inView) {
    begin(ear, right);
    ahead_ = ahead, me_ = me;
    for (const Zone& z : w.zones()) if (z.owner == me || inView(z.pos)) zone(z);
    for (const Projectile& p : w.projectiles()) if (p.owner == me || inView(p.pos)) flying(p.id, p.pos, p.effect.fx);
    for (const Lob& l : w.lobs()) if (!l.landed() && (l.owner == me || inView(l.pos()))) flying(l.id, l.pos(), l.effect.fx);
    for (const Fighter& f : w.fighters()) if (f.id == me || inView(f.pos)) fighter(w, f);
    for (const Fighter& f : w.fighters()) if (f.brain != Brain::Creature && f.act != Act::Dead && size_t(me) < w.fighters().size() && f.team != w.fighters()[size_t(me)].team && inView(f.pos)) meets(w, f);
    for (const Thing& t : w.things()) if (!t.gone && w.kind(t).pull > 0 && t.age >= w.kind(t).arm && (t.owner == me || inView(t.pos))) pulling(w, t);
    for (const Thing& t : w.things()) if (!t.gone && (t.owner == me || inView(t.pos))) lying(w, t);
    end(w, dt);
  }
private:
  void begin(glm::vec2 ear, glm::vec2 right);
  void zone(const Zone&);
  void flying(int id, glm::vec2 pos, const std::string& fx);
  void pulling(const World&, const Thing&);
  void lying(const World&, const Thing&);
  void fighter(const World&, const Fighter&);
  void music(const World&, const Fighter&);
  bool compose(const std::string& name, const SongDef::Piece&, int verse, int beat, int level, int hand, bool swells = false);      // its name among the scores
  float bent(int fighter) const;                 // how much his own chords have to be bent to fit the music
  void meets(const World&, const Fighter&);      // an opponent the player can see
  void score(const World&, float dt);       // the music behind the fight
  bool inThePast(const World&) const;
  void works(const World&, float dt);         // of somebody with a clock
  void end(const World&, float dt);
  Audio& audio_; Band band_;
  // Music is one piece in up to four layers that run side by side all the time, and only grow louder or softer. Each fighter has a piece, and so has the menu.
  // In a fight it never tells more than the player can see or feel.
  struct Tune { std::string name; uint64_t key = 0; std::array<std::string, 4> cues{}; double at = 0; std::array<float, 4> loud{}; float gain = 0;      // at: where in it we are, seconds; gain: 0 in a fight, 1 in the menus, where nothing else is going on
    bool sounds() const { for (float l : loud) if (l > 0) return true; return false; } };
  void play(const std::string& name, std::array<float, 4> want, float dt, float grows, float fades, bool menu = false);      // once per frame. Whatever else is playing makes room
  std::string pieceOf(const std::string& id) const;
  std::vector<Tune> pieces_; uint32_t nextPiece_ = 0;
  std::string chosen_, wants_ = "menu"; float dwelt_ = 0, drone_ = 0;      // whose music the menu wants, and for how long already
  float works_[3]{};                        // how loud each layer of the clockwork is
  float met_ = 0, struck_ = 0;              // what is left of the last meeting and of the last blow, 1 -> 0
  float peak_ = 0, rest_ = 0;               // seconds: all of it after the player's ultimate; nothing after a round that was won, because a last chord plays
  bool pulse_ = false;                      // somebody's own music can be heard in this frame, and two at once are noise
  int rays_ = -1;                           // the thing whose rays were heard last in this frame
  bool opening_ = false; int count_ = -1;   // what the clock last showed
  float ahead_ = 0; int me_ = 0;
  float gnawed_ = 0;                        // time until the next bite outside the safe area is heard
  std::vector<uint8_t> rang_;                // per fighter: the last chord of its song has sounded
  std::vector<int> stage_, level_, root_;   // per fighter: of its run of notes and of its songs, see MusicDef; the chord that is heard, 0 = C
  std::map<int, std::string> heard_;        // the music of the song of each fighter
  std::vector<float> pain_;                 // per fighter: damage since the last cry
};
}
