#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// Items in the order somebody means to buy them: numbers of the shop, each of them once.
using Build = std::vector<int>;
inline constexpr size_t kMostPlanned = 24, kMostCategories = 6, kLongestNote = 100, kLongestName = 24;

// A build as the player puts it together: categories with names, each a row of items to buy in this order, notes on items, and which ability an
// item with ItemDef::imbue is meant for.
struct Plan {
  struct Category { std::string name; bool optional = false; Build items; bool operator==(const Category&) const = default; };      // optional: for some matches only, so nothing in it comes next
  struct Place { int category = -1, at = 0; bool there() const { return category >= 0; } };
  std::vector<Category> categories = std::vector<Category>(1);                    // always one at least
  std::map<int, std::string> notes;                                               // by the item
  std::map<int, int> imbues;                                                      // the Slot, by the item
  bool operator==(const Plan&) const = default;
  size_t size() const;
  bool empty() const { return size() == 0; }
  bool full() const { return size() >= kMostPlanned; }
  Build all() const;                                                              // one category after the other
  Build needed() const;                                                           // without the optional ones
  Place find(int item) const;
  int number(int item) const;                                                     // its place in all(), -1 = it isn't in there
  const std::string& note(int item) const;                                        // "" = none
  int imbue(int item) const { const auto it = imbues.find(item); return it == imbues.end() ? 0 : it->second; }      // 0 = none
  void remove(int item);
  void put(int item, Place);                                                      // or moves it there. Nothing happens if it is new and there is no room
  void shift(int item, int by);                                                   // one place forwards or back, also into the next category
  void tidy();                                                                    // whatever it was made from, it is a proper plan afterwards
};
std::string plainWords(const std::string&, size_t most);                          // what a name or a note may hold: letters that the game can draw, and none that share texts need

// As a line of text to send to others: "Voracity build for Grudge: [Early] Whetstone "first of all" > Quick Strap [Against dashing] (optional) Slowing Hex > Ember Seal (on ability 2)".
// Without categories, notes and abilities it is only the names of the items.
std::string shareText(const std::string& fighter, const ShopDef&, const Plan&);
struct SharedBuild { bool found = false; std::string fighter; Plan plan; int unknown = 0; };      // unknown: how many items this shop doesn't have
SharedBuild readShared(const std::string& text, const ShopDef&);                                 // finds such a line in whatever was copied with it

// Whether it is done with in a build: owned, gone into something that is owned, or hatched.
bool had(const World&, const Fighter&, int item);
int lacking(const World&, const Fighter&, int item);         // the first thing to buy for an item that is fused, -1 = all of its parts are there, or it isn't fused
bool waits(const World&, const Fighter&, int item);          // it has all of its parts, but the quest isn't done
// What comes next in a build. For an item that is fused it is what that still lacks. While it waits for its quest the build goes on without it, and leaves its parts alone.
struct Next { int item = -1, whole = -1; };                  // what to buy or to fuse, and the item of the build that it is for, mostly the same. -1 = nothing is left
Next nextOf(const World&, const Fighter&, const Build&);
Next nextOf(const World&, const Fighter&, const Plan&);      // without the optional ones
int wanted(const World&, const Fighter&, const Plan&, int item);      // the item of the build that is fused from this one and isn't there yet, -1 = none
int suggested(const World&, const Fighter&, const Plan&, int item);      // the Slot that the build says to imbue with it, 0 = none, or none that this fighter could
int costOf(const ShopDef&, const Build&);                    // of all of it bought in this order, with what the parts take off

// What suits a fighter, from assets/builds.json.
inline constexpr const char* kAdviceRows[] = {"First", "Then", "At the end", "Sometimes"};
struct Advice {
  struct Pick { int item = -1; std::string when; };
  std::string tip;
  Build start, core, late;                                   // to buy one after the other
  std::vector<Pick> other;                                   // for some matches only, and for which
  bool own = false;                                          // it was written for this fighter
  Build all() const;                                         // one build out of the first three
  Plan plan() const;                                         // all of it, with a category for each row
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
  const Plan& of(const std::string& fighter) const;
  void set(const std::string& fighter, Plan);
  void toggle(const std::string& fighter, int item, int category = 0);      // puts it at the end of the category, or takes it out
  bool undoable(const std::string& fighter) const { const auto it = before_.find(fighter); return it != before_.end() && !it->second.empty(); }
  void undo(const std::string& fighter);
private:
  void put(const std::string& fighter, Plan);
  void save() const;
  std::string file_;
  std::vector<std::string> ids_;                             // of the shop's items
  std::map<std::string, Plan> all_;
  std::map<std::string, std::string> written_;               // as in the file, also for fighters and items that this version doesn't know
  std::map<std::string, std::vector<Plan>> before_;
};
}
