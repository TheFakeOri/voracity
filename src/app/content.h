#pragma once
#include <map>
#include <string>
#include <vector>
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
  bool leaps = false;                                                 // the leap clip lifts the body by itself
};
struct MeterArt { int back = -1, fill = -1, frame = -1, glow = -1; };  // layers of the rage meter, for UiRect::icon
struct CharacterLook { ModelId model = -1; float scale = 1, yaw = 0, height = 1.8f; ClipSet clips, swapped, raged; std::vector<ClipInfo> info;   // swapped: with the other weapon in hand; raged: at full rage
  int icon[SlotCount]{}; MeterArt meter; };                           // icon: for UiRect::icon
struct FxArt { int smoke = -1, blood = -1, crater = -1; };             // pictures for effects, -1 = not there
struct Content {
  std::vector<CharacterDef> defs;       // hero first, rival second, then the rest by file name
  std::vector<CharacterLook> looks;     // parallel to defs
  std::map<std::string, ModelId> thrown; // models of thrown things that could be loaded
  FxArt art;
  ArenaDef arena;
  std::string rules;                    // the text of all files that decide how a fight goes, to compare with another player's
  std::vector<Instance> scenery;
  std::vector<Decal> scenery2d;         // walls drawn on the ground when no geometry could be loaded
};
// False only when the game cannot run at all; everything else falls back and is logged.
bool loadContent(Renderer&, const std::string& assetDir, Content&, std::string& error);
}
