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
constexpr int kPlaces = 1000, kReady = 2000;       // ids of choices, besides the items
constexpr float kPitch = 88, kIcon = 68, kRow = 112, kLeft = 118, kTop = 190, kBetweenGroups = 26;
constexpr const char* kGroups[kItemGroups] = {"Weapon", "Body", "Abilities"};
constexpr float kArrive = .5f;                  // seconds until the ready button counts, so that nobody presses it with the last move of a fight
const glm::vec4 kGroupColors[kItemGroups] = {{.80f, .47f, .34f, 1}, {.58f, .68f, .46f, 1}, {.62f, .60f, .82f, 1}};
std::string gold(int v) { std::string s = std::to_string(v); if (s.size() > 3) s.insert(s.size() - 3, ","); return s; }
std::string percent(float v) { char t[24]; std::snprintf(t, sizeof t, "%g%%", double(std::round(std::abs(v) * 1000) / 10)); return t; }
std::string plain(float v) { char t[24]; std::snprintf(t, sizeof t, "%g", double(std::round(std::abs(v) * 10) / 10)); return t; }
}

const char* tierName(int tier) { constexpr const char* kNames[] = {"", "I", "II", "III", "IV"}; return kNames[std::clamp(tier, 0, kTiers)]; }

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

Box ShopPage::slot(int place) { return {{kLeft + float(place) * 84, 734}, {70, 70}}; }
Box ShopPage::done() { return {{1236, 734}, {304, 70}}; }
namespace {
// Every group is as wide as the tier of it that holds the most items.
struct Columns { float x[kItemGroups]{}, wide[kItemGroups]{}, pitch = 0; };
Columns columns(const ShopDef& s) {
  int widest[kItemGroups]{}, count[kItemGroups][kTiers]{}, sum = 0;
  for (const ItemDef& d : s.items) widest[d.group] = std::max(widest[d.group], ++count[d.group][d.tier - 1]);
  for (int& n : widest) sum += n = std::max(n, 1);
  Columns c;
  c.pitch = (1236 - 36 - kLeft - (kItemGroups - 1) * kBetweenGroups) / float(sum);
  float x = kLeft;
  for (int g = 0; g < kItemGroups; ++g) c.x[g] = x, c.wide[g] = c.pitch * float(widest[g]), x += c.wide[g] + kBetweenGroups;
  return c;
}
}
// One column of boxes for each group and one row for each tier.
std::vector<Box> ShopPage::layout(const ShopDef& s) {
  const Columns all = columns(s);
  const float pitch = std::min(kPitch, all.pitch), size = std::min(kIcon, pitch - 8);
  std::vector<Box> boxes;
  int at[kItemGroups][kTiers]{};
  for (const ItemDef& d : s.items) boxes.push_back({{all.x[d.group] + (pitch - size) / 2 + pitch * float(at[d.group][d.tier - 1]++), kTop + kRow * float(d.tier - 1)}, {size, size}});
  return boxes;
}

void ShopPage::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, const World& w, int me, float dt) {
  if (w.market() == Market::Draft) return updateDraft(in, pointer, screen, w, me, dt);
  const Fighter& f = w.fighters()[size_t(me)];
  time_ += dt, denied_ += dt;
  FrameScene none;
  Ui ui(none, screen, menuScale(screen));
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  if (binding_ >= 0) {
    const int own = w.placeOf(f, binding_), to = updateImbue(in, pointer, ui, w, f, dt);
    if (to <= 0) return;
    const int place = own >= 0 ? own : w.placeFor(f, binding_);
    if (own < 0 && w.deal(f, binding_) == Deal::Fine) orders_.push_back(buying(binding_));
    if (place >= 0) orders_.push_back(imbuing(place, to));
    binding_ = -1, sound_ = "press";
    return;
  }
  std::vector<Choice> list;
  const std::vector<Box> boxes = layout(w.shop());
  for (size_t i = 0; i < boxes.size(); ++i) list.push_back({int(i), pixels(ui, boxes[i].grown(4)), true});
  for (int i = 0; i < kItems; ++i) list.push_back({kPlaces + i, pixels(ui, slot(i).grown(4)), f.items[i] > 0});
  list.push_back({kReady, pixels(ui, done()), true});
  const Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  if (did.moved) sound_ = "move";
  if (did.pressed == kReady || (in.readied() && time_ > kArrive)) {
    if (w.market() == Market::Open) left_ = true;
    else orders_.push_back(f.done ? kNotDone : kDone);
    sound_ = "lock";
  } else if (did.pressed >= kPlaces) {
    orders_.push_back(selling(did.pressed - kPlaces)), sound_ = "back";
  } else if (did.pressed >= 0 && orders_.empty()) {
    const Deal deal = w.deal(f, did.pressed);
    if (w.shop().items[size_t(did.pressed)].imbue && (deal == Deal::Fine || deal == Deal::Owned)) choose(w, f, did.pressed), sound_ = "press";
    else if (deal == Deal::Fine) orders_.push_back(buying(did.pressed)), sound_ = "press";
    else denied_ = 0, refused_ = did.pressed, sound_ = "back";
  }
}
uint8_t ShopPage::order() {
  if (last_ != 0 || orders_.empty()) return last_ = 0;               // a nothing in between, so that each one counts
  last_ = orders_.front();
  orders_.pop_front();
  return last_;
}
const char* ShopPage::sound() { const char* s = sound_; sound_ = nullptr; return s; }

void ShopPage::details(Ui& ui, const Content& content, const World& w, const Fighter& f, int item, int place) const {
  const Box sheet{{1236, 118}, {304, 586}};
  panel(ui, sheet);
  const float x = sheet.pos.x + 20, wide = sheet.size.x - 40;
  float y = sheet.pos.y + 22;
  if (item < 0) {
    ui.text({x, y + 8}, "Your items", {24, kBone, kNarrow, .04f});
    y += 42;
    for (const char* each : {"Choose an item to buy it. You can carry six, and up to three of them active, each with a key of its own.",
                             "Some are built from a cheaper one. Then you only pay the difference, and it takes the place of the old one.",
                             "Choose one of your own to sell it. What you bought just now brings back all of its gold."}) y += ui.paragraph({x, y}, wide, each, {16, kDim}) + 16;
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
  ui.text({x + 146, y + 16 + float(lines.size()) * 26}, kGroups[d.group], {17, kGroupColors[d.group], kNarrow, .05f});
  y += 104;
  for (const std::string& line : statLines(d.stats)) y += ui.paragraph({x, y}, wide, line, {17, kBone, kNarrow, .02f}, 1.3f) + 3;
  if (d.imbue) {
    const int own = w.placeOf(f, item);
    const std::string which = own >= 0 && f.imbued[own] ? w.def(f.self).abilities[f.imbued[own]].name : "One ability of your choice";
    ui.text({x, y + 8}, which, {17, kGlow, kNarrow, .04f}), y += 32;
    for (const std::string& line : giftLines(d)) y += ui.paragraph({x + 12, y}, wide - 12, line, {17, kBone, kNarrow, .02f}, 1.3f) + 3;
  }
  if (!w.suits(f, item)) y += 6 + ui.paragraph({x, y + 6}, wide, w.def(f.self).name + (d.imbue ? " has no ability that gains from it." : d.stats.monsters > 0 ? " has no monsters to hunt here." : " needs no ammo."), {16, kBad, kNarrow, .02f}, 1.3f);
  if (!d.about.empty()) {
    y += 8;
    ui.line({x, y - 4}, wide, with(kBrass, .6f));
    ui.text({x, y + 14}, powerLine(d, d.power.cooldown * (1 - std::min(.5f, w.stats(f).items))), {17, kGlow, kNarrow, .04f});
    y += 38;
    y += ui.paragraph({x, y}, wide, d.about, {16, kBone}, 1.4f) + 6;
  }
  const auto kin = [&](const char* what, int other) {
    y += 8;
    const Box b{{x, y}, {34, 34}};
    drawItem(ui, content, other, b, w.placeOf(f, other) >= 0 ? 1.f : .7f);
    ui.text({x + 46, y + 8}, what, {14, kDim, kNarrow, .05f});
    ui.text({x + 46, y + 25}, s.items[size_t(other)].name, {17, kBone, kNarrow, .02f});
    y += 36;
  };
  if (d.part >= 0) kin("Built from", d.part);
  for (size_t i = 0; i < s.items.size(); ++i) if (s.items[i].part == item && y < sheet.bottom() - 130) kin("Builds into", int(i));
  // What a click would do
  const float foot = sheet.bottom() - 44;
  ui.line({x, foot - 26}, wide, with(kBone, .2f));
  if (place >= 0) {
    const int brood = w.brood(f, place);
    ui.text({x, foot}, brood > 0 ? "Hatch" : "Sell", {19, kBone, kNarrow, .03f});
    if (brood > 0) ui.text({x, foot + 23}, brood == 1 ? "and one lasting bonus" : "and " + std::to_string(brood) + " lasting bonuses", {15, kDim, kNarrow, .03f});
    if (w.market() != Market::Open) ui.text({x + wide, foot}, "+" + gold(f.worth[place]), {24, kGlow, kNarrow, .02f, 2});
    return;
  }
  const Deal deal = w.deal(f, item);
  const int price = w.price(f, item);
  const char* why = deal == Deal::Useless ? "Nothing to imbue" : deal == Deal::Owned ? d.imbue ? "Change the ability" : "You have it" : deal == Deal::Keys ? "Only three items with a key" : deal == Deal::Full ? "No room, sell something first" : deal == Deal::Poor ? "Not enough gold" : deal == Deal::Closed ? "The shop is closed" : "Buy";
  const bool refused = refused_ == item && denied_ < .6f;
  ui.text({x + (refused ? 5 * std::sin(denied_ * 50) * (1 - denied_ / .6f) : 0.f), foot}, why, {19, deal == Deal::Fine || (deal == Deal::Owned && d.imbue) ? kGood : deal == Deal::Owned ? kDim : kBad, kNarrow, .03f});
  if (deal != Deal::Owned && w.market() != Market::Open) {
    ui.text({x + wide, foot}, gold(price), {24, price <= f.gold ? kGlow : kBad, kNarrow, .02f, 2});
    if (const int full = s.price[d.tier - 1]; price < full) ui.text({x + wide, foot + 24}, "instead of " + gold(full), {15, kDim, kNarrow, .03f, 2});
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

void ShopPage::draw(FrameScene& scene, glm::vec2 screen, const Content& content, const Roster& roster, const World& w, int me, const std::vector<std::string>& names) const {
  if (w.market() == Market::Draft) return drawDraft(scene, screen, content, roster, w, me, names);
  const Fighter& f = w.fighters()[size_t(me)];
  const ShopDef& s = w.shop();
  const bool free = w.market() == Market::Open;
  Ui ui(scene, screen, menuScale(screen));
  ui.layer();
  ui.rect({{0, 0}, ui.room}, {.012f, .013f, .017f, .86f});
  ui.origin = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  ui.shade({{0, 0}, {1600, 150}}, {0, 0, 0, .4f}, {0, 0, 0, 0}, {0, 1});
  heading(ui, {kLeft - 58, 88}, free ? "All items" : "The shop", free ? "Training, everything is free" : "Before round " + std::to_string(w.round()));
  if (!free) {
    const float right = 1540;
    const std::string have = gold(f.gold);
    const float width = ui.text({right, 78}, have, {52, kGlow, kNarrow, .02f, 2});
    ui.sign(Sign::Disc, {right - width - 24, 78}, 13, kBrass), ui.sign(Sign::Disc, {right - width - 24, 78}, 8, kGlow);
    ui.text({right - width - 50, 78}, "Gold", {20, kDim, kNarrow, .08f, 2});
    if (const float limit = w.shopTime(); limit > 0) {
      const float left = std::max(0.f, limit - w.phaseTime());
      ui.text({800, 72}, std::to_string(int(std::ceil(left))), {52, left < 10 ? glm::mix(kBone, kBad, .7f) : kBone, kNarrow, 0, 1});
      ui.text({800, 106}, "SECONDS LEFT", {14, kDim, kNarrow, .16f, 1});
    }
  }
  // Everything there is
  const std::vector<Box> boxes = layout(s);
  const int on = focus_.on, looked = on >= 0 && on < int(s.items.size()) ? on : on >= kPlaces && on < kPlaces + kItems && f.items[on - kPlaces] ? f.items[on - kPlaces] - 1 : -1;
  const Columns all = columns(s);
  for (int g = 0; g < kItemGroups; ++g) {
    const float x = all.x[g];
    ui.text({x + 6, kTop - 32}, upper(kGroups[g]), {19, kGroupColors[g], kNarrow, .16f});
    ui.line({x + 6, kTop - 16}, all.wide[g] - 12, with(kGroupColors[g], .55f), 1.5f);
  }
  for (int t = 0; t < kTiers; ++t) {
    const float y = kTop + kRow * float(t);
    ui.rect({{40, y - 8}, {1236 - 36 - 40, kRow - 6}}, {.055f, .057f, .068f, t % 2 ? .28f : .50f}, 3);
    ui.text({76, y + 22}, tierName(t + 1), {30, glm::vec4(rarityColor(t + 1), 1), kTitle, .04f, 1});
    if (!free) ui.text({76, y + 52}, gold(s.price[t]), {17, s.price[t] <= f.gold ? kGlow : kDim, kNarrow, .02f, 1});
  }
  for (size_t i = 0; i < boxes.size(); ++i) {
    const ItemDef& d = s.items[i];
    const Deal deal = w.deal(f, int(i));
    const bool has = deal == Deal::Owned, kin = looked >= 0 && (s.items[size_t(looked)].part == int(i) || d.part == looked);
    const Box& b = boxes[i];
    drawItem(ui, content, int(i), b, deal == Deal::Fine || has ? 1.f : .38f, on == int(i));
    if (kin) ui.frame(b.grown(4), with(kGlow, .55f + .25f * std::sin(time_ * 6)), 2, 6);
    if (has) ui.rect({{b.right() - 20, b.pos.y - 5}, {25, 25}}, kInk, 12), ui.rect({{b.right() - 18, b.pos.y - 3}, {21, 21}}, kGood, 10), ui.sign(Sign::Check, {b.right() - 7.5f, b.pos.y + 7.5f}, 8, kInk);
    if (d.power.when == When::Key || d.imbue) ui.rect({{b.pos.x + 3, b.bottom() - 17}, {38, 14}}, with(kInk, .85f), 2), ui.text({b.pos.x + 22, b.bottom() - 10}, d.imbue ? "IMBUE" : "ACTIVE", {11, kGlow, kNarrow, .06f, 1, 0});
    if (d.trick.kind != Trick::None) ui.sign(Sign::Slash, b.pos + glm::vec2(10), 8, kInk), ui.sign(Sign::Slash, b.pos + glm::vec2(10), 6, kGlow);
    Letters l{14.5f, deal == Deal::Fine || has ? kBone : kFaint, kNarrow, .0f, 1};
    const float room = b.size.x + 5;                 // the name in one line, or in two if it is long
    const size_t gap = Ui::width(d.name, l) > room ? d.name.find(' ') : std::string::npos;
    const std::string first = d.name.substr(0, gap), second = gap == std::string::npos ? "" : d.name.substr(gap + 1);
    l.size *= std::min(1.f, room / std::max(Ui::width(first, l), Ui::width(second, l)));
    ui.text({b.mid().x, b.bottom() + 13}, first, l);
    if (!second.empty()) ui.text({b.mid().x, b.bottom() + 29}, second, l);
  }
  // One's own
  ui.text({kLeft, 716}, "YOURS", {16, kDim, kNarrow, .16f});
  drawOwn(ui, content, w, f);
  if (const std::vector<std::string> lines = statLines(boonsOf(w, f)); !lines.empty()) {
    std::string all;
    for (const std::string& line : lines) all += (all.empty() ? "" : ", ") + line;
    ui.text({kLeft, 820}, "HATCHED", {14, kGlow, kNarrow, .16f});
    ui.paragraph({kLeft + 84, 820}, 1000, all, {16, kBone, kNarrow, .02f}, 1.3f);
  }
  drawOthers(ui, content, roster, w, me, names);
  details(ui, content, w, f, looked, on >= kPlaces && on < kPlaces + kItems ? on - kPlaces : -1);
  if (free) primary(ui, done(), "Close", controllerPrompts() ? "" : "or press B", on == kReady, focus_.lit, time_);
  else if (f.done) button(ui, done(), Ui::fit("Waiting for " + waitsFor(w, me, names), done().size.x - 24, {23, kBone, kNarrow, .06f}), on == kReady, true, focus_.lit);
  else primary(ui, done(), "Ready", "", on == kReady, focus_.lit, time_);
  std::vector<std::pair<std::string, std::string>> ways{{controllerPrompts() ? "Enter" : "LMB", "Buy or sell"}, {"Esc", free ? "Close" : "Menu"}};
  if (!free) ways.insert(ways.begin(), {"R", f.done ? "Not ready" : "Ready"});
  hints(ui, {1540, 852}, ways);
  drawImbue(ui, content, roster, w, f);
}
}
