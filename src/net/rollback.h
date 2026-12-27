#pragma once
#include <vector>
#include "sim/sim.h"
// Several players, one fight. Every PC runs the same world from everybody's commands. A command takes a moment to arrive, so until then
// the others are assumed to go on as before. When the guess was wrong, the world goes back to that step and catches up with the
// real command, all before the next picture is drawn. Your own fighter therefore answers at once however far away the other is.
namespace vor::net {
// An Input as it travels: rounded, so that all sides compute with exactly the same numbers.
struct Command {
  int8_t moveX = 0, moveY = 0;
  int16_t aimX = 0, aimY = 0;                     // 1/512 m
  uint8_t hold = 0, more = 0;                     // one bit for each key
  uint8_t order = 0;                              // to the shop
  uint8_t tune = 0;                               // to a character with music
  int16_t rise = 0;                               // 1/8192, see Input::rise
  bool operator==(const Command&) const = default;
};
Command pack(const Input&);
Input unpack(const Command&);

class Rollback {
public:
  static constexpr int kDelay = 1;                // a command counts this many steps later, which spares most small corrections
  static constexpr int kAhead = 24;               // how many steps somebody's commands may be missing before we wait for them
  static constexpr int kKeep = 256;               // commands remembered
  static constexpr int kNever = 0x7fffffff;

  Rollback(World start, int me);                  // the fighters with Brain::Human are the players
  const World& world() const { return now_; }
  int me() const { return me_; }
  int steps() const { return steps_; }            // played so far
  int heard(int player) const { return of(player).heard; }      // commands of theirs that we have, counted from the first; for our own fighter all of them
  int heard() const;                              // of whoever we have the fewest, at most steps() if nobody else is left to wait for
  int slowest() const;                            // who that is, or -1
  bool plays(int player) const { return player >= 0 && size_t(player) < players_.size() && players_[size_t(player)].there; }      // a person, or was one
  int left(int player) const { return of(player).end; }         // the step from which on a bot plays for them, kNever if they are still there
  int final() const;                              // steps that no news can change any more

  bool canStep() const { return steps_ - heard() < kAhead; }
  void step(const Command& mine, std::vector<Event>& fresh);        // adds what has to be shown

  // Commands of another player starting with number `first`. False if some in between are missing.
  bool receive(int player, int first, const std::vector<Command>&);
  // This player has gone: no command from number `step` on will ever come, a bot goes on in their place. Everybody has to use the same step,
  // which must not be lower than the commands anybody has of them.
  void leave(int player, int step);
  // Goes back and catches up if a guess was wrong. Adds what nobody has seen yet. True if the world is another one now.
  bool correct(std::vector<Event>& late);
  int sent() const { return steps_ + kDelay; }    // our own commands that exist
  Command mine(int number) const { return known(me_, number); }
  Command known(int player, int number) const { return of(player).commands[at(number)]; }     // one of the last kKeep, to pass it on

  // For whoever wants to play the same steps again: what everybody did in this one, and who had gone and left their fighter to a bot. Steps below final() only, and not far back.
  struct Taken { std::vector<Input> in; std::vector<int> gone; };
  Taken taken(int step) const;
  const World* before(int step) const;            // the world before it, null if that is too long ago
  int loads() const { return loads_; }            // how often the host has set the world right
  static constexpr BotLevel kStandIn = BotLevel::Normal;            // plays for whoever has left

  // Every kCheck steps the state both sides must agree on.
  static constexpr int kCheck = 30;
  struct Check { int step = -1; uint32_t sum = 0; };
  Check lastCheck() const { return check_; }
  bool agrees(const Check& theirs) const;         // true as well if we can't tell (yet)
  // The host's word, if they ever disagree.
  std::vector<uint8_t> save(int& step) const;
  bool load(int step, const std::vector<uint8_t>&);
private:
  struct Shown { int step; Event event; bool matched = false; };
  static size_t at(int n) { return size_t(n) % size_t(kKeep); }
  static bool waits(EventKind);                   // shown only once it is certain
  void play(int step);                            // from now_, with what is known or guessed
  Command guess(int player, int step) const;
  void certain(std::vector<Event>&);
  void check(int upTo);

  struct Player { bool there = false; int heard = 0, end = kNever; Command commands[kKeep]{}, used[kKeep]{}; };   // used: what we took for theirs
  const Player& of(int player) const { return players_[size_t(player)]; }

  World now_;
  int me_, steps_ = 0, wrong_ = -1;               // wrong_: the first step played with a wrong guess
  int told_ = 0;                                  // steps whose certain events were shown
  std::vector<Player> players_;                   // by fighter
  std::vector<World> before_;                     // the world before each of the last steps
  std::vector<Event> log_[kKeep];                 // events of each step as last played
  std::vector<Shown> shown_;
  Check check_, checks_[8];
  int checked_ = 0, loads_ = 0;
};
}
