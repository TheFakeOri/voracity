#include "ui.h"
#include "bindings.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <GLFW/glfw3.h>
#include "mathx.h"
namespace vor {
using namespace tone;
std::string upper(std::string s) { for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c))); return s; }
float menuScale(glm::vec2 screen) { return std::clamp(std::min(screen.x / 1600.f, screen.y / 900.f), .3f, 6.f); }
namespace tone { glm::vec4 kOwn(.42f, .61f, .77f, 1), kFoe(.79f, .345f, .275f, 1), kMate(.38f, .70f, .60f, 1); }
namespace { int palette = 0; float hudFactor = 1; }
void sides(int to) {
  constexpr glm::vec4 kSets[][3] = {{{.42f, .61f, .77f, 1}, {.79f, .345f, .275f, 1}, {.38f, .70f, .60f, 1}}, {{.34f, .60f, .98f, 1}, {.98f, .60f, .13f, 1}, {.78f, .88f, .98f, 1}}, {{.22f, .78f, .76f, 1}, {.94f, .28f, .34f, 1}, {.86f, .93f, .90f, 1}}};
  palette = std::clamp(to, 0, 2);
  tone::kOwn = kSets[palette][0], tone::kFoe = kSets[palette][1], tone::kMate = kSets[palette][2];
}
int sides() { return palette; }
glm::vec4 foeTone(int n) {
  constexpr glm::vec4 kMore[] = {{.93f, .62f, .24f, 1}, {.70f, .52f, .90f, 1}, {.72f, .80f, .34f, 1}, {.93f, .55f, .74f, 1}};
  return n <= 0 ? tone::kFoe : kMore[(n - 1) % 4];
}
glm::vec3 lightOf(glm::vec4 t) { return glm::vec3(t * t) * .8f; }
void hudSize(float f) { hudFactor = std::clamp(f, .5f, 1.5f); }
float uiScale(glm::vec2 screen) { return hudFactor * std::clamp(std::pow(std::min(screen.x / 1600.f, screen.y / 900.f), .8f), .5f, 4.f); }
float ease(float t) { t = 1 - saturate(t); return 1 - t * t * t; }
float smooth(float t) { t = saturate(t); return t * t * (3 - 2 * t); }

void Ui::put(UiRect r, Box b) {
  // Edges on whole pixels, so that thin things stay sharp.
  const glm::vec2 a = glm::round(origin + b.pos * k), z = glm::round(origin + (b.pos + b.size) * k);
  r.pos = a, r.size = glm::max(z - a, glm::vec2(b.size.x > 0 ? 1 : 0, b.size.y > 0 ? 1 : 0));
  r.color.a *= alpha, r.color2.a *= alpha;
  s.rects.push_back(r);
}
void Ui::rect(Box b, glm::vec4 color, float radius) { UiRect r; r.color = color; r.radius = radius * k; put(r, b); }
void Ui::shade(Box b, glm::vec4 from, glm::vec4 to, glm::vec2 way, float radius) { UiRect r; r.color = from; r.color2 = to; r.fade = way; r.radius = radius * k; put(r, b); }
void Ui::frame(Box b, glm::vec4 color, float width, float radius) { UiRect r; r.color = color; r.radius = radius * k; r.border = std::max(1.f, std::round(width * k)); put(r, b); }
void Ui::soft(Box b, glm::vec4 color, float blur, float radius) {
  // The blur eats into the shape and needs room around it.
  UiRect r; r.color = color; r.soft = blur * k; r.radius = (radius + blur) * k;
  put(r, b.grown(blur));
}
void Ui::leaning(Box b, glm::vec4 color, float skew, glm::vec4 color2, glm::vec2 way) { UiRect r; r.color = color; r.skew = skew * k; r.color2 = color2; r.fade = way; put(r, b); }
void Ui::line(glm::vec2 from, float length, glm::vec4 color, float thick) {
  if (length >= 0) shade({from, {length, thick}}, color, with(color, 0), {1, 0});
  else shade({{from.x + length, from.y}, {-length, thick}}, color, with(color, 0), {-1, 0});
}
void Ui::rule(glm::vec2 c, float length, glm::vec4 color, float thick) { line(c, length / 2, color, thick); line(c, -length / 2, color, thick); }
void Ui::sign(Sign which, glm::vec2 c, float half, glm::vec4 color, float soft) {
  UiRect r; r.icon = int(which); r.color = color; r.color.a *= alpha; r.soft = soft * k;
  r.pos = origin + (c - half) * k, r.size = glm::vec2(2 * half * k);
  s.rects.push_back(r);
}
void Ui::picture(int icon, Box b, glm::vec4 color, float radius, glm::vec4 part) {
  UiRect r; r.icon = icon; r.color = color; r.radius = radius * k; r.part = part;
  if (icon < 64 && icon != kInset) b = {b.pos + b.size * .2f, b.size * .6f};     // painted pictures fill their box, plain shapes don't
  put(r, b);
}
void Ui::wedge(Box b, glm::vec4 color, float share, float radius) { UiRect r; r.color = color; r.radial = saturate(share); r.radius = radius * k; put(r, b); }

float Ui::width(const std::string& t, const Letters& l) { return Renderer::textSize(t, l.size, l.face, l.tracking).x; }
float Ui::text(glm::vec2 pos, const std::string& what, const Letters& l) {
  if (what.empty()) return 0;
  UiText t;
  t.text = what, t.size = l.size * k, t.color = with(l.color, alpha), t.align = l.align, t.face = l.face, t.tracking = l.tracking, t.backing = l.backing, t.fall = l.fall;
  t.pos = origin + (pos - glm::vec2(0, l.size * .61f)) * k;
  s.texts.push_back(std::move(t));
  return width(what, l);
}
std::vector<std::string> Ui::wrap(const std::string& what, float most, const Letters& l) {
  std::vector<std::string> lines{""};
  for (size_t at = 0; at < what.size();) {
    const size_t end = std::min(what.find(' ', at), what.size());
    const std::string word = what.substr(at, end - at);
    std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
    if (!lines.back().empty() && width(longer, l) > most) lines.push_back(word);
    else lines.back() = std::move(longer);
    at = end + 1;
  }
  return lines;
}
float Ui::paragraph(glm::vec2 pos, float most, const std::string& what, const Letters& l, float spacing) {
  const std::vector<std::string> lines = wrap(what, most, l);
  for (const std::string& line : lines) text(pos, line, l), pos.y += l.size * spacing;
  return float(lines.size()) * l.size * spacing;
}
std::string Ui::fit(std::string t, float most, const Letters& l) {
  if (width(t, l) <= most) return t;
  while (!t.empty() && width(t + "...", l) > most) t.pop_back();
  return t + "...";
}

namespace {
bool mouse(const std::string& name) { return name == "LMB" || name == "RMB" || name == "Sights" || name == "Wheel"; }
Letters capLetters(float h) { return {h * .56f, kBone, kNarrow, .04f, 1, 0}; }
// Where a controller has what the keyboard has here. Esc is only ever shown in menus, and W always next to S.
Knob knobOf(const std::string& key) {
  static const std::pair<const char*, Knob> kSame[] = {{"LMB", Knob::RT}, {"RMB", Knob::X}, {"Sights", Knob::LT}, {"Q", Knob::RB}, {"E", Knob::LB}, {"F", Knob::B}, {"T", Knob::Y}, {"1", Knob::RB}, {"2", Knob::LB}, {"3", Knob::LT}, {"R", Knob::Y}, {"Space", Knob::A}, {"Wheel", Knob::Sideways}, {"V", Knob::X}, {"G", Knob::B}, {"H", Knob::View}, {"N", Knob::Menu},
                                                       {"Esc", Knob::B}, {"Enter", Knob::A}, {"S", Knob::Upright}, {"Z", Knob::Up}, {"X", Knob::Down}, {"C", Knob::RightPress}, {"J", Knob::View}, {"WASD", Knob::LeftStick}};
  for (const auto& [name, knob] : kSame) if (key == name) return knob;
  return Knob::None;
}
bool inHand = false;                             // a controller
PadKind printed = PadKind::Letters;
const char* nameOf(Knob k) {
  constexpr const char* kNames[][int(Knob::None)] = {
    {"A", "B", "X", "Y", "LB", "RB", "View", "Menu", "", "LS", "RS", "", "", "", "", "LT", "RT", "L", "R", "", "", ""},
    {"", "", "", "", "L1", "R1", "Create", "Options", "", "L3", "R3", "", "", "", "", "L2", "R2", "L", "R", "", "", ""},
    {"", "", "", "", "L", "R", "-", "+", "", "LS", "RS", "", "", "", "", "ZL", "ZR", "L", "R", "", "", ""}};
  return k == Knob::None ? "" : kNames[int(printed)][int(k)];
}
bool roundKnob(Knob k) { return int(k) <= int(Knob::Y) || k == Knob::LeftPress || k == Knob::RightPress || k == Knob::LeftStick || k == Knob::RightStick; }
bool crossKnob(Knob k) { return (int(k) >= int(Knob::Up) && int(k) <= int(Knob::Left)) || k == Knob::Cross || k == Knob::Sideways || k == Knob::Upright; }
constexpr glm::vec4 kCap(.055f, .057f, .066f, .92f), kEdge(.62f, .60f, .55f, .55f);
}
static std::string connected;
void prompts(bool controller, PadKind kind, const std::string& name) { inHand = controller, printed = kind; if (connected != name) connected = name; }
const std::string& controllerName() { return connected; }
bool controllerPrompts() { return inHand; }
namespace {
std::string plain(const std::string& key) { return key.size() > 1 && key[0] == '=' ? key.substr(1) : key; }
}
std::string promptName(const std::string& key) { return inHand ? nameOf(knobOf(plain(key))) : FightKeys::shown(key); }
float Ui::knobWidth(Knob k, float h) {
  if (k == Knob::None) return 0;
  return roundKnob(k) || crossKnob(k) ? h * 1.08f : std::max(h * 1.25f, width(upper(nameOf(k)), capLetters(h)) + h * .60f);
}
float Ui::knob(glm::vec2 left, Knob k, float h, float strength) {
  if (k == Knob::None) return 0;
  const float w = knobWidth(k, h), before = alpha;
  const glm::vec2 c = left + glm::vec2(w / 2, 0);
  const auto disc = [&](glm::vec2 at, float r, glm::vec4 color) { rect({at - r, glm::vec2(2 * r)}, color, r); };
  const auto ring = [&](glm::vec2 at, float r, glm::vec4 color, float thick) { frame({at - r, glm::vec2(2 * r)}, color, thick, r); };
  const std::string name = upper(nameOf(k));
  alpha *= strength;
  if (int(k) <= int(Knob::Y)) {
    const float r = h * .54f;
    disc(c, r, kCap), ring(c, r, with(kBone, .70f), 1.2f);
    if (!name.empty()) text(c, name, {h * .62f, kBone, kNarrow, 0, 1, 0});
    else if (printed == PadKind::Nintendo)         // by its place among the four, as these letters stand elsewhere there
      for (const auto& [which, way] : {std::pair{Knob::A, glm::vec2(0, 1)}, std::pair{Knob::B, glm::vec2(1, 0)}, std::pair{Knob::X, glm::vec2(-1, 0)}, std::pair{Knob::Y, glm::vec2(0, -1)}}) disc(c + way * (h * .27f), h * (which == k ? .145f : .075f), which == k ? kGlow : with(kBone, .42f));
    else {                                         // a plain shape
      const float half = h * .23f, thick = std::max(1.4f, h * .075f);
      if (k == Knob::A) sign(Sign::Cross, c, h * .36f, kBone);
      else if (k == Knob::B) ring(c, half * 1.12f, kBone, thick);
      else if (k == Knob::X) frame({c - half, glm::vec2(2 * half)}, kBone, thick, 1);
      else {
        const float wide = half * 1.24f, top = c.y - half * 1.28f, foot = c.y + half * .84f, tall = foot - top, stroke = thick * std::sqrt(1 + wide * wide / (tall * tall));
        leaning({{c.x - wide - stroke / 2 + wide / 2, top}, {stroke, tall}}, kBone, wide), leaning({{c.x - stroke / 2 + wide / 2, top}, {stroke, tall}}, kBone, -wide);
        rect({{c.x - wide, foot - thick}, {2 * wide, thick}}, kBone);
      }
    }
  } else if (roundKnob(k)) {
    const bool press = k == Knob::LeftPress || k == Knob::RightPress;
    const float r = h * .54f;
    if (press) disc(c, r, kBone), text(c, name, {h * .54f, kInk, kNarrow, 0, 1, 0});       // the name it has on the controller
    else ring(c, r, with(kBone, .45f), 1.2f), disc(c, r * .70f, kCap), ring(c, r * .70f, with(kBone, .75f), 1.2f), text(c, name.substr(0, 1), {h * .46f, kBone, kNarrow, 0, 1, 0});
  } else if (crossKnob(k)) {
    const float arm = h * .34f, r = h * .54f;
    for (const float edge : {1.2f, 0.f}) for (const glm::vec2 half : {glm::vec2(r, arm / 2), glm::vec2(arm / 2, r)}) rect({c - half - edge, 2.f * (half + edge)}, edge > 0 ? with(kBone, .55f) : glm::vec4(glm::vec3(kCap), 1), h * .08f);
    const auto lit = [&](glm::vec2 way) { const glm::vec2 at = c + way * ((r + arm / 2) / 2), half = glm::mix(glm::vec2(arm / 2), glm::vec2((r - arm / 2) / 2), glm::abs(way)); rect({at - half, 2.f * half}, kGlow, h * .08f); };
    if (k == Knob::Up || k == Knob::Cross || k == Knob::Upright) lit({0, -1});
    if (k == Knob::Down || k == Knob::Cross || k == Knob::Upright) lit({0, 1});
    if (k == Knob::Left || k == Knob::Cross || k == Knob::Sideways) lit({-1, 0});
    if (k == Knob::Right || k == Knob::Cross || k == Knob::Sideways) lit({1, 0});
  } else {                                         // shoulders and triggers, and the small ones in the middle
    const bool trigger = k == Knob::LT || k == Knob::RT, small = k == Knob::View || k == Knob::Menu;
    const Box b{left - glm::vec2(0, h / 2), {w, h}};
    rect(b, kCap, h * (small ? .5f : trigger ? .36f : .24f));
    frame(b, with(kBone, .60f), 1.2f, h * (small ? .5f : trigger ? .36f : .24f));
    text(b.mid(), name, capLetters(h));
  }
  alpha = before;
  return w;
}
float Ui::keyWidth(const std::string& key, float h) { if (inHand) return knobWidth(knobOf(plain(key)), h); const std::string name = FightKeys::shown(key); return mouse(name) ? h * .86f : std::max(h, width(upper(name), capLetters(h)) + h * .56f); }
float Ui::key(glm::vec2 left, const std::string& key, float h, float strength) {
  if (inHand) return knob(left, knobOf(plain(key)), h, strength);
  const std::string name = FightKeys::shown(key);
  const float w = keyWidth(key, h), a = alpha;
  alpha *= strength;
  if (mouse(name)) sign(name == "LMB" ? Sign::MouseLeft : name == "RMB" || name == "Sights" ? Sign::MouseRight : Sign::MouseWheel, left + glm::vec2(w / 2, 0), h * .5f, kBone);
  else {
    const Box b{left - glm::vec2(0, h / 2), {w, h}};
    rect(b, kCap, h * .2f);
    frame(b, kEdge, 1, h * .2f);
    shade({{b.pos.x + h * .2f, b.bottom() - 2}, {w - h * .4f, 1}}, {.62f, .60f, .55f, .8f}, {.62f, .60f, .55f, .8f}, {0, 0});
    text(b.mid(), upper(name), capLetters(h));
  }
  alpha = a;
  return w;
}

Focus::Did Focus::update(const InputLayer& in, glm::vec2 pointer, const std::vector<Choice>& list) {
  Did did;
  const Choice* now = nullptr;
  for (const Choice& c : list) if (c.id == on && c.enabled) now = &c;
  if (!now) for (const Choice& c : list) if (c.enabled) { now = &c; break; }
  const int before = on;
  const glm::vec2 go(in.way());
  if (now && go != glm::vec2(0)) {              // to the nearest one that way
    const Choice* best = nullptr;
    float least = 1e9f;
    for (const Choice& c : list) {
      const glm::vec2 to = c.box.mid() - now->box.mid();
      const float along = glm::dot(to, go), aside = std::abs(to.x * go.y) + std::abs(to.y * go.x);
      if (&c == now || !c.enabled || along < 4 || along + 2 * aside >= least) continue;
      if (go.x != 0 && std::abs(to.y) > (c.box.size.y + now->box.size.y) / 2) continue;      // sideways stays in the row
      least = along + 2 * aside, best = &c;
    }
    if (best) now = best;
    else if (go.x != 0) did.turned = go.x > 0 ? 1 : -1;
  }
  bool chosen = in.confirmed();
  for (const Choice& c : list) {
    if (!c.enabled || !c.box.has(pointer)) continue;
    if (in.mouseMoved()) now = &c;              // a resting pointer does not fight the keys
    if (in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) now = &c, chosen = true;
  }
  on = now ? now->id : -1;
  did.moved = before != -1 && on != before;
  if (now && chosen) did.pressed = on;
  return did;
}

Box pixels(const Ui& ui, Box b) { return {ui.origin + b.pos * ui.k, b.size * ui.k}; }
void button(Ui& ui, Box b, const std::string& what, bool on, bool enabled, float lit, const std::string& note) {
  const float glow = on ? ease(lit) : 0;
  ui.rect(b, with(enabled ? glm::vec4(.055f, .057f, .068f, 1) : glm::vec4(.036f, .037f, .044f, 1), .90f), 2);
  if (on) {
    ui.shade(b, with(kBrass, .06f * glow), with(kBrass, .34f * glow), {0, 1}, 2);
    ui.rect({{b.pos.x, b.bottom() - 2}, {b.size.x, 2}}, with(kGlow, glow));
  }
  ui.frame(b, on ? with(kBrass, .5f + .5f * glow) : with(kBone, enabled ? .16f : .07f), 1, 2);
  const float size = std::min(23.f, b.size.y * .46f), y = b.mid().y;
  const glm::vec4 color = !enabled ? kFaint : on ? glm::mix(kBone, kGlow, glow) : kBone;
  if (note.empty()) { ui.text({b.mid().x, y}, what, {size, color, kNarrow, .06f, 1, 0}); return; }
  const Letters small{size * .76f, enabled ? kDim : kFaint, kNarrow, .04f, 2, 0}, large{size, color, kNarrow, .03f, 0, 0};
  const float right = ui.text({b.right() - 14, y}, note, small);
  ui.text({b.pos.x + 14, y}, Ui::fit(what, b.size.x - right - 42, large), large);
}
void primary(Ui& ui, Box b, const std::string& what, const std::string& note, bool on, float lit, float time) {
  const float glow = on ? ease(lit) : 0, beat = .5f + .5f * std::sin(time * 2.6f);
  ui.soft(b, with(kGlow, .16f + .10f * beat + .22f * glow), 30, 4);
  ui.shade(b, glm::mix(kBrass, kGlow, .25f + .6f * glow), glm::mix(kBrass * glm::vec4(.62f, .60f, .56f, 1), kBrass, glow), {0, 1}, 3);
  ui.frame(b, with(kGlow, .55f + .45f * glow), 1.5f, 3);
  Letters l{b.size.y * (note.empty() ? .44f : .40f), kInk, kTitle, .06f, 1, 0, .5f};
  l.size *= std::min(1.f, (b.size.x - 28) / Ui::width(upper(what), l));
  ui.text({b.mid().x, b.pos.y + b.size.y * (note.empty() ? .5f : .40f)}, upper(what), l);
  if (note.empty()) return;
  const Letters small{std::min(19.f, b.size.y * .22f), {.10f, .085f, .06f, 1}, kNarrow, .05f, 1, 0};
  ui.text({b.mid().x, b.pos.y + b.size.y * .75f}, Ui::fit(note, b.size.x - 20, small), small);
}
void item(Ui& ui, Box b, const std::string& what, bool on, float lit) {
  const float glow = on ? ease(lit) : 0, y = b.mid().y;
  if (on) {
    ui.shade({b.pos - glm::vec2(60, 0), {b.size.x + 60, b.size.y}}, with(kBrass, .20f * glow), with(kBrass, 0), {1, 0});
    ui.sign(Sign::FangRight, {b.pos.x + 7 * glow, y}, 9, with(kGlow, glow));
  }
  ui.text({b.pos.x + 26 * glow, y}, upper(what), {b.size.y * .60f, on ? glm::mix(kBone, kGlow, glow) : with(kBone, .78f), kTitle, .06f, 0, .8f, on ? .25f : .1f});
}
void panel(Ui& ui, Box b) {
  ui.soft(b, {0, 0, 0, .55f}, 26, 4);
  ui.shade(b, {.050f, .052f, .062f, .95f}, {.026f, .027f, .033f, .97f}, {0, 1}, 3);
  ui.frame(b, with(kBone, .13f), 1, 3);
  ui.rule({b.mid().x, b.pos.y}, b.size.x * .8f, with(kBrass, .9f));
}
void heading(Ui& ui, glm::vec2 pos, const std::string& what, const std::string& over) {
  if (!over.empty()) ui.text(pos - glm::vec2(0, 42), upper(over), {17, kBrass, kNarrow, .30f});
  const float w = ui.text(pos, what, {46, kBone, kTitle, .05f, 0, 1, .2f});
  ui.line(pos + glm::vec2(2, 34), std::max(260.f, w), with(kBrass, .8f));
}
void hints(Ui& ui, glm::vec2 right, const std::vector<std::pair<std::string, std::string>>& list) {
  const Letters small{17, kDim, kNarrow, .05f};
  for (size_t i = list.size(); i-- > 0;) {
    if (inHand && knobOf(plain(list[i].first)) == Knob::None) continue;
    right.x -= Ui::width(list[i].second, small);
    ui.text(right, list[i].second, small);
    right.x -= (list[i].second.empty() ? -20 : 9) + Ui::keyWidth(list[i].first, 25);
    ui.key(right, list[i].first, 25);
    right.x -= 26;
  }
}
float hintsWidth(const std::vector<std::pair<std::string, std::string>>& list) {
  float w = -26;
  for (const auto& [key, what] : list) if (!inHand || knobOf(plain(key)) != Knob::None) w += Ui::width(what, {17, kDim, kNarrow, .05f}) + (what.empty() ? -20 : 9) + Ui::keyWidth(key, 25) + 26;
  return std::max(0.f, w);
}
}
