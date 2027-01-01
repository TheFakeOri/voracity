#include "session.h"
#include "tape.h"
#include <algorithm>
#include <cmath>
#include <random>
namespace vor::net {
namespace {
constexpr int kProtocol = 62;                       // raise it when messages change, or rules that no fight between two bots shows
constexpr double kPatience = 15, kSilence = 10, kInvitation = 30;
constexpr double kSilenceOfMany = 5;               // in a match of three or more, who all have to wait for the one who is silent
constexpr double kCount = 3, kPings = 1;           // seconds before a match once everybody is ready; between two reports of the pings
constexpr float kResults = 8.5f;                   // seconds the result stays on screen: the last blow is shown again before the winner is
enum Say : uint8_t { Hello = 'H', No = 'N', LobbyIs = 'L', Wish = 'S', Go = 'G', Commands = 'C', Gone = 'X', Ask = 'A', WorldIs = 'W', End = 'E', Bye = 'B' };

uint64_t hash(uint64_t h, const void* p, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull; return h; }
std::string cut(std::string s) { std::erase_if(s, [](char c) { return c < 32 || c > 126; }); if (s.size() > 24) s.resize(24); return s.empty() ? "Player" : s; }
std::string botName(int level) { constexpr const char* kNames[] = {"Easy bot", "Normal bot", "Hard bot", "Brutal bot"}; return kNames[std::clamp(level, 0, 3)]; }
constexpr const char* kOtherVersion = "The host has another version of the game. You all need the same one.";

// Most commands are almost like the one before, so only what has changed is sent.
enum Changed : uint8_t { Move = 1, AimNear = 2, AimFar = 4, Hold = 8, More = 16, Order = 32, Rise = 64, Tune = 128 };
void put(Writer& w, const Command& c, const Command& last) {
  const int x = c.aimX - last.aimX, y = c.aimY - last.aimY;
  const bool near = std::abs(x) < 128 && std::abs(y) < 128;
  const uint8_t what = uint8_t((c.moveX != last.moveX || c.moveY != last.moveY ? Move : 0) | (x || y ? (near ? AimNear : AimFar) : 0) | (c.hold != last.hold ? Hold : 0) | (c.more != last.more ? More : 0) |
                               (c.order != last.order ? Order : 0) | (c.rise != last.rise ? Rise : 0) | (c.tune != last.tune ? Tune : 0));
  w.u8(what);
  if (what & Move) w.u8(uint8_t(c.moveX)).u8(uint8_t(c.moveY));
  if (what & AimNear) w.u8(uint8_t(x)).u8(uint8_t(y));
  if (what & AimFar) w.u16(uint16_t(c.aimX)).u16(uint16_t(c.aimY));
  if (what & Hold) w.u8(c.hold);
  if (what & More) w.u8(c.more);
  if (what & Order) w.u8(c.order);
  if (what & Rise) w.u16(uint16_t(c.rise));
  if (what & Tune) w.u8(c.tune);
}
constexpr size_t kLongestCommand = 13;
Command take(Reader& r, Command c) {               // c: the one before
  const uint8_t what = r.u8();
  if (what & Move) c.moveX = int8_t(r.u8()), c.moveY = int8_t(r.u8());
  if (what & AimNear) c.aimX = int16_t(c.aimX + int8_t(r.u8())), c.aimY = int16_t(c.aimY + int8_t(r.u8()));
  if (what & AimFar) c.aimX = int16_t(r.u16()), c.aimY = int16_t(r.u16());
  if (what & Hold) c.hold = r.u8();
  if (what & More) c.more = r.u8();
  if (what & Order) c.order = r.u8();
  if (what & Rise) c.rise = int16_t(r.u16());
  if (what & Tune) c.tune = r.u8();
  return c;
}
}

std::string versionOf(const std::string& files, const ArenaDef& arena, const std::vector<CharacterDef>& defs, const ShopDef& shop) {
  uint64_t h = hash(1469598103934665603ull, files.data(), files.size());
  // Short fights between bots touch most of the rules, and all of the arithmetic.
  std::vector<int> play;
  for (size_t i = 0; i < defs.size(); ++i) if (!defs[i].hidden) play.push_back(int(i));
  for (size_t i = 0; i < play.size() && arena.spawns.size() > 1; ++i) {
    World w(arena, defs, uint32_t(i + 1), shop);
    w.market(i ? Market::Rounds : Market::Draft); // both go shopping first
    w.camps(i % 2 == 0), w.prizes(true), w.crates(true);
    w.addFighter(play[i], 0, Brain::Bot, arena.spawns[0]);
    w.addFighter(play[(i + 1) % play.size()], 1, Brain::Bot, arena.spawns[1]);
    w.seat();
    for (int s = 0; s < 600; ++s) w.step({});
    const uint32_t sum = w.checksum();
    h = hash(h, &sum, sizeof sum);
  }
  char text[32];
  std::snprintf(text, sizeof text, "%d.%08x", kProtocol, unsigned(h ^ h >> 32));
  return text;
}

Session::Session(ArenaDef arena, std::vector<CharacterDef> defs, std::string version, ShopDef shop) : arenas_{std::move(arena)}, defs_(std::move(defs)), shop_(std::move(shop)), version_(std::move(version)) {
  if (shop_.items.empty()) rules_.market = Market::Closed;
}
Session::~Session() { leave(); }

Session::Link* Session::find(const Address& a) { for (auto& l : links_) if (l->peer == a) return l.get(); return nullptr; }
Session::Link* Session::linkOf(int seat) { for (auto& l : links_) if (l->id == seat) return l.get(); return nullptr; }

void Session::reset(Stage stage, bool hosting, bool local) {
  leave();
  status_.clear();
  told_.clear();
  result_ = {};
  stage_ = stage;
  hosting_ = hosting;
  local_ = local;
  since_ = now_;
  self_.name = steam::running() ? steam::myName() : hosting ? "Host" : "Guest";
  self_.ready = false;
  if (!hosting) return;
  rules_.picks = picksFirst_;                      // not what somebody else had in the lobby before
  Seat mine;
  mine.id = myId_ = 1, nextId_ = 2;
  mine.name = self_.name, mine.character = self_.character;
  seats_ = {mine};
}
void Session::hostSteam(steam::Reach reach) {
  reset(Stage::Opening, true, false);
  reach_ = reach;
  wire_ = steam::openTransport();
  if (!wire_) { leave("Steam isn't running."); return; }
  steam::createLobby(reach, rules_.places);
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
  Address host;
  if (!parseAddress(address, host)) { leave("There is no " + address + " in the network."); return; }
  if (wire_ = openUdp(0, error); !wire_) { leave(error); return; }
  greet(host);
}
void Session::greet(const Address& host) {
  links_.clear();
  wish_ = edition_ = 0;
  links_.push_back(std::make_unique<Link>());
  links_[0]->peer = host;
  links_[0]->metAt = now_;
  links_[0]->channel.reliable(Writer().u8(Hello).text(version_).text(self_.name).u8(uint8_t(self_.character)).out);
}

void Session::leave(const std::string& why) {
  // Nobody will be here to send it again, so say it three times at once.
  if (wire_) for (auto& l : links_) {
    std::vector<Bytes> out;
    l->channel.reliable(Writer().u8(Bye).out);
    for (int i = 0; i < 3; ++i) l->channel.flush(now_ + i * 1e3, out);
    for (const Bytes& b : out) wire_->send(l->peer, b);
  }
  if (!local_ && stage_ != Stage::Off) steam::leaveLobby();
  self_.character = me().character;
  match_.reset();
  links_.clear();
  wire_.reset();
  seats_.clear();
  draft_ = {};
  myId_ = 0;
  running_ = false;
  startsAt_ = -1;
  stage_ = Stage::Off;
  status_ = why;
}
// The host stays when a guest goes, and so does a match of three or more.
void Session::drop(const Address& who, const std::string& why) {
  if (!hosting_) { leave(why); return; }
  Link* l = find(who);
  if (!l) return;
  const int id = l->id, fighter = l->fighter;
  if (wire_) wire_->close(who);
  std::erase_if(links_, [&](const auto& each) { return each.get() == l; });
  std::erase_if(seats_, [&](const Seat& s) { return s.id == id; });
  if (!why.empty()) status_ = passing_ = why, passes_ = now_ + 6;
  if (match_ && fighter >= 0) {
    if (std::none_of(links_.begin(), links_.end(), [](const auto& each) { return each->fighter >= 0; })) {      // nobody is left to play against
      finish();
      if (!why.empty()) status_ = why;
    } else {
      const int step = match_->heard(fighter);
      match_->leave(fighter, step);
      if (!why.empty()) told_.push_back(why + " A bot plays on.");
      for (auto& each : links_) if (each->fighter >= 0) each->channel.reliable(Writer().u8(Gone).u8(matchId_).u8(uint8_t(fighter)).u32(uint32_t(step)).text(why).out);
    }
  }
  const bool drafted = std::any_of(draft_.turns.begin(), draft_.turns.end(), [&](const Turn& t) { return t.seat == id; });
  if (drafted) draft_ = {};                         // one of those it was about is missing: from the start
  changed(drafted);
}

int Session::smallerSide() const {
  int n[2]{};
  for (const Seat& s : seats_) ++n[s.side & 1];
  return n[1] < n[0] ? 1 : 0;
}
std::string Session::obstacle() const {
  if (seats_.size() < 2) return hosting_ ? "Wait for somebody to join, or add a bot" : "Waiting for others to join";
  if (rules_.teams) for (const int side : {0, 1}) if (std::none_of(seats_.begin(), seats_.end(), [&](const Seat& s) { return s.side == side; })) return "Both teams need somebody";
  return "";
}
bool Session::everybodyReady() const { return std::all_of(seats_.begin(), seats_.end(), [](const Seat& s) { return s.bot || (s.ready && !s.playing); }); }

void Session::choose(int character) {
  if (defs_.empty() || draft_.on()) return;
  const int n = int(defs_.size());
  const int step = character < me().character ? n - 1 : 1;
  character = (character % n + n) % n;
  for (int i = 0; i < n && !playable(character); ++i) character = (character + step) % n;
  self_.character = character;
  Seat* s = seatOf(myId_);
  if (!s) return;
  s->character = character, s->ready = false;
  if (hosting_) changed(false); else wish();
}
void Session::side(int to) {
  Seat* s = seatOf(myId_);
  if (!s || stage_ != Stage::Lobby || draft_.on() || !rules_.teams || s->side == (to & 1)) return;
  s->side = to & 1, s->ready = false;
  if (hosting_) changed(false); else wish();
}
void Session::ready(bool on) {
  Seat* s = seatOf(myId_);
  if (!s || stage_ != Stage::Lobby || draft_.on() || s->ready == on) return;
  s->ready = on;
  if (hosting_) changed(false); else wish();
}
void Session::wish() {
  const Seat& s = me();
  if (!links_.empty()) links_[0]->channel.reliable(Writer().u8(Wish).u8(++wish_).u8(uint8_t(s.character)).u8(uint8_t(s.side)).u8(s.ready).u8(edition_).u8(s.dye).u8(s.title).out);
}

void Session::setRules(Rules r) {
  if (!hosting_ || stage_ != Stage::Lobby || draft_.on()) return;
  r.places = std::clamp(r.places, std::max(2, people()), kPlaces);
  if (shop_.items.empty()) r.market = Market::Closed;
  r.map = std::clamp(r.map, 0, maps() - 1);
  if (r == rules_) return;
  const bool sides = r.teams && !rules_.teams, agreeAgain = r.rounds != rules_.rounds || r.teams != rules_.teams || r.market != rules_.market || r.camps != rules_.camps || r.map != rules_.map || r.picks != rules_.picks;
  if (sides) for (size_t i = 0; i < seats_.size(); ++i) seats_[i].side = int(i % 2);
  if (r.places != rules_.places && !local_) steam::setSeats(r.places);
  rules_ = r;
  for (size_t i = seats_.size(); i-- > 0 && int(seats_.size()) > r.places;) if (seats_[i].bot) seats_.erase(seats_.begin() + std::ptrdiff_t(i));
  changed(agreeAgain);
}
void Session::addBot() {
  if (!hosting_ || draft_.on() || int(seats_.size()) >= rules_.places) return;
  Seat s;
  s.id = nextId_++, s.bot = true, s.ready = true;
  s.side = smallerSide();
  for (const Seat& other : seats_) if (other.bot) s.level = other.level;
  s.name = botName(s.level);
  std::vector<int> free, all;                      // rather somebody who isn't there yet
  for (int c = 0; c < int(defs_.size()); ++c) {
    if (!playable(c)) continue;
    all.push_back(c);
    if (std::none_of(seats_.begin(), seats_.end(), [&](const Seat& other) { return other.character == c; })) free.push_back(c);
  }
  const std::vector<int>& from = free.empty() ? all : free;
  if (!from.empty()) s.character = from[std::random_device{}() % from.size()];
  seats_.push_back(s);
  changed(false);
}
void Session::setBot(int id, int character, int level) {
  Seat* s = seatOf(id);
  if (!hosting_ || draft_.on() || !s || !s->bot || !playable(character)) return;
  s->character = character, s->level = std::clamp(level, 0, 3), s->name = botName(s->level);
  changed(false);
}
void Session::setSide(int id, int to) {
  if (id == myId_) { side(to); return; }
  Seat* s = seatOf(id);
  if (!hosting_ || draft_.on() || !s || !rules_.teams) return;
  s->side = to & 1;
  if (!s->bot) s->ready = false;
  changed(false);
}
void Session::remove(int id) {
  const Seat* s = seatOf(id);
  if (!hosting_ || !s || id == myId_) return;
  if (s->bot && draft_.on()) return;
  if (s->bot) { std::erase_if(seats_, [&](const Seat& each) { return each.id == id; }); changed(false); return; }
  if (Link* l = linkOf(id)) {
    refuse(l->channel, l->peer, "The host took you out of the lobby.");
    drop(l->peer, "");
  }
}
void Session::changed(bool agreeAgain) {
  startsAt_ = -1;
  if (agreeAgain) { ++edition_; for (Seat& s : seats_) if (!s.bot) s.ready = false; }      // they agreed to something else
  tellAll();
  tellSteam();
}

// Lobby: whose seat is yours, the last wish that was granted, edition, rules, whether a match is on, when one starts, then the seats.
void Session::tellAll() {
  if (!hosting_) return;
  toldAt_ = now_;
  for (const auto& l : links_) if (Seat* s = seatOf(l->id)) s->ping = int(std::lround(l->channel.roundTrip() * 1000));
  for (const auto& l : links_) {
    Writer w;
    w.u8(LobbyIs).u8(uint8_t(l->id)).u8(uint8_t(l->echo)).u8(edition_).u8(rules_.teams).u8(uint8_t(rules_.rounds)).u8(uint8_t(rules_.places)).u8(uint8_t(rules_.market)).u8(rules_.camps).u8(uint8_t(rules_.map)).u8(rules_.picks).u8(running_);
    w.u8(startsAt_ < 0 ? uint8_t(255) : uint8_t(std::clamp(int(startsIn() * 10), 0, 250))).u8(uint8_t(seats_.size()));
    for (const Seat& s : seats_)
      w.u8(uint8_t(s.id)).u8(uint8_t(s.bot | s.ready << 1 | s.playing << 2)).u8(uint8_t(s.character)).u8(uint8_t(s.side)).u8(uint8_t(s.level)).u16(uint16_t(std::clamp(s.ping, 0, 9999))).u8(uint8_t(s.wins)).u8(s.dye).u8(s.title).text(s.name);
    putDraft(w);
    l->channel.reliable(w.out);
  }
}
void Session::readLobby(Reader& r) {
  const int id = r.u8(), echo = r.u8();
  const uint8_t edition = r.u8();
  Rules rules;
  rules.teams = r.u8() != 0, rules.rounds = r.u8(), rules.places = r.u8();
  const uint8_t market = r.u8();
  rules.camps = r.u8() != 0, rules.map = r.u8(), rules.picks = r.u8() != 0;
  const bool running = r.u8() != 0;
  const int starts = r.u8();
  std::vector<Seat> seats(r.u8());
  if (seats.size() > size_t(kPlaces) || rules.rounds < 1 || rules.places < 2 || rules.places > kPlaces || market > uint8_t(Market::Draft) || rules.map >= maps()) return;
  rules.market = Market(market);
  bool there = false;
  for (Seat& s : seats) {
    s.id = r.u8();
    const uint8_t is = r.u8();
    s.bot = is & 1, s.ready = is & 2, s.playing = is & 4;
    s.character = r.u8(), s.side = r.u8() & 1, s.level = std::min<int>(r.u8(), 3), s.ping = r.u16(), s.wins = r.u8(), s.dye = r.u8(), s.title = r.u8();
    s.name = cut(r.text());
    if (!playable(s.character)) return;
    there |= s.id == id;
  }
  Draft draft;
  if (!takeDraft(r, draft) || !r.done() || !there) return;
  const Seat was = me();
  const bool known = seat(myId_) != nullptr;
  seats_ = std::move(seats), myId_ = id, rules_ = rules, edition_ = edition, running_ = running, draft_ = std::move(draft);
  startsAt_ = starts == 255 ? -1 : now_ + starts * .1;
  if (Seat& s = *seatOf(myId_); known && uint8_t(echo) != wish_) s.side = was.side, s.ready = was.ready, s.dye = was.dye, s.title = was.title, s.character = draft_.on() ? s.character : was.character;      // the host hasn't heard yet what we want
  self_.character = me().character;
  if (stage_ == Stage::Joining) stage_ = Stage::Lobby, since_ = now_, status_.clear();
}
void Session::tellSteam() {
  if (local_ || !hosting_ || !steam::lobby()) return;
  steam::setLobbyData("version", version_);
  steam::setLobbyData("rounds", std::to_string(rules_.rounds));
  steam::setLobbyData("mode", rules_.teams ? "teams" : "alone");
  steam::setLobbyData("items", rules_.market == Market::Draft ? "draft" : "shop");
  steam::setLobbyData("map", std::to_string(rules_.map));
  steam::setLobbyData("camps", rules_.camps ? "on" : "off");
  steam::setLobbyData("players", std::to_string(people()));
  steam::setLobbyData("places", std::to_string(rules_.places));
  steam::setLobbyData("state", running_ ? "playing" : "open");
}

void Session::events() {
  for (const steam::News& n : steam::news()) {
    using News = steam::News;
    switch (n.kind) {
      case News::Created:
        if (stage_ != Stage::Opening) break;
        stage_ = Stage::Lobby;
        since_ = now_;
        tellSteam();
        break;
      case News::NotCreated: if (stage_ == Stage::Opening) leave(n.text); break;
      case News::Entered: {
        if (stage_ != Stage::Joining || local_) break;
        const uint64_t owner = steam::lobbyOwner();
        if (const std::string v = steam::lobbyData("version"); !v.empty() && v != version_) { leave(kOtherVersion); break; }
        if (!owner || owner == steam::myId()) { leave("The host has left that lobby."); break; }
        wire_ = steam::openTransport();
        greet({owner, 0, 0});
        break;
      }
      case News::NotEntered: if (stage_ == Stage::Joining && !local_) leave(n.text); break;
      case News::JoinAsked: joinSteam(n.lobby); called_ = true; break;
      case News::Invited: if (n.lobby != steam::lobby()) invitation_ = Invitation{n.lobby, n.text, now_ + kInvitation}; break;
      case News::Left:
        if (const Link* l = local_ ? nullptr : find({n.user, 0, 0})) {
          const Seat* s = hosting_ ? seat(l->id) : nullptr;
          drop(l->peer, (s ? s->name : seats_.empty() ? "The host" : seats_[0].name) + " left.");
        }
        break;
    }
  }
}

void Session::update(double now) {
  const double was = std::exchange(now_, now);
  steam::poll();
  events();
  if (invitation_ && now_ > invitation_->until) dismiss();
  if (!passing_.empty() && now_ > passes_) { if (status_ == passing_) status_.clear(); passing_.clear(); }
  if (stage_ == Stage::Off) return;
  pump();
  if (stage_ == Stage::Opening && now_ - since_ > kPatience) { leave("Steam didn't answer."); return; }
  if (stage_ == Stage::Joining && now_ - since_ > kPatience) { leave("The host didn't answer."); return; }
  const auto fighting = std::count_if(links_.begin(), links_.end(), [](const auto& l) { return l->fighter >= 0; });
  for (size_t i = 0; i < links_.size();) {
    const Link& l = *links_[i];
    const double quiet = now_ - std::max(l.metAt, l.channel.lastHeard());
    if (quiet <= (hosting_ && l.fighter >= 0 && fighting > 1 ? kSilenceOfMany : kSilence)) { ++i; continue; }
    const Seat* s = hosting_ ? seat(l.id) : seats_.empty() ? nullptr : &seats_[0];
    drop(l.peer, hosting_ ? (s ? s->name : "A guest") + " lost the connection." : "Lost the connection to " + (s ? s->name : "the host") + ".");
    if (stage_ == Stage::Off) return;
  }
  if (stage_ == Stage::Lobby && hosting_ && draft_.on()) draw();
  else if (stage_ == Stage::Lobby && hosting_) {
    if (!everybodyReady() || !obstacle().empty()) { if (startsAt_ >= 0) startsAt_ = -1, tellAll(); }
    else if (startsAt_ < 0) startsAt_ = now_ + (company() ? kCount : 0), tellAll();
    if (startsAt_ >= 0 && now_ >= startsAt_) { if (rules_.picks) beginDraft(); else begin(); }
  }
  if (hosting_ && company() && now_ - toldAt_ > kPings) tellAll();
  if (stage_ == Stage::Match && hosting_)
    if (const World& w = match_->world(); w.matchOver() && w.phaseTime() >= kResults) endMatch();
  if (!hosting_ && draft_.on()) draft_.left = std::max(0.f, draft_.left - float(now - was));      // until the host says it again
  for (auto& l : links_) flush(*l);
}

void Session::pump() {
  Address from;
  Bytes data;
  while (wire_ && wire_->receive(from, data)) {
    if (Link* l = find(from); l && l->channel.receive(data.data(), data.size(), now_)) {}
    else if (hosting_) stranger(from, data);
    Bytes message;
    for (Link* l = find(from); l && l->channel.next(message); l = find(from)) read(*l, message);
  }
}
// Somebody new, who gets a seat if there is one. A bot makes room for a person.
void Session::stranger(const Address& from, const Bytes& data) {
  Channel c;
  Bytes m;
  if (!c.receive(data.data(), data.size(), now_) || !c.next(m)) return;
  Reader r(m);
  if (r.u8() != Hello) return;
  const std::string version = r.text();
  std::string name = cut(r.text());
  const int character = r.u8();
  if (find(from)) drop(from, "");                    // a guest again, after a crash or a restart
  if (!r.ok() || version != version_) {
    if (!company()) status_ = name + " tried to join with another version of the game. You all need the same one.";
    refuse(c, from, kOtherVersion);
    return;
  }
  if (people() >= rules_.places || stage_ == Stage::Opening) { refuse(c, from, "That lobby is full."); return; }
  for (size_t i = seats_.size(); i-- > 0 && int(seats_.size()) >= rules_.places;) if (seats_[i].bot) seats_.erase(seats_.begin() + std::ptrdiff_t(i));
  const auto taken = [&](const std::string& n) { return std::any_of(seats_.begin(), seats_.end(), [&](const Seat& s) { return s.name == n; }); };
  if (taken(name)) { int n = 2; while (taken(name + " " + std::to_string(n))) ++n; name += " " + std::to_string(n); }
  Seat s;
  s.id = nextId_++, s.name = name, s.character = playable(character) ? character : 0, s.side = smallerSide();
  if (nextId_ > 250) nextId_ = 2;
  while (seat(nextId_)) ++nextId_;
  auto at = std::find_if(seats_.begin(), seats_.end(), [](const Seat& each) { return each.bot; });         // before the bots
  seats_.insert(at, s);
  links_.push_back(std::make_unique<Link>());
  Link& l = *links_.back();
  l.peer = from, l.channel = std::move(c), l.metAt = now_, l.id = s.id;
  status_.clear();
  told_.push_back(name + " joined.");
  changed(false);
}
void Session::refuse(Channel& c, const Address& to, const std::string& why) {
  std::vector<Bytes> out;
  c.reliable(Writer().u8(No).text(why).out);
  for (int i = 0; i < 3; ++i) c.flush(now_ + i * 1e3, out);
  if (wire_) for (const Bytes& b : out) wire_->send(to, b);
}

void Session::read(Link& l, const Bytes& m) {
  Reader r(m);
  switch (r.u8()) {
    case No: if (!hosting_) { const std::string why = r.text(); leave(why.empty() ? "The host said no." : why); } break;
    case LobbyIs: if (!hosting_) readLobby(r); break;
    case Wish: {
      Seat* s = hosting_ ? seatOf(l.id) : nullptr;
      const int wish = r.u8(), character = r.u8(), side = r.u8();
      const bool ready = r.u8() != 0;
      const uint8_t edition = r.u8(), dye = r.u8(), title = r.u8();
      if (!s || !r.done()) break;
      l.echo = wish;
      s->dye = dye, s->title = title;
      if (draft_.on() || (s->character == character && s->side == (rules_.teams ? side & 1 : s->side) && s->ready == (ready && edition == edition_ && !s->playing))) { tellAll(); break; }
      if (playable(character)) s->character = character;
      if (rules_.teams) s->side = side & 1;
      s->ready = ready && edition == edition_ && !s->playing;
      changed(false);
      break;
    }
    case Go: {
      if (hosting_ || stage_ != Stage::Lobby) break;
      const uint8_t id = r.u8();
      const uint32_t seed = r.u32();
      Rules rules = rules_;
      rules.rounds = r.u8();
      const uint8_t market = r.u8();
      rules.camps = r.u8() != 0, rules.map = r.u8();
      std::vector<Entry> list(r.u8());
      bool fits = list.size() >= 2 && list.size() <= size_t(kPlaces) && rules.rounds > 0 && market <= uint8_t(Market::Draft) && rules.map < maps();
      bool there = false;
      for (Entry& e : list) {
        e.seat = r.u8(), e.bot = r.u8() != 0, e.character = r.u8(), e.team = r.u8(), e.level = std::min<int>(r.u8(), 3), e.name = cut(r.text());
        fits = fits && playable(e.character) && e.team < kTeams;
        there |= e.seat == myId_ && !e.bot;
      }
      if (!r.done() || !fits || !there) { leave("The host sent something this game doesn't understand."); break; }
      matchId_ = id;
      rules.market = Market(market);
      rules_ = rules;
      start(seed, list);
      break;
    }
    case kPick: readPick(l, r); break;
    case Commands: readCommands(l, r); break;
    case Gone: {
      if (hosting_ || !match_ || r.u8() != matchId_) break;
      const int who = r.u8(), step = int(r.u32() & 0x7fffffff);
      const std::string why = r.text();
      if (!r.done()) break;
      match_->leave(who, step);
      if (!why.empty()) told_.push_back(cut(why) == why ? why + " A bot plays on." : "Somebody left. A bot plays on.");
      break;
    }
    case Ask: {
      if (!hosting_ || !match_ || l.fighter < 0 || r.u8() != matchId_) break;
      int step = 0;
      const Bytes world = match_->save(step);
      l.channel.reliable(Writer().u8(WorldIs).u8(matchId_).u32(uint32_t(step)).raw(world.data(), world.size()).out);
      break;
    }
    case WorldIs: {
      if (hosting_ || !match_ || r.u8() != matchId_) break;
      const int step = int(r.u32() & 0x7fffffff);
      const Bytes world = r.raw(r.left());
      if (match_->load(step, world)) asked_ = 0;
      break;
    }
    case End: if (!hosting_ && match_ && r.u8() == matchId_) finish(); break;
    case Bye: {
      const Seat* s = hosting_ ? seat(l.id) : seats_.empty() ? nullptr : &seats_[0];
      drop(l.peer, (s ? s->name : "The host") + " left.");
      break;
    }
    default: break;
  }
}

// The host starts a match for everybody who sits there now.
void Session::begin() {
  const uint32_t seed = std::random_device{}();
  std::vector<Entry> list;
  for (const Seat& s : seats_) if (!draft_.on() || std::any_of(draft_.turns.begin(), draft_.turns.end(), [&](const Turn& t) { return t.seat == s.id; })) list.push_back({s.id, s.bot, s.character, rules_.teams ? s.side : int(list.size()), s.level, s.name});
  ++matchId_;
  Writer w;
  w.u8(Go).u8(matchId_).u32(seed).u8(uint8_t(rules_.rounds)).u8(uint8_t(rules_.market)).u8(rules_.camps).u8(uint8_t(rules_.map)).u8(uint8_t(list.size()));
  for (const Entry& e : list) w.u8(uint8_t(e.seat)).u8(e.bot).u8(uint8_t(e.character)).u8(uint8_t(e.team)).u8(uint8_t(e.level)).text(e.name);
  for (auto& l : links_) if (std::any_of(list.begin(), list.end(), [&](const Entry& e) { return e.seat == l->id; })) l->channel.reliable(w.out);      // whoever came during the picks waits for the next one
  start(seed, list);
  changed(false);
}
void Session::start(uint32_t seed, const std::vector<Entry>& list) {
  draft_ = {};
  World w(arenas_[size_t(rules_.map)], defs_, seed, shop_);
  w.market(rules_.market);
  w.camps(rules_.camps), w.prizes(rules_.camps), w.crates(rules_.camps);
  std::vector<int> teams;
  for (const Entry& e : list) teams.push_back(e.team);
  const std::vector<glm::vec2> at = w.places(teams);
  int mine = 0;
  names_.clear();
  for (size_t i = 0; i < list.size(); ++i) {
    const Entry& e = list[i];
    w.addFighter(e.character, e.team, e.bot ? Brain::Bot : Brain::Human, at[i]);
    if (e.bot) w.setLevel(int(i), BotLevel(e.level));
    names_.push_back(e.name);
    if (e.seat == myId_) mine = int(i);
    if (Seat* s = seatOf(e.seat)) s->playing = true;
    Link* l = !hosting_ ? links_[0].get() : linkOf(e.seat);
    if (!l || (!hosting_ && i)) continue;
    l->fighter = hosting_ ? int(i) : 0;
    l->have.assign(list.size(), 0);
    l->theirLead = 0, l->lead = 0;
  }
  w.seat();
  w.playTo(rules_.rounds, w.arena().limit), w.rest(Tape::kRest);
  w.opening(World::kOpening);
  match_ = std::make_unique<Rollback>(std::move(w), mine);
  entries_ = list;
  running_ = true;
  ++number_;
  result_ = {};
  stage_ = Stage::Match;
  since_ = now_;
  startsAt_ = -1;
  asked_ = 0;
  sentAt_ = 0, sentSteps_ = -1;
  askedAt_ = -10;
  status_.clear();
}
std::vector<Session::Shown> Session::shown() const {
  std::vector<Shown> out;
  for (const Entry& e : entries_) { const Seat* s = e.bot ? nullptr : seat(e.seat); out.push_back({e.character, s ? s->dye : uint8_t(0), s ? s->title : uint8_t(0)}); }
  return out;
}
void Session::endMatch() {
  if (!hosting_ || !match_) return;
  for (auto& l : links_) if (l->fighter >= 0) l->channel.reliable(Writer().u8(End).u8(matchId_).out);
  finish();
}
void Session::finish() {
  if (const World& w = match_->world(); w.matchOver()) {
    const int mine = entries_[size_t(match_->me())].team;
    int team = 0, members = 0;
    for (int t = 0; t < kTeams; ++t) if (w.score(t) > w.score(team)) team = t;
    for (const Entry& e : entries_) if (e.team == team) {
      ++members;
      result_.winner = e.name;
      if (Seat* s = seatOf(e.seat); s && hosting_) s->wins = std::min(s->wins + 1, 255);
    }
    if (members > 1) result_.winner = team == mine ? "Your team" : "The other team";
    result_.there = true, result_.won = team == mine;
  }
  match_.reset();
  for (auto& l : links_) l->fighter = -1;
  for (Seat& s : seats_) if (s.playing) s.playing = false, s.ready = s.bot;
  running_ = false;
  stage_ = Stage::Lobby;
  since_ = now_;
  if (hosting_) changed(false);
}

// Commands: match, steps played, lead over the other, the last check, how many commands of whom we have, then those of whom that they miss.
void Session::send() {
  if (!match_ || !wire_) return;
  if (match_->steps() == sentSteps_ && now_ - sentAt_ < .03) return;        // nothing new, at a high frame rate
  const Rollback& m = *match_;
  const Rollback::Check check = m.lastCheck();
  const int fighters = int(entries_.size());
  for (auto& each : links_) {
    Link& l = *each;
    if (l.fighter < 0) continue;
    std::vector<int> theirs, ours;                 // whose commands they tell us, and we tell them
    for (int p = 0; p < fighters; ++p) {
      if (!m.plays(p)) continue;
      if (hosting_ ? p == l.fighter : p != m.me()) theirs.push_back(p);
      else if (l.have[size_t(p)] < std::min(m.heard(p), m.left(p))) ours.push_back(p);
    }
    Writer w;
    w.u8(Commands).u8(matchId_).u32(uint32_t(m.steps())).u8(uint8_t(std::clamp(int(std::lround(l.lead)), -100, 100) + 128)).u32(uint32_t(check.step)).u32(check.sum);
    w.u8(uint8_t(theirs.size()));
    for (const int p : theirs) w.u8(uint8_t(p)).u32(uint32_t(std::min(m.heard(p), m.left(p))));
    w.u8(uint8_t(ours.size()));
    for (size_t i = 0; i < ours.size(); ++i) {
      const int p = ours[i], until = std::min(m.heard(p), m.left(p)), first = std::max(l.have[size_t(p)], until - Rollback::kKeep / 2);
      const size_t room = (Channel::kQuick - w.out.size()) / (ours.size() - i), end = w.out.size() + room;
      w.u8(uint8_t(p)).u32(uint32_t(first)).u8(0);
      const size_t count = w.out.size() - 1;
      Command last;
      for (int n = first; n < until && w.out.size() + kLongestCommand <= end; ++n) put(w, m.known(p, n), last), last = m.known(p, n), ++w.out[count];
    }
    l.channel.quick(w.out);
    flush(l);
  }
  sentAt_ = now_, sentSteps_ = m.steps();
}
void Session::readCommands(Link& l, Reader& r) {
  if (!match_ || l.fighter < 0 || r.u8() != matchId_) return;
  const int steps = int(r.u32()), lead = int(r.u8()) - 128, fighters = int(entries_.size());
  Rollback::Check check;
  check.step = int(r.u32());
  check.sum = r.u32();
  struct Stream { int player = 0, first = 0; std::vector<Command> list; };
  std::vector<std::pair<int, int>> have(r.u8());
  if (have.size() > size_t(kPlaces)) return;
  for (auto& [player, n] : have) player = r.u8(), n = int(r.u32());
  std::vector<Stream> streams(r.u8());
  if (streams.size() > size_t(kPlaces)) return;
  for (Stream& s : streams) {
    s.player = r.u8(), s.first = int(r.u32());
    s.list.resize(r.u8());
    Command last;
    for (Command& c : s.list) last = c = take(r, last);
  }
  if (!r.done()) return;
  for (const auto& [player, n] : have) if (player >= fighters || !match_->plays(player) || n < 0 || n > match_->heard(player)) return;
  for (const Stream& s : streams) if (hosting_ ? s.player != l.fighter : s.player >= fighters || s.player == match_->me()) return;
  for (const auto& [player, n] : have) l.have[size_t(player)] = std::max(l.have[size_t(player)], n);
  l.theirLead = lead;
  // Each sees the other as late as the message took. Half of the difference between the two views is who is really ahead.
  l.lead += (float(match_->steps() - steps) - l.lead) * .1f;
  for (const Stream& s : streams) match_->receive(s.player, s.first, s.list);
  if (hosting_ || match_->agrees(check) || now_ - askedAt_ < 1) return;
  askedAt_ = now_;
  if (++asked_ > 5) { leave("The two games ran apart and could not be brought back together."); return; }
  l.channel.reliable(Writer().u8(Ask).u8(matchId_).out);
}
float Session::pace() const {
  float ahead = 0;                                 // of whoever is the farthest behind
  bool any = false;
  for (const auto& l : links_) if (match_ && l->fighter >= 0) {
    const float a = (l->lead - float(l->theirLead)) / 2;
    ahead = any ? std::max(ahead, a) : a, any = true;
  }
  return 1 - std::clamp(ahead * .03f, -.06f, .1f);
}
std::string Session::waitingFor() const {
  const int who = match_ ? match_->slowest() : -1;
  return who >= 0 && size_t(who) < names_.size() ? names_[size_t(who)] : "the others";
}
int Session::ping() const {
  float longest = 0;
  for (const auto& l : links_) if (l->fighter >= 0) longest = std::max(longest, l->channel.roundTrip());
  return int(std::lround(longest * 1000));
}

void Session::flush(Link& l) {
  if (!wire_) return;
  std::vector<Bytes> out;
  l.channel.flush(now_, out);
  for (const Bytes& b : out) wire_->send(l.peer, b);
}
}
