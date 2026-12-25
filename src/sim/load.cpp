#include "collide.h"
#include "sim.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <json.hpp>
#include <sstream>
#include <stdexcept>
namespace vor {
namespace {
using Json = nlohmann::json;
constexpr float kDeg = 3.14159265f / 180.f;

// One value of the file together with its place, so that every complaint can say where it is.
struct Node {
  const Json* j;
  std::string path;
  [[noreturn]] void fail(const std::string& what) const {
    throw std::runtime_error((path.empty() ? std::string("the file") : "field \"" + path + "\"") + " " + what + ".");
  }
  static std::string text(float v) { std::ostringstream s; s << v; return s.str(); }
  const Node& object() const { if (!j->is_object()) fail("must be an object"); return *this; }
  bool has(const char* key) const { return j->contains(key); }
  Node at(const std::string& key) const {
    const Node child{nullptr, path.empty() ? key : path + "." + key};
    const auto it = j->find(key);
    if (it == j->end()) child.fail("is missing");
    return {&*it, child.path};
  }
  Node at(size_t i) const { return {&(*j)[i], path + "[" + std::to_string(i) + "]"}; }
  size_t array() const { if (!j->is_array()) fail("must be a list"); return j->size(); }
  void known(std::initializer_list<const char*> keys) const {  // catches misspelt names
    for (const auto& item : j->items()) {
      bool ok = false;
      for (const char* k : keys) ok |= item.key() == k;
      if (!ok) Node{nullptr, path.empty() ? item.key() : path + "." + item.key()}.fail("is not a known name here");
    }
  }
  float number(float lo, float hi) const {
    if (!j->is_number()) fail("must be a number");
    const double v = j->get<double>();
    if (!(v >= double(lo) && v <= double(hi))) fail("must be between " + text(lo) + " and " + text(hi) + ", but it is " + text(float(v)));
    return float(v);
  }
  bool flag() const { if (!j->is_boolean()) fail("must be true or false"); return j->get<bool>(); }
  std::string string(bool allowEmpty = false) const {
    if (!j->is_string()) fail("must be a text");
    std::string s = j->get<std::string>();
    if (s.empty() && !allowEmpty) fail("must not be empty");
    return s;
  }
  void length(size_t n) const { if (array() != n) fail("must be a list of " + std::to_string(n) + " numbers"); }
  glm::vec2 vec2(float lo, float hi) const { length(2); return {at(size_t(0)).number(lo, hi), at(1).number(lo, hi)}; }
  glm::vec3 vec3(float lo, float hi) const { length(3); return {at(size_t(0)).number(lo, hi), at(1).number(lo, hi), at(2).number(lo, hi)}; }
  // Optional ones keep the default already in `out`.
  void get(const char* key, float& out, float lo, float hi, float scale = 1) const { if (has(key)) out = at(key).number(lo, hi) * scale; }
  void get(const char* key, bool& out) const { if (has(key)) out = at(key).flag(); }
  void get(const char* key, std::string& out) const { if (has(key)) out = at(key).string(true); }
};

Json readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) in.open(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
  if (!in) throw std::runtime_error("the file cannot be opened.");
  std::stringstream s;
  s << in.rdbuf();
  try {
    return Json::parse(s.str(), nullptr, true, true);
  } catch (const Json::exception& e) {
    throw std::runtime_error(std::string("the file is not valid JSON: ") + e.what());
  }
}

template <class T, class Fn> bool load(const std::string& path, T& out, std::string& error, Fn read) {
  try {
    const Json json = readFile(path);
    T fresh;
    read(Node{&json, ""}.object(), fresh);
    out = std::move(fresh);
    error.clear();
    return true;
  } catch (const std::exception& e) {
    error = path + ": " + e.what();
  }
  return false;
}

EffectKind kindOf(const Node& n) {
  std::string key;
  for (const char c : n.string())
    if (c != '_') key += char(std::tolower(static_cast<unsigned char>(c)));
  if (key == "meleecone") return EffectKind::MeleeCone;
  if (key == "projectile") return EffectKind::Projectile;
  if (key == "dash") return EffectKind::Dash;
  if (key == "areaburst") return EffectKind::AreaBurst;
  if (key == "lob") return EffectKind::Lob;
  if (key == "swapweapon") return EffectKind::SwapWeapon;
  n.fail("is \"" + n.string() + "\", which is no effect kind; use melee_cone, projectile, dash, area_burst, lob or swap_weapon");
}

Effect readEffect(const Node& n, float castTime) {
  n.object().known({"kind", "at", "damage", "knockback", "stun", "slow", "slowTime", "range", "radius", "halfAngle", "speed", "duration",
                    "pierce", "invulnerable", "hitOnPass", "fx", "spread", "moveSpread", "fuse", "blind", "burn", "burnDamage", "shots", "model",
                    "count", "fan", "bleed", "bleedTime", "execute", "toAim", "echo", "purge"});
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
  n.get("pierce", e.pierce);
  n.get("invulnerable", e.invulnerable);
  n.get("hitOnPass", e.hitOnPass);
  n.get("fx", e.fx);
  n.get("spread", e.spread, 0, 45, kDeg);
  n.get("moveSpread", e.moveSpread, 0, 45, kDeg);
  n.get("fuse", e.fuse, 0, 10);
  n.get("blind", e.blind, 0, 10);
  n.get("burn", e.burn, 0, 30);
  n.get("burnDamage", e.burnDamage, 0, 1000);
  if (n.has("shots")) e.shots = int(n.at("shots").number(0, 99));
  n.get("model", e.model);
  if (n.has("count")) e.count = int(n.at("count").number(1, 24));
  n.get("fan", e.fan, 0, 180, kDeg);
  n.get("bleed", e.bleed, 0, 1000);
  n.get("bleedTime", e.bleedTime, 0, 30);
  if ((e.bleed > 0) != (e.bleedTime > 0)) n.at(e.bleed > 0 ? "bleed" : "bleedTime").fail("needs both bleed and bleedTime above zero");
  n.get("execute", e.execute, 0, 1);
  n.get("toAim", e.toAim);
  n.get("echo", e.echo, 0, 5);
  n.get("purge", e.purge, 0, 1);
  if ((e.toAim || e.echo > 0) && e.kind != EffectKind::Dash) n.at(e.toAim ? "toAim" : "echo").fail("only works for a dash");
  if (e.echo > 0 && !e.hitOnPass) n.at("echo").fail("needs hitOnPass");
  const auto need = [&](const char* key, float v) { if (!(v > 0)) n.at(key).fail("must be above zero for this kind of effect"); };
  switch (e.kind) {
    case EffectKind::MeleeCone: need("range", e.range); need("halfAngle", e.halfAngle); break;
    case EffectKind::Projectile: need("speed", e.speed); need("range", e.range); need("radius", e.radius); break;
    case EffectKind::Dash: need("range", e.range); need("duration", e.duration); break;
    case EffectKind::AreaBurst: need("radius", e.radius); break;
    case EffectKind::Lob: need("range", e.range); need("speed", e.speed); need("radius", e.radius); if (e.burn > 0) need("burnDamage", e.burnDamage); break;
    case EffectKind::SwapWeapon: break;
  }
  if (e.at + e.duration > castTime + 1e-4f)
    n.fail("ends after the castTime of its ability (" + Node::text(castTime) + " s); effects must fit inside it");
  return e;
}

AbilityDef readAbility(const Node& n, const CharacterDef& c) {
  n.object().known({"id", "name", "clip", "fx", "cooldown", "castTime", "recover", "moveScale", "effects", "track", "warmup", "hop", "icon", "raged", "needsRage", "shells", "reload"});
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
  n.get("track", a.track);
  n.get("warmup", a.warmup, 0, 600);
  n.get("icon", a.icon);
  if (n.has("hop")) {
    const Node h = n.at("hop").object();
    h.known({"window", "gain", "max", "clip", "land"});
    a.hop.window = h.at("window").number(.02f, 1);
    a.hop.gain = h.at("gain").number(0, 2);
    a.hop.max = int(h.at("max").number(1, 50));
    h.get("clip", a.hop.clip);
    h.get("land", a.hop.land);
    if (a.recover < a.hop.window) h.at("window").fail("must not be longer than the recover time of the ability");
  }
  if (n.has("shells")) {
    a.shells = int(n.at("shells").number(1, 99));
    a.reload = n.at("reload").number(.1f, 10);
  }
  n.get("needsRage", a.needsRage);
  const auto read = [&](const Node& list, std::vector<Effect>& to) {
    if (list.array() == 0) list.fail("must hold at least one effect");
    for (size_t i = 0; i < list.j->size(); ++i) to.push_back(readEffect(list.at(i), a.castTime));
  };
  read(n.at("effects"), a.effects);
  if (n.has("raged")) read(n.at("raged"), a.raged);
  if (!c.rage.exists() && (a.needsRage || !a.raged.empty())) n.at(a.needsRage ? "needsRage" : "raged").fail("needs a character with \"rage\"");
  return a;
}

void readCharacter(const Node& n, CharacterDef& c) {
  n.known({"id", "name", "model", "modelScale", "modelYaw", "health", "speed", "radius", "color", "clips", "abilities", "swapped", "rage", "grit"});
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
  if (n.has("rage")) {
    const Node r = n.at("rage").object();
    r.known({"full", "calm", "decay", "lasts", "refill", "speed", "reload", "clipPrefix", "meter"});
    c.rage.full = r.at("full").number(1, 100000);
    r.get("calm", c.rage.calm, 0, 600);
    r.get("decay", c.rage.decay, 0, 10);
    r.get("lasts", c.rage.lasts, .5f, 600);
    r.get("refill", c.rage.refill, 0, 1);
    r.get("speed", c.rage.speed, .1f, 3);
    r.get("reload", c.rage.reload, .1f, 10);
    r.get("clipPrefix", c.rage.clipPrefix);
    r.get("meter", c.rage.meter);
  }
  if (n.has("grit")) {
    const Node g = n.at("grit").object();
    g.known({"share", "time"});
    c.grit.share = g.at("share").number(0, .9f);
    c.grit.time = g.at("time").number(.1f, 60);
  }
  const Node abilities = n.at("abilities").object();
  const char* names[SlotCount] = {"attack", "skill", "dash", "skill2", "skill3", "ult", "alt_attack", "swap_back"};
  abilities.known({names[0], names[1], names[2], names[3], names[4], names[5], names[6], names[7]});
  bool swaps = false;
  for (int s = 0; s < SlotCount; ++s) {
    if (s > Dash && !abilities.has(names[s])) continue;
    c.abilities[s] = readAbility(abilities.at(names[s]), c);
    if (s != Attack && c.abilities[s].shells > 0) abilities.at(names[s]).at("shells").fail("only works for \"attack\"");
    for (const Effect& e : c.abilities[s].effects) {
      if (e.kind != EffectKind::SwapWeapon) continue;
      if ((e.shots > 0) != (s == Ult) || (e.shots == 0) != (s == SwapBack)) abilities.at(names[s]).fail("may not swap weapons like this: \"ult\" takes the other weapon out with \"shots\" above zero, \"swap_back\" puts it away with 0");
      swaps |= s == Ult;
    }
  }
  if (swaps) {
    abilities.at("alt_attack"), abilities.at("swap_back");
    if (c.abilities[SwapBack].effects[0].kind != EffectKind::SwapWeapon) abilities.at("swap_back").fail("must hold a swap_weapon effect");
  }
  if (n.has("swapped")) {
    const Node w = n.at("swapped").object();
    w.known({"name", "clipPrefix", "speed"});
    w.get("name", c.swap.name);
    w.get("clipPrefix", c.swap.clipPrefix);
    w.get("speed", c.swap.speed, .1f, 3);
  }
}

template <class Fn> void each(const Node& n, const char* key, Fn fn) {
  if (!n.has(key)) return;
  const Node list = n.at(key);
  for (size_t i = 0, count = list.array(); i < count; ++i) fn(list.at(i));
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
