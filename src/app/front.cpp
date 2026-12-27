#include "front.h"
#include <algorithm>
#include <chrono>
#include <GLFW/glfw3.h>
namespace vor {
using namespace tone;
namespace {
enum Id { IdFight = 1000, IdOnline, IdTraining, IdSettings, IdQuit, IdRounds, IdForward, IdBot, IdRematch, IdChange, IdMenu, IdLobby, IdItems, IdCamps, IdLevel = 1100, IdMove = 2000 };
constexpr float kEdge = 88;                      // from the sides of the screen
constexpr float kVersus = 3.1f;                  // seconds the two are shown at least
std::string clock(float seconds) { char t[24]; const int s = int(seconds + .5f); std::snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60); return t; }
}

void drawWordmark(Ui& ui, glm::vec2 c, float size, float in) {
  const Letters l{size, kBone, kLogo, glm::mix(.30f, .035f, in), 1, 0, .30f};
  const float a = ui.alpha, w = Ui::width("VORACITY", l);
  ui.alpha *= in;
  ui.soft({c - glm::vec2(w * .5f, size * .30f), {w, size * .60f}}, {0, 0, 0, .55f}, size * .35f, size * .2f);
  ui.text(c, "VORACITY", l);
  ui.alpha = a;
}

Front::Front(Content& c, const Roster& r, Settings& s, Stage& stage) : content_(c), roster_(r), settings_(s), stage_(stage),
  random_(uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())) {
  plan.rounds = settings_.rounds, plan.level = settings_.level, plan.draft = settings_.draft, plan.camps = settings_.camps;
  if (const int i = c.find(settings_.fighter); c.playable(i)) plan.me = i;
  if (const int i = c.find(settings_.rival); c.playable(i)) plan.rival = i;
  shown_ = roster_.at(plan.me);
}

void Front::go(Screen s) {
  screen_ = s;
  age_ = 0, leaving_ = -1;
  focus_ = {};
  dragging_ = false;
}
void Front::title() {
  go(Screen::Title);
  veil_ = 1;
  stage_.shot(Stage::Shot::Title, true);
  look(shown_);
}
void Front::menu() {
  const bool fresh = screen_ == Screen::Closed;
  go(Screen::Main);
  if (fresh) veil_ = 1;
  stage_.shot(Stage::Shot::Menu, fresh);
  look(roster_.at(plan.me));
}
void Front::choose() {
  const bool fresh = screen_ == Screen::Closed;
  go(Screen::Fighter);
  if (fresh) veil_ = 1;
  stage_.shot(Stage::Shot::Pick, fresh);
  look(focus_.on = roster_.at(plan.me));
}
void Front::rematch() {
  if (screen_ == Screen::Closed) veil_ = 1;
  go(Screen::Versus);
  stage_.one.set(plan.me), stage_.two.set(plan.rival);
  stage_.shot(Stage::Shot::Versus, veil_ > .5f);
  content_.begin(plan.rival, true), content_.begin(plan.me, true);
}
void Front::results(const MatchReport& r) {
  report_ = r;
  go(Screen::Results);
  veil_ = 1;
  const RosterEntry& winner = roster_.of(r.best().def);
  stage_.one.set(winner.def);
  stage_.one.win(winner.win);
  stage_.shot(Stage::Shot::Results, true);
}

void Front::look(int index) {
  die_ = index >= int(roster_.list.size());
  want_ = -1;
  if (!die_) {
    shown_ = index;
    content_.begin(shown().def, true);
    stage_.one.set(shown().def);
  }
}
void Front::random() {
  const int n = int(roster_.list.size());
  int to = int(random_.unit() * float(n)) % n;
  if (to == shown_ && n > 1) to = (to + 1 + int(random_.unit() * float(n - 1))) % n;
  look(to);
}

Box Front::forward(const Ui& ui) const {
  if (screen_ == Screen::Main) return {{kEdge, 282}, {430, 104}};
  const float w = std::clamp(ui.room.x * .19f, 230.f, 320.f);
  return {{ui.room.x - kEdge - w, ui.room.y - 184}, {w, 118}};
}
std::vector<Box> Front::strip(const Ui& ui) const {
  const float n = float(roster_.list.size() + 1), w = std::min(108.f, (forward(ui).pos.x - 26 - kEdge - 10 * (n - 1)) / n), h = w * 1.18f;
  std::vector<Box> out;
  for (float i = 0; i < n; ++i) out.push_back({{kEdge + i * (w + 10), ui.room.y - h - 66}, {w, h}});
  return out;
}
std::vector<Box> Front::moves(const Ui& ui) const {
  constexpr float kWidth = 418;
  const glm::vec2 at(ui.room.x - kEdge - kWidth, 104);
  std::vector<Box> list = MoveList::layout(shown(), at, kWidth);
  return list;
}

std::vector<Front::Button> Front::buttons(const Ui& ui) const {
  std::vector<Button> out;
  if (screen_ == Screen::Main) {
    const std::tuple<int, const char*, std::string> kItems[] = {{IdOnline, "Online", lobbyWaits_ ? "Your lobby is still open" : "Up to six players, everyone alone or in teams, through Steam"},
                                                                {IdTraining, "Training", "A dummy that doesn't hit back, and no clock"}, {IdSettings, "Settings", "Sound, picture and controls"}, {IdQuit, "Quit", "Leave the arena"}};
    out.push_back({IdFight, forward(ui), "Play", "Fight the bot"});
    float y = 420;
    for (const auto& [id, text, note] : kItems) out.push_back({id, {{kEdge, y}, {430, 58}}, text, note}), y += 66;
  }
  if (screen_ == Screen::Fighter) out.push_back({IdForward, forward(ui), "Next", "Choose your opponent"});
  if (screen_ == Screen::Rival) out.push_back({IdForward, forward(ui), plan.training ? "Start" : "Start fight", plan.training ? "Training" : std::string(kLevels[plan.level].name) + " bot, first to " + std::to_string(plan.rounds)});
  if (screen_ == Screen::Rival && !plan.training) {
    const float y = strip(ui).front().pos.y - 76;
    for (int i = 0; i < 4; ++i) out.push_back({IdLevel + i, {{kEdge + 96 + 96 * float(i), y}, {90, 44}}, kLevels[i].name, {}});
    out.push_back({IdRounds, {{kEdge + 96 + 4 * 96 + 16, y}, {216, 44}}, "First to " + std::to_string(plan.rounds) + (plan.rounds == 1 ? " round" : " rounds"), {}});
    if (!content_.shop.items.empty()) out.push_back({IdItems, {{kEdge + 96 + 4 * 96 + 16 + 224, y}, {180, 44}}, plan.draft ? "Items: Draft" : "Items: Shop", {}});
    if (!content_.arena.camps.empty()) out.push_back({IdCamps, {{kEdge + 96 + 4 * 96 + 16 + 224 + 188, y}, {190, 44}}, plan.camps ? "Creatures: On" : "Creatures: Off", {}});
  }
  if (screen_ == Screen::Results) {
    float y = ui.room.y - 128;
    auto add = [&, x = kEdge](int id, const char* text, float w) mutable { out.push_back({id, {{x, y}, {w, 54}}, text, {}}); x += w + 14; };
    if (report_.online) add(IdLobby, "Back to the lobby", 250), add(IdMenu, "Leave", 150);
    else add(IdRematch, "Rematch", 170), add(IdBot, (std::string("Bot: ") + kLevels[plan.level].name).c_str(), 170), add(IdChange, "Change fighters", 200), add(IdMenu, "Main menu", 150);
  }
  return out;
}

Front::Ask Front::press(int id) {
  sound_ = "press";
  switch (id) {
    case IdFight: case IdTraining: plan.training = id == IdTraining; choose(); break;
    case IdOnline: return Ask::Online;
    case IdLobby: return Ask::Lobby;
    case IdSettings: go(Screen::Settings); settingsPage_.reset(); break;
    case IdQuit: return Ask::Quit;
    case IdRounds: {
      const int n = int(std::size(kRounds)), at = int(std::find(std::begin(kRounds), std::end(kRounds), plan.rounds) - std::begin(kRounds));
      plan.rounds = kRounds[(at + 1) % n];
      break;
    }
    case IdItems: plan.draft = !plan.draft, settings_.draft = plan.draft, settings_.changed = true; break;
    case IdCamps: plan.camps = !plan.camps, settings_.camps = plan.camps, settings_.changed = true; break;
    case IdForward: return confirm();
    case IdBot: plan.level = (plan.level + 1) % 4, settings_.level = plan.level, settings_.changed = true; break;
    case IdLevel: case IdLevel + 1: case IdLevel + 2: case IdLevel + 3: plan.level = id - IdLevel, settings_.level = plan.level, settings_.changed = true; break;
    case IdRematch: rematch(); sound_ = "lock"; break;
    case IdChange: choose(); break;
    case IdMenu: menu(); break;
    default: break;
  }
  return Ask::None;
}

Front::Ask Front::confirm() {
  if (die_) random();
  sound_ = "lock";
  if (screen_ == Screen::Fighter) {
    plan.me = shown().def;
    settings_.fighter = content_.defs[size_t(plan.me)].id, settings_.changed = true;
    go(Screen::Rival);
    look(focus_.on = roster_.at(plan.rival));
  } else {
    plan.rival = shown().def;
    settings_.rival = content_.defs[size_t(plan.rival)].id, settings_.rounds = plan.rounds, settings_.changed = true;
    rematch();
  }
  return Ask::None;
}

Front::Ask Front::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, float dt, bool lobbyWaits) {
  sound_ = nullptr;
  if (!open()) return Ask::None;
  lobbyWaits_ = lobbyWaits;
  age_ += dt, time_ += dt;
  veil_ = std::max(0.f, veil_ - dt / (screen_ == Screen::Title ? 1.6f : .55f));
  FrameScene unused;
  const Ui ui(unused, screen, menuScale(screen));
  const bool enter = in.confirmed(), escape = in.back();
  if (screen_ == Screen::Title) {
    if (age_ > .5f && (in.anyPressed() || in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))) sound_ = "press", menu(), stage_.one.show(Attack, 0);
    return Ask::None;
  }
  if (screen_ == Screen::Settings) {
    if (!settingsPage_.update(in, pointer, screen, {kEdge, 220}, settings_, dt)) menu(), focus_.on = IdSettings;
    sound_ = settingsPage_.sound();
    return Ask::None;
  }
  if (screen_ == Screen::Versus) {
    const bool ready = content_.ready(plan.me) && content_.ready(plan.rival);
    if (failed() >= 0) {                         // say so instead of waiting for ever
      if (enter || in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) content_.begin(failed(), true), sound_ = "press";
      if (escape) { sound_ = "back"; choose(); }
      return Ask::None;
    }
    if (leaving_ < 0 && ready && (age_ > kVersus || (age_ > .8f && (enter || in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))))) leaving_ = 0;
    if (escape && leaving_ < 0) { sound_ = "back"; choose(); return Ask::None; }
    if (leaving_ >= 0 && (leaving_ += dt / .45f) >= 1) { close(); return Ask::Fight; }
    return Ask::None;
  }
  const bool choosing = screen_ == Screen::Fighter || screen_ == Screen::Rival;
  std::vector<Choice> list;
  const std::vector<Box> tiles = choosing ? strip(ui) : std::vector<Box>(), rows = choosing && !die_ ? moves(ui) : std::vector<Box>();
  for (size_t i = 0; i < tiles.size(); ++i) list.push_back({int(i), pixels(ui, tiles[i])});
  for (const Button& b : buttons(ui)) list.push_back({b.id, pixels(ui, b.box), b.enabled});
  for (size_t i = 0; i < rows.size(); ++i) list.push_back({IdMove + int(i), pixels(ui, rows[i])});
  const int before = focus_.on;
  Focus::Did did = focus_.update(in, pointer, list);
  focus_.tick(dt);
  pointer_ = pointer;
  if (in.mouseMoved()) keyed_ = false;
  else if (focus_.on != before) keyed_ = true;
  if (did.moved) sound_ = "move";
  if (escape) {
    if (screen_ == Screen::Rival) { sound_ = "back"; choose(); }
    else if (screen_ == Screen::Fighter) { sound_ = "back"; menu(); }
    else if (screen_ == Screen::Results) { sound_ = "back"; if (report_.online) return Ask::Lobby; menu(); }
    return Ask::None;
  }
  if (choosing) {
    if (in.readied()) return confirm();
    const int n = int(roster_.list.size());
    // With the keys the marked fighter steps forward at once. The pointer has to click, as it crosses other cards on its way to the button.
    if (focus_.on <= n && focus_.on != before && !in.mouseMoved()) want_ = focus_.on, wait_ = .02f;
    if (want_ >= 0 && (wait_ -= dt) <= 0) look(want_);
    if (did.pressed == IdRounds && in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))      // each half of the switch has its arrow
      for (const Choice& c : list) if (c.id == IdRounds) did.pressed = -1, did.turned = pointer.x < c.box.mid().x ? -1 : 1;
    if (focus_.on == IdRounds && did.turned) {
      const int at = int(std::find(std::begin(kRounds), std::end(kRounds), plan.rounds) - std::begin(kRounds));
      plan.rounds = kRounds[std::clamp(at + did.turned, 0, int(std::size(kRounds)) - 1)];
      sound_ = "press";
    }
    if ((focus_.on == IdItems || focus_.on == IdCamps) && did.turned) press(focus_.on);
    // Dragging anywhere else turns the fighter around.
    const bool free = std::none_of(list.begin(), list.end(), [&](const Choice& c) { return c.box.has(pointer); });
    if (in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT) && free) dragging_ = true;
    if (!in.buttonDown(GLFW_MOUSE_BUTTON_LEFT)) dragging_ = false;
    if (dragging_) stage_.turn = std::remainder(stage_.turn + (pointer.x - dragged_.x) / ui.k * .009f, 2 * kPi);
    dragged_ = pointer;
    if (in.padded()) stage_.turn = std::remainder(stage_.turn + in.rightStick().x * 3.2f * dt, 2 * kPi);
    if (did.pressed >= IdMove) {
      const RosterMove& m = shown().moves[size_t(did.pressed - IdMove)];
      stage_.one.show(m.slot, 0);
      sound_ = "press";
      return Ask::None;
    }
    if (did.pressed >= 0 && did.pressed <= n) {
      const bool click = in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT);
      if (did.pressed == n) random(), focus_.on = shown_;
      else if (did.pressed != shown_ || die_ || content_.state(shown().def) == Content::Ready::Failed) look(did.pressed);
      else if (!click) return confirm();         // Enter on the one that already stands there
      sound_ = "press";
      return Ask::None;
    }
  }
  return did.pressed >= 0 ? press(did.pressed) : Ask::None;
}

void Front::drawTitle(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x, ui.room.y * .5f}}, {0, 0, 0, .55f}, {0, 0, 0, 0}, {0, 1});
  ui.shade({{0, ui.room.y * .74f}, {ui.room.x, ui.room.y * .26f}}, {0, 0, 0, 0}, {0, 0, 0, .75f}, {0, 1});
  const float cx = ui.room.x / 2, y = ui.room.y * .20f;
  drawWordmark(ui, {cx, y}, 190, in(.7f, 1.5f));
  ui.alpha = in(1.7f, .8f);
  ui.rule({cx, y + 98}, 760 * in(1.7f, 1.1f), with(kBrass, .9f), 1.5f);
  ui.sign(Sign::Fang, {cx, y + 106}, 9, kBrass);
  ui.alpha = in(2.2f, .7f) * (.66f + .34f * std::sin(time_ * 2.6f));
  ui.text({cx, ui.room.y - 84}, controllerPrompts() ? "PRESS ANY BUTTON" : "PRESS ANY KEY", {21, kBone, kNarrow, .42f, 1});
  ui.alpha = 1;
}

void Front::drawMain(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x * .56f, ui.room.y}}, {.008f, .009f, .012f, .88f}, {.008f, .009f, .012f, 0}, {1, 0});
  ui.shade({{0, ui.room.y - 260}, {ui.room.x, 260}}, {0, 0, 0, 0}, {0, 0, 0, .55f}, {0, 1});
  {
    const Letters l{108, kBone, kLogo, .03f, 0, 0, .30f};
    ui.alpha = in(0);
    ui.text({kEdge - 4, 170}, "VORACITY", l);
    ui.line({kEdge, 232}, 520 * in(.05f, .7f), kBrass, 1.5f);
    ui.alpha = 1;
  }
  int i = 0;
  for (const Button& b : buttons(ui)) {
    const float t = in(.10f + .05f * float(i++));
    ui.alpha = t;
    Box box = b.box;
    box.pos.x -= 26 * (1 - t);
    if (b.id == IdFight) { primary(ui, box, b.text, b.note, focus_.on == b.id, focus_.lit, time_); ui.alpha = 1; continue; }
    item(ui, box, b.text, focus_.on == b.id, focus_.lit);
    if (focus_.on == b.id) ui.alpha = t * ease(focus_.lit), ui.text({kEdge, 420 + 4 * 66 + 40}, b.note, {19, kDim, kPlain});
    ui.alpha = 1;
  }
  // Whoever stands there
  const RosterEntry& r = shown();
  const float right = ui.room.x - kEdge, y = ui.room.y - 150;
  ui.alpha = in(.45f);
  ui.text({right, y}, upper(content_.defs[size_t(r.def)].name), {34, kBone, kTitle, .08f, 2, 1, .2f});
  ui.text({right, y + 34}, upper(r.title), {17, kBrass, kNarrow, .22f, 2});
  ui.line({right, y + 52}, -300, with(kBrass, .5f));
  hints(ui, {right, ui.room.y - 50}, {{"W", ""}, {"S", "Choose"}, {"Enter", "Select"}});
  ui.alpha = 1;
}

void Front::drawChoice(Ui& ui) const {
  const bool rival = screen_ == Screen::Rival;
  const std::vector<Box> tiles = strip(ui);
  const float top = tiles.front().pos.y;
  ui.shade({{0, 0}, {ui.room.x * .42f, ui.room.y}}, {.008f, .009f, .012f, .86f}, {.008f, .009f, .012f, 0}, {1, 0});
  ui.shade({{ui.room.x * .60f, 0}, {ui.room.x * .40f, ui.room.y}}, {.008f, .009f, .012f, 0}, {.008f, .009f, .012f, .86f}, {1, 0});
  ui.shade({{0, top - 120}, {ui.room.x, ui.room.y - top + 120}}, {0, 0, 0, 0}, {.004f, .004f, .006f, .92f}, {0, 1});
  ui.text({kEdge, 62}, upper(std::string(rival ? "2 of 2   Choose your opponent" : "1 of 2   Choose your fighter") + (plan.training ? "   Training" : "")), {21, kBrass, kNarrow, .20f});
  if (rival) {                                   // who was chosen before
    const RosterEntry& me = roster_.of(plan.me);
    const Box b{{kEdge + 400, 33}, {58, 58}};             // clear of the head of the one on the stage
    drawPortrait(ui, content_, me, b);
    ui.frame(b, kOwn, 2, 2);
    ui.text({b.right() + 14, 50}, "Your fighter", {16, kDim, kNarrow, .08f});
    ui.text({b.right() + 14, 76}, content_.defs[size_t(me.def)].name, {24, kBone, kTitle, .04f});
  }
  if (!die_) {
    const RosterEntry& r = shown();
    const CharacterDef& d = content_.defs[size_t(r.def)];
    const std::string name = upper(d.name);
    Letters big{84, kBone, kTitle, .03f, 0, .8f, .28f};
    big.size *= std::min(1.f, 440.f / std::max(1.f, Ui::width(name, big)));
    ui.text({kEdge - 3, 168}, name, big);
    ui.line({kEdge, 222}, 380, kBrass, 1.5f);
    ui.text({kEdge, 246}, upper(r.title), {21, kBrass, kNarrow, .20f});
    ui.text({kEdge, 276}, r.role, {19, kDim, kNarrow, .06f});
    float y = 322 + ui.paragraph({kEdge, 322}, 356, r.about, {17, with(kBone, .86f), kPlain}, 1.5f);
    y += 14;
    const std::tuple<const char*, int, std::string> kStats[] = {{"Toughness", r.weight, std::to_string(int(d.health + .5f)) + " health"}, {"Reach", r.reach, ""}, {"Speed", r.speed, ""}, {"Difficulty", r.trick, ""}};
    for (const auto& [what, value, note] : kStats) {
      ui.text({kEdge, y}, what, {18, kDim, kNarrow, .05f});
      for (int i = 0; i < 5; ++i) ui.leaning({{kEdge + 112 + 30 * float(i), y - 5}, {26, 10}}, i < value ? kBrass : with(kBone, .13f), 5);
      ui.text({kEdge + 280, y}, note, {16, kFaint, kNarrow, .03f});
      y += 31;
    }
    if (!r.note.empty()) ui.paragraph({kEdge, y + 10}, 356, r.note, {15, kDim, kPlain}, 1.4f);
    ui.text({ui.room.x - kEdge - 418, 78}, "ABILITIES", {17, kBrass, kNarrow, .28f});
    ui.text({ui.room.x - kEdge, 78}, controllerPrompts() ? "Go to one for its numbers, choose it to see it" : "Point at one for its numbers, click to see it", {15, kFaint, kNarrow, .04f, 2});
    MoveList::draw(ui, r, moves(ui), focus_.on >= IdMove ? focus_.on - IdMove : -1, focus_.lit, true);
    if (stage_.one.wanted() != stage_.one.def() || !stage_.one.here()) {
      const float beat = std::fmod(time_ * 1.4f, 3.f);
      for (int i = 0; i < 3; ++i) ui.sign(Sign::Fang, {ui.room.x / 2 + 22 * float(i - 1), top - 116}, 8, with(kBrass, .25f + .75f * std::max(0.f, 1 - std::abs(beat - float(i) - .5f))));
      const bool lost = content_.state(r.def) == Content::Ready::Failed;
      ui.text({ui.room.x / 2 + 22, top - 146}, lost ? content_.problem(r.def) + " Choose the card again to retry." : "Loading " + d.name, {19, lost ? kBad : kBone, kNarrow, .06f, 1, .8f});
    }
  } else {
    ui.text({kEdge - 3, 168}, "ANYONE", {84, kBone, kTitle, .03f, 0, .8f, .28f});
    ui.line({kEdge, 222}, 380, kBrass, 1.5f);
    ui.text({kEdge, 246}, "LEFT TO CHANCE", {21, kBrass, kNarrow, .20f});
    ui.paragraph({kEdge, 300}, 356, "Somebody hungry will turn up. Somebody always does.", {17, with(kBone, .86f), kPlain}, 1.5f);
  }
  const int n = int(roster_.list.size());
  for (int i = 0; i <= n; ++i) {
    const bool lit = want_ >= 0 ? i == want_ : i == (die_ ? n : shown_), on = focus_.on == i;
    const float glow = on ? ease(focus_.lit) : lit ? 1.f : 0.f;
    Box b = tiles[size_t(i)];
    const float rise = in(.04f * float(i));
    b.pos.y += 40 * (1 - rise) - 8 * glow;
    ui.alpha = rise;
    if (lit) ui.soft(b, with(kBrass, .30f), 16, 2);
    if (i < n) drawPortrait(ui, content_, roster_.list[size_t(i)], b, lit ? 1.f : on ? .9f : .62f);
    else {
      ui.shade(b, {.10f, .095f, .085f, 1}, {.03f, .03f, .034f, 1}, {0, 1}, 2);
      ui.sign(Sign::Die, b.mid() - glm::vec2(0, 6), 26, lit ? kGlow : kDim);
    }
    ui.shade({{b.pos.x, b.bottom() - 40}, {b.size.x, 40}}, {0, 0, 0, 0}, {0, 0, 0, .85f}, {0, 1}, 2);
    ui.frame(b, lit ? kBrass : with(kBone, .20f), lit ? 2.f : 1.f, 2);
    const std::string name = i < n ? content_.defs[size_t(roster_.list[size_t(i)].def)].name : "Random";
    const Letters l{16, lit ? kGlow : kBone, kNarrow, .05f, 1, .8f};
    ui.text({b.mid().x, b.bottom() - 13}, Ui::fit(ui.width(name, l) > b.size.x - 6 ? name.substr(0, name.find(' ')) : name, b.size.x - 6, l), l);
    if (const Content::Ready s = i < n ? content_.state(roster_.list[size_t(i)].def) : Content::Ready::Yes; s != Content::Ready::Yes) {       // still on its way, or lost
      const Box bar{{b.pos.x + 8, b.bottom() - 4}, {b.size.x - 16, 2}};
      const float at = std::fmod(time_ * .7f + float(i) * .13f, 1.3f) - .3f, a = std::clamp(at, 0.f, 1.f), z = std::clamp(at + .3f, 0.f, 1.f);
      ui.rect(bar, s == Content::Ready::Failed ? kBad : with(kBone, .15f));
      if (s == Content::Ready::No && z > a) ui.rect({{bar.pos.x + bar.size.x * a, bar.pos.y}, {bar.size.x * (z - a), 2}}, kBrass);
    }
    if (i < n && rival && roster_.list[size_t(i)].def == plan.me) ui.sign(Sign::Fang, {b.right() - 13, b.pos.y + 14}, 7, kOwn);
    if (lit) ui.sign(Sign::Fang, {b.mid().x, b.pos.y - 13}, 8, kGlow);
    ui.alpha = 1;
  }
  for (const Button& b : buttons(ui)) {
    if (b.id == IdForward) { primary(ui, b.box, b.text, b.note, focus_.on == b.id, focus_.lit, time_); continue; }
    const bool level = b.id >= IdLevel && b.id < IdLevel + 4, chosen = level && b.id - IdLevel == plan.level;
    if (b.id == IdLevel) ui.text({kEdge, b.box.mid().y}, "BOT LEVEL", {18, kBrass, kNarrow, .10f});
    button(ui, b.box, b.text, chosen || focus_.on == b.id, b.enabled, chosen ? 1.f : focus_.lit * .5f);
    if (level) continue;
    ui.sign(Sign::Left, {b.box.pos.x + 20, b.box.mid().y}, 7, focus_.on == b.id ? kGlow : kDim);
    ui.sign(Sign::Right, {b.box.right() - 20, b.box.mid().y}, 7, focus_.on == b.id ? kGlow : kDim);
  }
  hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"R", rival ? "Start" : "Next"}, {"Enter", "Select"}, {"Esc", "Back"}});
  const int level = focus_.on >= IdLevel && focus_.on < IdLevel + 4 ? focus_.on - IdLevel : plan.level;
  if (rival && !plan.training && focus_.on == IdItems) ui.text({kEdge, ui.room.y - 32}, plan.draft ? "Draft: before each round you choose one of four items" : "Shop: before each round you get gold to buy items with", {17, kDim, kNarrow, .04f});
  else if (rival && !plan.training && focus_.on == IdCamps) ui.text({kEdge, ui.room.y - 32}, !plan.camps ? "Nobody but the two of you in the arena" : plan.draft ? "Groups of small creatures in the arena. Killing one gives some health back" : "Groups of small creatures in the arena. Killing one gives gold", {17, kDim, kNarrow, .04f});
  else if (rival && !plan.training) ui.text({kEdge, ui.room.y - 32}, std::string(kLevels[level].name) + " bot: " + kLevels[level].note, {17, kDim, kNarrow, .04f});
  else ui.text({kEdge, ui.room.y - 32}, controllerPrompts() ? "Turn the fighter with the right stick" : "Drag the fighter to turn them", {16, kFaint, kNarrow, .04f});
  if (die_) return;
  const std::vector<Box> rows = moves(ui);
  const size_t marked = size_t(focus_.on - IdMove);
  drawMoveDetails(ui, content_, shown(), rows, !keyed_ && !controllerPrompts() ? pointer_ : focus_.on >= IdMove && marked < rows.size() ? pixels(ui, rows[marked]).mid() : glm::vec2(-1), nullptr, nullptr);
}

void Front::drawVersus(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x, 170}}, {0, 0, 0, .7f}, {0, 0, 0, 0}, {0, 1});
  ui.shade({{0, ui.room.y - 330}, {ui.room.x, 330}}, {0, 0, 0, 0}, {0, 0, 0, .88f}, {0, 1});
  const float cx = ui.room.x / 2, y = ui.room.y - 168;
  for (const int side : {0, 1}) {
    const RosterEntry& r = roster_.of(side ? plan.rival : plan.me);
    const float t = in(.25f + .12f * float(side), .6f), x = side ? ui.room.x - kEdge + 60 * (1 - t) : kEdge - 60 * (1 - t);
    const glm::vec4 color = side ? kFoe : kOwn;
    const std::string name = upper(content_.defs[size_t(r.def)].name);
    ui.alpha = t;
    Letters l{88, kBone, kTitle, .03f, side ? 2 : 0, 1, .28f};
    l.size *= std::min(1.f, (cx - kEdge - 110) / Ui::width(name, l));
    ui.text({x, y}, name, l);
    ui.line({x, y + 54}, (side ? -1.f : 1.f) * (cx - kEdge - 80), color, 2);
    ui.text({x, y + 80}, upper(r.title), {21, color, kNarrow, .20f, side ? 2 : 0});
    ui.text({x, 62}, side ? (plan.training ? "TRAINING DUMMY" : upper(std::string(kLevels[plan.level].name) + " bot")) : "YOU", {21, color, kNarrow, .30f, side ? 2 : 0});
  }
  ui.alpha = in(.6f, .5f);
  ui.sign(Sign::Fang, {cx, y - 4}, 34, kBrass);
  ui.sign(Sign::Fang, {cx, y - 14}, 20, {.05f, .045f, .04f, 1});
  if (!plan.training) ui.text({cx, y + 80}, "First to " + std::to_string(plan.rounds) + (plan.draft ? ", draft" : ""), {21, kBone, kNarrow, .10f, 1});
  ui.text({cx, 62}, upper(content_.arena.title), {21, kDim, kNarrow, .30f, 1});
  ui.alpha = 1;
  if (const int lost = failed(); lost >= 0) {
    ui.text({cx, ui.room.y - 62}, content_.problem(lost), {20, kBad, kNarrow, .04f, 1});
    const std::vector<std::pair<std::string, std::string>> ways{{"Enter", "Try again"}, {"Esc", "Choose somebody else"}};
    hints(ui, {cx + hintsWidth(ways) / 2, ui.room.y - 34}, ways);
  } else if (!(content_.ready(plan.me) && content_.ready(plan.rival)) && age_ > 1) {
    ui.text({cx, ui.room.y - 60}, "Loading " + content_.defs[size_t(content_.ready(plan.me) ? plan.rival : plan.me)].name, {18, kDim, kNarrow, .08f, 1});
    const float at = std::fmod(time_ * .55f, 1.4f) - .2f, w = 260;
    ui.rect({{cx - w / 2, ui.room.y - 40}, {w, 2}}, with(kBone, .12f));
    const float a = std::clamp(at, 0.f, 1.f), z = std::clamp(at + .2f, 0.f, 1.f);
    if (z > a) ui.rect({{cx - w / 2 + w * a, ui.room.y - 40}, {w * (z - a), 2}}, kBrass);
  }
}

void Front::drawResults(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x * (report_.crowd() ? .76f : .64f), ui.room.y}}, {.008f, .009f, .012f, report_.crowd() ? .97f : .92f}, {.008f, .009f, .012f, 0}, {1, 0});
  const bool won = report_.won();
  const glm::vec4 color = won ? kBrass : kFoe;
  const float t = in(.15f, .7f);
  ui.alpha = t;
  ui.text({kEdge, 96}, upper(won ? "The match is yours" : "The match is over"), {20, color, kNarrow, .28f});
  ui.text({kEdge - 6 - 30 * (1 - t), 168}, won ? "VICTORY" : "DEVOURED", {124, won ? kGlow : glm::vec4(.90f, .52f, .44f, 1), kTitle, .03f, 0, .8f, .38f});
  ui.line({kEdge, 238}, 620 * in(.3f, .8f), color, 2);
  if (report_.crowd()) drawTable(ui); else drawDuel(ui);
  for (const Button& x : buttons(ui)) button(ui, x.box, x.text, focus_.on == x.id, x.enabled, focus_.lit);
  const MatchReport::Side& best = report_.best();
  const RosterEntry& w = roster_.of(best.def);
  const float right = ui.room.x - kEdge;
  if (report_.crowd()) ui.text({right, ui.room.y - 168}, Ui::fit(best.name, 420, {24, color, kNarrow, .08f}), {24, color, kNarrow, .08f, 2});
  ui.text({right, ui.room.y - 128}, upper(content_.defs[size_t(w.def)].name), {40, kBone, kTitle, .06f, 2, 1, .2f});
  ui.text({right, ui.room.y - 90}, upper(w.title), {18, color, kNarrow, .22f, 2});
  ui.alpha = 1;
}
void Front::drawTable(Ui& ui) const {
  // By score, the player's team first when there are two.
  std::vector<const MatchReport::Side*> list;
  for (const MatchReport::Side& s : report_.sides) list.push_back(&s);
  std::stable_sort(list.begin(), list.end(), [&](const auto* a, const auto* b) { return report_.teams() && report_.own(a->team) != report_.own(b->team) ? report_.own(a->team) : a->score != b->score ? a->score > b->score : a->dealt > b->dealt; });
  const auto whole = [](float v) { return std::to_string(int(v + .5f)); };
  constexpr float kWide = 790, kRow = 52;
  constexpr std::pair<const char*, float> kColumns[] = {{"ROUNDS", 366}, {"FELLED", 452}, {"FELL", 526}, {"DAMAGE", 616}, {"HARDEST", 706}, {"HEALED", 790}};
  float y = 282;
  ui.alpha = in(.45f);
  for (const auto& [what, x] : kColumns) ui.text({kEdge + x, y}, what, {14, kDim, kNarrow, .12f, 2});
  y += 38;
  float most = 1;
  for (const auto* s : list) most = std::max(most, s->dealt);
  bool parted = false;
  for (size_t i = 0; i < list.size(); ++i) {
    const MatchReport::Side& s = *list[i];
    const bool me = &s == &report_.sides[0], own = report_.own(s.team);
    const glm::vec4 color = me ? kOwn : own ? kMate : kFoe;
    const float grow = in(.55f + .08f * float(i), .5f);
    if (report_.teams() && !own && !parted) parted = true, y += 14;
    ui.alpha = grow;
    const Box row{{kEdge - 26 * (1 - grow), y - kRow / 2 + 3}, {kWide + 14, kRow - 6}};
    ui.rect(row, with(me ? kSlate : kCoal, me ? .85f : .70f), 3);
    ui.rect({row.pos, {3, row.size.y}}, color);
    const RosterEntry& r = roster_.of(s.def);
    drawPortrait(ui, content_, r, {row.pos + glm::vec2(10, 4), glm::vec2(row.size.y - 8)});
    ui.text({row.pos.x + 60, y - 9}, Ui::fit(s.name, 210, {20, color, kNarrow, .04f}), {20, color, kNarrow, .04f, 0, 0});
    ui.text({row.pos.x + 60, y + 12}, content_.defs[size_t(r.def)].name, {15, kDim, kNarrow, .05f, 0, 0});
    const std::string cells[] = {std::to_string(s.score), std::to_string(s.kills), std::to_string(s.falls), whole(s.dealt), whole(s.hardest), whole(s.mended)};
    for (size_t c = 0; c < std::size(cells); ++c)
      ui.text({row.pos.x + kColumns[c].second, y}, cells[c], {c ? 20.f : 26.f, c == 0 ? (s.score == report_.best().score ? kGlow : kBone) : c == 3 && s.dealt >= most ? kGlow : kBone, kNarrow, .02f, 2, 0});
    y += kRow;
  }
  ui.alpha = in(1.1f);
  y += 14;
  ui.text({kEdge, y}, "Time in the fight " + clock(report_.seconds) + "   " + std::to_string(report_.rounds.size()) + (report_.rounds.size() == 1 ? " round" : " rounds") + ", first to " + std::to_string(report_.target), {17, kFaint, kNarrow, .05f});
}
void Front::drawDuel(Ui& ui) const {
  const bool won = report_.won();
  // The two and their score
  const std::vector<MatchReport::Side>& s = report_.sides;
  ui.alpha = in(.45f);
  const RosterEntry &a = roster_.of(s[0].def), &b = roster_.of(s[1].def);
  const Box pa{{kEdge, 270}, {92, 92}}, pb{{kEdge + 568, 270}, {92, 92}};
  drawPortrait(ui, content_, a, pa, won ? 1.f : .6f), drawPortrait(ui, content_, b, pb, won ? .6f : 1.f);
  ui.frame(pa, kOwn, 2, 2), ui.frame(pb, kFoe, 2, 2);
  const float mid = (pa.pos.x + pb.right()) / 2;
  ui.text({pa.right() + 16, 298}, s[0].name, {17, kOwn, kNarrow, .10f});
  const auto named = [&](const RosterEntry& e, float x, float side) {      // a long name keeps clear of the score
    const std::string& name = content_.defs[size_t(e.def)].name;
    Letters t{27, kBone, kTitle, .03f, side};
    t.size = std::min(27.f, 27 * 146 / std::max(1.f, Ui::width(name, t)));
    ui.text({x, 330}, name, t);
  };
  named(a, pa.right() + 16, 0), named(b, pb.pos.x - 16, 2);
  ui.text({pb.pos.x - 16, 298}, s[1].name, {17, kFoe, kNarrow, .10f, 2});
  ui.text({mid - 22, 316}, std::to_string(s[0].score), {64, won ? kGlow : kBone, kNarrow, 0, 2});
  ui.text({mid + 22, 316}, std::to_string(s[1].score), {64, won ? kBone : kGlow, kNarrow, 0, 0});
  ui.rect({{mid - 6, 315}, {12, 3}}, kDim);
  // One tooth per round, in the colour of whoever won it
  const size_t n = report_.rounds.size();
  const float gap = std::min(58.f, 650 / std::max(1.f, float(n))), from = mid - gap * float(n) / 2 + gap / 2;
  for (size_t i = 0; i < n; ++i) {
    const MatchReport::Round& r = report_.rounds[i];
    ui.alpha = in(.6f + .07f * float(i));
    const glm::vec2 at(from + gap * float(i), 402);
    ui.sign(Sign::Fang, at, 12 + 8 * (1 - ui.alpha), r.team < 0 ? kFaint : report_.own(r.team) ? kOwn : kFoe);
    ui.text(at + glm::vec2(0, 27), clock(r.seconds), {15, r.hunger ? kBrass : kDim, kNarrow, .02f, 1});
  }
  // Side by side
  const auto whole = [](float v) { return std::to_string(int(v + .5f)); };
  const std::tuple<const char*, float, float> kRows[] = {{"Damage dealt", s[0].dealt, s[1].dealt}, {"Hardest blow", s[0].hardest, s[1].hardest}, {"Hits landed", float(s[0].hits), float(s[1].hits)},
                                                         {"Abilities used", float(s[0].casts), float(s[1].casts)}, {"Healed, blocked or shaken off", s[0].mended, s[1].mended}};
  float y = 482;
  int row = 0;
  for (const auto& [what, mine, theirs] : kRows) {
    const float grow = in(.75f + .07f * float(row++), .6f), most = std::max({mine, theirs, 1.f}), reach = 180;
    ui.alpha = grow;
    ui.text({mid, y}, what, {18, kDim, kNarrow, .04f, 1});
    ui.text({pa.pos.x, y}, whole(mine * grow), {24, mine >= theirs && mine > 0 ? kBone : kDim, kNarrow, .02f, 0});
    ui.text({pb.right(), y}, whole(theirs * grow), {24, theirs >= mine && theirs > 0 ? kBone : kDim, kNarrow, .02f, 2});
    const float l = reach * mine / most * grow, r = reach * theirs / most * grow;
    ui.rect({{pa.pos.x + 64, y - 1}, {120, 3}}, with(kBone, .07f)), ui.rect({{pb.right() - 184, y - 1}, {120, 3}}, with(kBone, .07f));
    ui.rect({{pa.pos.x + 184 - l * 2 / 3, y - 1}, {l * 2 / 3, 3}}, with(kOwn, .95f)), ui.rect({{pb.right() - 184, y - 1}, {r * 2 / 3, 3}}, with(kFoe, .95f));
    y += 42;
  }
  ui.alpha = in(1.15f);
  ui.text({pa.pos.x, y + 14}, "Time in the fight " + clock(report_.seconds), {17, kFaint, kNarrow, .05f});
}

void Front::draw(FrameScene& s, glm::vec2 screen) const {
  if (!open()) return;
  Ui ui(s, screen, menuScale(screen));
  switch (screen_) {
    case Screen::Title: drawTitle(ui); break;
    case Screen::Main: drawMain(ui); break;
    case Screen::Fighter: case Screen::Rival: drawChoice(ui); break;
    case Screen::Versus: drawVersus(ui); break;
    case Screen::Results: drawResults(ui); break;
    case Screen::Settings: {
      ui.shade({{0, 0}, ui.room}, {.008f, .009f, .012f, .90f}, {.008f, .009f, .012f, .45f}, {1, 0});
      heading(ui, {kEdge, 118}, "SETTINGS");
      settingsPage_.draw(ui, {kEdge, 220}, settings_);
      const float x = kEdge + SettingsPage::kSize.x + 110;
      ui.text({x, 228}, "CONTROLS", {17, kBrass, kNarrow, .28f});
      drawControls(ui, {x, 274}, 440);
      hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Esc", "Back"}});
      break;
    }
    default: break;
  }
  const float dark = std::max(smooth(veil_), leaving_ >= 0 ? smooth(leaving_) : 0.f);
  if (dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}
}
