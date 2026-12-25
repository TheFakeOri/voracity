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
  Reader(Renderer& r, ModelId body, Kit& kit) : r_(r), body_(body), kit_(kit) {}
  void read(const Node& n) {
    n.known({"folder", "strafe", "watch", "upper", "hand", "torso", "hidden", "stances", "sprint", "hit", "death", "stunned", "weapons", "swap", "enter", "arrive", "win", "abilities", "actions", "props", "carried", "beam"});
    n.get("folder", folder_);
    n.get("strafe", kit_.strafe); n.get("watch", kit_.watch);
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
    if (n.has("sprint")) { const Node s = n.at("sprint"); s.known({"clip", "stride"}); kit_.sprint = clip(s, "clip"); s.get("stride", kit_.sprintStride, .1f, 20); }
    for (auto [key, m] : {std::pair{"hit", &kit_.hit}, std::pair{"stunned", &kit_.stunned}, std::pair{"death", &kit_.death}})
      if (ClipRef c = clip(n, key)) { m->clips = {c}; m->length = c.duration; }
    kit_.hit.upper = true;
    jsonio::each(n, "weapons", [&](const Node& w) { readWeapon(w); });
    for (auto [key, m] : {std::pair{"swap", &kit_.swap}, std::pair{"enter", &kit_.enter}, std::pair{"arrive", &kit_.arrive}, std::pair{"win", &kit_.win}})
      if (n.has(key)) *m = move(n.at(key));
    jsonio::each(n, "carried", [&](const Node& h) { readHeld(h, kit_.carried); });
    if (n.has("beam")) {
      const Node b = n.at("beam").object();
      b.known({"color", "length", "halfAngle"});
      kit_.beam = b.at("color").vec3(0, 100);
      kit_.beamLength = b.at("length").number(.5f, 40);
      b.get("halfAngle", kit_.beamAngle, 1, 90, kDeg);
    }
    if (n.has("abilities")) {
      const Node list = n.at("abilities").object();
      for (const auto& item : list.j->items()) { kit_.abilities.push_back(move(list.at(item.key()))); kit_.abilities.back().id = item.key(); }
    }
    jsonio::each(n, "actions", [&](const Node& a) { kit_.actions.push_back(move(a)); });
  }
private:
  ModelId model(const Node& n, const char* key) {
    if (!n.has(key)) return -1;
    const std::string name = n.at(key).string();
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
    n.object().known({"idle", "run", "strides"});
    Stance s;
    s.name = name;
    s.idle = clip(n, "idle");
    const Node run = n.at("run");
    if (run.j->is_string()) s.run[0] = clip(n, "run");
    else { if (run.array() != 4) run.fail("must be one clip, or four: forward, left, back, right"); for (size_t i = 0; i < 4; ++i) s.run[i] = clipOf(body_, run.at(i).string()); }
    if (n.has("strides")) { const Node l = n.at("strides"); if (l.array() != 4) l.fail("must be four numbers: forward, left, back, right"); for (size_t i = 0; i < 4; ++i) s.stride[i] = l.at(i).number(.1f, 20); }
    kit_.stances.push_back(s);
  }
  void readProp(const Node& n, PropKind& p) {
    n.object().known({"model", "scale", "yaw", "lift", "spin", "radius", "steps", "loot", "glow", "limit", "follow", "under", "fills"});
    p.model = model(n, "model"); p.under = model(n, "under");
    n.get("scale", p.scale, .001f, 100); n.get("yaw", p.yaw, -360, 360, kDeg); n.get("lift", p.lift, -5, 20); n.get("spin", p.spin, -20, 20); n.get("radius", p.radius, 0, 10);
    n.get("follow", p.follow); n.get("fills", p.fills);
    if (n.has("glow")) p.glow = n.at("glow").vec3(0, 100);
    float limit = float(p.limit); n.get("limit", limit, 1, 64); p.limit = int(limit);
    jsonio::each(n, "steps", [&](const Node& s) {
      s.object().known({"clip", "seconds", "speed", "rate", "near", "light", "area", "last"});
      PropStep step;
      step.clip = clip(s, "clip", p.model);
      s.get("seconds", step.seconds, 0, 3600); s.get("speed", step.speed, 0, 30); s.get("area", step.area, 0, 20);
      s.get("rate", step.rate, .05f, 20); s.get("near", step.until, 0, 20); s.get("last", step.last);
      step.clip.duration /= step.rate;
      if (s.has("light")) step.light = s.at("light").vec3(0, 100);
      p.steps.push_back(step);
    });
    jsonio::each(n, "loot", [&](const Node& l) { l.object().known({"prop", "at"}); Loot o; o.prop = prop(l, "prop"); l.get("at", o.at, 0, 60); p.loot.push_back(o); });
  }
  void readWeapon(const Node& n) {
    n.object().known({"name", "model", "offset", "stance", "fire", "ownFire", "reload", "ownReload"});
    Weapon w;
    w.name = n.at("name").string();
    w.model = model(n, "model");
    if (n.has("offset")) w.offset = n.at("offset").vec3(-5, 5);
    const std::string stance = n.at("stance").string();
    w.stance = -1;
    for (size_t i = 0; i < kit_.stances.size(); ++i) if (kit_.stances[i].name == stance) w.stance = int(i);
    if (w.stance < 0) n.at("stance").fail("is \"" + stance + "\", which is not listed in \"stances\"");
    w.fire = move(n.at("fire")); w.ownFire = clip(n, "ownFire", w.model);
    if (n.has("reload")) { w.reload = move(n.at("reload")); w.reload.name = "Reload"; }
    w.ownReload = clip(n, "ownReload", w.model);
    kit_.weapons.push_back(std::move(w));
  }
  void readHeld(const Node& h, std::vector<HeldThing>& to) {
    h.object().known({"model", "node", "clip", "offset", "turn", "scale", "from", "until"});
    HeldThing t;
    t.model = model(h, "model");
    t.node = h.has("node") ? node(h, "node") : kit_.handNode;
    t.clip = clip(h, "clip", t.model);
    if (h.has("offset")) t.offset = glm::translate(t.offset, h.at("offset").vec3(-5, 5));
    if (h.has("turn")) {                 // degrees around x, y and z
      const glm::vec3 a = h.at("turn").vec3(-360, 360) * kDeg;
      for (int axis : {1, 0, 2}) t.offset = glm::rotate(t.offset, a[axis], glm::vec3(axis == 0, axis == 1, axis == 2));
    }
    float scale = 1;
    h.get("scale", scale, .01f, 100);
    t.offset = glm::scale(t.offset, glm::vec3(scale));
    h.get("from", t.from, 0, 60); h.get("until", t.until, 0, 60);
    if (t.model >= 0 && t.node >= 0) to.push_back(t);
  }
  Move move(const Node& n) {
    n.object().known({"name", "group", "grabsAt", "clip", "clips", "either", "upper", "strike", "fit", "bare", "away", "held", "spawn", "lob", "show", "showFrom", "shot", "shotScale", "shotSpin", "glow", "glowAt", "becomes", "becomesAt", "drop", "hop", "hopFrom", "hopTo", "prompt", "hears", "hearsAt"});
    Move m;
    n.get("name", m.name); n.get("group", m.group); n.get("grabsAt", m.grabsAt, 0, 60);
    if (ClipRef c = clip(n, "clip")) m.clips.push_back(c);
    jsonio::each(n, "clips", [&](const Node& c) { if (ClipRef r = clipOf(body_, c.string())) m.clips.push_back(r); });
    jsonio::each(n, "either", [&](const Node& c) { if (ClipRef r = clipOf(body_, c.string())) m.either.push_back(r); });
    for (const ClipRef& c : m.clips) m.length += c.duration;
    n.get("upper", m.upper); n.get("strike", m.strike, 0, 60); n.get("fit", m.fit); n.get("bare", m.bare); n.get("away", m.away);
    jsonio::each(n, "held", [&](const Node& h) { readHeld(h, m.held); });
    jsonio::each(n, "spawn", [&](const Node& s) {
      s.object().known({"prop", "at", "ahead", "side", "grid", "yaw", "inHand", "atAim"});
      Spawn o;
      o.prop = prop(s, "prop");
      s.get("at", o.at, 0, 60); s.get("ahead", o.ahead, -20, 20); s.get("side", o.side, -20, 20); s.get("grid", o.grid, 0, 20); s.get("yaw", o.yaw, -360, 360, kDeg);
      s.get("inHand", o.inHand); s.get("atAim", o.atAim);
      m.spawns.push_back(o);
    });
    jsonio::each(n, "lob", [&](const Node& s) {
      s.object().known({"model", "node", "at", "flight", "prop", "smoke"});
      Lob o;
      o.model = model(s, "model"); o.node = s.has("node") ? node(s, "node") : kit_.handNode; o.prop = prop(s, "prop");
      s.get("at", o.at, 0, 60); s.get("flight", o.flight, .05f, 10); s.get("smoke", o.smoke);
      m.lobs.push_back(o);
    });
    jsonio::each(n, "show", [&](const Node& s) { if (int i = r_.node(body_, s.string()); i >= 0) m.shown.push_back(i); });
    n.get("showFrom", m.shownFrom, 0, 60);
    m.shot = model(n, "shot");
    n.get("shotScale", m.shotScale, .01f, 100); n.get("shotSpin", m.shotSpin, -100, 100);
    if (n.has("glow")) m.glow = n.at("glow").vec3(0, 100);
    n.get("glowAt", m.glowAt, 0, 60);
    n.get("hears", m.hears, 0, 600); n.get("hearsAt", m.hearsAt, 0, 60);
    n.get("becomes", m.becomes); n.get("becomesAt", m.becomesAt, 0, 60);
    n.get("drop", m.drop, 0, 50); n.get("hop", m.hop, 0, 10); n.get("hopFrom", m.hopFrom, 0, 60); m.hopTo = m.length; n.get("hopTo", m.hopTo, 0, 60);
    jsonio::each(n, "prompt", [&](const Node& p) {
      p.object().known({"prop", "step", "at"});
      float step = 0; p.get("step", step, 0, 64);
      Prompt o{prop(p, "prop"), size_t(step), 0};
      p.get("at", o.at, 0, 60);
      m.prompts.push_back(o);
    });
    return m;
  }

  Renderer& r_;
  ModelId body_;
  Kit& kit_;
  std::string folder_;
  std::map<std::string, int> propAt_;
  std::map<std::string, bool> warned_;
};
}

bool loadKit(Renderer& renderer, const std::string& path, ModelId body, Kit& out, std::string& error) {
  return jsonio::load(path, out, error, [&](const Node& n, Kit& fresh) { Reader(renderer, body, fresh).read(n); });
}
}
