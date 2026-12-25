#pragma once
#include <map>
#include "content.h"
#include "hud.h"
#include "net/session.h"
namespace vor {
class InputLayer;
// The screens for playing against somebody else: finding a game, and the lobby for two.
class OnlineMenu {
public:
  OnlineMenu(net::Session&, const Content&);
  bool open() const { return open_; }
  void show(int character);                   // the one to start with
  void hide() { open_ = false; }
  // False once the player wants back to the game, which goes on offline while a lobby waits.
  bool update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, double now);
  void draw(FrameScene&, glm::vec2 screen, const TextMeasure&) const;
  const char* sound() const { return sound_; }          // what the last update should sound like: "move", "press" or null
  // An invitation, or a word about the lobby that waits. Over everything else, wherever the player is. True if the invitation was accepted.
  bool updateInvitation(const InputLayer&);
  void drawNotice(FrameScene&, glm::vec2 screen, const TextMeasure&) const;
private:
  enum class Do { Nothing, Back, HostPublic, HostFriends, Refresh, StartSteam, Join, Previous, Next, Fewer, More, Ready, Invite, OtherFriends, SteamWindow, Practise, Leave };
  struct Box { glm::vec2 pos{0}, size{0}; };
  struct Button { Box box; Do what; std::string text, note; bool enabled = true; uint64_t who = 0; };
  struct OpenGame { net::steam::Lobby lobby; bool friends = false; };

  bool inLobby() const { return session_.stage() == net::Session::Stage::Lobby; }
  bool waiting() const { return session_.stage() == net::Session::Stage::Opening || session_.stage() == net::Session::Stage::Joining; }
  bool inviting() const { return inLobby() && !session_.local() && !session_.them().here; }
  Box panel(glm::vec2 screen) const;
  Box card(int side, glm::vec2 screen) const;
  std::vector<OpenGame> games() const;            // those that can be joined first
  std::vector<Button> buttons(glm::vec2 screen) const;
  void press(const Button&);
  void card(FrameScene&, int side, glm::vec2 screen, const TextMeasure&) const;

  net::Session& session_;
  const Content& content_;
  bool open_ = false, wasInLobby_ = false, hadCompany_ = false;
  Do focus_ = Do::HostPublic;
  uint64_t focusWho_ = 0;
  const char* sound_ = nullptr;
  std::string steamProblem_;
  double now_ = 0, searchedAt_ = -100;
  std::map<uint64_t, double> invited_;        // friend, when
  size_t firstFriend_ = 0;
};
}
