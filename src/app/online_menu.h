#pragma once
#include <map>
#include "net/session.h"
#include "roster.h"
#include "stage.h"
#include "ui.h"
namespace vor {
class InputLayer;
// The screens for playing against somebody else: finding a game, and the lobby for two.
class OnlineMenu {
public:
  OnlineMenu(net::Session&, Content&, const Roster&, Stage&);
  bool open() const { return open_; }
  void show(int character);                   // the one to start with
  void hide() { open_ = false; }
  enum class Went { Nowhere, Back, Practise };  // Practise: to a fight against the bot while the lobby waits
  Went update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, double now, float dt);
  void draw(FrameScene&, glm::vec2 screen) const;      // over the stage
  const char* sound() const { return sound_; }          // what the last update should sound like: "move", "press" or null
  // An invitation, or a word about the lobby that waits. Over everything else, wherever the player is. True if the invitation was accepted.
  bool updateInvitation(const InputLayer&);
  void drawNotice(FrameScene&, glm::vec2 screen) const;
private:
  enum class Do { Nothing, Back, HostPublic, HostFriends, Refresh, StartSteam, Join, Previous, Next, Fewer, More, Ready, Invite, OtherFriends, SteamWindow, Practise, Leave };
  struct Button { Box box; Do what; std::string text, note; bool enabled = true; uint64_t who = 0; };
  struct OpenGame { net::steam::Lobby lobby; bool friends = false; };

  bool inLobby() const { return session_.stage() == net::Session::Stage::Lobby; }
  bool waiting() const { return session_.stage() == net::Session::Stage::Opening || session_.stage() == net::Session::Stage::Joining; }
  bool inviting() const { return inLobby() && !session_.local() && !session_.them().here; }
  static Box card(int side, const Ui&);
  void setStage();                                // who stands behind it
  static int idOf(const Button& b) { return int(b.what) | int(b.who * 2654435761u >> 40 & 0xffff) << 8; }
  std::vector<OpenGame> games() const;            // those that can be joined first
  std::vector<Button> buttons(const Ui&) const;
  void press(const Button&);
  void drawCard(Ui&, int side) const;

  net::Session& session_;
  Content& content_;
  const Roster& roster_;
  Stage& stage_;
  bool open_ = false, wasInLobby_ = false, hadCompany_ = false;
  Focus focus_;
  float age_ = 0;
  const char* sound_ = nullptr;
  std::string steamProblem_;
  double now_ = 0, searchedAt_ = -100;
  std::map<uint64_t, double> invited_;        // friend, when
  size_t firstFriend_ = 0;
};
}
