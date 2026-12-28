#include "hangar_view.h"
#include <algorithm>
#include <cmath>
#include "mathx.h"
namespace vor::hangar_view {
using namespace tone;
namespace {
constexpr float kWide = 330, kHigh = 366, kGap = 30, kTop = 262;           // on a screen of 1600 x 900
int offered(const Fighter& f) { return int(std::count_if(std::begin(f.refits), std::end(f.refits), [](uint8_t r) { return r != kNoCard; })); }
Box card(int i, int of) { return {{800 - (float(of) * (kWide + kGap) - kGap) / 2 + float(i) * (kWide + kGap), kTop}, {kWide, kHigh}}; }
int iconOf(const Content& c, const Fighter& f, size_t r) { const std::vector<int>& all = c.looks[size_t(f.self)].refits; return r < all.size() ? all[r] : 1; }
void timer(Ui& ui, float left, float of, glm::vec2 centre, float wide) {
  const float share = saturate(left / std::max(.01f, of));
  ui.rect({{centre.x - wide / 2 - 2, centre.y - 4}, {wide + 4, 8}}, with(kInk, .9f), 3);
  ui.shade({{centre.x - wide / 2, centre.y - 2}, {wide * share, 4}}, kBrass, left < 1.5f ? kBad : kGlow, {1, 0}, 1);
}
}

int cardAt(glm::vec2 ndc, float aspect, const Fighter& f) {
  const float k = std::min(aspect * 900 / 1600, 1.f);                       // see menuScale: a narrow window is as wide as the layout, a wide one as high
  const glm::vec2 at = glm::vec2(800 + ndc.x * 450 * aspect / k, 450 - ndc.y * 450 / k);
  for (int i = 0, n = offered(f); i < n; ++i) if (card(i, n).has(at)) return i + 1;
  return 0;
}

void fitted(Ui& ui, const Content& content, const World& w, const Fighter& f, glm::vec2 right, float size) {
  const std::vector<RefitDef>& all = w.def(f.self).hangar.refits;
  float x = right.x;
  for (size_t r = all.size(); r-- > 0;) {
    if (!f.fitted[r]) continue;
    const Box b{{x - size, right.y - size}, {size, size}};
    ui.rect(b.grown(2), with(kInk, .84f), 3);
    ui.picture(iconOf(content, f, r), b, with(glm::vec4(1), .92f), 2);
    ui.frame(b.grown(1), with(kBrass, .55f), 1, 3);
    if (f.fitted[r] > 1) {
      const Letters l{size * .52f, kGlow, kNarrow, 0, 2};
      ui.text({b.right() - 1, b.bottom() - size * .16f}, std::to_string(int(f.fitted[r])), l);
    }
    x -= size + 7;
  }
}

void draw(Ui& over, const Content& content, const World& w, const Fighter& f, float time) {
  const HangarDef& g = w.def(f.self).hangar;
  const glm::vec2 screen = over.room * over.k;
  Ui ui(over.s, screen, menuScale(screen));
  const glm::vec2 corner = (screen - glm::vec2(1600, 900) * ui.k) / 2.f;
  if (f.bay == Bay::Placing) {
    ui.origin = corner;
    const float in = ease((g.place - f.bayTime) / .3f);
    ui.alpha = in;
    ui.shade({{400, 772}, {400, 118}}, with(kInk, 0), with(kInk, .82f), {1, 0}), ui.shade({{800, 772}, {400, 118}}, with(kInk, .82f), with(kInk, 0), {1, 0});
    ui.text({800, 808}, "Where to come back", {34, kBone, kTitle, .06f, 1});
    timer(ui, f.bayTime, g.place, {800, 840}, 300);
    const std::vector<std::pair<std::string, std::string>> keys = controllerPrompts() ? std::vector<std::pair<std::string, std::string>>{{"WASD", "Move the mark"}, {"LMB", "Arrive"}} : std::vector<std::pair<std::string, std::string>>{{"LMB", "Arrive there"}};
    hints(ui, {800 + hintsWidth(keys) / 2, 868}, keys);
    return;
  }
  const int n = offered(f);
  const float since = g.choose - f.bayTime - .5f;               // first it is seen climbing
  if (since <= 0) return;
  ui.layer();
  ui.alpha = ease(since / .25f);
  ui.shade({{0, 0}, {ui.room.x, ui.room.y / 2}}, {.010f, .012f, .016f, .93f}, {.016f, .019f, .024f, .66f}, {0, 1});
  ui.shade({{0, ui.room.y / 2}, {ui.room.x, ui.room.y / 2}}, {.016f, .019f, .024f, .66f}, {.010f, .012f, .016f, .93f}, {0, 1});
  ui.origin = corner;
  ui.text({800, 142}, "OFF THE PAGE", {16, kBrass, kNarrow, .26f, 1});
  ui.text({800, 182}, "Choose an upgrade", {46, kBone, kTitle, .04f, 1});
  timer(ui, f.bayTime, g.choose, {800, 224}, 420);
  constexpr const char* kKeys[kOffered] = {"1", "2", "3"};
  const glm::vec4 kPaper(.87f, .83f, .74f, 1);
  for (int i = 0; i < n; ++i) {
    const size_t r = f.refits[i];
    if (r >= g.refits.size()) continue;
    const RefitDef& d = g.refits[r];
    const bool on = f.refit == i;
    const float in = ease((since - .06f * float(i)) / .30f), lit = on ? 1.f : 0.f, beat = .5f + .5f * std::sin(time * 5);
    Box b = card(i, n);
    b.pos.y += 40 * (1 - in) - 9 * lit;
    ui.alpha = in;
    if (on) ui.soft(b, with(kBrass, .26f + .08f * beat), 26, 5);
    ui.shade(b, {.088f, .092f, .104f, .98f}, {.036f, .038f, .046f, .98f}, {0, 1}, 5);
    // A drawing board: thin lines behind the picture, as on a plan.
    for (int k = 1; k < 9; ++k) ui.rect({{b.pos.x + kWide * float(k) / 9, b.pos.y + 8}, {1, 166}}, with(kPaper, .045f));
    for (int k = 1; k < 6; ++k) ui.rect({{b.pos.x + 8, b.pos.y + 172 * float(k) / 6}, {kWide - 16, 1}}, with(kPaper, .045f));
    const Box art{{b.mid().x - 58, b.pos.y + 32}, {116, 116}};
    ui.soft(art.grown(6), with(kBrass, .10f + .10f * lit), 24, 8);
    ui.picture(iconOf(content, f, r), art, glm::vec4(1), 6);
    ui.frame(art, with(on ? kGlow : kBrass, .75f), 1.5f, 6);
    ui.frame(b, on ? kGlow : with(kBone, .16f), on ? 2.f : 1.f, 5);
    Letters name{28, on ? kGlow : kBone, kNarrow, .02f, 1};
    name.size *= std::min(1.f, (kWide - 40) / Ui::width(d.name, name));
    ui.text({b.mid().x, b.pos.y + 184}, d.name, name);
    ui.rule({b.mid().x, b.pos.y + 207}, kWide - 40, with(kBrass, .8f));
    ui.paragraph({b.pos.x + 24, b.pos.y + 233}, kWide - 48, d.about, {18, glm::mix(kDim, kBone, .55f), kPlain}, 1.38f);
    if (d.most > 1) for (int k = 0; k < d.most; ++k) {           // how often it is there already
      const Box dot{{b.mid().x + (float(k) - float(d.most - 1) / 2) * 20 - 6, b.bottom() - 26}, {12, 12}};
      if (k < f.fitted[r]) ui.rect(dot, kBrass, 6);
      else ui.frame(dot, with(k == f.fitted[r] && on ? kGlow : kBone, k == f.fitted[r] && on ? .5f + .5f * beat : .35f), 1.5f, 6);
    }
    ui.key({b.pos.x + 12, b.pos.y + 24}, kKeys[i], 24, .9f);
  }
  ui.alpha = ease(since / .4f);
  const std::vector<std::pair<std::string, std::string>> keys = controllerPrompts() ? std::vector<std::pair<std::string, std::string>>{{"WASD", "Look at another"}, {"LMB", "Build it in"}} : std::vector<std::pair<std::string, std::string>>{{"LMB", "Build it in"}};
  hints(ui, {800 + hintsWidth(keys) / 2, kTop + kHigh + 48}, keys);
  float wide = 0;
  for (size_t r = 0; r < g.refits.size(); ++r) wide += f.fitted[r] ? 41.f : 0.f;
  if (wide > 0) {
    ui.text({800, kTop + kHigh + 92}, "BUILT IN", {14, kDim, kNarrow, .2f, 1});
    fitted(ui, content, w, f, {800 + (wide - 7) / 2, kTop + kHigh + 146}, 34);
  }
}
}
