#include "online_menu.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include "input.h"
#include "net/steam.h"
namespace vor {
namespace steam = net::steam;
using namespace tone;
namespace {
constexpr size_t kGames = 8, kFriends = 8;    // rows that fit
constexpr double kSearchAgain = 8, kInviteAgain = 10;
constexpr float kEdge = 88, kCard = 380;
}

OnlineMenu::OnlineMenu(net::Session& session, Content& content, const Roster& roster, Stage& stage) : session_(session), content_(content), roster_(roster), stage_(stage) {}

void OnlineMenu::show(int character) {
  using Stage = net::Session::Stage;
  if (inLobby()) focus_.on = int(Do::Ready);
  if (open_) return;
  open_ = true;
  age_ = 0;
  if (session_.stage() == Stage::Off) {
    session_.choose(character);
    if (!steam::running()) steam::start(steamProblem_);
    searchedAt_ = -100;
    focus_.on = int(steam::running() ? Do::HostPublic : Do::StartSteam);
  }
  setStage();
}
void OnlineMenu::setStage() {
  stage_.shot(inLobby() ? vor::Stage::Shot::Lobby : vor::Stage::Shot::Menu);
  content_.begin(session_.me().character, true);
  stage_.one.set(session_.me().character);
  if (inLobby() && session_.them().here) content_.begin(session_.them().character, true), stage_.two.set(session_.them().character);
  else if (stage_.two.here()) stage_.two.clear();
}

Box OnlineMenu::card(int side, const Ui& ui) { return {{side ? ui.room.x - kEdge - kCard : kEdge, 168}, {kCard, 536}}; }

std::vector<OnlineMenu::OpenGame> OnlineMenu::games() const {
  std::vector<OpenGame> list;
  for (const steam::Lobby& l : steam::friendsLobbies()) list.push_back({l, true});
  for (const steam::Lobby& l : steam::publicLobbies())
    if (std::none_of(list.begin(), list.end(), [&](const OpenGame& g) { return g.lobby.id == l.id; })) list.push_back({l, false});
  const auto order = [&](const OpenGame& g) { return (g.lobby.version != session_.version() ? 4 : 0) + (g.lobby.members >= g.lobby.seats ? 2 : 0) + (g.friends ? 0 : 1); };
  std::stable_sort(list.begin(), list.end(), [&](const OpenGame& a, const OpenGame& b) { return order(a) < order(b); });
  return list;
}

std::vector<OnlineMenu::Button> OnlineMenu::buttons(const Ui& ui) const {
  std::vector<Button> list;
  const auto add = [&](Box box, Do what, std::string text, bool enabled = true, std::string note = {}, uint64_t who = 0) { list.push_back({box, what, std::move(text), std::move(note), enabled, who}); };
  const float bottom = ui.room.y - 98;
  if (waiting()) { add({{kEdge, 280}, {250, 54}}, Do::Leave, "Cancel"); return list; }
  if (!inLobby()) {
    const bool on = steam::running();
    if (on) {
      add({{kEdge, 230}, {290, 56}}, Do::HostPublic, "Host for everyone");
      add({{kEdge, 298}, {290, 56}}, Do::HostFriends, "Host for friends");
      add({{kEdge, 366}, {290, 56}}, Do::Refresh, steam::searching() ? "Searching" : "Search again", !steam::searching());
      const std::vector<OpenGame> all = games();
      for (size_t i = 0; i < std::min(all.size(), kGames); ++i) {
        const steam::Lobby& l = all[i].lobby;
        const bool same = l.version == session_.version(), full = l.members >= l.seats || l.state == "playing";
        add({{kEdge + 350, 276 + 54 * float(i)}, {460, 48}}, Do::Join, l.host, same && !full, !same ? "Other version" : full ? "Playing" : all[i].friends ? "Friend" : "Join", l.id);
      }
    } else add({{kEdge, 330}, {250, 56}}, Do::StartSteam, "Try again");
    add({{kEdge, bottom}, {200, 50}}, Do::Back, "Back");
    return list;
  }
  const net::Session::Seat &me = session_.me(), &them = session_.them();
  const Box c = card(0, ui);
  add({{c.pos.x + 18, c.pos.y + 68}, {40, 52}}, Do::Previous, "<");
  add({{c.right() - 58, c.pos.y + 68}, {40, 52}}, Do::Next, ">");
  add({{c.pos.x + 18, c.bottom() - 74}, {c.size.x - 36, 56}}, Do::Ready, me.ready ? "Ready" : "Ready up", them.here);
  const float cx = ui.room.x / 2;
  if (session_.hosting()) {
    add({{cx - 150, bottom}, {42, 50}}, Do::Fewer, "<");
    add({{cx + 108, bottom}, {42, 50}}, Do::More, ">");
  }
  if (inviting()) {
    const auto& friends = steam::friendsOnline();
    const Box r = card(1, ui);
    for (size_t i = 0; i < std::min(friends.size(), kFriends); ++i) {
      const steam::Friend& f = friends[(firstFriend_ + i) % friends.size()];
      const auto sent = invited_.find(f.id);
      const bool lately = sent != invited_.end() && now_ - sent->second < kInviteAgain;
      add({{r.pos.x + 18, r.pos.y + 92 + 44 * float(i)}, {r.size.x - 36, 38}}, Do::Invite, f.name, !lately, lately ? "Invited" : f.inGame ? "In the game" : "Invite", f.id);
    }
    if (friends.size() > kFriends) add({{r.pos.x + 18, r.pos.y + 92 + 44 * float(kFriends)}, {r.size.x - 36, 32}}, Do::OtherFriends, "More friends");
    if (steam::hasOverlay()) add({{r.pos.x + 18, r.bottom() - 54}, {r.size.x - 36, 38}}, Do::SteamWindow, "Invite through Steam");
  }
  add({{kEdge, bottom}, {170, 50}}, Do::Leave, "Leave");
  if (!them.here) add({{kEdge + 184, bottom}, {250, 50}}, Do::Practise, "Practise while waiting");
  return list;
}

void OnlineMenu::press(const Button& b) {
  constexpr auto& kRounds = net::Session::kRoundChoices;
  const auto rounds = [&](int step) {
    const int n = int(std::size(kRounds)), at = int(std::find(std::begin(kRounds), std::end(kRounds), session_.rounds()) - std::begin(kRounds));
    session_.setRounds(kRounds[std::clamp(at + step, 0, n - 1)]);
  };
  const auto next = [&](int step) {             // in the order of the menu
    const int n = int(roster_.list.size());
    session_.choose(roster_.list[size_t((roster_.at(session_.me().character) + step + n) % n)].def);
  };
  switch (b.what) {
    case Do::HostPublic: case Do::HostFriends:
      session_.hostSteam(b.what == Do::HostPublic ? steam::Reach::Everyone : steam::Reach::Friends);
      focus_.on = int(Do::Leave);
      break;
    case Do::Refresh: steam::search(); searchedAt_ = now_; break;
    case Do::StartSteam: if (steam::start(steamProblem_)) focus_.on = int(Do::HostPublic); break;
    case Do::Join: session_.joinSteam(b.who); focus_.on = int(Do::Leave); break;
    case Do::Previous: next(-1); break;
    case Do::Next: next(1); break;
    case Do::Fewer: rounds(-1); break;
    case Do::More: rounds(1); break;
    case Do::Ready: session_.ready(!session_.me().ready); sound_ = "lock"; break;
    case Do::Invite: if (steam::invite(b.who)) invited_[b.who] = now_; break;
    case Do::OtherFriends: firstFriend_ += kFriends; if (firstFriend_ >= steam::friendsOnline().size()) firstFriend_ = 0; break;
    case Do::SteamWindow: steam::openInviteWindow(); break;
    case Do::Leave: session_.leave(); focus_.on = int(Do::HostPublic); sound_ = "back"; break;
    default: break;
  }
}

OnlineMenu::Went OnlineMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, double now, float dt) {
  now_ = now;
  age_ += dt;
  sound_ = nullptr;
  const bool company = inLobby() && session_.them().here;
  if (inLobby() != wasInLobby_ || company != hadCompany_) if (inLobby()) focus_.on = int(company ? Do::Ready : Do::Practise);
  wasInLobby_ = inLobby(), hadCompany_ = company;
  if (session_.stage() == net::Session::Stage::Off && steam::running() && !steam::searching() && now - searchedAt_ > kSearchAgain) steam::search(), searchedAt_ = now;
  setStage();
  if (in.back()) {                            // never leaves a lobby by accident
    sound_ = "back";
    if (waiting()) session_.leave();
    else if (!inLobby() || !session_.them().here) return Went::Back;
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

void OnlineMenu::drawCard(Ui& ui, int side) const {
  const Box c = card(side, ui);
  const net::Session::Seat& seat = side ? session_.them() : session_.me();
  const glm::vec4 color = side ? kFoe : kOwn;
  panel(ui, c);
  ui.rule({c.mid().x, c.pos.y}, c.size.x * .9f, seat.here ? color : with(color, .4f), 2);
  if (!seat.here) return;
  const RosterEntry& r = roster_.of(seat.character);
  ui.text({c.mid().x, c.pos.y + 34}, Ui::fit(side ? seat.name : seat.name + " (you)", c.size.x - 40, {18, color, kNarrow, .10f}), {18, color, kNarrow, .10f, 1, 0});
  Letters name{38, kBone, kTitle, .05f, 1, 0, .2f};
  const std::string text = upper(content_.defs[size_t(seat.character)].name);
  name.size *= std::min(1.f, (c.size.x - 136) / Ui::width(text, name));
  ui.text({c.mid().x, c.pos.y + 90}, text, name);
  ui.text({c.mid().x, c.pos.y + 126}, upper(r.title), {15, kDim, kNarrow, .20f, 1, 0});
  float y = c.pos.y + 176;
  const float step = std::min(45.f, (c.bottom() - 92 - 19 - y) / std::max(1.f, float(r.moves.size()) - 1)), half = std::min(19.f, step / 2 - 2);     // closer together where there are many, clear of the button
  for (const RosterMove& m : r.moves) {
    const Box icon{{c.pos.x + 41 - half, y - half}, glm::vec2(2 * half)};
    ui.rect(icon, {.03f, .031f, .038f, 1}, 3);
    ui.picture(m.icon, icon, m.icon >= 64 ? glm::vec4(1) : glm::vec4(m.color, 1), 3);
    ui.frame(icon, m.slot == Ult ? kBrass : with(kBone, .2f), 1, 3);
    ui.text({c.pos.x + 74, y}, m.name, {19, m.slot == Ult ? kBrass : kBone, kNarrow, .03f, 0, 0});
    if (!side) ui.key({c.right() - 20 - Ui::keyWidth(m.key, 21), y}, m.key, 21, .8f);
    y += step;
  }
  if (side) ui.text({c.mid().x, c.bottom() - 46}, seat.ready ? "READY" : "NOT READY YET", {21, seat.ready ? kGood : kFaint, kNarrow, .14f, 1, 0});
}

void OnlineMenu::draw(FrameScene& s, glm::vec2 screen) const {
  Ui ui(s, screen, menuScale(screen));
  ui.alpha = ease(age_ / .3f);
  ui.shade({{0, 0}, {ui.room.x * (inLobby() ? .5f : .74f), ui.room.y}}, {.008f, .009f, .012f, .90f}, {.008f, .009f, .012f, 0}, {1, 0});
  if (inLobby()) ui.shade({{ui.room.x * .5f, 0}, {ui.room.x * .5f, ui.room.y}}, {.008f, .009f, .012f, 0}, {.008f, .009f, .012f, .90f}, {1, 0});
  ui.shade({{0, ui.room.y - 220}, {ui.room.x, 220}}, {0, 0, 0, 0}, {0, 0, 0, .8f}, {0, 1});
  std::string line = session_.status();
  glm::vec4 tone = kBad;
  const float cx = ui.room.x / 2;
  if (waiting()) {
    heading(ui, {kEdge, 130}, "ONLINE DUEL", "One against one");
    ui.text({kEdge, 226}, session_.hosting() ? "Opening a lobby" : "Joining", {24, kBone, kNarrow, .05f});
    for (int i = 0; i < 3; ++i) ui.sign(Sign::Fang, {kEdge + 210 + 22 * float(i), 226}, 8, with(kBrass, .25f + .75f * float(std::max(0., 1 - std::abs(std::fmod(now_ * 1.4, 3.) - i - .5)))));
  } else if (!inLobby()) {
    heading(ui, {kEdge, 130}, "ONLINE DUEL", steam::running() ? "Signed in as " + steam::myName() : "One against one");
    if (steam::running()) {
      const Box list{{kEdge + 330, 214}, {500, 512}};
      panel(ui, list);
      ui.text({list.pos.x + 20, 246}, "OPEN GAMES", {17, kBrass, kNarrow, .24f, 0, 0});
      const size_t n = games().size();
      if (!n) ui.text({list.pos.x + 20, 296}, steam::searching() ? "Looking for games" : "Nobody is hosting right now", {19, kDim, kNarrow, .03f, 0, 0});
      if (n > kGames) ui.text({list.right() - 20, 246}, "and " + std::to_string(n - kGames) + " more", {16, kFaint, kNarrow, .03f, 2, 0});
    } else {
      ui.text({kEdge, 226}, "Playing online needs Steam.", {25, kBone, kNarrow, .03f});
      ui.paragraph({kEdge, 264}, 560, steamProblem_, {17, kDim, kPlain});
    }
  } else {
    heading(ui, {kEdge, 104}, "LOBBY");
    ui.text({ui.room.x - kEdge, 104}, session_.local() ? (session_.hosting() ? "Local network, " + net::localAddress() : "Local network") : session_.hosting() ? (session_.reach() == steam::Reach::Friends ? "For friends" : "Open to everyone") : "Hosted by " + session_.them().name,
            {18, kDim, kNarrow, .06f, 2});
    drawCard(ui, 0);
    drawCard(ui, 1);
    if (!session_.them().here) {
      const Box c = card(1, ui);
      if (inviting()) {
        ui.text({c.pos.x + 20, c.pos.y + 36}, "FRIENDS ONLINE", {17, kBrass, kNarrow, .24f, 0, 0});
        ui.text({c.pos.x + 20, c.pos.y + 64}, session_.reach() == steam::Reach::Friends ? "Invite one of them to play" : "Or wait: anyone can join now", {16, kDim, kNarrow, .03f, 0, 0});
        if (steam::friendsOnline().empty()) ui.text({c.pos.x + 20, c.pos.y + 110}, "Nobody right now", {18, kFaint, kNarrow, .03f, 0, 0});
      } else ui.text(c.mid(), "Waiting for an opponent", {21, kDim, kNarrow, .05f, 1, 0});
    }
    ui.text({cx, ui.room.y - 73}, "First to " + std::to_string(session_.rounds()), {25, kBone, kNarrow, .05f, 1});
    if (line.empty()) {
      tone = kDim;
      const net::Session::Result& r = session_.result();
      if (session_.them().here && session_.me().ready) line = "Waiting for " + session_.them().name + " to be ready";
      else if (r.there) line = (r.mine > r.theirs ? "You won " : "You lost ") + std::to_string(r.mine) + " to " + std::to_string(r.theirs) + ". Ready up for another match.", tone = r.mine > r.theirs ? kBrass : kBone;
      else if (session_.them().here) line = "The match starts when both are ready";
    }
  }
  if (!line.empty()) {
    const Letters l{19, tone, kNarrow, .03f, inLobby() ? 1 : 0};
    if (inLobby()) ui.text({cx, ui.room.y - 128}, Ui::fit(line, ui.room.x - 2 * kEdge, l), l);
    else ui.paragraph({kEdge, ui.room.y - 150}, 700, line, l);
  }
  for (const Button& b : buttons(ui)) {
    const bool on = b.enabled && focus_.on == idOf(b), ready = b.what == Do::Ready && session_.me().ready;
    if (b.text == "<" || b.text == ">") {
      if (on) ui.soft(b.box, with(kBrass, .25f), 10, 4);
      ui.sign(b.text == "<" ? Sign::Left : Sign::Right, b.box.mid(), 11, on ? kGlow : kDim);
      continue;
    }
    button(ui, b.box, b.text, on, b.enabled, focus_.lit, b.note);
    if (ready) ui.rect(b.box, with(kGood, .20f), 2), ui.frame(b.box, kGood, 2, 2), ui.sign(Sign::Check, {b.box.right() - 28, b.box.mid().y}, 10, kGood);
  }
  if (!inLobby() && !waiting()) hints(ui, {ui.room.x - kEdge, ui.room.y - 32}, {{"Esc", "Back"}});
  ui.alpha = 1;
}

bool OnlineMenu::updateInvitation(const InputLayer& in) {
  const auto& i = session_.invitation();
  if (!i || session_.stage() == net::Session::Stage::Match) return false;
  if (in.keyPressed(GLFW_KEY_N)) { session_.dismiss(); return false; }
  if (!in.keyPressed(GLFW_KEY_J) && !in.padPressed(Pad::View)) return false;
  session_.joinSteam(i->lobby);
  focus_.on = int(Do::Leave);
  return true;
}
void OnlineMenu::drawNotice(FrameScene& s, glm::vec2 screen) const {
  const auto& i = session_.invitation();
  if (session_.stage() == net::Session::Stage::Match || (!i && (!inLobby() || open_ || session_.them().here))) return;
  s.layer();
  Ui ui(s, screen, uiScale(screen));
  if (!i) {
    const std::string line = "Your lobby is open and waits for an opponent";
    const Letters l{17, kDim, kNarrow, .04f, 0, 0};
    const Box b{{ui.room.x - Ui::width(line, l) - 66, 18}, {Ui::width(line, l) + 48, 36}};
    ui.rect(b, with(kInk, .82f), 2);
    ui.frame(b, with(kBone, .15f), 1, 2);
    ui.sign(Sign::Fang, {b.pos.x + 18, b.mid().y}, 7, kBrass);
    ui.text({b.pos.x + 34, b.mid().y}, line, l);
    return;
  }
  const std::string line = i->from + " invites you to a duel";
  const Letters l{23, kBone, kNarrow, .03f, 0, 0};
  const float w = std::max(Ui::width(line, l), 260.f) + 48;
  const Box b{{ui.room.x - w - 22, 22}, {w, 92}};
  panel(ui, b);
  ui.text(b.pos + glm::vec2(24, 30), line, l);
  hints(ui, {b.pos.x + 244, b.pos.y + 64}, {{"J", "Join"}, {"N", "Not now"}});
}
}
