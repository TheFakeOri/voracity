#include "front.h"
#include <algorithm>
#include <chrono>
#include <GLFW/glfw3.h>
namespace vor {
using namespace tone;
namespace {
enum Id { IdFight = 1000, IdOnline, IdTraining, IdSettings, IdQuit, IdRounds, IdForward, IdBot, IdRematch, IdChange, IdMenu, IdLobby, IdItems, IdCamps, IdLevel = 1100, IdMove = 2000 };
constexpr float kEdge = 88;                      // from the sides of the screen
constexpr float kSide = 456, kColumn = 418;     // how wide the cards and the words about a fighter are
const Letters kWords{16.5f, with(kBone, .86f), kPlain};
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
  stage_.shot(Stage::Shot::Results, true, content_.defs[size_t(winner.def)].flat);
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
  return {{ui.room.x / 2 - 165, ui.room.y - 152}, {330, 104}};
}
// The fighters in rows of four, or more once there are too many for that, and the die in what is left of the last row.
std::vector<Box> Front::cards(const Ui& ui) const {
  constexpr float kGap = 8, kTall = 1.2f;       // kTall: height of a card for its width
  const Box area{{kEdge, 126}, {kSide, ui.room.y - 206 - 126}};
  const int n = int(roster_.list.size());
  int across = 4;
  float w = 0, h = 0;
  for (;; ++across) {
    const float down = float(n / across + 1);
    w = (area.size.x - kGap * float(across - 1)) / float(across), h = std::min(w * kTall, (area.size.y - kGap * (down - 1)) / down);
    if (h >= w || across == 9) break;
  }
  std::vector<Box> out;
  for (int i = 0; i <= n; ++i) out.push_back({area.pos + glm::vec2(float(i % across) * (w + kGap), float(i / across) * (h + kGap)), {w, h}});
  out.back().size.x = area.right() - out.back().pos.x;
  return out;
}
// The column on the right: name, a few words, four ratings, then the abilities as far down as there is room.
float Front::wordsEnd() const { return 208 + float(Ui::wrap(shown().about, kColumn, kWords).size()) * kWords.size * 1.45f; }
std::vector<Box> Front::moves(const Ui& ui) const {
  const float top = wordsEnd() + 106, n = float(shown().moves.size()), each = std::min(54.f, (ui.room.y - 62 - top) / std::max(1.f, n));
  std::vector<Box> out;
  for (float i = 0; i < n; ++i) out.push_back({{ui.room.x - kEdge - kColumn, top + i * each}, {kColumn, each - 5}});
  return out;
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
  if ((screen_ == Screen::Fighter || screen_ == Screen::Rival) && !plan.training) {        // on both, so that nothing moves between them
    constexpr float kGap = 8;
    const float level = (kSide - 3 * kGap) / 4, y = ui.room.y - 174;
    for (int i = 0; i < 4; ++i) out.push_back({IdLevel + i, {{kEdge + (level + kGap) * float(i), y}, {level, 42}}, kLevels[i].name, {}});
    std::vector<Button> rules{{IdRounds, {}, "First to " + std::to_string(plan.rounds), "Rounds"}};
    if (!content_.shop.items.empty()) rules.push_back({IdItems, {}, plan.draft ? "Draft" : "Shop", "Items"});
    if (!content_.arena.camps.empty()) rules.push_back({IdCamps, {}, plan.camps ? "On" : "Off", "Creatures"});
    const float each = (kSide - kGap * float(rules.size() - 1)) / float(rules.size());
    for (size_t i = 0; i < rules.size(); ++i) rules[i].box = {{kEdge + (each + kGap) * float(i), y + 42 + kGap}, {each, 58}}, out.push_back(rules[i]);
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
  const std::vector<Box> tiles = choosing ? cards(ui) : std::vector<Box>(), rows = choosing && !die_ ? moves(ui) : std::vector<Box>();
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

void Front::drawCard(Ui& ui, int i, Box b) const {
  const int n = int(roster_.list.size());
  const bool die = i == n, lit = want_ >= 0 ? i == want_ : i == (die_ ? n : shown_), on = focus_.on == i;
  const bool mine = !die && screen_ == Screen::Rival && roster_.list[size_t(i)].def == plan.me;
  const float glow = on ? ease(focus_.lit) : 0.f, rise = in(.022f * float(i)), bright = lit ? 1.f : .90f + .08f * glow;
  b.pos.y += 26 * (1 - rise);
  b = b.grown(lit ? 3.f : 2.f * glow);
  ui.alpha = rise;
  if (lit) ui.soft(b, with(kBrass, .34f), 16, 3);
  else ui.soft({b.pos + glm::vec2(0, 3), b.size}, {0, 0, 0, .55f}, 7, 3);
  if (die) {
    ui.shade(b, {.115f * bright, .108f * bright, .095f * bright, 1}, {.03f, .03f, .034f, 1}, {0, 1}, 3);
    ui.sign(Sign::Die, b.mid() - glm::vec2(0, 9), std::min(27.f, b.size.y * .22f), lit ? kGlow : glm::mix(kDim, kBone, glow));
  } else drawPortrait(ui, content_, roster_.list[size_t(i)], b, bright, 3);
  ui.shade({{b.pos.x, b.bottom() - 52}, {b.size.x, 52}}, {.010f, .011f, .015f, 0}, {.010f, .011f, .015f, .94f}, {0, 1}, 3);
  ui.frame(b, lit ? kGlow : mine ? kOwn : on ? glm::mix(with(kBone, .18f), kBrass, glow) : with(kBone, .18f), lit || mine ? 2.f : 1.f, 3);
  const std::string name = die ? "Random" : content_.defs[size_t(roster_.list[size_t(i)].def)].name;
  const Letters l{std::min(18.f, b.size.x * .17f), lit ? kGlow : glm::mix(with(kBone, .86f), kBone, glow), kNarrow, .05f, 1, .8f};
  ui.text({b.mid().x, b.bottom() - 15}, Ui::fit(Ui::width(name, l) > b.size.x - 8 ? name.substr(0, name.find(' ')) : name, b.size.x - 8, l), l);
  if (mine) {
    const Box tag{b.pos, {38, 21}};
    ui.rect(tag, kOwn, 3);
    ui.text(tag.mid(), "YOU", {14, kInk, kNarrow, .06f, 1, 0});
  }
  if (const Content::Ready s = die ? Content::Ready::Yes : content_.state(roster_.list[size_t(i)].def); s == Content::Ready::Failed || (s == Content::Ready::No && (lit || on))) {       // lost, or still on its way
    const Box bar{{b.pos.x + 8, b.bottom() - 4}, {b.size.x - 16, 2}};
    const float at = std::fmod(time_ * .7f + float(i) * .13f, 1.3f) - .3f, a = std::clamp(at, 0.f, 1.f), z = std::clamp(at + .3f, 0.f, 1.f);
    ui.rect(bar, s == Content::Ready::Failed ? kBad : with(kBone, .12f));
    if (s == Content::Ready::No && z > a) ui.rect({{bar.pos.x + bar.size.x * a, bar.pos.y}, {bar.size.x * (z - a), 2}}, with(kBrass, .7f));
  }
  ui.alpha = 1;
}

void Front::drawFighter(Ui& ui) const {
  const float x = ui.room.x - kEdge - kColumn, right = ui.room.x - kEdge;
  const auto top = [&](const std::string& name, const std::string& title) {
    Letters big{74, kBone, kTitle, .03f, 0, .8f, .28f};
    big.size *= std::min(1.f, kColumn / std::max(1.f, Ui::width(name, big)));
    ui.text({x - 2, 82}, name, big);
    ui.line({x, 126}, kColumn, kBrass, 1.5f);
    ui.text({x, 148}, upper(title), {20, kBrass, kNarrow, .17f});
  };
  if (die_) {
    top("ANYONE", "Left to chance");
    ui.paragraph({x, 208}, kColumn, "Somebody hungry will turn up. Somebody always does.", kWords);
    return;
  }
  const RosterEntry& r = shown();
  const CharacterDef& d = content_.defs[size_t(r.def)];
  top(upper(d.name), r.title);
  ui.text({x, 176}, r.role, {18, kDim, kNarrow, .05f});
  ui.text({right, 176}, std::to_string(int(d.health + .5f)) + " health", {18, kDim, kNarrow, .05f, 2});
  ui.paragraph({x, 208}, kColumn, r.about, kWords);
  float y = wordsEnd() + 14;
  const std::pair<const char*, int> kStats[] = {{"Toughness", r.weight}, {"Reach", r.reach}, {"Speed", r.speed}, {"Difficulty", r.trick}};
  for (int i = 0; i < 4; ++i) {
    const glm::vec2 at(x + (i % 2 ? kColumn / 2 + 10 : 0.f), y + 25 * float(i / 2));
    ui.text(at, kStats[i].first, {17, kDim, kNarrow, .04f});
    for (int k = 0; k < 5; ++k) ui.leaning({at + glm::vec2(83 + 23 * float(k), -4), {20, 8}}, k < kStats[i].second ? kBrass : with(kBone, .13f), 4);
  }
  const std::vector<Box> rows = moves(ui);
  if (rows.empty()) return;
  y = rows.front().pos.y - 18;
  ui.text({x, y}, "ABILITIES", {16, kBrass, kNarrow, .26f});
  ui.text({right, y}, controllerPrompts() ? "Go to one to read about it, choose it to see it" : "Point at one to read about it, click to see it", {14.5f, kFaint, kNarrow, .03f, 2});
  for (size_t i = 0; i < rows.size(); ++i) {
    const RosterMove& m = r.moves[i];
    const Box& b = rows[i];
    const bool on = focus_.on == IdMove + int(i), ult = m.slot == Ult;
    const float glow = on ? ease(focus_.lit) : 0;
    ui.rect(b, {.030f, .031f, .038f, .74f}, 3);
    if (on) ui.shade(b, with(kBrass, .26f * glow), with(kBrass, .04f * glow), {1, 0}, 3);
    ui.frame(b, on ? with(kBrass, .3f + .5f * glow) : with(kBone, .07f), 1, 3);
    const Box icon{b.pos + 4.f, glm::vec2(b.size.y - 8)};
    ui.picture(m.icon, icon, m.icon >= 64 ? glm::vec4(1) : glm::vec4(m.color, 1), 3);
    ui.frame(icon, ult ? with(kBrass, .9f) : with(kBone, .22f), 1, 3);
    ui.text({icon.right() + 14, b.mid().y}, m.name, {21, on ? kGlow : ult ? kBrass : kBone, kNarrow, .03f, 0, .3f});
    ui.key({b.right() - 12 - Ui::keyWidth(m.key, 24), b.mid().y}, m.key, 24, .9f);
  }
  const Letters small{14.5f, kDim, kPlain};
  if (const float end = rows.back().bottom() + 20; !r.note.empty() && end + float(Ui::wrap(r.note, kColumn, small).size()) * small.size * 1.4f < ui.room.y - 56) ui.paragraph({x, end}, kColumn, r.note, small, 1.4f);
}

void Front::drawChoice(Ui& ui) const {
  const bool rival = screen_ == Screen::Rival;
  constexpr glm::vec4 kDark(.008f, .009f, .012f, .93f), kNone(.008f, .009f, .012f, 0);
  const float side = kEdge + kSide - 60, fade = 230;
  for (const bool other : {false, true}) {        // dark behind the two columns, open in the middle
    const float wide = other ? kEdge + kColumn - 60 : side;
    ui.rect({{other ? ui.room.x - wide : 0.f, 0}, {wide, ui.room.y}}, kDark);
    ui.shade({{other ? ui.room.x - wide - fade : wide, 0}, {fade, ui.room.y}}, other ? kNone : kDark, other ? kDark : kNone, {1, 0});
  }
  ui.shade({{0, ui.room.y - 230}, {ui.room.x, 230}}, {0, 0, 0, 0}, {.004f, .004f, .006f, .85f}, {0, 1});
  std::string step = rival ? "2 of 2   You are " + content_.defs[size_t(plan.me)].name : "1 of 2";
  if (plan.training) step += "   Training";
  ui.text({kEdge, 50}, upper(step), {17, kBrass, kNarrow, .22f});
  Letters what{40, kBone, kTitle, .03f, 0, .8f, .2f};
  const std::string head = rival ? "CHOOSE YOUR OPPONENT" : "CHOOSE YOUR FIGHTER";
  what.size *= std::min(1.f, kSide / Ui::width(head, what));
  ui.text({kEdge, 88}, head, what);
  const std::vector<Box> all = cards(ui);
  const int n = int(roster_.list.size()), front = die_ ? n : shown_;
  for (int i = 0; i <= n; ++i) if (i != front) drawCard(ui, i, all[size_t(i)]);
  drawCard(ui, front, all[size_t(front)]);       // its glow lies over the others
  drawFighter(ui);
  if (!die_ && (stage_.one.wanted() != stage_.one.def() || !stage_.one.here())) {
    const CharacterDef& d = content_.defs[size_t(shown().def)];
    const float beat = std::fmod(time_ * 1.4f, 3.f), x = ui.room.x / 2, y = ui.room.y - 192;
    for (int i = 0; i < 3; ++i) ui.sign(Sign::Fang, {x + 22 * float(i - 1), y + 26}, 8, with(kBrass, .25f + .75f * std::max(0.f, 1 - std::abs(beat - float(i) - .5f))));
    const bool lost = content_.state(shown().def) == Content::Ready::Failed;
    ui.text({x, y}, lost ? content_.problem(shown().def) + " Choose the card again to retry." : "Loading " + d.name, {19, lost ? kBad : kBone, kNarrow, .06f, 1, .8f});
  }
  for (const Button& b : buttons(ui)) {
    const bool on = focus_.on == b.id;
    if (b.id == IdForward) { primary(ui, b.box, b.text, b.note, on, focus_.lit, time_); continue; }
    if (b.id >= IdLevel && b.id < IdLevel + 4) {
      if (b.id == IdLevel) ui.text({kEdge, b.box.pos.y - 14}, "BOT LEVEL", {15, kBrass, kNarrow, .20f});
      const bool chosen = b.id - IdLevel == plan.level;
      button(ui, b.box, b.text, chosen || on, b.enabled, chosen ? 1.f : focus_.lit * .5f);
      continue;
    }
    button(ui, b.box, "", on, b.enabled, focus_.lit * .5f);
    ui.text({b.box.mid().x, b.box.pos.y + 15}, upper(b.note), {13.5f, kBrass, kNarrow, .16f, 1, 0});
    ui.text({b.box.mid().x, b.box.pos.y + 38}, b.text, {20, on ? kGlow : kBone, kNarrow, .04f, 1, 0});
    ui.sign(Sign::Left, {b.box.pos.x + 17, b.box.pos.y + 38}, 7, on ? kGlow : kDim);
    ui.sign(Sign::Right, {b.box.right() - 17, b.box.pos.y + 38}, 7, on ? kGlow : kDim);
  }
  hints(ui, {ui.room.x - kEdge, ui.room.y - 30}, {{"R", rival ? "Start" : "Next"}, {"Enter", "Select"}, {"Esc", "Back"}});
  const bool level = focus_.on >= IdLevel && focus_.on < IdLevel + 4;
  std::string line = controllerPrompts() ? "Turn the fighter with the right stick" : "Drag the fighter to turn them";
  if (focus_.on == IdItems) line = plan.draft ? "Draft: before each round you choose one of four items" : "Shop: before each round you get gold to buy items with";
  else if (focus_.on == IdCamps) line = !plan.camps ? "Nobody but the two of you in the arena" : plan.draft ? "Small creatures in the arena. Killing one gives some health back" : "Small creatures in the arena. Killing one gives gold";
  else if (level) line = std::string(kLevels[focus_.on - IdLevel].name) + " bot: " + kLevels[focus_.on - IdLevel].note;
  const Letters l{16, level || focus_.on == IdItems || focus_.on == IdCamps ? kDim : kFaint, kNarrow, .03f};
  ui.text({kEdge, ui.room.y - 30}, Ui::fit(line, ui.room.x - 2 * kEdge - 340, l), l);
  if (die_) return;
  const std::vector<Box> rows = moves(ui);
  const size_t marked = size_t(focus_.on - IdMove);
  drawMoveDetails(ui, content_, shown(), rows, !keyed_ && !controllerPrompts() ? pointer_ : focus_.on >= IdMove && marked < rows.size() ? pixels(ui, rows[marked]).mid() : glm::vec2(-1), nullptr, nullptr, true);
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
      drawControls(ui, {x, 274}, 560);
      hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Esc", "Back"}});
      break;
    }
    default: break;
  }
  const float dark = std::max(smooth(veil_), leaving_ >= 0 ? smooth(leaving_) : 0.f);
  if (dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}
}
