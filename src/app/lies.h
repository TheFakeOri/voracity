#pragma once
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// What the interface tells somebody whose third act is on, see CourtDef: bars that are full or empty as they please, abilities that seem to wait or to be ready, their pictures and keys in the wrong
// places, somebody else's name over every head. All of it holds for a moment and then changes. Only the screen lies: what a key does and what a blow takes is as ever.
class Lies {
public:
  void update(float dt, const World&, int player, float much);      // much: 0 = everything is true, 1 = nothing is. In between it comes and goes
  bool on() const { return on_; }
  bool about(int fighter) const { return on_ && size_t(fighter) < bars_.size() && bars_[size_t(fighter)].there; }
  float health(int fighter) const { return bars_[size_t(fighter)].health; }                 // shares of what is full
  float chip(int fighter) const { return bars_[size_t(fighter)].chip; }
  Fighter told(const World&, const Fighter&) const;                 // the same fighter as the interface would have it
  int instead(int slot) const { return on_ && slot > Slot::Attack && slot < kInputSlots ? order_[slot] : slot; }       // whose picture that place shows
  int key(int slot) const { return on_ && slot > Slot::Attack && slot < kInputSlots ? keys_[slot] : slot; }            // and whose key
  const char* word(int slot) const;                                 // what stands there instead of the seconds, null = a number
  bool flash(int slot) const { return on_ && slot > Slot::Attack && slot < kInputSlots && places_[slot].flash > 0; }
  std::string name(int fighter, int copy, const std::string& real) const;      // over a head; copy: 0 = the real one
  float amount(float real, float seed) const;                       // of damage
  float clock(float real) const { return on_ ? clock_ : real; }
  bool swapped() const { return on_ && swapped_; }                  // the two sides at the top
  std::string note();                                               // something to say, once in a while; else empty
private:
  uint32_t dice();
  float chance() { return float(dice() & 0xffff) / 65535.f; }
  void shuffle(int (&)[kInputSlots], const World&, const Fighter&);
  struct Bar { float health = 1, chip = 1, to = 1, wait = 0; bool there = false; };
  std::vector<Bar> bars_;                        // by fighter
  enum class Tale { True, Ready, Waits, Word };
  struct Place { Tale tale = Tale::True; float wait = 0, left = 0, pace = 0, flash = 0; int word = 0; } places_[kInputSlots];
  int order_[kInputSlots]{}, keys_[kInputSlots]{}, spread_ = 0, shells_ = 0, said_ = -1;
  float again_ = 0, turn_ = 0, clock_ = 0, pace_ = 1, speaks_ = 0, items_[kItems]{};
  int player_ = -1;
  bool on_ = false, swapped_ = false, loads_ = false;
  uint32_t seed_ = 0x2545F491u;
};
}
