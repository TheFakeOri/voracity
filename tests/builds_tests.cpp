// Builds: the text that players send each other, the file they are kept in, and what the game recommends. Arguments: [test name].
#include "app/builds.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <set>
using namespace vor;
namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)

std::vector<CharacterDef> cast() {
  std::vector<CharacterDef> all;
  std::string err;
  for (const auto& file : std::filesystem::directory_iterator(VOR_ASSETS "/characters")) {
    all.emplace_back();
    if (!loadCharacter(file.path().string(), all.back(), err)) ++failures, std::printf("  %s\n", err.c_str());
  }
  if (!link(all, err)) ++failures, std::printf("  %s\n", err.c_str());
  return all;
}
ShopDef shelf() { ShopDef s; std::string err; if (!loadShop(VOR_ASSETS "/items.json", s, err) || !link(s, cast(), err)) ++failures, std::printf("  %s\n", err.c_str()); return s; }
Build items(const ShopDef& s, std::initializer_list<const char*> ids) { Build b; for (const char* id : ids) { const int i = s.find(id); CHECK(i >= 0); b.push_back(i); } return b; }

void share() {
  const ShopDef s = shelf();
  const Build b = items(s, {"whetstone", "butchers_hone", "winners_ledger", "crown_seal"});
  const std::string text = shareText("Ismene Quarl", s, b);
  CHECK(text == "Voracity build for Ismene Quarl: Whetstone > Butcher's Hone > Winner's Ledger > Crown Seal");
  const SharedBuild back = readShared(text, s);
  CHECK(back.found && back.items == b && back.fighter == "Ismene Quarl" && back.unknown == 0);
  // What chats and people make of it
  CHECK(readShared("try this one\r\n> **" + text + "**\r\nit is great > trust me", s).items == b);
  CHECK(readShared("voracity BUILD for ismene quarl :  whetstone>BUTCHER\xE2\x80\x99S  hone >winners ledger> crown_seal", s).items == b);
  CHECK(readShared(text + " and then whatever you like", s).items == b);
  CHECK(readShared("Voracity build: Whetstone > Whetstone", s).items == items(s, {"whetstone"}));
  const SharedBuild newer = readShared("Voracity build for Somebody\x01\xC3\xA9: Whetstone > Sword of Tomorrow > Crown Seal", s);
  CHECK(newer.found && newer.unknown == 1 && newer.items == items(s, {"whetstone", "crown_seal"}));
  CHECK(std::all_of(newer.fighter.begin(), newer.fighter.end(), [](char c) { return c >= 32 && c < 127; }));
  for (const char* no : {"", "hello", "Voracity build", "Voracity build for Grudge", "Voracity build for Grudge:", "Voracity build for Grudge: > > >", "Voracity build for Grudge\n: Whetstone", "Voracity build: nothing of use"}) CHECK(!readShared(no, s).found);
  CHECK(!readShared(std::string(1 << 20, '>') + text, s).found);
  // Every item survives the way there and back, and nobody gets more than fits.
  std::string all = "Voracity build for Tack:";
  for (int i = 0; i < int(s.items.size()); ++i) {
    CHECK(readShared(shareText("Tack", s, {i}), s).items == Build{i});
    all += " > " + s.items[size_t(i)].name;
  }
  CHECK(readShared(all, s).items.size() == kMostPlanned);
}

void file() {
  const ShopDef s = shelf();
  const std::string path = VOR_TEST_TMP "/builds_test.json";
  std::filesystem::remove(path);
  const Build b = items(s, {"thick_hide", "iron_ribs", "colossus_plate"});
  {
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("grudge").empty() && !mine.undoable("grudge"));
    for (const int i : b) mine.toggle("grudge", i);
    mine.toggle("tack", b[0]);
    CHECK(mine.of("grudge") == b && mine.placeIn("grudge", b[2]) == 2 && mine.placeIn("tack", b[2]) == -1);
  }
  {
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("grudge") == b && mine.of("tack") == Build{b[0]});
    mine.insert("grudge", b[2], 0);
    CHECK(mine.of("grudge") == (Build{b[2], b[0], b[1]}));
    mine.toggle("grudge", b[0]);
    CHECK(mine.of("grudge") == (Build{b[2], b[1]}));
    mine.set("grudge", {});
    mine.undo("grudge"), mine.undo("grudge"), mine.undo("grudge");
    CHECK(mine.of("grudge") == b && !mine.undoable("grudge"));
    // Twelve at most, however they come in
    for (int i = 0; i < 20; ++i) mine.toggle("hask", i);
    CHECK(mine.full("hask"));
    const Build twelve = mine.of("hask");
    mine.insert("hask", 30, 0);
    CHECK(mine.of("hask") == twelve);
  }
  // Fighters and items of another version stay in the file until that build is changed.
  std::ofstream(path) << R"({"grudge": ["thick_hide", "sword_of_tomorrow", 3, "thick_hide"], "somebody_new": ["whetstone", "item_new"], "tack": 7})";
  {
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("grudge") == Build{b[0]} && mine.of("tack").empty());
    mine.toggle("tack", b[1]);
  }
  std::stringstream text;
  text << std::ifstream(path).rdbuf();
  CHECK(text.str().find("sword_of_tomorrow") != std::string::npos && text.str().find("item_new") != std::string::npos);
  std::ofstream(path) << "{ broken";
  Builds mine;
  mine.open(path, s);
  CHECK(mine.of("grudge").empty());
  std::filesystem::remove(path);
}

ArenaDef flat() { ArenaDef a; a.name = "flat"; a.half = {20, 20}; a.spawns = {{-5, 0}, {5, 0}}; return a; }
struct Counter {                                             // at the counter of a shop where everything is free
  World w;
  Input in[2];
  Counter(const std::vector<CharacterDef>& defs, const ShopDef& s, int who) : w(flat(), defs, 7, s) { w.addFighter(who, 0, Brain::Human, {-5, 0}), w.addFighter(who, 1, Brain::Dummy, {5, 0}); w.market(Market::Open); w.step(in, 2); }
  const Fighter& me() const { return w.fighters()[0]; }
  void order(uint8_t o) { in[0].order = o, w.step(in, 2), in[0].order = 0, w.step(in, 2); }
};
void advice() {
  const std::vector<CharacterDef> defs = cast();
  const ShopDef s = shelf();
  std::map<std::string, Advice> all;
  std::string err;
  CHECK(loadAdvice(VOR_ASSETS "/builds.json", s, all, err));
  if (!err.empty()) std::printf("  %s\n", err.c_str());
  for (const auto& [id, a] : all) CHECK(std::any_of(defs.begin(), defs.end(), [&, id = id](const CharacterDef& d) { return d.id == id && !d.hidden; }));
  for (size_t i = 0; i < defs.size(); ++i) {
    if (defs[i].hidden) continue;
    const int before = failures;
    for (const bool own : {true, false}) {
      Counter c(defs, s, int(i));
      const Advice a = adviceFor(own ? all : std::map<std::string, Advice>{}, c.w, c.me());
      CHECK(a.own == own && !a.tip.empty() && !a.start.empty() && !a.core.empty() && !a.late.empty());
      for (const Build* row : {&a.start, &a.core, &a.late}) CHECK(row->size() <= 8);      // as many as fit in a row of the page
      CHECK(a.other.size() <= 8);
      if (!own) { for (const int item : a.all()) CHECK(c.w.suits(c.me(), item)); continue; }
      int first = 0;
      for (const int item : a.start) first += s.price[s.items[size_t(item)].tier - 1];
      CHECK(first <= s.start);                               // the first round's gold pays for the first row
      // All of it can be bought one after the other, without selling anything.
      const Build b = a.all();
      CHECK(b.size() == a.start.size() + a.core.size() + a.late.size());
      for (size_t n = 0; n < b.size(); ++n) {
        CHECK(c.w.suits(c.me(), b[n]) && c.w.deal(c.me(), b[n]) == Deal::Fine && nextOf(c.w, c.me(), b) == int(n));
        c.order(buying(b[n]));
        CHECK(had(c.w, c.me(), b[n]));
      }
      CHECK(nextOf(c.w, c.me(), b) == -1);
      for (const Advice::Pick& p : a.other) CHECK((p.item == s.find("monster_rounds") || c.w.suits(c.me(), p.item)) && p.when.size() < 24);
    }
    if (failures > before) std::printf("  ... with %s\n", defs[i].id.c_str());
  }
}
void next() {
  const std::vector<CharacterDef> defs = cast();
  const ShopDef s = shelf();
  const auto grudge = size_t(std::find_if(defs.begin(), defs.end(), [](const CharacterDef& d) { return d.id == "grudge"; }) - defs.begin());
  Counter c(defs, s, int(grudge));
  const Build b = items(s, {"thick_hide", "iron_ribs", "whetstone", "colossus_plate"});
  CHECK(nextOf(c.w, c.me(), b) == 0);
  c.order(buying(b[1]));                                     // straight to the better one: its part is done with
  CHECK(had(c.w, c.me(), b[0]) && nextOf(c.w, c.me(), b) == 2);
  c.order(buying(b[2])), c.order(buying(b[3]));
  CHECK(nextOf(c.w, c.me(), b) == -1);
  c.order(selling(c.w.placeOf(c.me(), b[2])));
  CHECK(nextOf(c.w, c.me(), b) == 2);
  CHECK(costOf(s, b) == 500 + 750 + 500 + 3250);
  CHECK(costOf(s, items(s, {"iron_ribs", "thick_hide"})) == 1250 + 500 && costOf(s, {}) == 0);
}
struct { const char* name; void (*run)(); } kTests[] = {{"share", share}, {"file", file}, {"advice", advice}, {"next", next}};
}
int main(int argc, char** argv) {
  bool any = false;
  for (const auto& t : kTests) if (argc < 2 || !std::strcmp(argv[1], t.name)) { any = true; const int before = failures; t.run(); std::printf("%s %s\n", failures == before ? "ok    " : "FAILED", t.name); }
  if (!any) std::printf("no test is called %s\n", argv[1]);
  return failures || !any ? 1 : 0;
}
