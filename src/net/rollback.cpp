#include "rollback.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace vor::net {
namespace {
constexpr float kAimScale = 512;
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
  c.more = uint8_t((in.grow ? 1 : 0) | (in.draft ? 2 : 0));
  for (int k = 0; k < kItemKeys; ++k) if (in.use[k]) c.more |= uint8_t(4 << k);
  c.order = in.order;
  return c;
}
Input unpack(const Command& c) {
  Input in;
  in.move = glm::vec2(c.moveX, c.moveY) / 127.f;
  in.aim = glm::vec2(c.aimX, c.aimY) / kAimScale;
  for (int s = 0; s < kInputSlots; ++s) in.hold[s] = c.hold >> s & 1;
  in.turn = (c.hold >> 6 & 1) - (c.hold >> 7 & 1);
  in.grow = c.more & 1, in.draft = c.more & 2;
  for (int k = 0; k < kItemKeys; ++k) in.use[k] = c.more >> (k + 2) & 1;
  in.order = c.order;
  return in;
}

Rollback::Rollback(World start, int me) : now_(std::move(start)), me_(me), before_(size_t(kSnapshots), now_) {
  Command still;                                  // both look ahead until the first command counts
  const Fighter &f = now_.fighters()[0], &o = now_.fighters()[1];
  for (int p = 0; p < 2; ++p) {
    const glm::vec2 aim = p ? f.pos : o.pos;
    still.aimX = fixed(aim.x), still.aimY = fixed(aim.y);
    for (int n = 0; n < kDelay; ++n) commands_[p][at(n)] = still;
  }
  heard_ = kDelay;
}

int Rollback::final() const { const int n = std::min(heard_, steps_); return wrong_ >= 0 ? std::min(wrong_, n) : n; }
bool Rollback::waits(EventKind k) { return k == EventKind::Death || k == EventKind::RoundWon || k == EventKind::Executed || k == EventKind::ShopOpened || k == EventKind::ShopClosed; }

Command Rollback::guess(int step) const {
  Command c = commands_[1 - me_][at(std::min(step, heard_ - 1))];
  if (step >= heard_) c.hold &= 0x3f;             // keys stay down, but nobody turns the wheel at every step
  return c;
}

void Rollback::play(int step) {
  before_[size_t(step % kSnapshots)] = now_;
  const Command theirs = used_[at(step)] = guess(step);
  Input in[2];
  in[me_] = unpack(commands_[me_][at(step)]);
  in[1 - me_] = unpack(theirs);
  now_.step(in, 2);
  log_[at(step)] = now_.events();
}

void Rollback::step(const Command& mine, std::vector<Event>& fresh) {
  commands_[me_][at(steps_ + kDelay)] = mine;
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

bool Rollback::receive(int first, const std::vector<Command>& list) {
  if (first < 0 || first > heard_) return false;
  for (int n = std::max(heard_, first); n < first + int(list.size()); ++n) {
    if (n >= steps_ + kAhead * 2) break;          // nobody can be that far ahead of us
    const Command& c = list[size_t(n - first)];
    commands_[1 - me_][at(n)] = c;
    if (n < steps_ && wrong_ < 0 && !(used_[at(n)] == c)) wrong_ = n;
    ++heard_;
  }
  return true;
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
  if (step < 0 || step > heard_ || step > steps_ || step < steps_ - kKeep / 2) return false;
  World world = now_;
  if (!world.load(data)) return false;
  now_ = std::move(world);
  for (Check& c : checks_) if (c.step >= step) c = {};
  for (int s = step; s < steps_; ++s) play(s);
  wrong_ = -1;
  return true;
}
}
