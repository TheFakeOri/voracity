#pragma once
#include <vector>
#include "sim/sim.h"
// Two players, one fight. Both PCs run the same world from both players' commands. A command takes a moment to arrive, so until then
// the opponent is assumed to go on as before. When the guess was wrong, the world goes back to that step and catches up with the
// real command, all before the next picture is drawn. Your own fighter therefore answers at once however far away the other is.
namespace vor::net {
// An Input as it travels: rounded, so that both sides compute with exactly the same numbers.
struct Command {
  int8_t moveX = 0, moveY = 0;
  int16_t aimX = 0, aimY = 0;                     // 1/512 m
  uint8_t hold = 0, more = 0;                     // one bit for each key
  uint8_t order = 0;                              // to the shop
  bool operator==(const Command&) const = default;
};
Command pack(const Input&);
Input unpack(const Command&);

class Rollback {
public:
  static constexpr int kDelay = 1;                // a command counts this many steps later, which spares most small corrections
  static constexpr int kAhead = 24;               // how many steps the opponent's commands may be missing before we wait for them
  static constexpr int kKeep = 256;               // commands remembered

  Rollback(World start, int me);                  // fighters 0 and 1 are the players
  const World& world() const { return now_; }
  int me() const { return me_; }
  int steps() const { return steps_; }            // played so far
  int heard() const { return heard_; }            // the opponent's commands we have, counted from the first
  int final() const;                              // steps that no news can change any more

  bool canStep() const { return steps_ - heard_ < kAhead; }
  void step(const Command& mine, std::vector<Event>& fresh);        // adds what has to be shown

  // Commands of the opponent starting with number `first`. False if some in between are missing.
  bool receive(int first, const std::vector<Command>&);
  // Goes back and catches up if a guess was wrong. Adds what nobody has seen yet. True if the world is another one now.
  bool correct(std::vector<Event>& late);
  int sent() const { return steps_ + kDelay; }    // our own commands that exist
  Command mine(int number) const { return commands_[me_][at(number)]; }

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
  Command guess(int step) const;
  void certain(std::vector<Event>&);
  void check(int upTo);

  World now_;
  int me_, steps_ = 0, heard_ = 0, wrong_ = -1;   // wrong_: the first step played with a wrong guess
  int told_ = 0;                                  // steps whose certain events were shown
  Command commands_[2][kKeep]{}, used_[kKeep]{};  // used_: what we took for the opponent's
  std::vector<World> before_;                     // the world before each of the last steps
  std::vector<Event> log_[kKeep];                 // events of each step as last played
  std::vector<Shown> shown_;
  Check check_, checks_[8];
  int checked_ = 0;
};
}
