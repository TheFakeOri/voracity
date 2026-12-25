#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// How a character looks while it plays: ways to run, what it holds, moves for its abilities, and things it leaves in the world.
// Loaded from assets/kits/<character id>.json. A kit is only for show; damage, speed and cooldowns stay in assets/characters.
struct ClipRef { int clip = -1; float duration = 0; explicit operator bool() const { return clip >= 0; } };

struct Stance {                        // one way to stand and run, usually one per kind of weapon
  std::string name;
  ClipRef idle, run[4];                // forward, left, back, right; only forward when the character turns its torso instead
  float stride[4]{2, 2, 2, 2};         // metres covered by one cycle
};

struct PropStep {                      // what a thing in the world does, one step after the other
  ClipRef clip;                        // none = keep the last pose
  float seconds = 0;                   // 0 = once through the clip; longer than the clip loops it
  float rate = 1;                      // how fast the clip plays
  float speed = 0;                     // walks towards the nearest opponent, and the step ends once it is there
  float until = 0;                     // the step ends early when an opponent comes this close
  glm::vec3 light{0}; float area = 0;  // lights up the ground around it
  bool last = false;                   // it goes after this one; the steps behind it need a prompt
};
struct Loot { int prop = -1; float at = 0; };
struct PropKind { std::string name, fills; ModelId model = -1, under = -1; float scale = 1, yaw = 0, lift = 0, spin = 0, radius = .5f; bool follow = false; std::vector<PropStep> steps; std::vector<Loot> loot;
  glm::vec3 glow{0}; int limit = 12; }; // under: a second model on the ground below it; follow: stays with its owner; fills: takes the place of what stands right there and fills the same; limit: how many of this kind one fighter keeps in the world

struct HeldThing { ModelId model = -1; int node = -1; ClipRef clip; glm::mat4 offset{1}; float from = 0, until = 1e9f; };
struct Spawn { int prop = -1; float at = 0, ahead = 1.5f, side = 0, grid = 0, yaw = 0; bool inHand = false, atAim = false; };
struct Prompt { int prop = -1; size_t step = 0; float at = 0; };   // sends the fighter's props of one kind to one of their steps
struct Lob { ModelId model = -1; int node = -1; float at = 0, flight = .45f; int prop = -1; bool smoke = false; };   // thrown in an arc; prop appears where it lands
// Something a fighter does with its body. Times are seconds into its clips, which play one after the other.
struct Move {
  std::string id, name, group;         // group: actions the player leafs through together
  std::vector<ClipRef> clips; float length = 0;
  std::vector<ClipRef> either;         // takes turns with clips.front() from one use to the next
  bool upper = false;                  // legs keep running underneath
  float strike = 0;                    // when the first effect of the ability lands; 0 = as the simulation says
  bool fit = false;                    // squeeze or stretch the clips to the length of the ability
  bool bare = false, away = false;     // puts the weapon away meanwhile; away: what it always carries, too
  std::vector<HeldThing> held; std::vector<Spawn> spawns; std::vector<Lob> lobs; std::vector<Prompt> prompts;
  std::vector<int> shown; float shownFrom = 0;                  // meshes that are hidden otherwise
  ModelId shot = -1; float shotScale = 1, shotSpin = 0;         // replaces the glowing ball of a projectile
  glm::vec3 glow{0}; float glowAt = -1;
  float grabsAt = -1;                                           // takes the nearest loot; a weapon ends up in the hand
  float hears = 0, hearsAt = 0;                                 // sees by ear for this many seconds, or until it does this again
  std::string becomes; float becomesAt = 0;                     // turns into this character
  float drop = 0;                                               // starts this many metres up
  float hop = 0, hopFrom = 0, hopTo = 0;                        // is this high in the middle of a jump
};
struct Weapon { std::string name; ModelId model = -1; glm::vec3 offset{0}; int stance = 0; Move fire, reload; ClipRef ownFire, ownReload; };

struct Kit {
  bool strafe = false;                 // has runs for all directions, so it keeps facing its aim
  bool watch = false;                  // looks at its aim all the time, not only in a fight
  int upperNode = -1, handNode = -1;
  std::vector<int> torso;              // share the turn towards the aim: all of it, or half of it when it can also strafe
  std::vector<int> hidden;             // meshes that only some moves show
  std::vector<Stance> stances; ClipRef sprint; float sprintStride = 3;
  std::vector<HeldThing> carried;      // always in the hands, unless a move puts the weapon away
  glm::vec3 beam{0}; float beamLength = 0, beamAngle = .35f;   // light thrown ahead, 0 = none
  std::vector<Weapon> weapons;         // same order as in the simulation; may be empty
  Move enter, arrive, win, swap;       // arrive: right after turning into this character; swap: its strike is when the weapon changes
  Move hit, stunned, death;            // stunned repeats, death stays on its last frame
  std::vector<Move> abilities;         // by ability id
  std::vector<Move> actions;           // for show, chosen by the player
  std::vector<PropKind> props;
  const Move* ability(const std::string& id) const { for (const Move& m : abilities) if (m.id == id) return &m; return nullptr; }
};
// False when the file is there but can't be used. Models and clips that don't exist are logged and left out.
bool loadKit(Renderer&, const std::string& path, ModelId body, Kit&, std::string& error);
}
