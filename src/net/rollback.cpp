#include "rollback.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "sim/collide.h"
namespace vor::net {
namespace {
constexpr float kAimScale = 512, kRiseScale = 8192;
constexpr int kSnapshots = Rollback::kAhead + 4;
constexpr int kSameEvent = 20;                    // steps an event may move in time and still be the one that was shown
constexpr int kForget = 90;
int16_t fixed(float metres) { return int16_t(std::lround(std::clamp(metres, -63.f, 63.f) * kAimScale)); }
bool same(const Event& a, const Event& b) { return a.kind == b.kind && a.fighter == b.fighter && a.other == b.other && a.slot == b.slot && a.item == b.item && a.fx == b.fx; }
}

Command pack(const Input& in) {
  Command c;
  const auto part = [](float v) { return int8_t(std::lround(std::clamp(v, -1.f, 1.f) * 127)); };
  c.moveX = part(in.move.x), c.moveY = part(in.move.y);
  c.aimX = fixed(in.aim.x), c.aimY = fixed(in.aim.y);
  for (int s = 0; s < kInputSlots; ++s) if (in.hold[s]) c.hold |= uint8_t(1 << s);
  if (in.turn) c.hold |= in.turn > 0 ? 0x40 : 0x80;            // the two bits that are left
  c.more = uint8_t((in.grow ? 1 : 0) | (in.draft ? 2 : 0) | (in.refit & 3) << 6);
  for (int k = 0; k < kItemKeys; ++k) if (in.use[k]) c.more |= uint8_t(4 << k);
  c.order = in.order, c.tune = in.tune;
  if (in.sights) c.more |= 0x20;
  c.rise = int16_t(std::lround(std::clamp(in.rise, -3.9f, 3.9f) * kRiseScale));
  return c;
}
Input unpack(const Command& c) {
  Input in;
  in.move = glm::vec2(c.moveX, c.moveY) / 127.f;
  in.aim = glm::vec2(c.aimX, c.aimY) / kAimScale;
  for (int s = 0; s < kInputSlots; ++s) in.hold[s] = c.hold >> s & 1;
  in.turn = (c.hold >> 6 & 1) - (c.hold >> 7 & 1);
  in.grow = c.more & 1, in.draft = c.more & 2, in.refit = uint8_t(c.more >> 6 & 3);
  for (int k = 0; k < kItemKeys; ++k) in.use[k] = c.more >> (k + 2) & 1;
  in.order = c.order, in.tune = c.tune;
  in.sights = c.more & 0x20;
  in.rise = float(c.rise) / kRiseScale;
  return in;
}

Rollback::Rollback(World start, int me) : now_(std::move(start)), me_(me), before_(size_t(kSnapshots), now_) {
  for (const Fighter& f : now_.fighters()) {
    if (f.brain == Brain::Creature) continue;
    players_.resize(size_t(f.id) + 1);
    Player& p = players_.back();
    p.there = f.brain == Brain::Human;
    Command still;                                // everybody looks ahead until the first command counts
    const glm::vec2 aim = f.pos + dirOf(f.facing) * 3.f;
    still.aimX = fixed(aim.x), still.aimY = fixed(aim.y);
    for (int n = 0; n < kDelay; ++n) p.commands[at(n)] = still;
    p.heard = kDelay;
  }
}

int Rollback::slowest() const {
  int who = -1;
  for (size_t p = 0; p < players_.size(); ++p) {
    const Player& each = players_[p];
    if (int(p) == me_ || !each.there || each.heard >= each.end) continue;
    if (who < 0 || each.heard < of(who).heard) who = int(p);
  }
  return who;
}
int Rollback::heard() const { const int who = slowest(); return who < 0 ? steps_ : of(who).heard; }
int Rollback::final() const { const int n = std::min(heard(), steps_); return wrong_ >= 0 ? std::min(wrong_, n) : n; }
bool Rollback::waits(EventKind k) { return k == EventKind::Death || k == EventKind::RoundWon || k == EventKind::Executed || k == EventKind::ShopOpened || k == EventKind::ShopClosed; }

Command Rollback::guess(int player, int step) const {
  const Player& p = of(player);
  Command c = p.commands[at(std::min(step, p.heard - 1))];
  if (step >= p.heard) c.hold &= 0x3f;             // keys stay down, but nobody turns the wheel at every step
  return c;
}

void Rollback::play(int step) {
  before_[size_t(step % kSnapshots)] = now_;
  std::vector<Input> in(players_.size());
  for (size_t p = 0; p < players_.size(); ++p) {
    if (!players_[p].there) continue;
    if (step == players_[p].end) now_.leaveTo(int(p), kStandIn);
    if (step >= players_[p].end) continue;
    Command c = int(p) == me_ ? mine(step) : guess(int(p), step);
    if (int(p) != me_) players_[p].used[at(step)] = c;
    in[p] = unpack(c);
  }
  now_.step(in.data(), in.size());
  log_[at(step)] = now_.events();
}

void Rollback::step(const Command& mine, std::vector<Event>& fresh) {
  players_[size_t(me_)].commands[at(steps_ + kDelay)] = mine;
  players_[size_t(me_)].heard = steps_ + kDelay + 1;
  play(steps_);
  for (const Event& e : now_.events()) {
    if (waits(e.kind)) continue;
    shown_.push_back({steps_, e});
    fresh.push_back(e);
  }
  ++steps_;
  std::erase_if(shown_, [&](const Shown& s) { return s.step < steps_ - kForget; });
  check(final());
  certain(fresh);
}

Rollback::Taken Rollback::taken(int step) const {
  Taken t;
  t.in.resize(players_.size());
  for (size_t p = 0; p < players_.size(); ++p) {
    if (!players_[p].there) continue;
    if (step == players_[p].end) t.gone.push_back(int(p));
    if (step < players_[p].end) t.in[p] = unpack(known(int(p), step));
  }
  return t;
}
const World* Rollback::before(int step) const {
  return step == steps_ ? &now_ : step < 0 || step > steps_ || step <= steps_ - kSnapshots ? nullptr : &before_[size_t(step % kSnapshots)];
}

bool Rollback::receive(int player, int first, const std::vector<Command>& list) {
  if (!plays(player) || player == me_) return false;
  Player& p = players_[size_t(player)];
  if (first < 0 || first > p.heard) return false;
  for (int n = std::max(p.heard, first); n < first + int(list.size()); ++n) {
    if (n >= steps_ + kAhead * 2 || n >= p.end) break;          // nobody can be that far ahead of us
    const Command& c = list[size_t(n - first)];
    p.commands[at(n)] = c;
    if (n < steps_ && (wrong_ < 0 || n < wrong_) && !(p.used[at(n)] == c)) wrong_ = n;
    ++p.heard;
  }
  return true;
}
void Rollback::leave(int player, int step) {
  if (!plays(player) || player == me_ || of(player).end != kNever) return;
  players_[size_t(player)].end = step = std::max(step, of(player).heard);
  if (step < steps_ && (wrong_ < 0 || step < wrong_)) wrong_ = step;
}

bool Rollback::correct(std::vector<Event>& late) {
  const bool wrong = wrong_ >= 0;
  if (wrong) {
    const int from = wrong_;
    wrong_ = -1;
    now_ = before_[size_t(from % kSnapshots)];
    for (int s = from; s < steps_; ++s) play(s);
    // What happens now but didn't before is news. What was shown and doesn't happen is remembered for a while, in case it does after all.
    for (Shown& s : shown_) s.matched = s.step < from;
    for (int step = from; step < steps_; ++step)
      for (const Event& e : log_[at(step)]) {
        if (waits(e.kind)) continue;
        Shown* best = nullptr;
        for (Shown& s : shown_)
          if (!s.matched && same(s.event, e) && std::abs(s.step - step) <= kSameEvent && (!best || std::abs(s.step - step) < std::abs(best->step - step))) best = &s;
        if (best) { best->matched = true; best->step = step; continue; }
        shown_.push_back({step, e, true});
        late.push_back(e);
      }
  }
  check(final());
  certain(late);
  return wrong;
}

void Rollback::certain(std::vector<Event>& out) {
  for (; told_ < final(); ++told_)
    for (const Event& e : log_[at(told_)]) if (waits(e.kind)) out.push_back(e);
}

// The state before step n is certain once all steps before it are.
void Rollback::check(int upTo) {
  for (int n = checked_ + kCheck; n <= upTo; n += kCheck) {
    checked_ = n;
    if (n < steps_ - kSnapshots + 1) continue;
    check_ = {n, (n == steps_ ? now_ : before_[size_t(n % kSnapshots)]).checksum()};
    checks_[size_t(n / kCheck) % std::size(checks_)] = check_;
  }
}
bool Rollback::agrees(const Check& theirs) const {
  if (theirs.step < 0) return true;
  const Check& ours = checks_[size_t(theirs.step / kCheck) % std::size(checks_)];
  return ours.step != theirs.step || ours.sum == theirs.sum;
}

std::vector<uint8_t> Rollback::save(int& step) const {
  step = std::max(final(), steps_ - kSnapshots + 1);
  return (step == steps_ ? now_ : before_[size_t(step % kSnapshots)]).save();
}
bool Rollback::load(int step, const std::vector<uint8_t>& data) {
  if (step < 0 || step > heard() || step > steps_ || step < steps_ - kKeep / 2) return false;
  World world = now_;
  if (!world.load(data)) return false;
  now_ = std::move(world), ++loads_;
  for (Check& c : checks_) if (c.step >= step) c = {};
  for (int s = step; s < steps_; ++s) play(s);
  wrong_ = -1;
  return true;
}
}
