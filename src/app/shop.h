#pragma once
#include <deque>
#include <string>
#include <vector>
#include "builds.h"
#include "roster.h"
#include "text_field.h"
#include "ui.h"
#include "sim/sim.h"
namespace vor {
// What an item does, in words for the player.
Stats boonsOf(const World&, const Fighter&);                       // everything that hatched
std::vector<std::string> statLines(const Stats&, bool one = false);     // one: they count for a single ability
std::vector<std::string> giftLines(const ItemDef&);                    // what the ability it is bound to gains, see ItemDef::imbue
std::string powerLine(const ItemDef&, float wait);                     // "Passive, every 7 s"; wait: its cooldown for whoever reads it
const char* tierName(int tier);                                        // I to IV
extern const char* const kItemKeyNames[kItemKeys];                     // Z, X, C
inline constexpr const char* kGroupNames[kItemGroups] = {"Weapon", "Body", "Abilities"};
inline constexpr glm::vec4 kGroupColors[kItemGroups] = {{.80f, .47f, .34f, 1}, {.58f, .68f, .46f, 1}, {.62f, .60f, .82f, 1}};
std::string goldText(int);                                             // 1,250
// Draws the picture of an item with an edge in the colour of its tier. tone: 0 dark .. 1 bright
void drawItem(Ui&, const Content&, int item, Box, float tone, bool lit = false);

// The shop. On the left one of its pages: what is recommended for the fighter, the player's own build, or the items of one group. On the right
// what the pointer is on, and below what one owns. It only asks for things; whether they happen is up to the world.
class ShopPage {
public:
  enum Tab { Recommended, Mine, Groups, Fusions = Groups + kItemGroups, kTabs };                            // one for each group of items
  void reset() { const int tab = tab_; *this = {}; tab_ = tab; }        // the next time it opens where it was left
  void update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, const World&, int me, Builds&, float dt);
  void ask(uint8_t order) { orders_.push_back(order); }                 // besides what the player clicks
  uint8_t order();                                                     // for the next step of the world, 0 = nothing. Never the same twice in a row
  bool idle() const { return orders_.empty() && last_ == 0; }
  void letGo() { held_ = -1, dragging_ = false; }                       // of what the pointer holds, because something else opens
  bool back();                                                         // closes what lies over the page, or ends changing the build. False if there is nothing
  bool writing() const { return sheet_ != Sheet::None; }                // letters are for a field then
  void finish(Builds&);                                                // what is being written, because the shop closes
  const char* sound();                                                 // once
  void draw(FrameScene&, glm::vec2 screen, const Content&, const Roster&, const World&, int me, const Builds&, const std::vector<std::string>& names) const;       // names: of the fighters
  bool left() const { return left_; }                                  // the player is through with it (only where it is always open)
private:
  // The draft, in draft.cpp: a few large cards instead of the shop.
  void updateDraft(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, const World&, int me, const Builds&, float dt);
  void drawDraft(FrameScene&, glm::vec2 screen, const Content&, const Roster&, const World&, int me, const std::vector<std::string>& names) const;
  // Which ability an item is bound to, in imbue.cpp.
  static std::vector<int> bindable(const CharacterDef&);               // the slots to choose from
  static const RosterMove* moveOf(const RosterEntry&, int slot);       // how it looks on a page, null = it has none
  void choose(const World&, const Fighter&, const Builds&, int item);
  int updateImbue(const InputLayer&, glm::vec2 pointer, const Ui&, const World&, const Fighter&, float dt);
  void drawImbue(Ui&, const Content&, const Roster&, const World&, const Fighter&) const;
  static std::string waitsFor(const World&, int me, const std::vector<std::string>& names);        // whoever isn't done, "" = nobody
  void drawOthers(Ui&, const Content&, const Roster&, const World&, int me, const std::vector<std::string>& names) const;     // who else is in the match, and what they own
  static Box slot(int place);
  static Box done();
  static Box tabBox(int tab);
  struct Tile { int item; Box box; std::string note; int id = 0; };      // id: only where the place in the list would change with what one buys
  static constexpr int kPlaces = 1000, kReady = 2000, kTab = 3000, kShelf = 3100, kButton = 3200, kPlanned = 3300, kName = 3400, kInto = 3500, kOfFusion = 3600, kOfPlan = 3700;       // ids of choices, besides the items: what one owns, the big button, the tabs, the groups of the shelf, the buttons of a page, the items in the build, the names of its categories, the free places at their ends, the parts on the page of fusions, and those below the fused items of the build
  static bool related(const ShopDef&, int item, int looked);           // one is a part of the other
  static int widest(const ShopDef&, int group);                        // how many items the fullest tier of the group has
  static std::vector<Tile> groupTiles(const ShopDef&, int group);
  // What can only be fused, in fusions.cpp: a card for each, with its parts and its quest.
  static std::vector<Tile> fusionTiles(const ShopDef&);                // the boxes are those of the cards
  static std::vector<Tile> partTiles(const ShopDef&);                  // their parts, which can be bought right there, one card after the other
  void drawFusions(Ui&, const Content&, const World&, const Fighter&, const Builds&, int looked) const;
  float detailFusion(Ui&, const Content&, const World&, const Fighter&, int item, float x, float y, float wide, float tight) const;     // returns where it ends
  static std::string progress(const World&, const Fighter&, int item);      // of its quest, "12 / 25"
  static void bar(Ui&, Box, float share, bool done);
  static std::vector<int> begun(const World&, const Fighter&);         // all whose parts it has
  static Box chip(int n);                                              // for one of those, below the cards of a draft
  void drawChips(Ui&, const Content&, const World&, const Fighter&) const;
  void buy(const World&, const Fighter&, const Builds&, int item);
  float facts(Ui&, const Content&, const World&, const Fighter&, const Builds&, int item, float y, float bottom, float tight) const;     // what it is and does; tight: 0 to 1, for more in less room. Returns where it ends
  void details(Ui&, const Content&, const World&, const Fighter&, const Builds&, int item, int place, bool plans) const;       // plans: a click would put it into the build
  void drawTabs(Ui&) const;
  void drawGroup(Ui&, const Content&, const World&, const Fighter&, const Builds&, int looked) const;
  void drawMarks(Ui&, const World&, const Fighter&, const Builds&, int item, Box, bool kin) const;       // what lies over the picture of an item: owned, its place in the build and so on
  // What is recommended, and the player's own build, in build_pages.cpp.
  static std::vector<Tile> adviceTiles(const Advice&);
  static std::vector<Tile> shelfTiles(const ShopDef&, int group);      // group: kItemGroups for what is fused
  struct Laid;                                                         // where everything of a build is on the page
  static std::vector<Tile> lackTiles(const World&, const Fighter&, const Plan&, const Laid&);       // the parts of what is fused in the build, below it, until all of them are there
  static bool shows(const World&, const Fighter&, int item);           // whether they are
  static int fewest(const World&, const Fighter&, int item);           // what a click on an item of the build buys: itself, or what it still lacks
  Laid laid(const Plan&) const;
  Plan::Place landing(const Plan&) const;                              // where in the build what is held would go
  Plan arranged(const Plan&) const;                                    // the build as it would be then
  bool changing() const { return tab_ == Mine && editing_; }
  struct Command { int id; const char* what; Box box; bool enabled; };
  std::vector<Command> commands(const Builds&, const std::string& who) const;      // the buttons of the page
  void change(const World&, const Fighter&, Builds&, int item);        // puts it into the build, or takes it out
  void ponder(const World&, const Fighter&, const Builds&, int item);  // opens the sheet for an item that was put in, if it has to be said which ability it is for
  // What lies over the page to write in: a note on an item and which ability it is for, or the name of a category, in build_sheet.cpp.
  enum class Sheet { None, Note, Category };
  void open(Sheet, const Builds&, const std::string& who, int about);
  void updateSheet(const InputLayer&, glm::vec2 pointer, const Ui&, const World&, const Fighter&, Builds&, float dt);
  void drawSheet(Ui&, const Content&, const Roster&, const World&, const Fighter&) const;
  void listChoices(std::vector<Choice>&, const Ui&, const World&, const Fighter&, const Builds&) const;
  void pressed(int id, const World&, const Fighter&, Builds&);
  void holds(const InputLayer&, const Ui&, const World&, const Fighter&, Builds&);
  static bool affords(const World&, const Fighter&);                   // something that would do them good can still be bought
  void say(const std::string& what) { said_ = what, saidFor_ = 0; }
  void pasteBuild(const World&, const Fighter&, Builds&);
  void copyBuild(const World&, const Fighter&, const Builds&);
  int itemAt(int id, const World&, const Fighter&, const Builds&) const;      // which item a choice stands for, -1 = none
  void drawAdvice(Ui&, const Content&, const World&, const Fighter&, const Builds&, int looked) const;
  void drawMine(Ui&, const Content&, const Roster&, const World&, const Fighter&, const Builds&, int looked) const;
  void drawShelf(Ui&, const Content&, const World&, const Fighter&, const Builds&, int looked) const;       // what there is to put into the build
  void drawOwn(Ui&, const Content&, const World&, const Fighter&) const;                       // the row of one's own items
  Focus focus_, pick_;
  int tab_ = -1, shelf_ = 0;                                           // -1: not opened yet; shelf_: the group to choose from for the build
  bool editing_ = false;                                               // the player may change the build
  int into_ = 0;                                                       // the category that items go into
  Sheet sheet_ = Sheet::None;
  int about_ = 0;                                                      // the item or the category it is about
  std::string whose_;
  Plan draft_;                                                         // the build with what was changed on the sheet
  TextField field_;
  Focus sheetFocus_;
  bool byKeys_ = false;                                                // the choice on the sheet was made with the arrow keys or a controller
  float sheetFor_ = 0, strange_ = 100;                                 // strange_: seconds since somebody wrote a letter that the game doesn't have
  int held_ = -1, from_ = -1;                                          // the item under a button that is down, and its place in the build, -1 = from the shelf
  bool dragging_ = false;
  glm::vec2 pointer_{-1}, grabbed_{0};                                 // in units of the page
  bool warned_ = false;                                                // that there is gold left; the next press counts
  std::string said_;                                                   // what happened to the build
  float saidFor_ = 100;
  std::deque<uint8_t> orders_;
  uint8_t last_ = 0;
  const char* sound_ = nullptr;
  bool left_ = false;
  float time_ = 0, denied_ = 0;                                        // denied: seconds since something could not be bought
  int refused_ = -1;
  int taken_ = -1;                                                     // the card that was clicked, see kLinger in draft.cpp
  float takenFor_ = 0;
  bool sent_ = false;
  int binding_ = -1, bindTo_ = 0;                                      // the item whose ability is being chosen, and in the draft what was chosen
  int suggested_ = 0;                                                  // the ability that the build names for it, 0 = none
  float bindFor_ = 0;
};
}
