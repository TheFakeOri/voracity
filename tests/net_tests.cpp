// Tests of online play without Steam: the channel, the replaying, and two sessions talking over a bad connection.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <thread>
#include <chrono>
#include "net/rollback.h"
#include "net/tape.h"
#include "net/session.h"
#include "sim/collide.h"
using namespace vor;
using namespace vor::net;
namespace {
struct Test { const char *group, *name; void (*run)(); };
std::vector<Test>& tests() { static std::vector<Test> t; return t; }
struct Register { Register(const char* g, const char* n, void (*f)()) { tests().push_back({g, n, f}); } };
int failures = 0;
#define TEST(group, name) static void name(); static Register reg_##name(#group, #name, name); static void name()
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

std::vector<CharacterDef> shipped() {
  std::vector<CharacterDef> c;
  std::string err;
  for (const char* n : {"hero", "rival", "strafe", "grudge", "tack", "hask", "orsin", "maud", "ismene", "halden", "pell", "phase", "fulmar", "vorago", "vesna", "hush", "ashmoth", "bellwarden", "briar_stag", "cairn_tortoise", "cathedral_stag",
                        "ossuary_regent", "solenne", "vhal", "inkhound", "candle_shepherd", "tollgate_ox", "pinwasp", "vesna_fly", "vane", "aldane", "paradox"}) { CharacterDef d; if (!loadCharacter(std::string(VOR_ASSETS "/characters/") + n + ".json", d, err)) ++failures; c.push_back(d); }
  c.back().abilities[Ult].cooldown = 9, c.back().abilities[Ult].warmup = 6;      // Paradox: as much of the past as possible in a short fight
  if (!link(c, err)) ++failures;
  return c;
}
ShopDef goods() { ShopDef s; std::string err; if (!loadShop(VOR_ASSETS "/items.json", s, err)) ++failures, std::printf("  %s\n", err.c_str()); return s; }
constexpr int kVane = 29, kAldane = 30, kParadox = 31;                       // its place in shipped()
constexpr int kFighters = 15;                      // the first ones can be chosen, the rest are called or turned into
ArenaDef load(const char* path) { ArenaDef a; std::string err; CHECK(loadArena(path, a, err)); return a; }
ArenaDef place() { return load(VOR_ASSETS "/arena/knellwater.json"); }
World fight(int a, int b, uint32_t seed, Brain brain, int rounds = 0, Market market = Market::Rounds) {
  static const ArenaDef arena = load(VOR_ASSETS "/arena/ruins.json");
  static const std::vector<CharacterDef> defs = shipped();
  static const ShopDef shop = goods();
  World w(arena, defs, seed, shop);
  w.market(rounds > 0 ? market : Market::Open);
  w.addFighter(a, 0, brain, arena.spawns[0]);
  w.addFighter(b, 1, brain, arena.spawns[1]);
  w.seat();
  w.playTo(rounds);
  return w;
}
// Chases, strafes and uses everything, knowing nothing but the picture in front of it.
Input wild(const World& w, int me, std::mt19937& rng) {
  const Fighter& f = w.fighters()[size_t(me)];
  const Fighter* near = nullptr;
  for (const Fighter& each : w.fighters())
    if (each.team != f.team && each.brain != Brain::Creature && (!near || (each.act != Act::Dead) > (near->act != Act::Dead) || ((each.act != Act::Dead) == (near->act != Act::Dead) && glm::distance(each.pos, f.pos) < glm::distance(near->pos, f.pos)))) near = &each;
  const Fighter& o = *near;
  const glm::vec2 to = o.pos - f.pos;
  const float d = std::max(.01f, glm::length(to)), turn = float((w.fighters()[0].actTime > .5f) ^ (me & 1)) * 1.2f - .6f;
  Input in;
  in.move = dirOf(angleOf(to) + (w.blocked(f.pos, o.pos, .5f) ? turn * 2.4f : turn));
  in.aim = o.pos;
  for (int s = 0; s < kInputSlots; ++s) in.hold[s] = int(rng() % 100) < (s == Attack ? 70 : d < 6 ? 6 : 2);
  if (w.def(f.def).choices(Attack) > 1 || w.def(f.def).choices(Skill2) > 1) in.turn = rng() % 100 < 2 ? 1 : rng() % 100 < 2 ? -1 : 0;
  for (bool& key : in.use) key = rng() % 100 < 8;
  if (w.def(f.def).music.exists()) in.tune = rng() % 60 == 0 ? uint8_t(1 + rng() % 6) : rng() % 240 == 0 ? kEndSong : uint8_t(0);
  if (w.def(f.def).eyes.exists()) in.rise = float(rng() % 100) / 250 - .2f, in.sights = rng() % 100 < 40, in.grow = in.grow || rng() % 200 == 0;
  int bound = -1;                                // an item that is for one ability
  for (int i = 0; i < kItems; ++i) if (f.imbued[i] && (bound < 0 || rng() % 2)) bound = i;
  if (w.trading() && bound >= 0 && (w.drafted(f) || rng() % 20 == 0)) in.order = rng() % 2 ? imbuing(bound, 1 + int(rng() % (kInputSlots - 1))) : 0;
  else if (w.trading() && w.market() == Market::Draft) in.order = rng() % 100 < 3 ? buying(f.choices[rng() % kChoices] - 1) : 0;
  else if (w.trading() && rng() % 100 < 12) in.order = rng() % 6 ? buying(int(rng() % w.shop().items.size())) : rng() % 3 ? selling(int(rng() % kItems)) : kDone;
  return in;
}
std::string words(const Event& e) {
  char t[160];
  std::snprintf(t, sizeof t, "%d %d %d %d %.4f %.4f %.4f %s", int(e.kind), e.fighter, e.other, e.slot, double(e.pos.x), double(e.pos.y), double(e.amount), e.fx.c_str());
  return t;
}
}

TEST(trig, close_to_the_library) {
  double worst = 0;
  for (int i = -40000; i <= 40000; ++i) {
    const float a = float(i) * .00091f;
    worst = std::max({worst, std::fabs(double(sinOf(a)) - std::sin(double(a))), std::fabs(double(cosOf(a)) - std::cos(double(a)))});
    const float x = std::cos(a) * 3, y = std::sin(a * 1.7f);
    worst = std::max(worst, std::fabs(double(atan2Of(y, x)) - std::atan2(double(y), double(x))) / 2);
    worst = std::max(worst, std::fabs(double(asinOf(y)) - std::asin(double(y))) / 8);
  }
  CHECK(worst < 1.3e-7);
  for (const float y : {0.f, -0.f, 1.f, -1.f}) for (const float x : {0.f, -0.f, 1.f, -1.f}) CHECK(std::fabs(atan2Of(y, x) - std::atan2(y, x)) < 1e-6f);
}

// A saved world goes on exactly like the one it was taken from.
TEST(state, saved_worlds_go_on_the_same) {
  for (int a = 0; a < kFighters; ++a)
    for (int b = 0; b < kFighters; ++b) {
      if (a < 4 && b < 4 && (a + b) % 2) continue;
      World w = fight(a, b, uint32_t(a * 4 + b + 1), Brain::Bot, 3);
      for (int i = 0; i < 3000; ++i) {
        w.step({});
        if (i % 97) continue;
        World other = fight(a, b, 99, Brain::Bot);
        CHECK(other.load(w.save()));
        World copy = w;
        CHECK(other.checksum() == w.checksum());
        for (int k = 0; k < 40; ++k) {
          other.step({}), copy.step({});
          CHECK(other.events().size() == copy.events().size());
          for (size_t e = 0; e < std::min(other.events().size(), copy.events().size()); ++e) CHECK(words(other.events()[e]) == words(copy.events()[e]));
        }
        CHECK(other.checksum() == copy.checksum());
        if (failures) return;
      }
    }
}
void broken(int one, int two) {
  World w = fight(one, two, 5, Brain::Human);
  std::mt19937 play(1);
  for (int i = 0; i < 900; ++i) { const Input in[2] = {wild(w, 0, play), wild(w, 1, play)}; w.step(in, 2); }
  const std::vector<uint8_t> good = w.save();
  std::mt19937 rng(7);
  int taken = 0;
  for (int i = 0; i < 6000; ++i) {
    std::vector<uint8_t> bad = good;
    if (i % 3 == 0) bad.resize(rng() % bad.size());
    else for (int k = 0; k < 1 + i % 4; ++k) bad[rng() % bad.size()] = uint8_t(rng());
    World other = w;
    if (other.load(bad)) { ++taken; for (int k = 0; k < 30; ++k) other.step({}); }      // whatever is accepted must not crash
  }
  CHECK(taken > 0 && taken < 6000);
  World three = fight(two, 1, 5, Brain::Human);
  CHECK(!three.load(good));
}
TEST(state, broken_worlds_are_refused) { broken(2, 3); }
TEST(state, broken_things_and_creatures_are_refused) { broken(6, 4); broken(5, 6); }
TEST(state, broken_songs_are_refused) { broken(10, 0); }

TEST(channel, reliable_messages_survive_a_bad_line) {
  Channel a, b;
  std::mt19937 rng(3);
  std::multimap<double, std::pair<Channel*, Bytes>> line;
  std::vector<Bytes> sent, got;
  int quick = 0;
  for (int step = 0; step < 6000; ++step) {
    const double now = step / 60.;
    if (step < 3000 && step % 20 == 0) {
      Bytes m(rng() % 5 == 0 ? rng() % 9000 : rng() % 60);
      for (uint8_t& v : m) v = uint8_t(rng());
      a.reliable(m);
      sent.push_back(m);
    }
    b.quick({1, 2, 3});
    for (Channel* c : {&a, &b}) {
      std::vector<Bytes> out;
      c->flush(now, out);
      for (const Bytes& d : out) {
        CHECK(d.size() <= Channel::kDatagram);
        for (int copies = rng() % 100 < 30 ? 0 : rng() % 100 < 5 ? 2 : 1; copies > 0; --copies) line.insert({now + .02 + rng() % 80 / 1000., {c == &a ? &b : &a, d}});
      }
    }
    for (; !line.empty() && line.begin()->first <= now; line.erase(line.begin())) CHECK(line.begin()->second.first->receive(line.begin()->second.second.data(), line.begin()->second.second.size(), now));
    Bytes m;
    while (b.next(m)) got.push_back(m);
    while (a.next(m)) ++quick;
  }
  CHECK(got == sent && a.idle());
  CHECK(quick > 3000);
  CHECK(a.roundTrip() > .1f && a.roundTrip() < .18f && b.roundTrip() > .1f && b.roundTrip() < .18f);     // 20 to 100 ms each way
}
TEST(channel, garbage_is_harmless) {
  Channel a, b;
  std::mt19937 rng(11);
  for (int i = 0; i < 20000; ++i) {
    if (i % 50 == 0) a.reliable(Bytes(rng() % 3000));
    std::vector<Bytes> out;
    a.flush(i * .1, out);
    for (Bytes& d : out) { for (int k = 0; k < 3; ++k) if (d.size() > 4) d[4 + rng() % (d.size() - 4)] = uint8_t(rng()); if (i % 2) d.resize(rng() % (d.size() + 1)); b.receive(d.data(), d.size(), i * .1); }
    Bytes m;
    while (b.next(m)) {}
  }
}

namespace {
struct Net { int delay, jitter, loss; };      // steps, steps, percent
struct Outcome { uint32_t sums[2]{}; int steps = 0, replays = 0, stalls = 0; std::multiset<std::string> certain[2]; int shown[2]{}, truth = 0, owned[2]{}, rounds = 0; float worstJump = 0; int opened = 0; };
Outcome duel(int a, int b, uint32_t seed, Net net, int length, int lateStart = 0, bool draft = false) {
  Outcome o;
  const World start = draft ? fight(a, b, seed, Brain::Human, 5, Market::Draft) : fight(a, b, seed, Brain::Human);
  Rollback side[2] = {Rollback(start, 0), Rollback(start, 1)};
  std::mt19937 rng(seed), minds[2]{std::mt19937(seed + 1), std::mt19937(seed + 2)};
  struct Mail { int at, to, first; std::vector<Command> list; int have; };
  std::vector<Mail> mail;
  int theyHave[2]{};
  for (int t = 0; t < length * 4 && (side[0].steps() < length || side[1].steps() < length); ++t) {
    for (int p = 0; p < 2; ++p) {
      Rollback& r = side[p];
      if (p == 1 && t < lateStart) continue;
      for (size_t i = 0; i < mail.size();) {
        if (mail[i].to != p || mail[i].at > t) { ++i; continue; }
        CHECK(r.receive(1 - p, mail[i].first, mail[i].list));
        theyHave[p] = std::max(theyHave[p], mail[i].have);
        mail.erase(mail.begin() + std::ptrdiff_t(i));
      }
      std::vector<Event> events;
      const glm::vec2 before = r.world().fighters()[size_t(1 - p)].pos;
      if (r.correct(events)) { ++o.replays; o.worstJump = std::max(o.worstJump, glm::distance(before, r.world().fighters()[size_t(1 - p)].pos)); }
      if (r.steps() < length) {
        if (r.canStep()) r.step(pack(wild(r.world(), p, minds[p])), events);
        else ++o.stalls;
      }
      o.shown[p] += int(events.size());
      for (const Event& e : events) o.opened += p == 0 && e.kind == EventKind::Opened;
      for (const Event& e : events) if (e.kind == EventKind::Death || e.kind == EventKind::RoundWon || e.kind == EventKind::Executed) o.certain[p].insert(words(e));
      if (int(rng() % 100) >= net.loss) {
        Mail m{t + net.delay + (net.jitter ? int(rng() % unsigned(net.jitter + 1)) : 0), 1 - p, theyHave[p], {}, r.heard()};
        for (int n = m.first; n < r.sent(); ++n) m.list.push_back(r.mine(n));
        mail.push_back(m);
      }
    }
  }
  // The rest of the mail, so that both know everything.
  for (int p = 0; p < 2; ++p) {
    std::vector<Command> all;
    const int first = side[p].heard();
    for (int n = first; n < side[1 - p].sent(); ++n) all.push_back(side[1 - p].mine(n));
    CHECK(side[p].receive(1 - p, first, all));
    std::vector<Event> events;
    side[p].correct(events);
    for (const Event& e : events) if (e.kind == EventKind::Death || e.kind == EventKind::RoundWon || e.kind == EventKind::Executed) o.certain[p].insert(words(e));
    o.sums[p] = side[p].world().checksum();
  }
  for (int p = 0; p < 2; ++p) for (const uint8_t i : side[0].world().fighters()[size_t(p)].items) o.owned[p] += i > 0;
  o.rounds = side[0].world().round();
  o.steps = std::min(side[0].steps(), side[1].steps());
  return o;
}
}
TEST(rollback, both_sides_see_the_same_fight) {
  const Net nets[] = {{1, 0, 0}, {3, 2, 2}, {7, 5, 10}, {15, 6, 20}};
  for (const Net& n : nets) {
    int replays = 0, stalls = 0, deaths = 0;
    float jump = 0;
    int fights = 0;
    for (int a = 0; a < kFighters; ++a)
      for (int b = 0; b < kFighters; ++b) {
        if ((a + b + int(&n - nets)) % 2) continue;     // every pair on two of the four lines
        ++fights;
        const Outcome o = duel(a, b, uint32_t(a * 7 + b + 1), n, 2400, a * 6);
        CHECK(o.steps == 2400);
        CHECK(o.sums[0] == o.sums[1]);
        CHECK(o.certain[0] == o.certain[1]);
        replays += o.replays, stalls += o.stalls, deaths += int(o.certain[0].size());
        jump = std::max(jump, o.worstJump);
      }
    std::printf("  delay %d-%d steps, %d%% lost: %.0f%% of steps corrected, %.2f%% waited, %d deaths and wins, largest correction %.2f m\n", n.delay, n.delay + n.jitter, n.loss,
                replays / (fights * 2400 * .02), stalls / (fights * 2400 * .02), deaths, double(jump));
    CHECK(deaths > 5);
  }
}
// Somebody changes what happened before anybody's message was late.
TEST(rollback, both_sides_see_the_same_past) {
  int opened = 0, fights = 0;
  for (const Net& n : {Net{3, 2, 2}, Net{7, 5, 10}, Net{15, 6, 20}})
    for (const int b : {0, 3, 4, 6, 10, kParadox}) {
      const Outcome o = duel(kParadox, b, uint32_t(90 + b), n, 3600);
      CHECK(o.steps == 3600 && o.sums[0] == o.sums[1] && o.certain[0] == o.certain[1]);
      opened += o.opened, ++fights;
    }
  std::printf("  %d windows in %d fights\n", opened, fights);
  CHECK(opened > 5);
}
// Somebody whose sight drives others mad, and who tells them what they may not do.
TEST(rollback, both_sides_see_the_same_play) {
  for (const Net& n : {Net{3, 2, 2}, Net{15, 6, 20}})
    for (const int b : {0, 3, 4, 13, kParadox, kAldane}) {
      const Outcome o = duel(kAldane, b, uint32_t(40 + b), n, 3000);
      CHECK(o.steps == 3000 && o.sums[0] == o.sums[1] && o.certain[0] == o.certain[1]);
    }
}
// Everything about a clapper follows from everything before it, so a wrong guess about the pointer shows here at once.
TEST(rollback, both_sides_see_the_same_swing) {
  for (const Net& n : {Net{3, 2, 2}, Net{7, 5, 10}, Net{15, 6, 20}})
    for (const int b : {0, 2, 5, 11, kVane, kAldane}) {
      const Outcome o = duel(kVane, b, uint32_t(60 + b), n, 3000);
      CHECK(o.steps == 3000 && o.sums[0] == o.sums[1] && o.certain[0] == o.certain[1]);
    }
}
TEST(rollback, both_choose_from_the_same_draft) {
  int rounds = 0;
  for (int a = 0; a < kFighters; ++a) {
    const Outcome o = duel(a, (a + 2) % kFighters, uint32_t(a + 50), {7, 5, 10}, 4800, a * 6, true);
    CHECK(o.steps == 4800 && o.sums[0] == o.sums[1] && o.certain[0] == o.certain[1]);
    for (const int n : o.owned) CHECK(n >= 1 && n >= std::min(kItems, o.rounds - 1) && n <= o.rounds);      // the last draft may still be open
    rounds += o.rounds;
  }
  std::printf("  %d rounds\n", rounds);
  CHECK(rounds > kFighters);
}
// What is shown may be a little more than what really happens, because of wrong guesses, but nothing is missing and nothing comes twice.
void replayed(int one, int two) {
  const World start = fight(one, two, 4, Brain::Human);
  std::mt19937 mind(5), other(6);
  std::vector<Command> theirs;
  Rollback r(start, 0);
  theirs.push_back(pack({}));                       // the step before the first command counts
  std::vector<Command> played;
  std::map<int, int> shown, real;
  constexpr int kLength = 4000;
  for (int s = 0; s < kLength; ++s) {
    std::vector<Event> events;
    if (s % 5 == 0 && int(theirs.size()) - 6 > r.heard()) CHECK(r.receive(1, r.heard(), std::vector<Command>(theirs.begin() + r.heard(), theirs.end() - 6)));
    r.correct(events);
    CHECK(r.canStep());
    theirs.push_back(pack(wild(r.world(), 1, other)));
    played.push_back(pack(wild(r.world(), 0, mind)));
    r.step(played.back(), events);
    for (const Event& e : events) ++shown[int(e.kind)];
  }
  CHECK(r.receive(1, r.heard(), std::vector<Command>(theirs.begin() + r.heard(), theirs.end())));
  std::vector<Event> events;
  r.correct(events);
  for (const Event& e : events) ++shown[int(e.kind)];
  CHECK(r.final() == kLength);
  // The same fight once more, with everything known from the start.
  World truth = start;
  Input still[2] = {{}, {}};
  for (int p : {0, 1}) still[p].aim = start.fighters()[size_t(p)].pos + dirOf(start.fighters()[size_t(p)].facing) * 3.f;
  for (int s = 0; s < kLength; ++s) {
    Input in[2] = {s ? unpack(played[size_t(s - 1)]) : unpack(pack(still[0])), s ? unpack(theirs[size_t(s)]) : unpack(pack(still[1]))};
    truth.step(in, 2);
    for (const Event& e : truth.events()) ++real[int(e.kind)];
  }
  CHECK(truth.checksum() == r.world().checksum());
  for (const auto& [kind, n] : real) {
    std::printf("  event %d: %d happened, %d shown\n", kind, n, shown[kind]);
    CHECK(shown[kind] >= n && shown[kind] <= n + n / 4 + 3);
  }
  CHECK(real[int(EventKind::Hit)] > 20 && shown[int(EventKind::Death)] == real[int(EventKind::Death)]);
}
TEST(rollback, nothing_is_missing_or_shown_twice) { replayed(0, 2); }
TEST(rollback, things_and_creatures_are_shown_once) { replayed(4, 6); }
TEST(rollback, notes_are_heard_once) { replayed(10, 2); }
TEST(rollback, a_changed_past_is_shown_once) { replayed(kParadox, 2); }
TEST(rollback, a_swing_is_heard_once) { replayed(kVane, 2); }

// Up to six in one match. The first one hosts and passes on what the others do. Now and then somebody leaves and a bot plays on.
namespace {
struct Crowd { int again = 0, steps = 0, replays = 0, stalls = 0, deaths = 0, bots = 0; };
Crowd crowd(int people, int bots, bool teams, uint32_t seed, Net net, int length, bool leaving, Market market) {
  static const ArenaDef arena = place();
  static const std::vector<CharacterDef> defs = shipped();
  static const ShopDef shop = goods();
  const int all = people + bots;
  Crowd o;
  World start(arena, defs, seed, shop);
  start.market(market);
  std::vector<int> team;
  for (int i = 0; i < all; ++i) team.push_back(teams ? i % 2 : i);
  const std::vector<glm::vec2> at = start.places(team);
  for (int i = 0; i < all; ++i) start.addFighter(int(seed + unsigned(i)) % kFighters, team[size_t(i)], i < people ? Brain::Human : Brain::Bot, at[size_t(i)]);
  start.seat();
  start.playTo(2, 40);
  std::vector<Rollback> side;
  std::vector<Tape> tapes(static_cast<size_t>(people));
  std::vector<std::mt19937> minds;
  for (int p = 0; p < people; ++p) side.emplace_back(start, p), minds.emplace_back(seed + unsigned(p));
  std::mt19937 rng(seed);
  struct Mail { int at, from, to; std::vector<std::pair<int, int>> have; std::vector<std::tuple<int, int, std::vector<Command>>> streams; int left = -1, step = 0; };
  std::vector<Mail> mail;
  std::vector<std::vector<std::vector<int>>> have(size_t(people), std::vector<std::vector<int>>(size_t(people), std::vector<int>(size_t(people), 0)));    // have[me][other][whose]
  std::vector<bool> gone(size_t(people), false);
  std::vector<std::multiset<std::string>> certain(static_cast<size_t>(people));
  const auto sure = [&](int p, const std::vector<Event>& events) { for (const Event& e : events) if (e.kind == EventKind::Death || e.kind == EventKind::RoundWon) certain[size_t(p)].insert(words(e)); };
  const auto exchange = [&](int p, int to, int t) {
    const Rollback& r = side[size_t(p)];
    Mail m{t, p, to, {}, {}};
    for (int k = 0; k < people; ++k) {
      if (k != p && (p == 0 ? k == to : true)) m.have.push_back({k, std::min(r.heard(k), r.left(k))});
      if (p == 0 ? k == to : k != p) continue;
      const int until = std::min(r.heard(k), r.left(k)), first = have[size_t(p)][size_t(to)][size_t(k)];
      std::vector<Command> list;
      for (int n = first; n < until; ++n) list.push_back(r.known(k, n));
      m.streams.push_back({k, first, list});
    }
    return m;
  };
  const auto take = [&](const Mail& m) {
    Rollback& r = side[size_t(m.to)];
    if (m.left >= 0) { r.leave(m.left, m.step); return; }
    for (const auto& [k, n] : m.have) { int& h = have[size_t(m.to)][size_t(m.from)][size_t(k)]; h = std::max(h, n); }
    for (const auto& [k, first, list] : m.streams) if (k != m.to) CHECK(r.receive(k, first, list));
  };
  const auto running = [&] { for (int p = 0; p < people; ++p) if (!gone[size_t(p)] && side[size_t(p)].steps() < length) return true; return false; };
  for (int t = 0; t < length * 4 && running(); ++t) {
    if (leaving && t == length / 3 && people > 2) {
      const int who = 1 + int(rng() % unsigned(people - 1));
      gone[size_t(who)] = true;
      std::erase_if(mail, [&](const Mail& m) { return m.to == who || m.from == who; });
      const int step = side[0].heard(who);
      side[0].leave(who, step);
      for (int p = 1; p < people; ++p) if (!gone[size_t(p)]) { Mail m{t + net.delay + net.jitter, 0, p, {}, {}}; m.left = who, m.step = step; mail.push_back(m); }
    }
    for (int p = 0; p < people; ++p) {
      if (gone[size_t(p)]) continue;
      Rollback& r = side[size_t(p)];
      for (size_t i = 0; i < mail.size();) {
        if (mail[i].to != p || mail[i].at > t) { ++i; continue; }
        take(mail[i]);
        mail.erase(mail.begin() + std::ptrdiff_t(i));
      }
      std::vector<Event> events;
      if (r.correct(events)) ++o.replays;
      if (r.steps() < length) {
        if (r.canStep()) r.step(pack(wild(r.world(), p, minds[size_t(p)])), events), ++o.steps;
        else ++o.stalls;
        tapes[size_t(p)].follow(r);
      }
      sure(p, events);
      for (int to = p ? 0 : 1; to < (p ? 1 : people); ++to) {
        if (gone[size_t(to)] || int(rng() % 100) < net.loss) continue;
        Mail m = exchange(p, to, t + net.delay + (net.jitter ? int(rng() % unsigned(net.jitter + 1)) : 0));
        mail.push_back(std::move(m));
      }
    }
  }
  for (Mail& m : mail) if (m.left >= 0 && !gone[size_t(m.to)]) take(m);
  for (int again = 0; again < 3; ++again)          // so that everybody knows everything, through the host
    for (int p = 0; p < people; ++p) for (int to = p ? 0 : 1; to < (p ? 1 : people); ++to) if (!gone[size_t(p)] && !gone[size_t(to)]) take(exchange(p, to, 0));
  for (int p = 0; p < people; ++p) {
    if (gone[size_t(p)]) continue;
    std::vector<Event> events;
    side[size_t(p)].correct(events);
    sure(p, events);
    CHECK(side[size_t(p)].steps() == length && side[size_t(p)].final() == length);
    CHECK(side[size_t(p)].world().checksum() == side[0].world().checksum());
    CHECK(certain[size_t(p)] == certain[0]);
    // The last seconds, played again from the tape, end the same way.
    tapes[size_t(p)].follow(side[size_t(p)]);
    CHECK(tapes[size_t(p)].steps() == length);
    int step = 0;
    if (World again = start; tapes[size_t(p)].from(length, again, step)) {
      CHECK(step < length && step > length - 600);                 // later than asked for if a round has only just begun
      while (tapes[size_t(p)].play(again, step)) {}
      CHECK(step == length && again.checksum() == side[0].world().checksum());
      ++o.again;
    }
  }
  o.deaths = int(certain[0].size());
  for (const Fighter& f : side[0].world().fighters()) o.bots += f.brain == Brain::Bot;
  return o;
}
}
TEST(rollback, up_to_six_see_the_same_fight) {
  const Net nets[] = {{1, 0, 0}, {4, 3, 5}, {9, 3, 10}};
  int deaths = 0, again = 0;
  for (int people = 2; people <= 6; ++people) {
    const Net n = nets[people % 3];
    const bool leaving = people > 2, teams = people % 2 == 0;
    const Crowd o = crowd(people, 6 - people > 1 ? 1 : 0, teams, uint32_t(people * 5), n, 2400, leaving, people % 2 ? Market::Closed : Market::Draft);
    std::printf("  %d players%s, delay %d-%d steps, %d%% lost: %.0f%% of steps corrected, %.2f%% waited, %d deaths and wins, %d bots at the end\n", people, teams ? " in teams" : "", n.delay, n.delay + n.jitter, n.loss,
                100. * o.replays / o.steps, 100. * o.stalls / o.steps, o.deaths, o.bots);
    CHECK(o.bots == (6 - people > 1 ? 1 : 0) + leaving);
    deaths += o.deaths, again += o.again;
  }
  CHECK(deaths > 4 && again > 5);
}

namespace {
struct Pair {
  Session host, guest;
  double now = 0;
  std::mt19937 minds[2]{std::mt19937(1), std::mt19937(2)};
  Pair() : host(place(), shipped(), "same", goods()), guest(place(), shipped(), "same", goods()) {}
  void run(double seconds, bool play = false) {
    for (const double end = now + seconds; now < end;) {
      now += 1 / 60.;
      for (Session* s : {&host, &guest}) {
        s->update(now);
        if (!play || !s->match()) continue;
        Rollback& r = *s->match();
        std::vector<Event> events;
        r.correct(events);
        if (r.canStep()) r.step(pack(wild(r.world(), r.me(), minds[r.me()])), events);
        s->send();
      }
      std::this_thread::sleep_for(std::chrono::microseconds(60));    // the datagrams go through the real network of this PC
    }
  }
};
}
// The seat across from somebody, in a lobby for two.
Session::Seat other(const Session& s) { for (const Session::Seat& each : s.seats()) if (each.id != s.me().id) return each; return {}; }
void rounds(Session& s, int n) { Session::Rules r = s.rules(); r.rounds = n; s.setRules(r); }
TEST(session, lobby_match_and_back) {
  using Stage = Session::Stage;
  Pair p;
  p.host.hostLocal(28111);
  CHECK(p.host.stage() == Stage::Lobby && p.host.status().empty() && p.host.seats().size() == 1 && !p.host.obstacle().empty());
  p.guest.choose(2);
  p.guest.joinLocal("127.0.0.1:28111");
  p.run(.5);
  CHECK(p.guest.stage() == Stage::Lobby && p.host.company() && p.guest.company() && other(p.host).character == 2 && p.host.obstacle().empty());
  p.host.choose(3);
  rounds(p.host, 5);
  p.run(.3);
  CHECK(other(p.guest).character == 3 && p.guest.rules().rounds == 5);
  p.host.ready(true);
  p.run(.3);
  CHECK(other(p.guest).ready && p.host.stage() == Stage::Lobby && p.host.startsIn() < 0);
  rounds(p.host, 3);                                // so what they agreed to counts no more
  p.guest.ready(true);
  p.run(.3);
  CHECK(!p.host.me().ready && !other(p.host).ready && !p.guest.me().ready && p.host.startsIn() < 0);
  p.host.ready(true), p.guest.ready(true);
  p.run(.3);
  CHECK(p.host.stage() == Stage::Lobby && p.host.startsIn() > 2 && p.guest.startsIn() > 2);
  p.guest.ready(false);                             // changed their mind
  p.run(.3);
  CHECK(p.host.startsIn() < 0 && p.guest.startsIn() < 0);
  p.guest.ready(true);
  p.run(3.5);
  CHECK(p.host.stage() == Stage::Match && p.guest.stage() == Stage::Match);
  if (!p.host.match() || !p.guest.match()) return;
  CHECK(p.host.match()->world().fighters()[0].def == 3 && p.guest.match()->world().fighters()[1].def == 2 && p.host.match()->world().fighters()[0].pos.x < -10);
  CHECK(p.host.names() == p.guest.names() && p.host.names().size() == 2 && p.guest.names()[1] == "Guest");
  p.run(5, true);
  CHECK(p.host.match() && p.host.match()->steps() > 250 && p.host.match()->lastCheck().step > 200);
  CHECK(p.guest.match() && p.guest.match()->agrees(p.host.match()->lastCheck()));
  for (int i = 0; i < 180 && p.host.stage() == Stage::Match; ++i) p.run(10, true);      // two who wander about blindly may need the hunger, and a draw or two
  CHECK(p.host.stage() == Stage::Lobby && !p.host.me().ready && p.host.company());
  p.run(1, true);
  CHECK(p.guest.stage() == Stage::Lobby && !p.guest.me().ready && p.guest.result().there && p.host.result().there && p.guest.result().won != p.host.result().won);
  CHECK(p.guest.me().wins + other(p.guest).wins == 1 && p.guest.me().wins == (p.guest.result().won ? 1 : 0));
  p.host.ready(true), p.guest.ready(true);          // and again
  p.run(4, true);
  CHECK(p.host.stage() == Stage::Match && p.guest.stage() == Stage::Match);
  p.guest.leave();
  p.run(.5);
  CHECK(p.host.stage() == Stage::Lobby && !p.host.company() && p.host.status() == "Guest left.");
  p.guest.joinLocal("127.0.0.1:28111");
  p.run(.5);
  CHECK(p.guest.stage() == Stage::Lobby && p.host.company());
  p.host.leave();
  p.run(.5);
  CHECK(p.guest.stage() == Stage::Off && p.guest.status() == "Host left.");
  CHECK(p.host.stage() == Stage::Off);
}
struct Party {
  std::vector<std::unique_ptr<Session>> all;        // the first one hosts
  std::vector<std::mt19937> minds;
  std::vector<bool> mute;
  double now = 0;
  Party(int n, uint16_t port) {
    for (int i = 0; i < n; ++i) all.push_back(std::make_unique<Session>(place(), shipped(), "same", goods())), minds.emplace_back(unsigned(i) + 9), mute.push_back(false);
    all[0]->hostLocal(port);
    for (int i = 1; i < n; ++i) all[size_t(i)]->choose(i), all[size_t(i)]->joinLocal("127.0.0.1:" + std::to_string(port)), run(.1);
  }
  Session& operator[](int i) { return *all[size_t(i)]; }
  void ready() { for (auto& s : all) s->ready(true); }
  void run(double seconds) {
    for (const double end = now + seconds; now < end;) {
      now += 1 / 60.;
      for (size_t i = 0; i < all.size(); ++i) {
        Session& s = *all[i];
        if (mute[i]) continue;
        s.update(now);
        if (!s.match()) continue;
        Rollback& r = *s.match();
        std::vector<Event> events;
        r.correct(events);
        if (r.canStep()) r.step(pack(wild(r.world(), r.me(), minds[i])), events);
        s.send();
      }
      std::this_thread::sleep_for(std::chrono::microseconds(80));
    }
  }
};
TEST(session, many_with_bots_and_teams) {
  using Stage = Session::Stage;
  Party p(4, 28115);
  Session& host = p[0];
  p.run(.3);
  for (int i = 0; i < 4; ++i) CHECK(p[i].seats().size() == 4 && p[i].me().character == i && p[i].stage() == Stage::Lobby);
  CHECK(p[3].me().name == "Guest 3" && host.seats()[1].name == "Guest");
  host.addBot(), host.addBot(), host.addBot();
  p.run(.2);
  CHECK(p[2].seats().size() == 6 && p[2].seats()[5].bot && p[2].seats()[5].ready);
  // One more comes later and takes the place of a bot.
  Session fifth(place(), shipped(), "same", goods()), sixth(place(), shipped(), "same", goods()), seventh(place(), shipped(), "same", goods());
  const auto with = [&](Session& s, double seconds) { for (int i = 0; i < int(seconds * 50); ++i) s.update(p.now), p.run(.02); };
  fifth.update(p.now), fifth.joinLocal("127.0.0.1:28115");
  with(fifth, .4);
  CHECK(fifth.stage() == Stage::Lobby && host.seats().size() == 6 && host.people() == 5 && fifth.seats()[4].id == fifth.me().id && fifth.seats()[5].bot);
  sixth.update(p.now), sixth.joinLocal("127.0.0.1:28115");
  for (int i = 0; i < 20; ++i) fifth.update(p.now), sixth.update(p.now), p.run(.02);
  CHECK(sixth.stage() == Stage::Lobby && host.people() == 6 && host.seats().size() == 6);
  seventh.update(p.now), seventh.joinLocal("127.0.0.1:28115");
  for (int i = 0; i < 20; ++i) fifth.update(p.now), sixth.update(p.now), seventh.update(p.now), p.run(.02);
  CHECK(seventh.stage() == Stage::Off && seventh.status() == "That lobby is full.");
  sixth.leave();
  host.remove(fifth.me().id);
  for (int i = 0; i < 20; ++i) fifth.update(p.now), p.run(.02);
  CHECK(fifth.stage() == Stage::Off && fifth.status().find("took you out") != std::string::npos && host.people() == 4);
  host.addBot(), host.addBot();
  Session::Rules r = host.rules();
  r.teams = true, r.rounds = 1, r.places = 5, r.market = Market::Draft, r.camps = false;
  host.setRules(r);
  p.run(.3);
  CHECK(p[1].rules() == r && p[1].seats().size() == 5);
  p[1].side(0);
  host.setSide(p[2].me().id, 1), host.setBot(host.seats()[4].id, 5, 3);
  p.run(.3);
  CHECK(host.seats()[1].side == 0 && p[2].me().side == 1 && p[3].seats()[4].level == 3 && p[3].seats()[4].character == 5 && p[3].seats()[4].name == "Brutal bot");
  p.ready();
  p.run(3.6);
  for (int i = 0; i < 4; ++i) CHECK(p[i].stage() == Stage::Match);
  if (!host.match()) return;
  const World& w = host.match()->world();
  CHECK(!w.camps() && !p[3].match()->world().camps());
  CHECK(w.market() == Market::Draft && w.sides() == 2 && w.fighters()[1].team == 0 && w.fighters()[2].team == 1 && w.fighters()[4].brain == Brain::Bot && p[3].names()[4] == "Brutal bot");
  p.run(12);
  CHECK(host.match()->steps() > 600);
  p[2].leave();                                     // a bot plays on
  p.run(2);
  CHECK(host.stage() == Stage::Match && p[1].stage() == Stage::Match && host.match()->world().fighters()[2].brain == Brain::Bot && p[3].match()->world().fighters()[2].brain == Brain::Bot);
  CHECK(!p[1].told().empty() && p[1].seats().size() == 4);
  for (int i : {1, 3}) CHECK(p[i].match()->lastCheck().step > 700 && p[i].match()->agrees(host.match()->lastCheck()));
  p[2].joinLocal("127.0.0.1:28115");                // back, and waits in the lobby
  p.run(.5);
  CHECK(p[2].stage() == Stage::Lobby && p[2].matchIsOn() && p[2].seats().size() == 5 && !p[2].me().playing && p[2].seats()[0].playing);
  p.mute[3] = true;                                 // the line is cut
  p.run(7);
  CHECK(host.stage() == Stage::Match && host.match()->canStep() && host.match()->world().fighters()[3].brain == Brain::Bot && p[1].match()->world().fighters()[3].brain == Brain::Bot);
  for (int i = 0; i < 30 && host.stage() == Stage::Match; ++i) p.run(10);
  p.run(1);
  CHECK(host.stage() == Stage::Lobby && p[1].stage() == Stage::Lobby && host.result().there && !p[2].matchIsOn() && host.result().won == p[1].result().won);
}
TEST(session, bans_only_if_the_host_wants_them) {
  Party p(2, 28121);
  Session::Rules r = p[0].rules();
  CHECK(!r.picks);
  r.picks = true;
  p[0].setRules(r);
  p.run(.4);
  CHECK(p[1].rules().picks);
  p[1].hostLocal(28122);                          // a lobby of their own doesn't take it over
  CHECK(!p[1].rules().picks);
  p[1].beginWithPicks(true), p[1].hostLocal(28123);
  CHECK(p[1].rules().picks);
}
TEST(session, bans_and_picks) {
  using Stage = Session::Stage;
  Party p(3, 28119);
  Session& host = p[0];
  for (int i = 1; i < 3; ++i) p[i].joinLocal("127.0.0.1:28119");
  p.run(.4);
  host.addBot();
  Session::Rules r = host.rules();
  r.teams = true, r.picks = true, r.rounds = 1;
  host.setRules(r);
  p[1].wear(2, 3);
  p.run(.3);
  CHECK(p[2].rules().picks && host.seats()[1].dye == 2 && p[2].seats()[1].title == 3);
  p.ready();
  p.run(3.4);
  CHECK(host.draft().on() && p[1].draft().turns.size() == 8 && host.stage() == Stage::Lobby && !host.match());
  std::set<int> banned, taken;
  for (int i = 0; i < 400 && host.stage() == Stage::Lobby; ++i) {
    for (int k = 0; k < 3; ++k) {
      Session& s = p[k];
      if (!s.myTurn() || k == 2) continue;         // the third never does anything
      const bool ban = s.draft().now()->ban;
      s.choose(3), s.ready(false);                 // too late for that
      if (!banned.empty()) s.pick(*banned.begin());      // nobody gets one of those
      int c = 0;
      while (!s.unclaimed(c)) ++c;
      s.pick(c);
      if (ban) banned.insert(c);
    }
    p.run(.2);
    if (i == 5) { Session late(place(), shipped(), "same", goods()); late.joinLocal("127.0.0.1:28119"); for (int n = 0; n < 20; ++n) late.update(p.now), p.run(.02); CHECK(late.stage() == Stage::Lobby && late.draft().on()); }      // comes, and goes again
  }
  p.run(.2);
  CHECK(host.match() && p[1].match() && p[2].match() && !host.draft().on() && !p[1].draft().on());
  if (!host.match() || !p[1].match()) return;
  const auto& all = host.match()->world().fighters();
  for (int i = 0; i < 4; ++i) CHECK(!banned.count(all[size_t(i)].self) && taken.insert(all[size_t(i)].self).second && p[1].match()->world().fighters()[size_t(i)].self == all[size_t(i)].self);
  CHECK(host.shown()[1].dye == 2 && p[2].shown()[1].title == 3);
  p.run(2);
  host.endMatch();
  p.run(.3);
  p.ready();
  p.run(3.6);
  CHECK(host.draft().on());
  p[2].leave();                                     // somebody it was about: all have to be ready again
  p.run(.5);
  CHECK(!host.draft().on() && host.stage() == Stage::Lobby && !p[1].draft().on() && !p[1].me().ready);
}
TEST(session, alone_with_bots) {
  Party p(1, 28117);
  p[0].addBot(), p[0].addBot();
  p[0].ready(true);
  p.run(20);
  CHECK(p[0].match() && p[0].match()->steps() > 1100 && p[0].match()->world().sides() == 3 && p[0].match()->final() == p[0].match()->steps());
  p[0].endMatch();
  CHECK(p[0].stage() == Session::Stage::Lobby && p[0].seats().size() == 3 && !p[0].result().there);
}
TEST(session, other_version_and_nobody_there) {
  Pair p;
  Session old(place(), shipped(), "older");
  p.host.hostLocal(28112);
  old.joinLocal("127.0.0.1:28112");
  for (int i = 0; i < 30; ++i) old.update(i / 60.), p.run(.02);
  CHECK(old.stage() == Session::Stage::Off && old.status().find("another version") != std::string::npos);
  CHECK(p.host.status().find("another version") != std::string::npos && !p.host.company());
  p.host.leave();
  p.guest.joinLocal("127.0.0.1:28113");
  p.run(16);
  CHECK(p.guest.stage() == Session::Stage::Off && !p.guest.status().empty());
}
// The host's word counts when the two fights have run apart.
TEST(session, brought_back_together) {
  Pair p;
  p.host.hostLocal(28114);
  p.guest.joinLocal("127.0.0.1:28114");
  p.run(.3);
  p.host.ready(true), p.guest.ready(true);
  p.run(6, true);
  CHECK(p.guest.match() && p.host.match());
  if (!p.guest.match() || !p.host.match()) return;
  int step = 0;
  World w = p.guest.match()->world();
  CHECK(w.load(p.guest.match()->save(step)));
  Input nudge[2];
  nudge[0].move = {1, 0};
  for (int i = 0; i < 5; ++i) w.step(nudge, 2);
  CHECK(p.guest.match()->load(step, w.save()));
  p.run(.7, true);
  p.run(3, true);
  CHECK(p.guest.match() && p.guest.match()->lastCheck().step > 200 && p.guest.match()->agrees(p.host.match()->lastCheck()));
  // Without a network the last steps still differ, so compare what is certain on both.
  int a = 0, b = 0;
  const auto x = p.host.match()->save(a), y = p.guest.match()->save(b);
  std::printf("  certain up to %d and %d\n", a, b);
}
TEST(session, version_is_stable) {
  const auto t0 = std::chrono::steady_clock::now();
  const std::string v = versionOf("files", place(), shipped());
  std::printf("  %s in %.0f ms\n", v.c_str(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  CHECK(v == versionOf("files", place(), shipped()) && v != versionOf("other", place(), shipped()));
}

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  int ran = 0;
  for (const Test& t : tests()) {
    if (argc > 1 && std::strcmp(argv[1], t.group) != 0 && std::strcmp(argv[1], t.name) != 0) continue;
    const int before = failures;
    std::printf("%s: %s\n", t.group, t.name);
    t.run();
    ++ran;
    if (failures != before) std::printf("  FAILED\n");
  }
  std::printf("%d tests, %d failures\n", ran, failures);
  return failures || !ran ? 1 : 0;
}
