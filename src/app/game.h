#pragma once
#include <memory>
#include <optional>
#include <string>
#include <deque>
#include <vector>
#include "actor.h"
#include "animator.h"
#include "content.h"
#include "effects.h"
#include "life.h"
#include "midges.h"
#include "wreckage.h"
#include "eyes.h"
#include "hud.h"
#include "lesson.h"
#include "progress.h"
#include "match_stats.h"
#include "net/tape.h"
#include "pad_aim.h"
#include "pendulum.h"
#include "props.h"
#include "rift.h"
#include "serpent.h"
#include "shop.h"
#include "choir.h"
#include "song_view.h"
#include "view_camera.h"
namespace vor {
struct MatchPlan;
class InputLayer;
class Sounds;
// Runs the simulation and turns its state and events into a scene.
class Game {
public:
  Game(Content& content, const Roster& roster, bool versusBot, int level, uint32_t seed, bool log, Sounds* sounds = nullptr);
  Game(Content& content, const Roster& roster, Sounds* sounds);        // only for replay()
  // The last seconds of a round once more, out of the tape of another game and from the side of whoever struck the last blow. In replay.cpp.
  // What the fighters wear, by fighter; black and "" = nothing of it. Forgotten with the next match.
  struct Worn { glm::vec3 dye{0}; std::string title; };
  void wear(std::vector<Worn> w) { worn_ = std::move(w); }
  void keep(Progress* p) { progress_ = p; }      // counts the challenges of the player
  // A practice with the player's fighter, step by step, in training. In lesson_view.cpp.
  void practise(const Lessons&);
  bool practising() const { return lesson_.on(); }
  bool practised() const { return lesson_.done(); }
  void skipStep() { lesson_.skip(); }
  bool rerun();                          // now would be the time for it; true only once for each round
  bool rerunning() const { return world_->phase() == Phase::RoundOver; }      // it may go on
  bool replay(const Game& of);           // false = there is nothing to be seen
  void replayed();                       // it is over
  void goOn();                           // to the next round, without reading
  void showScores(bool on) { scores_ = on; }
  bool replaying() const { return shown_ != nullptr; }
  bool playBack(float dt);               // instead of step() and update(). False once it is over
  void quiet(bool on) { sounds_ = on ? nullptr : heard_; }      // while a replay is on the screen this match goes on without a sound
  void newMatch();                       // the same again
  void start(const MatchPlan&, bool opening);           // opening: the camera shows both fighters first
  void setRounds(int rounds) { rounds_ = rounds; newMatch(); }  // 0 = play on for as long as you like
  bool training() const { return !match_ && rounds_ == 0; }
  bool opening() const { return world_->phase() == Phase::Countdown && world_->phaseTime() < 0 && world_->round() == 1; }
  void skipOpening() { if (offline_ && !match_) offline_->skipOpening(); }
  bool finished() const { return !match_ && world_->matchOver() && (ended_ || world_->phaseTime() > 5.4f); }    // offline: there is a winner, and everybody has seen it
  int victor() const;                    // the fighter who has won the match, once the camera shows it; or -1. The player rather than a teammate
  void skipEnding() { if (victor() >= 0) ended_ = true; }
  void hurry(bool on) { hurry_ = on && offline_ && !match_ && crowd() && eye_ != me_ && world_->phase() == Phase::Fighting; }       // while a key is held
  float pace() const;                    // offline: the last blow of a match in slow motion, and faster while the player hurries
  const MatchReport& report() const { return stats_.report(); }
  void nextCharacter();
  void nextOpponent();                   // any character can face any other, itself included
  void choose(int character, int opponent);                     // starts a new match once their models are loaded
  void loadInBackground() { patient_ = false; }                 // keep playing until then
  void setVersusBot(bool);
  bool versusBot() const { return versusBot_; }
  void selfPlay(bool on) { selfPlay_ = on; }         // from the next match on a bot plays for the player; only scripts ask for it
  int character() const { return character_; }
  int opponent() const { return opponent_; }

  // Online the world belongs to the match, which the commands of all players move on.
  void startOnline(net::Rollback&, const std::vector<std::string>& names);      // of the fighters
  void endOnline();                      // back to an offline match
  bool online() const { return match_ != nullptr; }
  int fighting() const { return fighting_; }                    // how many fighters there are, creatures aside
  void catchUp();                        // once per frame, when the others' commands have been read
  void setLine(int ping, float waiting, const std::string& whom) { mode_.ping = ping, mode_.waiting = waiting, mode_.whom = whom; }     // for the display: milliseconds, seconds without a word, from whom
  void tell(const std::string& what) { hud_.note(what, {.80f, .78f, .72f}); }

  void collectInput(const InputLayer&, glm::vec2 pointerNdc, float dt);   // once per frame, before the steps
  void idle();                                                  // instead of it while a menu is open: hands off the controls
  void point(glm::vec2 pixels) { mode_.pointer = pixels; }      // every frame: where the pointer is, for the abilities that explain themselves; negative = busy elsewhere
  const World& world() const { return *world_; }
  const Fighter& me() const { return world_->fighters()[size_t(me_)]; }
  bool shopping() const { return world_->phase() == Phase::Shop || (training() && browsing_); }      // the shop covers the fight
  Builds& builds() { return builds_; }
  void letGo() { page_.letGo(); }
  bool writing() const { return shopping() && page_.writing(); }           // in a field of the shop
  bool shopBack() { return page_.back(); }                                 // closes only what lies over the shop
  void toggleShop() { if (training() && !world_->shop().items.empty()) browsing_ = !browsing_, page_.reset(); }      // in training it is open whenever you like, and the fight waits
  void shop(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, float dt);      // once per frame while shopping
  bool step();                                                  // one fixed simulation step; false = somebody's commands are missing, try again later
  void update(float dt, float alpha, glm::vec2 pointerNdc);     // visuals; alpha = position between the last two steps
  void setCalm(bool on) { calm_ = on; }
  void setTaste(float shake, bool numbers, bool aimHelp) { camera_.setShake(shake); mode_.numbers = numbers; aimHelp_ = aimHelp; }
  void call(bool help);                  // the team, to where the player points or to its fighter
  void toggleMoves() { moves_ = !moves_; }
  bool eyed() const { return world_->def(me().def).eyes.exists(); }      // which keys count, see Bindings
  bool looking() const { return inEyes() && !shopping(); }      // the mouse turns the view: the pointer belongs to the game
  void setLook(float speed) { look_ = speed; }
  void setAspect(float aspect) { camera_.setAspect(aspect_ = aspect); }
  void setBeat(int milliseconds) { beat_ = milliseconds; }       // how much earlier notes are shown and heard, see Settings::beat
  void setSongs(int choice) { songs_ = choice; }                 // the speed and the notes that the player likes, as in Input::tune but from 0
  int songs() const { return songs_; }
  void setZoom(float zoom) { zoom_ = zoom; camera_.setZoom(zoom); camera_.snap(views_[size_t(me_)].pos); }
  void build(FrameScene&, glm::vec2 screen, bool showHud) const;
  const std::vector<FrameScene>& views(FrameScene&, glm::vec2 screen);      // what is seen through the doorways of this scene, see Renderer::draw
  bool inset(FrameScene&);                // the picture of the camera at the side of the screen; false = there is none, or the last one is still good
private:
  struct FighterView {
    glm::vec2 before{0}, pos{0}, vel{0};      // before = previous step, pos = interpolated
    float facingBefore = 0, facing = 0;
    glm::vec2 off{0};                         // online: how far the picture still is from a corrected position
    float offTurn = 0;
    float legs = 0, stride = 0, running = 0;  // how far the legs turn away from the facing, their place in the run cycle, 1 = legs run on their own
    bool backwards = false;
    Animator anim;
    int castKey = 0;                          // changes with every cast so repeated attacks restart their clip
    float castShown = 0, castFor = 0;         // visual cast clock and the length of the cast it follows
    int castSlot = -1;
    float stop = 0, owed = 0, flash = 0, dead = -1, appear = 1, hitAnim = 0, step = 0, streak = 0;
    int hitKey = 0, fired = 0;
    float landed = 0;                         // touching down after a leap
    float shot = -1;                          // seconds since it shot in the middle of a leap, see AbilityDef::inLeap. Below 0 = not lately
    int legsClip = -1; float legsTime = 0;    // the leap, for the legs alone while the upper body is busy with that shot
    float roar = 0, glow = 0, cycle = 0;      // seconds of the roar left, how much the rage shows, length of the run clip in use
    float answer = 0;                         // how long it still answered a blow when last looked at
    float pelted = 0;                         // damage of the last moment by pellets, which only stagger together
    glm::vec2 lean{0}, jolt{0}, dashDir{0, 1};
    float side = kPi / 2, climb = 0;              // of somebody flat, on the page: which way it looks (as `facing`, to the left or to the right), and pi / 2 with the nose up, -pi / 2 with it down
    glm::vec2 tilt{0}, sway{0};               // a blow, a shot or its own swing tips the body over (radians), and a spring rights it again
    FxStyle dashStyle;
    HealthView health;
    float drowned = 0;                        // 1 when the last of those eyes has just opened
    float raves = 0, alert = 0;               // of a swarm: 0..1 it is on the hunt; of a fly that waits: 1 when it has just seen an opponent
    int eyes = 0;                             // how many were open when last looked at
    int prey = -1;                            // whom that one looks at
    float dread = 0, gaze = 0;                // eyes of a swarm that are open around somebody, and how wide a surprise has torn them open
    float seen = 1;                           // 0 hidden in the fog of war, 1 in view
    Manner manner;                            // what the body does on top of that
    float puffed = 0, puffs = 0, ran = 0, mended = 0, wasHealth = -1, bled = 0, burns = 0, shell = 0;      // out of breath; seconds until a dash stirs up the ground again; how long it has run; health it got back little by little; metres until its next drop of blood; still on fire; how much of its shield shows
    Actor actor;                              // in charge of the body when the character has a kit
    int def = -1, held = 0;                   // the character and the weapon that are shown
    float highBefore = 0;                     // Fighter::height at the previous step
    glm::vec2 bobBefore{0};                   // and Fighter::bob
    Pendulum pendulum; float bobSeen = 0, ploughs = 0; bool full = false;      // of a ringer: the clapper, how far it can be seen, metres since it last threw up dirt, and whether it was at full speed
    bool bursts = false;                      // of a swarm: nothing will be left of this body
    float wide = 0, widens = 0;               // how large its bubble was, and seconds for which the hand still pushes it farther out
    float up = 0;                             // stands on a slope, or on something that hangs in the air
    struct Jump { bool on = false; float from = 0, to = 0, high = 0, length = .3f; } jump;   // onto such a thing or down from it: heights, and how far it rises above the straight line
    float airFor = 0;                         // length of the jump it is in
    Coils coils;                              // of somebody with a long body
    glm::vec2 flew{0}, thrust{0};             // wings: the speed when last looked at, and how hard they work to change it
    float taken = 0;                          // of a swarm: 1 when its player has just come over to it
    float castAt = 0;                         // of one that only shows another time: how far its cast was when last looked at
    float sky = -1; glm::vec2 left{0}; float leftFor = 0;     // of a ship in its hangar: seconds up there, or -1; where it left from, and which way it looked
  };
  // What is left of a creature. Its seat in the world may be somebody else's by then.
  struct Remains { Instance instance; glm::vec2 pos; int team; float length, age = 0; float drop = 0; glm::mat4 place{1}; };      // drop: metres it falls first, down to `place`
  struct Ghost { Instance instance; float age = 0, life = 0; };      // life: of one that shows where somebody was before the past was changed; 0 = the usual
  struct ShotBefore { int id; glm::vec2 pos; };
  std::vector<Rifts::Body> riders() const;    // everybody, for the rifts
  Camera openingCamera() const;
  bool inEyes() const;                        // the player looks out of the eyes of its fighter
  void lookAround(const InputLayer&, float dt);                 // input for that
  void see(float dt);                         // and the picture
  void emitEyes(FrameScene&) const;
  float risen(size_t index) const;            // metres its feet are above the ground
  bool aside(glm::vec2 pos) const;            // not in the picture of somebody with eyes
  bool crowd() const { return fighting_ > 2; }                  // more than the two of a duel
  void watch(float dt);                       // chooses whom the camera follows
  void watchNext();
  int nearestFoe(int fighter) const;                            // -1 = none
  float nearness(glm::vec2 pos) const;        // 1 close to what the camera follows, 0 far away: how much of a blow shakes it
  std::string nameOf(int fighter) const;      // as the player knows them when there are more than two
  glm::vec4 toneOf(int fighter) const;        // for the display
  bool posing() const { return opening() || victor() >= 0; }    // the camera is close to a fighter and there is nothing to play
  Camera closeUp(const FighterView&, float side, float along) const;
  void begin();                               // a new world: everything seen until now is gone
  void remember();                            // positions before a step
  void show(const std::vector<Event>&);
  void told();
  void handle(const Event&);
  // Cameras a player has set up. Which one is looked at, and whether it fills the screen, is this player's business alone, so the simulation knows nothing of it.
  const Thing* watched() const;               // the one whose picture is shown, or null
  std::vector<const Thing*> cameras() const;
  void lookThrough(bool on);
  void turnToCamera(int steps);
  static Camera lensOf(const Thing&);
  void compose(FrameScene&, glm::vec2 screen, bool showHud, const Thing* lens, const Thing* door = nullptr) const;     // lens: seen through this camera instead of from above. door: what somebody sees who looks out of this doorway; the caller has set the camera
  std::vector<FrameScene> beyond_;
  int weaponIn(const Fighter&) const;         // which weapon of its kit is in its hands: the one that a swap brings out comes after the choices for the attack
  bool warping(const Projectile&, const FxStyle&, float height, float dt);     // draws a shot of Phase; false = it isn't one
  uint64_t wild_ = 0;                         // one bit per fighter whose orb has been through a doorway
  float shining(const Thing&) const;                 // 0..1, how bright the light of a camera is
  void lamps(FrameScene&) const;              // the light that shows things in the dark, and the areas that cameras light up
  bool blind() const;                         // the player's character is, and the round is on
  bool inView(glm::vec2 pos) const;           // for the player
  bool audible(glm::vec2 pos) const;          // whether a sound made there reaches the player
  Life life_; float waited_ = -1;      // waited: how long the countdown has gone on
  void bear(size_t index, float dt);          // how the body carries itself, in bearing.cpp: every frame
  void ail(size_t index, float dt);           // and what one sees of the effects on it
  void gesture(size_t index, const ItemDef&, int other);        // with the item it has just used
  void step(size_t index, glm::vec2 way, bool heavy);           // a foot comes down
  void tread(glm::vec2 pos, float up, glm::vec2 way, bool heavy);
  void animate(size_t index, float dt);
  void animateActor(size_t index, float dt);
  void perform(size_t index, const Actor::Cue&);
  void enter(size_t index);                   // puts on the kit of its character
  const Kit* kit(size_t index) const { return content_.kits[size_t(world_->fighters()[index].def)].get(); }
  struct ShotLook { const Move* move = nullptr; ModelId model = -1; const Kit* kit = nullptr; explicit operator bool() const { return model >= 0; } };
  ShotLook shotOf(const Projectile&) const;             // if a model flies instead of a tracer
  glm::mat4 shotPlace(const Projectile&, const ShotLook&) const;
  const Effect* effectOf(const Event&, int* from = nullptr) const;      // by its fx id; null if nobody has it. from: the character it belongs to, which isn't the fighter's for a shot that was sent back
  glm::vec3 tipOf(size_t index) const;
  void threads(size_t index, float dt);                 // burning edges, beams and lines
  static bool docked(const Fighter& f) { return f.bay == Bay::Choosing || f.bay == Bay::Placing; }       // not in this world, see HangarDef
  bool absent(const Fighter& f) const { return docked(f) || f.bay == Bay::Gone || f.bay == Bay::Later || f.bay == Bay::Then || (f.bay == Bay::Planning && f.id != me_) || (f.brain == Brain::Creature && f.act == Act::Dead); }      // also a creature nobody has called
  void wing(size_t index, float dt);                              // a ship and its storm, in wing.cpp
  void wing(FrameScene&, size_t index) const;
  // Swarms, in swarm_view.cpp. While the player's fighter has slipped between two ticks, the player sees the world as it was a moment ago: `world_` is then a
  // copy of that moment in which only this fighter is as it is now. See SwarmDef for how far behind it is.
  struct Lag {
    struct Then { World world; std::vector<Event> events; };                      // a step of the true world, and what happened in it
    std::vector<Then> past;                     // since it began, the first one is the step it began with
    std::optional<World> view;                  // what is shown, once the second step is there
    int shown = -1;                             // the picture is between past[shown] and the next
    float seen = 0, alpha = 1, rate = 1;        // steps shown so far; how fast the shown world runs just now
    bool on() const { return !past.empty(); }
  } lag_;
  const World& truth() const { return match_ ? match_->world() : *offline_; }
  void take(const std::vector<Event>&);       // what a step of the true world brought: shown at once, or when its time comes
  void behind(size_t step);                   // the shown world goes on to this one
  float lag(float dt, float alpha);           // every frame. Returns how much time passes for everything but the player's fighter
  void inStep();                              // the shown world and the true one are the same again
  void swarm(const Event&, const FxStyle&, bool shown);
  void swarm(size_t index, float dt);         // every frame
  void swarm(FrameScene&, size_t index) const;
  void dread(FrameScene&, size_t index, float r) const;
  void hundredEyes(FrameScene&, size_t index) const;
  void watches(FrameScene&, size_t index) const;                 // a fly that waits, and whoever it sees
  float hovers(const Fighter&, float dead) const;
  glm::vec3 drifts(const Fighter&, const FighterView&) const;      // nothing with wings ever stands still in the air
  void midges(float dt);
  void pins(FrameScene&, glm::vec2 screen) const;
  glm::vec2 banks(FighterView&, const Fighter&, float dt) const;
  void posts(FrameScene&) const;              // where the flies of the player are sent
  void leaveSwarm(glm::vec2 pos, float facing, int def, int team);
  int nextFly_ = -1;                          // the body the player's swarm would change to now
  float night_ = 0;                           // 0..1, how dark it is because a hundred eyes are open close by
  struct Emptied { size_t place; float time; bool struck; };
  std::vector<Emptied> emptied_;             // places of flies that have just died: they run empty and close a moment later
  std::vector<int> bodies_;                   // the player's flies in the order in which the display shows them: a body keeps its place while its player changes
  float slow_ = 0;                            // 0..1, how much of the look of the slow second the picture has
  // Another time, in clock_view.cpp. Whoever has gone through a window plays in the past: `world_` is then `past_`, that world as it looks from their seat, and the
  // true one goes on beside it. Everybody in a world that isn't the one on the screen moves as well, in a second set of views, and shows as an outline.
  struct Shades {
    std::optional<World> world;
    std::vector<FighterView> views;
    std::vector<std::vector<Instance>> bodies;   // by fighter, with what they hold; empty = nobody is there
    bool on() const { return world && bodies.size() == world->fighters().size(); }
  } other_, lent_;                     // on the other side of the window; what the self from the future did, for as long as it has to be repeated
  std::optional<World> past_;
  std::vector<World> tomorrow_;               // the steps while that self was here
  struct Gate { glm::vec2 pos; float angle, life, age = 0; };      // a small window that somebody comes out of or leaves through
  std::vector<Gate> gates_;
  struct Mark { int tick; glm::vec2 pos, way; bool there, strikes; };      // where somebody was at that step, and whether a blow of theirs began just then
  std::vector<std::deque<Mark>> annals_;      // by fighter, the last seconds of the true world
  float pastness_ = 0;                        // how far the look of the past has spread over the picture
  float syrup_[64]{}, fleet_[64]{};           // until each fighter that is slow in a bubble, or fast by its counters, leaves its next shadow
  float altered_[64]{};                       // how much health each fighter has won or lost by the window that is open
  bool strayed_ = false;                      // the player has been told so once on this way
  void annal(const World&);
  void fates(FrameScene&) const;              // what comes in the past, for whoever has a window into it
  const char* secondOf(const Fighter&) const; // null: nothing to tell
  template <class Shot> uint8_t hangs(const Shot&) const;      // in whose bubble, as Projectile::caught
  uint8_t hanging(const Projectile&) const;
  void caught(FrameScene&) const;             // what hangs in a bubble, and who is slow in it
  float opened_ = 0, bubbled_[64]{};          // how far the window is open; and each fighter's bubble
  bool shading_ = false;                      // the views in use are those of shades, which leave no trace in this world
  void tidings(const std::vector<Event>&);    // show(), but only what happens in the time the player is in
  void arrive(const std::vector<Event>&);     // take(), once it is clear in which time the player is
  bool settle();                              // finds that out. True if it has changed
  void follow(Shades&, std::optional<World> now);
  void pose(Shades&, float dt);
  template <class Do> void among(Shades&, Do&&);
  glm::vec2 middleOf(const Fighter&) const;    // of its bubble
  void glimpse();                             // every step: what all of these show
  void clockwork(const Event&, bool shown);
  void clockwork(float dt);                   // every frame
  void clockwork(FrameScene&) const;
  // Somebody nobody should look at, in court_view.cpp: what its opponents see that isn't there, and what that does to them.
  static constexpr int kFeints = 4;
  // Copies of a fighter that only this player sees. They do its moves when it does them and otherwise walk about as they please. off, turn: metres and radians away from where the real one
  // is seen; there: how solid.
  struct Feint {
    struct Walk { glm::vec2 pos{0}, vel{0}, go{0}; float facing = 0, wait = 0, step = 0, lost = 0; bool on = false; Actor actor;
      glm::vec2 jolt{0}, sway{0}, tilt{0}, knock{0}; float flash = 0; uint64_t rammed = 0; } walk[kFeints];      // the second line: as in FighterView. rammed: by the dash of these fighters, one bit each
    glm::vec2 off[kFeints]{}; float turn[kFeints]{}, there[kFeints]{};
    float pace = 0, busy = 0, blink = 6, hidden = 0;       // how fast and how often the real one walks; seconds until all of them are gone for a moment, and for which they still are
    bool moved = false;
  };
  // Its shots, which each of those throws as well: where the real one stood then, how far off the others were, and which way they looked.
  struct Volley { int id = 0; glm::vec2 from{0}, off[kFeints]{}; float turn[kFeints]{}, far = 1; bool on[kFeints]{}; };
  std::vector<Volley> volleys_;
  // In the third act the copies can be hit as well, for the eye: they bleed and flinch, and their bars go down. The rules know nothing of it, so the shots are followed here.
  // met: the copies it has hit, one bit each; spent: it has ended in one of them and isn't shown any more; way: its last step
  struct Flown { Projectile shot; uint32_t met = 0; bool spent = false, over = false; glm::vec2 from{0}, way{0}; };
  std::vector<Flown> flown_;
  std::vector<std::pair<int, float>> fires_;  // burning ground: until it burns again
  bool bleeds(const Fighter& king) const;     // whether its copies can be hit
  void graze(const std::vector<Event>&);      // after every step
  void wound(const Fighter& king, int copy, Event blow, float push = 0);      // blow: what it would have been against somebody without armour
  bool spent(int shot) const;
  bool swallowed(const Event&) const;         // comes from a shot that has ended in a copy
  uint32_t whim_ = 0x9E3779B9u;               // what they please, only for the picture
  std::vector<Feint> feints_;                 // by fighter
  float carcosa_ = 0, mad_ = 0, trance_ = 0, jolt_ = 0, surge_ = 0, wrench_ = 0;      // 0..1, how much of its light the stage has taken, how far the player is gone, how much of the third act shows, a blow against the mind that fades, how much of the picture falls into itself as that act begins, and a jerk through the interface
  // A clapper on a chain, in bell_view.cpp
  bool inWall(const Fighter&) const;          // that is where it is stuck
  Pendulum::Drive hangs(size_t index, float at) const;    // at: how far between the last two steps
  void bell(size_t index, float dt, float at);                  // every frame
  void bell(FrameScene&, size_t index, const Instance& body) const;
  void gauge(FrameScene&, size_t index) const;
  void bell(const Event&, bool shown);
  void playhouse(const Event&, bool shown);
  void playhouse(float dt);                   // every frame
  void playhouse(FrameScene&) const;
  float lied() const;                         // how much of what the interface tells is made up, see Lies::update
  void feign(FrameScene&, size_t index, size_t first) const;
  void stagger(FrameScene&, size_t index, size_t first) const;
  bool raves(const Fighter&) const;           // whether this player sees that it is losing its mind
  glm::vec2 flickers(const Fighter& king) const;
  void wander(const Fighter& king, float dt);
  std::optional<glm::vec3> astray(const Projectile&, int copy) const;      // where the shot of that copy is, and how far it is turned
  float whim() { whim_ ^= whim_ << 13, whim_ ^= whim_ >> 17, whim_ ^= whim_ << 5; return float(whim_ & 0xffff) / 65535.f; }
  void outline(FrameScene&, const Shades&, size_t index, glm::vec3 color) const;
  void through(FrameScene&, const Energy& window) const;      // what is seen in it
  Energy windowLook() const;
  static constexpr int kWindow = 1 << 28;     // its Energy::id
  void begin(size_t index, int slot, int pick, float angle);  // the body starts on the move of an ability
  // A ship on the way to its hangar, circling while its player chooses, and on the way back. Only a picture: the rules know no place for it.
  struct Soar { glm::vec2 pos{0}, way{0, 1}; float height = 0, pitch = 0, bank = 0, there = 1; };     // there: how solid it is
  static bool soars(const Fighter& f) { return (docked(f) || f.bay == Bay::Arriving) && f.act != Act::Dead; }
  Soar soar(size_t index) const;
  Instance soaring(size_t index) const;
  bool onPage() const { return world_->def(me().def).flat && eye_ == me_ && !opening() && victor() < 0; }              // sees the world flat, see flat_view.h
  void crumble(const Event&, int kind);
  void leave(const Event&, int def, bool tribute);      // a creature goes
  void hearing(FrameScene&) const;            // the lights of what the player hears
  bool showsMusic(const Fighter&) const;      // it has a beat, and there is a fight
  float ahead() const;                        // steps that the picture of the music is ahead of the last step
  static float passes(FighterView&, float dt);  // how much time passes for a body, with the moment a blow holds it
  void refuse(int slot);                      // tells the player why a key does nothing
  glm::vec2 stickPoint(const InputLayer&, float dt);     // where the right stick of a controller aims
  std::vector<PadAim::Foe> padFoes() const;
  glm::vec2 besideSquare(glm::vec2 from, glm::vec2 foe, const Effect& squares) const;
  glm::vec2 proposal() const;                            // where a controller would send the next piece
  void padOrder(const InputLayer&, float dt);
  glm::vec2 padLook() const;
  void preview(FrameScene&) const;            // where the ability whose key is held would put something
  void addGhost(size_t index);
  void itemEvent(const Event&, bool shown);   // an item was used, or went off by itself
  int hatched_[kBoons]{}; float hatchedStrength_ = 1;    // what came out of the player's egg in the events shown just now
  void carried(float dt);                     // what the items of the fighters do around them: every frame
  void carried(FrameScene&) const;
  void relics(FrameScene&) const;             // what fused items have put into the world or done to somebody (relic_view.cpp)
  bool relicEvent(const Event&, bool shown);  // true if nobody else has anything to show for it
  void coil(size_t index, float dt);          // long bodies, in serpent.cpp: every frame
  void coil(FrameScene&, size_t index, const Instance& head) const;
  float bitten_ = 0;                          // 0..1, whoever the camera follows is outside the safe area
  float sand_ = 0;                            // how much of a storm the player is in
  bool teamed() const;                        // somebody fights on the player's side
  bool prizeInView() const;
  bool middle(const Event&);                  // the prize and the calls, in middle_view.cpp; true = it was one of those
  void middle(FrameScene&) const;
  void updateMiddle(float dt);
  std::vector<HudMode::Mark> marks() const;
  struct Ping { glm::vec2 pos; int by; bool help; float age; };
  std::vector<Ping> pings_;
  int prize_ = 0;                             // what the player believes to lie in the middle, a Prize::Kind
  float prizeSoon_ = 0, prizeShown_ = 0, prizeTaken_ = 0, calling_ = 0;
  glm::vec3 prizeColor_{1};
  uint8_t order_ = 0;                         // a call that goes out with the next step
  void orbs(FrameScene&) const;               // for whoever eats them
  Instance fighterInstance(size_t index) const;
  const ClipSet& clipsOf(const Fighter&) const;
  glm::vec2 shotPos(const Projectile&) const;
  void echoes(FrameScene&) const;             // shadows that repeat a dash
  glm::vec2 muzzleOf(int fighter) const;
  glm::vec3 lobPos(const Lob&) const;
  void squares(FrameScene&) const;            // boards that open, are open, or would be: where a piece would go
  void throws(FrameScene&) const;             // things in the air, their landing marks and burning ground
  void telegraphs(FrameScene&, const Fighter&, const FighterView&) const;
  float clearDistance(glm::vec2 from, glm::vec2 dir, float range, float radius) const;
  FxStyle eventStyle(const Event&) const;
  void logEvent(const Event&) const;
  int home_ = -1;                             // in a replay: the fighter of the player, whose colours it keeps
  int side() const { return home_ >= 0 && crowd() && !teamed() ? home_ : me_; }
  int foeOf(const Fighter&) const;            // which opponent it is where everybody is alone, by foeTone(); -1 = none of those
  glm::vec3 teamColor(int team) const;        // your own team is always the blue one
  glm::vec3 colorOf(const Fighter&) const;    // as above, but teammates differ a little from the player

  void lesson(FrameScene&, glm::vec2 screen) const;
  std::vector<Worn> worn_;
  Progress* progress_ = nullptr;
  const Lessons* lessons_ = nullptr;
  Lesson lesson_;
  int striker() const;                        // who struck the last blow, if it should be shown again, or -1
  void follow();
  float slowed() const;
  net::Tape tape_;
  const net::Tape* shown_ = nullptr;               // a replay of this one
  int again_ = 0;                             // the last round that was
  int blow_ = -1, played_ = 0, decided_ = 0;  // blow_: who has killed last; played_: the next step of the tape; decided_: the one with the last blow
  float owed_ = 0; bool over_ = false;
  Content& content_;
  const Roster& roster_;
  MatchStats stats_;
  std::unique_ptr<World> offline_;
  net::Rollback* match_ = nullptr;
  const World* world_ = nullptr;              // whichever is being played
  std::vector<FighterView> views_;
  std::vector<ShotBefore> shotsBefore_;
  std::vector<Ghost> ghosts_;
  std::vector<Remains> remains_;
  std::vector<Actor::Cue> cues_;
  Effects effects_; Midges midges_; Wreckage wreckage_;
  Props props_;
  Rifts rifts_;
  glm::vec2 goal_{0}, goalAt_{9};              // where the glider is sent, and where the pointer was on the screen by then
  bool steers_ = false;                        // with the keys instead
  ViewCamera camera_;
  float aspect_ = 16.f / 9.f; glm::vec2 pointed_{9, 9};      // pointed_: where the pointer was, for the hangar
  int wrote_ = 0;                             // the page of the script that was just clicked on, a Slot
  Hud hud_;
  SongView song_; bool rang_ = false;           // rang_: the last chord of the player's song has sounded
  Choir choir_;
  float playing_ = 0;                                           // 0..1, how far the view has made way for the notes
  int beat_ = 0;
  int songs_ = MusicDef::kHands;              // see setSongs()
  float end_ = 0;                             // seconds that a press to end the song is remembered
  bool plays_ = false, shopped_ = false, asks_ = false;                    // in the last frame a song was on, the shop was open; View is down and has made no call yet
  std::array<bool, size_t(Pad::Count)> stale_{};                           // buttons of the controller that have to be let go before they count here
  void chooseSongs(const InputLayer&, int by);
  ShopPage page_;
  Builds builds_;
  bool browsing_ = false;
  Sounds *sounds_ = nullptr, *heard_ = nullptr;
  Input input_;
  PadAim padAim_;
  glm::vec2 orderAt_{0};                       // where an order given with a controller goes
  float ordering_ = -1, crowned_ = 0;          // seconds the buttons for an order and for the ultimate have been held; ordering_ is -1 while nobody does
  bool sent_ = false;                          // the order in grow_ goes to orderAt_ and not to the pointer
  Eyes eyes_;
  float out_ = 1, look_ = 1, placing_ = 0;    // out: 0 in the eyes, 1 above the arena; placing: seconds the aim stays on the ground after a key that puts something down
  bool padded_ = false, aimHelp_ = true;      // padded_: the player holds a controller
  float used_[kItemKeys]{};                   // for the keys of items: seconds a press still counts as held
  float latched_[SlotCount]{};                // seconds a press still counts as held, so one between two steps is not lost
  float grow_ = 0, draft_ = 0;                // the same for these two keys
  float wheel_ = 0; int turns_ = 0;           // steps of the wheel that were not used yet
  int watched_ = 0, newest_ = 0;              // ids of the camera that is looked at, and of the last one set up
  bool through_ = false, walked_ = false, fired_ = false;       // through_: its picture fills the screen. The others: keys held since that changed, which don't count until they are let go
  float torn_ = 0, insetAge_ = 1, dark_ = 0, hand_ = 1;         // torn_: the picture is disturbed after a change; dark_: how dark it is for this player; hand_: how much light the hand gives
  int character_ = 0, opponent_ = 1;
  int nextCharacter_ = -1, nextOpponent_ = -1;                  // chosen, but still loading
  bool selfPlay_ = false, calm_ = false, scores_ = false, seenAgain_ = false;
  bool left_ = false;                         // the fighter is on the left of the picture
  bool versusBot_, log_, patient_ = true;
  HudMode mode_;
  int rounds_ = 0, level_ = 1;
  std::vector<std::pair<int, int>> others_;  // in a larger offline match: character and team of everybody after the player
  bool hurry_ = false;                       // the player has fallen and doesn't want to watch the rest
  int stage_ = 0;                             // of a gauntlet, 0 = none
  std::array<uint8_t, kItems> bag_{}, imbued_{};      // what the player brings to it
  std::array<float, kFusions> quests_{};
  bool draftMode_ = false, camps_ = true;    // see MatchPlan
  bool opens_ = false, moves_ = false, entered_ = false, ended_ = false, posed_ = false;   // entered_: the opening has reached this player; posed_: the winner is shown
  float zoom_ = 1, close_ = 0;                                  // close_: how far the camera has moved in on the winner
  uint32_t seed_;
  int matches_ = 0;
  uint64_t steps_ = 0;
  std::pair<int, uint64_t> flared_{-1, 0};                  // the thing whose rays flared up last, and when
  float fog_ = 1;                             // fog of war lifts between rounds
  float hearing_ = 0, echo_ = 1e3f;           // how far seeing by ear has faded in, time since the last echo
  float alpha_ = 1, time_ = 0, hurt_ = 0;
  glm::vec2 aim_{0, 1};
  int me_ = 0;                                // the fighter of this player
  int eye_ = 0, killer_ = -1, fighting_ = 2;  // eye_: whom the camera follows, somebody else once the player has fallen; fighting_: how many there are without creatures
  float down_ = 0;                            // seconds since the player fell while the others go on
};
}
