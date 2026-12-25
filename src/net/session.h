#pragma once
#include <memory>
#include <optional>
#include <string>
#include "channel.h"
#include "rollback.h"
#include "steam.h"
#include "transport.h"
// Playing with somebody else: a lobby for two, then matches between them. One hosts: the host sets the rules, starts the matches,
// and the host's world counts should the two ever differ. The other joins through Steam or, on the local network, by address.
namespace vor::net {
// Equal for two games whose fights run the same: same files, same rules, same arithmetic.
std::string versionOf(const std::string& files, const ArenaDef&, const std::vector<CharacterDef>&, const ShopDef& = {});

class Session {
public:
  static constexpr int kRoundChoices[] = {2, 3, 5, 7, 10};
  enum class Stage { Off, Opening, Joining, Lobby, Match };
  struct Seat { std::string name; int character = 0; bool here = false, ready = false; };
  struct Invitation { uint64_t lobby = 0; std::string from; double until = 0; };

  Session(ArenaDef, std::vector<CharacterDef>, std::string version, ShopDef = {});
  ~Session();

  void hostSteam(steam::Reach);
  void joinSteam(uint64_t lobby);
  void hostLocal(uint16_t port = kPort);
  void joinLocal(const std::string& address);
  void leave(const std::string& why = "");          // tells the other one

  void update(double now);                          // once per frame, whatever the stage
  Stage stage() const { return stage_; }
  bool hosting() const { return hosting_; }
  bool local() const { return local_; }
  steam::Reach reach() const { return reach_; }
  const std::string& status() const { return status_; }     // the last thing worth telling, "" = nothing
  const std::string& version() const { return version_; }

  const Seat& me() const { return me_; }
  const Seat& them() const { return them_; }
  int rounds() const { return rounds_; }
  void choose(int character);
  void ready(bool);
  void setRounds(int);                              // host only
  const std::optional<Invitation>& invitation() const { return invitation_; }
  void dismiss() { invitation_.reset(); }
  bool calledAway() { const bool c = called_; called_ = false; return c; }   // joined because of something the player did in Steam

  struct Result { bool there = false; int mine = 0, theirs = 0; };
  const Result& result() const { return result_; }  // of the last match in this lobby, if it was played to its end

  // While Stage::Match
  Rollback* match() { return match_.get(); }
  void send();                                      // after the steps of a frame
  float pace() const;                               // how fast to run: the one who is ahead slows down a little
  int number() const { return number_; }            // of the matches so far, to notice a new one
  bool waiting() const { return match_ && !match_->canStep(); }
  int ping() const;                                 // milliseconds
private:
  void reset(Stage, bool hosting, bool local);
  void events();                                    // of Steam
  void pump();
  void read(const Bytes&);
  void stranger(const Address&, const Bytes&);
  void readCommands(Reader&);
  void tellSeat();
  void tellLobby();
  void start(uint32_t seed, int hostCharacter, int guestCharacter);
  void finish();
  void emptySeat(const std::string& why);
  void flush();

  ArenaDef arena_;
  std::vector<CharacterDef> defs_;
  ShopDef shop_;
  bool playable(int c) const { return c >= 0 && size_t(c) < defs_.size() && !defs_[size_t(c)].hidden; }
  std::string version_, status_;
  Stage stage_ = Stage::Off;
  bool hosting_ = false, local_ = false, called_ = false;
  steam::Reach reach_ = steam::Reach::Everyone;
  Seat me_, them_;
  int rounds_ = 3;
  double now_ = 0, since_ = 0;                      // since_: when the stage began
  std::optional<Invitation> invitation_;

  std::unique_ptr<Transport> wire_;
  std::unique_ptr<Channel> channel_;                // to the other one, or to whoever may become it
  Address peer_;
  double metAt_ = 0;

  std::unique_ptr<Rollback> match_;
  uint8_t matchId_ = 0;
  int number_ = 0;
  Result result_;
  int theyHave_ = 0;                                // our commands they confirmed
  int theirLead_ = 0;
  float lead_ = 0;                                  // steps we are ahead of them, smoothed
  double sentAt_ = 0, askedAt_ = -10;
  int asked_ = 0;
};
}
