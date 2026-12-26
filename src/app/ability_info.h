#pragma once
#include <string>
#include <vector>
#include "sim/sim.h"
namespace vor {
// What an ability does, in numbers and words for the player. Everything is read from the same data the simulation runs on, so nothing has to
// be written twice; only `about` is somebody's own words (AbilityDef::about). Hud::draw and the menus show it for whatever the pointer is on.
struct AbilityInfo {
  enum class Gives : uint8_t { Damage, Health, Shield };
  // One way it does damage. `amount` is what lands now if all of it hits an opponent without any protection, `usual` the same without items and the like.
  struct Line { Gives gives = Gives::Damage; DamageType type = DamageType::Physical; float amount = 0, usual = 0; bool perSecond = false; std::string how; };
  std::string name, about;
  std::vector<Line> lines;
  std::vector<std::string> notes;        // what else it does: stuns, slows, how long it stays
  std::vector<std::string> facts;        // cooldown, range, ammunition
};
// With a world and the fighter who has the ability the numbers are those of this moment: items, rarity, rage, whatever makes them stronger.
// Without them they are what the character files say.
AbilityInfo describe(const std::vector<CharacterDef>&, const std::vector<LastingDef>&, int def, int slot, int pick, const World* = nullptr, const Fighter* = nullptr);
// The same for the right mouse button: orders for pieces (World::commands), or the card that grows in flight (GrowDef).
AbilityInfo describeSpecial(const std::vector<CharacterDef>&, const std::vector<LastingDef>&, int def, const World* = nullptr, const Fighter* = nullptr);
std::string brief(const AbilityInfo&);   // its damage in a few words, for lists
const char* damageName(DamageType);
std::string amountText(float);           // at most one decimal
}
