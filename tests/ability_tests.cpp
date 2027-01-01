// What the game tells about abilities (app/ability_info) against what the simulation does. Arguments: [test name].
#include "app/ability_info.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
using namespace vor;
using glm::vec2;
namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x); } } while (0)

std::vector<CharacterDef> cast() {
  std::vector<CharacterDef> all;
  for (const auto& file : std::filesystem::directory_iterator(VOR_ASSETS "/characters")) {
    CharacterDef c;
    std::string err;
    if (!loadCharacter(file.path().string(), c, err)) ++failures, std::printf("  %s\n", err.c_str());
    all.push_back(std::move(c));
  }
  std::string err;
  if (!link(all, err)) ++failures, std::printf("  %s\n", err.c_str());
  return all;
}
int find(const std::vector<CharacterDef>& all, const std::string& id) {
  for (size_t i = 0; i < all.size(); ++i) if (all[i].id == id) return int(i);
  ++failures, std::printf("  nobody is called %s\n", id.c_str());
  return 0;
}
// One of them next to somebody who takes a lot of blows, with items for the asking.
struct Trial {
  std::vector<CharacterDef> defs;
  ShopDef shop;
  World w;
  Input in[2];
  static std::vector<CharacterDef> with(std::vector<CharacterDef> all) {
    CharacterDef sack = all[size_t(find(all, "orrek"))];
    sack.id = "sack", sack.health = 100000, sack.hidden = true;
    all.push_back(sack);
    return all;
  }
  static ShopDef shelf() { ShopDef s; std::string err; if (!loadShop(VOR_ASSETS "/items.json", s, err)) ++failures, std::printf("  %s\n", err.c_str()); return s; }
  static ArenaDef flat() { ArenaDef a; a.name = "flat"; a.half = {20, 20}; a.spawns = {{-5, 0}, {5, 0}}; return a; }
  Trial(const std::string& id, float away) : Trial(id, away, cast()) {}
  Trial(const std::string& id, float away, const std::vector<CharacterDef>& all) : defs(with(all)), shop(shelf()), w(flat(), defs, 7, shop) {
    w.addFighter(find(defs, id), 0, Brain::Human, {0, 0}), w.addFighter(int(defs.size()) - 1, 1, Brain::Dummy, {away, 0});
    w.market(Market::Open);
    in[0].aim = {away, 0};
    while (w.phase() == Phase::Countdown) w.step(in, 2);
  }
  const Fighter& me() const { return w.fighters()[0]; }
  void step(int n = 1) { while (n-- > 0) w.step(in, 2); }
  void give(const char* id) {
    in[0].order = buying(shop.find(id)); step();
    in[0].order = 0; step();
    CHECK(w.placeOf(me(), shop.find(id)) >= 0);
  }
  void pick(int slot, int) {                      // the next choice of this key
    in[0].turn = 1, in[0].hold[slot] = true; step();
    in[0].turn = 0; step();
  }
  AbilityInfo info(int slot) const { return describe(defs, lastingOf(defs, shop), me().def, slot, w.choice(me(), slot), &w, &me()); }
  // All the damage of one use, wounds included. The key goes up again at once.
  float use(int slot, float seconds, bool& typed, DamageType type, float hold = 0) {
    for (int i = 0; i < 3600 && w.wait(me(), slot) > 0; ++i) step();
    float all = 0;
    in[0].hold[slot] = true;
    for (int i = 0; i < int(seconds * 60); ++i) {
      step();
      in[0].hold[slot] = float(i) < hold * 60;
      for (const Event& e : w.events()) if (e.kind == EventKind::Hit && e.fighter == 0 && e.item < 0) all += e.amount, typed &= e.type == type;
    }
    return all;
  }
};
float total(const AbilityInfo& info, float seconds = 1) {
  float all = 0;
  for (const AbilityInfo::Line& l : info.lines) if (l.gives == AbilityInfo::Gives::Damage) all += l.amount * (l.perSecond ? seconds : 1);
  return all;
}

// The sum of what is told is what arrives, and it is of that type, with and without items.
void numbers_are_those_of_the_fight() {
  struct Case { const char* who; int slot; float away, watch, burns; };
  for (const Case& c : {Case{"orrek", Attack, 1.4f, 1, 0}, {"orrek", Skill, 3, 1.5f, 0}, {"orrek", Dash, 2, 1, 0}, {"holgrun", Attack, 1.4f, 1, 0}, {"holgrun", Skill, 1.6f, 1.5f, 0}, {"holgrun", Dash, 2, 1, 0},
                        {"strafe", Attack, 1.2f, .39f, 0}, {"strafe", Skill, 3, 2.5f, 0}, {"strafe", Skill3, 3, 6, 4}, {"grudge", Attack, 1, .45f, 0}, {"grudge", Skill, 2, 10, 0}, {"grudge", Skill2, 1.3f, 1, 0}, {"grudge", Dash, 2, 1, 0},
                        {"tack", Attack, 1.4f, 1, 0}, {"hask", Attack, 3, .35f, 0}, {"hask", Skill, 1.5f, 1, 0}, {"hush", Attack, 1.4f, 1, 0}, {"hush", Skill3, 2, 1.5f, 0}, {"phase", Skill, 4, 1.5f, 0}, {"phase", Ult, 5, 3, 0}, {"maud", Skill2, 1, 1, 0}})
    for (const bool items : {false, true}) {
      Trial t(c.who, c.away);
      if (items) t.give("whetstone"), t.give("chipped_focus");
      const AbilityInfo info = t.info(c.slot);
      if (std::strcmp(c.who, "maud") == 0) { CHECK(info.lines.size() == 2 && info.lines[0].gives == AbilityInfo::Gives::Shield); continue; }
      bool typed = true;
      const float told = total(info, c.burns), done = t.use(c.slot, c.watch, typed, info.lines.empty() ? DamageType::Physical : info.lines.front().type);
      const float slack = c.burns > 0 ? told * .08f : std::strcmp(c.who, "hask") == 0 ? told * .011f : .02f;      // fire burns in bites, one more or less; Hask's light lets a little more in
      if (std::abs(told - done) > slack || !typed || told <= 0) ++failures, std::printf("  %s, %s%s: tells %g, does %g%s\n", c.who, info.name.c_str(), items ? " with items" : "", double(told), double(done), typed ? "" : ", of another type");
      for (const AbilityInfo::Line& l : info.lines) CHECK((l.amount > l.usual + 1e-3f) == items);
    }
}
// Ismene's blade and tools: charged to the full, held on a beam, and set down.
void the_blade_and_the_tools() {
  struct Case { int slot, pick; float away, hold, watch, burns; };
  for (const Case& c : {Case{Attack, 0, 1.4f, 0, .6f, 0}, {Skill, 0, 2.5f, 1.3f, 2.2f, 0}, {Skill3, 1, 3, 0, 3, 1.6f}, {Skill3, 2, 3, 0, 2, 0}, {Skill3, 3, 2, 0, 3, 0}, {Skill3, 4, 2, 0, 4, 0}})
    for (const bool items : {false, true}) {
      Trial t("ismene", c.away);
      if (items) t.give("whetstone"), t.give("chipped_focus");
      for (int i = 0; i < c.pick; ++i) t.in[0].hold[c.slot] = false, t.pick(c.slot, i + 1);
      CHECK(t.w.choice(t.me(), c.slot) == c.pick);
      const AbilityInfo info = t.info(c.slot);
      bool typed = true;
      const float told = total(info, c.burns), done = t.use(c.slot, c.watch, typed, info.lines.empty() ? DamageType::Physical : info.lines.front().type, c.hold);
      if (std::abs(told - done) > (c.burns > 0 ? told * .08f : .02f) || !typed || told <= 0) ++failures, std::printf("  ismene, %s%s: tells %g, does %g%s\n", info.name.c_str(), items ? " with items" : "", double(told), double(done), typed ? "" : ", of another type");
    }
  Trial t("ismene", 1.4f);
  const std::vector<std::string> notes = t.info(Attack).notes;
  CHECK(std::none_of(notes.begin(), notes.end(), [](const std::string& n) { return n.starts_with("If it meets nothing"); }));      // told only while the rule is on, see AbilityDef::missed
}
// What her wasps do is told for one dart of one of them.
void the_wasps_are_told() {
  for (const bool items : {false, true}) {
    Trial t("ismene", 4);
    if (items) t.give("chipped_focus");
    const AbilityInfo info = t.info(Ult);
    bool typed = true;
    t.use(Ult, 1, typed, DamageType::Magical);
    float dart = 0;
    for (int i = 0; i < 300; ++i) { t.step(); for (const Event& e : t.w.events()) if (e.kind == EventKind::Hit && t.w.fighters()[size_t(e.fighter)].owner == 0) dart = std::max(dart, e.amount), typed &= info.lines[0].type == e.type; }
    CHECK(info.lines.size() == 1 && typed && dart > 0 && std::abs(total(info) - dart) < .02f);
    CHECK(std::any_of(info.notes.begin(), info.notes.end(), [](const std::string& n) { return n.starts_with("Calls 5"); }));
  }
}
// A song is told by its notes, and a blow by how close to the beat it came.
void the_songs_are_told() {
  Trial t("pell", 3);
  const AbilityInfo blow = t.info(Attack);
  CHECK(blow.lines.size() == 1);
  const AbilityDef& def = t.w.def(t.me().def).abilities[Attack];
  const int beat = t.w.beat(t.me());
  const float more = t.w.flair(t.me());
  const struct { int late; float damage; } blows[] = {{0, blow.lines[0].amount}, {8, def.near[0].damage * more}, {14, def.effects[0].damage * more}};      // right on the beat, close to it, and off it
  for (const auto& b : blows) {
    bool typed = true;
    for (int k = 0; k < 60 || (t.me().pulse + 1 - b.late) % beat != 0; ++k) t.step();
    CHECK(std::abs(t.use(Attack, .3f, typed, blow.lines[0].type) - b.damage) < .02f && typed);
  }
  const auto says = [](const AbilityInfo& info, const char* what) { return std::any_of(info.notes.begin(), info.notes.end(), [&](const std::string& n) { return n.find(what) != std::string::npos; }); };
  for (int slot : {Skill, Skill2, Skill3, Ult}) {
    const AbilityInfo info = t.info(slot);
    CHECK(info.lines.size() >= 2 && says(info, "beat") && says(info, "faster, and stronger") && says(info, "End it early"));
  }
  // A note does what it says, with the speed and the notes that were chosen.
  for (int hand = 0; hand < MusicDef::kHands; ++hand) {
    Trial n("pell", 3);
    n.in[0].tune = uint8_t(1 + 2 * MusicDef::kHands + hand), n.step(), n.in[0].tune = 0;
    for (int i = 0; i < 60 * 16; ++i) n.step();
    n.in[0].hold[Skill] = true, n.step(), n.in[0].hold[Skill] = false;
    while (!n.me().playing()) n.step();
    const AbilityInfo info = n.info(Skill);
    const SongDef::Sheet& sheet = n.w.sheet(n.me());
    const SongDef& song = n.w.def(n.me().def).abilities[Skill].song;
    float every = 0;                                  // the text tells of a usual piece, but this one may have more or fewer notes
    for (const SongDef::Piece& p : song.pieces) for (size_t k = 0; k < p.parts.size(); ++k) every += float(n.w.def(n.me().def).music.sheet(p, int(k), hand, n.w.beat(n.me())).notes.size()) / float(song.pieces.size());
    const SongDef::Note first = *std::find_if(sheet.notes.begin(), sheet.notes.end(), [](const SongDef::Note& each) { return each.key == 0; });
    while (n.me().songAt < first.at - 1) n.step();
    float done = 0;
    n.in[0].hold[Skill] = true;
    for (int i = 0; i < 12; ++i) { n.step(); for (const Event& e : n.w.events()) if (e.kind == EventKind::Hit && e.fighter == 0) done += e.amount; }
    CHECK(n.me().touch == hand && n.me().speed == 2 && std::abs(done - info.lines[0].amount * sheet.worth * every / song.notes) < .02f);
  }
}
// Orrek's cuts: told for one, and all of them together while they are there.
void the_cuts_are_counted() {
  Trial t("orrek", 1.4f);
  bool typed = true;
  t.use(Attack, .59f, typed, DamageType::Physical);
  const AbilityInfo info = t.info(Skill3);
  CHECK(info.lines.size() == 2 && info.lines[1].gives == AbilityInfo::Gives::Health);
  if (info.lines.empty()) return;
  const bool counted = std::any_of(info.notes.begin(), info.notes.end(), [](const std::string& n) { return n.starts_with("Right now: 3 cuts"); });
  CHECK(counted);
  const float done = t.use(Skill3, 1, typed, DamageType::Magical);
  CHECK(std::abs(done - 3 * info.lines[0].amount) < .02f);
}
// Phase's cloud hurts as long and as much as it says, and is magical like the shot that left it. The pistol is told with the key that draws it.
void the_clouds_are_told() {
  for (const bool items : {false, true}) {
    Trial t("phase", 9);                          // where the canister ends
    if (items) t.give("whetstone"), t.give("chipped_focus");
    const AbilityInfo info = t.info(Attack);
    CHECK(info.lines.size() == 2 && info.lines[1].perSecond && info.lines[0].type == DamageType::Magical && info.lines[1].type == DamageType::Magical);
    if (info.lines.size() != 2) return;
    bool typed = true;
    const float life = t.defs[size_t(t.me().def)].things[size_t(t.defs[size_t(t.me().def)].abilities[Attack].effects[0].index)].life, done = t.use(Attack, life + 3, typed, DamageType::Magical);
    const float told = info.lines[0].amount + info.lines[1].amount * life;
    if (std::abs(told - done) > told * .08f || !typed) ++failures, std::printf("  phase, cloud%s: tells %g, does %g%s\n", items ? " with items" : "", double(told), double(done), typed ? "" : ", of another type");
  }
  Trial t("phase", 4);
  const AbilityInfo swap = t.info(Skill3), gate = t.info(Skill2), orb = t.info(Ult);
  CHECK(swap.lines.size() == 1 && swap.lines[0].type == DamageType::Physical);
  CHECK(std::any_of(swap.notes.begin(), swap.notes.end(), [](const std::string& n) { return n.find("change places") != std::string::npos; }));
  CHECK(gate.lines.empty() && gate.notes.size() >= 3 && std::any_of(orb.notes.begin(), orb.notes.end(), [](const std::string& n) { return n.starts_with("100% more damage"); }));
}
void the_other_form_is_told() {
  Trial t("hask", 4);
  const std::vector<std::string> notes = t.info(Ult).notes;
  for (const char* said : {"In that form you take 40% less damage", "In that form you heal by 30% of your damage"}) CHECK(std::find(notes.begin(), notes.end(), said) != notes.end());
}
void what_an_item_counts() {
  Trial t("orrek", 1.4f);
  t.give("whetstone");
  const char* counter = nullptr;
  for (const ItemDef& d : t.shop.items) if (d.trick.kind == Trick::Count) counter = d.id.c_str();
  t.give(counter);
  bool typed = true;
  int stronger = 0;
  t.use(Attack, .59f, typed, DamageType::Physical);          // the sword comes out
  for (int i = 0; i < 9; ++i) {                  // every so many attacks one is stronger, and it is told before it comes
    const AbilityInfo info = t.info(Attack);
    const float told = total(info), done = t.use(Attack, .59f, typed, DamageType::Physical);
    CHECK(info.name == "Rend" && std::abs(told - done) < .02f);
    stronger += told > info.lines.front().usual * 1.3f;
  }
  CHECK(stronger == 1);
}
// What an ability gains from an item that is bound to it: told, and done, by that one alone.
void what_an_imbued_ability_gains() {
  const auto bound = [](Trial& t, const char* item, int slot) {
    t.give(item);
    t.in[0].order = imbuing(t.w.placeOf(t.me(), t.shop.find(item)), slot); t.step();
    t.in[0].order = 0; t.step();
    CHECK(int(t.me().imbued[t.w.placeOf(t.me(), t.shop.find(item))]) == slot);
  };
  const auto says = [](const AbilityInfo& info, const char* what) { return std::any_of(info.notes.begin(), info.notes.end(), [&](const std::string& n) { return n.find(what) != std::string::npos; }); };
  bool typed = true;
  Trial t("strafe", 3);
  const float plain = total(t.info(Skill)), fire = total(t.info(Skill3));
  bound(t, "ember_seal", Skill);
  const float told = total(t.info(Skill));
  CHECK(std::abs(told - plain * 1.2f) < .02f && says(t.info(Skill), "Ember Seal") && std::abs(told - t.use(Skill, 2.5f, typed, DamageType::Magical)) < .02f);
  CHECK(std::abs(total(t.info(Skill3)) - fire) < .001f && !says(t.info(Skill3), "Ember Seal"));
  Trial u("strafe", 3);
  bound(u, "car_battery", Skill);
  CHECK(says(u.info(Skill), "Car Battery: goes off a second time"));
  CHECK(std::abs(2 * total(u.info(Skill)) - u.use(Skill, 3, typed, DamageType::Magical)) < .03f);
}
// How far away from somebody an ability still hurts them: with Boundless Eye that has to be farther, for every fighter and ability that can hurt from afar.
void abilities_reach_farther() {
  const std::vector<CharacterDef> all = cast();
  int grown = 0;
  for (const CharacterDef& c : all) {
    if (c.summon.life > 0 || c.hidden || c.coil.exists()) continue;        // what crawls hurts with its body, wherever that has got to by then
    for (const int slot : {int(Skill), int(Skill2), int(Skill3), int(Ult)}) {
      if (!c.abilities[slot].exists()) continue;
      if (c.bell.exists() && slot != Skill2) continue;      // a clapper flies as far as it is fast, only the anchor is aimed
      const auto far = [&](bool larger) {
        float most = 0;
        for (float away = 1.5f; away < 20; away += .5f) {
          Trial t(c.id, away, all);
          if (larger) t.give("boundless_eye");
          t.in[0].aim = {away, 0};
          bool typed = true;
          if (t.use(slot, 2.5f, typed, DamageType::Magical, c.abilities[slot].charge.exists() ? 1.3f : 0) > 0) most = away;
        }
        return most;
      };
      const float usual = far(false), more = far(true);
      grown += more > usual + .4f;
      if (more < usual || (usual > 3 && usual < 11 && std::abs(more - usual * 1.7f) > 1)) ++failures, std::printf("  %s, %s: %g m, and larger only %g m\n", c.id.c_str(), c.abilities[slot].name.c_str(), double(usual), double(more));
    }
  }
  CHECK(grown >= 16);
  // A thing remembers how large it was made, also in a saved world.
  Trial t("holgrun", 8, all);
  t.give("boundless_eye");
  for (int i = 0; i < 1500 && t.w.wait(t.me(), Ult) > 0; ++i) t.step();
  t.in[0].aim = {6, 0}, t.in[0].hold[Ult] = true, t.step(), t.in[0].hold[Ult] = false, t.step(70);
  CHECK(!t.w.things().empty() && std::all_of(t.w.things().begin(), t.w.things().end(), [](const Thing& x) { return std::abs(x.extent.size - 1.7f) < 1e-4f; }));
  World copy(t.w);
  CHECK(copy.load(t.w.save()) && copy.checksum() == t.w.checksum());
  for (int i = 0; i < 120; ++i) copy.step(t.in, 2), t.step();
  CHECK(copy.checksum() == t.w.checksum());
}
// Whoever is hexed stays where they stand, whatever they press. Without the hex the same presses do move them.
void a_hex_holds_everybody() {
  const std::vector<CharacterDef> all = cast();
  int moved = 0;
  for (const CharacterDef& c : all) {
    if (c.summon.life > 0 || c.hidden) continue;
    for (int slot = 0; slot < kInputSlots; ++slot)
      for (int pick = 0; pick < c.choices(slot); ++pick) {
        if (!c.ability(slot, pick).exists() || (pick > 0 && !c.ability(slot, pick).chosen())) continue;
        const auto far = [&](bool hexed) {
          std::vector<CharacterDef> cast = Trial::with(all);
          World w(Trial::flat(), cast, 7, Trial::shelf());
          w.addFighter(int(cast.size()) - 1, 0, Brain::Human, {5, 0}), w.addFighter(find(cast, c.id), 1, Brain::Human, {0, 0});
          w.market(Market::Open);
          Input in[2];
          in[0].aim = {0, 0}, in[1].aim = {-5, 0};      // Hask's light would stun the other one meanwhile
          while (w.phase() == Phase::Countdown) w.step(in, 2);
          for (int i = 0; i < 3600 && w.wait(w.fighters()[1], slot) > 0; ++i) w.step(in, 2);
          in[1].aim = {5, 0};
          if (c.coil.exists()) const_cast<Fighter&>(w.fighters()[1]).pos = {0, 0};       // it has crawled about meanwhile, out of reach of the hex
          for (int i = 0; i < pick; ++i) in[1].turn = 1, in[1].hold[slot] = true, w.step(in, 2), in[1].turn = 0, in[1].hold[slot] = false, w.step(in, 2);
          if (hexed) { in[0].order = buying(w.shop().find("slowing_hex")), w.step(in, 2), in[0].order = 0, w.step(in, 2), in[0].use[0] = true, w.step(in, 2), in[0].use[0] = false; if (w.anchored(w.fighters()[1]) < 6) ++failures, std::printf("  %s, %s: not hexed\n", c.id.c_str(), c.ability(slot, pick).name.c_str()); }
          const vec2 from = w.fighters()[1].pos;
          float most = 0;
          for (int i = 0; i < 380; ++i) in[1].hold[slot] = i % 60 < 30, w.step(in, 2), most = std::max(most, glm::distance(w.fighters()[1].pos, from));
          return most;
        };
        const float free = far(false), held = far(true);
        if (c.coil.exists()) continue;           // never stands still
        moved += free > 1.2f && held < .1f;
        const bool goesOn = std::any_of(c.ability(slot, pick).effects.begin(), c.ability(slot, pick).effects.end(), [](const Effect& e) { return e.spends; });      // in another body, which was there before
        if (free > 1.2f && held > .1f && !goesOn) ++failures, std::printf("  %s, %s: %g m, hexed %g m\n", c.id.c_str(), c.ability(slot, pick).name.c_str(), double(free), double(held));
      }
  }
  CHECK(moved >= 16);
  const World w(Trial::flat(), all, 7, Trial::shelf());
  const auto moves = [&](const char* who, const char* id) {
    const int d = find(all, who);
    for (int s = 0; s < SwapBack; ++s) for (int i = 0; i < all[size_t(d)].choices(s); ++i) if (all[size_t(d)].ability(s, i).id == id) return w.moves(d, s, i);
    ++failures, std::printf("  %s has no %s\n", who, id);
    return false;
  };
  CHECK(moves("phase", "switcharoo") && moves("maud", "marshal_leap") && moves("vorago", "glowrun") && moves("hush", "launch") && moves("fulmar", "hangar") && !moves("phase", "displacement") && !moves("hask", "turn_hush"));
}
void everything_is_told() {
  const std::vector<CharacterDef> all = cast();
  const std::vector<LastingDef> kinds = lastingOf(all);
  std::ifstream f(VOR_ASSETS "/ui/roster.json");
  std::stringstream menu;
  menu << f.rdbuf();
  for (size_t d = 0; d < all.size(); ++d) {
    if (all[d].summon.life > 0 || all[d].id == "relics") continue;        // creatures are told about with whoever calls them, and nobody plays the relics of items
    for (int s = 0; s < SwapBack; ++s)
      for (int i = 0; i < all[d].choices(s); ++i) {
        const AbilityDef& a = all[d].ability(s, i);
        if (!a.exists()) continue;
        const AbilityInfo info = describe(all, kinds, int(d), s, i);
        const auto hurts = [](const std::vector<Effect>& l) { return std::any_of(l.begin(), l.end(), [](const Effect& e) { return e.damage > 0 || e.burn > 0; }); };
        const bool described = !a.about.empty() || menu.str().find('"' + a.id + '"') != std::string::npos;
        if (!described) std::printf("  %s: %s has no description\n", all[d].name.c_str(), a.name.c_str());
        CHECK(described && !info.name.empty());
        CHECK(!hurts(a.effects) || !info.lines.empty());
        for (const AbilityInfo::Line& l : info.lines) CHECK(l.amount > 0 && !l.how.empty() && std::abs(l.amount - l.usual) < 1e-3f);
      }
  }
  CHECK(describeSpecial(all, kinds, find(all, "maud")).lines.size() >= 3 && describeSpecial(all, kinds, find(all, "orsin")).lines.size() == 1);
}
}  // namespace

int main(int argc, char** argv) {
  const struct { const char* name; void (*run)(); } tests[] = {{"numbers", numbers_are_those_of_the_fight}, {"tools", the_blade_and_the_tools}, {"wasps", the_wasps_are_told}, {"songs", the_songs_are_told}, {"counting", what_an_item_counts}, {"clouds", the_clouds_are_told}, {"form", the_other_form_is_told}, {"cuts", the_cuts_are_counted}, {"imbued", what_an_imbued_ability_gains}, {"farther", abilities_reach_farther}, {"hexed", a_hex_holds_everybody}, {"everything", everything_is_told}};
  int ran = 0;
  for (const auto& t : tests) if (argc < 2 || std::strcmp(argv[1], t.name) == 0) { std::printf("%s\n", t.name); t.run(); ++ran; }
  std::printf("%d failures\n", failures);
  return failures > 0 || ran == 0;
}
