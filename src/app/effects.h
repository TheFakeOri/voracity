#pragma once
#include <string>
#include <vector>
#include "mathx.h"
#include "content.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
struct FxStyle {
  glm::vec3 color{1}, core{1};   // linear, roughly 0..1; brightness is added where it is drawn
  glm::vec3 tint{1};             // the body of a swing behind its bright edge: what tells one fighter's steel from another's
  float weight = 1;              // 0.7 light and quick .. 1.6 heavy
  int gun = 0;                   // 1 rifle, 2 sniper, 3 shotgun: tracers and muzzle flashes instead of magic
  enum Stuff { Light, Steel, Blood, Dust, Rubble, Tone } stuff = Light;   // what flies about; Rubble is dust that leaves a crater, Tone is sound: waves in the air
  bool glowing = true;           // the crater
  bool burns = false;            // flies on a flame and trails smoke
  float lift = 0;                // upward acceleration of its sparks: positive burns, negative falls
};
// Known words in the fx id pick a look ("frost_nova", "fire_slash"); anything else uses the character colour.
FxStyle styleFor(const std::string& fx, EffectKind kind, glm::vec3 characterColor);

// Everything short-lived on screen. All pools are capped: when one is full, new pieces are skipped.
class Effects {
public:
  void reset(const ArenaDef&, const FxArt&);
  void detail(float share) { detail_ = share; }                             // how many of the small sparks are made, for weak machines
  void near(float size) { near_ = size; }                                   // how large everything comes out from now on, for what happens right in front of the camera
  void slash(int fighter, glm::vec2 pos, glm::vec2 dir, float range, float halfAngle, const FxStyle&, float side = 0);     // side: 1 from its right to its left, -1 the other way, 0 takes turns
  void muzzle(glm::vec2 pos, glm::vec2 dir, glm::vec2 gun, const FxStyle&);
  void wallHit(glm::vec2 pos, glm::vec2 dir, const FxStyle&, float height = 0);      // 0 = at no height in particular
  void burst(glm::vec2 pos, float radius, const FxStyle&);
  void spread(glm::vec2 pos, float reach, const FxStyle&);                  // the squares of a board open around it
  void shatter(glm::vec2 pos, const FxStyle&);                              // one of them goes out under somebody
  void explosion(glm::vec2 pos, float radius);
  void flash(glm::vec2 pos);                                                // a flashbang going off
  void ignite(glm::vec2 pos, float radius);                                 // a bottle of burning petrol breaking
  void leap(glm::vec2 pos, glm::vec2 dir, int hops);                        // dust, and more light with every chained hop
  void hit(glm::vec2 pos, glm::vec2 dir, const FxStyle&, float strength);   // strength 0..1
  void dashStart(glm::vec2 pos, glm::vec2 dir, const FxStyle&);
  void dashEnd(glm::vec2 pos, glm::vec2 dir);
  void death(glm::vec2 pos, const FxStyle&);
  void respawn(glm::vec2 pos, const FxStyle&);
  void roar(glm::vec2 pos);                                                 // the rage meter is full
  void calm(glm::vec2 pos);                                                 // and empty again
  void shells(glm::vec2 pos, glm::vec2 dir, float height, int count);       // empty ones thrown out of a shotgun
  void charge(glm::vec2 pos, const FxStyle&, float dt);                     // while winding up
  void footstep(glm::vec2 pos, glm::vec2 vel);
  void smoke(glm::vec2 pos, float spread);                                  // one puff of a cloud this wide
  void flare(glm::vec3 pos, glm::vec3 color, float strength, float dt);     // a light that burns with sparks and coloured smoke: every frame
  void aura(glm::vec2 pos, glm::vec3 color);                                // something good happens to a fighter
  void madness(glm::vec2 pos, glm::vec3 color, float strength);             // something somebody has seen gets hold of them, see CourtDef
  void sinks(glm::vec2 pos, glm::vec3 cloth);                               // clothes with nobody in them fall to the ground
  void thud(glm::vec2 pos, float radius);                                   // something is put down: a little dust around it
  void coins(glm::vec2 pos, int count);                                    // out of a wild creature's bell
  void rubble(glm::vec2 pos, glm::vec2 along, float half, glm::vec3 color); // a wall or a chest falls to pieces
  void crumble(const Wall&, Stuff, glm::vec2 dir, float force, float share);      // so much of an object of the arena breaks, 1 = what was left of it. force: 0 it just gives in .. 1 a rocket
  void landed(glm::vec3 pos, float size);                                   // a block of it comes down
  void lit(size_t light, bool);                                             // whether a light of the arena is on
  void snapshot(glm::vec2 pos, float radius);                               // the flash of a camera
  void update(float dt);                                                    // once per frame, before the calls below
  // Every frame for things that exist; what is not mentioned fades out.
  void anchor(int fighter, glm::vec2 pos);
  void projectile(int id, glm::vec2 pos, glm::vec2 vel, float radius, float height, const FxStyle&, float dt, bool model = false, float climb = 0);   // model: a thing flies, so it needs no light of its own; climb: metres a second upwards
  void thrown(int id, glm::vec3 pos, bool burning, bool inAir, float dt);
  void fire(glm::vec2 pos, float radius, float strength, float dt);         // burning ground
  void rage(glm::vec2 pos, float strength, float dt);                       // embers around somebody at full rage
  void dashStreak(int fighter, glm::vec2 pos, glm::vec2 dir, const FxStyle&, float dt);
  // Burning thread. `key` tells one owner from another; `up` lifts it with a fighter who stands higher.
  void edge(int key, const std::vector<glm::vec3>& along, const FxStyle&, float heat, float dt);      // the edge of a weapon: sparks that never stop, and trails when it moves. heat 0..1
  void thread(glm::vec3 from, glm::vec3 to, const FxStyle&, float width, float slack, float strength);  // a line that hangs `slack` metres through
  void beam(glm::vec3 from, glm::vec3 to, const FxStyle&, float width, float strength, float dt);
  void drawIn(glm::vec2 pos, float radius, const FxStyle&, float dt);       // everything around is pulled there
  void ward(glm::vec2 pos, float radius, const FxStyle&, float dt);         // threads that circle somebody
  void gather(glm::vec3 pos, const FxStyle&, float full, float dt);         // strength that is being held back
  void ray(glm::vec3 from, glm::vec3 to, const FxStyle&);                   // the same as a beam, but over at once
  void sendBack(glm::vec2 pos, glm::vec2 dir, const FxStyle&);              // a shot bounces off a blade
  void glint(glm::vec3 pos);                                                // light runs along a blade that is put away
  void ready(glm::vec3 pos, const FxStyle&);                                // a short bright ring
  void collapse(glm::vec2 pos, float radius, const FxStyle&);               // a hole snaps shut
  void cuts(glm::vec2 pos, int count, const FxStyle&);                      // old wounds open, one after the other
  // The weaver's tools, in tool_effects.cpp. Those with `dt` are for every frame.
  void windUp(glm::vec3 at, glm::vec3 to, const FxStyle&, float full, float dt);        // before a beam: full 0..1
  void ignition(glm::vec3 at, glm::vec2 dir, const FxStyle&);                           // it breaks loose
  void lance(glm::vec3 from, glm::vec3 to, const FxStyle&, float width, float strength, float dt);      // a beam that burns what it touches
  void cannon(glm::vec3 at, glm::vec2 dir, const FxStyle&);
  void shell(int id, glm::vec3 at, glm::vec2 dir, const FxStyle&, float dt);
  void shellBurst(glm::vec2 pos, float radius, const FxStyle&);
  void whirlpool(glm::vec2 pos, float radius, const FxStyle&, float strength, float dt);
  void caught(glm::vec2 pos, glm::vec2 who, const FxStyle&);                            // every frame, for each it drags
  void implode(glm::vec2 pos, float radius, const FxStyle&);
  void snare(glm::vec2 pos, float radius, const FxStyle&);
  void bound(glm::vec2 pos, const FxStyle&, float strength);                            // every frame, for whoever it holds
  void starRay(glm::vec3 from, glm::vec3 to, const FxStyle&);
  void starFlare(glm::vec3 at, const FxStyle&);
  void wheel(int id, glm::vec3 at, float radius, const FxStyle&, bool home, float dt);  // the thrown blade
  void ricochet(glm::vec2 pos, glm::vec2 dir, const FxStyle&);
  void unwind(glm::vec2 pos, const FxStyle&, bool out);                                 // a creature of thread comes out of it, or falls back into it
  void dart(glm::vec2 from, glm::vec2 dir, float far, const FxStyle&);                  // the way a pinwasp strikes
  // For somebody with a long body, in serpent.cpp
  void swallow(glm::vec3 mouth, glm::vec3 color, float worth);
  void shut(glm::vec3 pos, float size, bool closes);                                    // plates snap shut around a head, or open again
  void sandstorm(glm::vec2 pos, float reach, glm::vec2 wind, glm::vec2 middle, float strength, float dt);      // every frame, for what of it can be seen around `middle`
  void grind(glm::vec2 pos, glm::vec2 wind);                                            // somebody is pressed against something by it
  void sprint(glm::vec2 pos, float thick, float dt);                                    // every frame, for a few places along the body
  void windfall(glm::vec2 pos);                                                         // the big orb is there
  void scrape(glm::vec2 pos, glm::vec2 dir, float strength);                            // scales tear past somebody
  void deflect(glm::vec2 pos, glm::vec2 dir, glm::vec3 color);                          // a shot meets them
  // The place plays along with a song: all lamps of the arena beat with it, and at its height the floor does as well. In song_effects.cpp.
  void sway(float pulse, float strength) { swayPulse_ = pulse, sway_ = strength; }      // every frame. pulse: 1 on the beat, then down to 0; strength 0..1
  void tremor(glm::vec2 pos, float strength);                                           // one beat of a loud song, through the floor
  // A ship, in wing.cpp. Those with `dt` are for every frame.
  void fold(glm::vec2 pos, glm::vec3 color, bool away);                                 // it folds up like paper and is gone, or unfolds
  void exhaust(int key, glm::vec3 at, glm::vec3 dir, float power, float dt);            // power 0 idles, 1 flies, above burns
  void fumes(glm::vec3 at, glm::vec3 back, float strength, bool seized, float dt);
  void gale(int key, glm::vec2 pos, float reach, glm::vec2 wind, float age, float strength, float dt);
  // A swarm, in swarm_view.cpp. Those with `dt` are for every frame.
  void shroud(int key, glm::vec2 pos, float reach, float strength, bool own, float dt);           // the cloud somebody is hidden in; own: as its owner sees it
  void flit(int key, glm::vec3 at, glm::vec2 way, float speed, float dt);               // and what that somebody sees of its own way
  void vanish(glm::vec2 pos, glm::vec3 color, bool own);
  void revealed(glm::vec2 pos, glm::vec3 color);
  void settle(glm::vec2 pos, const FxStyle&);                                           // this is the one now
  void passOver(glm::vec2 from, glm::vec2 to, const FxStyle&);                          // from the body that was flown to the next
  void dart(int key, glm::vec3 at);                    // the way of a sting through the air
  void prick(glm::vec2 pos, glm::vec2 dir, float reach, float high, const FxStyle&);    // its point
  void squash(glm::vec2 pos, float high, const FxStyle&);                               // one of them is swatted
  void hatch(glm::vec2 pos, const FxStyle&);
  void fester(glm::vec3 at, const FxStyle&, float full, float dt);                      // about to burst: full 0..1
  void putrid(glm::vec2 pos, float radius, const FxStyle&);
  void startled(glm::vec2 pos);                        // somebody didn't see it coming
  void raving(int key, glm::vec3 at, float dt);
  // Time, in clock_view.cpp. Those with `dt` are for every frame.
  void unmade(glm::vec2 pos, glm::vec3 color, bool strong);                             // somebody is gone from this time
  void made(glm::vec2 pos, glm::vec3 color);                                            // or is in it all at once
  void crossed(glm::vec2 pos, float height, float angle, glm::vec3 color, float size);  // goes through a window
  void rewritten(glm::vec2 from, glm::vec2 to, glm::vec3 color);                        // has always been somewhere else
  void pane(glm::vec3 foot, glm::vec2 half, float angle, glm::vec3 color, float strength, float dt);
  void hanging(glm::vec2 pos, float radius, glm::vec3 color, float dt);                 // dust where no time passes
  void stops(glm::vec2 pos, float radius, glm::vec3 color);
  void sticks(glm::vec3 pos, glm::vec3 way, glm::vec3 color);     // a shot is stuck in a bubble
  void reaches(glm::vec2 from, glm::vec2 to, glm::vec3 color, float strength);      // out of a window, onto somebody
  void strikes(glm::vec2 pos, glm::vec3 color);      // twelve strokes fall on whoever comes back
  void stirs(glm::vec2 pos, float radius, glm::vec3 color);
  // Music, in song_effects.cpp
  void blast(glm::vec3 at, glm::vec2 dir, const FxStyle&);                              // out of the pipes
  void tide(glm::vec2 pos, float radius, const FxStyle&, float strength);               // a ring of dark water that rolls out; strength 0..1
  void clatter(glm::vec2 pos, float radius, const FxStyle&);                            // bones come down and break
  void toll(glm::vec2 pos, float radius, const FxStyle&);                               // a wave that starts where a note hits
  void chord(glm::vec2 pos, float radius, const FxStyle&);                              // everything an organ has
  void pipes(glm::vec2 pos, float radius, const FxStyle&);                              // one rises out of the floor
  void speak(glm::vec3 mouth, glm::vec3 color, float strength);                         // a pipe of the choir behind him sounds, see choir.h
  void rises(glm::vec2 pos, glm::vec3 color, float strength);                           // one of them comes up out of the ground
  void choke(glm::vec2 pos);                                                            // the organ is out of wind
  // Phase's doorways and radiation, in warp_effects.cpp. Those with `dt` are for every frame.
  void orb(int id, glm::vec3 at, glm::vec2 vel, float radius, const FxStyle&, glm::vec3 other, float wild, float dt);      // other: the colour it takes on from a doorway, wild 0..1
  void canister(int id, glm::vec3 at, glm::vec2 vel, const FxStyle&, float dt);
  void leak(glm::vec2 pos, float radius, const FxStyle&);
  void radiation(glm::vec2 pos, float radius, const FxStyle&, float strength, float dt);
  void doorway(glm::vec3 foot, glm::vec2 half, float angle, const FxStyle&, float strength, bool linked, float dt);
  void doorOpens(glm::vec3 foot, glm::vec2 half, const FxStyle&);
  void ripple(glm::vec2 pos, float height, const FxStyle&, float size);
  void jump(glm::vec2 from, glm::vec2 to, const FxStyle&);
  void gathered(glm::vec2 pos, float radius, const FxStyle&);
  void meltdown(glm::vec2 pos, float radius, const FxStyle&, glm::vec3 other, float wild);
  void parted(int id);                                                                  // a shot is somewhere else at once: its trail ends here and a new one begins
  // What ails somebody or does them good, and what feet do to the ground, in ailments.cpp. Those with `dt` are for every frame.
  void dazed(int key, glm::vec3 head, float dt);
  void chill(glm::vec2 pos, float strength, float dt);                                  // slowed
  void aflame(glm::vec2 pos, float strength, float dt);
  void drip(glm::vec2 pos, bool pool);                                                  // of blood
  void hurry(int key, glm::vec3 at, glm::vec2 side, glm::vec3 color, float dt);         // runs faster than usual; at: between the shoulders
  void vigour(glm::vec2 pos, float dt);                                                 // hits harder
  void marked(glm::vec3 chest, glm::vec3 color, float dt);                              // is hurt more
  void mend(glm::vec2 pos, int motes);                                                  // health comes back little by little
  void shell(glm::vec2 pos, bool breaks, glm::vec2 dir);                                // a shield closes, or breaks
  void token(int picture, glm::vec3 pos);                                               // the picture of an item rises from whoever used it
  void splash(glm::vec2 pos, glm::vec2 vel, float strength);                            // a foot, or more, in the water
  void rustle(glm::vec2 pos, glm::vec2 vel, float strength);                            // or among leaves and moss
  void reward(glm::vec3 from, glm::vec2 to, glm::vec3 color, bool gold);                // the prize goes over to whoever took it
  void skid(glm::vec2 pos, glm::vec2 way);
  void emit(FrameScene&) const;
private:
  struct Ball { Energy body; float from, to, life, age = 0; };
  std::vector<Ball> balls_; std::vector<Energy> energies_;                              // energies_: only for this frame
  void flashBall(glm::vec3 pos, float from, float to, glm::vec3 color, glm::vec3 core, float life, float wild);
  struct Strand { glm::vec3 from, to, color; float width, slack, strength, life = 0, age = 0; bool straight = true, plain = false; };   // life 0 = only for this frame
  std::vector<Strand> strands_;
  std::vector<Trail> wires_;                       // burning edges, only for this frame
  struct Spark { glm::vec3 pos, vel, color; float size0, size1, life, lift, drag, stretch, age = 0; };
  struct Token { int picture; glm::vec3 pos; float life, age = 0; };
  std::vector<Token> tokens_;
  struct Tongue { glm::vec3 pos; float size, strength, seed; };
  std::vector<Tongue> tongues_;                 // flames on somebody, as `fires_` for one frame
  struct Glow { glm::vec3 pos, color; float radius, life, age = 0; };
  struct Mark { DecalShape shape; glm::vec2 pos; float angle; glm::vec2 from, to; glm::vec4 color; float life, age = 0; };
  void crescent(glm::vec3 middle, glm::vec2 dir, float half, float bend, glm::vec3 color, float width);      // the front of a wave, only for this frame
  float near_ = 1, detail_ = 1, spared_ = 0;
  struct Slash { int fighter; glm::vec2 pos; float angle, range, half, side; FxStyle style; float life, age = 0; };
  struct Ribbon { int key; std::vector<glm::vec3> points; std::vector<float> ages; glm::vec3 color; float width, keep; bool alive = true, fed = true; };
  struct Shot { glm::vec3 pos, vel; float radius; FxStyle style; };
  struct Ember { glm::vec3 pos, vel; float phase; };
  struct Puff { int picture; glm::vec3 pos, vel; glm::vec4 color; float size0, size1, life, lift, drag, angle, spin, age = 0; };   // smoke, dust, drops
  struct Stain { int picture; glm::vec2 pos; float angle, size; glm::vec3 hot, cold; float opacity, cooling, life, age = 0; };      // stays on the ground for a while
  void puff(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float opacity, float s0, float s1, float life, float lift = 0, float drag = 2);
  void drops(glm::vec3 pos, glm::vec2 dir, int count);
  void dust(glm::vec2 pos, glm::vec2 vel, float size, float opacity = .55f);      // one low cloud of it
  void cut(glm::vec2 pos, glm::vec2 along, float length, float width, glm::vec3 color, float life);      // the line a blade leaves in the air, through somebody
  void stain(int picture, glm::vec2 pos, float size, glm::vec3 hot, glm::vec3 cold, float opacity, float cooling, float life);
  std::vector<Puff> puffs_; std::vector<Stain> stains_; FxArt art_;
  void spark(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float s0, float s1, float life, float lift = 0, float drag = 2, float stretch = 0);
  void glow(glm::vec3 pos, glm::vec3 color, float radius, float life);
  void mark(DecalShape, glm::vec2 pos, float angle, glm::vec2 from, glm::vec2 to, glm::vec4 color, float life);
  Ribbon* ribbon(int key, glm::vec3 color, float width, float keep);
  void addPoint(Ribbon&, glm::vec3);
  std::vector<Spark> sparks_; std::vector<Glow> glows_; std::vector<Mark> marks_; std::vector<Slash> slashes_;
  std::vector<Ribbon> ribbons_; std::vector<Shot> shots_; std::vector<Ember> embers_;
  std::vector<PointLight> fires_;
  std::vector<LightDef> lights_; std::vector<float> flameDebt_; std::vector<bool> out_;
  glm::vec2 half_{14, 10};
  float time_ = 0, side_ = 1, sway_ = 0, swayPulse_ = 0;
  Random rng_{0x51ed27u};
};
}
