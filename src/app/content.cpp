#include "content.h"
#include "flat_view.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <glm/gtc/matrix_transform.hpp>
#include "mathx.h"
#include "platform.h"
namespace fs = std::filesystem;
namespace vor {
namespace {
constexpr const char* kPlaceholder = "models/placeholder_fighter.glb";

std::string lower(std::string s) { for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; }
std::string narrow(const fs::path& p) { auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }

// ---- clips ----
int findClip(const std::vector<ClipInfo>& clips, const std::string& name) {
  if (name.empty()) return -1;
  for (size_t i = 0; i < clips.size(); ++i) if (clips[i].name == name) return int(i);
  std::string want = lower(name);
  for (size_t i = 0; i < clips.size(); ++i) {
    std::string have = lower(clips[i].name);   // exporters like to prefix the armature: "Armature|idle"
    if (have == want || (have.size() > want.size() && have.ends_with(want) && std::strchr("|:/", have[have.size() - want.size() - 1]))) return int(i);
  }
  return -1;
}
const std::string* mapped(const CharacterDef& def, const std::string& role) {
  for (const auto& c : def.clips) if (c.first == role) return &c.second;
  return nullptr;
}
int findRole(const CharacterDef& def, const std::vector<ClipInfo>& clips, std::initializer_list<const char*> names, const std::string& prefix = "") {
  for (const char* n : names) {
    if (!prefix.empty()) {
      const std::string* m = mapped(def, n);
      if (int c = findClip(clips, prefix + (m ? *m : n)); c >= 0) return c;
    }
    if (const std::string* m = mapped(def, n)) if (int c = findClip(clips, *m); c >= 0) return c;
    if (int c = findClip(clips, n); c >= 0) return c;
  }
  return -1;
}
// Optional tuning numbers live beside the clip names, e.g. "attack.strike": "0.4" or "run.stride": "3.1".
float tuning(const CharacterDef& def, const std::string& key, float fallback) {
  const std::string* s = mapped(def, key);
  if (!s) return fallback;
  char* end = nullptr;
  float v = std::strtof(s->c_str(), &end);
  return end != s->c_str() && v > 0 ? v : fallback;
}
ClipSet resolveClips(const CharacterDef& def, const std::vector<ClipInfo>& clips, const std::string& prefix = "") {
  ClipSet r;
  r.idle = findRole(def, clips, {"idle", "Idle"}, prefix);
  r.run = findRole(def, clips, {"run", "Running_A"}, prefix);
  r.hit = findRole(def, clips, {"hit", "Hit_A"}, prefix);
  r.death = findRole(def, clips, {"death", "Death_A"}, prefix);
  if (r.run < 0) r.run = r.idle;
  if (r.hit < 0) r.hit = r.idle;
  r.runStride = tuning(def, "run.stride", r.runStride);
  if (!prefix.empty()) r.runStride = tuning(def, prefix + "run.stride", r.runStride);
  r.muzzle = {tuning(def, "muzzle.forward", r.muzzle.x), tuning(def, "muzzle.height", r.muzzle.y)};
  if (!prefix.empty()) r.muzzle = {tuning(def, prefix + "muzzle.forward", r.muzzle.x), tuning(def, prefix + "muzzle.height", r.muzzle.y)};
  const char* roles[SlotCount] = {"attack", "cast", "dash", "cast", "cast", "cast", "attack", "cast"};
  const char *shoot = "1H_Ranged_Shoot", *throwing = "Throw", *spell = "Spellcast_Shoot";
  const char* kaykit[SlotCount] = {"1H_Melee_Attack_Slice_Diagonal", spell, "Dodge_Forward", throwing, throwing, spell, shoot, spell};
  const float strikes[SlotCount] = {0.35f, 0.36f, 0.12f, 0.36f, 0.36f, 0.36f, 0.1f, 0.36f};
  for (int s = 0; s < SlotCount; ++s) {
    if (!def.abilities[s].exists()) continue;
    const std::string& own = def.abilities[s].clip;
    int c = own.empty() ? -1 : findRole(def, clips, {own.c_str()}, prefix);
    if (s == Dash) r.leaps = c >= 0;
    if (c < 0) c = findRole(def, clips, {roles[s], kaykit[s]}, prefix);
    if (c < 0) c = r.idle;
    if (c < 0) continue;
    float d = clips[size_t(c)].duration;
    // The clips of creatures are made for their moves and run as they are.
    const float natural = def.summon.life > 0 && d > 0 ? std::max(.01f, def.abilities[s].effects.front().at / d) : strikes[s];
    float strike = tuning(def, std::string(roles[s]) + ".strike", natural);
    if (!own.empty()) strike = tuning(def, own + ".strike", strike);
    r.ability[s] = {c, d, std::min(strike, 0.95f) * d};
  }
  const HopDef& hop = def.abilities[Dash].hop;
  const auto extra = [&](const std::string& name, ClipSet::Action& to) {
    if (int c = name.empty() ? -1 : findRole(def, clips, {name.c_str()}, prefix); c >= 0) to = {c, clips[size_t(c)].duration, 0};
  };
  r.chain = r.ability[Dash];
  extra(hop.clip, r.chain);
  extra(hop.land, r.land);
  if (def.abilities[Attack].shells > 0) extra("reload", r.reload);
  if (def.rage.exists()) extra("roar", r.roar);
  if (def.summon.life > 0) {
    extra("spawn", r.enter);
    if (r.enter.clip < 0) extra("entrance", r.enter);
    extra("tribute", r.tribute);
  }
  return r;
}

// ---- generated geometry for the fallback arena ----
struct Mesh { std::vector<glm::vec3> pos, normal; std::vector<uint32_t> index; };
void addFace(Mesh& m, std::initializer_list<glm::vec3> corners, glm::vec3 n) {
  uint32_t base = uint32_t(m.pos.size());
  for (glm::vec3 c : corners) { m.pos.push_back(c); m.normal.push_back(n); }
  for (uint32_t i = 2; i < corners.size(); ++i) m.index.insert(m.index.end(), {base, base + i - 1, base + i});
}
Mesh unitBox() {   // 1 x 1 x 1 standing on y = 0, open at the bottom
  Mesh m;
  addFace(m, {{-.5f, 1, .5f}, {.5f, 1, .5f}, {.5f, 1, -.5f}, {-.5f, 1, -.5f}}, {0, 1, 0});
  for (int i = 0; i < 4; ++i) {
    float a = float(i) * kPi / 2;
    glm::vec3 n(std::sin(a), 0, std::cos(a)), s(n.z, 0, -n.x), c = n * .5f;
    addFace(m, {c - s * .5f, c + s * .5f, c + s * .5f + glm::vec3(0, 1, 0), c - s * .5f + glm::vec3(0, 1, 0)}, n);
  }
  return m;
}
Mesh unitCylinder() { // radius 1, height 1
  Mesh m;
  constexpr int k = 28;
  for (int i = 0; i < k; ++i) {
    float a = float(i) * 2 * kPi / k, b = float(i + 1) * 2 * kPi / k;
    glm::vec3 p(std::sin(a), 0, std::cos(a)), q(std::sin(b), 0, std::cos(b)), up(0, 1, 0);
    uint32_t base = uint32_t(m.pos.size());
    for (glm::vec3 v : {p, q, q + up, p + up}) { m.pos.push_back(v); m.normal.push_back(glm::vec3(v.x, 0, v.z)); }
    m.index.insert(m.index.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    addFace(m, {up, p + up, q + up}, up);
  }
  return m;
}
bool writeGlb(const fs::path& path, const Mesh& m) {
  glm::vec3 lo(1e9f), hi(-1e9f);
  for (glm::vec3 v : m.pos) { lo = glm::min(lo, v); hi = glm::max(hi, v); }
  size_t vb = m.pos.size() * 12, ib = m.index.size() * 4;
  auto n = [](size_t v) { return std::to_string(v); };
  auto v3 = [](glm::vec3 v) { return "[" + std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z) + "]"; };
  std::string json = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
    "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.36,0.36,0.4,1],\"metallicFactor\":0,\"roughnessFactor\":0.88}}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2,\"material\":0}]}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":" + n(m.pos.size()) + ",\"type\":\"VEC3\",\"min\":" + v3(lo) + ",\"max\":" + v3(hi) + "},"
    "{\"bufferView\":1,\"componentType\":5126,\"count\":" + n(m.pos.size()) + ",\"type\":\"VEC3\"},"
    "{\"bufferView\":2,\"componentType\":5125,\"count\":" + n(m.index.size()) + ",\"type\":\"SCALAR\"}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":" + n(vb) + "},{\"buffer\":0,\"byteOffset\":" + n(vb) + ",\"byteLength\":" + n(vb) + "},"
    "{\"buffer\":0,\"byteOffset\":" + n(2 * vb) + ",\"byteLength\":" + n(ib) + "}],\"buffers\":[{\"byteLength\":" + n(2 * vb + ib) + "}]}";
  while (json.size() % 4) json += ' ';
  std::ofstream f(path, std::ios::binary);
  auto word = [&](uint32_t w) { f.write(reinterpret_cast<const char*>(&w), 4); };
  uint32_t bin = uint32_t(2 * vb + ib);
  word(0x46546C67u); word(2); word(uint32_t(28 + json.size() + bin));
  word(uint32_t(json.size())); word(0x4E4F534Au); f.write(json.data(), std::streamsize(json.size()));
  word(bin); word(0x004E4942u);
  f.write(reinterpret_cast<const char*>(m.pos.data()), std::streamsize(vb));
  f.write(reinterpret_cast<const char*>(m.normal.data()), std::streamsize(vb));
  f.write(reinterpret_cast<const char*>(m.index.data()), std::streamsize(ib));
  return bool(f);
}
// The renderer only takes files, so the shape goes through a temporary one.
ModelId loadGenerated(Renderer& renderer, const std::string& assetDir, const char* name, const Mesh& mesh) {
  std::error_code ec;
  fs::path dir = fs::temp_directory_path(ec);
  if (ec) return -1;
  fs::path file = dir / (std::string("voracity_") + name + "_" + std::to_string(reinterpret_cast<uintptr_t>(&mesh) & 0xffffff) + ".glb");
  if (!writeGlb(file, mesh)) { fs::remove(file, ec); return -1; }
  std::string error;
  ModelId id = renderer.loadModel(narrow(file), error);
  if (id < 0) {
    fs::path rel = fs::relative(file, fs::path(assetDir), ec);
    if (!ec && !rel.empty()) id = renderer.loadModel(narrow(rel), error);
  }
  if (id < 0) logLine("could not load the generated " + std::string(name) + ": " + error);
  fs::remove(file, ec);
  return id;
}

ArenaDef fallbackArena() {
  ArenaDef a;
  a.name = "Training ground";
  a.half = {14, 10};
  auto box = [&](float x, float y, float hx, float hy, float angle, bool low) { Wall w; w.center = {x, y}; w.half = {hx, hy}; w.angle = angle; w.low = low; a.walls.push_back(w); };
  auto pillar = [&](float x, float y, float r) { Wall w; w.center = {x, y}; w.half = {r, r}; w.circle = true; a.walls.push_back(w); };
  for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) pillar(sx * 6.5f, sy * 4.6f, 0.8f);
  box(0, -5.6f, 2.2f, 0.4f, 0, false); box(0, 5.6f, 2.2f, 0.4f, 0, false);
  box(-2.6f, 0, 0.35f, 1.3f, 0, true); box(2.6f, 0, 0.35f, 1.3f, 0, true);
  a.spawns = {{-9, 0}, {9, 0}};
  for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) a.lights.push_back({{sx * 11.5f, 1.7f, sy * 8.f}, {9.f, 3.8f, 1.2f}, 8.f, true});
  return a;
}
// Slabs, pillars and a border built straight from the collision shapes.
void buildPlainScenery(Renderer& renderer, const std::string& assetDir, Content& c) {
  ModelId box = loadGenerated(renderer, assetDir, "box", unitBox());
  ModelId cylinder = loadGenerated(renderer, assetDir, "cylinder", unitCylinder());
  const ArenaDef& a = c.arena;
  if (box < 0 || cylinder < 0) {
    for (const Wall& w : a.walls) {
      Decal d; d.pos = w.center; d.color = {.5f, .5f, .6f, .8f};
      if (w.circle) { d.shape = DecalShape::Disc; d.size = {w.half.x, 0}; }
      else { glm::vec2 along = dirOf(w.angle); d.shape = DecalShape::Line; d.angle = w.angle; d.pos = w.center - along * w.half.y; d.size = {w.half.y * 2, w.half.x * 2}; }
      c.scenery2d.push_back(d);
    }
    return;
  }
  Random rng(7);
  auto add = [&](ModelId id, glm::vec3 pos, float yaw, glm::vec3 scale, glm::vec3 tint, bool shadow) {
    Instance i; i.model = id; i.tint = glm::vec4(tint, 1); i.castShadow = shadow; i.still = true;
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), pos), yaw, glm::vec3(0, 1, 0)), scale);
    c.scenery.push_back(i);
  };
  add(box, {0, -.6f, 0}, 0, {a.half.x * 2 + 60, .5f, a.half.y * 2 + 60}, glm::vec3(.12f, .13f, .17f), false);
  constexpr float tile = 2;
  int nx = int(std::ceil(a.half.x / tile)) + 1, ny = int(std::ceil(a.half.y / tile)) + 1;
  for (int x = -nx; x < nx; ++x) for (int y = -ny; y < ny; ++y) {
    float shade = rng.range(.26f, .36f);
    add(box, {(float(x) + .5f) * tile, -.2f, (float(y) + .5f) * tile}, 0, {tile - .05f, .2f, tile - .05f}, glm::vec3(shade, shade * .97f, shade * 1.02f), false);
  }
  constexpr float rim = .6f;
  for (float s : {-1.f, 1.f}) {
    add(box, {0, 0, s * (a.half.y + rim / 2)}, 0, {a.half.x * 2 + rim * 2, .55f, rim}, glm::vec3(.6f), true);
    add(box, {s * (a.half.x + rim / 2), 0, 0}, 0, {rim, .55f, a.half.y * 2}, glm::vec3(.6f), true);
  }
  for (const Wall& w : a.walls) {
    float h = w.low ? .7f : 2.f;
    if (w.circle) { add(cylinder, ground(w.center), 0, {w.half.x, h, w.half.x}, glm::vec3(.6f), true); add(cylinder, ground(w.center, h), 0, {w.half.x * 1.12f, .18f, w.half.x * 1.12f}, glm::vec3(.75f), true); }
    else { add(box, ground(w.center), w.angle, {w.half.x * 2, h, w.half.y * 2}, glm::vec3(w.low ? .8f : .6f), true); }
  }
  for (const LightDef& l : a.lights) if (l.flicker) add(cylinder, {l.pos.x, 0, l.pos.z}, 0, {.28f, std::max(.2f, l.pos.y - .3f), .28f}, glm::vec3(.7f), true);
}

std::string pathOf(const fs::path& assets, const std::string& name) {   // the folder "models" may be left out
  std::error_code ec;
  return !fs::exists(assets / fs::path(name), ec) && fs::exists(assets / "models" / fs::path(name), ec) ? "models/" + name : name;
}
ModelId loadFrom(Renderer& r, const fs::path& assets, const std::string& name, std::string& error) { return r.loadModel(pathOf(assets, name), error); }
}

// Windows line ends don't make other rules.
static std::string rulesIn(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  std::string text((std::istreambuf_iterator<char>(in)), {});
  std::erase(text, '\r');
  return text + '\0';
}

std::vector<int> Content::family(int index) const {
  std::vector<int> all{index};
  const auto visit = [&](const std::vector<Effect>& list) {
    for (const Effect& e : list)
      if ((e.kind == EffectKind::Summon || e.kind == EffectKind::Become) && e.index >= 0 && std::find(all.begin(), all.end(), e.index) == all.end()) all.push_back(e.index);
  };
  for (size_t i = 0; i < all.size(); ++i) {
    const CharacterDef& d = defs[size_t(all[i])];
    for (int s = 0; s < SlotCount; ++s) for (int n = 0; n < d.choices(s); ++n) visit(d.ability(s, n).effects);
    if (const int fly = d.swarm.index; fly >= 0 && std::find(all.begin(), all.end(), fly) == all.end()) all.push_back(fly);
  }
  for (const ArenaDef::Camp& c : arena.camps) for (const std::string& id : c.who) if (const int i = find(id); i >= 0 && std::find(all.begin(), all.end(), i) == all.end()) all.push_back(i);
  return all;
}
Content::Ready Content::state(int index) const {
  if (index < 0 || size_t(index) >= defs.size()) return Ready::Failed;
  bool all = true;
  for (int i : family(index)) if (looks[size_t(i)].model < 0) { if (failed_.count(i)) return Ready::Failed; all = false; }
  return all ? Ready::Yes : Ready::No;
}
std::string Content::problem(int index) const {
  if (index < 0 || size_t(index) >= defs.size()) return "There is no such character.";
  for (int i : family(index)) if (const auto it = failed_.find(i); it != failed_.end()) return it->second;
  return {};
}
bool Content::prepare(int index, std::string& error) {
  if (index < 0 || size_t(index) >= defs.size()) { error = "There is no such character."; return false; }
  bool all = true;
  for (int i : family(index)) {
    std::string problem;
    if (prepareOne(i, problem)) { failed_.erase(i); continue; }
    failed_[i] = problem;
    if (all) error = problem;
    all = false;
  }
  return all;
}
bool Content::prepareOne(int index, std::string& error) {
  CharacterLook& look = looks[size_t(index)];
  if (look.model >= 0) return true;
  const CharacterDef& def = defs[size_t(index)];
  const fs::path assets(assetDir);
  std::string problem;
  std::error_code ec;
  look.model = loadFrom(*renderer, assets, def.model, problem);
  if (look.model >= 0) { look.scale = def.modelScale; look.yaw = def.modelYaw; }
  else {
    logLine("using the placeholder model for " + def.name + ": " + problem);
    look.model = renderer->loadModel(kPlaceholder, problem);
    if (look.model < 0) { error = "The model for " + def.name + " and its replacement could not be loaded. " + problem; return false; }
    look.scale = 1.85f / std::max(.5f, renderer->info(look.model).boundsMax.y);
  }
  const ModelInfo& info = renderer->info(look.model);
  look.info = info.clips;
  look.clips = resolveClips(def, info.clips);
  look.swapped = def.swap.clipPrefix.empty() ? look.clips : resolveClips(def, info.clips, def.swap.clipPrefix);
  look.raged = def.rage.clipPrefix.empty() ? look.clips : resolveClips(def, info.clips, def.rage.clipPrefix);
  look.rig = Rig::of(renderer->nodes(look.model));
  look.height = std::clamp(info.boundsMax.y * look.scale, 1.f, def.summon.life > 0 ? 6.f : 3.5f);
  const auto thrownBy = [&](const std::vector<Effect>& list) {
    for (const Effect& e : list)
      if (!e.model.empty() && !thrown.count(e.model))
        if (const ModelId id = loadFrom(*renderer, assets, e.model, problem); id >= 0) thrown[e.model] = id;
  };
  for (int s = 0; s < SlotCount; ++s) for (int n = 0; n < def.choices(s); ++n) AbilityDef::lists(def.ability(s, n), thrownBy);
  const fs::path file = assets / "kits" / (def.id + ".json");
  look.rig.measure(*renderer, look.model, look.clips.idle);
  if (!fs::exists(file, ec)) return true;
  auto kit = std::make_shared<Kit>();
  if (!loadKit(*renderer, narrow(file), look.model, def, *kit, problem)) { logLine("playing " + def.name + " without a kit: " + problem); return true; }
  if (int(kit->weapons.size()) != def.choices(Attack) && !kit->weapons.empty() && !(def.abilities[AltAttack].exists() && int(kit->weapons.size()) == def.choices(Attack) + 1)) logLine(def.name + " has a different number of weapons in its kit and in its choices for the attack");
  look.rig.measure(*renderer, look.model, kit->stances.front().idle.clip);
  look.rig.upright = kit->upright;
  kits[size_t(index)] = std::move(kit);
  if (def.swarm.index >= 0) kits[size_t(def.swarm.index)] = kits[size_t(index)];
  if (!def.eyes.exists()) return true;
  auto own = std::make_unique<Hands>();         // <model>_arms.glb and <id>_arms.json
  own->model = loadFrom(*renderer, assets, def.model.substr(0, def.model.rfind('.')) + "_arms.glb", problem);
  if (own->model < 0 || !loadKit(*renderer, narrow(assets / "kits" / (def.id + "_arms.json")), own->model, def, own->kit, problem)) { logLine("nobody will see the hands of " + def.name + ": " + problem); return true; }
  hands[size_t(index)] = std::move(own);
  return true;
}

void Content::begin(int character, bool first) {
  if (character < 0 || size_t(character) >= defs.size() || ready(character)) return;
  const auto at = std::find_if(coming_.begin(), coming_.end(), [&](const Coming& c) { return c.character == character; });
  if (at != coming_.end()) {
    if (!first || at == coming_.begin()) return;
    std::rotate(coming_.begin(), at, at + 1);
    renderer->fetch(coming_.front().files, true);
    return;
  }
  Coming coming{character, {}};
  for (int c : family(character)) if (looks[size_t(c)].model < 0) {
    failed_.erase(c);
    // A character with a folder of its own keeps everything it needs in there.
    const fs::path file(defs[size_t(c)].model), folder = file.parent_path();
    std::error_code ec;
    if (folder.empty() || folder == fs::path("models")) {
      const CharacterDef& d = defs[size_t(c)];
      const auto want = [&](const std::string& model) { if (const std::string f = pathOf(assetDir, model); std::find(coming.files.begin(), coming.files.end(), f) == coming.files.end()) coming.files.push_back(f); };
      want(d.model);
      for (int s = 0; s < SlotCount; ++s) for (int n = 0; n < d.choices(s); ++n) for (const auto* list : {&d.ability(s, n).effects, &d.ability(s, n).raged}) for (const Effect& e : *list) if (!e.model.empty()) want(e.model);
      continue;
    }
    const size_t begun = coming.files.size();
    for (fs::directory_iterator it(fs::path(assetDir) / folder, ec), end; !ec && it != end; it.increment(ec))
      if (it->path().extension() == ".glb") coming.files.push_back((folder / it->path().filename()).generic_string());
    std::sort(coming.files.begin() + std::ptrdiff_t(begun), coming.files.end());
  }
  renderer->fetch(coming.files, first);
  coming_.insert(first ? coming_.begin() : coming_.end(), std::move(coming));
}
std::vector<std::string> Content::filesOf(const ArenaDef& a) const {
  std::vector<std::string> files;
  for (const PropDef& prop : a.props) if (const std::string f = pathOf(assetDir, prop.model); std::find(files.begin(), files.end(), f) == files.end()) files.push_back(f);
  return files;
}
void Content::approach(int to) {
  if (to < 0 || size_t(to) >= arenas.size() || near(to)) return;
  if (std::any_of(coming_.begin(), coming_.end(), [&](const Coming& c) { return c.character == -1 - to; })) return;
  Coming coming{-1 - to, filesOf(arenas[size_t(to)])};
  renderer->fetch(coming.files, true);
  coming_.insert(coming_.begin(), std::move(coming));
}
bool Content::near(int to) const { return to == place || read_.count(to); }
int Content::placeOf(const ArenaDef& a) const {
  for (size_t i = 0; i < arenas.size(); ++i) if (arenas[i].name == a.name) return int(i);
  return 0;
}
void Content::enter(int to) {
  to = std::clamp(to, 0, int(arenas.size()) - 1);
  if (to == place) return;
  place = to, arena = arenas[size_t(to)];
  std::erase_if(coming_, [&](const Coming& c) { return c.character == -1 - to; });
  scenery.clear(), scenery2d.clear(), stands.clear(), paged.clear();
  covered = false, chart = -1;
  const fs::path assets(assetDir);
  const ArenaDef& a = arena;
  std::string problem;
  std::map<std::string, ModelId> loaded;
  int placed = 0;
  renderer->fetch(filesOf(a), true);    // several at a time
  for (const PropDef& prop : a.props) {
    auto [it, fresh] = loaded.try_emplace(prop.model, -1);
    if (fresh) {
      it->second = loadFrom(*renderer, assets, prop.model, problem);
      if (it->second < 0) logLine("skipping arena model " + prop.model + ": " + problem);
    }
    stands.push_back(it->second < 0 ? -1 : int(scenery.size()));
    if (it->second < 0) continue;
    ++placed;
    Instance i; i.model = it->second; i.castShadow = prop.shadow; i.seeThrough = prop.thin; i.still = true; i.reach = prop.reach;
    i.transform = glm::scale(glm::rotate(glm::translate(glm::mat4(1), prop.pos), prop.yaw, glm::vec3(0, 1, 0)), prop.scale);
    scenery.push_back(i);
  }
  if (!placed) buildPlainScenery(*renderer, assetDir, *this);
  renderer->setScenery(scenery);
  if (!a.look.cover.empty() && !(covered = renderer->loadCover(a.look.cover, problem))) logLine("the ground stays bare: " + problem);
  if (!renderer->loadPage(flat::page(a), problem)) logLine("the flat world stays empty: " + problem);
  if (!a.look.chart.empty() && (chart = renderer->loadPicture(a.look.chart, problem, 4, 3)) < 0) logLine("there is no map in the corner: " + problem);
  if (!a.environment.empty() && !renderer->loadEnvironment(a.environment, problem)) logLine("using the built-in sky: " + problem);
  read_.insert(to);
}
bool Content::proceed(float seconds) {
  const auto start = std::chrono::steady_clock::now();
  // Whatever has been read goes to the graphics card, a little per frame. Whoever has everything can come on, whether or not those before have.
  for (size_t i = 0; i < coming_.size(); ++i) {
    Coming& c = coming_[i];
    while (!c.files.empty()) {
      const auto done = std::find_if(c.files.begin(), c.files.end(), [&](const std::string& f) { return renderer->fetched(f); });
      if (done == c.files.end()) break;
      std::string ignored;                      // prepare() reports it, if the file turns out to matter
      renderer->loadModel(*done, ignored);
      c.files.erase(done);
      if (std::chrono::steady_clock::now() - start > std::chrono::duration<float>(seconds)) return false;
    }
    if (!c.files.empty()) continue;
    const int character = c.character;
    coming_.erase(coming_.begin() + std::ptrdiff_t(i));
    if (character < 0) { read_.insert(-1 - character); return coming_.empty(); }
    std::string problem;
    if (!prepare(character, problem)) logLine(problem);
    return coming_.empty();
  }
  return coming_.empty();
}

bool loadContent(Renderer& renderer, const std::string& assetDir, Content& c, std::string& error) {
  c.renderer = &renderer;
  c.assetDir = assetDir;
  const fs::path assets(assetDir);
  std::error_code ec;
  // Characters
  struct Found { fs::path file; CharacterDef def; std::string text; };
  std::vector<Found> found;
  std::string problem;
  for (fs::directory_iterator it(assets / "characters", ec), end; !ec && it != end; it.increment(ec)) {
    if (it->path().extension() != ".json") continue;
    Found f{it->path(), {}, rulesIn(it->path())};
    if (loadCharacter(narrow(f.file), f.def, problem)) {
      for (const AbilityDef& a : f.def.abilities) for (const std::string& song : a.song.files) f.text += rulesIn(fs::path(std::u8string(song.begin(), song.end())));
      found.push_back(std::move(f));
    }
    else logLine("skipping " + narrow(f.file) + ": " + problem);
  }
  const auto rank = [](const Found& f) { return f.def.hidden ? 3 : f.file.stem() == "hero" ? 0 : f.file.stem() == "rival" ? 1 : 2; };
  std::sort(found.begin(), found.end(), [&](const Found& x, const Found& y) { return std::pair(rank(x), narrow(x.file)) < std::pair(rank(y), narrow(y.file)); });
  for (Found& f : found) c.defs.push_back(std::move(f.def)), c.rules += f.text;
  if (c.defs.empty() || c.defs.front().hidden) {
    error = "No playable character was found in " + narrow(assets / "characters") + ". " + (problem.empty() ? "" : problem + " ") + "Please extract the whole download again.";
    return false;
  }
  if (!link(c.defs, problem)) logLine(problem);
  c.looks.resize(c.defs.size());
  c.kits.resize(c.defs.size()), c.hands.resize(c.defs.size());
  for (size_t i = 0; i < c.defs.size(); ++i) {
    const CharacterDef& def = c.defs[i];
    CharacterLook& look = c.looks[i];
    const auto iconOf = [&](const AbilityDef& a, int slot) {
      if (!a.icon.empty()) if (const int id = renderer.loadPicture(a.icon, problem); id >= 0) return id;
      return slot == Attack || slot == AltAttack ? 0 : slot == Dash ? 2 : 1;
    };
    for (int s = 0; s < SlotCount; ++s) {
      look.icon[s] = iconOf(def.abilities[s], s);
      if (s < kInputSlots) for (const AbilityDef& a : def.more[s]) look.choices[s].push_back(iconOf(a, s));
    }
    if (def.swarm.exists()) look.change = renderer.loadPicture("ui/" + def.id + "/switch.png", problem);
    for (const RefitDef& r : def.hangar.refits) {
      look.refits.push_back(r.icon.empty() ? -1 : renderer.loadPicture(r.icon, problem));
      if (look.refits.back() < 0) look.refits.back() = 1, logLine("the upgrade " + r.id + " goes without its picture: " + problem);
    }
    if (const std::string& art = def.deck.art; !art.empty()) {
      look.cards.assign(size_t(kInputSlots) * kCarried, -1);
      const auto card = [&](const std::string& name) {
        const int id = renderer.loadPicture(art + name + ".png", problem, 1, 2);
        if (id < 0) logLine("a card goes without its picture: " + problem);
        return id;
      };
      for (const DeckDef::Card& each : def.deck.cards) look.cards[size_t(each.code)] = card(each.id);
      for (int n = 0; n < std::min(kCarried, def.choices(Ult)); ++n) if (look.cards[size_t(Ult * kCarried + n)] < 0) look.cards[size_t(Ult * kCarried + n)] = card(def.ability(Ult, n).id);
      look.back = card("back");
    }
    if (def.rage.meter.empty()) continue;
    const auto layer = [&](const char* name) {
      const int id = renderer.loadPicture(def.rage.meter + name + ".png", problem, 8, 2);
      if (id < 0) logLine("the rage meter of " + def.name + " is drawn plainly: " + problem);
      return id;
    };
    look.meter = {layer("_back"), layer("_fill"), layer("_frame"), layer("_full_glow")};
  }
  if (ShopDef shop; !loadShop(narrow(assets / "items.json"), shop, problem) || !link(shop, c.defs, problem)) logLine("there is no shop: " + problem);
  else c.shop = std::move(shop), c.rules += rulesIn(assets / "items.json");
  for (const ItemDef& d : c.shop.items) {
    c.items.push_back(renderer.loadPicture(d.icon, problem));
    if (c.items.back() < 0) logLine("the item " + d.id + " goes without its picture: " + problem);
  }
  for (const auto& [model, file] : {std::pair<ModelId*, const char*>{&c.relicTree, "models/knellwater/tree_250_6p2_2p9_0p3_1p0_False_0p85_520.glb"}, {&c.relicWall, "models/env/wall_tall_a.glb"}, {&c.relicBell, "models/wild/omen_bell.glb"}})
    if (c.shop.relics >= 0 && (*model = renderer.loadModel(file, problem)) < 0) logLine("something of the fused items isn't seen: " + problem);
  if (!c.shop.items.empty()) c.moth = renderer.loadPicture("ui/items/fx_moth.png", problem);
  for (const LastingDef& k : lastingOf(c.defs, c.shop)) {
    c.lasting.push_back(k.icon.empty() ? -1 : renderer.loadPicture(k.icon, problem));
    if (!k.icon.empty() && c.lasting.back() < 0) logLine("the effect " + k.id + " goes without its icon: " + problem);
  }
  c.listening = renderer.loadPicture("ui/lasting/listen.png", problem);
  const auto picture = [&](const char* name, int cells) {
    const int id = renderer.loadPicture(std::string("ui/") + name, problem, cells, cells);
    if (id < 0) logLine("an effect goes without its picture: " + problem);
    return id;
  };
  c.art = {picture("grudge/fx/smoke_puff.png", 2), picture("grudge/fx/bleed_splat.png", 2), picture("grudge/fx/crater_decal_rage.png", 4), picture("maud/fx/square_edge.png", 1), picture("maud/fx/square_carving.png", 1), picture("vesna/fx/midge.png", 1)};
  for (int i = 0; i < 3; ++i) c.leaves[i] = picture(("fx/leaf_" + std::to_string(i + 1) + ".png").c_str(), 1);
  if ((c.crow = renderer.loadModel("models/env/crow.glb", problem)) < 0) logLine("no crows: " + problem);
  else {
    const std::vector<ClipInfo>& clips = renderer.info(c.crow).clips;
    for (int k = 0; const char* name : {"Idle", "Peck", "Fly", "Glide"}) { for (size_t i = 0; i < clips.size(); ++i) if (clips[i].name == name) c.crowClips[k] = int(i); ++k; }
    for (const char* name : {"folded_l", "folded_r"}) c.crowFolded.push_back(renderer.node(c.crow, name));
    for (const char* name : {"wing_l", "wing_r", "tip_l", "tip_r"}) c.crowSpread.push_back(renderer.node(c.crow, name));
  }
  // Arenas
  for (const char* name : {"knellwater.json", "ruins.json"}) {
    const fs::path file = assets / "arena" / name;
    ArenaDef a;
    if (!loadArena(narrow(file), a, problem)) { logLine("going on without an arena: " + problem); continue; }
    c.rules += rulesIn(file), c.arenas.push_back(std::move(a));
  }
  if (c.arenas.empty()) c.arenas.push_back(fallbackArena());
  for (ArenaDef& a : c.arenas) {
    if (a.spawns.empty()) a.spawns.push_back({-a.half.x * .6f, 0});
    if (a.spawns.size() < 2) a.spawns.push_back(-a.spawns[0]);
  }
  std::map<std::string, bool> breakable;
  for (const ArenaDef& a : c.arenas) for (const PropDef& p : a.props) if (p.stuff != Stuff::None) breakable[pathOf(assetDir, p.model)] |= p.stuff == Stuff::Stone || p.stuff == Stuff::Bone;
  constexpr const char* kBoxes[] = {"models/wild/coin_crate.glb", "models/wild/coin_box.glb"};
  for (const char* file : kBoxes) breakable[pathOf(assetDir, file)] |= false;
  renderer.setBreakable(breakable);
  for (int i = 0; i < 2; ++i) if ((c.boxes[i] = renderer.loadModel(kBoxes[i], problem)) < 0) logLine("no crates of one kind: " + problem);
  c.arena = c.arenas[0];                // a place to begin with; somebody still has to enter() one
  c.place = -1;
  if ((c.fang = renderer.loadModel("models/menu/fang.glb", problem)) < 0) logLine("the edge of the safe area goes without its teeth: " + problem);
  return true;
}
}
