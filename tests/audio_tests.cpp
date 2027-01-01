// Tests of the sound without a sound device: the shipped recordings, the cues of every character, and the mix.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <vector>
#include <json.hpp>
#include "audio/audio.h"
#include "band.h"
#include "sim/sim.h"
using namespace vor;
namespace {
struct Test { const char *group, *name; void (*run)(); };
std::vector<Test>& tests() { static std::vector<Test> t; return t; }
struct Register { Register(const char* g, const char* n, void (*f)()) { tests().push_back({g, n, f}); } };
int failures = 0;
#define TEST(group, name) static void name(); static Register reg_##name(#group, #name, name); static void name()
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("  %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

constexpr int kStep = 800;                  // frames in 1/60 s
struct Heard { float peak = 0, left = 0, right = 0; };
Heard listen(Audio& a, float seconds, const std::function<void()>& each = {}) {
  Heard h;
  std::vector<float> out(kStep * 2);
  for (int i = 0; i < int(seconds * 60); ++i) {
    if (each) each();
    a.update(1 / 60.f);
    a.render(out.data(), kStep);
    for (int n = 0; n < kStep; ++n) {
      const float l = out[size_t(n) * 2], r = out[size_t(n) * 2 + 1];
      if (!std::isfinite(l) || !std::isfinite(r)) { ++failures; std::printf("  the mix is not a number\n"); return h; }
      h.peak = std::max({h.peak, std::abs(l), std::abs(r)});
      h.left += l * l, h.right += r * r;
    }
  }
  return h;
}
Audio& shipped() {
  static Audio a;
  static const bool once = [] { a.init(VOR_ASSETS, false); a.finishLoading(); return true; }();
  (void)once;
  a.pause(false), a.volume(1), a.ear({0, 0}), a.reset();
  listen(a, .5f);
  return a;
}
Play at(float x, float y, int owner = -1) { Play p; p.pos = {x, y}; p.owner = owner; return p; }
Play flat() { Play p; p.placed = false; return p; }

TEST(files, every_recording_is_there_and_listed) {
  namespace fs = std::filesystem;
  std::ifstream in(VOR_ASSETS "/sounds/sounds.json");
  const nlohmann::json j = nlohmann::json::parse(in, nullptr, false, true);
  CHECK(j.is_object());
  if (!j.is_object()) return;
  std::set<std::string> listed, used;
  for (const auto& [name, s] : j["sounds"].items()) {
    CHECK(!s["files"].empty());
    for (const auto& f : s["files"]) {
      listed.insert(f.get<std::string>());
      if (!fs::exists(fs::path(VOR_ASSETS "/sounds") / f.get<std::string>())) { ++failures; std::printf("  %s misses %s\n", name.c_str(), f.get<std::string>().c_str()); }
    }
  }
  for (const auto& [name, parts] : j["cues"].items())
    for (const auto& p : parts) {
      const std::string sound = p.is_string() ? p.get<std::string>() : p["play"].get<std::string>();
      used.insert(sound);
      if (!j["sounds"].contains(sound)) { ++failures; std::printf("  %s asks for %s\n", name.c_str(), sound.c_str()); }
    }
  for (const auto& [name, s] : j["sounds"].items()) if (!used.count(name)) { ++failures; std::printf("  nothing plays %s\n", name.c_str()); }
  for (const auto& e : fs::directory_iterator(VOR_ASSETS "/sounds"))
    if (e.path().extension() == ".ogg" && !listed.count(e.path().filename().string())) { ++failures; std::printf("  %s is never played\n", e.path().filename().string().c_str()); }
}
TEST(files, all_of_them_can_be_read) { CHECK(shipped().broken() == 0); }

// Whatever a character does can be heard. A new character without sounds shows up here.
TEST(cues, every_character_is_covered) {
  Audio& a = shipped();
  const auto need = [&](const char* kind, const std::string& what) { if (!a.has(kind, what)) { ++failures; std::printf("  no sound for %s.%s\n", kind, what.c_str()); } };
  for (const auto& file : std::filesystem::directory_iterator(VOR_ASSETS "/characters")) {
    CharacterDef c;
    std::string err;
    CHECK(loadCharacter(file.path().string(), c, err));
    if (c.id == "relics") {              // nobody plays it, it only holds what items put into the world
      for (const ThingDef& t : c.things) need("gone", t.id);      // the sound of their coming can be that of the item
      continue;
    }
    for (const char* kind : {c.flat ? "engine" : "step", "hurt", "death"}) need(kind, c.id);
    if (c.hangar.exists()) for (const char* kind : {"refitting", "fitted", "inbound", "arrived"}) need(kind, c.id);
    if (c.abilities[Attack].heat.exists()) for (const char* kind : {"seized", "cooled"}) need(kind, c.id);
    if (c.music.exists()) for (const char* kind : {"sour", "missed", "flawless", "collapse", "encore", "leak"}) need(kind, c.id);
    for (const AbilityDef& ability : c.abilities)            // every tone of a song has a recording close by
      for (const SongDef::Piece& piece : ability.song.pieces)
        for (const SongDef::Verse& v : piece.verses) for (const SongDef::Note& n : v.sheets.back().notes)
          for (const char* kind : {"note", "sharp", "sustain"}) {
            const auto [name, bend] = Band::closest(a, kind, ability.id, n.tone);
            need(kind, name); CHECK(bend > .83f && bend < 1.2f);
          }
    if (c.clock.exists()) { for (const char* kind : {"skipped", "rejoined", "stuck"}) need(kind, ""); for (const char* kind : {"counted", "minute", "pastime"}) need(kind, c.id); for (const char* layer : {"run", "race", "burst"}) need("works", layer); }
    if (c.court.exists()) for (const char* kind : {"first_act", "second_act", "unmasked"}) need(kind, c.id);
    if (c.rage.full > 0) for (const char* kind : {"rage", "raging", "calm"}) need(kind, c.id);
    for (const AbilityDef& ability : c.abilities) {
      if (!ability.exists()) continue;
      bool used = a.has("cast", ability.id);
      for (const auto* list : {&ability.effects, &ability.raged})
        for (const Effect& e : *list) {
          used |= a.has(e.kind == EffectKind::Dash ? "dash" : e.kind == EffectKind::Lob ? "boom" : "fire", e.fx);
          if (e.damage > 0) need("hit", e.fx);
          if (e.kind == EffectKind::Dash) need("dash", e.fx);
          if (e.kind == EffectKind::Touch) used |= a.has("hit", e.fx);
          if (e.kind == EffectKind::Storm) need("storming", c.id);
          if (e.kind == EffectKind::Sprint) need("sprinted", c.id), need("sprinting", c.id), used = true;
          if (e.kind == EffectKind::Projectile) need("wall", e.fx);
          if (e.kind == EffectKind::Lob || e.kind == EffectKind::Detonate) need("boom", e.fx);
          if (e.kind == EffectKind::Refit) used = true;
          if (e.kind == EffectKind::Slip) need("slipped", c.id), need("clouded", c.id), need("slipover", c.id), used = true;
          if (e.kind == EffectKind::Hatch) need("emerged", c.id), used = true;
          // What a clock does is heard when it happens, not when the hands move.
          const auto heard = [&](std::initializer_list<const char*> kinds) { for (const char* kind : kinds) need(kind, c.id); used = true; };
          if (e.kind == EffectKind::Window) heard({"opened", "crossed", "shut", "rewritten"});
          if (e.kind == EffectKind::Split) heard({"parted", "chosen"});
          if (e.kind == EffectKind::Borrow) heard({"lent", "left", "retracing", "lapsed", "repaid"});
          if (e.kind == EffectKind::Rehearse) heard({"rehearsing", "enacted"});
          if (e.kind == EffectKind::Still) heard({"stilled", "stirred"});
          if (e.kind == EffectKind::Script) heard({"scripting", "shelved", "scripted", "offscript"});
          if (e.kind == EffectKind::Mask) heard({"beheld"});
          if (e.burn > 0) need("zone", e.fx);
        }
      if (!used) { ++failures; std::printf("  %s makes no sound\n", ability.id.c_str()); }
      if (ability.shells > 0) need("reload", ability.id);
    }
  }
}
TEST(cues, every_material_is_covered) {
  Audio& a = shipped();
  for (int s = 1; s < kStuffs; ++s) {
    const std::string stuff = nameOf(Stuff(s));
    CHECK(a.has("battered", stuff) && a.has("crumbled", stuff) && a.has("crumbled", "small_" + stuff));
  }
}
TEST(cues, every_item_is_covered) {
  Audio& a = shipped();
  ShopDef shop;
  std::string err;
  CHECK(loadShop(VOR_ASSETS "/items.json", shop, err));
  const auto need = [&](const char* kind, const std::string& what) { if (!a.has(kind, what)) { ++failures; std::printf("  no sound for %s.%s\n", kind, what.c_str()); } };
  for (const ItemDef& d : shop.items) {
    bool used = a.has("item", d.id) || (!d.power.exists() && d.trick.kind != Trick::Count && d.trick.kind != Trick::Coin);      // the others only change numbers
    for (const Effect& e : d.power.effects) {
      const char* kind = e.kind == EffectKind::Dash ? "dash" : e.kind == EffectKind::Projectile || e.kind == EffectKind::AreaBurst ? "fire" : nullptr;
      if (kind) need(kind, e.fx), used = true;
      if (e.damage > 0) need("hit", e.fx);
    }
    if (d.power.strikes && d.power.strike.damage > 0) need("hit", d.power.strike.fx);
    if (d.trick.does.damage > 0) need("hit", d.trick.does.fx);
    if (d.trick.kind == Trick::Bell || d.trick.kind == Trick::Ghost || d.trick.kind == Trick::Walk || d.trick.kind == Trick::Debt) need("item", d.id + "_after");      // the second half of it
    if (!used) { ++failures; std::printf("  %s makes no sound\n", d.id.c_str()); }
  }
  for (const char* what : {"opened", "bought", "sold"}) need("shop", what);
}
// What can happen to anybody (moments.cpp), and the words that the menus use.
TEST(cues, every_moment_is_covered) {
  Audio& a = shipped();
  const auto need = [&](const char* kind, std::initializer_list<const char*> whats) { for (const char* what : whats) if (!a.has(kind, what)) { ++failures; std::printf("  no sound for %s.%s\n", kind, what); } };
  need("state", {"stunned", "rooted", "slowed", "hasted", "boosted", "weakened", "shielded", "unshielded", "mended"});
  need("ready", {"ability", "ult", "item"}), need("danger", {"begins", "heart"}), need("fallen", {"mate", "foe", "alone"});
  need("guarded", {""}), need("interrupted", {""}), need("respawn", {""}), need("dashend", {""}), need("refused", {"", "empty"});
  need("ground", {"planks", "bridge", "brush"}), need("prize", {"waits", "held"}), need("shop", {"closing", "closed"}), need("replay", {"begins"});
  need("menu", {"move", "press", "back", "lock", "victory", "defeat", "slide", "on", "off", "page", "deny", "type", "lift", "place", "dice", "opens", "closes", "versus", "level", "challenge", "counts", "joined", "left", "turn", "struck"});
}
TEST(cues, longer_names_fall_back_to_shorter_ones) {
  Audio& a = shipped();
  CHECK(a.has("hit", "bullet_ak"));
  CHECK(a.has("hit", "something_new"));
  CHECK(!a.has("zone", "something_new"));
  CHECK(!a.cue("no", "such_thing", at(0, 0)));
}

TEST(mix, quiet_when_nothing_happens) { Audio& a = shipped(); CHECK(listen(a, 3).peak < 1e-4f); }
TEST(mix, sides_and_distance) {
  Audio& a = shipped();
  a.cue("fire", "buckshot", at(9, 0));
  Heard h = listen(a, 1.5f);
  CHECK(h.right > h.left * 2 && h.left > 0);
  a.cue("fire", "buckshot", at(-9, 0));
  h = listen(a, 1.5f);
  CHECK(h.left > h.right * 2 && h.right > 0);
  a.cue("death", "orrek", at(0, 1));
  const float near = listen(a, 2).peak;
  a.cue("death", "orrek", at(0, 60));
  CHECK(listen(a, 2).peak < near * .25f);
}
TEST(mix, never_too_loud) {
  Audio& a = shipped();
  int i = 0;
  const Heard h = listen(a, 2, [&] {
    if (i++ % 3) return;
    for (const char* fx : {"buckshot_rage", "bullet_awp", "quake_slam", "crater_slam"}) a.cue("fire", fx, at(0, 0));
    a.cue("boom", "fire_grenade", at(0, 0));
    a.cue("executed", "crater_slam", at(0, 0));
  });
  CHECK(h.peak > .7f && h.peak < .95f);
  CHECK(a.squeezed() < .9f && a.squeezed() > .05f);
}
TEST(mix, ambience_stays_in_the_background) {        // the first version was too loud for the players
  Audio& a = shipped();
  const auto loudness = [](const Heard& h, float seconds) { return 10 * std::log10((h.left + h.right) / (2 * seconds * 48000) + 1e-12f); };
  listen(a, 1, [&] { a.hold(1, "ambience", "", flat()); a.hold(2, "brazier", "", at(1, 0)); });
  const float air = loudness(listen(a, 4, [&] { a.hold(1, "ambience", "", flat()); a.hold(2, "brazier", "", at(1, 0)); }), 4);
  listen(a, 1);
  int i = 0;
  const float shots = loudness(listen(a, 4, [&] { if (i++ % 30 == 0) a.cue("fire", "buckshot", at(1, 0)); }), 4);
  CHECK(air > -50 && air < shots - 14);
}
TEST(mix, loops_end_when_nobody_holds_them) {
  Audio& a = shipped();
  const Heard on = listen(a, 1, [&] { a.hold(7, "zone", "fire_molotov", at(1, 0)); });
  CHECK(on.peak > .02f);
  listen(a, .5f);
  CHECK(listen(a, .5f).peak < 1e-4f);
}
CharacterDef musician() { CharacterDef c; std::string err; CHECK(loadCharacter(VOR_ASSETS "/characters/pell.json", c, err)); return c; }
// The game puts the music of a song together by itself. It has to fill the verse, never be cut off, and grow with the song.
TEST(cues, every_song_has_its_music) {
  Audio& a = shipped();
  Band band;
  band.init(VOR_ASSETS, a);
  const CharacterDef c = musician();
  const auto measure = [&](const std::string& name, const Score& s, float& peak) {
    CHECK(!s.strokes.empty() && s.seconds > 1);
    for (const Score::Stroke& k : s.strokes) if (!a.has("band", k.sound)) { ++failures; std::printf("  no sound for %s\n", k.sound.c_str()); }
    a.compose(name, s);
    double all = 0; int n = 0;
    double now = 0;
    std::vector<float> out(size_t(kStep) * 2);
    peak = 0;
    Play p; p.placed = false;
    for (; now < s.seconds; now += 1 / 60., ++n) {
      a.follow(77, "score", name, p, now), a.update(1 / 60.f), a.render(out.data(), kStep);
      for (const float x : out) all += double(x) * double(x), peak = std::max(peak, std::abs(x));
    }
    for (int i = 0; i < 40; ++i) a.update(1 / 60.f), a.render(out.data(), kStep);
    return 10 * std::log10(all / double(n * kStep * 2) + 1e-12);
  };
  int nth = 0;
  for (const AbilityDef& ability : c.abilities) for (const SongDef::Piece& p : ability.song.pieces) {
    CHECK(band.plays(p.band));
    const int verse = nth++ % int(p.verses.size()), most = std::min(band.levels(p.band), c.music.top());
    float quiet = 0, loud = 0;
    const double first = measure(p.id + "-a", band.score(p, verse, c.music.speeds[1].beats.front(), 0, 1), quiet), last = measure(p.id + "-b", band.score(p, verse, c.music.speeds[1].beats[size_t(c.music.top())], most, 1), loud);
    const size_t easy = band.score(p, verse, 30, 0, 0).strokes.size(), hard = band.score(p, verse, 30, 0, 1).strokes.size();
    std::printf("  %-15s %.1f dB at first, %.1f dB at last, peaks %.2f and %.2f, %d notes for the band on Easy\n", p.id.c_str(), first, last, double(quiet), double(loud), int(easy - hard));
    CHECK(first > -34 && last < -11 && last > first + 1 && loud < .99f);
  }
  float peak = 0, before = -99;
  const double calm = measure("calm", band.score(band.between(), 1, 34, 1, -1), peak), swell = measure("swell", band.score(band.between(), 1, 34, 1, -1, true), peak);
  std::printf("  the swell: %.1f dB instead of %.1f, peak %.2f\n", swell, calm, double(peak));
  CHECK(swell > calm + 2 && swell < -11);
  for (int stage = 0; stage < 4; ++stage) {
    const double now = measure("theme-" + std::to_string(stage), band.score(band.between(), 0, 34, stage, -1), peak);
    std::printf("  between the songs, %d: %.1f dB, peak %.2f\n", stage, now, double(peak));
    CHECK(now > double(before) + .1 && now > -32 && now < -11);
    before = float(now);
  }
}
TEST(cues, every_fighter_has_music) {
  std::ifstream in(VOR_ASSETS "/ui/roster.json");
  const nlohmann::json j = nlohmann::json::parse(in, nullptr, false, true);
  Audio& a = shipped();
  for (const auto& id : j["order"]) {
    const std::string who = id.get<std::string>();
    if (who == "pell") { CHECK(a.has("lockin", who)); continue; }               // he plays himself, see song.cpp
    for (const char* layer : {"_calm", "_pulse", "_drive", "_last"}) if (!a.has("theme", who + layer)) { ++failures; std::printf("  %s has no music%s\n", who.c_str(), layer); }
    if (!a.has("lockin", who)) { ++failures; std::printf("  %s makes no sound when it is chosen\n", who.c_str()); }
    if (!a.has("triumph", who)) { ++failures; std::printf("  %s has no music for a round that was won\n", who.c_str()); }
  }
  CHECK(a.has("theme", "menu_calm") && a.has("theme", "menu_pulse"));
}
// Music has to be where the beat is, also after the game has jumped.
TEST(mix, music_stays_with_the_clock) {
  constexpr double step = 1 / 60.;
  const CharacterDef pell = musician();
  const auto record = [&](double from, int jumpAt, double jump) {
    Audio a;
    a.init(VOR_ASSETS, false), a.finishLoading();
    Band band;
    band.init(VOR_ASSETS, a);
    a.compose("song", band.score(pell.abilities[Skill].song.pieces[0], 0, 28, 2, 1));
    a.ear({0, 0});
    std::vector<float> out(size_t(kStep) * 2 * 120);
    double now = from;
    for (int i = 0; i < 120; ++i) {
      if (i == jumpAt) now += jump;
      a.follow(5, "score", "song", flat(), now), now += step;
      a.update(float(step)), a.render(out.data() + size_t(i) * kStep * 2, kStep);
    }
    return out;
  };
  const auto apart = [](const std::vector<float>& a, const std::vector<float>& b) {                 // over the last half second, against how loud it is
    double off = 0, all = 0;
    for (size_t i = a.size() * 3 / 4; i < a.size(); ++i) off += double(a[i] - b[i]) * double(a[i] - b[i]), all += double(a[i]) * double(a[i]);
    CHECK(all > 1e-3);
    return off / all;
  };
  const std::vector<float> straight = record(.5, -1, 0);
  CHECK(apart(straight, record(.1, 40, .4)) < .02);          // the beat jumped, and the music after it
  CHECK(apart(straight, record(.1, -1, 0)) > .3);
}
TEST(mix, hush_pause_and_volume) {
  Audio& a = shipped();
  Play p = at(0, 0, 3);
  p.seconds = .95f;
  a.cue("reload", "sawed_off", p);
  a.hush(3);
  listen(a, .1f);
  CHECK(listen(a, 1.5f).peak < 1e-4f);         // also what was still to come
  a.cue("fire", "buckshot", at(0, 0));
  a.pause(true);
  listen(a, .1f);
  CHECK(listen(a, 1).peak < 1e-4f);
  a.cue("menu", "press", flat());
  CHECK(listen(a, .5f).peak > .01f);           // the menu can be heard while the fight stands still
  a.pause(false);
  CHECK(listen(a, 1).peak > .1f);              // and the fight goes on where it was
  a.volume(0);
  listen(a, .2f);
  a.cue("fire", "buckshot", at(0, 0));
  CHECK(listen(a, 1.5f).peak < 1e-3f);
}
TEST(mix, levels) {
  Audio& a = shipped();
  a.volume(1);
  const auto loud = [&](const char* object, const char* verb) { a.hush(-1); listen(a, .3f); a.cue(object, verb, flat()); return listen(a, .5f).peak; };
  a.levels(0, 1, 1);
  listen(a, .3f);
  CHECK(loud("fire", "buckshot") < 1e-3f);     // the fight is off, the menus are not
  CHECK(loud("menu", "press") > .01f);
  a.levels(1, 1, 0);
  listen(a, .3f);
  CHECK(loud("menu", "press") < 1e-3f);
  CHECK(loud("fire", "buckshot") > .1f);
  a.levels(1, 1, 1);
}
TEST(mix, the_music_of_a_fight) {
  Audio& a = shipped();
  double now = 0;
  const auto loudness = [&](std::vector<const char*> layers) {
    const auto play = [&] { for (size_t i = 0; i < layers.size(); ++i) a.follow(40 + i, "theme", layers[i], flat(), now); now += 1 / 60.; };
    listen(a, 1, play);
    const Heard h = listen(a, 3, play);
    return 10 * std::log10((h.left + h.right) / (2 * 3 * 48000) + 1e-12f);
  };
  const float calm = loudness({"fight_calm"}), all = loudness({"fight_calm", "fight_pulse", "fight_drive", "fight_last"});
  listen(a, 1);
  int i = 0;
  const Heard shots = listen(a, 4, [&] { if (i++ % 30 == 0) a.cue("fire", "buckshot", at(1, 0)); });
  const float fight = 10 * std::log10((shots.left + shots.right) / (2 * 4 * 48000) + 1e-12f);
  std::printf("  calm %.1f dB, all layers %.1f dB, a shotgun twice a second %.1f dB\n", double(calm), double(all), double(fight));
  CHECK(calm > -50 && all > calm + 6 && all < fight - 6);
  a.pause(true), listen(a, .3f);
  CHECK(loudness({"fight_calm", "fight_pulse"}) < -70);    // stands still with the fight
  a.pause(false);
  a.levels(1, 1, 1, 0), listen(a, .3f);
  CHECK(loudness({"fight_calm", "fight_pulse"}) < -60);    // and has a volume of its own
  a.levels(1, 1, 1), listen(a, 1);
}
// Long music is only in memory while somebody wants it.
TEST(mix, late_recordings_come_and_go) {
  Audio a;
  a.init(VOR_ASSETS, false), a.finishLoading();
  CHECK(a.late() == 0);
  double now = 0;
  const auto play = [&] { a.follow(40, "theme", "fight_calm", flat(), now), now += 1 / 60.; };
  CHECK(listen(a, 2, play).peak > .005f);
  CHECK(a.late() > 1000000);
  listen(a, 10, play);
  CHECK(a.late() > 1000000);                   // for as long as it plays
  a.pause(true), listen(a, 10);
  CHECK(a.late() > 1000000);                   // whoever stands still may still go on
  a.pause(false), listen(a, 10);
  CHECK(a.late() == 0);
  CHECK(listen(a, 2, play).peak > .005f);      // and once more
}
TEST(mix, music_of_the_menu_plays_while_the_fight_stands_still) {
  Audio& a = shipped();
  a.pause(true, false);
  double now = 0;
  CHECK(listen(a, 2, [&] { a.follow(40, "theme", "fight_pulse", flat(), now), now += 1 / 60.; }).peak > .01f);
  a.cue("fire", "buckshot", at(0, 0));
  listen(a, 1);
  CHECK(listen(a, 1).peak < 1e-4f);
  a.pause(false), listen(a, 2);
}
TEST(mix, same_input_same_sound) {
  std::vector<float> out[2];
  for (auto& o : out) {
    Audio a;
    a.init(VOR_ASSETS, false), a.finishLoading();
    o.assign(size_t(kStep) * 2 * 60, 0);
    for (int i = 0; i < 60; ++i) {
      if (i % 6 == 0) a.cue("fire", "bullet_ak", at(float(i % 7), 2));
      a.update(1 / 60.f);
      a.render(o.data() + size_t(i) * kStep * 2, kStep);
    }
  }
  CHECK(out[0] == out[1]);
}
}
int main(int argc, char** argv) {
  int ran = 0;
  for (const Test& t : tests()) {
    if (argc > 1 && std::strcmp(argv[1], t.group)) continue;
    std::printf("%s: %s\n", t.group, t.name);
    t.run(), ++ran;
  }
  std::printf("%d tests, %d failures\n", ran, failures);
  return failures || !ran ? 1 : 0;
}
