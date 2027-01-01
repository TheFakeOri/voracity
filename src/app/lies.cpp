#include "lies.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include "mathx.h"
namespace vor {
namespace {
constexpr const char* kWords[] = {"LOOK", "HIM", "NO", "NEVER", "SOON", "WHO", "YES", "XIII", "RUN", "STAY", "ALWAYS", "LIES"};
constexpr const char* kNames[] = {"You", "Nobody", "Not him", "Behind you", "Look at me", "The audience", "You, later", "Somebody you knew"};
constexpr const char* kNotes[] = {"He is behind you", "All of your abilities are ready", "You are at full health", "There is nobody here", "That was you", "He took the mask off for you",
  "You have been here before", "Keep looking", "It was always the third act", "None of this is your health", "The one on the left is real", "Whose hands are these?"};
}
uint32_t Lies::dice() { seed_ ^= seed_ << 13, seed_ ^= seed_ >> 17, seed_ ^= seed_ << 5; return seed_; }      // only the picture asks for these
void Lies::shuffle(int (&all)[kInputSlots], const World& w, const Fighter& f) {
  std::vector<int> there;
  for (int s = 0; s < kInputSlots; ++s) if (all[s] = s; s != Slot::Attack && w.def(f.def).abilities[s].exists()) there.push_back(s);
  if (there.size() < 2) return;
  const size_t by = 1 + dice() % (there.size() - 1);      // so that none stays where it belongs
  for (size_t i = 0; i < there.size(); ++i) all[there[i]] = there[(i + by) % there.size()];
}
void Lies::update(float dt, const World& w, int player, float much) {
  const auto& fighters = w.fighters();
  const Fighter& me = fighters[size_t(player)];
  bars_.resize(fighters.size());
  player_ = player, again_ += dt;
  const bool was = on_;
  // Before the third act nothing lies for longer than a blink.
  if (much >= 1) on_ = true;
  else if (much <= 0) on_ = false, again_ = 0;
  else if (on_ ? again_ > .22f : again_ > 3.4f - 2.2f * much) on_ = !on_, again_ = 0;
  for (const Fighter& f : fighters) {
    for (Bar& b : bars_[size_t(f.id)]) {
    const float real = saturate(f.health / std::max(1.f, w.most(f)));
    if (b.there = on_ && f.brain != Brain::Creature && f.act != Act::Dead; !b.there) { b.health = b.chip = b.to = real, b.wait = 0; continue; }
    if ((b.wait -= dt) <= 0) {
      const float luck = chance();
      b.wait = .7f + 1.9f * chance(), b.to = luck < .30f ? .03f + .10f * chance() : luck < .55f ? 1.f : .15f + .8f * chance();
      if (std::abs(b.to - real) < .22f) b.to = real > .5f ? real - .3f - .15f * chance() : real + .3f + .15f * chance();      // not by chance the truth
    }
    b.health += std::clamp(b.to - b.health, -dt / .16f, dt / .45f);
    b.sore = std::max(0.f, b.sore - dt);
    b.chip = std::max(b.health, b.chip - (b.sore > 0 ? 0.f : dt * .9f));
    }
  }
  if (!on_) return;
  if (!was || (turn_ -= dt) <= 0) {              // everything in another place
    turn_ = 2.2f + 2.4f * chance(), swapped_ = chance() < .6f, spread_ = int(dice() % 997);
    shuffle(order_, w, me), shuffle(keys_, w, me);
    shells_ = int(dice() % 64), loads_ = chance() < .25f, pace_ = chance() < .5f ? -9.f * chance() : 3 + 14 * chance();
    if (chance() < .5f) clock_ = 99 * chance();
    for (float& each : items_) each = chance() < .5f ? 0.f : 1 + 30 * chance();
  }
  clock_ = std::fmod(clock_ - pace_ * dt + 100, 100.f);
  for (Place& p : places_) {
    p.flash = std::max(0.f, p.flash - dt);
    if (!was || (p.wait -= dt) <= 0) {
      const float luck = chance();
      const Tale before = p.tale;
      p.tale = luck < .12f ? Tale::True : luck < .42f ? Tale::Ready : luck < .74f ? Tale::Waits : Tale::Word;
      p.wait = .8f + 2.2f * chance(), p.left = 1 + (chance() < .3f ? 98.f : 14.f) * chance(), p.pace = chance() < .4f ? 1.f : chance() < .5f ? -6 * chance() : 12 * chance(), p.word = int(dice() % std::size(kWords));
      if (p.tale == Tale::Ready && before != Tale::Ready) p.flash = .3f;
    }
    p.left = std::clamp(p.left - p.pace * dt, .4f, 99.f);
  }
}
void Lies::hurt(int fighter, int copy, float share) {
  if (!about(fighter)) return;
  for (const size_t h : {head(fighter, copy), size_t(0)}) {
    Bar& b = bars_[size_t(fighter)][h];
    if (b.sore <= 0) b.chip = b.health;
    b.to = std::max(.02f, (b.sore > 0 ? std::min(b.to, b.health) : b.health) - std::max(share, .02f));
    b.wait = std::max(b.wait, 2.4f), b.sore = .45f;
    if (h == 0) break;
  }
}
Fighter Lies::told(const World& w, const Fighter& f, int copy) const {
  Fighter o = f;
  if (!about(f.id)) return o;
  o.health = std::max(1.f, health(f.id, copy) * w.most(f)), o.wound = 0;
  if (f.id != player_) return o;
  const CharacterDef& d = w.def(f.def);
  for (int s = 0; s < kInputSlots; ++s) {
    const Place& p = places_[s];
    if (s == Slot::Attack || p.tale == Tale::True) continue;
    const bool ready = p.tale == Tale::Ready;
    o.cooldown[s] = ready ? 0 : p.left;
    std::fill(std::begin(o.rack[s]), std::end(o.rack[s]), 0.f);
    if (d.ability(s, w.choice(f, s)).charges > 1) o.stock[s] = ready ? float(w.charges(f, s)) : 0.f;
  }
  if (const int most = w.ammo(f, f.pick[Slot::Attack]); most > 0) o.shells = shells_ % (most + 1), o.reload = loads_ ? .5f : 0.f, o.reloadFor = loads_ ? 1.f : 0.f;
  if (d.abilities[Slot::Attack].heat.exists()) o.heat = float(shells_) / 64;
  int have = 0;
  while (have < kItems && o.items[have]) ++have;
  for (int i = 0; i < have; ++i) {
    const int from = (i + spread_) % have;
    o.items[i] = f.items[from], o.itemWait[i] = items_[i], o.itemFor[i] = std::max(items_[i], 30.f), o.imbued[i] = f.imbued[from];
    o.itemTally[i] = f.itemTally[from], o.itemTime[i] = 0;
  }
  return o;
}
const char* Lies::word(int slot) const { return on_ && slot > Slot::Attack && slot < kInputSlots && places_[slot].tale == Tale::Word ? kWords[places_[slot].word] : nullptr; }
std::string Lies::name(int fighter, int copy, const std::string& real) const {
  if (!on_) return real;
  return kNames[size_t(spread_ + fighter * 3 + copy) % std::size(kNames)];
}
float Lies::amount(float real, float seed) const {
  if (!on_) return real;
  const float v = std::abs(std::sin(seed * 91.7f + real * 3.1f)) * 43.7f, luck = v - std::floor(v);
  return luck < .3f ? 1 + std::floor(luck * 25) : luck < .8f ? 20 + 400 * (luck - .3f) : 999;
}
std::string Lies::note() {
  if (!on_ || again_ < 1 || turn_ > 1.f || said_ == spread_) return {};
  said_ = spread_;
  return kNotes[dice() % std::size(kNotes)];
}
}
