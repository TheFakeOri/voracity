#include "online_menu.h"
#include <algorithm>
#include <cmath>
#include <GLFW/glfw3.h>
#include "front.h"
#include "input.h"
#include "net/steam.h"
#include "progress.h"
namespace vor {
namespace steam = net::steam;
using namespace tone;
namespace {
constexpr size_t kGames = 9, kFriends = 8;    // rows that fit
constexpr double kSearchAgain = 8, kInviteAgain = 10;
constexpr float kEdge = 88, kWord = 5;        // kWord: seconds a line about somebody stays
constexpr int kFirst = 5;                      // rules in the first row
constexpr float kCardHigh = 158, kRuleWide = 186, kFighters = 620;     // kFighters: how wide the two rows of fighters are
std::string places(int now, int of) { return std::to_string(now) + " of " + std::to_string(of); }
}

OnlineMenu::OnlineMenu(net::Session& session, Content& content, const Roster& roster, Stage& stage, const Mastery& mastery) : session_(session), content_(content), roster_(roster), stage_(stage), mastery_(mastery) {}
bool OnlineMenu::chosen(const Seat& s) const {
  for (const net::Session::Turn& t : session_.draft().turns) if (t.seat == s.id && !t.ban) return t.done;
  return !session_.draft().on();
}

void OnlineMenu::show(int character) {
  using Stage = net::Session::Stage;
  if (inLobby()) focus_.on = idOf({{}, Do::Ready, "", ""});
  if (open_) return;
  open_ = true;
  age_ = 0;
  if (session_.stage() == Stage::Off) {
    session_.choose(character);
    if (!steam::running()) steam::start(steamProblem_);
    searchedAt_ = -100;
    focus_.on = idOf({{}, steam::running() ? Do::Quick : Do::StartSteam, "", ""});
  }
}
void OnlineMenu::setStage(glm::vec2 screen) {
  stage_.shot(inLobby() ? vor::Stage::Shot::Lobby : vor::Stage::Shot::Menu);
  content_.begin(session_.me().character, true);
  stage_.one.set(session_.me().character), stage_.one.dye(mastery_.color(session_.me().dye));
  if (!inLobby()) return;
  FrameScene unused;
  const Ui ui(unused, screen, menuScale(screen));
  const std::vector<Column> all = columns(ui);
  const auto there = [&](int id) { return std::any_of(all.begin(), all.end(), [&](const Column& c) { return c.seat && c.seat->id == id && chosen(*c.seat); }); };
  for (vor::Stage::Place& p : stage_.crew) if (p.seat && !there(p.seat)) p.who.clear(), p.seat = 0;
  for (const Column& c : all) {
    if (!c.seat || !chosen(*c.seat)) continue;
    auto at = std::find_if(stage_.crew.begin(), stage_.crew.end(), [&](const auto& p) { return p.seat == c.seat->id; });
    if (at == stage_.crew.end()) at = std::find_if(stage_.crew.begin(), stage_.crew.end(), [](const auto& p) { return p.seat == 0; });
    if (at == stage_.crew.end()) continue;
    const glm::vec4 tone = toneOf(*c.seat);
    at->seat = c.seat->id;
    at->aim = (c.card.mid().x - ui.room.x / 2) / vor::Stage::kPerMetre;
    at->rim = glm::vec3(tone * tone) * .9f;
    content_.begin(c.seat->character);
    at->who.set(c.seat->character), at->who.dye(mastery_.color(c.seat->dye));
  }
}

// The player blue, a teammate green, everybody else red once there are teams.
glm::vec4 OnlineMenu::toneOf(const Seat& s) const { return s.id == session_.me().id ? kOwn : !session_.rules().teams ? kBone : s.side == session_.me().side ? kMate : kFoe; }

Box OnlineMenu::sheet(const Ui& ui) { return {{ui.room.x - kEdge - 380, 198}, {380, 546}}; }
Box OnlineMenu::rule(const Ui& ui, int i) { return {{ui.room.x - kEdge - float((i < kFirst ? kFirst : int(RuleCount)) - i) * (kRuleWide + 10) + 10, i < kFirst ? 48.f : 122.f}, {kRuleWide, 66}}; }
std::string OnlineMenu::ruleText(int i) const {
  const net::Session::Rules& r = session_.rules();
  switch (i) {
    case Places: return std::to_string(r.places);
    case Mode: return r.teams ? "Two teams" : "Everyone alone";
    case Rounds: return std::to_string(r.rounds) + (r.rounds == 1 ? " round" : " rounds");
    case Camps: return r.camps ? "On" : "Off";
    case Picks: return r.picks ? "On" : "Off";
    case Map: return content_.arenas[size_t(std::clamp(r.map, 0, int(content_.arenas.size()) - 1))].name;
    default: return r.market == Market::Draft ? "Draft" : r.market == Market::Closed ? "None" : "Shop";
  }
}

// Whoever is there, team by team, and the places that are free.
std::vector<OnlineMenu::Column> OnlineMenu::columns(const Ui& ui) const {
  const std::vector<Seat>& seats = session_.seats();
  std::vector<const Seat*> order;
  for (const Seat& s : seats) order.push_back(&s);
  const bool teams = session_.rules().teams;
  if (teams) std::stable_sort(order.begin(), order.end(), [](const Seat* a, const Seat* b) { return a->side < b->side; });
  const size_t split = teams ? size_t(std::count_if(seats.begin(), seats.end(), [](const Seat& s) { return s.side == 0; })) : 0;
  const bool parted = split > 0 && split < order.size();
  while (!session_.draft().on() && int(order.size()) < session_.rules().places) order.push_back(nullptr);
  const float gap = parted ? 40.f : 0.f, each = std::min(268.f, (ui.room.x - 2 * kEdge + 14 - gap) / float(order.size()));
  float x = ui.room.x / 2 - (each * float(order.size()) + gap) / 2 + 7;
  std::vector<Column> out;
  for (size_t i = 0; i < order.size(); ++i, x += each) {
    if (parted && i == split) x += gap;
    out.push_back({order[i], {{x, ui.room.y / 2 + vor::Stage::kFeet + 16}, {each - 14, kCardHigh}}});
  }
  return out;
}

bool OnlineMenu::fits(const OpenGame& g) const { return g.lobby.version == session_.version() && g.lobby.members < g.lobby.seats; }
std::vector<OnlineMenu::OpenGame> OnlineMenu::games() const {
  std::vector<OpenGame> list;
  for (const steam::Lobby& l : steam::friendsLobbies()) list.push_back({l, true});
  for (const steam::Lobby& l : steam::publicLobbies())
    if (std::none_of(list.begin(), list.end(), [&](const OpenGame& g) { return g.lobby.id == l.id; })) list.push_back({l, false});
  const auto order = [&](const OpenGame& g) { return (g.lobby.version != session_.version() ? 8 : 0) + (g.lobby.members >= g.lobby.seats ? 4 : 0) + (g.lobby.state == "playing" ? 2 : 0) + (g.friends ? 0 : 1); };
  std::stable_sort(list.begin(), list.end(), [&](const OpenGame& a, const OpenGame& b) { return order(a) != order(b) ? order(a) < order(b) : a.lobby.members > b.lobby.members; });
  return list;
}

std::vector<OnlineMenu::Button> OnlineMenu::buttons(const Ui& ui) const {
  std::vector<Button> list;
  const auto add = [&](Box box, Do what, std::string text, bool enabled = true, std::string note = {}, uint64_t who = 0, int step = 0) { list.push_back({box, what, std::move(text), std::move(note), enabled, who, step}); };
  if (waiting()) { add({{kEdge, 280}, {250, 54}}, Do::Leave, "Cancel"); return list; }
  if (!inLobby()) {
    if (steam::running()) {
      add({{kEdge, 214}, {300, 86}}, Do::Quick, "Quick match");
      add({{kEdge, 322}, {300, 54}}, Do::HostPublic, "Host for everyone");
      add({{kEdge, 388}, {300, 54}}, Do::HostFriends, "Host for friends");
      add({{kEdge, 454}, {300, 54}}, Do::Refresh, steam::searching() ? "Searching" : "Search again", !steam::searching());
      const std::vector<OpenGame> all = games();
      for (size_t i = 0; i < std::min(all.size(), kGames); ++i) {
        const steam::Lobby& l = all[i].lobby;
        const bool same = l.version == session_.version(), full = l.members >= l.seats;
        add({{kEdge + 350, 282 + 52 * float(i)}, {600, 46}}, Do::Join, "", fits(all[i]), !same ? "Other version" : full ? "Full" : l.state == "playing" ? "Playing, join" : all[i].friends ? "Friend, join" : "Join", l.id);
      }
    } else add({{kEdge, 330}, {250, 56}}, Do::StartSteam, "Try again");
    add({{kEdge, ui.room.y - 98}, {200, 50}}, Do::Back, "Back");
    return list;
  }
  const Seat& me = session_.me();
  if (session_.draft().on()) {
    for (size_t i = 0; i < roster_.list.size(); ++i) {
      const size_t across = (roster_.list.size() + 1) / 2;
      const float w = std::min(84.f, (kFighters + 6) / float(across) - 6);
      add({{kEdge + (w + 6) * float(i % across), ui.room.y - 152 + 61 * float(i / across)}, {w, 55}}, Do::Fighter, "", session_.myTurn() && session_.unclaimed(roster_.list[i].def), "", uint64_t(i));
    }
    const float x = kEdge + kFighters + 30;
    if (session_.myTurn()) add({{ui.room.x - kEdge - 304, ui.room.y - 152}, {304, 116}}, Do::Settle, session_.draft().now()->ban ? "Ban" : "Pick", marked_ >= 0 && session_.unclaimed(marked_));
    add({{x, ui.room.y - 91}, {200, 55}}, Do::Leave, session_.hosting() ? "Close the lobby" : "Leave");
    return list;
  }
  const bool hosting = session_.hosting(), teams = session_.rules().teams, sheeted = friendsOpen();
  add({{ui.room.x - kEdge - 304, ui.room.y - 152}, {304, 116}}, Do::Ready, me.ready ? "Ready" : "Ready up", session_.obstacle().empty() && !me.playing);
  for (size_t i = 0; i < roster_.list.size(); ++i) {        // one's own fighter
    const size_t across = (roster_.list.size() + 1) / 2;
    const float w = std::min(84.f, (kFighters + 6) / float(across) - 6);
    add({{kEdge + (w + 6) * float(i % across), ui.room.y - 152 + 61 * float(i / across)}, {w, 55}}, Do::Fighter, "", true, "", uint64_t(i));
  }
  const float x = kEdge + kFighters + 30, wide = ui.room.x - kEdge - 304 - 30 - x, half = (wide - 8) / 2;       // between one's own fighter and Ready
  add({{x, ui.room.y - 152}, {wide, 55}}, Do::Practise, "Practise while waiting", !me.ready);
  if (!session_.local()) add({{x, ui.room.y - 91}, {half, 55}}, Do::Friends, sheeted ? "Hide friends" : "Invite friends");
  add({{session_.local() ? x : x + half + 8, ui.room.y - 91}, {session_.local() ? wide : half, 55}}, Do::Leave, hosting && session_.company() ? "Close the lobby" : "Leave");
  if (hosting) for (int i = 0; i < RuleCount; ++i) {
    const Box b = rule(ui, i);
    if (i == Items && session_.rules().market == Market::Closed) continue;
    add({{b.pos.x, b.pos.y + 26}, {34, 40}}, Do::Rule, "<", true, "", uint64_t(i), -1);
    add({{b.right() - 34, b.pos.y + 26}, {34, 40}}, Do::Rule, ">", true, "", uint64_t(i), 1);
  }
  const auto free = [&](const Box& b) { const Box s = sheet(ui); return !sheeted || b.right() < s.pos.x || b.pos.x > s.right() || b.bottom() < s.pos.y || b.pos.y > s.bottom(); };
  for (const Column& c : columns(ui)) {
    const Box& b = c.card;
    if (!free(b)) continue;
    if (!c.seat) {
      if (hosting) add({{b.pos.x + 16, b.mid().y - 4}, {b.size.x - 32, 42}}, Do::AddBot, "Add a bot", true, "", uint64_t(b.pos.x));
      continue;
    }
    const Seat& s = *c.seat;
    const uint64_t id = uint64_t(s.id);
    const bool mine = s.id == me.id, mayChange = mine || (hosting && s.bot);
    if (mayChange) add({{b.pos.x + 4, b.pos.y + 34}, {30, 36}}, Do::Previous, "<", true, "", id, -1), add({{b.right() - 34, b.pos.y + 34}, {30, 36}}, Do::Next, ">", true, "", id, 1);
    if (hosting && !mine) add({{b.right() - 30, b.pos.y + 4}, {26, 26}}, Do::Remove, "x", true, "", id);
    const float half = (b.size.x - 32 - 8) / 2;
    const bool both = s.bot && hosting && teams;
    if (s.bot && hosting) add({{b.pos.x + 16, b.pos.y + 92}, {both ? half : b.size.x - 32, 30}}, Do::Level, kLevels[std::clamp(s.level, 0, 3)].name, true, "", id);
    if (teams && (mine || hosting)) add({{b.pos.x + 16 + (both ? half + 8 : 0.f), b.pos.y + 92}, {both ? half : b.size.x - 32, 30}}, Do::Side, "Switch team", true, "", id);
  }
  if (sheeted) {
    const auto& friends = steam::friendsOnline();
    const Box r = sheet(ui);
    for (size_t i = 0; i < std::min(friends.size(), kFriends); ++i) {
      const steam::Friend& f = friends[(firstFriend_ + i) % friends.size()];
      const auto sent = invited_.find(f.id);
      const bool lately = sent != invited_.end() && now_ - sent->second < kInviteAgain;
      add({{r.pos.x + 18, r.pos.y + 92 + 46 * float(i)}, {r.size.x - 36, 40}}, Do::Invite, f.name, !lately, lately ? "Invited" : f.inGame ? "In the game" : "Invite", f.id);
    }
    if (friends.size() > kFriends) add({{r.pos.x + 18, r.pos.y + 92 + 46 * float(kFriends)}, {r.size.x - 36, 34}}, Do::OtherFriends, "More friends");
    if (steam::hasOverlay()) add({{r.pos.x + 18, r.bottom() - 52}, {r.size.x - 36, 38}}, Do::SteamWindow, "Invite through Steam");
  }
  return list;
}

void OnlineMenu::press(const Button& b) {
  constexpr auto& kChoices = net::Session::kRoundChoices;
  const auto other = [&](int character, int step) {             // in the order of the menu
    const int n = int(roster_.list.size());
    return roster_.list[size_t((roster_.at(character) + step + n) % n)].def;
  };
  const Seat* seat = session_.seat(int(b.who));
  const auto host = [&](steam::Reach reach) { session_.hostSteam(reach); friendsOpen_ = reach == steam::Reach::Friends; focus_.on = idOf({{}, Do::Leave, "", ""}); };
  switch (b.what) {
    case Do::Quick: {                           // where most people wait already; if there is nobody, others can find us
      const std::vector<OpenGame> all = games();
      const auto best = std::find_if(all.begin(), all.end(), [&](const OpenGame& g) { return fits(g); });
      if (best != all.end()) session_.joinSteam(best->lobby.id), focus_.on = idOf({{}, Do::Leave, "", ""});
      else host(steam::Reach::Everyone);
      break;
    }
    case Do::HostPublic: host(steam::Reach::Everyone); break;
    case Do::HostFriends: host(steam::Reach::Friends); break;
    case Do::Refresh: steam::search(); searchedAt_ = now_; sound_ = "page"; break;
    case Do::StartSteam: if (steam::start(steamProblem_)) focus_.on = idOf({{}, Do::Quick, "", ""}); break;
    case Do::Join: session_.joinSteam(b.who); focus_.on = idOf({{}, Do::Leave, "", ""}); break;
    case Do::Fighter: {
      const int def = roster_.list[size_t(b.who)].def;
      if (!session_.draft().on()) session_.choose(def);
      else if (marked_ == def) session_.pick(def), marked_ = -1, sound_ = "lock";       // twice on the same one
      else marked_ = def;
      break;
    }
    case Do::Settle: session_.pick(marked_), marked_ = -1, sound_ = "lock"; break;
    case Do::Previous: case Do::Next:
      if (seat && seat->bot) session_.setBot(seat->id, other(seat->character, b.step), seat->level);
      else session_.choose(other(session_.me().character, b.step));
      break;
    case Do::Level: if (seat) session_.setBot(seat->id, seat->character, (seat->level + 1) % 4); break;
    case Do::Side: if (seat) session_.setSide(seat->id, 1 - seat->side); break;
    case Do::Remove: session_.remove(int(b.who)); sound_ = "back"; break;
    case Do::AddBot: session_.addBot(); break;
    case Do::Rule: {
      net::Session::Rules r = session_.rules();
      if (b.who == Places) r.places += b.step;
      if (b.who == Mode) r.teams = !r.teams;
      if (b.who == Items) r.market = r.market == Market::Draft ? Market::Rounds : Market::Draft;
      if (b.who == Camps) r.camps = !r.camps;
      if (b.who == Picks) r.picks = !r.picks;
      if (b.who == Map) r.map = (r.map + b.step + session_.maps()) % session_.maps();
      if (b.who == Rounds) {
        const int n = int(std::size(kChoices)), at = int(std::find(std::begin(kChoices), std::end(kChoices), r.rounds) - std::begin(kChoices));
        r.rounds = kChoices[std::clamp(at + b.step, 0, n - 1)];
      }
      session_.setRules(r);
      break;
    }
    case Do::Ready: session_.ready(!session_.me().ready); sound_ = "lock"; break;
    case Do::Friends: friendsOpen_ = !friendsOpen_; break;
    case Do::Invite: if (steam::invite(b.who)) invited_[b.who] = now_; break;
    case Do::OtherFriends: firstFriend_ += kFriends; if (firstFriend_ >= steam::friendsOnline().size()) firstFriend_ = 0; break;
    case Do::SteamWindow: steam::openInviteWindow(); break;
    case Do::Leave: session_.leave(); if (!steam::running()) steam::start(steamProblem_); friendsOpen_ = false; focus_.on = idOf({{}, Do::Quick, "", ""}); sound_ = "back"; break;
    default: break;
  }
}

OnlineMenu::Went OnlineMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, double now, float dt) {
  now_ = now;
  age_ += dt, wordAge_ += dt;
  sound_ = nullptr;
  const bool canStart = inLobby() && session_.obstacle().empty();
  if (inLobby() && !session_.draft().on() && (!wasInLobby_ || (canStart && !couldStart_ && focus_.on == idOf({{}, Do::Practise, "", ""})))) focus_.on = idOf({{}, canStart ? Do::Ready : Do::Practise, "", ""});
  if (!canStart && !session_.draft().on() && focus_.on == idOf({{}, Do::Ready, "", ""})) focus_.on = idOf({{}, Do::Practise, "", ""});
  if (inLobby() && !wasInLobby_) wordAge_ = 100;
  if (!inLobby()) friendsOpen_ = friendsOpen_ && waiting();
  wasInLobby_ = inLobby(), couldStart_ = canStart;
  if (session_.stage() == net::Session::Stage::Off && steam::running() && !steam::searching() && now - searchedAt_ > kSearchAgain) steam::search(), searchedAt_ = now;
  setStage(screen);
  const float left = inLobby() ? session_.startsIn() : -1;
  if (const float mine = session_.myTurn() ? session_.draft().left : 100.f; mine < 5.f && std::ceil(mine) != std::ceil(mine + dt)) sound_ = "move";       // the last seconds
  if (const int n = left < 0 ? -1 : int(std::ceil(left)); n != counted_) counted_ = n, sound_ = n > 0 ? "move" : nullptr;
  if (inLobby()) {
    const auto& all = session_.seats();
    const size_t here = all.size(), ready = size_t(std::count_if(all.begin(), all.end(), [&](const Seat& s) { return s.ready && s.id != session_.me().id; }));
    if (company_ && here != company_) sound_ = here > company_ ? "joined" : "left";
    else if (company_ && ready != ready_) sound_ = ready > ready_ ? "on" : "off";
    company_ = here, ready_ = ready;
  } else company_ = ready_ = 0;
  if (const net::Session::Draft& d = session_.draft(); d.on()) {
    if (turn_ != d.at + 1) {                     // somebody else's turn, or ours
      if (turn_) sound_ = "struck";              // somebody has decided
      turn_ = d.at + 1, marked_ = -1;
      if (session_.myTurn()) sound_ = "turn", focus_.on = -1;
    }
    if (marked_ >= 0 && session_.myTurn() && d.left < .4f && session_.unclaimed(marked_)) session_.pick(marked_), marked_ = -1;       // before the time runs out over it
    if (in.back()) return Went::Nowhere;
  } else turn_ = 0, marked_ = -1;
  if (in.back()) {       // never leaves a lobby by accident
    sound_ = "back";
    if (waiting()) { session_.leave(); if (!steam::running()) steam::start(steamProblem_); }
    else if (friendsOpen()) friendsOpen_ = false;
    else if (!inLobby() || !session_.me().ready) return Went::Back;
    else session_.ready(false);
    return Went::Nowhere;
  }
  FrameScene unused;
  const Ui ui(unused, screen, menuScale(screen));
  const std::vector<Button> list = buttons(ui);
  std::vector<Choice> choices;
  for (const Button& b : list) choices.push_back({idOf(b), pixels(ui, b.box), b.enabled});
  const Focus::Did did = focus_.update(in, pointer, choices);
  focus_.tick(dt);
  if (did.moved) sound_ = "move";
  if (in.readied() && session_.draft().on()) { if (session_.myTurn() && marked_ >= 0) session_.pick(marked_), marked_ = -1, sound_ = "lock"; return Went::Nowhere; }
  if (in.readied() && inLobby() && !friendsOpen()) for (const Button& b : list) if (b.what == Do::Ready && b.enabled) { session_.ready(!session_.me().ready), sound_ = "lock"; return Went::Nowhere; }
  if (did.pressed < 0) return Went::Nowhere;
  sound_ = "press";
  for (const Button& b : list) {
    if (idOf(b) != did.pressed) continue;
    if (b.what == Do::Back) { sound_ = "back"; return Went::Back; }
    if (b.what == Do::Practise) return Went::Practise;
    press(b);
    break;
  }
  return Went::Nowhere;
}

void OnlineMenu::drawColumn(Ui& ui, const Column& c) const {
  const Box& b = c.card;
  const float x = b.mid().x;
  if (!c.seat) {
    ui.rect(b, with(kInk, .55f), 3), ui.frame(b, with(kBone, .09f), 1, 3);
    ui.text({x, b.pos.y + (session_.hosting() ? 44.f : 79.f)}, "Free place", {18, kFaint, kNarrow, .06f, 1, 0});
    return;
  }
  const Seat& s = *c.seat;
  const bool mine = s.id == session_.me().id, host = s.id == session_.seats().front().id, crossed = session_.hosting() && !mine;
  const glm::vec4 color = toneOf(s);
  ui.soft(b, {0, 0, 0, .5f}, 22, 4);
  ui.shade(b, {.050f, .052f, .062f, .95f}, {.026f, .027f, .033f, .97f}, {0, 1}, 3);
  ui.frame(b, s.ready && !s.bot && !s.playing ? with(kGood, .55f) : with(kBone, .13f), 1, 3);
  ui.rect({b.pos, {b.size.x, 3}}, with(color, mine || session_.rules().teams ? 1.f : .45f), 1);
  const Letters who{19, color, kNarrow, .05f, 1, 0};
  ui.text({x, b.pos.y + 20}, Ui::fit(mine ? s.name + " (you)" : s.name, b.size.x - (crossed ? 68 : 20), who), who);
  Letters name{25, kBone, kTitle, .04f, 1, 0, .2f};
  const bool drafting = session_.draft().on(), there = chosen(s);
  const net::Session::Turn* turn = session_.draft().now();
  const bool now = turn && turn->seat == s.id;
  if (now) ui.frame(b, kGlow, 2, 3);
  const std::string text = there ? upper(content_.defs[size_t(s.character)].name) : "?";
  name.size *= std::min(1.f, (b.size.x - 74) / Ui::width(text, name));
  ui.text({x, b.pos.y + 52}, text, name);
  std::vector<std::string> facts;
  if (host) facts.push_back("Host");
  if (s.bot && !session_.hosting()) facts.push_back(std::string(kLevels[std::clamp(s.level, 0, 3)].name));
  if (!s.bot && !host && session_.company()) facts.push_back(std::to_string(s.ping) + " ms");
  if (const std::string title = there ? mastery_.title(s.character, s.title) : ""; !title.empty() && b.size.x > 200) facts.push_back("\"" + title + "\"");
  if (s.wins > 0) facts.push_back(std::to_string(s.wins) + (s.wins == 1 ? " win" : " wins"));
  std::string line;
  for (const std::string& f : facts) line += (line.empty() ? "" : "   ") + f;
  ui.text({x, b.pos.y + 78}, line, {15, kDim, kNarrow, .05f, 1, 0});
  const std::string state = drafting ? now ? turn->ban ? "BANS NOW" : "PICKS NOW" : there ? "PICKED" : "WAITS" : s.playing ? "IN THE MATCH" : s.bot ? "BOT" : s.ready ? "READY" : "NOT READY";
  const glm::vec4 tone = drafting ? now ? kGlow : there ? kBrass : kFaint : s.playing ? kBrass : s.bot ? kFaint : s.ready ? kGood : kFaint;
  const Letters l{18, tone, kNarrow, .12f, 1, 0};
  const bool ticked = !drafting && s.ready && !s.bot && !s.playing;
  const float w = ui.text({x + (ticked ? 10.f : 0.f), b.bottom() - 18}, state, l);
  if (ticked) ui.sign(Sign::Check, {x - w / 2 - 8, b.bottom() - 18}, 8, kGood);
}

void OnlineMenu::drawPicks(Ui& ui) const {
  const net::Session::Draft& d = session_.draft();
  const net::Session::Turn* now = d.now();
  const float cx = ui.room.x / 2;
  heading(ui, {kEdge, 92}, "BAN AND PICK", "Before the match");
  // Who is out, in the order of the bans.
  std::vector<const net::Session::Turn*> bans;
  for (const auto& t : d.turns) if (t.ban) bans.push_back(&t);
  const float w = 62, x = ui.room.x - kEdge - float(bans.size()) * (w + 8) + 8;
  if (!bans.empty()) ui.text({ui.room.x - kEdge, 48}, "BANNED", {16, kBrass, kNarrow, .22f, 2});
  for (size_t i = 0; i < bans.size(); ++i) {
    const Box b{{x + float(i) * (w + 8), 64}, {w, w}};
    if (bans[i]->chosen >= 0) {
      drawPortrait(ui, content_, roster_.of(bans[i]->chosen), b, .45f, 3);
      ui.sign(Sign::Cross, b.mid(), 17, kBad);
    } else ui.rect(b, with(kInk, .7f), 3), ui.text(b.mid(), bans[i]->done ? "None" : "", {16, kFaint, kNarrow, .03f, 1, 0});
    ui.frame(b, bans[i] == now ? kGlow : with(kBone, .18f), bans[i] == now ? 2.f : 1.f, 3);
    const Seat* s = session_.seat(bans[i]->seat);
    const Letters l{13, s ? toneOf(*s) : kFaint, kNarrow, .02f, 1, .6f};
    if (s) ui.text({b.mid().x, b.bottom() + 12}, Ui::fit(s->id == session_.me().id ? "You" : s->name, w + 4, l), l);
  }
  const Seat* s = now ? session_.seat(now->seat) : nullptr;
  const bool mine = session_.myTurn();
  const std::string what = !now ? "GET READY" : mine ? now->ban ? "BAN A FIGHTER" : "PICK YOUR FIGHTER" : upper((s ? s->name : "Somebody") + (now->ban ? " bans" : " picks"));
  Letters l{44, mine || !now ? kGlow : kBone, kTitle, .05f, 1, 1, .25f};
  l.size *= std::min(1.f, 560 / Ui::width(what, l));
  ui.soft({{cx - 250, 128}, {500, 70}}, {0, 0, 0, .55f}, 40, 20);
  ui.text({cx, 152}, what, l);
  if (now) {
    const float most = now->ban ? 20.f : 30.f;
    ui.rect({{cx - 150, 188}, {300, 4}}, with(kBone, .14f), 2);
    ui.rect({{cx - 150, 188}, {300 * std::clamp(d.left / most, 0.f, 1.f), 4}}, d.left < 5 ? kBad : kBrass, 2);
    ui.text({cx, 210}, std::to_string(int(std::ceil(d.left))), {20, d.left < 5 ? kBad : kDim, kNarrow, .04f, 1});
  }
  for (const Column& c : columns(ui)) if (c.seat) drawColumn(ui, c);
  const std::string line = wordAge_ < kWord ? word_ : !now ? "Everybody has chosen" : !mine ? "Nobody can play the same fighter as another" : now->ban ? "Nobody can play the fighter you ban, you neither" : "Choose one that is left";
  ui.text({cx, ui.room.y / 2 + vor::Stage::kFeet + 16 + kCardHigh + (ui.room.y / 2 - 152 - vor::Stage::kFeet - 16 - kCardHigh) / 2}, line, {18, kDim, kNarrow, .03f, 1, 1});
}
void OnlineMenu::drawLobby(Ui& ui) const {
  if (session_.draft().on()) { drawPicks(ui); return; }
  const float cx = ui.room.x / 2;
  const net::Session::Rules& rules = session_.rules();
  const std::string reach = session_.local() ? (session_.hosting() ? "Local network, " + net::localAddress() : "Local network") : session_.hosting() ? (session_.reach() == steam::Reach::Friends ? "For friends" : "Open to everyone") : "Hosted by " + session_.seats().front().name;
  heading(ui, {kEdge, 92}, "LOBBY", Ui::fit(reach, 420, {17, kBrass, kNarrow, .30f}));
  ui.text({kEdge + 262, 98}, places(int(session_.seats().size()), rules.places), {20, kDim, kNarrow, .05f});
  constexpr const char* kTitles[] = {"PLACES", "WHO FIGHTS WHOM", "FIRST TO", "ITEMS", "CREATURES", "MAP", "BAN AND PICK"};
  for (int i = 0; i < RuleCount; ++i) {
    const Box b = rule(ui, i);
    ui.rect({b.pos + glm::vec2(0, 26), {b.size.x, 40}}, with(kInk, .72f), 2), ui.frame({b.pos + glm::vec2(0, 26), {b.size.x, 40}}, with(kBone, .12f), 1, 2);
    ui.text({b.mid().x, b.pos.y + 10}, kTitles[i], {14, kBrass, kNarrow, .16f, 1});
    Letters l{20, kBone, kNarrow, .03f, 1, 0};
    l.size *= std::min(1.f, (b.size.x - 72) / Ui::width(ruleText(i), l));
    ui.text({b.mid().x, b.pos.y + 46}, ruleText(i), l);
  }
  for (const Column& c : columns(ui)) drawColumn(ui, c);
  // One line about how things stand, or what has just happened.
  const float y = ui.room.y / 2 + vor::Stage::kFeet + 16 + kCardHigh + (ui.room.y / 2 - 152 - vor::Stage::kFeet - 16 - kCardHigh) / 2;
  std::string line = session_.status();
  glm::vec4 tone = kBad;
  const net::Session::Result& r = session_.result();
  const std::string obstacle = session_.obstacle();
  const float left = session_.startsIn();
  if (left >= 0) {
    ui.soft({{cx - 190, 158}, {380, 30}}, {0, 0, 0, .55f}, 40, 20);
    ui.text({cx, 172}, "STARTING IN " + std::to_string(std::max(1, int(std::ceil(left)))), {40, kGlow, kTitle, .10f, 1, 1, .25f});
  }
  if (wordAge_ < kWord) line = word_, tone = with(kBone, std::min(1.f, kWord - wordAge_));
  else if (line.empty()) {
    tone = kDim;
    std::vector<std::string> late;
    for (const Seat& s : session_.seats()) if (!s.bot && !s.ready) late.push_back(s.id == session_.me().id ? "you" : s.name);
    if (left >= 0) line = session_.company() ? "Press Ready again if you need a moment" : "";
    else if (session_.matchIsOn()) line = "They are in the middle of a match. You are in the next one.";
    else if (!obstacle.empty()) line = obstacle;
    else if (session_.me().ready && !late.empty()) line = late.size() == 1 ? "Waiting for " + late[0] + " to be ready" : "Waiting for " + std::to_string(late.size()) + " players to be ready";
    else if (r.there) line = (r.won ? r.winner == "Your team" ? "Your team won" : "You won" : r.winner + " won") + std::string(" the last match. Ready up for another one."), tone = r.won ? kBrass : kBone;
    else line = session_.company() ? "The match starts when everybody is ready" : "Ready up to fight the bots, or wait for others to join";
  }
  const Letters l{18, tone, kNarrow, .03f, 1, 1};
  ui.text({cx, y}, Ui::fit(line, ui.room.x - 2 * kEdge, l), l);
}

void OnlineMenu::drawGames(Ui& ui) const {
  heading(ui, {kEdge, 130}, "ONLINE", steam::running() ? "Signed in as " + steam::myName() : "With others");
  if (waiting()) {
    ui.text({kEdge, 226}, session_.hosting() ? "Opening a lobby" : "Joining", {24, kBone, kNarrow, .05f});
    for (int i = 0; i < 3; ++i) ui.sign(Sign::Fang, {kEdge + 210 + 22 * float(i), 226}, 8, with(kBrass, .25f + .75f * float(std::max(0., 1 - std::abs(std::fmod(now_ * 1.4, 3.) - i - .5)))));
    return;
  }
  if (!steam::running()) {
    ui.text({kEdge, 226}, "Playing online needs Steam.", {25, kBone, kNarrow, .03f});
    ui.paragraph({kEdge, 264}, 560, steamProblem_, {17, kDim, kPlain});
    return;
  }
  const Box list{{kEdge + 330, 214}, {640, 548}};
  panel(ui, list);
  ui.text({list.pos.x + 20, 246}, "OPEN GAMES", {17, kBrass, kNarrow, .24f, 0, 0});
  const std::vector<OpenGame> all = games();
  const size_t n = all.size();
  if (!n) ui.text({list.pos.x + 20, 296}, steam::searching() ? "Looking for games" : "Nobody is hosting right now. Quick match opens a lobby that others can find.", {18, kDim, kNarrow, .03f, 0, 0});
  if (n > kGames) ui.text({list.right() - 20, 246}, "and " + std::to_string(n - kGames) + " more", {16, kFaint, kNarrow, .03f, 2, 0});
}

void OnlineMenu::drawButton(Ui& ui, const Button& b) const {
  const bool on = b.enabled && focus_.on == idOf(b);
  if (b.text == "<" || b.text == ">") {
    if (on) ui.soft(b.box, with(kBrass, .25f), 10, 4);
    ui.sign(b.text == "<" ? Sign::Left : Sign::Right, b.box.mid(), 9, on ? kGlow : kDim);
    return;
  }
  switch (b.what) {
    case Do::Remove:
      if (on) ui.rect(b.box, with(kBad, .22f), 3);
      ui.sign(Sign::Cross, b.box.mid(), 7, on ? kBad : kFaint);
      return;
    case Do::Fighter: {
      const RosterEntry& r = roster_.list[size_t(b.who)];
      const bool drafting = session_.draft().on(), gone = drafting && !session_.unclaimed(r.def);
      const bool now = drafting ? r.def == marked_ : r.def == session_.me().character;
      drawPortrait(ui, content_, r, b.box, gone ? .22f : now || on ? 1.f : .72f);
      if (gone) for (const auto& t : session_.draft().turns) if (t.chosen == r.def) ui.sign(t.ban ? Sign::Cross : Sign::Check, b.box.mid(), 13, t.ban ? kBad : kBrass);
      ui.frame(b.box, on ? kGlow : now ? kOwn : with(kBone, .18f), on || now ? 2.f : 1.f, 2);
      if (on) {
        const Letters l{16, kBone, kNarrow, .04f, 1, 0};
        const std::string& name = content_.defs[size_t(r.def)].name;
        const Box tag{{b.box.mid().x - Ui::width(name, l) / 2 - 10, b.box.bottom() - 27}, {Ui::width(name, l) + 20, 24}};      // above it there is the line about how things stand
        ui.rect(tag, with(kInk, .95f), 2), ui.frame(tag, with(kBrass, .6f), 1, 2), ui.text(tag.mid(), name, l);
      }
      return;
    }
    case Do::Quick: primary(ui, b.box, b.text, "Joins an open game or starts one", on, focus_.lit, float(now_)); return;
    case Do::Ready: {
      int ready = 0, people = 0;
      for (const Seat& s : session_.seats()) if (!s.bot) ++people, ready += s.ready;
      const std::string note = session_.matchIsOn() ? "For the next match" : people > 1 ? places(ready, people) + " are ready" : "Against the bots";
      if (session_.me().ready || !b.enabled) {
        button(ui, b.box, "", on, b.enabled, focus_.lit);
        if (b.enabled) ui.rect(b.box, with(kGood, .20f), 2), ui.frame(b.box, kGood, 2, 2), ui.sign(Sign::Check, {b.box.pos.x + 52, b.box.pos.y + 46}, 13, kGood);
        ui.text({b.box.mid().x + (b.enabled ? 14.f : 0.f), b.box.pos.y + 46}, upper(b.text), {38, b.enabled ? kBone : kFaint, kTitle, .06f, 1, 0, .2f});
        ui.text({b.box.mid().x, b.box.pos.y + 86}, !b.enabled ? "Nobody to fight yet" : people > 1 ? note : "Press again to wait", {17, b.enabled ? kDim : kFaint, kNarrow, .05f, 1, 0});
      } else primary(ui, b.box, b.text, note, on, focus_.lit, float(now_));
      if (b.enabled) ui.key(b.box.pos + glm::vec2(14, 90), "R", 26);
      return;
    }
    case Do::Settle: {
      const std::string who = marked_ >= 0 ? content_.defs[size_t(marked_)].name : "Choose a fighter first";
      if (b.enabled) primary(ui, b.box, b.text, who, on, focus_.lit, float(now_)), ui.key(b.box.pos + glm::vec2(14, 90), "R", 26);
      else {
        button(ui, b.box, "", false, false, 0);
        ui.text({b.box.mid().x, b.box.pos.y + 46}, upper(b.text), {38, kFaint, kTitle, .06f, 1, 0, .2f});
        ui.text({b.box.mid().x, b.box.pos.y + 86}, who, {17, kFaint, kNarrow, .05f, 1, 0});
      }
      return;
    }
    case Do::Join: {
      button(ui, b.box, "", on, b.enabled, focus_.lit);
      for (const OpenGame& g : games()) {
        if (g.lobby.id != b.who) continue;
        const glm::vec4 c = !b.enabled ? kFaint : on ? kGlow : kBone, d = b.enabled ? kDim : kFaint;
        const float y = b.box.mid().y;
        const Letters name{21, c, kNarrow, .03f, 0, 0}, small{16, d, kNarrow, .03f, 0, 0};
        ui.text({b.box.pos.x + 14, y}, Ui::fit(g.lobby.host, 180, name), name);
        if (g.lobby.version == session_.version()) {
          ui.text({b.box.pos.x + 208, y}, std::to_string(g.lobby.members) + " / " + std::to_string(g.lobby.seats), {18, c, kNarrow, .03f, 0, 0});
          ui.text({b.box.pos.x + 268, y}, g.lobby.mode == "teams" ? "Teams" : "Alone", small);
          ui.text({b.box.pos.x + 336, y}, g.lobby.items == "draft" ? "Draft" : "Shop", small);
          ui.text({b.box.pos.x + 396, y}, "First to " + std::to_string(g.lobby.rounds), small);
        }
        ui.text({b.box.right() - 14, y}, b.note, {17, d, kNarrow, .04f, 2, 0});
        break;
      }
      return;
    }
    default: button(ui, b.box, b.text, on, b.enabled, focus_.lit, b.note);
  }
}

void OnlineMenu::draw(FrameScene& s, glm::vec2 screen) const {
  Ui ui(s, screen, menuScale(screen));
  ui.alpha = ease(age_ / .3f);
  if (inLobby()) {
    ui.shade({{0, 0}, {ui.room.x, 190}}, {.008f, .009f, .012f, .88f}, {.008f, .009f, .012f, 0}, {0, 1});
    ui.shade({{0, ui.room.y / 2 + 60}, {ui.room.x, 160}}, {0, 0, 0, 0}, {.006f, .007f, .009f, .86f}, {0, 1});
    ui.rect({{0, ui.room.y / 2 + 220}, {ui.room.x, ui.room.y / 2 - 220}}, {.006f, .007f, .009f, .86f});
    drawLobby(ui);
  } else {
    ui.shade({{0, 0}, {ui.room.x * .80f, ui.room.y}}, {.008f, .009f, .012f, .90f}, {.008f, .009f, .012f, 0}, {1, 0});
    ui.shade({{0, ui.room.y - 220}, {ui.room.x, 220}}, {0, 0, 0, 0}, {0, 0, 0, .8f}, {0, 1});
    drawGames(ui);
    if (const std::string& line = session_.status(); !line.empty()) ui.paragraph({kEdge, ui.room.y - 118}, 900, line, {19, kBad, kNarrow, .03f});
    if (!waiting()) hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Esc", "Back"}});
  }
  const auto onSheet = [](const Button& b) { return b.what == Do::Invite || b.what == Do::OtherFriends || b.what == Do::SteamWindow; };
  const std::vector<Button> all = buttons(ui);
  for (const Button& b : all) if (!onSheet(b)) drawButton(ui, b);
  if (friendsOpen()) {
    ui.layer();
    const Box c = sheet(ui);
    panel(ui, c);
    ui.text({c.pos.x + 20, c.pos.y + 36}, "FRIENDS ONLINE", {17, kBrass, kNarrow, .24f, 0, 0});
    ui.text({c.pos.x + 20, c.pos.y + 64}, session_.reach() == steam::Reach::Friends || !session_.hosting() ? "Invite them to this lobby" : "Or wait: anyone can join now", {16, kDim, kNarrow, .03f, 0, 0});
    if (steam::friendsOnline().empty()) ui.text({c.pos.x + 20, c.pos.y + 110}, "Nobody right now", {18, kFaint, kNarrow, .03f, 0, 0});
    for (const Button& b : all) if (onSheet(b)) drawButton(ui, b);
  }
  ui.alpha = 1;
}

bool OnlineMenu::updateInvitation(const InputLayer& in) {
  const auto& i = session_.invitation();
  if (!i || session_.stage() == net::Session::Stage::Match) return false;
  if (in.keyPressed(GLFW_KEY_N) || in.padPressed(Pad::Menu)) { session_.dismiss(); return false; }
  if (!in.keyPressed(GLFW_KEY_J) && !in.padPressed(Pad::View)) return false;
  session_.joinSteam(i->lobby);
  focus_.on = idOf({{}, Do::Leave, "", ""});
  return true;
}
void OnlineMenu::drawNotice(FrameScene& s, glm::vec2 screen) const {
  const auto& i = session_.invitation();
  if (session_.stage() == net::Session::Stage::Match || (!i && (!inLobby() || open_))) return;
  s.layer();
  Ui ui(s, screen, uiScale(screen));
  if (!i) {
    const std::string line = session_.matchIsOn() ? "The others are still fighting. You are in the next match" : session_.company() ? (session_.people() == 2 ? std::string("Another player waits") : std::to_string(session_.people() - 1) + " other players wait") + " for you in the lobby" : "Your lobby is open. Nobody else is in it";
    const Letters l{17, kDim, kNarrow, .04f, 0, 0};
    const Box b{{ui.room.x - Ui::width(line, l) - 66, 18}, {Ui::width(line, l) + 48, 36}};
    ui.rect(b, with(kInk, .82f), 2);
    ui.frame(b, with(kBone, .15f), 1, 2);
    ui.sign(Sign::Fang, {b.pos.x + 18, b.mid().y}, 7, kBrass);
    ui.text({b.pos.x + 34, b.mid().y}, line, l);
    return;
  }
  const std::string line = i->from + " invites you to a lobby";
  const Letters l{23, kBone, kNarrow, .03f, 0, 0};
  const float w = std::max(Ui::width(line, l), 260.f) + 48;
  const Box b{{ui.room.x - w - 22, 22}, {w, 92}};
  panel(ui, b);
  ui.text(b.pos + glm::vec2(24, 30), line, l);
  hints(ui, {b.pos.x + 244, b.pos.y + 64}, {{"J", "Join"}, {"N", "Not now"}});
}
}
