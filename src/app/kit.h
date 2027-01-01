#pragma once
#include <string>
#include <vector>
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
// How a character looks while it plays: ways to run, what it holds, moves for its abilities, and the things it puts into the world.
// Loaded from assets/kits/<character id>.json. A kit is only for show; damage, speed and cooldowns stay in assets/characters.
struct ClipRef { int clip = -1; float duration = 0; explicit operator bool() const { return clip >= 0; } };

struct Stance {                        // one way to stand and run, usually one per kind of weapon
  std::string name;
  ClipRef idle, run[4];                // forward, left, back, right; only forward when the character turns its torso instead
  float stride[4]{2, 2, 2, 2};         // metres covered by one cycle
  ClipRef aim;                         // hands only: looking down the sights
};

struct PropStep { ClipRef clip; float seconds = 0, rate = 1; };    // no clip = keep the last pose; 0 seconds = once through the clip; longer than the clip loops it
// Something that appears for a moment and does nothing, such as a card that was played. One step after the other, then it dissolves.
struct PropKind { std::string name; ModelId model = -1; float scale = 1, yaw = 0, lift = 0; std::vector<PropStep> steps; };

// How a thing of the simulation looks (see ThingDef). Its clips fit the times the simulation gives them.
struct ThingLook {
  ModelId model = -1, under = -1;      // under: a second model on the ground below it
  float scale = 1, tall = 1, yaw = 0, lift = 0, spin = 0;     // tall: stretches it upwards; spin: radians per second, and it bobs
  float rise = 0;                      // a slope: whoever stands on its far edge is this high up
  float storey = 0;                    // hangs in the air at `lift`, and every storey more (Thing::level) this much higher
  std::vector<int> hidden;             // nodes that aren't drawn
  glm::vec3 glow{0};                   // light it gives off
  glm::vec3 flare{0};                  // burns with sparks and smoke of this colour, and everybody sees it from anywhere
  bool front = false;                  // always turned to the camera, whichever way it was put down
  bool radiant = false;                // a heap of glowing vapour as wide as its area
  bool fade = false;                   // appears softly, for want of a clip that shows it
  ClipRef arm, idle, expire, destroyed;
  ClipRef strike;                      // a piece that lands or sets off its squares; for that long instead of idle
  std::vector<ClipRef> trigger;        // one after the other when it goes off; without arm and idle it waits in the first pose. Durations are already divided by `rate`
  float rate = 1;                      // how fast these clips play
  float drop = 0;                      // comes down from this high while it arms
  float tilt = 0;                      // leans over, or stands on its head
  int icon = -1;                       // for UiRect::icon, where the HUD shows the way to it
  float triggerLength() const { float t = 0; for (const ClipRef& c : trigger) t += c.duration; return t; }
};

struct HeldThing { ModelId model = -1; int node = -1; ClipRef clip; glm::mat4 offset{1}; float from = 0, until = 1e9f; };
struct Spawn { int prop = -1; float at = 0; };                 // a prop where the ability was aimed
// Something a fighter does with its body. Times are seconds into its clips, which play one after the other.
struct Move {
  std::vector<ClipRef> clips; float length = 0;
  int sweep = 0;                       // a swing: 1 goes from the right to the left, -1 the other way, and `either` the opposite. 0 = not said
  std::vector<ClipRef> either;         // takes turns with clips.front() from one use to the next
  bool upper = false;                  // legs keep running underneath
  int lands = 0;                       // which effect of the ability `strike` belongs to, counted from 0
  float strike = 0;                    // when the first effect of the ability lands; 0 = as the simulation says
  bool fit = false;                    // squeeze or stretch the clips to the length of the ability
  bool bare = false, away = false;     // puts the weapon away meanwhile; away: what it always carries, too
  std::vector<HeldThing> held; std::vector<Spawn> spawns;
  std::vector<int> shown; float shownFrom = 0;                  // meshes that are hidden otherwise
  ModelId shot = -1, lastShot = -1; float shotScale = 1, shotSpin = 0; glm::mat4 shotPose{1};         // replaces the tracer of a projectile; lastShot: of the last shell, if that is another one
  glm::vec3 glow{0}; float glowAt = -1;
  float drop = 0;                                               // starts this many metres up
  float hop = 0, hopFrom = 0, hopTo = 0;                        // is this high in the middle of a jump
};
struct Weapon { ModelId model = -1; glm::vec3 offset{0}; int stance = 0; Move fire, reload; ClipRef ownFire, ownReload;
  float kick = 0, kickSide = 0, kickBack = 0; glm::vec3 muzzle{0, 0, .8f}; };       // hands only: how far a shot throws the view up and to a side (radians), and the weapon back (metres); muzzle: in the space of its model

// The body of somebody with a CoilDef: pieces of skin with five joints each that follow one another, and what hangs at the end. The model of the character is its head.
struct CoilLook {
  std::vector<ModelId> pieces;         // take turns; nothing = it has no such body
  ModelId tail = -1, hood = -1;        // hood: plates that shut around the head, kPlates rows with a joint each, made in the space of the head
  static constexpr int kPlates = 7;
  int skull = -1;                      // the node of the head they move with
  int neck = -1;                       // the node of the head where the body begins
  float radius = .4f, length = 1.36f;  // of a piece as it was made, metres
  glm::vec2 head{.9f, 1.2f};           // how large the head is on the smallest and on the largest one
  float lift = 0, low = 0;             // metres it carries the head higher than the model does, and that when it sprints
};
// The clapper of somebody with a BellDef, see pendulum.h.
struct BellLook { ModelId clapper = -1, link = -1; int head = -1, arm[2][3]{{-1, -1, -1}, {-1, -1, -1}}; };      // link: two links of the chain. arm: the right one and the left one, each from the shoulder to the hand
struct Kit {
  bool strafe = false;                 // has runs for all directions, so its hips need not turn
  int upperNode = -1, handNode = -1;
  std::vector<int> torso;              // share the turn towards the aim: all of it, or half of it when it can also strafe
  std::vector<int> hidden;             // meshes that only some moves show
  std::vector<Stance> stances;
  bool upright = false;                // the weapon is long and stays upright when the arm goes up
  std::vector<HeldThing> carried;      // always in the hands, unless a move puts the weapon away
  ModelId edged = -1;                  // the model of a weapon with a burning edge, wherever it is: in the hand, in the air, in the ground
  std::vector<glm::vec3> edge;         // points along it, in the space of that model
  int source = -1;                     // the node beams and lines come out of
  int face = -1; ModelId mask = -1;    // the node of a mask that comes off when somebody has seen too much, and the large one it holds up, see CourtDef
  glm::vec3 beam{0};                   // colour of the light it throws ahead, see BeamDef
  std::vector<Weapon> weapons;         // same order as the choices for the attack; may be empty
  Move enter, arrive, win, swap;       // arrive: right after turning into this character; swap: its strike is when the weapon changes
  Move jump;                           // thrown into the air by something
  Move glide, land; ModelId tear = -1, glider = -1;      // the way through a rift: hanging from the glider and touching down, see GlideDef. tear: lies flat, and is open along its x
  Move charge;                         // the pose while an ability is held to gather strength, see AbilityDef::Charge
  Move order;                          // sends one of its pieces somewhere
  // A musician: what the body does while it plays (`grand`: the ultimate), for each of the three keys, for a wrong note, at the end of a song, and for a blow right on the beat.
  Move play, grand, keys[3], falter, finish, sharp;
  ModelId choir = -1;                  // a pipe that stands up behind it with every part of a song, see choir.h
  Move draw, draft;                    // a card is drawn from the deck, a new one goes into it
  std::vector<ModelId> cards;          // by the number of a card, see DeckDef. With them the carried things are places for the cards in the hand
  CoilLook coil;
  BellLook bell;
  Move hit, stunned, death;            // stunned repeats, death stays on its last frame
  std::vector<std::pair<std::string, Move>> abilities;         // by ability id
  std::vector<PropKind> props;
  std::vector<ThingLook> things;       // parallel to CharacterDef::things
  ModelId rings[kRarities]{-1, -1, -1, -1};      // under a weapon that lies on the ground, by its rarity
  const Move* ability(const std::string& id) const { for (const auto& m : abilities) if (m.first == id) return &m.second; return nullptr; }
};
// False when the file is there but can't be used. Models and clips that don't exist are logged and left out.
bool loadKit(Renderer&, const std::string& path, ModelId body, const CharacterDef&, Kit&, std::string& error);
}
