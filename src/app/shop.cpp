#include "shop.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "content.h"
#include "hud.h"
#include "input.h"
#include "mathx.h"
#include "pages.h"
namespace vor {
using namespace tone;
const char* const kItemKeyNames[kItemKeys] = {"Z", "X", "C"};
namespace {
constexpr float kIcon = 76, kRow = 122, kLeft = 118, kTop = 218, kRight = 1200;
constexpr float kArrive = .5f;                  // seconds until the ready button counts, so that nobody presses it with the last move of a fight
std::string percent(float v) { char t[24]; std::snprintf(t, sizeof t, "%g%%", double(std::round(std::abs(v) * 1000) / 10)); return t; }
std::string plain(float v) { char t[24]; std::snprintf(t, sizeof t, "%g", double(std::round(std::abs(v) * 10) / 10)); return t; }
}

std::string goldText(int v) { std::string s = std::to_string(v); if (s.size() > 3) s.insert(s.size() - 3, ","); return s; }
const char* tierName(int tier) { constexpr const char* kNames[] = {"", "I", "II", "III", "IV", "V"}; return kNames[std::clamp(tier, 0, kFused)]; }

std::vector<std::string> statLines(const Stats& s, bool one) {
  std::vector<std::string> all;
  const auto more = [&](float v, const char* what) { if (v != 0) all.push_back((v > 0 ? "+" : "-") + percent(v) + " " + what); };
  const auto less = [&](float v, const char* what) { if (v != 0) all.push_back((v > 0 ? "-" : "+") + percent(v) + " " + what); };
  const auto typed = [&](const float (&v)[kDamageTypes], auto&& tell, const char* both, const char* physical, const char* magical) {
    if (v[0] == v[1]) tell(v[0], both);
    else tell(v[0], physical), tell(v[1], magical);
  };
  if (s.health != 0) all.push_back((s.health > 0 ? "+" : "-") + plain(s.health) + " health");
  more(s.vigor, "max health");
  if (s.regen != 0) all.push_back("+" + plain(s.regen) + " health per second");
  typed(s.damage, more, "damage", "physical damage", "magical damage");
  more(s.rate, "attack speed");
  more(s.ammo, "max ammo");
  typed(s.resist, less, "damage taken", "physical damage taken", "magical damage taken");
  typed(s.leech, [&](float v, const char* what) { if (v > 0) all.push_back(percent(v) + " of " + what + " comes back as health"); }, "damage dealt", "physical damage dealt", "magical damage dealt");
  more(s.speed, "run speed");
  less(s.cooldown, one ? "cooldown" : "ability cooldowns"), less(s.dash, "dash cooldown"), less(s.items, "item cooldowns");
  more(s.effects, one ? "duration of its effects" : "duration of effects you cause");
  more(s.abilities, one ? "duration of what it makes" : "duration of shields, fire, traps, creatures and forms");
  more(s.size, one ? "size" : "ability size"), more(s.range, one ? "range" : "ability range");
  less(s.tough, "duration of effects on you");
  more(s.mend, "healing received");
  more(s.monsters, "damage to monsters, wild ones and those that opponents call");
  return all;
}
Stats boonsOf(const World& w, const Fighter& f) {
  Fighter bare = f;
  std::fill(std::begin(bare.items), std::end(bare.items), uint8_t(0));
  return w.stats(bare);
}
std::vector<std::string> giftLines(const ItemDef& d) {
  std::vector<std::string> all = statLines(d.gift, true);
  if (d.twice) all.insert(all.begin(), "Goes off twice");
  return all;
}
std::string powerLine(const ItemDef& d, float wait) {
  if (d.trick.kind == Trick::Egg) return "Active, used up by hatching";
  if (d.power.when == When::Key) return "Active, " + plain(wait) + " s cooldown";
  if (d.imbue) return d.power.exists() && d.power.cooldown > 1 ? "Imbue, " + plain(wait) + " s cooldown" : "Imbue";
  if (d.trick.kind == Trick::Moths || !d.power.exists()) return "Passive";
  return d.power.when == When::Fatal ? "Passive, once a round" : "Passive, " + plain(wait) + " s cooldown";
}
void drawItem(Ui& ui, const Content& content, int item, Box b, float tone, bool lit) {
  const int tier = content.shop.items[size_t(item)].tier;
  const glm::vec4 edge(rarityColor(tier), 1);
  if (lit) ui.soft(b, with(kBrass, .45f), 12, 4);
  ui.rect(b.grown(2), with(kInk, .92f), 5);
  ui.picture(content.items[size_t(item)], b, {tone, tone, tone, 1}, 4);
  ui.frame(b, lit ? kGlow : with(edge, .35f + .5f * tone), lit ? 2.f : 1.5f, 4);
}

Box ShopPage::slot(int place) { return {{118 + float(place) * 84, 734}, {70, 70}}; }
Box ShopPage::done() { return {{1236, 734}, {304, 70}}; }
Box ShopPage::tabBox(int tab) {
  constexpr float kWide = 168, kGap = 6, kApart = 20;      // the groups stand a little apart from the pages about builds
  return {{74 + float(tab) * (kWide + kGap) + (tab >= Groups ? kApart : 0) + (tab >= Fusions ? kApart : 0), 146}, {kWide, 46}};
}
int ShopPage::widest(const ShopDef& s, int group) {
  int count[kTiers]{}, most = 1;
  for (const ItemDef& d : s.items) if (d.group == group && d.tier <= kTiers) most = std::max(most, ++count[d.tier - 1]);
  return most;
}
static float groupPitch(int most) { return std::min(135.f, (kRight - kLeft) / float(most)); }
// One row for each tier.
std::vector<ShopPage::Tile> ShopPage::groupTiles(const ShopDef& s, int group) {
  const float pitch = groupPitch(widest(s, group)), size = std::min(kIcon, pitch - 8);
  std::vector<Tile> all;
  int at[kTiers]{};
  for (size_t i = 0; i < s.items.size(); ++i)
    if (const ItemDef& d = s.items[i]; d.group == group && d.tier <= kTiers) all.push_back({int(i), {{kLeft + (pitch - size) / 2 + pitch * float(at[d.tier - 1]++), kTop + kRow * float(d.tier - 1)}, {size, size}}, {}});
  return all;
}

bool ShopPage::affords(const World& w, const Fighter& f) {
  for (size_t i = 0; i < w.shop().items.size(); ++i) if (w.deal(f, int(i)) == Deal::Fine && w.suits(f, int(i))) return true;
  return false;
}
void ShopPage::buy(const World& w, const Fighter& f, const Builds& builds, int item) {
  const Deal deal = w.deal(f, item);
  if (w.shop().items[size_t(item)].imbue && (deal == Deal::Fine || deal == Deal::Owned)) choose(w, f, builds, item), sound_ = "press";
  else if (deal == Deal::Fine) orders_.push_back(buying(item)), sound_ = "press";
  else denied_ = 0, refused_ = item, sound_ = "deny";
}
void ShopPage::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, const World& w, int me, Builds& builds, float dt) {
  if (w.market() == Market::Draft) return updateDraft(in, pointer, screen, w, me, builds, dt);
  const Fighter& f = w.fighters()[size_t(me)];
  const std::string& who = w.def(f.self).id;
  time_ += dt, denied_ += dt, saidFor_ += dt;
  FrameScene none;
  Ui ui(none, screen, menuScale(screen));
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  pointer_ = (pointer - ui.origin) / ui.k;
  if (tab_ < 0) tab_ = builds.of(who).empty() ? Recommended : Mine;
  if (binding_ >= 0) {
    letGo();
    const int own = w.placeOf(f, binding_), to = updateImbue(in, pointer, ui, w, f, dt);
    if (to <= 0) return;
    const int place = own >= 0 ? own : w.placeFor(f, binding_);
    if (own < 0 && w.deal(f, binding_) == Deal::Fine) orders_.push_back(buying(binding_));
    if (place >= 0) orders_.push_back(imbuing(place, to));
    binding_ = -1, sound_ = "press";
    return;
  }
  if (sheet_ != Sheet::None) return updateSheet(in, pointer, ui, w, f, builds, dt);
  const int turn = int(in.keyPressed(GLFW_KEY_E) || in.padPressed(Pad::RB)) - int(in.keyPressed(GLFW_KEY_Q) || in.padPressed(Pad::LB));
  if (turn && held_ < 0) tab_ = (tab_ + turn + kTabs) % kTabs, focus_ = {}, sound_ = "page";
  std::vector<Choice> list;
  listChoices(list, ui, w, f, builds);
  for (int i = 0; i < kItems; ++i) list.push_back({kPlaces + i, pixels(ui, slot(i).grown(4)), f.items[i] > 0});
  list.push_back({kReady, pixels(ui, done()), true});
  for (int t = 0; t < kTabs; ++t) if (const Box b = pixels(ui, tabBox(t)); b.has(pointer) || focus_.on == kTab + t) list.push_back({kTab + t, b, true});      // for the pointer; keys and controllers have Q and E, and shouldn't end up here on their way
  if (held_ >= 0) return holds(in, ui, w, f, builds);
  const Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  if (did.moved) sound_ = "move";
  if (did.pressed == kReady || (in.readied() && time_ > kArrive)) {
    if (w.market() == Market::Open) left_ = true;
    else if (!f.done && !warned_ && affords(w, f)) { warned_ = true, sound_ = "deny"; return; }      // once, so that nobody goes without items by mistake
    else orders_.push_back(f.done ? kNotDone : kDone);
    sound_ = "lock";
    return;
  }
  if (did.pressed >= kPlaces && did.pressed < kPlaces + kItems) orders_.push_back(selling(did.pressed - kPlaces)), sound_ = "back";
  else if (did.pressed >= kTab && did.pressed < kTab + kTabs) tab_ = did.pressed - kTab, sound_ = "page";
  else if (did.pressed >= 0 && changing() && in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT) && itemAt(did.pressed, w, f, builds) >= 0)      // it may be the start of a drag
    held_ = itemAt(did.pressed, w, f, builds), from_ = did.pressed >= kPlanned ? did.pressed - kPlanned : -1, grabbed_ = pointer_;
  else if (did.pressed >= 0 && orders_.empty()) pressed(did.pressed, w, f, builds);
  if (sheet_ != Sheet::None) return;
  // Into the build or out of it, from any page, while it is being changed
  int about = editing_ && (in.keyPressed(GLFW_KEY_F) || in.padPressed(Pad::X)) ? focus_.on : -1;
  if (editing_ && in.buttonPressed(GLFW_MOUSE_BUTTON_RIGHT)) for (const Choice& c : list) if (c.enabled && c.box.has(pointer)) about = c.id;
  if (const int item = itemAt(about, w, f, builds); item >= 0) change(w, f, builds, item);
  if (sheet_ != Sheet::None) return;
  if (const int item = itemAt(focus_.on, w, f, builds); changing() && item >= 0 && focus_.on >= kPlanned) {
    const int by = int(in.keyPressed(GLFW_KEY_X) || in.padPressed(Pad::RT)) - int(in.keyPressed(GLFW_KEY_Z) || in.padPressed(Pad::LT));
    Plan p = builds.of(who);
    if (by) p.shift(item, by), focus_.on = kPlanned + p.number(item), sound_ = "place", builds.set(who, std::move(p));
  }
  if (in.keyDown(GLFW_KEY_LEFT_CONTROL) || in.keyDown(GLFW_KEY_RIGHT_CONTROL)) {
    if (in.keyPressed(GLFW_KEY_C)) copyBuild(w, f, builds);
    if (in.keyPressed(GLFW_KEY_V)) pasteBuild(w, f, builds);
  }
}
uint8_t ShopPage::order() {
  if (last_ != 0 || orders_.empty()) return last_ = 0;               // a nothing in between, so that each one counts
  last_ = orders_.front();
  orders_.pop_front();
  return last_;
}
const char* ShopPage::sound() { const char* s = sound_; sound_ = nullptr; return s; }

float ShopPage::facts(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int item, float y, float bottom, float tight) const {
  const ShopDef& s = w.shop();
  const ItemDef& d = s.items[size_t(item)];
  const float x = 1256, wide = 264, small = 1 - .2f * tight;      // inside the sheet of details()
  const Plan& mine = builds.of(w.def(f.self).id);
  if (const std::string& note = mine.note(item); !note.empty()) {
    const Letters l{16 * small, kGlow, kNarrow, .02f};
    const float high = float(Ui::wrap(note, wide - 26, l).size()) * 21 * small;
    ui.rect({{x, y - 14}, {wide, high + 10}}, with(kBrass, .13f), 3), ui.rect({{x, y - 14}, {3, high + 10}}, kBrass);
    ui.paragraph({x + 14, y + 1}, wide - 26, note, l, 1.3f);
    y += high + 14;
  }
  if (tight < .1f || !d.fuse.exists()) for (const std::string& line : statLines(d.stats)) y += ui.paragraph({x, y}, wide, line, {17 * small, kBone, kNarrow, .02f}, 1.3f) + 3;
  else {                                                     // one after the other instead of one below the other
    std::string all;
    for (const std::string& line : statLines(d.stats)) all += (all.empty() ? "" : ", ") + line;
    if (!all.empty()) y += ui.paragraph({x, y}, wide, all, {17 * small, kBone, kNarrow, .02f}, 1.3f) + 3;
  }
  if (d.imbue) {
    const int own = w.placeOf(f, item);
    const std::string which = own >= 0 && f.imbued[own] ? w.def(f.self).abilities[f.imbued[own]].name : "One ability of your choice";
    ui.text({x, y + 8}, which, {17 * small, kGlow, kNarrow, .04f}), y += 32;
    if (const int slot = suggested(w, f, mine, item); slot > 0 && !(own >= 0 && int(f.imbued[own]) == slot)) ui.text({x + 12, y + 3}, Ui::fit("Your build: " + w.def(f.self).abilities[slot].name, wide - 12, {16 * small, kBrass, kNarrow, .03f}), {16 * small, kBrass, kNarrow, .03f}), y += 26;
    for (const std::string& line : giftLines(d)) y += ui.paragraph({x + 12, y}, wide - 12, line, {17 * small, kBone, kNarrow, .02f}, 1.3f) + 3;
  }
  if (!w.suits(f, item)) y += 6 + ui.paragraph({x, y + 6}, wide, w.def(f.self).name + (d.imbue ? " has no ability that gains from it." : d.stats.monsters > 0 ? " has no monsters to hunt here." : " needs no ammo."), {16 * small, kBad, kNarrow, .02f}, 1.3f);
  if (!d.about.empty()) {
    y += 8;
    ui.line({x, y - 4}, wide, with(kBrass, .6f));
    ui.text({x, y + 14}, powerLine(d, d.power.cooldown * (1 - std::min(.5f, w.stats(f).items))), {17 * small, kGlow, kNarrow, .04f});
    y += 38 * small;
    y += ui.paragraph({x, y}, wide, d.about, {16 * small, kBone}, 1.4f) + 6;
  }
  if (!d.best.empty()) y += 6 + ui.paragraph({x, y + 6}, wide, "Best " + d.best + ".", {16 * small, kGood, kNarrow, .03f}, 1.3f) + 4;
  const auto kin = [&](const char* what, int other) {
    y += 8;
    const Box b{{x, y}, {34, 34}};
    drawItem(ui, content, other, b, w.placeOf(f, other) >= 0 ? 1.f : .7f);
    ui.text({x + 46, y + 8}, what, {14 * small, kDim, kNarrow, .05f});
    ui.text({x + 46, y + 25}, s.items[size_t(other)].name, {17 * small, kBone, kNarrow, .02f});
    y += 36;
  };
  if (d.fuse.exists()) y = detailFusion(ui, content, w, f, item, x, y, wide, tight);
  for (const int i : s.fused) if (const std::vector<int>& parts = s.items[size_t(i)].fuse.parts; std::find(parts.begin(), parts.end(), item) != parts.end() && w.suits(f, i)) kin("Fuses into", i);
  if (d.part >= 0) kin("Built from", d.part);
  for (size_t i = 0; i < s.items.size(); ++i) if (s.items[i].part == item && y < bottom - 130) kin("Builds into", int(i));
  return y;
}
void ShopPage::details(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int item, int place, bool plans) const {
  const Box sheet{{1236, 118}, {304, 586}};
  panel(ui, sheet);
  const float x = sheet.pos.x + 20, wide = sheet.size.x - 40;
  float y = sheet.pos.y + 22;
  if (item < 0) {
    ui.text({x, y + 8}, changing() ? "Changing your build" : "Your items", {24, kBone, kNarrow, .04f});
    y += 42;
    if (changing()) {
      for (const char* each : {"Choose an item below to put it into the category with the bright plus sign.",
                               controllerPrompts() ? "LT and RT move the item you are on, also into the next category." : "Drag items to change their order or their category. A right click takes one out.",
                               "Choose an item in your build to write a note on it, and to say which ability an imbue item is for.",
                               "Choose the name of a category to rename, move or delete it, or to make it optional."}) y += ui.paragraph({x, y}, wide, each, {16, kDim}) + 16;
      return;
    }
    for (const char* each : {"Choose an item to buy it. You can carry six, and up to three of them active, each with a key of its own.",
                             "Some are built from a cheaper one. Then you only pay the difference, and it takes the place of the old one.",
                             "Choose one of your own to sell it. What you bought just now brings back all of its gold.",
                             "Tier V is never for sale. Carry what a fusion asks for and do its quest, then it becomes one item here."}) y += ui.paragraph({x, y}, wide, each, {15, kDim}) + 11;
    ui.sign(Sign::Slash, {x + 8, y + 9}, 8, kGlow);
    ui.paragraph({x + 26, y}, wide - 26, "These have a rule of their own.", {16, kDim}), y += 40;
    ui.text({x, y}, "IMBUE", {14, kGlow, kNarrow, .06f});
    ui.paragraph({x, y + 24}, wide, "These change one ability of yours. You choose which when you buy one, and can change it here before each round.", {16, kDim});
    return;
  }
  const ShopDef& s = w.shop();
  const ItemDef& d = s.items[size_t(item)];
  const glm::vec4 tier(rarityColor(d.tier), 1);
  drawItem(ui, content, item, {{x, y}, {78, 78}}, 1);
  Letters name{25, kBone, kNarrow, .02f};
  const std::vector<std::string> lines = Ui::wrap(d.name, wide - 92, name);
  for (size_t i = 0; i < lines.size(); ++i) ui.text({x + 92, y + 14 + float(i) * 26}, lines[i], name);
  ui.text({x + 92, y + 16 + float(lines.size()) * 26}, "Tier " + std::string(tierName(d.tier)), {17, tier, kNarrow, .05f});
  ui.text({x + 146, y + 16 + float(lines.size()) * 26}, kGroupNames[d.group], {17, kGroupColors[d.group], kNarrow, .05f});
  y += 104;
  const float foot = sheet.bottom() - 44;
  // Fused items have a lot to tell, so the letters get smaller if it wouldn't end above the foot.
  float tight = 0;
  for (FrameScene none; tight < 1; tight += .2f) { Ui probe(none, {1600, 900}, 1); if (facts(probe, content, w, f, builds, item, y, sheet.bottom(), tight) <= foot - 30) break; }
  facts(ui, content, w, f, builds, item, y, sheet.bottom(), std::min(tight, 1.f));
  const Plan& mine = builds.of(w.def(f.self).id);
  // What a click would do
  ui.line({x, foot - 26}, wide, with(kBone, .2f));
  if (place >= 0) {
    const int brood = w.brood(f, place);
    ui.text({x, foot}, brood > 0 ? "Hatch" : "Sell", {19, kBone, kNarrow, .03f});
    if (brood > 0) ui.text({x, foot + 23}, brood == 1 ? "and one lasting bonus" : "and " + std::to_string(brood) + " lasting bonuses", {15, kDim, kNarrow, .03f});
    if (w.market() != Market::Open) ui.text({x + wide, foot}, "+" + goldText(f.worth[place]), {24, kGlow, kNarrow, .02f, 2});
    return;
  }
  const int planned = mine.number(item);
  if (changing() && focus_.on >= kPlanned) { ui.text({x, foot}, d.imbue && w.suits(f, item) ? "Choose the ability, or write a note" : mine.note(item).empty() ? "Write a note on it" : "Change the note", {19, kGood, kNarrow, .03f}); return; }
  if (plans) { ui.text({x, foot}, planned >= 0 ? "Take out of your build" : "Add to your build", {19, planned >= 0 ? kDim : kGood, kNarrow, .03f}); return; }
  if (const Plan::Place at = mine.find(item); at.there()) ui.text({x, foot + 24}, mine.categories[size_t(at.category)].optional ? "Optional in your build" : "Number " + std::to_string(planned + 1) + " in your build", {15, kDim, kNarrow, .03f});
  else if (const int whole = wanted(w, f, mine, item); whole >= 0) ui.text({x, foot + 24}, Ui::fit("For " + s.items[size_t(whole)].name + " in your build", wide - 90, {15, kDim, kNarrow, .03f}), {15, glm::vec4(rarityColor(kFused), 1), kNarrow, .03f});
  if (const int first = fewest(w, f, item); first != item && tab_ == Mine && focus_.on >= kPlanned && focus_.on < kName) {      // a click gets what it lacks
    const Deal deal = w.deal(f, first);
    const bool refused = refused_ == first && denied_ < .6f;
    const Letters l{19, deal == Deal::Fine ? kGood : kBad, kNarrow, .03f};
    const float shake = refused ? 5 * std::sin(denied_ * 50) * (1 - denied_ / .6f) : 0.f;
    ui.text({x + shake, foot}, Ui::fit((deal == Deal::Full ? "No room for " : deal == Deal::Keys ? "No key left for " : "Buy ") + s.items[size_t(first)].name, wide - 70, l), l);
    ui.text({x + wide, foot}, goldText(w.price(f, first)), {24, w.price(f, first) <= f.gold ? kGlow : kBad, kNarrow, .02f, 2});
    return;
  }
  const Deal deal = w.deal(f, item);
  const int price = w.price(f, item);
  const bool fuses = w.fuses(item);
  const char* why = deal == Deal::Parts ? "Something is missing" : deal == Deal::Quest ? "The quest isn't done yet" : fuses && deal == Deal::Fine ? "Fuse them" : fuses && deal == Deal::Closed ? "Only before a round" : deal == Deal::Useless ? "Nothing to imbue" : deal == Deal::Owned ? d.imbue ? "Change the ability" : "You have it" : deal == Deal::Keys ? "Only three items with a key" : deal == Deal::Full ? "No room, sell something first" : deal == Deal::Poor ? "Not enough gold" : deal == Deal::Closed ? "The shop is closed" : "Buy";
  const bool refused = refused_ == item && denied_ < .6f;
  ui.text({x + (refused ? 5 * std::sin(denied_ * 50) * (1 - denied_ / .6f) : 0.f), foot}, why, {19, deal == Deal::Fine || (deal == Deal::Owned && d.imbue) ? kGood : deal == Deal::Owned ? kDim : kBad, kNarrow, .03f});
  if (deal != Deal::Owned && w.market() != Market::Open && !fuses) {
    ui.text({x + wide, foot}, goldText(price), {24, price <= f.gold ? kGlow : kBad, kNarrow, .02f, 2});
    if (const int full = s.price[d.tier - 1]; price < full) ui.text({x + wide, foot + 24}, "instead of " + goldText(full), {15, kDim, kNarrow, .03f, 2});
  }
}

void ShopPage::drawOwn(Ui& ui, const Content& content, const World& w, const Fighter& f) const {
  int key = 0;
  for (int i = 0; i < kItems; ++i) {
    const Box b = slot(i);
    const ItemDef* d = w.item(f, i);
    if (!d) { ui.rect(b, {.05f, .052f, .062f, .8f}, 4), ui.frame(b, with(kBone, .14f), 1, 4); continue; }
    drawItem(ui, content, f.items[i] - 1, b, 1, focus_.on == kPlaces + i);
    if (d->power.when == When::Key && key < kItemKeys) ui.key({b.pos.x + 4, b.bottom() - 14}, kItemKeyNames[key++], 21);
    if (d->imbue && f.imbued[i]) ui.key({b.pos.x + 4, b.bottom() - 14}, keyOf(w.def(f.self), f.imbued[i]), 21);
  }
}

void ShopPage::drawTabs(Ui& ui) const {
  constexpr const char* kNames[] = {"Recommended", "My build"};
  for (int t = 0; t < kTabs; ++t) {
    const Box b = tabBox(t);
    const bool open = tab_ == t || (tab_ < 0 && t == 0), on = focus_.on == kTab + t;
    const glm::vec4 color = t == Fusions ? glm::vec4(rarityColor(kFused), 1) : t >= Groups ? kGroupColors[t - Groups] : kBrass;
    if (open) ui.shade(b, with(color, .30f), with(color, .06f), {0, 1}, 3);
    else ui.rect(b, {.055f, .057f, .068f, on ? .95f : .70f}, 3);
    ui.frame(b, open ? with(color, .9f) : with(kBone, on ? .45f : .14f), 1, 3);
    if (open) ui.rect({{b.pos.x, b.bottom() - 3}, {b.size.x, 3}}, color);
    ui.text(b.mid(), t == Fusions ? "Fusions" : t >= Groups ? kGroupNames[t - Groups] : t == Mine && editing_ ? "My build, editing" : kNames[t], {22, open || on ? kBone : kDim, kNarrow, .06f, 1, 0});
  }
  const float y = tabBox(0).mid().y, end = tabBox(kTabs - 1).right() + 12;
  if (controllerPrompts()) ui.knob({64 - Ui::knobWidth(Knob::LB, 25), y}, Knob::LB, 25), ui.knob({end, y}, Knob::RB, 25);
  else ui.key({64 - Ui::keyWidth("=Q", 25), y}, "=Q", 25), ui.key({end, y}, "=E", 25);
}
void ShopPage::drawMarks(Ui& ui, const World& w, const Fighter& f, const Builds& builds, int item, Box b, bool kin) const {
  const ItemDef& d = w.shop().items[size_t(item)];
  if (kin) ui.frame(b.grown(4), with(kGlow, .55f + .25f * std::sin(time_ * 6)), 2, 6);
  const std::string& who = w.def(f.self).id;
  const glm::vec2 corner(b.right() - 7.5f, b.pos.y + 7.5f);
  const auto disc = [&](float r, glm::vec4 color) { ui.rect({corner - r, glm::vec2(2 * r)}, color, r); };
  if (w.placeOf(f, item) >= 0) disc(12.5f, kInk), disc(10.5f, kGood), ui.sign(Sign::Check, corner, 8, kInk);
  else if (const Plan::Place at = builds.of(who).find(item); at.there()) {
    const bool next = nextOf(w, f, builds.of(who)).item == item, optional = builds.of(who).categories[size_t(at.category)].optional;
    disc(12.5f, kInk), disc(10.5f, next ? kGlow : kSlate);
    if (!next) ui.frame({corner - 10.5f, glm::vec2(21)}, with(kBrass, .8f), 1, 10.5f);
    if (optional) ui.rect({corner - 2.5f, glm::vec2(5)}, kBrass, 2.5f);
    else ui.text(corner, std::to_string(builds.of(who).number(item) + 1), {14, next ? kInk : kBone, kNarrow, 0, 1, 0});
  } else if (const int whole = wanted(w, f, builds.of(who), item); whole >= 0) {      // it goes into something of the build, and has the number of that
    const bool next = nextOf(w, f, builds.of(who)).item == item;
    const glm::vec4 ember(rarityColor(kFused), 1);
    disc(12.5f, kInk), disc(10.5f, next ? kGlow : kSlate), ui.frame({corner - 10.5f, glm::vec2(21)}, ember, 2, 10.5f);
    if (builds.of(who).categories[size_t(builds.of(who).find(whole).category)].optional) ui.rect({corner - 2.5f, glm::vec2(5)}, ember, 2.5f);
    else ui.text(corner, std::to_string(builds.of(who).number(whole) + 1), {14, next ? kInk : ember, kNarrow, 0, 1, 0});
  }
  if (d.power.when == When::Key || d.imbue) ui.rect({{b.pos.x + 3, b.bottom() - 17}, {38, 14}}, with(kInk, .85f), 2), ui.text({b.pos.x + 22, b.bottom() - 10}, d.imbue ? "IMBUE" : "ACTIVE", {11, kGlow, kNarrow, .06f, 1, 0});
  if (d.trick.kind != Trick::None) ui.sign(Sign::Slash, b.pos + glm::vec2(10), 8, kInk), ui.sign(Sign::Slash, b.pos + glm::vec2(10), 6, kGlow);
}
bool ShopPage::related(const ShopDef& s, int item, int looked) {
  const auto goes = [&](int part, int into) { const std::vector<int>& all = s.items[size_t(into)].fuse.parts; return std::find(all.begin(), all.end(), part) != all.end(); };
  return looked >= 0 && (goes(item, looked) || goes(looked, item) || s.items[size_t(looked)].part == item || s.items[size_t(item)].part == looked);
}
void ShopPage::drawGroup(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  for (int t = 0; t < kTiers; ++t) {
    const float y = kTop + kRow * float(t);
    ui.rect({{40, y - 8}, {kRight - 40, kRow - 6}}, {.055f, .057f, .068f, t % 2 ? .28f : .50f}, 3);
    ui.text({76, y + 26}, tierName(t + 1), {32, glm::vec4(rarityColor(t + 1), 1), kTitle, .04f, 1});
    if (w.market() != Market::Open) ui.text({76, y + 58}, goldText(s.price[t]), {18, s.price[t] <= f.gold ? kGlow : kDim, kNarrow, .02f, 1});
  }
  const float room = groupPitch(widest(s, tab_ - Groups)) - 7;
  for (const Tile& tile : groupTiles(s, tab_ - Groups)) {
    const Deal deal = w.deal(f, tile.item);
    const bool bright = deal == Deal::Fine || deal == Deal::Owned;
    drawItem(ui, content, tile.item, tile.box, bright ? 1.f : .38f, focus_.on == tile.item);
    drawMarks(ui, w, f, builds, tile.item, tile.box, related(s, tile.item, looked));
    Letters l{17, bright ? kBone : kFaint, kNarrow, .0f, 1};
    const std::string& name = s.items[size_t(tile.item)].name;
    l.size *= std::min(1.f, room / Ui::width(name, l));
    ui.text({tile.box.mid().x, tile.box.bottom() + 18}, name, l);
  }
}

void ShopPage::draw(FrameScene& scene, glm::vec2 screen, const Content& content, const Roster& roster, const World& w, int me, const Builds& builds, const std::vector<std::string>& names) const {
  if (w.market() == Market::Draft) return drawDraft(scene, screen, content, roster, w, me, names);
  const Fighter& f = w.fighters()[size_t(me)];
  const bool free = w.market() == Market::Open;
  Ui ui(scene, screen, menuScale(screen));
  ui.layer();
  ui.rect({{0, 0}, ui.room}, {.012f, .013f, .017f, .86f});
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  ui.shade({{0, 0}, {1600, 150}}, {0, 0, 0, .4f}, {0, 0, 0, 0}, {0, 1});
  heading(ui, {60, 88}, free ? "Items" : "The shop", free ? "Training, everything is free" : "Before round " + std::to_string(w.round()));
  if (!free) {
    const float right = 1540;
    const std::string have = goldText(f.gold);
    const float width = ui.text({right, 78}, have, {52, kGlow, kNarrow, .02f, 2});
    ui.sign(Sign::Disc, {right - width - 24, 78}, 13, kBrass), ui.sign(Sign::Disc, {right - width - 24, 78}, 8, kGlow);
    ui.text({right - width - 50, 78}, "Gold", {20, kDim, kNarrow, .08f, 2});
    if (const float limit = w.shopTime(); limit > 0) {
      const float left = std::max(0.f, limit - w.phaseTime());
      ui.text({800, 72}, std::to_string(int(std::ceil(left))), {52, left < 10 ? glm::mix(kBone, kBad, .7f) : kBone, kNarrow, 0, 1});
      ui.text({800, 106}, "SECONDS LEFT", {14, kDim, kNarrow, .16f, 1});
    }
  }
  const int on = focus_.on, place = on >= kPlaces && on < kPlaces + kItems ? on - kPlaces : -1, looked = held_ >= 0 ? held_ : itemAt(on, w, f, builds);
  drawTabs(ui);
  if (tab_ == Fusions) drawFusions(ui, content, w, f, builds, looked);
  else if (tab_ >= Groups) drawGroup(ui, content, w, f, builds, looked);
  else if (tab_ == Mine) drawMine(ui, content, roster, w, f, builds, looked);
  else drawAdvice(ui, content, w, f, builds, looked);
  // One's own
  ui.text({slot(0).pos.x, 716}, "YOURS", {16, kDim, kNarrow, .16f});
  drawOwn(ui, content, w, f);
  if (const std::vector<std::string> lines = statLines(boonsOf(w, f)); !lines.empty()) {
    std::string all;
    for (const std::string& line : lines) all += (all.empty() ? "" : ", ") + line;
    ui.text({slot(0).pos.x, 820}, "HATCHED", {14, kGlow, kNarrow, .16f});
    ui.paragraph({slot(0).pos.x + 84, 820}, 1000, all, {16, kBone, kNarrow, .02f}, 1.3f);
  }
  drawOthers(ui, content, roster, w, me, names);
  const bool plans = changing() && on >= 0 && on < kPlaces, notes = changing() && on >= kPlanned && looked >= 0, in = looked >= 0 && builds.of(w.def(f.self).id).find(looked).there();
  details(ui, content, w, f, builds, looked, place, plans);
  if (free) primary(ui, done(), "Close", controllerPrompts() ? "" : "or press " + promptName("B"), on == kReady, focus_.lit, time_);
  else if (f.done) button(ui, done(), Ui::fit("Waiting for " + waitsFor(w, me, names), done().size.x - 24, {23, kBone, kNarrow, .06f}), on == kReady, true, focus_.lit);
  else if (warned_ && affords(w, f)) {
    ui.text({done().mid().x, 719}, "You can still buy something", {17, kGlow, kNarrow, .04f, 1, 0});
    primary(ui, done(), "Start anyway", promptName("=R") + " again to start", on == kReady, focus_.lit, time_);
  } else primary(ui, done(), "Ready", "", on == kReady, focus_.lit, time_);
  std::vector<std::pair<std::string, std::string>> ways{{controllerPrompts() ? "Enter" : "LMB", notes ? "Note" : plans ? in ? "Take out" : "Add" : looked >= 0 ? "Buy or sell" : "Choose"}, {"Esc", changing() ? "Done" : free ? "Close" : "Menu"}};
  if (!free) ways.insert(ways.begin(), {"R", f.done ? "Not ready" : "Ready"});
  if (looked >= 0 && editing_ && !plans) ways.insert(ways.begin(), {"RMB", notes ? "Take out" : in ? "Take out of my build" : "Add to my build"});
  if (notes && controllerPrompts()) ways.insert(ways.begin(), {{"Sights", ""}, {"LMB", "Move"}});
  hints(ui, {1540, 852}, ways);
  drawImbue(ui, content, roster, w, f);
  drawSheet(ui, content, roster, w, f);
}
}
