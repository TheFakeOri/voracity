#include "roster.h"
#include <algorithm>
#include "platform.h"
#include "sim/json_reader.h"
namespace vor {
const char* keyOf(const CharacterDef& d, int slot) {
  if (d.eyes.exists()) switch (slot) {           // the numbers are for its weapons
    case Skill: return "Q";
    case Skill2: return "E";
    case Skill3: return "F";
    case Ult: return "T";
    default: break;
  }
  switch (slot) {
    case Attack: case AltAttack: return "LMB";
    case Skill: return "1";
    case Skill2: return "2";
    case Skill3: return "3";
    case Dash: return "Space";
    default: return "R";
  }
}
Roster loadRoster(Content& c) {
  Roster out;
  jsonio::Json file = jsonio::Json::object();
  try { file = jsonio::readFile(c.assetDir + "/ui/roster.json"); } catch (const std::exception& e) { logLine(std::string("the fighters go without a description: ") + e.what()); }
  const auto text = [](const jsonio::Json& j, const std::string& key) { const auto it = j.find(key); return it != j.end() && it->is_string() ? it->get<std::string>() : std::string(); };
  const auto part = [](const jsonio::Json& j, const char* key) { const auto it = j.is_object() ? j.find(key) : j.end(); return j.is_object() && it != j.end() ? *it : jsonio::Json::object(); };
  std::vector<int> order;
  if (const jsonio::Json list = part(file, "order"); list.is_array()) for (const auto& id : list) if (id.is_string()) if (const int i = c.find(id.get<std::string>()); c.playable(i)) order.push_back(i);
  for (int i = 0; i < int(c.defs.size()); ++i) if (c.playable(i) && std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
  const jsonio::Json fighters = part(file, "fighters");
  for (const int i : order) {
    const CharacterDef& d = c.defs[size_t(i)];
    const jsonio::Json j = part(fighters, d.id.c_str()), moves = part(j, "moves"), keys = part(j, "keys");
    RosterEntry r;
    r.def = i;
    r.title = text(j, "title"), r.role = text(j, "role"), r.about = text(j, "about"), r.note = text(j, "note"), r.win = text(j, "win");
    for (const auto& [key, to] : {std::pair{"weight", &r.weight}, std::pair{"reach", &r.reach}, std::pair{"speed", &r.speed}, std::pair{"trick", &r.trick}})
      if (const auto it = j.find(key); it != j.end() && it->is_number()) *to = std::clamp(it->get<int>(), 1, 5);
    if (const auto it = j.find("face"); it != j.end() && it->is_array() && (it->size() == 3 || it->size() == 4) && (*it)[0].is_number() && (*it)[1].is_number() && (*it)[2].is_number()) r.face = {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()}, r.turn = it->size() == 4 && (*it)[3].is_number() ? (*it)[3].get<float>() : 0;
    if (const auto it = j.find("close"); it != j.end() && it->is_array() && it->size() == 3 && (*it)[0].is_number() && (*it)[1].is_number() && (*it)[2].is_number()) {
      r.close = {(*it)[0].get<float>(), (*it)[1].get<float>(), std::clamp((*it)[2].get<float>(), .1f, 1.f)};
      for (int k = 0; k < 2; ++k) r.close[k] = std::clamp(r.close[k], r.close.z / 2, 1 - r.close.z / 2);
    }
    std::string problem;
    r.portrait = c.renderer->loadPicture("ui/portraits/" + d.id + ".png", problem, 3, 3);
    if (r.portrait < 0) logLine("no portrait of " + d.name + ": " + problem);
    constexpr std::pair<int, const char*> kOrder[] = {{Attack, "attack"}, {Skill, "skill"}, {Skill2, "skill2"}, {Skill3, "skill3"}, {Dash, "dash"}, {Ult, "ult"}};
    for (const auto& [slot, name] : kOrder) {
      const AbilityDef& a = d.abilities[slot];
      if (!a.exists()) continue;
      RosterMove m{slot, keyOf(d, slot), a.name, text(moves, a.id), c.looks[size_t(i)].icon[slot], glm::mix(d.color, glm::vec3(1), .5f)};
      if (const auto it = keys.find(name); it != keys.end() && it->is_array() && it->size() == 2 && (*it)[0].is_string() && (*it)[1].is_string()) m.name = (*it)[0].get<std::string>(), m.text = (*it)[1].get<std::string>();
      r.moves.push_back(std::move(m));
      const bool orders = std::any_of(d.things.begin(), d.things.end(), [](const ThingDef& t) { return t.orders.exists(); });
      if (slot == Skill && orders) r.moves.push_back({Skill, "RMB", "Order", text(moves, "grow"), c.looks[size_t(i)].icon[Skill], glm::vec3(1), true});      // for the pieces that stand
      if (slot == Attack && d.grow.exists()) r.moves.push_back({Attack, "RMB", "Grow", text(moves, "grow"), c.looks[size_t(i)].iconOf(Dash, d.choices(Dash) - 1), glm::vec3(1), true});      // done to a shot in flight
      if (slot == Attack && d.swarm.exists()) r.moves.push_back({Attack, "RMB", "Switch fly", text(moves, "grow"), c.looks[size_t(i)].change >= 0 ? c.looks[size_t(i)].change : c.looks[size_t(i)].icon[Attack], glm::vec3(1), true});
      if (slot == Attack && d.clock.exists()) r.moves.push_back({Attack, "T", "Premonition", text(moves, "grow"), c.looks[size_t(i)].change >= 0 ? c.looks[size_t(i)].change : c.looks[size_t(i)].icon[Attack], glm::vec3(1), true});
      if (slot == Attack && d.flat) r.moves.push_back({Attack, "V", "Turn", text(moves, "turn"), c.looks[size_t(i)].icon[Attack], glm::vec3(1), true});
    }
    // An ability without words of its own gets those of the menu.
    CharacterDef& own = c.defs[size_t(i)];
    for (int s = 0; s < SlotCount; ++s) {
      if (AbilityDef& a = own.abilities[s]; a.about.empty()) a.about = text(moves, a.id);
      if (s < kInputSlots) for (AbilityDef& a : own.more[s]) if (a.about.empty()) a.about = text(moves, a.id);
    }
    r.special = text(moves, own.flat ? "turn" : "grow");
    r.eyes = d.eyes.exists();
    out.list.push_back(std::move(r));
  }
  return out;
}
}
