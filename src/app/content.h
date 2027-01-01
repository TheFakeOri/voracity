#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "kit.h"
#include "manner.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// Model clips by the role the game plays them in. -1 = the model has no usable clip.
struct ClipSet {
  struct Action { int clip = -1; float duration = 0, strike = 0; };   // strike: clip time at which the blow lands
  int idle = -1, run = -1, hit = -1, death = -1;
  glm::vec2 muzzle{.45f, 1.25f};                                      // where a gun ends: metres ahead of the body, height
  float runStride = 3.4f;                                             // metres covered by one run cycle
  Action ability[SlotCount];
  Action chain, land;                                                 // a leap chained to another, and touching down after the last
  Action reload, roar;                                                // loading a gun, and the moment the rage meter is full
  Action enter, tribute;                                              // a creature that is called, and one that is given up for another
  bool leaps = false;                                                 // the leap clip lifts the body by itself
};
struct MeterArt { int back = -1, fill = -1, frame = -1, glow = -1; };  // layers of the rage meter, for UiRect::icon
struct CharacterLook { ModelId model = -1; float scale = 1, yaw = 0, height = 1.8f; ClipSet clips, swapped, raged; std::vector<ClipInfo> info; Rig rig;   // swapped: with the other weapon in hand; raged: at full rage
  int icon[SlotCount]{}; std::vector<int> choices[kInputSlots]; MeterArt meter; std::vector<int> refits, cards; int back = -1, change = -1;   // cards: by slot * kCarried + choice, -1 = no card. change: for taking over another body of a swarm
                        // for UiRect::icon; choices: those of CharacterDef::more; refits: of HangarDef
  int cardOf(int code) const { return size_t(code) < cards.size() ? cards[size_t(code)] : -1; }
  int iconOf(int slot, int pick) const { return pick > 0 && slot < kInputSlots && size_t(pick) <= choices[slot].size() ? choices[slot][size_t(pick - 1)] : icon[slot]; } };
struct FxArt { int smoke = -1, blood = -1, crater = -1, squareEdge = -1, squareCarving = -1, midge = -1; };             // pictures for effects, -1 = not there
struct Content {
  Renderer* renderer = nullptr;
  ModelId crow = -1; int crowClips[4]{-1, -1, -1, -1}, leaves[3]{-1, -1, -1};      // see life.h. The clips: stands, pecks, flies, glides
  std::vector<int> crowFolded, crowSpread;     // its nodes for wings that are shut and open
  std::string assetDir;
  std::vector<CharacterDef> defs;       // hero first, rival second, then the rest by file name, and those nobody can choose last
  std::vector<CharacterLook> looks;     // parallel to defs; the icons are there from the start, the models once prepare() was called
  std::vector<std::shared_ptr<Kit>> kits; // parallel to defs; null for characters that only play whole-body clips. All bodies of a swarm share one
  struct Hands { ModelId model = -1; Kit kit; };
  std::vector<std::unique_ptr<Hands>> hands; // parallel to defs; what those with eyes see of themselves, see eyes.h. Null for all others
  std::map<std::string, ModelId> thrown; // models of thrown things that could be loaded
  FxArt art;
  std::vector<int> lasting;             // icons of the lasting effects, in the order of lastingOf(defs, shop)
  ShopDef shop;                         // empty if the file could not be read: then there are no items
  std::vector<int> items;               // pictures, parallel to shop.items
  int moth = -1;
  ModelId relicTree = -1, relicWall = -1, relicBell = -1;      // what the items of the fifth tier show, see relic_view.cpp
  int listening = -1;                   // icon of Fighter::hearing
  std::vector<ArenaDef> arenas;         // where one can fight, the largest first
  int place = 0;                        // the one that stands
  ArenaDef arena;                       // which is this
  ModelId boxes[2]{-1, -1};             // crates with gold in them
  ModelId fang = -1;                    // a tooth of the edge of the safe area
  int chart = -1;                       // picture of the whole arena for the corner of the screen, -1 = none
  std::string rules;                    // the text of all files that decide how a fight goes, to compare with another player's
  std::vector<Instance> scenery;
  std::vector<int> paged;               // what is missing from the flat page: pieces of the arena, see Wreckage::page
  std::vector<int> stands;              // where each prop of the arena is in there, -1 = its model could not be loaded
  bool covered = false;                 // the picture for the ground is there
  std::vector<Decal> scenery2d;         // walls drawn on the ground when no geometry could be loaded

  int find(const std::string& id) const { for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return int(i); return -1; }
  bool playable(int index) const { return index >= 0 && size_t(index) < defs.size() && !defs[size_t(index)].hidden; }
  std::vector<int> family(int index) const;     // the character, its other forms and the creatures it calls, and those that live in the arena
  enum class Ready { No, Yes, Failed };
  Ready state(int index) const;                 // with its family. Failed: nothing to show for it, problem() says why, and begin() tries again
  bool ready(int index) const { return state(index) == Ready::Yes; }
  std::string problem(int index) const;         // a sentence for the player; empty unless it failed
  bool prepare(int index, std::string& error);  // loads the models of a character and its family, once
  // The same without stopping the game: begin() asks for a character, proceed() goes on in the background and works for about that long per
  // frame until it returns true. By then they are prepared as well, in the order they were asked for. `first` puts one before all others,
  // also when it was asked for already.
  void begin(int character, bool first = false);
  bool proceed(float seconds);
  bool idle() const { return coming_.empty(); }
  // The same for a place: approach() reads what stands there in the background, and enter() sets it up, for which it waits for whatever is missing.
  void approach(int place);
  bool near(int place) const;                   // enter() won't take long
  void enter(int place);
  int placeOf(const ArenaDef&) const;           // 0 if it is none of them
private:
  bool prepareOne(int index, std::string& error);
  struct Coming { int character; std::vector<std::string> files; };      // below 0: the place -1 - character
  std::vector<std::string> filesOf(const ArenaDef&) const;
  std::vector<Coming> coming_;                  // asked for, but not prepared yet
  std::set<int> read_;                          // places whose files have been read
  std::map<int, std::string> failed_;           // characters without any model, and why
};
// False only when the game cannot run at all; everything else falls back and is logged.
bool loadContent(Renderer&, const std::string& assetDir, Content&, std::string& error);
}
