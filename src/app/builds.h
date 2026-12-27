#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// The items somebody means to buy, in this order: numbers of the shop, each of them once.
using Build = std::vector<int>;
inline constexpr size_t kMostPlanned = 12;

// As a line of text to send to others: "Voracity build for Grudge: Whetstone > Quick Strap > Butcher's Hone".
std::string shareText(const std::string& fighter, const ShopDef&, const Build&);
struct SharedBuild { bool found = false; std::string fighter; Build items; int unknown = 0; };      // unknown: how many items this shop doesn't have
SharedBuild readShared(const std::string& text, const ShopDef&);                                 // finds such a line in whatever was copied with it

// Whether it is done with in a build: owned, a part of something that is owned, or hatched.
bool had(const World&, const Fighter&, int item);
int nextOf(const World&, const Fighter&, const Build&);      // the place in the build of what comes next, -1 = nothing is left
int costOf(const ShopDef&, const Build&);                    // of all of it bought in this order, with what the parts take off

// What suits a fighter, from assets/builds.json.
struct Advice {
  struct Pick { int item = -1; std::string when; };
  std::string tip;
  Build start, core, late;                                   // to buy one after the other
  std::vector<Pick> other;                                   // for some matches only, and for which
  bool own = false;                                          // it was written for this fighter
  Build all() const;                                         // one build out of the first three
};
bool loadAdvice(const std::string& path, const ShopDef&, std::map<std::string, Advice>&, std::string& error);       // by the id of the fighter
Advice adviceFor(const std::map<std::string, Advice>&, const World&, const Fighter&);                                 // something general for whoever is missing there

// The player's own builds, one for each fighter, in a file that is written with every change.
class Builds {
public:
  std::map<std::string, Advice> advice;
  std::function<void(const std::string&)> copy;              // to the clipboard and from it; may be missing
  std::function<std::string()> paste;
  void open(const std::string& file, const ShopDef&);        // a file that is not there yet is fine, "" = keep nothing
  const Build& of(const std::string& fighter) const;
  void set(const std::string& fighter, Build);
  int placeIn(const std::string& fighter, int item) const;    // -1 = it isn't in there
  void toggle(const std::string& fighter, int item);         // puts it at the end, or takes it out
  void insert(const std::string& fighter, int item, int place);      // or moves it there
  bool full(const std::string& fighter) const { return of(fighter).size() >= kMostPlanned; }
  bool undoable(const std::string& fighter) const { const auto it = before_.find(fighter); return it != before_.end() && !it->second.empty(); }
  void undo(const std::string& fighter);
private:
  void put(const std::string& fighter, Build);
  void save() const;
  std::string file_;
  std::vector<std::string> ids_;                             // of the shop's items
  std::map<std::string, Build> all_;
  std::map<std::string, std::vector<std::string>> written_;  // as in the file, also for fighters and items that this version doesn't know
  std::map<std::string, std::vector<Build>> before_;
};
}
