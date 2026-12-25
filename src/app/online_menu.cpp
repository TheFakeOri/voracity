#include "online_menu.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include "input.h"
#include "net/steam.h"
namespace vor {
namespace steam = net::steam;
namespace {
constexpr size_t kGames = 7, kFriends = 7;    // rows that fit
constexpr double kSearchAgain = 8, kInviteAgain = 10;
const glm::vec4 kText(.93f, .95f, .98f, 1), kDim(.62f, .67f, .75f, 1), kFaint(.40f, .44f, .51f, 1), kGold(1.f, .8f, .42f, 1), kGood(.60f, .78f, .54f, 1), kBad(.93f, .52f, .42f, 1);
void rect(FrameScene& s, glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius = 0) {
  UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius;
  s.rects.push_back(r);
}
std::string fitting(const std::string& text, float size, float width, const TextMeasure& measure) {
  if (measure(text, size).x <= width) return text;
  std::string t = text;
  while (!t.empty() && measure(t + "...", size).x > width) t.pop_back();
  return t + "...";
}
}

OnlineMenu::OnlineMenu(net::Session& session, const Content& content) : session_(session), content_(content) {}

void OnlineMenu::show(int character) {
  using Stage = net::Session::Stage;
  if (inLobby()) focus_ = Do::Ready;
  if (open_) return;
  open_ = true;
  if (session_.stage() == Stage::Off) {
    session_.choose(character);
    if (!steam::running()) steam::start(steamProblem_);
    searchedAt_ = -100;
    focus_ = steam::running() ? Do::HostPublic : Do::StartSteam;
  }
}

OnlineMenu::Box OnlineMenu::panel(glm::vec2 screen) const {
  const float k = uiScale(screen);
  const glm::vec2 size = glm::min(glm::vec2(inviting() ? 1060 : 780, inLobby() ? 624 : 590) * k, screen);
  return {glm::round((screen - size) / 2.f), size};
}
OnlineMenu::Box OnlineMenu::card(int side, glm::vec2 screen) const {
  const float k = uiScale(screen);
  const Box p = panel(screen);
  return {p.pos + glm::vec2(30 + 370 * float(side), 92) * k, glm::vec2(350, 330) * k};
}

std::vector<OnlineMenu::OpenGame> OnlineMenu::games() const {
  std::vector<OpenGame> list;
  for (const steam::Lobby& l : steam::friendsLobbies()) list.push_back({l, true});
  for (const steam::Lobby& l : steam::publicLobbies())
    if (std::none_of(list.begin(), list.end(), [&](const OpenGame& g) { return g.lobby.id == l.id; })) list.push_back({l, false});
  const auto order = [&](const OpenGame& g) { return (g.lobby.version != session_.version() ? 4 : 0) + (g.lobby.members >= g.lobby.seats ? 2 : 0) + (g.friends ? 0 : 1); };
  std::stable_sort(list.begin(), list.end(), [&](const OpenGame& a, const OpenGame& b) { return order(a) < order(b); });
  return list;
}

std::vector<OnlineMenu::Button> OnlineMenu::buttons(glm::vec2 screen) const {
  std::vector<Button> list;
  const float k = uiScale(screen);
  const Box p = panel(screen);
  const auto add = [&](float x, float y, float w, float h, Do what, std::string text, bool enabled = true, std::string note = {}, uint64_t who = 0) {
    list.push_back({{glm::round(p.pos + glm::vec2(x, y) * k), glm::round(glm::vec2(w, h) * k)}, what, std::move(text), std::move(note), enabled, who});
  };
  const float bottom = p.size.y / k - 72;
  if (waiting()) { add(30, bottom, 220, 46, Do::Leave, "Cancel"); return list; }
  if (!inLobby()) {
    const bool on = steam::running();
    if (on) {
      add(30, 96, 260, 56, Do::HostPublic, "Host for everyone");
      add(30, 166, 260, 56, Do::HostFriends, "Host for friends");
      add(30, 236, 260, 56, Do::Refresh, steam::searching() ? "Searching" : "Search again", !steam::searching());
      const std::vector<OpenGame> all = games();
      for (size_t i = 0; i < std::min(all.size(), kGames); ++i) {
        const steam::Lobby& l = all[i].lobby;
        const bool same = l.version == session_.version(), full = l.members >= l.seats || l.state == "playing";
        add(320, 128 + 52 * float(i), 430, 46, Do::Join, l.host, same && !full, !same ? "Other version" : full ? "Playing" : all[i].friends ? "Friend" : "Join", l.id);
      }
    } else add(30, 236, 260, 56, Do::StartSteam, "Try again");
    add(30, bottom, 260, 46, Do::Back, "Back");
    return list;
  }
  const net::Session::Seat &me = session_.me(), &them = session_.them();
  add(30 + 14, 92 + 52, 40, 48, Do::Previous, "<");
  add(30 + 350 - 54, 92 + 52, 40, 48, Do::Next, ">");
  add(30 + 14, 92 + 330 - 62, 322, 48, Do::Ready, me.ready ? "Ready" : "Ready up", them.here);
  if (session_.hosting()) {
    add(250, 444, 40, 42, Do::Fewer, "<");
    add(490, 444, 40, 42, Do::More, ">");
  }
  if (inviting()) {
    const auto& friends = steam::friendsOnline();
    for (size_t i = 0; i < std::min(friends.size(), kFriends); ++i) {
      const steam::Friend& f = friends[(firstFriend_ + i) % friends.size()];
      const auto sent = invited_.find(f.id);
      const bool lately = sent != invited_.end() && now_ - sent->second < kInviteAgain;
      add(780, 126 + 42 * float(i), 250, 38, Do::Invite, f.name, !lately, lately ? "Invited" : f.inGame ? "In the game" : "Invite", f.id);
    }
    if (friends.size() > kFriends) add(780, 126 + 42 * float(kFriends), 250, 34, Do::OtherFriends, "More friends");
    if (steam::hasOverlay()) add(780, 462, 250, 38, Do::SteamWindow, "Invite through Steam");
  }
  if (!them.here) add(270, bottom, 300, 46, Do::Practise, "Practise while waiting");
  add(30, bottom, 220, 46, Do::Leave, "Leave");
  return list;
}

void OnlineMenu::press(const Button& b) {
  focus_ = b.what, focusWho_ = b.who;
  constexpr auto& kRounds = net::Session::kRoundChoices;
  const auto rounds = [&](int step) {
    const int n = int(std::size(kRounds)), at = int(std::find(std::begin(kRounds), std::end(kRounds), session_.rounds()) - std::begin(kRounds));
    session_.setRounds(kRounds[std::clamp(at + step, 0, n - 1)]);
  };
  switch (b.what) {
    case Do::HostPublic: case Do::HostFriends:
      session_.hostSteam(b.what == Do::HostPublic ? steam::Reach::Everyone : steam::Reach::Friends);
      focus_ = Do::Leave;
      break;
    case Do::Refresh: steam::search(); searchedAt_ = now_; break;
    case Do::StartSteam: if (steam::start(steamProblem_)) focus_ = Do::HostPublic; break;
    case Do::Join: session_.joinSteam(b.who); focus_ = Do::Leave; break;
    case Do::Previous: session_.choose(session_.me().character - 1); break;
    case Do::Next: session_.choose(session_.me().character + 1); break;
    case Do::Fewer: rounds(-1); break;
    case Do::More: rounds(1); break;
    case Do::Ready: session_.ready(!session_.me().ready); break;
    case Do::Invite: if (steam::invite(b.who)) invited_[b.who] = now_; break;
    case Do::OtherFriends: firstFriend_ += kFriends; if (firstFriend_ >= steam::friendsOnline().size()) firstFriend_ = 0; break;
    case Do::SteamWindow: steam::openInviteWindow(); break;
    case Do::Leave: session_.leave(); focus_ = Do::HostPublic; break;
    default: break;
  }
}

bool OnlineMenu::update(const InputLayer& in, glm::vec2 pointer, glm::vec2 screen, double now) {
  now_ = now;
  sound_ = nullptr;
  const bool company = inLobby() && session_.them().here;
  if (inLobby() != wasInLobby_ || company != hadCompany_) if (inLobby()) focus_ = company ? Do::Ready : Do::Practise, focusWho_ = 0;
  wasInLobby_ = inLobby(), hadCompany_ = company;
  if (session_.stage() == net::Session::Stage::Off && steam::running() && !steam::searching() && now - searchedAt_ > kSearchAgain) steam::search(), searchedAt_ = now;
  if (in.keyPressed(GLFW_KEY_ESCAPE)) {       // never leaves a lobby by accident
    sound_ = "press";
    if (waiting()) session_.leave();
    else if (!inLobby() || !session_.them().here) return false;
    return true;
  }
  const std::vector<Button> list = buttons(screen);
  const auto centre = [](const Button& b) { return b.box.pos + b.box.size / 2.f; };
  const Button* on = nullptr;
  for (const Button& b : list) if (b.what == focus_ && b.who == focusWho_ && b.enabled) on = &b;
  if (!on) for (const Button& b : list) if (b.enabled && (b.what == focus_ || !on)) on = &b;
  const Button* const before = on;
  glm::vec2 go(0);
  if (in.keyPressed(GLFW_KEY_UP) || in.keyPressed(GLFW_KEY_W)) go.y -= 1;
  if (in.keyPressed(GLFW_KEY_DOWN) || in.keyPressed(GLFW_KEY_S)) go.y += 1;
  if (in.keyPressed(GLFW_KEY_LEFT) || in.keyPressed(GLFW_KEY_A)) go.x -= 1;
  if (in.keyPressed(GLFW_KEY_RIGHT) || in.keyPressed(GLFW_KEY_D)) go.x += 1;
  if (on && go != glm::vec2(0)) {             // to the nearest one that way
    const Button* best = nullptr;
    float least = 1e9f;
    for (const Button& b : list) {
      const glm::vec2 to = centre(b) - centre(*on);
      const float along = glm::dot(to, go), aside = std::abs(to.x * go.y) + std::abs(to.y * go.x);
      if (&b == on || !b.enabled || along < 4 || along + 2 * aside >= least) continue;
      least = along + 2 * aside, best = &b;
    }
    if (best) on = best;
  }
  bool chosen = in.keyPressed(GLFW_KEY_ENTER) || in.keyPressed(GLFW_KEY_KP_ENTER) || in.keyPressed(GLFW_KEY_SPACE);
  for (const Button& b : list) {
    const bool over = pointer.x >= b.box.pos.x && pointer.y >= b.box.pos.y && pointer.x < b.box.pos.x + b.box.size.x && pointer.y < b.box.pos.y + b.box.size.y;
    if (!over || !b.enabled) continue;
    if (in.mouseMoved()) on = &b;
    if (in.buttonPressed(GLFW_MOUSE_BUTTON_LEFT)) on = &b, chosen = true;
  }
  if (on) focus_ = on->what, focusWho_ = on->who;
  sound_ = on && chosen ? "press" : on != before ? "move" : nullptr;
  if (!on || !chosen) return true;
  if (on->what == Do::Back || on->what == Do::Practise) return false;
  press(*on);
  return true;
}

void OnlineMenu::card(FrameScene& s, int side, glm::vec2 screen, const TextMeasure& measure) const {
  const float k = uiScale(screen);
  const Box c = card(side, screen);
  const net::Session::Seat& seat = side ? session_.them() : session_.me();
  const glm::vec3 color = Hud::sideColor(side == 0);
  rect(s, c.pos, c.size, {.065f, .076f, .106f, 1}, 10 * k);
  rect(s, c.pos + glm::vec2(12 * k, 0), {c.size.x - 24 * k, 3 * k}, glm::vec4(color, seat.here ? .95f : .3f), k);
  const float cx = c.pos.x + c.size.x / 2;
  if (!seat.here) {
    label(s, {cx, c.pos.y + c.size.y / 2 - 24 * k}, 20 * k, kDim, "Waiting for an opponent", 1);
    label(s, {cx, c.pos.y + c.size.y / 2 + 6 * k}, 15 * k, kFaint, session_.reach() == steam::Reach::Friends && !session_.local() ? "Invite a friend to play" : "Anyone can join now", 1);
    return;
  }
  const CharacterDef& def = content_.defs[size_t(seat.character)];
  const CharacterLook& look = content_.looks[size_t(seat.character)];
  label(s, {cx, c.pos.y + 16 * k}, 17 * k, kDim, side ? seat.name : seat.name + " (you)", 1);
  label(s, {cx, c.pos.y + 58 * k}, 32 * k, kText, def.name, 1);
  // What the character can do
  constexpr int kOrder[] = {Attack, Dash, Skill, Skill2, Skill3, Ult};
  int n = 0;
  for (int slot : kOrder) {
    const AbilityDef& a = def.abilities[slot];
    if (!a.exists()) continue;
    const glm::vec2 at = c.pos + glm::vec2(16 + 162 * float(n % 2), 118 + 44 * float(n / 2)) * k;
    UiRect icon; icon.icon = look.icon[slot]; icon.pos = at; icon.size = glm::vec2(34 * k);
    rect(s, at, icon.size, {.035f, .042f, .06f, 1}, 5 * k);
    if (icon.icon >= 64) icon.color = glm::vec4(1);
    else icon.pos += 5 * k, icon.size -= 10 * k, icon.color = glm::vec4(glm::mix(def.color, glm::vec3(1), .5f), 1);
    s.rects.push_back(icon);
    label(s, at + glm::vec2(42, 9) * k, 14 * k, slot == Ult ? kGold : kText, fitting(def.choices(slot) > 1 ? a.name + " +" + std::to_string(def.choices(slot) - 1) : a.name, 14 * k, 116 * k, measure));
    ++n;
  }
  if (side) label(s, {cx, c.pos.y + c.size.y - 48 * k}, 20 * k, seat.ready ? kGood : kFaint, seat.ready ? "Ready" : "Not ready yet", 1);
}

void OnlineMenu::draw(FrameScene& s, glm::vec2 screen, const TextMeasure& measure) const {
  const float k = uiScale(screen);
  rect(s, {0, 0}, screen, {.01f, .012f, .02f, .62f});
  const Box p = panel(screen);
  rect(s, p.pos - 2 * k, p.size + 4 * k, {.3f, .34f, .42f, .7f}, 16 * k);
  rect(s, p.pos, p.size, {.045f, .054f, .078f, .97f}, 14 * k);
  const auto at = [&](float x, float y) { return p.pos + glm::vec2(x, y) * k; };
  const float bottom = p.size.y / k - 72;
  std::string line = session_.status();
  glm::vec4 tone = kBad;
  if (waiting()) {
    label(s, at(30, 26), 32 * k, kText, "Play online");
    label(s, {p.pos.x + p.size.x / 2, p.pos.y + p.size.y / 2 - 30 * k}, 24 * k, kText, session_.hosting() ? "Opening a lobby" : "Joining", 1);
  } else if (!inLobby()) {
    label(s, at(30, 26), 32 * k, kText, "Play online");
    label(s, {p.pos.x + p.size.x - 30 * k, p.pos.y + 38 * k}, 15 * k, kDim, steam::running() ? "Signed in as " + steam::myName() : "1 against 1", 2);
    if (steam::running()) {
      label(s, at(320, 98), 16 * k, kDim, "Open games");
      const size_t n = games().size();
      if (!n) label(s, at(320, 140), 17 * k, kFaint, steam::searching() ? "Looking for games" : "Nobody is hosting right now");
      if (n > kGames) label(s, at(320, 128 + 52 * float(kGames)), 14 * k, kFaint, "and " + std::to_string(n - kGames) + " more");
    } else {
      label(s, at(30, 104), 20 * k, kText, "Playing online needs Steam.");
      label(s, at(30, 138), 16 * k, kDim, fitting(steamProblem_, 16 * k, p.size.x - 60 * k, measure));
    }
  } else {
    label(s, at(30, 26), 32 * k, kText, "Lobby");
    label(s, {card(1, screen).pos.x + card(1, screen).size.x, p.pos.y + 38 * k}, 15 * k, kDim,
          session_.local() ? (session_.hosting() ? "Local network, " + net::localAddress() : "Local network") : session_.hosting() ? (session_.reach() == steam::Reach::Friends ? "For friends" : "Open to everyone") : "Hosted by " + session_.them().name, 2);
    card(s, 0, screen, measure);
    card(s, 1, screen, measure);
    label(s, at(390, 452), 23 * k, kText, "First to " + std::to_string(session_.rounds()) + " rounds", 1);
    if (inviting()) {
      label(s, at(780, 96), 16 * k, kDim, "Friends online");
      if (steam::friendsOnline().empty()) label(s, at(780, 132), 15 * k, kFaint, "Nobody right now");
    }
    if (line.empty()) {
      tone = kDim;
      const net::Session::Result& r = session_.result();
      if (r.there) line = (r.mine > r.theirs ? "You won " : "You lost ") + std::to_string(r.mine) + " : " + std::to_string(r.theirs) + ". Ready up for another match.", tone = r.mine > r.theirs ? kGold : kText;
      else if (session_.them().here) line = session_.me().ready ? "Waiting for " + session_.them().name + " to be ready" : "The match starts when both are ready";
    }
  }
  if (!line.empty()) label(s, {p.pos.x + (inLobby() ? 390 * k : p.size.x / 2), p.pos.y + (bottom - (inLobby() ? 38 : 34)) * k}, 17 * k, tone, fitting(line, 17 * k, p.size.x - 60 * k, measure), 1);

  for (const Button& b : buttons(screen)) {
    const bool on = b.enabled && b.what == focus_ && b.who == focusWho_, ready = b.what == Do::Ready && session_.me().ready;
    const float h = b.box.size.y, size = std::min(20 * k, h * .44f), y = b.box.pos.y + h / 2 - size * .6f;
    if (on) rect(s, b.box.pos - 2 * k, b.box.size + 4 * k, {1.f, .72f, .32f, 1}, 10 * k);
    rect(s, b.box.pos, b.box.size, ready ? glm::vec4(.16f, .25f, .15f, 1) : on ? glm::vec4(.17f, .15f, .13f, 1) : b.enabled ? glm::vec4(.095f, .112f, .155f, 1) : glm::vec4(.06f, .07f, .095f, 1), 8 * k);
    const glm::vec4 color = !b.enabled ? kFaint : ready ? kGood : on ? glm::vec4(1.f, .88f, .62f, 1) : kText;
    if (b.note.empty()) { label(s, {b.box.pos.x + b.box.size.x / 2, y}, size, color, b.text, 1); continue; }
    const float small = size * .8f, right = measure(b.note, small).x;
    label(s, {b.box.pos.x + 14 * k, y}, size, color, fitting(b.text, size, b.box.size.x - right - 40 * k, measure));
    label(s, {b.box.pos.x + b.box.size.x - 14 * k, y + size * .1f}, small, b.enabled ? kDim : kFaint, b.note, 2);
  }
}

bool OnlineMenu::updateInvitation(const InputLayer& in) {
  const auto& i = session_.invitation();
  if (!i || session_.stage() == net::Session::Stage::Match) return false;
  if (in.keyPressed(GLFW_KEY_N)) { session_.dismiss(); return false; }
  if (!in.keyPressed(GLFW_KEY_J)) return false;
  session_.joinSteam(i->lobby);
  focus_ = Do::Leave;
  return true;
}
void OnlineMenu::drawNotice(FrameScene& s, glm::vec2 screen, const TextMeasure& measure) const {
  const auto& i = session_.invitation();
  const float k = uiScale(screen);
  if (session_.stage() == net::Session::Stage::Match) return;
  if (!i && inLobby() && !open_) {
    const std::string line = "Your lobby is open, waiting for an opponent";
    const glm::vec2 size(measure(line, 15 * k).x + 28 * k, 34 * k), pos(std::round(screen.x - size.x - 14 * k), std::round(14 * k));
    rect(s, pos, size, {.035f, .042f, .06f, .78f}, 8 * k);
    label(s, pos + glm::vec2(14, 8) * k, 15 * k, kDim, line);
  }
  if (!i) return;
  const std::string line = i->from + " invites you to a match", keys = "J to join, N to ignore";
  const glm::vec2 size(std::max(measure(line, 19 * k).x, measure(keys, 16 * k).x) + 40 * k, 74 * k), pos(std::round(screen.x - size.x - 20 * k), std::round(20 * k));
  rect(s, pos - 2 * k, size + 4 * k, {1.f, .72f, .32f, .8f}, 12 * k);
  rect(s, pos, size, {.045f, .054f, .078f, .98f}, 10 * k);
  label(s, pos + glm::vec2(20, 13) * k, 19 * k, kText, line);
  label(s, pos + glm::vec2(20, 42) * k, 16 * k, kGold, keys);
}
}
