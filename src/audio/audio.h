#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <glm/glm.hpp>
#include "score.h"
namespace vor {
// Plays the recordings in assets/sounds. sounds.json there has two lists:
//  "sounds"  name -> files (one is picked at random, never the same twice in a row), volume in dB, and
//            vary (random pitch, 0.04 = up to 4% either way), reach (metres at which it is half as loud), voices (most at once),
//            gap (seconds before it may start again), loop, bus ("world", "air" = ambience, "menu", "music"),
//            late (only read when it is asked for, and forgotten again when nobody has wanted it for a while: for long music)
//  "cues"    what happens in the game -> which sounds to play. A part is a name, or {"play", "at" seconds, "of" share of the time
//            the game gives for this cue, "volume" dB, "pitch", "chance"}.
// A cue "hit.bullet_ak" that isn't listed falls back to "hit.bullet" and then to "hit".
// Nothing here can stop the game: a missing file or sound device only means silence.
struct Play {
  glm::vec2 pos{0}; bool placed = true;      // placed: comes from pos, else it sounds the same everywhere
  float volume = 1, pitch = 1, seconds = 0;  // seconds: what "of" is a share of
  int owner = -1;                            // for hush()
};
class Audio {
public:
  Audio();
  ~Audio();
  // The recordings are read in the background. Without a device the mix can be fetched with render().
  void init(const std::string& assetDir, bool device, bool log = false);   // log: every cue goes to stdout, also those nobody has a sound for
  void finishLoading();                                        // waits, so that a script always sounds the same
  bool cue(std::string_view kind, std::string_view what, const Play&);
  bool has(std::string_view kind, std::string_view what) const;
  void hold(uint64_t key, std::string_view kind, std::string_view what, const Play&);   // loops: call every frame while it should be heard
  // The same for music, which has to be at one certain place of the loop: `at` seconds after its beginning. It goes there again whenever the two come apart.
  void follow(uint64_t key, std::string_view kind, std::string_view what, const Play&, double at);
  // Music that no file holds. It is put together in the background, and until it is ready nothing can be heard of it. From then on it is a loop like any
  // other, by the cue "score.<name>". What hasn't been heard for a while is thrown away.
  bool composed(const std::string& name);                      // it is there, or on its way. Ask for as long as it is wanted
  void compose(const std::string& name, const Score&, float reach = 13);
  void hush(int owner, float fade = .06f);                     // ends what `owner` started, and what was still to come
  void ear(glm::vec2 pos, glm::vec2 right = {1, 0});           // where the listener stands, and which way its right ear points
  void update(float dt);                                       // once per frame, after the calls above
  void volume(float);                                          // 0..1
  void levels(float world, float air, float menu, float music = 1);      // 0..1 each, on top of the volume: the fight, the ambience, the menus, the music of a fight
  void pause(bool fight, bool music);                          // stops the sounds of the fight, and the music; ambience and menu go on
  void pause(bool all) { pause(all, all); }
  void deafen(float seconds);                                  // everything dull and far away for a while
  void reset();                                                // ends every sound of the fight
  void render(float* stereo, int frames);                      // only without a device
  bool ready(std::string_view kind, std::string_view what);    // everything this cue plays is in memory. What is late is fetched if it is not
  size_t late() const;                                         // bytes that late recordings take up now
  int broken() const;                                          // recordings that could not be read
  float squeezed() const;                                      // lowest gain of the limiter so far, for checks
  int playing() const;
private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
