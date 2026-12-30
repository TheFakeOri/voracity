#pragma once
#include <map>
#include "net/session.h"
#include "roster.h"
#include "stage.h"
#include "ui.h"
namespace vor {
class InputLayer;
class Mastery;
// The screens for playing with others: finding a game, and the lobby, where everybody stands side by side over a card of their own.
class OnlineMenu {
public:
  OnlineMenu(net::Session&, Content&, const Roster&, Stage&, const Mastery&);
  bool open() const { return open_; }
  void show(int character);                   // the one to start with
  void hide() { open_ = false; }
  enum class Went { Nowhere, Back, Practise };  // Practise: to a fight against the bot while the lobby waits
  Went update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, double now, float dt);
  void draw(FrameScene&, glm::vec2 screen) const;      // over the stage
  void tell(const std::string& what) { word_ = what, wordAge_ = 0; }                       // a line for a while
  const char* sound() const { return sound_; }          // what the last update should sound like: "move", "press" or null
  // An invitation, or a word about the lobby that waits. Over everything else, wherever the player is. True if the invitation was accepted.
  bool updateInvitation(const InputLayer&);
  void drawNotice(FrameScene&, glm::vec2 screen) const;
private:
  using Seat = net::Session::Seat;
  enum class Do { Nothing, Back, Quick, HostPublic, HostFriends, Refresh, StartSteam, Join, Fighter, Previous, Next, Level, Side, Remove, AddBot, Rule, Ready, Settle, Friends, Invite, OtherFriends, SteamWindow, Practise, Leave };
  struct Button { Box box; Do what; std::string text, note; bool enabled = true; uint64_t who = 0; int step = 0; };      // who: a lobby, a friend, a seat, a fighter of the roster or a rule
  struct OpenGame { net::steam::Lobby lobby; bool friends = false; };
  struct Column { const Seat* seat; Box card; };        // seat: null for a place that is free
  enum Rule { Places, Mode, Rounds, Items, Camps, Map, Picks, RuleCount };       // five in the first row, the rest under them

  bool inLobby() const { return session_.stage() == net::Session::Stage::Lobby; }
  bool waiting() const { return session_.stage() == net::Session::Stage::Opening || session_.stage() == net::Session::Stage::Joining; }
  bool friendsOpen() const { return inLobby() && !session_.local() && friendsOpen_; }
  bool fits(const OpenGame&) const;
  void setStage(glm::vec2 screen);                 // who stands behind it
  static int idOf(const Button& b) { return int(b.what) | int((b.who * 2 + uint64_t(b.step > 0)) * 0x9E3779B97F4A7C15ull >> 48) << 8; }
  static Box sheet(const Ui&);                     // of the friends
  static Box rule(const Ui&, int);
  std::string ruleText(int) const;
  std::vector<OpenGame> games() const;            // those that can be joined first
  std::vector<Column> columns(const Ui&) const;
  std::vector<Button> buttons(const Ui&) const;
  void press(const Button&);
  glm::vec4 toneOf(const Seat&) const;
  void drawColumn(Ui&, const Column&) const;
  void drawLobby(Ui&) const;
  void drawPicks(Ui&) const;                       // the bans and picks before a match, instead of the rules
  bool chosen(const Seat&) const;                  // during those: has this one a fighter already
  void drawGames(Ui&) const;
  void drawButton(Ui&, const Button&) const;

  net::Session& session_;
  Content& content_;
  const Roster& roster_;
  Stage& stage_;
  const Mastery& mastery_;
  int marked_ = -1;                           // the fighter that is about to be banned or picked
  size_t turn_ = 0;                           // the last one we heard
  bool open_ = false, wasInLobby_ = false, couldStart_ = false, friendsOpen_ = false;
  Focus focus_;
  float age_ = 0, wordAge_ = 100;
  const char* sound_ = nullptr;
  std::string steamProblem_, word_;
  double now_ = 0, searchedAt_ = -100;
  int counted_ = -1;                          // the last number of the countdown
  size_t company_ = 0, ready_ = 0;            // how many there were, and how many of them were ready
  std::map<uint64_t, double> invited_;        // friend, when
  size_t firstFriend_ = 0;
};
}
