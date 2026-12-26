#pragma once
#include <deque>
#include <string>
#include <vector>
#include "roster.h"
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
// Draws the picture of an item with an edge in the colour of its tier. tone: 0 dark .. 1 bright
void drawItem(Ui&, const Content&, int item, Box, float tone, bool lit = false);

// The shop: everything there is on the left, what the pointer is on at the right, and what one owns below. It only asks for things; whether
// they happen is up to the world.
class ShopPage {
public:
  void reset() { *this = {}; }
  void update(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, const World&, int me, float dt);
  void ask(uint8_t order) { orders_.push_back(order); }                 // besides what the player clicks
  uint8_t order();                                                     // for the next step of the world, 0 = nothing. Never the same twice in a row
  bool idle() const { return orders_.empty() && last_ == 0; }
  bool back();                                                         // closes what lies over the page. False if there is nothing
  const char* sound();                                                 // once
  void draw(FrameScene&, glm::vec2 screen, const Content&, const Roster&, const World&, int me, const std::vector<std::string>& names) const;       // names: of the fighters
  bool left() const { return left_; }                                  // the player is through with it (only where it is always open)
private:
  // The draft, in draft.cpp: a few large cards instead of the shop.
  void updateDraft(const InputLayer&, glm::vec2 pointer, glm::vec2 screen, const World&, int me, float dt);
  void drawDraft(FrameScene&, glm::vec2 screen, const Content&, const Roster&, const World&, int me, const std::vector<std::string>& names) const;
  // Which ability an item is bound to, in imbue.cpp.
  void choose(const World&, const Fighter&, int item);
  int updateImbue(const InputLayer&, glm::vec2 pointer, const Ui&, const World&, const Fighter&, float dt);
  void drawImbue(Ui&, const Content&, const Roster&, const World&, const Fighter&) const;
  static std::string waitsFor(const World&, int me, const std::vector<std::string>& names);        // whoever isn't done, "" = nobody
  void drawOthers(Ui&, const Content&, const Roster&, const World&, int me, const std::vector<std::string>& names) const;     // who else is in the match, and what they own
  static Box slot(int place);
  static Box done();
  static std::vector<Box> layout(const ShopDef&);
  void details(Ui&, const Content&, const World&, const Fighter&, int item, int place) const;
  void drawOwn(Ui&, const Content&, const World&, const Fighter&) const;                       // the row of one's own items
  Focus focus_, pick_;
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
  float bindFor_ = 0;
};
}
