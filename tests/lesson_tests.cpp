// The practice and the challenges of every fighter: the files can be read, and everything they ask for can really be done. Bots fight until each task has been fulfilled.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include "app/progress.h"
#include "sim/json_reader.h"
using namespace vor;
namespace {
int failures = 0;
void check(bool ok, int line, const char* what) { if (!ok) ++failures, std::printf("  line %d: failed: %s\n", line, what); }
#define CHECK(x) check((x), __LINE__, #x)
std::vector<CharacterDef> everybody() {
  std::vector<CharacterDef> out;
  std::string error;
  for (const auto& f : std::filesystem::directory_iterator(VOR_ASSETS "/characters")) {
    CharacterDef d;
    if (f.path().extension() != ".json") continue;
    CHECK(loadCharacter(f.path().string(), d, error));
    out.push_back(std::move(d));
  }
  CHECK(link(out, error));
  return out;
}
void possible(const std::vector<CharacterDef>& defs, const Lessons& lessons, const Mastery& mastery, size_t d, const ArenaDef& arena, const ShopDef& shop) {
  std::vector<LessonStep> steps = *lessons.of(int(d));
  for (const Challenge& c : mastery.challenges(int(d))) if (c.wins < 0) steps.push_back(c.step), steps.back().count = 1, steps.back().say = c.text;       // once is enough here
  std::vector<std::vector<LessonStep>> alone;
  for (const LessonStep& s : steps) alone.push_back({s});
  std::vector<Lesson> each(steps.size());
  for (size_t i = 0; i < steps.size(); ++i) each[i].begin(&alone[i]);
  int other = 0;
  while (defs[size_t(other)].id != "orrek") ++other;
  size_t left = steps.size();
  float needed = 0;
  for (uint32_t seed = 1; seed <= 6 && left; ++seed) {
    World w(arena, defs, seed, shop);
    w.market(Market::Open);
    w.addFighter(int(d), 0, Brain::Bot, arena.spawns[0]), w.addFighter(other, 1, Brain::Bot, arena.spawns[1]);
    w.setLevel(0, BotLevel::Hard), w.setLevel(1, BotLevel::Easy);
    w.seat();
    for (int t = 0; t < 60 * 60 && left; ++t, needed += World::kStep) {
      if (seed % 2 == 0) w.hasten(0);            // with everything ready all the time some bots do nothing but their ultimate
      w.step(Input{});
      left = 0;
      for (Lesson& l : each) {
        for (const Event& e : w.events()) l.event(w, e, 0);
        l.step(w, 0);
        left += !l.done();
      }
    }
  }
  if (left && defs[d].swarm.exists()) {            // sending flies out is something only people do
    World w(arena, defs, 1, shop);
    w.addFighter(int(d), 0, Brain::Human, arena.spawns[0]), w.addFighter(other, 1, Brain::Bot, arena.spawns[1]);
    w.setLevel(1, BotLevel::Easy);
    w.seat();
    for (int t = 0; t < 60 * 10; ++t, needed += World::kStep) {
      Input in;
      in.aim = arena.spawns[0] + glm::vec2(std::cos(float(t)), std::sin(float(t))) * 3.f;
      if (w.phase() == Phase::Fighting) in.hold[Skill3] = w.fighters()[0].posting <= 0 && t % 60 < 4, in.hold[Attack] = t % 20 > 16;
      w.step(in);
      left = 0;
      for (Lesson& l : each) { for (const Event& e : w.events()) l.event(w, e, 0); l.step(w, 0), left += !l.done(); }
    }
  }
  if (left && defs[d].clock.exists()) {            // and nobody but people looks ahead for a moment
    World w(arena, defs, 1, shop);
    w.addFighter(int(d), 0, Brain::Human, arena.spawns[0]), w.addFighter(other, 1, Brain::Bot, arena.spawns[1]);
    w.setLevel(1, BotLevel::Easy);
    w.seat();
    for (int t = 0; t < 60 * 5; ++t, needed += World::kStep) {
      Input in;
      in.grow = w.phase() == Phase::Fighting && t % 30 < 4;
      w.step(in);
      left = 0;
      for (Lesson& l : each) { for (const Event& e : w.events()) l.event(w, e, 0); l.step(w, 0), left += !l.done(); }
    }
  }
  std::printf("  %-8s %d steps, all of them done after %.0f s\n", defs[d].id.c_str(), int(steps.size()), double(needed));
  for (size_t i = 0; i < steps.size(); ++i) if (!each[i].done()) ++failures, std::printf("  nobody has managed: %s\n", steps[i].say.c_str());
}
void earned(const std::vector<CharacterDef>& defs, const Mastery& mastery) {
  const std::string file = (std::filesystem::temp_directory_path() / "voracity_progress_test.json").string();
  std::filesystem::remove(file);
  const int def = int(std::find_if(defs.begin(), defs.end(), [](const CharacterDef& d) { return d.id == "orrek"; }) - defs.begin());
  Progress p(mastery);
  p.open(file, defs);
  CHECK(p.level(def) == 1 && !p.dyed(def, 1) && p.owns(def, 0) && !p.owns(def, 1));
  p.wear(def, {1, 1});
  CHECK(p.look(def) == Look{});                  // nothing that isn't earned
  MatchReport won;
  won.sides.resize(2), won.sides[0].def = def, won.sides[0].team = 0, won.sides[1].team = 1, won.sides[0].score = 3, won.sides[0].dealt = 900;
  for (int team : {0, 1, 0, 0}) won.rounds.push_back({team, 40});
  Progress::Gain g = p.finish(won, 0);
  CHECK(g.def == def && g.before == 0 && g.points > 60 && p.of(def).points == g.points && p.of(def).wins == 1);
  const int easy = g.points;
  CHECK(p.finish(won, 2).points > easy);          // better bots bring more
  for (int i = 0; i < 3; ++i) p.finish(won, 2);
  const auto& all = mastery.challenges(def);
  const auto wins = std::find_if(all.begin(), all.end(), [](const Challenge& c) { return c.wins >= 0; });
  CHECK(wins != all.end() && p.got(def, *wins) == 4);      // the one on Easy doesn't count
  const int before = p.of(def).points;
  g = p.finish(won, 3);
  const int title = int(mastery.common().size() + size_t(wins - all.begin())) + 1;
  CHECK(g.points >= Mastery::kChallenge && p.of(def).points == before + g.points && g.news.size() >= 2 && p.owns(def, title));
  CHECK(mastery.title(def, title) == wins->title);
  p.wear(def, {1, uint8_t(title)});
  Progress again(mastery);
  again.open(file, defs);
  CHECK(again.look(def) == (Look{1, uint8_t(title)}) && again.of(def).points == p.of(def).points && again.of(def).wins == 6 && again.level(def) > 1);
  float part;
  CHECK(Mastery::levelOf(0, &part) == 1 && part == 0 && Mastery::levelOf(1000000, &part) == Mastery::kLevels && part == 1);
  std::filesystem::remove(file);
}
}
int main(int argc, char** argv) {
  const std::vector<CharacterDef> defs = everybody();
  Lessons lessons;
  Mastery mastery;
  ArenaDef arena;
  ShopDef shop;
  std::string error;
  CHECK(lessons.load(VOR_ASSETS "/ui/lessons.json", defs, error));
  CHECK(mastery.load(VOR_ASSETS "/ui/mastery.json", defs, error));
  if (!error.empty()) std::printf("  %s\n", error.c_str());
  CHECK(loadArena(VOR_ASSETS "/arena/ruins.json", arena, error) && loadShop(VOR_ASSETS "/items.json", shop, error));
  if (!mastery.dyes.empty()) earned(defs, mastery);
  const auto shown = jsonio::readFile(VOR_ASSETS "/ui/roster.json").at("order").get<std::vector<std::string>>();
  for (size_t d = 0; d < defs.size(); ++d) if (argc < 2 || defs[d].id == argv[1]) {
    if (const auto* steps = lessons.of(int(d))) { CHECK(steps->size() >= 4 && steps->size() <= 9 && mastery.challenges(int(d)).size() == 3); possible(defs, lessons, mastery, d, arena, shop); }
    else if (std::find(shown.begin(), shown.end(), defs[d].id) != shown.end()) ++failures, std::printf("  %s has no practice\n", defs[d].id.c_str());
  }
  std::printf("%s\n", failures ? "FAILED" : "all passed");
  return failures ? 1 : 0;
}
