#include "steam.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <utility>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace vor::net::steam {
namespace {
constexpr const char *kTag = "voracity", *kKeyTag = "game";
constexpr int kChannel = 0, kFriendFlag = 4 /* ordinary friends */, kSendFlags = 1 | 32 /* unreliable, at once, and restart a broken session */;

// ---- the parts of Steam's interface that are used here. Callbacks are packed to 8 bytes on Windows and to 4 elsewhere.
#ifdef _WIN32
#pragma pack(push, 8)
#else
#pragma pack(push, 4)
#endif
struct CallbackMessage { int32_t user, kind; uint8_t* data; int32_t size; };
struct CallCompleted { enum { kKind = 703 }; uint64_t call; int32_t kind; uint32_t size; };
struct JoinRequested { enum { kKind = 333 }; uint64_t lobby, friendId; };
struct LobbyInvite { enum { kKind = 503 }; uint64_t user, lobby, game; };
struct LobbyEntered { enum { kKind = 504 }; uint64_t lobby; uint32_t permissions; bool locked; uint32_t response; };
struct LobbyDataChanged { enum { kKind = 505 }; uint64_t lobby, member; uint8_t success; };
struct LobbyChatChanged { enum { kKind = 506 }; uint64_t lobby, user, by; uint32_t change; };
struct LobbyList { enum { kKind = 510 }; uint32_t count; };
struct LobbyCreated { enum { kKind = 513 }; int32_t result; uint64_t lobby; };
struct FriendGame { uint64_t game; uint32_t ip; uint16_t port, queryPort; uint64_t lobby; };
#pragma pack(pop)
#pragma pack(push, 1)
struct Identity { int32_t type; int32_t size; uint8_t bytes[128]; };                     // type 16: a Steam account
struct SessionRequest { enum { kKind = 1251 }; Identity from; };
#pragma pack(pop)
struct Message { void* data; int32_t size; uint32_t connection; Identity from; };        // the rest isn't needed
static_assert(sizeof(Identity) == 136 && offsetof(Message, from) == 16);

using Interface = void*;
struct Api {
  int32_t (*InitFlat)(char*);
  void (*Shutdown)();
  int32_t (*GetHSteamPipe)();
  void (*ManualDispatch_Init)();
  void (*ManualDispatch_RunFrame)(int32_t);
  bool (*ManualDispatch_GetNextCallback)(int32_t, CallbackMessage*);
  void (*ManualDispatch_FreeLastCallback)(int32_t);
  bool (*ManualDispatch_GetAPICallResult)(int32_t, uint64_t, void*, int32_t, int32_t, bool*);
  Interface (*SteamUser_v023)();
  Interface (*SteamFriends_v018)();
  Interface (*SteamMatchmaking_v009)();
  Interface (*SteamNetworkingMessages_SteamAPI_v002)();
  Interface (*SteamNetworkingUtils_SteamAPI_v004)();
  uint64_t (*ISteamUser_GetSteamID)(Interface);
  const char* (*ISteamFriends_GetPersonaName)(Interface);
  int32_t (*ISteamFriends_GetFriendCount)(Interface, int32_t);
  uint64_t (*ISteamFriends_GetFriendByIndex)(Interface, int32_t, int32_t);
  int32_t (*ISteamFriends_GetFriendPersonaState)(Interface, uint64_t);
  const char* (*ISteamFriends_GetFriendPersonaName)(Interface, uint64_t);
  bool (*ISteamFriends_GetFriendGamePlayed)(Interface, uint64_t, FriendGame*);
  void (*ISteamFriends_ActivateGameOverlayInviteDialog)(Interface, uint64_t);
  uint64_t (*ISteamMatchmaking_CreateLobby)(Interface, int32_t, int32_t);
  uint64_t (*ISteamMatchmaking_JoinLobby)(Interface, uint64_t);
  void (*ISteamMatchmaking_LeaveLobby)(Interface, uint64_t);
  bool (*ISteamMatchmaking_InviteUserToLobby)(Interface, uint64_t, uint64_t);
  int32_t (*ISteamMatchmaking_GetNumLobbyMembers)(Interface, uint64_t);
  uint64_t (*ISteamMatchmaking_GetLobbyMemberByIndex)(Interface, uint64_t, int32_t);
  int32_t (*ISteamMatchmaking_GetLobbyMemberLimit)(Interface, uint64_t);
  uint64_t (*ISteamMatchmaking_GetLobbyOwner)(Interface, uint64_t);
  bool (*ISteamMatchmaking_SetLobbyMemberLimit)(Interface, uint64_t, int32_t);
  const char* (*ISteamMatchmaking_GetLobbyData)(Interface, uint64_t, const char*);
  bool (*ISteamMatchmaking_SetLobbyData)(Interface, uint64_t, const char*, const char*);
  bool (*ISteamMatchmaking_RequestLobbyData)(Interface, uint64_t);
  void (*ISteamMatchmaking_AddRequestLobbyListStringFilter)(Interface, const char*, const char*, int32_t);
  void (*ISteamMatchmaking_AddRequestLobbyListDistanceFilter)(Interface, int32_t);
  void (*ISteamMatchmaking_AddRequestLobbyListResultCountFilter)(Interface, int32_t);
  uint64_t (*ISteamMatchmaking_RequestLobbyList)(Interface);
  uint64_t (*ISteamMatchmaking_GetLobbyByIndex)(Interface, int32_t);
  int32_t (*ISteamNetworkingMessages_SendMessageToUser)(Interface, const Identity*, const void*, uint32_t, int32_t, int32_t);
  int32_t (*ISteamNetworkingMessages_ReceiveMessagesOnChannel)(Interface, int32_t, Message**, int32_t);
  bool (*ISteamNetworkingMessages_AcceptSessionWithUser)(Interface, const Identity*);
  bool (*ISteamNetworkingMessages_CloseSessionWithUser)(Interface, const Identity*);
  void (*ISteamNetworkingUtils_InitRelayNetworkAccess)(Interface);
  void (*SteamNetworkingMessage_t_Release)(Message*);
  bool (*ISteamUtils_IsOverlayEnabled)(Interface);
} api{};
Interface user, friends, rooms, messages, utils;    // utils may be missing

void* library = nullptr;
void* symbol(const char* name) {
#ifdef _WIN32
  return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
  return dlsym(library, name);
#endif
}
bool openLibrary() {
  if (library) return true;
#ifdef _WIN32
  SetEnvironmentVariableA("SteamAppId", kAppId);    // before the library starts, so no steam_appid.txt is needed
  SetEnvironmentVariableA("SteamGameId", kAppId);
  // Its own file only from beside the game, what it needs of Windows from the system folder. Without the latter, Windows' own parts
  // that load later can't be found, and the game dies while its window opens.
  library = LoadLibraryExA("steam_api64.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#else
  setenv("SteamAppId", kAppId, 1);
  setenv("SteamGameId", kAppId, 1);
  library = dlopen("libsteam_api.so", RTLD_NOW);
#endif
  return library != nullptr;
}
template <class F> void bind(F& f, const char* name, bool& all) {
  const std::string full = std::string("SteamAPI_") + name;
  void* p = symbol(full.c_str());
  static_assert(sizeof f == sizeof p);
  std::memcpy(&f, &p, sizeof p);
  all = all && p;
}

struct State {
  bool on = false;
  int32_t pipe = 0;
  uint64_t lobby = 0, creating = 0, joining = 0, listing = 0;
  Reach reach = Reach::Everyone;
  std::vector<Lobby> found, ofFriends;
  std::vector<Friend> online;
  double friendsAt = -10;
  std::vector<uint64_t> unwanted;                   // lobbies on their way that nobody waits for any more
  std::vector<uint64_t> askedBy;                    // accounts that want to talk, until they are seen in our lobby
  std::vector<std::pair<uint64_t, uint64_t>> inviters;   // lobby and account, until we know which game the lobby is for
  std::vector<News> news;
  int transports = 0;
} st;

double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
Identity identity(uint64_t id) { Identity i{}; i.type = 16; i.size = 8; std::memcpy(i.bytes, &id, 8); return i; }
uint64_t account(const Identity& i) { uint64_t id = 0; if (i.type == 16) std::memcpy(&id, i.bytes, 8); return id; }
std::string data(uint64_t lobby, const char* key) { const char* v = api.ISteamMatchmaking_GetLobbyData(rooms, lobby, key); return v ? v : ""; }

// The game's font has the letters of English. Accents are dropped, other scripts can't be shown.
std::string plain(const char* utf8) {
  static const char* const kLatin = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";    // U+00C0..U+00FF
  std::string out;
  for (const auto* p = reinterpret_cast<const unsigned char*>(utf8 ? utf8 : ""); *p; ++p) {
    if (*p >= 32 && *p < 127) out += char(*p);
    else if (*p == 0xc3 && p[1] >= 0x80 && p[1] < 0xc0) out += kLatin[*++p - 0x80];
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  while (!out.empty() && out.front() == ' ') out.erase(out.begin());
  if (out.size() > 24) out.resize(24);
  return out;
}
std::string nameOf(uint64_t id) {
  std::string n = plain(api.ISteamFriends_GetFriendPersonaName(friends, id));
  return n.empty() || n == "[unknown]" ? "Player " + std::to_string(id % 10000) : n;
}
Lobby describe(uint64_t id) {
  Lobby l;
  l.id = id;
  l.host = plain(data(id, "host").c_str());
  if (l.host.empty()) l.host = "Player";
  l.state = data(id, "state");
  l.version = data(id, "version");
  l.mode = data(id, "mode"), l.items = data(id, "items");
  l.rounds = std::atoi(data(id, "rounds").c_str());
  l.members = api.ISteamMatchmaking_GetNumLobbyMembers(rooms, id);
  l.seats = api.ISteamMatchmaking_GetLobbyMemberLimit(rooms, id);
  return l;
}
bool inOurLobby(uint64_t id) {
  if (!st.lobby) return false;
  for (int i = 0, n = api.ISteamMatchmaking_GetNumLobbyMembers(rooms, st.lobby); i < n; ++i)
    if (api.ISteamMatchmaking_GetLobbyMemberByIndex(rooms, st.lobby, i) == id) return true;
  return false;
}
void accept() {
  std::erase_if(st.askedBy, [](uint64_t id) {
    if (!st.transports || !inOurLobby(id)) return false;
    const Identity i = identity(id);
    api.ISteamNetworkingMessages_AcceptSessionWithUser(messages, &i);
    return true;
  });
  if (st.askedBy.size() > 32) st.askedBy.erase(st.askedBy.begin());
}

void onCreated(const LobbyCreated* r) {
  if (!r || r->result != 1) {
    st.news.push_back({News::NotCreated, 0, 0, r ? "Steam refused to open a lobby (code " + std::to_string(r->result) + ")." : "Steam didn't answer."});
    return;
  }
  st.lobby = r->lobby;
  setLobbyData(kKeyTag, kTag);
  setLobbyData("access", st.reach == Reach::Everyone ? "public" : "friends");
  setLobbyData("host", myName());
  st.news.push_back({News::Created, r->lobby, 0, {}});
}
void onEntered(const LobbyEntered* r) {
  if (!r || r->response != 1) {
    st.news.push_back({News::NotEntered, r ? r->lobby : 0, 0, !r ? "Steam didn't answer." : r->response == 4 ? "That lobby is full." : r->response == 2 ? "That lobby is closed." : "Steam didn't let us into that lobby."});
    return;
  }
  if (data(r->lobby, kKeyTag) != kTag) {            // an invitation to some other game that is being tested with the same id
    api.ISteamMatchmaking_LeaveLobby(rooms, r->lobby);
    st.news.push_back({News::NotEntered, r->lobby, 0, "That lobby belongs to another game."});
    return;
  }
  st.lobby = r->lobby;
  st.news.push_back({News::Entered, r->lobby, 0, {}});
}
void onListed(const LobbyList* r) {
  st.found.clear();
  for (uint32_t i = 0; r && i < r->count; ++i)
    if (const uint64_t id = api.ISteamMatchmaking_GetLobbyByIndex(rooms, int32_t(i)); id && id != st.lobby) st.found.push_back(describe(id));
}
template <class R, class F> void answer(const CallCompleted& c, uint64_t& waiting, F handle) {
  if (!waiting || c.call != waiting || c.kind != R::kKind) return;
  waiting = 0;
  R result{};
  bool failed = true;
  const bool got = api.ManualDispatch_GetAPICallResult(st.pipe, c.call, &result, int32_t(sizeof result), R::kKind, &failed);
  handle(got && !failed ? &result : nullptr);
}
template <class R> void refuse(const CallCompleted& c) {
  R result{};
  bool failed = true;
  if (c.kind == R::kKind && api.ManualDispatch_GetAPICallResult(st.pipe, c.call, &result, int32_t(sizeof result), R::kKind, &failed) && !failed && result.lobby) api.ISteamMatchmaking_LeaveLobby(rooms, result.lobby);
}
template <class T> const T* as(const CallbackMessage& m) { return m.kind == T::kKind && size_t(m.size) >= sizeof(T) ? reinterpret_cast<const T*>(m.data) : nullptr; }

void handle(const CallbackMessage& m) {
  if (const auto* c = as<CallCompleted>(m)) {
    if (std::erase(st.unwanted, c->call)) { refuse<LobbyCreated>(*c); refuse<LobbyEntered>(*c); return; }
    answer<LobbyCreated>(*c, st.creating, onCreated);
    answer<LobbyEntered>(*c, st.joining, onEntered);
    answer<LobbyList>(*c, st.listing, onListed);
  } else if (const auto* j = as<JoinRequested>(m)) {
    st.news.push_back({News::JoinAsked, j->lobby, j->friendId, {}});
  } else if (const auto* i = as<LobbyInvite>(m)) {
    st.inviters.push_back({i->lobby, i->user});     // tell the player once we know that it is this game's lobby
    if (st.inviters.size() > 16) st.inviters.erase(st.inviters.begin());
    api.ISteamMatchmaking_RequestLobbyData(rooms, i->lobby);
  } else if (const auto* d = as<LobbyDataChanged>(m)) {
    std::erase_if(st.inviters, [&](const auto& v) {
      if (v.first != d->lobby) return false;
      if (d->success && data(v.first, kKeyTag) == kTag) st.news.push_back({News::Invited, v.first, v.second, nameOf(v.second)});
      return true;
    });
  } else if (const auto* u = as<LobbyChatChanged>(m)) {
    if (u->lobby == st.lobby && !(u->change & 1)) st.news.push_back({News::Left, u->lobby, u->user, {}});     // bit 0: entered; the others are ways to leave
  } else if (const auto* s = as<SessionRequest>(m)) {
    if (const uint64_t id = account(s->from); id && std::find(st.askedBy.begin(), st.askedBy.end(), id) == st.askedBy.end()) st.askedBy.push_back(id);
  }
}

void refreshFriends() {
  if (!st.on || seconds() - st.friendsAt < 1) return;
  st.friendsAt = seconds();
  st.online.clear();
  st.ofFriends.clear();
  const uint64_t app = std::strtoull(kAppId, nullptr, 10);
  for (int i = 0, n = std::min(api.ISteamFriends_GetFriendCount(friends, kFriendFlag), 2000); i < n; ++i) {
    const uint64_t id = api.ISteamFriends_GetFriendByIndex(friends, i, kFriendFlag);
    if (!id || api.ISteamFriends_GetFriendPersonaState(friends, id) == 0) continue;
    FriendGame g{};
    const bool here = api.ISteamFriends_GetFriendGamePlayed(friends, id, &g) && (g.game & 0xffffff) == app;
    st.online.push_back({id, nameOf(id), here});
    if (!here || !g.lobby || g.lobby == st.lobby) continue;
    const std::string tag = data(g.lobby, kKeyTag);
    if (tag.empty()) api.ISteamMatchmaking_RequestLobbyData(rooms, g.lobby);     // known the next time
    if (tag != kTag || std::any_of(st.ofFriends.begin(), st.ofFriends.end(), [&](const Lobby& l) { return l.id == g.lobby; })) continue;
    st.ofFriends.push_back(describe(g.lobby));
  }
  std::stable_sort(st.online.begin(), st.online.end(), [](const Friend& a, const Friend& b) { return a.inGame != b.inGame ? a.inGame : a.name < b.name; });
}

class Relay : public Transport {
public:
  Relay() { ++st.transports; }
  ~Relay() override {
    --st.transports;
    if (st.on) for (const uint64_t p : peers_) end(p);
  }
  void send(const Address& to, const Bytes& b) override {
    if (!st.on || !to.steam) return;
    if (std::find(peers_.begin(), peers_.end(), to.steam) == peers_.end()) peers_.push_back(to.steam);
    const Identity i = identity(to.steam);
    api.ISteamNetworkingMessages_SendMessageToUser(messages, &i, b.data(), uint32_t(b.size()), kSendFlags, kChannel);
  }
  bool receive(Address& from, Bytes& b) override {
    if (!st.on) return false;
    if (waiting_.empty()) {
      Message* list[64];
      const int n = api.ISteamNetworkingMessages_ReceiveMessagesOnChannel(messages, kChannel, list, 64);
      for (int i = 0; i < n; ++i) {
        const auto* p = static_cast<const uint8_t*>(list[i]->data);
        if (const uint64_t id = account(list[i]->from); id && list[i]->size > 0) waiting_.push_back({id, Bytes(p, p + list[i]->size)});
        api.SteamNetworkingMessage_t_Release(list[i]);
      }
    }
    if (waiting_.empty()) return false;
    from = {waiting_.front().first, 0, 0};
    b = std::move(waiting_.front().second);
    waiting_.pop_front();
    return true;
  }
  void close(const Address& a) override {
    if (st.on && std::erase(peers_, a.steam)) end(a.steam);
  }
private:
  static void end(uint64_t id) { const Identity i = identity(id); api.ISteamNetworkingMessages_CloseSessionWithUser(messages, &i); }
  std::vector<uint64_t> peers_;
  std::deque<std::pair<uint64_t, Bytes>> waiting_;
};
}

bool start(std::string& why) {
  if (st.on) return true;
  if (!openLibrary()) { why = "Online play needs the file steam_api64.dll next to the game."; return false; }
  static bool bound = false;
  if (!bound) {
    bound = true;
#define VOR_BIND(name) bind(api.name, #name, bound)
    VOR_BIND(InitFlat); VOR_BIND(Shutdown); VOR_BIND(GetHSteamPipe); VOR_BIND(ManualDispatch_Init); VOR_BIND(ManualDispatch_RunFrame); VOR_BIND(ManualDispatch_GetNextCallback);
    VOR_BIND(ManualDispatch_FreeLastCallback); VOR_BIND(ManualDispatch_GetAPICallResult); VOR_BIND(SteamUser_v023); VOR_BIND(SteamFriends_v018); VOR_BIND(SteamMatchmaking_v009);
    VOR_BIND(SteamNetworkingMessages_SteamAPI_v002); VOR_BIND(SteamNetworkingUtils_SteamAPI_v004); VOR_BIND(ISteamUser_GetSteamID); VOR_BIND(ISteamFriends_GetPersonaName);
    VOR_BIND(ISteamFriends_GetFriendCount); VOR_BIND(ISteamFriends_GetFriendByIndex); VOR_BIND(ISteamFriends_GetFriendPersonaState); VOR_BIND(ISteamFriends_GetFriendPersonaName);
    VOR_BIND(ISteamFriends_GetFriendGamePlayed); VOR_BIND(ISteamFriends_ActivateGameOverlayInviteDialog); VOR_BIND(ISteamMatchmaking_CreateLobby); VOR_BIND(ISteamMatchmaking_JoinLobby);
    VOR_BIND(ISteamMatchmaking_LeaveLobby); VOR_BIND(ISteamMatchmaking_InviteUserToLobby); VOR_BIND(ISteamMatchmaking_GetNumLobbyMembers); VOR_BIND(ISteamMatchmaking_GetLobbyMemberByIndex);
    VOR_BIND(ISteamMatchmaking_GetLobbyMemberLimit); VOR_BIND(ISteamMatchmaking_GetLobbyOwner); VOR_BIND(ISteamMatchmaking_SetLobbyMemberLimit); VOR_BIND(ISteamMatchmaking_GetLobbyData); VOR_BIND(ISteamMatchmaking_SetLobbyData);
    VOR_BIND(ISteamMatchmaking_RequestLobbyData); VOR_BIND(ISteamMatchmaking_AddRequestLobbyListStringFilter); VOR_BIND(ISteamMatchmaking_AddRequestLobbyListDistanceFilter);
    VOR_BIND(ISteamMatchmaking_AddRequestLobbyListResultCountFilter); VOR_BIND(ISteamMatchmaking_RequestLobbyList); VOR_BIND(ISteamMatchmaking_GetLobbyByIndex);
    VOR_BIND(ISteamNetworkingMessages_SendMessageToUser); VOR_BIND(ISteamNetworkingMessages_ReceiveMessagesOnChannel); VOR_BIND(ISteamNetworkingMessages_AcceptSessionWithUser);
    VOR_BIND(ISteamNetworkingMessages_CloseSessionWithUser); VOR_BIND(ISteamNetworkingUtils_InitRelayNetworkAccess); VOR_BIND(SteamNetworkingMessage_t_Release);
#undef VOR_BIND
    bool optional = true;
    bind(api.ISteamUtils_IsOverlayEnabled, "ISteamUtils_IsOverlayEnabled", optional);
  }
  if (!bound) { why = "This steam_api64.dll doesn't fit the game. It needs the one from Steamworks SDK 1.65."; return false; }
  char text[1024]{};
  if (const int32_t r = api.InitFlat(text); r != 0) {
    why = r == 3 ? "Your Steam is out of date. Let it update, then try again." : "Steam isn't running. Start it, sign in, then try again.";
    return false;
  }
  api.ManualDispatch_Init();
  st = {};
  st.pipe = api.GetHSteamPipe();
  user = api.SteamUser_v023(); friends = api.SteamFriends_v018(); rooms = api.SteamMatchmaking_v009(); messages = api.SteamNetworkingMessages_SteamAPI_v002();
  const Interface relays = api.SteamNetworkingUtils_SteamAPI_v004();
  if (!user || !friends || !rooms || !messages || !relays) { api.Shutdown(); why = "Steam didn't start properly. Restart it, then try again."; return false; }
  for (const char* v : {"SteamAPI_SteamUtils_v011", "SteamAPI_SteamUtils_v010"})
    if (void* p = utils ? nullptr : symbol(v)) { Interface (*get)(); std::memcpy(&get, &p, sizeof p); utils = get(); }
  api.ISteamNetworkingUtils_InitRelayNetworkAccess(relays);      // finds the nearest relays now rather than when a match starts
  st.on = true;
  return true;
}
void stop() {
  if (!st.on) return;
  leaveLobby();
  st.on = false;
  api.Shutdown();
}
bool running() { return st.on; }
void poll() {
  if (!st.on) return;
  api.ManualDispatch_RunFrame(st.pipe);
  CallbackMessage m{};
  while (api.ManualDispatch_GetNextCallback(st.pipe, &m)) { handle(m); api.ManualDispatch_FreeLastCallback(st.pipe); }
  accept();
}
std::string myName() {
  if (!st.on) return "Player";
  const std::string n = plain(api.ISteamFriends_GetPersonaName(friends));
  return n.empty() ? "Player " + std::to_string(myId() % 10000) : n;
}
uint64_t myId() { return st.on ? api.ISteamUser_GetSteamID(user) : 0; }

void createLobby(Reach reach, int seats) {
  if (!st.on) return;
  leaveLobby();
  st.reach = reach;
  st.creating = api.ISteamMatchmaking_CreateLobby(rooms, reach == Reach::Everyone ? 2 : 1, seats);
}
void joinLobby(uint64_t id) {
  if (!st.on || !id) return;
  leaveLobby();
  st.joining = api.ISteamMatchmaking_JoinLobby(rooms, id);
}
void leaveLobby() {
  if (st.on && st.lobby) api.ISteamMatchmaking_LeaveLobby(rooms, st.lobby);
  st.lobby = 0;
  st.askedBy.clear();
  for (uint64_t* call : {&st.creating, &st.joining}) if (*call) st.unwanted.push_back(std::exchange(*call, 0));
}
uint64_t lobby() { return st.lobby; }
uint64_t lobbyOwner() { return st.on && st.lobby ? api.ISteamMatchmaking_GetLobbyOwner(rooms, st.lobby) : 0; }
void setLobbyData(const char* key, const std::string& value) { if (st.on && st.lobby) api.ISteamMatchmaking_SetLobbyData(rooms, st.lobby, key, value.c_str()); }
void setSeats(int n) { if (st.on && st.lobby) api.ISteamMatchmaking_SetLobbyMemberLimit(rooms, st.lobby, n); }
std::string lobbyData(const char* key) { return st.on && st.lobby ? data(st.lobby, key) : ""; }
void search() {
  if (!st.on || st.listing) return;
  api.ISteamMatchmaking_AddRequestLobbyListStringFilter(rooms, kKeyTag, kTag, 0);
  api.ISteamMatchmaking_AddRequestLobbyListStringFilter(rooms, "access", "public", 0);
  api.ISteamMatchmaking_AddRequestLobbyListDistanceFilter(rooms, 3);      // the whole world; there won't be many
  api.ISteamMatchmaking_AddRequestLobbyListResultCountFilter(rooms, 50);
  st.listing = api.ISteamMatchmaking_RequestLobbyList(rooms);
}
bool searching() { return st.listing != 0; }
const std::vector<Lobby>& publicLobbies() { return st.found; }
const std::vector<Lobby>& friendsLobbies() { refreshFriends(); return st.ofFriends; }
const std::vector<Friend>& friendsOnline() { refreshFriends(); return st.online; }
bool invite(uint64_t friendId) { return st.on && st.lobby && api.ISteamMatchmaking_InviteUserToLobby(rooms, st.lobby, friendId); }
bool hasOverlay() { return st.on && utils && api.ISteamUtils_IsOverlayEnabled && api.ISteamUtils_IsOverlayEnabled(utils); }
void openInviteWindow() { if (st.on && st.lobby) api.ISteamFriends_ActivateGameOverlayInviteDialog(friends, st.lobby); }
std::vector<News> news() { return std::exchange(st.news, {}); }
std::unique_ptr<Transport> openTransport() { return st.on ? std::make_unique<Relay>() : nullptr; }
}
