#include "pages.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include "mathx.h"
namespace vor {
using namespace tone;
namespace {
enum Row { RowVolume, RowQuality, RowShake, RowNumbers, RowFullscreen, RowFrames, RowHelp, RowLook, RowBeat, RowBack };
constexpr float kRow = 49, kStart = 0;
Box rowBox(glm::vec2 at, int i) { return i == RowBack ? Box{at + glm::vec2(0, kStart + kRow * float(RowBack) + 34), {200, 48}} : Box{at + glm::vec2(0, kStart + kRow * float(i)), {SettingsPage::kSize.x, kRow - 7}}; }
Box control(const Box& row) { return {{row.right() - 270, row.pos.y}, {250, row.size.y}}; }
}

bool SettingsPage::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, glm::vec2 at, Settings& set, float dt) {
  sound_ = nullptr;
  if (in.back()) { sound_ = "back"; return false; }
  const float k = menuScale(screen);
  std::vector<Choice> list;
  for (int i = 0; i <= RowBack; ++i) { const Box b = rowBox(at, i); list.push_back({i, {b.pos * k, b.size * k}}); }
  const Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  if (did.moved) sound_ = "move";
  const Box c = control(rowBox(at, focus_.on));
  const glm::vec2 p = pointer / k;
  const bool clicked = in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT);
  if (!in.buttonDown(GLFW_MOUSE_BUTTON_LEFT)) sliding_ = false;
  int turn = did.turned;
  if (focus_.on == RowVolume && ((clicked && c.has(p)) || sliding_)) {          // straight to where the pointer is
    sliding_ = true;
    const int want = int(std::lround(saturate((p.x - c.pos.x) / (c.size.x - 62)) * 10)) * 10;
    if (want != (set.muted ? 0 : set.volume)) set.volume = want, set.muted = false, set.changed = true, sound_ = "move";
    return true;
  }
  if (did.pressed == RowBack) { sound_ = "back"; return false; }
  const bool pressed = did.pressed >= 0;
  if (!pressed && !turn) return true;
  switch (focus_.on) {
    case RowVolume: if (turn || !clicked) set.turn(turn ? turn : 1, !turn); break;
    case RowQuality: set.quality = turn ? std::clamp(set.quality + turn, -1, 2) : (set.quality + 2) % 4 - 1; break;
    case RowShake: set.shake = turn ? std::clamp(set.shake + 50 * turn, 0, 100) : (set.shake + 50) % 150; break;
    case RowNumbers: set.numbers = !set.numbers; break;
    case RowFullscreen: set.fullscreen = !set.fullscreen; break;
    case RowFrames: set.frames = !set.frames; break;
    case RowHelp: set.aimHelp = !set.aimHelp; break;
    case RowLook: set.look = turn ? std::clamp(set.look + 10 * turn, 20, 300) : set.look >= 300 ? 20 : set.look + 10; break;
    case RowBeat: set.beat = turn ? std::clamp(set.beat + 10 * turn, -100, 150) : set.beat >= 150 ? -100 : set.beat + 10; break;
    default: return true;
  }
  set.changed = true;
  sound_ = "press";
  return true;
}

void SettingsPage::draw(Ui& ui, glm::vec2 at, const Settings& set) const {
  constexpr std::pair<const char*, const char*> kRows[] = {{"Volume", "M turns the sound off and on"}, {"Picture quality", "Lower is faster. Auto follows your PC"}, {"Camera shake", "How hard blows rattle the view"}, {"Damage numbers", "Over whoever is hit"},
                                                           {"Fullscreen", "F11 does the same"}, {"Show speed", "F3 does the same, F4 copies it"}, {"Aim help", "Controller only: bends your aim to an opponent close to its line"}, {"Look speed", "Halden Roe only: how fast his view turns"}, {"Beat timing", "Ambrose Pell: raise it if you press late"}};
  const int volume = set.muted ? 0 : set.volume;
  for (int i = 0; i < RowBack; ++i) {
    const Box b = rowBox(at, i), c = control(b);
    const bool on = focus_.on == i;
    const float glow = on ? ease(focus_.lit) : 0, y = b.mid().y;
    if (on) ui.shade(b, with(kBrass, .20f * glow), with(kBrass, .02f), {1, 0});
    if (on) ui.rect({b.pos, {2, b.size.y}}, with(kGlow, glow));
    ui.rect({{b.pos.x, b.bottom() + 3}, {b.size.x, 1}}, with(kBone, .08f));
    ui.text({b.pos.x + 18, y - 9}, kRows[i].first, {23, on ? kGlow : kBone, kNarrow, .04f, 0, 0});
    const std::string more = i != RowHelp ? kRows[i].second : controllerName().empty() ? "Bends a controller's aim to an opponent. No controller found" : "Bends the aim to an opponent. Connected: " + controllerName();
    ui.text({b.pos.x + 18, y + 13}, Ui::fit(more, c.pos.x - b.pos.x - 30, {13, kFaint, kPlain}), {13, kFaint, kPlain, 0, 0, 0});
    if (i == RowVolume) {
      const float w = c.size.x - 62;
      ui.rect({{c.pos.x, y - 2}, {w, 4}}, with(kBone, .14f), 2);
      ui.shade({{c.pos.x, y - 2}, {w * float(volume) / 100, 4}}, kBrass, kGlow, {1, 0}, 2);
      ui.sign(Sign::Fang, {c.pos.x + w * float(volume) / 100, y - 5}, 9, on ? kGlow : kBone);
      ui.text({c.right(), y}, volume ? std::to_string(volume) : "Off", {22, kBone, kNarrow, .02f, 2, 0});
      continue;
    }
    constexpr const char* kQuality[] = {"Auto", "Low", "Medium", "High"};
    const std::string word = i == RowLook ? std::to_string(set.look) + "%" : i == RowBeat ? (set.beat > 0 ? "+" : "") + std::to_string(set.beat) + " ms" : i == RowQuality ? kQuality[set.quality + 1] : i == RowShake ? (set.shake == 0 ? "Off" : set.shake < 100 ? "Half" : "Full") : (i == RowNumbers ? set.numbers : i == RowFullscreen ? set.fullscreen : i == RowFrames ? set.frames : set.aimHelp) ? "On" : "Off";
    ui.sign(Sign::Left, {c.right() - 116, y}, 7, on ? kGlow : kFaint);
    ui.sign(Sign::Right, {c.right() - 4, y}, 7, on ? kGlow : kFaint);
    ui.text({c.right() - 60, y}, word, {22, word == "Off" ? kDim : kBone, kNarrow, .04f, 1, 0});
  }
  button(ui, rowBox(at, RowBack), "Back", focus_.on == RowBack, true, focus_.lit);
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

void drawControls(Ui& ui, glm::vec2 at, float width) {
  if (controllerPrompts()) {
    const std::pair<std::vector<Knob>, const char*> kRows[] = {{{Knob::LeftStick}, "Move"}, {{Knob::RightStick}, "Aim. Tilt it less to aim closer"}, {{Knob::RT}, "Attack"}, {{Knob::RB, Knob::LB, Knob::LT}, "Skills"}, {{Knob::Y}, "Ultimate. In menus: ready, next, start"},
                                                               {{Knob::A, Knob::LeftPress}, "Dash or leap"}, {{Knob::X}, "Grow a card, order a piece, turn the plane, or skill 1"}, {{Knob::Sideways}, "Change weapon, or choose for a held skill"}, {{Knob::Up, Knob::Down, Knob::RightPress}, "Use items"},
                                                               {{Knob::B}, "Orsin Vale: pick a new card. Hask: camera view"}, {{Knob::LT, Knob::B}, "Halden Roe only: look down the sights, reload"}, {{Knob::View}, "Show the abilities during a fight"}, {{Knob::Menu}, "Menu"}};
    for (const auto& [knobs, what] : kRows) {
      float x = at.x;
      for (const Knob k : knobs) x += ui.knob({x, at.y}, k, 28) + 6;
      ui.text({at.x + 150, at.y}, what, {19, kDim, kNarrow, .03f, 0, .5f});
      ui.rect({{at.x, at.y + 22}, {width, 1}}, with(kBone, .06f));
      at.y += 45;
    }
    return;
  }
  constexpr const char* kKeys[][5] = {{"W", "A", "S", "D", "Move"}, {"LMB", nullptr, nullptr, nullptr, "Attack, towards the pointer"}, {"1", "2", "3", nullptr, "Skills. Also RMB, E and F"}, {"R", nullptr, nullptr, nullptr, "Ultimate"},
                                      {"Space", nullptr, nullptr, nullptr, "Dash or leap"}, {"Wheel", nullptr, nullptr, nullptr, "Change weapon, or choose while a skill's key is held"}, {"Z", "X", "C", nullptr, "Use items"}, {"G", nullptr, nullptr, nullptr, "Orsin Vale only: hold to pick a new card"}, {"T", nullptr, nullptr, nullptr, "Hask only: a camera's picture on the whole screen"}, {"RMB", "R", "T", nullptr, "Halden Roe only: sights, reload, ultimate. 1 to 4 are his guns"}, {"H", nullptr, nullptr, nullptr, "Show the abilities during a fight"}, {"Esc", nullptr, nullptr, nullptr, "Menu"}};
  for (const auto& row : kKeys) {
    float x = at.x;
    for (int i = 0; i < 4 && row[i]; ++i) x += ui.key({x, at.y}, row[i], 28) + 5;
    ui.text({at.x + 150, at.y}, row[4], {19, kDim, kNarrow, .03f, 0, .5f});
    ui.rect({{at.x, at.y + 22}, {width, 1}}, with(kBone, .06f));
    at.y += 45;
  }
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
