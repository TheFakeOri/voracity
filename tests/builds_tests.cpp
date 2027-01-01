// Builds: the text that players send each other, the file they are kept in, and what the game recommends. Arguments: [test name].
#include "app/builds.h"
#include "app/text_field.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <set>
#include <GLFW/glfw3.h>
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

ArenaDef flat() { ArenaDef a; a.name = "flat"; a.half = {20, 20}; a.spawns = {{-5, 0}, {5, 0}}; return a; }
struct Counter {                                             // at the counter of a shop, where everything is free unless it says otherwise
  World w;
  Input in[2];
  Counter(const std::vector<CharacterDef>& defs, const ShopDef& s, int who, Market m = Market::Open) : w(flat(), defs, 7, s) { w.addFighter(who, 0, Brain::Human, {-5, 0}), w.addFighter(who, 1, Brain::Dummy, {5, 0}); w.market(m); if (m == Market::Rounds) w.playTo(9), w.opening(0); w.step(in, 2); for (int i = 0; i < 600 && m == Market::Rounds && w.phase() != Phase::Shop; ++i) w.step(in, 2); }
  const Fighter& me() const { return w.fighters()[0]; }
  void order(uint8_t o) { in[0].order = o, w.step(in, 2), in[0].order = 0, w.step(in, 2); }
};

void share() {
  const ShopDef s = shelf();
  const Build b = items(s, {"whetstone", "butchers_hone", "winners_ledger", "crown_seal"});
  const auto plain = [](Build items) { Plan p; p.categories[0].items = std::move(items); return p; };
  const std::string text = shareText("Ismene Quarl", s, plain(b));
  CHECK(text == "Voracity build for Ismene Quarl: Whetstone > Butcher's Hone > Winner's Ledger > Crown Seal");
  const SharedBuild back = readShared(text, s);
  CHECK(back.found && back.plan == plain(b) && back.fighter == "Ismene Quarl" && back.unknown == 0);
  // What chats and people make of it
  CHECK(readShared("try this one\r\n> **" + text + "**\r\nit is great > trust me", s).plan.all() == b);
  CHECK(readShared("voracity BUILD for ismene quarl :  whetstone>BUTCHER\xE2\x80\x99S  hone >winners ledger> crown_seal", s).plan.all() == b);
  CHECK(readShared(text + " and then whatever you like", s).plan.all() == b);
  CHECK(readShared("Voracity build: Whetstone > Whetstone", s).plan.all() == items(s, {"whetstone"}));
  const SharedBuild newer = readShared("Voracity build for Somebody\x01\xC3\xA9: Whetstone > Sword of Tomorrow > Crown Seal", s);
  CHECK(newer.found && newer.unknown == 1 && newer.plan.all() == items(s, {"whetstone", "crown_seal"}));
  CHECK(std::all_of(newer.fighter.begin(), newer.fighter.end(), [](char c) { return c >= 32 && c < 127; }));
  for (const char* no : {"", "hello", "Voracity build", "Voracity build for Grudge", "Voracity build for Grudge:", "Voracity build for Grudge: > > >", "Voracity build for Grudge\n: Whetstone", "Voracity build: nothing of use"}) CHECK(!readShared(no, s).found);
  CHECK(!readShared(std::string(1 << 20, '>') + text, s).found);
  // Every item survives the way there and back, and nobody gets more than fits.
  std::string all = "Voracity build for Tack:";
  for (int i = 0; i < int(s.items.size()); ++i) {
    CHECK(readShared(shareText("Tack", s, plain({i})), s).plan.all() == Build{i});
    all += " > " + s.items[size_t(i)].name;
  }
  CHECK(readShared(all, s).plan.all().size() == kMostPlanned);
}
void sorted() {                                              // categories and notes, there and back
  const ShopDef s = shelf();
  const Build b = items(s, {"whetstone", "butchers_hone", "winners_ledger", "crown_seal"});
  Plan p;
  p.categories = {{"Early", false, {b[0], b[1]}}, {"If they > dash", true, {b[2]}}, {"", false, {b[3]}}};
  p.notes = {{b[0], "first > of all, [really] \"now\""}, {b[3], "it's late"}};
  p.tidy();
  CHECK(p.note(b[0]) == "first > of all, (really) 'now'" && p.note(b[1]).empty());
  const std::string text = shareText("Grudge", s, p);
  CHECK(text == "Voracity build for Grudge: [Early] Whetstone \"first > of all, (really) 'now'\" > Butcher's Hone [If they > dash] (optional) Winner's Ledger [] Crown Seal \"it's late\"");
  CHECK(readShared(text, s).plan == p && readShared("**" + text + "**\nsee you [later] \"friend\"", s).plan == p && readShared("\"" + text + "\"", s).plan == p);
  std::string phone = text;                                  // which likes its quotes curly
  bool open = true;
  for (size_t at = 0; (at = phone.find('"', at)) != std::string::npos; at += 3, open = !open) phone.replace(at, 1, open ? "\xE2\x80\x9C" : "\xE2\x80\x9D");
  for (size_t at = 0; (at = phone.find('\'', at)) != std::string::npos; at += 3) phone.replace(at, 1, "\xE2\x80\x99");
  CHECK(readShared(phone, s).plan == p);
  CHECK(readShared("Voracity build for X: Whetstone \"never ends > Crown Seal", s).plan.all() == (Build{b[0], b[3]}));
  CHECK(readShared("Voracity build for X: [Early] [Late] Whetstone [Empty]", s).plan.categories == (std::vector<Plan::Category>{{"Late", false, {b[0]}}}));
  CHECK(!readShared("Voracity build for X: [Early", s).found);
  // The largest build there can be
  Plan most;
  most.categories.assign(kMostCategories, {std::string(kLongestName, 'n'), true, {}});
  for (int i = 0; i < int(kMostPlanned); ++i) most.put(i, {i % int(kMostCategories), 99}), most.notes[i] = std::string(kLongestNote, 'w');
  Plan same = most;
  same.tidy();
  CHECK(same == most && most.full() && readShared(shareText("Ismene Quarl", s, most), s).plan == most);
  most.put(40, {0, 0});
  CHECK(most == same);
  // Moving things about
  CHECK(p.all() == b && p.needed() == (Build{b[0], b[1], b[3]}) && p.number(b[2]) == 2 && p.find(b[2]).category == 1);
  p.shift(b[1], 1), p.shift(b[0], -1);
  CHECK(p.categories[0].items == Build{b[0]} && p.categories[1].items == (Build{b[1], b[2]}));
  p.shift(b[1], -1), p.shift(b[3], 1);
  CHECK(p.all() == b && p.find(b[1]).category == 0);
  p.put(b[3], {0, 0});
  CHECK(p.categories[0].items == (Build{b[3], b[0], b[1]}) && p.note(b[3]) == "it's late");
  p.remove(b[3]);
  CHECK(!p.find(b[3]).there() && p.note(b[3]).empty());
  CHECK(plainWords("  a\n b\xD7\xA9  \"c\" ", 100) == "a b? 'c'" && plainWords("abcdef", 3) == "abc");
}

void imbued() {                                             // which ability an item is for
  const ShopDef s = shelf();
  const std::vector<CharacterDef> defs = cast();
  const Build b = items(s, {"whetstone", "ember_seal", "moss_seal", "crown_seal"});
  Plan p;
  p.categories = {{"Early", false, {b[0], b[1]}}, {"Late", true, {b[2], b[3]}}};
  p.imbues = {{b[1], Skill2}, {b[2], Dash}, {b[3], Ult}}, p.notes[b[1]] = "on (this) one";
  Plan same = p;
  same.imbues[s.find("thick_hide")] = Skill, same.tidy();    // it isn't in the build
  CHECK(same == p);
  const std::string text = shareText("Grudge", s, p);
  CHECK(text == "Voracity build for Grudge: [Early] Whetstone > Ember Seal (on ability 2) \"on (this) one\" [Late] (optional) Moss Seal (on dash) > Crown Seal (on ultimate)");
  CHECK(readShared(text, s).plan == p && readShared(text + " see you", s).plan == p);
  const Plan odd = readShared("Voracity build: whetstone (on dash) > EMBER seal ( On Ability 3 ) > Moss Seal (on ability 9) > Crown Seal (on", s).plan;
  CHECK(odd.find(b[0]).there() && odd.imbues == (std::map<int, int>{{b[1], Skill3}}));
  same.remove(b[1]);
  CHECK(same.imbue(b[1]) == 0 && same.imbue(b[2]) == Dash);
  const std::string path = VOR_TEST_TMP "/builds_imbued.json";
  std::filesystem::remove(path);
  { Builds mine; mine.open(path, s), mine.set("grudge", p); }
  { Builds mine; mine.open(path, s); CHECK(mine.of("grudge") == p); }
  std::ofstream(path) << R"({"grudge": {"categories": [{"items": ["whetstone", "ember_seal", "moss_seal"]}], "imbues": {"whetstone": "dash", "ember_seal": "attack", "moss_seal": "ultimate", "item_new": "dash", "crown_seal": 3}}})";
  { Builds mine; mine.open(path, s); CHECK(mine.of("grudge").imbues == (std::map<int, int>{{b[2], Ult}})); }
  std::filesystem::remove(path);
  // Only what the fighter can do is suggested, whoever the build was made for.
  int none = 0, some = 0;
  for (size_t i = 0; i < defs.size(); ++i) {
    if (defs[i].hidden) continue;
    Counter c(defs, s, int(i));
    for (const int item : {b[1], b[2], b[3], s.find("car_battery")})
      for (int slot = 0; slot < kInputSlots; ++slot) {
        Plan one;
        one.categories[0].items = {item}, one.imbues[item] = slot;
        const int says = suggested(c.w, c.me(), one, item);
        CHECK(says == (c.w.imbues(c.me(), item, slot) ? slot : 0));
        ++(says ? some : none);
      }
  }
  CHECK(none > 0 && some > 0);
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
    CHECK(mine.of("grudge").all() == b);
  }
  Plan sorted;
  sorted.categories = {{"Early", false, {b[2]}}, {"Situational", true, {b[0]}}, {"Later", false, {}}};
  sorted.notes[b[0]] = "against guns";
  {
    std::stringstream text;
    text << std::ifstream(path).rdbuf();
    CHECK(text.str().find("categories") == std::string::npos);         // a plain build stays a plain list
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("grudge").all() == b && mine.of("tack").all() == Build{b[0]});
    mine.toggle("grudge", b[0]);
    CHECK(mine.of("grudge").all() == (Build{b[1], b[2]}));
    mine.set("grudge", {});
    mine.undo("grudge"), mine.undo("grudge"), mine.undo("grudge");
    CHECK(mine.of("grudge").all() == b && !mine.undoable("grudge"));
    // No more than fit, however they come in
    for (int i = 0; i < 40; ++i) mine.toggle("hask", i);
    CHECK(mine.of("hask").full() && mine.of("hask").size() == kMostPlanned);
    mine.set("pell", sorted);
    CHECK(mine.of("pell") == sorted);
    mine.toggle("pell", b[1], 1), mine.toggle("pell", b[0]);
    CHECK(mine.of("pell").categories[1].items == Build{b[1]} && mine.of("pell").notes.empty());
    mine.undo("pell"), mine.undo("pell");
  }
  {
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("pell") == sorted && mine.of("grudge").all() == b);
  }
  // Fighters and items of another version stay in the file until that build is changed.
  std::ofstream(path) << R"({"grudge": ["thick_hide", "sword_of_tomorrow", 3, "thick_hide"], "somebody_new": ["whetstone", "item_new"], "tack": 7,
    "hask": {"categories": [{"name": "A \u05e9", "items": ["thick_hide", "item_new"]}, 5, {"name": 3, "items": ["thick_hide", "iron_ribs"], "optional": 1}], "notes": {"iron_ribs": "ok", "item_new": "no", "whetstone": "not in it"}}, "orsin": {}})";
  {
    Builds mine;
    mine.open(path, s);
    CHECK(mine.of("grudge").all() == Build{b[0]} && mine.of("tack").empty() && mine.of("orsin") == Plan{});
    CHECK(mine.of("hask").categories == (std::vector<Plan::Category>{{"A ?", false, {b[0]}}, {"", false, {b[1]}}}) && mine.of("hask").notes == (std::map<int, std::string>{{b[1], "ok"}}));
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

void writing() {
  TextField t;
  InputLayer in;
  const auto paste = [] { return std::string("  from\r\n\"afar\"  "); };
  using Did = TextField::Did;
  const auto write = [&](const char* what) { for (; *what; ++what) in.letter(char32_t(*what)); const Did d = t.update(in, paste); in.endFrame(); return d; };
  const auto press = [&](int key, bool control = false) { if (control) in.key(GLFW_KEY_LEFT_CONTROL, true); in.key(key, true); const Did d = t.update(in, paste); in.endFrame(), in.releaseAll(); return d; };
  t.start("", 20);
  CHECK(write("Early gam") == Did::Changed && write("") == Did::Nothing && t.text() == "Early gam" && t.cursor() == 9);
  press(GLFW_KEY_HOME), press(GLFW_KEY_RIGHT), write("x");
  CHECK(t.text() == "Exarly gam" && press(GLFW_KEY_BACKSPACE) == Did::Changed && t.text() == "Early gam");
  press(GLFW_KEY_DELETE);
  CHECK(t.text() == "Erly gam" && t.cursor() == 1);
  press(GLFW_KEY_RIGHT, true);
  CHECK(t.cursor() == 4);
  press(GLFW_KEY_END), press(GLFW_KEY_BACKSPACE, true);
  CHECK(t.text() == "Erly ");
  press(GLFW_KEY_V, true);
  CHECK(t.text() == "Erly from 'afar'" && t.cursor() == t.text().size());
  write("123456789");
  CHECK(t.text() == "Erly from 'afar'1234");                 // twenty and no more
  in.letter(0x5E9);
  CHECK(t.update(in, paste) == Did::Refused && t.text().size() == 20);
  in.endFrame();
  // A key that is held repeats. What was pressed between two frames keeps its order.
  t.start("abcdef", 20);
  in.key(GLFW_KEY_BACKSPACE, true), in.repeat(GLFW_KEY_BACKSPACE), in.letter('x'), in.key(GLFW_KEY_LEFT, true), in.letter('y');
  t.update(in, paste);
  CHECK(t.text() == "abcdyx");
  in.endFrame(), in.releaseAll(), in.repeat(GLFW_KEY_BACKSPACE);
  CHECK(in.strokes().empty());
  // While somebody writes, letters are nothing but letters.
  for (const int k : {GLFW_KEY_M, GLFW_KEY_B, GLFW_KEY_SPACE, GLFW_KEY_W, GLFW_KEY_LEFT, GLFW_KEY_ENTER, GLFW_KEY_ESCAPE, GLFW_KEY_DOWN}) in.key(k, true);
  in.hush();
  CHECK(!in.keyPressed(GLFW_KEY_M) && !in.keyPressed(GLFW_KEY_B) && in.way() == glm::ivec2(0, 1) && in.confirmed() && in.back() && in.strokes().size() == 8);
}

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
        CHECK(c.w.suits(c.me(), b[n]) && c.w.deal(c.me(), b[n]) == Deal::Fine && nextOf(c.w, c.me(), b).item == b[n]);
        c.order(buying(b[n]));
        CHECK(had(c.w, c.me(), b[n]));
      }
      CHECK(nextOf(c.w, c.me(), b).item == -1);
      const Plan p = a.plan();
      CHECK(p.needed() == b && p.size() == b.size() + a.other.size() && nextOf(c.w, c.me(), p).item == -1);
      for (const Advice::Pick& o : a.other) CHECK(p.note(o.item) == o.when);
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
  CHECK(nextOf(c.w, c.me(), b).item == b[0]);
  c.order(buying(b[1]));                                     // straight to the better one: its part is done with
  CHECK(had(c.w, c.me(), b[0]) && nextOf(c.w, c.me(), b).item == b[2]);
  c.order(buying(b[2])), c.order(buying(b[3]));
  CHECK(nextOf(c.w, c.me(), b).item == -1);
  c.order(selling(c.w.placeOf(c.me(), b[2])));
  CHECK(nextOf(c.w, c.me(), b).item == b[2]);
  CHECK(costOf(s, b) == 500 + 750 + 500 + 3250);
  CHECK(costOf(s, items(s, {"iron_ribs", "thick_hide"})) == 1250 + 500 && costOf(s, {}) == 0);
}
void fusions() {                                            // an item of the build that has to be fused
  const std::vector<CharacterDef> defs = cast();
  ShopDef s = shelf();
  s.start = s.most = 60000;
  const auto orrek = int(std::find_if(defs.begin(), defs.end(), [](const CharacterDef& d) { return d.id == "orrek"; }) - defs.begin());
  const int oath = s.find("undying_oath"), grave = s.find("grave_refusal"), dressing = s.find("field_dressing"), flask = s.find("last_flask"), heart = s.find("heartwood"), root = s.find("stubborn_root"), stone = s.find("whetstone");
  // In training it is free.
  Counter free(defs, s, orrek);
  CHECK(lacking(free.w, free.me(), heart) == -1 && nextOf(free.w, free.me(), Build{heart, stone}).item == heart);
  Counter c(defs, s, orrek, Market::Rounds);
  World& w = c.w;
  const auto me = [&]() -> const Fighter& { return c.me(); };
  const auto order = [&](uint8_t o) { c.order(o); };
  CHECK(w.phase() == Phase::Shop && me().gold == 60000);
  const Build b{heart, oath, stone};
  const auto next = [&](int item, int whole) { const Next n = nextOf(w, me(), b); return n.item == item && n.whole == whole; };
  Plan p;
  p.categories = {{"Fuse", false, b}};
  CHECK(next(flask, heart) && lacking(w, me(), heart) == flask && !waits(w, me(), heart));
  CHECK(wanted(w, me(), p, flask) == heart && wanted(w, me(), p, root) == heart && wanted(w, me(), p, grave) == oath && wanted(w, me(), p, stone) == -1);
  order(buying(flask));
  CHECK(next(root, heart));
  order(buying(root));
  // Heartwood waits for its quest. What the oath needs is built from a part of it, so that has to wait too.
  CHECK(waits(w, me(), heart) && lacking(w, me(), heart) == -1 && next(stone, stone));
  order(buying(stone));
  CHECK(next(-1, -1));
  order(selling(w.placeOf(me(), flask)));
  CHECK(next(flask, heart));
  order(buying(flask));
  // Once the quest is done, here by asking for nothing
  ShopDef easy = s;
  easy.items[size_t(heart)].fuse.amount = 0;
  Counter later(defs, easy, orrek, Market::Rounds);
  later.order(buying(flask)), later.order(buying(root)), later.order(buying(stone));
  const Next ready = nextOf(later.w, later.me(), b);
  CHECK(ready.item == heart && ready.whole == heart && later.w.deal(later.me(), heart) == Deal::Fine && !waits(later.w, later.me(), heart));
  later.order(buying(heart));
  const Next after = nextOf(later.w, later.me(), b);
  CHECK(later.w.placeOf(later.me(), heart) >= 0 && had(later.w, later.me(), heart) && had(later.w, later.me(), flask) && wanted(later.w, later.me(), p, flask) == -1 && after.item == grave && after.whole == oath);
  later.order(buying(grave)), later.order(buying(dressing));
  CHECK(waits(later.w, later.me(), oath) && nextOf(later.w, later.me(), b).item == -1);
  // There and back, and what it costs: its parts, and those that are in the build anyway only once
  const std::string text = shareText("Orrek", s, p);
  CHECK(text == "Voracity build for Orrek: [Fuse] Heartwood > Undying Oath > Whetstone" && readShared(text, s).plan == p);
  CHECK(costOf(s, {heart}) == s.value(flask) + s.value(root) && costOf(s, {flask, root, heart}) == costOf(s, {heart}));
}
struct { const char* name; void (*run)(); } kTests[] = {{"share", share}, {"sorted", sorted}, {"imbued", imbued}, {"file", file}, {"writing", writing}, {"advice", advice}, {"next", next}, {"fusions", fusions}};
}
int main(int argc, char** argv) {
  bool any = false;
  for (const auto& t : kTests) if (argc < 2 || !std::strcmp(argv[1], t.name)) { any = true; const int before = failures; t.run(); std::printf("%s %s\n", failures == before ? "ok    " : "FAILED", t.name); }
  if (!any) std::printf("no test is called %s\n", argv[1]);
  return failures || !any ? 1 : 0;
}
