#include "session.h"
#include <algorithm>
#include <cmath>
#include <random>
namespace vor::net {
namespace {
constexpr int kProtocol = 4;                       // raise it when messages change
constexpr double kPatience = 15, kSilence = 10, kInvitation = 30;
constexpr float kResults = 5;                      // seconds the result stays on screen
constexpr int kMostCommands = 112;
enum Say : uint8_t { Hello = 'H', No = 'N', SeatIs = 'S', Go = 'G', Commands = 'C', Ask = 'A', WorldIs = 'W', End = 'E', Bye = 'B' };

uint64_t hash(uint64_t h, const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull; return h; }
std::string cut(std::string s) { std::erase_if(s, [](char c) { return c < 32 || c > 126; }); if (s.size() > 24) s.resize(24); return s.empty() ? "Player" : s; }
}

std::string versionOf(const std::string& files, const ArenaDef& arena, const std::vector<CharacterDef>& defs, const ShopDef& shop) {
  uint64_t h = hash(1469598103934665603ull, files.data(), files.size());
  // Short fights between bots touch most of the rules, and all of the arithmetic.
  std::vector<int> play;
  for (size_t i = 0; i < defs.size(); ++i) if (!defs[i].hidden) play.push_back(int(i));
  for (size_t i = 0; i < play.size() && arena.spawns.size() > 1; ++i) {
    World w(arena, defs, uint32_t(i + 1), shop);
    w.market(Market::Rounds);                    // both go shopping first
    w.addFighter(play[i], 0, Brain::Bot, arena.spawns[0]);
    w.addFighter(play[(i + 1) % play.size()], 1, Brain::Bot, arena.spawns[1]);
    for (int s = 0; s < 600; ++s) w.step({});
    const uint32_t sum = w.checksum();
    h = hash(h, &sum, sizeof sum);
  }
  char text[32];
  std::snprintf(text, sizeof text, "%d.%08x", kProtocol, unsigned(h ^ h >> 32));
  return text;
}

Session::Session(ArenaDef arena, std::vector<CharacterDef> defs, std::string version, ShopDef shop) : arena_(std::move(arena)), defs_(std::move(defs)), shop_(std::move(shop)), version_(std::move(version)) {}
Session::~Session() { leave(); }

void Session::reset(Stage stage, bool hosting, bool local) {
  leave();
  status_.clear();
  result_ = {};
  stage_ = stage;
  hosting_ = hosting;
  local_ = local;
  since_ = now_;
  me_.name = steam::running() ? steam::myName() : hosting ? "Host" : "Guest";
  me_.here = true;
  me_.ready = false;
}
void Session::hostSteam(steam::Reach reach) {
  reset(Stage::Opening, true, false);
  reach_ = reach;
  wire_ = steam::openTransport();
  if (!wire_) { leave("Steam isn't running."); return; }
  steam::createLobby(reach, 2);
}
void Session::joinSteam(uint64_t lobby) {
  reset(Stage::Joining, false, false);
  dismiss();
  if (!steam::running()) { leave("Steam isn't running."); return; }
  steam::joinLobby(lobby);
}
void Session::hostLocal(uint16_t port) {
  reset(Stage::Lobby, true, true);
  std::string error;
  if (wire_ = openUdp(port, error); !wire_) leave(error);
}
void Session::joinLocal(const std::string& address) {
  reset(Stage::Joining, false, true);
  std::string error;
  if (!parseAddress(address, peer_)) { leave("There is no " + address + " in the network."); return; }
  if (wire_ = openUdp(0, error); !wire_) { leave(error); return; }
  channel_ = std::make_unique<Channel>();
  metAt_ = now_;
  channel_->reliable(Writer().u8(Hello).text(version_).text(me_.name).u8(uint8_t(me_.character)).out);
}

void Session::leave(const std::string& why) {
  if (channel_ && wire_) {
    // Nobody will be here to send it again, so say it three times at once.
    std::vector<Bytes> out;
    channel_->reliable(Writer().u8(Bye).out);
    for (int i = 0; i < 3; ++i) channel_->flush(now_ + i * 1e3, out);
    for (const Bytes& b : out) wire_->send(peer_, b);
  }
  if (!local_ && stage_ != Stage::Off) steam::leaveLobby();
  match_.reset();
  channel_.reset();
  wire_.reset();
  them_ = {};
  me_.ready = me_.here = false;
  stage_ = Stage::Off;
  status_ = why;
}
// The host stays when the guest goes.
void Session::emptySeat(const std::string& why) {
  if (!hosting_) { leave(why); return; }
  const bool playing = stage_ == Stage::Match;
  if (wire_) wire_->close(peer_);
  match_.reset();
  channel_.reset();
  if (them_.here || playing) status_ = why;
  them_ = {};
  me_.ready = false;
  if (playing) stage_ = Stage::Lobby, since_ = now_;
  tellLobby();
}

void Session::choose(int character) {
  if (defs_.empty()) return;
  const int n = int(defs_.size());
  const int step = character < me_.character ? n - 1 : 1;
  character = (character % n + n) % n;
  for (int i = 0; i < n && !playable(character); ++i) character = (character + step) % n;
  me_.character = character;
  me_.ready = false;
  tellSeat();
}
void Session::ready(bool on) {
  if (stage_ != Stage::Lobby || me_.ready == on) return;
  me_.ready = on;
  tellSeat();
}
void Session::setRounds(int n) {
  if (!hosting_ || stage_ != Stage::Lobby) return;
  rounds_ = n;
  me_.ready = them_.ready = false;                 // they agreed to something else
  tellSeat();
  tellLobby();
}
void Session::tellSeat() {
  if (channel_ && them_.here) channel_->reliable(Writer().u8(SeatIs).text(me_.name).u8(uint8_t(me_.character)).u8(me_.ready).u8(uint8_t(rounds_)).out);
}
void Session::tellLobby() {
  if (local_ || !hosting_ || !steam::lobby()) return;
  steam::setLobbyData("version", version_);
  steam::setLobbyData("rounds", std::to_string(rounds_));
  steam::setLobbyData("state", stage_ == Stage::Match ? "playing" : "open");
}

void Session::events() {
  for (const steam::News& n : steam::news()) {
    using News = steam::News;
    switch (n.kind) {
      case News::Created:
        if (stage_ != Stage::Opening) break;
        stage_ = Stage::Lobby;
        since_ = now_;
        tellLobby();
        break;
      case News::NotCreated: if (stage_ == Stage::Opening) leave(n.text); break;
      case News::Entered: {
        if (stage_ != Stage::Joining || local_) break;
        const uint64_t owner = steam::lobbyOwner();
        if (const std::string v = steam::lobbyData("version"); !v.empty() && v != version_) { leave("The host has another version of the game. You both need the same one."); break; }
        if (!owner || owner == steam::myId()) { leave("The host has left that lobby."); break; }
        wire_ = steam::openTransport();
        peer_ = {owner, 0, 0};
        channel_ = std::make_unique<Channel>();
        metAt_ = now_;
        channel_->reliable(Writer().u8(Hello).text(version_).text(me_.name).u8(uint8_t(me_.character)).out);
        break;
      }
      case News::NotEntered: if (stage_ == Stage::Joining && !local_) leave(n.text); break;
      case News::JoinAsked: joinSteam(n.lobby); called_ = true; break;
      case News::Invited: if (n.lobby != steam::lobby()) invitation_ = Invitation{n.lobby, n.text, now_ + kInvitation}; break;
      case News::Left:
        if (local_ || !channel_ || peer_.steam != n.user) break;
        emptySeat((them_.name.empty() ? "The host" : them_.name) + " left.");
        break;
    }
  }
}

void Session::update(double now) {
  now_ = now;
  steam::poll();
  events();
  if (invitation_ && now_ > invitation_->until) dismiss();
  if (stage_ == Stage::Off) return;
  pump();
  if (stage_ == Stage::Opening && now_ - since_ > kPatience) { leave("Steam didn't answer."); return; }
  if (stage_ == Stage::Joining && now_ - since_ > kPatience) { leave("The host didn't answer."); return; }
  if (channel_) {
    const double quiet = now_ - std::max(metAt_, channel_->lastHeard());
    if (quiet > kSilence) { emptySeat("Lost the connection to " + (them_.name.empty() ? "the host" : them_.name) + "."); return; }
  }
  if (stage_ == Stage::Lobby && hosting_ && them_.here && them_.ready && me_.ready) {
    const uint32_t seed = std::random_device{}();
    ++matchId_;
    channel_->reliable(Writer().u8(Go).u8(matchId_).u32(seed).u8(uint8_t(rounds_)).u8(uint8_t(me_.character)).u8(uint8_t(them_.character)).out);
    start(seed, me_.character, them_.character);
  }
  if (stage_ == Stage::Match) {
    const World& w = match_->world();
    if (w.matchOver() && w.phaseTime() >= kResults) {
      channel_->reliable(Writer().u8(End).u8(matchId_).out);
      finish();
    }
  }
  flush();
}

void Session::pump() {
  Address from;
  Bytes data;
  while (wire_ && wire_->receive(from, data)) {
    if (channel_ && from == peer_ && channel_->receive(data.data(), data.size(), now_)) {}
    else if (hosting_) stranger(from, data);
    Bytes message;
    while (channel_ && channel_->next(message)) read(message);
  }
}
// Somebody new: the first proper greeting gets the seat.
void Session::stranger(const Address& from, const Bytes& data) {
  auto c = std::make_unique<Channel>();
  Bytes m;
  if (!c->receive(data.data(), data.size(), now_) || !c->next(m)) return;
  Reader r(m);
  if (r.u8() != Hello) return;
  const std::string version = r.text(), name = cut(r.text());
  const int character = r.u8();
  if (channel_ && from == peer_) emptySeat("");      // the guest again, after a crash or a restart
  std::string no;
  if (!r.ok() || version != version_) no = "The host has another version of the game. You both need the same one.";
  else if (them_.here) no = "That lobby is full.";
  if (!no.empty()) {
    if (!them_.here) status_ = name + " tried to join with another version of the game. You both need the same one.";
    std::vector<Bytes> out;
    c->reliable(Writer().u8(No).text(no).out);
    c->flush(now_, out);
    for (const Bytes& b : out) wire_->send(from, b);
    return;
  }
  channel_ = std::move(c);
  peer_ = from;
  metAt_ = now_;
  them_ = {name, playable(character) ? character : 0, true, false};
  result_ = {};
  status_.clear();
  me_.ready = false;
  tellSeat();
  tellLobby();
}

void Session::read(const Bytes& m) {
  Reader r(m);
  switch (r.u8()) {
    case No: if (!hosting_) leave(cut(r.text()).empty() ? "The host said no." : Reader(m.data() + 1, m.size() - 1).text()); break;
    case SeatIs: {
      if (stage_ == Stage::Off) break;
      const std::string name = cut(r.text());
      const int character = r.u8();
      const bool ready = r.u8() != 0;
      const int rounds = r.u8();
      if (!r.ok() || !playable(character)) break;
      them_ = {name, character, true, ready};
      if (hosting_) break;
      if (rounds != rounds_ && rounds > 0) rounds_ = rounds, me_.ready = false;
      if (stage_ == Stage::Joining) { stage_ = Stage::Lobby; since_ = now_; status_.clear(); tellSeat(); }
      break;
    }
    case Go: {
      if (hosting_ || stage_ != Stage::Lobby) break;
      const uint8_t id = r.u8();
      const uint32_t seed = r.u32();
      const int rounds = r.u8(), host = r.u8(), guest = r.u8();
      if (!r.ok() || !playable(host) || !playable(guest) || rounds < 1) { leave("The host sent something this game doesn't understand."); break; }
      matchId_ = id;
      rounds_ = rounds;
      start(seed, host, guest);
      break;
    }
    case Commands: readCommands(r); break;
    case Ask: {
      if (!hosting_ || !match_ || r.u8() != matchId_) break;
      int step = 0;
      const Bytes world = match_->save(step);
      channel_->reliable(Writer().u8(WorldIs).u8(matchId_).u32(uint32_t(step)).raw(world.data(), world.size()).out);
      break;
    }
    case WorldIs: {
      if (hosting_ || !match_ || r.u8() != matchId_) break;
      const int step = int(r.u32() & 0x7fffffff);
      const Bytes world = r.raw(r.left());
      if (match_->load(step, world)) asked_ = 0;
      break;
    }
    case End: if (match_ && r.u8() == matchId_) finish(); break;
    case Bye: emptySeat((them_.name.empty() ? "The host" : them_.name) + " left."); break;
    default: break;
  }
}

void Session::start(uint32_t seed, int hostCharacter, int guestCharacter) {
  World w(arena_, defs_, seed, shop_);
  w.market(Market::Rounds);
  w.addFighter(hostCharacter, 0, Brain::Human, arena_.spawns[0]);
  w.addFighter(guestCharacter, 1, Brain::Human, arena_.spawns[1]);
  w.seat();
  w.playTo(rounds_, World::kRoundLimit);
  w.opening(World::kOpening);
  match_ = std::make_unique<Rollback>(std::move(w), hosting_ ? 0 : 1);
  ++number_;
  result_ = {};
  stage_ = Stage::Match;
  since_ = now_;
  me_.ready = them_.ready = false;
  theyHave_ = theirLead_ = asked_ = 0;
  lead_ = 0;
  sentAt_ = 0;
  askedAt_ = -10;
  status_.clear();
  tellLobby();
}
void Session::finish() {
  if (const World& w = match_->world(); w.matchOver()) result_ = {true, w.score(hosting_ ? 0 : 1), w.score(hosting_ ? 1 : 0)};
  match_.reset();
  stage_ = Stage::Lobby;
  since_ = now_;
  me_.ready = them_.ready = false;
  tellLobby();
}

// Commands: match, steps played, lead over the other, their commands we have, the last check, then our commands from the first they miss.
void Session::send() {
  if (!match_ || !channel_) return;
  Writer w;
  const Rollback::Check check = match_->lastCheck();
  const int first = std::max(theyHave_, match_->sent() - kMostCommands), n = match_->sent() - first;
  w.u8(Commands).u8(matchId_).u32(uint32_t(match_->steps())).u8(uint8_t(std::clamp(int(std::lround(lead_)), -100, 100) + 128)).u32(uint32_t(match_->heard()));
  w.u32(uint32_t(check.step)).u32(check.sum).u32(uint32_t(first)).u8(uint8_t(n));
  for (int i = first; i < first + n; ++i) {
    const Command c = match_->mine(i);
    w.u8(uint8_t(c.moveX)).u8(uint8_t(c.moveY)).u16(uint16_t(c.aimX)).u16(uint16_t(c.aimY)).u8(c.hold).u8(c.more).u8(c.order);
  }
  channel_->quick(w.out);
  sentAt_ = now_;
  flush();
}
void Session::readCommands(Reader& r) {
  if (!match_ || r.u8() != matchId_) return;
  const int steps = int(r.u32()), lead = int(r.u8()) - 128, have = int(r.u32());
  Rollback::Check check;
  check.step = int(r.u32());
  check.sum = r.u32();
  const int first = int(r.u32());
  std::vector<Command> list(r.u8());
  for (Command& c : list) {
    c.moveX = int8_t(r.u8()), c.moveY = int8_t(r.u8());
    c.aimX = int16_t(r.u16()), c.aimY = int16_t(r.u16());
    c.hold = r.u8(), c.more = r.u8(), c.order = r.u8();
  }
  if (!r.done() || have > match_->sent()) return;
  theyHave_ = std::max(theyHave_, have);
  theirLead_ = lead;
  // Each sees the other as late as the message took. Half of the difference between the two views is who is really ahead.
  const float mine = float(match_->steps() - steps);
  lead_ += (mine - lead_) * .1f;
  match_->receive(first, list);
  if (hosting_ || match_->agrees(check) || now_ - askedAt_ < 1) return;
  askedAt_ = now_;
  if (++asked_ > 5) { leave("The two games ran apart and could not be brought back together."); return; }
  channel_->reliable(Writer().u8(Ask).u8(matchId_).out);
}
float Session::pace() const {
  if (!match_) return 1;
  const float ahead = (lead_ - float(theirLead_)) / 2;
  return 1 - std::clamp(ahead * .03f, -.06f, .1f);
}
int Session::ping() const { return channel_ ? int(std::lround(channel_->roundTrip() * 1000)) : 0; }

void Session::flush() {
  if (!channel_ || !wire_) return;
  std::vector<Bytes> out;
  channel_->flush(now_, out);
  for (const Bytes& b : out) wire_->send(peer_, b);
}
}
