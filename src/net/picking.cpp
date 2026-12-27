#include <algorithm>
#include <random>
#include "session.h"
// Bans and picks before a match: one after the other takes a fighter out, then in the opposite order everybody chooses one that is left, and
// nobody the same as another. The host keeps the order and the time, the others see it with the rest of the lobby.
namespace vor::net {
namespace {
constexpr double kForBan = 20, kForPick = 30, kShown = 2.5;        // seconds for one turn; how long the last choice is shown before the match
constexpr double kBots = 1.2;                                // that a bot seems to think
}
bool Session::unclaimed(int character) const {
  if (!playable(character)) return false;
  return std::none_of(draft_.turns.begin(), draft_.turns.end(), [&](const Turn& t) { return t.chosen == character; });
}
void Session::beginDraft() {
  std::vector<int> order;
  const auto of = [&](int side) { std::vector<int> ids; for (const Seat& s : seats_) if (!rules_.teams || s.side == side) ids.push_back(s.id); return ids; };
  if (rules_.teams) {                              // the two sides by turns
    std::vector<int> a = of(0), b = of(1);
    if (number_ % 2) std::swap(a, b);
    for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) { if (i < a.size()) order.push_back(a[i]); if (i < b.size()) order.push_back(b[i]); }
  } else {
    order = of(0);
    std::rotate(order.begin(), order.begin() + number_ % int(order.size()), order.end());        // somebody else begins the next time
  }
  draft_ = {};
  const auto all = size_t(std::count_if(defs_.begin(), defs_.end(), [](const CharacterDef& d) { return !d.hidden; }));
  if (all >= order.size() * 2) for (const int id : order) draft_.turns.push_back({id, true});
  for (size_t i = order.size(); i-- > 0;) draft_.turns.push_back({order[i], false});
  turnAt_ = now_;
  startsAt_ = -1;
  tellAll();
}
// Nobody waits for whoever is away: a ban is left out, and for a pick it is the fighter they stood there with, or anybody who is free.
void Session::draw() {
  if (!draft_.on()) return;
  const Turn* t = draft_.now();
  const double gone = now_ - turnAt_;
  if (!t) { if (gone >= kShown) begin(); return; }
  draft_.left = float(std::max(0., (t->ban ? kForBan : kForPick) - gone));
  const Seat* s = seat(t->seat);
  if (!s) return;
  if (draft_.left > 0 && !(s->bot && gone >= kBots)) return;
  int to = -1;
  if (s->bot || !t->ban) {
    std::vector<int> free;
    for (int c = 0; c < int(defs_.size()); ++c) if (unclaimed(c)) free.push_back(c);
    if (!free.empty()) to = !t->ban && unclaimed(s->character) ? s->character : free[std::random_device{}() % free.size()];
  }
  settle(to);
}
void Session::settle(int character) {
  Turn& t = draft_.turns[draft_.at++];
  t.chosen = character, t.done = true;
  if (Seat* s = seatOf(t.seat); s && !t.ban && character >= 0) s->character = character;
  self_.character = me().character;
  turnAt_ = now_;
  if (const Turn* next = draft_.now()) draft_.left = float(next->ban ? kForBan : kForPick);
  tellAll();
}
void Session::pick(int character) {
  if (!myTurn() || !unclaimed(character)) return;
  if (hosting_) settle(character);
  else links_[0]->channel.reliable(Writer().u8(kPick).u8(uint8_t(draft_.at)).u8(uint8_t(character)).out);
}
void Session::readPick(const Link& l, Reader& r) {
  const size_t at = r.u8();
  const int character = r.u8();
  const Turn* t = draft_.now();
  if (r.done() && hosting_ && t && at == draft_.at && t->seat == l.id && unclaimed(character)) settle(character);
}
void Session::putDraft(Writer& w) const {
  w.u8(uint8_t(draft_.turns.size()));
  if (!draft_.on()) return;
  w.u8(uint8_t(draft_.at)).u8(uint8_t(draft_.left * 5));
  for (const Turn& t : draft_.turns) w.u8(uint8_t(t.seat)).u8(uint8_t(t.ban | t.done << 1)).u8(uint8_t(t.chosen + 1));
}
bool Session::takeDraft(Reader& r, Draft& d) const {
  d.turns.resize(r.u8());
  if (d.turns.size() > size_t(2 * kPlaces)) return false;
  if (!d.on()) return true;
  d.at = r.u8(), d.left = float(r.u8()) / 5;
  if (d.at > d.turns.size()) return false;
  for (Turn& t : d.turns) {
    t.seat = r.u8();
    const uint8_t is = r.u8();
    t.ban = is & 1, t.done = is & 2, t.chosen = int(r.u8()) - 1;
    if (t.chosen >= 0 && !playable(t.chosen)) return false;
  }
  return true;
}
void Session::wear(uint8_t dye, uint8_t title) {
  self_.dye = dye, self_.title = title;
  Seat* s = seatOf(myId_);
  if (!s || (s->dye == dye && s->title == title)) return;
  s->dye = dye, s->title = title;
  if (hosting_) tellAll(); else wish();
}
}
