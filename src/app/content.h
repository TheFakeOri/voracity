#pragma once
#include <memory>
#include <string>
#include <vector>
#include "kit.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// Model clips by the role the game plays them in. -1 = the model has no usable clip.
struct ClipSet {
  struct Action { int clip = -1; float duration = 0, strike = 0; };   // strike: clip time at which the blow lands
  int idle = -1, run = -1, hit = -1, death = -1;
  float runStride = 3.4f;                                             // metres covered by one run cycle
  Action ability[SlotCount];
};
struct CharacterLook { ModelId model = -1; float scale = 1, yaw = 0, height = 1.8f; ClipSet clips; std::vector<ClipInfo> info; };
struct Content {
  Renderer* renderer = nullptr;
  std::string assetDir;
  std::vector<CharacterDef> defs;       // hero first, rival second, then the rest by file name
  std::vector<CharacterLook> looks;     // parallel to defs; empty until prepare() is called
  std::vector<std::unique_ptr<Kit>> kits; // parallel to defs; null for characters that only play whole-body clips
  int find(const std::string& id) const { for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return int(i); return -1; }
  bool prepare(int index, std::string& error);  // loads the models of a character, once
  bool ready(int index) const { return looks[size_t(index)].model >= 0; }
  // The same without stopping the game: begin() starts reading in the background, proceed() works for about that long per frame until it returns true.
  void begin(const std::vector<int>& characters);
  bool proceed(float seconds);
  std::vector<std::string> waiting;             // model files that proceed() still has to load
  ArenaDef arena;
  std::vector<Instance> scenery;
  std::vector<Decal> scenery2d;         // walls drawn on the ground when no geometry could be loaded
};
// False only when the game cannot run at all; everything else falls back and is logged.
bool loadContent(Renderer&, const std::string& assetDir, Content&, std::string& error);
}
