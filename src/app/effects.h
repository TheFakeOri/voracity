#pragma once
#include <string>
#include <vector>
#include "mathx.h"
#include "render/renderer.h"
#include "sim/sim.h"
namespace vor {
struct FxStyle {
  glm::vec3 color{1}, core{1};   // linear, roughly 0..1; brightness is added where it is drawn
  float weight = 1;              // 0.7 light and quick .. 1.6 heavy
  float lift = 0;                // upward acceleration of its sparks: positive burns, negative falls
};
// Known words in the fx id pick a look ("frost_nova", "fire_slash"); anything else uses the character colour.
FxStyle styleFor(const std::string& fx, EffectKind kind, glm::vec3 characterColor);

// Everything short-lived on screen. All pools are capped: when one is full, new pieces are skipped.
class Effects {
public:
  void reset(const ArenaDef&);
  void slash(int fighter, glm::vec2 pos, glm::vec2 dir, float range, float halfAngle, const FxStyle&);
  void muzzle(glm::vec2 pos, glm::vec2 dir, const FxStyle&);
  void wallHit(glm::vec2 pos, glm::vec2 dir, const FxStyle&);
  void burst(glm::vec2 pos, float radius, const FxStyle&);
  void hit(glm::vec2 pos, glm::vec2 dir, const FxStyle&, float strength);   // strength 0..1
  void dashStart(glm::vec2 pos, glm::vec2 dir, const FxStyle&);
  void dashEnd(glm::vec2 pos, glm::vec2 dir);
  void death(glm::vec2 pos, const FxStyle&);
  void respawn(glm::vec2 pos, const FxStyle&);
  void charge(glm::vec2 pos, const FxStyle&, float dt);                     // while winding up
  void footstep(glm::vec2 pos, glm::vec2 vel);
  void smoke(glm::vec2 pos, float spread);                                  // one puff of a cloud; spread 0..1 as it grows
  void aura(glm::vec2 pos, glm::vec3 color);                                // rises around a fighter
  void update(float dt);                                                    // once per frame, before the calls below
  // Every frame for things that exist; what is not mentioned fades out.
  void anchor(int fighter, glm::vec2 pos);
  void projectile(int id, glm::vec2 pos, glm::vec2 vel, float radius, const FxStyle&, float dt, bool hasModel = false);
  void dashStreak(int fighter, glm::vec2 pos, glm::vec2 dir, const FxStyle&, float dt);
  void emit(FrameScene&) const;
private:
  struct Spark { glm::vec3 pos, vel, color; float size0, size1, life, lift, drag, stretch, age = 0; };
  struct Glow { glm::vec3 pos, color; float radius, life, age = 0; };
  struct Mark { DecalShape shape; glm::vec2 pos; float angle; glm::vec2 from, to; glm::vec4 color; float life, age = 0; };
  struct Slash { int fighter; glm::vec2 pos; float angle, range, half, side; FxStyle style; float life, age = 0; };
  struct Ribbon { int key; std::vector<glm::vec3> points; std::vector<float> ages; glm::vec3 color; float width, keep; bool alive = true, fed = true; };
  struct Shot { glm::vec3 pos, vel; float radius; FxStyle style; bool hasModel; };
  struct Ember { glm::vec3 pos, vel; float phase; };
  void spark(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float s0, float s1, float life, float lift = 0, float drag = 2, float stretch = 0);
  void glow(glm::vec3 pos, glm::vec3 color, float radius, float life);
  void mark(DecalShape, glm::vec2 pos, float angle, glm::vec2 from, glm::vec2 to, glm::vec4 color, float life);
  Ribbon* ribbon(int key, glm::vec3 color, float width, float keep);
  void addPoint(Ribbon&, glm::vec3);
  std::vector<Spark> sparks_; std::vector<Glow> glows_; std::vector<Mark> marks_; std::vector<Slash> slashes_;
  std::vector<Ribbon> ribbons_; std::vector<Shot> shots_; std::vector<Ember> embers_;
  std::vector<LightDef> lights_; std::vector<float> flameDebt_;
  glm::vec2 half_{14, 10};
  float time_ = 0, side_ = 1;
  Random rng_{0x51ed27u};
};
}
