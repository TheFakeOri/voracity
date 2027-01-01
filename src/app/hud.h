#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "roster.h"
#include "sim/sim.h"
#include "match_stats.h"
#include "lies.h"
#include "ui.h"
#include "view_camera.h"
namespace vor {
struct Kit;
const char* rarityName(int rarity);
glm::vec3 rarityColor(int rarity);
struct HudMode {
  bool versus = false, online = false;                 // versus: there is somebody who fights back, so the score counts
  std::vector<std::string> names;                      // of the fighters: "Hard bot", or that of a player
  int ping = 0;                                        // online, milliseconds
  float waiting = 0;                                   // online, seconds the game has stood still because nothing comes from `whom`
  std::string whom{};
  std::string loading{};                               // the character that was chosen and still loads
  int held = -1;                                       // the slot whose choices the wheel turns through, while its key is down
  bool drafting = false;                               // choosing one of the new cards
  bool moves = false;                                  // lists the abilities
  int victor = -1;                                     // the camera shows this fighter, who has won
  glm::vec2 pointer{-1};                               // in pixels, for what lies under it. Negative = nothing does
  int watching = -1;                                   // the player has fallen and the camera follows this fighter
  bool numbers = true;                                 // damage as numbers
  int cameras = 0, camera = 0;                         // how many this fighter has set up, and which of them is shown, from 1. 0 = none
  bool through = false;                                // the whole screen shows its picture
  bool vivid = false;                                  // its light is on
  bool queued[kInputSlots]{};                          // pressed already, and follows after the move that is going on
  struct Mark { glm::vec2 pos; glm::vec4 color; std::string name; float seconds; };   // a place that the player knows about, and until something happens there
  std::vector<Mark> marks{};
  std::string replay{};                                // whose side the last seconds are seen from once more
  int songs = 0;                                       // the speed and the notes chosen for the next one, see Game::setSongs
  struct Body { int id; float struck, alert, left; bool posted, next; glm::vec2 pos; };      // of a swarm: struck and alert run from 1 to 0. id -1: one that has just died, only for its place on the display
  std::vector<Body> bodies{};                          // always in the same places
  float under = 0;                                     // 0..1, how much of a fighter in view the abilities at the bottom would hide, see Hud::hides
  const std::string& name(int fighter) const { static const std::string none; return size_t(fighter) < names.size() ? names[size_t(fighter)] : none; }
  std::vector<glm::vec4> tones{};                      // by fighter: whose side they are on, or which opponent
  glm::vec4 tone(int fighter) const { return size_t(fighter) < tones.size() ? tones[size_t(fighter)] : tone::kFoe; }
  int stage = 0;                                       // which fight of a gauntlet this is, 0 = none
  const MatchReport* report = nullptr;                 // for the scores
  const Recap* recap = nullptr;                        // how the player has fallen, while that is news
  bool scores = false;                                 // the key for them is held
  bool again = false;                                  // the last blow has been shown once more, so the round needs no second banner
  float over = 0;                                      // as `under`, for the scores at the top
  float beside = 0;                                    // and for the picture of a camera
  bool left = false;                                   // the fighter is on the left, so what can move aside is on the right; else the other way round
  bool practice = false;                               // a panel of its own is where the title would be
};
struct HealthView { float chip = 1, hold = 0; };       // the pale part of the bar that follows a hit after a moment

class Hud {
public:
  static constexpr float kEnding = 1.5f;               // seconds after the last blow until the camera goes to the winner
  void reset();
  void damage(glm::vec3 pos, float amount, DamageType, bool toPlayer, float side);   // side: 1 right of the health bar, -1 left
  void gain(glm::vec3 pos, float amount, bool shield);  // health or a shield
  void word(glm::vec3 pos, const char* text, bool good = false);          // rises like a number
  void earned(glm::vec3 pos, int gold);                // rises too, and the purse lights up
  void note(const std::string& text, glm::vec3 color); // a line above the health for a while: what was found
  void struck(glm::vec2 from, float strength);         // the player was hit, from this way
  void refuse(int slot, std::string why);              // the key of this ability can do nothing now
  void broken(int slot);                               // its cast was interrupted
  void fell(const std::string& by, glm::vec4 byColor, const std::string& who, glm::vec4 whoColor);      // a line at the side for a while; by: "" = nobody
  void roundWon(int winningTeam, int playerTeam, int fighter);      // -1 = draw; fighter: who was left
  void roundStarted();
  void herald(const std::string& what, const std::string& line, glm::vec4 color);      // news for everybody, across the top
  void closes() { if (!closing_) closes_ = 0; closing_ = true; }      // the safe area begins to shrink. Once a round is enough, even if somebody goes back to before it did
  void knell();                                        // the bell shows where everybody is, see ArenaDef::knell
  void sprung(int place) { if (place >= 0 && place < kItems) itemSprung_[place] = 1; }   // one of the player's items has done something
  // A window into the past: whose it is, what each round of the replay has changed for somebody (fate: 1 it never fell, 2 it fell), and that all of it is over.
  void reports(int owner);
  void changes(int fighter, float amount, int fate);
  void told();
  void update(float dt, const World&, int player, float lies = 0);      // lies: how much of what it tells is made up, see Lies::update
  const Lies& lies() const { return lies_; }
  void hurt(int fighter, int copy, float share) { lies_.hurt(fighter, copy, share); }      // see Lies::hurt

  static glm::vec2 barRoom(glm::vec2 screen, const Fighter&);    // pixels a bar needs
  static float covers(glm::vec2 screen, glm::vec2 feet, glm::vec2 head);      // the same for the scores at the top
  static float coversPicture(glm::vec2 screen, glm::vec2 feet, glm::vec2 head, bool left);      // and for the picture of a camera
  static float topOf(glm::vec2 screen, float x);       // pixels: below this, names and bars are clear of the scores
  static float hides(glm::vec2 screen, glm::vec2 feet, glm::vec2 head);       // 0..1, how much of a body between these two pixels stands behind the abilities
  void bar(FrameScene&, glm::vec2 at, glm::vec2 screen, glm::vec4 color, const World&, const Content&, const Fighter&, const HealthView&, const std::string& name, bool alarm, float due = 0, int copy = 0) const;   // over a head; alarm: the name is something that has happened to them; due: the damage that the player could call in from them
  void draw(FrameScene&, const ViewCamera&, glm::vec2 screen, const Content&, const Roster&, const World&, int player, const HudMode&) const;
private:
  struct Number { glm::vec3 pos; float amount, drift, age; bool toPlayer; float side; const char* text = nullptr; int gain = 0; DamageType type = DamageType::Physical; };       // gain: 1 health, 2 shield, 3 gold
  void numbers(Ui&, const ViewCamera&, glm::vec2 screen, const HudMode&) const;
  struct Spot { Box box; int slot, pick; const char* key; float over; };      // an ability on the screen, for the pointer; over: where a sheet about it may end. slot kSpecial: the right button
  static constexpr int kSpecial = -1;
  void swarm(Ui&, const World&, const Fighter&) const;
  bool time(Ui&, const World&, const Fighter&) const;        // what somebody who plays with it has to know just now, in clock_view.cpp. False if that is nothing
  void report(Ui&, const Content&, const Roster&, const World&, int player) const;      // what the last window into the past has changed, in past_view.cpp
  void abilities(Ui&, const Content&, const World&, const Fighter&, const HudMode&, std::vector<Spot>&) const;
  void hovered(Ui&, const Content&, const Roster&, const World&, const Fighter&, const std::vector<Spot>&, glm::vec2 pointer) const;
  void items(Ui&, const Content&, const World&, const Fighter&, glm::vec2 corner) const;      // corner: the lower right one
  void ammo(Ui&, const World&, const Fighter&, glm::vec2 corner, float wide) const;         // what is left in the weapon in hand and the most it holds; corner: the lower left one
  void guns(Ui&, const World&, const Fighter&, const CharacterLook&, glm::vec2 corner) const;      // corner: the lower right one
  void choices(Ui&, glm::vec2 bottom, const World&, const Fighter&, const CharacterLook&, int slot, float alpha) const;
  void music(Ui&, Box, const World&, const Fighter&, const HudMode&) const;
  void state(Ui&, glm::vec2 centre, const Content&, const World&, const Fighter&, bool ends) const;        // ends: at that place, instead of its middle
  static float handLeft(const Ui&, int cards);                 // where the table with a hand of so many cards begins
  void finds(Ui&, const ViewCamera&, glm::vec2 screen, const World&, const Fighter&, const Kit*, const Box& taken) const;   // names of weapons on the ground, and the way to chests; taken: a place to keep clear of
  void chart(Ui&, const Content&, const World&, const Fighter&, const HudMode&) const;                       // the whole map in the lower left corner
  glm::vec2 beside(const Ui&, glm::vec2 at, glm::vec2 half) const;      // where a mark of that size at the edge finds room
  mutable std::vector<Box> edge_;                      // the marks that are there in this frame
  bool aside(const Ui&, const ViewCamera&, glm::vec2 screen, glm::vec2 pos, glm::vec2 from, glm::vec2& at) const;     // whether that place is off the screen. at: where it is on it, or where a mark for it goes at the edge
  void cards(Ui&, const World&, const Fighter&, const CharacterLook&, const HudMode&, std::vector<Spot>&) const;
  void card(Ui&, glm::vec2 pos, float width, int picture, float tone, glm::vec4 edge, float border) const;
  std::string price(const World&, const std::vector<std::string>& asked) const;
  void rage(Ui&, glm::vec2 bottom, const Fighter&, const CharacterLook&) const;
  void score(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void clock(Ui&, const World&, int stage = 0) const;
  mutable bool says_ = false;                          // the fighter's own words stand under the clock
  void crowd(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;      // instead of score() with more than two
  void standings(Ui&, glm::vec2 centre, const Content&, const Roster&, const World&, int player, const HudMode&) const;          // rounds won
  void scores(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;      // everybody in a table
  float recap(Ui&, glm::vec2 top, const Content&, const Roster&, const World&, int player, const HudMode&) const;      // what felled the player; top: the middle of its upper edge. Returns the height
  void blows(Ui&, const ViewCamera&, glm::vec2 screen, const Fighter&) const;
  void watching(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void opening(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void ending(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void replay(Ui&, const HudMode&) const;
  void banners(Ui&, const Content&, const Roster&, const World&, int player, const HudMode&) const;
  void monitor(Ui&, const HudMode&, float top) const;       // the picture of a camera; top: where the side of the screen is free
  std::vector<Number> numbers_;
  struct Note { std::string text; glm::vec3 color; float age = 0; };
  std::vector<Note> notes_;
  struct Herald { std::string what, line; glm::vec4 color{1}; float age = 100; bool known = false; } herald_;
  std::vector<std::string> heralded_;                    // what has been explained in this match already
  struct Struck { glm::vec2 from; float strength, age; };
  std::vector<Struck> struck_;
  void marks(Ui&, const ViewCamera&, glm::vec2 screen, const World&, const Fighter&, const HudMode&) const;
  struct Held { uint8_t code; float age = 0, x = -1; };  // x: its place in the hand, -1 = still in the deck
  std::vector<Held> held_, played_;                      // the hand in order, and cards that have just left it
  float ready_[SlotCount]{}, wasCooling_[SlotCount]{}, refused_[SlotCount]{}, missed_ = 0; bool seized_ = false;      // missed_: what is left of the wait after a blow that met nothing; refused_: 1 when the key was pressed in vain, then falls
  std::string why_[SlotCount];
  int wasPick_[SlotCount]{};
  float itemReady_[kItems]{}, itemSprung_[kItems]{}, itemWaited_[kItems]{};    // flashes: it can be used again, it has just gone off
  float time_ = 0, flare_ = 0;                         // flare: the meter has just filled up
  bool wasEnraged_ = false;
  float loaded_ = 0; bool wasLoading_ = false;         // flash: the weapon has just been loaded
  float purse_ = 0;                                    // since gold was earned, 1 -> 0
  int weapon_ = 0; float turned_ = 0;                  // the weapon in hand, and how long its neighbours are still shown after changing it
  bool closing_ = false;
  float closes_ = 99;                                    // seconds since the safe area began to shrink
  void haven(Ui&, const World&, const Fighter&) const;   // which way it is, for whoever is outside or soon will be
  float fight_ = 0, banner_ = 0, hunger_ = -1, knell_ = 99, knells_ = 0;     // hunger_: seconds since nothing is safe any more; knell_: since the bell, and its strokes so far
  struct Known { float health = 1, chip = 1, seen = 1;};      // health: when last seen; seen: how clearly it is in view
  std::vector<Known> known_;                           // by fighter
  Known shownOf(int fighter) const;                    // the same, or what is told instead
  Lies lies_;
  struct Fallen { std::string by, who; glm::vec4 byColor, whoColor; float age = 0; };
  std::vector<Fallen> fallen_;
  int bannerKind_ = 0, bannerFor_ = -1;                // 1 won, 2 lost, 3 draw; whoever was left
  struct Report { struct Line { int fighter; float amount; int fate; }; int owner = -1; bool open = false; float age = 100; std::vector<Line> lines; } report_;
  float clock_ = 0;                                    // what is left of the round, or was when it ended
  int spread_ = 0;
  mutable struct { int what = -1; float since = 0; } over_;      // the ability under the pointer, and since when: what crosses it on the way to an opponent shows nothing
};
void drawSoundOff(FrameScene&, glm::vec2 screen);
void drawNote(FrameScene&, glm::vec2 screen, const std::string& line);      // about the computer rather than the game, near the upper edge; may be empty
void drawStats(FrameScene&, glm::vec2 screen, const std::string& words, bool copied);     // copied: they have just gone to the clipboard
}
