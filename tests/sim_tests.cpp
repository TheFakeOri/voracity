#include <random>
// Self-contained tests of vor_sim. Arguments: [group or test name] [fights per arena].
#include "sim/collide.h"
#include "sim/sim.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
using namespace vor;
using glm::vec2;
namespace {
struct Test { const char *group, *name; void (*run)(); };
std::vector<Test>& tests() { static std::vector<Test> all; return all; }
struct Register { Register(const char* g, const char* n, void (*f)()) { tests().push_back({g, n, f}); } };
int failures = 0;
int seedCount = 200;  // fights per arena, second argument
#define TEST(group, name) static void name(); static Register reg_##name(#group, #name, name); static void name()
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)
#define NEAR(a, b, tol) do { const double va = (a), vb = (b); if (!(std::abs(va - vb) <= (tol))) { ++failures; \
  std::printf("  %s:%d: %s = %g, expected %s = %g\n", __FILE__, __LINE__, #a, va, #b, vb); } } while (0)

const float kPi = 3.14159265f;

ArenaDef flat() { ArenaDef a; a.name = "flat"; a.half = {14, 10}; a.spawns = {{-5, 0}, {5, 0}}; return a; }
Effect effect(EffectKind kind, float at = .1f) {
  Effect e;
  e.kind = kind, e.at = at, e.damage = 10, e.fx = "fx";
  if (kind == EffectKind::MeleeCone) e.range = 2, e.halfAngle = .8f;
  if (kind == EffectKind::Projectile) e.speed = 15, e.range = 8, e.radius = .2f;
  if (kind == EffectKind::AreaBurst) e.radius = 1.5f, e.range = 6;
  if (kind == EffectKind::Dash) e.damage = 0, e.range = 4, e.duration = .2f, e.radius = .5f, e.at = 0;
  return e;
}
CharacterDef brawler() {
  CharacterDef c;
  c.id = c.name = "test";
  c.abilities[Attack] = {"a", "A", "attack", "a_fx", .5f, .2f, .3f, .5f, {effect(EffectKind::MeleeCone)}};
  c.abilities[Skill] = {"s", "S", "cast", "s_fx", 2.f, .2f, .3f, .5f, {effect(EffectKind::Projectile)}};
  c.abilities[Dash] = {"d", "D", "dash", "d_fx", 1.f, .2f, 0.f, 1.f, {effect(EffectKind::Dash)}};
  return c;
}
int count(const World& w, EventKind k, int fighter = -1) {
  int n = 0;
  for (const Event& e : w.events()) n += e.kind == k && (fighter < 0 || e.fighter == fighter);
  return n;
}
// A fight past its countdown, with a counter of events.
struct Rig {
  World w;
  Input in;
  int hits = 0, casts = 0, wallHits = 0, deaths = 0;
  Rig(ArenaDef a, CharacterDef c, vec2 me, Brain foe, vec2 foePos) : Rig(std::move(a), {std::move(c)}, 0, me, foe, foePos) {}
  Rig(ArenaDef a, std::vector<CharacterDef> defs, int foeDef, vec2 me, Brain foe, vec2 foePos) : w(std::move(a), std::move(defs), 7) {
    w.addFighter(0, 0, Brain::Human, me);
    w.addFighter(foeDef, 1, foe, foePos);
    in.aim = foePos;
    while (w.phase() == Phase::Countdown) w.step({});
  }
  void step(int n = 1) {
    while (n-- > 0) {
      w.step(in);
      hits += count(w, EventKind::Hit), casts += count(w, EventKind::CastStart), wallHits += count(w, EventKind::WallHit), deaths += count(w, EventKind::Death);
    }
  }
  void tap(int slot) { in.hold[slot] = true; step(); in.hold[slot] = false; }
  const Fighter& me() const { return w.fighters()[0]; }
  const Fighter& foe() const { return w.fighters()[1]; }
};

std::string slurp(const std::string& path) { std::ifstream f(path); std::stringstream s; s << f.rdbuf(); return s.str(); }
std::string running = "all";     // the group, so that groups running side by side don't share the file
std::string temp(const std::string& text) {
  const std::string path = std::string(VOR_TEST_TMP) + "/vor_test_input_" + running + ".json";
  std::ofstream(path) << text;
  return path;
}

// ---- files
TEST(load, arena_file) {
  ArenaDef a;
  std::string err;
  CHECK(loadArena(VOR_TEST_DATA "/pit.json", a, err));
  CHECK(err.empty());
  CHECK(a.walls.size() == 3 && a.props.size() == 2 && a.lights.size() == 1 && a.spawns.size() == 2);
  if (a.walls.size() != 3 || a.props.size() != 2 || a.lights.size() != 1) return;
  NEAR(a.walls[0].angle, kPi / 6, 1e-5);
  CHECK(a.walls[1].circle && a.walls[2].low && !a.walls[0].low);
  NEAR(a.props[0].yaw, kPi / 2, 1e-5);
  CHECK(a.props[0].scale == glm::vec3(2) && a.props[1].scale == glm::vec3(1, 2, 3));
  CHECK(a.lights[0].flicker && a.lights[0].radius == 6.f);
}
TEST(load, shipped_characters) {
  for (const char* file : {"hero", "rival", "strafe", "grudge"}) {
    CharacterDef c;
    std::string err;
    const bool ok = loadCharacter(std::string(VOR_ASSETS) + "/characters/" + file + ".json", c, err);
    if (!ok) std::printf("  %s\n", err.c_str());
    CHECK(ok);
    CHECK(c.model == std::string("models/") + file + ".glb");
    for (const char* role : {"idle", "run", "attack", "dash", "cast", "hit", "death"})
      CHECK(std::any_of(c.clips.begin(), c.clips.end(), [&](const auto& clip) { return clip.first == role; }));
    CHECK(c.health >= 100 && c.health <= 300);
    for (int s : {Attack, Skill, Dash}) CHECK(c.abilities[s].cooldown > 0 && c.abilities[s].exists());
  }
}
TEST(load, shipped_characters_with_kits) {
  std::vector<CharacterDef> all;
  int playable = 0, creatures = 0;
  for (const auto& file : std::filesystem::directory_iterator(VOR_ASSETS "/characters")) {
    CharacterDef c;
    std::string err;
    const bool ok = loadCharacter(file.path().string(), c, err);
    if (!ok) std::printf("  %s\n", err.c_str());
    CHECK(ok && !c.id.empty());
    CHECK(std::ifstream(std::string(VOR_ASSETS) + "/" + c.model).good());
    playable += !c.hidden, creatures += c.summon.life > 0;
    all.push_back(c);
  }
  CHECK(playable >= 8 && creatures >= 8);
  std::string err;
  const bool linked = link(all, err);
  if (!linked) std::printf("  %s\n", err.c_str());
  CHECK(linked);
  for (const char* id : {"tack", "hask", "hush", "orsin", "maud", "ismene", "halden", "pell", "fulmar", "vesna", "paradox", "aldane", "vane"}) CHECK(std::ifstream(std::string(VOR_ASSETS) + "/kits/" + id + ".json").good());
  all[0].abilities[Skill].effects.push_back({});
  all[0].abilities[Skill].effects.back().kind = EffectKind::Summon, all[0].abilities[Skill].effects.back().what = "nobody";
  CHECK(!link(all, err) && err.find("nobody") != std::string::npos);
}
TEST(load, shipped_arenas_if_present) {
  std::ifstream f(VOR_ASSETS "/arena/ruins.json");
  if (!f) { std::printf("  no assets/arena/ruins.json yet, skipped\n"); return; }
  ArenaDef a;
  std::string err;
  const bool ok = loadArena(VOR_ASSETS "/arena/ruins.json", a, err);
  if (!ok) std::printf("  %s\n", err.c_str());
  CHECK(ok);
}
void rejects(bool character, const std::string& text, const char* mention) {
  const std::string path = temp(text);
  std::string err;
  CharacterDef c;
  ArenaDef a;
  c.name = a.name = "untouched";
  CHECK(!(character ? loadCharacter(path, c, err) : loadArena(path, a, err)));
  CHECK(c.name == "untouched" && a.name == "untouched");
  if (err.find(path) == std::string::npos || err.find(mention) == std::string::npos) {
    ++failures;
    std::printf("  message \"%s\" does not mention \"%s\"\n", err.c_str(), mention);
  }
}
TEST(load, bad_characters) {
  const std::string good = slurp(VOR_TEST_DATA "/good_character.json");
  const auto swap = [&](const std::string& from, const std::string& to, const char* mention) {
    std::string s = good;
    const size_t at = s.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) rejects(true, s.replace(at, from.size(), to), mention);
  };
  swap("\"melee_cone\"", "\"laser\"", "abilities.attack.effects[0].kind");
  swap("\"melee_cone\"", "7", "abilities.attack.effects[0].kind");
  swap("\"duration\": 0.2", "\"duration\": -0.2", "abilities.dash.effects[0].duration");
  swap("\"duration\": 0.2", "\"duration\": 0.5", "castTime");
  swap("\"duration\": 0.2,", "", "abilities.dash.effects[0].duration");
  swap("\"cooldown\": 5", "\"cooldown\": 0", "abilities.skill.cooldown");
  swap("\"cooldown\": 5,", "", "abilities.skill.cooldown");
  swap("\"skill\"", "\"skil\"", "abilities.skil");
  swap("\"clip\": \"cast\"", "\"clip\": \"bow\"", "abilities.skill.clip");
  swap("\"health\": 125", "\"health\": \"lots\"", "health");
  swap("\"health\": 125", "\"health\": 1e39", "health");
  swap("[1.0, 0.42, 0.16]", "[1.0, 0.42]", "color");
  swap("\"slowTime\": 1.2,", "", "slow");
  swap("\"halfAngle\": 55", "\"halfAngel\": 55", "halfAngel");
  rejects(true, "{ \"id\": ", "JSON");
  rejects(true, "[]", "object");
  rejects(true, "", "JSON");
  rejects(true, "{\"id\":\"x\",\"name\":\"x\",\"model\":\"m\"}", "abilities");
  rejects(true, "{\"id\":\"x\",\"name\":\"x\",\"model\":\"m\",\"abilities\":{\"attack\":[]}}", "abilities.attack");
  CharacterDef c;
  std::string err;
  CHECK(!loadCharacter("/nowhere/none.json", c, err));
  CHECK(err.find("/nowhere/none.json") != std::string::npos);
}
TEST(load, bad_arenas) {
  rejects(false, "{\"name\":\"a\",\"half\":[10,-1],\"spawns\":[[0,0],[1,1]]}", "half[1]");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"spawns\":[[0,0]]}", "spawns");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10]}", "spawns");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"spawns\":[[0,0],[12,0]]}", "spawns[1]");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"walls\":[{\"center\":[0,0],\"half\":[1,1]}],\"spawns\":[[0,0],[5,0]]}", "spawns[0]");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"walls\":[{\"center\":[0,0]}],\"spawns\":[[3,0],[5,0]]}", "walls[0].half");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"props\":[{\"model\":3,\"pos\":[0,0,0]}],\"spawns\":[[3,0],[5,0]]}", "props[0].model");
  rejects(false, "{\"name\":\"a\",\"half\":[10,10],\"walls\":{},\"spawns\":[[3,0],[5,0]]}", "walls");
}

// ---- geometry
TEST(collide, angle_turns_z_towards_x) {
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.2f, 3}, kPi / 4, false, false}};  // long axis +Z turned 45 degrees: along (1,1)
  vec2 n;
  CHECK(penetration(a.walls[0], {1.8f, 1.8f}, .1f, n) > 0);
  CHECK(penetration(a.walls[0], {-1.8f, 1.8f}, .1f, n) < 0);
}
TEST(collide, sweep_agrees_with_small_steps) {
  ArenaDef a;
  std::string err;
  CHECK(loadArena(VOR_TEST_DATA "/pit.json", a, err));
  uint32_t s = 99;
  const auto rnd = [&](float lo, float hi) { s = s * 1664525u + 1013904223u; return lo + (hi - lo) * float(s >> 8) / 16777216.f; };
  int hits = 0, wrong = 0;
  for (int i = 0; i < 4000; ++i) {
    const float r = rnd(.05f, .6f);
    const vec2 p{rnd(-9, 9), rnd(-7, 7)}, q{rnd(-12, 12), rnd(-10, 10)};
    if (overlaps(a, p, r, true)) continue;
    const Sweep sw = sweepCircle(a, p, q, r, true);
    float t = 1;
    for (int k = 1; k <= 2000 && t == 1.f; ++k)
      if (overlaps(a, p + (q - p) * (float(k) / 2000), r + 1e-4f, true) && overlaps(a, p + (q - p) * (float(k) / 2000), r - 2e-3f, true)) t = float(k) / 2000;
    hits += sw.hit;
    if (std::abs(sw.t - t) > .03f) ++wrong;  // grazing contacts may differ a little
  }
  CHECK(hits > 500);
  CHECK(wrong <= 15);
}
TEST(collide, slide_never_enters_or_skips) {
  ArenaDef a;
  std::string err;
  CHECK(loadArena(VOR_TEST_DATA "/pit.json", a, err));
  a.walls.push_back({{7, 4}, {.02f, 2}, .3f, false, false});  // paper thin
  a.walls.push_back({{-6, -4}, {2, .2f}, .5f, false, false});
  a.walls.push_back({{-6, -4}, {2, .2f}, -.3f, false, false});  // a sharp crossing
  uint32_t s = 5;
  const auto rnd = [&](float lo, float hi) { s = s * 1664525u + 1013904223u; return lo + (hi - lo) * float(s >> 8) / 16777216.f; };
  for (int i = 0; i < 20000; ++i) {
    vec2 p{rnd(-9, 9), rnd(-7, 7)};
    if (overlaps(a, p, .45f, true)) continue;
    const vec2 d = dirOf(rnd(0, 6.283f)) * rnd(0, 8);
    slide(a, p, d, .45f);
    if (overlaps(a, p, .44f, true)) { CHECK(!"inside a wall"); return; }
  }
  for (float reach : {1.f, 5.f, 30.f}) {
    ArenaDef thin = flat();
    thin.walls = {{{0, 0}, {.01f, 12}, 0, false, false}};
    vec2 p{-.6f, 0};
    slide(thin, p, {reach, 0}, .45f);
    CHECK(p.x < 0);
  }
}
TEST(collide, blocked_ignores_low_walls) {
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.2f, 2}, 0, false, true}};
  World low(a, {brawler()});
  CHECK(!low.blocked({-3, 0}, {3, 0}, .2f));
  a.walls[0].low = false;
  World high(a, {brawler()});
  CHECK(high.blocked({-3, 0}, {3, 0}, .2f));
  CHECK(!high.blocked({-3, 5}, {3, 5}, .2f));
  CHECK(high.blocked({3, 5}, {30, 5}, .2f));
}

// ---- movement
TEST(move, quick_start_and_stop) {
  Rig r(flat(), brawler(), {-10, 0}, Brain::Dummy, {10, 8});
  r.in.move = {1, 0};
  r.step(8);
  NEAR(r.me().vel.x, 5, .01);
  CHECK(r.me().act == Act::Run);
  r.step(20);
  r.in.move = {3, 3};
  r.step(30);
  NEAR(glm::length(r.me().vel), 5, .01);
  r.in.move = {0, 0};
  r.step(8);
  NEAR(glm::length(r.me().vel), 0, .01);
  CHECK(r.me().act == Act::Idle);
}
TEST(move, faces_the_aim_while_running_anywhere) {
  Rig r(flat(), brawler(), {-10, 0}, Brain::Dummy, {10, 8});
  for (const glm::vec2 way : {glm::vec2{1, 0}, glm::vec2{-1, 0}, glm::vec2{0, 1}, glm::vec2{0, 0}}) {
    r.in.move = way;
    r.in.aim = r.me().pos + glm::vec2{40, 0};
    r.step(20);
    NEAR(std::remainder(r.me().facing - kPi / 2, 2 * kPi), 0, .06);
  }
  r.in.aim = r.me().pos - glm::vec2{40, 0};
  r.step(9);
  NEAR(std::remainder(r.me().facing + kPi / 2, 2 * kPi), 0, .02);   // half a turn within .15 s
}
TEST(move, slides_along_cover_and_border) {
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.3f, 5}, kPi / 6, false, false}, {{8, 0}, {1.5f, 1.5f}, 0, true, false}};
  Rig r(a, brawler(), {-3, 0}, Brain::Dummy, {12, 9});
  r.in.move = {1, 0};
  r.step(60);
  const float before = r.me().pos.y;
  r.step(30);
  CHECK(std::abs(r.me().pos.y - before) > .5f);  // carried along the slope
  r.in.move = {.3f, 1};
  r.step(2000);
  NEAR(r.me().pos.y, 10 - .45, .01);
  Rig c(a, brawler(), {5, .3f}, Brain::Dummy, {-12, 9});
  c.in.move = {1, 0};
  c.step(180);
  CHECK(c.me().pos.x > 9);  // round the pillar
}
TEST(move, cast_slows_then_recover_frees) {
  Rig r(flat(), brawler(), {-10, 0}, Brain::Dummy, {10, 8});
  r.in.move = {1, 0};
  r.step(20);
  r.tap(Attack);
  r.step(9);
  NEAR(r.me().vel.x, 2.5, .05);
  r.step(12);
  NEAR(r.me().vel.x, 5, .05);
  CHECK(r.me().castSlot == Attack);
}
TEST(move, fighters_ease_apart) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {.1f, 0});
  float biggest = 0;
  for (int i = 0; i < 60; ++i) {
    const vec2 p = r.foe().pos;
    r.step();
    biggest = std::max(biggest, glm::distance(p, r.foe().pos));
  }
  CHECK(glm::distance(r.me().pos, r.foe().pos) > .88f);
  CHECK(biggest < .15f);
}

// ---- effects
TEST(ability, melee_cone) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Attack);
  CHECK(r.hits == 0);
  r.step(40);
  CHECK(r.hits == 1);
  NEAR(r.foe().health, 90, 0);
  Rig behind(flat(), brawler(), {0, 0}, Brain::Dummy, {1.8f, 0});
  behind.in.aim = {-3, 0};
  behind.tap(Attack);
  behind.step(40);
  CHECK(behind.hits == 0);
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.05f, 2}, 0, false, false}};
  Rig wall(a, brawler(), {-.6f, 0}, Brain::Dummy, {.6f, 0});
  wall.tap(Attack);
  wall.step(40);
  CHECK(wall.hits == 0);
}
TEST(ability, projectile_and_walls) {
  Rig r(flat(), brawler(), {-3, 0}, Brain::Dummy, {3, 0});
  r.tap(Skill);
  r.step(60);
  CHECK(r.hits == 1 && r.w.projectiles().empty());
  for (const bool low : {false, true}) {
    ArenaDef a = flat();
    a.walls = {{{0, 0}, {.01f, 2}, 0, false, low}};
    CharacterDef c = brawler();
    c.abilities[Skill].effects[0].speed = 150;
    Rig w(a, c, {-3, 0}, Brain::Dummy, {3, 0});
    w.tap(Skill);
    w.step(60);
    CHECK(w.hits == (low ? 1 : 0));
    CHECK(w.wallHits == (low ? 0 : 1));
    Rig near(a, c, {-.46f, 0}, Brain::Dummy, {.6f, 0});  // hugging the wall
    near.tap(Skill);
    near.step(60);
    CHECK(near.hits == (low ? 1 : 0));
  }
  Rig far(flat(), brawler(), {-5, 0}, Brain::Dummy, {5, 0});  // out of range
  far.tap(Skill);
  far.step(120);
  CHECK(far.hits == 0 && far.w.projectiles().empty());
}
TEST(ability, projectile_pierce_and_teams) {
  for (const bool pierce : {false, true}) {
    CharacterDef c = brawler();
    c.abilities[Skill].effects[0].pierce = pierce;
    World w(flat(), {c});
    w.addFighter(0, 0, Brain::Human, {-3, 0});
    const int friendId = w.addFighter(0, 0, Brain::Dummy, {-1, 0});
    w.addFighter(0, 1, Brain::Dummy, {1, 0});
    w.addFighter(0, 1, Brain::Dummy, {3, 0});
    Input in;
    in.aim = {5, 0};
    int hits = 0;
    for (int i = 0; i < 200; ++i) {
      in.hold[Skill] = i == 100;
      w.step(in);
      hits += count(w, EventKind::Hit);
    }
    CHECK(hits == (pierce ? 2 : 1));
    CHECK(w.fighters()[size_t(friendId)].health == c.health);
    CHECK(w.fighters()[2].health == c.health - 10);
  }
}
TEST(ability, projectile_spread) {
  CharacterDef c = brawler();
  c.abilities[Skill].effects = {effect(EffectKind::Projectile), effect(EffectKind::Projectile), effect(EffectKind::Projectile)};
  c.abilities[Skill].effects[1].angle = .3f, c.abilities[Skill].effects[2].angle = -.3f;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  r.tap(Skill);
  r.step(9);
  CHECK(r.w.projectiles().size() == 3);
  if (r.w.projectiles().size() != 3) return;
  const float straight = angleOf(r.w.projectiles()[0].vel);
  NEAR(straight, kPi / 2, 1e-3);
  NEAR(angleOf(r.w.projectiles()[1].vel) - straight, .3f, 1e-3);
  NEAR(angleOf(r.w.projectiles()[2].vel) - straight, -.3f, 1e-3);
}
TEST(ability, area_burst) {
  CharacterDef c = brawler();
  c.abilities[Skill].effects = {effect(EffectKind::AreaBurst)};
  Rig r(flat(), c, {-2, 0}, Brain::Dummy, {3, 0});
  r.tap(Skill);
  NEAR(r.me().castPoint.x, 3, 1e-4);
  r.step(30);
  CHECK(r.hits == 1);
  Rig near(flat(), c, {-2, 0}, Brain::Dummy, {3, 0});
  near.in.aim = {0, 0};  // lands where aimed, short of the target
  near.tap(Skill);
  near.step(30);
  CHECK(near.hits == 0);
  Rig far(flat(), c, {-9, 0}, Brain::Dummy, {3, 0});
  far.tap(Skill);
  NEAR(far.me().castPoint.x, -3, 1e-4);
  c.abilities[Skill].effects[0].range = 0;
  Rig self(flat(), c, {-2, 0}, Brain::Dummy, {-.5f, 0});
  self.in.aim = {-9, 0};
  self.tap(Skill);
  self.step(30);
  CHECK(self.hits == 1);
  CHECK(self.foe().pos.x == -.5f);
}
TEST(ability, dash_length_walls_and_pass) {
  Rig r(flat(), brawler(), {-5, 0}, Brain::Dummy, {-3, 0});
  r.in.move = {0, 1};
  r.tap(Dash);
  CHECK(r.me().dashing);
  r.in.move = {0, 0};
  while (r.me().dashing) r.step();
  NEAR(r.me().pos.y, 4, .02);
  CHECK(r.hits == 0);
  CharacterDef c = brawler();
  Effect& e = c.abilities[Dash].effects[0];
  e.hitOnPass = true, e.damage = 8, e.knockback = 5;
  Rig pass(flat(), c, {-5, 0}, Brain::Dummy, {-3, 0});
  pass.tap(Dash);
  pass.step(40);
  CHECK(pass.hits == 1);
  CHECK(pass.me().pos.x > -2);  // straight through
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.01f, 3}, 0, false, true}};
  e.range = 12, e.duration = .05f;
  Rig wall(a, c, {-3, 0}, Brain::Dummy, {3, 0});
  wall.tap(Dash);
  wall.step(40);
  CHECK(wall.me().pos.x < 0);
}
TEST(ability, stun_slow_knockback) {
  CharacterDef c = brawler();
  Effect& e = c.abilities[Attack].effects[0];
  e.stun = .5f, e.slow = .4f, e.slowTime = 1, e.knockback = 9;
  World w(flat(), {c});
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(0, 1, Brain::Human, {1.5f, 0});  // mirrors the same input
  Input in;
  in.move = {0, 0};
  in.aim = {5, 0};
  while (w.phase() == Phase::Countdown) w.step(in);
  in.hold[Attack] = true;
  w.step(in);
  in.hold[Attack] = false;
  int hits = 0;
  for (int i = 0; i < 8; ++i) w.step(in), hits += count(w, EventKind::Hit);
  CHECK(hits == 1);
  const Fighter& f = w.fighters()[1];
  CHECK(f.stunned > .4f && f.castSlot == -1 && f.act == Act::Hit);
  NEAR(f.slowAmount, .4, 1e-6);
  in.move = {0, 1};
  for (int i = 0; i < 25; ++i) w.step(in);
  NEAR(glm::length(f.vel), 0, 1e-6);  // held by the stun, only pushed
  NEAR(f.pos.x, 1.5 + 9. / 9, .1);
  for (int i = 0; i < 15; ++i) w.step(in);
  NEAR(f.vel.y, 3, .05);
  for (int i = 0; i < 40; ++i) w.step(in);
  NEAR(f.vel.y, 5, .05);
}
TEST(ability, invulnerable_window) {
  Rig r(flat(), [] { CharacterDef c = brawler(); c.abilities[Dash].effects[0].invulnerable = true; return c; }(), {-5, 0}, Brain::Dummy, {8, 8});
  r.tap(Dash);
  CHECK(r.me().invulnerable > 0);
  r.step(10);
  CHECK(r.me().invulnerable > 0);
  r.step(3);
  CHECK(r.me().invulnerable == 0);
  // A shot flies through somebody who is dashing.
  for (const bool safe : {false, true}) {
    CharacterDef shooter = brawler(), runner = brawler();
    shooter.abilities[Attack].effects = {effect(EffectKind::Projectile, 0)};
    shooter.abilities[Attack].effects[0].speed = 60;
    runner.abilities[Attack] = runner.abilities[Dash];
    runner.abilities[Attack].effects[0].invulnerable = safe;
    runner.abilities[Attack].effects[0].range = .2f;
    World w(flat(), {shooter, runner});
    w.addFighter(0, 0, Brain::Human, {-2, 0});
    w.addFighter(1, 1, Brain::Human, {2, 0});
    Input in;
    in.aim = {9, 0};
    int hits = 0;
    while (w.phase() == Phase::Countdown) w.step(in);
    in.hold[Attack] = true;
    w.step(in);
    in.hold[Attack] = false;
    for (int i = 0; i < 20; ++i, w.step(in)) hits += count(w, EventKind::Hit);
    CHECK(hits == (safe ? 0 : 1));
  }
}

// ---- casting feel
TEST(cast, hold_repeats_attack_only) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {8, 8});
  r.in.hold[Attack] = true;
  r.step(60 * 3 + 1);
  CHECK(r.casts >= 6 && r.casts <= 7);
  Rig s(flat(), brawler(), {0, 0}, Brain::Dummy, {8, 8});
  s.in.hold[Skill] = true;
  s.step(60 * 6);
  CHECK(s.casts == 1);
}
TEST(cast, cooldown_and_buffer) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {8, 8});
  r.tap(Skill);
  NEAR(r.me().cooldown[Skill], 2, 1e-5);
  r.step(60);
  r.tap(Skill);  // far too early, forgotten
  r.step(70);
  CHECK(r.casts == 1);
  NEAR(r.me().cooldown[Skill], 0, 1e-5);
  r.tap(Skill);
  CHECK(r.casts == 2);
  r.step(112);
  r.tap(Skill);  // a touch early, remembered
  CHECK(r.casts == 2);
  r.step(9);
  CHECK(r.casts == 3);
}
TEST(cast, dash_cancels_recover_not_windup) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Attack);
  r.step(2);
  r.in.move = {0, 1};
  r.in.hold[Dash] = true;
  r.step(5);
  CHECK(r.me().castSlot == Attack);
  CHECK(r.hits == 1 || r.me().castTime < .1f);
  int waited = 0;
  while (r.me().castSlot == Attack && waited < 60) r.step(), ++waited;
  CHECK(r.me().castSlot == Dash && r.hits == 1);
  CHECK(waited <= 6);  // the 0.3 s recover was cut
}
TEST(cast, a_press_during_a_move_follows_it) {
  CharacterDef c = brawler();
  c.abilities[Skill].castTime = .5f, c.abilities[Skill].recover = .1f;
  c.abilities[Skill2] = {"z", "Z", "cast", "z_fx", 2.f, .2f, .1f, .5f, {effect(EffectKind::Projectile)}};
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {8, 8});
  r.tap(Skill);
  r.step(5);
  r.tap(Skill2);                      // a short tap, long before the end of the first one
  CHECK(r.w.queued(r.me(), Skill2) && !r.w.queued(r.me(), Dash));
  r.step(22);
  CHECK(r.casts == 1 && r.me().castSlot == Skill);
  r.step(3);
  CHECK(r.casts == 2 && r.me().castSlot == Skill2 && !r.w.queued(r.me(), Skill2));
  c.abilities[Skill].castTime = 2;    // but nobody means a press from a second ago
  Rig s(flat(), c, {0, 0}, Brain::Dummy, {8, 8});
  s.tap(Skill);
  s.step(5);
  s.tap(Skill2);
  s.step(60 * 3);
  CHECK(s.casts == 1);
}
// A click lasts a few steps. Only a key that stays down strikes again.
std::vector<CharacterDef> shipped();
TEST(cast, one_click_is_one_attack) {
  const auto defs = shipped();
  for (size_t d = 0; d < defs.size(); ++d) {
    if (defs[d].hidden || defs[d].summon.life > 0 || defs[d].coil.exists() || defs[d].bell.exists()) continue;      // a long body needs no click, and a clapper only hangs on a shorter chain
    const AbilityDef& a = defs[d].ability(Attack, 0);
    if (a.cooldown < .3f && a.castTime + a.recover < .3f) continue;      // an automatic weapon
    for (const int held : {1, 3, 6, 9}) {
      World w(flat(), defs, 7);
      w.addFighter(int(d), 0, Brain::Human, {-6, 0}), w.addFighter(int(d), 1, Brain::Dummy, {6, 0});
      while (w.phase() == Phase::Countdown) w.step({});
      Input in;
      in.aim = {6, 0};
      int blows = 0;
      for (int i = 0; i < 120; ++i) {
        in.hold[Attack] = i < held;
        w.step(in);
        for (const Event& e : w.events()) blows += e.kind == EventKind::CastStart && e.fighter == 0 && e.slot == Attack;
      }
      if (blows != 1) std::printf("  %s, held for %d steps: %d attacks\n", defs[d].id.c_str(), held, blows);
      CHECK(blows == 1);
    }
  }
}
TEST(cast, abilities_flow_out_of_an_attack) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Attack);
  r.in.hold[Skill] = r.in.hold[Attack] = true;
  int waited = 0;
  while (r.me().castSlot != Skill && waited < 60) r.step(), ++waited;
  CHECK(r.hits == 1 && waited <= 13);            // after the blow, and without the 0.3 s recover
  waited = 0;
  while (r.me().castSlot != Attack && waited < 60) r.step(), ++waited;
  CHECK(waited >= 28);                           // an attack waits for the end of the ability
}
TEST(cast, presses_go_in_their_order) {
  for (const bool backwards : {false, true}) {
    CharacterDef c = brawler();
    c.abilities[Skill2] = c.abilities[Skill];
    Rig r(flat(), c, {0, 0}, Brain::Dummy, {8, 8});
    r.tap(Attack);
    r.tap(backwards ? Skill2 : Skill);
    r.step(2);
    r.tap(backwards ? Skill : Skill2);
    std::vector<int> cast;
    for (int i = 0; i < 90; ++i) {
      r.step();
      for (const Event& e : r.w.events()) if (e.kind == EventKind::CastStart && e.fighter == 0) cast.push_back(e.slot);
    }
    CHECK(cast.size() == 2 && cast[0] == (backwards ? Skill2 : Skill));
  }
}
TEST(cast, what_a_stun_breaks_off_is_not_lost) {
  CharacterDef c = brawler();
  c.abilities[Skill].castTime = .6f, c.abilities[Skill].effects[0].at = .5f, c.abilities[Skill].cooldown = 9;
  c.abilities[Attack].effects[0].stun = .2f;
  World w(flat(), {c});
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(0, 1, Brain::Human, {1.5f, 0});
  Input in[2];
  in[0].aim = {5, 0}, in[1].aim = {-5, 0};
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  in[1].hold[Skill] = true;
  w.step(in, 2);
  in[1].hold[Skill] = false, in[0].hold[Attack] = true;
  int broken = 0;
  for (int i = 0; i < 12; ++i) w.step(in, 2), broken += count(w, EventKind::Broken, 1), in[0].hold[Attack] = false;
  const Fighter& f = w.fighters()[1];
  CHECK(broken == 1 && f.castSlot < 0 && f.stunned > 0);
  CHECK(f.cooldown[Skill] <= World::kAfterBreak);
  in[1].hold[Skill] = true;                      // pressed while still stunned: it follows
  w.step(in, 2);
  in[1].hold[Skill] = false;
  bool again = false;
  for (int i = 0; i < 40 && !again; ++i) w.step(in, 2), again = f.castSlot == Skill;
  CHECK(again);
}
TEST(cast, a_released_key_keeps_its_aim) {
  CharacterDef c = brawler();
  c.abilities[Skill2] = {"z", "Z", "cast", "z_fx", 2.f, .2f, .1f, .5f, {effect(EffectKind::AreaBurst)}};
  c.abilities[Skill2].onRelease = true;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {8, 8});
  r.tap(Attack);
  r.in.aim = {4, 0};
  r.tap(Skill2);
  r.step();
  r.in.aim = {0, 4};                             // the pointer goes on to something else before the attack is over
  int waited = 0;
  while (r.me().castSlot != Skill2 && waited < 60) r.step(), ++waited;
  NEAR(r.me().castPoint.x, 4, .05);
  NEAR(r.me().castPoint.y, 0, .05);
}
TEST(cast, events) {
  Rig r(flat(), brawler(), {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Attack);
  bool cast = false, hit = false, fired = false;
  for (const Event& e : r.w.events()) cast |= e.kind == EventKind::CastStart && e.fighter == 0 && e.slot == Attack && e.fx == "a_fx";
  for (int i = 0; i < 10; ++i) {
    r.step();
    for (const Event& e : r.w.events()) {
      fired |= e.kind == EventKind::EffectFired && e.fx == "fx" && e.amount == 2.f;
      hit |= e.kind == EventKind::Hit && e.fighter == 0 && e.other == 1 && e.amount == 10.f && e.slot == Attack && e.dir.x > .9f;
    }
  }
  CHECK(cast && fired && hit);
}

// ---- choices, things, creatures and forms
AbilityDef once(const char* id, Effect e, float cooldown = 1) { AbilityDef a{id, id, "cast", "", cooldown, .1f, .1f, 1.f, {std::move(e)}}; a.effects[0].at = 0; return a; }
Effect calls(EffectKind kind, const char* what, float range = 3) { Effect e; e.kind = kind, e.what = what, e.range = range, e.fx = "fx"; return e; }
ThingDef thing(const char* id) { ThingDef t; t.id = t.name = t.group = id; return t; }
int gone(const World& w, float how) { int n = 0; for (const Event& e : w.events()) n += e.kind == EventKind::Gone && e.amount == how; return n; }

TEST(things, weapons_have_their_own_magazines) {
  CharacterDef c = brawler();
  AbilityDef gun = once("gun", effect(EffectKind::Projectile), .2f), rifle = gun;
  gun.shells = 3, gun.reload = 1, rifle.id = "rifle", rifle.shells = 5, rifle.reload = 1, rifle.effects[0].damage = 25;
  c.abilities[Attack] = gun, c.more[Attack] = {rifle};
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  CHECK(r.me().shells == 3 && r.w.ability(r.me(), Attack).id == "gun");
  r.tap(Attack);
  r.step(20);
  CHECK(r.me().shells == 2);
  r.in.turn = 1; r.step(); r.in.turn = 0;
  CHECK(r.w.ability(r.me(), Attack).id == "rifle" && r.me().shells == 5 && count(r.w, EventKind::Picked) == 1);
  r.tap(Attack);
  CHECK(r.me().shells == 5);                           // still pulling it out
  r.step(60);
  r.tap(Attack);
  r.step(3);
  CHECK(r.me().shells == 4);
  r.in.turn = 1; r.step(); r.in.turn = 0;               // and around to the first one
  CHECK(r.w.ability(r.me(), Attack).id == "gun" && r.me().shells == 2);
  r.step(200);
  CHECK(r.me().shells == 3);                           // it loads itself again
}
TEST(things, walls_are_placed_on_release_and_stand_in_the_way) {
  CharacterDef c = brawler();
  ThingDef wall = thing("wall");
  wall.walls = {Wall{{0, 0}, {1.5f, .15f}}}, wall.grid = 1.5f, wall.health = 15, wall.arm = .2f, wall.life = 6, wall.limit = 2;
  c.things = {wall};
  c.abilities[Skill] = once("build", calls(EffectKind::Place, "wall"), 2);
  c.abilities[Skill].onRelease = true, c.abilities[Skill].charges = 2;
  Rig r(flat(), {c, brawler()}, 1, {0, 0}, Brain::Dummy, {6, 0});
  r.in.aim = {3, 0};
  r.in.hold[Skill] = true;
  r.step(10);
  World::Spot spot;
  CHECK(r.w.things().empty() && r.w.spot(r.me(), Skill, r.in.aim, spot));
  NEAR(spot.pos.x, 3, 1e-4); NEAR(spot.pos.y, 0, 1e-4); NEAR(spot.angle, kPi / 2, 1e-4);
  r.in.hold[Skill] = false;
  r.step(3);
  CHECK(r.w.things().size() == 1 && r.w.clearSight({0, 0}, {6, 0}));
  r.step(15);
  CHECK(!r.w.clearSight({0, 0}, {6, 0}) && r.w.blocked({0, 0}, {6, 0}, .1f) && !r.w.canSee(r.me(), r.foe()));
  // There were two charges; a third one has to wait.
  CHECK(r.w.wait(r.me(), Skill) == 0);
  r.in.aim = {0, 3}; r.tap(Skill); r.step(30);
  CHECK(r.w.things().size() == 2 && r.w.wait(r.me(), Skill) > 0);
  r.in.aim = {0, -3}; r.tap(Skill); r.step(20);
  CHECK(r.w.things().size() == 2);
  // Shots stop at it. Its owner can't hurt it, an opponent can.
  const int before = r.wallHits;
  r.in.aim = {6, 0};
  c.abilities[Attack].effects = {effect(EffectKind::Projectile)};
  r.step(400);
  CHECK(r.w.things().empty() && r.w.clearSight({0, 0}, {6, 0}) && r.wallHits == before);
}
TEST(things, a_cast_places_what_it_began_with) {
  CharacterDef c = brawler();
  c.things = {thing("one"), thing("two"), thing("three")};
  const auto card = [&](const char* what) { AbilityDef a = once(what, calls(EffectKind::Place, what), .5f); a.castTime = .3f, a.effects[0].at = .2f; return a; };
  c.abilities[Skill2] = card("one"), c.more[Skill2] = {card("two"), card("three")};
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  for (int i = 0; i < 12; ++i) {
    const std::string id = r.w.ability(r.me(), Skill2).id;
    r.tap(Skill2);
    r.in.hold[Skill2] = true, r.in.turn = 1; r.step(); r.in.hold[Skill2] = false, r.in.turn = 0;        // turning on during the cast
    std::string placed;
    for (int k = 0; k < 60; ++k) { r.step(); for (const Event& e : r.w.events()) if (e.kind == EventKind::Placed) placed = e.fx; }
    CHECK(placed == id);
    CHECK(r.w.ability(r.me(), Skill2).id != id);
  }
}
TEST(things, walls_break) {
  CharacterDef c = brawler(), shooter = brawler();
  ThingDef wall = thing("wall");
  wall.walls = {Wall{{0, 0}, {1.5f, .15f}}}, wall.health = 15, wall.arm = .1f, wall.life = 60;
  c.things = {wall};
  c.abilities[Skill] = once("build", calls(EffectKind::Place, "wall"));
  shooter.abilities[Attack] = once("shot", effect(EffectKind::Projectile), .3f);
  World w(flat(), {c, shooter}, 7);
  w.addFighter(0, 0, Brain::Human, {-4, 0});
  w.addFighter(1, 1, Brain::Human, {4, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].aim = {-1, 0}, in[0].hold[Skill] = true;
  in[1].aim = {-4, 0};
  w.step(in, 2);
  in[0].hold[Skill] = false, in[1].hold[Attack] = true;
  int struck = 0, broken = 0, hits = 0;
  for (int i = 0; i < 90 && !broken; ++i) { w.step(in, 2); struck += count(w, EventKind::Struck), broken += gone(w, 2), hits += count(w, EventKind::Hit); }
  CHECK(struck == 2 && broken == 1 && hits == 0 && w.built().empty());
  for (int i = 0; i < 60; ++i) { w.step(in, 2); hits += count(w, EventKind::Hit); }
  CHECK(hits > 0);
}
TEST(things, nobody_is_walled_in) {
  CharacterDef c = brawler();
  ThingDef wall = thing("wall");
  wall.walls = {Wall{{0, 0}, {1.5f, .3f}}}, wall.arm = .1f;
  c.things = {wall};
  c.abilities[Skill] = once("build", calls(EffectKind::Place, "wall"));
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {2.1f, 0});
  r.in.aim = {2, 0};
  r.tap(Skill);
  r.step(10);
  CHECK(!r.w.built().empty() && !overlaps({r.w.arena(), &r.w.built()}, r.foe().pos, .43f, true));
}
TEST(things, traps_wait_for_opponents) {
  CharacterDef c = brawler();
  ThingDef trap = thing("trap");
  trap.trigger = 1, trap.arm = .5f, trap.life = 30, trap.uses = 2, trap.rearm = .5f;
  trap.effects = {effect(EffectKind::AreaBurst, .2f)};
  trap.effects[0].range = 0, trap.effects[0].stun = .3f;
  c.things = {trap};
  c.abilities[Skill] = once("set", calls(EffectKind::Place, "trap"));
  c.abilities[Skill].fx = "s_fx";
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {3, 0});
  r.in.aim = {3, 0};
  r.tap(Skill);
  r.step(20);
  CHECK(r.hits == 0 && r.w.things().size() == 1);
  r.step(30);
  CHECK(r.hits == 1);
  NEAR(r.foe().health, 90, 1e-3);
  r.step(120);
  CHECK(r.hits == 2 && r.w.things().empty());
}
TEST(things, pads_loot_smoke_and_roofs) {
  CharacterDef c = brawler();
  ThingDef pad = thing("pad"), box = thing("box"), food = thing("food"), smoke = thing("smoke"), roof = thing("roof");
  pad.trigger = .8f, pad.own = true, pad.effects = {effect(EffectKind::Dash)};
  box.loot = {{{"food"}, {}, .1f}}, box.life = 2;
  Effect heal; heal.kind = EffectKind::Aid, heal.heal = 20, heal.shield = 15;
  food.trigger = 9, food.anyone = food.pickup = true, food.effects = {heal};
  smoke.smoke = 2, roof.half = {1.5f, 1.5f}, roof.hides = true;
  c.things = {pad, box, food, smoke, roof};
  Rig r(flat(), c, {0, 0}, Brain::Human, {8, 0});
  const auto put = [&](const char* what, vec2 at) {
    CharacterDef d = c;
    d.abilities[Skill] = once("put", calls(EffectKind::Place, what));
    World w(flat(), {d}, 7);
    w.addFighter(0, 0, Brain::Human, {0, 0}), w.addFighter(0, 1, Brain::Human, {8, 0});
    while (w.phase() == Phase::Countdown) w.step({});
    Input in[2]; in[0].aim = at, in[0].hold[Skill] = true, in[1].aim = {0, 0};
    w.step(in, 2);
    r.w = std::move(w), r.in = {}, r.in.aim = {8, 0};
  };
  put("pad", {0, 0});
  Input still[2]; still[0].aim = {8, 0}, still[1].aim = {0, 0};
  bool flew = false;
  for (int i = 0; i < 60; ++i) r.w.step(still, 2), flew |= r.w.fighters()[0].dashing;
  CHECK(flew && glm::length(r.w.fighters()[0].pos) > 3);
  put("box", {2, 0});
  int taken = 0;
  for (int i = 0; i < 60; ++i) r.w.step(still, 2), taken += gone(r.w, 3);
  CHECK(taken == 1 && r.w.fighters()[0].shield == 15);
  put("smoke", {3, 0});
  r.w.step(still, 2);
  CHECK(!r.w.canSee(r.w.fighters()[0], r.w.fighters()[1]) && r.w.clearSight({0, 0}, {8, 0}));
  put("roof", {0, 0});
  for (int i = 0; i < 30; ++i) r.w.step(still, 2);
  CHECK(r.w.fighters()[0].cover && !r.w.canSee(r.w.fighters()[1], r.w.fighters()[0]) && r.w.canSee(r.w.fighters()[0], r.w.fighters()[1]));
}
std::vector<CharacterDef> shipped();
// Somebody with a bare weapon who has to find a gun and a potion. The box holds the gun, always with this rarity.
CharacterDef scavenger(int rarity, bool potion = false) {
  CharacterDef c = brawler();
  AbilityDef gun = once("gun", effect(EffectKind::Projectile), .3f);
  gun.found = 1, gun.shells = 5, gun.reload = 1;
  c.more[Attack] = {gun};
  AbilityDef drink = once("drink", {}, .2f);
  drink.effects[0].kind = EffectKind::Aid, drink.effects[0].heal = 10, drink.found = 3;
  c.abilities[Skill] = drink;
  ThingDef box = thing("box"), arm = thing("arm"), flask = thing("flask");
  box.trigger = 1.2f, box.anyone = true, box.loot = {{{potion ? "flask" : "arm"}, {}, .2f}}, box.lingers = .5f, box.life = 600, box.limit = 20;
  for (float& o : box.odds) o = 0;
  box.odds[rarity - 1] = 1;
  Effect give; give.kind = EffectKind::Aid, give.what = "gun";
  arm.trigger = 1, arm.anyone = arm.pickup = true, arm.effects = {give};
  give.what = "drink", give.amount = 2, give.shield = 7;
  flask.trigger = 1, flask.anyone = flask.pickup = true, flask.effects = {give};
  c.things = {box, arm, flask};
  c.finds.start = 4, c.finds.most = 4, c.finds.every = 2, c.finds.chests = {{"box", -1, 1}};
  return c;
}
TEST(finds, nothing_works_before_it_is_found) {
  Rig r(flat(), {scavenger(Epic), brawler()}, 1, {-6, 0}, Brain::Dummy, {6, 0});
  CHECK(!r.w.owns(r.me(), Attack, 1) && !r.w.owns(r.me(), Skill) && r.w.owns(r.me(), Attack, 0));
  const int before = r.casts;
  r.in.turn = 1; r.step(); r.in.turn = 0;
  CHECK(r.me().pick[Attack] == 0 && count(r.w, EventKind::Picked) == 0);        // nothing to turn to
  r.tap(Skill), r.step(20);
  CHECK(r.casts == before);
}
TEST(finds, chests_hold_weapons_that_hit_harder_the_rarer_they_are) {
  float last = 0;
  for (const int rarity : {int(Common), int(Rare), int(Epic), int(Mythic)}) {
    Rig r(flat(), {scavenger(rarity), brawler()}, 1, {-6, 0}, Brain::Dummy, {6, 0});
    CHECK(r.w.things().size() == 4);
    const vec2 at = r.w.things()[0].pos;
    for (int i = 0; i < 400 && r.me().bag[Attack][1] == 0; ++i) r.in.move = norm(at - r.me().pos, {0, 1}), r.in.aim = at, r.step();
    r.in.move = {0, 0};
    CHECK(r.me().bag[Attack][1] == rarity && r.me().pick[Attack] == 1 && r.me().shells == 5);       // straight into the hand
    const_cast<Fighter&>(r.me()).pos = {0, 0}, const_cast<Fighter&>(r.foe()).pos = {4, 0};
    r.in.aim = {4, 0};
    r.step(30);
    const float health = r.foe().health;
    r.tap(Attack), r.step(20);
    const float damage = health - r.foe().health;
    NEAR(damage, 10 * r.w.def(0).finds.damage[rarity - 1], 1e-3);
    CHECK(damage > last);
    last = damage;
    // The next round starts from nothing, with new chests.
    r.w.restart(), r.step();
    CHECK(r.me().bag[Attack][1] == 0 && r.me().pick[Attack] == 0 && r.w.things().size() == 4);
  }
}
TEST(finds, a_large_arena_has_chests_close_by_and_far_off) {
  ArenaDef a = flat();
  a.half = {66, 46};
  Rig r(a, {scavenger(Epic), brawler()}, 1, {-41, 0}, Brain::Dummy, {41, 0});
  const auto within = [&](float far) { int n = 0; for (const Thing& t : r.w.things()) n += r.w.opens(r.me(), t) && glm::distance(t.pos, r.me().pos) < far; return n; };
  CHECK(within(36) >= 4);
  CHECK(within(999) > within(42) && within(999) <= 12);
}
TEST(finds, items_are_used_up) {
  Rig r(flat(), {scavenger(Common, true), brawler()}, 1, {-6, 0}, Brain::Dummy, {6, 0});
  const vec2 at = r.w.things()[0].pos;
  for (int i = 0; i < 400 && r.me().bag[Skill][0] == 0; ++i) r.in.move = norm(at - r.me().pos, {0, 1}), r.in.aim = at, r.step();
  r.in.move = {0, 0};
  CHECK(r.me().bag[Skill][0] == 2 && r.me().shield == 0);       // whoever can carry it doesn't get what it does for others
  const int before = r.casts;
  for (int i = 0; i < 4; ++i) r.tap(Skill), r.step(40);
  CHECK(r.casts == before + 2 && r.me().bag[Skill][0] == 0);
}
TEST(finds, others_cannot_open_chests_but_two_scavengers_share_them) {
  for (const int foe : {0, 1}) {
    World w(flat(), {scavenger(Rare), brawler()}, 5);
    w.addFighter(0, 0, Brain::Human, {-6, 0}), w.addFighter(foe, 1, Brain::Human, {6, 0});
    Input in[2];
    while (w.phase() == Phase::Countdown) w.step(in, 2);
    CHECK(w.things().size() == 4);                               // not twice as many for two of them
    const vec2 at = w.things()[0].pos;
    for (int i = 0; i < 300; ++i) in[1].move = norm(at - w.fighters()[1].pos, {0, 1}) * std::min(1.f, glm::distance(at, w.fighters()[1].pos)), in[1].aim = at, w.step(in, 2);
    CHECK((w.fighters()[1].bag[Attack][1] == Rare) == (foe == 0));
  }
}
TEST(finds, chests_turn_up_where_one_can_walk) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) return;
  const auto defs = shipped();
  std::set<std::pair<int, int>> places;
  for (int seed = 1; seed <= 40; ++seed) {
    World w(ruins, defs, uint32_t(seed));
    w.addFighter(4, 0, Brain::Human, ruins.spawns[0]), w.addFighter(0, 1, Brain::Dummy, ruins.spawns[1]);
    Input in;
    in.aim = {0, 0};
    std::set<int> seen;
    for (int i = 0; i < 60 * 20; ++i) {
      w.step(in);
      for (const Thing& t : w.things()) {
        if (w.kind(t).loot.empty() || !seen.insert(t.id).second) continue;
        CHECK(!overlaps(ruins, t.pos, .4f, true) && std::abs(t.pos.x) < ruins.half.x && std::abs(t.pos.y) < ruins.half.y);
        for (const Thing& o : w.things()) if (o.id != t.id && !w.kind(o).loot.empty()) CHECK(glm::distance(o.pos, t.pos) > 1.5f);
        places.insert({int(std::floor(t.pos.x / 4)), int(std::floor(t.pos.y / 4))});
      }
    }
    CHECK(seen.size() == 5);
  }
  CHECK(places.size() > 25);                     // all over the arena
}
// ---- through a rift
CharacterDef flier() {
  CharacterDef c = brawler();
  c.abilities[Ult] = once("rift", effect(EffectKind::Rift), 5);
  c.abilities[Ult].castTime = .5f, c.abilities[Ult].effects[0].at = .5f;
  c.glide.height = 12;
  return c;
}
Rig aloft() {
  Rig r(flat(), flier(), {-4, 0}, Brain::Dummy, {4, 0});
  r.in.aim = r.me().pos;
  r.tap(Ult);
  for (int i = 0; i < 90 && !(r.me().height > 0); ++i) r.step();
  CHECK(r.me().height > 11 && r.me().up());
  return r;
}
TEST(rift, can_be_stopped_until_it_is_open) {
  CharacterDef foe = brawler();
  foe.abilities[Attack] = once("shove", effect(EffectKind::MeleeCone), 1);
  foe.abilities[Attack].effects[0].stun = .3f;
  World w(flat(), {flier(), foe}, 7);
  w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(1, 1, Brain::Human, {.5f, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].hold[Ult] = true, in[0].aim = {4, 0}, in[1].aim = {-1, 0};
  for (int i = 0; i < 20; ++i) w.step(in, 2);
  CHECK(w.fighters()[0].castSlot == Ult && !w.fighters()[0].aloft() && w.fighters()[0].invulnerable == 0);
  in[0].hold[Ult] = false, in[1].hold[Attack] = true;
  for (int i = 0; i < 60; ++i) { w.step(in, 2); CHECK(!w.fighters()[0].aloft()); }
  CHECK(w.wait(w.fighters()[0], Ult) == 0);      // and it isn't lost
}
TEST(rift, lands_where_the_pointer_is) {
  Rig r = aloft();
  const vec2 goal{5, -4};
  r.in.aim = goal;
  int air = 0, down = 0;
  while (r.me().aloft() && air < 900) r.step(), ++air, down += count(r.w, EventKind::Alighted);
  NEAR(glm::distance(r.me().pos, goal), 0, .3);
  CHECK(down == 1 && air > 180 && air < 420 && r.me().height == 0 && !r.me().up() && r.me().air == 0);
  r.tap(Attack), r.step(2);
  CHECK(r.me().castSlot == Attack);              // and is ready to fight
}
TEST(rift, keys_steer_and_the_attack_dives) {
  Rig slow = aloft(), fast = aloft();
  slow.in.move = fast.in.move = {-1, 0}, fast.in.hold[Attack] = true;
  int a = 0, b = 0, blows = 0;
  while (slow.me().aloft() && a < 900) slow.step(), ++a;
  while (fast.me().aloft() && b < 900) fast.step(), ++b;
  CHECK(b * 2 < a && slow.me().pos.x < -4);
  for (int i = 0; i < 40; ++i) { fast.step(); blows += count(fast.w, EventKind::CastStart, 0); }
  CHECK(blows == 0);                             // the key was for diving, so it has to be pressed anew
}
TEST(rift, nothing_reaches_the_glider_up_high) {
  CharacterDef shooter = brawler();
  shooter.abilities[Attack] = once("shot", effect(EffectKind::Projectile), .1f);
  shooter.abilities[Attack].effects[0].range = 14, shooter.abilities[Attack].effects[0].speed = 30;
  World w(flat(), {flier(), shooter}, 7);
  w.addFighter(0, 0, Brain::Human, {-4, 0}), w.addFighter(1, 1, Brain::Human, {4, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].hold[Ult] = true;
  for (int i = 0; i < 300 && !w.fighters()[0].aloft(); ++i) w.step(in, 2);
  const float before = w.fighters()[0].health;
  in[1].hold[Attack] = true;
  bool low = false;
  for (int i = 0; i < 900 && w.fighters()[0].aloft(); ++i) {
    in[0].aim = {-4, 0}, in[1].aim = w.fighters()[0].pos;
    w.step(in, 2);
    const Fighter& f = w.fighters()[0];
    if (f.height > Fighter::kHigh) CHECK(f.health == before); else low |= f.health < before;
  }
  CHECK(low);                                    // but whoever comes down in front of a gun is shot at
}
TEST(rift, over_walls_but_never_into_one) {
  ArenaDef a;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", a, err)) return;
  for (size_t i = 0; i < a.walls.size(); ++i) {
    World w(a, {flier(), brawler()}, uint32_t(i + 1));
    w.addFighter(0, 0, Brain::Human, a.spawns[0]), w.addFighter(1, 1, Brain::Dummy, a.spawns[1]);
    while (w.phase() == Phase::Countdown) w.step({});
    Input in;
    in.hold[Ult] = true;
    for (int k = 0; k < 300 && !w.fighters()[0].aloft(); ++k) w.step(in);
    in.aim = a.walls[i].center;
    int air = 0;
    while (w.fighters()[0].aloft() && air++ < 900) { w.step(in); const vec2 p = w.fighters()[0].pos; CHECK(std::abs(p.x) < a.half.x && std::abs(p.y) < a.half.y); }
    CHECK(air < 900 && !overlaps(a, w.fighters()[0].pos, .4f, true));
  }
}
TEST(rift, is_seen_by_everybody_but_not_in_the_dark) {
  for (const bool dark : {false, true}) {
    CharacterDef watcher = brawler();
    watcher.beam.length = 9, watcher.beam.halfAngle = .3f, watcher.beam.dark = dark, watcher.beam.near = 2;
    World w(flat(), {flier(), watcher}, 7);
    w.addFighter(0, 0, Brain::Human, {-4, 0}), w.addFighter(1, 1, Brain::Human, {4, 0});
    while (w.phase() == Phase::Countdown) w.step({});
    Input in[2];
    in[0].hold[Ult] = true, in[0].aim = {-4, 0}, in[1].aim = {9, 0};           // the light points the other way
    for (int i = 0; i < 300 && !w.fighters()[0].gliding(); ++i) w.step(in, 2);
    const Fighter &up = w.fighters()[0], &down = w.fighters()[1];
    CHECK(w.canSee(up, down) && w.canSee(down, up) == !dark);
  }
}
TEST(rift, reaches_every_corner_of_the_map) {
  ArenaDef a;
  CharacterDef tack;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/knellwater.json", a, err) || !loadCharacter(VOR_ASSETS "/characters/tack.json", tack, err)) { CHECK(!"the game's own files don't load"); return; }
  a.spawns[0] = freeSpot(Ground{a, nullptr}, -a.half + 1.5f, .5f);
  World w(a, {tack, brawler()}, 7);
  w.addFighter(0, 0, Brain::Human, a.spawns[0]), w.addFighter(1, 1, Brain::Dummy, a.spawns[1]);
  while (w.phase() == Phase::Countdown) w.step({});
  const Fighter& f = w.fighters()[0];
  Input in;
  in.aim = a.half - 1.5f, in.hold[Ult] = true;
  for (int i = 0; i < 1500 && !f.gliding(); ++i) w.step(in);
  const vec2 from = f.pos;
  int air = 0;
  float there = 0;
  for (; f.aloft() && air < 1200; ++air) { w.step(in); if (there <= 0 && glm::distance(f.pos, in.aim) < 1) there = f.height; }
  std::printf("  from corner to corner, %.0f m, with %.1f m of height left; %.1f s in the air\n", glm::distance(from, f.pos), there, air / 60.f);
  CHECK(glm::distance(from, f.pos) > 60 && there > 1);
}
TEST(rift, ends_with_the_round_and_survives_saving) {
  Rig r = aloft();
  r.step(30);
  World other = r.w;
  const auto saved = r.w.save();
  r.step(200);
  CHECK(other.load(saved));
  Rig copy = r;
  copy.w = other, copy.step(200);
  CHECK(copy.w.checksum() == r.w.checksum());
  Rig s = aloft();
  s.w.restart(), s.step();
  CHECK(!s.me().aloft() && !s.me().up());
}
TEST(rift, bots_fly_to_chests) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/knellwater.json", ruins, err)) return;
  auto defs = shipped();
  defs[4].abilities[Ult].warmup = 8;             // most fights between bots are over before it is ready
  int flights = 0, chests = 0;
  for (int seed = 1; seed <= 12; ++seed) {
    World w(ruins, defs, uint32_t(seed));
    w.addFighter(4, 0, Brain::Bot, ruins.spawns[0]), w.addFighter(0, 1, Brain::Bot, ruins.spawns[1]);
    for (int i = 0; i < 60 * 60 && w.phase() != Phase::RoundOver; ++i) {
      w.step({});
      for (const Event& e : w.events()) if (e.kind == EventKind::Alighted) { ++flights; for (const Thing& t : w.things()) if (glm::distance(t.pos, e.pos) < 2.5f) { ++chests; break; } }
    }
  }
  std::printf("  %d flights, %d of them to something to pick up\n", flights, chests);
  CHECK(flights >= 6 && chests * 2 >= flights);
}
TEST(things, mirrors_send_shots_back) {
  CharacterDef c = brawler(), shooter = brawler();
  ThingDef mirror = thing("mirror");
  mirror.trigger = 1.5f, mirror.area = 1.5f, mirror.mirror = 1;
  c.things = {mirror};
  c.abilities[Skill] = once("set", calls(EffectKind::Place, "mirror"));
  shooter.abilities[Attack] = once("shot", effect(EffectKind::Projectile), 5);
  shooter.abilities[Attack].effects[0].range = 12;
  World w(flat(), {c, shooter}, 7);
  w.addFighter(0, 0, Brain::Human, {-4, 0});
  w.addFighter(1, 1, Brain::Human, {4, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].aim = {-2, 0}, in[0].hold[Skill] = true, in[1].aim = {-4, 0}, in[1].hold[Attack] = true;
  int back = 0;
  for (int i = 0; i < 100; ++i) w.step(in, 2), back += count(w, EventKind::Reflected);
  CHECK(back == 1);
  NEAR(w.fighters()[0].health, 100, 1e-3); NEAR(w.fighters()[1].health, 90, 1e-3);
}
CharacterDef beast(float life, bool boss = false) {
  CharacterDef b = brawler();
  b.id = b.name = boss ? "boss" : "beast", b.health = 30, b.speed = 6, b.hidden = true;
  b.summon.life = life, b.summon.enter = .3f, b.summon.boss = boss;
  b.abilities[Skill] = b.abilities[Dash] = {};
  return b;
}
TEST(things, creatures_fight_for_their_owner) {
  CharacterDef c = brawler(), noble = beast(3), great = beast(5);
  great.id = "great", great.health = 80;
  c.abilities[Skill] = once("call", calls(EffectKind::Summon, "beast"), .5f);
  AbilityDef tribute = once("tribute", calls(EffectKind::Summon, "great"), .5f);
  tribute.needs = {"beast"}, tribute.effects[0].tribute = true;
  c.more[Skill] = {tribute};
  Rig r(flat(), {c, noble, great}, 0, {-3, 0}, Brain::Dummy, {3, 0});
  CHECK(r.w.fighters().size() == 4 && r.w.fighters()[2].brain == Brain::Creature && r.w.fighters()[2].act == Act::Dead && r.w.fighters()[3].owner == 1);
  CHECK(!r.w.creature(0, false));
  r.in.aim = {0, 0};
  r.tap(Skill);
  r.step(2);
  const Fighter* b = r.w.creature(0, false);
  CHECK(b && b->id == 2 && b->team == 0 && b->entering > 0 && r.w.def(b->def).id == "beast");
  CHECK(!r.w.affords(r.me(), Skill, 1));
  r.step(60);
  CHECK(r.hits > 0 && r.foe().health < 100);
  CHECK(r.w.affords(r.me(), Skill, 1));                // now it can be given up for a greater one
  const vec2 at = r.w.creature(0, false)->pos;
  r.in.turn = 1, r.tap(Skill), r.in.turn = 0;
  CHECK(r.w.choice(r.me(), Skill) == 1);
  CHECK(count(r.w, EventKind::Tribute) == 1 && count(r.w, EventKind::Summoned) == 1);
  b = r.w.creature(0, false);
  CHECK(b && r.w.def(b->def).id == "great" && b->health == 80 && glm::distance(at, b->pos) < .5f);
  r.step(60 * 6);
  CHECK(!r.w.creature(0, false));                      // its time is over
  CHECK(r.w.phase() == Phase::Fighting);
  r.w.restart();
  r.step(2);
  CHECK(!r.w.creature(0, false) && r.w.fighters()[2].act == Act::Dead);
}

// ---- a deck of cards
// Monsters: 0 imp, 1 ogre (needs an imp), 2 judge (needs a trap and another card). Trap and boon are cards as well; the boss isn't.
CharacterDef duelist() {
  CharacterDef c = brawler();
  const auto call = [](const char* id, const char* what) { return once(id, calls(EffectKind::Summon, what), .2f); };
  AbilityDef ogre = call("ogre", "ogre"), judge = call("judge", "judge"), boon;
  ogre.needs = {"imp"}, ogre.effects[0].tribute = true, judge.needs = {"trap", "card"};
  c.abilities[Skill] = call("imp", "imp"), c.more[Skill] = {ogre, judge};
  ThingDef snare = thing("snare"), slab = thing("slab");
  snare.group = "trap", snare.limit = 5, snare.life = 60, snare.trigger = .5f, snare.arm = .1f, snare.effects = {effect(EffectKind::AreaBurst, .2f)}, snare.effects[0].range = 0;
  slab.radius = .9f, slab.health = 28, slab.arm = .1f, slab.life = 60, slab.fuse = .01f, slab.lingers = 6, slab.limit = 3;
  slab.effects = {effect(EffectKind::AreaBurst)}, slab.effects[0].range = 0, slab.effects[0].radius = 2.5f, slab.effects[0].knockback = 10, slab.effects[0].damage = 4;
  c.things = {snare, slab};
  c.abilities[Skill2] = once("snare", calls(EffectKind::Place, "snare"), .2f);
  Effect draws; draws.kind = EffectKind::Aid, draws.cards = 2, draws.shield = 10, draws.pack = true;
  c.abilities[Skill3] = once("boon", draws, .2f);
  c.abilities[Ult] = once("boss", calls(EffectKind::Summon, "boss"), 30);
  c.abilities[Ult].warmup = 30, c.abilities[Ult].early = {"imp", "any"};
  AbilityDef hop = once("hop", effect(EffectKind::Dash), 3), leap = hop;
  hop.castTime = .3f, hop.effects[0].range = 5, hop.effects[0].duration = .3f, hop.effects[0].toAim = hop.effects[0].over = true, hop.from = AbilityDef::From::ToCard;
  leap.id = "leap", leap.castTime = .6f, leap.effects[0].range = 6, leap.effects[0].duration = .5f, leap.effects[0].toAim = leap.effects[0].over = true, leap.from = AbilityDef::From::OffCard;
  leap.effects.push_back(effect(EffectKind::AreaBurst, .55f)), leap.effects[1].range = 0, leap.effects[1].radius = 2, leap.effects[1].damage = 10;
  c.more[Dash] = {hop, leap};
  c.abilities[Attack] = once("throw", effect(EffectKind::Projectile), .3f);
  c.abilities[Attack].effects[0].range = 9, c.abilities[Attack].effects[0].speed = 18;
  c.grow.thing = "slab", c.grow.cooldown = 1;
  c.pack = 3;
  c.deck.cards = {{"imp", 8, 3}, {"ogre", 9, 1}, {"judge", 10, 1}, {"snare", 24, 2}, {"boon", 32, 2}};
  c.deck.start[Skill] = 5, c.deck.start[Skill2] = 3, c.deck.start[Skill3] = 2, c.deck.every = 2, c.deck.offer = 6, c.deck.decide = 3, c.deck.copies = 4, c.deck.most = 14;
  for (AbilityDef* a : {&c.abilities[Skill], &c.more[Skill][0], &c.more[Skill][1], &c.abilities[Skill2], &c.abilities[Skill3]}) a->found = 5;
  return c;
}
std::vector<CharacterDef> table() {
  CharacterDef imp = beast(30), ogre = beast(30), judge = beast(30), boss = beast(30, true);
  imp.id = "imp", ogre.id = "ogre", judge.id = "judge", ogre.health = 90;
  for (CharacterDef* b : {&imp, &ogre, &judge, &boss}) b->abilities[Attack].effects[0].damage = .01f, b->abilities[Attack].effects[0].knockback = 0;
  return {duelist(), brawler(), imp, ogre, judge, boss};
}
// Puts exactly these cards into the hand.
void hold(Rig& r, std::vector<uint8_t> cards) {
  Fighter& f = const_cast<Fighter&>(r.me());
  f.hand = std::move(cards);
  for (int s = Skill; s < kInputSlots; ++s) for (uint8_t& n : f.bag[s]) n = 0;
  for (const uint8_t c : f.hand) ++f.bag[c / kCarried][c % kCarried];
  for (int s = Skill; s < kInputSlots; ++s) if (!r.w.owns(f, s, f.pick[s])) for (int i = 0; i < r.w.def(0).choices(s); ++i) if (r.w.owns(f, s, i)) f.pick[s] = uint8_t(i);
}
bool holds(const Rig& r) {                                  // the hand and the bag tell the same, and every card is in the deck
  const Fighter& f = r.me();
  int n = 0;
  for (int s = Skill; s < kInputSlots; ++s) for (int i = 0; i < kCarried; ++i) n += f.bag[s][i];
  for (const uint8_t c : f.hand) if (f.bag[c / kCarried][c % kCarried] != std::count(f.hand.begin(), f.hand.end(), c) || std::count(f.library.begin(), f.library.end(), c) < std::count(f.hand.begin(), f.hand.end(), c)) return false;
  return n == int(f.hand.size());
}
TEST(cards, a_deck_is_drafted_and_drawn) {
  std::set<std::vector<uint8_t>> decks;
  for (uint32_t seed = 1; seed < 40; ++seed) {
    World w(flat(), table(), seed);
    w.addFighter(0, 0, Brain::Human, {0, 0});
    w.addFighter(1, 1, Brain::Dummy, {8, 0});
    const Fighter& f = w.fighters()[0];
    CHECK(f.library.size() == 10 && f.hand.size() == 4 && f.pile.size() == 6);
    int monsters = 0, plain = 0;
    for (const uint8_t c : f.library) { monsters += c / kCarried == Skill; CHECK(std::count(f.library.begin(), f.library.end(), c) <= 4); }
    for (const uint8_t c : f.hand) plain += c == 8;
    CHECK(monsters == 5 && plain > 0);                      // somebody to call at once
    decks.insert(f.library);
  }
  CHECK(decks.size() > 20);
  Rig r(flat(), table(), 1, {0, 0}, Brain::Dummy, {8, 0});
  CHECK(holds(r));
  int drew = 0;
  for (int i = 0; i < 60 * 9; ++i) r.step(), drew += count(r.w, EventKind::Drew);
  CHECK(drew == 1 && r.me().hand.size() == 5 && holds(r));  // no more than fit
  // What was used comes back once the pile is empty.
  const std::vector<uint8_t> deck = r.me().library;
  r.in.aim = {3, 0};
  for (int i = 0; i < 60 * 60; ++i) {
    for (const int s : {int(Skill), int(Skill2), int(Skill3)}) r.in.hold[s] = i / 20 % 3 == (s == Skill ? 0 : s - 2);
    r.step();
    drew += count(r.w, EventKind::Drew);
    if (i % 60 == 0) { CHECK(holds(r)); }
  }
  CHECK(drew > 8 && r.me().library.size() >= deck.size());
  const std::vector<uint8_t> grown = r.me().library;
  r.w.restart(), r.step(2);
  CHECK(r.me().library == grown && r.me().hand.size() == 4);                    // the deck lasts for the whole match
}
TEST(cards, new_cards_are_chosen) {
  Rig r(flat(), table(), 1, {0, 0}, Brain::Dummy, {8, 0});
  for (int i = 0; i < 300 && !r.me().offered(); ++i) r.step();
  CHECK(r.me().offered());
  const uint8_t second = r.me().offer[1];
  CHECK(r.me().offer[0] != second && r.me().offer[1] != r.me().offer[2]);
  const size_t before = r.me().library.size();
  r.in.draft = true, r.in.turn = 1, r.step(), r.in.turn = 0;
  CHECK(r.me().marked == 1);
  r.step(5);
  CHECK(r.me().library.size() == before);
  r.in.draft = false, r.step();
  CHECK(count(r.w, EventKind::Drafted) == 1 && r.me().library.size() == before + 1 && r.me().library.back() == second && r.me().pile.back() == second && !r.me().offered());
  for (int i = 0; i < 60 * 7 && !r.me().offered(); ++i) r.step();
  const uint8_t first = r.me().offer[0];
  r.step(60 * 3 + 5);                                       // nobody chose
  CHECK(!r.me().offered() && r.me().library.back() == first);
  r.step(60 * 60 * 2);
  CHECK(r.me().library.size() <= 14);
}
TEST(cards, cards_are_used_up_and_ask_for_their_price) {
  Rig r(flat(), table(), 1, {-4, 0}, Brain::Dummy, {8, 0});
  r.in.aim = {-1, 0};
  hold(r, {24});
  r.tap(Skill), r.step(10);
  CHECK(r.w.creatures(0, false) == 0);                      // not without the card
  hold(r, {9, 8});
  CHECK(!r.w.affords(r.me(), Skill, 1));
  const_cast<Fighter&>(r.me()).pick[Skill] = 1;
  r.tap(Skill), r.step(20);
  CHECK(r.w.creatures(0, false) == 0 && r.me().hand.size() == 2);   // an ogre needs an imp
  const_cast<Fighter&>(r.me()).pick[Skill] = 0;
  r.tap(Skill), r.step(60);
  CHECK(r.w.creatures(0, false) == 1 && std::count(r.me().hand.begin(), r.me().hand.end(), 8) == 0);
  CHECK(r.w.choice(r.me(), Skill) == 1 && r.w.affords(r.me(), Skill, 1));
  const vec2 at = r.w.creature(0, false)->pos;
  r.tap(Skill);
  CHECK(count(r.w, EventKind::Tribute) == 1 && count(r.w, EventKind::Expired) == 0 && count(r.w, EventKind::Summoned) == 1);
  CHECK(r.w.creatures(0, false) == 1 && r.w.def(r.w.creature(0, false)->def).id == "ogre" && glm::distance(at, r.w.creature(0, false)->pos) < .6f);

  r.step(30);
  hold(r, {10, 24});
  CHECK(!r.w.affords(r.me(), Skill, 2));                    // no trap out there yet, and the card it plays doesn't count
  r.tap(Skill2), r.step(30);
  CHECK(r.w.things().size() == 1 && !r.w.affords(r.me(), Skill, 2));
  hold(r, {10, 32});
  CHECK(r.w.affords(r.me(), Skill, 2));
  r.tap(Skill);
  CHECK(count(r.w, EventKind::Discarded) == 1 && count(r.w, EventKind::Gone) == 1 && r.me().hand.empty() && r.w.creatures(0, false) == 2);

  hold(r, {32}); const_cast<Fighter&>(r.me()).pile = {8, 8, 8};
  r.step(60);
  r.tap(Skill3);
  CHECK(count(r.w, EventKind::Drew) == 2 && r.me().shield == 10 && r.w.creature(0, false)->shield == 10);
}
TEST(cards, up_to_three_creatures) {
  Rig r(flat(), table(), 1, {-4, 0}, Brain::Dummy, {8, 0});
  CHECK(r.w.fighters().size() == 2 + 4);
  for (int i = 0; i < 4; ++i) { hold(r, {8}); r.in.aim = {-1, float(i) - 2}; r.tap(Skill); CHECK(count(r.w, EventKind::Expired) == (i == 3)); r.step(40); }
  CHECK(r.w.creatures(0, false) == 3 && !r.w.creature(0, true));
}
TEST(cards, sacrifices_call_the_boss_early) {
  Rig r(flat(), table(), 1, {-4, 0}, Brain::Dummy, {8, 0});
  r.in.aim = {-1, 0};
  const float full = r.me().cooldown[Ult];
  CHECK(full > 25 && !r.w.ready(r.me(), Ult));
  hold(r, {8}), r.tap(Skill), r.step(40);
  CHECK(!r.w.ready(r.me(), Ult));                           // two are asked for
  r.tap(Ult), r.step(20);
  CHECK(!r.w.creature(0, true));
  hold(r, {8}), r.tap(Skill), r.step(40);
  CHECK(r.w.ready(r.me(), Ult) && r.w.sooner(r.me(), Ult));
  const float left = r.me().cooldown[Ult];
  r.tap(Ult);
  CHECK(count(r.w, EventKind::Tribute) == 2 && r.w.creature(0, true) && r.w.creatures(0, false) == 0);
  NEAR(r.me().cooldown[Ult], left - World::kStep, .01);     // the bar goes on filling
  r.step(30);
  const_cast<Fighter&>(r.me()).cooldown[Ult] = 0;
  hold(r, {8}), r.tap(Skill), r.step(40), hold(r, {8}), r.tap(Skill), r.step(40);
  r.tap(Ult);
  CHECK(r.w.creatures(0, false) == 2 && r.me().cooldown[Ult] > 25);        // a full bar costs nobody
}
TEST(cards, a_thrown_card_grows_and_carries) {
  Rig r(flat(), table(), 1, {-4, 0}, Brain::Dummy, {.8f, 0});
  r.in.aim = {4, 0};
  const auto grown = [&] { int n = 0; for (int i = 0; i < 40 && !n; ++i) { r.in.hold[Attack] = i == 0, r.in.grow = i > 10; r.step(); n += count(r.w, EventKind::Grown); } r.in.grow = false; return n; };
  CHECK(grown() == 1 && r.w.things().size() == 1);
  if (r.w.things().empty()) return;
  const Thing first = r.w.things()[0];
  CHECK(first.level == 1 && r.w.projectiles().empty());
  const float health = r.foe().health;
  const vec2 foe = r.foe().pos;
  r.step(12);
  CHECK(health - r.foe().health > 3.9f);                    // whoever is near is pushed away
  r.step(15);
  CHECK(glm::distance(foe, r.foe().pos) > .5f);
  // Space near it leads onto it, over whatever is between, and costs no cooldown.
  r.in.aim = first.pos;
  r.step();
  CHECK(r.me().foothold == first.id && r.w.ability(r.me(), Dash).id == "hop");
  r.tap(Dash);
  CHECK(r.me().up() && r.me().dashing && r.me().cooldown[Dash] == 0);
  int landed = 0;
  for (int i = 0; i < 25; ++i) r.step(), landed += count(r.w, EventKind::Perched);
  CHECK(landed == 1 && r.me().perch == first.id && r.me().lift == 1 && glm::distance(r.me().pos, first.pos) < 1e-3f);
  r.in.move = {-1, 0}, r.step(20);
  CHECK(glm::distance(r.me().pos, first.pos) < 1e-3f);      // nobody walks up there
  CHECK(r.w.ability(r.me(), Dash).id == "leap");
  r.in.move = {0, 0}, r.in.aim = r.foe().pos;
  const float then = r.foe().health;
  r.tap(Dash), r.step(45);
  CHECK(r.me().perch == 0 && !r.me().up() && r.me().health == 100);
  NEAR(then - r.foe().health, 10, 1e-3);
  CHECK(glm::distance(r.me().pos, r.foe().pos) < 3);
}
TEST(cards, storeys_make_it_higher_and_blows_bring_it_down) {
  std::vector<CharacterDef> defs = table();
  Rig r(flat(), defs, 1, {-4, 0}, Brain::Dummy, {8, 7});
  Fighter& me = const_cast<Fighter&>(r.me());
  const auto grow = [&] { for (int i = 0; i < 200; ++i) { r.in.hold[Attack] = i % 40 == 0, r.in.grow = i % 40 > 11; r.step(); if (count(r.w, EventKind::Grown)) break; } r.in.grow = r.in.hold[Attack] = false; r.step(5); };
  r.in.aim = {-1, 0};
  for (int level = 1; level <= 3; ++level) { grow(); CHECK(r.w.things().size() == 1 && r.w.things()[0].level == level); }
  if (r.w.things().empty()) return;
  r.in.aim = r.w.things()[0].pos;
  r.tap(Dash), r.step(30);
  CHECK(me.lift == 3);
  r.in.aim = {30, 0};
  const vec2 from = me.pos;
  r.tap(Dash), r.step(45);
  NEAR(glm::distance(from, me.pos), 8, .1);                 // two storeys more, two metres farther
  // On the card nothing on the ground reaches him, and it breaks under blows. Then he simply stands on the ground, unhurt.
  World w(flat(), defs, 3);
  w.addFighter(0, 0, Brain::Human, {-3, 0});
  w.addFighter(1, 1, Brain::Human, {5, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].aim = {3, 0}, in[1].aim = {-3, 0};
  for (int i = 0; i < 40 && w.things().empty(); ++i) in[0].hold[Attack] = i == 0, in[0].grow = i > 12, w.step(in, 2);
  CHECK(w.things().size() == 1);
  if (w.things().empty()) return;
  in[0].grow = false, in[0].aim = w.things()[0].pos, w.step(in, 2);
  in[0].hold[Dash] = true, w.step(in, 2), in[0].hold[Dash] = false;
  for (int i = 0; i < 25; ++i) w.step(in, 2);
  CHECK(w.fighters()[0].up());
  int broke = 0;
  for (int i = 0; i < 60 * 3 && !broke; ++i) {
    in[1].aim = w.fighters()[0].pos, in[1].move = glm::distance(w.fighters()[1].pos, in[1].aim) > 1.6f ? vec2(-1, 0) : vec2(0), in[1].hold[Attack] = glm::distance(w.fighters()[1].pos, in[1].aim) < 1.8f;
    if (!w.things().empty()) { CHECK(w.fighters()[0].health == 100); }
    w.step(in, 2), broke += gone(w, 2);
  }
  CHECK(broke == 1);
  in[1].hold[Attack] = false, w.step(in, 2);
  CHECK(!w.fighters()[0].up() && w.fighters()[0].perch == 0);
}
// With the numbers of the game: once a card was always gone before the next one could grow.
TEST(cards, the_real_orsin_can_stack_them) {
  std::vector<CharacterDef> defs = shipped();
  std::rotate(defs.begin(), std::find_if(defs.begin(), defs.end(), [](const CharacterDef& d) { return d.id == "orsin"; }), defs.end());
  std::string err;
  CHECK(link(defs, err) && defs[0].id == "orsin");
  Rig r(flat(), defs, 1, {-4, 0}, Brain::Dummy, {8, 7});
  r.in.aim = {-1, 0};
  int most = 0;
  std::vector<int> grown;
  for (int i = 0; i < 400; ++i) {
    r.in.hold[Attack] = i % 40 == 0, r.in.grow = i % 40 > 11 && i % 40 < 30;
    r.step();
    if (count(r.w, EventKind::Grown)) grown.push_back(i);
    for (const Thing& t : r.w.things()) most = std::max(most, int(t.level));
  }
  CHECK(most == 3 && grown.size() == 3 && grown[1] - grown[0] >= 150);
}
// Whatever goes off a second time can be saved in between. Once a world in which the ultimate of the first fighter did wasn't accepted.
TEST(items, what_is_still_to_come_can_be_saved) {
  std::vector<CharacterDef> defs = shipped();
  ShopDef shop;
  std::string err;
  CHECK(link(defs, err) && loadShop(VOR_ASSETS "/items.json", shop, err));
  int again = 0;
  for (int who = 0; who < int(defs.size()); ++who) {
    if (defs[size_t(who)].summon.life > 0) continue;
    for (const char* id : {"car_battery", "borrowed_hour"}) for (int slot = Skill; slot < kInputSlots; ++slot) {
      World w(flat(), defs, 5, shop);
      w.addFighter(who, 0, Brain::Human, {-2, 0}), w.addFighter(0, 1, Brain::Human, {1, 0});
      w.market(Market::Open), w.seat();
      Input in[2];
      in[0].aim = {1, 0}, in[1].aim = {-2, 0};
      while (w.phase() == Phase::Countdown) w.step(in, 2);
      const int item = shop.find(id);
      if (item < 0) break;
      in[0].order = buying(item), w.step(in, 2), in[0].order = 0, w.step(in, 2);
      if (shop.items[size_t(item)].imbue) in[0].order = imbuing(0, slot), w.step(in, 2), in[0].order = 0, w.step(in, 2);
      Fighter& me = const_cast<Fighter&>(w.fighters()[0]);
      std::fill(std::begin(me.cooldown), std::end(me.cooldown), 0.f), me.rage = 100, me.health = 1;
      for (int i = 0; i < 130; ++i) {
        in[0].hold[slot] = i < 8;
        w.step(in, 2);
        again += count(w, EventKind::ItemSprung);
        if (i % 3) continue;
        World copy = w;
        if (!copy.load(w.save()) || copy.checksum() != w.checksum()) { std::printf("  %s, %s, key %d\n", defs[size_t(who)].id.c_str(), id, slot); CHECK(false); break; }
      }
    }
  }
  CHECK(again > 20);
}
TEST(cards, sacrifices_go_by_kind) {
  auto cast = table();
  cast[2].summon.kind = "beast", cast[3].summon.kind = "warden", cast[4].summon.kind = "beast";
  cast[0].more[Skill][1].needs = {"warden"}, cast[0].abilities[Ult].early = {"warden", "any"};
  Rig r(flat(), cast, 1, {-4, 0}, Brain::Dummy, {8, 0});
  r.in.aim = {-1, 0};
  hold(r, {8, 10}), const_cast<Fighter&>(r.me()).pick[Skill] = 0, r.tap(Skill), r.step(40);
  CHECK(r.w.creatures(0, false) == 1 && !r.w.affords(r.me(), Skill, 2));   // an imp is no warden
  hold(r, {9, 10}), const_cast<Fighter&>(r.me()).pick[Skill] = 1, r.tap(Skill), r.step(40);
  CHECK(r.w.creatures(0, false) == 1 && r.w.affords(r.me(), Skill, 2));    // the ogre took the imp's place, and is one
  CHECK(!r.w.sooner(r.me(), Ult));                                          // one creature can't pay twice
  hold(r, {8, 10}), const_cast<Fighter&>(r.me()).pick[Skill] = 0, r.tap(Skill), r.step(40);
  CHECK(r.w.creatures(0, false) == 2 && r.w.sooner(r.me(), Ult));
  hold(r, {10}), r.tap(Skill), r.step(5);
  CHECK(r.w.creatures(0, false) == 2);
  bool ogre = false;
  for (const Fighter& f : r.w.fighters()) ogre |= f.owner == 0 && f.act != Act::Dead && r.w.def(f.def).id == "ogre";
  CHECK(!ogre);                                                             // the warden went, not the imp
}
TEST(cards, stones_burst_when_they_are_killed) {
  for (const bool killed : {true, false}) {
    auto cast = table();
    Effect burst = effect(EffectKind::AreaBurst);
    burst.range = 0, burst.radius = 3, burst.damage = 15;
    cast[2].summon.falls = {burst}, cast[2].summon.life = 2;
    Rig r(flat(), cast, 1, {-4, 0}, Brain::Dummy, {-1, 0});
    r.in.aim = {-1, 1};
    hold(r, {8}), r.tap(Skill), r.step(30);
    const Fighter* imp = r.w.creature(0, false);
    CHECK(imp);
    if (!imp) return;
    const float before = r.foe().health;
    if (killed) const_cast<Fighter*>(imp)->health = 0;
    r.step(killed ? 2 : 60 * 3);
    CHECK(!r.w.creature(0, false));
    CHECK(killed ? before - r.foe().health > 14.5f : before - r.foe().health < 1);  // time running out does nothing
  }
}
TEST(cards, wounds_and_moths_help_each_other) {
  // Fire hurts somebody who bleeds more.
  float hurt[2];
  for (const int bleeding : {0, 1}) {
    CharacterDef c = brawler();
    Effect cut = effect(EffectKind::AreaBurst), fire = cut;
    cut.range = fire.range = 0, cut.radius = fire.radius = 5, cut.damage = 0, fire.damage = 10, fire.wounded = 1;
    if (bleeding) cut.bleed = .01f, cut.bleedTime = 5; else cut.slow = .1f, cut.slowTime = 5;
    c.abilities[Skill] = once("cut", cut, 1), c.abilities[Skill2] = once("fire", fire, 1);
    Rig r(flat(), {c, brawler()}, 1, {-1, 0}, Brain::Dummy, {1, 0});
    r.tap(Skill), r.step(30);
    const float before = r.foe().health;
    r.tap(Skill2), r.step(20);
    hurt[bleeding] = before - r.foe().health;
  }
  NEAR(hurt[0], 10, .1); NEAR(hurt[1], 20, .1);
}
TEST(cards, bad_decks) {
  const std::string good = slurp(VOR_ASSETS "/characters/orsin.json");
  const auto with = [&](const std::string& a, const std::string& b) {
    std::string s = good;
    const size_t at = s.find(a);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? s : s.replace(at, a.size(), b);
  };
  rejects(true, with("\"start\": {", "\"strat\": {"), "strat");
  rejects(true, with("\"hand\": 5", "\"hand\": 0"), "hand");
  rejects(true, with("\"from\": \"to_card\"", "\"from\": \"nowhere\""), "from");
  rejects(true, with("\"call_ashmoth\": 3", "\"call_nobody\": 3"), "call_nobody");
}
// ---- pieces: orders, squares, shots that come back
CharacterDef maud() {
  std::vector<CharacterDef> c(1);
  std::string err;
  CHECK(loadCharacter(VOR_ASSETS "/characters/maud.json", c[0], err) && link(c, err));
  for (auto* list : {&c[0].more[Skill2], &c[0].more[Skill3]}) for (AbilityDef& a : *list) a.warmup = 0;
  for (AbilityDef& a : c[0].abilities) a.warmup = 0;
  c[0].health = 200;
  return c[0];
}
// Press and let go, then wait until the piece stands.
void setDown(Rig& r, int slot, vec2 at) { r.in.aim = at; r.tap(slot); r.step(100); }
int checks(const Rig& r) { for (const Status& s : r.foe().lasting) if (r.w.lasting(s.kind).id == "check") return s.stacks; return 0; }
int seen(Rig& r, EventKind k, int steps) { int n = 0; while (steps-- > 0) r.step(), n += count(r.w, k); return n; }

TEST(pieces, squares_lie_on_the_diagonals_and_go_out) {
  Rig r(flat(), maud(), {-4, 0}, Brain::Dummy, {8, 8});
  setDown(r, Skill, {0, 0});
  CHECK(r.w.things().size() == 1 && r.w.boards().size() == 1 && r.hits == 0);
  if (r.w.boards().size() != 1) return;
  const Board b = r.w.boards()[0];
  int open = 0;
  for (int n = 0; n < Board::kCells; ++n) if (b.has(n)) { ++open; const vec2 c = b.cell(n) - b.pos; NEAR(std::abs(c.x), std::abs(c.y), 1e-4); }
  CHECK(open == 8);
  // Whoever stands on one is hurt once, is in check, and the square is gone.
  Rig q(flat(), maud(), {-4, 0}, Brain::Dummy, {1.15f, 1.15f});
  setDown(q, Skill, {0, 0});
  CHECK(q.hits == 1 && q.w.boards().size() == 1);
  CHECK(checks(q) == 1);
  int left = 0;
  for (int n = 0; n < Board::kCells && !q.w.boards().empty(); ++n) left += q.w.boards()[0].has(n);
  CHECK(left == 7);
  r.step(60 * 6);
  CHECK(r.w.boards().empty() && r.w.things().size() == 1);          // the light goes, the piece stays
}
TEST(pieces, squares_end_at_walls) {
  ArenaDef a = flat();
  a.walls.push_back({{1.7f, 1.7f}, {.5f, .5f}});
  Rig r(a, maud(), {-4, 0}, Brain::Dummy, {8, 8});
  setDown(r, Skill, {0, 0});
  int open = 0;
  if (!r.w.boards().empty()) for (int n = 0; n < Board::kCells; ++n) open += r.w.boards()[0].has(n);
  CHECK(open == 6 || open == 7);
}
TEST(pieces, an_order_moves_one_and_strikes_on_the_way) {
  Rig r(flat(), maud(), {-4, -4}, Brain::Dummy, {3, -4});
  setDown(r, Skill, {0, -4});
  CHECK(r.w.piece(r.me(), {0, 0}) == nullptr);                        // a new one takes a moment, too
  r.step(60);
  const float before = r.foe().health;
  r.in.aim = {6, -4};
  r.in.grow = true;
  CHECK(seen(r, EventKind::Ordered, 1) == 1);
  r.in.grow = false;
  CHECK(r.w.things()[0].ride > 0);
  r.step(40);
  NEAR(r.w.things()[0].pos.x, 6, .05);
  CHECK(r.foe().health < before && checks(r) >= 1);
  CHECK(r.w.piece(r.me(), {0, 0}) == nullptr);                        // it has to wait
  r.in.grow = true;
  CHECK(seen(r, EventKind::Ordered, 30) == 0);
  r.in.grow = false;
  r.step(60 * 4);
  CHECK(r.w.piece(r.me(), {0, 0}) != nullptr);
  // Never further than it can go, nor through a wall.
  const vec2 to = r.w.bound(r.w.things()[0], {-13, -4});
  CHECK(glm::distance(to, r.w.things()[0].pos) < 8.01f);
}
TEST(pieces, a_quick_step_makes_them_ready_sooner) {
  Rig r(flat(), maud(), {-4, -4}, Brain::Dummy, {8, 8});
  setDown(r, Skill, {0, -4});
  r.step(60);
  r.in.aim = {4, -4};
  r.in.grow = true, r.step(), r.in.grow = false;
  r.step(40);
  const float rest = r.w.things()[0].rest;
  r.in.move = {-1, 0};
  r.tap(Dash);
  r.step(2);
  CHECK(r.w.things()[0].rest < rest - .9f && r.w.things()[0].rest > 0);
}
TEST(pieces, the_eighth_pawn_is_promoted) {
  Rig r(flat(), maud(), {-4, 0}, Brain::Dummy, {1, 0});
  r.in.hold[Attack] = true;
  std::vector<std::string> fx;
  for (int i = 0; i < 60 * 8 && fx.size() < 9; ++i) { r.step(); for (const Event& e : r.w.events()) if (e.kind == EventKind::EffectFired && e.fighter == 0) fx.push_back(e.fx); }
  CHECK(fx.size() == 9);
  for (size_t i = 0; i < fx.size(); ++i) CHECK(fx[i] == (i == 7 ? "pawn_promoted" : "pawn"));
}
TEST(pieces, the_second_press_rides_and_shakes_everything_off) {
  ArenaDef a = flat();
  a.walls.push_back({{0, 0}, {.5f, 6}});
  Rig r(a, maud(), {-3, 0}, Brain::Dummy, {3, 0});
  r.in.aim = {3, 0};
  r.tap(Skill2);
  r.step(40);
  CHECK(r.me().shield > 0 && r.w.ability(r.me(), Skill2).id == "marshal_leap");
  r.tap(Skill2);
  r.step(70);
  CHECK(r.me().pos.x > 1 && r.hits >= 1);                             // over the wall and down on them
  CHECK(r.w.ability(r.me(), Skill2).id == "marshal");
  r.step(30);
  r.tap(Skill2);
  CHECK(r.me().castSlot != Skill2 && r.w.wait(r.me(), Skill2) > 3);     // both share one cooldown
}
TEST(pieces, towers_pin_bounce_and_stay) {
  ArenaDef a = flat();
  a.walls.push_back({{5, 0}, {.5f, 9}});
  Rig r(a, maud(), {-2, 0}, Brain::Dummy, {1.5f, .75f});
  r.in.aim = {4, 0};
  r.tap(Skill3);
  int bounced = 0, rooted = 0;
  for (int i = 0; i < 110; ++i) r.step(), bounced += count(r.w, EventKind::Bounced), rooted += r.foe().rooted > 0;
  CHECK(bounced >= 2 && rooted > 20 && r.hits >= 1);
  CHECK(r.w.projectiles().empty() && r.w.things().size() == 2);
  for (const Thing& t : r.w.things()) CHECK(r.w.kind(t).id == "tower");
  CHECK(r.w.blocked(r.w.things()[0].pos - vec2(0, 2), r.w.things()[0].pos + vec2(0, 2), .1f));
  r.step(60 * 6);
  CHECK(r.w.things().empty());
}
TEST(pieces, the_second_press_splits_the_towers) {
  Rig r(flat(), maud(), {-6, 0}, Brain::Dummy, {8, 8});
  r.in.aim = {4, 0};
  r.tap(Skill3);
  r.step(45);
  CHECK(r.w.projectiles().size() == 2);
  r.tap(Skill3);
  r.step(20);
  CHECK(r.w.projectiles().size() == 2);
  float up = 0, down = 0;
  for (const Projectile& p : r.w.projectiles()) { up = std::max(up, p.vel.y), down = std::min(down, p.vel.y); CHECK(std::abs(p.vel.x) < 1e-2f); }
  CHECK(up > 5 && down < -5);
}
TEST(pieces, the_queen_strikes_in_eight_directions_and_ends_it) {
  Rig r(flat(), maud(), {-6, 0}, Brain::Dummy, {3.75f, 0});
  r.in.aim = {0, 0};
  r.tap(Ult);
  int widest = 0, slams = 0;
  for (int i = 0; i < 150; ++i) {
    r.step(), slams += count(r.w, EventKind::Detonated);
    for (const Board& b : r.w.boards()) { int n = 0; for (int k = 0; k < Board::kCells; ++k) n += b.has(k); widest = std::max(widest, n); }
  }
  CHECK(slams == 1 && widest == 32 && r.hits == 1);                    // out on the third square of a line, struck once
  CHECK(!r.w.things().empty());
  // Two more orders, then she only stands there until her time is over.
  int orders = 0;
  for (int i = 0; i < 60 * 9; ++i) { r.in.aim = {i % 200 < 100 ? -4.f : 4.f, 4}; r.in.grow = i % 20 < 10; r.step(); orders += count(r.w, EventKind::Ordered); }
  CHECK(orders == 2);
  r.in.grow = false;
  r.step(60 * 5);
  CHECK(r.w.things().empty());
}
TEST(pieces, bad_pieces) {
  const std::string good = slurp(VOR_ASSETS "/characters/maud.json");
  const auto with = [&](const std::string& a, const std::string& b) { std::string s = good; const size_t at = s.find(a); CHECK(at != std::string::npos); return at == std::string::npos ? s : s.replace(at, a.size(), b); };
  const auto rejects = [&](const std::string& text, const char* word) {
    CharacterDef c;
    std::string err;
    const bool bad = !loadCharacter(temp(text), c, err);
    if (!bad || err.find(word) == std::string::npos) std::printf("  wanted %s, got: %s\n", word, err.c_str());
    CHECK(bad && err.find(word) != std::string::npos);
  };
  rejects(with("\"lines\": 4", "\"lines\": 5"), "lines");
  rejects(with("\"reach\": 2", "\"reach\": 9"), "reach");
  rejects(with("\"rank\": 0", "\"rnak\": 0"), "rnak");
  rejects(with("\"bounces\": 3", "\"bounces\": -1"), "bounces");
  rejects(with("\"arm\": 0.25", "\"arm\": 0"), "arm");
}
TEST(things, forms_wear_off) {
  CharacterDef c = brawler(), wolf = brawler();
  wolf.id = "wolf", wolf.hidden = true, wolf.health = c.health * 2, wolf.speed = 8;
  c.abilities[Ult] = once("turn", calls(EffectKind::Become, "wolf"), 3);
  c.abilities[Ult].effects[0].lasts = 2;
  wolf.abilities[Ult] = once("back", calls(EffectKind::Become, "test"), 1);
  wolf.abilities[Skill].id = "bite";
  Rig r(flat(), {c, wolf}, 0, {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Skill);
  r.step(30);
  const float left = r.me().cooldown[Skill];
  CHECK(left > 0);
  r.tap(Ult);
  CHECK(r.me().def == 1 && r.me().self == 0 && r.w.ability(r.me(), Skill).id == "bite" && r.me().cooldown[Skill] == 0);
  NEAR(r.me().health, 200, 1e-3);                      // the same share of health
  NEAR(r.me().form, 2, .05);
  r.step(60 * 2 + 10);
  CHECK(r.me().def == 0 && r.me().form == 0);
  NEAR(r.me().health, 100, 1e-3);
  CHECK(r.me().cooldown[Skill] == 0 && r.me().cooldown[Ult] > 2.5f);   // cooldowns went on meanwhile, the change itself starts now
  r.tap(Ult); r.step(60);
  CHECK(r.me().def == 0);
  r.step(120);
  r.in.hold[Attack] = true;                            // a button that stays down goes on attacking in the other form
  r.tap(Ult); r.step(60);
  CHECK(r.me().def == 1 && r.me().castSlot == Attack);
}
TEST(things, the_hush_is_tough_and_feeds) {
  const auto defs = shipped();
  const auto who = [&](const char* id) { for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return i; return size_t(0); };
  for (const int type : {0, 1}) {
    NEAR(defs[who("hush")].resist[type], .4, 1e-4);
    NEAR(defs[who("hush")].leech[type], .3, 1e-4);
    CHECK(defs[who("hask")].resist[type] == 0 && defs[who("hask")].leech[type] == 0);     // only while he is the wolf
    CharacterDef wolf = brawler(), foe = brawler();
    for (CharacterDef* c : {&wolf, &foe}) c->health = 200, c->abilities[Attack].effects[0].damage = 50, c->abilities[Attack].effects[0].type = DamageType(type);
    wolf.resist[type] = .4f, wolf.leech[type] = .3f;
    Rig r(flat(), {wolf, foe}, 1, {0, 0}, Brain::Dummy, {1.8f, 0});
    const_cast<Fighter&>(r.me()).health = 100;
    r.tap(Attack), r.step(30);
    NEAR(r.foe().health, 150, 1e-3);
    NEAR(r.me().health, 115, 1e-3);
    const_cast<Fighter&>(r.me()).health = 190;
    r.step(60), r.tap(Attack), r.step(30);
    NEAR(r.me().health, 200, 1e-3);                     // never more than all of it
  }
}
TEST(things, light_marks_and_shields_hold) {
  CharacterDef c = brawler(), prey = brawler();
  c.beam = {6, .3f, .1f};
  Effect aid; aid.kind = EffectKind::Aid, aid.shield = 12, aid.shieldTime = 5;
  prey.abilities[Skill] = once("guard", aid);
  World w(flat(), {c, prey}, 7);
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(1, 1, Brain::Human, {1.8f, 0});
  while (w.phase() == Phase::Countdown) w.step({});
  Input in[2];
  in[0].aim = {1.8f, 0}, in[1].aim = {0, 0}, in[1].hold[Skill] = true;
  for (int i = 0; i < 34; ++i) w.step(in, 2);
  CHECK(w.fighters()[1].lit == 2 && w.fighters()[1].shield == 12);
  for (int i = 0; i < 120; ++i) w.step(in, 2);
  CHECK(w.fighters()[1].lit == 10);                    // a stack every 0.25 s
  in[0].hold[Attack] = true;
  int hits = 0, broke = 0;
  float dealt = 0;
  for (int i = 0; i < 25 && !hits; ++i) { w.step(in, 2); hits += count(w, EventKind::Hit), broke += count(w, EventKind::ShieldBroke); for (const Event& e : w.events()) if (e.kind == EventKind::Hit) dealt += e.amount; }
  CHECK(hits == 1 && broke == 1);
  NEAR(dealt, 21, 1e-3);                               // a tenth more for every stack, and 0.5% more because it is magic
  NEAR(w.fighters()[1].health, 91, 1e-3);
}

// ---- Hask: the dark, his cameras, and what light does for him. Always with several opponents, because one of them is easily right by accident.
struct Night {
  World w;
  std::vector<Input> in;
  static World world(ArenaDef a, const std::vector<vec2>& foes) {
    World w(std::move(a), shipped(), 7);
    w.addFighter(5, 0, Brain::Human, {0, 0});
    for (size_t i = 0; i < foes.size(); ++i) w.addFighter(0, int(i) + 1, Brain::Human, foes[i]);
    return w;
  }
  Night(std::vector<vec2> foes, ArenaDef a = flat()) : w(world(std::move(a), foes)), in(foes.size() + 1) {
    in[0].aim = {10, 0};
    for (size_t i = 0; i < foes.size(); ++i) in[i + 1].aim = foes[i] * 2.f;                // everybody looks away
    while (w.phase() == Phase::Countdown) w.step(in.data(), int(in.size()));
  }
  void step(int n = 1) { while (n-- > 0) w.step(in.data(), int(in.size())); }
  void tap(int slot) { in[0].hold[slot] = true; step(3); in[0].hold[slot] = false; step(); }
  const Fighter& me() const { return w.fighters()[0]; }
  const Fighter& foe(int i) const { return w.fighters()[size_t(i)]; }
  bool sees(int i) const { return w.canSee(me(), foe(i)); }
  void light(int i, int stacks) { const_cast<Fighter&>(foe(i)).lasting = std::vector<Status>(stacks > 0 ? 1 : 0, Status{Lit, stacks, 3, 3, 1, 0, -1, .5f}); const_cast<Fighter&>(foe(i)).lit = stacks; }
};
Wall slab(vec2 at, vec2 half) { Wall w; w.center = at, w.half = half, w.height = 3; return w; }
TEST(night, only_the_light_shows_them) {
  ArenaDef a = flat();
  a.walls.push_back(slab({5, 1.6f}, {.3f, .3f}));
  Night r({{8, 0}, {0, 5}, {-1.6f, 0}, {12.5f, 0}, {8, 2.6f}}, a);
  CHECK(r.sees(1) && !r.sees(2) && r.sees(3) && !r.sees(4) && !r.sees(5));            // in the light, beside it, close behind, too far away, behind a wall
  for (int i = 1; i <= 5; ++i) CHECK(r.w.canSee(r.foe(i), r.me()) || i == 5);         // the dark is only his
  r.in[0].aim = {0, 10}, r.step(30);
  CHECK(!r.sees(1) && r.sees(2) && r.sees(3));
}
TEST(night, everybody_in_the_light_collects_stacks) {
  Night r({{5, 0}, {8, .8f}, {-4, 0}});
  r.step(60 * 5);
  CHECK(r.foe(1).lit == r.foe(2).lit && std::abs(r.foe(1).lit - 20) <= 2 && r.foe(3).lit == 0);      // four a second
  r.in[0].aim = {-10, 0}, r.step(20);
  const int left = r.foe(1).lit;
  r.step(60 * 6);
  CHECK(r.foe(1).lit == left - 2 && r.foe(2).lit == left - 2 && r.foe(3).lit > 20);   // and one is lost every three seconds
  float stunned = 0;
  for (int i = 0; i < 60 * 12; ++i) r.step(), stunned = std::max(stunned, r.foe(3).stunned);
  CHECK(stunned > .5f);
}
TEST(night, runs_from_whoever_is_lit_behind_him) {
  Night r({{-4, 0}, {4, 0}});
  const auto speed = [&](vec2 way) { r.in[0].move = way, r.step(20); const float v = glm::length(r.me().vel); r.in[0].move = {0, 0}; return v; };
  const float plain = speed({0, 1});
  NEAR(plain, r.w.def(5).speed, .05);
  r.light(2, 5), r.step();                                                             // the one in front is lit anyway
  CHECK(r.me().hasted <= 0);
  r.light(1, 1), r.step(2);
  CHECK(r.me().hasted > 0);
  r.light(1, 3);
  const float fast = speed({0, -1});
  CHECK(fast > plain * 1.2f);
  NEAR(fast, r.w.def(r.w.defCount() > 0 ? r.w.def(5).abilities[Ult].effects.front().index : 0).speed, .1);      // as fast as the wolf
  r.in[0].aim = {-10, 0}, r.step(60);                                                 // now the other one is behind him, and lit as well
  CHECK(r.me().hasted > 0);
  r.light(2, 0);
  r.step(40);
  CHECK(r.me().hasted <= 0);
}
TEST(night, vivid_cameras_show_and_light_everybody) {
  ArenaDef a = flat();
  a.walls.push_back(slab({-3, 0}, {.3f, 3}));                                          // between him and them
  Night r({{-8, 1}, {-8, -1}, {-8, 5.5f}, {8, 0}}, a);
  const_cast<Fighter&>(r.me()).pos = {-4, 0}, r.in[0].aim = {-10, 0};
  for (int n = 0; n < 2; ++n) { r.step(20); r.tap(Skill2); r.step(90); }               // two of them side by side
  CHECK(r.w.things().size() == 2);
  const_cast<Fighter&>(r.me()).pos = {0, 0}, r.in[0].aim = {0, 10}, r.step(30);
  for (int i = 1; i <= 4; ++i) r.light(i, 0);
  r.step(60);
  for (int i = 1; i <= 4; ++i) CHECK(!r.sees(i) && r.foe(i).lit == 0);                 // cameras alone show nothing in the arena
  const auto press = [&] { const bool was = r.me().vivid; r.tap(Skill3); for (int i = 0; i < 60 && r.me().vivid == was; ++i) r.step(); CHECK(r.me().vivid != was); };
  press(), r.step(30);
  const int early = r.foe(1).lit;
  const float health = r.foe(1).health;
  CHECK(r.sees(1) && r.sees(2) && !r.sees(3) && !r.sees(4));
  CHECK(r.w.litUp(0, r.foe(1).pos) && !r.w.litUp(1, r.foe(1).pos) && !r.w.litUp(0, r.foe(3).pos));
  r.step(60 * 20);                                                                     // it stays on for as long as he likes
  const int rate = int(r.w.kind(r.w.things().front()).glare.rate);
  CHECK(std::abs(r.foe(1).lit - early - 20 * rate) <= 1 && std::abs(r.foe(2).lit - r.foe(1).lit) <= 1);      // however many cameras see them
  CHECK(r.foe(3).lit == 0 && r.foe(4).lit == 0 && r.foe(1).health == health);
  press(), r.step(30);
  const int late = r.foe(1).lit;
  CHECK(!r.sees(1) && !r.sees(2) && !r.w.litUp(0, r.foe(1).pos));
  r.step(60 * 6);
  CHECK(r.foe(1).lit < late);
  press();
  r.in[0].aim = {10, 0}, r.step(20);
  CHECK(!r.w.litUp(0, {-1.5f, 5}));
  const_cast<Fighter&>(r.me()).pos = {4, 5}, r.in[0].aim = {-10, 5}, r.step(20), r.tap(Skill2), r.step(90);
  CHECK(r.w.things().size() == 3 && r.w.vivid(r.w.things().back()) && r.w.litUp(0, {-1.5f, 5}));      // one that is set up later is on from the start
}
TEST(night, no_light_reaches_a_glider_up_high) {
  Night r({{5, 0}});
  Fighter& up = const_cast<Fighter&>(r.foe(1));
  for (int i = 0; i < 120; ++i) up.height = 12, r.step();
  CHECK(r.foe(1).lit == 0);
  up.height = 0;
  r.step(60);
  CHECK(r.foe(1).lit > 0);
}
TEST(night, three_cameras_one_after_another) {
  Night r({{8, 8}});
  for (int n = 0; n < 4; ++n) {                                                         // the fourth has to wait
    r.in[0].aim = {n == 1 ? -10.f : 10.f, n == 2 ? 10.f : 0.f}, r.step(10), r.tap(Skill2), r.step(60);
    CHECK(int(r.w.things().size()) == std::min(n + 1, 3));
  }
  CHECK(r.me().stock[Skill2] < 1);
}
TEST(night, light_on_everybody_charges_the_ultimate) {
  Night r({{-6, 3}, {-6, -3}, {-6, 0}});
  const BeamDef& b = r.w.def(5).beam;
  NEAR(r.w.charging(r.me()), b.idle, 1e-6);
  float before = r.me().cooldown[Ult];
  r.step(60);
  NEAR(before - r.me().cooldown[Ult], b.idle, .01);
  r.light(1, 10);
  const float one = r.w.charging(r.me());
  r.light(2, 10), r.light(3, 10);
  NEAR(one, b.idle + 10 * b.charge, 1e-5);
  NEAR(r.w.charging(r.me()), b.idle + 30 * b.charge, 1e-5);
  r.light(1, 39), r.light(2, 39), r.light(3, 39);
  NEAR(r.w.charging(r.me()), b.most, 1e-5);
  before = r.me().cooldown[Ult];
  r.step(30);
  NEAR(before - r.me().cooldown[Ult], b.most * .5f, .02);
  CHECK(r.w.charging(r.foe(1)) == 1);
}
TEST(night, mistakes_in_the_file) {
  const std::string good = slurp(VOR_ASSETS "/characters/hask.json");
  CharacterDef c;
  std::string err;
  CHECK(loadCharacter(temp(good), c, err));
  const auto swap = [&](const std::string& from, const std::string& to, const char* names) {
    std::string bad = good;
    const size_t at = bad.find(from);
    CHECK(at != std::string::npos);
    if (at == std::string::npos) return;
    bad.replace(at, from.size(), to);
    CharacterDef d;
    std::string why;
    const bool read = loadCharacter(temp(bad), d, why);
    CHECK(!read && why.find(names) != std::string::npos);
    if (read || why.find(names) == std::string::npos) std::printf("  %s: %s\n", names, why.c_str());
  };
  swap("\"length\": 8.5", "\"length\": 0", "glare.length");
  swap("\"halfAngle\": 40", "\"halfAngle\": 400", "glare.halfAngle");
  swap("\"rate\": 1", "\"rates\": 2", "rates");
  swap("\"halfAngle\": 80", "\"angle\": 80", "chased");
}

// ---- lasting effects
// Somebody whose blow does nothing but put lasting effects on others, against somebody who just stands there.
struct Curse : Rig {
  static CharacterDef with(std::vector<Apply> apply, std::vector<LastingDef> own) {
    CharacterDef c = brawler();
    c.health = 1000;
    c.lasting = std::move(own);
    Effect& e = c.abilities[Attack].effects[0];
    e.damage = 0, e.apply = std::move(apply);
    return c;
  }
  Curse(std::vector<Apply> apply, std::vector<LastingDef> own = {}) : Rig(flat(), with(std::move(apply), std::move(own)), {0, 0}, Brain::Dummy, {1.8f, 0}) {}
  void blow() { while (me().castSlot >= 0 || me().cooldown[Attack] > 0) step(); tap(Attack); for (int i = 0; i < 20 && !struck(); ++i) step(); }
  bool struck() const { return std::any_of(w.events().begin(), w.events().end(), [](const Event& e) { return e.kind == EventKind::Hit && e.fx != "bleed"; }); }
};
TEST(lasting, stacks_add_up_and_end_together) {
  Curse r({{"bleed", -1, 1, 4, 2}});
  int told = 0;
  for (int n = 1; n <= 8; ++n) {
    r.blow();
    for (const Event& e : r.w.events()) if (e.kind == EventKind::Afflicted) {
      ++told;
      CHECK(e.fx == "bleed" && e.other == 1 && e.fighter == 0 && e.amount == float(n));
    }
    CHECK(r.w.stacks(r.foe(), Bleed) == n);                                      // there is no limit
    CHECK(r.foe().lasting.size() == 1);
    if (!r.foe().lasting.empty()) NEAR(r.foe().lasting[0].left, 4, .02);         // renewed by every blow
  }
  CHECK(told == 8);
  const float before = r.foe().health;
  r.step(60 * 4 - 2);
  CHECK(r.w.stacks(r.foe(), Bleed) == 8);
  r.step(4);
  CHECK(r.foe().lasting.empty());
  NEAR(before - r.foe().health, 8 * 2 * 4, 8.1);                                 // eight stacks of two a second for four seconds, give or take one bite
}
TEST(lasting, others_only_get_renewed_or_wear_off_one_by_one) {
  Curse r({{"slow", -1, 1, 1.5f, .3f}, {"lit", -1, 3}});
  r.blow();
  NEAR(r.foe().slowAmount, .3, 1e-6);
  r.blow();
  NEAR(r.foe().slowAmount, .3, 1e-6);                                            // slows of the same kind don't add up
  CHECK(r.foe().lit == 6 && r.w.stacks(r.foe(), Slow) == 1);
  r.step(92);
  CHECK(r.foe().slowed == 0 && r.foe().slowAmount == 0);
  for (int left = 5; left >= 0; --left) {                                        // one stack every three seconds
    int steps = 0;
    while (r.foe().lit > left && steps < 200) r.step(), ++steps;
    CHECK(steps <= 181);
    CHECK(r.foe().lit == left);
  }
  CHECK(r.foe().lasting.empty());
}
TEST(lasting, whoever_is_rooted_cannot_walk) {
  LastingDef nailed;
  nailed.id = "nailed", nailed.time = .8f, nailed.root = true;
  Curse r({{"nailed", -1, 1, 0, 1, 1, true}}, {nailed});
  r.blow();
  const vec2 at = r.me().pos;
  CHECK(r.me().rooted > 0);
  r.in.move = {0, 1};
  r.tap(Dash);
  r.step(20);
  CHECK(glm::distance(r.me().pos, at) < .2f);
  r.step(60);
  CHECK(r.me().rooted == 0 && glm::distance(r.me().pos, at) > 1);
}
TEST(lasting, characters_bring_their_own) {
  LastingDef rot;
  rot.id = "rot", rot.most = 3, rot.time = 2, rot.slow = .1f, rot.frail = .5f;
  LastingDef zeal;
  zeal.id = "zeal", zeal.most = 4, zeal.good = true, zeal.haste = .1f, zeal.boost = .25f;
  Curse r({{"rot", -1, 2}, {"zeal", -1, 1, 0, 1, 1, true}}, {rot, zeal});
  r.blow();
  CHECK(r.w.lasting(r.foe().lasting.at(0).kind).id == "rot" && r.w.lasting(r.me().lasting.at(0).kind).id == "zeal");   // one for them, the other for himself
  NEAR(r.foe().slowAmount, .2, 1e-6);
  NEAR(r.foe().frail, 1, 1e-6);
  NEAR(r.me().haste, .1, 1e-6);
  r.blow();
  NEAR(r.foe().slowAmount, .3, 1e-6);
  NEAR(r.me().boost, .5, 1e-6);
  CHECK(r.foe().boost == 0 && r.me().slowAmount == 0);
  // A stun from the list stops whatever they do, like any other.
  LastingDef daze;
  daze.id = "daze", daze.stun = true, daze.time = .5f;
  Curse s({{"daze"}}, {daze});
  s.blow();
  NEAR(s.foe().stunned, .5, .02);
  s.step(32);
  CHECK(s.foe().stunned == 0);
}
TEST(lasting, some_only_come_now_and_then) {
  Apply cut{"bleed", -1, 1, 1, 1, .3f};
  LastingDef tally;
  tally.id = "tally", tally.most = 99, tally.time = 600;
  cut.what = "tally", cut.time = 0;
  Curse r({cut}, {tally});
  for (int i = 0; i < 60; ++i) r.blow(), r.step(4);
  const int got = r.foe().lasting.empty() ? 0 : r.foe().lasting[0].stacks;
  CHECK(got > 8 && got < 30);
}
TEST(lasting, forty_in_the_light_are_a_stun) {
  Curse r({{"lit", -1, 14}});
  r.blow(), r.blow();
  CHECK(r.foe().lit == 28 && r.foe().stunned == 0);
  r.blow();
  CHECK(r.foe().lit == 40 && r.foe().lasting.size() == 2);
  NEAR(r.foe().stunned, 2, .02);
  r.blow();                                                                      // nothing is added or renewed meanwhile
  CHECK(r.foe().lit == 40 && r.foe().stunned < 2 - .4f);
  const float left = r.foe().stunned;
  r.step(int(left * 60) - 2);
  CHECK(r.foe().lit == 40 && r.foe().stunned > 0);
  r.step(4);
  CHECK(r.foe().lit == 0 && r.foe().stunned == 0 && r.foe().lasting.empty());   // both end together
  r.blow();
  CHECK(r.foe().lit == 14);                                                      // and it starts from the beginning
}
TEST(lasting, light_lets_in_more_magic) {
  for (const DamageType type : {DamageType::Physical, DamageType::Magical})
    for (const int stacks : {0, 1, 40}) {
      CharacterDef c = Curse::with({}, {});
      c.abilities[Attack].effects[0].damage = 100, c.abilities[Attack].effects[0].type = type;
      Rig r(flat(), c, {0, 0}, Brain::Dummy, {1.8f, 0});
      if (stacks) const_cast<Fighter&>(r.foe()).lasting = {Status{Lit, stacks, 3, 3, 1, 0, -1, .5f}};
      const float before = r.foe().health;
      r.tap(Attack);
      for (int i = 0; i < 30 && r.foe().health >= before; ++i) r.step();
      NEAR(before - r.foe().health, 100 * (1 + (type == DamageType::Magical ? .005f * float(stacks) : 0.f)), .01);
    }
}
TEST(lasting, unknown_ones_are_reported) {
  std::vector<CharacterDef> defs{Curse::with({{"sneezing"}}, {})};
  std::string error;
  CHECK(!link(defs, error) && error.find("sneezing") != std::string::npos);
  const auto copy = [](const Rig& r) { World w = r.w; return w; };
  Curse r({{"bleed", -1, 2}});
  r.blow();
  World a = copy(r), b = copy(r);
  for (int i = 0; i < 30; ++i) a.step({});
  CHECK(b.load(a.save()) && a.checksum() == b.checksum() && b.stacks(b.fighters()[1], Bleed) == 2);    // they travel with the world
}

// ---- hearing
CharacterDef mole() { CharacterDef c = brawler(); c.id = "mole", c.blind = true; return c; }
TEST(damage, weapons_are_physical_and_abilities_magical) {
  int weapons = 0, others = 0;
  for (const CharacterDef& c : shipped()) {
    const auto all = [&](const std::vector<Effect>& list, DamageType type) {
      for (const Effect& e : list) {
        if (e.damage <= 0 && e.burn <= 0 && e.bleed <= 0) continue;
        CHECK(e.type == type);
        ++(type == DamageType::Physical ? weapons : others);
      }
    };
    for (int s = 0; s < SlotCount; ++s)
      for (int i = 0; i < c.choices(s); ++i) {
        const DamageType type = (s == Attack || s == AltAttack) && (c.summon.life <= 0 || c.id == "vesna_fly") && !(s == Attack && (c.id == "phase" || c.id == "aldane")) ? DamageType::Physical : DamageType::Magical;     // Phase shoots radiation, there is no weapon in the sleeves of Aldane, and a fly stings like the one that is flown
        all(c.ability(s, i).effects, type), all(c.ability(s, i).raged, type);
      }
    for (const ThingDef& t : c.things) all(t.effects, DamageType::Magical);
    all(c.summon.falls, DamageType::Magical);
  }
  CHECK(weapons >= 10 && others >= 20);
}
TEST(damage, bonus_and_resist_count_for_their_own_type) {
  CharacterDef me = brawler(), foe = brawler();
  me.abilities[Attack].effects[0].type = DamageType::Physical;
  me.bonus[size_t(DamageType::Physical)] = .5f, foe.resist[size_t(DamageType::Magical)] = .4f;
  Rig r(flat(), {me, foe}, 1, {0, 0}, Brain::Dummy, {1.5f, 0});
  const auto next = [&](int slot) {
    r.tap(slot);
    for (int i = 0; i < 60; ++i) {
      for (const Event& e : r.w.events()) if (e.kind == EventKind::Hit) return e;
      r.step();
    }
    return Event{};
  };
  const Event blow = next(Attack);
  CHECK(blow.type == DamageType::Physical);
  NEAR(blow.amount, 15, 1e-3);
  r.step(60);
  const Event shot = next(Skill);
  CHECK(shot.type == DamageType::Magical);
  NEAR(shot.amount, 6, 1e-3);
}
TEST(damage, wounds_and_fire_keep_the_type) {
  CharacterDef c = brawler();
  Effect& cut = c.abilities[Attack].effects[0];
  cut.type = DamageType::Physical, cut.damage = 0, cut.bleed = 2, cut.bleedTime = 2;
  c.abilities[Skill].effects[0] = effect(EffectKind::Lob);
  Effect& fire = c.abilities[Skill].effects[0];
  fire.damage = 0, fire.speed = 20, fire.range = 6, fire.radius = 1.5f, fire.burn = 2, fire.burnDamage = 4;
  for (const int slot : {int(Attack), int(Skill)}) {
    Rig r(flat(), c, {0, 0}, Brain::Dummy, {1.5f, 0});
    r.tap(slot);
    int hits = 0;
    for (int i = 0; i < 150; ++i) {
      for (const Event& e : r.w.events()) if (e.kind == EventKind::Hit && e.amount > 0) { ++hits; CHECK(e.type == (slot == Attack ? DamageType::Physical : DamageType::Magical)); }
      r.step();
    }
    CHECK(hits >= 3);
  }
}
TEST(damage, files_can_say_otherwise) {
  const std::string path = std::string(VOR_TEST_TMP) + "/typed.json";
  const auto with = [&](const std::string& effect, const std::string& top) {
    std::ofstream(path) << R"({"id":"t","name":"T","model":"m",)" << top << R"("abilities":{
      "attack":{"id":"a","name":"A","clip":"attack","cooldown":1,"castTime":0.2,"effects":[{"kind":"melee_cone","range":2,"halfAngle":40,"damage":5)" << effect << R"(}]},
      "skill":{"id":"s","name":"S","clip":"cast","cooldown":1,"castTime":0.2,"effects":[{"kind":"area_burst","radius":2,"damage":5,"type":"physical"}]},
      "dash":{"id":"d","name":"D","clip":"dash","cooldown":1,"castTime":0.2,"effects":[{"kind":"dash","range":3,"duration":0.2}]}}})";
  };
  CharacterDef c;
  std::string error;
  with(R"(,"type":"magical")", R"("bonus":{"physical":0.1},"resist":{"physical":0.2,"magical":-0.3},)");
  CHECK(loadCharacter(path, c, error));
  if (!error.empty()) std::printf("  %s\n", error.c_str());
  CHECK(c.abilities[Attack].effects[0].type == DamageType::Magical && c.abilities[Skill].effects[0].type == DamageType::Physical);
  NEAR(c.bonus[0], .1, 1e-6); NEAR(c.bonus[1], 0, 1e-6); NEAR(c.resist[0], .2, 1e-6); NEAR(c.resist[1], -.3, 1e-6);
  for (const auto& [effect, top] : {std::pair<std::string, std::string>{R"(,"type":"holy")", ""}, {"", R"("resist":{"fire":0.2},)"}, {"", R"("resist":{"magical":2},)"}}) {
    with(effect, top), error.clear();
    CharacterDef bad;
    CHECK(!loadCharacter(path, bad, error) && !error.empty());
  }
}
// ---- items
namespace {
ShopDef shelf() { ShopDef s; std::string err; if (!loadShop(VOR_ASSETS "/items.json", s, err)) { ++failures; std::printf("  %s\n", err.c_str()); } return s; }
// Two brawlers next to each other. Everything is free, and `give` hands an item over at once.
struct Bench {
  static CharacterDef armed(CharacterDef c) { for (Effect& e : c.abilities[Attack].effects) e.type = DamageType::Physical; return c; }
  World w;
  Input in[2];
  std::vector<Event> seen;
  Bench(vec2 foe = {-3.5f, 0}, CharacterDef c = brawler(), ShopDef s = shelf()) : w(flat(), {armed(std::move(c))}, 7, std::move(s)) {
    w.addFighter(0, 0, Brain::Human, {-5, 0}), w.addFighter(0, 1, Brain::Human, foe);
    w.market(Market::Open);
    in[0].aim = foe, in[1].aim = {-5, 0};
    while (w.phase() == Phase::Countdown) w.step(in, 2);
  }
  void step(int n = 1) { while (n-- > 0) { w.step(in, 2); seen.insert(seen.end(), w.events().begin(), w.events().end()); } }
  void order(int who, uint8_t what) { in[who].order = what; step(); in[who].order = 0; step(); }
  int give(int who, const char* id) { const int i = w.shop().find(id); if (i < 0) { ++failures; std::printf("  no item %s\n", id); return 0; } order(who, buying(i)); CHECK(w.placeOf(at(who), i) >= 0); return w.placeOf(at(who), i); }
  void use(int who, int key = 0) { in[who].use[key] = true; step(); in[who].use[key] = false; step(); }
  void tap(int who, int slot, int after = 12) { in[who].hold[slot] = true; step(); in[who].hold[slot] = false; step(after); }
  const Fighter& at(int who) const { return w.fighters()[size_t(who)]; }
  int count(EventKind k) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k; })); }
  // What one attack or skill takes off the other.
  float blow(int who, int slot) { const float before = at(1 - who).health; tap(who, slot, 40); step(90); return before - at(1 - who).health; }
};
}

TEST(items, the_shipped_ones) {
  const ShopDef s = shelf();
  int tiers[kFused]{}, groups[kItemGroups]{}, keys = 0, waiting = 0, tricks = 0;
  std::set<Trick> kinds;
  for (const ItemDef& d : s.items) {
    ++tiers[d.tier - 1], ++groups[d.group];
    keys += d.power.when == When::Key, waiting += d.power.exists() && d.power.when != When::Key;
    if (d.trick.kind != Trick::None) ++tricks, kinds.insert(d.trick.kind);
    CHECK(d.group != 1 || !d.best.empty());                // the shop says when these pay off
    CHECK(d.power.cooldown > 0 && (d.about.empty() || d.about.back() == '.'));
    CHECK(d.about.empty() == (!d.power.exists() && d.trick.kind == Trick::None && !d.twice));      // plain numbers explain themselves
  }
  CHECK(s.items.size() == 80 && tricks == 33 && kinds.size() == 33);
  CHECK(groups[0] == 26 && groups[1] == 23 && groups[2] == 31);
  CHECK(tiers[0] == 16 && tiers[1] == 23 && tiers[2] == 17 && tiers[3] == 12 && tiers[4] == 12);
  CHECK(std::count_if(s.items.begin(), s.items.end(), [](const ItemDef& d) { return d.imbue; }) == 9);
  CHECK(keys >= 8 && waiting >= 8);
  for (int t = 1; t < kTiers; ++t) CHECK(s.price[t] > s.price[t - 1]);
  std::vector<CharacterDef> none;
  ShopDef linked = s;
  std::string err;
  CHECK(link(linked, none, err));
  linked.items[0].from = "nothing";
  CHECK(!link(linked, none, err) && err.find("nothing") != std::string::npos);
}
// ---- fusions
TEST(items, what_can_be_fused) {
  ShopDef s = shelf();
  std::string err;
  CHECK(link(s, {}, err) && s.fused.size() == 12);
  std::set<Quest> quests;
  std::set<int> used;
  for (const int i : s.fused) {
    const ItemDef& d = s.items[size_t(i)];
    CHECK(d.tier == kFused && d.fuse.parts.size() == d.fuse.from.size() && d.fuse.parts.size() >= 2 && s.fused[size_t(d.fuse.place)] == i);
    quests.insert(d.fuse.quest);
    int all = 0;
    for (const int part : d.fuse.parts) {
      const ItemDef& p = s.items[size_t(part)];
      CHECK(used.insert(part).second && !p.imbue && p.tier <= kTiers);      // no item goes into two of them
      for (const int other : d.fuse.parts) CHECK(p.part != other);          // or one could not carry both
      all += s.value(part);
    }
    CHECK(s.value(i) == all && all >= 2500);
    CHECK(d.fuse.quest == Quest::Saved || d.fuse.quest == Quest::Ambush || d.fuse.about.find(std::to_string(int(d.fuse.amount))) != std::string::npos);
  }
  CHECK(quests.size() == 12);
}
namespace {
// Two players between whom the rounds pass quickly, with the shop open.
struct Forge {
  World w;
  Input in[2];
  std::vector<Event> seen;
  explicit Forge(Market m = Market::Rounds) : w(flat(), {Bench::armed(brawler())}, 7, rich()) {
    w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.3f, 0});
    w.market(m), w.playTo(9), w.opening(1);
    in[0].aim = {.3f, 0}, in[1].aim = {.3f, 5};
    shop();
  }
  static ShopDef rich() { ShopDef s = shelf(); s.start = 18000; return s; }
  void step(int n = 1) { while (n-- > 0) { w.step(in, 2); seen.insert(seen.end(), w.events().begin(), w.events().end()); } }
  void order(int who, uint8_t what) { in[who].order = what; step(); in[who].order = 0; step(); }
  void until(Phase p) { int n = 0; while (w.phase() != p && ++n < 60 * 20) step(); CHECK(w.phase() == p); }
  void shop() { until(Phase::Shop); }
  void fight() { for (int i = 0; i < 3 && w.phase() == Phase::Shop; ++i) for (int who : {0, 1}) if (!at(who).done && w.phase() == Phase::Shop) order(who, kDone); until(Phase::Fighting); }
  void win() { const int had = w.score(0); in[0].hold[Attack] = true; for (int i = 0; i < 60 * 60 && w.score(0) == had; ++i) in[0].aim = at(1).pos, in[0].move = glm::distance(at(0).pos, at(1).pos) > 1.2f ? glm::normalize(at(1).pos - at(0).pos) : vec2(0), step(); in[0].hold[Attack] = false, in[0].move = {0, 0}; CHECK(w.score(0) > had); }
  const Fighter& at(int who) const { return w.fighters()[size_t(who)]; }
  int id(const char* name) const { return w.shop().find(name); }
  int count(EventKind k) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k; })); }
};
}
TEST(items, fusing) {
  Forge f;
  const int bell = f.id("last_bell"), edge = f.id("gallows_edge"), toll = f.id("seventh_toll");
  CHECK(f.w.deal(f.at(0), bell) == Deal::Parts && f.w.price(f.at(0), bell) == 0);
  f.order(0, buying(bell));
  CHECK(f.w.placeOf(f.at(0), bell) < 0);                 // never for sale
  f.order(0, buying(f.id("worn_boots"))), f.order(0, buying(edge));
  f.fight(), f.win();
  CHECK(f.at(0).quests[f.w.shop().items[size_t(bell)].fuse.place] == 0);      // only counts with all of its parts
  f.shop();
  f.order(0, buying(toll));
  CHECK(f.w.parts(f.at(0), bell) && f.w.meant(f.at(0), edge) == bell && f.w.deal(f.at(0), bell) == Deal::Quest);
  f.fight(), f.win(), f.shop();
  CHECK(f.w.quest(f.at(0), bell) == 1 && f.count(EventKind::Quested) == 0 && f.w.deal(f.at(0), bell) == Deal::Quest);
  f.fight(), f.win();
  CHECK(f.w.quest(f.at(0), bell) == 2 && f.count(EventKind::Quested) == 1);
  CHECK(f.w.deal(f.at(0), bell) == Deal::Closed);        // only in the shop
  f.shop();
  CHECK(f.w.deal(f.at(0), bell) == Deal::Fine && f.w.deal(f.at(1), bell) == Deal::Parts);
  // A copy of the world carries all of that on.
  const std::vector<uint8_t> kept = f.w.save();
  const int gold = f.at(0).gold, place = f.w.placeOf(f.at(0), edge), worth = f.at(0).worth[place] + f.at(0).worth[f.w.placeOf(f.at(0), toll)];
  f.order(0, buying(bell));
  CHECK(f.at(0).gold == gold && f.w.placeOf(f.at(0), bell) == place && f.w.placeOf(f.at(0), edge) < 0 && f.w.placeOf(f.at(0), toll) < 0 && f.at(0).worth[place] == worth);
  CHECK(f.count(EventKind::Fused) == 1 && f.w.quest(f.at(0), bell) == 0 && f.w.deal(f.at(0), bell) == Deal::Owned);
  const uint64_t after = f.w.checksum();
  CHECK(f.w.load(kept) && f.w.deal(f.at(0), bell) == Deal::Fine);
  f.order(0, buying(bell));
  CHECK(f.w.checksum() == after);
  f.fight(), f.win(), f.shop();
  const int had = f.at(0).gold;
  CHECK(f.at(0).worth[place] == int(.6f * 5000));
  f.order(0, selling(place));
  CHECK(f.at(0).gold == had + 3000);
}
TEST(items, quests_count) {
  const auto progress = [](const char* item, std::initializer_list<const char*> parts, bool mine = true) {
    Forge f;
    const int who = mine ? 0 : 1;
    for (const char* p : parts) f.order(who, buying(f.id(p)));
    CHECK(f.w.parts(f.at(who), f.id(item)));
    f.fight();
    f.win();
    return f.w.quest(f.at(who), f.id(item));
  };
  CHECK(progress("stormcaller", {"thunder_nail", "hair_trigger"}) > 60);            // most of the health of the other one
  CHECK(progress("old_rampart", {"iron_ribs", "warded_cloak", "bitter_kettle"}, false) >= 99);
  CHECK(progress("winter_eclipse", {"black_sun", "frost_phial"}) < 40);              // the blows aren't magic
  CHECK(progress("long_verdict", {"endless_belt", "marksman"}) == 0);                // from close by
  CHECK(progress("undying_oath", {"grave_refusal", "field_dressing"}, false) == 1);
  CHECK(progress("heartwood", {"last_flask", "stubborn_root"}, false) >= 20);
}
TEST(items, fused_in_a_draft) {
  Forge f(Market::Draft);
  const int bell = f.id("last_bell");
  int rest = 0, rounds = 0;
  for (; rounds < 4; ++rounds) {
    for (const uint8_t c : f.at(0).choices) rest += c > 0 && f.w.shop().items[size_t(c - 1)].tier == kFused;
    f.fight(), f.win(), f.shop();
  }
  CHECK(rest == 0 && f.w.deal(f.at(0), bell) == Deal::Parts);      // it is never among the choices
  // With its parts and its quest done it is there besides what is chosen.
  World w(flat(), {Bench::armed(brawler())}, 7, shelf());
  w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.3f, 0});
  w.market(Market::Draft), w.playTo(3);
  const uint8_t items[kItems] = {uint8_t(f.id("worn_boots") + 1), uint8_t(f.id("seventh_toll") + 1), uint8_t(f.id("gallows_edge") + 1)}, none[kItems]{};
  float quests[kFusions]{};
  quests[w.shop().items[size_t(bell)].fuse.place] = 2;
  w.resume(3, 0, items, none, quests), w.opening(1);
  Input in[2];
  while (w.phase() != Phase::Shop) w.step(in, 2);
  const Fighter& a = w.fighters()[0];
  CHECK(w.deal(a, bell) == Deal::Fine);
  const auto order = [&](uint8_t what) { in[0].order = what, w.step(in, 2), in[0].order = 0, w.step(in, 2); };
  order(buying(bell));
  CHECK(w.placeOf(a, bell) == 2 && !a.items[1] && !a.done && w.deal(a, a.choices[0] - 1) != Deal::Closed);
  order(kDone);
  CHECK(w.placeOf(a, bell) == 2 && a.items[1] && !a.items[3]);
}
// Two fighters in a world with the things of fused items in it. The gunner's attack is a shot.
std::vector<CharacterDef> withRelics(CharacterDef c) {
  CharacterDef relics;
  std::string err;
  if (!loadCharacter(VOR_ASSETS "/characters/relics.json", relics, err)) { ++failures; std::printf("  %s\n", err.c_str()); }
  return {Bench::armed(std::move(c)), relics};
}
CharacterDef gunner() { CharacterDef c = brawler(); c.abilities[Attack].effects = {effect(EffectKind::Projectile)}; return c; }
struct Relics : Bench {
  Relics(vec2 foe = {-3.5f, 0}, CharacterDef c = brawler(), ArenaDef a = flat()) : Bench(foe, c) {
    w = World(std::move(a), withRelics(std::move(c)), 7, shelf());
    w.addFighter(0, 0, Brain::Human, {-5, 0}), w.addFighter(0, 1, Brain::Human, foe);
    w.market(Market::Open);
    while (w.phase() == Phase::Countdown) w.step(in, 2);
  }
  const Thing* thing(const char* id) const { for (const Thing& t : w.things()) if (!t.gone && w.kind(t).id == id) return &t; return nullptr; }
  int sprung(const char* id, int pick) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == EventKind::ItemSprung && e.fx == id && e.pick == pick; })); }
};
TEST(items, a_storm_follows) {
  Relics b;
  b.give(0, "stormcaller");
  b.tap(0, Attack, 20);
  CHECK(b.thing("relic_storm"));
  const float before = b.at(1).health;
  b.step(120);
  CHECK(b.at(1).health < before - 14);                   // standing below it is a mistake
  const float wide = b.thing("relic_storm")->extent.size;
  b.tap(0, Attack, 20);
  CHECK(b.thing("relic_storm")->extent.size > wide);
  b.in[1].move = {1, 0};
  b.step(100);
  const float away = b.at(1).health;          // at most two more
  CHECK(glm::distance(b.thing("relic_storm")->pos, b.at(1).pos) > 1 && b.thing("relic_storm")->pos.x > -3);
  b.step(150);
  CHECK(b.at(1).health > away - 20);                         // whoever runs gets away
}
TEST(items, the_bell_tolls) {
  Relics b;
  b.give(0, "last_bell");
  const float full = b.at(1).health;
  b.tap(0, Attack, 30), b.tap(0, Skill, 30);
  const float lost = full - b.at(1).health;
  CHECK(lost > 15 && b.sprung("last_bell", 1) == 0);
  b.step(300);
  CHECK(b.sprung("last_bell", 1) == 1);
  CHECK(full - b.at(1).health > lost + 4 && full - b.at(1).health < lost + 8);
}
TEST(items, a_second_self) {
  Relics b({-3.5f, 0}, gunner());
  b.give(0, "second_self");
  b.in[0].move = {0, 1};
  b.tap(0, Dash, 30);
  b.in[0].move = {0, 0};
  CHECK(b.thing("relic_self") && glm::distance(b.thing("relic_self")->pos, vec2(-5, 0)) < .1f);
  b.in[0].aim = b.at(1).pos;
  const float shot = b.blow(0, Attack);
  CHECK(shot > 13 && shot < 17);                         // from both sides
  const vec2 mine = b.at(0).pos, other = b.thing("relic_self")->pos;
  b.use(0);
  CHECK(glm::distance(b.at(0).pos, other) < .1f && glm::distance(b.thing("relic_self")->pos, mine) < .1f);
  b.step(300);
  CHECK(!b.thing("relic_self"));
  Relics fists({0, 0});
  fists.give(0, "second_self");
  fists.in[0].move = {1, 0};
  fists.tap(0, Dash, 50);                                // stands in front of them, the copy is left behind
  fists.in[0].move = {0, 0}, fists.in[0].aim = {0, 0};
  while (fists.at(0).pos.x < -1.2f) fists.in[0].move = {1, 0}, fists.step();
  fists.in[0].move = {0, 0};
  fists.in[0].aim = fists.at(1).pos;
  const float hit = fists.blow(0, Attack);
  CHECK(hit > 13 && hit < 17);                           // it has come along for that
  CHECK(fists.count(EventKind::Hit) >= 2);
}
TEST(items, shots_come_off_walls) {
  ArenaDef a = flat();
  Wall wall, cover;
  wall.center = {-3, 4}, wall.half = {6, .5f}, cover.center = {-4, 0}, cover.half = {.3f, 1.5f};
  a.walls = {wall, cover};
  for (const bool has : {false, true}) {
    Relics b({-2.5f, 0}, gunner(), a);
    if (has) b.give(0, "long_verdict");
    b.in[0].aim = {-4, 3.5f};
    const float did = b.blow(0, Attack);
    CHECK(has ? did > 15 : did == 0);                    // around the corner
  }
}
TEST(items, an_oath_keeps_a_ghost) {
  for (const bool fights : {false, true}) {
    Relics b;
    b.give(0, "undying_oath");
    while (b.at(0).health > 1) b.tap(1, Attack, 30);
    CHECK(b.at(0).act != Act::Dead && b.w.ghostly(b.at(0)));
    b.tap(1, Attack, 30);
    CHECK(b.at(0).act != Act::Dead);                     // nothing hurts it
    for (int i = 0; i < 6 && fights; ++i) b.tap(0, Attack, 30);
    b.step(60 * 4);
    CHECK((b.at(0).act == Act::Dead) == !fights);
    if (!fights) continue;
    CHECK(b.at(0).health > 30 && b.sprung("undying_oath", 1) == 1 && !b.w.ghostly(b.at(0)));
    for (int i = 0; i < 40 && b.at(0).act != Act::Dead; ++i) b.tap(1, Attack, 30);
    CHECK(b.at(0).act == Act::Dead);                     // once a round
  }
}
TEST(items, a_ring_of_walls) {
  Relics b({-3.5f, 0});
  b.give(0, "old_rampart");
  b.use(0), b.step(30);
  b.in[1].move = {1, 0};
  b.step(150);
  CHECK(b.at(1).pos.x < .2f);                            // nobody gets out
  b.step(200);
  CHECK(b.at(1).pos.x > 2 && !b.thing("relic_rampart"));
}
TEST(items, a_heart_tree) {
  Relics b({-3, 2});
  b.give(0, "heartwood");
  b.tap(1, Attack, 30);
  b.in[0].aim = {-5, 3};
  b.use(0), b.step(200);
  CHECK(b.thing("relic_tree"));
  CHECK(b.count(EventKind::Sprung) >= 1 && b.at(1).health < b.w.most(b.at(1)));
  for (int i = 0; i < 12 && b.thing("relic_tree"); ++i) {
    b.in[1].aim = b.thing("relic_tree")->pos, b.in[1].move = glm::distance(b.thing("relic_tree")->pos, b.at(1).pos) > 1 ? b.thing("relic_tree")->pos - b.at(1).pos : vec2(0);
    b.tap(1, Attack, 30);
  }
  CHECK(!b.thing("relic_tree"));                         // it can be cut down
}
TEST(items, out_of_the_world) {
  ArenaDef a = flat();
  Wall wall;
  wall.center = {-1.5f, 0}, wall.half = {.5f, 9.8f};
  a.walls = {wall};
  Relics b({-3.5f, 0}, brawler(), a);
  b.give(0, "riftwalkers");
  b.use(0);
  b.in[0].move = {1, 0};
  const float foe = b.at(1).health, me = b.at(0).health;
  b.step(5);
  CHECK(!b.w.canSee(b.at(1), b.at(0)));
  b.tap(1, Attack, 20), b.in[0].hold[Attack] = true;
  b.step(60), b.in[0].hold[Attack] = false;
  CHECK(b.at(0).pos.x > -.5f && b.at(0).health >= me && b.at(1).health == foe);      // through the wall, and no blow either way
  b.use(0);
  CHECK(!b.w.walks(b.at(0)) && b.at(1).health < foe - 15 && b.w.canSee(b.at(0), b.at(0)));
}
TEST(items, a_black_sun) {
  Relics b;
  b.give(0, "winter_eclipse");
  b.tap(0, Skill, 30);
  CHECK(b.thing("relic_sun"));
  b.step(95);
  CHECK(b.at(1).stunned > 0);
  const float before = b.at(1).health;
  b.tap(0, Attack, 20);
  CHECK(before - b.at(1).health > 30 && b.at(1).stunned <= 0);      // the ice is gone
}
TEST(items, a_broken_hour) {
  Relics b;
  b.give(0, "broken_hour");
  b.tap(0, Skill, 30);
  CHECK(b.at(0).cooldown[Skill] > .6f);
  b.use(0);
  b.step(28);
  int casts = 0;
  for (int i = 0; i < 4; ++i) b.seen.clear(), b.tap(0, Skill, 46), casts += b.count(EventKind::CastStart);
  CHECK(casts == 4);
  b.step(60);
  CHECK(b.at(0).cooldown[Skill] > 4);                    // and then it has to be paid for
}
TEST(items, a_loaded_die) {
  Relics b({5, 5});
  b.give(0, "loaded_coin");
  int faces[7]{}, twice = 0;
  for (int i = 0; i < 60; ++i) {
    b.seen.clear();
    b.tap(0, Skill, 130);
    for (const Event& e : b.seen) if (e.kind == EventKind::ItemSprung && e.pick >= 1 && e.pick <= 6 && e.amount == 0) {
      ++faces[e.pick];
      if (e.pick == 6) twice += std::count_if(b.seen.begin(), b.seen.end(), [](const Event& x) { return x.kind == EventKind::EffectFired && x.fighter == 0; }) == 2;
    }
  }
  for (int f = 1; f <= 6; ++f) CHECK(faces[f] > 2);
  CHECK(twice == faces[6]);
}
TEST(items, a_doll) {
  Relics b({1, 3});
  b.give(0, "long_curse");
  b.in[0].aim = {-4, 0};
  b.use(0);
  CHECK(b.thing("relic_doll") && b.thing("relic_doll")->owner == 1);
  const float before = b.at(1).health;
  b.tap(0, Attack, 40);
  NEAR(before - b.at(1).health, 9.f * (1 + b.w.stats(b.at(0)).damage[1]), .1f);              // far out of reach
  b.step(60 * 7);
  CHECK(!b.thing("relic_doll"));
}
TEST(items, all_of_it_is_saved) {
  Relics b;
  for (const char* id : {"stormcaller", "second_self", "winter_eclipse", "long_curse", "undying_oath", "last_bell"}) b.give(0, id);
  b.tap(0, Dash, 20), b.in[0].aim = b.at(1).pos, b.in[0].move = {-1, 0}, b.step(10), b.use(0), b.tap(0, Attack, 20), b.tap(0, Skill, 20), b.use(0, 1);
  const std::vector<uint8_t> bytes = b.w.save();
  World other = b.w;
  for (int i = 0; i < 200; ++i) b.w.step(b.in, 2);
  CHECK(other.load(bytes));
  for (int i = 0; i < 200; ++i) other.step(b.in, 2);
  CHECK(other.checksum() == b.w.checksum());
}
TEST(items, bad_files_are_refused) {
  const std::string path = std::string(VOR_TEST_TMP) + "/shop.json";
  const auto reads = [&](const std::string& item, const char* mention) {
    std::ofstream(path) << R"({"items":[{"id":"a","name":"A","tier":1,"group":"body",)" << item << "}]}";
    ShopDef s;
    std::string err;
    const bool ok = loadShop(path, s, err);
    if (!mention) { CHECK(ok); return; }
    CHECK(!ok && err.find(mention) != std::string::npos);
  };
  reads(R"("stats":{"health":5})", nullptr);
  reads(R"("stats":{"helth":5})", "helth");
  reads(R"("tier":5,"stats":{"health":5})", "tier");
  reads(R"("about":"x")", "needs");
  reads(R"("power":{"when":"hit","cooldown":3})", "power");
  reads(R"("power":{"when":"sneeze","cooldown":3,"effects":[]})", "when");
  reads(R"("power":{"when":"dash","cooldown":3,"strike":{"damage":3}})", "strike");
  reads(R"("power":{"when":"key","cooldown":3,"bot":{"when":"near"},"effects":[{"kind":"summon","what":"x"}]})", "kind");
  reads(R"("power":{"when":"key","cooldown":3,"effects":[{"kind":"aid"}]})", "bot");
  reads(R"("trick":{"kind":"count","most":3})", "amount");
  reads(R"("trick":{"kind":"mirror","range":3})", "power");
  reads(R"("trick":{"kind":"expose","apply":[]})", "power");
  reads(R"("trick":{"kind":"giant","amount":0.01})", "most");
  reads(R"("trick":{"kind":"egg","start":0.5,"amount":4,"time":2,"most":0})", "most");
  reads(R"("trick":{"kind":"scars","most":1})", "most");
  reads(R"("trick":{"kind":"mark"})", "apply");
  reads(R"("trick":{"kind":"hex","range":9,"apply":[{"what":"stun","time":2}]})", "power");
  reads(R"("trick":{"kind":"hex","apply":[{"what":"stun","time":2}]},"power":{"when":"key","cooldown":3,"bot":{"when":"near"},"effects":[{"kind":"aid"}]})", "range");
  const auto lasting = [&](const char* one, const char* mention) {
    std::ofstream(path) << R"({"lasting":{"rot":{"weak":{"magical":0.01},)" << one << R"(}},"items":[{"id":"a","name":"A","tier":1,"group":"body","stats":{"health":5}}]})";
    ShopDef s;
    std::string err;
    const bool ok = loadShop(path, s, err);
    if (!mention) { CHECK(ok && !s.lasting.empty() && !s.lasting[0].limited()); return; }
    CHECK(!ok && err.find(mention) != std::string::npos);
  };
  lasting(R"("stacks":"any")", nullptr);
  lasting(R"("stacks":"many")", "stacks");
  lasting(R"("anchor":3)", "anchor");
  lasting(R"("stacks":101)", "stacks");
  lasting(R"("stacks":"any","full":{"what":"stun","time":1})", "full");
  reads(R"("imbue":{"damage":{"magical":0.2}})", nullptr);
  reads(R"("imbue":{"health":20})", "health");
  reads(R"("imbue":{},"power":{"when":"hurt","cooldown":3,"effects":[{"kind":"aid","heal":3}]})", "when");
}
TEST(items, numbers) {
  Bench b;
  const auto of = [&](const char* id) -> const Stats& { return b.w.shop().items[size_t(b.w.shop().find(id))].stats; };      // the numbers may change, what they do may not
  const float plain = b.blow(0, Attack), magic = b.blow(0, Skill);
  NEAR(plain, 10, .01); NEAR(magic, 10, .01);
  b.give(0, "whetstone"), b.give(0, "chipped_focus");
  const float sharp = 10 * (1 + of("whetstone").damage[0]), wise = 10 * (1 + of("chipped_focus").damage[1]);
  CHECK(sharp > 10 && wise > 10);
  NEAR(b.blow(0, Attack), sharp, .01); NEAR(b.blow(0, Skill), wise, .01);
  b.give(1, "iron_ribs");
  NEAR(b.blow(0, Attack), sharp * (1 - of("iron_ribs").resist[0]), .01); NEAR(b.blow(0, Skill), wise, .01);
  b.give(0, "tide_glass");
  b.tap(0, Skill, 0);
  NEAR(b.at(0).cooldown[Skill], 2 * (1 - of("tide_glass").cooldown), .02);
  b.step(60);
  b.tap(0, Dash, 0);
  NEAR(b.at(0).cooldown[Dash], 1 - of("tide_glass").dash, .02);
  Bench h;
  const float full = h.w.most(h.at(0));
  h.give(0, "thick_hide");
  NEAR(h.w.most(h.at(0)), full + 22, .01); NEAR(h.at(0).health, full + 22, .01);
  h.order(0, selling(0));
  NEAR(h.at(0).health, full, .01);
  // Lasting effects of your own last longer, those of others end sooner.
  for (const char* own : {"", "long_candle"}) for (const char* other : {"", "warded_cloak"}) {
    CharacterDef c = brawler();
    c.abilities[Skill].effects[0].slow = .3f, c.abilities[Skill].effects[0].slowTime = 2;
    Bench s({-3.5f, 0}, c);
    if (*own) s.give(0, own);
    if (*other) s.give(1, other);
    s.in[0].hold[Skill] = true;
    for (int i = 0; i < 60 && s.at(1).slowed <= 0; ++i) s.step();
    NEAR(s.at(1).slowed, 2 * (1 + (*own ? .15f : 0.f) - (*other ? .15f : 0.f)), .03);
  }
  // More attacks in the same time, and health back from each.
  const auto many = [](const char* id) { CharacterDef c = brawler(); c.health = 10000; Bench r({-3.5f, 0}, c); if (*id) r.give(0, id); r.in[0].hold[Attack] = true; r.step(400); return r.count(EventKind::CastStart); };
  CHECK(many("hair_trigger") > many("") * 1.1);
  Bench l;
  l.give(0, "butchers_hone");
  l.blow(1, Attack);
  const float hurt = l.at(0).health;
  const float dealt = l.blow(0, Attack);
  NEAR(l.at(0).health - hurt, dealt * .06f, .01);
}
TEST(items, max_ammo) {
  CharacterDef c = brawler();
  c.health = 10000;
  c.abilities[Attack] = once("gun", effect(EffectKind::Projectile), .2f);
  c.abilities[Attack].shells = 10, c.abilities[Attack].reload = 1;
  AbilityDef twin = c.abilities[Attack];
  twin.id = "twin", twin.shells = 2;
  c.more[Attack] = {twin};
  Bench b({-3.5f, 0}, c);
  const int pouch = b.w.shop().find("spare_pouch");
  CHECK(pouch >= 0 && b.at(0).shells == 10 && b.w.ammo(b.at(0), 0) == 10 && b.w.ammo(b.at(0), 1) == 2 && b.w.suits(b.at(0), pouch));
  b.give(0, "spare_pouch");
  CHECK(b.w.ammo(b.at(0), 0) == 14 && b.w.ammo(b.at(0), 1) == 3);          // rounded up
  CHECK(b.at(0).shells == 14 && b.at(0).magazine[1] == 3 && b.at(1).shells == 10);
  b.in[0].hold[Attack] = true;
  while (b.at(0).reload <= 0) b.step();
  CHECK(b.count(EventKind::EffectFired) == 14 && b.at(0).shells == 0);
  NEAR(b.at(0).reloadFor, b.w.reloadTime(b.at(0), 0), 1e-5);
  b.in[0].hold[Attack] = false;
  b.step(80);
  CHECK(b.at(0).shells == 14);
  b.order(0, selling(0));
  CHECK(b.at(0).shells == 10 && b.at(0).magazine[1] == 2);
  // Whoever fights with a sword has no use for it: a bot doesn't buy it, and no draft offers it.
  ShopDef low = shelf();
  low.draftTiers = {1, 2, 3, 1, 2, 3, 2};                        // there are none of the last tier
  World w(flat(), {brawler(), c}, 7, low);
  w.addFighter(0, 0, Brain::Bot, {-5, 0}), w.addFighter(1, 1, Brain::Bot, {5, 0});
  CHECK(!w.suits(w.fighters()[0], pouch) && w.suits(w.fighters()[1], pouch) && w.ammo(w.fighters()[0], 0) == 0);
  w.market(Market::Draft), w.playTo(100, .1f);
  int offered[2]{};
  for (int i = 0; i < 60 * 400; ++i) {
    w.step({});
    for (const Event& e : w.events()) if (e.kind == EventKind::ShopOpened)
      for (const Fighter& f : w.fighters()) for (const uint8_t n : f.choices) offered[f.id] += n && w.shop().items[size_t(n - 1)].stats.ammo > 0;
  }
  CHECK(offered[0] == 0 && offered[1] > 0);
}
TEST(items, keys_and_waits) {
  Bench b({0, 0});
  const int place = b.give(0, "throwing_hatchet");
  CHECK(b.w.keyed(b.at(0), 0) == place && b.w.keyed(b.at(0), 1) < 0);
  const float before = b.at(1).health;
  b.use(0);
  b.step(40);
  NEAR(before - b.at(1).health, 18 * 1.08f, .01);
  CHECK(b.at(1).slowed > 0 && b.count(EventKind::ItemUsed) == 1 && b.at(0).itemWait[place] > 12);
  b.use(0);
  CHECK(b.count(EventKind::ItemUsed) == 1);              // has to wait
  b.step(int(14 * 60));
  b.use(0);
  CHECK(b.count(EventKind::ItemUsed) == 2);
  // It doesn't interrupt a cast, and only one item works while stunned.
  Bench c;
  c.give(0, "war_drum"), c.give(1, "stubborn_root");
  c.in[0].hold[Attack] = true, c.step(3), c.in[0].hold[Attack] = false;
  c.use(0);
  CHECK(c.at(0).castSlot == Attack && c.at(0).boost > 0 && c.at(0).haste > 0);
  NEAR(c.w.stats(c.at(0)).rate, .12f + .3f, 1e-4); c.step(6 * 60); NEAR(c.w.stats(c.at(0)).rate, .12f, 1e-4);      // faster attacks while the drum beats
  CharacterDef stunner = brawler();
  stunner.abilities[Skill].effects[0].stun = 2;
  Bench s({-3.5f, 0}, stunner);
  s.give(0, "frost_phial"), s.give(0, "shackle_breaker");
  s.tap(1, Skill, 25);
  CHECK(s.at(0).stunned > .5f);
  s.use(0, 0);
  CHECK(s.count(EventKind::ItemUsed) == 0);
  s.use(0, 1);
  CHECK(s.count(EventKind::ItemUsed) == 1 && s.at(0).stunned == 0 && s.at(0).haste > 0);
}
// Ismene's tools wait on clocks of their own, and a slip out of a windup gives back what was not used yet.
TEST(items, tools_and_broken_windups) {
  const auto defs = shipped();
  const int her = int(std::find_if(defs.begin(), defs.end(), [](const CharacterDef& d) { return d.id == "ismene"; }) - defs.begin());
  World w(flat(), defs, 7, shelf());
  w.market(Market::Open);
  w.addFighter(her, 0, Brain::Human, {-6, 0}), w.addFighter(her, 1, Brain::Dummy, {8, 8});
  Input in;
  in.aim = {6, 0};
  const auto give = [&](const char* id) { in.order = buying(w.shop().find(id)), w.step(in), in.order = 0, w.step(in); };
  for (int i = 0; i < 1200; ++i) w.step(in);             // abilities have to warm up first
  const Fighter& f = w.fighters()[0];
  const float usual = w.rest(f, Skill3, 0);
  give("tide_glass"), give("rift_stone");
  const ShopDef& s = w.shop();
  const float cut = s.items[size_t(s.find("tide_glass"))].stats.cooldown + s.items[size_t(s.find("rift_stone"))].stats.cooldown;
  NEAR(w.rest(f, Skill3, 0), usual * (1 - cut), .01);
  const float full = w.rest(f, Skill3, 0);
  in.hold[Skill3] = true, w.step(in), in.hold[Skill3] = false, w.step(in);
  CHECK(f.castSlot == Skill3 && w.wait(f, Skill3) > full - .1f);
  in.use[0] = true, w.step(in), in.use[0] = false;
  CHECK(f.dashing && f.castSlot < 0 && w.wait(f, Skill3) <= World::kAfterBreak);
}
TEST(items, passive_ones_wait_too) {
  Bench b;
  const int nail = b.give(0, "thunder_nail");
  const ItemDef& d = *b.w.item(b.at(0), nail);
  const float more = 1 + d.stats.damage[0], both = (10 + d.power.strike.damage) * more;
  NEAR(b.blow(0, Attack), both, .02);
  CHECK(b.at(0).itemWait[nail] > 3);
  NEAR(b.blow(0, Attack), 10 * more, .02);                   // not again so soon
  b.step(7 * 60);
  NEAR(b.blow(0, Attack), both, .02);
  NEAR(b.blow(0, Skill), 10, .02);                       // only the weapon sets it off
  CHECK(b.count(EventKind::ItemSprung) == 2);
  Bench low;
  low.give(1, "last_flask");
  while (low.at(1).health > low.w.most(low.at(1)) * .3f && low.count(EventKind::ItemSprung) == 0) low.tap(0, Attack, 30);
  CHECK(low.count(EventKind::ItemSprung) == 1 && low.at(1).health > low.w.most(low.at(1)) * .3f);
  Bench last;
  last.give(1, "grave_refusal");
  for (int i = 0; i < 60 && last.count(EventKind::ItemSprung) == 0; ++i) last.tap(0, Attack, 30);
  CHECK(last.at(1).act != Act::Dead && last.at(1).health > 30 && last.at(0).knock != vec2(0));
  for (int i = 0; i < 60 && last.at(1).act != Act::Dead; ++i) last.in[0].aim = last.at(1).pos, last.in[0].move = glm::normalize(last.at(1).pos - last.at(0).pos), last.tap(0, Attack, 30);
  CHECK(last.at(1).act == Act::Dead);                    // once
}
TEST(items, gold_and_the_shop) {
  World w(flat(), {brawler()}, 7, shelf());
  w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.3f, 0});
  w.market(Market::Rounds), w.playTo(3), w.opening(1);
  Input in[2];
  in[0].aim = {.3f, 0}, in[1].aim = {.3f, 5};
  std::vector<Event> seen;
  const auto step = [&](int n = 1) { while (n-- > 0) { w.step(in, 2); seen.insert(seen.end(), w.events().begin(), w.events().end()); } };
  const auto order = [&](int who, uint8_t what) { in[who].order = what; step(); in[who].order = 0; step(); };
  const Fighter &a = w.fighters()[0], &b = w.fighters()[1];
  const auto id = [&](const char* name) { return w.shop().find(name); };
  CHECK(w.phase() == Phase::Countdown);
  step(65);
  CHECK(w.phase() == Phase::Shop && a.gold == 1000 && b.gold == 1000 && w.deal(a, id("iron_ribs")) == Deal::Poor);
  order(0, buying(id("thick_hide")));
  CHECK(a.gold == 500 && w.price(a, id("iron_ribs")) == 750 && w.deal(a, id("iron_ribs")) == Deal::Poor && w.deal(a, id("thick_hide")) == Deal::Owned);
  order(0, selling(0));
  CHECK(a.gold == 1000);                                 // changed their mind
  order(0, buying(id("thick_hide"))), order(0, buying(id("whetstone")));
  CHECK(a.gold == 0 && w.deal(a, id("worn_boots")) == Deal::Poor);
  order(0, kDone);
  CHECK(w.phase() == Phase::Shop && a.done);
  order(0, kNotDone);
  order(1, kDone);
  CHECK(w.phase() == Phase::Shop && !a.done && b.done);
  order(0, kDone);
  CHECK(w.phase() == Phase::Countdown);
  CHECK(w.deal(a, id("worn_boots")) == Deal::Closed && a.health == w.most(a));
  while (w.phase() == Phase::Countdown) step();
  in[0].hold[Attack] = true;
  for (int i = 0; i < 60 * 60 && w.score(0) == 0; ++i) step();
  in[0].hold[Attack] = false;
  while (w.phase() != Phase::Shop) step();
  CHECK(a.gold == 1500 && b.gold == 1000 + 1500 + 300 && w.placeOf(a, id("whetstone")) >= 0);
  order(0, buying(id("iron_ribs")));                     // built from the hide, in its place
  CHECK(a.gold == 750 && w.placeOf(a, id("iron_ribs")) == 0 && w.placeOf(a, id("thick_hide")) < 0);
  order(0, selling(1));
  CHECK(a.gold == 750 + 300);                            // an old one brings less
  step(int(w.shop().seconds * 60));
  CHECK(w.phase() == Phase::Countdown);                  // it closes by itself
  CHECK(std::count_if(seen.begin(), seen.end(), [](const Event& e) { return e.kind == EventKind::ShopOpened; }) == 2);
  Bench full;
  for (const char* i : {"war_drum", "frost_phial", "rift_stone"}) full.give(0, i);
  CHECK(full.w.deal(full.at(0), full.w.shop().find("still_hour")) == Deal::Keys);
  for (const char* i : {"whetstone", "worn_boots", "tide_glass"}) full.give(0, i);
  CHECK(full.w.deal(full.at(0), full.w.shop().find("thick_hide")) == Deal::Full && full.w.deal(full.at(0), full.w.shop().find("butchers_hone")) == Deal::Fine);
}
TEST(items, one_out_of_four) {
  World w(flat(), {brawler()}, 7, shelf());
  for (int i = 0; i < 3; ++i) w.addFighter(0, i, Brain::Human, {float(i) * 3 - 3, 0});       // everybody against everybody
  w.addFighter(0, 3, Brain::Bot, {0, 5});
  w.market(Market::Draft), w.playTo(100, .1f);                 // hunger decides the rounds
  Input in[4];
  for (Input& i : in) i.aim = {0, -5};
  const auto step = [&](int n = 1) { while (n-- > 0) w.step(in, 4); };
  const auto order = [&](int who, uint8_t what) { in[who].order = what; step(); in[who].order = 0; step(); };
  const auto owned = [&](int who) { const Fighter& f = w.fighters()[size_t(who)]; return int(std::count_if(std::begin(f.items), std::end(f.items), [](uint8_t i) { return i > 0; })); };
  const auto& all = w.shop().items;
  const std::vector<int>& tiers = w.shop().draftTiers;
  for (int round = 1; round <= 9; ++round) {
    for (int i = 0; i < 60 * 60 && w.phase() != Phase::Shop; ++i) step();
    CHECK(w.phase() == Phase::Shop && w.round() == round && w.draftTier() == tiers[std::min(size_t(round), tiers.size()) - 1]);
    for (const Fighter& f : w.fighters()) {
      int groups = 0, lower = 0;
      for (int i = 0; i < kChoices; ++i) {
        CHECK(f.choices[i] > 0);
        const ItemDef& d = all[size_t(f.choices[i] - 1)];
        CHECK(d.tier <= w.draftTier());
        lower += d.tier < w.draftTier();
        groups |= 1 << d.group;
        CHECK(std::count(std::begin(f.choices), std::end(f.choices), f.choices[i]) == 1);
        CHECK(f.brain == Brain::Bot || w.deal(f, f.choices[i] - 1) == Deal::Fine);
      }
      CHECK(groups == 7 || round > 3);
      CHECK(lower <= 1 || round > int(tiers.size()));         // one may be the missing part of a fusion; later on there may not be enough of the highest
      CHECK(f.gold == 0);
    }
    World copy(flat(), {brawler()}, 7, shelf());
    copy = w;
    CHECK(copy.load(w.save()) && copy.checksum() == w.checksum());
    CHECK(w.fighters()[3].done && owned(3) == std::min(round, kItems));
    if (round <= kItems) {
      const Fighter& a = w.fighters()[0];
      const int before = owned(0), first = a.choices[0] - 1, second = a.choices[1] - 1;
      int other = 0;
      while (std::find(std::begin(a.choices), std::end(a.choices), uint8_t(other + 1)) != std::end(a.choices) || w.placeOf(a, other) >= 0) ++other;
      order(0, buying(other)), order(0, selling(0)), order(0, kNotDone);
      CHECK(owned(0) == before && !a.done);                                  // only what is offered, and nothing is sold or refused
      order(0, buying(second));
      if (all[size_t(second)].imbue) { CHECK(!a.done && a.imbued[w.placeOf(a, second)] > 0); order(0, imbuing(w.placeOf(a, second), Skill)); }      // has yet to say what for
      CHECK(owned(0) == before + 1 && w.placeOf(a, second) >= 0 && a.done && a.health == w.most(a));
      order(0, buying(first));
      CHECK(owned(0) == before + 1 && w.placeOf(a, first) < 0);              // one is enough
      order(1, kDone);
      CHECK(owned(1) == before + 1 && w.phase() == Phase::Shop);
      step(int(w.shopTime() * 60));                                          // the third one never answers
      CHECK(owned(2) == before + 1);
    } else {
      const std::vector<uint8_t> had(std::begin(w.fighters()[0].items), std::end(w.fighters()[0].items));
      const Fighter &a = w.fighters()[0], &b = w.fighters()[1];
      order(0, kNotDone);
      CHECK(a.done && std::equal(had.begin(), had.end(), std::begin(a.items)));   // all places full: may keep them
      const int take = b.choices[0] - 1, place = w.placeFor(b, take);
      for (int i = 0; i < kItems; ++i) CHECK(w.item(b, i)->tier >= w.item(b, place)->tier);
      order(1, buying(take));
      if (all[size_t(take)].imbue) order(1, imbuing(place, Skill));
      CHECK(w.placeOf(b, take) == place && owned(1) == kItems);
      order(2, kDone);
    }
    CHECK(w.phase() == Phase::Countdown);
    for (const Fighter& f : w.fighters()) {
      int keys = 0;
      for (int i = 0; i < kItems; ++i) if (const ItemDef* d = w.item(f, i)) keys += d->power.when == When::Key;
      CHECK(keys <= kItemKeys && f.choices[0] == 0);
    }
  }
}
TEST(items, stacks_scars_and_streaks) {
  CharacterDef c = brawler();
  c.health = 1000;
  const auto stacks = [](const Bench& b, int who, const char* id) { for (const Status& s : b.at(who).lasting) if (b.w.lasting(s.kind).id == id) return s.stacks; return 0; };
  { Bench b({-3.5f, 0}, c); b.give(0, "duality");                            // the weapon leaves them, magic makes use of them
    NEAR(b.blow(0, Attack), 11, .01); NEAR(b.blow(0, Attack), 11, .01); CHECK(stacks(b, 1, "duality") == 2);
    NEAR(b.blow(0, Skill), 10 * 1.1f * 1.03f, .01); CHECK(stacks(b, 1, "duality") == 2 && stacks(b, 0, "duality") == 0);
    b.step(100 * 60); CHECK(stacks(b, 1, "duality") == 2);                    // they stay
    World copy(b.w); CHECK(copy.load(b.w.save()) && stacks(b, 1, "duality") == 2 && copy.checksum() == b.w.checksum()); }
  { CharacterDef m = c; Bench b({-3.5f, 0}, m); b.give(0, "duality"); b.in[0].hold[Attack] = true; for (int i = 0; i < 60 * 60 && stacks(b, 1, "duality") < 50; ++i) b.step(); b.step(120); CHECK(stacks(b, 1, "duality") == 50); }
  { CharacterDef h = brawler(); h.health = 100; Bench b({-3.5f, 0}, h); b.give(0, "escalating_resilience"); NEAR(b.w.most(b.at(0)), 125, .01); NEAR(b.at(0).health, 125, .01);
    b.give(1, "whetstone"); NEAR(b.blow(1, Skill), 10, .01);                   // nothing is missing yet
    for (int i = 0; i < 5; ++i) { const float missing = 1 - b.at(0).health / 125; NEAR(b.blow(1, Skill), 10 * (1 - missing), .01); CHECK(b.w.resist(b.at(0), DamageType::Physical) == 0); }
    while (b.at(0).health > 11.5f) b.blow(1, Attack);
    CHECK(b.at(0).health > 0 && b.w.resist(b.at(0), DamageType::Magical) > .9f && b.w.resist(b.at(0), DamageType::Magical) <= .99f); }
  { CharacterDef a = c; a.abilities[Skill].effects[0].stun = 3; Bench b({-3.5f, 0}, a); b.give(0, "effect_veiler"), b.give(1, "duality"); NEAR(b.w.most(b.at(0)), 1090, .01);
    b.in[1].hold[Skill] = true; for (int i = 0; i < 60 && b.at(0).stunned <= 0; ++i) b.step(); b.in[1].hold[Skill] = false; b.blow(1, Attack);
    CHECK(b.at(0).stunned > 0 && stacks(b, 0, "duality") == 1); b.use(0); CHECK(b.at(0).stunned > 0 && stacks(b, 0, "duality") == 1 && b.at(0).itemWait[b.w.keyed(b.at(0), 0)] <= 0);      // not while stunned
    while (b.at(0).stunned > 0) b.step();
    b.step(5), b.use(0); CHECK(b.at(0).lasting.empty()); NEAR(b.at(0).itemWait[b.w.keyed(b.at(0), 0)], 60, .1); }
  { CharacterDef a = c; a.abilities[Attack].effects[0].bleed = 1, a.abilities[Attack].effects[0].bleedTime = 8; Bench b({-3.5f, 0}, a); b.give(0, "seeing_double"); const int i = b.w.keyed(b.at(0), 0);
    b.use(0); CHECK(b.at(0).itemWait[i] == 0);                                  // nothing to double, so it stays ready
    const auto quick = [&] { b.tap(0, Attack, 35); };
    quick(), quick(); CHECK(stacks(b, 1, "bleed") == 2); const float left = b.at(1).lasting[0].left; b.use(0); CHECK(stacks(b, 1, "bleed") == 3 && b.at(1).lasting[0].left < left); NEAR(b.at(0).itemWait[i], 120, .1); }
  { CharacterDef a = c; Effect lamp = effect(EffectKind::Projectile); lamp.light = 20; a.abilities[Skill].effects = {lamp}; Bench b({-3.5f, 0}, a); b.give(0, "seeing_double"); b.tap(0, Skill, 20); CHECK(b.at(1).lit == 20); b.use(0); CHECK(b.at(1).lit == 30 && b.at(1).stunned == 0); }
  { CharacterDef a = c; Effect lamp = effect(EffectKind::Projectile); lamp.light = 27; a.abilities[Skill].effects = {lamp}; Bench b({-3.5f, 0}, a); b.give(0, "seeing_double"); b.tap(0, Skill, 20); b.use(0); CHECK(b.at(1).lit == 40 && b.at(1).stunned > 1.5f); }
  CharacterDef gun = c;
  gun.abilities[Attack] = once("gun", effect(EffectKind::Projectile), .2f);
  gun.abilities[Attack].shells = 100, gun.abilities[Attack].reload = 1;
  { Bench b({-3.5f, 0}, gun); const int i = b.give(0, "marksman");
    for (int n = 0; n < 5; ++n) { NEAR(b.blow(0, Attack), 10 * (1.15f + .1f * float(n)), .01); NEAR(b.at(0).itemTally[i], n + 1, .01); }
    NEAR(b.w.cooldown(b.at(0), Attack, 0), .2f / .8f, 1e-4); NEAR(b.w.reloadTime(b.at(0), 0), 1, 1e-4);
    b.in[0].aim = {-5, 5}; b.tap(0, Attack, 90); CHECK(b.at(0).itemTally[i] == 0); b.in[0].aim = {-3.5f, 0}; NEAR(b.blow(0, Attack), 11.5f, .01); }
  { CharacterDef shot = gun; shot.abilities[Attack].effects[0].count = 7, shot.abilities[Attack].effects[0].fan = 2; Bench b({-3.5f, 0}, shot); const int i = b.give(0, "marksman"); b.tap(0, Attack, 90); CHECK(b.at(0).itemTally[i] == 1); b.tap(0, Attack, 90); CHECK(b.at(0).itemTally[i] == 2); }      // one of the pellets is enough
  { Bench b; const int i = b.w.shop().find("marksman"); CHECK(!b.w.suits(b.at(0), i)); }
}
TEST(items, larger_and_farther) {
  CharacterDef c = brawler();
  c.health = 1000;
  c.abilities[Skill] = once("blast", effect(EffectKind::AreaBurst), 1);
  c.abilities[Skill].effects[0].range = 0, c.abilities[Skill].effects[0].radius = 2, c.abilities[Skill].effects[0].damage = 10;
  c.abilities[Skill2] = once("bolt", effect(EffectKind::Projectile), 1);
  Effect& bolt = c.abilities[Skill2].effects[0];
  bolt.range = 4, bolt.radius = .2f, bolt.speed = 20, bolt.damage = 10;
  const auto hits = [&](float away, int slot, std::initializer_list<const char*> with) { Bench b({-5 + away, 0}, c); for (const char* id : with) b.give(0, id); return b.blow(0, slot) > 0; };
  const ShopDef shop = shelf();
  const auto of = [&](const char* id) -> const Stats& { return shop.items[size_t(shop.find(id))].stats; };
  const float body = c.radius, one = of("spilled_ink").size, far = of("drowned_compass").range;
  CHECK(hits(2 + body - .05f, Skill, {}) && !hits(2 + body + .1f, Skill, {}));
  CHECK(hits(2 * (1 + one) + body - .05f, Skill, {"spilled_ink"}) && !hits(2 * (1 + one) + body + .1f, Skill, {"spilled_ink"}) && !hits(4 + body + .4f, Skill2, {"spilled_ink"}));
  CHECK(!hits(4 + body + .4f, Skill2, {}) && hits(4 * (1 + far) + body - .1f, Skill2, {"drowned_compass"}) && !hits(4 * (1 + far) + body + .5f, Skill2, {"drowned_compass"}));
  { Bench b({-3.5f, 0}, c); const Extent none = b.w.extent(b.at(0), Skill); CHECK(none.usual());                  // several add up, and the weapon and the dash stay as they are
    b.give(0, "spilled_ink"), b.give(0, "drowned_compass");
    const Extent all = b.w.extent(b.at(0), Skill); NEAR(all.size, 1 + of("spilled_ink").size + of("drowned_compass").size, 1e-4); NEAR(all.range, 1 + of("drowned_compass").range, 1e-4);
    CHECK(b.w.extent(b.at(0), Attack).usual() && b.w.extent(b.at(0), Dash).usual()); }
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "vast_seal"); b.order(0, imbuing(i, Dash));                     // only what it is bound to, and that may be the dash
    CHECK(b.w.extent(b.at(0), Skill).usual() && b.w.extent(b.at(0), Dash).range > 1.3f);
    Bench plain({-3.5f, 0}, c); const float from = b.at(0).pos.x, was = plain.at(0).pos.x;
    for (Bench* x : {&b, &plain}) x->in[0].aim = {-5, 20}, x->tap(0, Dash, 60);
    CHECK(glm::distance(b.at(0).pos, vec2(from, 0)) > 1.25f * glm::distance(plain.at(0).pos, vec2(was, 0))); }
  { Effect e; e.kind = EffectKind::MeleeCone, e.range = 2, e.halfAngle = 2.5f; const Extent huge{3, 2}; CHECK(scaled(e, huge).halfAngle < 3.15f && scaled(e, huge).range == 4);
    e.kind = EffectKind::Projectile, e.range = kEndless; CHECK(scaled(e, huge).range == kEndless); }
}
TEST(items, magic_leaves_them_exposed) {
  CharacterDef c = brawler();
  c.health = 1000;
  const auto stacks = [](const World& w, int who, const char* id) { for (const Status& s : w.fighters()[size_t(who)].lasting) if (w.lasting(s.kind).id == id) return s.stacks; return 0; };
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "escalating_exposure");
    b.blow(0, Attack); CHECK(stacks(b.w, 1, "exposure") == 0);                 // that was no magic
    NEAR(b.blow(0, Skill), 11, .01); CHECK(stacks(b.w, 1, "exposure") == 1 && stacks(b.w, 0, "exposure") == 0);
    NEAR(b.blow(0, Skill), 11 * 1.012f, .01); CHECK(stacks(b.w, 1, "exposure") == 2); NEAR(b.at(0).itemFor[i], .5f, 1e-4);
    b.step(16 * 60); CHECK(stacks(b.w, 1, "exposure") == 2); b.step(2 * 60); CHECK(stacks(b.w, 1, "exposure") == 0); }
  { CharacterDef a = c; a.abilities[Skill].effects[0].burn = 0, a.abilities[Skill].effects[0].bleed = 1, a.abilities[Skill].effects[0].bleedTime = 60;       // hurts for a long time, and leaves one every 0.5 seconds at most
    Bench b({-3.5f, 0}, a); b.give(0, "escalating_exposure"); b.tap(0, Skill, 0); while (!stacks(b.w, 1, "exposure")) b.step();
    b.step(9 * 60); const int n = stacks(b.w, 1, "exposure"); CHECK(n >= 17 && n <= 20); b.step(45 * 60);
    const int many = stacks(b.w, 1, "exposure"); CHECK(many >= 100 && many <= 112);                                      // there is no limit
    NEAR(b.w.resist(b.at(1), DamageType::Magical), -.012f * float(many), 1e-3); }
  { Bench b({-3.5f, 0}, c); b.give(0, "escalating_exposure"), b.blow(0, Skill);                                       // a great many of them, saved and sent to somebody else
    Status& s = const_cast<Fighter&>(b.at(1)).lasting[0]; CHECK(b.w.lasting(s.kind).id == "exposure" && !b.w.lasting(s.kind).limited());
    s.stacks = 400; const std::vector<uint8_t> kept = b.w.save();
    NEAR(b.blow(0, Skill), 11 * 5.8f, .05); CHECK(stacks(b.w, 1, "exposure") == 401);
    CHECK(b.w.load(kept) && stacks(b.w, 1, "exposure") == 400); }
  { Bench b({-3.5f, 0}, c); b.give(0, "escalating_exposure");                  // together with the other two that do the same: they add up, nothing multiplies
    Fighter& t = const_cast<Fighter&>(b.at(1));
    const auto kind = [&](const char* id) { for (int k = 0; k < 64; ++k) if (b.w.lasting(k).id == id) return k; return -1; };
    t.lasting = {Status{Lit, 40, 30, 30, 1, 0, -1, .5f}, Status{kind("duality"), 20, 30, 30, 1, 0, -1, .5f}, Status{kind("exposure"), 10, 30, 30, 1, 0, -1, .5f}};
    NEAR(b.w.resist(t, DamageType::Magical), -(.2f + .3f + .12f), 1e-4); NEAR(b.w.resist(t, DamageType::Physical), 0, 1e-4); }
  CharacterDef wide = c;
  wide.abilities[Skill] = once("wave", effect(EffectKind::AreaBurst), 1);
  wide.abilities[Skill].effects[0].radius = 5;
  wide.abilities[Skill].effects.push_back(wide.abilities[Skill].effects[0]);   // strikes twice in the same step
  World w(flat(), {wide}, 7, shelf());
  w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.5f, 0}), w.addFighter(0, 1, Brain::Human, {-1, 1.5f});
  w.market(Market::Open);
  Input in[3];
  in[0].order = buying(w.shop().find("escalating_exposure")), w.step(in, 3), in[0].order = 0;
  while (w.phase() != Phase::Fighting) w.step(in, 3);
  in[0].hold[Skill] = true;
  for (int i = 0; i < 30; ++i) w.step(in, 3);
  CHECK(stacks(w, 1, "exposure") == 1 && stacks(w, 2, "exposure") == 1);       // everybody it struck, and once
}
TEST(items, one_percent_of_a_giant) {
  CharacterDef c = brawler();
  c.health = 1000;
  c.abilities[Attack] = once("gun", effect(EffectKind::Projectile), .2f);
  c.abilities[Attack].shells = 100, c.abilities[Attack].reload = 1;
  { Bench b({-3.5f, 0}, c); b.give(0, "giant_killer"); NEAR(b.blow(0, Attack), 11 + 11, .01); NEAR(b.blow(0, Attack), 22, .01);      // of all the health there is, not of what is left
    b.give(1, "thick_hide"); NEAR(b.blow(0, Attack), 11 + 1.1f * .01f * b.w.most(b.at(1)), .01); b.in[0].aim = {-3.5f, 0}; NEAR(b.blow(0, Skill), 10, .01); }
  { CharacterDef shot = c; shot.abilities[Attack].effects[0].count = 6, shot.abilities[Attack].effects[0].fan = .1f, shot.abilities[Attack].effects[0].damage = 1; Bench b({-3.5f, 0}, shot); b.give(0, "giant_killer");
    NEAR(b.blow(0, Attack), 1.1f * (6 + 30), .05); }                          // six pellets count as three bullets
  { CharacterDef two = c; two.abilities[Attack].effects[0].count = 2, two.abilities[Attack].effects[0].fan = .1f, two.abilities[Attack].effects[0].damage = 1; Bench b({-3.5f, 0}, two); b.give(0, "giant_killer"); NEAR(b.blow(0, Attack), 1.1f * (2 + 20), .05); }
  { Bench b; const int i = b.w.shop().find("giant_killer"); CHECK(!b.w.suits(b.at(0), i)); b.give(0, "giant_killer"); NEAR(b.blow(0, Attack), 11, .01); }       // a sword has no bullets
}
TEST(items, bound_to_one_ability) {
  CharacterDef c = brawler();
  c.health = 1000;
  c.abilities[Skill2] = c.abilities[Skill], c.abilities[Skill2].cooldown = 6;
  Effect help; help.kind = EffectKind::Aid, help.shield = 10;
  c.abilities[Skill3] = once("shield", help, 5);
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "ember_seal"), item = b.w.shop().find("ember_seal");
    CHECK(b.at(0).imbued[i] == Skill2);                                      // until the player has chosen
    CHECK(b.w.imbues(b.at(0), item, Skill) && !b.w.imbues(b.at(0), item, Skill3) && !b.w.imbues(b.at(0), item, Attack) && !b.w.imbues(b.at(0), item, Ult));
    NEAR(b.blow(0, Skill), 10, .01); NEAR(b.blow(0, Skill2), 12, .01); NEAR(b.blow(0, Attack), 10, .01);
    b.order(0, imbuing(i, Skill)); NEAR(b.blow(0, Skill), 12, .01); b.step(400); NEAR(b.blow(0, Skill2), 10, .01);
    b.order(0, imbuing(i, Skill3)), b.order(0, imbuing(i, Attack + 5)), b.order(0, imbuing(i + 1, Skill2)); CHECK(b.at(0).imbued[i] == Skill && b.at(0).imbued[i + 1] == 0);
    b.order(0, selling(i)); CHECK(b.at(0).imbued[i] == 0); NEAR(b.blow(0, Skill), 10, .01); }
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "hollow_seal"); b.order(0, imbuing(i, Skill3)); NEAR(b.w.cooldown(b.at(0), Skill3, 0), 5 * .92f * .6f, 1e-3); NEAR(b.w.cooldown(b.at(0), Skill2, 0), 6 * .92f, 1e-3); b.order(0, imbuing(i, Dash)); NEAR(b.w.cooldown(b.at(0), Dash, 0), .6f, 1e-3); }
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "moss_seal"); b.order(0, imbuing(i, Dash)); float& health = const_cast<Fighter&>(b.at(0)).health; const float most = b.w.most(b.at(0)); health = most * .5f; const float hurt = health;
    b.tap(0, Skill, 5); b.tap(0, Attack, 60); CHECK(health == hurt); b.tap(0, Dash, 20); NEAR(health - hurt, 9, .01);
    b.step(400); health = most * .6f - 4; b.tap(0, Dash, 20); NEAR(health, most * .6f, .01); CHECK(b.at(0).itemWait[i] > 0);          // no higher than that
    b.step(400); health = most * .8f; b.tap(0, Dash, 20); NEAR(health, most * .8f, .01); CHECK(b.at(0).itemWait[i] <= 0); }             // and it isn't spent for nothing
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "winter_seal"); b.order(0, imbuing(i, Skill)); b.tap(0, Skill2, 30); CHECK(b.at(1).slowed <= 0); b.step(60); b.tap(0, Skill, 30); CHECK(b.at(1).slowed > 0); }
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "crown_seal"); b.order(0, imbuing(i, Skill)); b.blow(1, Attack), b.blow(1, Attack); const float hurt = b.at(0).health; NEAR(b.blow(0, Skill), 16, .01); NEAR(b.at(0).health - hurt, 5.6f, .02); }
  // The battery: twice in a row, for longer, and only where that is of use
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "car_battery"), item = b.w.shop().find("car_battery");
    CHECK(b.w.imbues(b.at(0), item, Skill) && b.w.imbues(b.at(0), item, Dash) && !b.w.imbues(b.at(0), item, Skill3));
    b.order(0, imbuing(i, Skill)); NEAR(b.w.cooldown(b.at(0), Skill, 0), 2.3f, 1e-3); NEAR(b.w.cooldown(b.at(0), Skill2, 0), 6, 1e-3);
    const float before = b.at(1).health; b.tap(0, Skill, 20); NEAR(before - b.at(1).health, 11.5f, .01); b.step(30); NEAR(before - b.at(1).health, 23, .01); CHECK(b.count(EventKind::ItemSprung) == 1); b.step(200); NEAR(before - b.at(1).health, 23, .01);
    NEAR(b.blow(0, Skill2), 10, .01); }
  { Bench b({3, 0}, c); const int i = b.give(0, "car_battery"); b.order(0, imbuing(i, Dash)); const vec2 from = b.at(0).pos; Bench d({3, 0}, c); d.tap(0, Dash, 90); b.tap(0, Dash, 90); const float once = glm::distance(d.at(0).pos, from); CHECK(once > 1); NEAR(glm::distance(b.at(0).pos, from), 2 * once, .4); }
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "car_battery"); b.order(0, imbuing(i, Skill)); b.tap(0, Skill, 14); World copy(b.w); CHECK(copy.load(b.w.save()) && copy.checksum() == b.w.checksum()); for (int n = 0; n < 60; ++n) copy.step(b.in, 2), b.step(); CHECK(copy.checksum() == b.w.checksum()); }
  // The arsenal: for four seconds after that ability the gun is faster, and each shot does one more, however many pellets it has
  { CharacterDef gun = c;
    gun.abilities[Attack].shells = 20, gun.abilities[Attack].reload = 1, gun.abilities[Attack].cooldown = .5f;
    Effect& e = gun.abilities[Attack].effects[0]; e.kind = EffectKind::Projectile, e.damage = 7, e.speed = 30, e.radius = .15f, e.range = 12, e.type = DamageType::Physical;
    for (const int pellets : {1, 5}) {
      e.count = pellets, e.fan = pellets > 1 ? 1.f : 0.f;
      Bench b({-3.5f, 0}, gun); const int i = b.give(0, "magical_arsenal"); b.order(0, imbuing(i, Skill3));
      CHECK(b.w.ammo(b.at(0), 0) == 22); NEAR(b.w.cooldown(b.at(0), Attack, 0), .5f, 1e-3);
      const float plain = b.blow(0, Attack), share = plain / float(7 * pellets); CHECK(share > .5f); b.tap(0, Skill2, 60); CHECK(b.at(0).itemTime[i] == 0);
      b.tap(0, Skill3, 30); CHECK(b.at(0).itemTime[i] > 3); NEAR(b.w.cooldown(b.at(0), Attack, 0), .5f / 1.4f, 1e-3);
      const float before = b.at(1).health; b.tap(0, Attack, 40); NEAR(before - b.at(1).health, plain + share, .02);
      b.step(200); CHECK(b.at(0).itemTime[i] == 0); NEAR(b.w.cooldown(b.at(0), Attack, 0), .5f, 1e-3); }
    Bench b; CHECK(!b.w.suits(b.at(0), b.w.shop().find("magical_arsenal"))); }
  // It stays bound from round to round.
  World w(flat(), {c}, 7, shelf());
  w.addFighter(0, 0, Brain::Human, {-5, 0}), w.addFighter(0, 1, Brain::Bot, {5, 0});
  w.market(Market::Rounds), w.playTo(5, .5f);
  Input in[2];
  while (w.phase() != Phase::Shop) w.step(in, 2);
  const int item = w.shop().find("ember_seal");
  in[0].order = buying(item), w.step(in, 2), in[0].order = imbuing(0, Skill), w.step(in, 2), in[0].order = kDone, w.step(in, 2), in[0].order = 0;
  for (int i = 0; i < 60 * 200 && w.round() < 2; ++i) w.step(in, 2);
  CHECK(w.round() == 2 && w.fighters()[0].imbued[0] == Skill);
  for (const Fighter& f : w.fighters()) for (int i = 0; i < kItems; ++i) CHECK((f.imbued[i] > 0) == (w.item(f, i) && w.item(f, i)->imbue));
}
TEST(items, an_egg_that_pays_later) {
  const auto got = [](const Fighter& f) { int n = 0; for (const uint16_t b : f.boons) n += b; return n; };
  { Bench b; const int i = b.give(0, "nest_egg");
    NEAR(b.w.bonus(b.at(0), DamageType::Physical), -.35f, 1e-4);
    b.use(0), b.step(130);
    CHECK(b.count(EventKind::ItemUsed) == 0 && b.w.placeOf(b.at(0), b.w.shop().find("nest_egg")) == i);       // nothing in it yet
    b.step(60 * 12);
    CHECK(b.w.brood(b.at(0), i) == 2);
    b.use(0), b.step(30), b.tap(0, Attack, 120);
    CHECK(b.count(EventKind::Hatched) == 0 && b.at(0).items[i]);                                               // left alone too early
    b.step(60);
    const int sure = b.w.brood(b.at(0), i), gold = b.at(0).gold;
    b.use(0), b.step(115);
    CHECK(b.at(0).items[i]);
    b.step(10);
    const int brood = b.count(EventKind::Hatched);                       // it goes on growing until the last moment
    CHECK(!b.at(0).items[i] && brood >= sure && brood <= sure + 1 && got(b.at(0)) == 4 * brood && got(b.at(1)) == 0);
    CHECK(b.at(0).gold > gold + 250 + 50 * brood && b.at(0).gold < gold + 250 + 50 * brood + 60);
    CHECK(b.w.bonus(b.at(0), DamageType::Physical) >= 0 && b.at(0).itemTally[i] == 0 && b.at(0).itemTime[i] == 0); }
  World w(flat(), {brawler()}, 7, shelf());
  w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.3f, 0});
  w.market(Market::Rounds), w.playTo(3), w.opening(1);
  Input in[2];
  in[0].aim = {.3f, 0}, in[1].aim = {.3f, 5};
  const auto step = [&](int n = 1) { while (n-- > 0) w.step(in, 2); };
  const auto order = [&](uint8_t what) { in[0].order = what; step(); in[0].order = 0; step(); };
  const Fighter& a = w.fighters()[0];
  const int egg = w.shop().find("nest_egg");
  while (w.phase() != Phase::Shop) step();
  order(buying(egg));
  CHECK(a.gold == 500 && a.worth[0] == 500);
  order(selling(0));
  CHECK(a.gold == 1000 && got(a) == 0);
  order(buying(egg));
  for (int round = 1; round <= 2; ++round) {
    in[0].order = in[1].order = kDone, step(), in[0].order = in[1].order = 0;
    while (w.phase() != Phase::Fighting) step();
    CHECK(a.worth[0] == 250 + (round - 1) * 120);
    for (int i = 0; i < 1800; ++i) step();
    in[0].hold[Attack] = true;
    float more = 0;
    while (w.phase() == Phase::Fighting) step(), more += 8 / 60.f;
    in[0].hold[Attack] = false;
    CHECK(more < 90);
    if (round == 1) const_cast<Fighter&>(a).itemTally[0] = 120;             // so that the second one is easy to tell
    while (w.phase() != Phase::Shop) step();
  }
  const int brood = w.brood(a, 0), worth = a.worth[0], gold = a.gold;
  CHECK(brood >= 4 && worth == w.laid(a, 0));
  order(selling(0));
  CHECK(a.gold == gold + worth && !a.items[0] && got(a) == 6 * brood);     // half as much more before the third round
  uint16_t kept[kBoons];
  std::copy(std::begin(a.boons), std::end(a.boons), kept);
  in[0].order = in[1].order = kDone, step(), in[0].order = in[1].order = 0;
  while (w.phase() != Phase::Fighting) step();
  CHECK(std::equal(std::begin(kept), std::end(kept), a.boons) && a.health == w.most(a));
  World copy(flat(), {brawler()}, 7, shelf());
  copy.addFighter(0, 0, Brain::Human, {-1, 0}), copy.addFighter(0, 1, Brain::Human, {.3f, 0});
  CHECK(copy.load(w.save()) && copy.stats(copy.fighters()[0]).health == w.stats(a).health && std::equal(std::begin(kept), std::end(kept), copy.fighters()[0].boons));
  for (uint32_t seed = 0; seed < 60; ++seed) {                             // no gold, no eggs. And nobody here has monsters
    World d(flat(), {brawler()}, seed, shelf());
    d.addFighter(0, 0, Brain::Human, {-1, 0}), d.addFighter(0, 1, Brain::Bot, {.3f, 0});
    d.market(Market::Draft), d.playTo(3), d.opening(1);
    while (d.phase() != Phase::Shop) d.step({});
    for (const uint8_t c : d.fighters()[0].choices) CHECK(int(c) - 1 != egg && int(c) - 1 != d.shop().find("monster_rounds"));
  }
}
TEST(items, more_against_monsters) {
  const auto hurt = [](bool with, bool beast) {
    CharacterDef c = Bench::armed(brawler()), pet = brawler();
    c.health = pet.health = 1000, pet.id = "beast", pet.hidden = true, pet.summon.life = 60;
    c.abilities[Skill] = once("call", calls(EffectKind::Summon, "beast"), .5f);
    std::vector<CharacterDef> defs{c, pet};
    std::string err;
    CHECK(link(defs, err));
    World w(flat(), defs, 7, shelf());
    w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Human, {.3f, 0});
    w.market(Market::Open);
    Input in[2];
    in[0].aim = {.3f, 0}, in[1].aim = {.3f, 0};
    const int item = w.shop().find("monster_rounds");
    CHECK(w.prey(w.fighters()[0]) && w.suits(w.fighters()[0], item));
    if (with) in[0].order = buying(item);
    w.step(in, 2), in[0].order = 0;
    while (w.phase() != Phase::Fighting) w.step(in, 2);
    if (beast) { in[1].hold[Skill] = true; w.step(in, 2); in[1].hold[Skill] = false; for (int i = 0; i < 90; ++i) w.step(in, 2); }
    in[0].hold[Attack] = true;
    for (int i = 0; i < 300; ++i) {
      w.step(in, 2);
      for (const Event& e : w.events()) if (e.kind == EventKind::Hit && e.fighter == 0 && w.fighters()[size_t(e.other)].monster() == beast) return e.amount;
    }
    return 0.f;
  };
  NEAR(hurt(false, true), 10, .01); NEAR(hurt(true, true), 14.5f, .01); NEAR(hurt(true, false), 10, .01);
  Bench b;
  CHECK(!b.w.prey(b.at(0)) && !b.w.suits(b.at(0), b.w.shop().find("monster_rounds")));
}
TEST(items, a_hex_that_holds_them) {
  CharacterDef c = brawler();
  c.speed = 5;
  const auto anchored = [](const Bench& b) { return b.w.anchored(b.at(1)); };
  { Bench b({-3.5f, 0}, c); const int i = b.give(0, "slowing_hex"); b.use(0); NEAR(anchored(b), 7, .05); NEAR(b.at(0).itemWait[i], 70, .1); CHECK(b.w.anchored(b.at(0)) == 0 && b.count(EventKind::ItemUsed) == 1);
    b.in[1].move = {1, 0}; b.step(30); vec2 from = b.at(1).pos; b.step(60); NEAR(glm::distance(b.at(1).pos, from), c.speed * .8f, .1);       // 20% slower, but walking
    b.in[1].move = {}; b.step(30); from = b.at(1).pos; b.tap(1, Dash, 40); CHECK(!b.w.ready(b.at(1), Dash) && glm::distance(b.at(1).pos, from) < .1f && b.at(1).cooldown[Dash] <= 0);
    const float before = b.at(0).health; b.in[1].aim = b.at(0).pos; b.tap(1, Skill, 90); CHECK(b.at(0).health <= before && b.w.wait(b.at(1), Skill) > 0);      // everything else works
    World copy(b.w); CHECK(copy.load(b.w.save()) && copy.checksum() == b.w.checksum() && copy.anchored(copy.fighters()[1]) > 0);
    b.step(5 * 60); CHECK(anchored(b) == 0 && b.w.ready(b.at(1), Dash)); from = b.at(1).pos; b.tap(1, Dash, 40); CHECK(glm::distance(b.at(1).pos, from) > 1); }
  { Bench b({6, 0}); const int i = b.give(0, "slowing_hex"); b.use(0); CHECK(b.count(EventKind::ItemUsed) == 0 && b.at(0).itemWait[i] == 0 && anchored(b) == 0); }       // nobody within 10 metres
  // Neither can items move them, and trying costs nothing.
  for (const char* id : {"rift_stone", "trading_mirror"}) { Bench b({-2, 0}); b.give(0, "slowing_hex"); const int i = b.give(1, id); b.use(0); const vec2 from = b.at(1).pos; b.use(1); b.step(30); CHECK(b.w.stuck(b.at(1), i) && b.at(1).itemWait[i] == 0 && glm::distance(b.at(1).pos, from) < .1f); b.step(7 * 60); b.use(1); b.step(30); CHECK(b.at(1).itemWait[i] > 0 && glm::distance(b.at(1).pos, from) > 1); }
}
TEST(items, twelve_rules_of_their_own) {
  { CharacterDef c = brawler(); c.health = 1000; Bench b({-3.5f, 0}, c); b.give(0, "seventh_toll"); for (int i = 1; i <= 14; ++i) { const float d = b.blow(0, Attack); NEAR(d, i % 7 ? 10 : 20, .01); } }
  { Bench b; const int i = b.give(0, "stubborn_root"); const float hit = b.blow(1, Attack); NEAR(hit, 6.5f, 2.1); CHECK(b.at(0).itemTally[i] >= .5f);
    b.in[0].move = {-1, 0}, b.step(); CHECK(b.w.resist(b.at(0), DamageType::Physical) == 0); }
  { Bench b({-3.5f, 0}); b.give(0, "bitter_kettle"); b.blow(1, Attack), b.blow(1, Attack); const float before = b.at(1).health; b.use(0); b.step(10); NEAR(before - b.at(1).health, 10, .1); b.use(0); CHECK(b.count(EventKind::ItemUsed) == 1); }
  { Bench b; const int i = b.give(0, "way_lantern"); b.use(0); CHECK(b.at(0).itemWait[i] == 0); b.in[0].move = {0, 1}; b.blow(1, Attack); b.in[0].move = {}; const vec2 away = b.at(0).pos; const float hurt = b.at(0).health; CHECK(away.y > 2);
    b.use(0); NEAR(glm::distance(b.at(0).pos, vec2(-5, 0)), 0, .6); CHECK(b.at(0).health >= hurt && b.at(0).itemWait[i] > 10); }
  { Bench b; b.give(0, "way_lantern"); const int i = b.w.keyed(b.at(0), 0); b.use(0); b.step(6 * 60 + 5); CHECK(b.at(0).itemWait[i] > 20 && b.at(0).itemTime[i] == 0); }
  { Bench b; b.give(0, "turncoat"); NEAR(b.blow(1, Attack), 6.5f, .01); b.use(0); NEAR(b.blow(1, Attack), 10, .01); NEAR(b.blow(0, Attack), 12.5f, .01); }
  { Bench b({0, 0}); b.give(0, "trading_mirror"); const vec2 a = b.at(0).pos, o = b.at(1).pos; b.use(0); NEAR(glm::distance(b.at(0).pos, o), 0, .1); NEAR(glm::distance(b.at(1).pos, a), 0, .1); CHECK(b.at(1).slowed > 0); }
  { Bench b({8, 0}); b.give(0, "trading_mirror"); b.use(0); CHECK(b.count(EventKind::ItemUsed) == 0); }      // nobody close enough, so it stays ready
  { Bench b; b.give(0, "red_thread"); b.use(0); b.step(60); const float before = b.at(1).health; b.blow(1, Attack); NEAR(before - b.at(1).health, 5, .01);
    b.in[1].move = {1, 0}; float far = 0; b.use(0); Bench c; c.give(0, "red_thread"); c.use(0); c.in[1].move = {1, 0}; for (int i = 0; i < 300; ++i) c.step(), far = std::max(far, glm::distance(c.at(0).pos, c.at(1).pos)); CHECK(far > 5.5f && far < 7.5f); c.step(120); CHECK(glm::distance(c.at(0).pos, c.at(1).pos) > 8); }
  { Bench b({0, 0}); b.give(0, "moth_jar"); const float before = b.at(1).health; b.step(5 * 60 + 90); NEAR(before - b.at(1).health, 12, .01); }
  { Bench b; b.give(0, "late_shadow"); const float d = b.blow(0, Attack); NEAR(d, 10 * 1.05f * 1.5f, .02); }
  { Bench b; b.give(0, "late_shadow"); b.in[0].hold[Attack] = true, b.step(), b.in[0].hold[Attack] = false; b.step(15); const float before = b.at(1).health; b.in[0].move = {0, 1}; b.step(60); NEAR(before - b.at(1).health, 5.25f, .02); }      // where it was made, not where its owner is by now
  { Bench b; b.give(0, "edge_of_ruin"); const float whole = b.blow(0, Attack); while (b.at(0).health > 40) b.blow(1, Attack); const float hurt = b.blow(0, Attack); CHECK(whole < 11.6f && hurt > 15); }
  { Bench b({10, 0}); b.give(0, "crooked_coin"); int casts = 0, again = 0; for (int i = 0; i < 200; ++i) { b.tap(0, Skill, 40); ++casts; again += b.at(0).cooldown[Skill] <= .4f; b.step(90); } CHECK(again > casts * .08f && again < casts * .24f); }
  { ShopDef s = shelf(); World w(flat(), {brawler()}, 7, s); w.addFighter(0, 0, Brain::Human, {-1, 0}), w.addFighter(0, 1, Brain::Dummy, {.3f, 0}); w.addFighter(0, 1, Brain::Human, {6, 6}); w.market(Market::Open);
    Input in[3]; in[0].order = buying(s.find("winners_ledger")); w.step(in, 3); in[0].order = 0; NEAR(w.bonus(w.fighters()[0], DamageType::Physical), .08f, 1e-4); 
    in[0].hold[Attack] = true, in[0].aim = {6, 6};
    for (int i = 0; i < 120 * 60 && w.score(0) == 0; ++i) { const vec2 to = w.fighters()[2].pos - w.fighters()[0].pos; in[0].move = glm::length(to) > 1.2f ? glm::normalize(to) : vec2(0), in[0].aim = w.fighters()[2].pos; w.step(in, 3); }
    CHECK(w.score(0) == 1); NEAR(w.bonus(w.fighters()[0], DamageType::Magical), .15f, 1e-4); while (w.phase() != Phase::Countdown) w.step(in, 3); NEAR(w.bonus(w.fighters()[0], DamageType::Magical), .15f, 1e-4); }
}

TEST(noise, the_blind_see_nothing_but_noise) {
  World w(flat(), {mole(), brawler()}, 7);
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(1, 1, Brain::Human, {4, 0});
  Input in[2];
  in[0].aim = {4, 0}, in[1].aim = {0, 0};
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  const auto heard = [&] { int n = 0; for (const Noise& s : w.noises()) n += w.hears(w.fighters()[0], s); return n; };
  for (int i = 0; i < 120; ++i) w.step(in, 2);
  CHECK(!w.canSee(w.fighters()[0], w.fighters()[1]) && w.canSee(w.fighters()[1], w.fighters()[0]));
  CHECK(w.noises().empty());                           // whoever stands still can't be found
  in[1].move = {0, 1};
  for (int i = 0; i < 60; ++i) w.step(in, 2);
  CHECK(heard() >= 2);                                 // steps
  for (const Noise& s : w.noises()) CHECK(s.owner == 1 && s.body && !w.hears(w.fighters()[1], s) && glm::distance(s.pos, w.fighters()[1].pos) < 6 * (s.age + .02f));
  in[1].move = {0, 0};
  for (int i = 0; i < 180; ++i) w.step(in, 2);
  CHECK(w.noises().empty());                           // and it gets dark again
  in[1].hold[Skill] = true;
  for (int i = 0; i < 20; ++i) w.step(in, 2);
  CHECK(heard() >= 1);
}
TEST(noise, steps_carry_only_so_far_and_farther_when_lit) {
  const auto steps = [](float away, int lit) {
    CharacterDef runner = brawler();
    World w(flat(), {mole(), runner}, 7);
    w.addFighter(0, 0, Brain::Human, {-12, 0});
    w.addFighter(1, 1, Brain::Human, {-12 + away, 0});
    Input in[2];
    while (w.phase() == Phase::Countdown) w.step(in, 2);
    int n = 0;
    for (int i = 0; i < 120; ++i) {
      if (lit) {
        Fighter& f = const_cast<Fighter&>(w.fighters()[1]);
        f.lasting = {Status{Lit, lit * 4, 3, 3, 1, 0, -1, .5f}};
      }
      in[1].move = {0, i / 30 % 2 ? 1.f : -1.f};
      w.step(in, 2);
      n += int(w.noises().size());
    }
    return n;
  };
  CHECK(steps(6, 0) > 0);
  CHECK(steps(12, 0) == 0);
  CHECK(steps(12, 4) > 0);
}
TEST(noise, listening_hears_the_silent) {
  CharacterDef c = mole();
  Effect ear; ear.kind = EffectKind::Aid, ear.hear = 3;
  c.abilities[Skill] = once("listen", ear);
  World w(flat(), {c, brawler()}, 7);
  w.addFighter(0, 0, Brain::Human, {-12, 0});
  w.addFighter(1, 1, Brain::Human, {12, 0});
  Input in[2];
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  in[0].hold[Skill] = true;
  int most = 0;
  for (int i = 0; i < 150; ++i) w.step(in, 2), most = std::max(most, int(w.noises().size()));
  CHECK(most > 0);
  for (int i = 0; i < 200; ++i) w.step({});
  CHECK(w.noises().empty());
}
TEST(noise, a_blind_bot_hunts_by_ear) {
  // The same fight twice with a silent opponent in two places: it can't tell. As soon as the opponent moves, it comes.
  const auto path = [&](vec2 where, bool moves) {
    World w(flat(), {mole(), brawler()}, 9);
    w.addFighter(0, 0, Brain::Bot, {-6, 0});
    w.addFighter(1, 1, Brain::Human, {6, 0});
    const_cast<Fighter&>(w.fighters()[1]).pos = where;
    std::vector<vec2> p;
    Input in[2];
    for (int i = 0; i < 60 * 3; ++i) {
      if (moves) in[1].move = {0, i / 40 % 2 ? 1.f : -1.f};
      w.step(in, 2);
      p.push_back(w.fighters()[0].pos);
    }
    return p;
  };
  CHECK(path({6, 7}, false) == path({6, -7}, false));
  CHECK(glm::distance(path({-2, 6}, true).back(), vec2(-2, 6)) < 3.5f);
}

// ---- rounds
TEST(round, dummy_respawns_and_never_ends_it) {
  CharacterDef c = brawler();
  c.abilities[Attack].effects[0].damage = 200;
  c.abilities[Attack].effects[0].knockback = 10;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {1.8f, 0});
  r.tap(Attack);
  r.step(10);
  CHECK(r.deaths == 1 && r.foe().act == Act::Dead && r.foe().health == 0);
  CHECK(r.w.phase() == Phase::Fighting);
  int steps = 0, respawns = 0;
  while (r.foe().act == Act::Dead && steps < 300) r.step(), ++steps, respawns += count(r.w, EventKind::Respawn, 1);
  CHECK(respawns == 1);
  NEAR(steps, 118, 4);
  CHECK(r.foe().health == c.health && r.foe().pos == r.foe().home);
  CHECK(r.w.score(0) == 0 && r.w.phase() == Phase::Fighting);
}
TEST(round, a_match_opens_and_pauses_between_rounds) {
  CharacterDef c = brawler();
  c.abilities[Attack].effects[0].damage = 500;
  World w(flat(), {c});
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(0, 1, Brain::Human, {1.4f, 0});
  w.seat();
  w.playTo(2);
  w.opening(2);
  Input hit[2];
  hit[0].move = {-1, 0}, hit[0].aim = {9, 0}, hit[0].hold[Attack] = true;
  const auto until = [&](Phase p) { int n = 0; while (w.phase() != p && n < 2000) w.step(hit, 2), ++n; return n; };
  w.step(hit, 2);
  CHECK(w.phaseTime() < 0 && w.phase() == Phase::Countdown);
  NEAR(until(Phase::Fighting), 209, 1);
  CHECK(w.round() == 1 && glm::distance(w.fighters()[0].pos, vec2(0, 0)) < .2f);      // nobody left early
  until(Phase::RoundOver);
  CHECK(w.score(0) == 1 && !w.matchOver());
  NEAR(until(Phase::Countdown), 180, 1);
  CHECK(w.round() == 2);
  NEAR(until(Phase::Fighting), 174, 1);
  until(Phase::RoundOver);
  CHECK(w.matchOver() && w.score(0) == 2);
  for (int i = 0; i < 600; ++i) w.step(hit, 2);
  CHECK(w.phase() == Phase::RoundOver && w.round() == 2);       // the winner is known, nothing starts again
  World quick(flat(), {c});
  quick.opening(30);
  quick.skipOpening();
  CHECK(quick.phaseTime() == 0);
}
TEST(round, the_bell_of_a_large_arena_shows_everybody) {
  const CharacterDef c = brawler();
  ArenaDef a = flat();
  a.half = {60, 40}, a.knell = 4, a.limit = 11;
  World w(a, {c});
  w.addFighter(0, 0, Brain::Human, {-50, 0});
  w.addFighter(0, 1, Brain::Human, {50, 0});
  w.seat();
  w.playTo(3, a.limit);
  const Input none[2];
  while (w.phase() != Phase::Fighting) w.step(none, 2);
  int strokes = 0;
  float first = 0;
  while (w.phase() == Phase::Fighting && w.phaseTime() < 10) {
    w.step(none, 2);
    if (count(w, EventKind::Knell) && ++strokes == 1) { first = w.phaseTime(); CHECK(w.fighters()[0].shown > 2.9f && w.fighters()[1].shown > 2.9f); }
    if (!strokes) CHECK(w.fighters()[1].shown <= 0);
    if (strokes == 1 && w.phaseTime() > first + World::kKnell + .1f) CHECK(w.fighters()[1].shown <= 0);
  }
  CHECK(strokes == 2);
  NEAR(first, 4, .05f);
}
TEST(move, who_is_left_alone_on_a_large_arena_runs_faster) {
  const CharacterDef c = brawler();
  const auto far = [&](float stride, float foe) {          // how far somebody gets in five seconds
    ArenaDef a = flat();
    a.half = {90, 40}, a.stride = stride;
    Rig r(a, c, {-80, 0}, Brain::Dummy, {foe, 0});
    r.in.move = {1, 0};
    r.step(300);
    return r.me().pos.x + 80;
  };
  const float plain = far(0, 80);
  CHECK(far(.35f, 80) > plain * 1.08f && far(.35f, 80) < plain * 1.35f);
  NEAR(far(.35f, -80 + plain + 3), plain, plain * .06f);   // with an opponent in view close by there is no time for that
}
ArenaDef field(std::vector<Wall> walls) {
  ArenaDef a = flat();
  a.half = {40, 26}, a.spawns = {{-30, 0}, {30, 0}}, a.walls = std::move(walls);
  return a;
}
// The safe area: it never stops shrinking, stays inside what it was, and is gone in the end.
TEST(round, the_safe_area_never_stops_shrinking) {
  const CharacterDef c = brawler();
  for (uint32_t seed = 1; seed < 9; ++seed) {
    World w(field({}), {c}, seed);
    w.addFighter(0, 0, Brain::Human, {-30, 0});
    w.addFighter(0, 1, Brain::Human, {30, 0});
    w.seat();
    w.playTo(3, 100);
    std::vector<Input> in(2);
    CHECK(!w.shrinks() && !w.outside({39, 25}));
    int begins = 0, ends = 0;
    World::Ring before{}, promised{};
    float when = 0;
    while (w.phase() != Phase::RoundOver && !ends) {
      for (size_t i = 0; i < 2; ++i) if (const vec2 to = w.safeIn(100).pos - w.fighters()[i].pos; w.shrinks()) in[i].move = glm::length(to) > 1 ? glm::normalize(to) : vec2(0);
      w.step(in.data(), 2);
      if (w.phase() != Phase::Fighting) continue;
      CHECK(w.shrinks());
      const World::Ring now = w.safe();
      if (before.radius > 0) {
        CHECK(glm::distance(now.pos, before.pos) <= before.radius - now.radius + 1e-3f && before.radius - now.radius < .03f);       // no leaps
        if (w.phaseTime() > 5 && !w.hunger()) CHECK(now.radius < before.radius);
      }
      if (w.phaseTime() < 3.9f) CHECK(!w.outside({39, 25}) && !w.outside({-39, -25}));
      before = now;
      if (when == 0 && w.phaseTime() > 30) promised = w.safeIn(20), when = w.phaseTime() + 20;
      if (when > 0 && std::abs(w.phaseTime() - when) < World::kStep / 2) { NEAR(now.radius, promised.radius, .02f); NEAR(glm::distance(now.pos, promised.pos), 0, .02f); }
      for (const Event& e : w.events()) if (e.kind == EventKind::Hunger) (e.pick ? ends : begins) += 1;
    }
    CHECK(begins == 1 && ends == 1);
    CHECK(w.hunger() && w.safe().radius < .05f);
  }
}
TEST(round, only_whoever_is_outside_is_bitten) {
  const CharacterDef c = brawler();
  World w(field({}), {c}, 3);
  w.addFighter(0, 0, Brain::Human, {-30, 0});
  w.addFighter(0, 1, Brain::Human, {30, 0});
  w.addFighter(0, 2, Brain::Dummy, {-39, -25});
  w.seat();
  w.playTo(3, 100);
  std::vector<Input> in(3);
  bool bitten = false;
  while (w.phase() != Phase::RoundOver && w.closedIn() < 1e-3f + 100) {
    const Fighter was = w.fighters()[0];
    in[0].move = w.safe().pos - was.pos;                    // one walks to the middle, the other one stays
    if (glm::length(in[0].move) > 1) in[0].move = glm::normalize(in[0].move);
    w.step(in.data(), in.size());
    if (w.phase() != Phase::Fighting) continue;
    const Fighter &me = w.fighters()[0], &other = w.fighters()[1];
    if (!w.hunger() && !w.outside(me.pos)) { NEAR(me.health, was.health, 1e-4f); }
    if (w.outside(other.pos)) bitten = true;
    if (!bitten) CHECK(other.health == c.health);
    CHECK(w.fighters()[2].health == c.health);
  }
  CHECK(bitten && w.score(0) == 1);
  const World::Ring last = w.safe();
  const std::vector<uint8_t> data = w.save();
  World copy = w;
  CHECK(copy.load(data) && copy.checksum() == w.checksum());
  for (int i = 0; i < 60; ++i) w.step(in.data(), in.size());
  CHECK(w.phase() == Phase::RoundOver && w.safe().radius == last.radius);                // it stays as it was until the next round
  while (w.phase() != Phase::Countdown) w.step(in.data(), in.size());
  CHECK(!w.shrinks());
}
TEST(round, nothing_is_safe_in_the_end) {
  const CharacterDef c = brawler();
  const auto play = [&](float first, float second, int& winner) {
    World w(flat(), {c});
    w.addFighter(0, 0, Brain::Human, {-1, 0});
    w.addFighter(0, 1, Brain::Human, {1, 0});
    w.seat();
    w.playTo(3, 4);
    std::vector<Input> in(2);
    int steps = 0;
    while (w.phase() != Phase::RoundOver && steps < 60 * 60) {
      for (size_t i = 0; i < 2; ++i) in[i].move = {0, 0};
      w.step(in.data(), 2), ++steps;
      if (steps == 95) {                    // somebody was hurt before
        World hurt = w;
        const_cast<Fighter&>(hurt.fighters()[0]).health = c.health * first, const_cast<Fighter&>(hurt.fighters()[1]).health = c.health * second;
        w = hurt;
      }
    }
    winner = w.score(0) ? 0 : w.score(1) ? 1 : -1;
    return float(steps) / 60;
  };
  int winner = 0;
  CHECK(play(1, 1, winner) < 20);           // it always ends
  CHECK(play(.1f, .9f, winner) < 20 && winner == 1);
}
// Bots don't have to be told twice.
TEST(round, bots_keep_to_the_safe_area) {
  CharacterDef c = brawler();
  c.health = 1000;
  float outside = 0, all = 0;
  for (uint32_t seed = 1; seed <= 12; ++seed) {
    World w(field({{{0, 6}, {8, .4f}}, {{0, -6}, {8, .4f}}, {{14, 0}, {.4f, 6}}, {{-14, 0}, {.4f, 6}}}), {c}, seed);
    w.addFighter(0, 0, Brain::Bot, {-36, 20});
    w.addFighter(0, 1, Brain::Bot, {36, -20});
    w.setLevel(0, BotLevel(seed % 4)), w.setLevel(1, BotLevel(seed % 4));
    w.seat();
    w.playTo(1, 80);
    const Input none[2];
    while (w.phase() != Phase::RoundOver && !w.hunger()) {
      w.step(none, 2);
      if (w.closedIn() > 0 && w.safe().radius > 3) for (const Fighter& f : w.fighters()) all += 1, outside += w.outside(f.pos);
    }
  }
  CHECK(all > 0 && outside / all < .03f);
}
// More than two: the round goes on until one team is left, the last one standing gets the point.
TEST(round, everyone_alone_and_teams) {
  CharacterDef sturdy = brawler();
  sturdy.abilities[Attack].effects[0].damage = 1000;
  const auto down = [&](World& w, int by, int whom) {        // puts one next to the other and lets it strike
    const int before = w.score(0) + w.score(1) + w.score(2) + w.score(3);
    std::vector<Input> in(w.fighters().size());
    for (int i = 0; i < 2000 && w.fighters()[size_t(whom)].act != Act::Dead; ++i) {
      const Fighter &a = w.fighters()[size_t(by)], &b = w.fighters()[size_t(whom)];
      in[size_t(by)].move = glm::distance(a.pos, b.pos) > 1.2f ? glm::normalize(b.pos - a.pos) : vec2(0);
      in[size_t(by)].aim = b.pos, in[size_t(by)].hold[Attack] = glm::distance(a.pos, b.pos) < 1.6f;
      w.step(in.data(), in.size());
    }
    CHECK(w.fighters()[size_t(whom)].act == Act::Dead);
    return w.score(0) + w.score(1) + w.score(2) + w.score(3) > before;
  };
  const auto next = [](World& w) { for (int i = 0; i < 600 && w.phase() != Phase::Fighting; ++i) w.step({}); CHECK(w.phase() == Phase::Fighting); };
  {
    World w(flat(), {sturdy}, 3);
    const std::vector<vec2> at = w.places({0, 1, 2, 3});
    CHECK(at.size() == 4);
    for (size_t a = 0; a < 4; ++a) for (size_t b = 0; b < a; ++b) CHECK(glm::distance(at[a], at[b]) > 8);
    for (int i = 0; i < 4; ++i) CHECK(w.addFighter(0, i, Brain::Human, at[size_t(i)]) == i);
    w.playTo(2);
    CHECK(w.sides() == 4);
    next(w);
    const vec2 first = w.fighters()[0].home;
    CHECK(!down(w, 2, 0) && w.phase() == Phase::Fighting);
    CHECK(!down(w, 2, 1) && w.phase() == Phase::Fighting);
    CHECK(down(w, 2, 3) && w.phase() == Phase::RoundOver && w.score(2) == 1 && w.bestOf(-1) == 1 && w.bestOf(2) == 0 && !w.matchOver());
    next(w);
    CHECK(w.fighters()[3].home == first && w.fighters()[0].home != first);      // everybody starts at another place
    CHECK(!down(w, 2, 0) && !down(w, 2, 1) && down(w, 2, 3) && w.score(2) == 2 && w.matchOver());
  }
  {
    World w(flat(), {sturdy}, 3);
    const std::vector<int> teams{0, 1, 0, 1};
    const std::vector<vec2> at = w.places(teams);
    for (int i = 0; i < 4; ++i) w.addFighter(0, teams[size_t(i)], Brain::Human, at[size_t(i)]);
    w.playTo(1);
    next(w);
    const vec2 first = w.fighters()[0].home;
    CHECK(first.x < 0 && w.fighters()[2].home.x < 0 && w.fighters()[1].home.x > 0 && w.fighters()[3].home.x > 0);
    CHECK(!down(w, 1, 0) && !down(w, 2, 1) && w.phase() == Phase::Fighting);
    w.leaveTo(3, BotLevel::Easy);                             // its player has gone
    CHECK(w.fighters()[3].brain == Brain::Bot && w.sides() == 2);
    World copy(flat(), {sturdy}, 9);
    for (int i = 0; i < 4; ++i) copy.addFighter(0, teams[size_t(i)], Brain::Human, at[size_t(i)]);
    CHECK(copy.load(w.save()) && copy.checksum() == w.checksum() && copy.fighters()[3].brain == Brain::Bot);
    if (w.fighters()[2].act != Act::Dead && w.phase() == Phase::Fighting) CHECK(down(w, 2, 3) && w.score(0) == 1 && w.score(1) == 0 && w.matchOver());
  }
}
TEST(round, ultimates_come_late) {
  const auto defs = shipped();
  for (size_t d = 0; d < defs.size(); ++d) {
    if (defs[d].hidden || !defs[d].abilities[Ult].exists()) continue;
    World w(flat(), defs, 7);
    w.addFighter(int(d), 0, Brain::Human, {-9, 0}), w.addFighter(int(d), 1, Brain::Human, {9, 0});
    for (int round = 0; round < 2; ++round) {               // every round anew, whatever was left of the last one
      while (w.phase() != Phase::Fighting) w.step({});
      Input in;
      int first = -1;
      for (int i = 0; i < 60 * 40 && first < 0; ++i) {
        Fighter& f = const_cast<Fighter&>(w.fighters()[0]);
        f.rage = 1, f.enraged = defs[d].rage.exists();
        if (defs[d].coil.exists()) for (const Fighter& o : w.fighters()) const_cast<Fighter&>(o).health = w.most(o);       // they can't stand still and run into each other
        in.hold[Ult] = i % 2;
        if (defs[d].beam.charge > 0) {                      // charged by light: with as much of it as makes the usual speed
          const int lit = int((1 - defs[d].beam.idle) / defs[d].beam.charge);
          Fighter& foe = const_cast<Fighter&>(w.fighters()[1]);
          foe.lasting = {Status{Lit, lit, 3, 3, 1, 0, -1, .5f}}, foe.lit = lit;
        }
        w.step(in);
        for (const Event& e : w.events()) if (e.kind == EventKind::CastStart && e.fighter == 0 && e.slot == Ult) first = i;
      }
      CHECK(first >= 60 * (defs[d].id == "strafe" ? 10 : defs[d].id == "hask" ? 32 : defs[d].id == "orsin" ? 25 : defs[d].id == "vorago" ? 37 : defs[d].id == "fulmar" ? 30 : 15) - 2 && first < 60 * (defs[d].id == "hask" || defs[d].id == "fulmar" ? 34 : defs[d].id == "vorago" ? 39 : 26));
      const_cast<Fighter&>(w.fighters()[1]).health = 0;
      while (w.phase() == Phase::Fighting) w.step({});
    }
  }
}
TEST(round, flow_and_score) {
  CharacterDef c = brawler();
  c.abilities[Attack].effects[0].damage = 60;
  World w(flat(), {c});
  w.addFighter(0, 0, Brain::Human, {0, 0});
  w.addFighter(0, 1, Brain::Bot, {1.8f, 0});
  CHECK(w.phase() == Phase::Countdown);
  Input in;
  in.move = {1, 0};
  in.aim = {9, 0};
  int steps = 0;
  while (w.phase() == Phase::Countdown) {
    w.step(in), ++steps;
    if (w.phase() == Phase::Countdown) CHECK(w.fighters()[0].pos == vec2(0, 0));
  }
  CHECK(steps == 90);
  CHECK(count(w, EventKind::RoundStart) == 1);
  int won = 0;
  for (steps = 0; w.phase() == Phase::Fighting && steps < 3600; ++steps) {
    in.move = w.fighters()[1].pos - w.fighters()[0].pos;
    in.aim = w.fighters()[1].pos;
    in.hold[Attack] = true;
    w.step(in);
    for (const Event& e : w.events())
      if (e.kind == EventKind::RoundWon) {
        ++won;
        CHECK(e.fighter == int(e.amount));
      }
  }
  CHECK(won == 1 && w.phase() == Phase::RoundOver);
  CHECK(w.score(0) + w.score(1) == 1);
  for (steps = 0; w.phase() == Phase::RoundOver && steps < 1000; ++steps) w.step(in);
  CHECK(steps == 180);
  CHECK(w.phase() == Phase::Countdown && count(w, EventKind::Respawn) == 2 && w.projectiles().empty());
  for (const Fighter& f : w.fighters()) CHECK(f.health == 100 && f.pos == f.home && f.act == Act::Idle && f.cooldown[Attack] == 0);
  CHECK(w.score(0) + w.score(1) == 1);
  w.restart();
  w.step(in);
  CHECK(count(w, EventKind::Respawn) == 2 && w.phase() == Phase::Countdown);
}

std::vector<CharacterDef> shipped();
// ---- the weapon itself: charged, thrown, called back, and what it sends home
std::vector<CharacterDef> weaver(const char* other = nullptr) {
  std::vector<CharacterDef> c;
  std::string err;
  for (const char* id : {"ismene", other, other ? "hush" : nullptr, "pinwasp"}) if (id) { c.emplace_back(); CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/") + id + ".json", c.back(), err)); }
  CHECK(link(c, err));
  for (CharacterDef& d : c) {
    if (d.summon.life > 0) continue;
    d.health = 300;
    for (AbilityDef& a : d.abilities) a.warmup = 0;
  }
  return c;
}
// Nobody carries a ward that sends shots back from every side, but the rules know them.
void ward(CharacterDef& d) {
  Effect e;
  e.kind = EffectKind::Aid, e.at = .1f, e.guard = 5, e.guardReach = 1.9f, e.guardAngle = 3.1415927f;
  d.abilities[Ult].effects = {e}, d.abilities[Ult].warmup = 0;
}
bool until(Rig& r, EventKind k, int steps) { while (steps-- > 0) { r.step(); if (count(r.w, k)) return true; } return false; }
void choose(Rig& r, int slot, int pick) {        // hold the key, turn to it, let go
  r.in.hold[slot] = true;
  while (r.me().pick[slot] != pick) r.in.turn = 1, r.step();
  r.in.turn = 0, r.step();
  r.in.hold[slot] = false, r.step();
}
TEST(blade, a_longer_charge_strikes_harder) {
  const auto strike = [](int held) {
    Rig r(flat(), weaver(), 0, {-2.4f, 0}, Brain::Dummy, {1, 0});
    r.in.hold[Skill] = true;
    r.step(held);
    CHECK(held > 156 ? r.me().charging == 0 : r.hits == 0 && r.me().charging > 0);
    r.in.hold[Skill] = false;
    r.step(40);
    return 300 - r.foe().health;
  };
  const float tap = strike(4), half = strike(30), full = strike(72), late = strike(400);
  CHECK(tap > 4 && half > tap + 2 && full > half + 2);
  NEAR(late, full, .01);                         // the arm gives way, and it strikes all the same
  NEAR(full, 39, .01);
}
TEST(blade, a_lunge_that_hits_is_ready_sooner) {
  const auto left = [](float away) {
    Rig r(flat(), weaver(), 0, {-2.4f, 0}, Brain::Dummy, {away, 0});
    r.in.aim = {1, 0};
    const float usual = r.w.cooldown(r.me(), Skill, 0);
    r.in.hold[Skill] = true, r.step(4), r.in.hold[Skill] = false;
    const vec2 from = r.me().pos;
    r.step(3);
    CHECK(r.me().pos.x > from.x + .3f);           // off at once
    r.step(30);
    return std::pair(r.hits, r.me().cooldown[Skill] / usual);
  };
  const auto hit = left(1), miss = left(9);
  if (hit.first != 1 || miss.first != 0) std::printf("  %d and %d hits\n", hit.first, miss.first);
  CHECK(hit.first == 1 && miss.first == 0);
  NEAR(miss.second - hit.second, 1 - weaver()[0].abilities[Skill].struck, .001);
}
TEST(blade, being_stunned_or_leaving_ends_a_charge) {
  Rig r(flat(), weaver(), 0, {-6, 0}, Brain::Dummy, {6, 0});
  r.in.hold[Skill] = true;
  r.step(30);
  CHECK(r.me().charging > .4f);
  r.in.aim = {-3, 3};
  r.tap(Dash);
  r.step(4);
  CHECK(r.me().charging == 0 && r.me().dashing);
  r.in.hold[Skill] = false;
  r.step(60);
  CHECK(r.me().cooldown[Skill] == 0);            // nothing was spent
}
TEST(blade, a_thrown_blade_flies_on_until_it_is_called) {
  ArenaDef a = flat();
  a.walls = {{{-4, 3}, {.4f, 1}, 0, false, false}};
  Rig r(a, weaver(), 0, {-6, 0}, Brain::Dummy, {-2, 0});
  r.in.aim = {1, 0};
  r.tap(Skill2);
  r.step(30);
  CHECK(r.hits == 1 && r.w.away(r.me()) && r.w.projectiles().size() == 1);
  CHECK(r.w.ability(r.me(), Attack).id == "spur" && !r.w.ready(r.me(), Skill));
  CHECK(r.w.ability(r.me(), Skill2).id == "take_up" && r.w.ready(r.me(), Skill2));
  // It never stops, never leaves for good, and passes her again and again.
  float slowest = 99, furthest = 0, nearest = 99;
  int bends = 0;
  for (int i = 0; i < 900; ++i) {
    const vec2 was = r.w.projectiles().empty() ? vec2(0) : r.w.projectiles()[0].pos;
    r.step();
    if (r.w.projectiles().size() != 1) break;
    const Projectile& p = r.w.projectiles()[0];
    bends += p.side != 0;
    if (!count(r.w, EventKind::Bounced)) slowest = std::min(slowest, glm::distance(was, p.pos) * 60);
    furthest = std::max(furthest, glm::distance(p.pos, r.me().pos)), nearest = std::min(nearest, glm::distance(p.pos, r.me().pos));
  }
  CHECK(r.w.away(r.me()) && r.w.ability(r.me(), Skill2).id == "take_up");
  CHECK(slowest > 12 && furthest < 18 && nearest < 2 && bends > 30);
  CHECK(r.hits >= 2 && r.hits < 24);             // whoever stands in its way is struck once each time it comes by
  r.tap(Skill2);
  CHECK(until(r, EventKind::Returned, 90));
  CHECK(!r.w.away(r.me()));
  CHECK(r.w.ability(r.me(), Attack).id == "selvage" && r.w.ability(r.me(), Skill2).id == "cast_off");
}
TEST(blade, a_thrown_blade_is_never_lost) {      // in every corner of a narrow place, thrown in all directions
  ArenaDef a = flat();
  a.walls = {{{0, 1.6f}, {3, .3f}, 0, false, false}, {{0, -1.6f}, {3, .3f}, 0, false, false}, {{3, 0}, {.3f, 1.6f}, 0, false, false}, {{-1, 0}, {.4f, .4f}, .6f, true, false}};
  for (int way = 0; way < 24; ++way) {
    Rig r(a, weaver(), 0, {1.2f, 0}, Brain::Dummy, {9, 6});
    r.in.aim = r.me().pos + dirOf(float(way) * .2618f) * 5.f;
    r.tap(Skill2);
    for (int i = 0; i < 400; ++i) {
      r.step();
      for (const Projectile& p : r.w.projectiles()) CHECK(p.home || !overlaps(a, p.pos, .2f, false));
    }
    if (r.w.away(r.me())) { r.tap(Skill2); CHECK(until(r, EventKind::Returned, 90)); }
    CHECK(r.w.ready(r.me(), Attack));
  }
}
// Hask fires at her, and she strikes so that the blow comes this many steps before the bullet would hit her.
struct Met { bool back = false; float lost = 0, hurt = 0; };
Met meets(int early) {
  Met out;
  int hits = -1;
  for (const bool swings : {false, true}) {
    Rig r(flat(), weaver("hask"), 1, {-3, 0}, Brain::Human, {3, 0});
    std::vector<Input> both(2);
    both[0].aim = {3, 0}, both[1].aim = {-3, 0};
    const int blow = int(std::lround(r.w.def(0).abilities[Attack].effects[0].at * 60));
    for (int i = 0; i < 120; ++i) {
      both[1].hold[Attack] = i >= 30 && i < 33;
      both[0].hold[Attack] = swings && i == hits - early - blow;
      r.w.step(both.data(), 2);
      out.back |= count(r.w, EventKind::Reflected) > 0;
      for (const Event& e : r.w.events()) if (e.kind == EventKind::Hit) { if (e.fighter == 1 && !swings) hits = i; if (e.fighter == 0 && swings && !out.hurt && e.slot == Attack) out.hurt = e.amount; }
    }
    if (swings) out.lost = 300 - r.me().health;
  }
  CHECK(hits > 0);
  return out;
}
TEST(blade, only_a_well_timed_swing_sends_a_shot_home) {
  const Met well = meets(3), early = meets(16), late = meets(-4);
  CHECK(well.back && well.lost == 0 && well.hurt > 4);
  CHECK(!early.back && early.lost > 0);
  CHECK(!late.back && late.lost > 0);
  int window = 0;
  for (int i = -4; i < 20; ++i) window += meets(i).back;
  std::printf("  a bullet can be met for %d steps\n", window);
  CHECK(window >= 5 && window <= 9);             // about a tenth of a second
}
TEST(blade, holding_a_charge_sends_nothing_back) {
  Rig r(flat(), weaver("hask"), 1, {-3, 0}, Brain::Human, {3, 0});
  std::vector<Input> both(2);
  both[0].aim = {3, 0}, both[1].aim = {-3, 0}, both[0].hold[Skill] = true;
  bool back = false;
  for (int i = 0; i < 90; ++i) both[1].hold[Attack] = i > 10, r.w.step(both.data(), 2), back |= count(r.w, EventKind::Reflected) > 0;
  CHECK(!back && r.me().health < 300 && r.me().charging > 0);
}
// Everything that anybody shoots or throws, sent back by a ward, at every speed: it returns, it is weaker, it can be dodged, and nothing breaks.
TEST(blade, every_shot_can_be_sent_back_fairly) {
  const auto defs = shipped();
  int shots = 0, returned = 0, heavy = 0;
  for (size_t d = 0; d < defs.size(); ++d)
    for (int s = 0; s < SlotCount; ++s)
      for (int i = 0; i < defs[d].choices(s); ++i)
        for (const Effect& e : defs[d].ability(s, i).effects) {
          if ((e.kind != EffectKind::Projectile && e.kind != EffectKind::Lob) || e.wielded) continue;
          CharacterDef one = defs[d];
          AbilityDef& a = one.abilities[Attack];
          a = defs[d].ability(s, i), a.found = 0, a.shells = 0, a.needed.clear(), a.sooner.clear(), a.needsRage = a.onRelease = a.perShot = false, a.from = AbilityDef::From::Anywhere;
          a.effects = {e}, a.raged.clear(), a.last.clear(), a.near.clear(), a.sharp.clear(), a.effects[0].at = 0, a.effects[0].spread = a.effects[0].moveSpread = 0, a.effects[0].count = 1;
          one.more[Attack].clear(), one.hidden = false, one.health = 400, one.grit = {}, one.deck = {}, one.grow = {}, one.blind = false, one.finds = {};
          std::vector<CharacterDef> cast = defs;
          cast[d] = one;
          for (CharacterDef& c : cast) if (c.id == "ismene") c.health = 400, ward(c);
          World w(flat(), cast, 3);
          w.addFighter(20, 0, Brain::Human, {-2.6f, 0}), w.addFighter(int(d), 1, Brain::Human, {2.6f, 0});
          std::vector<Input> in(w.fighters().size() + 16);
          in[0].aim = {2.6f, 0}, in[1].aim = {-2.6f, 0};
          w.seat();
          bool sent = false;
          float strongest = 0;
          for (int step = 0; step < 330; ++step) {
            in[0].hold[Ult] = step == 100, in[1].hold[Attack] = step == 150;
            w.step(in.data(), w.fighters().size());
            for (const Event& ev : w.events()) if (ev.kind == EventKind::Reflected) sent = true;
            for (const Projectile& p : w.projectiles()) if (p.team == 0) { CHECK(p.effect.speed <= 26.01f && p.def == int(d)); strongest = std::max(strongest, p.effect.damage); }
            for (const Lob& l : w.lobs()) if (l.team == 0) strongest = std::max(strongest, l.effect.damage);
          }
          ++shots, returned += sent, heavy += e.heavy;
          if (sent == e.heavy) std::printf("  %s %s: %s\n", defs[d].id.c_str(), defs[d].ability(s, i).id.c_str(), sent ? "came back" : "did not come back");
          CHECK(sent != e.heavy && strongest <= std::min(22.f, e.damage * (one.music.exists() ? w.flair(w.fighters()[1]) : 1.f) * .75f) + .01f);
        }
  std::printf("  %d kinds of shots, %d sent back, %d too heavy\n", shots, returned, heavy);
  CHECK(shots > 15);
}
TEST(blade, nobody_keeps_the_blade_of_somebody_else) {
  auto defs = weaver();
  ward(defs[0]);
  Rig r(flat(), defs, 0, {-3, 0}, Brain::Human, {3, 0});
  std::vector<Input> both(2);
  both[0].aim = {4, 0}, both[1].aim = {-3, 0};
  bool back = false, sent = false;
  for (int i = 0; i < 200; ++i) {
    both[1].hold[Ult] = i == 0;
    both[0].hold[Skill2] = i == 50;
    r.w.step(both.data(), 2);
    sent |= count(r.w, EventKind::Reflected) > 0, back |= count(r.w, EventKind::Returned) > 0;
  }
  CHECK(sent && back && !r.w.away(r.me()) && !r.w.away(r.foe()));
}
TEST(blade, the_line_pulls_over_water_but_not_through_walls) {
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {1, 4}, 0, false, true}, {{0, 7}, {.5f, 2}, 0, false, false}};
  a.walls[0].height = .4f;
  Rig r(a, weaver(), 0, {-4, 0}, Brain::Dummy, {8, -8});
  r.in.aim = {3, 0}, r.in.move = {0, -1};        // where it aims, not where it runs
  r.tap(Dash);
  r.in.move = {0, 0};
  r.step(30);
  NEAR(r.me().pos.x, 3, .25);
  NEAR(r.me().pos.y, 0, .1);
  r.in.aim = {0, 0};                             // on the water: comes down beside it
  r.tap(Dash);
  r.step(30);
  CHECK(!overlaps(a, r.me().pos, .45f, true));
  Rig q(a, weaver(), 0, {-4, 7}, Brain::Dummy, {8, -8});
  q.in.aim = {4, 7};
  q.tap(Dash);
  q.step(30);
  CHECK(q.me().pos.x < -.5f && q.me().pos.x > -2);
}
TEST(blade, a_stun_costs_neither_a_tool_nor_the_way_back) {
  for (const bool thrown : {false, true}) {
    auto defs = weaver();
    CharacterDef foe = brawler();
    foe.abilities[Attack].effects[0].stun = .2f, foe.abilities[Attack].effects[0].range = 20, foe.abilities[Attack].effects[0].at = 0;
    defs.push_back(foe);
    World w(flat(), defs, 7);
    w.addFighter(0, 0, Brain::Human, {0, 0}), w.addFighter(int(defs.size()) - 1, 1, Brain::Human, {2, 5});
    Input in[2];
    in[0].aim = {6, 0}, in[1].aim = {0, 0};
    const auto press = [&](int who, int slot) { in[who].hold[slot] = true, w.step(in, 2), in[who].hold[slot] = false; };
    while (w.phase() == Phase::Countdown) w.step(in, 2);
    const int slot = thrown ? Skill2 : Skill3;
    if (thrown) {
      press(0, Skill2);
      for (int i = 0; i < 60; ++i) w.step(in, 2);
    }
    press(0, slot);
    if (!thrown) w.step(in, 2);                  // it goes when the key comes up
    const Fighter& f = w.fighters()[0];
    CHECK(f.castSlot == slot);
    press(1, Attack);
    CHECK(f.castSlot < 0 && f.stunned > 0);
    CHECK(thrown ? w.ability(f, Skill2).id == "take_up" && w.ready(f, Skill2) : w.wait(f, Skill3) <= World::kAfterBreak);
  }
}
TEST(blade, five_tools_with_a_clock_each) {
  {                                              // the hole drags, swallows and closes
    Rig r(flat(), weaver("hask"), 1, {-5, 0}, Brain::Human, {2.6f, 0});
    std::vector<Input> both(2);
    both[0].aim = {1, 0}, both[1].aim = {-5, 0};
    int swallowed = 0, burst = 0;
    float nearest = 9;
    for (int i = 0; i < 260; ++i) {
      both[0].hold[Skill3] = i < 3, both[1].hold[Attack] = i > 60;
      r.w.step(both.data(), 2);
      swallowed += count(r.w, EventKind::Swallowed), burst += count(r.w, EventKind::Detonated);
      nearest = std::min(nearest, glm::distance(r.foe().pos, vec2(1, 0)));
    }
    CHECK(nearest < .8f && swallowed > 0 && burst >= 1 && r.foe().health < 290);
  }
  {                                              // the beam holds on, turns slowly and stops at walls
    Rig r(flat(), weaver(), 0, {-4, 0}, Brain::Dummy, {2, 0});
    choose(r, Skill3, 1);
    CHECK(r.w.wait(r.me(), Skill3, 1) > 10 && r.w.wait(r.me(), Skill3, 0) <= 1);      // only this one is used up
    r.step(130);
    const float damage = 300 - r.foe().health;
    CHECK(damage > 30 && damage < 38);
    ArenaDef a = flat();
    a.walls = {{{-1, 0}, {.3f, 2}, 0, false, false}};
    Rig q(a, weaver(), 0, {-4, 0}, Brain::Dummy, {2, 0});
    choose(q, Skill3, 1);
    q.step(130);
    CHECK(q.hits == 0);
  }
  {                                              // the shell bursts
    Rig r(flat(), weaver(), 0, {-4, 0}, Brain::Dummy, {2, 0});
    choose(r, Skill3, 2);
    r.step(70);
    CHECK(r.hits == 1 && r.foe().health < 285);
  }
  {                                              // the snag waits, then holds
    Rig r(flat(), weaver(), 0, {-2, 0}, Brain::Human, {3, 0});
    std::vector<Input> both(2);
    both[0].aim = {1, 0}, both[1].aim = {-2, 0};
    for (int i = 0; i < 90; ++i) both[0].hold[Skill3] = i < 5, both[0].turn = i > 0 && i < 4, r.w.step(both.data(), 2);     // three choices on
    CHECK(r.w.things().size() == 1 && r.foe().health == 300);
    both[1].move = {-1, 0}, both[1].aim = {-2, 0}, both[0].aim = {3, 0};
    float held = 0;
    for (int i = 0; i < 60; ++i) r.w.step(both.data(), 2), held = std::max(held, r.foe().rooted);
    CHECK(held > .8f && r.foe().health < 290 && r.w.things().empty());
  }
  {                                              // the star: three times six rays
    Rig r(flat(), weaver(), 0, {-4, 0}, Brain::Dummy, {3, 0});
    r.in.aim = {0, 0};
    choose(r, Skill3, 4);
    const int rays = seen(r, EventKind::Rays, 260);
    CHECK(rays == 18 && r.w.things().empty());
  }
}
TEST(blade, five_wasps_hunt) {
  const auto alive = [](const World& w) { return w.creatures(0, false); };
  {                                              // they come out all around, follow over a wall and strike
    ArenaDef a = flat();
    a.walls = {{{0, 0}, {.4f, 3}, 0, false, false}};
    Rig r(a, weaver(), 0, {-2, 4}, Brain::Dummy, {3, 0});
    CHECK(alive(r.w) == 0);
    r.tap(Ult);
    r.step(60);
    CHECK(alive(r.w) == 5);
    vec2 middle{0};
    for (const Fighter& f : r.w.fighters()) if (f.owner == 0) middle += f.pos / 5.f;
    CHECK(glm::distance(middle, vec2(-2, 4)) < 3);
    std::set<int> who;
    float apart = 9, health = r.foe().health;
    for (int i = 0; i < 480; ++i) {
      r.step();
      for (const Event& e : r.w.events()) if (e.kind == EventKind::Hit && e.other == 1) who.insert(e.fighter);
      if (i > 120) for (const Fighter& f : r.w.fighters()) for (const Fighter& g : r.w.fighters()) if (f.owner == 0 && g.owner == 0 && f.id < g.id) apart = std::min(apart, glm::distance(f.pos, g.pos));
    }
    std::printf("  %.0f damage from %d wasps to somebody who stands still\n", health - r.foe().health, int(who.size()));
    CHECK(who.size() == 5 && health - r.foe().health > 60 && health - r.foe().health < 200);
    r.step(240);
    CHECK(alive(r.w) == 0);                      // their time is over
  }
  {                                              // one blow each brings them down
    auto defs = weaver("hask");
    Rig r(flat(), defs, 1, {-6, 0}, Brain::Dummy, {6, 0});
    r.tap(Ult);
    r.step(75);
    const CharacterDef& wasp = defs.back();
    CHECK(wasp.health <= defs[0].abilities[Attack].effects[0].damage);
    CHECK(wasp.speed < defs[1].speed * 1.12f);   // a dash is enough to get away from them for a while
  }
  {                                              // two opponents share them, and a wild creature is left alone
    World w(flat(), weaver("hask"), 7);
    w.addFighter(0, 0, Brain::Human, {0, 0});
    w.addFighter(1, 1, Brain::Dummy, {5, 1});
    w.addFighter(1, 2, Brain::Dummy, {-5, 1});
    std::vector<Input> in(3);
    while (w.phase() == Phase::Countdown) w.step(in.data(), 3);
    std::set<int> hit;
    for (int i = 0; i < 360; ++i) {
      in[0].hold[Ult] = i < 2;
      w.step(in.data(), 3);
      for (const Event& e : w.events()) if (e.kind == EventKind::Hit) hit.insert(e.other);
    }
    CHECK(hit.count(1) && hit.count(2));
  }
  {                                              // while nobody is to be seen they go with whoever called them
    ArenaDef a = flat();
    a.walls = {{{3, 0}, {.4f, 12}, 0, false, false}};
    Rig r(a, weaver(), 0, {-3, 0}, Brain::Dummy, {15, 0});
    r.tap(Ult);
    r.step(60);
    r.in.move = {0, 1};
    r.step(120);
    for (const Fighter& f : r.w.fighters()) if (f.owner == 0) CHECK(glm::distance(f.pos, r.me().pos) < 6);
  }
}
std::vector<CharacterDef> resting(const char* other = nullptr) {       // with the rule switched on, which the shipped blade leaves off
  auto c = weaver(other);
  c[0].abilities[Attack].missed = 3.5f;
  return c;
}
TEST(blade, a_swing_at_nothing_costs_nothing_for_now) {
  CHECK(weaver()[0].abilities[Attack].missed == 0);
  Rig r(flat(), weaver(), 0, {-6, 0}, Brain::Dummy, {6, 0});
  r.in.hold[Attack] = true;
  r.step(240);
  CHECK(r.hits == 0 && r.casts >= 3);
}
// A swing that meets nothing rests for a while, and nothing else does.
TEST(blade, a_swing_at_nothing_has_to_rest) {
  const AbilityDef swing = resting()[0].abilities[Attack];
  const float rest = swing.missed;
  NEAR(rest, 3.5, 1e-5);
  Rig r(flat(), resting(), 0, {-6, 0}, Brain::Dummy, {6, 0});
  r.in.hold[Attack] = true;
  r.step(30);
  CHECK(r.casts == 1 && r.w.missed(r.me(), Attack, 0) > rest - .5f && !r.w.ready(r.me(), Attack));
  NEAR(r.w.missed(r.me(), Attack, 0), r.w.wait(r.me(), Attack), 1e-5);
  int first = 30;                                // from the first swing to the next one, with the key down all the time
  while (r.casts == 1 && first < 600) r.step(), ++first;
  NEAR(first / 60.f, rest + swing.effects[0].at + .1f, .12);
  // The other moves don't wait, and neither does the kick while the blade is away.
  Rig k(flat(), resting(), 0, {-6, 0}, Brain::Dummy, {6, 0});
  k.tap(Attack);
  k.step(30);
  CHECK(k.w.missed(k.me(), Attack, 0) > 0 && k.w.ready(k.me(), Skill) && k.w.ready(k.me(), Skill2) && k.w.ready(k.me(), Dash));
  k.in.aim = {0, 0};
  k.tap(Skill2);
  k.step(75);
  CHECK(k.w.away(k.me()) && k.w.ability(k.me(), Attack).id == "spur" && k.w.ready(k.me(), Attack) && k.w.missed(k.me(), Attack, 1) == 0);
  k.tap(Attack);
  k.step(40);
  CHECK(k.w.ready(k.me(), Attack));              // a kick may miss
  // Every hit keeps the rhythm.
  Rig h(flat(), resting(), 0, {-1.6f, 0}, Brain::Dummy, {0, 0});
  h.in.hold[Attack] = true;
  h.step(26);
  CHECK(h.hits == 1 && h.w.missed(h.me(), Attack, 0) == 0);
  h.step(70);
  CHECK(h.casts >= 2);
  // Stunned before the blow: nothing was missed.
  auto defs = resting();
  CharacterDef foe = brawler();
  foe.abilities[Attack].effects[0].stun = .2f, foe.abilities[Attack].effects[0].range = 20, foe.abilities[Attack].effects[0].at = 0;
  defs.push_back(foe);
  Rig s(flat(), defs, int(defs.size()) - 1, {0, 0}, Brain::Human, {2, 5});
  Input in[2];
  in[0].aim = {6, 0}, in[1].aim = {0, 0};
  in[0].hold[Attack] = in[1].hold[Attack] = true;
  s.w.step(in, 2);
  in[0].hold[Attack] = in[1].hold[Attack] = false;
  CHECK(s.me().stunned > 0 && s.me().castSlot < 0);
  for (int i = 0; i < 40; ++i) s.w.step(in, 2);
  CHECK(s.w.missed(s.me(), Attack, 0) == 0 && s.w.ready(s.me(), Attack));
}
TEST(blade, what_a_swing_can_meet_besides_people) {
  // A shot that it sends back.
  Rig r(flat(), resting("hask"), 1, {-3, 0}, Brain::Human, {6.4f, 0});
  std::vector<Input> both(2);
  both[0].aim = {6, 0}, both[1].aim = {-3, 0};
  int back = 0, swings = 0;
  for (int i = 0; i < 120; ++i) {
    both[1].hold[Attack] = i >= 20 && i < 23;    // the shot takes about a quarter of a second to her, so it arrives with the blow
    both[0].hold[Attack] = i == 32 - int(std::lround(r.w.def(0).abilities[Attack].effects[0].at * 60));
    r.w.step(both.data(), 2);
    back += count(r.w, EventKind::Reflected);
    for (const Event& e : r.w.events()) swings += e.kind == EventKind::CastStart && e.fighter == 0;
    CHECK(r.w.missed(r.me(), Attack, 0) == 0);
  }
  CHECK(back == 1 && swings == 1);
  // Something that can be broken, but only what isn't her own.
  for (const bool mine : {false, true}) {
    Rig t(flat(), resting(), 0, {-6, 0}, Brain::Human, {6, 0});
    std::vector<Input> in(2);
    in[0].aim = {-4.5f, 0}, in[1].aim = {-4.5f, 0};
    const int who = mine ? 0 : 1;
    if (!mine) const_cast<Fighter&>(t.foe()).pos = {-2.2f, 0};
    const auto go = [&](int n) { while (n-- > 0) t.w.step(in.data(), 2); };
    in[size_t(who)].hold[Skill3] = true;
    while (t.w.fighters()[size_t(who)].pick[Skill3] != 3) in[size_t(who)].turn = 1, go(1);
    in[size_t(who)].turn = 0, go(1);
    in[size_t(who)].hold[Skill3] = false, go(40);
    CHECK(t.w.things().size() == 1);
    if (!mine) const_cast<Fighter&>(t.foe()).pos = {6, 0};
    in[0].hold[Attack] = true, go(1), in[0].hold[Attack] = false, go(30);
    CHECK((t.w.missed(t.me(), Attack, 0) > 0) == mine);
  }
}
TEST(blade, bad_files) {
  const std::string good = slurp(VOR_ASSETS "/characters/ismene.json");
  const auto swap = [&](const std::string& from, const std::string& to, const char* mention) {
    std::string s = good;
    const size_t at = s.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) rejects(true, s.replace(at, from.size(), to), mention);
  };
  swap("\"most\": 2.6", "\"most\": 0.4", "charge.most");
  swap("\"toAim\": true, \"web\": true", "\"web\": true", "web");
  swap("\"pull\": 4,", "\"pull\": 300,", "pull");
  swap("\"kind\": \"beam\", \"at\": 0.5, \"duration\": 1.6", "\"kind\": \"beam\", \"at\": 0.5", "duration");
  swap("\"turn\": 290, ", "", "turn");
  swap("\"from\": \"away\"", "\"from\": \"afar\"", "from");
  swap("\"missed\": 0", "\"missed\": -1", "missed");
  swap("\"missed\": 0", "\"missed\": 3.5, \"rest\": 2", "missed");
  swap("\"onRelease\": true, \"warmup\": 1", "\"onRelease\": true, \"missed\": 1", "missed");
}

// ---- music: blows on the beat, and songs that are played key by key
struct Stage : Rig {
  // Only the first piece of each ability and no encores, unless a test asks for them.
  static std::vector<CharacterDef> cast(int stages = 3, int piece = 0, int encores = 0) {
    std::vector<CharacterDef> c(2);
    std::string err;
    CHECK(loadCharacter(VOR_ASSETS "/characters/pell.json", c[0], err));
    c[1] = brawler(), c[1].health = 100000;
    c[0].music.stages.resize(size_t(stages));
    c[0].music.levels.resize(c[0].music.levels.size() - size_t(c[0].music.encores - encores)), c[0].music.encores = encores;
    if (piece >= 0) for (AbilityDef& a : c[0].abilities) if (a.song.exists()) a.song.pieces = {a.song.pieces[size_t(piece) % a.song.pieces.size()]};
    for (AbilityDef& a : c[0].abilities) a.warmup = 0;
    CHECK(link(c, err));
    return c;
  }
  std::map<int, int> verdicts;
  int missed = 0, wrong = 0;
  float sung = -1;
  std::vector<float> dealt;
  Stage(vec2 foe = {5, 0}, int stages = 3, int piece = 0, int encores = 0) : Rig(flat(), cast(stages, piece, encores), 1, {0, 0}, Brain::Dummy, foe) {}
  const MusicDef& music() const { return w.def(0).music; }
  void go(int n = 1) {
    while (n-- > 0) {
      step();
      for (const Event& e : w.events()) {
        if (e.fighter != 0) continue;
        if (e.kind == EventKind::Noted) ++verdicts[int(e.amount)];
        if (e.kind == EventKind::Missed) ++missed;
        if (e.kind == EventKind::Sung) sung = e.amount, wrong = e.note;
        if (e.kind == EventKind::Hit) dealt.push_back(e.amount);
      }
    }
  }
  void choose(int speed, int hand) { in.tune = uint8_t(1 + speed * MusicDef::kHands + hand); do go(); while (w.beat(me()) != music().speeds[size_t(speed)].beats[me().level]); in.tune = 0; }
  void end() { in.tune = kEndSong, go(), in.tune = 0; }
  void to(int off) { while ((me().pulse + 1 - off) % w.beat(me()) != 0) go(); }      // the next step is `off` steps after a beat
  void tapAt(int slot, int off) { to(off), in.hold[slot] = true, go(), in.hold[slot] = false; }
  void open(int slot) { in.hold[slot] = true, go(), in.hold[slot] = false; for (int i = 0; i < 90 && !me().playing(); ++i) go(); CHECK(me().playing()); }
  // Plays the song, `off` steps beside each note; held notes for their whole length. Leaves one note of each part out, and stops before the part `until`.
  void perform(int off = 0, int skip = -1, int until = 99) {
    constexpr int keys[3] = {Skill, Skill2, Skill3};
    while (me().playing() && int(me().songPart) < until) {
      const SongDef::Sheet v = w.sheet(me());
      for (int k : keys) in.hold[k] = false;
      for (size_t i = 0; i < v.notes.size(); ++i) {
        const int at = me().songAt + 1 - v.notes[i].at - off;
        if (int(i) != skip && at >= 0 && at <= v.notes[i].held) in.hold[keys[v.notes[i].key]] = true;
      }
      go();
    }
    for (int k : keys) in.hold[k] = false;
  }
  int notes(int slot) const { int n = 0; const SongDef::Piece& s = w.def(0).abilities[slot].song.pieces[0]; for (size_t p = 0; p < s.parts.size(); ++p) n += int(music().sheet(s, int(p), me().touch, w.beat(me())).notes.size()); return n; }
};
TEST(music, a_blow_is_judged_to_the_step) {
  for (int hand = 0; hand < MusicDef::kHands; ++hand)
    for (int off = -13; off <= 13; ++off) {
      Stage s;
      s.choose(1, hand);
      s.tapAt(Attack, off);
      s.go(40);
      const MusicDef::Hand& h = s.w.hand(s.me());
      const int by = off > 0 ? std::max(0, off - h.late) : -off, want = by <= h.sharp ? Sharp : by <= h.near ? Near : Off;
      CHECK(s.verdicts.size() == 1 && s.verdicts[want] == 1);
      CHECK(s.dealt.size() == 1);
      if (!s.dealt.empty()) NEAR(s.dealt[0], s.w.def(0).abilities[Attack].list(false, false, false, uint8_t(want))[0].damage * s.music().power(1, hand), .01);
    }
}
TEST(music, holding_the_key_never_finds_the_beat) {
  Stage s;
  s.to(11), s.in.hold[Attack] = true, s.go(400);
  CHECK(s.dealt.size() >= 8 && s.verdicts[Sharp] == 0 && s.me().run <= 1);
  for (size_t i = 1; i < s.dealt.size(); ++i) NEAR(s.dealt[i], s.w.def(0).abilities[Attack].effects[0].damage * s.w.flair(s.me()), .01);
}
TEST(music, hammering_is_worth_less_than_the_beat) {
  Stage timed, wild;
  int steps = 0;
  for (int i = 0; i < 12; ++i) { const float before = timed.w.phaseTime(); timed.tapAt(Attack, 0), timed.go(); steps += int(std::lround((timed.w.phaseTime() - before) * 60)); }
  while (steps-- > 0) wild.in.hold[Attack] = !wild.in.hold[Attack], wild.go();
  float a = 0, b = 0;
  for (float d : timed.dealt) a += d;
  for (float d : wild.dealt) b += d;
  std::printf("  %.0f in time, %.0f without\n", a, b);
  CHECK(a > b * 1.5f);
}
TEST(music, his_music_swells_and_says_when_to_strike) {
  Stage s({3, 0}, 0);
  const MusicDef::Swell& swell = s.music().swell;
  CHECK(swell.every == 16 && swell.beats == 4 && swell.boost > 0);
  const int beat = s.w.beat(s.me());
  std::vector<float> each;                                            // the damage of one blow on every beat
  for (int n = 1; n <= swell.every * 2; ++n) {
    const size_t before = s.dealt.size();
    CHECK(s.w.swells(s.me()) == ((s.me().pulse + beat / 2) / beat % swell.every >= swell.every - swell.beats));
    s.tapAt(Attack, 0), s.go(beat - 5);
    each.push_back(s.dealt.size() > before ? s.dealt.back() : 0);
  }
  const float usual = *std::min_element(each.begin(), each.end()), most = *std::max_element(each.begin(), each.end());
  CHECK(usual > 0);
  NEAR(most, usual * (1 + swell.boost), .01);
  CHECK(std::count_if(each.begin(), each.end(), [&](float d) { return d > usual * 1.1f; }) == 2 * swell.beats);
  s.open(Skill);
  CHECK(!s.w.swells(s.me()) && s.w.untilSwell(s.me()) < 0);           // a song is its own swell
}
TEST(music, a_great_organ_goes_down_with_its_song) {
  Stage s;
  s.open(Ult), s.go(90);
  CHECK(s.w.things().size() == 1);
  s.end(), s.go(120);
  CHECK(!s.me().playing() && s.w.things().empty());
}
TEST(music, every_song_can_be_played_without_a_mistake) {
  int songs = 0;
  for (int slot : {Skill, Skill2, Skill3, Ult})
    for (size_t piece = 0, all = Stage::cast(3, -1)[0].abilities[slot].song.pieces.size(); piece < all; ++piece)
      for (int choice = 0; choice < 6; ++choice) {
        Stage s({5, 0}, 3, int(piece));
        s.choose(choice / 2, choice % 2);
        const SongDef song = s.w.def(0).abilities[slot].song;
        const int notes = s.notes(slot);
        s.open(slot);
        const int lead = song.lead + s.w.hand(s.me()).lead;
        CHECK(s.me().songPart == 0 && s.me().songAt <= -lead * s.w.beat(s.me()) + 1 && s.me().songAt > -(lead + 1) * s.w.beat(s.me()));
        CHECK((s.me().pulse - s.me().songAt) % s.w.beat(s.me()) == 0);                   // the song begins on a beat
        s.perform((choice + int(piece)) % 3 * 3 - 3);
        CHECK(s.verdicts[Sharp] == notes && s.verdicts[Near] == 0 && s.verdicts[Off] == 0 && s.missed == 0 && s.wrong == 0);
        NEAR(s.sung, 1, 1e-4);
        CHECK(s.me().cooldown[slot] <= s.w.def(0).abilities[slot].cooldown * (1 - song.flawless));             // and the next one comes sooner
        songs += choice == 0;
      }
  std::printf("  %d songs\n", songs);
  CHECK(songs >= 28);
}
TEST(music, songs_are_long_and_easy_ones_ask_for_one_note_at_a_time) {
  const std::vector<CharacterDef> c = Stage::cast(3, -1);
  const MusicDef& m = c[0].music;
  for (int slot : {Skill, Skill2, Skill3, Ult}) {
    const SongDef& song = c[0].abilities[slot].song;
    std::set<std::string> names;
    for (const SongDef::Piece& p : song.pieces) {
      names.insert(p.name);
      int beats = 0;
      for (const uint8_t v : p.parts) beats += p.verses[v].beats;
      CHECK(slot == Ult ? beats >= 48 : beats >= 60 && beats <= 72);
      CHECK(!p.by.empty() && !p.band.empty());
      for (int hand = 0; hand < MusicDef::kHands; ++hand) {
        float worth = 0;
        for (size_t i = 0; i < p.parts.size(); ++i) { const SongDef::Sheet& s = m.sheet(p, int(i), hand, m.tempos[0]); worth += s.worth * float(s.notes.size()); }
        NEAR(worth, song.notes, .01);                                                // a whole song does the same, whatever it is
      }
      for (const SongDef::Verse& v : p.verses)
        for (size_t t = 0; t < m.tempos.size(); ++t) {
          const SongDef::Sheet &easy = v.sheets[t], &hard = v.sheets[m.tempos.size() + t];
          CHECK(int(v.chords.size()) == v.beats && easy.length == hard.length && easy.length == v.beats * m.tempos[t] && easy.notes.size() <= hard.notes.size());
          for (size_t i = 1; i < easy.notes.size(); ++i) CHECK(easy.notes[i].at - easy.notes[i - 1].at - easy.notes[i - 1].held >= m.tempos[t] * 2 / 7);
          bool used[3]{};
          for (const SongDef::Note& n : hard.notes) used[n.key] = true;
          CHECK(used[0] + used[1] + used[2] >= 2);
        }
    }
    CHECK(names.size() == song.pieces.size());
  }
}
TEST(music, every_piece_comes_before_any_comes_again) {
  Stage s({5, 0}, 3, -1);
  const size_t all = s.w.def(0).abilities[Skill].song.pieces.size();
  std::vector<int> came;
  for (size_t i = 0; i < all * 3; ++i) {
    s.open(Skill), came.push_back(s.me().songPiece), s.end();
    const_cast<Fighter&>(s.me()).cooldown[Skill] = 0, s.go(12);
  }
  std::set<int> first(came.begin(), came.begin() + std::ptrdiff_t(all));
  CHECK(first.size() == all);
  for (size_t i = 1; i < came.size(); ++i) CHECK(came[i] != came[i - 1]);
  std::vector<int> order(came.begin(), came.begin() + std::ptrdiff_t(all));
  CHECK(!std::is_sorted(order.begin(), order.end()));
}
// How much somebody gets out of a song who plays it like this. The first: whether a key is pressed for a note, the second: which other keys go down with it.
struct Player { const char* name; float hits, strays; bool all; };
float playedBy(const Player& p, int hand, int& broke, int& sung) {
  float dealt = 0;
  constexpr int keys[3] = {Skill, Skill2, Skill3};
  for (int seed = 0; seed < 4; ++seed) {
    std::mt19937 rng(unsigned(seed + 1));
    const auto chance = [&](float c) { return float(rng() % 1000) < c * 1000; };
    Stage s({2.5f, 0}, 3, seed, 2);
    s.choose(1, hand);
    for (int round = 0; round < 2; ++round) {
      s.open(Skill), s.sung = -1, s.wrong = 0;
      std::set<int> skipped, decided, slipped;
      int part = -1;
      while (s.me().playing()) {
        const SongDef::Sheet v = s.w.sheet(s.me());
        if (part != int(s.me().songPart)) part = s.me().songPart, skipped.clear(), decided.clear(), slipped.clear();
        for (int k : keys) s.in.hold[k] = false;
        for (size_t i = 0; i < v.notes.size(); ++i) {
          const int at = s.me().songAt + 1 - v.notes[i].at;
          if (at < 0 || at > v.notes[i].held) continue;
          if (decided.insert(int(i)).second) { if (!chance(p.hits)) skipped.insert(int(i)); else if (chance(p.strays)) slipped.insert(int(i)); }
          if (p.all) for (int k : keys) s.in.hold[k] = true;
          else if (skipped.count(int(i))) continue;
          else s.in.hold[keys[(v.notes[i].key + (slipped.count(int(i)) ? 1 : 0)) % 3]] = true;
        }
        s.go();
        if (s.w.again(s.me())) s.end();
      }
      for (int k : keys) s.in.hold[k] = false;
      broke += s.wrong == -2, ++sung;
      s.go(60);
      for (float& c : const_cast<Fighter&>(s.me()).cooldown) c = 0;
    }
    for (float d : s.dealt) dealt += d;
  }
  return dealt / 8;
}
TEST(music, pressing_every_key_breaks_the_song) {
  const Player all[] = {{"all notes", 1, 0, false}, {"a decent player: 85% of them, 5% on a wrong key", .85f, .05f, false}, {"a beginner: 70% of them, 10% on a wrong key", .70f, .10f, false}, {"all three keys for every note", 1, 0, true}};
  for (int hand = 0; hand < MusicDef::kHands; ++hand) {
    float did[4];
    int broke[4]{};
    for (int i = 0; i < 4; ++i) {
      int sung = 0;
      did[i] = playedBy(all[i], hand, broke[i], sung);
      std::printf("  %s: %s: %.0f damage for each song, %d of %d broke down\n", hand ? "Hard" : "Easy", all[i].name, did[i], broke[i], sung);
      if (i == 3) CHECK(broke[i] == sung);
    }
    CHECK(broke[0] == 0 && broke[1] <= hand && did[0] > did[1] && did[1] > did[2]);
    if (hand == 0) CHECK(broke[2] <= 1);
    CHECK(did[3] < did[2] * .35f);
  }
}
TEST(music, an_organ_without_wind_falls_silent) {
  Stage s;
  s.open(Skill);
  while (s.me().songAt < 0) s.go();
  CHECK(s.me().bellows == 1);
  s.dealt.clear();
  float before = 1;
  for (int i = 0; i < 400 && s.me().playing(); ++i) {
    for (int k : {Skill, Skill2, Skill3}) s.in.hold[k] = i % 2 == 0;
    s.go();
    if (!s.me().playing()) break;
    CHECK(s.me().bellows <= before + s.w.hand(s.me()).mend * 3 + 1e-4f);
    before = s.me().bellows;
  }
  for (int k : {Skill, Skill2, Skill3}) s.in.hold[k] = false;
  CHECK(!s.me().playing() && s.wrong == -2 && s.sung == 0 && s.me().level == 0 && s.me().run == 0);
  NEAR(s.me().cooldown[Skill], s.w.def(0).abilities[Skill].cooldown, .15);                       // the whole wait
  for (int k : {Skill2, Skill3}) CHECK(s.me().cooldown[k] > s.music().breath - .1f);              // and nothing else can be played yet
  s.go(int(60 * s.music().breath) + 2), s.open(Skill2);
  CHECK(s.me().bellows == 1);
}
TEST(music, a_song_played_well_goes_on_for_an_encore) {
  Stage s({3, 0}, 0, 0, 2);
  s.open(Skill);
  const int parts = int(s.w.piece(s.me()).parts.size()), top = s.music().top();
  s.perform(0, -1, parts);
  CHECK(s.me().playing() && s.w.again(s.me()) && int(s.me().level) == top + 1 && s.me().songAt < -World::kOvation * 20 && !s.me().songChord);     // a moment to breathe
  s.perform(0, -1, parts + 1);
  CHECK(s.me().playing() && int(s.me().level) == top + 2 && s.w.earned(s.me()) > 1.1f);
  s.dealt.clear();
  s.perform();
  CHECK(!s.me().playing() && s.verdicts[Off] == 0 && s.missed == 0);
  NEAR(s.sung, float(parts + 2) / float(parts), 1e-3);                                           // the chord goes on growing
  // It can be ended at once, and whoever played badly gets none.
  Stage stop({3, 0}, 0, 0, 2);
  stop.open(Skill), stop.perform(0, -1, parts), stop.end();
  CHECK(!stop.me().playing());
  NEAR(stop.sung, 1, 1e-3);
  Stage poor({3, 0}, 0, 0, 2);
  poor.open(Skill);
  while (poor.me().playing() && int(poor.me().songPart) < parts) {
    const SongDef::Sheet v = poor.w.sheet(poor.me());
    for (int k : {Skill, Skill2, Skill3}) poor.in.hold[k] = false;
    for (size_t i = 0; i < v.notes.size(); ++i) if (i % 4 != 1 && v.notes[i].at == poor.me().songAt + 1) poor.in.hold[v.notes[i].key == 0 ? Skill : v.notes[i].key == 1 ? Skill2 : Skill3] = true;
    poor.go();
  }
  CHECK(!poor.me().playing() && poor.sung > .6f && poor.sung < .8f);
}
TEST(music, each_good_part_makes_the_song_faster_and_stronger) {
  Stage s({3, 0}, 0);
  s.open(Skill);
  const std::vector<int> beats = s.music().speeds[1].beats;
  float before = 0;
  const int parts = int(s.w.piece(s.me()).parts.size());
  CHECK(parts == 8 && float(beats[size_t(s.music().top())]) < float(beats[0]) * .78f);              // and that can be heard
  for (int part = 0; part < parts; ++part) {
    while (s.me().songAt < 0) s.go();
    CHECK(int(s.me().songPart) == part && int(s.me().level) == part && s.w.beat(s.me()) == beats[size_t(part)] && s.me().pulse == 0);
    NEAR(s.w.flair(s.me()), s.music().power(1, 0) * s.music().levels[size_t(part)], 1e-5);
    CHECK(s.w.flair(s.me()) > before);
    before = s.w.flair(s.me());
    s.perform(0, -1, part + 1);
  }
  CHECK(!s.me().playing());
  // The next song goes on from there, if it begins soon enough.
  s.go(10), s.open(Skill3);
  CHECK(int(s.me().level) == parts / 2 && s.me().songBeat == beats[size_t(parts) / 2]);          // from half of the way
  Stage late;
  late.open(Skill), late.perform(0, -1, 2), late.end();
  CHECK(late.me().level == 1);
  late.go(int(60 * late.music().carry) + 45);
  CHECK(late.me().level == 0 && late.w.beat(late.me()) == beats[0]);
}
TEST(music, a_bad_part_keeps_the_pace_and_a_silent_one_ends_the_song) {
  Stage half;                                                        // every second note
  half.open(Skill);
  while (half.me().songPart == 0) {
    const SongDef::Sheet v = half.w.sheet(half.me());
    for (int k : {Skill, Skill2, Skill3}) half.in.hold[k] = false;
    for (size_t i = 0; i < v.notes.size(); i += 3) if (v.notes[i].at == half.me().songAt + 1) half.in.hold[v.notes[i].key == 0 ? Skill : v.notes[i].key == 1 ? Skill2 : Skill3] = true;
    half.go();
  }
  CHECK(half.me().playing() && half.me().level == 0);
  Stage silent;
  silent.open(Skill3);
  const int notes = int(silent.w.sheet(silent.me()).notes.size());
  while (silent.me().playing()) silent.go();
  CHECK(silent.missed == notes && silent.sung == 0 && silent.wrong == -3 && silent.dealt.empty());         // that is no breakdown, only the end
}
TEST(music, a_song_can_be_ended_with_what_it_is_worth) {
  const auto cut = [](int parts) {
    Stage s({3, 0}, 0);
    s.open(Skill), s.perform(0, -1, parts), s.dealt.clear();
    while (s.me().songAt < 0) s.go();
    s.end();
    CHECK(!s.me().playing() && s.wrong == -1);
    NEAR(s.sung, float(parts) / 8, .01);
    const float wait = s.me().cooldown[Skill], full = s.w.def(0).abilities[Skill].cooldown, least = s.music().cut;
    NEAR(wait, full * (least + (1 - least) * float(parts) / 8), .15);
    s.go(40);
    float all = 0;
    for (float d : s.dealt) all += d;
    return all;
  };
  const float one = cut(2), three = cut(6);
  std::printf("  the chord after two parts %.1f, after six %.1f\n", one, three);
  CHECK(one > 0 && three > one * 3);                                  // more of it, and a higher level
  Stage none;
  none.open(Skill), none.end();
  CHECK(!none.me().playing() && none.sung == 0);
  none.end(), none.go(30);                                            // and without a song the key does nothing here
  CHECK(!none.me().playing());
}
TEST(music, the_wait_begins_when_the_song_ends) {
  Stage s;
  s.open(Skill);
  const float full = s.me().cooldown[Skill];
  s.perform(0, -1, 2);
  CHECK(s.me().cooldown[Skill] == full);
}
TEST(music, harder_choices_do_more) {
  const MusicDef m = Stage::cast()[0].music;
  CHECK(m.speeds.size() == 3);
  for (int speed = 0; speed < 3; ++speed) {
    CHECK(m.power(speed, 1) > m.power(speed, 0));
    if (speed > 0) CHECK(m.power(speed, 0) > m.power(speed - 1, 0) && m.speeds[size_t(speed)].beats[0] < m.speeds[size_t(speed) - 1].beats[0]);
    for (size_t l = 1; l < m.levels.size(); ++l) CHECK(m.speeds[size_t(speed)].beats[l] < m.speeds[size_t(speed)].beats[l - 1] && m.levels[l] > m.levels[l - 1]);
  }
  CHECK(m.hands[0].near > m.hands[1].near && m.hands[0].sharp > m.hands[1].sharp);
}
TEST(music, a_choice_waits_for_the_beat_and_the_end_of_the_song) {
  Stage s;
  s.to(5), s.in.tune = uint8_t(1 + 2 * MusicDef::kHands + 1), s.go();
  CHECK(s.me().speed == 2 && s.me().touch == 1 && s.w.beat(s.me()) == s.music().speeds[1].beats[0]);
  for (int i = 0; i < 60; ++i) { const int beat = s.w.beat(s.me()), pulse = s.me().pulse; s.go(); if (s.w.beat(s.me()) != beat) CHECK(pulse + 1 == beat || (pulse + 1) % beat == 0); }
  CHECK(s.w.beat(s.me()) == s.music().speeds[2].beats[0]);
  s.in.tune = 0, s.open(Skill), s.in.tune = 1, s.go(200);
  CHECK(s.me().speed == 2 && s.me().touch == 1);
  while (s.me().playing()) s.go();
  s.go(2);
  CHECK(s.me().speed == 0 && s.me().touch == 0);
  s.in.tune = 200, s.go(3);                                           // nonsense from another PC
  CHECK(s.me().speed == 0 && s.me().touch == 0);
}
TEST(music, close_notes_do_less_and_wrong_ones_stick) {
  Stage close({3, 0}, 0), exact({3, 0}, 0);
  close.open(Skill), exact.open(Skill), close.perform(-7), exact.perform(0);
  NEAR(close.sung, World::kNearly, 1e-4);
  CHECK(close.verdicts[Sharp] == 0 && !exact.dealt.empty());
  if (!close.dealt.empty()) NEAR(close.dealt[0], exact.dealt[0] * World::kNearly, .01);

  Stage s;
  s.open(Skill);                                                     // begins with the first key: the third one is a wrong note
  while (s.me().songAt != -1) s.go();
  s.in.hold[Skill2] = true, s.go(), s.in.hold[Skill2] = false;
  CHECK(s.verdicts[Off] == 1 && s.me().jammed[1] == s.music().jam && s.me().run == 0);
  s.go(2), s.in.hold[Skill2] = true, s.go(), s.in.hold[Skill2] = false;
  CHECK(s.verdicts[Off] == 1);                                       // it sticks, and says nothing more
}
TEST(music, a_mistake_costs_one_stage) {
  Stage s;
  CHECK(s.music().stages.size() == 3);
  const std::vector<MusicDef::Stage> st = s.music().stages;
  while (s.me().run < st[1].run + 2) s.tapAt(Attack, 0), s.go();
  NEAR(s.dealt.back(), s.w.def(0).abilities[Attack].sharp[0].damage * s.music().power(1, 0) * (1 + st[1].boost), .01);                 // and a run makes everything stronger
  s.tapAt(Attack, 14);
  CHECK(s.me().run == 0 || s.me().run == st[0].run || s.me().run == st[1].run + 2);       // judged once the blow begins
  s.go(20);
  CHECK(s.me().run == st[0].run);
  s.go(int(60 * (s.music().calm + 3)));
  CHECK(s.me().run == 0);                                            // silence ends it
}
TEST(music, a_note_that_goes_by_is_missed_once) {
  Stage s;
  s.open(Skill), s.perform(0, 2);
  CHECK(s.missed == 8 && s.wrong == 8 && s.sung < 1 && s.sung > .8f);
}
TEST(music, long_notes_sound_as_long_as_they_are_held) {
  const auto hits = [](int hold) {
    Stage s({1.5f, 0}, 3, 3);
    s.open(Skill2);
    CHECK(s.w.piece(s.me()).id == "low_water" && s.w.sheet(s.me()).notes[0].held > 38);
    while (s.me().songAt != -1) s.go();
    s.in.hold[Skill2] = true, s.go(hold), s.in.hold[Skill2] = false, s.go(44 - hold);
    return s.dealt.size();
  };
  CHECK(hits(1) == 1 && hits(20) == 2 && hits(37) == 3);
}
TEST(music, the_keys_play_the_song_and_open_no_other) {
  Stage s;
  s.open(Skill);
  s.perform(0);
  CHECK(s.verdicts[Off] == 0 && s.me().songSlot == -1 && s.me().hush > 0);
  s.in.hold[Skill3] = true, s.go(), s.in.hold[Skill3] = false, s.go(30);      // one press too many at the end
  CHECK(!s.me().playing() && s.me().cooldown[Skill3] <= 0);
}
TEST(music, everything_else_works_during_a_song) {
  Stage s({4, 0});
  s.open(Skill3);
  while (s.me().songAt < 0) s.go();
  s.go(5), s.verdicts.clear(), s.dealt.clear();
  s.tapAt(Attack, 0), s.go(12);
  CHECK(s.verdicts[Sharp] == 1 && s.dealt.size() == 1 && s.me().playing());                       // a blow right on the beat of the song
  s.tapAt(Dash, 0), s.go(5);
  CHECK(s.me().playing() && s.me().cooldown[Dash] > 0);
  s.sung = -1;
  s.in.hold[Ult] = true, s.go(), s.in.hold[Ult] = false;
  for (int i = 0; i < 90 && s.me().songSlot != Ult; ++i) s.go();
  CHECK(s.me().songSlot == Ult && s.sung >= 0);                      // the great organ ends the smaller song with its chord
}
TEST(music, a_stun_silences_the_keys_but_not_the_song) {
  Stage s;
  s.open(Skill);
  Fighter& f = const_cast<Fighter&>(s.me());
  while (s.me().songAt != -1) s.go();
  Status stun;
  while (!s.w.lasting(stun.kind).stun) ++stun.kind;
  stun.stacks = 1, stun.left = stun.lasts = .5f;
  f.lasting.push_back(stun);
  s.go(), s.in.hold[Skill] = true, s.go(), s.in.hold[Skill] = false;
  CHECK(s.me().stunned > .3f && s.verdicts.empty() && s.me().playing());
  s.end();
  CHECK(s.me().playing());                                           // nor can it be ended now
  s.go(34);
  CHECK(s.missed == 1 && s.me().playing());
}
TEST(music, a_saved_song_goes_on_the_same) {
  std::vector<CharacterDef> defs = Stage::cast();
  World a(flat(), {defs[0]}, 5);
  a.addFighter(0, 0, Brain::Bot, {-3, 0}), a.addFighter(0, 1, Brain::Bot, {3, 0});
  a.setLevel(1, BotLevel::Brutal);
  int sung = 0;
  for (int i = 0; i < 60 * 90; ++i) {
    if (i % 197 == 0) {
      World b(flat(), {defs[0]}, 9);
      b.addFighter(0, 0, Brain::Bot, {-3, 0}), b.addFighter(0, 1, Brain::Bot, {3, 0});
      CHECK(b.load(a.save()) && a.checksum() == b.checksum());
      World c(a);
      for (int k = 0; k < 90; ++k) b.step({}), c.step({});
      CHECK(b.checksum() == c.checksum());
    }
    a.step({}), sung += count(a, EventKind::Sung);
  }
  CHECK(sung > 1);
}
TEST(music, better_bots_play_better) {
  float last = 0;
  for (int level = 0; level < 4; ++level) {
    World w(flat(), Stage::cast(), 3);
    w.addFighter(0, 0, Brain::Bot, {-2, 0}), w.addFighter(1, 1, Brain::Dummy, {2, 0});
    w.setLevel(0, BotLevel(level));
    float good = 0, all = 0;
    int most = 0;
    for (int i = 0; i < 60 * 90; ++i) {
      w.step({});
      most = std::max(most, int(w.fighters()[0].level));
      for (const Event& e : w.events()) if (e.kind == EventKind::Noted || e.kind == EventKind::Missed) ++all, good += e.kind == EventKind::Noted && int(e.amount) == Sharp;
    }
    std::printf("  %d: %.0f of %.0f right on the beat, up to level %d\n", level, good, all, most);
    CHECK(all > 60 && good / all > last + .01f && most >= 7);
    last = good / all;
  }
  CHECK(last > .93f);
}
TEST(music, bad_songs_are_refused) {
  const std::string text = slurp(VOR_ASSETS "/characters/pell.json"), song = slurp(VOR_ASSETS "/songs/march/drowned.json");
  namespace fs = std::filesystem;
  const fs::path place = fs::path(VOR_TEST_TMP) / "music";
  fs::remove_all(place), fs::create_directories(place / "characters");
  for (const char* folder : {"march", "water", "bones", "organ"}) {
    fs::create_directories(place / "songs" / folder);
    for (const auto& f : fs::directory_iterator(fs::path(VOR_ASSETS) / "songs" / folder)) if (std::string(folder) != "march") { fs::copy_file(f.path(), place / "songs" / folder / f.path().filename()); break; }
  }
  const auto reads = [&](const std::string& character, const std::string& piece, std::string& err) {
    std::ofstream(place / "characters/pell.json") << character;
    std::ofstream(place / "songs/march/one.json") << piece;
    CharacterDef c;
    return loadCharacter((place / "characters/pell.json").generic_string(), c, err);
  };
  std::string err;
  CHECK(reads(text, song, err));
  const auto swap = [&](bool character, const std::string& from, const std::string& to, const char* word) {
    std::string bad = character ? text : song;
    const size_t at = bad.find(from);
    CHECK(at != std::string::npos);
    if (at == std::string::npos) return;
    bad.replace(at, from.size(), to);
    const bool ok = character ? reads(bad, song, err) : reads(text, bad, err);
    if (ok || err.find(word) == std::string::npos) ++failures, std::printf("  \"%s\" gave: %s\n", to.c_str(), ok ? "no error" : err.c_str());
  };
  const auto note = [&](const std::string& from, const std::string& to, const char* word) { swap(false, from, to, word); };
  note("\"hard\": \"d4 f4,a4", "\"hard\": \"d4 h4,a4", "beat 2");
  note("\"hard\": \"d4 f4,a4", "\"hard\": \"d4 f9,a4", "octave");
  note("\"hard\": \"d4 f4,a4", "\"hard\": \"d4 d4 f4,a4", "beats");
  note("\"hard\": \"d4 f4,a4", "\"hard\": \"1d4,1f4,1d4 f4,a4", "too soon");
  note("\"easy\": \"d4 f4", "\"easy\": \"d4+f4 f4", "easy version");
  note("\"easy\": \"d4 f4", "\"easy\": \"~ f4", "nothing to hold");
  note("e4 a4\"", "e4 a4,-,-,a4\"", "before the verse does");
  note("\"chords\": \"Dm", "\"chords\": \"Hm", "Hm");
  note("\"chords\": \"Dm", "\"chords\": \"Dx", "Dx");
  note("\"chords\": \"Dm", "\"chords\": \".", "begin with a chord");
  note("\"parts\": \"A B", "\"parts\": \"A X", "verse X");
  note("\"by\"", "\"bye\"", "bye");
  swap(true, "\"beats\": [40, 38,", "\"beats\": [40,", "levels");
  swap(true, "\"music\": {", "\"musik\": {", "musik");
  swap(true, "\"near\": 8", "\"near\": 14", "near");
  swap(true, "\"../songs/march\"", "\"../songs/nowhere\"", "folder");
}

// ---- Phase: portals, gathering, changing places, and a weapon that no wall stops
std::vector<CharacterDef> phased(const char* other = nullptr) {
  std::vector<CharacterDef> c;
  std::string err;
  for (const char* id : {"phase", other}) if (id) { c.emplace_back(); CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/") + id + ".json", c.back(), err)); }
  if (!err.empty()) std::printf("  %s\n", err.c_str());
  for (int s = 0; s < SlotCount; ++s) c[0].abilities[s].warmup = 0;
  CHECK(link(c, err));
  return c;
}
int standing(const World& w, const char* id) { int n = 0; for (const Thing& t : w.things()) n += !t.gone && w.kind(t).id == id; return n; }
void open(Rig& r, vec2 at) { r.in.aim = at; r.in.hold[Skill2] = true, r.step(2), r.in.hold[Skill2] = false, r.step(60); }
ArenaDef walled() { ArenaDef a = flat(); a.walls.push_back({{0, 0}, {.5f, 4}, 0}); return a; }

TEST(warp, the_weapon_goes_through_walls_and_leaves_a_cloud) {
  Rig r(walled(), phased(), 0, {-4, 0}, Brain::Dummy, {4, 0});
  const float before = r.foe().health;
  r.in.aim = {8, 0};
  r.tap(Attack), r.step(50);
  CHECK(r.hits >= 1 && r.foe().health < before);
  CHECK(standing(r.w, "cloud") == 1);
  for (const Thing& t : r.w.things()) CHECK(glm::distance(t.pos, vec2(5, 0)) < .35f);        // at the end of its range, wall or not
  const float after = r.foe().health;
  r.step(120);
  CHECK(r.foe().health < after - 10);                    // the cloud goes on hurting
  r.step(300 + 600);
  CHECK(standing(r.w, "cloud") == 0);
}
TEST(warp, clouds_hang_at_the_edge_and_only_so_many) {
  Rig r(flat(), phased(), 0, {-12, 0}, Brain::Dummy, {8, 8});
  r.in.aim = {-20, 0};
  r.tap(Attack), r.step(40);
  CHECK(standing(r.w, "cloud") == 1);
  for (const Thing& t : r.w.things()) CHECK(std::abs(t.pos.x) <= 14);
  r.in.hold[Attack] = true;
  int most = 0, replaced = 0;
  std::vector<std::pair<uint32_t, float>> before;         // the clouds of the step before, and their age
  for (int i = 0; i < 1500; ++i) {
    r.step();
    std::vector<std::pair<uint32_t, float>> now;
    for (const Thing& t : r.w.things()) if (!t.gone) now.push_back({uint32_t(t.id), t.age});
    most = std::max(most, int(now.size()));
    const auto stands = [&](uint32_t id) { return std::any_of(now.begin(), now.end(), [&](const auto& c) { return c.first == id; }); };
    for (const auto& [id, age] : before) {
      if (stands(id) || age > 11.9f) continue;            // still there, or its time was up
      ++replaced;
      CHECK(before.size() == 10);                         // only the eleventh drives one away, and that is the oldest
      for (const auto& c : before) CHECK(c.second <= age);
    }
    before = now;
  }
  CHECK(most == 10 && replaced > 5);
  r.in.hold[Attack] = false, r.step(60);
  const int left = standing(r.w, "cloud");
  r.step(9 * 60); CHECK(left == 10 && standing(r.w, "cloud") > 0);
  r.step(4 * 60); CHECK(standing(r.w, "cloud") == 0);
}
TEST(warp, displacement_gathers_everybody) {
  std::vector<CharacterDef> c = phased("hero");
  World w(flat(), c, 5);
  w.addFighter(0, 0, Brain::Human, {-5, 0});
  w.addFighter(1, 1, Brain::Dummy, {2, 2});
  w.addFighter(1, 0, Brain::Dummy, {2, -2.2f});
  w.addFighter(1, 1, Brain::Dummy, {9, 0});              // too far away
  std::vector<Input> in(4);
  while (w.phase() == Phase::Countdown) w.step(in.data(), 4);
  in[0].aim = {2, 0}, in[0].hold[Skill] = true;
  int moved = 0, gathered = 0;
  const float foe = w.fighters()[1].health, friendly = w.fighters()[2].health;
  for (int i = 0; i < 90; ++i) {
    w.step(in.data(), 4), in[0].hold[Skill] = false;
    moved += count(w, EventKind::Moved), gathered += count(w, EventKind::Gathered);
    if (moved == 2) break;                               // dummies walk home again
  }
  CHECK(moved == 2 && gathered == 1);
  for (int i : {1, 2}) CHECK(glm::distance(w.fighters()[size_t(i)].pos, vec2(2, 0)) < 1.1f);
  CHECK(glm::distance(w.fighters()[1].pos, w.fighters()[2].pos) > .7f);
  NEAR(w.fighters()[3].pos.x, 9, .01);
  for (int i = 0; i < 5; ++i) w.step(in.data(), 4);
  CHECK(w.fighters()[1].health < foe && w.fighters()[2].health == friendly);
}
TEST(warp, displacement_moves_its_own_clouds) {
  Rig r(flat(), phased(), 0, {-6, 0}, Brain::Dummy, {12, 8});
  r.in.aim = {8, 0};
  r.tap(Attack), r.step(45);
  r.in.aim = {3, 2.4f};
  r.tap(Skill), r.step(60);
  CHECK(standing(r.w, "cloud") == 1);
  for (const Thing& t : r.w.things()) CHECK(glm::distance(t.pos, vec2(3, 2.4f)) < .4f);
}
TEST(warp, portals_carry_people_and_shots) {
  Rig r(walled(), phased(), 0, {-6, 0}, Brain::Dummy, {9, 0});
  open(r, {-3, 0});
  CHECK(standing(r.w, "portal") == 1);
  CHECK(r.w.mate(r.w.things()[0]) == nullptr);
  const_cast<Fighter&>(r.me()).pos = {2, 7};              // the other one behind the wall
  r.step(500);
  open(r, {4, 3});
  CHECK(standing(r.w, "portal") == 2);
  CHECK(r.w.mate(r.w.things()[0]) == &r.w.things()[1]);
  const_cast<Fighter&>(r.me()).pos = {-3, -4};
  r.in.move = {0, 1};
  int moved = 0;
  vec2 from{0}, to{0};
  for (int i = 0; i < 40; ++i) { r.step(); for (const Event& e : r.w.events()) if (e.kind == EventKind::Moved) ++moved, from = e.pos, to = r.me().pos; }
  CHECK(moved == 1);                                     // comes out once and isn't sent back
  CHECK(from.y < -1.8f && to.y > 3.4f && std::abs(to.x - 4) < .3f);        // in on one side, out on the other
  CHECK(r.me().pos.x > 3 && r.me().pos.y > to.y);
}
// The whole oval that is seen from above counts, from every side, and nobody is left standing in it.
TEST(warp, a_portal_works_wherever_it_is_touched) {
  const float half = 1.32f, back = half - .5f;       // see middle() in warp.cpp
  for (int way = 0; way < 16; ++way)
    for (const float off : {-.8f, -.4f, 0.f, .4f, .8f}) {
      Rig r(flat(), phased(), 0, {-6, 0}, Brain::Dummy, {13, 13});
      open(r, {-5, 0}), r.step(500);
      const_cast<Fighter&>(r.me()).pos = {4, 0};
      open(r, {7, 3});
      const vec2 a = r.w.things()[0].pos - vec2(0, back), b = r.w.things()[1].pos - vec2(0, back), dir = dirOf(float(way) / 16 * 6.2831853f);
      const_cast<Fighter&>(r.me()).pos = a - dir * 3.f + vec2(dir.y, -dir.x) * off;
      r.in.move = dir;
      int moved = 0;
      float inside = 9;
      for (int i = 0; i < 75; ++i) {
        r.step(), moved += count(r.w, EventKind::Moved);
        for (const vec2 m : {a, b}) inside = std::min(inside, glm::length((r.me().pos - m) / vec2(1.15f, half + .2f)));
      }
      CHECK(moved == 1 && inside >= 1);
      CHECK(glm::dot(r.me().pos - b, dir) > .9f);
      r.in.move = -dir;                              // and straight back again
      moved = 0;
      for (int i = 0; i < 75; ++i) r.step(), moved += count(r.w, EventKind::Moved);
      CHECK(moved == 1 && glm::dot(r.me().pos - a, dir) < -.9f);
    }
}
TEST(warp, portals_close_together_do_not_play_ball) {
  Rig r(flat(), phased(), 0, {-6, 0}, Brain::Dummy, {13, 13});
  open(r, {-3, 0}), r.step(500);
  open(r, {-1.6f, .4f});
  const_cast<Fighter&>(r.me()).pos = {-3, -5};
  r.in.move = {0, 1};
  int moved = 0;
  for (int i = 0; i < 180; ++i) r.step(), moved += count(r.w, EventKind::Moved);
  CHECK(moved == 1 && r.me().pos.y > 2);
}
TEST(warp, nobody_comes_out_behind_the_wall) {
  Rig r(walled(), phased(), 0, {-9, 4}, Brain::Dummy, {13, 13});
  open(r, {-9, 0}), r.step(500);
  const_cast<Fighter&>(r.me()).pos = {-4, 0};
  open(r, {-1.2f, 0});                                  // right at the wall
  const_cast<Fighter&>(r.me()).pos = {-13, -.8f};
  r.in.move = {1, 0};
  int moved = 0;
  for (int i = 0; i < 100; ++i) r.step(), moved += count(r.w, EventKind::Moved);
  CHECK(moved >= 1 && r.me().pos.x < -.5f && r.me().pos.x > -8);
}
TEST(warp, the_orb_hits_twice_as_hard_after_a_portal) {
  float lost[2]{};
  for (const bool through : {false, true}) {
    std::vector<CharacterDef> c = phased("hero");
    c[1].resist[0] = c[1].resist[1] = 0;
    Rig r(flat(), c, 1, {-8, 0}, Brain::Dummy, {8, 0});
    if (through) {
      open(r, {-5, 0});
      r.step(500);
      const_cast<Fighter&>(r.me()).pos = {0, 0};
      open(r, {4, 0});
      const_cast<Fighter&>(r.me()).pos = {-8, 0};
    } else const_cast<Fighter&>(r.me()).pos = {0, 0};
    r.in.aim = {8, 0};
    const float before = r.foe().health;
    int passed = 0;
    r.tap(Ult);
    for (int i = 0; i < 400 && r.foe().health == before; ++i) r.step(), passed += count(r.w, EventKind::Passed);
    lost[through] = before - r.foe().health;
    CHECK(passed == int(through));
  }
  CHECK(lost[0] > 20);
  NEAR(lost[1], lost[0] * 2, .5);
}
TEST(warp, the_pistol_changes_places_once) {
  Rig r(flat(), phased("hero"), 1, {-6, 1}, Brain::Dummy, {5, -2});
  r.in.aim = r.foe().pos;
  r.tap(Skill3), r.step(30);
  CHECK(r.me().swapped && r.me().shots == 1);
  const vec2 me = r.me().pos, foe = r.foe().pos;
  r.tap(Attack);
  for (int i = 0; i < 60 && !count(r.w, EventKind::Moved); ++i) r.step();
  NEAR(glm::distance(r.me().pos, foe), 0, .1); NEAR(glm::distance(r.foe().pos, me), 0, .1);
  r.step(60);
  CHECK(!r.me().swapped);
  CHECK(r.w.wait(r.me(), Skill3) > 5);
}
TEST(warp, one_click_fires_only_the_pistol) {
  Rig r(flat(), phased(), 0, {-6, 1}, Brain::Dummy, {5, -2});
  r.in.aim = {-6, 9};
  r.tap(Skill3), r.step(30);
  r.in.hold[Attack] = true, r.step(4), r.in.hold[Attack] = false;
  int canisters = 0, bolts = 0;
  for (int i = 0; i < 90; ++i) { r.step(); for (const Event& e : r.w.events()) if (e.kind == EventKind::EffectFired) canisters += e.fx == "canister", bolts += e.fx == "switch_bolt"; }
  CHECK(!r.me().swapped && canisters == 0 && bolts <= 1);
  r.tap(Attack), r.step(20);
  CHECK(r.me().shells < r.w.ammo(r.me(), 0));            // the next click is the launcher's again
}
TEST(warp, the_pistol_works_on_friends_without_harm) {
  std::vector<CharacterDef> c = phased("hero");
  World w(flat(), c, 5);
  w.addFighter(0, 0, Brain::Human, {-5, 0});
  w.addFighter(1, 1, Brain::Dummy, {9, 9});
  w.addFighter(1, 0, Brain::Dummy, {3, 0});
  std::vector<Input> in(3);
  in[0].aim = {3, 0};
  while (w.phase() == Phase::Countdown) w.step(in.data(), 3);
  const float health = w.fighters()[2].health;
  for (int slot : {int(Skill3), int(Attack)}) { in[0].hold[slot] = true, w.step(in.data(), 3), in[0].hold[slot] = false; for (int i = 0; i < 45 && !count(w, EventKind::Moved); ++i) w.step(in.data(), 3); }
  NEAR(w.fighters()[0].pos.x, 3, .1); NEAR(w.fighters()[2].pos.x, -5, .1);
  CHECK(w.fighters()[2].health == health);
}
TEST(warp, the_ultimate_goes_on_while_the_pistol_is_out) {
  Rig r(flat(), phased(), 0, {-6, 0}, Brain::Dummy, {8, 8});
  r.in.aim = {0, -8};
  r.tap(Skill3), r.step(30);
  CHECK(r.me().swapped);
  int orbs = 0;
  r.in.hold[Ult] = true;
  for (int i = 0; i < 90; ++i) { r.step(); r.in.hold[Ult] = false; for (const Projectile& p : r.w.projectiles()) orbs = std::max(orbs, int(p.effect.warped > 0)); }
  CHECK(orbs == 1 && r.me().swapped);
}
TEST(warp, portals_are_part_of_a_saved_world) {
  Rig a(walled(), phased(), 0, {-6, 0}, Brain::Bot, {6, 3}), b(walled(), phased(), 0, {-6, 0}, Brain::Bot, {6, 3});
  open(a, {-3, 0}), a.step(300), open(a, {-6, 5});
  a.in.aim = {-3, 0}, a.in.move = {1, 0}, a.tap(Ult);
  for (int part = 0; part < 12; ++part) {
    a.step(23);
    CHECK(b.w.load(a.w.save()));
    b.in = a.in;
    CHECK(a.w.checksum() == b.w.checksum());
    a.step(40), b.step(40);
    CHECK(a.w.checksum() == b.w.checksum());
  }
}
TEST(warp, bad_files_of_phase) {
  const std::string good = slurp(VOR_ASSETS "/characters/phase.json");
  const auto swap = [&](const std::string& from, const std::string& to, const char* mention) {
    std::string s = good;
    const size_t at = s.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) rejects(true, s.replace(at, from.size(), to), mention);
  };
  swap("\"limit\": 2", "\"limit\": 3", "portal");
  swap("\"gather\": 3.2", "\"gather\": -1", "gather");
  swap("\"trade\": true", "\"trade\": true, \"pierce\": true", "trade");
  swap("\"kind\": \"dash\", \"at\": 0,", "\"kind\": \"dash\", \"at\": 0, \"warped\": 1,", "warped");
  swap("\"shots\": 1", "\"shots\": 0", "swap");
}

// ---- whole fights
std::vector<CharacterDef> shipped() {
  std::vector<CharacterDef> c;
  std::string err;
  for (const char* n : {"hero", "rival", "strafe", "grudge", "tack", "hask", "orsin", "hush", "ashmoth", "bellwarden", "briar_stag", "cairn_tortoise", "cathedral_stag",
                        "ossuary_regent", "solenne", "vhal", "inkhound", "candle_shepherd", "tollgate_ox", "maud", "ismene", "halden", "pinwasp", "vorago", "pell", "phase", "fulmar", "vesna", "vesna_fly", "paradox", "aldane", "vane"}) {
    c.emplace_back();
    CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/") + n + ".json", c.back(), err));
  }
  CHECK(link(c, err));
  return c;
}
ArenaDef pit() { ArenaDef a; std::string err; CHECK(loadArena(VOR_TEST_DATA "/pit.json", a, err)); return a; }
uint64_t digest(uint32_t seed, int steps) {
  World w(pit(), shipped(), seed);
  w.addFighter(0, 0, Brain::Human, w.arena().spawns[0]);
  w.addFighter(1, 1, Brain::Bot, w.arena().spawns[1]);
  uint64_t h = 1469598103934665603ull;
  const auto mix = [&](const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull; };
  for (int i = 0; i < steps; ++i) {
    Input in;
    in.move = dirOf(float(i / 40));
    in.aim = w.fighters()[1].pos;
    in.hold[Attack] = i % 90 < 50, in.hold[Skill] = i % 200 == 0, in.hold[Dash] = i % 310 == 0;
    w.step(in);
    for (const Fighter& f : w.fighters()) mix(&f.pos, sizeof f.pos), mix(&f.health, sizeof f.health), mix(&f.facing, sizeof f.facing);
    const size_t n = w.events().size();
    mix(&n, sizeof n);
  }
  return h;
}
TEST(determinism, same_seed_same_fight) {
  CHECK(digest(3, 6000) == digest(3, 6000));
  CHECK(digest(3, 6000) != digest(4, 6000));
}
struct Tally { int wins[2]{}, draws = 0, unfinished = 0, stuck = 0; double time = 0, shortest = 1e9, longest = 0; int casts[2][SlotCount]{}, hits[2][SlotCount]{}; int bestHop = 0, rages = 0, executions = 0, called = 0, changed = 0, struck = 0, squeezed = 0, dazzled = 0, wounds = 0; double bright = 0; std::set<std::string> used; int crumbled = 0; };
Tally tournament(const ArenaDef& arena, int defA, int defB, int seeds, BotLevel levelA = BotLevel::Normal, BotLevel levelB = BotLevel::Normal) {
  Tally t;
  const auto defs = shipped();
  for (int s = 0; s < seeds; ++s) {
    World w(arena, defs, uint32_t(s + 1));
    const bool swap = s & 1;  // swap the sides, so that the arena favours nobody
    w.addFighter(defA, 0, Brain::Bot, arena.spawns[swap ? 1 : 0]);
    w.addFighter(defB, 1, Brain::Bot, arena.spawns[swap ? 0 : 1]);
    w.setLevel(0, levelA), w.setLevel(1, levelB);
    int steps = 0;
    vec2 rest[2]{};
    int still[2]{}, brightest = 0;
    ArenaDef left;
    left.half = w.arena().half;
    size_t broken = 0;
    for (; steps < 60 * 120 && w.phase() != Phase::RoundOver; ++steps) {
      w.step({});
      for (const Event& e : w.events()) {
        if (e.kind == EventKind::Summoned) ++t.called;
        if (e.kind == EventKind::Became) ++t.changed;
        if (e.kind == EventKind::Afflicted && e.fx == "bleed") t.wounds = std::max(t.wounds, int(e.amount));
        if (e.kind == EventKind::Afflicted && e.fx == "lit") t.dazzled += int(e.amount) >= w.lasting(Lit).most, brightest = std::max(brightest, int(e.amount));
        if (e.kind == EventKind::Struck) ++t.struck;
        if (e.kind == EventKind::CastStart) t.used.insert(w.def(e.def).ability(e.slot, e.pick).id);
        if (e.kind == EventKind::CastStart && e.fighter < 2) ++t.casts[e.fighter][e.slot];
        if (e.kind == EventKind::Hit && e.fighter < 2 && e.slot >= 0) ++t.hits[e.fighter][e.slot];
        if (e.kind == EventKind::RageFull) t.rages += e.fighter == 0;
        if (e.kind == EventKind::Executed) t.executions += e.fighter == 0;
        if (e.kind == EventKind::DashStart) t.bestHop = std::max(t.bestHop, int(e.amount));
      }
      broken = w.damage().size();
      if (broken) left.walls = w.standing();      // without what has been broken by now
      const ArenaDef& arena = broken ? left : w.arena();
      const Ground ground{arena, &w.built()};
      for (const Event& e : w.events()) t.crumbled += e.kind == EventKind::Crumbled;
      for (const Fighter& f : w.fighters()) {
        const CharacterDef& d = w.def(f.def);
        const float r = (d.width()) - .01f;
        const bool stands = f.act != Act::Dead && f.bay != Bay::Then && !d.summon.flies && !f.up();
        const bool sane = std::isfinite(f.pos.x + f.pos.y + f.vel.x + f.vel.y + f.facing + f.health + f.knock.x + f.knock.y);
        const bool pulled = d.wings || (f.dashing && f.castSlot == Dash && w.casting(f).effects.front().web);     // over low walls, never through a tall one
        if (!sane || (stands && overlaps(arena, f.pos, r, !pulled))) { CHECK(!"a fighter left the arena, entered a wall or became NaN"); return t; }
        if (stands && !pulled && overlaps(ground, f.pos, r * .5f, true)) ++t.squeezed;
        if (f.id > 1) continue;
        const size_t i = size_t(f.id);
        if (w.phase() == Phase::Fighting) still[i] = f.stunned <= 0 && !f.aloft() && glm::distance(f.pos, rest[i]) < .3f ? still[i] + 1 : 0;     // whoever is stunned or comes down from a rift on the same place has a reason
        if (still[i] == 0) rest[i] = f.pos;
        if (still[i] == 240) ++t.stuck;
      }
      for (const Projectile& p : w.projectiles())            // whoever flies may shoot from above a wall, and shots that are aimed upwards go over one
        if (const Fighter& by = w.fighters()[size_t(p.owner)]; !std::isfinite(p.pos.x + p.pos.y) || (!p.home && p.bore != 2 && (p.level || p.height < .9f) && !w.def(by.def).summon.flies && !by.up() && overlaps(arena, p.pos, p.radius - .01f, false))) { CHECK(!"a projectile is in a wall"); return t; }
    }
    if (w.phase() != Phase::RoundOver) { ++t.unfinished; continue; }
    const double secs = steps / 60. - World::kCountdown;
    t.time += secs, t.shortest = std::min(t.shortest, secs), t.longest = std::max(t.longest, secs);
    t.bright += double(brightest) / seeds;
    if (w.score(0)) ++t.wins[0]; else if (w.score(1)) ++t.wins[1]; else ++t.draws;
  }
  return t;
}
void report(const char* name, const Tally& t, int seeds) {
  std::printf("  %-24s first %d, second %d, draws %d, unfinished %d, stuck %d; length %.1f s (%.1f to %.1f)\n", name, t.wins[0], t.wins[1], t.draws,
              t.unfinished, t.stuck, t.time / std::max(1, seeds - t.unfinished), t.shortest, t.longest);
  for (int i = 0; i < 2; ++i) {
    std::printf("      %s: casts", i ? "second" : "first ");
    for (int n : t.casts[i]) std::printf(" %d", n);
    std::printf(", hits");
    for (int n : t.hits[i]) std::printf(" %d", n);
    std::printf("\n");
  }
}
TEST(bots, hero_against_rival) {
  const int kSeeds = seedCount;
  std::vector<std::pair<const char*, ArenaDef>> arenas{{"pit", pit()}, {"flat", flat()}};
  ArenaDef ruins;
  std::string err;
  if (loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) arenas.push_back({"ruins", ruins});
  for (const auto& [name, arena] : arenas) {
    const Tally t = tournament(arena, 0, 1, kSeeds);
    report(name, t, kSeeds);
    CHECK(t.unfinished == 0 && t.stuck == 0);
    const double off = name == std::string("flat") ? .3 : .15;       // without a single wall Holgrun has nothing to charge anybody into
    CHECK(std::abs(double(t.wins[0]) / kSeeds - .5) < off);
    CHECK(t.time / kSeeds > 10 && t.time / kSeeds < 28);
  }
}
// ---- Strafe: throws, weapon swap and chained leaps, on the frozen kit in tests/data
CharacterDef shooter() {
  CharacterDef c;
  std::string err;
  if (!loadCharacter(VOR_TEST_DATA "/shooter.json", c, err)) { ++failures; std::printf("  %s\n", err.c_str()); }
  return c;
}
TEST(kit, throws_land_and_go_off) {
  Rig r(flat(), shooter(), {-4, 0}, Brain::Dummy, {2, 0});
  const float full = r.foe().health;
  r.tap(Skill);
  while (r.w.lobs().empty()) r.step();
  NEAR(r.w.lobs()[0].to.x, 2, .01);
  int landed = 0, boom = 0, airborne = 0;
  while (!r.w.lobs().empty()) { r.step(); ++airborne; landed += count(r.w, EventKind::Landed), boom += count(r.w, EventKind::Detonated); }
  CHECK(landed == 1 && boom == 1 && r.hits == 1);
  NEAR(airborne / 60., 6 / 12. + .5, .05);
  NEAR(full - r.foe().health, 20, .01);

  ArenaDef walled = flat();
  Wall w; w.center = {-1, 0}; w.half = {.3f, 2};
  walled.walls.push_back(w);
  Rig b(walled, shooter(), {-4, 0}, Brain::Dummy, {1.5f, 0});
  b.tap(Skill);
  while (b.w.lobs().empty()) b.step();
  CHECK(b.w.lobs()[0].to.x < -1.3f);          // a tall wall stops it
  b.step(120);
  CHECK(b.hits == 0);
  walled.walls[0].low = true, walled.walls[0].height = .8f;
  Rig over(walled, shooter(), {-4, 0}, Brain::Dummy, {1.5f, 0});
  over.tap(Skill);
  over.step(120);
  CHECK(over.hits == 1);                      // and flies over a low one
}
TEST(kit, flash_blinds_those_who_look) {
  const auto blindness = [](float x) {
    Rig r(flat(), shooter(), {-4, 0}, Brain::Dummy, {2, 0});   // the dummy looks at the thrower
    r.in.aim = {x, 0};
    r.tap(Skill2);
    for (int i = 0; i < 120 && r.foe().blinded <= 0; ++i) r.step();
    const float seconds = r.foe().blinded;
    CHECK(seconds > .3f && !r.w.canSee(r.foe(), r.me()) && r.w.canSee(r.me(), r.foe()));
    CHECK(r.me().blinded == 0);
    r.step(int(seconds * 60) + 2);
    CHECK(r.foe().blinded == 0 && r.w.canSee(r.foe(), r.me()));
    return seconds;
  };
  const float before = blindness(0), behind = blindness(4);
  CHECK(before > 1.4f && before > behind * 2);
}
TEST(kit, fire_burns_until_it_dies_and_leaps_clear_it) {
  Rig r(flat(), shooter(), {-4, 0}, Brain::Dummy, {1, 0});
  const float full = r.foe().health;
  r.tap(Skill3);
  while (r.w.zones().empty()) r.step();
  int alive = 0;
  while (!r.w.zones().empty()) r.step(), ++alive;
  NEAR(alive / 60., 3, .05);
  NEAR(full - r.foe().health, 3 * 10, 2.6);
  CHECK(r.w.fighters()[0].health == r.w.def(0).health);
}
TEST(kit, ultimate_swaps_weapons_for_five_shots) {
  Rig r(flat(), shooter(), {-4, 0}, Brain::Dummy, {4, 0});
  r.tap(Ult);
  r.step(20);
  CHECK(!r.me().swapped);                     // not ready at the start of a round
  r.step(60);
  r.tap(Ult);
  r.step(60);
  CHECK(r.me().swapped && r.me().shots == 5);
  NEAR(r.me().cooldown[Ult], 12 - .4, .05);   // waits for the weapon to be put away
  int shots = 0, back = 0;
  r.in.hold[Attack] = true;
  for (int i = 0; i < 60 * 12; ++i) {
    r.step();
    for (const Event& e : r.w.events()) shots += e.kind == EventKind::EffectFired && e.slot == AltAttack, back += e.kind == EventKind::WeaponSwap && e.amount == 0;
    if (back) break;
  }
  CHECK(shots == 5 && back == 1 && !r.me().swapped && r.me().shots == 0);
  r.step(60);
  CHECK(r.me().cooldown[Ult] < 12 && r.me().castSlot == Attack);
}
TEST(kit, well_timed_leaps_chain_and_speed_up) {
  // Presses space again `early` steps before each landing (negative: after it) and returns the speed of every leap.
  const auto run = [](int early, int leaps) {
    ArenaDef wide = flat();
    wide.half = {90, 10};
    Rig r(wide, shooter(), {-80, 0}, Brain::Dummy, {80, 0});
    std::vector<float> speeds;
    r.in.move = {1, 0};
    r.tap(Dash);
    int sinceLanding = -1;
    for (int i = 0; i < 60 * 8 && int(speeds.size()) < leaps; ++i) {
      for (const Event& e : r.w.events()) if (e.kind == EventKind::DashStart) speeds.push_back(glm::length(r.me().vel)), sinceLanding = -1;
      const int left = int(std::lround(r.me().air * 60));
      if (r.me().air <= 0 && sinceLanding >= -1 && !speeds.empty()) ++sinceLanding;
      const bool now = early >= 0 ? r.me().air > 0 && left == early : r.me().air <= 0 && sinceLanding == -early;
      r.in.hold[Dash] = now;
      r.step();
    }
    return speeds;
  };
  const std::vector<float> good = run(3, 6), late = run(-3, 6), early = run(12, 2), sluggish = run(-9, 2);
  CHECK(good.size() == 6 && late.size() == 6);
  for (size_t i = 1; i < good.size(); ++i) CHECK(i > 4 ? std::abs(good[i] - good[i - 1]) < .01f : good[i] > good[i - 1] * 1.05f);  // up to the limit of 4
  CHECK(early.size() == 1 && sluggish.size() == 1);   // too early or too late ends the chain, and the cooldown runs
  // Holding the key down is no chain either.
  Rig h(flat(), shooter(), {-10, 0}, Brain::Dummy, {10, 0});
  h.in.move = {1, 0}, h.in.hold[Dash] = true;
  int leaps = 0;
  for (int i = 0; i < 60 * 3; ++i) h.step(), leaps += count(h.w, EventKind::DashStart, 0);
  CHECK(leaps == 1);
}
TEST(kit, the_other_weapon_shoots_in_the_middle_of_a_leap) {
  struct Run { int shots = 0, inAir = 0, hops = 0, leaps = 0, late = 0, back = 0; float gap = 100, off = 0, hurt = 0; };
  // Takes the other weapon out, then hops to the right in good time with the attack held down, aiming at somebody below.
  const auto run = [](bool allowed) {
    ArenaDef wide = flat();
    wide.half = {90, 10};
    CharacterDef c = shooter();
    c.abilities[AltAttack].inLeap = allowed;
    for (Effect& e : c.abilities[AltAttack].effects) e.spread = e.moveSpread = 0;
    Rig r(wide, c, {-80, 0}, Brain::Dummy, {-72, 5});
    r.step(90);
    r.tap(Ult);
    r.step(60);
    CHECK(r.me().swapped && r.me().shots == 5);
    Run got;
    r.in.move = {1, 0}, r.in.hold[Attack] = false;
    r.tap(Dash);
    float last = -100, now = 0;
    const float whole = r.foe().health;
    for (int i = 0; i < 60 * 9 && !got.back; ++i) {
      r.in.aim = r.foe().pos, r.in.hold[Attack] = true;
      r.in.hold[Dash] = r.me().air > 0 && std::lround(r.me().air * 60) == 3;
      const bool air = r.me().air > 0;
      const glm::vec2 way = glm::normalize(r.in.aim - r.me().pos);
      r.step(), now += World::kStep;
      for (const Event& e : r.w.events()) {
        if (e.kind == EventKind::DashStart) ++got.leaps, got.hops = std::max(got.hops, int(e.amount));
        if (e.kind == EventKind::WeaponSwap) ++got.back;
        if (e.kind != EventKind::EffectFired || e.slot != AltAttack) continue;
        ++got.shots, got.inAir += air && r.me().castSlot == Dash && r.me().dashing;
        got.gap = std::min(got.gap, now - last), last = now, got.off = std::max(got.off, glm::distance(e.dir, way));
      }
      if (got.shots == 5 && !got.late) got.late = 1, r.in.move = {0, 0};
    }
    got.hurt = whole - r.foe().health;
    return got;
  };
  const Run yes = run(true), no = run(false);
  CHECK(yes.shots == 5 && yes.inAir == 5 && yes.off < .05f && yes.hurt > 0);        // where the pointer is, not where the leap goes
  CHECK(yes.leaps > 10 && yes.hops == 4);                                         // and the chain never broke
  CHECK(yes.gap > shooter().abilities[AltAttack].cooldown - .04f);                // no faster than on the ground
  CHECK(no.inAir == 0);
  // A shot from the ground, then a leap, and the next shot has to wait as usual. A key that is not pressed shoots nothing.
  CharacterDef c = shooter();
  c.abilities[AltAttack].inLeap = true;
  Rig r(flat(), c, {-8, 0}, Brain::Dummy, {8, 0});
  r.step(90), r.tap(Ult), r.step(60), r.tap(Attack), r.step(12);
  CHECK(r.me().shots == 4 && r.me().castSlot == AltAttack);
  r.in.move = {0, 1}, r.tap(Dash), r.step(4);
  CHECK(r.me().castSlot == Dash && r.me().dashing);
  r.tap(Attack), r.step(2);
  CHECK(r.me().shots == 4);
}
TEST(kit, bad_kits) {
  const std::string good = slurp(VOR_TEST_DATA "/shooter.json");
  const auto with = [&](const std::string& a, const std::string& b) {
    std::string s = good;
    const size_t at = s.find(a);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? s : s.replace(at, a.size(), b);
  };
  rejects(true, with("\"shots\": 5", "\"shots\": 0"), "ult");
  rejects(true, with("\"window\": 0.1", "\"window\": 0.5"), "window");
  rejects(true, with("\"swap_back\"", "\"swap_bakc\""), "swap_bakc");
  rejects(true, with("\"swap_back\": {", "\"swap_back\": { \"inLeap\": true,"), "inLeap");
}

TEST(kit, a_burst_ends_where_the_magazine_does) {
  CharacterDef c = brawler();
  AbilityDef& gun = c.abilities[Attack];
  gun = once("gun", effect(EffectKind::Projectile), .5f);
  gun.castTime = .3f, gun.effects = {gun.effects[0], gun.effects[0], gun.effects[0]}, gun.effects[1].at = .1f, gun.effects[2].at = .2f;
  gun.shells = 7, gun.reload = 1, gun.perShot = true;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  r.in.hold[Attack] = true;
  std::vector<int> left;
  int shots = 0;
  while (r.me().reload <= 0) {
    r.step();
    if (count(r.w, EventKind::EffectFired, 0)) ++shots, left.push_back(r.me().shells);
  }
  CHECK(shots == 7 && r.casts == 3 && left == std::vector<int>({6, 5, 4, 3, 2, 1, 0}));       // three, three and one
  r.step(62);
  CHECK(r.me().shells >= 6);
}
TEST(kit, a_weapon_is_loaded_when_the_player_asks) {
  CharacterDef c = brawler();
  AbilityDef& gun = c.abilities[Attack];
  gun = once("gun", effect(EffectKind::Projectile), .5f);
  gun.castTime = .2f, gun.shells = 5, gun.reload = 1;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  r.in.grow = true;
  r.step(3);
  CHECK(r.me().reload == 0);                                // nothing to load
  r.in.grow = false;
  r.step();
  r.in.hold[Attack] = true;
  r.step(2);
  r.in.hold[Attack] = false, r.in.grow = true;              // in the middle of the shot: it comes right after
  int casts = r.casts, waited = 0;
  while (r.me().reload <= 0 && waited < 60) r.step(), ++waited;
  CHECK(waited < 40 && r.me().shells == 4);
  r.step(62);
  CHECK(r.me().shells == 5 && r.me().reload == 0 && r.casts == casts);       // and no ability went off
}
TEST(kit, nobody_reloads_with_another_weapon_in_hand) {
  CharacterDef c = shooter();
  c.abilities[Attack].shells = 6, c.abilities[Attack].reload = 1, c.abilities[Attack].perShot = true;
  Rig r(flat(), c, {0, 0}, Brain::Dummy, {5, 0});
  r.tap(Attack);
  r.step(80);
  CHECK(r.me().shells == 3 && r.me().reload == 0);
  for (int i = 0; i < 60 * 90 && !r.me().swapped; ++i) r.in.hold[Ult] = i % 2, r.step(), r.in.aim = {-5, 0};
  CHECK(r.me().swapped);
  r.in.hold[Ult] = false;
  const int before = r.me().shells;
  for (int i = 0; i < 200; ++i) { r.step(); CHECK(r.me().reload == 0 && r.me().shells == before); }
}

// ---- Grudge: shells, bleeding, rage and delayed damage, on the frozen kit in tests/data
CharacterDef brute() {
  CharacterDef c;
  std::string err;
  if (!loadCharacter(VOR_TEST_DATA "/brute.json", c, err)) { ++failures; std::printf("  %s\n", err.c_str()); }
  return c;
}
CharacterDef sandbag(float health) { CharacterDef c = brawler(); c.health = health; return c; }
// The brute against somebody who just stands there and takes it.
Rig bout(float health, vec2 foe = {-2.5f, 0}) { return Rig(flat(), {brute(), sandbag(health)}, 1, {-4, 0}, Brain::Dummy, foe); }
void enrage(Rig& r) {
  r.in.hold[Attack] = true;
  for (int i = 0; i < 60 * 20 && !r.me().enraged; ++i) r.step();
  r.in.hold[Attack] = false;
  CHECK(r.me().enraged);
  while (r.me().castSlot >= 0) r.step();
}
TEST(kit, two_shells_of_pellets_then_a_reload) {
  Rig r = bout(1000, {-1, 0});
  r.in.hold[Attack] = true;
  std::vector<int> shots, reloads;
  for (int i = 0; i < 60 * 3; ++i) {
    r.step();
    if (count(r.w, EventKind::EffectFired, 0)) {
      shots.push_back(i);
      CHECK(r.w.projectiles().size() == 6);
      if (r.w.projectiles().empty()) return;
      const vec2 first = r.w.projectiles().front().vel, last = r.w.projectiles().back().vel;
      NEAR(std::abs(std::remainder(std::atan2(first.x, first.y) - std::atan2(last.x, last.y), 2 * kPi)), 24 * kPi / 180, 1e-3);
    }
    if (count(r.w, EventKind::Reload, 0)) reloads.push_back(i);
  }
  CHECK(shots.size() >= 4 && reloads.size() >= 1);
  if (shots.size() < 4 || reloads.empty()) return;
  NEAR((shots[1] - shots[0]) / 60., .5, .03);
  CHECK(reloads[0] > shots[1] && shots[2] - reloads[0] >= int(.95f * 60));
  CHECK(r.hits >= 4 * 4);                      // most of the pellets at this distance
  // One shell left: topped up once the shooting stops.
  Rig t = bout(1000);
  t.tap(Attack);
  t.step(60);
  CHECK(t.me().shells == 1 && t.me().reload == 0);
  t.step(120);
  CHECK(t.me().shells == 2);
}
TEST(kit, every_knife_adds_a_wound) {
  Rig r = bout(1000, {0, 0});
  int most = 0;
  for (int n = 0; n < 4; ++n) {
    r.tap(Skill);
    while (count(r.w, EventKind::Hit, 0) == 0 || r.w.stacks(r.foe(), Bleed) < n + 1) r.step();
    most = std::max(most, r.w.stacks(r.foe(), Bleed));
    r.step(24);
  }
  CHECK(most == 4);
  while (r.me().castSlot >= 0) r.step();
  CHECK(r.foe().lasting.size() == 1);
  if (r.foe().lasting.empty()) return;
  const float left = r.foe().lasting[0].left, before = r.foe().health;
  CHECK(left > 2);
  r.step(60 * 5);
  CHECK(r.foe().lasting.empty());
  NEAR(before - r.foe().health, left * 4 * 2.5, 5.1);
}
TEST(kit, a_fan_of_knives_leaves_a_wound_for_each) {
  std::vector<CharacterDef> c(1);
  std::string err;
  CHECK(loadCharacter(VOR_ASSETS "/characters/grudge.json", c[0], err));
  const AbilityDef& knife = c[0].abilities[Skill];
  CHECK(knife.effects[0].bleedTime > 6 && knife.raged[0].count == 3 && knife.raged[0].bleedTime == knife.effects[0].bleedTime);
  c.push_back(sandbag(1000));
  Rig r(flat(), c, 1, {-4, 0}, Brain::Dummy, {-2.8f, 0});
  const_cast<Fighter&>(r.me()).rage = 1, const_cast<Fighter&>(r.me()).enraged = true;
  r.tap(Skill);
  r.step(30);
  CHECK(r.w.stacks(r.foe(), Bleed) == 3);
}
TEST(kit, rage_fills_with_damage_and_drains) {
  Rig r = bout(1000);
  r.tap(Ult);
  r.step(30);
  CHECK(r.casts == 0);                         // locked until the meter is full
  r.tap(Attack);
  r.step(20);
  const float part = r.me().rage, dealt = 1000 - r.foe().health;
  CHECK(part > 0 && !r.me().enraged);
  NEAR(part, dealt / 60, 1e-3);
  r.step(60 * 3);
  NEAR(r.me().rage, part, 1e-4);               // waits a while
  r.step(60 * 3);
  CHECK(r.me().rage < part);                   // then drops
  enrage(r);
  const float slow = r.w.def(0).speed;
  r.in.move = {-1, 0};
  r.step(30);
  NEAR(glm::length(r.me().vel), slow * 1.12f, .05);
  int over = 0, steps = 0;
  while (r.me().enraged && steps < 60 * 10) r.step(), ++steps, over += count(r.w, EventKind::RageOver, 0);
  CHECK(over == 1 && r.me().rage == 0);
  CHECK(steps > 60 * 3 && steps < 60 * 7);
}
TEST(kit, full_rage_changes_the_abilities) {
  Rig r = bout(1000, {-2, 0});
  enrage(r);
  // More pellets
  while (r.me().reload > 0 || r.me().shells == 0) r.step();
  r.tap(Attack);
  size_t pellets = 0;
  for (int i = 0; i < 12; ++i) r.step(), pellets = std::max(pellets, r.w.projectiles().size());
  CHECK(pellets == 8);
  while (r.me().castSlot >= 0 || r.me().cooldown[Dash] > 0) r.step();
  // The dash cuts on the way past, and its shadow does so again.
  int cuts = 0, shadows = 0;
  r.in.move = {1, 0};
  r.tap(Dash);
  r.in.move = {0, 0};
  for (int i = 0; i < 60; ++i) {
    r.step();
    shadows += count(r.w, EventKind::EchoStart, 0);
    for (const Event& e : r.w.events()) cuts += e.kind == EventKind::Hit && e.slot == Dash;
    if (shadows == 0) CHECK(cuts <= 1);
  }
  CHECK(shadows == 1 && cuts == 2 && r.w.echoes().empty());
}
TEST(kit, delayed_damage_can_be_shrugged_off) {
  Rig r(flat(), {brute(), brawler()}, 1, {-1, 0}, Brain::Bot, {1, 0});
  const float full = r.me().health;
  for (int i = 0; i < 60 * 5 && r.me().wound == 0; ++i) r.step();
  NEAR(full - r.me().health, 10 * .65, 1e-3);  // a third of the blow is still to come
  NEAR(r.me().wound, 10 * .35, 1e-3);
  const float before = r.me().wound;
  r.tap(Skill2);
  float gone = 0;
  for (int i = 0; i < 30 && gone == 0; ++i) {
    r.step();
    for (const Event& e : r.w.events()) if (e.kind == EventKind::Purged) gone = e.amount;
  }
  CHECK(gone > before * .4f);

  Rig l(flat(), {brute(), brawler()}, 1, {-1, 0}, Brain::Bot, {1, 0});
  while (l.me().wound == 0) l.step();
  l.in.move = {-1, 0};
  float taken = 0;
  for (int i = 0; i < 60 * 12; ++i) { l.step(); for (const Event& e : l.w.events()) taken += e.kind == EventKind::Hit && e.other == 0 ? e.amount : 0; }
  NEAR(full - l.me().health, 10 + taken - l.me().wound, .02);   // in the end all of it arrives
}
TEST(kit, leap_finishes_the_weak) {
  for (const float left : {39.f, 60.f}) {      // 20 of damage leaves them just under a fifth of 100, or well over
    Rig r = bout(100, {-1, 0});
    while (r.me().cooldown[Ult] > 0) r.step();
    const_cast<Fighter&>(r.foe()).health = left;
    const_cast<Fighter&>(r.me()).rage = 1, const_cast<Fighter&>(r.me()).enraged = true;
    r.tap(Ult);
    int finished = 0;
    for (int i = 0; i < 90; ++i) r.step(), finished += count(r.w, EventKind::Executed, 0);
    CHECK(finished == (left < 40 ? 1 : 0) && r.deaths == finished);
    NEAR(r.me().pos.x, -1, 1.5);               // came down on top of them
  }
}
TEST(finds, bad_chests) {
  const std::string good = slurp(VOR_ASSETS "/characters/tack.json");
  const auto with = [&](const std::string& a, const std::string& b) {
    std::string s = good;
    const size_t at = s.find(a);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? s : s.replace(at, a.size(), b);
  };
  rejects(true, with("\"odds\": [60, 29, 9, 2]", "\"odds\": [60, 29, 9]"), "odds");
  rejects(true, with("\"odds\": [60, 29, 9, 2]", "\"odds\": [0, 0, 0, 0]"), "odds");
  rejects(true, with("\"most\": 5", "\"most\": 0"), "most");
  rejects(true, with("\"found\": 1", "\"found\": -1"), "found");
  rejects(true, with("\"amount\": 2", "\"amount\": 0"), "amount");
}
TEST(kit, bad_rage_kits) {
  const std::string good = slurp(VOR_TEST_DATA "/brute.json");
  const auto with = [&](const std::string& a, const std::string& b) {
    std::string s = good;
    const size_t at = s.find(a);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? s : s.replace(at, a.size(), b);
  };
  rejects(true, with("\"rage\": {", "\"rgae\": {"), "rgae");
  rejects(true, with("\"bleedTime\": 4", "\"bleedTime\": 0"), "bleed");
  rejects(true, with("\"shells\": 2", "\"shells\": 0"), "shells");
  rejects(true, with("\"share\": 0.35", "\"share\": 1.5"), "share");
  rejects(true, with("\"count\": 6", "\"count\": 100"), "count");
}

TEST(bots, shooter_against_everyone) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) return;
  for (int foe : {0, 1, 2}) {
    const Tally t = tournament(ruins, 2, foe, seedCount);
    report(foe == 0 ? "strafe, orrek" : foe == 1 ? "strafe, holgrun" : "strafe, strafe", t, seedCount);
    CHECK(t.unfinished == 0 && t.stuck == 0);
    CHECK(t.wins[0] > seedCount * .25 && t.wins[0] < seedCount * .85);   // a gun suits some opponents better than others
    CHECK(t.bestHop > 0);
    for (int s = 0; s < SlotCount; ++s) CHECK(t.casts[0][s] > 0);
  }
}
TEST(bots, grudge_against_everyone) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) return;
  for (int foe : {0, 1, 2, 3}) {
    const Tally t = tournament(ruins, 3, foe, seedCount);
    report(foe == 0 ? "grudge, orrek" : foe == 1 ? "grudge, holgrun" : foe == 2 ? "grudge, strafe" : "grudge, grudge", t, seedCount);
    std::printf("      enraged %.2f times and %.2f executions per fight, %d stacks of bleeding at most\n", double(t.rages) / seedCount, double(t.executions) / seedCount, t.wounds);
    CHECK(t.unfinished == 0 && t.stuck == 0);
    CHECK(t.wins[0] > seedCount * .25 && t.wins[0] < seedCount * .85);
    CHECK(t.rages > 0 && t.executions > 0);
    for (int s : {Attack, Skill, Dash, Skill2, Ult}) CHECK(t.casts[0][s] > 0);
  }
}
// The three who came together: Tack builds, Hask turns into the Hush, Orsin calls creatures.
// `least` is the share of its fights a fighter has to win.
void newcomer(int who, std::initializer_list<const char*> uses, double least = .35) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) return;
  const auto defs = shipped();
  const int seeds = std::max(6, seedCount / 4);
  std::set<std::string> used;
  double wins = 0;
  int called = 0, changed = 0, dazzled = 0;
  double bright = 0;
  for (int foe = 0; foe < 7; ++foe) {
    const Tally t = tournament(ruins, who, foe, seeds);
    report((defs[size_t(who)].id + ", " + defs[size_t(foe)].id).c_str(), t, seeds);
    CHECK(t.unfinished <= std::max(2, foe == who ? seeds / 10 : seeds / 50) && t.stuck <= seeds / 6);    // two builders can take their time, and they stand and shoot from behind their traps and walls now and then. Who can fly away from a fight makes it longer; in a match the hunger ends it
    CHECK(t.squeezed == 0);                              // nobody is left inside a wall that was built
    if (foe != who) wins += double(t.wins[0]) / seeds / (who < 7 ? 6 : 7);
    used.insert(t.used.begin(), t.used.end()), called += t.called, changed += t.changed, dazzled += t.dazzled, bright += t.bright / 7;
  }
  std::printf("      wins %.0f%%, %d creatures called, form changed %d times, %d stuns by light, %.1f stacks of it at most\n", wins * 100, called, changed, dazzled, bright);
  CHECK(wins > least && wins < .75);
  for (const char* id : uses) { const bool uses_it = used.contains(id); if (!uses_it) std::printf("  never used: %s\n", id); CHECK(uses_it); }
}
TEST(newcomers, tack_against_everyone) { newcomer(4, {"brad", "longspan", "stitcher", "twin_joist", "plumbline", "wrecker", "splitter", "nail_bloom", "build_wall", "build_ramp", "build_roof", "guard_bottle", "bandages", "smoke_can", "floor_teeth", "rift"}); }
TEST(newcomers, hask_against_everyone) { newcomer(5, {"night_pistol", "claw_swipe", "trail_camera", "vivid_mode", "turn_hush", "hush_claws", "launch", "slip", "listen", "howl"}); }
TEST(newcomers, orsin_against_everyone) { newcomer(6, {"card_throw", "coat_leap", "card_hop", "high_leap", "call_ashmoth", "call_bellwarden", "call_briar_stag", "call_cairn_tortoise", "call_cathedral_stag", "call_inkhound", "call_candle_shepherd", "call_tollgate_ox",
  "jaw_of_debts", "hanging_verdict", "mirror_grave", "bramble_cellar", "widow_lantern", "ember_writ", "ninefold_blades", "borrowed_hour", "magpies_due", "wax_seal", "long_winter", "call_ossuary_regent", "call_solenne", "call_vhal"}); }
TEST(newcomers, maud_against_everyone) { newcomer(19, {"pawns", "confessor", "marshal", "marshal_leap", "ramparts", "ramparts_split", "tempo", "regnant"}); }
TEST(newcomers, ismene_against_everyone) { newcomer(20, {"selvage", "spur", "draw_taut", "cast_off", "take_up", "moth_hole", "distaff", "thimble", "snag", "lacestar", "long_stitch", "loose_ends"}); }
TEST(newcomers, halden_against_everyone) { newcomer(21, {"levy", "cutpurse", "doorman", "last_word", "sounding_stake", "red_draw", "quickwire", "deadhand", "core_rounds", "slide", "way_out"}); }
// Bots win less with Vorago than with anybody else, on purpose: in real hands the body did too much.
TEST(newcomers, vorago_against_everyone) { newcomer(23, {"windfall", "undertow", "carapace"}, .15); }
TEST(newcomers, pell_against_everyone) { newcomer(24, {"downbeat", "drowned_march", "low_water", "loose_bones", "upbeat", "unresolved"}); }
TEST(newcomers, phase_against_everyone) { newcomer(25, {"fallout", "displacement", "portal", "switcharoo", "switch_pistol", "blink_step", "singularity"}); }
// Weak on purpose as well: short guns that soon get hot.
TEST(newcomers, fulmar_against_everyone) { newcomer(26, {"nose_guns", "heavy_rocket", "air_storm", "rocket_boom", "afterburner", "hangar"}, .15); }      // what is built in takes too long for a single round, see hangar bots_use_what_is_built_in
// In a hand that uses the slow second to get in, she does far more than a bot makes of her.
TEST(newcomers, vesna_against_everyone) { newcomer(27, {"vesna_sting", "vesna_burst", "vesna_slip", "vesna_hatch"}, .2); }
TEST(newcomers, paradox_against_everyone) { newcomer(29, {"borrowed_seconds", "crossroads", "skipped_beat", "loan_from_tomorrow", "dress_rehearsal", "stopped_minute", "five_seconds_ago"}, .12); }
TEST(newcomers, aldane_against_everyone) { newcomer(30, {"tatters", "script", "pallid_mask", "stage_curtain", "exit_stage", "lost_carcosa"}, .3); }
// A bot swings well enough, but it doesn't see a turn coming, so most of what he can do stays in him.
TEST(newcomers, vane_against_everyone) { newcomer(31, {"let_go", "come_home", "anchor", "counterweight", "ride", "death_knell"}, .2); }
// ---- the first two: a blade that does its work when it is put away, and boulders
std::vector<CharacterDef> first(const char* who) {
  std::vector<CharacterDef> c(2);
  std::string err;
  CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/") + who + ".json", c[0], err));
  c[1] = brawler();
  c[1].health = 1000;
  CHECK(link(c, err));
  if (!err.empty()) std::printf("  %s\n", err.c_str());
  for (AbilityDef& a : c[0].abilities) a.warmup = 0;
  return c;
}
int cuts(const Rig& r) { return r.w.stacks(r.foe(), SharedCount); }
float lost(const Rig& r) { return 1000 - r.foe().health; }
const Effect& first(const Rig& r, int slot, int pick = 0) { return r.w.def(0).ability(slot, pick).effects.front(); }
float perCut(const Rig& r) { return first(r, Skill3).damage; }
// ---- the one who sees through his own eyes: shots with a height, a scope, a stake that hears through stone
std::vector<CharacterDef> steady() {
  std::vector<CharacterDef> c = first("halden");
  for (AbilityDef* a : {&c[0].abilities[Attack], &c[0].more[Attack][0], &c[0].more[Attack][1], &c[0].more[Attack][2]}) for (Effect& e : a->effects) e.spread = e.moveSpread = 0;
  return c;
}
void draws(Rig& r, int gun) { while (r.me().pick[Attack] != gun) r.in.turn = 1, r.step(); r.in.turn = 0, r.step(60); }
float shot(Rig& r, float rise) { const float before = r.foe().health; r.in.rise = rise, r.tap(Attack), r.step(100); return before - r.foe().health; }
ArenaDef divided(float height, bool low = false) { ArenaDef a = flat(); Wall w; w.center = {0, 0}, w.half = {.4f, 4}, w.height = height, w.low = low; a.walls = {w}; return a; }

TEST(eyes, the_head_is_worth_more) {
  Rig r(flat(), steady(), 1, {0, 0}, Brain::Dummy, {5, 0});
  const Effect& e = first(r, Attack);
  const float eyes = r.w.def(0).eyes.height, tall = r.w.def(1).tall;
  NEAR(shot(r, (tall * .5f - eyes) / 5), e.damage, .01);
  NEAR(shot(r, (tall * .95f - eyes) / 5), e.damage * e.head, .01);
  CHECK(shot(r, (tall + .6f - eyes) / 5) == 0);          // over it
  CHECK(shot(r, -.8f) == 0);                             // into the ground
}
TEST(eyes, shots_never_end_but_get_weaker) {
  ArenaDef wide = flat();
  wide.half = {60, 12};
  const auto at = [&](int gun, float far) { Rig r(wide, steady(), 1, {-far / 2, 0}, Brain::Dummy, {far / 2, 0}); draws(r, gun); r.in.sights = true, r.step(60); const float before = r.foe().health; shot(r, (r.w.def(1).tall * .5f - r.w.def(0).eyes.height) / far), r.step(120); return before - r.foe().health; };
  const float body = brawler().radius;           // a bullet lands on the near side of whoever it hits
  for (int gun = 0; gun < 4; ++gun) {
    const Effect e = steady()[0].ability(Attack, gun).effects.front();
    const float full = e.damage * float(e.count);
    CHECK(e.range == kEndless && e.drop.exists() && e.drop.least < 1);
    NEAR(at(gun, e.drop.from), full, .01);
    NEAR(at(gun, (e.drop.from + e.drop.to) / 2 + body + e.radius), full * (1 + e.drop.least) / 2, full * .02);
    NEAR(at(gun, e.drop.to + 2), full * e.drop.least, .01);
    NEAR(at(gun, 90), full * e.drop.least, .01);  // farther than any arena is wide
  }
}
TEST(eyes, a_shot_sent_back_keeps_what_it_had_left) {
  std::vector<CharacterDef> c = steady();
  std::string err;
  c.resize(1), c.emplace_back();
  CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/ismene.json"), c[1], err));
  c.emplace_back();
  CHECK(loadCharacter(std::string(VOR_ASSETS "/characters/pinwasp.json"), c[2], err));
  CHECK(link(c, err));
  ArenaDef wide = flat();
  wide.half = {60, 12};
  const auto back = [&](float far) {
    Rig r(wide, c, 1, {-far / 2, 0}, Brain::Dummy, {far / 2, 0});
    draws(r, 0);
    r.in.sights = true, r.step(60);
    const_cast<Fighter&>(r.foe()).guard = 5, const_cast<Fighter&>(r.foe()).guardReach = 2, const_cast<Fighter&>(r.foe()).guardAngle = kPi;
    const float before = r.me().health;
    shot(r, 0), r.step(200);
    return before - r.me().health;
  };
  const Effect e = c[0].abilities[Attack].effects.front();
  const float near = back(5), far = back(40);
  CHECK(near > 0);
  NEAR(far, near * e.drop.least, .01);           // and loses nothing more on the way back
}
TEST(load, bad_drops) {
  const std::string good = slurp(VOR_ASSETS "/characters/halden.json");
  const auto with = [&](const std::string& a, const std::string& b) { std::string s = good; const size_t at = s.find(a); CHECK(at != std::string::npos); return at == std::string::npos ? s : s.replace(at, a.size(), b); };
  rejects(true, with("\"from\": 8", "\"from\": 18"), "drop.to");
  rejects(true, with("\"least\": 0.4", "\"least\": 1.4"), "drop.least");
  rejects(true, with("\"least\": 0.4", "\"laest\": 0.4"), "laest");
}
TEST(eyes, shots_go_over_what_is_low_enough) {
  const auto hit = [](float height, float rise) { Rig r(divided(height), steady(), 1, {-3, 0}, Brain::Dummy, {3, 0}); return shot(r, rise) > 0; };
  CHECK(hit(1.2f, -.02f) && !hit(1.2f, -.17f));
  CHECK(!hit(3.f, 0) && !hit(3.f, .2f));
}
TEST(eyes, the_sniper_goes_through_them_and_needs_the_scope) {
  std::vector<CharacterDef> c = first("halden");
  int straight = 0, wild = 0;
  for (int k = 0; k < 2; ++k) {
    Rig r(flat(), c, 1, {-6, 0}, Brain::Dummy, {6, 0});
    draws(r, 3);
    CHECK(r.w.ability(r.me(), Attack).id == "last_word");
    r.in.sights = k == 0;
    r.step(60);
    NEAR(r.me().sights, k == 0 ? 1 : 0, .01);
    for (int i = 0; i < 12; ++i) {
      (k ? wild : straight) += shot(r, -.03f) > 0;
      if (r.me().shells == 0 || r.me().reload > 0) r.step(200);
    }
  }
  CHECK(straight == 12 && wild < 12);
}
TEST(eyes, every_gun_keeps_its_own_bullets) {
  Rig r(flat(), steady(), 1, {0, 0}, Brain::Dummy, {5, 0});
  shot(r, 0), shot(r, 0);
  const int left = r.me().shells;
  CHECK(left == r.w.def(0).ability(Attack, 0).shells - 2);
  draws(r, 2);
  CHECK(r.me().shells == r.w.def(0).ability(Attack, 2).shells);
  shot(r, 0);
  CHECK(r.me().shells == r.w.def(0).ability(Attack, 2).shells - 1);
  draws(r, 0);
  CHECK(r.me().shells == left);
  r.in.grow = true, r.step(), r.in.grow = false;         // the key that loads
  CHECK(r.me().reload > 0);
  r.step(int(r.me().reload * 60) + 3);
  CHECK(r.me().shells == r.w.def(0).ability(Attack, 0).shells);
}
TEST(eyes, the_stake_sees_through_stone) {
  Rig r(divided(4), steady(), 1, {-2, 0}, Brain::Dummy, {3, 0});
  CHECK(r.foe().shown <= 0);
  r.in.aim = {-1, 0}, r.tap(Skill);
  CHECK(until(r, EventKind::Placed, 60));
  const Thing& t = r.w.things().back();
  CHECK(r.w.kind(t).id == "stake" && t.pos.x < 0);
  r.step(60);
  CHECK(r.foe().shown > 0);
  r.step(int(r.w.kind(r.w.things().back()).life * 60) + 60);
  CHECK(r.foe().shown <= 0);
}
TEST(eyes, core_rounds_go_through_one_wall) {
  Rig r(divided(4), steady(), 1, {-3, 0}, Brain::Dummy, {3, 0});
  CHECK(shot(r, 0) == 0);
  r.tap(Skill3), r.step(40);
  CHECK(r.me().bore > 0);
  const Effect& core = first(r, Skill3);
  NEAR(shot(r, -.1f), first(r, Attack).damage * core.boreLeft, .01);
  r.step(int(core.bore * 60));
  CHECK(r.me().bore <= 0 && shot(r, 0) == 0);
}
TEST(eyes, the_slide_loads_the_gun_in_hand) {
  Rig r(flat(), steady(), 1, {0, 0}, Brain::Dummy, {5, 0});
  shot(r, 0), shot(r, 0);
  r.in.move = {-1, 0}, r.tap(Dash), r.step(40);
  CHECK(r.me().pos.x < -2.5f && r.me().shells == r.w.ability(r.me(), Attack).shells);
}
TEST(eyes, needles_have_a_price) {
  Rig r(flat(), steady(), 1, {0, 0}, Brain::Dummy, {5, 0});
  const float plain = first(r, Attack).damage;
  choose(r, Skill2, 1), r.step(60);
  CHECK(r.me().haste > .3f && r.me().frail > .1f);
  r.step(700);
  choose(r, Skill2, 2), r.step(60);
  CHECK(r.me().slowAmount > .1f);
  CHECK(shot(r, -.1f) > plain * 1.2f);
}
TEST(eyes, the_way_out_is_only_for_him) {
  Rig r(flat(), steady(), 1, {-6, 0}, Brain::Dummy, {8, 6});
  shot(r, 0), shot(r, 0);
  r.in.aim = {0, 0}, r.tap(Ult);
  CHECK(until(r, EventKind::Placed, 80));
  r.in.move = {1, 0};
  while (r.me().pos.x < -.2f) r.step();
  r.in.move = {0, 0};
  CHECK(r.me().shield <= 0);                             // it has to burn for a while first
  r.step(240);
  CHECK(r.me().shield > 0 && r.me().boost > 0 && r.me().shells == r.w.ability(r.me(), Attack).shells);
}
TEST(sheath, begins_with_the_long_draw) {
  Rig r(flat(), first("hero"), 1, {0, 0}, Brain::Dummy, {3, 0});
  CHECK(r.me().sheathed && r.w.ability(r.me(), Attack).id == "quick_draw");
  r.tap(Attack), r.step(30);
  CHECK(!r.me().sheathed && r.w.ability(r.me(), Attack).id == "rend");
  CHECK(cuts(r) == 3);
  NEAR(lost(r), first(r, Attack, 1).damage, .01);
  r.step(60);
  r.in.hold[Attack] = true;
  for (int i = 0; i < 150; ++i) r.in.aim = r.foe().pos, r.in.move = glm::distance(r.foe().pos, r.me().pos) > 1.5f ? norm(r.foe().pos - r.me().pos, {1, 0}) : vec2(0), r.step();
  r.in.hold[Attack] = false;
  CHECK(cuts(r) > 5);
}
TEST(sheath, cuts_open_when_it_goes_back) {
  Rig r(flat(), first("hero"), 1, {0, 0}, Brain::Dummy, {3, 0});
  r.tap(Attack), r.step(40);
  const float before = lost(r);
  r.in.aim = {-5, 0}, r.in.move = {-1, 0};       // from anywhere, whatever stands in between
  r.step(60);
  r.tap(Skill3);
  CHECK(until(r, EventKind::Reaped, 30));
  NEAR(lost(r) - before, 3 * perCut(r), .01);
  CHECK(cuts(r) == 0 && r.me().sheathed && r.foe().stunned <= 0);
  r.step(400);
  CHECK(r.me().sheathed && r.w.ready(r.me(), Skill3));
  r.tap(Skill3), r.step(30);
  CHECK(!count(r.w, EventKind::Reaped));
  NEAR(lost(r) - before, 3 * perCut(r), .01);
}
TEST(sheath, all_eight_stun_and_heal) {
  Rig r(flat(), first("hero"), 1, {0, 0}, Brain::Dummy, {1.4f, 0});
  for (int i = 0; i < 400 && cuts(r) < 8; ++i) r.in.aim = r.foe().pos, r.in.move = glm::distance(r.foe().pos, r.me().pos) > 1.5f ? norm(r.foe().pos - r.me().pos, {1, 0}) : vec2(0), r.in.hold[Attack] = true, r.step();
  r.in.hold[Attack] = false, r.in.move = {0, 0};
  CHECK(cuts(r) == 8);
  r.step(30);
  r.tap(Skill3);
  CHECK(until(r, EventKind::Reaped, 40) && r.foe().stunned > .5f);
}
TEST(sheath, the_cuts_close_by_themselves) {
  Rig r(flat(), first("hero"), 1, {0, 0}, Brain::Dummy, {3, 0});
  r.tap(Attack), r.step(60);
  CHECK(cuts(r) == 3);
  r.step(60 * 7);
  CHECK(cuts(r) == 0);
}
TEST(sheath, still_water_answers) {
  std::vector<CharacterDef> c = first("hero");
  for (const bool shot : {false, true}) {
    World w(flat(), c, 5);
    w.addFighter(0, 0, Brain::Human, {0, 0}), w.addFighter(1, 1, Brain::Human, {shot ? 5.f : 1.5f, 0});
    Input in[2];
    in[0].aim = {-5, 0}, in[1].aim = {0, 0};
    while (w.phase() == Phase::Countdown) w.step(in, 2);
    in[0].hold[Skill2] = true;
    w.step(in, 2);
    in[1].hold[shot ? int(Skill) : int(Attack)] = true;
    int answered = 0;
    for (int i = 0; i < 90; ++i) {
      w.step(in, 2), answered += count(w, EventKind::Answered, 0);
      in[0].hold[Skill2] = in[1].hold[Skill] = in[1].hold[Attack] = false;
    }
    CHECK(answered == 1);
    CHECK(w.fighters()[0].health == c[0].health);
    NEAR(w.fighters()[1].health, 1000 - c[0].ability(Skill2, 1).effects.back().damage, .01);
    CHECK(w.stacks(w.fighters()[1], SharedCount) == 3 && !w.fighters()[0].sheathed);
    if (shot) CHECK(w.fighters()[0].pos.x > 3);
  }
}
TEST(sheath, still_water_alone_only_costs_time) {
  Rig r(flat(), first("hero"), 1, {0, 0}, Brain::Dummy, {3, 0});
  r.tap(Attack), r.step(60);
  r.tap(Skill2), r.step(60);
  CHECK(r.me().sheathed && r.me().answer <= 0 && r.me().castSlot < 0 && r.me().cooldown[Skill2] > 7 && cuts(r) == 3);
}
TEST(sheath, the_last_stroke) {
  Rig r(flat(), first("hero"), 1, {-3, 0}, Brain::Dummy, {1, 0});
  r.tap(Ult);
  r.step(50);
  CHECK(r.me().pos.x > 4 && cuts(r) == 3 && r.foe().stunned > 0 && !r.me().sheathed);
  r.step(60);
  CHECK(cuts(r) == 0 && r.me().sheathed);
  NEAR(lost(r), first(r, Ult).damage + 3 * r.w.def(0).ability(Ult, 0).effects.back().damage, .01);
}
const Thing* stone(const Rig& r) { return r.w.things().empty() ? nullptr : &r.w.things()[0]; }
TEST(boulders, one_is_pulled_up_and_knocked_away) {
  Rig r(flat(), first("rival"), 1, {-4, 0}, Brain::Dummy, {4, 0});
  r.tap(Skill2), r.step(60);
  CHECK(stone(r) && r.w.built().size() == 1);
  if (!stone(r)) return;
  NEAR(stone(r)->pos.x, -1.8, .1);
  r.tap(Attack);
  CHECK(until(r, EventKind::Rolled, 30));
  CHECK(r.w.things().empty() && r.w.built().empty());
  r.step(2);
  CHECK(r.w.projectiles().size() == 1);
  CHECK(until(r, EventKind::Hit, 60));
  NEAR(lost(r), r.w.def(0).things[0].roll[0].damage, .01);
  CHECK(r.foe().stunned > .3f && r.w.projectiles().empty());
}
TEST(boulders, it_comes_to_rest_or_breaks) {
  Rig r(flat(), first("rival"), 1, {-10, 5}, Brain::Dummy, {10, -8});
  r.in.aim = {10, 5};
  r.tap(Skill2), r.step(60), r.tap(Attack);
  r.step(80);
  CHECK(stone(r) && r.w.projectiles().empty());
  if (stone(r)) NEAR(stone(r)->pos.x, 3.2, .3);
  Rig b(flat(), first("rival"), 1, {10, 5}, Brain::Dummy, {-10, -8});
  b.in.aim = {14, 5};
  b.tap(Skill2), b.step(40), b.tap(Attack);
  int bounced = 0;
  for (int i = 0; i < 90; ++i) b.step(), bounced += count(b.w, EventKind::Bounced);
  CHECK(bounced == 1);                           // comes back off the first wall
}
TEST(boulders, one_passes_its_push_to_the_next) {
  std::vector<CharacterDef> c = first("rival");
  c[0].abilities[Skill2].cooldown = .1f, c[0].abilities[Skill2].castTime = .3f;
  Rig r(flat(), c, 1, {-8, 0}, Brain::Dummy, {8, 0});
  r.in.aim = {-5, 0}, r.tap(Skill2), r.step(60), r.tap(Attack), r.step(90);
  r.in.aim = {8, 0};
  r.tap(Skill2), r.step(60);
  CHECK(r.w.things().size() == 2);
  r.tap(Attack);
  int rolled = 0;
  for (int i = 0; i < 100; ++i) r.step(), rolled += count(r.w, EventKind::Rolled);
  CHECK(rolled == 2 && r.w.things().size() == 1);
  NEAR(lost(r), r.w.def(0).things[0].roll[0].damage, .01);
}
TEST(boulders, the_wave_leaves_one) {
  Rig r(flat(), first("rival"), 1, {-4, 0}, Brain::Dummy, {6, 6});
  r.in.aim = {8, 0};
  r.tap(Skill), r.step(90);
  CHECK(stone(r));
  if (stone(r)) NEAR(stone(r)->pos.x, 3.5, .5);
}
TEST(boulders, stone_supper_needs_one_close_by) {
  Rig r(flat(), first("rival"), 1, {-4, 0}, Brain::Dummy, {4, 0});
  CHECK(!r.w.ready(r.me(), Skill3));
  r.tap(Skill3), r.step(40);
  CHECK(r.casts == 0);
  r.tap(Skill2), r.step(60);
  CHECK(r.w.ready(r.me(), Skill3));
  r.tap(Skill3), r.step(40);
  CHECK(r.w.things().empty() && r.me().shield > 20 && r.me().cooldown[Skill3] > 7);
}
TEST(boulders, the_charge_carries_into_walls) {
  ArenaDef a = flat();
  a.walls = {{{3, 0}, {.5f, 2}, 0, false, false}};
  Rig r(a, first("rival"), 1, {-1.5f, 0}, Brain::Dummy, {0, 0});
  r.in.move = {1, 0};
  r.tap(Dash);
  CHECK(until(r, EventKind::Slammed, 30));
  r.in.move = {0, 0};
  r.step(1);
  NEAR(lost(r), first(r, Dash).damage + first(r, Dash).slam, .01);
  CHECK(r.foe().stunned > .7f && !r.me().dashing);
  Rig f(flat(), first("rival"), 1, {-1.5f, 0}, Brain::Dummy, {0, 0});
  f.in.move = {1, 0};
  f.tap(Dash), f.in.move = {0, 0}, f.step(20);
  NEAR(lost(f), first(f, Dash).damage, .01);
  CHECK(f.foe().pos.x > 3 && f.foe().pos.x > f.me().pos.x);
}
TEST(boulders, the_charge_and_a_boulder) {
  Rig r(flat(), first("rival"), 1, {-4, 0}, Brain::Dummy, {4, 0});
  r.tap(Skill2), r.step(60);
  r.in.move = {1, 0};
  r.tap(Dash);
  CHECK(until(r, EventKind::Rolled, 20));
  r.in.move = {0, 0};
  r.step(60);
  CHECK(lost(r) >= r.w.def(0).things[0].roll[0].damage && r.me().pos.x > .5f);    // it went ahead, and nothing held the charge up
}
TEST(boulders, the_pit_locks_in) {
  Rig r(flat(), first("rival"), 1, {-3, 0}, Brain::Bot, {1, 0});
  r.tap(Ult), r.step(70);
  CHECK(r.w.things().size() == 11);
  const vec2 centre{1, 0};
  for (const Thing& t : r.w.things()) NEAR(glm::distance(t.pos, centre), 3.8, .2);
  World w = r.w;
  Input in[2];
  in[1].move = {1, .2f};
  CHECK(glm::distance(r.foe().pos, centre) < 3.5f);
  r.step(60 * 7);
  CHECK(r.w.things().size() < 11);
}
TEST(boulders, others_can_break_them) {
  std::vector<CharacterDef> c = first("rival");
  c[0].abilities[Skill2].cooldown = 60;
  World w(flat(), c, 5);
  w.addFighter(0, 0, Brain::Human, {-4, 0}), w.addFighter(1, 1, Brain::Human, {0, 0});
  Input in[2];
  in[0].aim = {4, 0}, in[1].aim = {-4, 0};
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  in[0].hold[Skill2] = true, w.step(in, 2), in[0].hold[Skill2] = false;
  in[1].hold[Attack] = true;
  int gone = 0;
  for (int i = 0; i < 60 * 5; ++i) { w.step(in, 2); for (const Event& e : w.events()) gone += e.kind == EventKind::Gone && e.amount == 2; }
  CHECK(gone == 1 && w.things().empty());
}
TEST(boulders, saved_and_loaded_in_the_middle_of_it) {
  for (const char* who : {"hero", "rival"}) {
    World w(flat(), first(who), 5);
    w.addFighter(0, 0, Brain::Bot, {-4, 0}), w.addFighter(0, 1, Brain::Bot, {4, 0});
    World other = w;
    for (int i = 0; i < 60 * 40; ++i) {
      w.step({});
      if (i % 97 == 0) { CHECK(other.load(w.save())); CHECK(other.checksum() == w.checksum()); }
      else if (i % 97 < 60 && i > 97) { other.step({}); CHECK(other.checksum() == w.checksum()); }
      else other = w;
    }
  }
}
// The main map
ArenaDef knellwater() {
  ArenaDef a;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/knellwater.json", a, err)) { ++failures; std::printf("  %s\n", err.c_str()); }
  return a;
}
TEST(knellwater, is_the_same_from_both_ends) {
  const ArenaDef a = knellwater();
  CHECK(a.walls.size() > 60 && a.spawns.size() == 2);
  if (a.spawns.size() != 2) return;
  CHECK(glm::length(a.spawns[0] + a.spawns[1]) < 1e-4f && glm::distance(a.spawns[0], a.spawns[1]) >= 12);
  for (const vec2 s : a.spawns) CHECK(!overlaps(a, s, 3, true));
  CHECK(std::any_of(a.walls.begin(), a.walls.end(), [&](const Wall& w) { return cutsSight(w, a.spawns[0], a.spawns[1]); }));       // the bell stands between them
  int differ = 0;
  for (float x = -a.half.x + .25f; x < a.half.x; x += .5f)
    for (float y = -a.half.y + .25f; y < a.half.y; y += .5f)
      for (const bool low : {false, true}) differ += overlaps(a, {x, y}, .45f, low) != overlaps(a, {-x, -y}, .45f, low);
  if (differ) std::printf("  %d places differ from their twins\n", differ);
  CHECK(differ == 0);
}
TEST(knellwater, every_place_can_be_reached) {
  const ArenaDef a = knellwater();
  const float cell = .25f, r = .5f;
  const int w = int(a.half.x * 2 / cell), h = int(a.half.y * 2 / cell);
  const auto at = [&](int i) { return (vec2(float(i % w), float(i / w)) + .5f) * cell - a.half; };
  std::vector<char> state(size_t(w * h));                 // 0 closed, 1 free, 2 reached
  int open = 0, reached = 0;
  for (int i = 0; i < w * h; ++i) open += state[size_t(i)] = !overlaps(a, at(i), r, true) && glm::all(glm::lessThanEqual(glm::abs(at(i)), a.half - r));
  std::vector<int> todo;
  const auto visit = [&](int x, int y) { if (x >= 0 && y >= 0 && x < w && y < h && state[size_t(y * w + x)] == 1) state[size_t(y * w + x)] = 2, ++reached, todo.push_back(y * w + x); };
  const vec2 start = (a.spawns[0] + a.half) / cell;
  visit(int(start.x), int(start.y));
  while (!todo.empty()) { const int i = todo.back(), x = i % w, y = i / w; todo.pop_back(); visit(x + 1, y), visit(x - 1, y), visit(x, y + 1), visit(x, y - 1); }
  std::printf("  %d of %d open places reached, %.0f%% of the map\n", reached, open, 100. * open / (w * h));
  CHECK(reached > open * .995 && open > w * h * .5);
}
TEST(knellwater, everyone_fights_here) {
  const ArenaDef a = knellwater();
  const auto defs = shipped();
  const int seeds = std::max(4, seedCount / 50);
  for (int who = 0; who < 7; ++who) {
    int unfinished = 0, stuck = 0, squeezed = 0;
    double time = 0;
    for (int foe = who; foe < 7; ++foe) {
      const Tally t = tournament(a, who, foe, seeds);
      unfinished += t.unfinished, stuck += t.stuck, squeezed += t.squeezed, time += t.time;
      if (t.unfinished || t.stuck) report((defs[size_t(who)].id + ", " + defs[size_t(foe)].id).c_str(), t, seeds);
    }
    const int fights = (7 - who) * seeds;
    std::printf("  %-8s %d fights, %.1f s each, %d unfinished, %d stuck\n", defs[size_t(who)].id.c_str(), fights, time / std::max(1, fights - unfinished), unfinished, stuck);
    CHECK(unfinished <= std::max(1, fights / 10) && stuck <= std::max(1, fights / 6) && squeezed == 0);
  }
}
TEST(collide, the_map_of_walls_changes_nothing) {
  ArenaDef a = flat();
  a.half = {41, 27};
  uint32_t seed = 7;
  const auto random = [&](float lo, float hi) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return lo + (hi - lo) * float(seed >> 8) / 16777216.f; };
  for (int i = 0; i < 300; ++i) {
    Wall w{{random(-42, 42), random(-28, 28)}, {random(.1f, i % 9 ? 1.5f : 9.f), random(.1f, 1.2f)}, random(-3, 3), i % 5 == 0, i % 4 == 0};
    w.height = random(.3f, 5), w.core = i % 7 ? 1.f : .6f;
    a.walls.push_back(w);
  }
  WallMap map;
  map.build(a);
  std::vector<Wall> built{{{3, 3}, {1.5f, .2f}, .4f}};
  const Ground all(a, &built), quick(a, &built, &map);
  int differ = 0;
  for (int i = 0; i < 20000; ++i) {
    const vec2 p{random(-43, 43), random(-29, 29)}, q = i % 3 ? p + vec2(random(-4, 4), random(-4, 4)) : vec2(random(-43, 43), random(-29, 29));
    const float r = random(0, 1);
    const auto same = [](const Sweep& x, const Sweep& y) { return x.hit == y.hit && x.t == y.t && x.normal == y.normal && x.built == y.built; };
    differ += !same(sweepCircle(all, p, q, r, i % 2), sweepCircle(quick, p, q, r, i % 2)) || !same(sweepOver(all, p, q, r, 1.4f, .2f), sweepOver(quick, p, q, r, 1.4f, .2f)) || overlaps(all, p, r, i % 2) != overlaps(quick, p, r, i % 2);
    const auto cut = [&](const Ground& g) { return nearby(g, p, q, 0, [&](const Wall& w, size_t) { return cutsSight(w, p, q); }); };
    differ += cut(all) != cut(quick);
    if (overlaps(all, p, .2f + r * .3f, true)) continue;       // nobody walks inside walls
    vec2 u = p, v = p;
    slide(all, u, (q - p) * .1f, .2f + r * .3f), slide(quick, v, (q - p) * .1f, .2f + r * .3f);
    differ += u != v;
  }
  if (differ) std::printf("  %d answers differ\n", differ);
  CHECK(differ == 0);
}
TEST(collide, tall_walls_block_sight) {
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {1, 1}, 0, true, false}, {{6, 0}, {1, .3f}, .5f, false, true}, {{-6, 0}, {1, .3f}, 1.5707963f, false, false}};
  a.walls[0].core = .5f, a.walls[1].height = .8f;
  World w(a, shipped());
  CHECK(!w.clearSight({0, -4}, {0, 4}));
  CHECK(w.clearSight({.6f, -4}, {.6f, 4}));     // passes the pillar, above its plinth
  CHECK(w.clearSight({6, -4}, {6, 4}));         // over a low wall
  CHECK(!w.clearSight({-9, 0}, {-3, 0}));
  CHECK(w.clearSight({-9, 1.2f}, {-3, 1.2f}));  // past the end of the turned wall
  CHECK(w.clearSight({0, -4}, {0, -2}));
  const int me = w.addFighter(0, 0, Brain::Human, {0, -4}), foe = w.addFighter(1, 1, Brain::Dummy, {0, 4});
  CHECK(!w.canSee(w.fighters()[size_t(me)], w.fighters()[size_t(foe)]));
  const int peek = w.addFighter(1, 1, Brain::Dummy, {.9f, 4});
  CHECK(w.canSee(w.fighters()[size_t(me)], w.fighters()[size_t(peek)]));
}
TEST(bots, does_not_know_where_a_hidden_opponent_is) {
  // The same fight twice, with the hidden opponent in two different places: the bot must do the same thing.
  ArenaDef a = flat();
  a.walls = {{{0, 0}, {.4f, 6}, 0, false, false}};
  const auto path = [&](vec2 hidden) {
    World w(a, shipped(), 9);
    w.addFighter(0, 0, Brain::Bot, {-4, 0});
    w.addFighter(1, 1, Brain::Human, {5, 0});
    std::vector<vec2> p;
    for (int i = 0; i < 60 * 2; ++i) {
      Input in;
      in.move = i > 60 ? hidden : vec2(0);
      w.step(in);
      p.push_back(w.fighters()[0].pos);
      CHECK(!w.canSee(w.fighters()[0], w.fighters()[1]));
    }
    return p;
  };
  CHECK(path({0, .4f}) == path({0, -.4f}));
}
TEST(bots, mirrors_are_even) {
  for (int d = 0; d < 2; ++d) {
    const Tally t = tournament(pit(), d, d, 200);
    report(d ? "rival mirror" : "hero mirror", t, 200);
    CHECK(t.unfinished == 0);
    CHECK(t.wins[0] > 70 && t.wins[0] < 130);
  }
}
TEST(bots, every_level_beats_the_one_below) {
  constexpr const char* kNames[] = {"easy", "normal", "hard", "brutal"};
  for (int l = 1; l < 4; ++l) {
    int won = 0;
    for (int d = 0; d < 7; ++d) {                // the ones to choose from; the rest are forms and creatures
      const Tally t = tournament(pit(), d, d, 40, BotLevel(l), BotLevel(l - 1));
      CHECK(t.unfinished == 0 && t.wins[0] >= 14);          // a short mirror match is close to a coin toss for some; the sum below counts
      won += t.wins[0];
    }
    std::printf("  %s beats %s %d of 280\n", kNames[l], kNames[l - 1], won);
    CHECK(won >= 280 * .65);
  }
}
TEST(bots, a_level_outlasts_the_round) {
  World a(pit(), shipped(), 3), b(pit(), shipped(), 3);
  for (World* w : {&a, &b}) w->addFighter(0, 0, Brain::Bot, w->arena().spawns[0]), w->addFighter(1, 1, Brain::Bot, w->arena().spawns[1]);
  b.setLevel(1, BotLevel::Easy);
  a.restart(), b.restart();
  CHECK(a.checksum() != b.checksum());
}
TEST(bots, finds_a_way_out_of_a_pocket) {
  ArenaDef a = flat();  // a U between them, opening away from the opponent
  a.walls = {{{0, 0}, {.3f, 3}, 0, false, true}, {{-2, 3}, {2, .3f}, 0, false, true}, {{-2, -3}, {2, .3f}, 0, false, true}};
  World w(a, shipped(), 5);
  w.addFighter(0, 0, Brain::Bot, {-1, 0});
  w.addFighter(0, 1, Brain::Dummy, {8, 0});
  bool hit = false;
  for (int i = 0; i < 60 * 12 && !hit; ++i) w.step({}), hit = count(w, EventKind::Hit, 0) > 0;
  CHECK(hit);
}
TEST(bots, busy_world_with_many_fighters) {
  World w(pit(), shipped(), 11);
  for (int i = 0; i < 6; ++i) w.addFighter(i % 2, i / 3, Brain::Bot, w.arena().spawns[size_t(i / 3)] + vec2(0, float(i % 3) - 1));
  int rounds = 0;
  for (int i = 0; i < 60 * 240; ++i) w.step({}), rounds += count(w, EventKind::RoundWon);
  CHECK(rounds >= 2);
  CHECK(w.addFighter(99, 0, Brain::Bot, {0, 0}) == -1);
}

// ---- a long body
TEST(coil, crawls_and_drags_its_body_along) {
  Rig r(flat(), first("vorago"), 1, {-8, 0}, Brain::Dummy, {12, 8});
  const CoilDef& c = r.w.def(0).coil;
  CHECK(r.w.coils(r.me()) && r.me().bulk >= c.start);
  r.in.aim = {12, 0};
  r.step(60);
  CHECK(r.me().pos.x > -5 && r.me().vel.x > 4);                  // without any key
  NEAR(r.w.length(r.me()), c.at(c.length, r.me().bulk), .3);
  for (float far = .5f; far < 3; far += .5f) CHECK(std::abs(World::along(r.me(), far).x - (r.me().pos.x - far)) < .1f);
  r.in.aim = r.me().pos + vec2(-10, .1f);                        // no turn on the spot
  float most = 0;
  for (int i = 0; i < 90; ++i) { const float before = r.me().facing; r.step(); most = std::max(most, std::abs(std::remainder(r.me().facing - before, 2 * kPi))); }
  CHECK(most <= c.turn[0] * World::kStep + 1e-3f);
  CHECK(std::abs(r.me().pos.y) > .8f && r.me().vel.x < -4);
  r.in.move = {0, 1};                                            // keys go before the pointer
  r.step(60);
  CHECK(r.me().vel.y > 4);
}
TEST(coil, never_ends_up_in_a_wall) {
  World w(pit(), first("vorago"), 9);
  w.addFighter(0, 0, Brain::Bot, w.arena().spawns[0]), w.addFighter(0, 1, Brain::Bot, w.arena().spawns[1]);
  int in = 0;
  for (int i = 0; i < 60 * 90; ++i) {
    w.step({});
    for (const Fighter& f : w.fighters()) for (const vec2& p : f.trail) in += overlaps({w.arena()}, p, .1f, true);
  }
  CHECK(in == 0);
}
TEST(coil, orbs_make_it_grow) {
  Rig r(flat(), first("vorago"), 1, {-8, 0}, Brain::Dummy, {12, 8});
  const size_t before = r.w.orbs().size();
  CHECK(before >= 12);
  const float at = r.me().bulk, length = r.w.length(r.me());
  float eaten = 0;
  for (int i = 0; i < 240; ++i) {
    r.in.aim = r.me().pos + vec2(cos(float(i) * .02f), sin(float(i) * .02f)) * 5.f;
    r.step();
    for (const Event& e : r.w.events()) if (e.kind == EventKind::Ate) eaten += e.amount;
  }
  CHECK(eaten >= 2);
  NEAR(r.me().bulk, at + eaten, .01);
  CHECK(r.w.length(r.me()) > length);
  Rig other(flat(), brawler(), {0, 0}, Brain::Dummy, {5, 0});    // nobody there who eats them
  other.step(30);
  CHECK(other.w.orbs().empty());
}
TEST(coil, windfall_lies_ahead) {
  Rig r(flat(), first("vorago"), 1, {-10, 0}, Brain::Dummy, {12, 8});
  r.in.aim = {12, 0};
  const float before = r.me().bulk;
  r.tap(Skill);
  r.step(8);
  const auto big = std::find_if(r.w.orbs().begin(), r.w.orbs().end(), [](const Orb& o) { return o.worth > 1; });
  CHECK(big != r.w.orbs().end());
  if (big != r.w.orbs().end()) CHECK(big->pos.x > r.me().pos.x + 1);
  r.step(60);
  CHECK(r.me().bulk >= before + first(r, Skill).amount);
}
TEST(coil, the_body_hurts_and_the_head_does_not) {
  Rig r(flat(), first("vorago"), 1, {-8, 0}, Brain::Dummy, {-2, .75f});
  const_cast<Fighter&>(r.me()).bulk = 40;
  r.in.aim = {12, 0};
  int early = 0;
  while (r.me().pos.x < -1.75f) r.step(), early += r.hits;
  CHECK(early == 0);                                             // the head goes by
  r.step(50);
  CHECK(r.hits == 1);                                            // one that short is gone before it could happen again
  NEAR(lost(r), first(r, Attack).damage * r.w.touch(r.me()), first(r, Attack).damage * .2);
  CHECK(r.me().health == r.w.most(r.me()));
}
TEST(coil, shots_stop_at_the_body_and_hurt_the_head) {
  for (const bool head : {false, true}) {
    World w(flat(), first("vorago"), 5);
    w.addFighter(0, 0, Brain::Human, {-8, -3}), w.addFighter(1, 1, Brain::Human, {-2, 1});
    Input in[2];
    in[0].aim = {12, -3};
    while (w.phase() == Phase::Countdown) w.step(in, 2);
    int turned = 0, hits = 0;
    for (int i = 0; i < 240; ++i) {
      const Fighter& f = w.fighters()[0];
      in[1].aim = head ? f.pos + f.vel * .43f : World::along(f, 2.4f) + f.vel * .43f;
      in[1].hold[Skill] = f.pos.x > -4 && i % 2;
      if (f.pos.x > 2) break;
      w.step(in, 2), turned += count(w, EventKind::Turned), hits += count(w, EventKind::Hit, 1);
    }
    CHECK(head ? hits > 0 : turned > 0 && hits == 0);
    CHECK((w.fighters()[0].health < w.most(w.fighters()[0])) == head);
  }
}
TEST(coil, a_sprint_costs_size) {
  Rig r(flat(), first("vorago"), 1, {-12, 0}, Brain::Dummy, {12, 8});
  r.in.aim = {12, 0};
  r.step(30);
  const float before = r.me().bulk, usual = glm::length(r.me().vel);
  r.in.hold[Dash] = true;
  r.step(30);
  CHECK(r.me().sprinting && glm::length(r.me().vel) > usual * 1.4f && r.me().bulk < before);
  const_cast<Fighter&>(r.me()).bulk = 0;
  r.step(2);
  CHECK(!r.me().sprinting || r.me().bulk > 0);
  r.in.hold[Dash] = false;
  r.step(2);
  CHECK(!r.me().sprinting);
}
TEST(coil, undertow_reaches_farther_when_it_is_long) {
  for (const bool large : {false, true}) for (const float far : {3.4f, 8.4f}) {        // it crawls on while it pulls
    Rig r(flat(), first("vorago"), 1, {-10, 0}, Brain::Dummy, {-10 + far + .4f, 0});
    if (large) const_cast<Fighter&>(r.me()).bulk = r.w.def(0).coil.most;
    r.in.aim = {12, 0};
    r.tap(Skill2);
    r.step(50);
    const bool dragged = glm::distance(r.w.flesh(r.me(), r.foe().pos), r.foe().pos) < 1.2f;
    CHECK(dragged == (large || far < 5));
  }
}
TEST(coil, whoever_is_dragged_meets_the_body) {
  Rig r(flat(), first("vorago"), 1, {0, 0}, Brain::Dummy, {0, 4.4f});
  const_cast<Fighter&>(r.me()).bulk = 50;
  for (int i = 0; i < 160; ++i) r.in.aim = r.me().pos + dirOf(r.me().facing + 1.2f) * 5.f, r.step();      // a ring around itself
  const int before = r.hits;
  r.tap(Skill2);
  r.step(48);
  CHECK(r.hits > before);
}
TEST(coil, whoever_was_hurt_gets_across) {
  World w(flat(), first("vorago"), 5);
  w.addFighter(0, 0, Brain::Human, {-9, 0}), w.addFighter(1, 1, Brain::Human, {-2, 2});
  const_cast<Fighter&>(w.fighters()[0]).bulk = w.def(0).coil.most;
  Input in[2];
  in[0].aim = {14, 0};
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  int hits = 0;
  for (int i = 0; i < 200 && w.fighters()[1].pos.y > -1.6f; ++i) {
    if (w.fighters()[0].pos.x > 1) in[1].move = {0, -1};
    w.step(in, 2), hits += count(w, EventKind::Hit, 0);
  }
  CHECK(w.fighters()[1].pos.y <= -1.6f && hits == 1);
}
TEST(coil, the_head_is_soft) {
  for (const float soft : {0.f, .5f}) {
    auto defs = first("vorago");
    defs[0].coil.soft = soft;
    World w(flat(), defs, 5);
    w.addFighter(0, 0, Brain::Human, {-4, 0}), w.addFighter(1, 1, Brain::Human, {1, 0});
    Input in[2];
    in[0].aim = {12, 0};
    for (int i = 0; i < 300 && w.fighters()[0].health == w.most(w.fighters()[0]); ++i) in[1].aim = w.fighters()[0].pos, in[1].hold[Attack] = i % 8 == 0, w.step(in, 2);
    static float usual = 0;
    const float lost = w.most(w.fighters()[0]) - w.fighters()[0].health;
    CHECK(lost > 0);
    if (soft > 0) NEAR(lost, usual * 1.5f, .02); else usual = lost;
  }
}
TEST(coil, the_whole_long_head_can_be_hit) {
  World w(flat(), first("vorago"), 5);
  w.addFighter(0, 0, Brain::Human, {-8, 0}), w.addFighter(1, 1, Brain::Human, {8, 0});
  w.step(nullptr, 0);
  Fighter& f = const_cast<Fighter&>(w.fighters()[0]);
  for (const float size : {0.f, w.def(0).coil.most}) {
    f.bulk = size;
    const World::Skull s = w.skull(f);
    const CoilDef& c = w.def(0).coil;
    NEAR(glm::distance(s.front, f.pos), c.at(c.ahead, size), .01);
    NEAR(glm::distance(s.back, f.pos), c.at(c.behind, size), .01);
    const glm::vec2 way = dirOf(f.facing), side{-way.y, way.x};
    float at = 0;
    CHECK(w.brushes(s.front + side * 3.f, s.front - side * 3.f, .1f, f, at));           // across the snout, far in front of where it stands
    CHECK(w.brushes(s.back + side * 3.f, s.back - side * 3.f, .1f, f, at));
    CHECK(!w.brushes(s.front + way * .6f + side * 3.f, s.front + way * .6f - side * 3.f, .1f, f, at));
    const glm::vec2 by = side * (c.at(c.head, size) * .82f + .1f);
    CHECK(!w.brushes(s.front + by - way * .05f, s.front + by + way, .1f, f, at));        // the snout is narrower than the cheeks
    CHECK(w.brushes(f.pos + by - way * .1f, f.pos + by + way * .1f, .1f, f, at));
    CHECK(c.at(c.head, size) <= w.thickness(f) + .025f);                                 // no wider than the body
  }
}
TEST(coil, carapace_shuts_the_head) {
  World w(flat(), first("vorago"), 5);
  w.addFighter(0, 0, Brain::Human, {-8, -3}), w.addFighter(1, 1, Brain::Human, {-2, 1});
  Input in[2];
  in[0].aim = {12, -3};
  while (w.phase() == Phase::Countdown) w.step(in, 2);
  int turned = 0, hits = 0;
  for (int i = 0; i < 70; ++i) {
    const Fighter& f = w.fighters()[0];
    in[0].hold[Skill3] = i < 3;
    in[1].aim = f.pos + f.vel * .3f, in[1].hold[Skill] = i % 2;
    w.step(in, 2), turned += count(w, EventKind::Turned), hits += count(w, EventKind::Hit, 1);
  }
  CHECK(turned > 0 && hits == 0 && w.fighters()[0].hood > 0);
  for (int i = 0; i < 60; ++i) w.step(in, 2);
  CHECK(w.fighters()[0].hood == 0 && w.fighters()[0].invulnerable <= 0);
  Rig r(flat(), first("vorago"), 1, {-3, 0}, Brain::Dummy, {-.6f, 0});      // straight into somebody, head first
  r.in.aim = {12, 0};
  r.tap(Skill3);
  r.step(30);
  CHECK(r.hits >= 1);
}
TEST(coil, a_storm_carries_everybody_one_way) {
  for (const float far : {15.f, 26.f}) {
    Rig r(flat(), first("vorago"), 1, {-13, 0}, Brain::Human, {-13 + far, 0});
    r.step(60 * 21);
    const_cast<Fighter&>(r.me()).pos = {-13, 0}, const_cast<Fighter&>(r.me()).facing = 0;
    const vec2 before = r.foe().pos;
    r.in.aim = r.me().pos + vec2(0, 6);
    r.tap(Ult);
    r.step(75);
    const vec2 went = r.foe().pos - before;
    CHECK(far < 20 ? went.y > 2 && std::abs(went.x) < .5f : glm::length(went) < .5f);
    CHECK(r.me().storm > 3);
    if (far > 20) continue;
    const int hits = r.hits;                                     // until it stands against the edge of the arena
    r.step(60 * 4 + 30);
    CHECK(r.hits - hits >= 2 && r.me().storm == 0);
  }
}
TEST(coil, is_part_of_a_saved_world) {
  Rig r(flat(), first("vorago"), 1, {-8, 0}, Brain::Dummy, {2, 1});
  r.in.aim = {12, 0}, r.in.hold[Dash] = true;
  r.step(45);
  r.tap(Skill2);
  World other(flat(), first("vorago"), 7);
  other.addFighter(0, 0, Brain::Human, {-8, 0}), other.addFighter(1, 1, Brain::Dummy, {2, 1});
  CHECK(other.load(r.w.save()) && other.checksum() == r.w.checksum());
  for (int i = 0; i < 120; ++i) r.w.step(r.in), other.step(r.in);
  CHECK(other.checksum() == r.w.checksum());
}
TEST(coil, bad_coils) {
  const std::string good = slurp(VOR_ASSETS "/characters/vorago.json");
  const auto with = [&](const std::string& a, const std::string& b) {
    std::string s = good;
    const size_t at = s.find(a);
    CHECK(at != std::string::npos);
    return at == std::string::npos ? s : s.replace(at, a.size(), b);
  };
  rejects(true, with("\"length\": [2.6, 26]", "\"length\": [4]"), "length");
  rejects(true, with("\"kind\": \"sprint\"", "\"kind\": \"aid\""), "dash");
  rejects(true, with("\"coil\": {", "\"coli\": {"), "coli");
}

// Groups of wild creatures in the arena.
struct Wild {
  static std::vector<CharacterDef> defs() {
    CharacterDef crab = brawler();
    crab.id = "crab", crab.hidden = true, crab.health = 20;
    crab.abilities[Skill] = crab.abilities[Dash] = {};
    crab.abilities[Attack].effects[0].damage = 2;
    crab.summon.life = 3600, crab.summon.enter = .5f, crab.summon.gold = 50;
    CharacterDef c = brawler();
    c.abilities[Attack].effects[0].damage = 30;
    return {c, crab};
  }
  static ArenaDef field() { ArenaDef a = flat(); a.camps = {{{0, 7}, {"crab", "crab"}, {}}}; return a; }
  World w;
  std::vector<Input> in{2};
  int earned = 0, shown = 0, dealt = 0;
  Wild(Market m = Market::Rounds, bool on = true, vec2 at = {0, 4.6f}) : w(field(), defs(), 3, shelf()) {
    w.market(m), w.camps(on);
    w.addFighter(0, 0, Brain::Human, at), w.addFighter(0, 1, Brain::Dummy, {10, -8});
    w.seat();
    in.resize(w.fighters().size());
    for (int i = 0; i < 1200 && w.phase() != Phase::Fighting; ++i) {
      in[0].order = w.phase() == Phase::Shop && i % 2 && !w.fighters()[0].done ? kDone : uint8_t(0);
      w.step(in.data(), in.size());
    }
    in[0].order = 0;
  }
  void step(float seconds) {
    for (int i = int(std::lround(seconds / World::kStep)); i-- > 0;) {
      w.step(in.data(), in.size());
      for (const Event& e : w.events()) {
        if (e.kind == EventKind::Earned) earned += int(e.amount);
        shown += e.kind == EventKind::Summoned, dealt += e.kind == EventKind::Hit && e.other == 0;
      }
    }
  }
  const Fighter& me() const { return w.fighters()[0]; }
  const Fighter& crab(int i) const { return w.fighters()[size_t(2 + i)]; }
  bool alive(int i) const { return crab(i).act != Act::Dead; }
  // Strikes at whichever is left until both are gone.
  void clear() {
    for (int i = 0; i < 1200 && (alive(0) || alive(1)); ++i) {
      const vec2 to = crab(alive(0) ? 0 : 1).pos;
      in[0].aim = to, in[0].hold[Attack] = glm::distance(to, me().pos) < 2, in[0].move = glm::distance(to, me().pos) > 1.4f ? glm::normalize(to - me().pos) : vec2(0);
      step(World::kStep);
    }
    in[0] = {};
  }
};
TEST(camps, appear_and_can_be_turned_off) {
  Wild on, off(Market::Rounds, false);
  CHECK(on.w.fighters().size() == 4 && off.w.fighters().size() == 2);
  CHECK(!on.alive(0));
  on.step(2.5f);
  CHECK(on.alive(0) && on.alive(1) && on.shown == 2);
  CHECK(on.crab(0).wild() && !on.me().wild() && on.crab(0).owner < 0);
}
TEST(camps, leave_people_alone_who_keep_away) {
  Wild r(Market::Rounds, true, {-8, -8});
  r.step(12);
  CHECK(r.dealt == 0 && glm::distance(r.crab(0).pos, vec2(0, 7)) < 3.5f);
}
TEST(camps, fight_back_together) {
  Wild r;
  r.step(9);
  CHECK(r.dealt >= 4);
}
TEST(camps, pay_whoever_kills_them_and_come_back) {
  Wild r;
  r.step(2.5f);
  const int before = r.me().gold;
  r.clear();
  CHECK(!r.alive(0) && !r.alive(1));
  CHECK(r.earned == 100);
  NEAR(r.me().gold, before + 100, 0);
  CHECK(r.w.phase() == Phase::Fighting);                // they don't count for the round
  r.step(World::kCampReturn - 3);
  CHECK(!r.alive(0) && !r.alive(1));
  r.step(6);
  CHECK(r.alive(0) && r.alive(1) && r.crab(0).health == 20);
}
TEST(camps, heal_where_gold_is_worth_nothing) {
  Wild r(Market::Draft);
  r.step(9);
  const float hurt = r.me().health;
  CHECK(hurt < r.w.most(r.me()));
  r.clear();
  CHECK(r.earned == 0 && r.me().gold == 0);
  CHECK(r.me().health > hurt);
}
TEST(camps, are_part_of_a_saved_world) {
  Wild a;
  a.step(4);
  const std::vector<uint8_t> bytes = a.w.save();
  Wild b;
  CHECK(b.w.load(bytes));
  b.in = a.in;
  a.step(5), b.step(5);
  CHECK(a.w.checksum() == b.w.checksum());
}
// ---- crates with a little gold
struct Boxes {
  static ArenaDef field() { ArenaDef a = flat(); a.crates = {3, 4, 5}; return a; }
  World w;
  std::vector<Input> in{2};
  int earned = 0, smashed = 0;
  Boxes(Market m = Market::Rounds, bool on = true, uint32_t seed = 3, std::vector<CharacterDef> who = Wild::defs()) : w(field(), std::move(who), seed, shelf()) {
    w.market(m), w.crates(on);
    w.addFighter(0, 0, Brain::Human, {-9, 0}), w.addFighter(0, 1, Brain::Human, {9, 0});
    w.seat();
    fight();
  }
  void fight() {
    for (int i = 0; i < 1200 && w.phase() != Phase::Fighting; ++i) {
      for (size_t k = 0; k < 2; ++k) in[k].order = w.phase() == Phase::Shop && i % 2 && !w.fighters()[k].done ? kDone : uint8_t(0);
      w.step(in.data(), in.size());
    }
    in[0].order = in[1].order = 0;
  }
  void step() {
    w.step(in.data(), in.size());
    for (const Event& e : w.events()) {
      if (e.kind == EventKind::Earned) earned += int(e.amount);
      smashed += e.kind == EventKind::Smashed;
    }
  }
  const Fighter& me() const { return w.fighters()[0]; }
  // Walks to the closest one and strikes until it breaks. Returns what was in it.
  int open() {
    const Crate* c = &w.boxes().front();
    for (const Crate& o : w.boxes()) if (glm::distance(o.pos, me().pos) < glm::distance(c->pos, me().pos)) c = &o;
    const vec2 at = c->pos;
    const int gold = c->gold, before = smashed;
    for (int i = 0; i < 900 && smashed == before; ++i) {
      const vec2 to = at - me().pos;
      in[0].aim = at, in[0].hold[Attack] = glm::length(to) < 1.7f, in[0].move = glm::length(to) > 1.3f ? glm::normalize(to) : vec2(0);
      step();
    }
    in[0] = {};
    return gold;
  }
};
TEST(crates, lie_where_nobody_is_and_differ_from_match_to_match) {
  Boxes a, b(Market::Rounds, true, 4), off(Market::Rounds, false);
  CHECK(a.w.boxes().size() == 3 && off.w.boxes().empty());
  CHECK(a.w.boxes()[0].pos != b.w.boxes()[0].pos);
  for (const Crate& c : a.w.boxes()) {
    for (const Fighter& f : a.w.fighters()) CHECK(glm::distance(f.home, c.pos) >= 3.5f);
    CHECK(c.gold >= 15 && c.gold <= 30);
  }
}
TEST(crates, pay_whoever_breaks_them) {
  Boxes r;
  const int before = r.me().gold, gold = r.open();
  CHECK(r.smashed == 1 && r.earned == gold && r.me().gold == before + gold);
  r.step();
  CHECK(r.w.boxes().size() == 2 && r.w.built().size() == 2);
}
TEST(crates, heal_in_a_draft) {
  Boxes r(Market::Draft);
  r.open();
  CHECK(r.smashed == 1 && r.earned == 0 && r.me().gold == 0);
}
TEST(crates, hold_up_feet_but_no_sight) {
  Boxes r;
  const vec2 at = r.w.boxes()[0].pos;
  CHECK(!r.w.roomFor(at, .3f) && r.w.clearSight(at - vec2(1, 0), at + vec2(1, 0)) && !r.w.blocked(at - vec2(1, 0), at + vec2(1, 0), .1f));
}
TEST(crates, keep_coming_but_never_next_to_anybody) {
  Boxes r;
  const auto known = r.w.boxes();
  for (int i = 0; i < 60 * 30; ++i) r.step();
  CHECK(r.w.boxes().size() <= 4);
  for (const Crate& c : r.w.boxes()) if (c.id >= int(known.size())) for (const Fighter& f : r.w.fighters()) CHECK(glm::distance(f.pos, c.pos) >= 11);
}
TEST(crates, break_from_shots_and_explosions) {
  for (const bool bomb : {false, true}) {
    CharacterDef c = brawler();
    Effect& e = c.abilities[Attack].effects[0];
    e.kind = EffectKind::Projectile, e.speed = 20, e.range = 14, e.radius = .15f, e.damage = 4, e.type = DamageType::Physical;
    if (bomb) e.kind = EffectKind::Lob, e.radius = 1.5f, e.speed = 8;
    Boxes r(Market::Rounds, true, 3, {c, c});
    const vec2 at = r.w.boxes()[0].pos;
    r.in[0].aim = at;
    for (int i = 0; i < 900 && !r.smashed; ++i) {
      const vec2 to = at - r.me().pos;
      r.in[0].hold[Attack] = glm::length(to) < 6, r.in[0].move = glm::length(to) > 5 ? glm::normalize(to) : vec2(0);
      r.step();
    }
    CHECK(r.smashed == 1);
  }
}
TEST(crates, go_on_alike_after_loading) {
  Boxes a;
  a.open();
  const std::vector<uint8_t> bytes = a.w.save();
  Boxes b;
  CHECK(b.w.load(bytes));
  CHECK(b.w.built().size() == a.w.built().size());
  for (int i = 0; i < 600; ++i) a.step(), b.step();
  CHECK(a.w.checksum() == b.w.checksum());
}
// ---- the prize in the middle, and calls between teammates
struct Middle {
  static ArenaDef field() { ArenaDef a = flat(); a.prize = {{0, 0}, 3, 1, 4, 20, 400}; return a; }
  World w;
  std::vector<Input> in;
  int promised = 0, there = 0, claimed = -1, earned = 0, pinged = -1;
  vec2 pingedAt{0};
  Middle(std::vector<std::pair<vec2, int>> who, Market m = Market::Rounds, Brain others = Brain::Human) : w(field(), Wild::defs(), 3, shelf()) {
    w.market(m), w.prizes(true), w.playTo(3, 300);
    for (size_t i = 0; i < who.size(); ++i) w.addFighter(0, who[i].second, i ? others : Brain::Human, who[i].first);
    w.seat();
    in.resize(who.size());
    for (int i = 0; i < 4000 && w.phase() != Phase::Fighting; ++i) {
      for (size_t f = 0; f < in.size(); ++f) in[f].order = w.phase() == Phase::Shop && i % 2 && !w.fighters()[f].done ? kDone : uint8_t(0);
      w.step(in.data(), in.size());
    }
    for (Input& i : in) i.order = 0;
  }
  void step(float seconds) {
    for (int i = int(std::lround(seconds / World::kStep)); i-- > 0;) {
      w.step(in.data(), in.size());
      for (const Event& e : w.events()) {
        promised += e.kind == EventKind::Promised, there += e.kind == EventKind::Prized;
        if (e.kind == EventKind::Claimed) claimed = e.fighter;
        if (e.kind == EventKind::Earned) earned += int(e.amount);
        if (e.kind == EventKind::Pinged) pinged = e.fighter, pingedAt = e.pos;
      }
    }
  }
  const Fighter& at(int i) const { return w.fighters()[size_t(i)]; }
};
TEST(prize, comes_on_time_and_goes_to_whoever_stands_there) {
  Middle r({{{1, 0}, 0}, {{8, 0}, 1}});
  r.step(3.5f);
  CHECK(r.there == 0 && r.w.prize().kind == Prize::None);
  r.step(1);
  CHECK(r.there == 1 && r.w.prize().kind == Prize::Hoard);
  const int before = r.at(0).gold;
  r.step(2);
  CHECK(r.claimed < 0);
  r.step(1);
  CHECK(r.claimed == 0 && r.w.prize().kind == Prize::None && r.earned == 400);
  NEAR(r.at(0).gold, before + 400, 0);
  r.step(8);                                       // the first one came too early to be announced, the next one comes after 24
  CHECK(r.promised == 0);
  r.step(9);
  CHECK(r.promised == 1 && r.there == 2);
}
TEST(prize, waits_while_two_fight_over_it) {
  Middle r({{{1, 0}, 0}, {{-1, 0}, 1}});
  r.step(12);
  CHECK(r.there == 1 && r.claimed < 0);
  r.in[1].move = {-1, 0};
  r.step(5);
  CHECK(r.claimed == 0);
}
TEST(prize, heals_where_gold_is_worth_nothing) {
  Middle r({{{1, 0}, 0}, {{8, 0}, 1}}, Market::Draft);
  const_cast<Fighter&>(r.at(0)).health = 30;
  r.step(8);
  CHECK(r.claimed == 0 && r.earned == 0 && r.at(0).health > 45);
}
TEST(prize, pays_the_whole_team) {
  Middle r({{{1, 0}, 0}, {{8, 0}, 1}, {{-8, 0}, 0}});
  r.step(8);
  CHECK(r.claimed == 0 && r.earned == 600);
}
TEST(prize, belongs_to_a_saved_match) {
  Middle a({{{1, 0}, 0}, {{8, 0}, 1}}), b({{{1, 0}, 0}, {{8, 0}, 1}});
  a.step(5);
  CHECK(b.w.load(a.w.save()));
  a.step(6), b.step(6);
  CHECK(a.w.checksum() == b.w.checksum() && b.claimed == 0);
}
TEST(prize, is_not_put_where_the_hunger_is) {
  int all = 0, lost = 0;
  for (int limit : {30, 45, 60, 80, 110}) {
    Middle r({{{9, 7}, 0}, {{-9, -7}, 1}}, Market::Rounds, Brain::Dummy);
    r.w.playTo(3, float(limit));
    bool lay = false, gone = false;
    for (int i = 0; i < limit * 60 && r.w.phase() == Phase::Fighting; ++i) {
      r.step(World::kStep);
      const bool lies = r.w.prize().kind != Prize::None;
      CHECK(!lies || !lay || !r.w.outside({0, 0}) || !gone);      // it goes with the step after
      gone = r.w.outside({0, 0});
      lost += lay && !lies;
      lay = lies;
    }
    CHECK(r.there <= r.promised + 1 && r.promised - r.there <= 1);
    all += r.there;
  }
  CHECK(all >= 8 && lost > 0);
}
TEST(prize, calls_reach_the_bots_of_the_team) {
  Middle r({{{-9, -7}, 0}, {{9, 7}, 1}, {{-8, 6}, 0}, {{9, 5}, 1}}, Market::Draft, Brain::Bot);
  for (int i : {1, 3}) const_cast<Fighter&>(r.at(i)).stunned = 100;
  r.in[0].order = kHelpMe;
  r.step(.1f);
  CHECK(r.pinged == 0 && glm::distance(r.pingedAt, r.at(0).pos) < .5f);
  r.step(2.4f);
  CHECK(glm::distance(r.at(2).pos, r.at(0).pos) < 5);
}
// ---- a ship that sees the world flat, and its hangar
Rig ship(vec2 me, Brain foe, vec2 at, ArenaDef a = flat()) {
  Rig r(std::move(a), first("fulmar"), 1, me, foe, at);
  return r;
}
void restless(Rig& r, float health = 1000) { const_cast<Fighter&>(r.foe()).health = health; }
// Out of the world, as if the wait were over.
void dock(Rig& r) {
  const_cast<Fighter&>(r.me()).cooldown[Ult] = 0;
  r.step(5), r.tap(Ult);
  for (int i = 0; i < 60 && r.me().bay == Bay::Out; ++i) r.step();
  CHECK(r.me().bay == Bay::Choosing);
}
int refit(const World& w, const char* id) { const auto& all = w.def(0).hangar.refits; for (size_t i = 0; i < all.size(); ++i) if (all[i].id == id) return int(i); return -1; }
void install(Rig& r, const char* id) {
  dock(r);
  Fighter& f = const_cast<Fighter&>(r.me());
  f.refits[1] = uint8_t(refit(r.w, id));
  r.step(30), r.tap(Skill2);
  CHECK(r.me().bay == Bay::Placing);
  r.in.aim = r.me().pos;
  r.step(30), r.tap(Attack), r.step(60);
  CHECK(r.me().bay == Bay::Out && r.me().fitted[refit(r.w, id)] == 1);
}
TEST(hangar, the_nose_never_turns_by_itself) {
  Rig r = ship({0, 0}, Brain::Dummy, {8, 0});
  r.step(20);
  for (const vec2 aim : {vec2(.2f, 5), vec2(3, 9), vec2(1, -7), vec2(-2, 6), vec2(-6, 0), vec2(.1f, 0)}) {      // the pointer has no say in it, and neither has the way it flies
    r.in.aim = r.me().pos + aim, r.in.move = {aim.x > 0 ? .3f : -.3f, aim.y > 0 ? 1.f : -1.f};
    r.step(20);
    CHECK(r.me().nose == 0 && std::abs(r.me().facing - kPi / 2) < 1e-3f);
  }
  r.in.move = {0, 0}, r.step(20), const_cast<Fighter&>(r.me()).pos = {0, 0};
  r.in.aim = vec2(2, 8), r.in.hold[Attack] = true;       // whatever is above or below isn't hit
  bool straight = true;
  for (int i = 0; i < 40; ++i) { r.step(); for (const Projectile& p : r.w.projectiles()) straight &= std::abs(p.vel.y) < 1e-3f && p.vel.x > 0; }
  CHECK(straight && r.hits > 4);
  r.in.hold[Attack] = false, r.step(60);
  r.in.aim = r.me().pos + vec2(3, 6), r.tap(Skill), r.step(12);        // while the rocket goes where the pointer is
  CHECK(r.w.projectiles().size() == 1);
  if (!r.w.projectiles().empty()) NEAR(r.w.projectiles()[0].vel.x / r.w.projectiles()[0].vel.y, .5, .02);
}
TEST(hangar, a_button_turns_the_nose_by_a_quarter) {
  Rig r = ship({0, 0}, Brain::Dummy, {0, -6});
  const auto turn = [&](int by) { r.in.turn = by, r.step(), r.in.turn = 0, r.step(15); };
  r.in.aim = {5, 1}, r.step(10);
  const vec2 round[] = {{0, -1}, {-1, 0}, {0, 1}, {1, 0}};
  for (const vec2 d : round) { turn(1); CHECK(glm::distance(dirOf(r.me().facing), d) < .01f && glm::distance(r.me().ahead(), d) < 1e-6f); }
  turn(1);
  r.in.aim = {-5, 1}, r.step(10);                            // up it stays up, wherever the aim goes
  CHECK(glm::distance(dirOf(r.me().facing), vec2(0, -1)) < .01f);
  r.in.hold[Attack] = true, r.step(40), r.in.hold[Attack] = false;
  CHECK(r.hits > 4);
  turn(-1);                                                   // the other way round
  CHECK(glm::distance(dirOf(r.me().facing), vec2(1, 0)) < .01f);
  turn(-1), turn(-1);
  CHECK(r.me().nose == 2 && glm::distance(dirOf(r.me().facing), vec2(-1, 0)) < .01f);
}
TEST(hangar, the_guns_get_hot_and_only_rockets_run_out) {
  Rig r = ship({0, 0}, Brain::Dummy, {0, 9});
  install(r, "third_barrel"), r.step(60);
  r.in.aim = r.me().pos + vec2(5, 3), r.in.hold[Attack] = true;      // the pointer has no say in where the guns shoot
  bool straight = true, loading = false;
  int shots = 0, first = 0, seized = 0, silent = 0;
  for (int i = 0; i < 900; ++i) {
    r.step(), shots += count(r.w, EventKind::EffectFired, 0), loading |= r.me().reload > 0;
    silent += r.me().seized && count(r.w, EventKind::CastStart) > 0, seized += count(r.w, EventKind::Seized);
    if (seized == 0) ++first;
    for (const Projectile& p : r.w.projectiles()) straight &= std::abs(p.vel.y) < 1e-3f && p.vel.x > 0;
  }
  CHECK(straight && !loading && shots > 35 && r.w.ammo(r.me(), 0) == 0);
  NEAR(first / 60.f, 3, .3);                                 // too hot after three seconds, and silent for three
  CHECK(seized == 3 && silent <= seized);
  r.in.hold[Attack] = false, r.step(4 * 60);
  CHECK(r.me().heat == 0 && !r.me().seized);
  // Whoever lets go in time never gets there.
  bool hot = false;
  shots = 0;
  for (int i = 0; i < 900; ++i) r.in.hold[Attack] = i % 240 < 120, r.step(), hot |= r.me().seized, shots += count(r.w, EventKind::EffectFired, 0);
  CHECK(!hot && shots > 35);
  // Faster guns get more shots out of the same time.
  r.in.hold[Attack] = false, install(r, "hot_barrels"), r.step(4 * 60);
  const auto burst = [&] { int n = 0; r.in.hold[Attack] = true; for (int i = 0; i < 600 && !r.me().seized; ++i) r.step(), n += count(r.w, EventKind::CastStart); r.in.hold[Attack] = false, r.step(4 * 60); return n; };
  const int usual = burst();
  const_cast<Fighter&>(r.me()).fitted[refit(r.w, "hot_barrels")] = 3;
  CHECK(usual > 12 && burst() > usual + 3);
  r.in.hold[Attack] = false, r.step(30);
  const auto salvo = [&] { int n = 0; for (int i = 0; i < 4 * 60; ++i) { r.in.hold[Skill] = i % 2 == 0; r.step(); for (const Event& e : r.w.events()) n += e.kind == EventKind::CastStart && e.slot == Skill; } r.in.hold[Skill] = false; return n; };
  CHECK(r.w.charges(r.me(), Skill) == 3 && r.me().stock[Skill] == 3);
  CHECK(salvo() == 3 && r.me().stock[Skill] == 0);
  r.step(20 * 60);
  CHECK(r.me().stock[Skill] == 3);
  install(r, "spare_rocket"), const_cast<Fighter&>(r.me()).fitted[refit(r.w, "spare_rocket")] = 2, r.step(12 * 60);
  CHECK(r.w.charges(r.me(), Skill) == 5 && r.me().stock[Skill] == 5);
}
TEST(hangar, a_rocket_is_set_off_in_the_air) {
  Rig r = ship({-6, 0}, Brain::Dummy, {1, 2.6f});
  r.in.aim = {6, 0};
  r.tap(Skill3), r.step(5);
  CHECK(r.casts == 0 && r.me().cooldown[Skill3] == 0);       // there is nothing to set off, and that costs nothing
  r.step(60);
  r.tap(Skill);
  for (int i = 0; i < 200 && (r.w.projectiles().empty() || r.w.projectiles()[0].pos.x < .8f); ++i) r.step();
  CHECK(r.hits == 0);
  const float before = r.foe().health;
  r.tap(Skill3), r.step(6);
  CHECK(r.hits == 1 && r.w.projectiles().empty() && r.me().cooldown[Skill3] > 4);
  NEAR(before - r.foe().health, 22, .1);
}
TEST(hangar, the_storm_pushes_and_turns_shots_back) {
  Rig r = ship({8, 0}, Brain::Human, {10, 1});
  r.in.aim = {13, 0};
  const float before = r.foe().health;
  r.step(5), r.tap(Skill2), r.step(30);
  CHECK(r.me().storm > 1 && r.me().ward > 1 && r.foe().pos.x > 12 && std::abs(r.foe().pos.y - 1) < .01f);
  NEAR(r.me().pos.x, 8, .01);                                // the wind doesn't carry its own ship
  CHECK(r.hits == 0);
  r.step(100);
  CHECK(r.hits >= 2 && before - r.foe().health >= 6 && r.me().storm == 0);
  // Shots come back while it blows.
  Rig s(flat(), {first("fulmar")[0], first("strafe")[0]}, 1, {0, 0}, Brain::Human, {5, 0});
  Input all[2];
  all[0].aim = {6, 0}, all[1].aim = {-6, 0};
  all[0].hold[Skill2] = true, s.w.step(all, 2), all[0].hold[Skill2] = false;
  int back = 0;
  float worst = s.me().health;
  for (int i = 0; i < 100; ++i) { all[1].hold[Attack] = true; s.w.step(all, 2); back += count(s.w, EventKind::Reflected), worst = std::min(worst, s.me().health); }
  CHECK(back > 3 && worst == s.me().health && worst == s.w.most(s.me()));
}
TEST(hangar, out_of_the_world_and_back) {
  Rig r = ship({-6, 0}, Brain::Dummy, {4, 0});
  dock(r);
  CHECK(!r.w.canSee(r.foe(), r.me()) && !r.w.canSee(r.me(), r.foe()) && r.me().aloft());
  for (int i = 0; i < kOffered; ++i) CHECK(r.me().refits[i] != kNoCard && r.me().refits[i] != r.me().refits[(i + 1) % kOffered]);
  r.step(30), r.in.move = {1, 0}, r.step(10);
  CHECK(r.me().refit == 1);                                  // held only counts once
  r.in.move = {0, 0}, r.step(2), r.in.refit = 3, r.step(2);
  CHECK(r.me().refit == 2);
  const uint8_t which = r.me().refits[2];
  r.tap(Attack);
  CHECK(r.me().bay == Bay::Placing && r.me().fitted[which] == 1);
  const vec2 left = r.me().pos;
  r.in.refit = 0, r.in.aim = {9, 5}, r.step(30);             // farther than it can come back
  const float reach = r.w.def(0).hangar.reach;
  NEAR(glm::distance(r.me().landing, left), reach, .01);
  const vec2 there = left + glm::normalize(vec2(9, 5) - left) * reach;
  r.tap(Attack);
  CHECK(r.me().bay == Bay::Arriving && glm::distance(r.me().pos, there) < .1f && count(r.w, EventKind::Inbound) == 1 && r.me().invulnerable > 0);
  int took = 0;
  for (; took < 200 && r.me().bay != Bay::Out; ++took) r.step();
  NEAR(took / 60.f, .8, .05);
  CHECK(!r.me().aloft() && !r.me().up() && r.me().cooldown[Ult] > 25 && r.w.canSee(r.foe(), r.me()));
  // Whoever does nothing gets the marked one, and comes back where it was.
  dock(r);
  for (took = 0; took < 900 && r.me().bay != Bay::Out; ++took) r.step();
  NEAR(took / 60.f, 7 + 3 + .8, .2);
  int fitted = 0;
  for (const uint8_t n : r.me().fitted) fitted += n;
  CHECK(fitted == 2 && glm::distance(r.me().pos, there) < .2f);
}
TEST(hangar, refits_do_what_they_say) {
  Rig r = ship({-6, 0}, Brain::Dummy, {4, 0});
  const float health = r.w.most(r.me());
  install(r, "plating");
  NEAR(r.w.most(r.me()), health + 18, .01);
  NEAR(r.me().health, health + 18, .01);
  install(r, "third_barrel");
  r.in.aim = {6, 0}, r.step(70), r.tap(Attack), r.step(2);
  CHECK(r.w.projectiles().size() == 3);
  // Its rocket bends just enough for a near miss, and not for a bad shot.
  const auto rocket = [&](float off) { r.step(6 * 60), r.in.aim = r.me().pos + vec2(10, off), r.tap(Skill), r.hits = 0, r.step(110); return r.hits; };
  CHECK(rocket(1.3f) == 0);
  install(r, "seeker_head");
  CHECK(rocket(1.3f) == 1 && rocket(4) == 0);
  install(r, "swarm_rack");
  CHECK(r.w.ability(r.me(), Skill3).id == "swarm_rack" && r.w.ready(r.me(), Skill3));
  install(r, "cluster_boom");
  CHECK(r.w.ability(r.me(), Skill3).id == "cluster_boom" && r.me().fitted[refit(r.w, "swarm_rack")] == 0);
  r.step(200), r.in.aim = r.me().pos + vec2(0, 6), r.tap(Skill), r.step(20), r.tap(Skill3), r.step(6);
  CHECK(r.w.projectiles().size() == 8);
  // They stay for the match, and the next round begins with them.
  const_cast<Fighter&>(r.me()).health = 50;
  r.w.restart(), r.step(5);
  CHECK(r.me().fitted[refit(r.w, "plating")] == 1 && r.w.ability(r.me(), Skill3).id == "cluster_boom" && r.me().health == health + 18);
}
TEST(hangar, bots_use_what_is_built_in) {
  ArenaDef ruins;
  std::string err;
  if (!loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err)) return;
  const auto defs = shipped();
  for (const char* id : {"swarm_rack", "sun_lance", "cluster_boom"}) {
    int used = 0, struck = 0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
      World w(ruins, defs, seed);
      w.addFighter(26, 0, Brain::Bot, ruins.spawns[0]), w.addFighter(0, 1, Brain::Bot, ruins.spawns[1]);
      const auto& all = defs[26].hangar.refits;
      Fighter& f = const_cast<Fighter&>(w.fighters()[0]);
      for (size_t i = 0; i < all.size(); ++i) if (all[i].id == id) f.fitted[i] = 1, f.pick[Skill3] = uint8_t(all[i].pick);
      for (int i = 0; i < 60 * 60 && w.phase() != Phase::RoundOver; ++i) {
        w.step({});
        for (const Event& e : w.events()) if (e.fighter == 0 && e.slot == Skill3) used += e.kind == EventKind::CastStart, struck += e.kind == EventKind::Hit;
      }
    }
    std::printf("  %s: used %d times, struck %d\n", id, used, struck);
    CHECK(used > 0 && struck > 0);
  }
}
TEST(hangar, damage_makes_it_ready_sooner) {
  Rig r = ship({0, 0}, Brain::Dummy, {4, 0});
  r.step(60 * 16);
  Fighter& me = const_cast<Fighter&>(r.me());
  me.cooldown[Ult] = 20;
  r.in.aim = {6, 0};
  const float before = r.foe().health;
  r.in.hold[Attack] = true, r.step(60), r.in.hold[Attack] = false;
  const float dealt = before - r.foe().health;
  CHECK(dealt > 8);
  NEAR(me.cooldown[Ult], 19 - .1f * dealt, .1);
}
TEST(hangar, belongs_to_a_saved_world) {
  Rig a = ship({-6, 0}, Brain::Dummy, {4, 0});
  install(a, "twin_rack");
  dock(a);
  Rig b = ship({-6, 0}, Brain::Dummy, {4, 0});
  CHECK(b.w.load(a.w.save()));
  b.in = a.in;
  a.step(700), b.step(700);
  CHECK(a.w.checksum() == b.w.checksum() && a.me().bay == Bay::Out);
}
}  // namespace

// ---- a swarm
struct Swarm : Rig {
  static std::vector<CharacterDef> who() {
    std::vector<CharacterDef> c(3);
    std::string err;
    CHECK(loadCharacter(VOR_ASSETS "/characters/vesna.json", c[0], err));
    c[1] = brawler(), c[1].health = 1000;
    CHECK(loadCharacter(VOR_ASSETS "/characters/vesna_fly.json", c[2], err));
    CHECK(link(c, err));
    if (!err.empty()) std::printf("  %s\n", err.c_str());
    for (AbilityDef& a : c[0].abilities) a.warmup = 0;
    return c;
  }
  std::vector<Event> seen;
  explicit Swarm(vec2 foe = {6, 0}, Brain brain = Brain::Dummy, ArenaDef a = flat()) : Rig(std::move(a), who(), 1, {0, 0}, brain, foe) {}
  void step(int n = 1) { while (n-- > 0) Rig::step(), seen.insert(seen.end(), w.events().begin(), w.events().end()); }
  void tap(int slot) { in.hold[slot] = true; step(); in.hold[slot] = false; step(); }
  void change() { in.grow = true; step(); in.grow = false; step(); }
  int told(EventKind k) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k; })); }
  Fighter& fly(int n) { for (const Fighter& f : w.fighters()) if (f.fly && n-- == 0) return const_cast<Fighter&>(f); return const_cast<Fighter&>(w.fighters()[0]); }
  Fighter& own() { return const_cast<Fighter&>(me()); }
  void keep(int n, vec2 at) { fly(n).pos = fly(n).post = at, fly(n).kept = true, fly(n).along = false; }
};
TEST(swarm, starts_with_three_and_hatches_up_to_five) {
  Swarm r;
  CHECK(r.w.bodies(r.me()) == 3 && r.w.fighters().size() == 6);
  NEAR(r.me().body, r.w.bodyOf(r.me()), 1e-3);
  for (int n = 4; n <= 5; ++n) { r.own().cooldown[Skill2] = 0; r.tap(Skill2), r.step(40); CHECK(r.w.bodies(r.me()) == n); }
  r.own().cooldown[Skill2] = 0;
  CHECK(!r.w.ready(r.me(), Skill2));
  r.tap(Skill2), r.step(40);
  CHECK(r.w.bodies(r.me()) == 5);
  for (int i = 0; i < 4; ++i) CHECK(glm::distance(r.fly(i).pos, r.me().pos) < 2);
}
TEST(swarm, what_is_bought_reaches_every_body) {
  Swarm r;
  std::string err;
  ShopDef shop;
  CHECK(loadShop(VOR_ASSETS "/items.json", shop, err));
  World w(flat(), Swarm::who(), 1, shop);
  w.addFighter(0, 0, Brain::Human, {0, 0}), w.addFighter(1, 1, Brain::Human, {6, 0});
  w.playTo(1, 100), w.market(Market::Rounds);
  Input in[2];
  for (int i = 0; i < 600 && w.phase() != Phase::Shop; ++i) w.step(in, 2);
  CHECK(w.phase() == Phase::Shop);
  const float before = w.fighters()[0].body;
  const auto whole = [&] { for (const Fighter& f : w.fighters()) if (f.id == 0 || (f.fly && f.act != Act::Dead)) if (std::abs((f.fly ? f.health : f.body) - w.bodyOf(w.fighters()[0])) > .01f) return false; return true; };
  in[0].order = buying(shop.find("thick_hide")), w.step(in, 2), in[0].order = 0, w.step(in, 2);
  CHECK(w.fighters()[0].items[0] && w.fighters()[0].body > before && whole());
  in[0].order = selling(0), w.step(in, 2);
  CHECK(!w.fighters()[0].items[0] && std::abs(w.fighters()[0].body - before) < .01f && whole());
}
TEST(swarm, what_hurts_one_hurts_all_but_no_more_than_it_had) {
  Swarm r({1.6f, 0}, Brain::Dummy);
  const float full = r.me().health, one = r.w.bodyOf(r.me());
  r.fly(0).health = 10;
  r.keep(0, {1.6f, 1.0f}), r.keep(1, {-8, 0}), r.own().pos = {-8, 3};
  std::vector<Input> in(r.w.fighters().size());
  const_cast<Fighter&>(r.foe()).brain = Brain::Human;
  in[0] = r.in, in[1].aim = {1.6f, 1.0f}, in[1].hold[Attack] = true;
  for (int i = 0; i < 240 && r.fly(0).act != Act::Dead; ++i) r.w.step(in.data(), in.size());
  CHECK(r.fly(0).act == Act::Dead && r.w.bodies(r.me()) == 2);
  NEAR(r.me().health, full - 10, .01);                   // the blow was harder than what the fly had left
  CHECK(r.fly(1).health == one && r.me().body == one);
}
TEST(swarm, a_blast_costs_the_fly_and_nothing_else) {
  Swarm r({1.5f, 0});
  const float full = r.me().health;
  r.keep(0, {0, 5}), r.keep(1, {5, 5});
  r.step(90), r.tap(Skill), r.step(20);
  CHECK(r.hits == 0 && r.w.bodies(r.me()) == 3);         // there is time to get away
  r.step(12);
  CHECK(r.hits == 1 && lost(r) == r.w.def(r.me().def).abilities[Skill].effects.front().damage);
  CHECK(r.w.bodies(r.me()) == 2 && r.me().health == full && r.me().act != Act::Dead);
  CHECK(r.told(EventKind::Flown) == 1 && r.told(EventKind::Death) == 0);
  CHECK(glm::distance(r.me().pos, vec2(0, 5)) < .5f);    // now the one that is closer to the opponent
}
TEST(swarm, a_blast_that_goes_off_twice_takes_one_fly) {
  std::string err;
  ShopDef shop;
  CHECK(loadShop(VOR_ASSETS "/items.json", shop, err));
  for (const bool alone : {false, true}) {
    World w(flat(), Swarm::who(), 1, shop);
    w.addFighter(0, 0, Brain::Human, {0, 0}), w.addFighter(1, 1, Brain::Dummy, {1.5f, 0});
    w.market(Market::Open);
    std::vector<Input> in;
    int blasts = 0, gone = 0;
    const auto step = [&](int n) { while (n-- > 0) { in.resize(w.fighters().size()), w.step(in.data(), in.size()); for (const Event& e : w.events()) blasts += e.kind == EventKind::EffectFired && e.fx == "vesna_burst", gone += (e.kind == EventKind::Flown && e.amount > 0) || e.kind == EventKind::Fallen; } };
    step(1);
    in[0].order = buying(shop.find("car_battery")), step(1), in[0].order = imbuing(0, Skill), step(1), in[0].order = 0;
    while (w.phase() != Phase::Fighting) step(1);
    step(90);
    int n = 0;
    for (const Fighter& f : w.fighters()) if (f.fly && f.act != Act::Dead) { Fighter& o = const_cast<Fighter&>(f); if (alone) o.health = 0; else o.pos = o.post = {n++ ? 6.f : -6.f, 7.f}, o.kept = true, o.along = false; }
    step(3);
    const_cast<Fighter&>(w.fighters()[0]).cooldown[Skill2] = 1;
    const int before = w.bodies(w.fighters()[0]);
    const float foe = w.fighters()[1].health;
    blasts = gone = 0;
    in[0].hold[Skill] = true, step(1), in[0].hold[Skill] = false, step(150);
    CHECK(blasts == 2 && gone == 1);                     // it was the next fly that went up the second time, with all its health
    CHECK(w.bodies(w.fighters()[0]) == (alone ? 1 : before - 1));
    NEAR(w.bodyLeft(w.fighters()[0]), w.bodyOf(w.fighters()[0]), .01);
    CHECK(foe - w.fighters()[1].health > 20);
  }
}
TEST(swarm, no_fly_has_more_left_than_its_owner) {
  Swarm r({9, 0});
  NEAR(r.w.bodyLeft(r.me()), r.w.bodyOf(r.me()), 1e-3);
  r.own().health = 3;
  CHECK(r.w.bodyLeft(r.me()) == 3 && r.w.bodyLeft(r.fly(0)) == 3);
  r.fly(0).health = 2;
  CHECK(r.w.bodyLeft(r.fly(0)) == 2 && r.w.bodyLeft(r.fly(1)) == 3);
}
TEST(swarm, changes_to_the_fly_close_to_the_closest_opponent) {
  Swarm r({6, 0});
  r.keep(0, {-6, 0}), r.keep(1, {4.5f, 1});
  r.step(2), r.change();
  CHECK(glm::distance(r.me().pos, vec2(4.5f, 1)) < .3f);
  CHECK(r.w.bodies(r.me()) == 3);
  r.change();                                            // again at once: not back to where it came from
  CHECK(glm::distance(r.me().pos, vec2(-6, 0)) < .3f);
  r.step(120), r.change();
  CHECK(glm::distance(r.me().pos, vec2(4.5f, 1)) < .6f);
  // Nobody in view: the one next to the pointer. The choice gives nothing away.
  ArenaDef wide = flat();
  wide.half = {60, 60}, wide.walls.push_back({{25, 0}, {.5f, 50}});
  Swarm h({40, 0}, Brain::Dummy, wide);
  h.keep(0, {-15, 0}), h.keep(1, {12, 0});
  h.step(2), h.in.aim = {-14, 1}, h.change();
  CHECK(glm::distance(h.me().pos, vec2(-15, 0)) < .3f);
  h.in.turn = 1, h.step(), h.in.turn = 0, h.step();      // and one after the other with the wheel
  CHECK(h.told(EventKind::Flown) == 2);
}
TEST(swarm, everybody_gets_a_place) {
  Swarm r({9, 9});
  r.tap(Skill3), r.step(8);
  CHECK(r.me().posting > 0);
  const vec2 at[] = {{-7, 0}, {0, 7}}, was = r.me().pos;
  for (const vec2 p : at) r.in.aim = p, r.step(5), r.tap(Attack);
  CHECK(r.me().posting <= 0 && r.told(EventKind::Posted) == 2 && r.casts == 1);        // the clicks don't sting
  r.step(200);
  CHECK(glm::distance(r.fly(0).pos, at[0]) < .4f && glm::distance(r.fly(1).pos, at[1]) < .4f && glm::distance(r.me().pos, was) < .1f);
  r.in.move = {1, 0}, r.step(40), r.in.move = {0, 0};
  const vec2 here = r.me().pos;
  r.step(60), r.tap(Skill3), r.step(8), r.tap(Skill3);   // twice: on the whole map
  CHECK(r.told(EventKind::Unrolled) == 1 && r.told(EventKind::Recalled) == 0 && r.me().posting > 7 && r.me().charted);
  r.step(8), r.tap(Skill3);                              // and once more: all of them to where it is now
  CHECK(r.told(EventKind::Recalled) == 1 && r.me().posting <= 0);
  r.in.move = {0, -1}, r.step(60), r.in.move = {0, 0}, r.step(200);
  CHECK(glm::distance(r.me().pos, here) > 4 && glm::distance(r.fly(0).pos, here) < 1.5f && glm::distance(r.fly(1).pos, here) < 1.5f);      // and there they stay
  // One gets a place, the rest comes here.
  r.tap(Skill3), r.step(8), r.in.aim = {-7, 0}, r.step(5), r.tap(Attack), r.step(8), r.tap(Skill3), r.step(8), r.tap(Skill3), r.step(250);
  CHECK(glm::distance(r.fly(0).pos, at[0]) < .4f && glm::distance(r.fly(1).pos, r.me().pos) < 1.5f);
}
TEST(swarm, the_closest_one_goes_to_the_place) {
  Swarm r({9, 9});
  r.keep(0, {-5, 0}), r.keep(1, {5, 0}), r.step(30);
  r.tap(Skill3), r.step(8), r.in.aim = {7, -3};
  CHECK(r.w.toPost(r.me(), r.in.aim) == &r.fly(1) && r.w.toPost(r.me(), {-7, 2}) == &r.fly(0));
  r.step(5), r.tap(Attack), r.step(100);
  CHECK(glm::distance(r.fly(1).pos, vec2(7, -3)) < .4f && glm::distance(r.fly(0).pos, vec2(-5, 0)) < .3f);
}
TEST(swarm, a_sting_darts_at_whoever_is_nearly_pointed_at) {
  Swarm r({2.3f, 0});
  r.keep(0, {-9, 0}), r.keep(1, {-9, 4}), r.step(5);
  const vec2 was = r.me().pos;
  r.in.aim = {3, 1};                                     // a little beside
  r.in.hold[Attack] = true, r.step(), r.in.hold[Attack] = false;
  float farthest = 0;
  for (int i = 0; i < 30; ++i) r.step(), farthest = std::max(farthest, r.me().pos.x - was.x);
  CHECK(r.hits == 1 && farthest > .5f && farthest < 1.2f);
  CHECK(r.me().pos.x - was.x < farthest * .75f && r.me().pos.x < r.foe().pos.x - 1);      // and back
  r.in.aim = {-3, 0}, r.step(30), r.tap(Attack), r.step(20);
  CHECK(r.hits == 1);                                    // but never behind its back
}
TEST(swarm, going_on_in_another_fly_keeps_the_speed) {
  Swarm r({9, 9});
  r.keep(0, {-6, 0}), r.keep(1, {-6, 6}), r.in.move = {1, 0}, r.in.aim = {-6, 0}, r.step(30);
  r.in.grow = true, r.step();
  CHECK(r.told(EventKind::Flown) == 1 && r.me().vel.x > 4);
}
TEST(swarm, only_those_really_close_come_along) {
  Swarm r({9, 9});
  r.keep(0, {-4, 0}), r.step(30);
  CHECK(!r.fly(0).along && r.fly(1).along);
  r.in.move = {0, -1}, r.step(90), r.in.move = {0, 0}, r.step(60);
  CHECK(glm::distance(r.fly(0).pos, vec2(-4, 0)) < .3f && glm::distance(r.fly(1).pos, r.me().pos) < 1.5f);
  const vec2 left = r.me().pos;
  r.in.aim = {-4, 0}, r.own().cooldown[Skill] = 0;
  r.in.turn = 1, r.step(), r.in.turn = 0, r.step();      // whichever it is, everybody else stays
  if (glm::distance(r.me().pos, vec2(-4, 0)) > 1) r.in.turn = 1, r.step(), r.in.turn = 0, r.step();
  CHECK(glm::distance(r.me().pos, vec2(-4, 0)) < .5f);
  r.in.move = {-1, 0}, r.step(60), r.in.move = {0, 0}, r.step(30);
  CHECK(glm::distance(r.fly(0).pos, left) < 1.6f && glm::distance(r.fly(1).pos, left) < 1.6f);
}
TEST(swarm, one_blast_after_the_other_takes_its_time) {
  Swarm r({9, 9});
  r.step(5), r.tap(Skill), r.step(40);
  CHECK(r.w.bodies(r.me()) == 2 && r.me().cooldown[Skill] > 3);
  r.change(), r.tap(Skill), r.step(40);                  // no way around it with another fly
  CHECK(r.w.bodies(r.me()) == 2);
}
TEST(swarm, slips_out_of_sight_and_out_of_reach) {
  Swarm r({6, 0});
  CHECK(r.w.canSee(r.foe(), r.me()));
  r.in.move = {0, 1};
  r.tap(Dash);
  CHECK(r.me().slip > 0 && !r.w.canSee(r.foe(), r.me()) && r.w.canSee(r.me(), r.foe()));
  NEAR(r.me().slipFor, .6, 1e-4);
  int steps = 2;
  float farthest = 0;
  while (r.me().slip > 0 && steps < 200) { r.in.hold[Attack] = true, r.step(), ++steps; if (r.me().slip > 0) { CHECK(r.me().castSlot < 0 && r.me().invulnerable > 0); farthest = std::max(farthest, glm::distance(r.me().pos, r.me().slipFrom) - r.w.slipReach(r.me())); } }
  CHECK(steps >= 35 && steps <= 38 && farthest <= 0);    // never outside the cloud
  CHECK(r.told(EventKind::SlipOver) == 1 && r.me().pos.y > 2.5f && r.w.canSee(r.foe(), r.me()));
  CHECK(glm::distance(r.fly(0).pos, vec2(0, 0)) < 3);    // the others don't show the way
}
TEST(swarm, comes_back_without_a_single_fly) {
  Swarm r({9, 0});
  for (int i = 0; i < 3; ++i) r.own().cooldown[Skill] = 0, r.own().cooldown[Skill2] = 4, r.tap(Skill), r.step(32);
  CHECK(r.w.bodies(r.me()) == 0 && r.me().bay == Bay::Gone && r.me().act != Act::Dead && r.told(EventKind::Fallen) == 1);
  CHECK(r.w.phase() == Phase::Fighting && !r.w.canSee(r.foe(), r.me()));
  r.in.aim = {-30, 0};
  int steps = 0;
  while (r.me().bay == Bay::Gone && steps < 900) r.step(), ++steps;
  CHECK(steps < 420 && r.w.bodies(r.me()) == 1 && r.told(EventKind::Emerged) == 1);
  CHECK(r.me().health == r.w.most(r.me()) && r.me().pos.x < -5);
  // The first one it had left was ready at once.
  r.own().cooldown[Skill2] = 0, r.step(40), r.tap(Skill2), r.step(40);
  CHECK(r.w.bodies(r.me()) == 2);
}
TEST(swarm, all_of_them_hunt_during_the_ultimate) {
  Swarm r({7, 0});
  CHECK(r.w.resist(r.me(), DamageType::Physical) == 0);
  r.in.move = {-1, 0};
  r.tap(Ult), r.step(25);
  NEAR(r.w.resist(r.me(), DamageType::Physical), .5, 1e-5);
  NEAR(r.w.resist(r.fly(0), DamageType::Magical), .5, 1e-5);
  r.step(390);
  CHECK(r.hits >= 4 && lost(r) > 30);
  CHECK(r.w.bodies(r.me()) == 2);                        // every other one bursts at the end
  NEAR(r.w.resist(r.me(), DamageType::Physical), 0, 1e-5);
}
TEST(swarm, one_blast_is_enough_for_somebody_who_is_nearly_dead) {
  Swarm r({3, 0});
  for (int i = 0; i < 2; ++i) r.own().cooldown[Skill2] = 0, r.tap(Skill2), r.step(40);
  r.in.move = {-1, 0};
  const_cast<Fighter&>(r.foe()).health = 5;
  r.tap(Ult);
  for (int i = 0; i < 300 && r.told(EventKind::Death) == 0; ++i) r.step();
  r.step(25);
  CHECK(r.told(EventKind::Death) == 1 && r.w.bodies(r.me()) >= 4);
}
TEST(swarm, a_held_sting_goes_on_in_the_next_fly_that_hatches) {
  Swarm r({6, 0});
  r.w.playTo(0);
  r.keep(0, {-9, 0}), r.keep(1, {-9, 4}), r.fly(0).health = r.fly(1).health = 0, r.step(3);
  r.in.hold[Attack] = true, r.step(5);
  r.own().body = 0, r.own().cooldown[Skill2] = 2, r.step(2);
  CHECK(r.me().bay == Bay::Gone);
  const float said = r.w.hatchesIn(r.me());
  int steps = 0;
  while (r.me().bay == Bay::Gone && steps < 900) r.step(), ++steps;
  NEAR(float(steps) * World::kStep, said, .05);
  r.seen.clear(), r.step(60);
  CHECK(r.told(EventKind::CastStart) >= 1);              // without letting go of the key
}
TEST(swarm, dies_with_all_its_flies_and_starts_the_next_round_whole) {
  Swarm r({9, 0});
  r.w.playTo(3);
  r.own().health = 0, r.step(3);
  CHECK(r.me().act == Act::Dead && r.w.bodies(r.me()) == 0);
  r.step(300);
  CHECK(r.w.round() == 2 && r.w.bodies(r.me()) == 3 && r.me().body == r.w.bodyOf(r.me()));
}
TEST(swarm, a_surprise_frightens_and_hurts_more) {
  // In the open and in view for long: just a blow.
  Swarm r({1.2f, 0});
  r.keep(0, {-9, 0}), r.keep(1, {-9, 4});
  r.step(90);
  const float sting = r.w.def(r.me().def).abilities[Attack].effects.front().damage, blast = r.w.def(r.me().def).abilities[Skill].effects.front().damage;
  r.in.aim = r.foe().pos, r.tap(Attack), r.step(20);
  CHECK(r.hits == 1 && r.w.dread(r.foe()) == 0 && r.told(EventKind::Startled) == 0);
  NEAR(lost(r), sting, 1e-3);
  // From the fly it took over just now: twice the dread for a blast, and that counts for the blast already.
  r.keep(0, {1.2f, 1.2f}), r.step(100);
  const float before = r.foe().health;
  r.change();
  CHECK(r.w.startles(r.me(), r.foe()));
  r.tap(Skill), r.step(29);
  CHECK(r.w.dread(r.foe()) == 4 && r.told(EventKind::Startled) == 1);
  NEAR(before - r.foe().health, blast * 1.2f, .02);
  r.step(700);                                           // it wears off, one after the other
  CHECK(r.w.dread(r.foe()) == 0);
}
TEST(swarm, a_body_that_was_out_of_sight_is_a_surprise) {
  ArenaDef a = flat();
  a.walls.push_back({{0, 3}, {4, .3f}});
  Swarm r({0, 0}, Brain::Dummy, a);
  r.own().pos = {0, 5}, r.keep(0, {-15, 9}), r.keep(1, {15, 9});
  r.step(120);
  CHECK(r.w.startles(r.me(), r.foe()));
  r.own().pos = {0, 1.5f}, r.step(50);
  CHECK(r.w.startles(r.me(), r.foe()));                  // there is a moment to strike
  r.step(20);
  CHECK(!r.w.startles(r.me(), r.foe()));
  r.in.move = {1, 0}, r.tap(Dash), r.in.move = {0, 0}, r.step(80);
  CHECK(r.me().slip <= 0 && r.w.startles(r.me(), r.foe()));     // so does the cloud
}
TEST(swarm, the_first_blow_after_a_slip_is_a_surprise) {
  for (const int wait : {1, 40, 80, 100}) {
    Swarm r({1.2f, 0});
    r.keep(0, {-9, 0}), r.keep(1, {-9, 4}), r.step(90);
    r.change(), r.own().pos = {0, 0}, r.in.aim = r.foe().pos;
    r.tap(Attack), r.step(8);
    CHECK(r.told(EventKind::Startled) == 1);             // it has just had one, which usually means that there is none for a while
    r.tap(Dash);
    while (r.me().slip > 0) r.step();
    CHECK(r.told(EventKind::Startled) == 1 && r.w.startles(r.me(), r.foe()));
    r.step(wait), r.own().pos = {0, 0};
    const int before = r.w.dread(r.foe());
    r.tap(Attack), r.step(12);
    CHECK(r.told(EventKind::Startled) == (wait < 90 ? 2 : 1) && r.w.dread(r.foe()) == before + (wait < 90 ? 2 : 0));
    r.own().cooldown[Attack] = 0, r.tap(Attack), r.step(12);
    CHECK(r.hits == 3 && r.told(EventKind::Startled) == (wait < 90 ? 2 : 1));      // but only the first
  }
}
TEST(swarm, many_flies_around_somebody_frighten) {
  Swarm r({2, 0});
  r.keep(0, {2, 1.5f}), r.keep(1, {3.5f, 0});
  const int before = r.w.dread(r.foe());
  r.step(300);
  CHECK(r.w.dread(r.foe()) == before + 4);               // for two more than one, in five seconds
  r.step(900);
  CHECK(r.w.dread(r.foe()) == 10);                       // and no more
  r.keep(1, {-15, 0}), r.keep(0, {-15, 4}), r.step(200);
  CHECK(r.w.dread(r.foe()) < 10);                        // a single one isn't a swarm
  Swarm far({2, 0});
  far.keep(0, {-9, 1.5f}), far.keep(1, {-9, 0}), far.step(300);
  CHECK(far.w.dread(far.foe()) == 0);
}
TEST(swarm, a_saved_world_goes_on_alike) {
  Swarm r({5, 0}, Brain::Bot);
  const_cast<Fighter&>(r.me()).brain = Brain::Bot;
  for (int i = 0; i < 20; ++i) {
    r.step(45);
    World copy = r.w;
    CHECK(copy.load(r.w.save()) && copy.checksum() == r.w.checksum());
    for (int k = 0; k < 30; ++k) copy.step(r.in), r.step();
    CHECK(copy.checksum() == r.w.checksum());
  }
}

// ---- what can be broken: walls that need a rocket, crates that a sword is enough for
Wall made(Wall w, Stuff s, float health, int parts = 1) { w.stuff = s, w.health = health, w.parts = parts; return w; }
CharacterDef breaker() {
  CharacterDef c = brawler();
  c.abilities[Attack].effects[0].damage = 30, c.abilities[Attack].cooldown = .4f;
  Effect& shot = c.abilities[Skill].effects[0];
  shot.damage = 40, shot.range = 18, c.abilities[Skill].cooldown = .4f;
  return c;
}
CharacterDef rocketeer() {
  CharacterDef c = breaker();
  c.abilities[Skill].effects[0].splash = 2;
  return c;
}
// Between the two fighters, across the line from one to the other: 6 m long, three parts.
ArenaDef barred(Stuff s, float health, bool low = false) {
  ArenaDef a = field({made({{0, 0}, {.3f, 3}, 0, false, low}, s, health, 3)});
  a.walls[0].height = low ? 1.f : 3.f;
  return a;
}
bool clear(const World& w) {
  const std::vector<Wall> left = w.standing();
  return std::none_of(left.begin(), left.end(), [&](const Wall& each) { return cutsSight(each, w.fighters()[0].pos, w.fighters()[1].pos); });
}
bool gone(const World& w, int piece) { return w.whole(piece) <= 0; }
// Presses the skill again and again.
template <class Each> void shoot(Rig& r, int steps, Each&& each) { for (int i = 0; i < steps; ++i) r.in.hold[Skill] = i % 10 < 5, r.step(), each(); r.in.hold[Skill] = false; }
int gone(const World& w) { int n = 0; for (const Damage& d : w.damage()) n += d.left <= 0; return n; }

TEST(ruin, table) {
  for (int f = 0; f < kForces; ++f) CHECK(breaking(Force(f), Stuff::None) == 0);
  CHECK(breaking(Force::Blade, Stuff::Wood) > 0 && breaking(Force::Blade, Stuff::Stone) == 0 && breaking(Force::Blade, Stuff::Iron) == 0);
  CHECK(breaking(Force::Bullet, Stuff::Stone) == 0 && breaking(Force::Blast, Stuff::Stone) > 1);
  CHECK(breaking(Force::Fire, Stuff::Wood) > 0 && breaking(Force::Fire, Stuff::Stone) == 0);
  Effect e = effect(EffectKind::Projectile);
  CHECK(forceOf(e) != Force::Blast);
  e.splash = 2;
  CHECK(forceOf(e) == Force::Blast);
  e.force = Force::Magic;
  CHECK(forceOf(e) == Force::Magic);
}
TEST(ruin, a_sword_never_gets_through_stone_and_soon_through_wood) {
  for (const Stuff s : {Stuff::Stone, Stuff::Wood}) {
    Rig r(barred(s, 90), breaker(), {-1.2f, 0}, Brain::Dummy, {8, 0});
    r.in.hold[Attack] = true;
    int cracks = 0, falls = 0;
    for (int i = 0; i < 60 * 8; ++i) r.step(), cracks += count(r.w, EventKind::Battered), falls += count(r.w, EventKind::Crumbled);
    if (s == Stuff::Stone) { CHECK(r.casts > 8 && r.w.damage().empty() && cracks == 0 && falls == 0); }
    else { CHECK(cracks >= 2 && falls >= 1 && gone(r.w, 1)); }
  }
}
TEST(ruin, a_rocket_breaks_a_stone_wall_and_a_bullet_does_not) {
  for (const bool rocket : {false, true}) {
    Rig r(barred(Stuff::Stone, 200), rocket ? rocketeer() : breaker(), {-6, 0}, Brain::Dummy, {8, 0});
    CHECK(!clear(r.w));
    int first = 0;
    shoot(r, 60 * 8, [&] { if (gone(r.w) && !first) first = r.casts; });
    if (!rocket) { CHECK(r.casts > 8 && r.w.damage().empty() && r.hits == 0); continue; }
    CHECK(first >= 2 && first <= 3 && gone(r.w, 1));      // 40 x 3 a rocket
    CHECK(clear(r.w));                 // the gap lets eyes and shots through
    CHECK(r.hits > 0);
  }
}
TEST(ruin, only_the_part_that_was_hit_falls_and_opens_the_way) {
  CharacterDef c = rocketeer();
  c.abilities[Skill].effects[0].splash = .8f;
  Rig r(barred(Stuff::Stone, 100), c, {-6, 0}, Brain::Dummy, {8, 0});
  r.in.hold[Skill] = true;
  for (int i = 0; i < 300 && !gone(r.w); ++i) r.step();
  r.in = {}, r.in.aim = {8, 0};
  CHECK(gone(r.w, 1) && !gone(r.w, 0) && !gone(r.w, 2));
  CHECK(r.w.standing().size() == 2);
  float length = 0;
  for (const Wall& each : r.w.standing()) { length += 2 * each.half.y; CHECK(std::abs(each.center.y) > 1.5f); }
  NEAR(length, 4, 1e-3);
  r.in.move = {1, 0};
  r.step(120);
  CHECK(r.me().pos.x > 1);                                // straight through
  World& w = r.w;
  CHECK(w.standing().size() == 2);
}
TEST(ruin, a_wall_protects_what_stands_behind_it) {
  ArenaDef a = field({made({{0, 0}, {.3f, 3}, 0, false, false}, Stuff::Stone, 1000, 3), made({{1.2f, 0}, {.4f, .4f}, 0, true, true}, Stuff::Wood, 20)});
  a.walls[0].height = 3;
  Rig r(a, rocketeer(), {-6, 0}, Brain::Dummy, {8, 0});
  r.tap(Skill);
  r.step(90);
  CHECK(r.w.whole(1) < 1 && !gone(r.w, 1) && r.w.whole(3) == 1);
}
TEST(ruin, small_things_break_as_well_without_being_in_the_way) {
  ArenaDef a = field({});
  PropDef p;
  p.model = "jar.glb", p.pos = {-3, 0, 0}, p.stuff = Stuff::Wood, p.health = 20, p.size = .3f;
  a.props = {p};
  Rig r(a, breaker(), {-4.2f, 0}, Brain::Dummy, {8, 0});
  CHECK(r.w.pieces().size() == 1 && r.w.pieces()[0].prop == 0 && r.w.standing().empty());
  r.in.hold[Attack] = true;
  r.step(40);
  CHECK(gone(r.w, 0));
  Rig walk(a, breaker(), {-4.2f, 0}, Brain::Dummy, {8, 0});
  walk.in.move = {1, 0};
  walk.step(90);
  CHECK(walk.me().pos.x > -2 && walk.w.damage().empty());        // nobody trips over it
}
TEST(ruin, everything_stands_again_in_the_next_round) {
  Rig r(barred(Stuff::Stone, 100), rocketeer(), {-6, 0}, Brain::Human, {8, 0});
  int most = 0;
  for (int i = 0; i < 360 && r.w.round() < 2; ++i) shoot(r, 10, [&] { most = std::max(most, gone(r.w)); });
  r.in = {};
  CHECK(most > 0 && r.w.round() == 2 && r.w.damage().empty() && r.w.standing().size() == 1);
  CHECK(!clear(r.w));
}
TEST(ruin, a_saved_ruin_goes_on_alike) {
  Rig r(barred(Stuff::Stone, 200), rocketeer(), {-6, 0}, Brain::Bot, {8, 0});
  const World fresh = r.w;
  for (int i = 0; i < 12; ++i) {
    shoot(r, 25, [] {});
    World copy = fresh;                          // whole, so that everything that follows from the damage has to be worked out again
    CHECK(copy.load(r.w.save()) && copy.checksum() == r.w.checksum() && copy.standing().size() == r.w.standing().size());
    for (int k = 0; k < 30; ++k) copy.step(r.in), r.step();
    CHECK(copy.checksum() == r.w.checksum());
  }
  CHECK(!r.w.damage().empty() || r.w.round() > 1);
  std::vector<unsigned char> bad = r.w.save();
  World copy = fresh;
  for (size_t i = 0; i < bad.size(); i += 7) { std::vector<unsigned char> b = bad; b[i] ^= 0xff; copy.load(b); }      // nonsense may be refused but never crashes
}
// The arena is cut in two by a wall. Nobody can get across before a rocket has been there.
TEST(ruin, bots_find_the_way_through_a_gap) {
  for (const bool open : {false, true}) {
    ArenaDef a = field({made({{0, 0}, {.4f, 26}, 0, false, false}, Stuff::Stone, 100, 8)});
    a.walls[0].height = 3;
    std::vector<CharacterDef> defs = {rocketeer(), brawler()};
    defs[0].health = 5000;
    defs[1].abilities[Skill].effects.clear(), defs[1].abilities[Skill].id.clear();
    Rig r(a, defs, 1, {-9, 3}, Brain::Bot, {9, -12});
    if (open) { r.in.aim = {0, 3}, r.in.hold[Skill] = true; for (int i = 0; i < 300 && !gone(r.w); ++i) r.step(); r.in = {}; CHECK(gone(r.w) == 1); }
    bool came = false;
    for (int i = 0; i < 60 * 25 && !came; ++i) r.step(), came = r.foe().pos.x < -1;
    CHECK(came == open);
  }
}
TEST(ruin, fire_eats_wood_only) {
  for (const Stuff s : {Stuff::Wood, Stuff::Stone}) {
    CharacterDef c = breaker();
    Effect fire = effect(EffectKind::Lob);
    fire.range = 9, fire.speed = 14, fire.damage = 0, fire.radius = 2.2f, fire.burn = 5, fire.burnDamage = 12, fire.at = .1f;
    c.abilities[Skill].effects = {fire};
    Rig r(barred(s, 60), c, {-5, 0}, Brain::Dummy, {12, 9});
    r.in.aim = {-1, 0};
    r.tap(Skill);
    r.step(60 * 6);
    CHECK((s == Stuff::Wood) == !r.w.damage().empty());
  }
}
TEST(ruin, shipped_maps) {
  for (const char* file : {"knellwater", "ruins"}) {
    ArenaDef a;
    std::string err;
    CHECK(loadArena(std::string(VOR_ASSETS "/arena/") + file + ".json", a, err));
    int broken = 0;
    for (const Wall& each : a.walls) broken += each.health > 0;
    CHECK(broken * 10 >= int(a.walls.size()) * 9 && broken > 0);        // most objects
    for (const PropDef& p : a.props) for (const int i : p.on) CHECK(i >= 0 && size_t(i) < a.walls.size());
    // one blow of the strongest sword that a fighter has leaves every stone wall alone, and a heavy rocket or two bring one down
    for (const Wall& each : a.walls) if (each.stuff == Stuff::Stone && each.tall()) CHECK(each.health <= 6 * 60 * breaking(Force::Blast, Stuff::Stone));
    // the two ends look different, but where they are made of the same they stand the same
    for (const Wall& each : a.walls) for (const Wall& o : a.walls)
      if (glm::distance(o.center, -each.center) < .01f && o.stuff == each.stuff) CHECK(o.health == each.health && o.parts == each.parts);
  }
}

// ---- somebody who plays with time
struct Clock : Rig {
  static std::vector<CharacterDef> who(const char* other = nullptr) {
    std::vector<CharacterDef> c;
    std::string err;
    if (other) {
      c = shipped();
      for (const char* id : {other, "paradox"}) {
        const auto at = std::find_if(c.begin(), c.end(), [&](const CharacterDef& d) { return d.id == id; });
        CHECK(at != c.end());
        std::rotate(c.begin(), at, at + 1);
      }
    } else {
      c.resize(2);
      CHECK(loadCharacter(VOR_ASSETS "/characters/paradox.json", c[0], err));
      c[1] = brawler(), c[1].health = 1000;
    }
    CHECK(link(c, err));
    if (!err.empty()) std::printf("  %s\n", err.c_str());
    for (AbilityDef& a : c[0].abilities) a.warmup = 0;
    return c;
  }
  std::vector<Event> seen;
  Input foes;
  explicit Clock(vec2 foe = {6, 0}, Brain brain = Brain::Human, ArenaDef a = flat(), const char* other = nullptr) : Rig(std::move(a), who(other), 1, {0, 0}, brain, foe) { foes.aim = {0, 0}; }
  void step(int n = 1) {
    while (n-- > 0) {
      std::vector<Input> all(w.fighters().size());
      all[0] = in, all[1] = foes;
      w.step(all.data(), all.size());
      hits += count(w, EventKind::Hit), casts += count(w, EventKind::CastStart);
      seen.insert(seen.end(), w.events().begin(), w.events().end());
    }
  }
  void tap(int slot) { in.hold[slot] = true; step(); in.hold[slot] = false; step(); }
  int told(EventKind k, int pick = -1) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k && !e.then && (pick < 0 || e.pick == pick); })); }
  Fighter& own() { return const_cast<Fighter&>(me()); }
  Fighter& theirs() { return const_cast<Fighter&>(foe()); }
  int counters() const { return w.stacks(foe(), w.def(0).clock.index); }
  // The window stands to the right of him, and he goes through it.
  void open() { in.aim = me().pos + vec2(3, 0), step(), tap(Ult), step(26); CHECK(w.window().open); }
  void shootThere(int steps) {                             // at where it will be
    in.hold[Attack] = true;
    for (; steps > 0 && w.window().open && w.window().inside; --steps) { const Fighter& o = w.then()->fighters()[1]; in.aim = o.pos + o.vel * (glm::distance(o.pos, traveller().pos) / 21 + .03f), step(); }
    in.hold[Attack] = false;
  }
  void enter() { in.move = {1, 0}; for (int i = 0; i < 60 && !w.window().inside; ++i) step(); in.move = {0, 0}; CHECK(w.window().inside); }
  void away() { const_cast<World::Window&>(w.window()).pos = {500, 500}; }       // so that nothing gets in by chance
  const Fighter& traveller() const { return w.then()->fighters()[size_t(w.stranger(0))]; }
};
bool alike(const World& a, const World& b) {
  if (a.fighters().size() != b.fighters().size() || a.projectiles().size() != b.projectiles().size() || a.things().size() != b.things().size()) return false;
  for (size_t i = 0; i < a.fighters().size(); ++i) {
    const Fighter &x = a.fighters()[i], &y = b.fighters()[i];
    if (x.twin == 2) continue;
    if (x.pos != y.pos || x.vel != y.vel || x.health != y.health || x.act != y.act || x.facing != y.facing || x.castSlot != y.castSlot || x.shells != y.shells || !std::equal(std::begin(x.cooldown), std::end(x.cooldown), y.cooldown)) return false;
  }
  for (size_t i = 0; i < a.projectiles().size(); ++i) if (a.projectiles()[i].pos != b.projectiles()[i].pos) return false;
  return true;
}
TEST(clock, a_window_needs_five_seconds) {
  Clock r;
  CHECK(!r.w.ready(r.me(), Ult) && r.w.untold(r.me()) > 4.5f);
  r.step(150);
  CHECK(!r.w.ready(r.me(), Ult));
  NEAR(r.w.untold(r.me()), 2.5, .05);
  r.step(155);
  CHECK(r.w.ready(r.me(), Ult) && r.w.untold(r.me()) == 0);
}
TEST(clock, the_past_is_what_it_was) {
  ArenaDef ruins;
  std::string err;
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err));
  for (const char* other : {"tack", "orsin", "vorago", "hask"}) {
    Clock r({3, 0}, Brain::Bot, ruins, other);
    r.own().brain = Brain::Bot;
    for (const int slot : {int(Skill), int(Skill2), int(Skill3), int(Ult)}) r.own().cooldown[slot] = 1000;
    std::vector<World> then;
    r.step(130);
    for (int i = 0; i < 700; ++i) then.push_back(r.w), r.step();
    r.own().health = r.w.most(r.me()), r.own().cooldown[Ult] = 0, r.own().brain = Brain::Human;
    if (r.w.phase() != Phase::Fighting || r.me().act == Act::Dead) { std::printf("  %s: the round is over\n", other); continue; }
    r.in.aim = r.me().pos + vec2(1, 0);
    for (int i = 0; i < 60 && !r.w.window().open; ++i) { r.in.hold[Ult] = i % 2 == 0, r.own().lasting.clear(), r.own().stunned = 0, r.own().invulnerable = 1; then.push_back(r.w), r.step(); }
    if (!r.w.window().open) { CHECK(false); continue; }
    const size_t from = then.size() - 300;
    r.away();
    CHECK(alike(*r.w.then(), then[from]));
    for (int i = 0; i < 200; ++i) then.push_back(r.w), r.step();
    CHECK(r.w.then() && alike(*r.w.then(), then[from + 200]));
  }
}
TEST(clock, nothing_changed_changes_nothing) {
  ArenaDef ruins;
  std::string err;
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err));
  for (const char* other : {"tack", "strafe", "orsin", "pell", "vesna", "fulmar", "ismene"}) {
    Clock r({3, 0}, Brain::Bot, ruins, other);
    r.own().health = 9000, r.theirs().health = 9000;
    r.step(320);
    r.in.aim = r.me().pos + vec2(1, 0);
    for (int i = 0; i < 400 && !r.w.window().open; ++i) r.in.hold[Ult] = i % 2 == 0, r.step();
    if (!r.w.window().open) { CHECK(false); continue; }
    r.away();
    Clock s = r;
    const_cast<World::Window&>(s.w.window()).touched = true;      // it has to be worked out anew, and comes to the same
    for (int i = 0; i < 340; ++i) r.step(), s.step();
    CHECK(!s.w.window().open && !s.w.rewriting() && s.w.untold(s.me()) > 4 && r.w.untold(r.me()) < .1f);
    CHECK(alike(r.w, s.w) && s.told(EventKind::Rewritten) == 0);
    if (!alike(r.w, s.w)) std::printf("  %s: open %d, at work %d, untold %.2f and %.2f, %d rewritten, phase %d\n", other, s.w.window().open, s.w.rewriting(), s.w.untold(s.me()), r.w.untold(r.me()), s.told(EventKind::Rewritten), int(s.w.phase()));
  }
}
TEST(clock, what_changes_there_changes_everything_since) {
  Clock r({5, 0});
  r.theirs().health = 500;
  r.step(60);
  r.foes.move = {0, 1}, r.step(150), r.foes.move = {0, 0};     // walks away upwards
  const vec2 later = r.foe().pos;
  r.step(100);
  r.open();
  CHECK(glm::distance(r.foe().pos, later) < .01f);
  const float before = r.foe().health;
  r.enter();
  CHECK(r.me().bay == Bay::Then && !r.w.canSee(r.foe(), r.me()));
  CHECK(glm::distance(r.w.then()->fighters()[1].pos, vec2(5, 0)) < 2.5f);      // there it still is where it was
  // In there he shoots it. Moments later the present knows.
  r.shootThere(90);
  r.step(40);
  CHECK(r.foe().health < before - 3 && r.told(EventKind::Rewritten) > 0);
  CHECK(r.w.then()->fighters()[1].health < 500);
  // And he comes out where he stands when the time is up.
  const vec2 there = r.traveller().pos;
  r.step(300);
  CHECK(!r.w.window().open && r.me().bay == Bay::Out && glm::distance(r.me().pos, there) < .1f && r.told(EventKind::Shut) == 1);
}
TEST(clock, a_shot_flies_into_the_past) {
  Clock r({4.2f, 0});
  r.step(100);
  r.foes.move = {0, 1}, r.step(60), r.foes.move = {0, 0};
  r.step(160);
  r.open();
  r.in.aim = {4.2f, 0};
  CHECK(r.foe().pos.y > 3);
  const float before = r.foe().health;
  r.in.hold[Attack] = true, r.step(60), r.in.hold[Attack] = false;
  CHECK(!r.w.window().inside && r.w.window().touched);
  r.step(60);
  CHECK(r.foe().health < before);                // was hit there, five seconds ago
}
TEST(clock, a_death_can_be_undone_and_done) {
  Clock r({4, 0});
  r.theirs().health = 6;
  r.step(200);
  Clock s = r;
  // He kills it in the past, and it hasn't been there since
  r.step(110), r.open(), r.enter();
  r.own().health = 1000;
  r.shootThere(100);
  for (int i = 0; i < 30 && r.w.phase() == Phase::Fighting; ++i) r.step();
  CHECK(r.foe().act == Act::Dead && r.told(EventKind::Death) == 1);
  r.step(30);
  CHECK(r.w.phase() == Phase::RoundOver && !r.w.window().open && r.me().bay == Bay::Out && r.me().act != Act::Dead);
}
TEST(clock, only_one_window) {
  Clock r;
  r.step(320), r.open();
  r.own().cooldown[Ult] = 0;
  CHECK(!r.w.ready(r.me(), Ult));
  r.enter();
  const_cast<Fighter&>(r.traveller()).cooldown[Ult] = 0;
  CHECK(!r.w.then()->ready(r.traveller(), Ult));
  r.step(320);
  r.own().cooldown[Ult] = 0;
  CHECK(!r.w.window().open && !r.w.ready(r.me(), Ult));       // what he has changed is the past now: only what follows can be gone back to
  r.step(305);
  CHECK(r.w.ready(r.me(), Ult));
}
TEST(clock, he_can_come_back_through_the_window) {
  Clock r;
  r.step(320), r.open(), r.enter();
  r.step(20);
  CHECK(r.w.window().inside);                    // it only takes whoever comes back to it
  r.in.move = {1, 0}, r.step(35);
  CHECK(r.w.window().inside);
  r.in.move = {-1, 0};
  for (int i = 0; i < 60 && r.w.window().inside; ++i) r.step();
  r.in.move = {0, 0};
  CHECK(r.w.window().open && !r.w.window().inside && r.me().bay == Bay::Out && r.me().act != Act::Dead);
  r.step(10);
  const vec2 at = r.me().pos;
  r.step(300);
  CHECK(glm::distance(r.me().pos, at) < .05f && !r.w.window().open);
}
TEST(clock, the_key_goes_through_as_well) {
  Clock r;
  r.step(320), r.open();
  const vec2 at = r.me().pos;
  r.step(5);
  CHECK(!r.w.window().inside);
  r.tap(Ult);
  CHECK(r.w.window().inside && glm::distance(r.traveller().pos, at) < 1.2f);      // unless who he was still stands there
  r.step(30), r.tap(Ult);
  CHECK(r.w.window().open && !r.w.window().inside && r.me().bay == Bay::Out);
}
// The replay once let everything happen that had been refused while the window was open.
TEST(clock, what_was_refused_does_not_happen_after_all) {
  for (const int slot : {int(Skill), int(Skill2), int(Ult)}) {
    Clock r;
    r.step(320), r.open(), r.enter();
    r.step(20), r.tap(Ult);
    CHECK(r.w.window().open && !r.w.window().inside);
    r.step(40);
    if (slot != Ult) CHECK(!r.w.ready(r.me(), slot));
    const int before = r.casts;
    if (slot != Ult) r.tap(slot);
    r.step(320);
    CHECK(!r.w.window().open && r.casts == before);
    CHECK(r.told(EventKind::Parted) == 0 && r.told(EventKind::Lent) == 0 && r.me().split == 0 && r.me().loan == 0 && r.me().bay == Bay::Out);
  }
  Clock r;                                       // too early for a window, and then it is opened behind that press
  r.step(280), r.own().cooldown[Ult] = 0, r.tap(Ult);
  CHECK(!r.w.window().open);
  r.step(60), r.open(), r.enter(), r.shootThere(60);
  const float left = r.me().cooldown[Ult];
  r.step(320);
  CHECK(r.me().cooldown[Ult] <= left && r.told(EventKind::Opened) == 1);
}
TEST(clock, whoever_is_in_the_past_is_not_here) {
  Clock r({3, 0});
  r.step(320), r.open(), r.enter();
  r.own().health = 5, r.own().invulnerable = 0;
  r.foes.aim = r.me().pos, r.theirs().pos = r.me().pos + vec2(1, 0), r.foes.hold[Attack] = true;
  r.step(150);
  CHECK(r.w.window().inside && r.me().health == 5 && r.me().bay == Bay::Then);
}
TEST(clock, whoever_dies_there_is_dead) {
  Clock r;
  r.step(320), r.open(), r.enter();
  const_cast<Fighter&>(r.traveller()).health = 0;
  r.step(5);
  CHECK(r.me().act == Act::Dead && r.w.phase() == Phase::RoundOver);
}
TEST(clock, counters_make_him_faster_and_throw_ahead) {
  Clock r({4, 0});
  CHECK(r.w.hurry(r.me()) == 0);
  r.in.hold[Attack] = true, r.step(60);
  const int some = r.counters();
  CHECK(some >= 2 && r.w.hurry(r.me()) > .05f);
  NEAR(r.w.hurry(r.me()), std::min(r.w.def(r.me().self).clock.most, float(some) * r.w.def(r.me().self).clock.faster), 1e-4);
  r.in.hold[Attack] = false, r.step(int((some + 2) * .65f * 60));
  CHECK(r.counters() == 0 && r.w.hurry(r.me()) == 0);
  // twelve
  const float before = r.foe().health;
  r.in.hold[Attack] = true;
  int steps = 0;
  while (r.foe().bay == Bay::Out && steps++ < 900) r.step();
  std::printf("  thrown ahead after %.1f s of hits and %.0f damage\n", steps / 60., before - r.foe().health);
  CHECK(r.foe().bay == Bay::Later && r.counters() == 0 && r.told(EventKind::Skipped) == 1);
  const vec2 at = r.foe().pos;
  const float left = r.foe().health;
  r.step(115);
  CHECK(r.foe().bay == Bay::Later && r.foe().health == left);
  r.in.hold[Attack] = false, r.step(40);
  CHECK(r.foe().bay == Bay::Out && glm::distance(r.foe().pos, at) < .5f && r.told(EventKind::Rejoined) == 1);
}
TEST(clock, two_seconds_catch_up) {
  Clock r({3, 0});
  r.theirs().health = 900;
  r.in.aim = r.foe().pos, r.in.hold[Attack] = true;
  for (int i = 0; i < 600 && r.told(EventKind::Skipped) == 0; ++i) r.step();
  r.in.hold[Attack] = false;
  CHECK(r.told(EventKind::Skipped) == 1 && r.foe().bay == Bay::Later);
  const float before = r.foe().health, blow = r.w.lasting(r.w.def(0).clock.index).strike;
  r.step(110);
  CHECK(r.foe().health == before);
  NEAR(r.w.hurry(r.me()), r.w.def(0).clock.most, 1e-4);       // time to find the best place
  r.step(20);
  CHECK(r.w.hurry(r.me()) == 0);
  CHECK(blow > 10 && r.told(EventKind::Rejoined) == 1 && r.foe().owed == 0);
  NEAR(r.foe().health, before - blow, .1);
}
TEST(clock, the_second_self_is_worth_shooting_at) {
  Clock r({6, 0}, Brain::Bot, flat(), "tack");
  r.in.turn = 1, r.step(), r.in.turn = 0;
  r.step(60), r.tap(Skill2), r.step(16);
  CHECK(r.w.other(r.me()));
  const int twin = r.w.other(r.me())->id;
  r.own().pos = {-12, 0};
  r.in.move = {-1, 0};
  int hits = 0;
  for (int i = 0; i < 230; ++i) { r.step(); for (const Event& e : r.w.events()) hits += e.kind == EventKind::Hit && e.other == twin; }
  std::printf("  the one from tomorrow was hit %d times\n", hits);
  CHECK(hits > 0);
}
TEST(clock, crossroads_leaves_one_of_two) {
  Clock r({3.2f, 0});
  r.tap(Skill), r.step(10);
  CHECK(r.me().split > 0 && r.w.other(r.me()));
  r.in.move = {0, 1}, r.step(40), r.in.move = {0, 0};
  const Fighter other = *r.w.other(r.me());
  CHECK(r.me().pos.y > 2 && other.pos.y < -2);
  NEAR(r.me().pos.y + other.pos.y, -1.1, .3);       // they began this far apart
  r.tap(Skill2), r.tap(Dash), r.step(5);
  CHECK(r.me().loan == 0 && r.told(EventKind::DashStart) == 0);      // nothing else while there are two
  // both shoot, and what they hit stays hit
  const float before = r.foe().health;
  r.in.aim = r.foe().pos, r.in.hold[Attack] = true, r.step(60), r.in.hold[Attack] = false;
  const float after = r.foe().health;
  CHECK(before - after > 7);
  r.own().health = 20;
  const_cast<Fighter*>(r.w.other(r.me()))->health = 70;
  r.in.aim = r.w.other(r.me())->pos;
  r.tap(Skill);
  CHECK(r.me().split == 0 && !r.w.other(r.me()) && r.me().health == 70 && r.me().pos.y < -2 && r.told(EventKind::Chosen, 1) == 1);
  r.step(20);
  CHECK(r.foe().health <= after);
  // if one of them falls it wasn't the real one
  r.own().cooldown[Skill] = 0, r.tap(Skill), r.step(10);
  CHECK(r.me().split > 0);
  const float whole = r.w.other(r.me())->health;
  r.own().health = 0, r.step(2);
  CHECK(r.me().act != Act::Dead && r.me().health == whole && r.me().split == 0);
}
TEST(clock, a_loan_has_to_be_repeated) {
  for (const bool well : {true, false}) {
    Clock r({6, 0});
    r.in.turn = 1, r.step(), r.in.turn = 0;
    CHECK(r.me().pick[Skill2] == 1);
    r.step(20), r.tap(Skill2), r.step(16);
    CHECK(r.me().loan > 0 && r.told(EventKind::Lent) == 1 && r.w.other(r.me()));
    CHECK(r.w.worn(*r.w.other(r.me())) == r.w.def(r.me().self).clock.worn && r.w.worn(r.me()) == 1);
    const float before = r.foe().health;
    r.step(245);
    CHECK(r.me().loan == 0 && !r.w.other(r.me()) && r.me().debt > 0 && r.foe().health < before && r.me().track.size() > 200);
    const float whole = r.me().health;
    if (!well) {                                 // never goes in
      r.own().pos = r.me().door + vec2(-6, 0), r.step(6 * 60 + 5);
      CHECK(r.told(EventKind::Lapsed, 1) == 1 && r.me().debt == 0);
      NEAR(r.me().health, whole - .3f * r.w.most(r.me()), .5);
      continue;
    }
    r.own().pos = r.me().door, r.step();
    CHECK(r.me().recall >= 0);
    const float wait = r.w.def(r.me().self).clock.wait;
    r.step(int(wait * 60) - 5);                  // there is time to look first
    CHECK(wait >= 1 && r.me().recall == 0 && r.told(EventKind::Lapsed) == 0);
    while (r.me().recall >= 0) {
      const Fighter::Mark next = r.me().track[size_t(std::min(r.me().recall + 5, int(r.me().track.size()) - 1))];
      const vec2 to = next.pos - r.me().pos;
      r.in.move = glm::length(to) > .15f ? glm::normalize(to) : vec2(0), r.in.aim = r.foe().pos, r.in.hold[Attack] = true, r.in.hold[Dash] = glm::length(to) > 1.5f && r.w.ability(r.me(), Dash).exists() && r.me().cooldown[Dash] <= 0;
      r.step();
    }
    std::printf("  repeated with %d lapses\n", r.told(EventKind::Lapsed));
    CHECK(r.told(EventKind::Repaid) == 1 && r.told(EventKind::Lapsed) <= 1);
  }
}
TEST(clock, does_what_was_planned) {
  Clock r({2.5f, 0});
  r.step(20), r.tap(Skill2), r.step(14);
  CHECK(r.me().bay == Bay::Planning && !r.w.canSee(r.foe(), r.me()));
  const vec2 start = r.me().pos;
  const float before = r.foe().health;
  r.in.move = {0, 1}, r.step(60), r.in.move = {0, 0};
  const vec2 up = r.me().pos;
  r.in.aim = r.foe().pos, r.in.hold[Attack] = true, r.step(60), r.in.hold[Attack] = false;
  CHECK(r.foe().health == before && up.y > start.y + 3);
  while (r.me().bay != Bay::Out) r.step();
  CHECK(glm::distance(r.me().pos, start) < .05f && r.w.other(r.me()));
  r.in.move = {0, -1}, r.step(75), r.in.move = {0, 0};
  CHECK(r.w.other(r.me()) && glm::distance(r.w.other(r.me())->pos, up) < .3f && r.me().pos.y < start.y - 3);
  r.step(80);
  CHECK(r.foe().health < before - 5);
  r.step(60);
  CHECK(!r.w.other(r.me()) && r.me().loan == 0 && r.me().debt == 0);
}
TEST(clock, a_bubble_without_time) {
  Clock r({2.9f, 0});
  r.in.aim = {6, 0};                             // it doesn't matter where he points
  r.tap(Skill3), r.step(30);
  CHECK(r.me().still > 0 && r.told(EventKind::Stilled) == 1 && r.me().stillAt == r.me().pos && !r.w.halted(r.foe().pos, 1));
  // it grows as long as the key is held
  const float wide = r.me().stillWide;
  r.in.hold[Skill3] = true, r.step(30);
  NEAR(r.me().stillWide, wide + .5f * r.w.def(r.me().self).clock.grows, .03);
  r.step(70), r.in.hold[Skill3] = false;
  CHECK(r.w.halted(r.foe().pos, 1));
  // his own shots don't care
  const float before = r.foe().health;
  r.in.aim = r.foe().pos, r.in.hold[Attack] = true, r.step(60), r.in.hold[Attack] = false;
  CHECK(r.foe().health < before - 1);
  // at its widest it stays, until its time is over
  CHECK(r.me().stillWide > 4.4f);
  while (r.me().still > .1f) r.step();
  CHECK(r.told(EventKind::Stirred) == 0);
  while (r.me().still > 0) r.step();
  CHECK(r.told(EventKind::Stirred) == 1);
}
TEST(clock, what_was_stopped_goes_on) {
  const auto flying = [](Clock& r, bool leaves) {
    r.foes.aim = {0, 0};
    r.tap(Skill3), r.step(30);
    const float before = r.me().health;
    r.foes.hold[Attack] = true, r.step(40), r.foes.hold[Attack] = false;
    const auto hanging = [&] { return std::count_if(r.w.projectiles().begin(), r.w.projectiles().end(), [](const Projectile& p) { return p.caught == 1; }); };
    const auto many = hanging();
    CHECK(many > 1 && many == r.told(EventKind::Caught) && r.me().health == before);
    const std::vector<Projectile> then = r.w.projectiles();
    const auto now = [&](const Projectile& p) { return std::find_if(r.w.projectiles().begin(), r.w.projectiles().end(), [&](const Projectile& q) { return q.id == p.id; }); };
    // wider: all of them are where they were
    r.in.hold[Skill3] = true, r.step(50), r.in.hold[Skill3] = false;
    CHECK(hanging() == many);
    for (const Projectile& p : then) CHECK(!p.caught || (now(p) != r.w.projectiles().end() && now(p)->pos == p.pos));
    if (leaves) {                                // he walks past them, and they are free as soon as the bubble has left them behind
      const float theirs = r.foe().health;
      r.in.move = {0, 1};
      for (int i = 0; i < 200 && hanging() == many && r.me().still > 0; ++i) r.step();
      CHECK(r.me().still > 0 && hanging() < many && r.foe().health == theirs);
      return;
    }
    while (r.me().still > 0) r.step();
    r.step();
    CHECK(hanging() == 0);
    for (const Projectile& p : then) if (const auto q = now(p); p.caught && q != r.w.projectiles().end()) CHECK(q->vel == p.vel && q->owner == p.owner && q->effect.damage == p.effect.damage);
    r.step(60);
    CHECK(r.me().health < before && r.told(EventKind::Caught) == many);      // the same way, with all of its force
  };
  Clock stays({6, 0}, Brain::Human, flat(), "halden"), goes({6, 0}, Brain::Human, flat(), "halden");
  flying(stays, false), flying(goes, true);
}
TEST(clock, half_as_fast_in_a_bubble) {
  Clock r({1.6f, 0});
  const auto runs = [&](const Fighter& f) { r.step(20); const vec2 from = f.pos; r.step(15); return glm::distance(from, f.pos); };
  r.foes.move = {0, 1};
  const float usual = runs(r.foe());
  r.foes.move = {0, -1}, r.step(35), r.foes.move = {0, 0};
  r.tap(Skill3), r.in.hold[Skill3] = true, r.step(60), r.in.hold[Skill3] = false;
  CHECK(r.w.halted(r.foe().pos, 1) && r.w.drag(r.foe()) == .5f && r.w.drag(r.me()) == 1);
  r.foes.move = {0, 1};
  NEAR(runs(r.foe()), usual * .5f, .05f);
  // everything else is as ever: it can hit, and be hit
  r.foes.move = {0, 0};
  const float mine = r.me().health;
  while (glm::distance(r.foe().pos, r.me().pos) > 1.2f && r.me().still > .5f) r.foes.move = glm::normalize(r.me().pos - r.foe().pos), r.step();
  r.foes.move = {0, 0}, r.foes.aim = r.me().pos, r.foes.hold[Attack] = true, r.step(40), r.foes.hold[Attack] = false;
  CHECK(r.me().still > 0 && r.me().health < mine);
}
TEST(clock, a_bubble_goes_along) {
  Clock r({2, 0});
  r.tap(Skill3), r.step(40);
  CHECK(r.w.halted(r.foe().pos, 1));
  r.in.move = {-1, 0}, r.step(60), r.in.move = {0, 0};
  CHECK(r.me().stillAt == r.me().pos && r.me().still > 0 && !r.w.halted(r.foe().pos, 1) && r.w.drag(r.foe()) == 1);      // what it leaves behind goes on
}
TEST(clock, goes_on_alike_after_loading) {
  ArenaDef ruins;
  std::string err;
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err));
  Clock a({3, 0}, Brain::Bot, ruins, "tack");
  a.own().brain = Brain::Bot, a.own().health = a.theirs().health = 5000;
  size_t most = 0;
  int windows = 0;
  bool was = false;
  for (int i = 0; i < 75; ++i) {
    if (a.w.untold(a.me()) == 0) a.own().cooldown[Ult] = 0;
    Clock b({3, 0}, Brain::Bot, ruins, "tack");
    const auto saved = a.w.save();
    most = std::max(most, saved.size());
    CHECK(b.w.load(saved));
    CHECK(a.w.checksum() == b.w.checksum());
    for (int n = 0; n < 45; ++n) a.step(), b.step(), windows += a.w.window().open && !was, was = a.w.window().open;
CHECK(a.w.checksum() == b.w.checksum());
  }
  std::printf("  %d windows, saved in at most %zu KB\n", windows, most / 1024);
  CHECK(windows >= 2 && most < 900 * 1024);
}

// ---- somebody nobody should look at
struct Court : Rig {
  static std::vector<CharacterDef> who(const char* other = nullptr) {
    std::vector<CharacterDef> c;
    std::string err;
    if (other) {
      c = shipped();
      for (const char* id : {other, "aldane"}) std::rotate(c.begin(), std::find_if(c.begin(), c.end(), [&](const CharacterDef& d) { return d.id == id; }), std::find_if(c.begin(), c.end(), [&](const CharacterDef& d) { return d.id == id; }) + 1);
    } else {
      c.resize(2);
      CHECK(loadCharacter(VOR_ASSETS "/characters/aldane.json", c[0], err));
      c[1] = brawler(), c[1].health = 1000;
      c[1].abilities[Skill2] = c[1].abilities[Skill], c[1].abilities[Ult] = c[1].abilities[Skill];
    }
    CHECK(link(c, err));
    if (!err.empty()) std::printf("  %s\n", err.c_str());
    for (AbilityDef& a : c[0].abilities) a.warmup = 0;
    return c;
  }
  std::vector<Event> seen;
  Input foes;
  explicit Court(vec2 foe = {6, 0}, Brain brain = Brain::Human, ArenaDef a = flat(), const char* other = nullptr) : Rig(std::move(a), who(other), 1, {0, 0}, brain, foe) { foes.aim = foe * 2.f, step(20), seen.clear(), theirs().madness = 0, theirs().madBy = -1; }
  void step(int n = 1) {
    while (n-- > 0) {
      std::vector<Input> all(w.fighters().size());
      all[0] = in, all[1] = foes;
      w.step(all.data(), all.size());
      hits += count(w, EventKind::Hit), casts += count(w, EventKind::CastStart);
      seen.insert(seen.end(), w.events().begin(), w.events().end());
    }
  }
  void tap(int slot) { in.hold[slot] = true; step(); in.hold[slot] = false; step(); }
  void foeTap(int slot) { foes.hold[slot] = true; step(); foes.hold[slot] = false; step(); }
  int told(EventKind k, int pick = -1) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k && (pick < 0 || e.pick == pick); })); }
  Fighter& own() { return const_cast<Fighter&>(me()); }
  Fighter& theirs() { return const_cast<Fighter&>(foe()); }
  void looks(bool at) { foes.aim = at ? me().pos : foe().pos * 2.f - me().pos; }
};
TEST(court, looking_drives_mad_and_looking_away_helps) {
  Court r;
  CHECK(r.foe().madness == 0);
  r.looks(true), r.step(90);
  const float after = r.foe().madness;
  CHECK(after > .06f && after < .10f && r.foe().madBy == 0 && r.w.act(r.foe()) == 0);
  r.step(260);
  CHECK(r.w.act(r.foe()) == 1 && r.told(EventKind::Maddened, 1) == 1 && r.w.figments(r.foe(), r.me()) == 2);
  r.looks(false), r.step(20);
  const float most = r.foe().madness;
  r.step(40);
  CHECK(r.foe().madness == most);                        // it doesn't let go at once
  r.step(110);
  CHECK(r.foe().madness < most - .05f && r.foe().madness > most - .12f);
  r.step(60 * 8);
  CHECK(r.foe().madness == 0 && r.w.figments(r.foe(), r.me()) == 0);
}
TEST(court, copies_stand_beside_it_and_change_places) {
  Court r;
  r.looks(true);
  std::set<int> places;
  for (int i = 0; i < 60 * 40; ++i) {
    r.theirs().madness = .4f, r.theirs().madBy = 0, r.step();
    if (i % 150 != 100) continue;
    const vec2 a = r.w.figment(r.foe(), r.me(), 0), b = r.w.figment(r.foe(), r.me(), 1);
    CHECK(glm::distance(a, b) > 1.2f && glm::distance(a, r.me().pos) > 1.2f && glm::distance(b, r.me().pos) > 1.2f && glm::distance(a, r.me().pos) < 5.5f);
    places.insert(int(a.y > r.me().pos.y) + int(b.y > r.me().pos.y));
  }
  CHECK(places.size() == 3);                             // the real one is left, right and in the middle
}
TEST(court, the_third_act) {
  Court r;
  r.looks(true);
  r.theirs().madness = .999f, r.theirs().madBy = 0;
  r.foes.move = {0, 1}, r.step(9);
  CHECK(r.foe().undone && r.told(EventKind::Entranced) == 1 && r.w.unmasked(r.me()) && r.w.act(r.foe()) == 3 && r.w.figments(r.foe(), r.me()) == 4);
  for (int n = 0; n < 4; ++n) for (int o = 0; o < n; ++o) CHECK(glm::distance(r.w.figment(r.foe(), r.me(), n), r.w.figment(r.foe(), r.me(), o)) > 1.2f);
  const vec2 from = r.foe().pos;
  const int before = r.casts;
  r.step(30);
  CHECK(r.foe().pos.y > from.y + 1 && std::abs(r.foe().pos.x - from.x) < .1f);      // it goes where it likes
  r.foes.move = {0, 0}, r.foeTap(Attack), r.step(20);
  CHECK(r.casts > before);
  r.step(60 * 6);
  CHECK(r.foe().undone && r.told(EventKind::Entranced) == 1);   // for as long as it looks
  r.looks(false), r.step(60 * 5);
  CHECK(r.foe().undone && r.foe().madness < 1);
  r.step(60 * 4);
  CHECK(!r.foe().undone && r.told(EventKind::Woken) == 1 && !r.w.unmasked(r.me()) && r.w.act(r.foe()) == 2 && r.foe().madness > .6f);
  r.looks(true), r.step(30);
  CHECK(!r.foe().undone);                               // not again before the meter is full
  r.theirs().madness = 1, r.step();
  CHECK(r.foe().undone);
  r.own().health = 0, r.step(5);
  CHECK(!r.w.unmasked(r.me()));
}
TEST(court, madness_wears_the_magic_resistance_down) {
  Court r;
  r.looks(false);
  const float armour = r.w.resist(r.foe(), DamageType::Magical), skin = r.w.resist(r.foe(), DamageType::Physical);
  for (const float much : {.1f, .5f, .8f, 1.f}) {
    r.theirs().madness = much, r.theirs().madBy = 0;
    NEAR(r.w.resist(r.foe(), DamageType::Magical), armour - .3f * much, 1e-4);
    NEAR(r.w.resist(r.foe(), DamageType::Physical), skin, 1e-4);
  }
}
TEST(court, tatters_hit_both_ways) {
  Court r({4, 0});
  r.in.aim = r.foe().pos;
  r.tap(Attack);
  int most = 0;
  for (int i = 0; i < 100; ++i) r.step(), most = std::max(most, int(r.w.projectiles().size()));
  CHECK(most == 3 && r.w.projectiles().empty());
  CHECK(r.hits >= 2 && r.hits <= 6);
  std::printf("  %d hits from one throw\n", r.hits);
  Court s({4, 0}, Brain::Human, field({{{6, 0}, {.3f, 3}}}));      // and come back from a wall
  s.in.aim = s.foe().pos, s.tap(Attack), s.step(100);
  CHECK(s.hits >= 2 && s.told(EventKind::Returned) == 0);
}
TEST(court, a_script_is_chosen_with_the_keys) {
  Court r;
  r.in.aim = r.foe().pos;
  r.in.hold[Skill] = true, r.step(20);                   // the key that opened it is still down
  CHECK(r.me().scripting > 3 && r.me().scriptFor == 1 && r.told(EventKind::Scripting) == 1 && r.told(EventKind::Scripted) == 0);
  r.in.hold[Skill] = false, r.step(5);
  const vec2 at = r.me().pos;
  r.tap(Dash);
  CHECK(r.me().scripting == 0 && r.me().pos == at && !r.me().dashing && r.told(EventKind::Scripted, Dash) == 1);
  CHECK(r.w.scripted(r.foe()) == Dash && r.w.scriptLeft(r.foe()) > 5);
  const float health = r.foe().health;
  r.foeTap(Skill), r.step(40);
  CHECK(r.told(EventKind::OffScript) == 0 && r.foe().health == health);
  const float mad = r.foe().madness;
  r.foeTap(Dash), r.step(5);
  CHECK(r.told(EventKind::OffScript) == 1 && r.foe().health < health - 15 && r.foe().madness > mad + .2f && r.w.scripted(r.foe()) == 0);
  r.step(80), r.foeTap(Dash), r.step(5);
  CHECK(r.told(EventKind::OffScript) == 1);              // once
}
TEST(court, each_key_names_the_same_one_of_the_other) {
  for (int slot : {Skill, Skill2, Ult, Dash}) {
    Court r;
    r.in.aim = r.foe().pos, r.tap(Skill), r.step(20), r.tap(slot);
    CHECK(r.w.scripted(r.foe()) == slot);
  }
  Court r;                                               // it has no third skill
  r.in.aim = r.foe().pos, r.tap(Skill), r.step(20), r.tap(Skill3);
  CHECK(r.w.scripted(r.foe()) == 0 && r.me().scripting > 0 && r.w.things().empty());
  r.in.hold[Attack] = true, r.step(20), r.in.hold[Attack] = false;
  CHECK(!r.w.projectiles().empty());                     // fights on meanwhile
}
TEST(court, a_script_needs_somebody_and_can_be_put_away) {
  Court r({6, 0}, Brain::Human, field({{{3, 0}, {.3f, 6}}}));
  CHECK(!r.w.audience(r.me()) && !r.w.ready(r.me(), Skill));
  r.tap(Skill), r.step(20);
  CHECK(r.casts == 0 && r.me().scripting == 0);
  Court s;
  s.in.aim = s.foe().pos, s.tap(Skill), s.step(60 * 5);
  CHECK(s.told(EventKind::Shelved) == 1 && s.told(EventKind::Scripted) == 0 && s.me().cooldown[Skill] < 1.5f);
  s.step(90), s.tap(Skill), s.step(20);
  CHECK(s.me().scripting > 0);
}
TEST(court, a_mask_that_is_struck_from_the_front) {
  for (const bool front : {true, false}) {
    Court r({3, 0});
    r.in.aim = {front ? 5.f : -5.f, 0}, r.step(30);
    r.tap(Skill2), r.step(10);
    CHECK(r.me().masked > 1.5f);
    r.foes.aim = r.me().pos;
    const float before = r.foe().madness;
    r.foeTap(Skill), r.step(35);
    CHECK((r.told(EventKind::Beheld) == 1) == front && (r.foe().madness > before + .12f) == front);
  }
}
TEST(court, a_curtain_hides_from_one_side_only) {
  Court r({8, 0});
  r.in.aim = {4, 0}, r.tap(Skill3), r.step(50);
  CHECK(r.w.things().size() == 1);
  CHECK(r.w.canSee(r.me(), r.foe()) && !r.w.canSee(r.foe(), r.me()) && r.w.beholds(r.foe(), r.me()) == 0);
  r.in.aim = r.foe().pos, r.tap(Attack), r.step(60);
  CHECK(r.hits > 0);                                     // no wall
  r.foes.move = {0, 1}, r.step(110), r.foes.move = {0, 0};
  CHECK(r.w.canSee(r.foe(), r.me()));                    // around the end of it
}
TEST(court, leaves_its_robes) {
  Court r({5, 0});
  r.in.move = {0, 1}, r.in.aim = r.foe().pos;
  const vec2 at = r.me().pos;
  r.tap(Dash), r.step(4);
  CHECK(!r.w.canSee(r.foe(), r.me()) && r.w.canSee(r.me(), r.foe()) && r.w.robes(r.me()) && glm::distance(r.w.robes(r.me())->pos, at) < .4f);
  r.in.move = {0, 0}, r.step(40);
  CHECK(r.w.canSee(r.foe(), r.me()) && glm::distance(r.me().pos, at) > 3.5f && r.w.robes(r.me()));
  r.step(60 * 5);
  CHECK(!r.w.robes(r.me()));
}
TEST(court, madness_is_an_effect_with_a_stack_for_every_hundredth) {
  Court r;
  const int kind = r.w.def(0).court.gauge;
  const auto shown = [&] { return r.w.stacks(r.foe(), kind); };
  r.step();
  CHECK(r.w.lasting(kind).name == "Madness" && shown() == 0);
  r.looks(true);
  int first = 0;                                         // steps until the first act, from the moment it has turned around
  for (int i = 0, last = 0; r.w.act(r.foe()) < 1 && i < 2000; ++i, last = shown()) {
    r.step(), first += r.foe().madness > 0;
    CHECK(shown() >= last && shown() <= last + 1);
  }
  CHECK(shown() == 30);
  NEAR(float(first) * World::kStep, .3f / .055f, .03f);       // as long as it always took
  CHECK(r.w.burden(r.foe()) == 0);                       // nothing that counts or doubles stacks gets at it
  r.looks(false), r.step(20);
  r.theirs().madness = .5999f, r.step(); CHECK(shown() == 59);
  r.theirs().madness = .6f, r.theirs().unseen = 0, r.step(); CHECK(shown() == 60 && r.w.act(r.foe()) == 2);
  r.theirs().madness = .9999f, r.looks(true), r.step(12); CHECK(shown() == 100 && r.w.act(r.foe()) == 3);
  r.looks(false), r.step(60 * 7); CHECK(shown() == 76 || shown() == 77);      // and as slow to go
  r.theirs().madness = .01f, r.step(60); CHECK(shown() == 0 && r.foe().lasting.empty());
}
TEST(court, nobody_forgets_on_its_stage) {
  Court r({5, 0});
  r.in.aim = r.foe().pos, r.tap(Ult), r.step(70);
  r.theirs().madness = .5f, r.theirs().madBy = 0, r.looks(false), r.step(120);
  CHECK(r.w.staged(r.foe()));
  NEAR(r.foe().madness, .5f, .001f);
  r.tap(Attack);
  int most = 0;
  for (int i = 0; i < 15; ++i) r.step(), most = std::max(most, int(r.w.projectiles().size()));
  CHECK(most == 5);
  r.step(60 * 5);
  CHECK(r.foe().madness < .48f && r.w.things().empty() && r.w.projectiles().empty());
}
TEST(court, mistakes_in_files) {
  const std::string good = slurp(VOR_ASSETS "/characters/aldane.json");
  const auto swap = [&](const std::string& from, const std::string& to, const char* mention) {
    std::string s = good;
    const size_t at = s.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) rejects(true, s.replace(at, from.size(), to), mention);
  };
  swap("\"grows\": 0.055", "\"grows\": 0", "grows");
  swap("\"acts\": [0.3, 0.6]", "\"acts\": [0.3]", "acts");
  swap("\"copies\": [2, 3, 4]", "\"copies\": 3", "copies");
  swap("\"returns\": true", "\"returns\": true, \"splash\": 1", "returns");
  swap("\"halfAngle\": 75, ", "", "halfAngle");
  swap("\"area\": 6.5", "\"area\": 0", "area");
  std::vector<CharacterDef> c(1);
  std::string err;
  CHECK(loadCharacter(VOR_ASSETS "/characters/aldane.json", c[0], err));
  c[0].court.script = "nothing";
  CHECK(!link(c, err) && err.find("nothing") != std::string::npos);
}
TEST(court, plays_on_alike_after_loading) {
  ArenaDef ruins;
  std::string err;
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err));
  Court a({3, 0}, Brain::Bot, ruins, "tack");
  a.own().brain = Brain::Bot, a.own().health = a.theirs().health = 5000;
  int trances = 0, scripts = 0;
  for (int i = 0; i < 90; ++i) {
    Court b({3, 0}, Brain::Bot, ruins, "tack");
    CHECK(b.w.load(a.w.save()) && a.w.checksum() == b.w.checksum());
    for (int n = 0; n < 45; ++n) a.step(), b.step(), trances += count(a.w, EventKind::Entranced), scripts += count(a.w, EventKind::Scripted);
    CHECK(a.w.checksum() == b.w.checksum());
  }
  std::printf("  %d trances, %d scripts\n", trances, scripts);
  CHECK(trances > 0 && scripts > 0);
}

// ---- a clapper on a chain
struct Bell : Rig {
  static std::vector<CharacterDef> who() {
    std::vector<CharacterDef> c(2);
    std::string err;
    CHECK(loadCharacter(VOR_ASSETS "/characters/vane.json", c[0], err));
    c[1] = brawler(), c[1].health = 1000;
    CHECK(link(c, err));
    if (!err.empty()) std::printf("  %s\n", err.c_str());
    for (AbilityDef& a : c[0].abilities) a.warmup = 0;
    return c;
  }
  std::vector<Event> seen;
  float turn = 0;
  explicit Bell(vec2 foe = {12, 8}, ArenaDef a = flat(), vec2 me = {0, 0}) : Rig(std::move(a), who(), 1, me, Brain::Dummy, foe) { in.aim = me + vec2(0, 5); step(30), seen.clear(); }
  void step(int n = 1) { while (n-- > 0) { Rig::step(); seen.insert(seen.end(), w.events().begin(), w.events().end()); } }
  void tap(int slot) { in.hold[slot] = true; step(); in.hold[slot] = false; step(); }
  // A good hand: the pointer stays a quarter of a turn ahead of the clapper.
  void swing(int n, float ahead = 1.2f) { while (n-- > 0) { const vec2 d = me().bob - me().pos; in.aim = me().pos + dirOf(std::atan2(d.x, d.y) + ahead) * 5.f; step(); } }
  float speed() const { return glm::length(me().bobVel); }
  Fighter& own() { return const_cast<Fighter&>(me()); }
  Fighter& theirs() { return const_cast<Fighter&>(foe()); }
  int told(EventKind k) const { return int(std::count_if(seen.begin(), seen.end(), [&](const Event& e) { return e.kind == k; })); }
  const Event* last(EventKind k) const { for (size_t i = seen.size(); i-- > 0;) if (seen[i].kind == k) return &seen[i]; return nullptr; }
  // Right before the foe, this fast.
  float strikes(float v) {
    const float before = foe().health;
    own().clapper = Clapper::Held, own().rope = 3.2f, own().rung.assign(2, 0.f);
    own().bob = me().pos + vec2(3.1f, -1.2f) * (3.2f / 3.324f), own().bobVel = {0, v};
    theirs().pos = me().pos + vec2(3.05f, .3f);
    in.aim = me().bob;
    step(v > 10 ? 6 : 24);
    return before - foe().health;
  }
};
TEST(bell, an_arm_ahead_of_it_makes_it_fast) {
  Bell r;
  CHECK(r.me().clapper == Clapper::Held && r.speed() < 1);
  r.swing(150);
  const float good = r.speed();
  CHECK(good > 11 && good < 16);
  NEAR(glm::distance(r.me().bob, r.me().pos), 3.2f, .1f);
  r.in.aim = r.me().bob, r.step(1);
  for (int i = 0; i < 240; ++i) r.in.aim = r.me().bob, r.step();
  CHECK(r.speed() < 2);                                // nobody pulls
  Bell wild;                                           // a pointer that runs away from it gets nothing done
  float a = 0, most = 0;
  for (int i = 0; i < 240; ++i) a += .25f, wild.in.aim = dirOf(a) * 5.f, wild.step(), most = std::max(most, i > 60 ? wild.speed() : 0.f);
  std::printf("  %.1f m/s in a good hand, %.1f in a wild one\n", double(good), double(most));
  CHECK(most < good * .55f);
}
TEST(bell, a_shorter_chain_is_faster) {
  Bell a, b;
  a.swing(120), b.swing(120);
  b.in.hold[Attack] = true;
  float most = 0;
  for (int i = 0; i < 20; ++i) a.swing(1), b.swing(1), most = std::max(most, b.speed());
  CHECK(most > a.speed() * 1.15f && glm::distance(b.me().bob, b.me().pos) < 2.3f);
  CHECK(b.casts == 0);                                 // it is no blow
  b.in.hold[Attack] = false, b.swing(30);
  NEAR(glm::distance(b.me().bob, b.me().pos), 3.2f, .15f);
}
TEST(bell, only_speed_hurts) {
  Bell r({3.05f, .3f});
  const float touch = r.strikes(3), half = r.strikes(10), full = r.strikes(19);
  std::printf("  %.1f at 3 m/s, %.1f at 10, %.1f at 19\n", double(touch), double(half), double(full));
  CHECK(touch > 0 && touch < 3 && half > 6 && half < 20 && full > 36 && full < 39);
  CHECK(r.last(EventKind::Hit) && r.last(EventKind::Hit)->fx == "clapper_full");
  CHECK(r.speed() < 9);                                // it gives most of its speed away
}
TEST(bell, stone_stops_it) {
  ArenaDef a = flat();
  a.walls.push_back({{3, 0}, {.5f, 3}, 0, false, false});
  Bell r({12, 8}, a);
  r.own().rope = 2.2f, r.own().bob = {0, 2.2f}, r.own().bobVel = {16, 0};
  for (int i = 0; i < 40 && !r.told(EventKind::Clanged); ++i) { r.in.aim = r.me().bob, r.step(); CHECK(r.me().bob.x < 2.2f); }
  CHECK(r.told(EventKind::Clanged) == 1 && r.last(EventKind::Clanged)->amount > 8 && r.speed() < 5);
  // With something in the way of the chain nobody can pull, and in the end it comes back by itself.
  r.own().bob = {5, 0}, r.own().rope = 5, r.own().bobVel = {0, 0}, r.step(20);
  CHECK(r.me().clapper == Clapper::Held);
  r.step(20);
  CHECK(r.me().clapper == Clapper::Home);
  r.step(40);
  CHECK(r.me().clapper == Clapper::Held && r.told(EventKind::Returned) == 1);
}
TEST(bell, let_go_flies_the_way_it_was_going) {
  Bell r({2.9f, 6});
  r.own().rope = 3.2f, r.own().bob = {3.2f, 0}, r.own().bobVel = {0, 17};
  r.in.aim = {-5, 0};                                  // that doesn't matter
  r.tap(Skill);
  r.step(28);
  CHECK(r.me().clapper == Clapper::Loose && r.foe().health < 980 && r.told(EventKind::Hit) == 1);
  const vec2 there = r.me().bob;
  CHECK(there.y > 4 && std::abs(there.x - 3.2f) < 1.5f);
  r.step(120);
  const float left = r.foe().health;
  CHECK(r.speed() == 0 && r.w.ability(r.me(), Skill).id == "come_home");
  r.in.hold[Attack] = true, r.swing(30), r.in.hold[Attack] = false;
  CHECK(r.foe().health == left);                       // he has nothing left to hit with
  const vec2 lies = r.me().bob;
  Bell walks({12, 8});
  walks.own().clapper = Clapper::Loose, walks.own().bob = {3, 0}, walks.own().bobVel = {0, 0}, walks.own().bobTime = 1;
  walks.in.move = {1, 0}, walks.step(40);
  CHECK(walks.me().clapper == Clapper::Held);          // picked up
  r.tap(Skill), r.step(60);
  CHECK(r.me().clapper == Clapper::Held && glm::distance(lies, r.me().pos) > 3 && r.w.ability(r.me(), Skill).id == "let_go");
  CHECK(r.me().rack[Skill][0] > 1);                   // not again at once
}
TEST(bell, anchor_swings_him_around_and_lets_him_fly) {
  Bell r({3, 1});
  r.in.aim = {4, 0}, r.in.move = {0, 1}, r.in.hold[Skill2] = true;
  r.step(24);
  CHECK(r.me().clapper == Clapper::Moored && r.told(EventKind::Moored) == 1 && r.foe().health < 1000);
  NEAR(r.me().bob.x, 4, .2);
  const vec2 hook = r.me().bob;
  const float far = glm::distance(r.me().pos, hook);
  const vec2 from = r.me().pos;
  r.step(20);
  CHECK(glm::distance(r.me().pos, from) > 2);
  NEAR(glm::distance(r.me().pos, hook), far, .2);
  r.in.hold[Skill2] = false, r.in.move = {0, 0};
  r.step(2);
  CHECK(r.me().clapper == Clapper::Held && r.told(EventKind::Launched) == 1 && r.last(EventKind::Launched)->amount > 8);
  const vec2 off = r.me().pos;
  r.step(20);
  CHECK(glm::distance(r.me().pos, off) > 1.8f);        // no legs are that fast
  Bell held;                                           // it doesn't hold forever
  held.in.aim = {4, 0}, held.in.hold[Skill2] = true, held.step(180);
  CHECK(held.told(EventKind::Launched) == 1);
}
TEST(bell, counterweight_changes_places) {
  Bell r;
  r.own().rope = 3.2f, r.own().bob = {3.2f, 0}, r.own().bobVel = {0, 14};
  r.tap(Skill3);
  r.step(3);
  CHECK(r.me().pos.x > 2.6f && r.me().bob.x < 1.2f && r.speed() > 9);
  Bell far;
  far.own().clapper = Clapper::Loose, far.own().bob = {8, 2}, far.own().bobVel = {0, 0}, far.own().bobTime = 1;
  far.tap(Skill3), far.step(4);
  NEAR(far.me().pos.x, 8, .3);
  Bell off;                                   // and off the screen, from one end of the place to the other
  off.own().pos = {-11, 0}, off.own().clapper = Clapper::Loose, off.own().bob = {11, 0}, off.own().bobVel = {0, 0}, off.own().bobTime = 1;
  off.tap(Skill3), off.step(4);
  NEAR(off.me().pos.x, 11, .3);
  NEAR(off.me().bob.x, -11, .3);
}
TEST(bell, ride_is_as_fast_as_the_clapper) {
  const auto ridden = [](float v) { Bell r; r.own().rope = 3.2f, r.own().bob = {3.2f, 0}, r.own().bobVel = {0, v}; r.in.aim = {5, 0}; const vec2 from = r.me().pos; r.tap(Dash), r.step(24); return glm::distance(r.me().pos, from); };
  const float slow = ridden(2), fast = ridden(18);
  std::printf("  %.1f m behind a slow one, %.1f behind a fast one\n", double(slow), double(fast));
  CHECK(slow < 1.2f && fast > 3.5f && fast < 8);
}
TEST(bell, a_knell_grows_until_a_weak_blow) {
  Bell r({3.05f, .3f});
  r.tap(Ult), r.step(30);
  CHECK(r.me().tolling > 5);
  const float one = r.strikes(19), two = r.strikes(19), three = r.strikes(19);
  std::printf("  %.1f, %.1f, %.1f\n", double(one), double(two), double(three));
  CHECK(r.told(EventKind::Tolled) == 3 && r.me().tolls == 3);
  NEAR(two / one, 1.3, .03);
  NEAR(three / one, 1.6, .03);
  r.strikes(9);
  CHECK(r.me().tolling == 0 && r.told(EventKind::TollOver) == 1 && r.last(EventKind::TollOver)->pick == 1);
  Bell quiet;
  quiet.tap(Ult), quiet.step(30);
  for (int i = 0; i < 380; ++i) quiet.in.aim = quiet.me().bob, quiet.step();
  CHECK(quiet.told(EventKind::TollOver) == 1 && quiet.last(EventKind::TollOver)->pick == 0);      // its time is up
}
TEST(bell, hangs_on_him_again_after_a_death) {
  Bell r;
  r.own().clapper = Clapper::Loose, r.own().bob = {8, 2}, r.own().bobTime = 1, r.own().tolling = 3;
  r.own().health = 0, r.own().act = Act::Dead, r.own().actTime = 0;
  for (int i = 0; i < 900 && r.me().act == Act::Dead; ++i) r.step();
  CHECK(r.me().act != Act::Dead && r.me().clapper == Clapper::Held && glm::distance(r.me().bob, r.me().pos) < 3.5f && r.me().tolling == 0);
}
TEST(bell, swings_on_alike_after_loading) {
  ArenaDef ruins;
  std::string err;
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", ruins, err));
  auto defs = shipped();
  std::rotate(defs.begin(), defs.end() - 1, defs.end());
  const auto make = [&] { World w(ruins, defs, 5); w.addFighter(0, 0, Brain::Bot, {-6, 0}); w.addFighter(0, 1, Brain::Bot, {6, 0}); return w; };
  World a = make();
  int rings = 0, thrown = 0;
  for (int i = 0; i < 80; ++i) {
    World b = make();
    CHECK(b.load(a.save()) && a.checksum() == b.checksum());
    for (int n = 0; n < 45; ++n) a.step({}), b.step({}), rings += count(a, EventKind::Clanged), thrown += count(a, EventKind::Returned) + count(a, EventKind::Moored);
    CHECK(a.checksum() == b.checksum());
  }
  std::printf("  rang against stone %d times, thrown or moored %d times\n", rings, thrown);
  CHECK(rings > 0 && thrown > 0);
}
TEST(bell, mistakes_in_bells) {
  const std::string good = slurp(VOR_ASSETS "/characters/vane.json");
  const auto swap = [&](const std::string& from, const std::string& to, const char* mention) {
    std::string s = good;
    const size_t at = s.find(from);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) rejects(true, s.replace(at, from.size(), to), mention);
  };
  swap("\"chain\": 3.2", "\"chain\": 0", "chain");
  swap("\"reeled\": 1.5", "\"reeled\": 9", "reeled");
  swap("\"kind\": \"swing\"", "\"kind\": \"meleeCone\", \"halfAngle\": 60", "bell");
  swap("\"kind\": \"ride\"", "\"kind\": \"counter\", \"range\": 4", "bell");
  swap(", \"from\": \"away\"", "", "away");
}

int main(int argc, char** argv) {
  int ran = 0;
  if (argc > 1) running = argv[1];
  if (argc > 2) seedCount = std::max(1, std::atoi(argv[2]));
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
