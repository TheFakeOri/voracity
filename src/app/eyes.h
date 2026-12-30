#pragma once
#include <vector>
#include "actor.h"
#include "content.h"
#include "mathx.h"
namespace vor {
// What the player of a fighter with eyes (EyesDef) sees: the view turns with the mouse, the own hands and the weapon in them are in the picture,
// shots throw the view up, and signs in the middle of the screen tell where a shot will go, what it has hit and where a blow came from.
// Everything that counts goes back into the Input: where it looks (forward(), rise()). Only the simulation decides what that does.
class Eyes {
public:
  void reset(const Content::Hands*, float yaw);
  void turn(glm::vec2 pixels, float speed);                    // the mouse; speed: 1 = normal
  void face(float yaw, float rise) { yaw_ = yaw - kick_.y, pitch_ = std::atan(rise) - kick_.x; }       // looks where somebody else has looked
  void stick(glm::vec2 tilt, float speed, float dt);           // the right stick
  float yaw() const { return yaw_ + kick_.y; }
  glm::vec2 forward() const { return dirOf(yaw()); }
  glm::vec2 right() const { const glm::vec2 f = forward(); return {-f.y, f.x}; }
  float rise() const { return std::tan(std::clamp(pitch_ + kick_.x, -kSteepest, kSteepest)); }       // metres up for each metre forward
  float zoom() const { return zoom_; }

  Actor& hands() { return hands_; }
  bool ready() const { return own_ != nullptr; }
  void shot(int weapon);                                       // the weapon goes off
  void struck(bool head, bool killed);                         // and hits somebody
  void cheer() { cheer_ = 0; }                                 // the round is won: the weapon goes up
  void hurt(glm::vec2 towards, float strength);                // towards: where it came from
  void update(const World&, const Fighter&, glm::vec2 pos, float up, float dt);
  const Camera& camera() const { return camera_; }
  bool muzzle(const Renderer&, glm::vec3& out) const;          // where the end of the barrel is; false while there is no weapon to be seen
  void emit(FrameScene&, uint32_t dye) const;                  // the hands and what they hold; dye: of the sleeves, see Instance
  void draw(FrameScene&, glm::vec2 screen, const World&, const Fighter&, const std::vector<glm::vec2>& behind) const;      // under the rest of the display. behind: opponents in sight, but not in the picture
private:
  static constexpr float kSteepest = 1.30f, kEyeLevel = 1.62f;       // kEyeLevel: of the camera the hands are modelled around
  glm::mat4 place() const;                                     // of the hands
  bool scoped() const { return scope_ && sights_ > .8f; }
  const Content::Hands* own_ = nullptr;
  Actor hands_;
  std::vector<Actor::Cue> cues_;
  Camera camera_;
  float yaw_ = 0, pitch_ = 0;
  glm::vec2 kick_{0}, kicked_{0}, lag_{0};                     // kick: up, to the left; kicked: where it is heading; lag: how far the weapon hangs behind a turn
  float back_ = 0, backed_ = 0, jolt_ = 0;                     // the weapon, thrown back
  float sights_ = 0, zoom_ = 1, step_ = 0, walk_ = 0, low_ = 0, spread_ = 0, bloom_ = 0, time_ = 0;     // step: metres walked; low: how far it is down in a slide
  float cheer_ = 9;                                            // seconds since then
  bool scope_ = false;
  int held_ = 0;
  ClipRef own_clip_; float own_time_ = 0;                      // what the weapon itself is doing after a shot
  float marked_ = 0; bool head_ = false, killed_ = false;      // the sign for a hit, 1 when it is new
  struct Blow { glm::vec2 towards; float strength, age = 0; };
  std::vector<Blow> blows_;
  uint32_t side_ = 1;
};
}
