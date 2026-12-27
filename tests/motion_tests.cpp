// Tests of how the bodies of the fighters go from one move to the next. No graphics card needed: every clip stands for a pose of its own,
// and what counts is how much of each one is in the picture from frame to frame.
#include "app/actor.h"
#include "app/animator.h"
#include "app/mathx.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
using namespace vor;
namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)
constexpr float kDt = 1 / 60.f;
constexpr int kSpine = 5;
enum Clips { Idle, Run, Swing, Summon, Roll, Reload, Reel, Count };
using Mix = std::map<int, float>;

Mix part(const Instance& in, bool upper) {          // the share of each clip in the legs, or in the upper body
  Mix m;
  for (const ClipLayer& l : in.layers) {
    if (l.mask >= 0 && !upper) continue;
    const float w = std::min(1.f, l.weight);
    for (auto& [clip, share] : m) share *= 1 - w;
    m[l.clip] += w;
  }
  return m;
}
float change(const Mix& a, const Mix& b) {
  float d = 0;
  for (int c = 0; c < Count; ++c) d += std::abs((a.count(c) ? a.at(c) : 0.f) - (b.count(c) ? b.at(c) : 0.f));
  return d / 2;
}
Move move(int clip, float length, float strike, bool upper, bool fit = false) {
  Move m;
  m.clips = {{clip, length}}, m.length = length, m.strike = strike, m.upper = upper, m.fit = fit;
  return m;
}
Kit kit() {
  Kit k;
  k.upperNode = kSpine, k.torso = {kSpine};
  Stance s;
  s.idle = {Idle, 2}, s.run[0] = {Run, .7f};
  k.stances = {s};
  k.stunned = move(Reel, 1, 0, false);
  return k;
}
struct Body {
  Kit k = kit();
  Actor a;
  std::vector<Actor::Cue> due;
  Mix legs, upper;
  Body() { a.reset(&k, 0); step({}); }
  float step(const Actor::Drive& d) {               // the largest change since the frame before
    a.update(d, 0, kDt, due);
    Instance i;
    a.pose(i);
    const Mix l = part(i, false), u = part(i, true);
    const float moved = std::max(change(legs, l), change(upper, u));
    legs = l, upper = u;
    return moved;
  }
};

void a_move_ends_in_the_upper_body_while_the_legs_run() {
  Body b;
  const Move summon = move(Summon, 1.2f, .4f, false);
  const Actor::Drive casting{{0, 3}, 0, true}, running{{0, 5}, 0, false};
  b.a.begin(summon, 0, 1, {}, true);
  for (int i = 0; i < 30; ++i) b.step(casting);
  CHECK(b.upper[Summon] > .95f && b.legs[Run] > .95f);         // no sliding on feet that stand still
  for (int i = 0; i < 12; ++i) b.step(running);
  CHECK(b.upper[Summon] > .95f && b.legs[Run] > .95f);         // the ability is over, its follow-through isn't
  for (int i = 0; i < 60; ++i) b.step(running);
  CHECK(b.upper[Run] > .99f && !b.a.busy());
}
void standing_still_it_has_the_whole_body() {
  Body b;
  const Move summon = move(Summon, 1.2f, .4f, false);
  b.a.begin(summon, 0, 1, {}, true);
  for (int i = 0; i < 30; ++i) b.step({{0, 0}, 0, true});
  CHECK(b.legs[Summon] > .95f && b.upper[Summon] > .95f);
}
void a_roll_keeps_its_legs() {
  Body b;
  const Move roll = move(Roll, .5f, 0, false, true);
  b.a.begin(roll, 0, 1, {}, true);
  for (int i = 0; i < 20; ++i) b.step({{0, 8}, 0, true});
  CHECK(b.legs[Roll] > .95f);
}
void nothing_jumps_however_fast_the_moves_follow() {
  const Move all[] = {move(Swing, .5f, .2f, true), move(Summon, 1.2f, .4f, false), move(Roll, .5f, 0, false, true), move(Reload, 1, 0, true)};
  std::mt19937 random(7);
  float worst = 0;
  for (int round = 0; round < 40; ++round) {
    Body b;
    Actor::Drive d;
    for (int i = 0; i < 240; ++i) {
      if (random() % 9 == 0) b.a.begin(all[random() % 4], 0, 1, {}, random() % 2);
      if (random() % 20 == 0) d.vel = random() % 2 ? glm::vec2(0, 5) : glm::vec2(0);
      if (random() % 15 == 0) d.casting = !d.casting;
      if (random() % 60 == 0) b.a.hold(b.k.stunned, true);
      if (random() % 60 == 0) b.a.cancel();
      worst = std::max(worst, b.step(d));
    }
  }
  std::printf("  the largest step is %.2f of a pose\n", double(worst));
  CHECK(worst < .5f);
}
void a_late_move_catches_up() {
  Body b;
  const Move swing = move(Swing, .5f, .2f, true);
  b.a.begin(swing, 0, 2, {}, true, .15f);              // twice as fast until the strike after 0.1 s, so 0.05 s beyond it by now
  Instance i;
  b.step({});
  b.a.pose(i);
  float at = -1;
  for (const ClipLayer& l : i.layers) if (l.clip == Swing) at = l.time;
  CHECK(std::abs(at - (.25f + kDt)) < 1e-3f);
}
void other_bodies_do_not_jump_either() {
  std::mt19937 random(3);
  Animator a;
  Mix before;
  float worst = 0;
  a.play(Idle, 0, 1, true);
  for (int i = 0, key = 1, since = 0; i < 4000; ++i) {
    if (++since > 4 && random() % 4 == 0) since = 0, a.play(int(random() % Count), key++, .5f, false, 0, .1f);
    a.advance(kDt, 1);
    Instance in;
    a.apply(in);
    Mix m;
    m[in.clipA] += 1;
    const auto over = [&](int clip, float w) { for (auto& [c, share] : m) share *= 1 - w; m[clip] += w; };
    if (in.clipOld >= 0) over(in.clipOld, in.old);
    if (in.clipB >= 0) over(in.clipB, in.blend);
    if (i) worst = std::max(worst, change(before, m));
    before = m;
  }
  std::printf("  the largest step is %.2f of a pose\n", double(worst));
  CHECK(worst < .5f);
}
// Everybody blinks a few times in half a minute, only for a moment, and two people hardly ever together.
void eyes_shut_only_for_a_moment() {
  constexpr float kLong = 600;
  int most = 0, together = 0;
  for (uint32_t who = 0; who < 8; ++who) {
    int blinks = 0, shut = 0;
    float before = 0, furthest = 0, held = 0, longest = 0;
    for (float t = 0; t < kLong; t += kDt) {
      const float k = blinking(t, who);
      CHECK(k >= 0 && k <= 1);
      if (k > 0 && before <= 0) ++blinks;
      held = k > 0 ? held + kDt : 0;
      longest = std::max(longest, held), furthest = std::max(furthest, k), shut += k > 0;
      together += k > 0 && blinking(t, who + 1) > 0;
      before = k;
    }
    CHECK(blinks > kLong / 5 && blinks < kLong / 2.5f);
    CHECK(furthest > .99f && longest < .25f);
    most = std::max(most, shut);
  }
  CHECK(together < most);
}
}
int main() {
  eyes_shut_only_for_a_moment();
  a_move_ends_in_the_upper_body_while_the_legs_run();
  standing_still_it_has_the_whole_body();
  a_roll_keeps_its_legs();
  nothing_jumps_however_fast_the_moves_follow();
  a_late_move_catches_up();
  other_bodies_do_not_jump_either();
  std::printf("7 tests, %d failures\n", failures);
  return failures ? 1 : 0;
}
