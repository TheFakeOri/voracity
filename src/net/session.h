#pragma once
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include "channel.h"
#include "rollback.h"
#include "steam.h"
#include "transport.h"
// Playing with others: a lobby for up to six, then matches between them. One hosts: the host sets the rules, starts the matches, and the
// host's world counts should two ever differ. The others join through Steam or, on the local network, by address. Everybody talks to the
// host only, who passes on what the others have to know.
namespace vor::net {
// Equal for two games whose fights run the same: same files, same rules, same arithmetic.
std::string versionOf(const std::string& files, const ArenaDef&, const std::vector<CharacterDef>&, const ShopDef& = {});

class Session {
public:
  static constexpr int kPlaces = 6;                 // in a lobby, and in a match
  static constexpr int kRoundChoices[] = {1, 2, 3, 5, 7, 10};
  enum class Stage { Off, Opening, Joining, Lobby, Match };
  struct Seat {
    int id = 0;                                     // stays the same for as long as it is taken
    bool bot = false;
    std::string name;
    int character = 0, side = 0, level = 1;         // side: 0 or 1, when there are teams. level: of a bot, see BotLevel
    bool ready = false, playing = false;            // playing: in the match that is on
    int ping = 0, wins = 0;                         // milliseconds to the host; matches won in this lobby
    uint8_t dye = 0, title = 0;                     // what their player has earned with the character and shows, see app/progress.h. Changes nothing
  };
  struct Rules {
    bool teams = false;                             // two sides, or everybody alone
    int rounds = 3, places = kPlaces;
    Market market = Market::Rounds;
    bool camps = true;                              // wild creatures live in the arena
    int map = 0;                                    // which arena
    bool picks = false;                             // fighters are banned and picked in turn before each match
    bool operator==(const Rules&) const = default;
  };
  struct Turn { int seat = 0; bool ban = false; int chosen = -1; bool done = false; };      // chosen: a character, -1 = nobody (yet)
  struct Draft {                                    // the bans and picks that are going on
    std::vector<Turn> turns;
    size_t at = 0;
    float left = 0;                                 // seconds of this turn
    bool on() const { return !turns.empty(); }
    const Turn* now() const { return at < turns.size() ? &turns[at] : nullptr; }      // null: all have chosen, the match is about to start
  };
  struct Invitation { uint64_t lobby = 0; std::string from; double until = 0; };

  Session(ArenaDef, std::vector<CharacterDef>, std::string version, ShopDef = {});
  ~Session();
  void alsoAt(ArenaDef a) { arenas_.push_back(std::move(a)); }              // one more arena to choose from, before the first lobby
  int maps() const { return int(arenas_.size()); }

  void hostSteam(steam::Reach);
  void joinSteam(uint64_t lobby);
  void hostLocal(uint16_t port = kPort);
  void joinLocal(const std::string& address);
  void leave(const std::string& why = "");          // tells the others

  void update(double now);                          // once per frame, whatever the stage
  Stage stage() const { return stage_; }
  bool hosting() const { return hosting_; }
  bool local() const { return local_; }
  steam::Reach reach() const { return reach_; }
  const std::string& status() const { return status_; }     // the last thing worth telling, "" = nothing
  const std::string& version() const { return version_; }

  // The lobby. The first seat is the host's.
  const std::vector<Seat>& seats() const { return seats_; }
  const Seat& me() const { const Seat* s = seat(myId_); return s ? *s : self_; }
  const Seat* seat(int id) const { for (const Seat& s : seats_) if (s.id == id) return &s; return nullptr; }
  int people() const { int n = 0; for (const Seat& s : seats_) n += !s.bot; return n; }
  bool company() const { return people() > 1; }
  const Rules& rules() const { return rules_; }
  std::string obstacle() const;                     // why no match can start with these seats, "" if one can
  float startsIn() const { return startsAt_ < 0 ? -1.f : std::max(0.f, float(startsAt_ - now_)); }     // seconds until the match, -1 = not everybody is ready
  bool matchIsOn() const { return running_; }       // in this lobby, with us or without us
  void choose(int character);
  void wear(uint8_t dye, uint8_t title);            // with the character of now
  const Draft& draft() const { return draft_; }
  bool myTurn() const { return draft_.now() && draft_.now()->seat == myId_; }
  bool unclaimed(int character) const;              // neither banned nor taken yet
  void pick(int character);                         // to ban or to play, whichever it is my turn for
  void side(int);
  void ready(bool);
  // For the host only
  void setRules(Rules);
  void beginWithPicks(bool on) { picksFirst_ = on; }      // what lobbies opened from now on start with, whatever the last one had
  void addBot();
  void setBot(int id, int character, int level);
  void setSide(int id, int side);
  void remove(int id);
  void endMatch();                                  // for everybody, back to the lobby

  const std::optional<Invitation>& invitation() const { return invitation_; }
  void dismiss() { invitation_.reset(); }
  bool calledAway() { const bool c = called_; called_ = false; return c; }   // joined because of something the player did in Steam
  std::vector<std::string> told() { return std::exchange(told_, {}); }       // what has just happened to others, for a line on the screen

  struct Result { bool there = false, won = false; std::string winner; };    // winner: a name, "Your team" or "The other team"
  const Result& result() const { return result_; }  // of the last match in this lobby, if it was played to its end

  // While Stage::Match
  Rollback* match() { return match_.get(); }
  const std::vector<std::string>& names() const { return names_; }           // of the fighters
  struct Shown { int character = 0; uint8_t dye = 0, title = 0; };
  std::vector<Shown> shown() const;                 // by fighter, see Seat::dye
  void send();                                      // after the steps of a frame
  float pace() const;                               // how fast to run: whoever is ahead slows down a little
  int number() const { return number_; }            // of the matches so far, to notice a new one
  std::string waitingFor() const;                   // whose commands are missing
  int ping() const;                                 // milliseconds, of the slowest line
private:
  struct Link {                                     // the host has one to each guest, a guest one to the host
    Address peer;
    Channel channel;
    double metAt = 0;
    int id = 0;                                     // of the seat
    int echo = 0;                                   // the last wish that was granted
    int fighter = -1;                               // in the match, -1 = not in it
    std::vector<int> have;                          // commands of each fighter they confirmed
    int theirLead = 0;
    float lead = 0;                                 // steps we are ahead of them, smoothed
  };
  struct Entry { int seat = 0; bool bot = false; int character = 0, team = 0, level = 1; std::string name; };
  void reset(Stage, bool hosting, bool local);
  void events();                                    // of Steam
  void pump();
  void read(Link&, const Bytes&);                   // the link may be gone afterwards
  void readLobby(Reader&);
  void stranger(const Address&, const Bytes&);
  void readCommands(Link&, Reader&);
  void greet(const Address& host);
  void drop(const Address&, const std::string& why);           // a guest is gone, or for a guest the host
  void refuse(Channel&, const Address&, const std::string& why);
  void wish();                                      // a guest tells the host what it wants for its seat
  void tellAll();
  void tellSteam();
  void changed(bool agreeAgain);                    // the host did something to the lobby
  static constexpr uint8_t kPick = 'P';             // the first byte of a guest's choice, among those in session.cpp
  void beginDraft();                                // picking.cpp, down to takeDraft
  void draw();
  void settle(int character);
  void readPick(const Link&, Reader&);
  void putDraft(Writer&) const;
  bool takeDraft(Reader&, Draft&) const;
  void begin();
  void start(uint32_t seed, const std::vector<Entry>&);
  void finish();
  void flush(Link&);
  Link* find(const Address&);
  Link* linkOf(int seat);
  Seat* seatOf(int id) { return const_cast<Seat*>(std::as_const(*this).seat(id)); }
  int smallerSide() const;
  bool everybodyReady() const;

  std::vector<ArenaDef> arenas_;
  std::vector<CharacterDef> defs_;
  ShopDef shop_;
  bool playable(int c) const { return c >= 0 && size_t(c) < defs_.size() && !defs_[size_t(c)].hidden; }
  std::string version_, status_, passing_;                  // passing_: a status that is old news after passes_
  std::vector<std::string> told_;
  Stage stage_ = Stage::Off;
  bool hosting_ = false, local_ = false, called_ = false, running_ = false;
  steam::Reach reach_ = steam::Reach::Everyone;
  Seat self_;                                       // the player while in no lobby
  std::vector<Seat> seats_;
  int myId_ = 0, nextId_ = 1;
  Rules rules_;
  bool picksFirst_ = false;
  Draft draft_;
  double turnAt_ = 0;                               // when this turn began, for the host
  uint8_t edition_ = 0;                             // of the rules: being ready counts for one edition only
  uint8_t wish_ = 0;                                // counts what a guest asked for, so that older news don't undo it
  double now_ = 0, since_ = 0, toldAt_ = 0, startsAt_ = -1, passes_ = 0;    // since_: when the stage began
  std::optional<Invitation> invitation_;

  std::unique_ptr<Transport> wire_;
  std::vector<std::unique_ptr<Link>> links_;

  std::unique_ptr<Rollback> match_;
  std::vector<Entry> entries_;
  std::vector<std::string> names_;
  bool company_ = false;                            // the match began with somebody else
  uint8_t matchId_ = 0;
  int number_ = 0, sentSteps_ = -1;
  Result result_;
  double sentAt_ = 0, askedAt_ = -10;
  int asked_ = 0;
};
}
