#include "effects.h"
#include <cctype>
namespace vor {
namespace {
constexpr size_t kMaxSparks = 2200, kMaxGlows = 10, kMaxMarks = 72, kMaxSlashes = 12, kMaxRibbons = 40, kMaxRibbonPoints = 22, kEmbers = 30, kMaxPuffs = 420, kMaxStains = 36;
constexpr float kSlashSweep = 0.085f, kChest = 1.0f;
glm::vec3 unitColor(glm::vec3 c) { float m = std::max(c.x, std::max(c.y, c.z)); return m > 1e-4f ? c / m : glm::vec3(1); }
glm::vec3 whiter(glm::vec3 c, float k) { return glm::mix(c, glm::vec3(1), k); }
// Keeps a hint of the hue. Effects should read as steel, dust and embers, not as coloured light.
glm::vec3 muted(glm::vec3 c, float keep) { return glm::mix(glm::vec3(glm::dot(c, glm::vec3(.2126f, .7152f, .0722f))), c, keep); }
// Holds bright additive colours back and leaves dim ones, such as dust, as they are.
glm::vec3 held(glm::vec3 c) { return c / (1 + .55f * std::max(c.x, std::max(c.y, c.z))); }
}

FxStyle styleFor(const std::string& fx, EffectKind kind, glm::vec3 characterColor) {
  std::string id = "_" + fx;      // words are matched at their start, so "slice" is not "ice"
  for (char& c : id) c = std::isalnum(static_cast<unsigned char>(c)) ? char(std::tolower(static_cast<unsigned char>(c))) : '_';
  auto has = [&](std::initializer_list<const char*> words) {
    for (const char* w : words) if (id.find(std::string("_") + w) != std::string::npos) return true;
    return false;
  };
  FxStyle s;
  // Character colours are picked on screen (sRGB); additive light needs a deeper base or it burns out to cream.
  s.color = unitColor(glm::pow(glm::max(characterColor, glm::vec3(0)), glm::vec3(2.f)));
  switch (kind) {
    case EffectKind::MeleeCone: s.lift = -6; break;
    case EffectKind::Projectile: s.lift = 0; s.weight = .9f; break;
    case EffectKind::Dash: s.weight = .8f; break;
    case EffectKind::AreaBurst: s.lift = -4; s.weight = 1.25f; break;
    default: break;
  }
  if (has({"marrow", "bone"})) { s.color = glm::mix(s.color, glm::vec3(1.f, .74f, .42f), .55f); s.weight = 1.15f; }
  else if (has({"hollow", "star"})) { s.color = glm::mix(s.color, glm::vec3(.72f, .24f, 1.f), .5f); s.lift = 1.5f; }
  else if (has({"fire", "flame", "ember", "burn", "lava"})) { s.color = {1.f, .36f, .07f}; s.lift = 4; }
  else if (has({"frost", "ice", "snow", "chill"})) s.color = {.35f, .78f, 1.f};
  else if (has({"storm", "lightning", "thunder", "volt"})) s.color = {.45f, .6f, 1.f};
  else if (has({"shadow", "void", "dark", "hex", "curse"})) { s.color = {.58f, .2f, 1.f}; s.lift = 2; }
  else if (has({"blood", "crimson"})) s.color = {1.f, .08f, .1f};
  else if (has({"holy", "sun", "light", "gold"})) { s.color = {1.f, .78f, .3f}; s.lift = 2; }
  else if (has({"poison", "venom", "acid"})) s.color = {.35f, 1.f, .2f};
  else if (has({"sand", "stone", "earth", "quake"})) s.color = {1.f, .46f, .16f};
  else if (has({"rift"})) { s.color = {.16f, 1.f, .86f}; s.lift = 2; }
  if (has({"heavy", "hammer", "slam", "quake", "smash", "nova", "crush", "hollow"})) s.weight = 1.5f;
  else if (has({"quick", "stab", "dagger", "jab", "dart"})) s.weight = .75f;
  if (has({"bullet"})) { s.gun = id.find("awp") != std::string::npos || id.find("plumbline") != std::string::npos || id.find("last_word") != std::string::npos ? 2 : 1; s.color = {1.f, .62f, .24f}; s.weight = s.gun == 2 ? 1.3f : .7f; }
  if (has({"buckshot"})) { s.gun = 3; s.color = has({"buckshot_rage"}) ? glm::vec3(1.f, .44f, .16f) : glm::vec3(1.f, .62f, .24f); s.weight = .8f; }
  if (has({"steel"})) { s.stuff = FxStyle::Steel; s.color = {.80f, .85f, .92f}; s.weight = .9f; s.lift = -12; }
  if (has({"claw", "card", "heavy_bell", "heavy_horns", "heavy_bite", "heavy_bones"})) {      // claws, teeth, horns and the edges of cards cut
    s.stuff = FxStyle::Steel; s.color = {.84f, .77f, .66f}; s.weight = has({"heavy"}) ? 1.5f : 1.f; s.lift = -12;
  } else if (s.stuff == FxStyle::Light && kind == EffectKind::Dash && has({"roll", "leap", "wolf", "spring"})) { s.stuff = FxStyle::Dust; s.color = {.62f, .55f, .46f}; s.weight = .7f; }      // nothing but legs
  if (has({"bleed"})) { s.stuff = FxStyle::Blood; s.color = {.55f, .05f, .04f}; s.weight = .6f; }
  if (has({"dust"})) { s.stuff = FxStyle::Dust; s.color = {.62f, .53f, .42f}; }
  if (has({"crater"})) { s.stuff = FxStyle::Rubble; s.color = {1.f, .42f, .17f}; s.glowing = !has({"wolf", "regent"}); }
  // The pieces of a board are lit from inside, pale green; what they throw up is dust.
  if (has({"pawn", "piece", "squares", "marshal", "tempo", "regnant"})) { s.color = {.30f, 1.f, .62f}; s.lift = 1; s.weight = has({"regnant"}) ? 1.6f : has({"pawn_promoted", "marshal_land"}) ? 1.2f : .8f; }
  if (has({"rampart"})) { s.stuff = FxStyle::Dust; s.color = {.62f, .53f, .42f}; }
  if (has({"thimble"})) { s.color = {1.f, .56f, .20f}; s.weight = 1.2f; s.lift = -4; }
  if (has({"snag"})) { s.stuff = FxStyle::Steel; s.weight = 1.1f; s.lift = -12; }
  if (has({"spur"})) { s.stuff = FxStyle::Steel; s.color = {.84f, .77f, .66f}; s.weight = .7f; s.lift = -12; }
  if (has({"taut_full", "hole_close"})) s.weight = 1.6f;
  if (has({"thread_cut", "taut_cut"})) s.weight = 1.35f;
  if (has({"stake"})) { s.stuff = FxStyle::Dust; s.color = {.62f, .55f, .46f}; s.weight = .8f; }
  if (has({"flare"})) { s.color = {.36f, 1.f, .30f}; s.lift = 2.5f; s.weight = 1.2f; }
  if (has({"needle_red"})) s.color = {1.f, .30f, .24f};
  if (has({"needle_wire"})) s.color = {1.f, .80f, .28f};
  if (has({"needle_dead"})) s.color = {.45f, .62f, .95f};
  if (has({"core_load"})) s.color = {1.f, .46f, .16f};
  // Phase: radiation is a sour green, whatever moves things about is violet, and the pistol a cold blue.
  if (has({"canister", "critical_mass", "cloud"})) { s.color = {.34f, 1.f, .07f}; s.lift = 1; s.weight = has({"critical_mass"}) ? 1.6f : .9f; }
  if (has({"displacer", "slipstep", "portal"})) { s.color = {.56f, .16f, 1.f}; s.lift = 1; }
  if (has({"switch"})) { s.color = {.12f, .72f, 1.f}; s.lift = 0; }
  // Fulmar: hot metal and burning fuel, and one lance of light.
  if (has({"heavy_rocket", "swarm_rocket"})) { s.color = {1.f, .44f, .12f}; s.weight = has({"heavy"}) ? 1.4f : .7f; s.burns = true; }
  if (has({"splinter", "nose_round"})) { s.color = {1.f, .50f, .16f}; s.weight = .6f; }
  if (has({"sun_lance"})) { s.color = {1.f, .58f, .14f}; s.core = {1.f, .90f, .62f}; s.weight = 2; }
  // Vesna Cull: what flies and graves have in common, a green that glows by itself, and a nail.
  if (has({"vesna"})) { s.color = {.44f, 1.f, .10f}; s.core = {.92f, 1.f, .60f}; s.lift = 1; s.weight = 1.3f; }
  if (has({"vesna_sting"})) { s.stuff = FxStyle::Steel; s.color = {.92f, .72f, .36f}; s.weight = .7f; s.lift = -12; }
  // Plain steel for the sword and the axe, earth and grit for everything that moves the ground.
  if (has({"rend", "draw_slash", "ripple", "famished", "last_", "hollow_burst", "heavy_cleave", "still"})) { s.stuff = FxStyle::Steel; s.color = {.60f, .63f, .66f}; s.lift = -12; s.weight = has({"draw_slash", "last_", "heavy"}) ? 1.5f : 1.15f; }
  if (has({"quake", "boulder", "pit_slam"})) { s.stuff = FxStyle::Rubble; s.glowing = false; s.color = {.62f, .54f, .44f}; s.weight = 1.4f; s.lift = -13; }
  if (has({"hew", "heavy_charge", "stone_supper"})) { s.stuff = FxStyle::Dust; s.color = {.62f, .53f, .42f}; }
  // Sound out of brass pipes, black water, old bones.
  if (has({"reed", "march", "great_ring", "great_lance", "great_toll", "great_hum", "great_finale", "upbeat"})) { s.stuff = FxStyle::Tone; s.color = {1.f, .40f, .05f}; s.lift = 1.5f; s.weight = has({"finale", "great_lance", "march_toll"}) ? 1.5f : has({"reed_sharp"}) ? 1.2f : .8f; }
  if (has({"reed_off"})) s.color = {.52f, .43f, .33f}, s.core = {.6f, .55f, .5f}, s.weight = .4f;
  if (has({"march_fan"})) s.color = {.16f, .70f, .52f};
  if (has({"march_toll", "great_toll"})) s.color = {1.f, .16f, .05f};
  if (has({"great_lance", "great_finale"})) s.color = {1.f, .52f, .14f};
  if (has({"water_"})) { s.color = {.13f, .62f, .66f}; s.core = {.72f, .95f, .96f}; s.lift = -9; }
  if (has({"bone_note", "bone_finale"})) { s.color = {.86f, .74f, .54f}; s.lift = -14; s.weight = 1; }
  // Paradox: lamplight on brass, and the pale light behind his windows.
  if (has({"paradox"})) { s = {}; s.color = {1.f, .66f, .22f}; s.core = {1.f, .93f, .74f}; s.weight = .7f; s.lift = 0; }
  if (has({"paradox_dash", "paradox_window", "paradox_split", "paradox_still"})) { s.color = {.46f, .62f, 1.f}; s.core = {.90f, .95f, 1.f}; s.weight = 1; }
  // Aldane: worn yellow cloth, the bone of a mask, and the ink behind it. Hardly any of it is light.
  if (has({"aldane", "tatter", "script", "exit_stage", "carcosa"})) { s = {}; s.color = {.72f, .50f, .13f}; s.core = {.95f, .84f, .56f}; s.stuff = has({"tatter", "exit_stage"}) ? FxStyle::Dust : FxStyle::Light; s.weight = has({"carcosa"}) ? 1.4f : .7f; s.lift = -2; }
  if (has({"pallid"})) { s = {}; s.color = {.70f, .66f, .56f}; s.core = {1.f, .96f, .86f}; s.weight = 1; s.lift = -3; }
  // Vane: old iron, and the dust it knocks out of everything. Only the knell has something of bronze in it.
  if (has({"clapper", "ride"})) { s = {}; s.stuff = FxStyle::Steel; s.color = {.62f, .58f, .52f}; s.lift = -12; s.weight = has({"_full"}) ? 1.6f : has({"_graze"}) ? .45f : 1; }
  if (has({"anchor"})) { s = {}; s.stuff = FxStyle::Rubble; s.glowing = false; s.color = {.56f, .52f, .46f}; s.weight = 1.3f; s.lift = -13; }
  if (has({"counterweight"})) { s = {}; s.stuff = FxStyle::Dust; s.color = {.52f, .50f, .45f}; s.weight = 1.1f; }
  if (has({"death_knell"})) { s = {}; s.color = {.80f, .58f, .30f}; s.core = {1.f, .90f, .68f}; s.weight = 1.2f; s.lift = -4; }
  s.tint = s.color;
  if (s.stuff == FxStyle::Steel) s.tint = unitColor(glm::pow(glm::max(characterColor, glm::vec3(0)), glm::vec3(2.4f))) * .75f;
  if (has({"rend", "draw_slash", "ripple", "famished", "last_", "still"})) s.tint = {.95f, .24f, .06f};      // hunger glows along his sword
  if (has({"claw"})) s.tint = {.16f, .34f, .80f};
  if (has({"hollow_burst", "heavy_cleave"})) s.tint = {.80f, .44f, .14f};
  if (has({"carve", "steel_leap"})) s.tint = {.95f, .10f, .07f};
  s.color = muted(s.color, s.gun || has({"fire", "canister", "critical_mass", "cloud", "displacer", "slipstep", "portal", "switch"}) ? .85f : .75f);
    s.core = whiter(s.color, .45f);
  return s;
}

void Effects::reset(const ArenaDef& arena, const FxArt& art) {
  puffs_.clear(); stains_.clear(); art_ = art;
  sparks_.clear(); glows_.clear(); marks_.clear(); slashes_.clear(); ribbons_.clear(); shots_.clear(); fires_.clear(); tongues_.clear(); strands_.clear(); tokens_.clear(); wires_.clear(); balls_.clear(); energies_.clear();
  half_ = arena.half; lights_ = arena.lights; flameDebt_.assign(lights_.size(), 0.f), out_.assign(lights_.size(), false);
  if (embers_.empty())
    for (size_t i = 0; i < kEmbers; ++i)
      embers_.push_back({{rng_.range(-half_.x, half_.x), rng_.range(.2f, 4.5f), rng_.range(-half_.y, half_.y)},
                         {rng_.range(-.12f, .3f), rng_.range(.12f, .4f), rng_.range(-.15f, .15f)}, rng_.range(0, 20)});
}
void Effects::spark(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float s0, float s1, float life, float lift, float drag, float stretch) {
  if (detail_ < 1 && s0 < .2f && (spared_ += 1 - detail_) >= 1) { spared_ -= 1; return; }
  if (sparks_.size() < kMaxSparks) sparks_.push_back({pos, vel * near_, held(color), s0 * near_, s1 * near_, life, lift, drag, stretch * near_});
}
void Effects::puff(glm::vec3 pos, glm::vec3 vel, glm::vec3 color, float opacity, float s0, float s1, float life, float lift, float drag) {
  if (art_.smoke < 0 || puffs_.size() >= kMaxPuffs) return;
  puffs_.push_back({art_.smoke, pos, vel * near_, glm::vec4(color, opacity), s0 * near_, s1 * near_, life, lift, drag, rng_.range(0, 2 * kPi), rng_.range(-.7f, .7f)});
}
void Effects::dust(glm::vec2 pos, glm::vec2 vel, float size, float opacity) {
  puff(ground(pos, size * .35f), ground(vel, rng_.range(.1f, .55f)), glm::vec3(.56f, .46f, .345f) * rng_.range(.85f, 1.15f), opacity, size * .45f, size * rng_.range(.85f, 1.25f), rng_.range(.35f, .65f), 0, 3.2f);
}
void Effects::cut(glm::vec2 pos, glm::vec2 along, float length, float width, glm::vec3 color, float life) {
  if (strands_.size() >= 48) return;
  const float tilt = rng_.range(.1f, .4f) * (rng_.unit() < .5f ? -1.f : 1.f), high = rng_.range(.95f, 1.2f);
  strands_.push_back({ground(pos - along * length, high - tilt), ground(pos + along * length, high + tilt), color, width, 0, 1.f, life, 0, true, true});
}
void Effects::drops(glm::vec3 pos, glm::vec2 dir, int count) {
  for (int i = 0; i < count && art_.blood >= 0 && puffs_.size() < kMaxPuffs; ++i) {
    const glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-1.f, 1.f)) * rng_.range(.6f, 4.f);
    puffs_.push_back({art_.blood, pos + rng_.inSphere() * .15f, ground(v, rng_.range(.4f, 2.8f)), glm::vec4(.42f, .30f, .30f, .95f), rng_.range(.09f, .2f), .05f, rng_.range(.3f, .5f), -11, 1, rng_.range(0, 2 * kPi), 0});
  }
}
void Effects::stain(int picture, glm::vec2 pos, float size, glm::vec3 hot, glm::vec3 cold, float opacity, float cooling, float life) {
  if (picture < 0) return;
  if (stains_.size() >= kMaxStains) stains_.erase(stains_.begin());   // the oldest one is nearly gone anyway
  stains_.push_back({picture, pos, rng_.range(0, 2 * kPi), size, hot, cold, opacity, cooling, life});
}
void Effects::glow(glm::vec3 pos, glm::vec3 color, float radius, float life) {
  if (glows_.size() < kMaxGlows) { glows_.push_back({pos, color, radius, life}); return; }
  auto oldest = std::max_element(glows_.begin(), glows_.end(), [](const Glow& a, const Glow& b) { return a.age / a.life < b.age / b.life; });
  *oldest = {pos, color, radius, life};
}
void Effects::mark(DecalShape shape, glm::vec2 pos, float angle, glm::vec2 from, glm::vec2 to, glm::vec4 color, float life) {
  if (marks_.size() < kMaxMarks) marks_.push_back({shape, pos, angle, from, to, glm::vec4(held(glm::vec3(color)), color.a * .7f), life});
}

void Effects::slash(int fighter, glm::vec2 pos, glm::vec2 dir, float range, float halfAngle, const FxStyle& s, float side) {
  side_ = side ? side : -side_;
  if (slashes_.size() < kMaxSlashes) slashes_.push_back({fighter, pos, angleOf(dir), range, std::max(halfAngle, .2f), side_, s, .24f + .05f * s.weight});
  const float base = angleOf(dir);
  for (int i = 0; i < int(12 * s.weight); ++i) {           // they leave the edge the way it moves
    const float a = base + rng_.range(-halfAngle, halfAngle);
    const glm::vec2 out = dirOf(a), along = dirOf(a + side_ * kPi / 2);
    spark(ground(pos + out * range * rng_.range(.75f, 1.f), kChest + rng_.range(-.2f, .25f)), ground(out * rng_.range(.4f, 1.6f) + along * rng_.range(3.f, 8.f), rng_.range(0.f, 1.6f)),
          glm::mix(s.core, s.tint, rng_.unit()) * 2.6f, .035f, .006f, rng_.range(.12f, .3f), s.lift, 4, .045f);
  }
  glow(ground(pos + dir * range * .6f, 1.3f), glm::mix(s.color, s.tint, .5f) * 5.f * s.weight, range * 1.8f, .16f);
}
void Effects::muzzle(glm::vec2 pos, glm::vec2 dir, glm::vec2 gun, const FxStyle& s) {
  if (s.stuff == FxStyle::Steel) return;     // a knife leaves the hand without a sound
  if (s.stuff == FxStyle::Dust || s.stuff == FxStyle::Rubble) {
    for (int i = 0; i < 6; ++i) dust(pos, dirOf(angleOf(dir) + rng_.range(-.7f, .7f)) * rng_.range(1.f, 4.5f), rng_.range(.4f, .8f), .5f);
    return;
  }
  if (s.gun == 3) {
    // Two short barrels: a wide, ragged burst of fire and a cloud of powder smoke.
    const glm::vec3 at = ground(pos + dir * gun.x, gun.y);
    spark(at, ground(dir * 3.f, 0), s.color * 1.9f, .3f, .1f, .07f, 0, 0, .05f);
    spark(at, ground(dir * 2.f, 0), s.core * 1.6f, .13f, .04f, .05f, 0, 0, .05f);
    for (int i = 0; i < 7; ++i) {
      const float a = (float(i) / 6 - .5f) * .62f + rng_.range(-.05f, .05f);
      spark(at, ground(dirOf(angleOf(dir) + a) * rng_.range(6.f, 11.f), rng_.range(-.3f, .5f)), s.color * rng_.range(1.1f, 1.7f), .13f, .03f, rng_.range(.05f, .09f), 0, 0, .04f);
    }
    for (int i = 0; i < 12; ++i)
      spark(at, ground(dirOf(angleOf(dir) + rng_.range(-.42f, .42f)) * rng_.range(4.f, 13.f), rng_.range(-.6f, 1.6f)), s.color * 2.8f, .035f, .008f, rng_.range(.08f, .26f), -6, 3, .03f);
    for (int i = 0; i < 6; ++i)
      puff(at + ground(dir * float(i) * .12f), ground(dirOf(angleOf(dir) + rng_.range(-.5f, .5f)) * rng_.range(.8f, 3.6f), rng_.range(.1f, .7f)), glm::vec3(rng_.range(.5f, .66f)), .55f, .16f, rng_.range(.5f, .8f), rng_.range(.4f, .8f), .3f, 3.5f);
    glow(at, s.color * 11.f, 4.2f, .09f);
    return;
  }
  if (s.gun) {
    const float k = s.gun == 2 ? 1.7f : 1.f;
    const glm::vec3 at = ground(pos + dir * gun.x, gun.y);
    const glm::vec2 side(-dir.y, dir.x);
    spark(at, ground(dir * 6.f * k, 0), s.core * 3.6f, .16f * k, .04f, .05f, 0, 0, .05f);
    for (float a : {-.55f, .55f}) spark(at, ground((dir + side * a) * 5.f * k, 0), s.color * 3.f, .09f * k, .02f, .05f, 0, 0, .05f);
    spark(at, {}, s.core * 2.4f, .34f * k, .12f, .05f);
    for (int i = 0; i < int(5 * k); ++i)
      spark(at, ground(dirOf(angleOf(dir) + rng_.range(-.3f, .3f)) * rng_.range(5.f, 13.f), rng_.range(-.4f, 1.f)), s.color * 3.f, .035f, .008f, rng_.range(.06f, .16f), -4, 3, .03f);
    for (int i = 0; i < int(2 * k); ++i) puff(at, ground(dir * rng_.range(.4f, 1.4f), rng_.range(.2f, .7f)), glm::vec3(.55f), .22f * k, .08f * k, .34f * k, rng_.range(.25f, .5f), 0, 2);
    spark(ground(pos + dir * gun.x * .4f, gun.y - .05f), ground(side * rng_.range(1.6f, 2.6f), rng_.range(1.5f, 2.6f)), glm::vec3(1.f, .7f, .3f) * .9f, .035f, .03f, .5f, -12, .4f);   // the empty case
    glow(at, s.color * 8.f * k, 3.4f * k, .06f + .03f * float(s.gun));
    return;
  }
  for (int i = 0; i < 16; ++i) {
    glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-.6f, .6f)) * rng_.range(2.f, 8.f);
    spark(ground(pos, kChest), ground(v, rng_.range(-.5f, 1.5f)), s.color * 3.f, .1f, .01f, rng_.range(.12f, .3f), 0, 5, .05f);
  }
  spark(ground(pos, kChest), {}, s.core * 3.f, .8f, .2f, .09f);
  mark(DecalShape::Ring, pos, 0, {.2f, .1f}, {.9f, .03f}, glm::vec4(s.color * 1.2f, .55f), .22f);
  glow(ground(pos, 1.2f), s.color * 7.f, 4, .14f);
}
void Effects::wallHit(glm::vec2 pos, glm::vec2 dir, const FxStyle& s, float height) {
  const float high = height > 0 ? height : 1.15f;
  if (s.gun == 3 || s.stuff == FxStyle::Steel) {      // a pellet, or a blade that glances off
    const bool blade = !s.gun;
    for (int i = 0; i < (blade ? 9 : 2); ++i)
      spark(ground(pos - dir * .06f, high), ground(-dir * rng_.range(1.f, 6.f) + glm::vec2(-dir.y, dir.x) * rng_.range(-3.f, 3.f), rng_.range(0.f, 3.5f)), (blade ? s.core : s.color) * 2.4f, .03f, .008f, rng_.range(.1f, .3f), -12, 3, .035f);
    puff(ground(pos - dir * .1f, high), ground(-dir * rng_.range(.4f, 1.3f), rng_.range(.1f, .5f)), glm::vec3(.50f, .45f, .38f), .3f, .08f, rng_.range(.24f, .4f), rng_.range(.3f, .5f), 0, 3);
    return;
  }
  if (s.gun) {
    const float k = s.gun == 2 ? 1.8f : 1.f;
    for (int i = 0; i < int(7 * k); ++i) {
      const bool grit = i % 3 != 0;
      const glm::vec2 v = -dir * rng_.range(1.f, 6.f) + glm::vec2(-dir.y, dir.x) * rng_.range(-3.f, 3.f);
      spark(ground(pos - dir * .06f, high), ground(v, rng_.range(0.f, 3.5f)), grit ? glm::vec3(.34f, .30f, .25f) : s.color * 2.6f, grit ? .03f : .035f, grit ? .02f : .008f,
            rng_.range(.12f, .35f), -12, 3, grit ? .015f : .03f);
    }
    for (int i = 0; i < int(2 * k); ++i) puff(ground(pos - dir * .1f, high), ground(-dir * rng_.range(.4f, 1.8f) + glm::vec2(-dir.y, dir.x) * rng_.range(-.6f, .6f), rng_.range(.1f, .7f)), glm::vec3(.50f, .45f, .38f), .4f, .1f, rng_.range(.3f, .5f) * k, rng_.range(.25f, .5f), 0, 3);
    glow(ground(pos - dir * .2f, high), s.color * 2.5f * k, 1.6f, .06f);
    return;
  }
  const glm::vec2 side(-dir.y, dir.x);
  if (s.stuff != FxStyle::Dust && s.stuff != FxStyle::Rubble) {
    for (int i = 0; i < 14; ++i)
      spark(ground(pos - dir * .1f, kChest + rng_.range(-.1f, .1f)), ground(-dir * rng_.range(.5f, 5.f) + side * rng_.range(-4.5f, 4.5f), rng_.range(0.f, 5.f)), s.color * 3.f, .06f, .01f, rng_.range(.2f, .5f), -14, 3, .05f);
    spark(ground(pos, kChest), {}, glm::mix(s.color, s.core, .5f) * 2.2f, .7f, .2f, .09f);
    mark(DecalShape::Ring, pos, 0, {.15f, .12f}, {1.1f, .02f}, glm::vec4(s.color, .5f), .3f);
    glow(ground(pos - dir * .3f, 1.1f), s.color * 7.f, 4, .2f);
  }
  for (int i = 0; i < 6; ++i) puff(ground(pos - dir * .15f, kChest + rng_.range(-.5f, .3f)), ground(-dir * rng_.range(.4f, 2.6f) + side * rng_.range(-2.2f, 2.2f), rng_.range(-.2f, .8f)), glm::vec3(.56f, .46f, .345f) * rng_.range(.85f, 1.2f), .55f, .16f, rng_.range(.4f, .7f), rng_.range(.3f, .6f), 0, 3);
  for (int i = 0; i < 8; ++i) spark(ground(pos - dir * .1f, kChest), ground(-dir * rng_.range(.5f, 4.f) + side * rng_.range(-3.f, 3.f), rng_.range(.5f, 4.f)), glm::vec3(.38f, .33f, .27f), .045f, .02f, rng_.range(.3f, .6f), -13, 1.5f, .02f);
}
void Effects::burst(glm::vec2 pos, float radius, const FxStyle& s) {
  if (s.stuff == FxStyle::Dust || s.stuff == FxStyle::Rubble) {
    const bool rubble = s.stuff == FxStyle::Rubble;
    const glm::vec3 earth(.56f, .46f, .345f);
    mark(DecalShape::Ring, pos, 0, {radius * .3f, radius * .2f}, {radius, .05f}, glm::vec4(glm::vec3(.62f, .55f, .45f), .8f), .3f);
    for (int i = 0, n = int(radius * (rubble ? 15 : 10)); i < n; ++i) {
      const glm::vec2 d = dirOf(float(i) / float(n) * 2 * kPi + rng_.range(-.15f, .15f));
      const bool high = i % 3 == 0;                       // some of it goes up, most of it rolls away along the ground
      puff(ground(pos + d * radius * rng_.range(.1f, .45f), rng_.range(.08f, .3f)), ground(d * radius * (high ? rng_.range(.5f, 1.4f) : rng_.range(2.2f, 4.4f)), high ? rng_.range(1.2f, 2.8f) : rng_.range(.05f, .4f)), earth * rng_.range(.62f, 1.18f), rng_.range(.5f, .85f), rng_.range(.14f, .3f), rng_.range(.4f, 1.05f), rng_.range(.4f, .95f), high ? -2.f : 0.f, 3.6f);
    }
    if (rubble) for (int i = 0; i < 12; ++i) {            // clods, big enough to follow with the eye
      const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
      spark(ground(pos + d * radius * .3f, .2f), ground(d * radius * rng_.range(.8f, 2.2f), rng_.range(3.f, 6.5f)), earth * rng_.range(.2f, .45f), rng_.range(.07f, .13f), .05f, rng_.range(.5f, .9f), -14, .8f, .006f);
    }
    for (int i = 0; i < (rubble ? 34 : 12); ++i) {      // grit, and hot splinters where the ground breaks
      const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
      const bool hot = rubble && s.glowing && i % 2 == 0;
      spark(ground(pos + d * radius * .25f, .15f), ground(d * radius * rng_.range(1.2f, 3.4f), rng_.range(1.5f, 5.f)), hot ? s.color * 2.2f : earth * .8f, hot ? .045f : .05f, .012f, rng_.range(.3f, .7f), -13, 1.5f, .03f);
    }
    if (rubble) {
      const glm::vec3 cold = s.glowing ? glm::vec3(.05f, .035f, .03f) : glm::vec3(.026f, .042f, .046f);      // the picture itself is reddish
      stain(art_.crater, pos, radius * 1.25f, s.glowing ? glm::vec3(1.5f, .62f, .34f) : cold, cold, .9f, 1.3f, 6);
      if (s.glowing) glow(ground(pos, 1.1f), s.color * 9.f, radius * 2.4f, .3f);
    }
    return;
  }
  mark(DecalShape::Ring, pos, 0, {radius * .25f, radius * .22f}, {radius, .05f}, glm::vec4(s.color * 2.2f, .95f), .36f);
  mark(DecalShape::Ring, pos, 0, {radius * .1f, radius * .1f}, {radius * .75f, .03f}, glm::vec4(s.core * 1.5f, .6f), .26f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(s.color * 1.1f, .55f), .5f);
  int n = std::min(70, int(26 * radius * s.weight));
  for (int i = 0; i < n; ++i) {
    glm::vec2 d = dirOf(float(i) / float(n) * 2 * kPi + rng_.range(-.1f, .1f));
    float v = radius * rng_.range(2.2f, 4.6f);
    spark(ground(pos + d * radius * .2f, rng_.range(.15f, .6f)), ground(d * v, rng_.range(.5f, 4.5f)), s.color * 3.2f, .13f, .01f,
          rng_.range(.25f, .55f), s.lift - 3, 4, .06f);
  }
  for (int i = 0; i < 14; ++i) {
    glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * radius * rng_.range(.1f, .8f), .1f), ground(d * .4f, rng_.range(2.f, 5.f)), s.color * 1.2f, .22f, .02f, rng_.range(.25f, .5f), 0, 2, .08f);
  }
  spark(ground(pos, .7f), {}, s.core * 1.1f, radius * .7f, radius * .3f, .1f);
  glow(ground(pos, 1.6f), s.color * 8.f * s.weight, radius * 2.8f, .3f);
}
void Effects::spread(glm::vec2 pos, float reach, const FxStyle& s) {
  for (int i = 0; i < 18; ++i) {
    const glm::vec2 d = dirOf(float(i % 8) * kPi / 4 + kPi / 4 + rng_.range(-.1f, .1f));
    spark(ground(pos + d * .4f, .06f), ground(d * rng_.range(1.2f, 2.6f) * reach, rng_.range(0.f, .5f)), s.color * 1.5f, .06f, .012f, rng_.range(.3f, .6f), .4f, 2.4f, .05f);
  }
  glow(ground(pos, .7f), s.color * 5.f, reach * 1.3f, .45f);
}
void Effects::shatter(glm::vec2 pos, const FxStyle& s) {
  for (int i = 0; i < 16; ++i) {
    const glm::vec2 at(rng_.range(-.5f, .5f), rng_.range(-.5f, .5f));
    spark(ground(pos + at, .05f), ground(at * 1.6f, rng_.range(1.4f, 4.2f)), s.color * 2.2f, .07f, .012f, rng_.range(.25f, .55f), -5, 1.6f, .04f);
  }
  glow(ground(pos, .5f), s.color * 7.f, 2.6f, .22f);
}
void Effects::explosion(glm::vec2 pos, float radius) {
  const glm::vec3 hot(1.f, .42f, .1f), white(1.f, .82f, .5f);
  for (int i = 0; i < 90; ++i) {
    glm::vec3 d = rng_.inSphere();
    d.y = std::abs(d.y) * .8f + .1f;
    spark(ground(pos, .3f) + d * .2f, d * radius * rng_.range(2.5f, 7.f), (i % 3 ? hot : white) * 3.4f, .12f, .015f, rng_.range(.2f, .6f), -9, 3, .05f);
  }
  for (int i = 0; i < 14; ++i) {    // rolling fireball
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(0.f, 1.f);
    spark(ground(pos + d * .4f, rng_.range(.2f, .8f)), ground(d * radius * 2.4f, rng_.range(.8f, 2.6f)), glm::mix(hot, white, rng_.unit() * .5f) * rng_.range(.7f, 1.5f), .5f, .95f, rng_.range(.12f, .3f), 1, 5);
  }
  for (int i = 0; i < 16; ++i) {    // then smoke, dark in the middle and dusty outside
    const float far = float(i) / 16;
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * radius * .5f * far, rng_.range(.2f, .9f)), ground(d * radius * (.6f + 1.8f * far), rng_.range(.4f, 1.8f) * (1.3f - far)), glm::mix(glm::vec3(.13f, .115f, .10f), glm::vec3(.46f, .40f, .33f), far), .75f, .35f, rng_.range(.8f, 1.35f), rng_.range(.6f, 1.25f), .4f, 2.6f);
  }
  stain(art_.smoke, pos, radius * 1.05f, glm::vec3(1.1f, .42f, .16f), glm::vec3(.035f, .030f, .026f), .72f, .5f, 8);      // soot
  spark(ground(pos, .8f), {}, white * 2.6f, radius * .9f, radius * .4f, .07f);
  mark(DecalShape::Ring, pos, 0, {radius * .2f, radius * .2f}, {radius, .05f}, glm::vec4(hot * 2.f, .95f), .26f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(hot * .8f, .5f), .7f);
  glow(ground(pos, 1.5f), hot * 24.f, radius * 4.2f, .32f);
}
void Effects::flash(glm::vec2 pos) {
  const glm::vec3 c(.9f, .95f, 1.f);
  for (int i = 0; i < 50; ++i) spark(ground(pos, .5f), rng_.inSphere() * rng_.range(5.f, 16.f), c * 4.f, .06f, .01f, rng_.range(.08f, .3f), -3, 4, .05f);
  for (int i = 0; i < 8; ++i) puff(ground(pos, .4f), rng_.inSphere() * 1.6f, glm::vec3(.72f), .35f, .2f, .8f, rng_.range(.5f, 1.f), .3f, 2);
  spark(ground(pos, .7f), {}, c * 6.f, 2.2f, .6f, .12f);
  mark(DecalShape::Ring, pos, 0, {.4f, .3f}, {6.f, .03f}, glm::vec4(c * 1.5f, .5f), .22f);
  glow(ground(pos, 1.6f), c * 45.f, 13, .26f);
}
void Effects::ignite(glm::vec2 pos, float radius) {
  const glm::vec3 hot(1.f, .4f, .08f);
  for (int i = 0; i < 46; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos, .3f), ground(d * radius * rng_.range(.8f, 3.4f), rng_.range(.8f, 4.f)), hot * 3.f, .13f, .02f, rng_.range(.2f, .5f), -8, 2.5f, .05f);
  }
  for (int i = 0; i < 12; ++i) spark(ground(pos, .7f), ground(dirOf(rng_.range(0, 2 * kPi)) * 4.f, rng_.range(1.f, 4.f)), glm::vec3(.35f, .6f, .4f), .04f, .02f, .5f, -14, 1);   // glass
  mark(DecalShape::Ring, pos, 0, {.2f, .2f}, {radius, .06f}, glm::vec4(hot * 2.f, .9f), .3f);
  glow(ground(pos, 1.2f), hot * 14.f, radius * 3, .25f);
}
void Effects::leap(glm::vec2 pos, glm::vec2 dir, int hops) {
  for (int i = 0; i < 4 + hops / 2; ++i) dust(pos, -dir * rng_.range(.5f, 2.9f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.4f, 1.8f), rng_.range(.3f, .55f), .4f);
  if (hops > 0) mark(DecalShape::Ring, pos, 0, {.35f, .1f}, {.8f + .12f * float(hops), .025f}, glm::vec4(glm::vec3(.45f, 1.f, .55f) * (1.f + .15f * float(hops)), .7f), .3f);
}
void Effects::hit(glm::vec2 pos, glm::vec2 dir, const FxStyle& s, float strength) {
  const glm::vec2 side(-dir.y, dir.x);
  if (s.gun == 3 || s.stuff == FxStyle::Blood || s.stuff == FxStyle::Steel) {      // flesh, not magic
    const bool blade = s.stuff == FxStyle::Steel, pellet = s.gun == 3;
    drops(ground(pos, 1.1f), dir, blade ? 7 + int(6 * strength) : pellet ? 1 : 3);
    if (blade || rng_.unit() < (pellet ? .13f : .5f))
      stain(art_.blood, pos + dir * rng_.range(.1f, .8f) + dirOf(rng_.range(0, 2 * kPi)) * .25f, blade ? rng_.range(.5f, .75f) : rng_.range(.28f, .46f), glm::vec3(.55f, .30f, .30f), glm::vec3(.17f, .11f, .11f), .8f, 2.f, 7);
    if (s.stuff == FxStyle::Blood) return;
    for (int i = 0; i < (blade ? 12 : 3); ++i)
      spark(ground(pos, kChest + rng_.range(-.2f, .3f)), ground(dirOf(angleOf(dir) + rng_.range(-.8f, .8f)) * rng_.range(2.f, 9.f), rng_.range(-.5f, 3.f)), (i % 2 ? s.tint : s.core) * 2.8f, .04f, .008f, rng_.range(.1f, .25f), -12, 4, .05f);
    if (!blade) return;
    cut(pos, dirOf(angleOf(side) + rng_.range(-.5f, .5f)), .75f + .6f * strength, .035f + .035f * strength, s.color * 1.4f, .13f + .06f * strength);
    glow(ground(pos, 1.4f), glm::mix(s.color, s.tint, .5f) * (4.f + 4.f * strength), 2.8f + strength, .12f);
    return;
  }
  if (s.gun) {                                                    // a bullet: small, quick and dirty, because the next one is on its way
    drops(ground(pos, 1.15f), dir, 2 + int(5 * strength));
    if (rng_.unit() < .25f + strength) stain(art_.blood, pos + dir * rng_.range(.2f, .9f) + side * rng_.range(-.2f, .2f), rng_.range(.24f, .36f) + .2f * strength, glm::vec3(.55f, .30f, .30f), glm::vec3(.17f, .11f, .11f), .8f, 2.f, 6);
    for (int i = 0; i < 6 + int(10 * strength); ++i)
      spark(ground(pos, 1.15f + rng_.range(-.12f, .12f)), ground(dirOf(angleOf(dir) + rng_.range(-.7f, .7f)) * rng_.range(3.f, 10.f), rng_.range(-.5f, 2.6f)), (i % 3 ? s.color : s.core) * 2.8f, .035f, .008f, rng_.range(.07f, .2f), -12, 4, .045f);
    spark(ground(pos, 1.15f), {}, s.core * 1.7f, .2f + .4f * strength, .06f, .05f);
    glow(ground(pos, 1.4f), s.color * (2.5f + 7.f * strength), 2.2f + 1.5f * strength, .08f);
    return;
  }
  if (s.stuff == FxStyle::Dust || s.stuff == FxStyle::Rubble) {      // stone, or a body thrown against something
    for (int i = 0; i < 5 + int(5 * strength); ++i) dust(pos + dirOf(rng_.range(0, 2 * kPi)) * .25f, dir * rng_.range(.5f, 3.f) + side * rng_.range(-1.6f, 1.6f), rng_.range(.5f, .9f), .6f);
    for (int i = 0; i < 10 + int(10 * strength); ++i)
      spark(ground(pos, rng_.range(.4f, 1.3f)), ground(dirOf(angleOf(dir) + rng_.range(-1.1f, 1.1f)) * rng_.range(1.5f, 7.f), rng_.range(.5f, 4.f)), glm::vec3(.40f, .35f, .29f) * rng_.range(.7f, 1.3f), rng_.range(.03f, .08f), .02f, rng_.range(.25f, .55f), -13, 1.5f, .025f);
    spark(ground(pos, 1.1f), {}, glm::vec3(1.f, .84f, .62f) * 1.5f, .4f + .5f * strength, .12f, .06f);
    glow(ground(pos, 1.4f), glm::vec3(1.f, .75f, .48f) * (3.f + 5.f * strength), 3.f, .1f);
    return;
  }
  int n = 12 + int(26 * strength);
  for (int i = 0; i < n; ++i) {
    glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-.9f, .9f)) * rng_.range(2.f, 7.f + 7.f * strength);
    spark(ground(pos, kChest + rng_.range(-.2f, .3f)), ground(v, rng_.range(-.5f, 4.f)), (i % 4 ? s.color : s.core) * 3.4f, .07f, .01f, rng_.range(.15f, .4f), -12, 4, .06f);
  }
  spark(ground(pos, 1.1f), {}, glm::mix(s.color, s.core, .5f) * 1.8f, .45f + .5f * strength, .15f, .08f);
  // A bright cross-streak reads as the point of contact.
  for (float k : {-1.f, 1.f}) spark(ground(pos, 1.1f), ground(side * k * 7.f, k * 2.f), glm::mix(s.color, s.core, .4f) * 3.f, .07f, .015f, .11f, 0, 6, .07f);
  glow(ground(pos, 1.4f), s.color * (6.f + 9.f * strength), 3.5f + 2 * strength, .18f);
}
void Effects::dashStart(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 8; ++i) dust(pos, -dir * rng_.range(.7f, 4.9f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.4f, 2.5f), rng_.range(.4f, .75f), .45f);
  if (s.stuff == FxStyle::Dust) return;
  mark(DecalShape::Ring, pos, 0, {.3f, .1f}, {1.15f, .02f}, glm::vec4(s.color, .5f), .28f);
  glow(ground(pos, .8f), s.color * 4.f, 3, .15f);
}
void Effects::dashEnd(glm::vec2 pos, glm::vec2 dir) {
  for (int i = 0; i < 5; ++i) dust(pos, dir * rng_.range(.7f, 3.8f) + dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.3f, 1.8f), rng_.range(.35f, .65f), .42f);
}
void Effects::death(glm::vec2 pos, const FxStyle& s) {
  for (int i = 0; i < 46; ++i) {                    // the blow, thin and very fast
    glm::vec3 d = rng_.inSphere();
    d.y = std::abs(d.y);
    spark(ground(pos, 1.f) + d * .2f, d * rng_.range(5.f, 15.f) + glm::vec3(0, 1.f, 0), (i % 3 ? s.color : s.core) * 3.f, .05f, .008f, rng_.range(.15f, .5f), -9, 4.5f, .05f);
  }
  for (int i = 0; i < 18; ++i) {                    // what leaves the body, slowly and straight up
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.05f, .55f);
    spark(ground(pos + d, rng_.range(.1f, 1.1f)), {d.x * .3f, rng_.range(.9f, 2.6f), d.y * .3f}, s.color * rng_.range(1.2f, 2.2f), .035f, .006f, rng_.range(.8f, 1.7f), .5f, .7f, .16f);
  }
  drops(ground(pos, 1.1f), dirOf(rng_.range(0, 2 * kPi)), 12);
  stain(art_.blood, pos, .95f, glm::vec3(.50f, .26f, .26f), glm::vec3(.15f, .10f, .10f), .85f, 2.f, 9);
  for (int i = 0; i < 9; ++i) { const glm::vec2 d = dirOf(float(i) / 9 * 2 * kPi + rng_.range(-.2f, .2f)); dust(pos + d * .3f, d * rng_.range(1.8f, 3.6f), rng_.range(.45f, .8f), .5f); }
  mark(DecalShape::Ring, pos, 0, {.3f, .16f}, {2.7f, .02f}, glm::vec4(s.color * 1.8f, .9f), .38f);
  spark(ground(pos, 1), {}, s.core * 1.7f, 1.15f, .3f, .1f);
  glow(ground(pos, 1.5f), s.color * 11.f, 7, .4f);
}
void Effects::respawn(glm::vec2 pos, const FxStyle& s) {
  for (int i = 0; i < 40; ++i) {
    glm::vec2 d = dirOf(float(i) / 40.f * 2 * kPi);
    spark(ground(pos + d * .75f, .05f), ground(glm::vec2(-d.y, d.x) * 1.4f, rng_.range(1.5f, 4.5f)), s.color * 2.2f, .1f, .01f, rng_.range(.4f, .8f), 0, 1.5f, .08f);
  }
  mark(DecalShape::Ring, pos, 0, {1.8f, .04f}, {.5f, .12f}, glm::vec4(s.color * 1.6f, .8f), .4f);
  glow(ground(pos, 1.4f), s.color * 8.f, 5, .4f);
}
void Effects::roar(glm::vec2 pos) {
  const glm::vec3 ember(1.f, .40f, .15f);
  for (int i = 0; i < 16; ++i) {
    const glm::vec2 d = dirOf(float(i) / 16 * 2 * kPi + rng_.range(-.2f, .2f));
    puff(ground(pos + d * .35f, .12f), ground(d * rng_.range(2.f, 5.f), rng_.range(.1f, .6f)), glm::vec3(.58f, .50f, .41f), .7f, .25f, rng_.range(.5f, .8f), rng_.range(.45f, .8f), 0, 3.4f);
  }
  for (int i = 0; i < 30; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(.2f, .6f), rng_.range(.1f, 1.5f)), ground(d * rng_.range(.3f, 2.2f), rng_.range(1.2f, 4.f)), ember * 2.2f, .04f, .01f, rng_.range(.4f, .9f), .5f, 1.6f, .02f);
  }
  mark(DecalShape::Ring, pos, 0, {.5f, .3f}, {2.1f, .04f}, glm::vec4(glm::vec3(.66f, .30f, .16f), .7f), .35f);
  glow(ground(pos, 1.4f), ember * 9.f, 4.5f, .4f);
}
void Effects::calm(glm::vec2 pos) {
  for (int i = 0; i < 8; ++i)
    puff(ground(pos, rng_.range(.8f, 1.6f)) + rng_.inSphere() * .25f, {rng_.range(-.3f, .3f), rng_.range(.5f, 1.1f), rng_.range(-.3f, .3f)}, glm::vec3(.40f), .22f, .14f, .5f, rng_.range(.6f, 1.f), 0, 1);
}
void Effects::shells(glm::vec2 pos, glm::vec2 dir, float height, int count) {
  const glm::vec2 side(-dir.y, dir.x);
  for (int i = 0; i < count; ++i)
    spark(ground(pos + dir * .5f + side * (float(i) - .5f) * .1f, height - .1f), ground(side * rng_.range(1.2f, 2.2f) - dir * rng_.range(.3f, 1.2f), rng_.range(1.8f, 2.8f)), glm::vec3(1.f, .30f, .16f) * .8f, .045f, .04f, .7f, -12, .4f, .012f);
  for (int i = 0; i < 3; ++i) puff(ground(pos + dir * .5f, height), ground(dir * .3f, rng_.range(.3f, .7f)), glm::vec3(.45f), .25f, .08f, .3f, .5f, 0, 2);
}
void Effects::rage(glm::vec2 pos, float strength, float dt) {
  if (rng_.unit() < dt * 16.f * strength) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(.2f, .55f);
    spark(ground(pos + d, rng_.range(.2f, 1.6f)), {rng_.range(-.25f, .25f), rng_.range(.7f, 1.7f), rng_.range(-.25f, .25f)}, glm::vec3(1.f, .40f, .15f) * 1.8f, .03f, .008f, rng_.range(.5f, 1.f), .4f, .6f);
  }
  fires_.push_back({ground(pos, 1.3f), 2.8f, glm::vec3(1.7f, .46f, .18f) * (strength * (.85f + .15f * wobble(time_ * 5, 1.7f)))});
}
void Effects::charge(glm::vec2 pos, const FxStyle& s, float dt) {
  if (rng_.unit() > dt * 55.f) return;
  glm::vec3 d = rng_.inSphere() * 1.1f, c = ground(pos, 1.1f);
  spark(c + d, -d * 4.5f, s.color * 2.4f, .02f, .1f, .2f, 0, 0, .04f);
}
void Effects::footstep(glm::vec2 pos, glm::vec2 vel) {
  dust(pos, -vel * .12f + dirOf(rng_.range(0, 2 * kPi)) * .3f, .34f, .28f);
}
void Effects::smoke(glm::vec2 pos, float spread) {
  const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
  const float shade = rng_.range(.46f, .66f);
  puff(ground(pos + d * spread * .82f * std::sqrt(rng_.unit()), rng_.range(.25f, 1.5f)), ground(d * rng_.range(.1f, .5f), rng_.range(.05f, .3f)), glm::vec3(shade, shade * 1.01f, shade * 1.03f), .85f, .6f, rng_.range(1.1f, 1.5f), rng_.range(1.3f, 2.1f), .04f, 1);
}
void Effects::flare(glm::vec3 pos, glm::vec3 color, float strength, float dt) {
  const glm::vec3 c = muted(unitColor(color), .9f);
  for (float n = dt * 95 * strength + rng_.unit(); n >= 1; n -= 1)
    spark(pos + rng_.inSphere() * .03f, {rng_.range(-1.f, 1.f), rng_.range(1.2f, 3.4f), rng_.range(-1.f, 1.f)}, whiter(c, .35f) * 3.f, .035f, .006f, rng_.range(.12f, .42f), -7, 1.5f, .04f);
  if (rng_.unit() < dt * 13 * strength)
    puff(pos + glm::vec3(rng_.range(-.06f, .06f), .12f, rng_.range(-.06f, .06f)), {rng_.range(-.1f, .22f), rng_.range(1.1f, 1.7f), rng_.range(-.12f, .12f)}, glm::mix(c, glm::vec3(.6f), .25f) * .85f, .55f, .16f, rng_.range(1.0f, 1.5f), rng_.range(1.8f, 2.8f), .25f, .35f);
  const float beat = .86f + .14f * wobble(time_ * 31, pos.x);
  fires_.push_back({pos + glm::vec3(0, .35f, 0), 6.5f, c * (7.f * strength * beat)});
}
void Effects::aura(glm::vec2 pos, glm::vec3 color) {
  const glm::vec3 c = muted(unitColor(color), .75f);
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * rng_.range(.35f, .7f), rng_.range(.1f, 1.f)), ground(glm::vec2(-d.y, d.x) * .5f, rng_.range(.8f, 2.2f)), c * 1.3f, .045f, .01f, rng_.range(.4f, .9f), 0, 1.5f, .04f);
  }
  mark(DecalShape::Ring, pos, 0, {.4f, .08f}, {1.2f, .03f}, glm::vec4(c * .7f, .7f), .45f);
  glow(ground(pos, 1.3f), c * 4.f, 3.4f, .4f);
}
void Effects::madness(glm::vec2 pos, glm::vec3 color, float strength) {
  const glm::vec3 c = muted(unitColor(color), .8f);
  for (int i = 0, n = int(10 + 16 * strength); i < n; ++i) {                  // ink that rises and turns about the head, and a few threads in it
    const float a = rng_.range(0, 2 * kPi);
    const glm::vec2 d = dirOf(a);
    puff(ground(pos + d * rng_.range(.15f, .5f), rng_.range(.9f, 1.8f)), ground(glm::vec2(-d.y, d.x) * rng_.range(.5f, 1.3f), rng_.range(.3f, 1.1f)), glm::vec3(.16f, .13f, .08f), .55f, .10f, rng_.range(.22f, .42f), rng_.range(.45f, .95f), .3f);
    if (i % 3 == 0) spark(ground(pos + d * .45f, rng_.range(.8f, 1.7f)), ground(glm::vec2(-d.y, d.x) * 1.4f, rng_.range(.6f, 1.6f)), c * 1.1f, .04f, .01f, rng_.range(.4f, .8f), 0, 1.5f, .05f);
  }
  mark(DecalShape::Ring, pos, 0, {.5f, .10f}, {1.1f + .9f * strength, .03f}, glm::vec4(c * .8f, .75f), .5f);
}
void Effects::sinks(glm::vec2 pos, glm::vec3 cloth) {
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * rng_.range(0.f, .35f), rng_.range(.2f, 1.7f)), ground(d * rng_.range(.2f, 1.1f), rng_.range(-1.2f, .2f)), cloth * rng_.range(.55f, 1.05f), .85f, rng_.range(.10f, .18f), rng_.range(.16f, .30f), rng_.range(.35f, .8f), -1.6f);
  }
  thud(pos, .5f);
}
void Effects::thud(glm::vec2 pos, float radius) {
  for (int i = 0, n = 6 + int(radius * 6); i < n; ++i) {
    const glm::vec2 d = dirOf(float(i) / float(n) * 2 * kPi + rng_.range(-.2f, .2f));
    puff(ground(pos + d * radius * .8f, .1f), ground(d * rng_.range(.5f, 1.6f), rng_.range(.05f, .4f)), glm::vec3(.52f, .46f, .38f) * rng_.range(.9f, 1.2f), .55f, .16f, rng_.range(.36f, .6f), rng_.range(.35f, .65f), 0, 3);
  }
}
void Effects::rubble(glm::vec2 pos, glm::vec2 along, float half, glm::vec3 color) {
  const glm::vec2 across(-along.y, along.x);
  for (int i = 0; i < int(12 + half * 14); ++i) {
    const glm::vec2 at = pos + along * rng_.range(-half, half) + across * rng_.range(-.1f, .1f), v = across * rng_.range(-3.2f, 3.2f) + along * rng_.range(-1.f, 1.f);
    if (i % 3 == 0) puff(ground(at, rng_.range(.1f, 1.4f)), ground(v * .4f, rng_.range(.1f, .7f)), glm::vec3(.54f, .48f, .41f) * rng_.range(.9f, 1.2f), .75f, .3f, rng_.range(.6f, 1.f), rng_.range(.5f, .9f), 0, 3);
    else spark(ground(at, rng_.range(.2f, 1.9f)), ground(v, rng_.range(.5f, 3.6f)), color * rng_.range(.5f, 1.f), rng_.range(.05f, .11f), .03f, rng_.range(.45f, .9f), -13, 1, .02f);
  }
}
void Effects::lit(size_t light, bool on) { if (light < out_.size()) out_[light] = !on; }
void Effects::landed(glm::vec3 pos, float size) {
  for (int i = 0; i < 3; ++i) dust({pos.x, pos.z}, dirOf(rng_.range(-kPi, kPi)) * rng_.range(.3f, 1.f), size * rng_.range(1.2f, 2.f), .4f);
}
void Effects::crumble(const Wall& w, Stuff stuff, glm::vec2 dir, float force, float share) {
  const bool wood = stuff == Stuff::Wood, iron = stuff == Stuff::Iron;
  const glm::vec3 chip = wood ? glm::vec3(.36f, .25f, .15f) : iron ? glm::vec3(.30f, .30f, .32f) : stuff == Stuff::Bone ? glm::vec3(.60f, .55f, .44f) : glm::vec3(.40f, .38f, .34f);
  const glm::vec3 haze = wood ? glm::vec3(.42f, .35f, .27f) : glm::vec3(.50f, .47f, .42f);
  const glm::vec2 half = w.circle ? glm::vec2(w.half.x) : w.half, x(std::cos(w.angle), -std::sin(w.angle)), z(std::sin(w.angle), std::cos(w.angle));
  const float high = std::min(w.height, 3.5f), size = std::clamp(half.x * half.y * high * 2.5f + .4f, .4f, 3.f);
  const auto inside = [&] { return w.center + x * rng_.range(-half.x, half.x) + z * rng_.range(-half.y, half.y); };
  for (int i = 0, n = int((10 + 16 * size) * share); i < n; ++i) {
    const glm::vec2 v = dir * rng_.range(.5f, 5.f) * force + dirOf(rng_.range(-kPi, kPi)) * rng_.range(.3f, 2.f);
    spark(ground(inside(), rng_.range(.2f, high)), ground(v, rng_.range(.3f, 1.5f + 3 * force)), chip * rng_.range(.6f, 1.15f), rng_.range(.035f, .10f), .03f, rng_.range(.5f, 1.1f), -13, .8f, wood ? .05f : .01f);
  }
  for (int i = 0, n = int((iron ? 3 : wood ? 5 : 9) * size * share + 1); i < n; ++i) {      // what hangs in the air for a moment after a wall came down
    const glm::vec2 v = dir * rng_.range(.1f, 1.8f) * force + dirOf(rng_.range(-kPi, kPi)) * rng_.range(.1f, .7f);
    puff(ground(inside(), rng_.range(.1f, high * .8f)), ground(v, rng_.range(-.1f, .35f)), haze * rng_.range(.8f, 1.1f), wood ? .30f : .48f, rng_.range(.35f, .7f), rng_.range(1.f, 1.9f), rng_.range(.7f, 1.7f), 0, 1.6f);
  }
}
void Effects::coins(glm::vec2 pos, int count) {
  for (int i = 0; i < count; ++i) {
    const glm::vec2 out = dirOf(rng_.range(-kPi, kPi));
    spark(ground(pos + out * .15f, rng_.range(.3f, .6f)), ground(out * rng_.range(.6f, 2.2f), rng_.range(2.6f, 4.6f)), glm::vec3(.86f, .62f, .26f) * rng_.range(.8f, 1.25f), rng_.range(.07f, .10f), .06f, rng_.range(.55f, .85f), -13, 1, .02f);
  }
}
void Effects::snapshot(glm::vec2 pos, float radius) {
  const glm::vec3 c(1.f, .93f, .80f);
  spark(ground(pos, .45f), {}, c * 3.f, .7f, .2f, .08f);
  mark(DecalShape::Disc, pos, 0, {radius, 0}, {radius, 0}, glm::vec4(c * .7f, .6f), .3f);
  mark(DecalShape::Ring, pos, 0, {radius * .6f, .1f}, {radius, .05f}, glm::vec4(c * .9f, .7f), .4f);
  glow(ground(pos, 1.1f), c * 34.f, radius * 2.2f, .2f);
}
void Effects::anchor(int fighter, glm::vec2 pos) { for (Slash& s : slashes_) if (s.fighter == fighter) s.pos = pos; }

Effects::Ribbon* Effects::ribbon(int key, glm::vec3 color, float width, float keep) {
  for (Ribbon& r : ribbons_) if (r.key == key && r.alive) return &r;
  if (ribbons_.size() >= kMaxRibbons) return nullptr;
  Ribbon r{};
  r.key = key; r.color = color; r.width = width; r.keep = keep;
  ribbons_.push_back(std::move(r));
  return &ribbons_.back();
}
void Effects::addPoint(Ribbon& r, glm::vec3 p) {
  r.fed = true;
  // The newest point rides along with its owner; it is only committed once far enough from the previous one.
  if (r.points.size() >= 2 && glm::distance(r.points[r.points.size() - 2], p) < .14f) { r.points.back() = p; r.ages.back() = 0; return; }
  if (r.points.size() >= kMaxRibbonPoints) { r.points.erase(r.points.begin()); r.ages.erase(r.ages.begin()); }
  r.points.push_back(p); r.ages.push_back(0);
}
void Effects::projectile(int id, glm::vec2 pos, glm::vec2 vel, float radius, float height, const FxStyle& s, float dt, bool model, float climb) {
  glm::vec3 p = ground(pos, kChest);
  if (model && s.burns) {                      // fire at its tail, and a line of smoke that shows where it came from
    const glm::vec3 way = ground(glm::normalize(vel + glm::vec2(0, 1e-5f))), tail = p - way * (.10f + radius * 1.35f);
    const float big = std::min(1.f, radius / .28f), flicker = .8f + .2f * std::sin(time_ * 61 + float(id) * 1.7f);
    if (Ribbon* r = ribbon(id * 8 + 1, s.color * .9f, .11f * big, .10f)) addPoint(*r, tail);
    if (Ribbon* r = ribbon(id * 8 + 2, s.core * 1.2f, .05f * big, .05f)) addPoint(*r, tail);
    if (fires_.size() < 40) fires_.push_back({tail, 1.6f + 1.8f * big, s.color * (5.f * big * flicker)});
    for (float n = dt * (45.f + 45.f * big); n > 0; n -= 1) if (n >= 1 || rng_.unit() < n)
      spark(tail + rng_.inSphere() * .05f, way * -rng_.range(1.f, 4.5f) + rng_.inSphere() * .7f, s.color * 2.8f, .05f * big + .015f, .01f, rng_.range(.10f, .28f), 0, 2, .03f);
    for (float n = dt * (22.f + 26.f * big); n > 0; n -= 1) if (n >= 1 || rng_.unit() < n)
      puff(tail - way * rng_.range(0.f, .3f), way * -rng_.range(.1f, .8f) + rng_.inSphere() * .22f, glm::vec3(.40f, .39f, .38f) * rng_.range(.7f, 1.15f), .34f, .08f + .06f * big, .22f + .30f * big, rng_.range(.45f, .95f));
    return;
  }
  if (model) {
    if (Ribbon* r = ribbon(id * 8 + 1, s.color * .18f, radius * .5f, .13f)) addPoint(*r, p);
    return;
  }
  if (s.gun) {
    p.y = height;
    if (shots_.size() < 32) shots_.push_back({p, ground(vel, climb), radius, s});
    if (Ribbon* r = ribbon(id * 8 + 1, s.color * (s.gun == 2 ? .9f : .7f), s.gun == 2 ? .085f : s.gun == 3 ? .022f : .035f, s.gun == 2 ? .45f : .07f)) addPoint(*r, p);
    return;
  }
  if (s.stuff == FxStyle::Rubble) {            // the ground breaks open along its way
    for (float n = dt * 95.f; n > 0; n -= 1) {
      if (n < 1 && rng_.unit() > n) break;
      const glm::vec2 at = pos + glm::vec2(rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f)) * radius * .9f;
      if (rng_.unit() < .45f) puff(ground(at, .1f), ground(vel * rng_.range(.02f, .12f), rng_.range(.5f, 1.8f)), glm::vec3(.56f, .46f, .345f) * rng_.range(.9f, 1.25f), .7f, .2f, rng_.range(.45f, .8f), rng_.range(.35f, .7f), 0, 2.6f);
      else spark(ground(at, .1f), ground(vel * rng_.range(.05f, .3f) + dirOf(rng_.range(0, 2 * kPi)) * 1.2f, rng_.range(1.5f, 4.6f)), glm::vec3(.36f, .32f, .27f) * rng_.range(.6f, 1.f), rng_.range(.05f, .11f), .03f, rng_.range(.3f, .6f), -13, 1, .02f);
    }
    if (stains_.empty() || glm::distance(stains_.back().pos, pos) > .75f) stain(art_.crater, pos, radius * 1.5f, glm::vec3(.026f, .042f, .046f), glm::vec3(.026f, .042f, .046f), .6f, 1, 3);
    return;
  }
  if (s.stuff == FxStyle::Steel) {             // the blade itself is a model
    if (Ribbon* r = ribbon(id * 8 + 1, s.color * .22f, .055f, .14f)) addPoint(*r, p);
    return;
  }
  if (s.stuff == FxStyle::Tone) {              // the front of a wave, and the ones behind it
    const glm::vec2 dir = glm::normalize(vel + glm::vec2(0, 1e-5f));
    const float half = .20f + radius * 1.9f, beat = .85f + .15f * std::sin(time_ * 46 + float(id));
    for (int i = 0; i < 3; ++i) crescent(p - ground(dir * (.30f * float(i))), dir, half * (1 - .17f * float(i)), .55f, glm::mix(s.color, s.core, i ? 0.f : .10f) * ((i ? .8f / float(i + 1) : 1.35f) * s.weight * beat), .045f + radius * (i ? .10f : .22f));
    if (Ribbon* r = ribbon(id * 8 + 1, s.color * .20f * s.weight, radius * 1.1f, .16f)) addPoint(*r, p);
    if (fires_.size() < 40) fires_.push_back({p, 1.8f + 3.f * radius, s.color * (2.4f * s.weight)});
    if (rng_.unit() < dt * 40.f * s.weight) spark(p + rng_.inSphere() * half, ground(vel * .22f) + rng_.inSphere() * .6f, s.color * 2.2f, .05f, .01f, rng_.range(.2f, .4f), s.lift, 2);
    return;
  }
  if (shots_.size() < 32) shots_.push_back({p, ground(vel), radius, s});
  if (Ribbon* r = ribbon(id * 8 + 1, s.color * .42f, radius * .95f, .2f)) { addPoint(*r, p); }
  if (Ribbon* r = ribbon(id * 8 + 2, s.core * .6f, radius * .4f, .12f)) { addPoint(*r, p); }
  if (rng_.unit() < dt * 70.f)
    spark(p + rng_.inSphere() * radius, ground(vel * .15f) + rng_.inSphere() * .9f, s.color * 2.4f, .09f, .01f, rng_.range(.2f, .45f), s.lift, 2);
}
void Effects::thrown(int id, glm::vec3 p, bool burning, bool inAir, float dt) {
  if (inAir)
    if (Ribbon* r = ribbon(id * 8 + 3, burning ? glm::vec3(1.f, .4f, .1f) * .9f : glm::vec3(.35f, .38f, .42f), burning ? .09f : .045f, .22f)) addPoint(*r, p);
  if (burning && rng_.unit() < dt * 90.f)
    spark(p + glm::vec3(0, .12f, 0) + rng_.inSphere() * .06f, {0, rng_.range(.6f, 1.4f), 0}, glm::vec3(1.f, .42f, .1f) * 1.8f, .15f, .02f, rng_.range(.2f, .4f), 1, 1);
}
void Effects::fire(glm::vec2 pos, float radius, float strength, float dt) {
  const glm::vec3 deep(1.f, .3f, .05f), bright(1.f, .56f, .2f);
  for (float n = dt * 210.f * strength * radius; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * radius * std::sqrt(rng_.unit());
    const float middle = 1 - glm::length(d) / radius * .55f;
    if (rng_.unit() < .1f) spark(ground(pos + d, .2f), {rng_.range(-.5f, .5f), rng_.range(1.5f, 3.2f), rng_.range(-.5f, .5f)}, bright * 3.f, .045f, .01f, rng_.range(.5f, 1.1f), .5f, .6f);
    else spark(ground(pos + d, .05f), {-d.x * .3f, rng_.range(1.1f, 2.6f) * middle, -d.y * .3f}, glm::mix(deep, bright, rng_.unit() * middle) * .72f,
               rng_.range(.16f, .32f) * (.5f + .7f * middle), .03f, rng_.range(.25f, .6f), .6f, .8f, .13f);
  }
  fires_.push_back({ground(pos, .9f), radius * 3.f, glm::vec3(9.f, 3.6f, 1.f) * strength * (1 + .15f * wobble(time_ * 8, pos.x))});
}
void Effects::dashStreak(int fighter, glm::vec2 pos, glm::vec2 dir, const FxStyle& s, float dt) {
  if (s.stuff == FxStyle::Dust) {            // a roll or a jump kicks up a little dust and leaves no light behind
    if (rng_.unit() < dt * 26.f) puff(ground(pos + dirOf(rng_.range(0, 2 * kPi)) * .2f, .1f), ground(-dir * .6f, rng_.range(.1f, .5f)), glm::vec3(.55f, .49f, .41f), .4f, .16f, rng_.range(.35f, .55f), rng_.range(.3f, .5f), 0, 3);
    return;
  }
  glm::vec2 side(-dir.y, dir.x);
  const float light = s.stuff == FxStyle::Steel ? .5f : 1.f;
  const glm::vec3 offsets[3] = {{0, 1.05f, 0}, {.28f, .55f, 0}, {-.28f, .7f, 0}};
  for (int i = 0; i < 3; ++i)
    if (Ribbon* r = ribbon(-(fighter * 8 + i + 1), (s.stuff == FxStyle::Steel ? glm::mix(s.color, s.tint, .55f) : whiter(s.color, .3f)) * (i ? .28f : .4f) * light, i ? .06f : .2f, .24f)) { addPoint(*r, ground(pos + side * offsets[i].x, offsets[i].y)); }
  if (rng_.unit() < dt * 60.f)
    spark(ground(pos + side * rng_.range(-.3f, .3f), rng_.range(.1f, 1.4f)), ground(dir * 2.5f), whiter(s.color, .3f) * .9f, .045f, .01f, .25f, 0, 2, .12f);
}

void Effects::edge(int key, const std::vector<glm::vec3>& along, const FxStyle& s, float heat, float dt) {
  if (along.size() < 2) return;
  const glm::vec3 color = glm::mix(s.color, s.core, .5f * heat);
  constexpr int kEdge = 1 << 26;
  for (int i = 0; i < 3; ++i) {
    const glm::vec3 p = along[size_t(i) * (along.size() - 1) / 2];
    if (Ribbon* r = ribbon(kEdge + key * 8 + i, color * (.26f + .3f * heat), i == 2 ? .055f : .035f, .12f + .05f * heat)) addPoint(*r, p);
  }
  const float beat = 1 + .14f * wobble(time_ * 17, float(key) + 2);
  for (const auto& [width, light] : {std::pair{.15f + .06f * heat, color * (.30f + .30f * heat)}, std::pair{.034f + .012f * heat, whiter(color, .45f) * (1.1f + .9f * heat)}}) {
    Trail t; t.color = glm::vec4(light * beat, 1);
    constexpr int kFine = 4;
    for (size_t i = 0; i + 1 < along.size(); ++i) for (int j = 0; j < kFine; ++j) {
      const float q = float(j) / kFine, u = (float(i) + q) / float(along.size() - 1);
      t.points.push_back(glm::vec4(glm::mix(along[i], along[i + 1], q), width * std::min(1.f, std::min(u * 6 + .2f, (1 - u) * 4 + .1f))));
    }
    t.points.push_back(glm::vec4(along.back(), width * .1f));
    wires_.push_back(std::move(t));
  }
  for (float n = dt * (190.f + 220.f * heat); n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const float at = rng_.unit() * float(along.size() - 1);
    const size_t i = std::min(along.size() - 2, size_t(at));
    const glm::vec3 p = glm::mix(along[i], along[i + 1], at - float(i)), way = glm::normalize(along[i + 1] - along[i] + glm::vec3(0, 1e-4f, 0));
    if (rng_.unit() < .55f) spark(p + rng_.inSphere() * .015f, way * rng_.range(.3f, 1.1f) + rng_.inSphere() * .18f, color * rng_.range(2.f, 3.4f), rng_.range(.05f, .085f), .012f, rng_.range(.14f, .3f), .4f, 2);      // runs along the thread
    else spark(p, rng_.inSphere() * (.45f + .5f * heat) + glm::vec3(0, .25f, 0), color * rng_.range(2.4f, 4.f), .045f, .008f, rng_.range(.35f, .85f), .5f, 1.4f, .02f);                 // and comes off it
  }
  fires_.push_back({along[along.size() / 2], 1.9f + .9f * heat, s.color * (1.5f + 3.2f * heat) * (1 + .12f * wobble(time_ * 11, float(key)))});
}
void Effects::thread(glm::vec3 from, glm::vec3 to, const FxStyle& s, float width, float slack, float strength) {
  if (strands_.size() < 48) strands_.push_back({from, to, s.color, width, slack, strength, 0, 0, false});
}
void Effects::beam(glm::vec3 from, glm::vec3 to, const FxStyle& s, float width, float strength, float dt) {
  if (strands_.size() < 48) strands_.push_back({from, to, s.color, width * (1 + .12f * wobble(time_ * 30, 2)), 0, strength});
  const glm::vec3 way = to - from;
  for (float n = dt * 170.f * strength; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    if (rng_.unit() < .6f) spark(to + rng_.inSphere() * .08f, rng_.inSphere() * 3.2f - glm::normalize(way + glm::vec3(0, 0, 1e-4f)) * 1.5f, whiter(s.color, .3f) * 3.f, .06f, .01f, rng_.range(.15f, .4f), -6, 3, .05f);
    else spark(from + way * rng_.unit() + rng_.inSphere() * width, rng_.inSphere() * .7f, s.color * 2.f, .04f, .008f, rng_.range(.2f, .45f), .6f, 2);
  }
  spark(to, {}, s.core * 1.6f, .24f, .12f, .04f);
  fires_.push_back({to, 3.4f, s.color * 7.f * strength});
  fires_.push_back({from + way * .4f, 3.f, s.color * 3.f * strength});
}
void Effects::ray(glm::vec3 from, glm::vec3 to, const FxStyle& s) {
  if (strands_.size() < 48) strands_.push_back({from, to, s.color, .075f, 0, 1.2f, .3f});
  const glm::vec3 way = to - from;
  for (int i = 0; i < 12; ++i) spark(from + way * rng_.unit() + rng_.inSphere() * .05f, rng_.inSphere() * 1.2f, s.color * 2.4f, .05f, .008f, rng_.range(.2f, .5f), -.5f, 2, .02f);
  for (int i = 0; i < 5; ++i) spark(to, rng_.inSphere() * 3.f, whiter(s.color, .4f) * 3.f, .06f, .01f, rng_.range(.15f, .35f), -6, 3, .04f);
}
void Effects::drawIn(glm::vec2 pos, float radius, const FxStyle& s, float dt) {
  for (float n = dt * 95.f; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const float far = radius * rng_.range(.45f, 1.f), life = rng_.range(.45f, .7f);
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)), round(-d.y, d.x);
    const bool ash = rng_.unit() < .35f;
    spark(ground(pos + d * far, rng_.range(.1f, .9f)), ground((-d * .92f + round * .55f) * (far / life), rng_.range(-.2f, .3f)), ash ? glm::vec3(.09f, .08f, .10f) : s.color * 1.9f, ash ? .06f : .045f, .012f, life, 0, 0, .05f);
  }
  fires_.push_back({ground(pos, .6f), radius * .9f, s.color * 3.f * (1 + .2f * wobble(time_ * 9, 1))});
}
void Effects::ward(glm::vec2 pos, float radius, const FxStyle& s, float dt) {
  for (float n = dt * 90.f; n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    spark(ground(pos + d * radius * rng_.range(.85f, 1.f), rng_.range(.2f, 1.4f)), ground(glm::vec2(-d.y, d.x) * rng_.range(2.f, 4.f), rng_.range(-.1f, .5f)), s.color * 2.2f, .045f, .01f, rng_.range(.2f, .45f), 0, 1, .08f);
  }
  fires_.push_back({ground(pos, 1.f), radius * 2.f, s.color * 3.5f});
}
void Effects::gather(glm::vec3 pos, const FxStyle& s, float full, float dt) {
  for (float n = dt * (40.f + 130.f * full); n > 0; n -= 1) {
    if (n < 1 && rng_.unit() > n) break;
    const glm::vec3 d = rng_.inSphere() * (1.2f - .4f * full);
    spark(pos + d, -d * 4.2f, glm::mix(s.color, s.core, full) * 2.2f, .035f, .012f, .22f, 0, 0, .05f);
  }
}
void Effects::sendBack(glm::vec2 pos, glm::vec2 dir, const FxStyle& s) {
  for (int i = 0; i < 26; ++i) {
    const glm::vec2 v = dirOf(angleOf(dir) + rng_.range(-1.1f, 1.1f)) * rng_.range(2.f, 11.f);
    spark(ground(pos, kChest + rng_.range(-.1f, .2f)), ground(v, rng_.range(-1.f, 3.5f)), (i % 2 ? s.color : whiter(s.color, .8f)) * 3.4f, .07f, .01f, rng_.range(.12f, .34f), -9, 4, .06f);
  }
  const glm::vec2 side(-dir.y, dir.x);
  for (float k : {-1.f, 1.f}) spark(ground(pos, kChest), ground(side * k * 7.f, k * 2.f), whiter(s.color, .7f) * 4.f, .16f, .02f, .14f, 0, 6, .14f);
  spark(ground(pos, kChest), {}, whiter(s.color, .5f) * 2.6f, .75f, .15f, .09f);
  mark(DecalShape::Ring, pos, 0, {.15f, .12f}, {1.1f, .03f}, glm::vec4(s.color * 2.f, .9f), .22f);
  glow(ground(pos, 1.3f), s.color * 13.f, 4.f, .2f);
}
void Effects::glint(glm::vec3 pos) {
  const glm::vec3 cold(.80f, .92f, 1.f);
  spark(pos, {.01f, 0, 0}, cold * 3.2f, .05f, .01f, .16f, 0, 0, 42.f);
  spark(pos, {0, .012f, 0}, cold * 2.4f, .04f, .01f, .12f, 0, 0, 20.f);
  spark(pos, {}, cold * 1.6f, .3f, .05f, .12f);
  glow(pos, cold * 5.f, 2.6f, .18f);
}
void Effects::ready(glm::vec3 pos, const FxStyle& s) {
  for (int i = 0; i < 22; ++i) {
    const glm::vec2 d = dirOf(float(i) / 22 * 2 * kPi);
    spark(pos + ground(d) * .15f, ground(d * 4.5f, rng_.range(-.3f, .6f)), s.core * 3.f, .06f, .01f, .24f, 0, 5, .07f);
  }
  spark(pos, {}, s.core * 2.6f, .7f, .1f, .12f);
  glow(pos, s.color * 9.f, 3.4f, .22f);
}
void Effects::collapse(glm::vec2 pos, float radius, const FxStyle& s) {
  burst(pos, radius, s);
  for (int i = 0; i < 22; ++i) {
    const glm::vec2 d = dirOf(rng_.range(0, 2 * kPi));
    puff(ground(pos + d * rng_.range(0.f, .4f), rng_.range(.2f, .8f)), ground(d * radius * rng_.range(.8f, 2.6f), rng_.range(.1f, .9f)), glm::vec3(.10f, .08f, .12f), .6f, .3f, rng_.range(.5f, 1.f), rng_.range(.4f, .8f), .3f, 3);
  }
}
void Effects::cuts(glm::vec2 pos, int count, const FxStyle& s) {
  float angle = rng_.range(0, kPi);
  for (int i = 0; i < count && strands_.size() < 48; ++i, angle += rng_.range(.7f, 1.5f)) {
    const glm::vec2 d = dirOf(angle) * rng_.range(.75f, 1.15f), off = dirOf(rng_.range(0, 2 * kPi)) * .16f;
    const float high = rng_.range(.65f, 1.45f), tilt = rng_.range(-.45f, .45f);
    strands_.push_back({ground(pos + off - d, high - tilt), ground(pos + off + d, high + tilt), s.color, .034f, 0, 1.f, .26f, -.032f * float(i)});
    drops(ground(pos + off, high), dirOf(angle), 3);
  }
  stain(art_.blood, pos, .5f + .07f * float(count), glm::vec3(.55f, .30f, .30f), glm::vec3(.17f, .11f, .11f), .85f, 2.f, 8);
  glow(ground(pos, 1.4f), s.color * 5.f, 2.6f + .15f * float(count), .2f);
}
void Effects::update(float dt) {
  time_ += dt;
  shots_.clear();
  fires_.clear(); tongues_.clear();
  wires_.clear();
  energies_.clear();
  std::erase_if(strands_, [dt](Strand& s) { s.age += dt; return s.age >= s.life; });
  auto expire = [&](auto& pool) { std::erase_if(pool, [&](auto& x) { x.age += dt; return x.age >= x.life; }); };
  expire(sparks_); expire(glows_); expire(marks_); expire(slashes_); expire(puffs_); expire(stains_); expire(balls_); expire(tokens_);
  for (Puff& p : puffs_) {
    p.vel.y += p.lift * dt;
    p.vel *= std::exp(-p.drag * dt);
    p.pos += p.vel * dt;
    p.angle += p.spin * dt;
    if (p.pos.y < .03f) p.pos.y = .03f, p.vel = {};
  }
  for (Spark& s : sparks_) {
    s.vel.y += s.lift * dt;
    s.vel *= std::exp(-s.drag * dt);
    s.pos += s.vel * dt;
    if (s.pos.y < .03f) { s.pos.y = .03f; s.vel.y = std::abs(s.vel.y) * .3f; }
  }
  for (Ribbon& r : ribbons_) {
    for (float& a : r.ages) a += dt;
    size_t drop = 0;
    while (drop < r.ages.size() && r.ages[drop] > r.keep) ++drop;
    r.ages.erase(r.ages.begin(), r.ages.begin() + long(drop));
    r.points.erase(r.points.begin(), r.points.begin() + long(drop));
    if (!r.fed) r.alive = false;   // nothing touched it last frame: its owner is gone
    r.fed = false;
  }
  std::erase_if(ribbons_, [](const Ribbon& r) { return r.points.empty(); });
  // Braziers and embers
  for (size_t i = 0; i < lights_.size(); ++i) {
    if (out_[i] || !isFire(lights_[i])) continue;
    glm::vec3 tint = unitColor(lights_[i].color);
    for (flameDebt_[i] += dt * 7; flameDebt_[i] >= 1; flameDebt_[i] -= 1) {
      glm::vec2 d = dirOf(rng_.range(0, 2 * kPi)) * rng_.range(0, .2f);
      glm::vec3 p = lights_[i].pos + glm::vec3(d.x, rng_.range(-.3f, -.1f), d.y);
      spark(p, {rng_.range(-.5f, .5f), rng_.range(1.5f, 3.f), rng_.range(-.5f, .5f)}, tint * 3.f, .05f, .01f, rng_.range(.6f, 1.2f), .5f, .6f);
    }
  }
  for (Ember& e : embers_) {
    e.pos += (e.vel + glm::vec3(wobble(time_ * .6f, e.phase), 0, wobble(time_ * .5f, e.phase + 3)) * .25f) * dt;
    if (e.pos.y > 5 || std::abs(e.pos.x) > half_.x + 1 || std::abs(e.pos.z) > half_.y + 1)
      e.pos = {rng_.range(-half_.x, half_.x), .1f, rng_.range(-half_.y, half_.y)};
  }
}

void Effects::emit(FrameScene& scene) const {
  for (const Stain& s : stains_) {
    Decal d;
    d.shape = DecalShape::Picture; d.picture = s.picture; d.pos = s.pos; d.angle = s.angle; d.size = {s.size, 0};
    d.color = glm::vec4(glm::mix(s.hot, s.cold, 1 - std::exp(-3 * s.age / s.cooling)), s.opacity * saturate(s.age / .05f) * saturate((s.life - s.age) / 1.8f));
    scene.decals.push_back(d);
  }
  for (const Puff& p : puffs_) {                  // before the sparks, so those shine through
    const float k = p.age / p.life;
    Particle q;
    q.pos = p.pos; q.size = glm::mix(p.size0, p.size1, 1 - (1 - k) * (1 - k)); q.color = glm::vec4(glm::vec3(p.color), p.color.a * (1 - k) * std::min(1.f, k * 12 + .3f));
    q.picture = p.picture; q.angle = p.angle;
    scene.particles.push_back(q);
  }
  for (const Spark& s : sparks_) {
    float k = s.age / s.life;
    scene.particles.push_back({s.pos, glm::mix(s.size0, s.size1, k), glm::vec4(s.color, 1 - k * k), s.stretch, s.vel});
  }
  for (const Tongue& t : tongues_) { Particle q; q.pos = t.pos, q.size = t.size, q.picture = kFlame, q.angle = t.seed, q.color = {1, 1, 1, t.strength}; scene.particles.push_back(q); }
  for (const Token& t : tokens_) {                // it pops up, stays for a moment and goes on up
    const float in = saturate(t.age / .16f), out = saturate((t.age - .75f) / (t.life - .75f)), grown = 1 + .35f * std::sin(in * kPi) * (1 - .4f * in);
    Particle q;
    q.pos = t.pos + glm::vec3(0, .30f * (1 - (1 - in) * (1 - in)) + .45f * out * out, 0), q.size = .21f * in * grown, q.color = {.9f, .9f, .9f, 1 - out * out}, q.picture = t.picture;
    scene.particles.push_back(q);
  }
  for (const PointLight& f : fires_) scene.lights.push_back(f);
  scene.energies.insert(scene.energies.end(), energies_.begin(), energies_.end());
  for (const Ball& b : balls_) {
    const float k = b.age / b.life, out = 1 - (1 - k) * (1 - k);
    Energy e = b.body;
    e.half = glm::vec2(glm::mix(b.from, b.to, out)), e.color.a = 1 - k * k;
    scene.energies.push_back(e);
  }
  for (const Shot& s : shots_) {
    if (s.style.gun) {
      const float k = s.style.gun == 2 ? 1.6f : s.style.gun == 3 ? .6f : 1.f;     // pellets are small and many
      scene.particles.push_back({s.pos, .055f * k, glm::vec4(s.style.core * (s.style.gun == 3 ? 1.3f : 2.2f), 1), .022f * k, s.vel});
      if (s.style.gun == 2) scene.lights.push_back({s.pos, 3.5f, s.style.color * 2.5f});
      continue;
    }
    float beat = 1 + .1f * std::sin(time_ * 45);
    scene.particles.push_back({s.pos, s.radius * 2.2f * beat, glm::vec4(s.style.color * .5f, .8f), 0, {}});
    scene.particles.push_back({s.pos, s.radius * 1.25f, glm::vec4(whiter(s.style.color, .25f) * .95f, 1), 0, {}});
    scene.lights.push_back({s.pos, 4.f, s.style.color * 2.2f});
    scene.decals.push_back({DecalShape::Disc, {s.pos.x, s.pos.z}, 0, {s.radius * 2.2f, 0}, glm::vec4(s.style.color * .4f, .2f), 1});
  }
  for (size_t i = 0; i < lights_.size(); ++i) {
    if (out_[i] || !isFire(lights_[i])) continue;
    Particle q; q.pos = lights_[i].pos - glm::vec3(0, .42f, 0); q.size = .40f; q.picture = kFlame; q.angle = float(i) * 3.7f;
    scene.particles.push_back(q);
  }
  for (const Ember& e : embers_) {
    float k = .55f + .45f * wobble(time_ * 1.4f, e.phase);
    scene.particles.push_back({e.pos, .035f, glm::vec4(glm::vec3(.8f, .7f, .52f) * .55f, std::max(0.f, k)), 0, {}});
  }
  for (const Mark& m : marks_) {
    float k = m.age / m.life, out = 1 - (1 - k) * (1 - k);
    scene.decals.push_back({m.shape, m.pos, m.angle, glm::mix(m.from, m.to, out), glm::vec4(glm::vec3(m.color), m.color.a * (1 - k)), 1});
  }
  for (const Slash& s : slashes_) {
    float head = saturate(s.age / kSlashSweep);
    const float after = saturate((s.age - kSlashSweep) / (s.life - kSlashSweep)), tail = after * after * .5f;
    head = 1 - (1 - head) * (1 - head);
    // One crescent: thin where the swing began, as deep as the arm is long where the blade is now. It wears away in strips.
    const bool steel = s.style.stuff == FxStyle::Steel;
    const float deep = s.range * std::min(.66f, .5f * std::sqrt(s.style.weight));
    Trail t; t.cut = true; t.centre = ground(s.pos); t.worn = after; t.cover = steel ? .42f : .2f; t.tint = s.style.tint; t.seed = s.angle * 3 + s.side;
    t.color = glm::vec4(whiter(s.style.core, .4f) * (steel ? 1.5f : 1.8f), 1 - after * after);
    constexpr int n = 14;
    for (int i = 0; i <= n; ++i) {
      const float k = float(i) / n, u = glm::mix(tail, head, k), a = s.angle + s.side * (u * 2 - 1) * s.half;
      const float w = deep * std::pow(k, .8f) * std::min(1.f, (1 - k) * 8 + .12f) * .5f;
      const glm::vec2 p = s.pos + dirOf(a) * (s.range - w);
      t.points.push_back({p.x, kChest + .3f - .5f * u, p.y, w});
    }
    scene.trails.push_back(std::move(t));
  }
  for (const Ribbon& r : ribbons_) {
    if (r.points.size() < 2) continue;
    Trail t; t.color = glm::vec4(r.color, r.alive ? 1.f : saturate(1 - r.ages.back() / r.keep));
    for (size_t i = 0; i < r.points.size(); ++i) t.points.push_back(glm::vec4(r.points[i], r.width * saturate(1 - r.ages[i] / r.keep)));
    scene.trails.push_back(std::move(t));
  }
  scene.trails.insert(scene.trails.end(), wires_.begin(), wires_.end());
  for (const Strand& s : strands_) {
    if (s.age < 0) continue;                   // its turn comes later
    const float fade = s.life > 0 ? (1 - s.age / s.life) * (1 - s.age / s.life) : 1.f, k = s.strength * fade;
    const glm::vec3 way = s.to - s.from, side = glm::vec3(way.z, 0, -way.x) / std::max(.01f, glm::length(way));
    const auto line = [&](float width, glm::vec3 color, float shake, float phase) {
      Trail t; t.color = glm::vec4(color, k);
      const int n = s.slack > 0 || shake > 0 ? 20 : 2;
      for (int i = 0; i <= n; ++i) {
        const float q = float(i) / float(n), ends = std::min(1.f, std::min(q, 1 - q) * 9);
        glm::vec3 p = s.from + way * q - glm::vec3(0, 4 * q * (1 - q) * s.slack, 0);
        p += side * (shake * ends * wobble(time_ * 26 + q * 21, phase));
        p.y += shake * ends * wobble(time_ * 23 + q * 17, phase + 4);
        t.points.push_back(glm::vec4(p, width * (.35f + .65f * ends) * (.5f + .5f * fade)));
      }
      scene.trails.push_back(std::move(t));
    };
    if (s.plain) { line(s.width * 2.4f, s.color * .35f, 0, 0), line(s.width, whiter(s.color, .55f) * 1.5f, 0, 0); continue; }
    if (!s.straight) { line(s.width, s.color * .55f, 0, 0), line(s.width * .35f, whiter(s.color, .6f), 0, 0); continue; }
    line(s.width * 3.2f, s.color * .22f, 0, 0);                  // a glow, the beam, and two threads that wind around it
    line(s.width, s.color * .8f, 0, 0);
    line(s.width * .42f, whiter(s.color, .7f) * 1.3f, 0, 0);
    if (s.life <= 0) for (float phase : {1.f, 7.f}) line(s.width * .22f, whiter(s.color, .3f) * .9f, s.width * 2.4f, phase);
  }
  for (const Glow& g : glows_) scene.lights.push_back({g.pos, g.radius, g.color * (.4f * (1 - g.age / g.life))});
  for (size_t i = 0; i < lights_.size(); ++i) {
    const LightDef& l = lights_[i];
    if (out_[i]) continue;
    float f = l.flicker ? 1 + .16f * wobble(time_ * 7, float(i) * 5.3f) : 1.f;
    const float grey = (l.color.r + l.color.g + l.color.b) / 3;
    f *= 1 + sway_ * (1.5f * swayPulse_ - .5f);              // darker between the beats of a song, and much brighter on them
    scene.lights.push_back({l.pos, l.radius * (l.flicker ? .97f + .03f * std::min(f, 1.2f) : 1.f) * (1 + .22f * sway_ * swayPulse_), glm::mix(l.color, glm::vec3(1.9f, .86f, .24f) * grey, .55f * sway_) * f});
  }
}
}
