#pragma once
#include <vector>
#include "transport.h"
// Steam: lobbies to find each other, and messages that Steam relays, so nobody has to open a port or sees the other's IP address.
// The library (steam_api64.dll) is loaded when the game runs and used through its plain C functions. Building needs no Steamworks
// SDK, and without the file, or without Steam running, only online play is missing.
namespace vor::net::steam {
constexpr const char* kAppId = "480";               // Valve's test id until the game has its own; everybody's tests share it, so lobbies carry a tag

bool start(std::string& why);                       // may be tried again; why is a sentence for the player
void stop();
bool running();
void poll();                                        // once per frame
std::string myName();                               // names are cut down to what the game's letters can show
uint64_t myId();

enum class Reach { Everyone, Friends };             // Everyone: in the public list. Friends: they see it in Steam, others need an invitation
struct Lobby { uint64_t id = 0; std::string host, state, version, mode, items; int members = 0, seats = 0, rounds = 0; };    // mode, items: see Session::tellSteam()
void createLobby(Reach, int seats);
void joinLobby(uint64_t);
void leaveLobby();
uint64_t lobby();                                   // the one we are in, 0 = none
uint64_t lobbyOwner();
void setLobbyData(const char* key, const std::string& value);
void setSeats(int);                                 // of our lobby, if we own it
std::string lobbyData(const char* key);
void search();                                      // fills publicLobbies() a moment later
bool searching();
const std::vector<Lobby>& publicLobbies();
const std::vector<Lobby>& friendsLobbies();         // lobbies of this game that friends are in

struct Friend { uint64_t id = 0; std::string name; bool inGame = false; };
const std::vector<Friend>& friendsOnline();
bool invite(uint64_t friendId);                     // to our lobby
bool hasOverlay();
void openInviteWindow();                            // Steam's own, needs the overlay

struct News {
  enum Kind { Created, NotCreated, Entered, NotEntered, JoinAsked, Invited, Left } kind;   // JoinAsked: accepted an invitation in Steam. Left: `user` is gone from our lobby
  uint64_t lobby = 0, user = 0;
  std::string text;                                 // what went wrong, or who invites
};
std::vector<News> news();                           // since the last call
std::unique_ptr<Transport> openTransport();         // talks to members of our lobby only
}
