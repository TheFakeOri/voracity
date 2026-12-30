#include "pages.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <GLFW/glfw3.h>
#include "mathx.h"
#include "shop.h"
namespace vor {
using namespace tone;
namespace {
enum Row { RowShake, RowHud, RowSides, RowCalm, RowNumbers, RowReplay, RowPicks, RowHelp, RowLook, RowQuality, RowScale, RowSync, RowLimit, RowFullscreen, RowFrames, RowVolume, RowFight, RowAround, RowMusic, RowMenus, RowBeat, RowBack, RowTab, RowKey = 100, RowKeysUsual = 200, RowKeysEyes, RowKeysReset };      // RowTab and up: the tabs
const std::vector<Row>& rowsOf(int tab) {
  static const std::vector<Row> kRows[] = {{RowReplay, RowPicks, RowHelp, RowLook}, {RowHud, RowSides, RowNumbers, RowShake, RowCalm}, {}, {RowQuality, RowScale, RowSync, RowLimit, RowFullscreen, RowFrames}, {RowVolume, RowFight, RowMusic, RowAround, RowMenus, RowBeat}};
  return kRows[tab];
}
constexpr const char* kTabNames[] = {"Game", "Display", "Keys", "Picture", "Sound"};
constexpr float kRow = 49, kStart = 66;
Box tabBox(glm::vec2 at, int tab) { return {at + glm::vec2(34 + 111 * float(tab), 0), {105, 42}}; }
Box rowBox(glm::vec2 at, int place) { return {at + glm::vec2(0, kStart + kRow * float(place)), {SettingsPage::kSize.x, kRow - 7}}; }
Box backBox(glm::vec2 at) { return {at + glm::vec2(0, SettingsPage::kSize.y - 48), {200, 48}}; }      // the same place on every page
// The keys: two columns, and below them whose keys these are.
Box keyBox(glm::vec2 at, int place) { constexpr int kHigh = 11; return {at + glm::vec2(float(place / kHigh) * 316, 56 + 31 * float(place % kHigh)), {304, 29}}; }
Box wideBox(glm::vec2 at, int place) { return {at + glm::vec2(212 + 138 * float(place), SettingsPage::kSize.y - 48), {132, 48}}; }
std::vector<int> keysOf(bool eyes) {
  std::vector<int> out;
  const auto& all = Bindings::actions();
  for (int a = 0; a < int(all.size()); ++a) if (all[size_t(a)].who & (Bindings::Everybody | (eyes ? Bindings::Eyes : Bindings::Usual))) out.push_back(a);
  return out;
}
Box control(const Box& row) { return {{row.right() - 270, row.pos.y}, {250, row.size.y}}; }
int* levelOf(int row, Settings& set) { return row == RowFight ? &set.fight : row == RowAround ? &set.around : row == RowMenus ? &set.menus : row == RowMusic ? &set.music : nullptr; }
int levelOf(int row, const Settings& set) { return row == RowVolume ? (set.muted ? 0 : set.volume) : *levelOf(row, const_cast<Settings&>(set)); }
bool slides(int row) { return row >= RowVolume && row <= RowMenus; }
}

bool SettingsPage::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, glm::vec2 at, Settings& set, float dt) {
  sound_ = nullptr;
  if (catching_ >= 0) {                        // the next key is the one
    asks_ = true;
    if (const int code = in.newest(); code == GLFW_KEY_ESCAPE || in.padded() || in.focusLost()) catching_ = -1, sound_ = "back";
    else if (code >= 0 && !Bindings::allowed(code)) sound_ = "deny";
    else if (code >= 0) set.keys.set(catching_, code), set.changed = true, catching_ = -1, sound_ = "press";
    return true;
  }
  if (in.back()) { sound_ = "back"; return false; }
  const float k = menuScale(screen);
  const glm::vec2 p = pointer / k;
  const auto open = [&](int tab) { tab_ = tab, focus_ = {}, sliding_ = false, sound_ = "page"; };
  if (const int turn = int(in.keyPressed(GLFW_KEY_E) || in.padPressed(Pad::RB)) - int(in.keyPressed(GLFW_KEY_Q) || in.padPressed(Pad::LB))) { open((tab_ + turn + kTabs) % kTabs); return true; }
  std::vector<Choice> list;
  const std::vector<Row>& rows = rowsOf(tab_);
  const auto add = [&](int id, const Box& b) { list.push_back({id, {b.pos * k, b.size * k}}); };
  for (size_t i = 0; i < rows.size(); ++i) add(rows[i], rowBox(at, int(i)));
  const std::vector<int> actions = keysOf(eyes_);
  if (tab_ == Keys) {
    for (size_t i = 0; i < actions.size(); ++i) add(RowKey + actions[i], keyBox(at, int(i)));
    for (const int id : {RowKeysUsual, RowKeysEyes, RowKeysReset}) add(id, wideBox(at, id - RowKeysUsual));
  }
  add(RowBack, backBox(at));
  for (int t = 0; t < kTabs; ++t) if (tabBox(at, t).has(p) || focus_.on == RowTab + t) add(RowTab + t, tabBox(at, t));        // for the pointer; keys and controllers have Q and E
  const Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  if (did.moved) sound_ = "move";
  if (did.pressed == RowKeysUsual || did.pressed == RowKeysEyes) { eyes_ = did.pressed == RowKeysEyes, sound_ = "press"; return true; }
  if (did.pressed == RowKeysReset) { set.keys.reset(), set.changed = true, sound_ = "press"; return true; }
  if (did.pressed >= RowKey) { catching_ = did.pressed - RowKey, sound_ = "press"; return true; }
  if (tab_ == Keys && did.pressed < RowTab) { if (did.pressed == RowBack) sound_ = "back"; return did.pressed != RowBack; }
  if (did.pressed >= RowTab) { open(did.pressed - RowTab); return true; }
  const auto place = std::find(rows.begin(), rows.end(), focus_.on);
  const Box c = control(rowBox(at, int(place - rows.begin())));
  const bool clicked = in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT);
  if (!in.buttonDown(GLFW_MOUSE_BUTTON_LEFT)) sliding_ = false;
  int turn = did.turned;
  if (slides(focus_.on) && ((clicked && c.has(p)) || sliding_)) {          // straight to where the pointer is
    sliding_ = true;
    const int want = int(std::lround(saturate((p.x - c.pos.x) / (c.size.x - 62)) * 10)) * 10;
    if (want == levelOf(focus_.on, std::as_const(set))) return true;
    if (int* level = levelOf(focus_.on, set)) *level = want; else set.volume = want, set.muted = false;
    set.changed = true, sound_ = "slide";
    return true;
  }
  if (did.pressed == RowBack) { sound_ = "back"; return false; }
  const bool pressed = did.pressed >= 0;
  if (!pressed && !turn) return true;
  if (slides(focus_.on) && !turn && clicked) return true;                  // beside the slider
  switch (focus_.on) {
    case RowVolume: set.turn(turn ? turn : 1, !turn); break;
    case RowFight: case RowAround: case RowMusic: case RowMenus: { int& level = *levelOf(focus_.on, set); level = turn ? std::clamp(level + 10 * turn, 0, 100) : level >= 100 ? 0 : level + 10; break; }
    case RowQuality: set.quality = turn ? std::clamp(set.quality + turn, -1, 2) : (set.quality + 2) % 4 - 1; break;
    case RowScale: {                               // Auto, then 50 to 100
      const int now = set.scale ? set.scale / 10 - 4 : 0, next = turn ? std::clamp(now + turn, 0, 6) : (now + 1) % 7;
      set.scale = next ? (next + 4) * 10 : 0;
      break;
    }
    case RowSync: set.vsync = !set.vsync; break;
    case RowLimit: {
      const int n = int(std::size(Settings::kLimits)), now = int(std::find(std::begin(Settings::kLimits), std::end(Settings::kLimits), set.limit) - std::begin(Settings::kLimits)) % n;
      set.limit = Settings::kLimits[turn ? std::clamp(now + turn, 0, n - 1) : (now + 1) % n];
      break;
    }
    case RowShake: set.shake = turn ? std::clamp(set.shake + 50 * turn, 0, 100) : (set.shake + 50) % 150; break;
    case RowHud: set.hud = turn ? std::clamp(set.hud + 10 * turn, 80, 120) : set.hud >= 120 ? 80 : set.hud + 10; break;
    case RowSides: set.sides = (set.sides + (turn ? turn : 1) + 3) % 3; break;
    case RowCalm: set.calm = !set.calm; break;
    case RowNumbers: set.numbers = !set.numbers; break;
    case RowReplay: set.replays = !set.replays; break;
    case RowPicks: set.picks = !set.picks; break;
    case RowFullscreen: set.fullscreen = !set.fullscreen; break;
    case RowFrames: set.frames = !set.frames; break;
    case RowHelp: set.aimHelp = !set.aimHelp; break;
    case RowLook: set.look = turn ? std::clamp(set.look + 10 * turn, 20, 300) : set.look >= 300 ? 20 : set.look + 10; break;
    case RowBeat: set.beat = turn ? std::clamp(set.beat + 10 * turn, -100, 150) : set.beat >= 150 ? -100 : set.beat + 10; break;
    default: return true;
  }
  set.changed = true;
  const auto turned = [&](bool on) { return on ? "on" : "off"; };
  switch (focus_.on) {
    case RowSync: sound_ = turned(set.vsync); break;
    case RowNumbers: sound_ = turned(set.numbers); break;
    case RowReplay: sound_ = turned(set.replays); break;
    case RowPicks: sound_ = turned(set.picks); break;
    case RowFullscreen: sound_ = turned(set.fullscreen); break;
    case RowFrames: sound_ = turned(set.frames); break;
    case RowHelp: sound_ = turned(set.aimHelp); break;
    default: sound_ = "slide";
  }
  return true;
}

void SettingsPage::draw(Ui& ui, glm::vec2 at, const Settings& set) const {
  struct Words { const char *name, *note; };
  const auto words = [&](Row r) -> Words {
    switch (r) {
      case RowShake: return {"Camera shake", "How hard blows rattle the view"};
      case RowHud: return {"Display size", "Health, abilities and scores over the fight"};
      case RowSides: return {"Side colours", set.sides == 0 ? "You, your team and opponents" : set.sides == 1 ? "For eyes that see red and green alike" : "For eyes that see blue and yellow alike"};
      case RowCalm: return {"Calm flashes", "Dim flashes, and less red when you are hit"};
      case RowNumbers: return {"Damage numbers", "Over whoever is hit"};
      case RowPicks: return {"Ban and pick", "Online, in lobbies you open from now on"};
      case RowReplay: return {"Replays", "The last blow of a round, from the other side"};
      case RowHelp: return {"Aim help", controllerName().empty() ? "Bends a controller's aim. None is connected" : "Bends the controller's aim to an opponent"};
      case RowLook: return {"Look speed", "Halden Roe only: how fast his view turns"};
      case RowQuality: return {"Picture quality", "Lower is faster. Auto follows your PC"};
      case RowScale: return {"Picture scale", "Lower is faster. Auto drops only if it must"};
      case RowSync: return {"Vertical sync", "Off reacts sooner, but the picture may tear"};
      case RowLimit: return {"Frame limit", "Keeps the PC cooler and quieter"};
      case RowFullscreen: return {"Fullscreen", "F11 does the same"};
      case RowFrames: return {"Show speed", "F3 does the same, F4 copies it"};
      case RowVolume: return {"Volume", "Of everything. M turns it off and on"};
      case RowFight: return {"Fight", "Blows, abilities, steps, songs"};
      case RowAround: return {"Surroundings", "Wind, water and the place itself"};
      case RowMusic: return {"Music", "Of the menus and the fighters"};
      case RowMenus: return {"Menus", "Buttons and the end of a match"};
      case RowBeat: return {"Beat timing", "Ambrose Pell: raise it if you press late"};
      default: return {"", ""};
    }
  };
  const auto word = [&](Row r) -> std::string {
    constexpr const char* kQuality[] = {"Auto", "Low", "Medium", "High"};
    switch (r) {
      case RowShake: return set.shake == 0 ? "Off" : set.shake < 100 ? "Half" : "Full";
      case RowLook: return std::to_string(set.look) + "%";
      case RowHud: return std::to_string(set.hud) + "%";
      case RowSides: return set.sides == 0 ? "Usual" : set.sides == 1 ? "Blue, orange" : "Teal, red";
      case RowQuality: return kQuality[set.quality + 1];
      case RowScale: return set.scale ? std::to_string(set.scale) + "%" : "Auto";
      case RowLimit: return set.limit ? std::to_string(set.limit) + " fps" : "None";
      case RowBeat: return (set.beat > 0 ? "+" : "") + std::to_string(set.beat) + " ms";
      default: return (r == RowNumbers ? set.numbers : r == RowCalm ? set.calm : r == RowReplay ? set.replays : r == RowPicks ? set.picks : r == RowFullscreen ? set.fullscreen : r == RowFrames ? set.frames : r == RowSync ? set.vsync : set.aimHelp) ? "On" : "Off";
    }
  };
  for (int t = 0; t < kTabs; ++t) {
    const Box b = tabBox(at, t);
    const bool open = tab_ == t, on = focus_.on == RowTab + t;
    if (open) ui.shade(b, with(kBrass, .30f), with(kBrass, .06f), {0, 1}, 3), ui.rect({{b.pos.x, b.bottom() - 3}, {b.size.x, 3}}, kBrass);
    else ui.rect(b, {.055f, .057f, .068f, on ? .95f : .70f}, 3);
    ui.frame(b, open ? with(kBrass, .9f) : with(kBone, on ? .45f : .14f), 1, 3);
    ui.text(b.mid(), kTabNames[t], {21, open || on ? kBone : kDim, kNarrow, .06f, 1, 0});
  }
  const float middle = tabBox(at, 0).mid().y, end = tabBox(at, kTabs - 1).right() + 10;
  ui.key({at.x + 24 - Ui::keyWidth("Q", 24), middle}, "Q", 24), ui.key({end, middle}, "E", 24);
  if (tab_ == Keys) {
    const std::vector<int> actions = keysOf(eyes_);
    for (size_t i = 0; i < actions.size(); ++i) {
      const int a = actions[i], code = set.keys.of(a);
      const Bindings::Action& it = Bindings::actions()[size_t(a)];
      const Box b = keyBox(at, int(i));
      const bool on = focus_.on == RowKey + a, waits = catching_ == a;
      const float glow = on || waits ? ease(focus_.lit) : 0;
      if (on || waits) ui.shade(b, with(kBrass, .22f * glow), with(kBrass, .03f), {1, 0}), ui.rect({b.pos, {2, b.size.y}}, with(kGlow, glow));
      ui.rect({{b.pos.x, b.bottom() + 1}, {b.size.x, 1}}, with(kBone, .07f));
      ui.text({b.pos.x + 14, b.mid().y}, it.name, {19, on ? kGlow : kBone, kNarrow, .03f, 0, 0});
      if (waits) ui.text({b.right() - 10, b.mid().y}, "Press a key", {17, kGlow, kNarrow, .04f, 2, 0});
      else if (code == Bindings::kNone) ui.text({b.right() - 10, b.mid().y}, "None", {17, kBad, kNarrow, .04f, 2, 0});
      else if (const std::string name = "=" + Bindings::name(code); !controllerPrompts()) ui.key({b.right() - 10 - Ui::keyWidth(name, 23), b.mid().y}, name, 23, code == it.standard ? .75f : 1.f);
      else ui.text({b.right() - 10, b.mid().y}, name.substr(1), {17, kDim, kNarrow, .04f, 2, 0});
    }
    button(ui, wideBox(at, 0), "Most", focus_.on == RowKeysUsual || !eyes_, true, focus_.on == RowKeysUsual ? focus_.lit : 1.f);
    button(ui, wideBox(at, 1), "Halden", focus_.on == RowKeysEyes || eyes_, true, focus_.on == RowKeysEyes ? focus_.lit : 1.f);
    button(ui, wideBox(at, 2), "Standard", focus_.on == RowKeysReset, !set.keys.standard(), focus_.lit);
  }
  const std::vector<Row>& rows = rowsOf(tab_);
  for (size_t place = 0; place < rows.size(); ++place) {
    const Row i = rows[place];
    const Box b = rowBox(at, int(place)), c = control(b);
    const bool on = focus_.on == i;
    const float glow = on ? ease(focus_.lit) : 0, y = b.mid().y;
    if (on) ui.shade(b, with(kBrass, .20f * glow), with(kBrass, .02f), {1, 0});
    if (on) ui.rect({b.pos, {2, b.size.y}}, with(kGlow, glow));
    ui.rect({{b.pos.x, b.bottom() + 3}, {b.size.x, 1}}, with(kBone, .08f));
    ui.text({b.pos.x + 18, y - 9}, words(i).name, {23, on ? kGlow : kBone, kNarrow, .04f, 0, 0});
    ui.text({b.pos.x + 18, y + 13}, Ui::fit(words(i).note, c.pos.x - b.pos.x - 30, {13, kFaint, kPlain}), {13, kDim, kPlain, 0, 0, 0});
    if (slides(i)) {
      const float w = c.size.x - 62, level = float(levelOf(i, set)) / 100;
      ui.rect({{c.pos.x, y - 2}, {w, 4}}, with(kBone, .14f), 2);
      ui.shade({{c.pos.x, y - 2}, {w * level, 4}}, kBrass, kGlow, {1, 0}, 2);
      ui.sign(Sign::Fang, {c.pos.x + w * level, y - 5}, 9, on ? kGlow : kBone);
      ui.text({c.right(), y}, level > 0 ? std::to_string(int(std::lround(level * 100))) : "Off", {22, kBone, kNarrow, .02f, 2, 0});
      continue;
    }
    const std::string value = word(i);
    ui.sign(Sign::Left, {c.right() - 116, y}, 7, on ? kGlow : kFaint);
    ui.sign(Sign::Right, {c.right() - 4, y}, 7, on ? kGlow : kFaint);
    if (i == RowSides) { const glm::vec4 all[] = {kOwn, kMate, kFoe}; for (int n = 0; n < 3; ++n) ui.rect({{c.right() - 176 + 15 * float(n), y - 6}, {12, 12}}, all[n], 2); }
    ui.text({c.right() - 60, y}, value, {i == RowSides ? 18.f : 22.f, value == "Off" || value == "None" ? kDim : kBone, kNarrow, .04f, 1, 0});
  }
  button(ui, backBox(at), "Back", focus_.on == RowBack, true, focus_.lit);
}

std::string sourceName(const Content& content, const Roster& roster, const Source& s) {
  if (s.item >= 0) return content.shop.items[size_t(s.item)].name;
  if (s.def < 0) return "The hunger";
  if (s.slot == Source::kWild) return content.defs[size_t(s.def)].name;
  if (s.called >= 0) return content.defs[size_t(s.called)].name;
  if (s.slot < 0) return "Other effects";
  for (const RosterMove& m : roster.of(s.def).moves) if (m.slot == s.slot && !m.special) return m.name;
  return content.defs[size_t(s.def)].ability(s.slot, 0).name;
}
void drawSource(Ui& ui, const Content& content, const Roster& roster, const Source& s, Box b) {
  ui.rect(b.grown(1), with(kInk, .9f), 3);
  if (s.item >= 0) { drawItem(ui, content, s.item, b, 1); return; }
  const RosterMove* move = nullptr;
  if (s.def >= 0 && s.slot >= 0) for (const RosterMove& m : roster.of(s.def).moves) if (m.slot == s.slot && !m.special && !move) move = &m;
  if (move) ui.picture(move->icon, b, move->icon >= 64 ? glm::vec4(1) : glm::vec4(move->color, 1), 3);
  else ui.rect(b, kSlate, 3), ui.sign(Sign::Fang, b.mid(), b.size.x * .27f, s.def < 0 ? kBad : kBrass);
  ui.frame(b, with(kBone, .22f), 1, 3);
}

std::vector<Box> MoveList::layout(const RosterEntry& r, glm::vec2 at, float width) {
  std::vector<Box> out;
  for (const RosterMove& m : r.moves) {
    const size_t lines = Ui::wrap(m.text, width - 84, {14.5f}).size();
    const float h = std::max(66.f, 40 + float(m.text.empty() ? 0 : lines) * 19);
    out.push_back({at, {width, h}});
    at.y += h + 7;
  }
  return out;
}
void MoveList::draw(Ui& ui, const RosterEntry& r, const std::vector<Box>& boxes, int on, float lit, bool dark) {
  const FightKeys keys(r.eyes);
  const float a = ui.alpha;
  for (size_t i = 0; i < r.moves.size() && i < boxes.size(); ++i) {
    const RosterMove& m = r.moves[i];
    const Box& b = boxes[i];
    const bool lits = int(i) == on, ult = m.slot == Ult;
    const float glow = lits ? ease(lit) : 0;
    if (dark) ui.rect(b, {.022f, .023f, .029f, .66f}, 2);
    if (lits) ui.shade(b, with(kBrass, .24f * glow), with(kBrass, .03f * glow), {1, 0}, 2), ui.rect({b.pos, {2, b.size.y}}, with(kGlow, glow));
    const Box icon{b.pos + glm::vec2(9, 8), {50, 50}};
    ui.rect(icon, {.03f, .031f, .038f, 1}, 3);
    ui.picture(m.icon, icon, m.icon >= 64 ? glm::vec4(1) : glm::vec4(m.color, 1), 3);
    ui.frame(icon, ult ? with(kBrass, .9f) : with(kBone, .22f), 1, 3);
    ui.text({b.pos.x + 72, b.pos.y + 18}, m.name, {21, lits ? kGlow : ult ? kBrass : kBone, kNarrow, .03f, 0, dark ? .3f : .8f});
    ui.key({b.right() - 10 - Ui::keyWidth(m.key, 23), b.pos.y + 18}, m.key, 23, .9f);
    ui.paragraph({b.pos.x + 72, b.pos.y + 39}, b.size.x - 84, m.text, {14.5f, with(kDim, 1), kPlain, 0, 0, dark ? .3f : .8f}, 1.31f);
  }
  ui.alpha = a;
}

namespace {
// As the numbers over the heads of those who are hit.
glm::vec4 typeColor(DamageType t) { return t == DamageType::Magical ? glm::vec4(.76f, .68f, .98f, 1) : glm::vec4(1.f, .87f, .52f, 1); }
glm::vec4 lineColor(const AbilityInfo::Line& l) { return l.gives == AbilityInfo::Gives::Health ? kGood : l.gives == AbilityInfo::Gives::Shield ? kShield : typeColor(l.type); }
constexpr float kSheet = 352, kPad = 15;

// Draws it with its upper left corner there, or only measures it. Returns the height.
float abilitySheet(Ui& ui, const AbilityInfo& info, const std::string& key, glm::vec2 at, bool draw) {
  const float wide = kSheet - 2 * kPad, x = at.x + kPad;
  float y = at.y + kPad;
  const auto words = [&](const std::string& text, const Letters& l, float lines) {
    if (draw) ui.paragraph({x, y + l.size * .5f}, wide, text, l, lines);
    y += float(Ui::wrap(text, wide, l).size()) * l.size * lines;
  };
  if (draw) {
    ui.text({x, y + 9}, info.name, {23, kBone, kNarrow, .03f});
    if (!key.empty()) ui.key({at.x + kSheet - kPad - Ui::keyWidth(key, 23), y + 9}, key, 23, .9f);
  }
  y += 29;
  const bool hurts = std::any_of(info.lines.begin(), info.lines.end(), [](const AbilityInfo::Line& l) { return l.gives == AbilityInfo::Gives::Damage; });
  if (!hurts) { if (draw) ui.text({x, y + 9}, "No damage", {18, kDim, kNarrow, .03f}); y += 25; }
  for (const AbilityInfo::Line& l : info.lines) {
    const bool damage = l.gives == AbilityInfo::Gives::Damage, changed = amountText(l.amount) != amountText(l.usual);
    if (draw) {
      const glm::vec4 c = lineColor(l);
      float to = x + ui.text({x, y + 12}, amountText(l.amount), {28, c, kNarrow, 0}) + 8;
      to += ui.text({to, y + 13}, damage ? std::string(damageName(l.type)) + " damage" + (l.perSecond ? " a second" : "") : l.gives == AbilityInfo::Gives::Health ? "health" : "shield", {18, c, kNarrow, .03f});
      if (changed) ui.text({at.x + kSheet - kPad, y + 13}, "normally " + amountText(l.usual), {15.5f, l.amount > l.usual ? kGood : kBad, kNarrow, .02f, 2});
    }
    y += 28;
    words(l.how, {15, kDim, kPlain}, 1.3f);
    y += 7;
  }
  if (!info.about.empty()) {
    if (draw) ui.rect({{x, y}, {wide, 1}}, with(kBone, .10f));
    y += 9;
    words(info.about, {16, with(kBone, .92f), kPlain}, 1.38f);
    y += 5;
  }
  for (const std::string& note : info.notes) words(note + ".", {15, kDim, kPlain}, 1.3f), y += 2;
  if (!info.facts.empty()) {
    const Letters l{15.5f, kBrass, kNarrow, .03f};
    y += 5;
    std::string line;
    for (const std::string& fact : info.facts) {   // a number stays with its unit
      const std::string longer = line.empty() ? fact : line + "     " + fact;
      if (!line.empty() && Ui::width(longer, l) > wide) words(line, l, 1.3f), line = fact;
      else line = longer;
    }
    words(line, l, 1.3f);
  }
  return y + kPad - 5 - at.y;
}
void sheet(Ui& ui, Box b) { ui.layer(), ui.soft(b, {0, 0, 0, .5f}, 18, 3), ui.rect(b, with(kInk, .965f), 3), ui.frame(b, with(kBone, .14f), 1, 3), ui.rule({b.mid().x, b.pos.y}, b.size.x * .85f, with(kBrass, .9f)); }
}

void drawAbility(Ui& ui, const AbilityInfo& info, const std::string& key, glm::vec2 foot) {
  const float tall = abilitySheet(ui, info, key, {0, 0}, false);
  const glm::vec2 at(std::clamp(foot.x - kSheet / 2, 10.f, std::max(10.f, ui.room.x - kSheet - 10)), std::max(10.f, foot.y - tall));
  sheet(ui, {at, {kSheet, tall}});
  abilitySheet(ui, info, key, at, true);
}

void drawMoveDetails(Ui& ui, const Content& content, const RosterEntry& r, const std::vector<Box>& rows, glm::vec2 pointer, const World* world, const Fighter* fighter, bool words) {
  for (size_t i = 0; i < rows.size() && i < r.moves.size(); ++i) {
    if (!pixels(ui, rows[i]).has(pointer)) continue;
    const FightKeys keys(r.eyes);
    const RosterMove& m = r.moves[i];
    const CharacterDef& d = content.defs[size_t(r.def)];
    const std::vector<LastingDef> kinds = lastingOf(content.defs, content.shop);
    const auto place = [&](float tall) {         // beside the line, on the side with more room
      const Box& row = rows[i];
      return glm::vec2(row.mid().x > ui.room.x / 2 ? row.pos.x - kSheet - 14 : row.right() + 14, std::clamp(row.pos.y, 10.f, std::max(10.f, ui.room.y - tall - 10)));
    };
    std::vector<int> choices;                    // those that are always there to be chosen, not what a second press does
    for (int n = 0; n < d.choices(m.slot); ++n) if (!d.ability(m.slot, n).free()) choices.push_back(n);
    if (m.special || choices.size() < 2) {
      AbilityInfo info = m.special ? describeSpecial(content.defs, kinds, r.def, world, fighter) : describe(content.defs, kinds, r.def, m.slot, 0, world, fighter);
      if (m.special) info.about = r.special;
      const float tall = abilitySheet(ui, info, m.key, {0, 0}, false);
      const glm::vec2 at = place(tall);
      sheet(ui, {at, {kSheet, tall}});
      abilitySheet(ui, info, m.key, at, true);
      return;
    }
    constexpr float kLine = 27;
    const Letters small{15, kDim, kPlain};
    const float said = words && !m.text.empty() ? float(Ui::wrap(m.text, kSheet - 2 * kPad, small).size()) * small.size * 1.35f + 8 : 0;
    const float tall = 2 * kPad + 30 + said + kLine * float(choices.size());
    const glm::vec2 at = place(tall);
    sheet(ui, {at, {kSheet, tall}});
    ui.text({at.x + kPad, at.y + kPad + 9}, m.name, {23, kBone, kNarrow, .03f});
    ui.key({at.x + kSheet - kPad - Ui::keyWidth(m.key, 23), at.y + kPad + 9}, m.key, 23, .9f);
    if (said > 0) ui.paragraph({at.x + kPad, at.y + kPad + 36}, kSheet - 2 * kPad, m.text, small, 1.35f);
    float y = at.y + kPad + 30 + said + kLine / 2;
    for (const int n : choices) {
      const AbilityInfo info = describe(content.defs, kinds, r.def, m.slot, n, world, fighter);
      const std::string text = brief(info);
      ui.rect({{at.x + kPad, y - kLine / 2}, {kSheet - 2 * kPad, 1}}, with(kBone, .07f));
      ui.text({at.x + kPad, y}, info.name, {17, kBone, kNarrow, .03f});
      const bool hurts = !info.lines.empty() && info.lines.front().gives == AbilityInfo::Gives::Damage;
      ui.text({at.x + kSheet - kPad, y}, text + (hurts ? std::string(" ") + damageName(info.lines.front().type) : ""), {17, info.lines.empty() ? kFaint : lineColor(info.lines.front()), kNarrow, .02f, 2});
      y += kLine;
    }
    return;
  }
}

void drawControls(Ui& ui, glm::vec2 at, float width, const CharacterDef* own, float pitch) {
  const auto has = [&](bool there) { return !own || there; };
  const auto changes = [&] { for (int s = 0; s < kInputSlots; ++s) if (own->choices(s) > 1) return true; return false; };
  const bool night = has(own && std::any_of(own->things.begin(), own->things.end(), [](const ThingDef& t) { return t.glare.exists(); })), deck = has(own && own->deck.exists()), eyes = has(own && own->eyes.exists()),
             turns = has(own && own->flat), songs = has(own && own->music.exists()), orders = has(own && std::any_of(own->things.begin(), own->things.end(), [](const ThingDef& t) { return t.orders.exists(); }));
  const auto only = [&](const char* name, const char* what) { return own ? std::string(1, char(std::toupper(static_cast<unsigned char>(what[0])))) + (what + 1) : std::string(name) + " only: " + what; };
  const auto line = [&](float used, const std::string& what) {      // two lines rather than one that leaves the screen
    const float from = std::max(150.f, used + 12);
    const Letters large{19, kDim, kNarrow, .03f, 0, .5f}, small{17, kDim, kNarrow, .03f, 0, .5f};
    if (Ui::width(what, large) <= width - from) ui.text({at.x + from, at.y}, what, large);
    else {
      const std::vector<std::string> lines = Ui::wrap(what, width - from, small);
      for (size_t i = 0; i < lines.size(); ++i) ui.text({at.x + from, at.y + (float(i) - float(lines.size() - 1) / 2) * 19}, lines[i], small);
    }
    ui.rect({{at.x, at.y + pitch / 2}, {width, 1}}, with(kBone, .06f));
    at.y += pitch;
  };
  if (controllerPrompts()) {
    const auto row = [&](std::initializer_list<Knob> knobs, const std::string& what) {
      float x = at.x;
      for (const Knob k : knobs) x += ui.knob({x, at.y}, k, 28) + 6;
      line(x - at.x - 6, what);
    };
    row({Knob::LeftStick}, "Move"), row({Knob::RightStick}, "Aim. Tilt it less to aim closer"), row({Knob::RT}, "Attack");
    if (!own || !eyes) row({Knob::RB, Knob::LB, Knob::LT}, "Skills");
    else row({Knob::RB, Knob::LB, Knob::B}, "Skills");
    row({Knob::Y}, "Ultimate. In menus: ready, next, start"), row({Knob::A, Knob::LeftPress}, "Dash or leap");
    if (!own) row({Knob::X}, "Reload. Or grow a card, order a piece, turn the plane, change fly");
    else if (deck || orders || turns) row({Knob::X}, deck ? "Grow a card" : orders ? "Order a piece" : "Turn the plane");
    else if (own->swarm.exists()) row({Knob::X}, "Change to another fly");
    else if (own->loads() && own->rockets() < 0) row({Knob::X}, "Reload");
    if (!own || changes()) row({Knob::Sideways}, "Change weapon, or choose for a held skill");
    row({Knob::Up, Knob::Down, Knob::RightPress}, "Use items");
    if (!own) row({Knob::B}, "Orsin Vale: pick a new card. Hask: camera view");
    else if (deck || night) row({Knob::B}, deck ? "Hold to pick a new card" : "A camera's picture on the whole screen");
    if (eyes) row({Knob::LT, Knob::B}, only("Halden Roe", "look down the sights, third skill"));
    row({Knob::View}, "Abilities. Hold it for the scores"), row({Knob::Menu}, "Menu");
    return;
  }
  std::optional<FightKeys> chosen(std::in_place, own && eyes);
  const bool changed = FightKeys::changed();
  const auto row = [&](std::initializer_list<const char*> keys, const std::string& what) {
    float x = at.x;
    for (const char* k : keys) x += ui.key({x, at.y}, k, 28) + 5;
    line(x - at.x - 5, what);
  };
  row({"W", "A", "S", "D"}, "Move"), row({"LMB"}, "Attack, towards the pointer");
  if (own && eyes) row({"RMB"}, "Look down the sights"), row({"1", "2", "3", "4"}, "Take one of the guns"), row({"R"}, "Reload"), row({"Q", "E", "F"}, "Skills"), row({"T"}, "Ultimate");
  else {
    row({"1", "2", "3"}, changed ? "Skills" : deck || orders ? "Skills. Also Q, E and F" : "Skills. Also RMB, E and F"), row({"R"}, "Ultimate");
    if (own && (deck || orders)) row({"RMB"}, deck ? "Grow a card that flies" : "Order a piece");
  }
  row({"Space"}, "Dash or leap");
  if (own && turns) row({"Wheel"}, changed ? "Turn the nose by a quarter" : "Turn the nose by a quarter. Also V");
  else if (!own || changes()) row({"Wheel"}, eyes && own ? "Change weapon" : "Change weapon, or choose while a skill's key is held");
  row({"Z", "X", "C"}, "Use items");
  if (deck) row({"G"}, only("Orsin Vale", "hold to pick a new card"));
  if (songs) row({"G"}, only("Ambrose Pell", "easy or hard notes, or end a song"));
  if (own && songs) row({"Wheel"}, "Speed of the songs. Also V");
  if (night) row({"T"}, only("Hask", "a camera's picture on the whole screen"));
  if (!own) {
    chosen.emplace(true);
    row({"Sights", "R", "T"}, "Halden Roe only: sights, reload, ultimate. 1 to 4 are his guns");
    chosen.emplace(false);
  }
  row({"B", "N"}, "In a team: go here, help");
  row({"Tab"}, "Hold it for the scores");
  row({"H"}, "Show the abilities during a fight"), row({"Esc"}, "Menu");
}

void drawPortrait(Ui& ui, const Content& c, const RosterEntry& r, Box b, float bright, float radius) {
  const CharacterDef& d = c.defs[size_t(r.def)];
  const glm::vec3 calm = glm::mix(d.color, glm::vec3((d.color.r + d.color.g + d.color.b) / 3), .42f);
  ui.shade(b, {(calm * .40f + .02f) * bright, 1}, {(calm * .07f + .02f) * bright, 1}, {0, 1}, radius);
  if (r.portrait >= 0) {
    // A card shows the fighter in their scene with the face above the name, a small box the face alone. The part has the shape of the box.
    const bool small = b.size.y < 80;
    const float aspect = b.size.x / b.size.y, tall = (small ? r.close.z : std::max(.86f, r.close.z)) / std::max(aspect, 1.f), wide = tall * aspect;
    const glm::vec2 from = glm::clamp(glm::vec2((small ? r.close.x : (r.close.x + .5f) / 2) - wide / 2, r.close.y - tall * (small ? .5f : .44f)), glm::vec2(0), glm::vec2(1 - wide, 1 - tall));
    const glm::vec4 part(from, from + glm::vec2(wide, tall));
    ui.picture(r.portrait, b, {bright, bright, bright, 1}, radius, part);
  } else ui.text(b.mid(), d.name.substr(0, 1), {b.size.y * .6f, {bright * kBone.r, bright * kBone.g, bright * kBone.b, 1}, kTitle, 0, 1, 0});
}
}
