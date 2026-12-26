#pragma once
#include <vector>
#include "content.h"
#include "effects.h"
namespace vor {
// What stands around besides the fighters: the things of the simulation (walls, traps, cameras, chests, loot) with the clips for what they
// are doing, and props that only decorate for a moment, such as a card that was played.
class Props {
public:
  void clear() { things_.clear(); props_.clear(); }
  void spawn(const Kit&, int kind, int owner, glm::vec2 pos, float yaw);
  void event(const Event&, const World&);                      // Struck and Gone
  void update(float dt, const World&, const Content&, const std::vector<glm::vec2>& fighters, Effects&);     // fighters: where they are drawn
  void emit(FrameScene&, const World&, int viewer, bool seeAll, glm::vec3 own, glm::vec3 other) const;   // the colours of the two sides
  void ghost(FrameScene&, const Content&, const World::Spot&, bool fits) const;                              // where something is about to be placed
  float rise(glm::vec2 pos) const;                             // height of the ground for somebody who stands on a slope
  float height(int thing) const;                               // of something that hangs in the air, 0 = isn't there
  float height(glm::vec2 pos) const;                           // the same for whatever hangs there
  // One that flies as a shot until it stands somewhere, see Effect::bounces.
  static Instance rolling(const ThingLook&, glm::vec2 pos, float yaw, float time);
  static Instance tumbling(const ThingLook&, const Renderer&, glm::vec2 pos, glm::vec2 dir, float way);     // a round one, end over end
  void wreck(const World&, const Content&, int def, int kind, int owner, glm::vec2 pos, float yaw);         // one that breaks on its way falls apart like one that stood
private:
  struct Pose { int clip = -1; float time = 0; };
  struct ThingView {
    Thing thing; const ThingLook* look; const ThingDef* def; const Kit* kit;
    glm::vec2 pos{0}, from{0}; bool thrown = false;            // from: the chest it flies out of
    float age = 0, since = 100, flash = 0;
    int why = 0; float ending = -1; bool there = true, landed = false;         // why: Event::amount of Gone; ending: seconds since then
    glm::vec2 taker{0};
    bool vivid = false; float turned = 100;                    // its light is on, and seconds since it was switched, see World::vivid
    Pose now{}, before{}; float blend = 1;                         // from one clip into the next
    float debt = 0;                                            // smoke still to come
    float riding = 0, stood = 100;                           // how long the way it is on takes, seconds since it stood still again
    float linked = 0; int tone = 0;                              // a doorway: how clear the view through it is, and which of the two colours it has
    float grown = 0, sag = 0, top = 0;                         // seconds since its last storey, how far it gives under somebody, height of the highest storey
  };
  struct Prop { const Kit* kit; int kind, owner; glm::vec2 pos; float yaw; size_t step = 0; float time = 0, gone = -1; const PropKind& def() const { return kit->props[size_t(kind)]; } };
  static float height(const ThingView&);                       // above the ground, for one that leaps
  static float armTime(const ThingView&);
  static float length(const ThingView&);                       // how long its end takes
  static Pose pose(const ThingView&);
  static bool shown(const World&, const ThingView&, int viewer);
  static glm::mat4 place(const ThingLook&, glm::vec3 pos, float yaw, float size = 1);
  std::vector<ThingView> things_; std::vector<Prop> props_;
};
}
