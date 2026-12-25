#include "collide.h"
#include "json_reader.h"
#include "sim.h"
#include <cctype>
namespace vor {
namespace {
using namespace jsonio;

EffectKind kindOf(const Node& n) {
  std::string key;
  for (const char c : n.string())
    if (c != '_') key += char(std::tolower(static_cast<unsigned char>(c)));
  if (key == "meleecone") return EffectKind::MeleeCone;
  if (key == "projectile") return EffectKind::Projectile;
  if (key == "dash") return EffectKind::Dash;
  if (key == "areaburst") return EffectKind::AreaBurst;
  n.fail("is \"" + n.string() + "\", which is no effect kind; use melee_cone, projectile, dash or area_burst");
}

Effect readEffect(const Node& n, float castTime) {
  n.object().known({"kind", "at", "damage", "knockback", "stun", "slow", "slowTime", "range", "radius", "halfAngle", "speed", "duration", "angle",
                    "pierce", "invulnerable", "hitOnPass", "fx"});
  Effect e;
  e.kind = kindOf(n.at("kind"));
  n.get("at", e.at, 0, 10);
  n.get("damage", e.damage, 0, 10000);
  n.get("knockback", e.knockback, 0, 24);
  n.get("stun", e.stun, 0, 10);
  n.get("slow", e.slow, 0, .95f);
  n.get("slowTime", e.slowTime, 0, 30);
  if ((e.slow > 0) != (e.slowTime > 0)) n.at(e.slow > 0 ? "slow" : "slowTime").fail("needs both slow and slowTime above zero");
  n.get("range", e.range, 0, 100);
  n.get("radius", e.radius, 0, 50);
  n.get("halfAngle", e.halfAngle, 0, 180, kDeg);
  n.get("speed", e.speed, 0, 200);
  n.get("duration", e.duration, 0, 5);
  n.get("angle", e.angle, -180, 180, kDeg);
  n.get("pierce", e.pierce);
  n.get("invulnerable", e.invulnerable);
  n.get("hitOnPass", e.hitOnPass);
  n.get("fx", e.fx);
  const auto need = [&](const char* key, float v) { if (!(v > 0)) n.at(key).fail("must be above zero for this kind of effect"); };
  switch (e.kind) {
    case EffectKind::MeleeCone: need("range", e.range); need("halfAngle", e.halfAngle); break;
    case EffectKind::Projectile: need("speed", e.speed); need("range", e.range); need("radius", e.radius); break;
    case EffectKind::Dash: need("range", e.range); need("duration", e.duration); break;
    case EffectKind::AreaBurst: need("radius", e.radius); break;
  }
  if (e.at + e.duration > castTime + 1e-4f)
    n.fail("ends after the castTime of its ability (" + Node::text(castTime) + " s); effects must fit inside it");
  return e;
}

AbilityDef readAbility(const Node& n, const CharacterDef& c) {
  n.object().known({"id", "name", "clip", "fx", "cooldown", "castTime", "recover", "moveScale", "effects"});
  AbilityDef a;
  a.id = n.at("id").string();
  a.name = n.at("name").string();
  a.clip = n.at("clip").string();
  bool found = false;
  for (const auto& [role, clip] : c.clips) found |= role == a.clip;
  if (!found) n.at("clip").fail("names the role \"" + a.clip + "\", which is not listed in \"clips\"");
  n.get("fx", a.fx);
  a.cooldown = n.at("cooldown").number(.05f, 600);
  a.castTime = n.at("castTime").number(0, 10);
  n.get("recover", a.recover, 0, 10);
  n.get("moveScale", a.moveScale, 0, 2);
  const Node effects = n.at("effects");
  if (effects.array() == 0) effects.fail("must hold at least one effect");
  for (size_t i = 0; i < effects.j->size(); ++i) a.effects.push_back(readEffect(effects.at(i), a.castTime));
  return a;
}

void readCharacter(const Node& n, CharacterDef& c) {
  n.known({"id", "name", "model", "modelScale", "modelYaw", "health", "speed", "radius", "color", "clips", "abilities", "loadout"});
  c.id = n.at("id").string();
  c.name = n.at("name").string();
  c.model = n.at("model").string();
  n.get("modelScale", c.modelScale, .001f, 1000);
  n.get("modelYaw", c.modelYaw, -360, 360, kDeg);
  n.get("health", c.health, 1, 100000);
  n.get("speed", c.speed, .1f, 30);
  n.get("radius", c.radius, .1f, 3);
  if (n.has("color")) c.color = n.at("color").vec3(0, 10);
  if (n.has("clips")) {
    const Node clips = n.at("clips").object();
    for (const auto& item : clips.j->items()) c.clips.emplace_back(item.key(), clips.at(item.key()).string());
    clips.at("idle");
  } else {
    for (const char* role : {"idle", "run", "attack", "dash", "cast", "hit", "death"}) c.clips.emplace_back(role, role);
  }
  const Node abilities = n.at("abilities").object();
  abilities.known({"attack", "skill", "dash"});
  const char* names[SlotCount] = {"attack", "skill", "dash"};
  for (int s = 0; s < SlotCount; ++s) c.abilities[s] = readAbility(abilities.at(names[s]), c);
  each(n, "loadout", [&](const Node& w) { c.loadout.push_back(readAbility(w, c)); });
}

void readArena(const Node& n, ArenaDef& a) {
  constexpr float kFar = 1000;
  a.name = n.at("name").string();
  n.get("environment", a.environment);
  a.half = n.at("half").vec2(3, 200);
  each(n, "walls", [&](const Node& w) {
    w.object();
    Wall wall;
    wall.center = w.at("center").vec2(-kFar, kFar);
    wall.half = w.at("half").vec2(.01f, kFar);
    w.get("angle", wall.angle, -360, 360, kDeg);
    w.get("circle", wall.circle);
    w.get("low", wall.low);
    if (wall.low) wall.height = .8f;
    w.get("height", wall.height, .1f, 100);
    w.get("core", wall.core, .1f, 1);
    a.walls.push_back(wall);
  });
  each(n, "props", [&](const Node& p) {
    p.object();
    PropDef prop;
    prop.model = p.at("model").string();
    prop.pos = p.at("pos").vec3(-kFar, kFar);
    p.get("yaw", prop.yaw, -360, 360, kDeg);
    if (p.has("scale")) {
      const Node s = p.at("scale");
      prop.scale = s.j->is_array() ? s.vec3(.0001f, kFar) : glm::vec3(s.number(.0001f, kFar));
    }
    a.props.push_back(std::move(prop));
  });
  each(n, "lights", [&](const Node& l) {
    l.object();
    LightDef light;
    light.pos = l.at("pos").vec3(-kFar, kFar);
    if (l.has("color")) light.color = l.at("color").vec3(0, 1000);
    l.get("radius", light.radius, .01f, kFar);
    l.get("flicker", light.flicker);
    a.lights.push_back(light);
  });
  const Node spawns = n.at("spawns");
  if (spawns.array() < 2) spawns.fail("must hold at least two points");
  each(n, "spawns", [&](const Node& s) {
    const glm::vec2 p = s.vec2(-kFar, kFar);
    if (overlaps(a, p, .45f, true)) s.fail("lies inside a wall or outside the arena");
    a.spawns.push_back(p);
  });
}
}  // namespace

bool loadCharacter(const std::string& path, CharacterDef& out, std::string& error) { return load(path, out, error, readCharacter); }
bool loadArena(const std::string& path, ArenaDef& out, std::string& error) { return load(path, out, error, readArena); }
}  // namespace vor
