#include "front.h"
#include <algorithm>
#include <chrono>
#include <GLFW/glfw3.h>
#include "shop.h"
namespace vor {
using namespace tone;
namespace {
enum Id { IdFight = 1000, IdOnline, IdTraining, IdSettings, IdQuit, IdRounds, IdForward, IdBot, IdRematch, IdChange, IdMenu, IdLobby, IdItems, IdCamps, IdMode, IdMap, IdPractice, IdMastery, IdStraight, IdDetails, IdRun, IdCareer, IdOn, IdGiveUp, IdBack, IdLevel = 1100, IdSeat = 1200, IdDye = 1300, IdTitle = 1320, IdMove = 2000 };
constexpr float kLine = 57;                      // between two lines of the main menu
constexpr float kEdge = 88;                      // from the sides of the screen
constexpr float kSide = 456, kColumn = 418;     // how wide the cards and the words about a fighter are
const Letters kWords{16.5f, with(kBone, .86f), kPlain};
constexpr float kVersus = 3.8f;                  // seconds the two are shown at least
std::string nth(int n) { return std::to_string(n) + (n % 100 / 10 == 1 ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th"); }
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

Front::Front(Content& c, const Roster& r, Settings& s, Stage& stage, Progress& progress) : content_(c), roster_(r), settings_(s), stage_(stage), progress_(progress),
  random_(uint32_t(std::chrono::steady_clock::now().time_since_epoch().count())) {
  plan.rounds = settings_.rounds, plan.level = settings_.level, plan.draft = settings_.draft, plan.camps = settings_.camps;
  plan.yard = int(c.arenas.size()) - 1;
  plan.map = std::clamp(settings_.map, 0, int(c.arenas.size()) - 1), plan.kind = settings_.mode;
  if (const int i = c.find(settings_.fighter); c.playable(i)) plan.me = i;
  if (const int i = c.find(settings_.rival); c.playable(i)) plan.rival = i;
  shown_ = roster_.at(plan.me);
  wanted_[0] = plan.rival;
}

void Front::go(Screen s) {
  screen_ = s;
  age_ = 0, leaving_ = -1;
  focus_ = {};
  dragging_ = false;
  mastery_ = offer_ = details_ = sure_ = false;
}
void Front::title() {
  go(Screen::Title);
  veil_ = 1;
  stage_.shot(Stage::Shot::Title, true);
  look(shown_);
}
void Front::menu() {
  plan.run = false;
  const bool fresh = screen_ == Screen::Closed;
  go(Screen::Main);
  if (fresh) veil_ = 1;
  stage_.shot(Stage::Shot::Menu, fresh);
  look(roster_.at(plan.me));
}
void Front::choose() {
  plan.practice = false;
  const bool fresh = screen_ == Screen::Closed;
  go(Screen::Fighter);
  if (fresh) veil_ = 1;
  stage_.shot(Stage::Shot::Pick, fresh);
  look(focus_.on = roster_.at(plan.me));
}
void Front::against() {
  plan.training = plan.practice = plan.run = false;
  choose();
  go(Screen::Rival);
  fill(1);
  focus_.on = IdForward;
}
void Front::rematch() {
  if (screen_ == Screen::Closed) veil_ = 1;
  go(Screen::Versus);
  stage_.shot(plan.crowd() ? Stage::Shot::Lobby : Stage::Shot::Versus, veil_ > .5f);
  if (!plan.crowd()) stage_.one.set(plan.me), stage_.two.set(plan.rival);
  for (int i = plan.mode().fighters(); i-- > 0;) content_.begin(plan.seat(i), true);
  content_.approach(plan.place());
}
void Front::settle() {
  if (!plan.crowd()) return;
  const int n = plan.mode().fighters();
  std::vector<int> there{plan.me};
  for (int i = 1; i < n; ++i) there.push_back(wanted_[size_t(i - 1)]);
  for (int i = 1; i < n; ++i) {
    if (there[size_t(i)] >= 0) continue;
    std::vector<int> free;                       // rather somebody who isn't there yet
    for (const RosterEntry& r : roster_.list) if (std::find(there.begin(), there.end(), r.def) == there.end()) free.push_back(r.def);
    there[size_t(i)] = free.empty() ? plan.me : free[size_t(random_.unit() * float(free.size())) % free.size()];
  }
  plan.rival = there[1];
  for (int i = 2; i < n; ++i) plan.more[size_t(i - 2)] = there[size_t(i)];
}
void Front::setMode(int to) {
  const int n = int(std::size(kModes));
  plan.kind = (to % n + n) % n;
  settings_.mode = plan.kind, settings_.changed = true;
  if (screen_ == Screen::Rival) fill(plan.crowd() ? std::min(seat_, plan.mode().fighters() - 1) : 1);
}
void Front::fill(int seat) {
  seat_ = seat;
  const int who = plan.crowd() ? wanted_[size_t(seat - 1)] : plan.rival;
  look(who >= 0 ? roster_.at(who) : int(roster_.list.size()));
}
std::string Front::whose(int seat) const {
  if (seat == 0) return "You";
  const Mode& m = plan.mode();
  if (!m.teams()) return "Opponent " + std::to_string(seat);
  return seat <= m.each ? "Opponent " + std::to_string(seat) : m.each == 2 ? "Teammate" : "Teammate " + std::to_string(seat - m.each);
}
void Front::results(const MatchReport& r, Progress::Gain gain) {
  report_ = r, gain_ = std::move(gain), fought_ = plan.level;
  go(Screen::Results);
  veil_ = 1;
  const RosterEntry& winner = roster_.of(r.best().def);
  stage_.one.set(winner.def);
  stage_.one.win(winner.win);
  stage_.shot(Stage::Shot::Results, true, content_.defs[size_t(winner.def)].flat);
}

MatchPlan Front::fight() const {
  MatchPlan p = plan;
  if (p.run) p.rounds = 1, p.draft = true, p.training = p.practice = false, p.level = run_.levelOf(run_.stage), p.stage = run_.stage, p.items = run_.items, p.imbued = run_.imbued, p.quests = run_.quests;
  return p;
}
void Front::fought(const MatchReport& r, bool won, Progress::Gain gain, const Fighter& f) {
  report_ = r, gain_ = std::move(gain), fought_ = run_.levelOf(run_.stage);
  for (size_t i = 0; i < run_.items.size(); ++i) run_.items[i] = f.items[i], run_.imbued[i] = f.imbued[i];
  std::copy(std::begin(f.quests), std::end(f.quests), run_.quests.begin());
  run_.last = won ? Gauntlet::Last::Won : Gauntlet::Last::Lost;
  if (won) ++run_.stage; else --run_.lives;
  if (run_.done() || run_.lives <= 0) run_.on = false, run_.best = progress_.ran(run_.me, run_.beaten());
  go(Screen::Run);
  veil_ = 1;
  stage_.shot(Stage::Shot::Menu, true);
  look(roster_.at(run_.on ? run_.foes[size_t(run_.stage - 1)] : run_.me));
  if (run_.done()) stage_.one.win(roster_.of(run_.me).win);
}

std::string Front::theme() const {
  switch (screen_) {
    case Screen::Fighter: case Screen::Rival: return die_ ? "" : content_.defs[size_t(shown().def)].id;
    case Screen::Versus: return content_.defs[size_t(plan.me)].id;
    case Screen::Run: return content_.defs[size_t(run_.me)].id;
    case Screen::Results: return report_.sides.empty() ? "" : content_.defs[size_t(report_.best().def)].id;
    default: return "";
  }
}
void Front::look(int index) {
  die_ = index >= int(roster_.list.size());
  want_ = -1;
  if (!die_) {
    shown_ = index;
    content_.begin(shown().def, true);
    stage_.one.set(shown().def);
  }
  if (several()) wanted_[size_t(seat_ - 1)] = die_ ? -1 : shown().def;
}
void Front::next() {                               // the place after this one, if there is one
  if (seat_ + 1 >= plan.mode().fighters()) { focus_.on = IdForward; return; }
  fill(seat_ + 1);
  focus_.on = die_ ? int(roster_.list.size()) : shown_;
}
void Front::random() {
  const int n = int(roster_.list.size());
  int to = int(random_.unit() * float(n)) % n;
  if (to == shown_ && n > 1) to = (to + 1 + int(random_.unit() * float(n - 1))) % n;
  look(to);
}

Box Front::forward(const Ui& ui) const {
  if (screen_ == Screen::Main) return {{kEdge, 282}, {430, 104}};
  if (screen_ == Screen::Run) return {{kEdge, ui.room.y - 158}, {330, 96}};
  return {{ui.room.x / 2 - 165, ui.room.y - 152}, {330, 104}};
}
// The fighters in rows of four, or more once there are too many for that, and the die in what is left of the last row.
std::vector<Box> Front::cards(const Ui& ui) const {
  constexpr float kGap = 8, kTall = 1.2f;       // kTall: height of a card for its width
  const Box area{{kEdge, 126}, {kSide, ui.room.y - 272 - 126}};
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
  if (offer_) {
    const glm::vec2 c = ui.room / 2.f;
    return {{IdPractice, {{c.x - 300, c.y + 50}, {290, 58}}, "Practise first", {}}, {IdStraight, {{c.x + 10, c.y + 50}, {290, 58}}, "Straight to the match", {}}};
  }
  if (screen_ == Screen::Main) {
    const std::string far = "Fight " + std::to_string(run_.stage) + " of " + std::to_string(Gauntlet::kFights) + ", " + std::to_string(run_.lives) + (run_.lives == 1 ? " life left" : " lives left");
    const std::tuple<int, const char*, std::string> kLines[] = {{IdRun, run_.on ? "Go on with the gauntlet" : "Gauntlet", run_.on ? far : "Eight opponents one after another, three lives, and every item you draft stays"},
                                                                {IdOnline, "Online", lobbyWaits_ ? "Your lobby is still open" : "Up to six players, everyone alone or in teams, through Steam"},
                                                                {IdTraining, "Training", "A dummy that doesn't hit back, and no clock"}, {IdCareer, "Career", "Your matches, your fighters and how far you have come"}, {IdSettings, "Settings", "Sound, picture and controls"}, {IdQuit, "Quit", "Leave the arena"}};
    out.push_back({IdFight, forward(ui), "Play", "Against bots"});
    float y = 420;
    for (const auto& [id, text, note] : kLines) out.push_back({id, {{kEdge, y}, {430, 52}}, text, note}), y += kLine;
  }
  if (screen_ == Screen::Fighter) {
    out.push_back({IdForward, forward(ui), plan.run ? "Begin" : "Next", plan.run ? "The gauntlet" : "Choose your opponent"});
    if (const Box b = forward(ui); !die_) {
      out.push_back({IdPractice, {{b.pos.x, b.pos.y - 54}, {161, 44}}, "Practice", {}});
      out.push_back({IdMastery, {{b.pos.x + 169, b.pos.y - 54}, {161, 44}}, mastery_ ? "Abilities" : "Mastery", mastery_ ? "" : std::to_string(progress_.level(shown().def))});
    }
    if (mastery_ && !die_) {
      const float x = ui.room.x - kEdge - kColumn, wide = (kColumn - 5 * 8) / 6, half = (kColumn - 8) / 2;
      for (int i = 0; i <= int(progress_.mastery.dyes.size()) && i < 6; ++i) out.push_back({IdDye + i, {{x + (wide + 8) * float(i), 258}, {wide, 46}}, "", {}});
      for (int i = 0; i <= progress_.mastery.titles(shown().def); ++i) out.push_back({IdTitle + i, {{x + (half + 8) * float(i % 2), 350 + 40 * float(i / 2)}, {half, 34}}, i ? progress_.mastery.title(shown().def, i) : "None", {}});
    }
  }
  if (screen_ == Screen::Rival) out.push_back({IdForward, forward(ui), plan.training ? "Start" : "Start fight", plan.training ? "Training" : std::string(kLevels[plan.level].name) + (plan.crowd() ? " bots" : " bot") + ", first to " + std::to_string(plan.rounds)});
  if ((screen_ == Screen::Fighter || screen_ == Screen::Rival) && !plan.training) {        // on both, so that nothing moves between them
    constexpr float kGap = 8;
    const float level = (kSide - 3 * kGap) / 4, y = ui.room.y - 240;
    for (int i = 0; i < 4; ++i) out.push_back({IdLevel + i, {{kEdge + (level + kGap) * float(i), y}, {level, 42}}, kLevels[i].name, {}});
    if (plan.run && content_.arenas.size() > 1) out.push_back({IdMap, {{kEdge, y + 42 + kGap}, {(kSide - kGap) / 2, 58}}, content_.arenas[size_t(plan.map)].name, "Map"});
    if (plan.run) return out;
    std::vector<Button> rules{{IdRounds, {}, "First to " + std::to_string(plan.rounds), "Rounds"}};
    if (!content_.shop.items.empty()) rules.push_back({IdItems, {}, plan.draft ? "Draft" : "Shop", "Items"});
    if (!content_.arenas[size_t(plan.map)].camps.empty()) rules.push_back({IdCamps, {}, plan.camps ? "On" : "Off", "Creatures"});
    std::vector<Button> first{{IdMode, {}, plan.mode().name, "Match"}};
    if (content_.arenas.size() > 1) first.push_back({IdMap, {}, content_.arenas[size_t(plan.map)].name, "Map"});
    float down = y + 42 + kGap;
    for (std::vector<Button>* row : {&first, &rules}) {
      const float each = (kSide - kGap * float(row->size() - 1)) / float(row->size());
      for (size_t i = 0; i < row->size(); ++i) (*row)[i].box = {{kEdge + (each + kGap) * float(i), down}, {each, 58}}, out.push_back((*row)[i]);
      down += 58 + kGap;
    }
    if (several()) for (int i = 1; i < plan.mode().fighters(); ++i) out.push_back({IdSeat + i, place(ui, i), "", {}});
  }
  if (screen_ == Screen::Results) {
    float y = ui.room.y - 128;
    auto add = [&, x = kEdge](int id, const char* text, float w) mutable { out.push_back({id, {{x, y}, {w, 54}}, text, {}}); x += w + 14; };
    if (report_.online) add(IdLobby, "Back to the lobby", 230), add(IdDetails, details_ ? "Numbers" : "What did it", 150), add(IdMenu, "Leave", 130);
    else add(IdRematch, "Rematch", 140), add(IdBot, (std::string("Bot: ") + kLevels[plan.level].name).c_str(), 150), add(IdChange, "Change fighters", 180), add(IdDetails, details_ ? "Numbers" : "What did it", 150), add(IdMenu, "Main menu", 140);
  }
  if (screen_ == Screen::Run) {
    const float y = ui.room.y - 112;
    if (run_.on) out.push_back({IdOn, forward(ui), run_.last == Gauntlet::Last::Lost ? "Once more" : "Fight", "Fight " + std::to_string(run_.stage) + " of " + std::to_string(Gauntlet::kFights)});
    else out.push_back({IdRun, forward(ui), "Again", "From the first one"});
    if (run_.on) out.push_back({IdMenu, {{kEdge + 350, y}, {190, 50}}, "Later", {}}), out.push_back({IdGiveUp, {{kEdge + 554, y}, {170, 50}}, sure_ ? "Yes, give up" : "Give up", {}});
    else out.push_back({IdMenu, {{kEdge + 350, y}, {190, 50}}, "Main menu", {}});
    if (!report_.rounds.empty() && run_.last != Gauntlet::Last::None) out.push_back({IdDetails, {{kEdge + (run_.on ? 738 : 554), y}, {170, 50}}, details_ ? "Back" : "What did it", {}});
  }
  if (screen_ == Screen::Career) out.push_back({IdBack, {{kEdge, ui.room.y - 92}, {150, 46}}, "Back", {}});
  return out;
}

Front::Ask Front::press(int id) {
  sound_ = "press";
  switch (id) {
    case IdFight: case IdTraining: plan.training = id == IdTraining, plan.run = false; choose(); break;
    case IdRun:
      plan.training = false, plan.run = true;
      if (!run_.on) { choose(); break; }
      go(Screen::Run), look(roster_.at(run_.foes[size_t(run_.stage - 1)]));
      break;
    case IdOn: plan.me = run_.me, plan.rival = run_.foes[size_t(run_.stage - 1)], rematch(), sound_ = "lock"; break;
    case IdGiveUp:
      if (!sure_) { sure_ = true; break; }
      run_.on = false, run_.last = Gauntlet::Last::Left, run_.best = progress_.ran(run_.me, run_.beaten()), gain_ = {}, report_ = {};
      go(Screen::Run), look(roster_.at(run_.me));
      break;
    case IdCareer: go(Screen::Career); break;
    case IdDetails: details_ = !details_; break;
    case IdBack: menu(), focus_.on = IdCareer, sound_ = "back"; break;
    case IdOnline: return Ask::Online;
    case IdLobby: return Ask::Lobby;
    case IdSettings: go(Screen::Settings); settingsPage_.reset(); break;
    case IdQuit: return Ask::Quit;
    case IdRounds: {
      const int n = int(std::size(kRounds)), at = int(std::find(std::begin(kRounds), std::end(kRounds), plan.rounds) - std::begin(kRounds));
      plan.rounds = kRounds[(at + 1) % n];
      break;
    }
    case IdItems: plan.draft = !plan.draft, settings_.draft = plan.draft, settings_.changed = true, sound_ = "slide"; break;
    case IdCamps: plan.camps = !plan.camps, settings_.camps = plan.camps, settings_.changed = true, sound_ = plan.camps ? "on" : "off"; break;
    case IdMode: setMode(plan.kind + 1); break;
    case IdMap: plan.map = (plan.map + 1) % int(content_.arenas.size()), settings_.map = plan.map, settings_.changed = true; break;
    case IdForward: return confirm();
    case IdBot: plan.level = (plan.level + 1) % 4, settings_.level = plan.level, settings_.changed = true; break;
    case IdLevel: case IdLevel + 1: case IdLevel + 2: case IdLevel + 3: plan.level = id - IdLevel, settings_.level = plan.level, settings_.changed = true; break;
    case IdRematch: rematch(); sound_ = "lock"; break;
    case IdChange: choose(); break;
    case IdMenu: menu(); break;
    case IdMastery: mastery_ = !mastery_, sound_ = "page"; break;
    case IdPractice:
      plan.me = shown().def, settings_.fighter = content_.defs[size_t(plan.me)].id, settings_.changed = true;
      progress_.met(plan.me);
      plan.training = plan.practice = true, plan.run = false;
      rematch(), sound_ = "lock";
      break;
    case IdStraight: progress_.met(shown().def), offer_ = false; return confirm();
    default:
      if (id > IdSeat && id < IdDye) fill(id - IdSeat);
      else if (id >= IdDye && id < IdMove) {
        const int def = shown().def;
        Look l = progress_.look(def);
        if (id < IdTitle ? !progress_.dyed(def, id - IdDye) : !progress_.owns(def, id - IdTitle)) { sound_ = "deny"; break; }
        (id < IdTitle ? l.dye : l.title) = uint8_t(id - (id < IdTitle ? IdDye : IdTitle));
        progress_.wear(def, l);
      }
      break;
  }
  return Ask::None;
}

Front::Ask Front::confirm() {
  if (die_ && !several()) random();
  if (screen_ == Screen::Fighter && !plan.training && progress_.kept() && !progress_.of(shown().def).met && progress_.of(shown().def).matches == 0) {
    offer_ = true, focus_ = {}, focus_.on = IdPractice, sound_ = "press";       // only the first time with somebody
    return Ask::None;
  }
  sound_ = "lock";
  if (screen_ == Screen::Fighter) {
    plan.me = shown().def;
    settings_.fighter = chose_ = content_.defs[size_t(plan.me)].id, settings_.changed = true;
    if (plan.run) {
      std::vector<int> all;
      for (const RosterEntry& r : roster_.list) if (r.def != plan.me) all.push_back(r.def);
      for (size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[size_t(random_.unit() * float(i)) % i]);
      run_ = {}, run_.on = true, run_.me = plan.me, run_.level = plan.level;
      for (size_t i = 0; i < run_.foes.size(); ++i) run_.foes[i] = all.empty() ? plan.me : all[i % all.size()];
      go(Screen::Run);
      stage_.shot(Stage::Shot::Menu);
      look(roster_.at(run_.foes[0]));
      return Ask::None;
    }
    go(Screen::Rival);
    fill(1);
    focus_.on = die_ ? int(roster_.list.size()) : shown_;
  } else {
    if (plan.crowd()) settle(); else plan.rival = wanted_[0] = shown().def;
    settings_.rival = content_.defs[size_t(plan.rival)].id, settings_.rounds = plan.rounds, settings_.changed = true;
    rematch();
  }
  return Ask::None;
}

Front::Ask Front::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, float dt, bool lobbyWaits) {
  sound_ = nullptr, chose_.clear();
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
  if (screen_ == Screen::Results) tally(age_ - dt);
  if (screen_ == Screen::Versus) {
    if (constexpr float kMeet = .12f; age_ >= kMeet && age_ - dt < kMeet) sound_ = "versus";
    stage_.one.dye(mine(plan.me)), stage_.two.dye(glm::vec3(0));
    const bool ready = late() < 0 && content_.near(plan.place());
    if (plan.crowd()) for (const auto& [seat, x] : row(ui)) {
      Stage::Place& p = stage_.crew[size_t(seat)];
      const glm::vec4 color = seat == 0 ? kOwn : !plan.mode().teams() ? kBone : plan.team(seat) == 0 ? kMate : kFoe;
      p.seat = seat + 1, p.aim = x / Stage::kPerMetre, p.rim = glm::vec3(color * color) * .9f;
      p.who.set(plan.seat(seat)), p.who.dye(seat ? glm::vec3(0) : mine(plan.me));
    }
    if (failed() >= 0) {                         // say so instead of waiting for ever
      if (enter || in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) content_.begin(failed(), true), sound_ = "press";
      if (escape) { sound_ = "back"; if (plan.run) press(IdRun); else choose(); }
      return Ask::None;
    }
    if (leaving_ < 0 && ready && (age_ > kVersus || (age_ > .8f && (enter || in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))))) leaving_ = 0;
    if (escape && leaving_ < 0) { if (plan.run) press(IdRun), stage_.shot(Stage::Shot::Menu); else choose(); sound_ = "back"; return Ask::None; }
    if (leaving_ >= 0 && (leaving_ += dt / .45f) >= 1) { close(); return Ask::Fight; }
    return Ask::None;
  }
  const bool choosing = (screen_ == Screen::Fighter || screen_ == Screen::Rival) && !offer_;
  stage_.one.dye(mine(stage_.one.def()));
  std::vector<Choice> list;
  const std::vector<Box> tiles = choosing ? cards(ui) : std::vector<Box>(), rows = choosing && !die_ && !mastery_ ? moves(ui) : std::vector<Box>();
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
    if (offer_) sound_ = "back", offer_ = false, focus_.on = IdForward;
    else if (screen_ == Screen::Rival) { sound_ = "back"; choose(); }
    else if (screen_ == Screen::Fighter) { sound_ = "back"; menu(); }
    else if (screen_ == Screen::Results) { sound_ = "back"; if (report_.online) return Ask::Lobby; menu(); }
    else if (screen_ == Screen::Run) { sound_ = "back"; menu(); focus_.on = IdRun; }
    else if (screen_ == Screen::Career) press(IdBack);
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
    if ((focus_.on == IdItems || focus_.on == IdCamps || focus_.on == IdMap) && did.turned) press(focus_.on);
    if (did.pressed == IdMode && in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))
      for (const Choice& c : list) if (c.id == IdMode) did.pressed = -1, did.turned = pointer.x < c.box.mid().x ? -1 : 1;
    if (focus_.on == IdMode && did.turned) setMode(plan.kind + did.turned), sound_ = "press";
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
      if (did.pressed == n && several()) { if (die_ && !click) return next(), Ask::None; look(n); }
      else if (did.pressed == n) { random(), focus_.on = shown_, sound_ = "dice"; return Ask::None; }
      else if (did.pressed != shown_ || die_ || content_.state(shown().def) == Content::Ready::Failed) look(did.pressed);
      else if (several()) next();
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
    if (focus_.on == b.id) ui.alpha = t * ease(focus_.lit), ui.text({kEdge, 420 + 6 * kLine + 20}, b.note, {19, kDim, kPlain});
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

void Front::drawTop(Ui& ui, const std::string& name, const std::string& title) const {
  const float x = ui.room.x - kEdge - kColumn;
  Letters big{74, kBone, kTitle, .03f, 0, .8f, .28f};
  big.size *= std::min(1.f, kColumn / std::max(1.f, Ui::width(name, big)));
  ui.text({x - 2, 82}, name, big);
  ui.line({x, 126}, kColumn, kBrass, 1.5f);
  ui.text({x, 148}, upper(title), {20, kBrass, kNarrow, .17f});
}
namespace {
void meter(Ui& ui, Box b, float share, glm::vec4 color) { ui.rect(b, with(kBone, .12f), b.size.y / 2); if (share > 0) ui.rect({b.pos, {std::max(b.size.y, b.size.x * std::min(1.f, share)), b.size.y}}, color, b.size.y / 2); }
}
void Front::drawMastery(Ui& ui) const {
  const float x = ui.room.x - kEdge - kColumn, right = ui.room.x - kEdge;
  const int def = shown().def;
  const Progress::One& own = progress_.of(def);
  const Mastery& m = progress_.mastery;
  float part;
  const int level = Mastery::levelOf(own.points, &part);
  ui.text({x, 184}, "LEVEL " + std::to_string(level), {26, kBone, kNarrow, .06f});
  int from = own.points;
  for (int l = 1; l < level; ++l) from -= Mastery::cost(l);
  ui.text({right, 184}, level >= Mastery::kLevels ? std::to_string(own.matches) + " matches, " + std::to_string(own.wins) + " won" : std::to_string(from) + " / " + std::to_string(Mastery::cost(level)), {17, kDim, kNarrow, .05f, 2});
  meter(ui, {{x, 204}, {kColumn, 6}}, part, kBrass);
  const auto over = [&](float y, const char* what) { ui.text({x, y}, what, {16, kBrass, kNarrow, .26f}); };
  over(240, "COLOURS"), over(332, "TITLES");
  const Look worn = progress_.look(def);
  float end = 0;
  for (const Button& b : buttons(ui)) {
    if (b.id < IdDye || b.id >= IdMove) continue;
    const bool title = b.id >= IdTitle, on = focus_.on == b.id;
    const int i = b.id - (title ? IdTitle : IdDye);
    const bool owned = title ? progress_.owns(def, i) : progress_.dyed(def, i), chosen = i == (title ? worn.title : worn.dye);
    if (title) {
      end = b.box.bottom();
      ui.rect(b.box, chosen ? with(kBrass, .22f) : glm::vec4(.030f, .031f, .038f, .74f), 3);
      Letters l{18, chosen ? kGlow : owned ? kBone : with(kDim, .55f), kNarrow, .03f, 1, 0};
      l.size *= std::min(1.f, (b.box.size.x - 14) / Ui::width(b.text, l));
      ui.text(b.box.mid(), b.text, l);
    } else {
      ui.rect(b.box, {.030f, .031f, .038f, .9f}, 3);
      if (i == 0) ui.text(b.box.mid(), "Own", {17, owned ? kBone : kDim, kNarrow, .03f, 1, 0});
      else {
        const glm::vec3 c = glm::pow(m.color(i), glm::vec3(1 / 2.2f)) * (owned ? 1.f : .32f);
        ui.shade(b.box.grown(-5), glm::vec4(glm::min(c * 1.15f, glm::vec3(1)), 1), glm::vec4(c * .7f, 1), {0, 1}, 2);
        if (!owned) ui.text(b.box.mid(), std::to_string(m.dyes[size_t(i) - 1].level), {18, kBone, kNarrow, .03f, 1, .8f});
      }
    }
    ui.frame(b.box, chosen ? kGlow : on ? kBrass : with(kBone, .14f), chosen ? 2.f : 1.f, 3);
  }
  float y = end + 34;
  over(y, "CHALLENGES");
  y += 30;
  for (const Challenge& c : m.challenges(def)) {
    const float got = progress_.got(def, c);
    const bool done = got >= c.count;
    const Letters l{16.5f, done ? kGlow : kBone, kNarrow, .02f};
    const std::string count = std::to_string(int(got)) + " / " + std::to_string(int(c.count));
    ui.text({x, y}, Ui::fit(c.text, kColumn - 90, l), l);
    if (done) ui.sign(Sign::Check, {right - 9, y}, 9, kGlow); else ui.text({right, y}, count, {16, kDim, kNarrow, .03f, 2});
    meter(ui, {{x, y + 14}, {kColumn, 4}}, got / std::max(1.f, c.count), done ? kGlow : kBrass);
    y += 44;
  }
}
void Front::drawOffer(Ui& ui) const {
  ui.layer();
  ui.rect({{0, 0}, ui.room}, {0, 0, 0, .62f});
  const glm::vec2 c = ui.room / 2.f;
  const Box b{{c.x - 340, c.y - 130}, {680, 270}};
  ui.soft(b, {0, 0, 0, .6f}, 24, 4);
  ui.rect(b, with(kInk, .97f), 4), ui.frame(b, with(kBrass, .5f), 1, 4);
  Letters l{40, kBone, kTitle, .03f, 1, 0, .2f};
  const std::string name = "NEW TO " + upper(content_.defs[size_t(shown().def)].name) + "?";
  l.size *= std::min(1.f, 600 / Ui::width(name, l));
  ui.text({c.x, c.y - 78}, name, l);
  ui.text({c.x, c.y - 26}, "A few short steps against a dummy show what each ability is for.", {19, kBone, kPlain, 0, 1, 0});
  ui.text({c.x, c.y + 4}, "You can do that later too, with the button Practice.", {17, kDim, kPlain, 0, 1, 0});
  for (const Button& x : buttons(ui)) button(ui, x.box, x.text, focus_.on == x.id, true, focus_.lit);
}
// What the match has brought, in the upper right corner of the results.
void Front::tally(float before) {                  // in step with drawGain
  if (gain_.def < 0) return;
  constexpr float kFrom = 1.1f, kTo = 1.95f, kEach = .075f, kDone = 2.05f;
  if (gain_.points > 0 && age_ > kFrom && age_ < kTo && int(age_ / kEach) != int(before / kEach)) sound_ = "counts";
  if (age_ >= kDone && before < kDone) sound_ = Mastery::levelOf(gain_.before + gain_.points) > Mastery::levelOf(gain_.before) ? "level" : !gain_.news.empty() ? "challenge" : sound_;
}
void Front::drawGain(Ui& ui) const {
  if (gain_.def < 0) return;
  const float right = ui.room.x - kEdge, wide = 330, x = right - wide;
  ui.alpha = in(.8f);
  const float grown = in(1.1f, 1.2f);
  const int now = gain_.before + int(float(gain_.points) * grown);
  float part;
  const int level = Mastery::levelOf(now, &part);
  const std::string name = upper(content_.defs[size_t(gain_.def)].name);
  Letters l{20, kBone, kNarrow, .10f, 0};
  l.size *= std::min(1.f, (wide - 110) / Ui::width(name, l));
  ui.text({x, 84}, name, l);
  ui.text({right, 84}, "LEVEL " + std::to_string(level), {20, kBrass, kNarrow, .10f, 2});
  meter(ui, {{x, 104}, {wide, 7}}, part, kBrass);
  ui.text({right, 130}, "+" + std::to_string(gain_.points), {18, kGlow, kNarrow, .06f, 2});
  float y = 160;
  for (size_t i = 0; i < gain_.news.size() && i < 6; ++i, y += 26) {
    ui.alpha = in(1.9f + .2f * float(i));
    const Letters t{17.5f, kGlow, kNarrow, .03f, 2, .8f};
    ui.text({right, y}, Ui::fit(gain_.news[i], 460, t), t);
  }
  ui.alpha = 1;
}
void Front::drawFighter(Ui& ui) const {
  const float x = ui.room.x - kEdge - kColumn, right = ui.room.x - kEdge;
  if (die_) {
    drawTop(ui, "ANYONE", "Left to chance");
    ui.paragraph({x, 208}, kColumn, "Somebody hungry will turn up. Somebody always does.", kWords);
    return;
  }
  const RosterEntry& r = shown();
  const CharacterDef& d = content_.defs[size_t(r.def)];
  drawTop(ui, upper(d.name), r.title);
  if (mastery_ && screen_ == Screen::Fighter) { drawMastery(ui); return; }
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
    const FightKeys keys(r.eyes);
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
  std::string step = plan.run ? "The gauntlet" : rival ? "2 of 2   You are " + content_.defs[size_t(plan.me)].name : "1 of 2";
  if (plan.training) step += "   Training";
  ui.text({kEdge, 50}, upper(step), {17, kBrass, kNarrow, .22f});
  Letters what{40, kBone, kTitle, .03f, 0, .8f, .2f};
  const std::string head = several() ? "CHOOSE " + upper(whose(seat_)) : rival ? "CHOOSE YOUR OPPONENT" : "CHOOSE YOUR FIGHTER";
  what.size *= std::min(1.f, kSide / Ui::width(head, what));
  ui.text({kEdge, 88}, head, what);
  const std::vector<Box> all = cards(ui);
  const int n = int(roster_.list.size()), front = die_ ? n : shown_;
  for (int i = 0; i <= n; ++i) if (i != front) drawCard(ui, i, all[size_t(i)]);
  drawCard(ui, front, all[size_t(front)]);       // its glow lies over the others
  drawFighter(ui);
  if (!die_ && (stage_.one.wanted() != stage_.one.def() || !stage_.one.here())) {
    const CharacterDef& d = content_.defs[size_t(shown().def)];
    const float beat = std::fmod(time_ * 1.4f, 3.f), x = ui.room.x / 2, y = ui.room.y - (rival ? 192.f : 250.f);
    for (int i = 0; i < 3; ++i) ui.sign(Sign::Fang, {x + 22 * float(i - 1), y + 26}, 8, with(kBrass, .25f + .75f * std::max(0.f, 1 - std::abs(beat - float(i) - .5f))));
    const bool lost = content_.state(shown().def) == Content::Ready::Failed;
    ui.text({x, y}, lost ? content_.problem(shown().def) + " Choose the card again to retry." : "Loading " + d.name, {19, lost ? kBad : kBone, kNarrow, .06f, 1, .8f});
  }
  if (several()) drawPlaces(ui);
  for (const Button& b : buttons(ui)) {
    const bool on = focus_.on == b.id;
    if (offer_ || (b.id > IdSeat && b.id < IdMove)) continue;
    if (b.id == IdPractice || b.id == IdMastery) { button(ui, b.box, b.text, on, b.enabled, focus_.lit, b.note); continue; }
    if (b.id == IdForward) { primary(ui, b.box, b.text, b.note, on, focus_.lit, time_); continue; }
    if (b.id >= IdLevel && b.id < IdLevel + 4) {
      if (b.id == IdLevel) ui.text({kEdge, b.box.pos.y - 14}, plan.run ? upper(std::string("Fights 1 to 3 ") + kLevels[std::max(0, plan.level - 1)].name + ", 4 to 6 " + kLevels[plan.level].name + ", 7 and 8 " + kLevels[std::min(3, plan.level + 1)].name) : "BOT LEVEL", {15, kBrass, kNarrow, plan.run ? .09f : .20f});
      const bool chosen = b.id - IdLevel == plan.level;
      button(ui, b.box, b.text, chosen || on, b.enabled, chosen ? 1.f : focus_.lit * .5f);
      continue;
    }
    button(ui, b.box, "", on, b.enabled, focus_.lit * .5f);
    ui.text({b.box.mid().x, b.box.pos.y + 15}, upper(b.note), {13.5f, kBrass, kNarrow, .16f, 1, 0});
    Letters what{20, on ? kGlow : kBone, kNarrow, .04f, 1, 0};
    what.size *= std::min(1.f, (b.box.size.x - 58) / Ui::width(b.text, what));
    ui.text({b.box.mid().x, b.box.pos.y + 38}, b.text, what);
    ui.sign(Sign::Left, {b.box.pos.x + 17, b.box.pos.y + 38}, 7, on ? kGlow : kDim);
    ui.sign(Sign::Right, {b.box.right() - 17, b.box.pos.y + 38}, 7, on ? kGlow : kDim);
  }
  hints(ui, {ui.room.x - kEdge, ui.room.y - 30}, offer_ ? std::vector<std::pair<std::string, std::string>>{{"Enter", "Select"}, {"Esc", "Back"}} : std::vector<std::pair<std::string, std::string>>{{"R", rival ? "Start" : plan.run ? "Begin" : "Next"}, {"Enter", "Select"}, {"Esc", "Back"}});
  const bool level = focus_.on >= IdLevel && focus_.on < IdLevel + 4;
  std::string line = controllerPrompts() ? "Turn the fighter with the right stick" : "Drag the fighter to turn them";
  if (focus_.on == IdItems) line = plan.draft ? "Draft: before each round you choose one of four items" : "Shop: before each round you get gold to buy items with";
  else if (focus_.on == IdCamps) line = !plan.camps ? "Nobody but the fighters in the arena, no crates and no prize in the middle" : std::string("Small creatures and crates that give ") + (plan.draft ? "some health back" : "gold") + ", and every now and then a prize in the middle";
  else if (focus_.on == IdMode) line = plan.mode().teams() ? "You and your bots against as many others. Whoever is left wins the round for the team" : plan.crowd() ? "Everybody against everybody. The last one standing wins the round" : "You against one bot";
  else if (focus_.on == IdMap) line = plan.map == 0 ? "Knellwater: a drowned abbey and all that lies around it" : "The Ruined Courtyard: small, so that you meet at once. For quick matches";
  else if (several() && focus_.on > IdSeat && focus_.on < IdMove) line = "Whoever you leave to chance is drawn when the fight starts";
  else if (level) line = std::string(kLevels[focus_.on - IdLevel].name) + " bot: " + kLevels[focus_.on - IdLevel].note;
  else if (focus_.on == IdPractice) line = "A few short steps against a dummy: what each ability does and when it is worth using";
  else if (focus_.on == IdMastery) line = "Matches with a fighter bring levels, and with them colours and titles. None of it makes anybody stronger";
  else if (focus_.on >= IdTitle && focus_.on < IdMove) {
    const int i = focus_.on - IdTitle, common = int(progress_.mastery.common().size());
    const auto& own = progress_.mastery.challenges(shown().def);
    line = i == 0 ? "No title" : i <= common ? "Comes with level " + std::to_string(progress_.mastery.common()[size_t(i) - 1].first) : i - common <= int(own.size()) ? "For a challenge: " + own[size_t(i - common) - 1].text : "";
  } else if (focus_.on >= IdDye && focus_.on < IdTitle) line = focus_.on == IdDye ? "As they came" : progress_.mastery.dyes[size_t(focus_.on - IdDye) - 1].name + ", comes with level " + std::to_string(progress_.mastery.dyes[size_t(focus_.on - IdDye) - 1].level);
  const Letters l{16, level || (focus_.on >= IdDye && focus_.on < IdMove) || (focus_.on >= IdItems && focus_.on <= IdMastery) ? kDim : kFaint, kNarrow, .03f};
  ui.text({kEdge, ui.room.y - 30}, Ui::fit(line, ui.room.x - 2 * kEdge - 340, l), l);
  if (offer_) { drawOffer(ui); return; }
  if (die_ || (mastery_ && !rival)) return;
  const std::vector<Box> rows = moves(ui);
  const size_t marked = size_t(focus_.on - IdMove);
  drawMoveDetails(ui, content_, shown(), rows, !keyed_ && !controllerPrompts() ? pointer_ : focus_.on >= IdMove && marked < rows.size() ? pixels(ui, rows[marked]).mid() : glm::vec2(-1), nullptr, nullptr, true);
}

// Who has been chosen when several come, over the fighter that is shown.
Box Front::place(const Ui& ui, int seat) const {
  const int n = plan.mode().fighters() - 1;
  const float left = kEdge + kSide + 24, right = ui.room.x - kEdge - kColumn - 24, wide = std::min(70.f, (right - left) / float(n) - 10);
  const bool parted = plan.mode().teams() && seat > plan.mode().each;
  const float all = float(n) * (wide + 10) - 10 + (plan.mode().teams() ? 20.f : 0.f);
  return {{(left + right - all) / 2 + float(seat - 1) * (wide + 10) + (parted ? 20.f : 0.f), 58}, {wide, wide * 1.12f}};
}
void Front::drawPlaces(Ui& ui) const {
  for (int i = 1; i < plan.mode().fighters(); ++i) {
    const Box b = place(ui, i);
    const int who = wanted_[size_t(i - 1)];
    const bool now = i == seat_, on = focus_.on == IdSeat + i, mate = plan.team(i) == 0;
    if (now) ui.soft(b, with(kBrass, .34f), 14, 3);
    if (who >= 0) drawPortrait(ui, content_, roster_.of(who), b, now || on ? 1.f : .72f, 3);
    else ui.shade(b, {.115f, .108f, .095f, 1}, {.03f, .03f, .034f, 1}, {0, 1}, 3), ui.sign(Sign::Die, b.mid(), b.size.x * .26f, now ? kGlow : kDim);
    ui.frame(b, now ? kGlow : on ? kBrass : with(kBone, .22f), now ? 2.f : 1.f, 3);
    ui.rect({{b.pos.x, b.bottom() + 4}, {b.size.x, 3}}, with(mate ? kMate : kFoe, now ? 1.f : .6f));
  }
  const Mode& m = plan.mode();
  const Letters l{15, kFoe, kNarrow, .18f, 1, .8f};
  ui.text({(place(ui, 1).pos.x + place(ui, m.teams() ? m.each : m.fighters() - 1).right()) / 2, 42}, "AGAINST", l);
  if (m.teams()) ui.text({(place(ui, m.each + 1).pos.x + place(ui, m.fighters() - 1).right()) / 2, 42}, "WITH", {15, kMate, kNarrow, .18f, 1, .8f});
}

// Everybody of a larger match: the player's side on the left.
std::vector<std::pair<int, float>> Front::row(const Ui& ui) const {
  const Mode& m = plan.mode();
  std::vector<int> order{0};
  for (int i = m.each + 1; m.teams() && i < m.fighters(); ++i) order.push_back(i);
  for (int i = 1; i <= (m.teams() ? m.each : m.fighters() - 1); ++i) order.push_back(i);
  const float gap = m.teams() ? 60.f : 0.f, each = std::min(268.f, (ui.room.x - 2 * kEdge - gap) / float(order.size()));
  std::vector<std::pair<int, float>> out;
  for (size_t i = 0; i < order.size(); ++i) out.push_back({order[i], (float(i) + .5f - float(order.size()) / 2) * each + (int(i) < m.each ? -gap / 2 : gap / 2)});
  return out;
}
void Front::drawRow(Ui& ui) const {
  const std::vector<std::pair<int, float>> all = row(ui);
  const float each = all.size() > 1 ? all[1].second - all[0].second : 200.f, y = ui.room.y / 2 + Stage::kFeet + 34;
  for (size_t i = 0; i < all.size(); ++i) {
    const auto& [seat, x] = all[i];
    const float t = in(.25f + .08f * float(i), .6f), at = ui.room.x / 2 + x;
    const glm::vec4 color = seat == 0 ? kOwn : plan.team(seat) == 0 ? kMate : kFoe;
    ui.alpha = t;
    Letters l{30, kBone, kTitle, .03f, 1, 1, .28f};
    const std::string name = upper(content_.defs[size_t(plan.seat(seat))].name);
    l.size *= std::min(1.f, (std::min(each, 268.f) - 24) / Ui::width(name, l));
    ui.text({at, y}, name, l);
    ui.rule({at, y + 24}, 170, color, 2);
    ui.text({at, y + 44}, seat == 0 ? "YOU" : upper(std::string(kLevels[plan.level].name) + " bot"), {17, color, kNarrow, .22f, 1});
  }
  ui.alpha = in(.6f, .5f);
  ui.text({ui.room.x / 2, y + 100}, std::string(plan.mode().name) + ", first to " + std::to_string(plan.rounds) + (plan.draft ? ", draft" : ""), {21, kBone, kNarrow, .10f, 1});
}

void Front::drawVersus(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x, 170}}, {0, 0, 0, .7f}, {0, 0, 0, 0}, {0, 1});
  ui.shade({{0, ui.room.y - 330}, {ui.room.x, 330}}, {0, 0, 0, 0}, {0, 0, 0, .88f}, {0, 1});
  const float cx = ui.room.x / 2, y = ui.room.y - 168;
  if (plan.crowd()) drawRow(ui);
  else for (const int side : {0, 1}) {
    const RosterEntry& r = roster_.of(side ? plan.rival : plan.me);
    const float t = in(.25f + .12f * float(side), .6f), x = side ? ui.room.x - kEdge + 60 * (1 - t) : kEdge - 60 * (1 - t);
    const glm::vec4 color = side ? kFoe : kOwn;
    const std::string name = upper(content_.defs[size_t(r.def)].name);
    ui.alpha = t;
    Letters l{88, kBone, kTitle, .03f, side ? 2 : 0, 1, .28f};
    l.size *= std::min(1.f, (cx - kEdge - 110) / Ui::width(name, l));
    ui.text({x, y}, name, l);
    ui.line({x, y + 54}, (side ? -1.f : 1.f) * (cx - kEdge - 80), color, 2);
    const std::string worn = side ? "" : progress_.mastery.title(plan.me, progress_.look(plan.me).title);
    ui.text({x, y + 80}, upper(worn.empty() ? r.title : worn), {21, color, kNarrow, .20f, side ? 2 : 0});
    if (const Letters small{17, with(kBone, .8f), kPlain, 0, side ? 2 : 0, .8f}; side && !plan.training && !r.against.empty()) {
      float down = y + 108;
      for (const std::string& line : Ui::wrap(r.against, 600, small)) ui.text({x, down}, line, small), down += 23;
    } else if (!side && progress_.kept() && progress_.of(plan.me).matches > 0) ui.text({x, y + 108}, "Level " + std::to_string(progress_.level(plan.me)) + ", " + std::to_string(progress_.of(plan.me).wins) + " of " + std::to_string(progress_.of(plan.me).matches) + " matches won", {17, kDim, kNarrow, .06f, 0});
    ui.text({x, 62}, side ? (plan.training ? "PRACTICE DUMMY" : upper(botName())) : "YOU", {21, color, kNarrow, .30f, side ? 2 : 0});
  }
  ui.alpha = in(.6f, .5f);
  if (!plan.crowd()) ui.sign(Sign::Fang, {cx, y - 4}, 34, kBrass), ui.sign(Sign::Fang, {cx, y - 14}, 20, {.05f, .045f, .04f, 1});
  if (!plan.training && !plan.crowd()) ui.text({cx, y + 80}, plan.run ? "Fight " + std::to_string(run_.stage) + " of " + std::to_string(Gauntlet::kFights) : "First to " + std::to_string(plan.rounds) + (plan.draft ? ", draft" : ""), {21, kBone, kNarrow, .10f, 1});
  ui.text({cx, 62}, upper(content_.arenas[size_t(plan.place())].title), {21, kDim, kNarrow, .30f, 1});
  ui.alpha = 1;
  if (const int lost = failed(); lost >= 0) {
    ui.text({cx, ui.room.y - 62}, content_.problem(lost), {20, kBad, kNarrow, .04f, 1});
    const std::vector<std::pair<std::string, std::string>> ways{{"Enter", "Try again"}, {"Esc", "Choose somebody else"}};
    hints(ui, {cx + hintsWidth(ways) / 2, ui.room.y - 34}, ways);
  } else if (const int who = late(); (who >= 0 || !content_.near(plan.place())) && age_ > 1) {
    ui.text({cx, ui.room.y - 60}, "Loading " + (who >= 0 ? content_.defs[size_t(who)].name : content_.arenas[size_t(plan.map)].title), {18, kDim, kNarrow, .08f, 1});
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
  ui.text({kEdge, 96}, upper(won ? "The match is yours" : report_.crowd() && !report_.teams() ? "You came " + nth(report_.place(report_.sides[0])) + " of " + std::to_string(report_.sides.size()) : "The match is over"), {20, color, kNarrow, .28f});
  ui.text({kEdge - 6 - 30 * (1 - t), 168}, won ? "VICTORY" : "DEVOURED", {124, won ? kGlow : glm::vec4(.90f, .52f, .44f, 1), kTitle, .03f, 0, .8f, .38f});
  ui.line({kEdge, 238}, 620 * in(.3f, .8f), color, 2);
  if (details_) drawDetails(ui); else if (report_.crowd()) drawTable(ui); else drawDuel(ui);
  drawGain(ui);
  ui.alpha = 1;
  for (const Button& x : buttons(ui)) button(ui, x.box, x.text, focus_.on == x.id, x.enabled, focus_.lit);
  const MatchReport::Side& best = report_.best();
  const RosterEntry& w = roster_.of(best.def);
  const float right = ui.room.x - kEdge;
  if (report_.crowd() && best.name.compare(0, content_.defs[size_t(w.def)].name.size(), content_.defs[size_t(w.def)].name) != 0) ui.text({right, ui.room.y - 168}, Ui::fit(best.name, 420, {24, color, kNarrow, .08f}), {24, color, kNarrow, .08f, 2});
  ui.text({right, ui.room.y - 128}, upper(content_.defs[size_t(w.def)].name), {40, kBone, kTitle, .06f, 2, 1, .2f});
  ui.text({right, ui.room.y - 90}, upper(w.title), {18, color, kNarrow, .22f, 2});
  ui.alpha = 1;
}
namespace {
glm::vec4 toneIn(const MatchReport& r, const MatchReport::Side& s) {      // the same as in the fight
  if (&s == &r.sides[0]) return kOwn;
  if (r.own(s.team)) return kMate;
  if (!r.crowd() || r.teams()) return kFoe;
  int n = 0;
  for (const MatchReport::Side& o : r.sides) n += !r.own(o.team) && o.team < s.team;
  return foeTone(n);
}
}
// The player next to the opponent, or in a larger match next to whatever hurt the player.
void Front::drawDetails(Ui& ui) const {
  const auto whole = [](float v) { return std::to_string(int(v + .5f)); };
  constexpr float kWide = 356;
  const float bottom = ui.room.y - 158;
  struct Row { Source source; int fighter; };
  const auto column = [&](int n, const MatchReport::Side& s, const std::vector<Row>& rows, const std::string& head, const std::string& under, bool taken) {
    const float x = kEdge + (kWide + 44) * float(n), right = x + kWide;
    const glm::vec4 color = taken ? kFoe : toneIn(report_, s);
    ui.alpha = in(.05f + .1f * float(n), .4f);
    float to = x;
    if (!taken) drawPortrait(ui, content_, roster_.of(s.def), {{x, 262}, {48, 48}}), ui.frame({{x, 262}, {48, 48}}, color, 2, 2), to += 62;
    const Letters l{21, color, kNarrow, .05f, 0, 0};
    ui.text({to, 276}, Ui::fit(head, right - to, l), l);
    ui.text({to, 299}, under, {17, kDim, kNarrow, .04f, 0, 0});
    float y = 344;
    const float most = rows.empty() ? 1.f : std::max(1.f, rows.front().source.amount);
    const size_t fits = size_t(std::clamp((bottom - (taken ? 0 : 78) - y) / 44, 1.f, 7.f));
    for (size_t i = 0; i < rows.size() && i < fits; ++i, y += 44) {
      const Source& from = rows[i].source;
      drawSource(ui, content_, roster_, from, {{x, y - 17}, {34, 34}});
      const MatchReport::Side* by = nullptr;
      for (const MatchReport::Side& o : report_.sides) if (o.id == rows[i].fighter) by = &o;
      const Letters t{18, kBone, kNarrow, .03f, 0, 0}, small{15, kDim, kNarrow, .03f, 0, 0};
      const float end = x + 54 + ui.text({x + 46, y - 7}, Ui::fit(sourceName(content_, roster_, from), kWide - 180, t), t);
      if (by) ui.text({end, y - 7}, Ui::fit(by->name, right - 66 - end, small), {15, toneIn(report_, *by), kNarrow, .03f, 0, 0});
      else if (!taken && !from.lasts) ui.text({right - 58, y - 7}, std::to_string(from.hits) + (from.hits == 1 ? " hit" : " hits"), {15, kDim, kNarrow, .03f, 2, 0});
      ui.text({right, y - 7}, whole(from.amount), {20, i ? kBone : kGlow, kNarrow, .02f, 2, 0});
      meter(ui, {{x + 46, y + 9}, {kWide - 46, 4}}, from.amount / most, with(by ? toneIn(report_, *by) : color, .9f));
    }
    if (rows.empty()) ui.text({x, y}, "No damage at all", {18, kFaint, kNarrow, .03f});
    if (taken || content_.shop.items.empty()) return;
    ui.text({x, bottom - 52}, "CARRIED AT THE END", {14, kBrass, kNarrow, .18f});
    for (size_t i = 0; i < s.items.size(); ++i) drawItem(ui, content_, s.items[i], {{x + 50 * float(i), bottom - 36}, {40, 40}}, 1);
    if (s.items.empty()) ui.text({x, bottom - 22}, "Nothing", {17, kFaint, kNarrow, .03f});
  };
  const auto dealt = [&](int n, const MatchReport::Side& s) {
    std::vector<Row> rows;
    for (const Source& from : s.sources) rows.push_back({from, -1});
    const std::string& who = content_.defs[size_t(s.def)].name;
    column(n, s, rows, s.name == who ? who : s.name + ", " + who, whole(s.dealt) + " damage", false);
  };
  if (report_.sides.size() < 2) return;
  dealt(0, report_.sides[0]);
  if (!report_.crowd()) { dealt(1, report_.sides[1]); return; }
  std::vector<Row> rows;
  float all = 0;
  for (const Recap::By& b : report_.taken) rows.push_back({b.source, b.fighter}), all += b.source.amount;
  column(1, report_.sides[0], rows, "What hurt you", whole(all) + " damage", true);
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
    const glm::vec4 color = toneIn(report_, s);
    const float grow = in(.55f + .08f * float(i), .5f);
    if (report_.teams() && !own && !parted) parted = true, y += 14;
    ui.alpha = grow;
    const Box row{{kEdge - 26 * (1 - grow), y - kRow / 2 + 3}, {kWide + 14, kRow - 6}};
    ui.rect(row, with(me ? kSlate : kCoal, me ? .85f : .70f), 3);
    ui.rect({row.pos, {3, row.size.y}}, color);
    const RosterEntry& r = roster_.of(s.def);
    drawPortrait(ui, content_, r, {row.pos + glm::vec2(10, 4), glm::vec2(row.size.y - 8)});
    ui.text({row.pos.x + 60, y - 9}, Ui::fit(s.name, 210, {20, color, kNarrow, .04f}), {20, color, kNarrow, .04f, 0, 0});
    const std::string& called = content_.defs[size_t(r.def)].name;      // a bot is named after its fighter
    ui.text({row.pos.x + 60, y + 12}, me || s.name.compare(0, called.size(), called) != 0 ? called : report_.online ? "Bot" : std::string(kLevels[fought_].name) + " bot", {15, kDim, kNarrow, .05f, 0, 0});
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

void Front::drawRun(Ui& ui) const {
  ui.shade({{0, 0}, {ui.room.x * .74f, ui.room.y}}, {.008f, .009f, .012f, .96f}, {.008f, .009f, .012f, 0}, {1, 0});
  ui.shade({{0, ui.room.y - 260}, {ui.room.x, 260}}, {0, 0, 0, 0}, {0, 0, 0, .55f}, {0, 1});
  const bool on = run_.on, done = run_.done(), lost = run_.last == Gauntlet::Last::Lost;
  const glm::vec4 color = !on && !done ? kFoe : kBrass;
  const float t = in(.10f, .6f);
  ui.alpha = t;
  const std::string over = on ? run_.last == Gauntlet::Last::None ? "The gauntlet" : lost ? "That one cost you a life" : "One more is behind you" : done ? "Nobody is left" : run_.last == Gauntlet::Last::Left ? "You gave up" : "Your last life is gone";
  ui.text({kEdge, 82}, upper(over), {20, color, kNarrow, .28f});
  Letters big{96, on || done ? kBone : glm::vec4(.90f, .52f, .44f, 1), kTitle, .03f, 0, .8f, .34f};
  const std::string head = on ? "FIGHT " + std::to_string(run_.stage) + " OF " + std::to_string(Gauntlet::kFights) : done ? "UNBEATEN" : run_.last == Gauntlet::Last::Left ? "OVER" : "DEVOURED";
  ui.text({kEdge - 4 - 30 * (1 - t), 150}, head, big);
  ui.line({kEdge, 212}, 790 * in(.2f, .8f), color, 2);
  if (details_) { drawDetails(ui), ui.alpha = 1, runButtons(ui); return; }
  // Whoever is behind the player and whoever still waits
  constexpr float kFace = 88, kGap = 100;
  for (int i = 0; i < Gauntlet::kFights; ++i) {
    const bool beaten = i + 1 < run_.stage, now = on && i + 1 == run_.stage;
    const float rise = in(.2f + .05f * float(i));
    ui.alpha = rise;
    const Box b = Box{{kEdge + kGap * float(i), 246 + 20 * (1 - rise)}, {kFace, kFace}}.grown(now ? 3.f : 0.f);
    if (now) ui.soft(b, with(kBrass, .34f + .10f * std::sin(time_ * 3)), 14, 3);
    drawPortrait(ui, content_, roster_.of(run_.foes[size_t(i)]), b, beaten ? .30f : now ? 1.f : .62f, 3);
    ui.frame(b, now ? kGlow : with(kBone, .18f), now ? 2.f : 1.f, 3);
    if (beaten) ui.sign(Sign::Check, b.mid(), 20, kGlow);
    ui.text({b.mid().x, 352}, upper(kLevels[run_.levelOf(i + 1)].name), {14, now ? kGlow : kDim, kNarrow, .12f, 1});
  }
  ui.alpha = in(.45f);
  ui.text({kEdge, 398}, "LIVES", {15, kBrass, kNarrow, .22f});
  for (int i = 0; i < Gauntlet::kLives; ++i) ui.sign(Sign::Fang, {kEdge + 14 + 38 * float(i), 432}, 18, i < run_.lives ? kGlow : with(kBone, .16f));
  ui.text({kEdge + 150, 398}, "WHAT YOU CARRY", {15, kBrass, kNarrow, .22f});
  float x = kEdge + 150;
  for (const uint8_t i : run_.items) if (i) drawItem(ui, content_, i - 1, {{x, 412}, {46, 46}}, 1), x += 58;
  if (x < kEdge + 151) ui.text({x, 430}, "Nothing yet. Before each fight you choose one of four items, and it stays with you.", {17, kDim, kPlain});
  ui.alpha = in(.6f);
  const int record = progress_.run(run_.me);
  if (on) {
    const RosterEntry& r = roster_.of(run_.foes[size_t(run_.stage - 1)]);
    ui.text({kEdge, 510}, "NEXT", {15, kBrass, kNarrow, .22f});
    ui.text({kEdge - 1, 545}, upper(content_.defs[size_t(r.def)].name), {42, kBone, kTitle, .03f, 0, .8f, .2f});
    ui.text({kEdge, 580}, upper(r.title) + "   " + upper(botName()), {17, kDim, kNarrow, .16f});
    ui.paragraph({kEdge, 612}, 620, r.against, {18, with(kBone, .86f), kPlain});
  } else {
    ui.text({kEdge, 524}, std::to_string(run_.beaten()) + " of " + std::to_string(Gauntlet::kFights) + " beaten with " + content_.defs[size_t(run_.me)].name, {28, kBone, kNarrow, .03f});
    ui.text({kEdge, 562}, run_.best ? "Your best with this fighter so far" : "Your best: " + std::to_string(record), {19, run_.best ? kGlow : kDim, kNarrow, .05f});
  }
  ui.alpha = 1;
  if (run_.last != Gauntlet::Last::None) drawGain(ui);
  runButtons(ui);
}
void Front::runButtons(Ui& ui) const {
  for (const Button& b : buttons(ui)) {
    if (b.id == IdOn || b.id == IdRun) primary(ui, b.box, b.text, b.note, focus_.on == b.id, focus_.lit, time_);
    else button(ui, b.box, b.text, focus_.on == b.id, b.enabled, focus_.lit);
  }
  if (focus_.on == IdMenu && run_.on) ui.text({kEdge + 350, ui.room.y - 40}, "It waits for you until you close the game", {16, kDim, kPlain});
  hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Enter", "Select"}, {"Esc", "Main menu"}});
}
void Front::drawCareer(Ui& ui) const {
  ui.rect({{0, 0}, ui.room}, {.008f, .009f, .012f, .93f});
  heading(ui, {kEdge, 92}, "CAREER");
  int matches = 0, wins = 0, record = 0, champion = -1;
  const RosterEntry *most = nullptr, *best = nullptr;
  const auto share = [](const Progress::One& o) { return o.matches ? float(o.wins) / float(o.matches) : 0.f; };
  std::vector<const RosterEntry*> all;
  for (const RosterEntry& r : roster_.list) {
    const Progress::One& o = progress_.of(r.def);
    all.push_back(&r), matches += o.matches, wins += o.wins;
    if (o.matches > (most ? progress_.of(most->def).matches : 0)) most = &r;
    if (o.matches >= 3 && o.wins > 0 && (!best || share(o) > share(progress_.of(best->def)))) best = &r;
    if (o.run > record) record = o.run, champion = r.def;
  }
  const auto percent = [](float s) { return std::to_string(int(s * 100 + .5f)) + "%"; };
  const auto over = [&](float x, float y, const char* what) { ui.text({x, y}, what, {16, kBrass, kNarrow, .22f}); };
  // All of it together
  ui.alpha = in(.05f);
  const std::pair<const char*, std::string> kFigures[] = {{"Matches", std::to_string(matches)}, {"Won", matches ? std::to_string(wins) + ", " + percent(float(wins) / float(matches)) : "0"},
                                                          {"Won in a row", std::to_string(progress_.streak()) + (progress_.longest() > progress_.streak() ? ", best " + std::to_string(progress_.longest()) : "")},
                                                          {"Played most", most ? content_.defs[size_t(most->def)].name : "Nobody yet"}, {"Wins most", best ? content_.defs[size_t(best->def)].name + ", " + percent(share(progress_.of(best->def))) : "Nobody yet"},
                                                          {"Gauntlet", record ? std::to_string(record) + " of " + std::to_string(Gauntlet::kFights) + ", " + content_.defs[size_t(champion)].name : "Not tried yet"}};
  float y = 190;
  over(kEdge, 158, "ALTOGETHER");
  for (const auto& [what, figure] : kFigures) {
    ui.text({kEdge, y}, what, {17, kDim, kNarrow, .04f});
    Letters l{27, kBone, kNarrow, .02f};
    l.size *= std::min(1.f, 290 / Ui::width(figure, l));
    ui.text({kEdge, y + 28}, figure, l);
    y += 76;
  }
  // Fighter by fighter, whoever has been played most first
  std::stable_sort(all.begin(), all.end(), [&](const auto* a, const auto* b) { return progress_.of(a->def).matches > progress_.of(b->def).matches; });
  ui.alpha = in(.15f);
  const float left = kEdge + 340, wide = 560;
  over(left, 158, "FIGHTERS");
  constexpr std::pair<const char*, float> kColumns[] = {{"LEVEL", 262}, {"MATCHES", 336}, {"WON", 398}, {"SHARE", 470}, {"GAUNTLET", 552}};
  for (const auto& [what, x] : kColumns) ui.text({left + x, 160}, what, {13, kDim, kNarrow, .08f, 2});
  const float each = std::min(42.f, (ui.room.y - 180 - 40) / float(std::max<size_t>(1, all.size())));
  y = 178 + each / 2;
  for (const RosterEntry* r : all) {
    const Progress::One& o = progress_.of(r->def);
    const Box row{{left, y - each / 2 + 2}, {wide, each - 4}};
    const glm::vec4 text = o.matches ? kBone : kFaint;
    ui.rect(row, with(kCoal, .75f), 3);
    drawPortrait(ui, content_, *r, {row.pos + glm::vec2(4, 2), glm::vec2(row.size.y - 4)}, o.matches ? 1.f : .4f);
    ui.text({left + 48, y}, content_.defs[size_t(r->def)].name, {19, text, kNarrow, .03f, 0, 0});
    const std::string cells[] = {std::to_string(progress_.level(r->def)), std::to_string(o.matches), std::to_string(o.wins), o.matches ? percent(share(o)) : "", o.run ? std::to_string(o.run) : ""};
    for (size_t c = 0; c < std::size(cells); ++c) ui.text({left + kColumns[c].second, y}, cells[c], {19, c == 4 && o.run == Gauntlet::kFights ? kGlow : text, kNarrow, .02f, 2, 0});
    y += each;
  }
  // The last matches, the newest first
  ui.alpha = in(.25f);
  const float from = left + wide + 44, to = std::min(ui.room.x - kEdge, left + wide + 44 + 560);
  over(from, 158, "LAST MATCHES");
  const std::vector<Progress::Past>& past = progress_.past();
  if (past.empty()) ui.paragraph({from, 194}, to - from, "Nothing yet. Every match that you play to its end is noted here.", {17, kDim, kPlain});
  y = 204;
  const long long today = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  for (size_t i = past.size(); i-- > 0 && y < ui.room.y - 70; y += 56) {
    const Progress::Past& p = past[i];
    const Box row{{from, y - 24}, {to - from, 50}};
    const glm::vec4 color = p.won ? kGlow : kFoe;
    ui.rect(row, with(kCoal, .75f), 3), ui.rect({row.pos, {3, row.size.y}}, color);
    if (!content_.playable(p.me)) continue;
    drawPortrait(ui, content_, roster_.of(p.me), {row.pos + glm::vec2(10, 6), {38, 38}});
    const std::string foe = content_.defs[size_t(p.me)].name + " " + (p.rival >= 0 && content_.playable(p.rival) ? "against " + content_.defs[size_t(p.rival)].name : p.teams ? std::to_string(p.fighters / 2) + " against " + std::to_string(p.fighters / 2) : "against " + std::to_string(p.fighters - 1) + " others");
    const Letters l{18, kBone, kNarrow, .03f, 0, 0};
    ui.text({from + 58, y - 8}, Ui::fit(foe, to - from - 130, l), l);
    const long long ago = std::max(0ll, today - p.at);
    const std::string when = ago < 3600 ? std::to_string(ago / 60) + " min ago" : ago < 86400 ? std::to_string(ago / 3600) + " h ago" : ago < 172800 ? "yesterday" : std::to_string(ago / 86400) + " days ago";
    ui.text({from + 58, y + 13}, (p.run ? "Gauntlet, " : "") + (p.online ? std::string("Online") : std::string(kLevels[p.level].name) + (p.fighters > 2 ? " bots" : " bot")) + ", " + when, {15, kDim, kNarrow, .03f, 0, 0});
    ui.text({to - 12, y}, p.fighters > 2 && !p.teams ? nth(p.place) : std::to_string(p.mine) + " : " + std::to_string(p.theirs), {23, color, kNarrow, .02f, 2, 0});
  }
  ui.alpha = 1;
  for (const Button& b : buttons(ui)) button(ui, b.box, b.text, focus_.on == b.id, b.enabled, focus_.lit);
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
    case Screen::Run: drawRun(ui); break;
    case Screen::Career: drawCareer(ui); break;
    case Screen::Settings: {
      ui.shade({{0, 0}, ui.room}, {.008f, .009f, .012f, .90f}, {.008f, .009f, .012f, .45f}, {1, 0});
      heading(ui, {kEdge, 118}, "SETTINGS");
      settingsPage_.draw(ui, {kEdge, 220}, settings_);
      const float x = kEdge + SettingsPage::kSize.x + 110;
      ui.text({x, 228}, "CONTROLS", {17, kBrass, kNarrow, .28f});
      drawControls(ui, {x, 268}, 560, nullptr, 40);      // all of them, for every fighter
      hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Esc", "Back"}});
      break;
    }
    default: break;
  }
  const float dark = std::max(smooth(veil_), leaving_ >= 0 ? smooth(leaving_) : 0.f);
  if (dark > 0) ui.layer(), ui.rect({{0, 0}, ui.room}, {0, 0, 0, dark});
}
}
