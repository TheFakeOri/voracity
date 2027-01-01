#include "hangar_view.h"
#include "court_view.h"
#include "hud.h"
#include "song_view.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <utility>
#include "content.h"
#include "kit.h"
#include "mathx.h"
#include "pages.h"
#include "shop.h"
namespace vor {
using namespace tone;
namespace {
// Cold steel, then orange, then red. It beats while the guns are silent.
glm::vec4 heatColor(const Fighter& f, float time) {
  const glm::vec3 cold(.62f, .66f, .70f), warm(.98f, .62f, .20f), red(.94f, .24f, .14f);
  if (f.seized) return glm::vec4(red * (.80f + .20f * std::sin(time * 11)), 1);
  return glm::vec4(f.heat < .6f ? glm::mix(cold, warm, f.heat / .6f) : glm::mix(warm, red, (f.heat - .6f) / .4f), 1);
}
constexpr float kNumberLife = .85f, kStartWord = .95f, kNoteLife = 2.6f, kNames = 5.5f;     // kNames: metres from which the name of a weapon on the ground can be read
constexpr float kCardTall = 737.f / 384.f, kPlayed = .3f;      // a card is this much taller than wide; seconds in which a played one goes
constexpr size_t kMaxNumbers = 24, kMaxNotes = 4, kMaxFallen = 5;
constexpr float kFallenLife = 6.5f;
constexpr float kStruck = .9f, kRecapWide = 470;        // seconds that a mark of a blow stays; how wide the sheet is that tells what felled the player
constexpr int kGrowing = -1;               // the box for shots that can be made to grow, or for pieces that wait for an order
constexpr std::pair<int, const char*> kOrder[] = {{Attack, "LMB"}, {kGrowing, "RMB"}, {Skill, "1"}, {Skill2, "2"}, {Skill3, "3"}, {Dash, "Space"}, {Ult, "R"}};
std::string whole(float v) { return std::to_string(int(std::ceil(v - 1e-3f))); }
float share(const World& w, const Fighter& f) { return saturate(f.health / std::max(1.f, w.most(f))); }
bool commands(const CharacterDef& def) { return std::any_of(def.things.begin(), def.things.end(), [](const ThingDef& t) { return t.orders.exists(); }); }
bool shows(const CharacterDef& def, int slot) { return slot == kGrowing ? def.grow.exists() || def.swarm.exists() || commands(def) : def.abilities[slot].exists(); }
// The picture of a lasting effect, or a plain square in its place.
void mark(Ui& ui, Box b, int icon, bool good) {
  if (icon >= 64) ui.picture(icon, b, glm::vec4(1), 2);
  else ui.rect(b, good ? glm::vec4(.36f, .50f, .32f, 1) : glm::vec4(.52f, .27f, .22f, 1), 3);
}
// The Slot that this effect forbids, 0 = it is something else, see CourtDef.
int written(const World& w, const Fighter& f, const Status& s) { return s.by >= 0 && w.def(w.fighters()[size_t(s.by)].self).court.exists() && w.def(w.fighters()[size_t(s.by)].self).court.index == s.kind ? w.scripted(f) : 0; }
void forbidden(Ui& ui, Box b, int icon) {          // a picture of an ability, struck out
  ui.picture(icon, b, {.60f, .56f, .50f, 1}, 2);
  ui.frame(b, with(kBad, .95f), 1.5f, 2);
  ui.leaning({{b.mid().x - b.size.x * .07f, b.pos.y + 2}, {b.size.x * .14f, b.size.y - 4}}, with(kBad, .95f), b.size.x * .74f);
}
std::vector<const Fighter*> people(const World& w) { std::vector<const Fighter*> all; for (const Fighter& f : w.fighters()) if (f.brain != Brain::Creature) all.push_back(&f); return all; }
bool alone(const World& w, const Fighter& f) { for (const Fighter* o : people(w)) if (o->id != f.id && o->team == f.team) return false; return true; }
// A row of teeth, those that were won filled in. way: 1 to the right, -1 to the left.
void teeth(Ui& ui, glm::vec2 at, int won, int of, glm::vec4 color, float way, float size) {
  for (int i = 0; i < of; ++i) {
    const glm::vec2 c = at + glm::vec2(way * float(i) * size * 1.85f, 0);
    if (i < won) ui.sign(Sign::Fang, c, size * 1.5f, with(color, .35f), size), ui.sign(Sign::Fang, c, size, glm::mix(color, kBone, .25f));
    else ui.sign(Sign::Fang, c, size * 1.25f, with(kInk, .85f)), ui.sign(Sign::Fang, c, size * .85f, with(kBone, .38f));
  }
}
}

const char* rarityName(int r) { constexpr const char* kNamesOf[] = {"", "Common", "Rare", "Epic", "Mythic"}; return kNamesOf[std::clamp(r, 0, kRarities)]; }
glm::vec3 rarityColor(int r) {
  constexpr glm::vec3 kColors[] = {{.80f, .84f, .90f}, {.74f, .75f, .74f}, {.44f, .66f, .90f}, {.80f, .63f, .96f}, {.96f, .72f, .32f}};
  return r > kRarities ? glm::vec3(.90f, .42f, .34f) : kColors[std::clamp(r, 0, kRarities)];      // one more, for items that are fused
}

void Hud::reset() { *this = {}; }
// What a swarm waits for: the next place while it sends its flies out, or the next fly when none is left.
void Hud::swarm(Ui& ui, const World& w, const Fighter& f) const {
  if (w.phase() != Phase::Fighting) return;
  const bool gone = f.bay == Bay::Gone;
  if (!gone && f.posting <= 0) return;
  const glm::vec2 at(ui.room.x / 2, ui.room.y * (gone ? .13f : .15f));
  const auto band = [&](float tall) { ui.shade({{at.x - 330, at.y - 30}, {330, tall}}, with(kInk, 0), with(kInk, .80f), {1, 0}), ui.shade({{at.x, at.y - 30}, {330, tall}}, with(kInk, .80f), with(kInk, 0), {1, 0}); };
  float left = 0;
  if (gone) {
    const float wait = w.hatchesIn(f);
    band(74), left = 1 - saturate(wait / std::max(wait, w.cooldown(f, Skill2, 0) / 1.6f));
    ui.text(at, "No fly is left", {30, kBone, kTitle, .05f, 1});
    ui.text({at.x, at.y + 29}, wait > .3f ? "The next one hatches in " + amountText(wait) + " s, where you point" : "Hatching", {18, kDim, kPlain, .01f, 1});
  } else {
    int nth = 1, all = 0;
    for (const Fighter& o : w.fighters()) if (o.act != Act::Dead && o.fly && o.owner == f.id) ++all, nth += o.told;
    band(96), left = saturate(f.posting / std::max(.1f, w.ability(f, Skill3).effects.front().duration));
    ui.text(at, all == 1 ? "A place for the other fly" : "A place for fly " + std::to_string(std::min(nth, all)) + " of " + std::to_string(all), {30, kBone, kTitle, .05f, 1});
    const std::string place = "Send it there", here = !f.charted ? "Whole map" : nth > 1 ? "The rest to me" : all == 1 ? "To me" : "All to me", back = "Enough";
    const float gap = 10, wide = Ui::keyWidth("LMB", 22) + gap + Ui::width(place, {18, kDim, kPlain}) + 28 + Ui::keyWidth("3", 22) + gap + Ui::width(here, {18, kDim, kPlain}) + 28 + Ui::keyWidth("RMB", 22) + gap + Ui::width(back, {18, kDim, kPlain});
    float x = at.x - wide / 2;
    for (const auto& [key, text] : {std::pair<const char*, const std::string&>{"LMB", place}, {"3", here}, {"RMB", back}}) {
      ui.key({x, at.y + 31}, key, 22, 1), x += Ui::keyWidth(key, 22) + gap;
      ui.text({x, at.y + 31}, text, {18, kDim, kPlain}), x += Ui::width(text, {18, kDim, kPlain}) + 28;
    }
  }
  const Box bar{{at.x - 120, at.y + (gone ? 47.f : 54.f)}, {240, 4}};
  ui.rect(bar.grown(1), with(kInk, .8f)), ui.rect({bar.pos, {bar.size.x * left, bar.size.y}}, kBrass);
}
void Hud::damage(glm::vec3 pos, float amount, DamageType type, bool toPlayer, float side) {
  for (Number& n : numbers_)      // hits in quick succession add up instead of printing over each other
    if (!n.text && !n.gain && n.toPlayer == toPlayer && n.type == type && n.age < .3f && glm::length(n.pos - pos) < 1.2f) { n.amount += amount; n.pos = pos; n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  spread_ = (spread_ + 1) % 5;
  numbers_.push_back({pos, amount, (float(spread_) - 2) * .22f, 0, toPlayer, side, nullptr, 0, type});
}
void Hud::gain(glm::vec3 pos, float amount, bool shield) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, amount, 0, 0, false, -1, nullptr, shield ? 2 : 1});
}
void Hud::word(glm::vec3 pos, const char* text, bool good) {
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, 0, 0, 0, false, 0, text, good});
}
void Hud::earned(glm::vec3 pos, int gold) {
  purse_ = 1;
  for (Number& n : numbers_) if (n.gain == 3 && n.age < .5f) { n.amount += float(gold), n.pos = pos, n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  numbers_.push_back({pos, float(gold), 0, 0, false, 0, nullptr, 3});
}
void Hud::note(const std::string& text, glm::vec3 color) {
  if (notes_.size() >= kMaxNotes) notes_.erase(notes_.begin());
  notes_.push_back({text, color});
}
void Hud::fell(const std::string& by, glm::vec4 byColor, const std::string& who, glm::vec4 whoColor) {
  if (fallen_.size() >= kMaxFallen) fallen_.erase(fallen_.begin());
  fallen_.push_back({by, who, byColor, whoColor});
}
void Hud::roundWon(int winner, int player, int fighter) { bannerKind_ = winner < 0 ? 3 : winner == player ? 1 : 2; bannerFor_ = fighter; banner_ = 0; }
void Hud::roundStarted() { fight_ = kStartWord, knell_ = closes_ = 99, closing_ = false; }
void Hud::knell() { knell_ = 0, ++knells_; }
Hud::Known Hud::shownOf(int id) const {
  Known k = size_t(id) < known_.size() ? known_[size_t(id)] : Known{};
  if (lies_.about(id)) k.health = lies_.health(id), k.chip = lies_.chip(id);
  return k;
}
void Hud::update(float dt, const World& world, int player, float lies) {
  time_ += dt;
  lies_.update(dt, world, player, lies);
  if (std::string what = lies_.note(); !what.empty()) note(what, {.86f, .82f, .72f});
  banner_ += dt;
  if (world.phase() != Phase::RoundOver) bannerKind_ = 0;
  fight_ = std::max(0.f, fight_ - dt);
  knell_ += dt, closes_ += dt, report_.age += dt;
  hunger_ = !world.hunger() ? -1 : hunger_ < 0 ? 0 : hunger_ + dt;
  for (Number& n : numbers_) n.age += dt;
  for (Struck& each : struck_) each.age += dt;
  std::erase_if(struck_, [](const Struck& each) { return each.age >= kStruck; });
  std::erase_if(numbers_, [](const Number& n) { return n.age >= kNumberLife; });
  if (closes_ >= 4) herald_.age += dt;
  for (Note& n : notes_) n.age += dt;
  std::erase_if(notes_, [](const Note& n) { return n.age >= kNoteLife; });
  const Fighter& f = world.fighters()[size_t(player)];
  if (world.phase() == Phase::Fighting) clock_ = std::max(0.f, world.closedIn());
  // What the fog of war hides isn't shown up here either: the bar keeps what was last seen.
  known_.resize(world.fighters().size());
  for (const Fighter& o : world.fighters()) {
    if (o.brain == Brain::Creature) continue;
    Known& k = known_[size_t(o.id)];
    const bool seen = world.phase() != Phase::Fighting || f.act == Act::Dead || o.act == Act::Dead || o.team == f.team || world.canSee(f, o);
    k.seen = approach(k.seen, seen ? 1.f : 0.f, dt / .25f);
    if (seen) k.health = share(world, o);
    k.chip = k.chip < k.health ? k.health : std::max(k.health, k.chip - dt * .55f);
  }
  for (Fallen& each : fallen_) each.age += dt;
  std::erase_if(fallen_, [](const Fallen& each) { return each.age >= kFallenLife; });
  flare_ = f.enraged && !wasEnraged_ ? 1.f : std::max(0.f, flare_ - dt * 1.6f);
  wasEnraged_ = f.enraged;
  purse_ = std::max(0.f, purse_ - dt * .8f);
  turned_ = std::max(0.f, turned_ - dt);
  loaded_ = wasLoading_ && f.reload <= 0 && f.shells > 0 && f.shells >= world.ammo(f, f.pick[Attack]) ? 1.f : std::max(0.f, loaded_ - dt * 2.5f);
  wasLoading_ = f.reload > 0;
  if (weapon_ != f.pick[Attack]) weapon_ = f.pick[Attack], turned_ = 1.3f;
  // The hand, sorted by what the cards are.
  for (Held& c : held_) c.age += dt;
  for (Held& c : played_) c.age += dt;
  std::erase_if(played_, [](const Held& c) { return c.age >= kPlayed; });
  std::vector<uint8_t> now = f.hand;
  for (size_t i = held_.size(); i-- > 0;) {
    const auto it = std::find(now.begin(), now.end(), held_[i].code);
    if (it != now.end()) { now.erase(it); continue; }
    if (f.act != Act::Dead) played_.push_back({held_[i].code, 0, held_[i].x});
    held_.erase(held_.begin() + std::ptrdiff_t(i));
  }
  for (const uint8_t c : now) held_.push_back({c});
  std::stable_sort(held_.begin(), held_.end(), [](const Held& a, const Held& b) { return a.code < b.code; });
  for (size_t i = 0; i < held_.size(); ++i) held_[i].x = held_[i].x < 0 ? float(i) : held_[i].x + (float(i) - held_[i].x) * damp(14, dt);
  for (int s = 0; s < SlotCount; ++s) {
    ready_[s] = std::max(0.f, ready_[s] - dt * 3);
    refused_[s] = std::max(0.f, refused_[s] - dt * 1.6f);
    const float left = world.wait(f, s);
    const int pick = world.choice(f, s);
    if (lies_.on() ? lies_.flash(s) : wasCooling_[s] > 0 && left <= 0 && s != Attack && pick == wasPick_[s]) ready_[s] = 1;
    wasCooling_[s] = left, wasPick_[s] = pick;
  }
  const float missed = world.missed(f, Attack, world.choice(f, Attack));
  if (missed > missed_ && missed > world.ability(f, Attack).missed - .3f && f.act != Act::Dead) refuse(Attack, "Missed");
  if (missed_ > 0 && missed_ < .3f && missed <= 0) ready_[Attack] = 1;      // not when the weapon was thrown meanwhile
  missed_ = missed;
  if (std::exchange(seized_, f.seized) && !f.seized && f.act != Act::Dead) ready_[Attack] = 1;
  for (int i = 0; i < kItems; ++i) {
    itemReady_[i] = std::max(0.f, itemReady_[i] - dt * 3), itemSprung_[i] = std::max(0.f, itemSprung_[i] - dt * 1.8f);
    if (f.items[i] && itemWaited_[i] > 0 && f.itemWait[i] <= 0 && world.item(f, i)->power.cooldown > 1) itemReady_[i] = 1;
    itemWaited_[i] = f.itemWait[i];
  }
}

void Hud::struck(glm::vec2 from, float strength) {
  for (Struck& s : struck_) if (glm::dot(s.from, from) > .92f && s.age < .6f) { s.from = from, s.strength = std::min(1.f, s.strength * (1 - s.age) + strength), s.age = 0; return; }
  if (struck_.size() >= 8) struck_.erase(struck_.begin());
  struck_.push_back({from, strength, 0});
}
void Hud::herald(const std::string& what, const std::string& line, glm::vec4 color) {
  const bool known = std::find(heralded_.begin(), heralded_.end(), what) != heralded_.end();
  if (!known) heralded_.push_back(what);
  herald_ = {what, line, color, 0, known};
}
// Where blows came from: an arc around the feet of the player's fighter on that side.
void Hud::blows(Ui& ui, const ViewCamera& camera, glm::vec2 screen, const Fighter& me) const {
  constexpr float kFlat = .87f;                  // a circle on the ground, seen from above at this angle
  glm::vec2 at;
  if (struck_.empty() || !camera.project({me.pos.x, .5f, me.pos.y}, screen, at)) return;
  at /= ui.k;
  for (const Struck& s : struck_) {
    const float a = 1 - smooth(s.age / kStruck), out = 84 + 10 * (1 - ease(s.age / .16f)), half = .34f + .22f * s.strength, thick = 6 + 6 * s.strength;
    const float mid = std::atan2(s.from.y, s.from.x);
    for (const bool shadow : {true, false}) for (int n = -14; n <= 14; ++n) {
      const float t = float(n) / 14, turn = mid + half * t, size = (thick * (1 - .72f * t * t)) + (shadow ? 3.f : 0.f);
      const glm::vec2 p = at + glm::vec2(std::cos(turn), std::sin(turn) * kFlat) * out;
      ui.rect({p - size / 2, glm::vec2(size)}, shadow ? with(kInk, .30f * a) : with(kBad, (.55f + .45f * s.strength) * a), size / 2);
    }
  }
}
void Hud::refuse(int slot, std::string why) { if (slot >= 0 && slot < SlotCount) refused_[slot] = 1, why_[slot] = std::move(why); }
void Hud::broken(int slot) { refuse(slot, "Interrupted"); }

float Hud::hides(glm::vec2 screen, glm::vec2 feet, glm::vec2 head) {
  constexpr float kHigh = 172, kHalf = 236, kItemsWide = 190, kBody = 22, kSoft = 34;      // of the abilities with the health over them, and of the items to their left
  const float k = uiScale(screen);
  const glm::vec2 room = screen / k;
  feet /= k, head /= k;
  const float top = room.y - kHigh, down = std::min(std::max(feet.y, head.y), room.y) - top, x = (feet.x + head.x) / 2;
  const float side = std::min(x + kBody - (room.x / 2 - kHalf - kItemsWide), room.x / 2 + kHalf - (x - kBody));
  return std::min(head.y, feet.y) > room.y ? 0.f : smooth(down / kSoft) * smooth(side / kSoft);
}
namespace { float chartWide(const Ui& ui) { return std::clamp(ui.room.x / 2 - 236 - 204 - 22, 160.f, 246.f); } }      // it leaves room for the items
namespace { constexpr float kScoresHigh = 96, kPictureWide = 394, kPictureHigh = 264; }
float Hud::covers(glm::vec2 screen, glm::vec2 feet, glm::vec2 head) {
  const float k = uiScale(screen), x = std::abs((feet.x + head.x) / 2 / k - screen.x / k / 2), reach = std::min(330.f, screen.x / k / 2 - 160) + 84 + 62;
  return std::max(feet.y, head.y) < 0 ? 0.f : smooth((kScoresHigh - std::min(feet.y, head.y) / k) / 30) * smooth((reach + 20 - x) / 30);
}
float Hud::topOf(glm::vec2 screen, float x) {
  const float k = uiScale(screen), reach = std::min(330.f, screen.x / k / 2 - 160) + 84 + 62 + 40;
  return std::abs(x / k - screen.x / k / 2) < reach ? (kScoresHigh + 32) * k : 0.f;
}
float Hud::coversPicture(glm::vec2 screen, glm::vec2 feet, glm::vec2 head, bool left) {
  const float k = uiScale(screen), x = (feet.x + head.x) / 2 / k, from = left ? 26.f : screen.x / k - 26 - kPictureWide, y = std::min(feet.y, head.y) / k;
  return smooth((x - from + 30) / 30) * smooth((from + kPictureWide + 30 - x) / 30) * smooth((std::max(feet.y, head.y) / k - 90) / 20) * smooth((120 + kPictureHigh - y) / 20);
}
glm::vec2 Hud::barRoom(glm::vec2 screen, const Fighter& f) { return glm::vec2(122, f.lasting.empty() ? 38 : 70) * uiScale(screen); }
void Hud::bar(FrameScene& s, glm::vec2 at, glm::vec2 screen, glm::vec4 color, const World& world, const Content& content, const Fighter& real, const HealthView& seen, const std::string& name, bool alarm, float due, int copy) const {
  const bool lied = lies_.about(real.id);
  const Fighter other = lied ? lies_.told(world, real, copy) : Fighter{};
  const Fighter& f = lied ? other : real;
  HealthView view = seen;
  if (lied) view.chip = lies_.chip(real.id, copy), due = 0;
  const CharacterDef& def = world.def(f.def);
  Ui ui(s, screen, uiScale(screen));
  const bool creature = f.brain == Brain::Creature;
  const bool plays = f.playing();
  const float w = f.wild() ? 54 : creature && !def.summon.boss ? 78 : 112, h = f.wild() ? 4 : creature ? 6 : 9;
  const glm::vec2 p = at / ui.k - glm::vec2(w / 2, h);
  const bool heats = def.abilities[Attack].heat.exists(), flown = world.swarms(f) && !lied;      // flown: the bar is that of this one fly, and what the whole swarm has left is the strip below
  const float all = std::max(1.f, world.most(f)), most = flown ? world.bodyOf(f) : all, ratio = saturate((flown || (f.fly && f.owner >= 0) ? world.bodyLeft(f) : f.health) / most), lost = std::min(ratio, f.wound / most);
  const float strip = def.rage.exists() || heats || plays || flown ? 3.f : 0.f;       // the rage meter in small, how hot the guns are, or how far a song has come
  ui.rect(Box{p, {w, h + (strip > 0 ? strip + 2 : 0)}}.grown(2), with(kInk, .86f), 2);
  if (strip > 0 && f.rage > 0) ui.rect({p + glm::vec2(0, h + 2), {w * f.rage, strip}}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1));
  if (heats && f.heat > 0) ui.rect({p + glm::vec2(0, h + 2), {w * f.heat, strip}}, heatColor(f, time_));
  if (plays) ui.rect({p + glm::vec2(0, h + 2), {w * saturate(float(f.level + 1) / float(def.music.top() + 1)), strip}}, glm::mix(kBrass, kGlow, .5f + .5f * std::sin(time_ * 8)));
  if (flown) ui.rect({p + glm::vec2(0, h + 2), {w * saturate(f.health / all), strip}}, glm::mix(color, kBone, .45f));
  if (view.chip > ratio) ui.rect({p + glm::vec2(w * ratio, 0), {w * (view.chip - ratio), h}}, {1.f, .9f, .72f, .95f});
  if (ratio > 0) {
    ui.shade({p, {w * ratio, h}}, glm::mix(color, kBone, .18f), color * glm::vec4(.78f, .78f, .78f, 1), {0, 1}, 1);
    if (lost > .004f) ui.rect({p + glm::vec2(w * (ratio - lost), 0), {w * lost, h}}, {.10f, .06f, .07f, .62f});   // delayed damage that will still take this much
    if (due > 0) {                               // what their open cuts would cost them, and a frame once that is all they have left
      const float open = std::min(ratio, (due - f.shield) / most);
      if (open > .004f) ui.rect({p + glm::vec2(w * (ratio - open), 0), {w * open, h}}, with(kBone, .62f));
      if (open >= ratio) ui.frame(Box{p, {w, h}}.grown(3), with(kGlow, .65f + .35f * std::sin(time_ * 11)), 2, 2);
    }
  }
  if (f.shield > 0) ui.rect({p - glm::vec2(0, 2), {w * saturate(f.shield / all), 4}}, kShield, 1);
  for (float tick = 25; !creature && tick < most - 1; tick += 25) ui.rect({p + glm::vec2(w * tick / most, h * .5f), {1, h * .5f}}, {0, 0, 0, .55f});
  ui.text(p + glm::vec2(w / 2, creature ? -11 : -13), Ui::fit(name, 150, {creature ? 14.f : 18.f, kBone, kNarrow, .04f}), {creature ? 14.f : 18.f, alarm ? kGlow : creature ? kDim : kBone, kNarrow, .04f, 1});
  // What is on them: an icon each, with the number of stacks and, below it, the time that is left.
  const float tile = creature ? 18 : 24, gap = 5;
  const Letters many{creature ? 16.f : 20.f, kBone, kNarrow, 0, 1};
  const auto wide = [&](const Status& each) { return tile + (world.lasting(each.kind).most > 1 ? Ui::width(std::to_string(each.stacks), many) + 7 : 0.f); };
  float total = -gap;
  for (const Status& each : f.lasting) total += wide(each) + gap;
  glm::vec2 to = p + glm::vec2((w - total) / 2, (creature ? -22.f : -26.f) - tile - 4);
  for (const Status& each : f.lasting) {
    const LastingDef& kind = world.lasting(each.kind);
    const float room = wide(each);
    ui.rect(Box{to, {room, tile + 4}}.grown(2), with(kInk, .82f), 3);
    if (const int banned = written(world, f, each); banned > 0) forbidden(ui, {to, glm::vec2(tile)}, content.looks[size_t(f.def)].iconOf(banned, world.choice(f, banned)));
    else mark(ui, {to, glm::vec2(tile)}, content.lasting[size_t(each.kind)], kind.good);
    ui.rect({to + glm::vec2(0, tile + 1), {room * saturate(each.left / std::max(.01f, each.lasts)), 3}}, kind.good ? kGood : kBad);
    if (const CourtDef* c = kind.gauge ? world.court(f) : nullptr) for (const float act : c->acts) ui.rect({to + glm::vec2(room * act - 1, tile), {2, 5}}, f.madness >= act ? kBone : kDim);      // where the first and the second act begin
    if (kind.most > 1) ui.text(to + glm::vec2(tile + (room - tile) / 2, tile / 2), std::to_string(each.stacks), many);
    to.x += room + gap;
  }
}

// The painted meter: back, fill, frame, and a glow while it lasts. Without the pictures a plain bar does the job.
void Hud::rage(Ui& ui, glm::vec2 bottom, const Fighter& f, const CharacterLook& look) const {
  constexpr glm::vec4 kShown(.006f, .10f, .987f, .965f);     // the part of the pictures that isn't empty
  constexpr float kFrom = .24f, kTo = .935f;                // where the fill runs
  const float w = 340, full = w / (kShown.z - kShown.x), h = full / 4 * (kShown.w - kShown.y);
  const glm::vec2 pos(bottom.x - w / 2, bottom.y - h);
  const auto layer = [&](int icon, glm::vec4 color, float to) {
    if (icon < 0 || to <= kShown.x) return;
    glm::vec4 part = kShown;
    part.z = std::min(kShown.z, to);
    ui.picture(icon, {pos, {w * (part.z - kShown.x) / (kShown.z - kShown.x), h}}, color, 0, part);
  };
  const float beat = .5f + .5f * std::sin(time_ * 5.5f);
  if (look.meter.back < 0 || look.meter.fill < 0) {
    ui.rect({pos + glm::vec2(w * .1f, h * .5f), {w * .8f, 12}}, with(kInk, .8f), 2);
    if (f.rage > 0) ui.rect({pos + glm::vec2(w * .1f, h * .5f), {w * .8f * f.rage, 12}}, f.enraged ? glm::vec4(.95f, .46f, .20f, 1) : glm::vec4(.62f, .30f, .20f, 1), 2);
    return;
  }
  layer(look.meter.back, glm::vec4(1), 1);
  const float tone = f.enraged ? .92f + .08f * beat : .62f;             // dull until it is full
  layer(look.meter.fill, glm::vec4(tone, tone, tone, 1), kFrom + (kTo - kFrom) * f.rage);
  layer(look.meter.frame, glm::vec4(1), 1);
  if (f.enraged || flare_ > 0) layer(look.meter.glow, glm::vec4(1, .92f, .85f, (f.enraged ? .16f + .08f * beat : 0.f) + .4f * flare_), 1);
}

// The choices of a slot in a row, the one in hand marked.
void Hud::choices(Ui& ui, glm::vec2 bottom, const World& world, const Fighter& f, const CharacterLook& look, int slot, float alpha) const {
  const CharacterDef& def = world.def(f.def);
  const int now = world.choice(f, slot);
  std::vector<int> there;                    // what has yet to be found isn't offered
  for (int i = 0; i < def.choices(slot); ++i) if (world.owns(f, slot, i) && def.ability(slot, i).chosen()) there.push_back(i);
  const int n = int(there.size());
  if (n == 0) {
    ui.rect({bottom - glm::vec2(160, 34), {320, 30}}, with(kInk, .84f * alpha), 3);
    ui.text(bottom - glm::vec2(0, 19), "Nothing here yet. Look for chests", {18, with(kBone, alpha), kNarrow, .04f, 1, 0});
    return;
  }
  const float box = 48, gap = 7, total = box * float(n) + gap * float(n - 1), before = ui.alpha;
  const glm::vec2 pos(bottom.x - total / 2, bottom.y - box - 34);
  ui.alpha *= alpha;
  const bool turns = n > 1 && controllerPrompts();          // then the panel is longer, to show how
  ui.rect({pos - glm::vec2(12, 10), {total + (turns ? 64.f : 24.f), box + 42}}, with(kInk, .84f), 3);
  if (turns) ui.knob({pos.x + total + 13, pos.y + box / 2}, Knob::Sideways, 26);
  ui.rule({bottom.x, pos.y - 10}, total * .8f, with(kBrass, .8f));
  for (int nth = 0; nth < n; ++nth) {
    const int i = there[size_t(nth)], have = def.ability(slot, i).found > 0 ? f.bag[slot][i] : 0;
    const Box b{pos + glm::vec2((box + gap) * float(nth), 0), glm::vec2(box)};
    const int icon = look.iconOf(slot, i);
    const float wait = world.wait(f, slot, i), tone = (i == now ? 1.f : .55f) * (wait > 0 && def.ability(slot, i).rest > 0 ? .5f : 1.f);
    ui.rect(b, kInk, 3);
    ui.picture(icon, b, icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f) * tone, 1), 3);
    ui.frame(b, i == now ? kGlow : with(kBone, .16f), i == now ? 2.f : 1.f, 3);
    if (wait > .05f && def.ability(slot, i).rest > 0) ui.wedge(b, {0, 0, 0, .55f}, wait / def.ability(slot, i).rest, 3), ui.text(b.mid(), std::to_string(int(std::ceil(wait))), {22, kBone, kNarrow, 0, 1});
    if (i == now) ui.sign(Sign::Fang, {b.mid().x, b.pos.y - 9}, 6, kGlow);
    if (have > 0 && slot == Attack) ui.rect({b.pos + glm::vec2(4, box - 7), {box - 8, 4}}, glm::vec4(rarityColor(have), 1), 1);
    else if (have > 0) ui.text({b.right() - 4, b.bottom() - 10}, "x" + std::to_string(have), {17, kBone, kNarrow, 0, 2});
    if (slot == Attack && def.ability(slot, i).shells > 0) ui.text({b.right() - 4, b.pos.y + 10}, std::to_string(i == f.pick[Attack] ? f.shells : f.magazine[i & 7]), {17, kBone, kNarrow, 0, 2});
  }
  const int rarity = slot == Attack && def.ability(slot, now).found > 0 ? f.bag[slot][now] : 0;
  std::string name = def.ability(slot, now).name;
  if (rarity > 0) {
    const int more = int(std::lround((world.strength(f, slot, now) - 1) * 100));
    name = std::string(rarityName(rarity)) + " " + name + (more > 0 ? "   +" + std::to_string(more) + "% damage" : "");
  }
  ui.text({bottom.x, pos.y + box + 17}, name, {18, rarity > 0 ? glm::vec4(rarityColor(rarity), 1) : kBone, kNarrow, .04f, 1, 0});
  ui.alpha = before;
}

// What works for or against the player at the moment.
// Between the songs: how fast the next one is and which notes it has. During a song: its parts, how strong it has become, and what its chord would be worth now.
void Hud::music(Ui& ui, Box b, const World& world, const Fighter& f, const HudMode& mode) const {
  const MusicDef& m = world.def(f.def).music;
  const float y = b.mid().y;
  const auto percent = [](float more) { return "+" + whole(std::max(0.f, more) * 100) + "%"; };
  ui.rect(b, with(kInk, .80f), 3);
  if (f.playing()) {
    const int parts = int(world.piece(f).parts.size());
    const float earned = world.earned(f), wide = 156 / float(parts);
    for (int i = 0; i < parts; ++i) {
      const Box part{{b.pos.x + 10 + wide * float(i), y - 4}, {wide - 5, 8}};
      const float over = saturate(world.played(f) * float(parts) - float(i));
      ui.rect(part, with(kBone, .16f), 1);
      if (over > 0) ui.shade({part.pos, {part.size.x * over, part.size.y}}, kBrass, kGlow, {1, 0}, 1);
    }
    const Letters what{16, kDim, kNarrow, .03f}, much{19, earned > .5f ? kGlow : kBone, kNarrow, .02f, 2};
    const float power = ui.text({b.pos.x + 176, y}, "Power", what);
    ui.text({b.pos.x + 176 + power + 7, y}, percent(world.flair(f) - 1), {19, f.level > 0 ? kGlow : kBone, kNarrow, .02f});
    const std::string worth = whole(earned * 100) + "%";
    if (f.songChord) return;
    ui.text({b.right() - 10, y}, worth, much);
    const float right = b.right() - 56 - Ui::width("Last chord", what);
    ui.text({right, y}, "Last chord", what), ui.key({right - 8 - Ui::keyWidth("G", 21), y}, "G", 21);
    return;
  }
  const int speed = std::min(mode.songs / MusicDef::kHands, int(m.speeds.size()) - 1), hand = mode.songs % MusicDef::kHands;
  float x = b.pos.x + 9;
  const auto choice = [&](const std::string& name, bool on) {
    const Letters l{17, on ? kGlow : with(kDim, .62f), kNarrow, .03f};
    const float w = ui.text({x, y}, name, l);
    if (on) ui.rect({{x, y + 10}, {w, 2}}, kBrass);
    x += w + 11;
  };
  x += ui.key({x, y}, "Wheel", 21) + 8;
  for (int i = 0; i < int(m.speeds.size()); ++i) choice(m.speeds[size_t(i)].name, i == speed);
  x += 9;
  x += ui.key({x, y}, "G", 21) + 8;
  for (int i = 0; i < MusicDef::kHands; ++i) choice(m.hands[i].name, i == hand);
  ui.text({b.right() - 10, y}, percent(m.power(speed, hand) * m.levels[f.level] * (1 + m.boost(f.run)) - 1), {19, f.level > 0 ? kGlow : kBone, kNarrow, .02f, 2});
}
void Hud::state(Ui& ui, glm::vec2 centre, const Content& content, const World& world, const Fighter& f, bool ends) const {
  struct Chip { std::string text; glm::vec4 color; int icon = -1; };
  std::vector<Chip> list;
  const auto timed = [](const char* what, float t) { return std::string(what) + "  " + whole(t) + " s"; };
  for (const Status& each : f.lasting) {
    const LastingDef& kind = world.lasting(each.kind);
    if (const int s = written(world, f, each); s > 0) { list.push_back({timed(("Don't use " + world.ability(f, s).name).c_str(), each.left), kBad, content.lasting[size_t(each.kind)]}); continue; }
    const std::string what = kind.name + (kind.most > 1 ? " x" + std::to_string(each.stacks) : "");
    if (const int act = kind.gauge ? world.act(f) : 0; act > 0) { list.push_back({what + (act == 1 ? "  Act I" : act == 2 ? "  Act II" : "  Act III"), kBad, content.lasting[size_t(each.kind)]}); continue; }
    list.push_back({kind.time >= kForever ? what : timed(what.c_str(), each.left), kind.good ? kGood : kBad, content.lasting[size_t(each.kind)]});
  }
  if (f.supply > 0) list.push_back({std::string(f.material == 2 ? "Steel" : "Stone") + " x" + std::to_string(f.supply), kBone});
  if (f.shield > 0) list.push_back({"Shield " + whole(f.shield), kShield});
  if (f.hasted <= 0 && f.ground > 0) list.push_back({"Faster", kGood, content.lasting[Haste]});
  if (f.boosted <= 0 && f.power > 0) list.push_back({"Stronger", kGood, content.lasting[Boost]});
  if (f.quick > 0) list.push_back({"Quicker cooldowns", kGood});
  if (f.bore > 0) list.push_back({timed("Core Rounds", f.bore), kGood, content.looks[size_t(f.def)].icon[Skill3]});
  if (f.hearing > 0) list.push_back({timed("Listening", f.hearing), kGood, content.listening});
  if (f.cover) list.push_back({"Hidden", kGood});
  if (f.slowed <= 0 && (f.mud > 0 || world.drag(f) < 1)) list.push_back({"Slowed", kBad, content.lasting[Slow]});
  float total = -8;
  for (const auto& [text, color, icon] : list) total += Ui::width(text, {16, color, kNarrow, .04f}) + 28 + (icon >= 64 ? 22.f : 0.f);
  float x = ends ? centre.x - total : centre.x - total / 2;
  for (const auto& [text, color, icon] : list) {
    const Letters l{16, color, kNarrow, .04f, 0, 0};
    const float room = icon >= 64 ? 22 : 0;
    const Box b{{x, centre.y - 12}, {Ui::width(text, l) + 20 + room, 24}};
    ui.leaning(b, with(kInk, .80f), 6);
    ui.leaning({{b.pos.x - 1, b.pos.y}, {3, 24}}, color, 6);
    if (room > 0) mark(ui, {{b.pos.x + 9, centre.y - 10}, glm::vec2(20)}, icon, true);
    ui.text({b.pos.x + 11 + room, centre.y}, text, l);
    x += b.size.x + 8;
  }
}

void Hud::abilities(Ui& ui, const Content& content, const World& world, const Fighter& f, const HudMode& mode, std::vector<Spot>& spots) const {
  const CharacterLook& look = content.looks[size_t(f.def)];
  constexpr float kBox = 64, kUlt = 78, kGap = 11;
  const CharacterDef& def = world.def(f.def);
  float total = -kGap;
  for (const auto& o : kOrder) if (shows(def, o.first)) total += (o.first == Ult ? kUlt + 6 : kBox) + kGap;
  // The lower edge of the boxes, and their middle: further left on a narrow screen, where a hand of cards or its deck would lie over them.
  const float base = ui.room.y - 44, beside = def.deck.exists() ? handLeft(ui, def.deck.hand) - 14 - std::max(total / 2, 220 + 24 + 84.f) : 1e9f, cx = std::min(ui.room.x / 2, beside);
  bool named = def.finds.exists();          // abilities that change need their name above them
  const auto parted = [&](const std::string& name, float room) {        // where a name that would be too small to read in one line goes on in a second one, npos = nowhere
    return Ui::width(name, Letters{15, kBone, kNarrow, .02f, 1}) > room * 1.4f ? name.find(' ', name.size() / 2 - std::min(name.size() / 2, size_t(2))) : std::string::npos;
  };
  const auto several = [&](int s) { for (int i = 1; i < def.choices(s); ++i) if (def.ability(s, i).from != AbilityDef::From::Answer) return true; return false; };
  for (int s = 0; s < kInputSlots; ++s) named |= s != Attack && several(s);
  ui.shade({{0, ui.room.y - 190}, {ui.room.x, 190}}, {0, 0, 0, 0}, {0, 0, 0, .50f}, {0, 1});
  // Own health, large enough to read without looking for the bar over the head.
  const Box hb{{cx - 220, base - kBox - (named ? 60 : 40)}, {440, 17}};
  const float most = world.most(f), ratio = saturate(f.health / most), beat = .5f + .5f * std::sin(time_ * 7);
  const bool low = ratio < .28f && ratio > 0;
  const glm::vec4 fill = low ? glm::mix(kFoe, kBad, beat) : kOwn;
  if (low) ui.soft(hb, with(kBad, .30f * beat), 14, 2);
  ui.rect(hb.grown(3), with(kInk, .86f), 3);
  const float chip = size_t(f.id) < known_.size() ? shownOf(f.id).chip : ratio;
  if (chip > ratio) ui.rect({hb.pos + glm::vec2(hb.size.x * ratio, 0), {hb.size.x * (chip - ratio), hb.size.y}}, {1.f, .9f, .72f, .85f}, 1);
  if (ratio > 0) ui.shade({hb.pos, {hb.size.x * ratio, hb.size.y}}, glm::mix(fill, kBone, .20f), fill * glm::vec4(.70f, .70f, .70f, 1), {0, 1}, 1);
  if (const float lost = std::min(ratio, f.wound / most); lost > .003f) ui.rect({hb.pos + glm::vec2(hb.size.x * (ratio - lost), 0), {hb.size.x * lost, hb.size.y}}, {.10f, .06f, .07f, .66f});    // delayed damage that will still take this much
  if (f.shield > 0) ui.rect({hb.pos - glm::vec2(0, 3), {hb.size.x * saturate(f.shield / most), 6}}, kShield, 1);
  for (float tick = 25; tick < most - 1; tick += 25) ui.rect({hb.pos + glm::vec2(hb.size.x * tick / most, hb.size.y * .55f), {1, hb.size.y * .45f}}, {0, 0, 0, .5f});
  ui.text({hb.pos.x + 9, hb.mid().y}, whole(f.health), {18, kBone, kNarrow, .02f});
  ui.text({hb.right() - 8, hb.mid().y}, whole(most), {14, with(kBone, .70f), kNarrow, .02f, 2});
  if (def.hangar.exists()) hangar_view::fitted(ui, content, world, f, {hb.pos.x - 16, hb.bottom() + 5}, 26);
  float over = hb.pos.y - 8;
  if (f.form > 0) {         // how long it stays in this form
    const float longest = std::max(f.form, world.def(f.self).abilities[Ult].effects.front().lasts);
    ui.rect({{hb.pos.x - 3, over - 5}, {hb.size.x + 6, 5}}, with(kInk, .8f));
    ui.shade({{hb.pos.x, over - 4}, {hb.size.x * f.form / longest, 3}}, kBrass, kGlow, {1, 0});
    over -= 10;
  }
  if (def.rage.exists()) rage(ui, {cx, over + 2}, f, look), over -= 72;
  if (def.abilities[Attack].heat.exists()) {       // how hot the guns have made the engine, and how long it takes to cool once that was too much
    const AbilityDef::Heat& heat = def.abilities[Attack].heat;
    const Box strip{{hb.pos.x, over - 13}, {hb.size.x, 9}};
    const glm::vec4 hot = heatColor(f, time_);
    if (f.seized || f.heat > .75f) ui.soft(strip, with(hot, f.seized ? .50f : 2 * (f.heat - .75f)), 14, 3);
    ui.rect(strip.grown(3), with(kInk, .86f), 3);
    if (f.heat > 0) ui.shade({strip.pos, {strip.size.x * f.heat, strip.size.y}}, f.seized ? hot : glm::mix(hot, kInk, .35f), hot, {1, 0}, 1);
    ui.rect({strip.pos + glm::vec2(strip.size.x * .8f, 0), {2, strip.size.y}}, with(kBad, .9f));
    ui.text({strip.pos.x - 12, strip.mid().y}, "HEAT", {14, f.heat > .75f ? hot : kDim, kNarrow, .10f, 2});
    if (f.seized) {
      ui.text({cx, strip.mid().y}, "OVERHEATED", {17, kBone, kNarrow, .14f, 1, 2});
      ui.text({strip.right() + 12, strip.mid().y}, amountText(std::max(.1f, f.heat * heat.seize)) + " s", {17, kBone, kNarrow, .02f});
    }
    over -= 24;
  }
  if (def.clock.exists()) {                        // how much faster the seconds on its opponents make it
    const Box strip{{hb.pos.x, over - 11}, {hb.size.x, 7}};
    const float gain = world.hurry(f), full = saturate(gain / std::max(.01f, def.clock.most));
    if (full >= 1) ui.soft(strip, with(kGlow, .32f + .12f * std::sin(time_ * 12)), 12, 3);
    ui.rect(strip.grown(3), with(kInk, .86f), 3);
    if (gain > 0) ui.shade({strip.pos, {strip.size.x * full, strip.size.y}}, glm::mix(kBrass, kInk, .2f), kGlow, {1, 0}, 1);
    const int ticks = int(std::lround(def.clock.most / std::max(.001f, def.clock.faster)));
    for (int n = 1; n < ticks && ticks < 40; ++n) ui.rect({strip.pos + glm::vec2(strip.size.x * float(n) / float(ticks), 0), {n % 3 ? 1.f : 2.f, strip.size.y}}, {0, 0, 0, .55f});
    ui.text({strip.pos.x - 12, strip.mid().y}, "HASTE", {14, gain > 0 ? kGlow : kDim, kNarrow, .10f, 2});
    if (gain > 0) ui.text({strip.right() + 12, strip.mid().y}, "+" + std::to_string(int(std::lround(gain * 100))) + "%", {17, kBone, kNarrow, .02f});
    over -= 22;
  }
  if (def.swarm.exists()) {                        // its bodies: the one that is flown first, then the others, each with what is left of it
    const float w = hb.size.x / float(def.swarm.most), full = world.bodyOf(f);
    int n = 0;
    const auto cell = [&](float left, bool own, const HudMode::Body* body) {
      const Box b{{hb.pos.x + w * float(n) + 2, over - 14}, {w - 4, 9}};
      const bool away = body && body->posted;      // it waits somewhere, so it is paler
      const glm::vec4 color = own ? kGlow : glm::vec4(glm::mix(def.color, glm::vec3(1), .12f) * (away ? .55f : .82f), 1);
      if (body && body->alert > 0) ui.soft(b, with(kBad, .7f * body->alert), 12, 3);
      if (own) ui.soft(b, with(kGlow, .28f), 10, 3);
      ui.rect(b.grown(2), with(kInk, .88f), 3);
      if (left > 0) ui.shade({b.pos, {b.size.x * saturate(left / full), b.size.y}}, glm::mix(color, kInk, .35f), color, {1, 0}, 1);
      if (own) ui.frame(b.grown(2), with(kGlow, .85f), 1.5f, 3);
      else if (body && body->next) for (float side : {0.f, 1.f}) ui.rect({{side > 0 ? b.right() : b.pos.x - 2, b.pos.y - 2}, {2, b.size.y + 4}}, with(kBone, .85f));      // the one that comes next, as around it in the world
      if (body && body->struck > 0) ui.rect(b, with(kBad, .8f * body->struck), 2);
      ++n;
    };
    if (!mode.bodies.empty()) for (const HudMode::Body& b : mode.bodies) if (n < def.swarm.most) cell(b.left, b.id == f.id, &b);
    if (mode.bodies.empty() && f.bay == Bay::Out && f.act != Act::Dead) cell(world.bodyLeft(f), true, nullptr);
    if (mode.bodies.empty()) for (const Fighter& o : world.fighters()) if (o.fly && o.owner == f.id && o.act != Act::Dead && n < def.swarm.most) cell(world.bodyLeft(o), false, nullptr);
    while (n < def.swarm.most) cell(0, false, nullptr);
    over -= 27;
  }
  if (def.coil.exists()) {                         // how large it has grown
    const Box strip{{hb.pos.x, over - 11}, {hb.size.x, 7}};
    const float grown = saturate(f.bulk / def.coil.most), burn = f.sprinting ? .5f + .5f * std::sin(time_ * 16) : 0.f;
    if (f.sprinting) ui.soft(strip, with(kGlow, .30f + .20f * burn), 12, 3);
    ui.rect(strip.grown(3), with(kInk, .86f), 3);
    if (grown > 0) ui.shade({strip.pos, {strip.size.x * grown, strip.size.y}}, glm::mix(kBrass, kGlow, burn), glm::mix(kGlow, kBone, .5f * burn), {1, 0}, 1);
    for (int n = 1; n < 8; ++n) ui.rect({strip.pos + glm::vec2(strip.size.x * float(n) / 8, 0), {1, strip.size.y}}, {0, 0, 0, .5f});
    ui.text({strip.right() + 12, strip.mid().y}, whole(f.bulk), {17, grown >= 1 ? kGlow : kBone, kNarrow, .02f});
    over -= 20;
  }
  if (def.music.exists()) music(ui, {{hb.pos.x - 3, over - 30}, {hb.size.x + 6, 28}}, world, f, mode), over -= 36;
  state(ui, {f.playing() ? cx - 190 : cx, over - 14}, content, world, f, f.playing());            // the lanes of the notes stand in the middle, and the wind beside them
  float up = over - (f.playing() ? 400.f : 50.f);                            // the newest find is the lowest
  if ((mode.held >= 0 && !def.deck.exists()) || turned_ > 0) up -= 92;
  for (size_t n = notes_.size(); n-- > 0; up -= 28) {
    const Note& note = notes_[n];
    const float alpha = saturate((kNoteLife - note.age) * 3) * saturate(note.age * 10);
    const Letters l{19, glm::vec4(note.color, alpha), kNarrow, .04f, 1, 0};
    const float w = Ui::width(note.text, l) + 40;
    ui.shade({{cx - w, up - 12}, {w, 24}}, with(kInk, 0), with(kInk, .84f * alpha), {1, 0}), ui.shade({{cx, up - 12}, {w, 24}}, with(kInk, .84f * alpha), with(kInk, 0), {1, 0});
    ui.text({cx, up}, note.text, l);
  }
  if (def.deck.exists()) cards(ui, world, f, look, mode, spots);
  else if (mode.held >= 0) choices(ui, {cx, over - 32}, world, f, look, mode.held, 1);
  else if (turned_ > 0 && def.choices(Attack) > 1 && !def.eyes.exists()) choices(ui, {cx, over - 32}, world, f, look, Attack, saturate(turned_ * 4));
  items(ui, content, world, f, {std::min(cx - total / 2, hb.pos.x) - 24, base});
  float x = cx - total / 2;
  const float clear = hb.pos.y - 12;
  for (const auto& [slot, usual] : kOrder) {
    if (!shows(def, slot)) continue;
    const char* key = lies_.key(slot) != slot ? keyOf(def, lies_.key(slot)) : def.eyes.exists() && slot != kGrowing ? keyOf(def, slot) : f.playing() && controllerPrompts() && (slot == Skill || slot == Skill3) ? keyOf(def, Skill + Skill3 - slot) : usual;      // two buttons change places during a song
    if (slot == kGrowing && commands(def)) {
      // The piece that is ready first, and how long it still has to wait.
      const Box b{{x, base - kBox}, glm::vec2(kBox)};
      spots.push_back({b, kSpecial, 0, key, clear});
      const Thing* next = nullptr;
      const auto wait = [&](const Thing& t) { return std::max({0.f, t.ride, t.rest, world.kind(t).arm - t.age}); };
      int ready = 0;
      for (const Thing& t : world.things()) {
        const ThingDef::Orders& o = world.kind(t).orders;
        if (t.owner != f.id || t.def != f.def || !o.exists() || (o.most > 0 && t.orders >= o.most)) continue;
        const int rank = next ? world.kind(*next).orders.rank : -1;
        if (wait(t) <= 0) ++ready;
        if (!next || (wait(t) <= 0 && (wait(*next) > 0 || o.rank > rank)) || (wait(*next) > 0 && wait(t) < wait(*next))) next = &t;
      }
      int slotOf = Skill, pickOf = 0;           // it wears the picture of the ability that set it down
      if (next) for (int s = 0; s < kInputSlots; ++s) for (int n = 0; n < def.choices(s); ++n) for (const Effect& x : def.ability(s, n).effects) if (x.kind == EffectKind::Place && x.index == next->kind) slotOf = s, pickOf = n;
      const float left = next ? wait(*next) : 0.f, tone = !next || f.act == Act::Dead ? .28f : left > 0 ? .42f : 1.f;
      if (ready > 0) ui.soft(b, with(kBrass, .30f), 12, 3);
      ui.rect(b.grown(2), with(kInk, .92f), 4);
      ui.picture(look.iconOf(slotOf, pickOf), b, {tone, tone, tone, 1}, 3);
      if (left > 0) ui.wedge(b, {0, 0, 0, .60f}, left / std::max(.01f, world.kind(*next).orders.cooldown), 3);
      ui.frame(b, ready > 0 ? kGlow : with(kBone, .14f), ready > 0 ? 2.f : 1.f, 3);
      if (left > 0) ui.text(b.mid(), whole(left), {kBox * .46f, kBone, kNarrow, 0, 1});
      if (ready > 1) ui.text({b.right() - 5, b.bottom() - 11}, "x" + std::to_string(ready), {16, kBone, kNarrow, 0, 2});
      ui.key({b.mid().x - Ui::keyWidth(key, 22) / 2, base + 19}, key, 22, ready > 0 ? 1.f : .55f);
      ui.text({b.mid().x, b.pos.y - 11}, "Order", {15, kBone, kNarrow, .02f, 1});
      x += kBox + kGap;
      continue;
    }
    if (slot == kGrowing && def.swarm.exists()) {
      const Box b{{x, base - kBox}, glm::vec2(kBox)};
      spots.push_back({b, kSpecial, 0, key, clear});
      const int others = world.bodies(f) - (f.bay == Bay::Out ? 1 : 0);
      const float tone = others < 1 || f.act == Act::Dead || f.slip > 0 ? .32f : 1.f;
      ui.rect(b.grown(2), with(kInk, .92f), 4);
      ui.picture(look.change >= 0 ? look.change : look.icon[Attack], b, {tone, tone, tone, 1}, 3);
      ui.frame(b, with(kBone, tone < 1 ? .14f : .42f), 1, 3);
      if (others > 0) ui.text({b.right() - 5, b.bottom() - 11}, "x" + std::to_string(others), {17, kBone, kNarrow, 0, 2});
      ui.key({b.mid().x - Ui::keyWidth(key, 22) / 2, base + 19}, key, 22, tone < 1 ? .55f : 1.f);
      ui.text({b.mid().x, b.pos.y - 11}, "Switch", {15, kBone, kNarrow, .02f, 1});
      x += kBox + kGap;
      continue;
    }
    if (slot == kGrowing) {
      const Box b{{x, base - kBox}, glm::vec2(kBox)};
      spots.push_back({b, kSpecial, 0, key, clear});
      const bool cooling = f.growing > 0 && !world.piles(f), flying = !cooling && std::any_of(world.projectiles().begin(), world.projectiles().end(), [&](const Projectile& p) { return p.owner == f.id && p.slot == Attack && p.travelled > .9f; });   // now is the time
      const float tone = cooling ? .42f : 1.f;
      if (flying) ui.soft(b, with(kBrass, .35f), 12, 3);
      ui.rect(b.grown(2), with(kInk, .92f), 4);
      ui.picture(look.iconOf(Dash, def.choices(Dash) - 1), b, {tone, tone, tone, 1}, 3);
      if (cooling) ui.wedge(b, {0, 0, 0, .60f}, f.growing / std::max(.01f, def.grow.cooldown), 3);
      ui.frame(b, flying ? kGlow : with(kBone, cooling ? .14f : .42f), flying ? 2.f : 1.f, 3);
      if (cooling) ui.text(b.mid(), whole(f.growing), {kBox * .46f, kBone, kNarrow, 0, 1});
      ui.key({b.mid().x - Ui::keyWidth(key, 22) / 2, base + 19}, key, 22, cooling ? .55f : 1.f);
      ui.text({b.mid().x, b.pos.y - 11}, "Grow card", {15, kBone, kNarrow, .02f, 1});
      x += kBox + kGap;
      continue;
    }
    if (slot == Ult) x += 6;
    const bool other = slot == Attack && f.swapped, armed = slot == def.swap.slot && f.swapped;      // the attack box shows the weapon in hand
    const int i = other ? int(AltAttack) : slot, pick = world.choice(f, i);
    const AbilityDef& a = def.ability(i, pick);
    const bool calls = (i == Skill && f.split > 0) || (i == Ult && world.window().open && world.window().owner == f.id);      // it cools down, and still the key does something now
    const float left = calls ? 0.f : world.wait(f, i), size = slot == Ult ? kUlt : kBox;
    const float vain = i < SlotCount ? refused_[i] : 0.f, shake = saturate(vain * 2 - 1);
    const Box b{{x + std::sin(shake * 19) * 5 * shake, base - size}, glm::vec2(size)};
    if (const int lane = f.playing() && f.act != Act::Dead ? (slot == Skill ? 0 : slot == Skill2 ? 1 : slot == Skill3 ? 2 : -1) : -1; lane >= 0) {      // during a song these three only play notes, in the colours of its lanes
      const glm::vec4 c = SongView::ink(lane);
      const float down = f.sustained[lane] > 0 ? 1.f : 0.f;
      spots.push_back({b, i, pick, key, clear});
      ui.soft(b, with(c, .20f + .45f * down), 12, 3);
      ui.rect(b.grown(2), with(kInk, .92f), 4);
      ui.picture(look.iconOf(i, pick), b, {.20f, .20f, .20f, 1}, 3);
      ui.shade(b, with(c, .10f), with(c, .42f + .3f * down), {0, 1}, 3);
      ui.frame(b, with(c, .85f), 2, 3);
      ui.key({b.mid().x - Ui::keyWidth(key, 34) / 2, b.mid().y}, key, 34);
      x += size + kGap;
      continue;
    }
    if (world.owns(f, i, pick)) spots.push_back({{{x, base - size}, glm::vec2(size)}, i, pick, key, clear});
    const bool locked = a.needsRage && !f.enraged && !armed, empty = !world.owns(f, i, pick), sooner = left > 0 && !empty && world.sooner(f, i), lacking = !empty && (!world.affords(f, i, pick) || (a.wields && world.away(f)));
    const bool barred = !armed && !empty && !locked && f.act != Act::Dead && world.barred(f, i, pick), untimely = !calls && !world.timely(f, i, pick) || (f.split > 0 && i != Attack && i != Skill);
    const int have = a.found > 0 && i < kInputSlots && pick < kCarried ? f.bag[i][pick] : 0, rarity = i == Attack ? have : 0;
    const bool missed = world.missed(f, i, pick) > 0, cooling = left > 0 && !armed && !empty, casting = (f.castSlot == i && f.act != Act::Dead) || armed || mode.held == i || (f.songSlot == i && f.act != Act::Dead), next = slot < kInputSlots && mode.queued[slot] && !casting;
    const bool on = f.vivid && std::any_of(a.effects.begin(), a.effects.end(), [&](const Effect& e) { return e.kind == EffectKind::Trigger && def.things[size_t(e.index)].glare.exists(); });      // a switch
    const bool special = (a.needsRage && !locked && !cooling) || sooner || on || calls;
    const int icon = lies_.instead(i) != i ? look.iconOf(lies_.instead(i), world.choice(f, lies_.instead(i))) : look.iconOf(i, pick);
    const char* says = cooling ? lies_.word(i) : nullptr;
    if (casting || special) ui.soft(b, with(kBrass, .35f), 12, 3);
    ui.rect(b.grown(2), with(kInk, .92f), 4);
    const bool hunts = i == Ult && f.frenzy > 0;
    const float tone = f.act == Act::Dead || f.bay == Bay::Gone ? .30f : hunts ? 1.f : locked || empty || lacking || barred || untimely ? .32f : cooling && (slot != Attack || missed || f.seized) ? .42f : 1.f;
    ui.picture(icon, b, icon >= 64 ? glm::vec4(tone, tone, tone, 1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f) * tone, 1), 3);
    if (hunts) ui.soft(b, with(kBad, .40f + .15f * std::sin(time_ * 9)), 14, 3);
    if (cooling && !hunts) ui.wedge(b, {0, 0, 0, .60f}, left / std::max({.01f, world.cooldown(f, i, pick), world.rest(f, i, pick), missed ? a.missed : 0.f, i == Attack && f.seized ? a.heat.seize : 0.f}), 3);
    ui.frame(b, casting ? kGlow : special ? kGlow : slot == Ult && !locked && !cooling && !empty && !untimely ? kBrass : rarity > 0 ? glm::vec4(rarityColor(rarity), 1) : cooling || locked || empty || lacking || untimely ? with(kBone, .14f) : with(kBone, .42f), casting || slot == Ult ? 2.f : 1.f, 3);
    if (f.def == f.self && f.owner < 0) {            // the items that are bound to it, small in the corner
      float at = b.right() - 13;
      for (int n = 0; n < kItems; ++n) if (const ItemDef* d = world.item(f, n); d && d->imbue && int(f.imbued[n]) == i) drawItem(ui, content, f.items[n] - 1, {{at, b.pos.y - 5}, {19, 19}}, f.act == Act::Dead ? .3f : 1.f), at -= 23;
    }
    if (next) ui.soft(b, with(kBrass, .28f), 10, 3), ui.frame(b.grown(3), with(kGlow, .55f + .45f * std::sin(time_ * 16)), 2, 4);        // its turn comes in a moment
    if (vain > 0) {
      ui.rect(b, with(kBad, .38f * shake), 3), ui.frame(b, with(kBad, saturate(vain * 2)), 2, 3);
      if (!why_[i].empty()) {                      // where its name stands otherwise
        const Letters l{17, with(kBad, saturate(vain * 3)), kNarrow, .04f, 1};
        ui.text({b.mid().x, b.pos.y - (named && several(slot) ? 14.f : 11.f)}, why_[i], {l.size * std::min(1.f, (size + kGap - 4) / Ui::width(why_[i], l)), l.color, kNarrow, .04f, 1});
      }
    }
    if (ready_[i] > 0 && !locked) ui.rect(b, with(kGlow, .45f * ready_[i]), 3), ui.soft(b, with(kGlow, .30f * ready_[i]), 14, 3);
    if (hunts) ui.text(b.mid(), amountText(f.frenzy), {size * .42f, kGlow, kNarrow, 0, 1});      // how long it lasts
    if (says) ui.text(b.mid(), says, {std::min(size * .46f, size * .46f * (size - 6) / Ui::width(says, {size * .46f, kBone, kNarrow, 0, 1})), kGlow, kNarrow, 0, 1});
    else if (cooling && !hunts && left > .05f && (std::max(a.cooldown, a.rest) >= 1.5f || left > 1.5f || missed || (i == Attack && f.seized))) {
      char text[16];
      const float pace = i == Ult ? world.charging(f) : 1.f;
      if (i == Ult && def.beam.charge > 0) std::snprintf(text, sizeof text, "%d%%", int(100 * (1 - saturate(left / std::max(.01f, world.cooldown(f, i, pick))))));      // light charges it, so seconds would mean nothing
      else if (left >= 1) std::snprintf(text, sizeof text, "%d", int(std::ceil(left)));
      else std::snprintf(text, sizeof text, "%.1f", double(left));
      ui.text(b.mid(), text, {size * (i == Ult && def.beam.charge > 0 ? .36f : .46f), pace > 1 ? kGlow : kBone, kNarrow, 0, 1});
      if (pace > 1) ui.soft(b, with(kGlow, .16f + .07f * std::sin(time_ * 5)), 12, 3);       // somebody is lit
    }
    if (i != Attack && i < kInputSlots && world.scripted(f) == i && f.act != Act::Dead) {      // it works, and that is the trouble
      const float blink = .5f + .5f * std::sin(time_ * 8);
      ui.soft(b, with(kBad, .30f + .20f * blink), 14, 3), ui.shade(b, {.55f, .10f, .05f, .20f}, {.55f, .10f, .05f, .50f}, {0, 1}, 3), ui.frame(b, with(kBad, .75f + .25f * blink), 3, 3);
      ui.rect({{b.pos.x, b.pos.y}, {size, 21}}, with(kInk, .88f), 2), ui.text({b.mid().x, b.pos.y + 11}, "DON'T  " + whole(world.scriptLeft(f)), {17, kBad, kNarrow, .04f, 1});
    }
    if (barred) ui.rect({{b.pos.x, b.bottom() - 20}, {size, 20}}, with(kInk, .82f)), ui.text({b.mid().x, b.bottom() - 10}, "HEXED", {15, {.74f, .64f, .90f, 1}, kNarrow, .06f, 1});
    if (untimely && !cooling && i == Ult && world.untold(f) > .05f) ui.text(b.mid(), amountText(world.untold(f)), {size * .40f, with(kBone, .8f), kNarrow, 0, 1});      // the round is still too young
    if (on) ui.rect({{b.pos.x, b.bottom() - 20}, {size, 20}}, with(kInk, .78f)), ui.text({b.mid().x, b.bottom() - 10}, "ON", {17, kGlow, kNarrow, .1f, 1});
    if (armed) ui.text(b.mid(), std::to_string(f.shots), {size * .46f, kBone, kNarrow, 0, 1});
    // Shots, shells and charges as marks along the foot of the box
    const float inside = size - 8, my = b.bottom() - 8;
    const auto marks = [&](int n, auto&& full, auto&& part) {
      const float w = inside / float(std::max(1, n));
      for (int m = 0; m < n; ++m) {
        const Box one{{b.pos.x + 4 + w * float(m) + 1, my}, {w - 2, 4}};
        ui.rect(one, full(m) ? kGlow : glm::vec4(.17f, .17f, .19f, .95f));
        if (const float p = part(m); !full(m) && p > .02f) ui.rect({one.pos, {one.size.x * std::min(1.f, p), 4}}, with(kBrass, .8f));
      }
    };
    if (other) marks(def.abilities[def.swap.slot].effects.front().shots, [&](int m) { return m < f.shots; }, [](int) { return 0.f; });       // every shot that is left
    if (const int shells = i == Attack ? world.ammo(f, pick) : 0; shells > 0) {      // the shells in the gun, or how far the reload is. The numbers are next to the boxes, see ammo()
      const float loaded = f.reload > 0 ? 1 - saturate(f.reload / std::max(.01f, f.reloadFor)) : 0.f;
      if (shells > 8) {                             // too many to count
        ui.rect({{b.pos.x + 5, my}, {inside - 2, 4}}, {.17f, .17f, .19f, .95f});
        ui.rect({{b.pos.x + 5, my}, {(inside - 2) * (f.reload > 0 ? loaded : float(f.shells) / float(shells)), 4}}, f.reload > 0 ? with(kBrass, .8f) : kGlow);
      } else marks(shells, [&](int m) { return m < f.shells; }, [&](int m) { return loaded * float(shells) - float(m); });
    }
    if (i == Attack && a.heat.exists()) {
      ui.rect({{b.pos.x + 5, my}, {inside - 2, 4}}, {.17f, .17f, .19f, .95f});
      if (f.heat > 0) ui.rect({{b.pos.x + 5, my}, {(inside - 2) * f.heat, 4}}, heatColor(f, time_));
    }
    if (a.charges > 1) {                             // how many are saved up, and how far the next one is
      const int there = int(f.stock[i] + .001f);
      const float next = 1 - saturate(f.cooldown[i] / std::max(.01f, world.cooldown(f, i, pick)));
      marks(world.charges(f, i), [&](int m) { return m < there; }, [&](int m) { return m == there ? next : 0.f; });
    }
    if (f.charging > 0 && f.chargeSlot == i) {       // how much strength is gathered
      const float full = saturate(f.charging / a.charge.full);
      ui.rect({{b.pos.x + 5, my}, {inside - 2, 4}}, {.17f, .17f, .19f, .95f});
      ui.rect({{b.pos.x + 5, my}, {(inside - 2) * full, 4}}, full >= 1 ? kGlow : with(kBrass, .9f));
    }
    if (empty) ui.text(b.mid(), def.deck.exists() ? "No card" : "Empty", {17, kDim, kNarrow, .04f, 1});
    else if (sooner) ui.text({b.mid().x, b.bottom() - 10}, "Sacrifice", {16, kGlow, kNarrow, .03f, 1});
    else if (have > 0 && i != Attack && !def.deck.exists()) ui.text({b.right() - 5, b.bottom() - 12}, "x" + std::to_string(have), {20, cooling ? kDim : kBone, kNarrow, 0, 2});
    if (locked && !cooling) ui.text(b.mid(), "RAGE", {19, {.95f, .60f, .40f, 1}, kNarrow, .10f, 1});
    ui.key({b.mid().x - Ui::keyWidth(key, 22) / 2, base + 19}, key, 22, cooling && slot != Attack ? .55f : 1.f);
    if (slot < kInputSlots && several(slot) && !empty && !(vain > 0 && !why_[i].empty()) && (slot != Attack || (def.finds.exists() && !other))) {        // which one it is, for cards at a glance and for choices as a reminder
      Letters l{15, lacking ? kDim : rarity > 0 ? glm::vec4(rarityColor(rarity), 1) : kBone, kNarrow, .02f, 1};
      const float room = size + kGap - 14;
      if (const size_t middle = parted(a.name, room); middle != std::string::npos) {
        const std::string first = a.name.substr(0, middle), second = a.name.substr(middle + 1);
        l.size *= std::min(1.f, room / std::max({1.f, Ui::width(first, l), Ui::width(second, l)}));
        ui.text({b.mid().x, b.pos.y - 25}, first, l), ui.text({b.mid().x, b.pos.y - 11}, second, l);
      } else {
        l.size *= std::min(1.f, room / std::max(1.f, Ui::width(a.name, l)));
        ui.text({b.mid().x, b.pos.y - 11}, a.name, l);
      }
    }
    x += size + kGap;
  }
  if (def.deck.exists()) ammo(ui, world, f, {hb.right() + 24, hb.bottom()}, 84);       // the hand lies where it would be otherwise
  else ammo(ui, world, f, {x + 14, base}, 122);
  if (def.eyes.exists() && def.choices(Attack) > 1) guns(ui, world, f, look, {ui.room.x - 24, base});
  if (const HopDef& h = def.abilities[Dash].hop; f.castSlot == Dash && f.hops > 0) {
    char line[48];
    std::snprintf(line, sizeof line, "HOP %d   +%d%% SPEED", f.hops, int(std::lround(h.gain * float(f.hops) * 100)));
    ui.text({cx, over - 44}, line, {24 + float(f.hops), kGood, kNarrow, .10f, 1});
  }
}

// All weapons of somebody who takes them in hand with the numbers, and what is left in each.
void Hud::guns(Ui& ui, const World& world, const Fighter& f, const CharacterLook& look, glm::vec2 corner) const {
  const CharacterDef& def = world.def(f.def);
  const int n = def.choices(Attack), now = f.pick[Attack];
  constexpr float kRow = 46, kWide = 178;
  for (int i = 0; i < n; ++i) {
    const bool on = i == now;
    const float out = on ? 16.f : 0.f, tone = f.act == Act::Dead ? .3f : on ? 1.f : .6f;
    const Box b{{corner.x - kWide - out, corner.y - kRow * float(n - i) + 4}, {kWide + out, kRow - 5}};
    ui.shade(b, with(kInk, on ? .80f : .62f), with(kInk, on ? .92f : .80f), {1, 0}, 3);           // walls and sky may be bright
    if (on) ui.rect({{b.right() - 2, b.pos.y}, {2, b.size.y}}, kGlow);
    const Box art{{b.right() - 48, b.pos.y + 2}, glm::vec2(b.size.y - 4)};
    ui.picture(look.iconOf(Attack, i), art, {tone, tone, tone, 1}, 3);
    const int most = world.ammo(f, i), left = on ? f.shells : f.magazine[i & 7];
    ui.text({art.pos.x - 10, b.mid().y}, on && f.reload > 0 ? "..." : std::to_string(left), {on ? 25.f : 20.f, left * 4 <= most ? kBad : with(kBone, tone), kNarrow, 0, 2});
    if (!controllerPrompts()) ui.key({b.pos.x + out + 8 - (on ? 6.f : 0.f), b.mid().y}, std::to_string(i + 1), 20, on ? 1.f : .6f);
  }
  if (controllerPrompts()) ui.knob({corner.x - kWide - 12, corner.y - kRow * float(n) * .5f}, Knob::Sideways, 26);
}
void Hud::ammo(Ui& ui, const World& world, const Fighter& f, glm::vec2 corner, float wide) const {
  const CharacterDef& def = world.def(f.def);
  const int pick = f.pick[Attack], own = f.swapped ? -1 : def.rockets();      // whose attack needs none, but something else does
  const int most = f.swapped ? def.abilities[def.swap.slot].effects.front().shots : own >= 0 ? world.charges(f, own) : world.ammo(f, pick), left = std::min(most, f.swapped ? f.shots : own >= 0 ? int(f.stock[own] + .001f) : f.shells);
  if (most <= 0) return;                         // a sword
  const bool loading = !f.swapped && f.reload > 0, dead = f.act == Act::Dead, low = !dead && left * 4 <= most;
  const float beat = .5f + .5f * std::sin(time_ * 9), x = corner.x;
  const std::string now = std::to_string(left), all = std::to_string(most);
  const Letters large{50, dead ? kFaint : glm::mix(low ? glm::mix(kBad, kBone, left ? 0.f : .35f * beat) : loading ? kDim : kBone, kGlow, loaded_), kNarrow, 0};
  const Letters small{24, !f.swapped && most > (own >= 0 ? def.abilities[own].charges : def.ability(Attack, pick).shells) ? kGood : kDim, kNarrow, 0};      // green once items have added to it
  ui.shade({{x - 10, corner.y - 72}, {wide + 30, 76}}, with(kInk, .62f), with(kInk, 0), {1, 0}, 4);          // the ground may be bright
  ui.text({x, corner.y - 58}, Ui::fit(loading ? "Reloading" : (f.swapped ? def.abilities[AltAttack] : own >= 0 ? def.abilities[own] : def.ability(Attack, pick)).name, wide + 20, {16, kBone, kNarrow, .04f}), {16, loading ? kGlow : kDim, kNarrow, .04f});
  ui.text({x, corner.y - 26}, now, large);
  const float after = x + Ui::width(now, large) + 7;
  ui.text({after, corner.y - 20}, "/", {24, kFaint, kNarrow, 0});
  ui.text({after + 13, corner.y - 20}, all, small);
  if (controllerPrompts() && !f.swapped && own < 0 && !dead && !loading && left < most && world.loadsByHand(f)) ui.knob({after + 24 + Ui::width(all, small), corner.y - 21}, Knob::X, 22, .85f);
  if (def.flat && !dead) hints(ui, {x + 96, corner.y - 92}, {{"V", "Turn"}});
  const Box bar{{x, corner.y - 3}, {wide, 4}};
  ui.rect(bar.grown(1), with(kInk, .8f), 1);
  const float next = own >= 0 && left < most ? 1 - saturate(f.cooldown[own] / std::max(.01f, world.cooldown(f, own, 0))) : 0.f;      // on its way
  if (next > 0) ui.rect({bar.pos, {wide * (float(left) + next) / float(most), 4}}, with(kBrass, .8f), 1);
  const float full = loading ? 1 - saturate(f.reload / std::max(.01f, f.reloadFor)) : float(left) / float(most);
  if (full > 0) ui.rect({bar.pos, {wide * full, 4}}, loading ? kBrass : low ? kBad : glm::mix(kBone, kGlow, .5f), 1);
}

// What the fighter carries, those with a key first to be seen: how long they have to wait, and what those with a rule of their own have counted.
void Hud::items(Ui& ui, const Content& content, const World& world, const Fighter& f, glm::vec2 corner) const {
  constexpr float kSize = 47, kStep = 54;
  const bool bare = std::all_of(std::begin(f.items), std::end(f.items), [](uint8_t i) { return i == 0; });
  if (world.camps() && world.market() == Market::Rounds) {      // what can be won during the fight should be seen there
    const float y = corner.y - (bare ? 12.f : 2 * kStep + 12);
    std::string have = std::to_string(f.gold);
    if (have.size() > 3) have.insert(have.size() - 3, ",");
    const Letters l{24 + 5 * purse_, glm::mix(kBrass, kGlow, purse_), kNarrow, .02f, 2};
    const float wide = 46 + Ui::width(have, l) + 20;
    ui.rect({{corner.x - wide + 8, y - 16}, {wide, 32}}, with(kInk, .74f), 3);          // the ground may be bright
    ui.text({corner.x, y}, "GOLD", {15, with(kBone, .82f), kNarrow, .12f, 2});
    ui.text({corner.x - 46, y}, have, l);
  }
  if (bare) return;
  // The quests that count right now
  float y = corner.y - 2 * kStep - (world.camps() && world.market() == Market::Rounds ? 44.f : 12.f);
  if (world.phase() == Phase::Fighting && world.market() != Market::Open) for (const int i : world.shop().fused) {
    const ItemDef& d = world.shop().items[size_t(i)];
    if (!world.parts(f, i) || !world.suits(f, i) || world.placeOf(f, i) >= 0) continue;
    const float did = world.quest(f, i);
    const bool done = did >= d.fuse.amount;
    const std::string much = done ? "done" : whole(std::floor(did)) + " / " + whole(d.fuse.amount);
    const Letters name{15, with(kBone, .85f), kNarrow, .03f, 2}, count{16, done ? kGood : kGlow, kNarrow, .02f, 2};
    const float right = Ui::width(much, count) + 10, wide = right + Ui::width(d.name, name) + 12;
    ui.rect({{corner.x - wide + 8, y - 13}, {wide, 29}}, with(kInk, .74f), 3);
    ui.text({corner.x, y}, much, count), ui.text({corner.x - right, y}, d.name, name);
    ui.rect({{corner.x - wide + 14, y + 11}, {wide - 14, 2}}, with(kBone, .18f)), ui.rect({{corner.x - wide + 14, y + 11}, {(wide - 14) * did / d.fuse.amount, 2}}, done ? kGood : glm::vec4(rarityColor(kFused), 1));
    y -= 33;
  }
  int key = 0;
  for (int i = 0; i < kItems; ++i) {
    const Box b{{corner.x - kStep * float(3 - i % 3) + kStep - kSize, corner.y - kSize - (i < 3 ? kStep : 0.f)}, {kSize, kSize}};
    const ItemDef* d = world.item(f, i);
    if (!d) { ui.rect(b, with(kInk, .45f), 4), ui.frame(b, with(kBone, .08f), 1, 4); continue; }
    const float left = f.itemWait[i], tally = f.itemTally[i];
    const bool cooling = left > 0 && d->trick.kind != Trick::Moths && d->trick.kind != Trick::Arsenal && d->trick.kind != Trick::Expose, on = f.itemTime[i] > 0 && (d->trick.kind == Trick::Lantern || d->trick.kind == Trick::Arsenal || d->trick.kind == Trick::Thread || d->trick.kind == Trick::Egg || d->trick.kind >= Trick::Storm);
    const bool rooted = d->trick.kind == Trick::Root && tally >= d->trick.time;
    drawItem(ui, content, f.items[i] - 1, b, f.act == Act::Dead || world.stuck(f, i) ? .3f : cooling ? .45f : 1.f, on || rooted);
    if (cooling) {
      ui.wedge(b, {0, 0, 0, .60f}, left / std::max(.01f, f.itemFor[i]), 4);
      if (!on && d->power.when != When::Fatal && (left > .95f || d->power.cooldown > 2)) ui.text(b.mid(), whole(left), {23, kBone, kNarrow, 0, 1});
    }
    if (itemReady_[i] > 0) ui.rect(b, with(kGlow, .40f * itemReady_[i]), 4);
    if (itemSprung_[i] > 0) ui.soft(b, with(kGlow, .7f * itemSprung_[i]), 16, 4), ui.frame(b.grown(2 + 6 * (1 - itemSprung_[i])), with(kGlow, itemSprung_[i]), 2, 6);
    std::string count;
    switch (d->trick.kind) {
      case Trick::Count: count = std::to_string(int(tally) % int(d->trick.most)) + "/" + whole(d->trick.most); break;
      case Trick::Ledger: case Trick::Reaper: count = "x" + std::to_string(int(tally)); break;
      case Trick::Kettle: if (!cooling) count = std::to_string(int(tally)); break;
      case Trick::Moths: count = std::to_string(int(tally)); break;
      case Trick::Coat: count = tally > 0 ? "Silk" : "Lead"; break;
      case Trick::Egg: count = on ? whole(f.itemTime[i]) + " s" : std::to_string(world.laid(f, i)); break;
      case Trick::Lantern: case Trick::Thread: case Trick::Arsenal: case Trick::Walk: case Trick::Debt: if (on) count = whole(f.itemTime[i]) + " s"; break;
      case Trick::Ruin: count = "+" + std::to_string(int(std::lround(100 * d->trick.stats.damage[0] * saturate(1 - share(world, f))))) + "%"; break;
      case Trick::Streak: if (tally > 0) count = "+" + std::to_string(int(std::lround(100 * d->trick.stats.damage[0] * std::min(tally, d->trick.most)))) + "%"; break;
      case Trick::Bell: if (on) count = std::to_string(int(std::lround(tally * d->trick.amount))); break;      // what the bell will do
      case Trick::Ghost: if (on) count = std::to_string(int(tally)) + "/" + whole(d->trick.amount); break;
      case Trick::Dice: if (tally >= 10) count = std::to_string(int(tally) / 10); break;
      case Trick::Scars: count = std::to_string(int(std::lround(100 * std::min(d->trick.most, saturate(1 - share(world, f)))))) + "%"; break;
      default: break;
    }
    if (!count.empty()) {
      const Letters l{15, kGlow, kNarrow, .0f, 2};
      const float w = Ui::width(count, l) + 7;
      ui.rect({{b.right() - w, b.pos.y}, {w, 17}}, with(kInk, .82f), 3), ui.text({b.right() - 3.5f, b.pos.y + 8.5f}, count, l);
    }
    if (d->power.when == When::Key && key < kItemKeys) ui.key({b.pos.x - 4, b.bottom() - 7}, kItemKeyNames[key++], 19, cooling ? .55f : 1.f);
    if (d->imbue && f.imbued[i]) ui.key({b.pos.x - 4, b.bottom() - 7}, keyOf(world.def(f.self), f.imbued[i]), 19, cooling ? .55f : 1.f);
  }
}

// What has to be given up for a card, in words.
std::string Hud::price(const World& world, const std::vector<std::string>& asked) const {
  std::string text;
  for (size_t i = 0; i < asked.size(); ++i) {
    const std::string& a = asked[i];
    std::string what = a == "any" ? (i ? "another monster" : "any monster") : a == "trap" ? "one of your traps" : a == "card" ? "a card from your hand" : "";
    for (int d = 0; what.empty() && d < world.defCount(); ++d) if (world.def(d).id == a) what = world.def(d).name;
    if (what.empty()) what = "a " + a, what[2] = char(std::toupper(static_cast<unsigned char>(what[2])));       // a kind of monster
    text += (i == 0 ? "" : i + 1 == asked.size() ? " and " : ", ") + what;
  }
  return text;
}
void Hud::card(Ui& ui, glm::vec2 pos, float width, int picture, float tone, glm::vec4 edge, float border) const {
  const Box b{pos, {width, width * kCardTall}};
  if (edge.a > 0) ui.rect(b.grown(border), edge, width * .10f);
  if (picture < 64) ui.rect(b, {.10f, .10f, .13f, 1}, width * .08f);
  else ui.picture(picture, b, {tone, tone, tone, 1}, width * .06f);
}

// A sheet about the ability that the pointer rests on.
void Hud::hovered(Ui& ui, const Content& content, const Roster& roster, const World& world, const Fighter& f, const std::vector<Spot>& spots, glm::vec2 pointer) const {
  const auto it = std::find_if(spots.begin(), spots.end(), [&](const Spot& s) { return s.box.grown(3).has(pointer / ui.k); });
  const int what = it == spots.end() ? -1 : (it->slot + 1) * 64 + it->pick;
  if (what != over_.what) over_ = {what, time_};
  const float in = smooth((time_ - over_.since - .14f) / .10f);
  if (what < 0 || in <= 0) return;
  const std::vector<LastingDef> kinds = lastingOf(content.defs, content.shop);
  AbilityInfo info = it->slot == kSpecial ? describeSpecial(content.defs, kinds, f.def, &world, &f) : describe(content.defs, kinds, f.def, it->slot, it->pick, &world, &f);
  if (it->slot == kSpecial) info.about = roster.of(f.self).special;
  else if (const AbilityDef& a = world.def(f.def).ability(it->slot, it->pick); !a.needs.empty() && a.needed.front() > OfThing) info.notes.insert(info.notes.begin(), "Asks for a sacrifice: " + price(world, a.needs));
  ui.alpha = in;
  drawAbility(ui, info, it->key, {it->box.mid().x, it->over});
  ui.alpha = 1;
}

float Hud::handLeft(const Ui& ui, int cards) { return ui.room.x - 20 - 64 - 16 - 69 * float(cards) + 5 - 8; }
// The hand at the lower right with the deck beside it, new cards to choose from, and what the chosen card does while its key is held.
void Hud::cards(Ui& ui, const World& world, const Fighter& f, const CharacterLook& look, const HudMode& mode, std::vector<Spot>& spots) const {
  const CharacterDef& def = world.def(f.def);
  const DeckDef& deck = def.deck;
  constexpr const char* kKeys[] = {"", "1", "", "2", "3", "R"};
  const glm::vec4 idle(.55f, .56f, .58f, 1), groove(.17f, .17f, .19f, .95f);
  const auto ability = [&](int code) -> const AbilityDef& { return def.ability(code / kCarried, code % kCarried); };
  const auto kind = [&](int code) { const int slot = code / kCarried; return slot == Skill ? glm::vec4(.62f, .45f, .22f, 1) : slot == Skill2 ? glm::vec4(.36f, .47f, .56f, 1) : slot == Skill3 ? glm::vec4(.66f, .33f, .18f, 1) : kGlow; };
  const float before = ui.alpha, w = 64, h = w * kCardTall, gap = 5, top = ui.room.y - 34 - h, pileX = ui.room.x - 20 - w, left = pileX - 16 - (w + gap) * float(deck.hand) + gap;
  const float gone = f.act == Act::Dead ? .5f : 1.f;
  const Box table{{left - 8, top - 9}, {ui.room.x - 12 - left + 8, h + 38}};
  ui.rect(table, with(kInk, .66f), 3);
  ui.rule({table.mid().x, table.pos.y}, table.size.x * .85f, with(kBrass, .7f));
  // The deck: as thick as what is left of it.
  for (int n = std::min(3, int(f.pile.size() + 5) / 6); n-- > 0;) card(ui, {pileX + float(n) * 2, top - float(n) * 2}, w, look.back, .55f + .45f * float(n == 0), {0, 0, 0, 0}, 0);
  if (f.pile.empty()) ui.rect({{pileX, top}, {w, h}}, {.10f, .11f, .13f, .8f}, 5);
  const std::string count = std::to_string(f.pile.size());
  const Letters large{22, kBone, kNarrow, 0, 1};
  const Box room{{pileX + w / 2 - Ui::width(count, large) / 2 - 8, top + h / 2 - 14}, {Ui::width(count, large) + 16, 28}};
  ui.rect(room, with(kInk, .84f), 3);
  ui.text(room.mid(), count, large);
  const bool full = int(f.hand.size()) >= deck.hand;
  ui.rect({{pileX, top + h + 4}, {w, 4}}, groove);
  if (!full) ui.rect({{pileX, top + h + 4}, {w * saturate(1 - f.draw / std::max(.1f, deck.every)), 4}}, with(kBrass, .85f));
  ui.text({pileX + w / 2, top + h + 18}, full ? "Hand full" : "Deck", {15, kDim, kNarrow, .03f, 1});
  // The hand
  for (int n = int(held_.size()); n < deck.hand; ++n) ui.frame({{left + (w + gap) * float(n) + 3, top + 3}, {w - 6, h - 6}}, with(kBone, .12f), 1, 5);
  bool shown[kInputSlots]{};
  for (const Held& c : held_) {
    const int slot = c.code / kCarried, pick = c.code % kCarried;
    const bool chosen = world.choice(f, slot) == pick && !shown[slot];
    if (chosen) shown[slot] = true;
    const float t = 1 - std::pow(1 - saturate(c.age / .38f), 3.f), wait = world.wait(f, slot);
    const bool able = world.affords(f, slot, pick), now = chosen && able && wait <= 0;
    const glm::vec2 pos(glm::mix(pileX, c.x < 0 ? pileX : left + (w + gap) * c.x, t), top - (chosen ? 9.f : 0.f));
    const float turned = saturate(c.age / .22f), wide = std::max(.06f, std::abs(1 - 2 * turned));           // it turns over on its way
    const float tone = gone * (able ? 1.f : .42f) * (wait > 0 ? .62f : 1.f);
    if (now) ui.soft({pos, {w, h}}, with(kBrass, .35f), 10, 3);
    if (turned < 1) {
      const int face = turned < .5f ? look.back : look.cardOf(c.code);
      ui.picture(face, {{pos.x + w * (1 - wide) / 2, pos.y}, {w * wide, h}});
    } else card(ui, pos, w, look.cardOf(c.code), tone, now ? kGlow : chosen ? idle : kind(c.code) * glm::vec4(.75f, .75f, .75f, 1), 2);
    spots.push_back({{pos, {w, h}}, slot, pick, kKeys[slot], table.pos.y - 12});
    if (controllerPrompts()) ui.key({pos.x + w / 2 - Ui::keyWidth(kKeys[slot], 19) / 2, top + h + 14}, kKeys[slot], 19, now ? 1.f : .6f);
    else ui.text({pos.x + w / 2, top + h + 14}, kKeys[slot], {18, now ? kGlow : kDim, kNarrow, 0, 1});
  }
  for (const Held& c : played_) {
    const float t = c.age / kPlayed;
    ui.picture(look.cardOf(c.code), {{left + (w + gap) * std::max(0.f, c.x), top - 9 - 46 * t}, {w, h}}, {1, 1, 1, 1 - t});
  }
  // Above it: what the held key would play, or else the new cards.
  const float wide = table.size.x, x = table.pos.x, pad = 14;
  float bottom = table.pos.y - 10;
  const auto sheet = [&](float y, float tall) { ui.rect({{x, y}, {wide, tall}}, with(kInk, .90f), 3), ui.rule({x + wide / 2, y}, wide * .85f, with(kBrass, .8f)); };
  const auto about = [&](int code, bool boss) {
    const AbilityDef& a = ability(code);
    const std::vector<std::string>& asked = boss ? a.early : a.needs;
    const bool there = asked.empty() || (boss ? world.pays(f, a.sooner) : world.affords(f, code / kCarried, code % kCarried));
    const std::string cost = asked.empty() ? "" : (boss ? "Before it is charged, sacrifice " : "Sacrifice ") + price(world, asked);
    const Letters asks{17, there ? kGlow : kBad, kNarrow, .03f}, tells{15.5f, kDim};
    const float inner = wide - 2 * pad, costs = cost.empty() ? 0 : float(Ui::wrap(cost, inner, asks).size()) * asks.size * 1.3f + 3, text = a.about.empty() ? 0 : float(Ui::wrap(a.about, inner, tells).size()) * tells.size * 1.35f;
    const float tall = 2 * pad + 22 + costs + text, y = bottom - tall;
    sheet(y, tall);
    ui.text({x + pad, y + pad + 8}, a.name, {23, kBone, kNarrow, .03f});
    if (!cost.empty()) ui.paragraph({x + pad, y + pad + 34}, inner, cost, asks, 1.3f);
    if (!a.about.empty()) ui.paragraph({x + pad, y + pad + 34 + costs}, inner, a.about, tells, 1.35f);
    bottom = y - 8;
  };
  if (mode.held > Attack && mode.held < kInputSlots && mode.held != Dash && world.owns(f, mode.held)) {
    const int now = world.choice(f, mode.held);
    about(mode.held * kCarried + now, mode.held == Ult);
    if (mode.held != Ult) return;
    const int n = std::min(kCarried, def.choices(Ult));                    // the legends, one beside the other
    const float cw = std::min(92.f, (wide - 2 * pad - 20 * float(n - 1)) / float(n)), ch = cw * kCardTall, all = cw * float(n) + 20 * float(n - 1);
    const glm::vec2 at(x + (wide - all) / 2, bottom - ch - pad);
    sheet(at.y - pad, ch + 2 * pad);
    for (int i = 0; i < n; ++i) {
      const bool can = world.wait(f, Ult) <= 0 || world.pays(f, def.ability(Ult, i).sooner);
      card(ui, at + glm::vec2((cw + 20) * float(i), 0), cw, look.cardOf(Ult * kCarried + i), i == now ? 1.f : .55f, i == now ? (can ? kGlow : idle) : can ? glm::vec4(.62f, .45f, .22f, 1) : glm::vec4(0), 2);
    }
    return;
  }
  if (!f.offered() || mode.moves) return;        // the list of abilities needs that place
  const int marked = f.offer[std::min<int>(f.marked, kOffered - 1)];
  if (mode.drafting && marked != kNoCard) about(marked, false);
  const float cw = mode.drafting ? 92 : 62, ch = cw * kCardTall, all = cw * kOffered + 10 * (kOffered - 1), headed = 60, broad = std::max(all, 230.f);
  const glm::vec2 at(x + wide - pad - (broad + all) / 2, bottom - ch - pad);
  ui.alpha *= saturate((deck.decide - f.draft) / .3f);
  const Box panel{{x + wide - broad - 2 * pad, at.y - headed}, {broad + 2 * pad, ch + headed + pad}};
  const float mid = panel.mid().x;
  ui.rect(panel, with(kInk, .90f), 3);
  ui.rule({mid, panel.pos.y}, panel.size.x * .85f, with(kBrass, .8f));
  ui.text({mid, panel.pos.y + 18}, "NEW CARD FOR THE DECK", {18, kBone, kNarrow, .10f, 1});
  const bool controller = controllerPrompts();
  const std::string how = mode.drafting ? (controller ? "Choose, let go to take" : "Wheel to choose, let go to take") : "Hold to choose", press = !mode.drafting ? "G" : controller ? "Wheel" : "";
  const Letters small{16, kGlow, kNarrow, .03f};
  const float line = Ui::width(how, small) + (press.empty() ? 0 : 8 + Ui::keyWidth(press, 21));
  if (!press.empty()) ui.key({mid - line / 2, panel.pos.y + 41}, press, 21);
  ui.text({mid + line / 2 - Ui::width(how, small), panel.pos.y + 41}, how, small);
  for (int i = 0; i < kOffered; ++i) {
    if (f.offer[i] == kNoCard) continue;
    const bool now = i == f.marked;
    card(ui, at + glm::vec2((cw + 10) * float(i), 0), cw, look.cardOf(f.offer[i]), now ? 1.f : .6f, now ? kGlow : with(kind(f.offer[i]), .8f), 2);
  }
  ui.rect({{at.x, at.y + ch + 6}, {all * saturate(f.draft / std::max(.1f, deck.decide)), 3}}, with(kGlow, .8f));
  ui.alpha = before;
}

bool Hud::aside(const Ui& ui, const ViewCamera& camera, glm::vec2 screen, glm::vec2 pos, glm::vec2 from, glm::vec2& at) const {
  const glm::vec2 low(46, 150), high(ui.room.x - 46, ui.room.y - 268), middle = (low + high) * .5f;
  const bool seen = camera.project(ground(pos, .5f), screen, at);
  at /= ui.k;
  if (seen && at.x > 0 && at.y > 0 && at.x < ui.room.x && at.y < ui.room.y - 60) return false;
  const glm::vec2 way = seen ? at - middle : pos - from;
  at = middle + way * std::min((high.x - middle.x) / std::max(1e-3f, std::abs(way.x)), (high.y - middle.y) / std::max(1e-3f, std::abs(way.y)));
  return true;
}

// Marks at the edge of the screen lie beside each other: a new one moves along its edge until there is room.
glm::vec2 Hud::beside(const Ui& ui, glm::vec2 at, glm::vec2 half) const {
  const bool upright = at.x < 47 || at.x > ui.room.x - 47;
  const glm::vec2 along = upright ? glm::vec2(0, at.y > ui.room.y * .45f ? -1 : 1) : glm::vec2(at.x > ui.room.x / 2 ? -1 : 1, 0);
  for (size_t n = 0; n <= edge_.size(); ++n) {
    const auto it = std::find_if(edge_.begin(), edge_.end(), [&](const Box& b) { return at.x + half.x > b.pos.x && at.x - half.x < b.right() && at.y + half.y > b.pos.y && at.y - half.y < b.bottom(); });
    if (it == edge_.end()) break;
    const glm::vec2 gone = it->mid() + along * (it->size / 2.f + half + 3.f);
    (upright ? at.y : at.x) = upright ? gone.y : gone.x;
  }
  edge_.push_back({at - half, half * 2.f});
  return at;
}

// North is up, as on the screen. Nothing on it tells where opponents are.
void Hud::chart(Ui& ui, const Content& content, const World& world, const Fighter& me, const HudMode& mode) const {
  if (content.chart < 0) return;
  const glm::vec2 half = content.arena.half;
  const float wide = chartWide(ui);
  const Box b{{22, ui.room.y - 22 - wide * half.y / half.x}, {wide, wide * half.y / half.x}};
  const auto place = [&](glm::vec2 p) { return b.pos + glm::clamp(p / half * .5f + .5f, .012f, .988f) * b.size; };
  const auto dot = [&](glm::vec2 at, float r, glm::vec4 color) { ui.rect({at - r - 1.5f, glm::vec2(2 * r + 3)}, with(kInk, .95f * color.a), r + 1.5f), ui.rect({at - r, glm::vec2(2 * r)}, color, r); };
  const float struck = saturate(1 - knell_ / World::kKnell);
  ui.soft(b, with(kInk, .7f), 14, 4);
  ui.rect(b.grown(4), with(kInk, .92f), 4);
  ui.picture(content.chart, b, {1, 1, 1, .94f}, 2);
  ui.frame(b.grown(2), struck > 0 ? with(kGlow, .4f + .6f * struck) : with(kBrass, .6f), 1.5f, 3);
  if (world.shrinks()) {                          // what is outside goes dark, in strips, and a line shows the edge
    const World::Ring& now = world.safe();
    const glm::vec2 k = b.size / (2.f * half), at = b.mid() + now.pos * k;
    constexpr float kStrip = 2;
    for (float x = b.pos.x; x < b.right() - .1f; x += kStrip) {
      const float dx = (x + kStrip / 2 - at.x) / k.x, h = now.radius * now.radius - dx * dx, tall = h > 0 ? std::sqrt(h) * k.y : 0.f;
      const float top = std::clamp(at.y - tall, b.pos.y, b.bottom()), foot = std::clamp(at.y + tall, b.pos.y, b.bottom());
      const glm::vec4 dark(.20f, .022f, .012f, .66f);
      if (top > b.pos.y) ui.rect({{x, b.pos.y}, {kStrip, top - b.pos.y}}, dark);
      if (foot < b.bottom()) ui.rect({{x, foot}, {kStrip, b.bottom() - foot}}, dark);
    }
    const int n = std::clamp(int(2 * kPi * now.radius * k.x / 2.2f), 12, 260);
    if (now.radius > 0) for (int i = 0; i < n; ++i) if (const glm::vec2 p = b.mid() + (now.pos + dirOf(2 * kPi * float(i) / float(n)) * now.radius) * k; p.x > b.pos.x && p.y > b.pos.y && p.x < b.right() && p.y < b.bottom()) ui.rect({p - 1.3f, glm::vec2(2.6f)}, kBad, 1.3f);
  }
  if (world.camps()) for (const ArenaDef::Camp& c : world.arena().camps) dot(place(c.pos), 1.8f, with(kBrass, .85f));
  if (world.def(me.def).finds.exists() && me.act != Act::Dead) for (const Thing& t : world.things()) if (world.opens(me, t)) {
    const glm::vec2 at = place(t.pos);
    ui.rect({at - glm::vec2(4.5f, 3.5f), {9, 7}}, with(kInk, .95f), 1), ui.rect({at - glm::vec2(3, 2), {6, 4}}, kGlow, 1);
  }
  for (const Fighter* f : people(world)) {
    if (f->act == Act::Dead || f->id == me.id || f->team != me.team) continue;
    dot(place(f->pos), 4, kMate);
  }
  for (const HudMode::Body& f : mode.bodies) if (f.id >= 0) {     // its own flies, what each of them can see, and whether one has just seen somebody
    if (f.id == me.id) continue;
    const glm::vec2 at = place(f.pos);
    const float sight = world.def(me.self).swarm.sight / half.x * .5f * b.size.x;
    if (f.posted) ui.frame({at - sight, glm::vec2(2 * sight)}, with(glm::vec4(me.act == Act::Dead ? glm::vec3(.5f) : world.def(me.self).color, 1), .30f), 1, sight);
    if (f.alert > 0) { const float r = 3 + 9 * (1 - f.alert); ui.frame({at - r, glm::vec2(2 * r)}, with(kBad, f.alert), 2, r); }
    dot(at, 2.6f, f.alert > 0 ? kBad : glm::vec4(world.def(me.self).color, 1));
  }
  for (const HudMode::Mark& m : mode.marks) {
    const glm::vec2 at = place(m.pos);
    const float beat = .5f + .5f * std::sin(time_ * 5);
    ui.frame({at - 7.f - 2 * beat, glm::vec2(14 + 4 * beat)}, with(m.color, .8f * m.color.a), 1.5f, 9);
    dot(at, 3.2f, m.color);
  }
  if (me.act == Act::Dead) return;
  const glm::vec2 at = place(me.pos), way = dirOf(me.facing);
  for (int i = 3; i > 0; --i) ui.rect({at + way * (4.f + 2.2f * float(i)) - (3.2f - .7f * float(i)), glm::vec2(2 * (3.2f - .7f * float(i)))}, kBone, 3);
  dot(at, 4.5f, glm::mix(kOwn, kBone, .35f));
}

// Places the player knows about, out of view: a mark at the edge of the screen, with the name of whoever calls or the seconds until something happens.
void Hud::marks(Ui& ui, const ViewCamera& camera, glm::vec2 screen, const World& world, const Fighter& me, const HudMode& mode) const {
  for (const HudMode::Mark& m : mode.marks) {
    glm::vec2 at;
    const bool out = aside(ui, camera, screen, m.pos, me.pos, at);
    const std::string text = m.seconds > 0 ? whole(std::ceil(m.seconds)) : out ? m.name.empty() ? whole(glm::distance(m.pos, me.pos)) + " m" : m.name : m.name;
    if (!out && !camera.project(ground(m.pos, .1f), screen, at)) continue;
    if (!out) at /= ui.k, at.y += 34;
    if (out) {
      const glm::vec2 half(std::max(17.f, Ui::width(text, Letters{17, m.color, kNarrow, .04f, 1, 1}) / 2), 29);
      at = beside(ui, at + glm::vec2(0, 12), half) - glm::vec2(0, 12);
      const float beat = m.name.empty() && m.seconds <= 0 ? 0.f : .5f + .5f * std::sin(time_ * 6);
      const Box b{at - 15.f, glm::vec2(30)};
      ui.soft(b, with(m.color, .35f * beat * m.color.a), 12, 15);
      ui.rect(b, with(kInk, .88f * m.color.a), 15), ui.frame(b, m.color, 2, 15);
      ui.sign(Sign::Disc, b.mid(), 6 + 2 * beat, m.color);
      at.y += 28;
    }
    const Letters l{17, m.color, kNarrow, .04f, 1, 1};
    if (!text.empty()) ui.text(at, text, l);
  }
  (void)world;
}

// A chest out of view gets a mark at the edge of the screen. The nearest few are enough, but the way to the one that was called is always shown.
void Hud::finds(Ui& ui, const ViewCamera& camera, glm::vec2 screen, const World& world, const Fighter& me, const Kit* kit, const Box& taken) const {
  if (!world.def(me.def).finds.exists() || me.act == Act::Dead) return;
  const auto covered = [&](glm::vec2 at, glm::vec2 half) { return taken.size.x > 0 && at.x + half.x > taken.pos.x && at.x - half.x < taken.right() && at.y + half.y > taken.pos.y && at.y - half.y < taken.bottom(); };
  struct Mark { glm::vec2 pos; float far; int icon; bool called; };
  std::vector<Mark> marks;
  for (const Thing& t : world.things()) {
    if (t.def != me.def) continue;
    const float far = glm::distance(t.pos, me.pos);
    glm::vec2 at;
    if (t.rarity > 0 && far < kNames && t.age > .4f && (t.team == me.team || world.clearSight(me.pos, t.pos)) && camera.project(ground(t.pos, 1.05f), screen, at)) {
      const std::string& name = world.kind(t).name;
      const Letters l{17, glm::vec4(rarityColor(t.rarity), saturate((kNames - far) * 1.5f)), kNarrow, .04f, 1, 0};
      const float w = Ui::width(name, l) + 18;
      at /= ui.k;
      if (covered(at, {w / 2, 11})) continue;
      ui.rect({at - glm::vec2(w / 2, 11), {w, 22}}, with(kInk, .80f * l.color.a), 2);
      ui.rect({at + glm::vec2(-w / 2, 9), {w, 2}}, l.color);
      ui.text(at, name, l);
    }
    if (world.opens(me, t)) marks.push_back({t.pos, far, kit && size_t(t.kind) < kit->things.size() ? kit->things[size_t(t.kind)].icon : -1, t.slot >= 0});
  }
  std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.called != b.called ? a.called : a.far < b.far; });
  int shown = 0;
  for (const Mark& m : marks) {
    glm::vec2 at;
    if (!aside(ui, camera, screen, m.pos, me.pos, at)) {
      const float k = saturate((me.height - Fighter::kHigh) / 3);              // from high up it is hard to see by itself
      if (k <= 0 || m.icon < 0 || covered(at, {20, 40})) continue;
      ui.rect({at - glm::vec2(17, 49), {34, 34}}, with(kInk, .8f * k), 4);
      ui.picture(m.icon, {at - glm::vec2(15, 47), {30, 30}}, {1, 1, 1, k}, 3);
      ui.rect({at - glm::vec2(1, 14), {2, 10}}, with(kBone, .7f * k));
      continue;
    }
    if (!m.called && ++shown > 3) continue;
    glm::vec2 pos = at;
    const float size = m.called ? 46 : 38, beat = m.called ? .75f + .25f * std::sin(time_ * 5) : .7f;
    if (covered(pos, glm::vec2(size / 2 + 22))) pos.x = taken.right() + size / 2 + 24;                  // beside the list of abilities, not in it
    pos = beside(ui, pos + glm::vec2(0, 11), {size / 2 + 3, size / 2 + 13}) - glm::vec2(0, 11);
    const Box b{pos - size / 2, glm::vec2(size)};
    if (m.called) ui.soft(b, with(kBrass, .40f * beat), 12, 3);
    ui.rect(b.grown(2), with(kInk, .92f), 4);
    if (m.icon >= 0) ui.picture(m.icon, b, glm::vec4(1, 1, 1, m.called ? 1.f : .85f), 3);
    ui.frame(b, m.called ? with(kGlow, beat) : with(kBone, .35f), m.called ? 2.f : 1.f, 3);
    ui.text(pos + glm::vec2(0, size / 2 + 12), whole(m.far) + " m", {16, m.called ? kGlow : with(kBone, .85f), kNarrow, .03f, 1});
  }
}

void Hud::numbers(Ui& ui, const ViewCamera& camera, glm::vec2 screen, const HudMode& mode) const {
  for (const Number& n : numbers_) {
    glm::vec2 at;
    if (!camera.project(n.pos, screen, at)) continue;
    at /= ui.k;
    const float t = n.age / kNumberLife, rise = 1 - (1 - t) * (1 - t), out = saturate((1 - t) * 2.5f);
    if (n.text) { ui.text(at - glm::vec2(0, 16 + 40 * t), upper(n.text), {n.gain ? 23.f : 28.f, with(n.gain ? kGlow : kBad, out), kNarrow, .14f, 1}); continue; }
    if (n.gain == 3) { ui.text(at - glm::vec2(0, 10 + rise * 44), "+" + whole(n.amount) + " GOLD", {30 + 12 * std::max(0.f, 1 - n.age / .12f), with(kGlow, out), kNarrow, .08f, 1}); continue; }
    if (!mode.numbers && !n.gain) continue;
    const std::string text = (n.gain ? "+" : "") + whole(lies_.amount(n.amount, n.drift));
    const bool magical = n.type == DamageType::Magical;
    const Letters l{(27 + std::min(n.amount, 30.f) * .6f) * (1 + .55f * std::max(0.f, 1 - n.age / .12f)), with(n.gain == 1 ? kGood : n.gain == 2 ? kShield : n.toPlayer ? (magical ? glm::vec4(.80f, .36f, .72f, 1) : glm::vec4(1.f, .36f, .28f, 1)) : magical ? glm::vec4(.76f, .68f, .98f, 1) : glm::vec4(1.f, .93f, .74f, 1), out), kNarrow, 0, 1, 1, .15f};
    at += glm::vec2(n.side * (Ui::width(text, l) / 2 + 68 + std::abs(n.drift) * 40 * (1 + t)), -4 - rise * 46);   // beside the health bar, never over it
    ui.text(at, text, l);
  }
}

// The seconds until nothing is left of the safe area, the round, and what there is to say about it.
void Hud::clock(Ui& ui, const World& world, int stage) const {
  const float cx = ui.room.x / 2;
  if (world.roundLimit() > 0) {
    ui.soft({{cx - 34, 16}, {68, 58}}, with(kInk, .72f), 12, 6);       // names and numbers of the fight may pass below
    const bool fights = world.phase() == Phase::Fighting, close = fights && clock_ < 10.5f;
    const float beat = close ? std::pow(1 - std::fmod(world.phaseTime(), 1.f), 3.f) : 0.f;
    if (hunger_ >= 0) ui.sign(Sign::Fang, {cx, 37}, 25 + 3 * std::sin(time_ * 8), kBad), ui.sign(Sign::Fang, {cx, 30}, 14, kInk);
    else if (fights) {
      ui.text({cx, 34}, whole(lies_.clock(clock_)), {44 + 6 * beat, close ? glm::mix(kBone, kBad, .6f + .4f * beat) : kBone, kNarrow, 0, 1});
      if (close) for (const float side : {-1.f, 1.f}) ui.sign(Sign::Fang, {cx + side * (40 - 4 * beat), 34}, 8, kBad);
    } else ui.sign(Sign::Fang, {cx, 34}, 16, with(kBone, .6f));
  }
  // Only the first time it is explained. From then on one line under the clock is enough.
  const float lower = says_ ? 92.f : 0.f;            // a fighter with something to say of its own has said it there
  const auto brief = [&](const std::string& what, glm::vec4 color, float age) {
    const float a = ease(age / .3f) * (1 - smooth((age - 3.2f) / .8f));
    const Letters l{19, with(color, a), kNarrow, .10f, 1, .8f};
    const float w = Ui::width(what, l) + 30;
    ui.soft({{cx - w / 2, 120 + lower}, {w, 26}}, with(kInk, .62f * a), 8, 4);
    ui.text({cx, 133 + lower}, what, l);
  };
  if (closes_ < 4 && hunger_ < 0 && (world.round() > 1 || stage > 1)) brief("THE HUNGER CLOSES IN", kBad, closes_);
  else if (closes_ < 4 && hunger_ < 0) {
    const float in = ease(closes_ / .4f), out = 1 - smooth((closes_ - 3.2f) / .8f), y = 156 + lower;
    ui.soft({{cx - 210, y - 20}, {420, 54}}, with(kInk, .55f * in * out), 26, 8);
    ui.rule({cx, y - 26}, 420 * in, with(kBad, .9f * out)), ui.rule({cx, y + 42}, 420 * in, with(kBad, .9f * out));
    ui.text({cx, y}, "THE HUNGER CLOSES IN", {34, with(kBad, in * out), kTitle, .08f, 1, 1, .2f});
    ui.text({cx, y + 27}, "The safe area shrinks and never stops. Outside it eats you alive.", {17, with(kBone, in * out), kNarrow, .05f, 1});
  }
  if (hunger_ < 0 && knells_ > 0 && knells_ <= 2 && knell_ < World::kKnell) {
    const float in = ease(knell_ / .4f), out = 1 - smooth((knell_ - World::kKnell + .8f) / .8f), y = 156 + lower;
    ui.rule({cx, y - 24}, 380 * in, with(kBrass, .9f * out)), ui.rule({cx, y + 40}, 380 * in, with(kBrass, .9f * out));
    ui.text({cx, y}, "THE BELL TOLLS", {32, with(kGlow, in * out), kTitle, .10f, 1, 1, .2f});
    ui.text({cx, y + 26}, "For a moment everybody sees where the others are.", {17, with(kBone, in * out), kNarrow, .05f, 1});
  }
  if (herald_.age < 4 && hunger_ < 0 && closes_ >= 4 && herald_.known) brief(herald_.what, herald_.color, herald_.age);
  else if (herald_.age < 4 && hunger_ < 0 && closes_ >= 4 && !herald_.what.empty()) {
    const float in = ease(herald_.age / .4f), out = 1 - smooth((herald_.age - 3.2f) / .8f), y = 156 + lower;
    ui.rule({cx, y - 24}, 420 * in, with(herald_.color, .9f * out)), ui.rule({cx, y + 40}, 420 * in, with(herald_.color, .9f * out));
    ui.text({cx, y}, herald_.what, {30, with(herald_.color, in * out), kTitle, .08f, 1, 1, .2f});
    ui.text({cx, y + 26}, herald_.line, {17, with(kBone, in * out), kNarrow, .05f, 1});
  }
  if (world.roundsToWin() > 0) ui.text({cx, 71}, stage ? "FIGHT " + std::to_string(stage) + " OF 8" : "ROUND " + std::to_string(world.round()), {16, glm::mix(kDim, kBone, .5f), kNarrow, .16f, 1});
  if (hunger_ >= 0) {
    const float in = ease(hunger_ / .4f), out = 1 - smooth((hunger_ - 3.f) / .8f), y = 156 + lower;
    ui.rule({cx, y - 26}, 420 * in, with(kBad, .9f * out)), ui.rule({cx, y + 42}, 420 * in, with(kBad, .9f * out));
    ui.text({cx, y}, "THE HUNGER", {38, with(kBad, in * out), kTitle, .10f, 1, 1, .2f});
    ui.text({cx, y + 27}, "Nothing is safe any more. Finish this.", {17, with(kBone, in * out), kNarrow, .05f, 1});
  }
}

void Hud::haven(Ui& ui, const World& world, const Fighter& me) const {
  if (!world.shrinks() || world.hunger() || world.phase() != Phase::Fighting || me.act == Act::Dead || me.bay != Bay::Out) return;
  if (!world.outside(me.pos)) return;
  const World::Ring& to = world.safe();
  const float far = glm::distance(me.pos, to.pos) - to.radius;
  glm::vec2 way = safeDir(to.pos - me.pos, {0, 1});
  if (world.def(me.def).eyes.exists()) { const glm::vec2 ahead = dirOf(me.facing); way = {glm::dot(way, glm::vec2(-ahead.y, ahead.x)), -glm::dot(way, ahead)}; }      // for whoever looks out of their eyes, up is ahead
  const std::string text = "OUTSIDE  " + whole(std::max(1.f, far)) + " m";
  const float beat = .5f + .5f * std::sin(time_ * 8), y = 104;
  const glm::vec4 color = glm::mix(kBad, kBone, .45f * beat);
  const Letters l{21, color, kNarrow, .08f, 0, 1};
  const float wide = Ui::width(text, l), all = wide + 34;
  const Box b{{ui.room.x / 2 - all / 2 - 10, y - 15}, {all + 20, 30}};
  ui.rect(b, with(kInk, .78f), 3), ui.frame(b, with(kBad, .6f + .4f * beat), 1, 3);
  const glm::vec2 at(b.pos.x + 22, y);
  for (int i = 6; i >= 0; --i) ui.rect({at + way * (7.f - 2.2f * float(i)) - (1.f + .62f * float(i)), glm::vec2(2 * (1.f + .62f * float(i)))}, color, 1.f + .62f * float(i));       // a drop that points there
  ui.text({at.x + 18, y}, text, l);
}

// Who fights, how much is left of them, the rounds they won and the time.
void Hud::score(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float cx = ui.room.x / 2, reach = std::min(330.f, cx - 160);
  ui.alpha = 1 - .66f * mode.over;               // a fighter may stand behind it
  ui.shade({{0, 0}, {ui.room.x, 120}}, {0, 0, 0, .50f}, {0, 0, 0, 0}, {0, 1});
  for (const int side : {0, 1}) {
    const Fighter& f = world.fighters()[size_t(side ? 1 - player : player)];
    const Fighter& shown = lies_.swapped() ? world.fighters()[size_t(side ? player : 1 - player)] : f;
    const Known k = shownOf(f.id);
    const glm::vec4 color = side ? kFoe : kOwn;
    const float way = side ? 1.f : -1.f, from = cx + way * 62, seen = .40f + .60f * k.seen, ratio = k.health, chip = k.chip;
    const auto box = [&](float a, float b, float y, float h) { const float l = from + way * a, r = from + way * b; return Box{{std::min(l, r), y}, {std::abs(r - l), h}}; };
    ui.rect(box(-2, reach + 2, 22, 12), with(kInk, .82f), 2);
    if (chip > ratio) ui.rect(box(reach * ratio, reach * chip, 24, 8), {1.f, .9f, .72f, .8f * seen});
    if (ratio > 0) ui.shade(box(0, reach * ratio, 24, 8), with(glm::mix(color, kBone, .2f), seen), with(color * glm::vec4(.72f, .72f, .72f, 1), seen), {0, 1});
    if (!side && f.shield > 0) ui.rect(box(0, reach * saturate(f.shield / world.most(f)), 22, 3), kShield);
    const Box portrait{{side ? from + reach + 12 : from - reach - 12 - 60, 16}, {60, 60}};
    ui.rect(portrait.grown(2), with(kInk, .9f), 3);
    drawPortrait(ui, content, roster.of(shown.self), portrait, f.act == Act::Dead ? .35f : .55f + .45f * k.seen);
    ui.frame(portrait, color, 2, 2);
    if (f.act == Act::Dead) ui.sign(Sign::Cross, portrait.mid(), 20, with(kBad, .9f));
    for (int i = 0, n = 0; side && i < kItems; ++i) if (f.items[i]) drawItem(ui, content, f.items[i] - 1, {{portrait.right() - 26 - 31 * float(n++), 86}, {26, 26}}, .85f);
    const std::string who = side ? mode.name(f.id) : "You";
    const float far = side ? from + reach : from - reach;
    ui.text({far, 48}, content.defs[size_t(shown.self)].name, {21, kBone, kNarrow, .04f, side ? 2 : 0});
    ui.text({far, 69}, Ui::fit(who, 170, {17.5f, kBone, kNarrow, .05f}), {17.5f, glm::mix(color, kBone, .62f), kNarrow, .05f, side ? 2 : 0});
    if (world.roundsToWin() > 0) teeth(ui, {from + way * 10, 53}, world.score(shown.team), std::min(10, world.roundsToWin()), color, way, std::min(9.f, 90.f / float(world.roundsToWin())));
    else ui.text({from + way * 4, 53}, std::to_string(world.score(shown.team)), {30, kBone, kNarrow, 0, side ? 0 : 2});
  }
  ui.alpha = 1;
  clock(ui, world, mode.stage);
}

// The same for more than two: a small portrait each, the player's team on the left when there are two teams.
void Hud::crowd(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float cx = ui.room.x / 2;
  const Fighter& me = world.fighters()[size_t(player)];
  const bool teams = world.sides() == 2 || (mode.victor >= 0 && world.sides() < 3);
  ui.alpha = 1 - .66f * mode.over;
  ui.shade({{0, 0}, {ui.room.x, 130}}, {0, 0, 0, .50f}, {0, 0, 0, 0}, {0, 1});
  std::vector<const Fighter*> side[2];
  side[0].push_back(&me);
  for (const Fighter* f : people(world)) if (f != &me) side[teams ? f->team != me.team : side[1].size() <= side[0].size() - 1].push_back(f);
  const float each = std::min(88.f, (cx - (teams ? 104.f : 70.f) - 90) / float(std::max(side[0].size(), side[1].size()))), size = std::min(52.f, each - 22);
  for (const int s : {0, 1}) {
    const float way = s ? 1.f : -1.f;
    if (teams) ui.text({cx + way * 74, 40}, std::to_string(world.score(side[s].front()->team)), {44, s ? kFoe : kOwn, kNarrow, 0, 1});
    for (size_t i = 0; i < side[s].size(); ++i) {
      const Fighter& f = *side[s][i];
      const Known k = shownOf(f.id);
      const glm::vec4 color = mode.tone(f.id);
      const float x = cx + way * ((teams ? 104.f : 66.f) + each * (float(i) + .5f)), seen = .40f + .60f * k.seen, wide = each - 14;
      const Box face{{x - size / 2, 12}, {size, size}}, bar{{x - wide / 2, face.bottom() + 6}, {wide, 7}};
      const bool dead = f.act == Act::Dead;
      ui.rect(face.grown(2), with(kInk, .9f), 3);
      drawPortrait(ui, content, roster.of(f.self), face, dead ? .30f : .55f + .45f * k.seen);
      ui.frame(face, f.id == mode.watching ? kGlow : with(color, dead ? .5f : 1.f), 2, 2);
      if (dead) ui.sign(Sign::Cross, face.mid(), size * .32f, with(kBad, .9f));
      ui.rect(bar.grown(2), with(kInk, .82f), 2);
      if (k.chip > k.health) ui.rect({bar.pos + glm::vec2(wide * k.health, 0), {wide * (k.chip - k.health), bar.size.y}}, {1.f, .9f, .72f, .8f * seen});
      if (k.health > 0) ui.shade({bar.pos, {wide * k.health, bar.size.y}}, with(glm::mix(color, kBone, .2f), seen), with(color * glm::vec4(.72f, .72f, .72f, 1), seen), {0, 1});
      const Letters l{17, with(glm::mix(color, kBone, .55f), dead ? .6f : 1.f), kNarrow, .02f, 1};
      ui.text({x, bar.bottom() + 14}, Ui::fit(lies_.name(f.id, 0, f.id == player ? "You" : mode.name(f.id)), each - 4, l), l);
      if (!teams) {                              // the rounds won, on the corner of the portrait
        const Box badge{{face.right() - 13, face.pos.y - 5}, {22, 22}};
        ui.rect(badge, with(kInk, .94f), 3), ui.frame(badge, with(world.score(f.team) ? kBrass : kBone, world.score(f.team) ? .9f : .25f), 1, 3);
        ui.text(badge.mid(), std::to_string(world.score(f.team)), {17, world.score(f.team) ? kGlow : kDim, kNarrow, 0, 1, 0});
      }
    }
  }
  ui.alpha = 1;
  clock(ui, world, mode.stage);
}

// The rounds that were won: a row of teeth for each of two sides, or a portrait and a number for everybody.
void Hud::standings(Ui& ui, glm::vec2 at, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const std::vector<const Fighter*> all = people(world);
  const int need = world.roundsToWin(), team = world.fighters()[size_t(player)].team;
  std::vector<int> teams;
  for (const Fighter* f : all) if (std::find(teams.begin(), teams.end(), f->team) == teams.end()) teams.push_back(f->team);
  if (teams.size() == 2) {
    const int other = teams[0] == team ? teams[1] : teams[0];
    if (need > 0) {
      const float size = std::min(11.f, 110.f / float(need));
      teeth(ui, at - glm::vec2(28, 0), world.score(team), need, kOwn, -1, size), teeth(ui, at + glm::vec2(28, 0), world.score(other), need, kFoe, 1, size);
      ui.rect({at - glm::vec2(5, 1), {10, 2}}, kDim);
    } else ui.text(at, std::to_string(world.score(team)) + " : " + std::to_string(world.score(other)), {34, kBone, kNarrow, .04f, 1});
    return;
  }
  const float each = 92, from = at.x - each * float(all.size() - 1) / 2;
  for (size_t i = 0; i < all.size(); ++i) {
    const Fighter& f = *all[i];
    const float x = from + each * float(i);
    const int won = world.score(f.team);
    const Box face{{x - 34, at.y - 17}, {34, 34}};
    drawPortrait(ui, content, roster.of(f.self), face, won ? 1.f : .7f);
    ui.frame(face, mode.tone(f.id), 1.5f, 2);
    ui.text({x + 20, at.y}, std::to_string(won), {30, won ? kGlow : kDim, kNarrow, 0, 1});
  }
}

// In place of the abilities while the player has fallen and the others go on.
void Hud::watching(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const Fighter& f = world.fighters()[size_t(mode.watching)];
  const glm::vec4 color = mode.tone(f.id);
  const std::string& name = mode.name(f.id);
  const Letters l{24, color, kNarrow, .04f, 0, 0};
  const float w = std::max(330.f, Ui::width(name, l) + 220), cx = ui.room.x / 2;
  const Box b{{cx - w / 2, ui.room.y - 104}, {w, 76}}, face{b.pos + glm::vec2(10, 10), {56, 56}};
  ui.rect(b, with(kInk, .86f), 3), ui.frame(b, with(kBone, .14f), 1, 3), ui.rule({cx, b.pos.y}, w * .8f, with(color, .9f));
  drawPortrait(ui, content, roster.of(f.self), face);
  ui.text({face.right() + 14, b.pos.y + 22}, "WATCHING", {14, kDim, kNarrow, .18f, 0, 0});
  ui.text({face.right() + 14, b.pos.y + 48}, name, l);
  if (mode.online) hints(ui, {b.right() - 14, b.mid().y}, {{"=LMB", "Next"}});
  else hints(ui, {b.right() - 14, b.mid().y - 14}, {{"=LMB", "Next"}}), hints(ui, {b.right() - 14, b.mid().y + 16}, {{"=Space", "Faster"}});
}

// The camera shows both fighters before the first round, or the arena when there are more.
void Hud::opening(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float t = 1 + world.phaseTime() / World::kOpening;               // 0..1
  const float bars = 92 * (1 - smooth((t - .86f) / .14f));
  ui.rect({{0, 0}, {ui.room.x, bars}}, {0, 0, 0, 1}), ui.rect({{0, ui.room.y - bars}, {ui.room.x, bars}}, {0, 0, 0, 1});
  ui.shade({{0, ui.room.y - bars - 260}, {ui.room.x, 260}}, {0, 0, 0, 0}, {0, 0, 0, .66f * bars / 92}, {0, 1});
  const auto shown = [&](float from, float to) { return smooth((t - from) / .07f) * smooth((to - t) / .06f); };
  const std::vector<const Fighter*> all = people(world);
  const Fighter& me = world.fighters()[size_t(player)];
  const bool crowd = all.size() > 2;
  ui.alpha = shown(.03f, crowd ? .50f : .40f);
  ui.text({ui.room.x / 2, 46}, upper(content.arena.title), {30, kBone, kTitle, .24f, 1, 0});
  if (crowd) {                                   // everybody in a row, the two teams with a gap between them
    ui.shade({{0, ui.room.y - bars - 330}, {ui.room.x, 330}}, {0, 0, 0, 0}, {.006f, .007f, .009f, .86f}, {0, 1});
    const bool teams = world.sides() == 2;
    std::vector<const Fighter*> row{&me};
    for (const Fighter* f : all) if (f != &me && f->team == me.team) row.push_back(f);
    const size_t own = row.size();
    for (const Fighter* f : all) if (f->team != me.team) row.push_back(f);
    const float gap = teams ? 90.f : 0.f, each = std::min(210.f, (ui.room.x - 120 - gap) / float(row.size())), size = std::min(112.f, each - 30), top = ui.room.y - bars - 208;
    float x = ui.room.x / 2 - (each * float(row.size()) + gap) / 2 + each / 2;
    for (size_t i = 0; i < row.size(); ++i, x += each) {
      if (i == own && teams) ui.text({x + gap / 2 - each / 2, top + size / 2}, "VS", {34, kDim, kTitle, .06f, 1}), x += gap;
      const Fighter& f = *row[i];
      const glm::vec4 color = mode.tone(f.id);
      const float in = ease((t - .08f - .025f * float(i)) / .10f);
      const Box face{{x - size / 2, top + 30 * (1 - in)}, {size, size}};
      ui.alpha = in * smooth((.50f - t) / .06f);
      ui.rect(face.grown(3), with(kInk, .9f), 3);
      drawPortrait(ui, content, roster.of(f.self), face);
      ui.frame(face, color, 2, 2);
      Letters l{21, color, kNarrow, .04f, 1};
      ui.text({x, face.bottom() + 24}, Ui::fit(f.id == player ? "You" : mode.name(f.id), each - 12, l), l);
      Letters name{18, kBone, kNarrow, .04f, 1};
      ui.text({x, face.bottom() + 48}, Ui::fit(content.defs[size_t(f.self)].name, each - 12, name), name);
    }
  }
  for (const int side : {1, 0}) {
    if (side && crowd) continue;
    const Fighter& f = world.fighters()[size_t(side ? 1 - player : player)];
    const RosterEntry& r = roster.of(f.self);
    const float from = side ? .10f : .52f, a = shown(from, from + .34f), x = side ? ui.room.x - 96 : 96, slide = (1 - ease((t - from) / .12f)) * 50 * (side ? 1.f : -1.f), y = ui.room.y - 206;
    ui.alpha = a;
    ui.text({x + slide, y - 58}, upper(side ? mode.name(f.id) : "You"), {20, side ? kFoe : kOwn, kNarrow, .28f, side ? 2 : 0});
    ui.text({x + slide, y}, upper(content.defs[size_t(f.self)].name), {80, kBone, kTitle, .04f, side ? 2 : 0, 1, .28f});
    ui.line({x, y + 48}, (side ? -480.f : 480.f) * ease((t - from) / .2f), side ? kFoe : kOwn, 2);
    ui.text({x + slide, y + 72}, upper(r.title), {20, kDim, kNarrow, .22f, side ? 2 : 0});
  }
  ui.alpha = 1;
  if (!mode.online && t > .06f && t < .85f) hints(ui, {ui.room.x - 40, ui.room.y - 40}, {{"=Space", "Skip"}});
  if (const float dark = 1 - smooth(t / .10f); dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}

// The winner, from close by, and the score.
void Hud::ending(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const Fighter& f = world.fighters()[size_t(mode.victor)];
  const bool crowd = people(world).size() > 2, own = f.team == world.fighters()[size_t(player)].team;
  const glm::vec4 c = own ? kGlow : glm::vec4(.92f, .42f, .32f, 1);
  const float t = world.phaseTime() - kEnding, cx = ui.room.x / 2, y = ui.room.y - 236, in = ease((t - .15f) / .45f), then = smooth((t - .55f) / .35f);
  ui.rect({{0, 0}, {ui.room.x, 92}}, {0, 0, 0, 1}), ui.rect({{0, ui.room.y - 92}, {ui.room.x, 92}}, {0, 0, 0, 1});
  ui.shade({{0, ui.room.y - 432}, {ui.room.x, 340}}, {0, 0, 0, 0}, {0, 0, 0, .80f}, {0, 1});
  ui.alpha = in;
  ui.text({cx, y}, own ? "VICTORY" : "DEVOURED", {132 + 50 * (1 - in), c, kTitle, .10f + .012f * std::max(0.f, t), 1, 1, .35f});
  ui.alpha = then;
  ui.rule({cx, y + 68}, 720 * then, c, 1.5f);
  const std::string name = upper(content.defs[size_t(f.self)].name);
  ui.text({cx, y + 98}, crowd ? own ? (f.id == player ? name : "YOUR TEAM TAKES THE MATCH") : upper(mode.name(f.id)) + (alone(world, f) ? "" : "'S TEAM") + " TAKES THE MATCH" : own ? name : name + " TAKES THE DUEL", {22, kBone, kNarrow, .24f, 1});
  standings(ui, {cx, ui.room.y - 46}, content, roster, world, player, mode);
  if (mode.online) ui.text({ui.room.x - 40, ui.room.y - 46}, "Back to the lobby in a moment", {17, kDim, kNarrow, .05f, 2});
  else hints(ui, {ui.room.x - 40, ui.room.y - 40}, {{"=Space", "Continue"}});
  ui.alpha = 1;
  if (const float dark = 1 - smooth(t / .30f); dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}
void Hud::banners(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const float cx = ui.room.x / 2, y = ui.room.y * .27f;
  if (world.phase() == Phase::Countdown) {
    const float left = World::kCountdown - world.phaseTime();
    if (world.phaseTime() < 0) {                 // between two rounds
      const float in = ease((World::kBetween + world.phaseTime()) / .3f), out = smooth(-world.phaseTime() / .2f);
      const int now = world.round();
      const int need = world.roundsToWin(), team = world.fighters()[size_t(player)].team, mine = world.score(team), theirs = world.bestOf(team);
      ui.alpha = in * out;
      ui.text({cx, y}, "ROUND " + std::to_string(now), {82, kBone, kTitle, .10f + .10f * (1 - in), 1, 1, .25f});
      ui.rule({cx, y + 54}, 520 * in, kBrass, 1.5f);
      if (mine == need - 1 || theirs == need - 1) ui.text({cx, y + 80}, mine == theirs ? "The next one decides" : mine > theirs ? "One more and it is yours" : people(world).size() > 2 && alone(world, world.fighters()[size_t(player)]) ? "Somebody needs only one more" : "One more and it is theirs", {20, kDim, kNarrow, .08f, 1});
      ui.alpha = 1;
      return;
    }
    const float unit = World::kCountdown / 3;
    const int n = std::clamp(int(std::ceil(left / unit)), 1, 3);
    const float into = 1 - (left / unit - float(n - 1));
    ui.sign(Sign::Fang, {cx, y + 8}, 120 + 24 * into, with(kInk, .34f * (1 - into)), 18);
    ui.text({cx, y}, std::to_string(n), {112 + 80 * std::max(0.f, 1 - into * 5), with(kBone, saturate((1 - into) * 4 + .15f)), kTitle, 0, 1, 1, .25f});
  } else if (fight_ > 0) {
    const float age = kStartWord - fight_, in = ease(age / .16f), out = saturate(fight_ * 3.4f);
    ui.alpha = out;
    ui.rule({cx, y - 62}, 900 * in, with(kGlow, .9f), 1.5f), ui.rule({cx, y + 62}, 900 * in, with(kGlow, .9f), 1.5f);
    ui.soft({{cx - 260, y - 30}, {520, 60}}, {0, 0, 0, .40f}, 50, 20);
    ui.text({cx, y}, "DEVOUR", {104 + 80 * (1 - in), kGlow, kTitle, .10f + .05f * age, 1, 1, .35f});
    ui.alpha = 1;
  }
  if (!bannerKind_ || world.matchOver()) return;            // the last one has an ending of its own
  const float after = banner_ - .25f, in = ease(after / .35f), out = smooth((world.pause() - world.phaseTime()) / .3f);
  if (after <= 0) return;
  const bool tells = bannerKind_ != 1 && mode.recap && mode.recap->there && people(world).size() == 2;
  if (mode.again) {                              // everybody has seen how it ended
    ui.alpha = out;
    if (tells) {
      recap(ui, {cx, y - 60}, content, roster, world, player, mode);
      if (const float wide = hintsWidth({{"=Space", "Go on"}}), at = y - 60 + recap(ui, {0, -9999}, content, roster, world, player, mode) + 26; !mode.online) ui.rect({{cx - wide / 2 - 12, at - 17}, {wide + 24, 34}}, with(kInk, .8f), 3), hints(ui, {cx + wide / 2, at}, {{"=Space", "Go on"}});
    }
    ui.alpha = 1;
    return;
  }
  const glm::vec4 c = bannerKind_ == 1 ? kGlow : bannerKind_ == 2 ? glm::vec4(.92f, .42f, .32f, 1) : kBone;
  const float h = 168;
  ui.alpha = in * out;
  ui.shade({{0, y - h / 2}, {cx, h}}, with(kInk, 0), with(kInk, .86f), {1, 0}), ui.shade({{cx, y - h / 2}, {cx, h}}, with(kInk, .86f), with(kInk, 0), {1, 0});
  ui.rule({cx, y - h / 2}, ui.room.x * .8f * in, with(c, .9f), 1.5f), ui.rule({cx, y + h / 2}, ui.room.x * .8f * in, with(c, .9f), 1.5f);
  const std::string text = bannerKind_ == 1 ? "ROUND WON" : bannerKind_ == 2 ? "ROUND LOST" : people(world).size() > 2 ? "EVERYBODY FELL" : "BOTH FELL";
  ui.text({cx, y - 16}, text, {80 + 46 * (1 - in), c, kTitle, .08f + .015f * after, 1, 1, .35f});
  if (bannerKind_ != 3 && bannerFor_ >= 0 && bannerFor_ != player && people(world).size() > 2) {
    const Fighter& f = world.fighters()[size_t(bannerFor_)];
    ui.text({cx, y + 32}, alone(world, f) ? upper(mode.name(f.id)) + " TAKES IT" : bannerKind_ == 1 ? "YOUR TEAM TAKES IT" : "THE OTHER TEAM TAKES IT", {17, kDim, kNarrow, .16f, 1});
  }
  standings(ui, {cx, y + 58}, content, roster, world, player, mode);
  if (tells) ui.alpha = smooth((after - .5f) / .3f) * out, recap(ui, {cx, y + h / 2 + 18}, content, roster, world, player, mode);
  ui.alpha = 1;
}

// What the player died of, so that the next round can go better.
float Hud::recap(Ui& ui, glm::vec2 top, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  const Recap& r = *mode.recap;
  constexpr float kRow = 38;
  const size_t rows = std::min<size_t>(r.blows.size(), 5);
  const float tall = 62 + kRow * float(std::max<size_t>(rows, 1)) + 34, x = top.x - kRecapWide / 2;
  if (top.y < -9000) return tall;
  const Box all{{x, top.y}, {kRecapWide, tall}};
  ui.soft(all, {0, 0, 0, .5f * ui.alpha}, 14, 4);
  ui.rect(all, with(kInk, .92f), 4), ui.frame(all, with(kBone, .14f), 1, 4), ui.rule({top.x, top.y}, kRecapWide * .8f, with(kBad, .9f));
  const bool wild = r.creature >= 0;
  const std::string who = wild ? world.def(r.creature).name : r.by < 0 ? r.blows.empty() || r.blows.front().source.def < 0 ? "the hunger" : "yourself" : world.sides() == 2 && people(world).size() == 2 ? content.defs[size_t(world.fighters()[size_t(r.by)].self)].name : mode.name(r.by);
  float to = x + 16;
  if (r.by >= 0) {
    const Box face{{x + 14, top.y + 11}, {36, 36}};
    drawPortrait(ui, content, roster.of(world.fighters()[size_t(r.by)].self), face), ui.frame(face, mode.tone(r.by), 1.5f, 2);
    to = face.right() + 12;
  }
  to += ui.text({to, top.y + 30}, "Felled by ", {19, kDim, kNarrow, .03f, 0, 0});
  const std::string place = r.place > 0 ? std::to_string(r.place) + (r.place == 2 ? "nd" : r.place == 3 ? "rd" : "th") + " of " + std::to_string(r.of) : "";
  const Letters l{23, r.by >= 0 ? glm::mix(mode.tone(r.by), kBone, .35f) : kBone, kNarrow, .03f, 0, 0};
  ui.text({to, top.y + 30}, Ui::fit(who, all.right() - to - (place.empty() ? 16 : 96), l), l);
  if (!place.empty()) ui.text({all.right() - 16, top.y + 30}, place, {19, kBone, kNarrow, .04f, 2, 0});
  float y = top.y + 58 + kRow / 2;
  const float most = rows ? std::max(1.f, r.blows.front().source.amount) : 1;
  if (!rows) ui.text({x + 16, y}, "At once, without a scratch before", {17, kDim, kNarrow, .03f, 0, 0});
  for (size_t i = 0; i < rows; ++i, y += kRow) {
    const Recap::By& b = r.blows[i];
    drawSource(ui, content, roster, b.source, {{x + 16, y - 15}, {30, 30}});
    const Letters n{18.5f, kBone, kNarrow, .02f, 0, 0};
    float end = x + 56 + ui.text({x + 56, y - 4}, Ui::fit(sourceName(content, roster, b.source), 230, n), n);
    if (b.source.hits > 1 && !b.source.lasts) end += ui.text({end + 8, y - 4}, "x" + std::to_string(b.source.hits), {15, kDim, kNarrow, .02f, 0, 0}) + 8;
    if (b.fighter >= 0 && r.by != b.fighter) ui.text({end + 10, y - 4}, Ui::fit(b.fighter == player ? "You" : mode.name(b.fighter), all.right() - 66 - end, {15, kDim, kNarrow, .02f}), {15, mode.tone(b.fighter), kNarrow, .02f, 0, 0});
    ui.rect({{x + 56, y + 10}, {kRecapWide - 72, 3}}, with(kBone, .08f)), ui.rect({{x + 56, y + 10}, {(kRecapWide - 72) * b.source.amount / most, 3}}, with(b.fighter >= 0 ? mode.tone(b.fighter) : kBrass, .95f));
    ui.text({all.right() - 16, y - 5}, whole(std::max(1.f, b.source.amount)), {21, kBone, kNarrow, .02f, 2, 0});
  }
  std::string line = whole(r.total) + " damage in " + (r.seconds < 1 ? "less than a second" : std::to_string(int(std::lround(r.seconds))) + (r.seconds < 1.5f ? " second" : " seconds"));
  if (r.held >= .3f) line += ", " + std::to_string(int(r.held)) + "." + std::to_string(int(r.held * 10) % 10) + " s of it stunned";
  if (rows) ui.text({x + 16, all.bottom() - 17}, line, {16.5f, kDim, kNarrow, .03f, 0, 0});
  return tall;
}
// While the key is held: everybody, with what they did and what they carry.
void Hud::scores(Ui& ui, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  std::vector<const MatchReport::Side*> list;
  for (const MatchReport::Side& s : mode.report->sides) list.push_back(&s);
  const bool teams = world.sides() == 2;
  const int team = world.fighters()[size_t(player)].team;
  std::stable_sort(list.begin(), list.end(), [&](const auto* a, const auto* b) { if (teams && (a->team == team) != (b->team == team)) return a->team == team; const int x = world.score(a->team), y = world.score(b->team); return x != y ? x > y : a->dealt > b->dealt; });
  constexpr float kWide = 930, kRow = 58;
  constexpr std::pair<const char*, float> kColumns[] = {{"ROUNDS", 390}, {"FELLED", 470}, {"FELL", 535}, {"DAMAGE", 630}};
  const float tall = 104 + kRow * float(list.size()) + (teams ? 12.f : 0.f), left = (ui.room.x - kWide) / 2, top = std::max(100.f, (ui.room.y - tall) * .40f);
  ui.layer();
  ui.rect({{0, 0}, ui.room}, with(kInk, .45f));
  const Box all{{left, top}, {kWide, tall}};
  ui.rect(all, with(kInk, .95f), 4), ui.frame(all, with(kBone, .14f), 1, 4), ui.rule({all.mid().x, top}, kWide * .8f, kBrass);
  ui.text({left + 22, top + 30}, mode.stage ? "Fight " + std::to_string(mode.stage) + " of the gauntlet" : "Round " + std::to_string(world.round()) + ", first to " + std::to_string(world.roundsToWin()), {22, kBone, kNarrow, .04f, 0, 0});
  for (const auto& [what, x] : kColumns) ui.text({left + x, top + 68}, what, {14.5f, kDim, kNarrow, .10f, 2, 0});
  ui.text({left + 662, top + 68}, "ITEMS", {14.5f, kDim, kNarrow, .10f, 0, 0});
  float y = top + 84 + kRow / 2;
  bool parted = false;
  for (const auto* s : list) {
    const Fighter& f = world.fighters()[size_t(s->id)];
    const bool me = s->id == player, dead = f.act == Act::Dead;
    if (teams && s->team != team && !parted) parted = true, y += 12;
    const Box row{{left + 12, y - kRow / 2 + 3}, {kWide - 24, kRow - 6}}, face{row.pos + glm::vec2(12, 5), glm::vec2(row.size.y - 10)};
    ui.rect(row, with(me ? kSlate : kCoal, me ? .95f : .75f), 3), ui.rect({row.pos, {3, row.size.y}}, mode.tone(s->id));
    drawPortrait(ui, content, roster.of(s->def), face, dead ? .35f : 1.f);
    if (dead) ui.sign(Sign::Cross, face.mid(), 14, with(kBad, .9f));
    const Letters who{20, glm::mix(mode.tone(s->id), kBone, .45f), kNarrow, .03f, 0, 0};
    ui.text({face.right() + 14, y - 9}, Ui::fit(me ? "You" : s->name, 220, who), who);
    const std::string& called = content.defs[size_t(s->def)].name;      // a bot in a crowd is named after its fighter
    ui.text({face.right() + 14, y + 13}, me || s->name.compare(0, called.size(), called) != 0 ? called : "Bot", {16, kDim, kNarrow, .04f, 0, 0});
    const std::string cells[] = {std::to_string(world.score(s->team)), std::to_string(s->kills), std::to_string(s->falls), whole(s->dealt)};
    for (size_t c = 0; c < std::size(cells); ++c) ui.text({left + kColumns[c].second, y}, cells[c], {c ? 21.f : 27.f, kBone, kNarrow, .02f, 2, 0});
    float x = left + 662;
    for (const uint8_t i : f.items) if (i) drawItem(ui, content, i - 1, {{x, y - 17}, {34, 34}}, 1), x += 42;
    if (x < left + 663) ui.text({x, y}, "None yet", {16, kFaint, kNarrow, .03f, 0, 0});
    y += kRow;
  }
}

// The screen on his chest: at the side, or as large as it gets.
void Hud::monitor(Ui& ui, const HudMode& mode, float top) const {
  const std::string name = "CAMERA " + std::to_string(mode.camera) + (mode.cameras > 1 ? " / " + std::to_string(mode.cameras) : "");
  const bool blink = std::fmod(time_, 1.2f) < .75f;
  const glm::vec4 tint = mode.vivid ? kGlow : kBone;
  const auto labels = [&](const Box& b, float size) {
    const float edge = size * .8f;
    if (blink) ui.sign(Sign::Disc, {b.pos.x + edge, b.pos.y + edge}, size * .24f, kBad);
    ui.text({b.pos.x + edge + size * .55f, b.pos.y + edge}, name, {size, tint, kNarrow, .08f});
    if (mode.vivid) ui.text({b.right() - edge * .7f, b.pos.y + edge}, "VIVID", {size, kGlow, kNarrow, .08f, 2});
  };
  std::vector<std::pair<std::string, std::string>> keys;
  if (mode.cameras > 1) keys.push_back({"Wheel", "Next"});
  keys.push_back({controllerPrompts() ? "G" : "T", mode.through ? "Back" : "Full screen"});
  if (mode.through) {
    const Box all{{34, 118}, {ui.room.x - 68, ui.room.y - 118 - 210}};
    constexpr float kArm = 46;
    for (int i = 0; i < 4; ++i) {                        // the corners of a viewfinder
      const float x = i & 1 ? all.right() : all.pos.x, y = i & 2 ? all.bottom() : all.pos.y, dx = i & 1 ? -kArm : 0.f, dy = i & 2 ? -kArm : 0.f;
      ui.rect({{x + dx, y - (i & 2 ? 2.f : 0.f)}, {kArm, 2}}, with(tint, .7f)), ui.rect({{x - (i & 1 ? 2.f : 0.f), y + dy}, {2, kArm}}, with(tint, .7f));
    }
    labels({all.pos + 6.f, all.size - 12.f}, 24);
    const float w = hintsWidth(keys) + 44;
    ui.rect({{ui.room.x / 2 - w / 2, all.bottom() - 42}, {w, 42}}, with(kInk, .72f), 3);      // bars of those close to the camera are at the top
    hints(ui, {ui.room.x / 2 + w / 2 - 22, all.bottom() - 21}, keys);
    return;
  }
  const Box b{{mode.left ? ui.room.x - 26 - 384 : 26.f, mode.left ? top : 98.f}, {384, 216}};
  ui.alpha = 1 - .62f * mode.beside;
  const Box plate{b.pos - 5.f, {b.size.x + 10, b.size.y + 48}};
  ui.soft(plate, with(kInk, .8f), 14, 6);
  ui.rect(plate, with(kInk, .94f), 5);
  ui.picture(kInset, b, glm::vec4(1), 3);
  labels(b, 17);
  ui.frame(b.grown(1), mode.vivid ? with(kGlow, .85f) : with(kBone, .30f), mode.vivid ? 2.f : 1.f, 4);
  hints(ui, {b.right() - 6, b.bottom() + 23}, keys);
  ui.alpha = 1;
}

void Hud::draw(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, const Content& content, const Roster& roster, const World& world, int player, const HudMode& mode) const {
  Ui ui(s, screen, uiScale(screen));
  const Fighter& me = world.fighters()[size_t(player)];
  if (world.phase() == Phase::Countdown && world.phaseTime() < 0 && world.round() == 1) { opening(ui, content, roster, world, player, mode); return; }
  if (mode.victor >= 0) { ending(ui, content, roster, world, player, mode); return; }
  const CharacterDef& own = world.def(me.def);
  const RosterEntry& listed = roster.of(me.self);
  const bool more = people(world).size() > 2;
  // The list of abilities ends above the gold and the items, if need be in smaller letters.
  constexpr float kListTop = 118, kHide = 42, kOverItems = 212;
  std::vector<Box> rows = mode.moves ? MoveList::layout(listed, {0, 0}, 390) : std::vector<Box>();
  const float shrunk = rows.empty() ? 1.f : std::clamp((ui.room.y - kOverItems - kListTop) / (rows.back().bottom() + kHide), .6f, 1.f);
  Ui list(s, screen, ui.k * shrunk);
  for (Box& b : rows) b.pos += glm::vec2(mode.left && !own.eyes.exists() ? ui.room.x - 26 - 390 * shrunk : 26.f, kListTop) / shrunk;       // away from the fighter
  // What belongs to the world comes first and lies below everything that has its own place on the screen.
  if (!mode.through) numbers(ui, camera, screen, mode);
  if (!mode.through && !own.eyes.exists() && mode.watching < 0 && me.act != Act::Dead && !world.matchOver()) blows(ui, camera, screen, me);
  edge_.clear();
  if (me.bay != Bay::Choosing && me.bay != Bay::Placing && mode.watching < 0 && !world.matchOver())
    finds(ui, camera, screen, world, me, content.kits[size_t(me.def)].get(), rows.empty() ? Box{} : Box{rows.front().pos * shrunk, glm::vec2(rows.front().size.x, rows.back().bottom() + kHide - rows.front().pos.y) * shrunk});
  if (!mode.through && mode.watching < 0 && !world.matchOver() && me.act != Act::Dead) marks(ui, camera, screen, world, me, mode);
  ui.layer();
  const Fighter& other = world.fighters()[size_t(more ? player : 1 - player)];       // in a duel their items are up there
  if (mode.cameras > 0 && !mode.moves && mode.replay.empty()) monitor(ui, mode, more ? 122.f : mode.versus && std::any_of(std::begin(other.items), std::end(other.items), [](uint8_t i) { return i > 0; }) ? 126.f : 98.f);
  std::vector<Spot> spots;
  if (Bay bay = me.bay; bay == Bay::Choosing || bay == Bay::Placing) { hangar_view::draw(ui, content, world, me, time_); if (mode.versus) clock(ui, world, mode.stage); return; }
  if (mode.watching >= 0 && !world.matchOver()) watching(ui, content, roster, world, player, mode);
  else if (!world.matchOver() && !(me.act == Act::Dead && more && mode.recap && mode.recap->there && !mode.scores)) {      // what it was is told in that place then
    ui.alpha = 1 - (me.health < .35f * world.most(me) ? .22f : .5f) * mode.under;      // so that nobody can hide behind it
    if (lies_.about(me.id)) abilities(ui, content, world, lies_.told(world, me), mode, spots);
    else abilities(ui, content, world, me, mode, spots);
    if (world.swarms(me) && me.act != Act::Dead) swarm(ui, world, me);
    ui.alpha = 1;
    if (me.scripting > 0 && me.act != Act::Dead && !mode.scores) court_view::draw(ui, content, world, me, time_, mode.pointer, more && me.scriptFor >= 0 ? mode.name(me.scriptFor) : std::string());
    const bool says = (own.clock.exists() || me.bay == Bay::Later) && time(ui, world, me);
    says_ = says || (world.swarms(me) && (me.bay == Bay::Gone || me.posting > 0));
    if (!says) report(ui, content, roster, world, player);
  }
  if (!mode.replay.empty()) { replay(ui, mode); return; }
  if (!world.matchOver() && !mode.through && mode.versus) haven(ui, world, me);
  if (!world.matchOver() && !mode.through && !mode.moves) chart(ui, content, world, me, mode);       // the list of abilities needs its place
  const float cx = ui.room.x / 2;
  if (mode.versus && more) crowd(ui, content, roster, world, player, mode);
  else if (mode.versus) score(ui, content, roster, world, player, mode);
  else if (!mode.practice) {
    ui.shade({{0, 0}, {ui.room.x, 110}}, {0, 0, 0, .5f}, {0, 0, 0, 0}, {0, 1});
    ui.text({cx, 32}, "TRAINING", {27, kBone, kTitle, .16f, 1});
    ui.rule({cx, 52}, 300, kBrass);
  }
  if (mode.online) ui.text({ui.room.x - 14, 18}, std::to_string(mode.ping) + " ms", {16, mode.ping < 90 ? kDim : mode.ping < 170 ? kBrass : kBad, kNarrow, .03f, 2});
  const float charted = content.chart < 0 ? 0.f : chartWide(ui) * content.arena.half.y / content.arena.half.x + 24;
  const auto below = [&](const std::vector<std::pair<std::string, std::string>>& list, float up = 0) {          // in the corner that no hand of cards needs
    const float wide = hintsWidth(list);
    const glm::vec2 right(own.deck.exists() ? 26 + wide : ui.room.x - 26, ui.room.y - 28 - up - (own.deck.exists() ? charted : 0.f));
    ui.rect({{right.x - wide - 10, right.y - 17}, {wide + 20, 34}}, with(kInk, .66f), 3);
    hints(ui, right, list);
  };
  const float aside = own.eyes.exists() ? 226.f : 0.f;         // its weapons are in that corner
  if (own.eyes.exists() && world.round() <= 1 && !mode.moves) below({{"Sights", "Sights"}, {controllerPrompts() ? "RMB" : "R", "Reload"}}, aside + (!mode.online && world.roundsToWin() == 0 ? 68.f : 34.f));
  if (!mode.online && world.roundsToWin() == 0) below({{"PgUp", "Fighter"}, {"PgDn", "Opponent"}, {"Tab", mode.versus ? "Dummy" : "Bot"}}, 34 + aside), below({{"B", "Items"}, {"H", mode.moves ? "Hide abilities" : "Abilities"}}, aside);
  else if (!mode.moves && world.round() <= 1 && !(more && mode.recap && mode.recap->there)) below({{"H", "Abilities"}}, own.eyes.exists() ? 226.f : 0.f);
  if (me.gliding() && mode.watching < 0) {
    const std::vector<std::pair<std::string, std::string>> ways = controllerPrompts() ? std::vector<std::pair<std::string, std::string>>{{"WASD", "Steer"}, {"LMB", "Hold to dive"}} : std::vector<std::pair<std::string, std::string>>{{"W", ""}, {"A", ""}, {"S", ""}, {"D", "Steer"}, {"LMB", "Hold to dive"}};
    const float wide = hintsWidth(ways), y = ui.room.y - 226;
    ui.rect({{cx - wide / 2 - 18, y - 21}, {wide + 36, 42}}, {.03f, .03f, .04f, .62f}, 6);
    hints(ui, {cx + wide / 2, y}, ways);
  }
  if (mode.moves && !mode.scores) {
    ui.layer();
    MoveList::draw(list, listed, rows, -1, 0, true);
    const std::vector<std::pair<std::string, std::string>> hide{{"H", "Hide"}};
    const float wide = hintsWidth(hide), y = rows.back().bottom() + 24;
    list.rect({{rows.back().pos.x, y - 16}, {wide + 20, 32}}, {.022f, .023f, .029f, .66f}, 2);
    hints(list, {rows.back().pos.x + 10 + wide, y}, hide);
  }
  for (size_t i = 0; i < fallen_.size(); ++i) {              // the newest at the bottom
    const Fallen& each = fallen_[i];
    const float a = saturate(each.age / .15f) * saturate((kFallenLife - each.age) / .5f), y = 58 + 28 * float(i);
    const Letters l{18, with(each.whoColor, a), kNarrow, .03f, 2, 0}, b{18, with(each.byColor, a), kNarrow, .03f, 2, 0};
    const std::string what = each.by.empty() ? "fell" : "";
    const float right = ui.room.x - 24, who = Ui::width(each.who, l), mid = each.by.empty() ? Ui::width(" fell", l) : 34, w = who + mid + (each.by.empty() ? 0 : Ui::width(each.by, b));
    ui.rect({{right - w - 10, y - 12}, {w + 20, 24}}, with(kInk, .72f * a), 2);
    if (each.by.empty()) ui.text({right, y}, what, {18, with(kDim, a), kNarrow, .03f, 2, 0}), ui.text({right - mid, y}, each.who, l);
    else ui.text({right, y}, each.who, l), ui.sign(Sign::Fang, {right - who - mid / 2, y}, 7, with(kBad, a)), ui.text({right - who - mid, y}, each.by, b);
  }
  if (!mode.scores) banners(ui, content, roster, world, player, mode);
  if (!mode.scores && mode.recap && mode.recap->there && !world.matchOver() && more) {      // where the items were
    const float tall = recap(ui, {0, -9999}, content, roster, world, player, mode);
    recap(ui, {ui.room.x - 26 - kRecapWide / 2, ui.room.y - 28 - tall}, content, roster, world, player, mode);
  }
  if (mode.scores && mode.report && world.roundsToWin() > 0 && !world.matchOver()) scores(ui, content, roster, world, player, mode);
  const auto note = [&](const std::string& line, float y) {
    const Letters l{21, kGlow, kNarrow, .05f, 1, 0};
    const float w = Ui::width(line, l) + 56;
    ui.rect({{cx - w / 2, y - 21}, {w, 42}}, with(kInk, .88f), 2);
    ui.rule({cx, y - 21}, w * .8f, kBrass);
    ui.text({cx, y}, line, l);
  };
  if (mode.scores) return;
  if (mode.moves) drawMoveDetails(list, content, listed, rows, mode.pointer, &world, &me);
  hovered(ui, content, roster, world, me, spots, mode.pointer);
  if (!mode.loading.empty()) note("Loading " + mode.loading, 122);
  if (mode.waiting > .4f) note("Waiting for " + mode.whom, ui.room.y * .5f - 110);
}

// The last seconds once more, under a dark edge like that of a film, so that nobody takes it for the fight itself.
void Hud::replay(Ui& ui, const HudMode& mode) const {
  const float cx = ui.room.x / 2, tall = 74 * ease(time_ / .25f);
  ui.layer();
  ui.rect({{0, 0}, {ui.room.x, tall}}, with(kInk, .94f)), ui.rect({{0, tall}, {ui.room.x, 1}}, with(kBrass, .5f));
  ui.text({cx, tall - 46}, "REPLAY", {30, kBone, kTitle, .22f, 1, 0});
  ui.text({cx, tall - 18}, mode.replay, {18, kBrass, kNarrow, .06f, 1, 0});
  hints(ui, {ui.room.x - 26, tall - 37}, {{"=Space", "Skip"}});
}

void drawSoundOff(FrameScene& s, glm::vec2 screen) { Ui ui(s, screen, uiScale(screen)); ui.text({ui.room.x - 14, 38}, controllerPrompts() ? "Sound off" : "Sound off (M)", {15, kDim, kNarrow, .03f, 2}); }
void drawNote(FrameScene& s, glm::vec2 screen, const std::string& line) {
  if (line.empty()) return;
  s.layer();
  Ui ui(s, screen, uiScale(screen));
  const Letters l{17, kBone, kNarrow, .04f, 0, 0};
  const Box b{{(ui.room.x - Ui::width(line, l) - 48) / 2, 104}, {Ui::width(line, l) + 48, 36}};
  ui.rect(b, with(kInk, .86f), 2);
  ui.frame(b, with(kBone, .15f), 1, 2);
  ui.sign(Sign::Fang, {b.pos.x + 18, b.mid().y}, 7, kBrass);
  ui.text({b.pos.x + 34, b.mid().y}, line, l);
}
void drawStats(FrameScene& s, glm::vec2 screen, const std::string& words, bool copied) {
  Ui ui(s, screen, uiScale(screen));
  const std::string all = words + (copied ? "\nCopied. Paste it wherever you like" : "\nF4 copies this text");
  std::vector<std::string> lines;
  for (size_t from = 0; from < all.size();) { const size_t to = std::min(all.find('\n', from), all.size()); lines.push_back(all.substr(from, to - from)); from = to + 1; }
  const auto style = [&](size_t i) { return i == 0 ? Letters{21, kBone, kNarrow, .02f} : Letters{14, i + 1 == lines.size() ? kGlow : kBone, kNarrow, .02f, 0, .9f}; };
  float wide = 0;
  for (size_t i = 0; i < lines.size(); ++i) wide = std::max(wide, Ui::width(lines[i], style(i)));
  constexpr float kTop = 78;                 // below the health bars
  ui.rect({{8, kTop + 6}, {wide + 22, 20 + 19 * float(lines.size())}}, with(kInk, .72f), 3);
  for (size_t i = 0; i < lines.size(); ++i) ui.text({18, kTop + (i ? 25 + 19 * float(i) : 22)}, lines[i], style(i));
}
}
