#pragma once
#include <array>
#include <vector>
#include "mathx.h"
#include "render/renderer.h"
namespace vor {
// The joints of a body by what they are for, found by their names. Whatever a model doesn't have is -1, and what needs it is left out.
struct Rig {
  int hips = -1, neck = -1, head = -1, clavicle[2]{-1, -1}, upper[2]{-1, -1}, lower[2]{-1, -1}, hand[2]{-1, -1};      // [0] is its left
  std::vector<int> spine;
  struct Leg { int upper = -1, lower = -1, end = -1; glm::vec3 at{0}; int turn = 0; };      // at: where the foot is; turn: 0 or 1, those of one kind step together
  std::vector<Leg> legs;
  struct Loose { int node = -1; glm::vec2 out{0}; float most = .5f, swings = 7; };          // hair, coats, ribbons. out: away from the body, 0 = whichever way
  std::vector<Loose> loose;
  std::vector<float> apart;                    // by clip: how far the hands are from each other when it begins, metres
  bool upright = false;                        // holds something long, which doesn't turn with the hand
  bool coated = false;                         // something hangs before its legs
  float tall = 0;                              // height of the head; everything else is measured against that of a grown person
  bool person() const { return hips >= 0 && head >= 0 && spine.size() >= 2 && hand[0] >= 0 && hand[1] >= 0 && lower[0] >= 0 && lower[1] >= 0; }
  static Rig of(const std::vector<Renderer::NodeInfo>&);
  void measure(const Renderer&, ModelId, int idle);           // idle: the clip in which it stands
};
// What somebody does with body and hands that is no move of the rules. Only a picture.
enum class Gesture : uint8_t { None, Drink, Toss, Raise, Clasp, Press, Point, Cheer, Nod, Shake, Shiver, Ready, Neck, Look, Shoulders, Brow, Weight, Count };

// How a body carries itself, on top of whatever clip it plays: it breathes, looks at people, gives way to a blow, sets its feet when it turns, holds its side when
// it is hurt, and its hair and coat swing. All of it comes from the state of the fighter and is worked out anew every frame, so it needs no clips and works for every
// fighter with the usual joints. `apply` hands it to the renderer as Instance::bends and reaches.
class Manner {
public:
  struct Now {
    glm::vec2 pos{0}, vel{0};                  // in the world
    float scale = 1;                           // metres for one of the model
    float facing = 0, chest = 0;               // which way the model stands, and its upper body looks
    float health = 1;                          // 0..1
    bool still = false;                        // stands, and no move has its legs
    bool free = false;                         // no move has its hands or its body
    bool joined = false;                       // holds something with both hands
    bool lefty = false;                        // what is in its left hand stays there: the right one does what it can
    bool down = false;                         // dead, or not on its feet for another reason
    float stunned = 0, blinded = 0, cold = 0, held = 0;      // 0..1 each. held: can't get its feet off the ground, and wants to
    float winded = 0;                          // 0..1, out of breath
    const glm::vec2* looksAt = nullptr;        // somebody it can see
    float idles = 1;                           // how often it does something out of boredom, 0 = never
  };
  void reset(const Rig* rig, uint32_t who);
  void update(const Now&, float dt);
  void blow(glm::vec2 way, float strength);    // 0..1, from outside. way: in the world
  void land(float strength);                   // the knees give
  void recoil(glm::vec2 way, float strength);
  void begin(Gesture, float lookBeside = 0);   // lookBeside: for Point, radians to the left of where the chest faces
  bool doing() const { return gesture_ != Gesture::None; }
  bool stepped() const { return stepped_; }    // a foot has come down in the last update
  void apply(Instance&) const;
  const Rig* rig() const { return rig_; }
  struct Pose { glm::vec3 spine{0}, head{0}, shift{0}; glm::vec3 to[2]{}; float grip[2]{}; int from[2]{0, 0}; float shrug[2]{}; };   // radians: x ahead, y to its left, z to its left side. to: beside the chest (from 0) or the head (1)
  static Pose posed(Gesture, float t, float beside);
  static float length(Gesture);
private:
  struct Foot { glm::vec2 at{0}, from{0}; float facing = 0, turned = 0, t = 1, lift = 0; };       // at: in the world
  struct Swing { glm::vec2 lean{0}, speed{0}; };
  const Rig* rig_ = nullptr;
  std::vector<Foot> feet_;
  std::vector<Swing> loose_;
  Swing body_, head_;                          // springs, in the space of the model
  glm::vec2 vel_{0}, at_{0};
  float scale_ = 1, facing_ = 0, turning_ = 0, time_ = 0, planted_ = 0, stands_ = 0, knees_ = 0, kneesSpeed_ = 0, bored_ = 0, gestureTime_ = 0, beside_ = 0, letGo_ = 1;
  float hurt_ = 0, stunned_ = 0, blinded_ = 0, cold_ = 0, held_ = 0, winded_ = 0, side_ = 0, breath_ = 0, look_ = 0, looks_ = 0;
  Gesture gesture_ = Gesture::None, last_ = Gesture::None;
  bool stepped_ = false, lefty_ = false, fresh_ = true, down_ = false;
  int next_ = 0;
  Random random_{1};
};
}
