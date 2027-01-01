#include "kit.h"
#include <map>
#include <glm/gtc/matrix_transform.hpp>
#include "platform.h"
#include "sim/json_reader.h"
namespace vor {
namespace {
using jsonio::Node;
using jsonio::kDeg;

class Reader {
public:
  Reader(Renderer& r, ModelId body, const CharacterDef& def, Kit& kit) : r_(r), body_(body), def_(def), kit_(kit) {}
  void read(const Node& n) {
    n.known({"folder", "coil", "bell", "strafe", "upper", "hand", "torso", "hidden", "stances", "hit", "death", "stunned", "weapons", "swap", "enter", "arrive", "win", "jump", "abilities", "props", "things", "carried", "beam", "rings", "draw", "draft", "order", "cards", "charge", "edge", "source", "glide", "land", "tear", "glider", "play", "grand", "keys", "falter", "finish", "sharp", "choir", "upright", "face", "mask"});
    n.get("folder", folder_);
    n.get("strafe", kit_.strafe);
    kit_.upperNode = node(n, "upper");
    kit_.handNode = node(n, "hand");
    jsonio::each(n, "torso", [&](const Node& t) { kit_.torso.push_back(r_.node(body_, t.string())); });
    jsonio::each(n, "hidden", [&](const Node& t) { if (int i = r_.node(body_, t.string()); i >= 0) kit_.hidden.push_back(i); });
    const Node props = n.has("props") ? n.at("props").object() : Node{nullptr, ""};
    if (props.j) for (const auto& item : props.j->items()) { propAt_[item.key()] = int(kit_.props.size()); kit_.props.push_back({}); kit_.props.back().name = item.key(); }
    if (props.j) for (const auto& item : props.j->items()) readProp(props.at(item.key()), kit_.props[size_t(propAt_[item.key()])]);
    const Node stances = n.at("stances").object();
    for (const auto& item : stances.j->items()) readStance(stances.at(item.key()), item.key());
    if (kit_.stances.empty()) stances.fail("must hold at least one stance");
    for (auto [key, m] : {std::pair{"hit", &kit_.hit}, std::pair{"stunned", &kit_.stunned}, std::pair{"death", &kit_.death}})
      if (ClipRef c = clip(n, key)) { m->clips = {c}; m->length = c.duration; }
    kit_.hit.upper = true;
    jsonio::each(n, "weapons", [&](const Node& w) { readWeapon(w); });
    for (auto [key, m] : {std::pair{"swap", &kit_.swap}, std::pair{"enter", &kit_.enter}, std::pair{"arrive", &kit_.arrive}, std::pair{"win", &kit_.win}, std::pair{"jump", &kit_.jump}, std::pair{"glide", &kit_.glide}, std::pair{"land", &kit_.land}, std::pair{"draw", &kit_.draw}, std::pair{"play", &kit_.play}, std::pair{"grand", &kit_.grand}, std::pair{"falter", &kit_.falter}, std::pair{"finish", &kit_.finish}, std::pair{"sharp", &kit_.sharp}, std::pair{"draft", &kit_.draft}, std::pair{"order", &kit_.order}, std::pair{"charge", &kit_.charge}})
      if (n.has(key)) *m = move(n.at(key));
    if (n.has("keys")) { const Node& keys = n.at("keys"); if (keys.array() != 3) keys.fail("must hold three moves, one for each key of a song"); for (size_t i = 0; i < 3; ++i) kit_.keys[i] = move(keys.at(i)); }
    n.get("upright", kit_.upright);
    jsonio::each(n, "carried", [&](const Node& h) { readHeld(h, kit_.carried); });
    if (n.has("cards")) {                       // the model of each card is named after its ability
      kit_.cards.assign(size_t(kInputSlots) * kCarried, -1);
      for (const DeckDef::Card& c : def_.deck.cards) if (c.code >= 0 && size_t(c.code) < kit_.cards.size()) {
        const Node& each = n.at("cards");
        if (each.has(c.id.c_str())) kit_.cards[size_t(c.code)] = modelOf(each.at(c.id).string());
      }
    }
    kit_.source = node(n, "source");
    if (n.has("bell")) {
      const Node bell = n.at("bell").object();
      bell.known({"clapper", "link", "head", "right", "left"});
      BellLook& b = kit_.bell;
      b.clapper = model(bell, "clapper"), b.link = model(bell, "link"), b.head = node(bell, "head");
      for (int side = 0; side < 2; ++side) {
        const Node arm = bell.at(side ? "left" : "right");
        if (arm.array() != 3) arm.fail("must name three nodes: the upper arm, the forearm and the hand");
        for (size_t i = 0; i < 3; ++i) b.arm[side][i] = r_.node(body_, arm.at(i).string());
      }
    }
    if (n.has("coil")) {
      const Node coil = n.at("coil").object();
      coil.known({"pieces", "tail", "hood", "skull", "neck", "radius", "length", "head", "lift", "low"});
      CoilLook& c = kit_.coil;
      jsonio::each(coil, "pieces", [&](const Node& p) { if (const ModelId id = modelOf(p.string()); id >= 0) c.pieces.push_back(id); });
      c.tail = model(coil, "tail"), c.neck = node(coil, "neck");
      if (coil.has("hood")) c.hood = model(coil, "hood"), c.skull = node(coil, "skull");
      coil.get("radius", c.radius, .01f, 10); coil.get("length", c.length, .01f, 20); coil.get("lift", c.lift, -2, 5); coil.get("low", c.low, -2, 5);
      if (coil.has("head")) { const Node h = coil.at("head"); if (h.array() != 2) h.fail("must be two numbers: on the smallest one and on the largest one"); c.head = {h.at(0).number(.05f, 10), h.at(1).number(.05f, 10)}; }
    }
    kit_.face = node(n, "face"), kit_.mask = model(n, "mask");
    kit_.choir = model(n, "choir"), kit_.tear = model(n, "tear"), kit_.glider = model(n, "glider");
    if (n.has("edge")) {
      const Node edge = n.at("edge").object();
      edge.known({"model", "points"});
      kit_.edged = model(edge, "model");
      jsonio::each(edge, "points", [&](const Node& p) { kit_.edge.push_back(p.vec3(-10, 10)); });
      if (kit_.edge.size() < 2) edge.at("points").fail("must hold at least two points");
    }
    if (n.has("beam")) kit_.beam = n.at("beam").vec3(0, 100);
    if (n.has("abilities")) {
      const Node list = n.at("abilities").object();
      for (const auto& item : list.j->items()) kit_.abilities.push_back({item.key(), move(list.at(item.key()))});
    }
    kit_.things.resize(def_.things.size());
    if (n.has("rings")) for (size_t i = 0, count = std::min(n.at("rings").array(), size_t(kRarities)); i < count; ++i) kit_.rings[i] = modelOf(n.at("rings").at(i).string());
    if (n.has("things")) {
      const Node list = n.at("things").object();
      for (const auto& item : list.j->items()) {
        const Node look = list.at(item.key());
        size_t at = 0;
        while (at < def_.things.size() && def_.things[at].id != item.key()) ++at;
        if (at == def_.things.size()) look.fail("is not a thing of this character");
        readThing(look, kit_.things[at]);
      }
    }
  }
private:
  ModelId model(const Node& n, const char* key) {
    return n.has(key) ? modelOf(n.at(key).string()) : -1;
  }
  ModelId modelOf(const std::string& name) {
    std::string error;
    const ModelId id = r_.loadModel(folder_ + name + ".glb", error);
    if (id < 0 && !std::exchange(warned_[name], true)) logLine("left out " + name + ": " + error);
    return id;
  }
  ClipRef clipOf(ModelId m, const std::string& name) {
    const auto& clips = r_.info(m).clips;
    for (size_t i = 0; i < clips.size(); ++i) if (clips[i].name == name) return {int(i), clips[i].duration};
    if (m >= 0 && !std::exchange(warned_[name + "@" + std::to_string(m)], true)) logLine("a kit asks for the clip " + name + ", which its model doesn't have");
    return {};
  }
  ClipRef clip(const Node& n, const char* key, ModelId m) { return n.has(key) ? clipOf(m, n.at(key).string()) : ClipRef{}; }
  ClipRef clip(const Node& n, const char* key) { return clip(n, key, body_); }
  int node(const Node& n, const char* key) {
    if (!n.has(key)) return -1;
    const std::string name = n.at(key).string();
    const int i = r_.node(body_, name);
    if (i < 0) logLine("a kit asks for the node " + name + ", which its model doesn't have");
    return i;
  }
  int prop(const Node& n, const char* key) {
    if (!n.has(key)) return -1;
    const auto it = propAt_.find(n.at(key).string());
    if (it == propAt_.end()) n.at(key).fail("is \"" + n.at(key).string() + "\", which is not listed in \"props\"");
    return it->second;
  }
  void readStance(const Node& n, const std::string& name) {
    n.object().known({"idle", "run", "strides", "aim"});
    Stance s;
    s.name = name;
    s.idle = clip(n, "idle"), s.aim = clip(n, "aim");
    const Node run = n.at("run");
    if (run.j->is_string()) s.run[0] = clip(n, "run");
    else { if (run.array() != 4) run.fail("must be one clip, or four: forward, left, back, right"); for (size_t i = 0; i < 4; ++i) s.run[i] = clipOf(body_, run.at(i).string()); }
    if (n.has("strides")) { const Node l = n.at("strides"); if (l.array() != 4) l.fail("must be four numbers: forward, left, back, right"); for (size_t i = 0; i < 4; ++i) s.stride[i] = l.at(i).number(.1f, 20); }
    kit_.stances.push_back(s);
  }
  void readProp(const Node& n, PropKind& p) {
    n.object().known({"model", "scale", "yaw", "lift", "steps"});
    p.model = model(n, "model");
    n.get("scale", p.scale, .001f, 100); n.get("yaw", p.yaw, -360, 360, kDeg); n.get("lift", p.lift, -5, 20);
    jsonio::each(n, "steps", [&](const Node& s) {
      s.object().known({"clip", "seconds", "rate"});
      PropStep step;
      step.clip = clip(s, "clip", p.model);
      s.get("seconds", step.seconds, 0, 3600); s.get("rate", step.rate, .05f, 20);
      step.clip.duration /= step.rate;
      p.steps.push_back(step);
    });
  }
  void readThing(const Node& n, ThingLook& t) {
    n.object().known({"model", "under", "scale", "yaw", "lift", "spin", "tall", "rise", "glow", "fade", "arm", "idle", "strike", "trigger", "expire", "destroyed", "rate", "drop", "icon", "storey", "hidden", "tilt", "flare", "front", "radiant"});
    t.model = model(n, "model"); t.under = model(n, "under");
    n.get("scale", t.scale, .001f, 100); n.get("yaw", t.yaw, -360, 360, kDeg); n.get("lift", t.lift, -5, 20); n.get("spin", t.spin, -20, 20); n.get("tall", t.tall, .01f, 10); n.get("rise", t.rise, 0, 5); n.get("storey", t.storey, 0, 5);
    jsonio::each(n, "hidden", [&](const Node& h) { if (const int i = r_.node(t.model, h.string()); i >= 0) t.hidden.push_back(i); });
    n.get("fade", t.fade); n.get("front", t.front); n.get("radiant", t.radiant);
    if (n.has("glow")) t.glow = n.at("glow").vec3(0, 100);
    if (n.has("flare")) t.flare = n.at("flare").vec3(0, 100);
    t.arm = clip(n, "arm", t.model); t.idle = clip(n, "idle", t.model); t.strike = clip(n, "strike", t.model); t.expire = clip(n, "expire", t.model); t.destroyed = clip(n, "destroyed", t.model);
    jsonio::each(n, "trigger", [&](const Node& c) { if (ClipRef r = clipOf(t.model, c.string())) t.trigger.push_back(r); });
    n.get("rate", t.rate, .05f, 20); n.get("drop", t.drop, 0, 50); n.get("tilt", t.tilt, -360, 360, kDeg);
    for (ClipRef& c : t.trigger) c.duration /= t.rate;
    if (n.has("icon")) { std::string error; t.icon = r_.loadPicture(n.at("icon").string(), error); if (t.icon < 0) logLine("left out a picture: " + error); }
  }
  void readWeapon(const Node& n) {
    n.object().known({"model", "offset", "stance", "fire", "ownFire", "reload", "ownReload", "kick", "muzzle"});
    Weapon w;
    w.model = model(n, "model");
    if (n.has("offset")) w.offset = n.at("offset").vec3(-5, 5);
    const std::string stance = n.at("stance").string();
    w.stance = -1;
    for (size_t i = 0; i < kit_.stances.size(); ++i) if (kit_.stances[i].name == stance) w.stance = int(i);
    if (w.stance < 0) n.at("stance").fail("is \"" + stance + "\", which is not listed in \"stances\"");
    w.fire = move(n.at("fire")); w.ownFire = clip(n, "ownFire", w.model);
    if (n.has("reload")) { w.reload = move(n.at("reload")); w.reload.fit = true; }
    w.ownReload = clip(n, "ownReload", w.model);
    if (n.has("kick")) { const glm::vec3 k = n.at("kick").vec3(0, 45); w.kick = k.x * kDeg, w.kickSide = k.y * kDeg, w.kickBack = k.z; }
    if (n.has("muzzle")) w.muzzle = n.at("muzzle").vec3(-5, 5);
    else if (w.model >= 0) w.muzzle = {0, .04f, r_.info(w.model).boundsMax.z};
    kit_.weapons.push_back(std::move(w));
  }
  glm::mat4 placed(const Node& n, const char* offset, const char* turn) {
    glm::mat4 m(1);
    if (n.has(offset)) m = glm::translate(m, n.at(offset).vec3(-5, 5));
    if (n.has(turn)) {                   // degrees around x, y and z
      const glm::vec3 a = n.at(turn).vec3(-360, 360) * kDeg;
      for (int axis : {1, 0, 2}) m = glm::rotate(m, a[axis], glm::vec3(axis == 0, axis == 1, axis == 2));
    }
    return m;
  }
  void readHeld(const Node& h, std::vector<HeldThing>& to) {
    h.object().known({"model", "node", "clip", "offset", "turn", "scale", "from", "until"});
    HeldThing t;
    t.model = model(h, "model");
    t.node = h.has("node") ? node(h, "node") : kit_.handNode;
    t.clip = clip(h, "clip", t.model);
    t.offset = placed(h, "offset", "turn");
    float scale = 1;
    h.get("scale", scale, .01f, 100);
    t.offset = glm::scale(t.offset, glm::vec3(scale));
    h.get("from", t.from, 0, 60); h.get("until", t.until, 0, 60);
    if (t.model >= 0 && t.node >= 0) to.push_back(t);
  }
  Move move(const Node& n) {
    n.object().known({"clip", "clips", "either", "upper", "strike", "fit", "bare", "away", "held", "spawn", "show", "showFrom", "shot", "lastShot", "shotScale", "shotSpin", "glow", "glowAt", "drop", "hop", "hopFrom", "hopTo", "lands", "shotOffset", "shotTurn", "sweep"});
    Move m;
    if (ClipRef c = clip(n, "clip")) m.clips.push_back(c);
    jsonio::each(n, "clips", [&](const Node& c) { if (ClipRef r = clipOf(body_, c.string())) m.clips.push_back(r); });
    jsonio::each(n, "either", [&](const Node& c) { if (ClipRef r = clipOf(body_, c.string())) m.either.push_back(r); });
    for (const ClipRef& c : m.clips) m.length += c.duration;
    n.get("upper", m.upper); n.get("strike", m.strike, 0, 60); n.get("fit", m.fit); n.get("bare", m.bare); n.get("away", m.away);
    jsonio::each(n, "held", [&](const Node& h) { readHeld(h, m.held); });
    jsonio::each(n, "spawn", [&](const Node& s) {
      s.object().known({"prop", "at"});
      Spawn o;
      o.prop = prop(s, "prop");
      s.get("at", o.at, 0, 60);
      m.spawns.push_back(o);
    });
    jsonio::each(n, "show", [&](const Node& s) { if (int i = r_.node(body_, s.string()); i >= 0) m.shown.push_back(i); });
    n.get("showFrom", m.shownFrom, 0, 60);
    m.shot = model(n, "shot"); m.lastShot = model(n, "lastShot");
    n.get("shotScale", m.shotScale, .01f, 100); n.get("shotSpin", m.shotSpin, -100, 100);
    m.shotPose = placed(n, "shotOffset", "shotTurn");
    if (n.has("sweep")) m.sweep = int(n.at("sweep").number(-1, 1));
    if (n.has("lands")) m.lands = int(n.at("lands").number(0, 16));
    if (n.has("glow")) m.glow = n.at("glow").vec3(0, 100);
    n.get("glowAt", m.glowAt, 0, 60);
    n.get("drop", m.drop, 0, 50); n.get("hop", m.hop, 0, 10); n.get("hopFrom", m.hopFrom, 0, 60); m.hopTo = m.length; n.get("hopTo", m.hopTo, 0, 60);
    return m;
  }

  Renderer& r_;
  ModelId body_;
  const CharacterDef& def_;
  Kit& kit_;
  std::string folder_;
  std::map<std::string, int> propAt_;
  std::map<std::string, bool> warned_;
};
}

bool loadKit(Renderer& renderer, const std::string& path, ModelId body, const CharacterDef& def, Kit& out, std::string& error) {
  return jsonio::load(path, out, error, [&](const Node& n, Kit& fresh) { Reader(renderer, body, def, fresh).read(n); });
}
}
