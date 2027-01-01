#include <algorithm>
#include <cmath>
#include "content.h"
#include "hud.h"
#include "pages.h"
#include "shop.h"
// The page of the shop with what is never for sale: items that are fused from others, once a quest is done. The rules are in sim/items.cpp.
namespace vor {
using namespace tone;
namespace {
constexpr float kLeft = 40, kTop = 234, kWide = 380, kHigh = 110, kPitchX = 390, kPitchY = 117, kIcon = 76, kPart = 31;
const glm::vec4 kEmber(.90f, .42f, .34f, 1);      // as rarityColor(kFused)
}
std::string ShopPage::progress(const World& w, const Fighter& f, int item) { return std::to_string(int(w.quest(f, item))) + " / " + std::to_string(int(w.shop().items[size_t(item)].fuse.amount)); }
void ShopPage::bar(Ui& ui, Box b, float share, bool done) {
  ui.rect(b, with(kBone, .14f), b.size.y / 2);
  if (share > 0) ui.rect({b.pos, {std::max(b.size.y, b.size.x * share), b.size.y}}, done ? kGood : kEmber, b.size.y / 2);
}

std::vector<ShopPage::Tile> ShopPage::fusionTiles(const ShopDef& s) {
  std::vector<Tile> all;
  int at[kItemGroups]{};
  for (const int i : s.fused) { const int g = s.items[size_t(i)].group; all.push_back({i, {{kLeft + kPitchX * float(g), kTop + kPitchY * float(at[g]++)}, {kWide, kHigh}}, {}}); }
  return all;
}
std::vector<ShopPage::Tile> ShopPage::partTiles(const ShopDef& s) {
  std::vector<Tile> all;
  for (const Tile& t : fusionTiles(s)) {
    const std::vector<int>& parts = s.items[size_t(t.item)].fuse.parts;
    for (size_t i = 0; i < parts.size(); ++i) all.push_back({parts[i], {t.box.pos + glm::vec2(10 + kIcon + 14 + (kPart + 15) * float(i), 35), glm::vec2(kPart)}, {}});
  }
  return all;
}
void ShopPage::drawFusions(Ui& ui, const Content& content, const World& w, const Fighter& f, const Builds& builds, int looked) const {
  const ShopDef& s = w.shop();
  const std::vector<Tile> parts = partTiles(s);
  size_t next = 0;
  for (int g = 0; g < kItemGroups; ++g) ui.text({kLeft + kPitchX * float(g) + 2, kTop - 19}, kGroupNames[g], {18, kGroupColors[g], kNarrow, .10f});
  for (const Tile& t : fusionTiles(s)) {
    const ItemDef& d = s.items[size_t(t.item)];
    const Deal deal = w.deal(f, t.item);
    const bool ready = w.fuses(t.item) && deal == Deal::Fine, own = deal == Deal::Owned, suits = w.suits(f, t.item), on = looked == t.item, all = w.parts(f, t.item), free = !w.fuses(t.item);
    const Box b = t.box;
    if (ready) ui.soft(b, with(kGlow, .20f + .10f * std::sin(time_ * 5)), 16, 4);
    ui.shade(b, with(kEmber, ready || own ? .26f : on ? .20f : all ? .15f : .07f), {.045f, .046f, .056f, .9f}, {1, 0}, 4);
    ui.frame(b, ready ? kGlow : with(on ? kBone : kEmber, on ? .6f : all || own ? .55f : .22f), ready || on ? 2.f : 1.f, 4);
    const Box icon{b.pos + 10.f, glm::vec2(kIcon)};
    drawItem(ui, content, t.item, icon, own || ready || free ? 1.f : !suits ? .3f : all ? .8f : .55f, false);
    drawMarks(ui, w, f, builds, t.item, icon, false);
    const float x = icon.right() + 14, wide = b.right() - x - 12;
    ui.text({x, b.pos.y + 19}, d.name, {20, suits || own ? kBone : kFaint, kNarrow, .02f});
    if (ready) ui.text({b.right() - 12, b.pos.y + 19}, "Ready", {16, kGlow, kNarrow, .06f, 2});
    for (size_t i = 0; i < d.fuse.parts.size(); ++i) {
      const int part = d.fuse.parts[i];
      const bool has = w.placeOf(f, part) >= 0 || own;
      const Box p = parts[next].box;
      if (i) ui.rect({{p.pos.x - 12, p.mid().y - .8f}, {9, 1.6f}}, kDim), ui.rect({{p.pos.x - 8.3f, p.mid().y - 4.5f}, {1.6f, 9}}, kDim);
      drawItem(ui, content, part, p, has ? 1.f : w.deal(f, part) == Deal::Fine || focus_.on == kOfFusion + int(next) ? .75f : .42f, focus_.on == kOfFusion + int(next));
      if (has && !own) ui.rect({{p.right() - 9, p.pos.y - 3}, {12, 12}}, kInk, 6), ui.rect({{p.right() - 7.5f, p.pos.y - 1.5f}, {9, 9}}, kGood, 4.5f);
      ++next;
    }
    const float did = w.quest(f, t.item);
    const Letters quest{15, all && !own ? kBone : kDim, kNarrow, .01f};
    ui.text({x, b.pos.y + 82}, Ui::fit(d.fuse.about, wide, quest), quest);
    if (!own && !free) {
      if (did > 0 || all) ui.text({b.right() - 12, b.pos.y + 50}, progress(w, f, t.item), {17, did >= d.fuse.amount ? kGood : kGlow, kNarrow, .02f, 2});
      bar(ui, {{x, b.bottom() - 14}, {wide, 4}}, did / d.fuse.amount, did >= d.fuse.amount);
    }
  }
}
float ShopPage::detailFusion(Ui& ui, const Content& content, const World& w, const Fighter& f, int item, float x, float y, float wide, float tight) const {
  const float small = 1 - .2f * tight, row = 28 - 6 * tight, size = 24 - 4 * tight;
  const ItemDef& d = w.shop().items[size_t(item)];
  const bool own = w.placeOf(f, item) >= 0;
  ui.text({x, y + 16 - 4 * tight}, "FUSED FROM", {14 * small, kEmber, kNarrow, .08f});
  y += 27 - 6 * tight;
  for (const int part : d.fuse.parts) {
    const bool has = w.placeOf(f, part) >= 0;
    drawItem(ui, content, part, {{x, y}, {size, size}}, has || own ? 1.f : .5f);
    ui.text({x + 34, y + size / 2}, w.shop().items[size_t(part)].name, {17 * small, has ? kGood : kBone, kNarrow, .02f});
    if (has) ui.sign(Sign::Check, {x + wide - 8, y + size / 2}, 7, kGood);
    else if (!own && w.market() == Market::Rounds) ui.text({x + wide, y + size / 2}, goldText(w.price(f, part)), {16 * small, kDim, kNarrow, .02f, 2});
    y += row;
  }
  if (own || !w.fuses(item)) return y;
  const float did = w.quest(f, item);
  ui.text({x, y + 10}, "QUEST", {14 * small, kEmber, kNarrow, .08f});
  ui.text({x + wide, y + 10}, progress(w, f, item), {17 * small, did >= d.fuse.amount ? kGood : kGlow, kNarrow, .02f, 2});
  y += 26 - 4 * tight;
  y += ui.paragraph({x, y}, wide, d.fuse.about + (w.parts(f, item) ? "." : ". Counts while you carry all of these."), {16 * small, kBone, kNarrow, .01f}, 1.2f) + 1;
  bar(ui, {{x, y}, {wide, 5}}, did / d.fuse.amount, did >= d.fuse.amount);
  return y + 10;
}

// ---- in a draft
std::vector<int> ShopPage::begun(const World& w, const Fighter& f) {
  std::vector<int> all;
  for (const int i : w.shop().fused) if (w.fuses(i) && w.parts(f, i) && w.suits(f, i) && w.placeOf(f, i) < 0) all.push_back(i);
  return all;
}
Box ShopPage::chip(int n) { return {{118 + float(n) * 330, 818}, {318, 42}}; }
void ShopPage::drawChips(Ui& ui, const Content& content, const World& w, const Fighter& f) const {
  const std::vector<int> all = begun(w, f);
  for (size_t i = 0; i < all.size(); ++i) {
    const Box b = chip(int(i));
    const ItemDef& d = w.shop().items[size_t(all[i])];
    const float did = w.quest(f, all[i]);
    const bool ready = did >= d.fuse.amount && !f.done && taken_ < 0, on = ready && focus_.on == 200 + int(i);
    if (ready) ui.soft(b, with(kGlow, .18f + .10f * std::sin(time_ * 5)), 14, 4);
    ui.rect(b, {.055f, .057f, .068f, .95f}, 4), ui.shade(b, with(kEmber, on ? .4f : .2f), with(kEmber, 0), {1, 0}, 4);
    ui.frame(b, ready ? kGlow : with(kEmber, .45f), on ? 2.f : 1.f, 4);
    drawItem(ui, content, all[i], {b.pos + 5.f, {32, 32}}, ready ? 1.f : .7f);
    ui.text({b.pos.x + 48, b.pos.y + (ready ? 21.f : 15.f)}, (ready ? "Fuse into " : "") + d.name, {ready ? 19.f : 16.f, kBone, kNarrow, .02f});
    if (ready) continue;
    ui.text({b.right() - 12, b.pos.y + 15}, progress(w, f, all[i]), {16, kGlow, kNarrow, .02f, 2});
    bar(ui, {{b.pos.x + 48, b.pos.y + 30}, {b.size.x - 60, 4}}, did / d.fuse.amount, false);
  }
}
}
