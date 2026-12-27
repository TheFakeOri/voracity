#pragma once
#include <map>
#include <string>
#include <vector>
namespace vor {
class InputLayer;
// The keys of a fight as the player wants them. Everything else in the game knows only the standard ones: translate() makes what is pressed look as if
// it had come from those, and shown() says what is printed on the key that does the same. Menus always use the standard keys, and so does a controller.
// To make another key changeable, one line in the table in bindings.cpp is enough.
class Bindings {
public:
  enum For { Everybody = 1, Usual = 2, Eyes = 4 };         // Eyes: a fighter whose player looks out of its eyes has its numbers for its weapons, so it has some keys of its own; Usual: all others
  struct Action { const char *id, *name; int standard; std::vector<int> also; int who; const char* shown; };      // also: keys that do the same as long as nothing else wants them. shown: the standard key for Ui::key
  static const std::vector<Action>& actions();
  static constexpr int kNone = -1;

  int of(int action) const;                                // the key, or a button of the mouse from InputLayer::kMouse on; kNone = nothing does it any more
  void set(int action, int code);                          // whatever had this key gets the old one of the other
  void reset() { chosen_.clear(); }
  bool standard() const { return chosen_.empty(); }
  InputLayer translate(const InputLayer&, bool eyes) const;
  std::string shown(const std::string& key, bool eyes) const;      // key: a standard one
  static std::string name(int code);
  static bool allowed(int code);                           // some keys belong to the menus and to the window

  std::map<std::string, int> chosen() const;               // by id, only what differs from the standard, to be saved
  void take(const std::map<std::string, int>&);
private:
  static bool meet(int a, int b);                          // both are there for the same fighter
  std::map<int, int> chosen_;                              // by action
};
// While one of these lives, Ui::key and all that uses it show the keys the player has chosen. A name that starts with '=' always means the key itself.
class FightKeys {
public:
  explicit FightKeys(bool eyes) : before_(now) { now = eyes ? 1 : 0; }
  ~FightKeys() { now = before_; }
  FightKeys(const FightKeys&) = delete;
  FightKeys& operator=(const FightKeys&) = delete;
  static std::string shown(const std::string& key);
  static bool changed() { return bindings && !bindings->standard(); }
  static void use(const Bindings* b) { bindings = b; }
private:
  int before_;
  static int now;                                          // -1 = none
  static const Bindings* bindings;
};
}
