#include "builds.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include "platform.h"
#include "sim/json_reader.h"
namespace vor {
namespace fs = std::filesystem;
namespace {
fs::path pathOf(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
bool in(const Build& b, int item) { return std::find(b.begin(), b.end(), item) != b.end(); }
bool letter(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }
// Only letters and digits count, so that no chat can spoil it with other apostrophes or spaces.
std::string bare(const std::string& s) { std::string out; for (const char c : s) if (letter(c)) out += char(std::tolower(static_cast<unsigned char>(c))); return out; }
std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r*`_\""), z = s.find_last_not_of(" \t\r*`_\"");
  return a == std::string::npos ? "" : s.substr(a, z - a + 1);
}
int itemCalled(const std::string& word, const ShopDef& shop, bool goesOn, bool* exactly = nullptr) {
  const std::string w = bare(word);
  if (exactly) *exactly = true;
  int best = -1;
  size_t most = 0;
  for (size_t i = 0; i < shop.items.size(); ++i)
    for (const std::string& name : {bare(shop.items[i].name), bare(shop.items[i].id)}) {
      if (w == name) return int(i);
      if (goesOn && name.size() > most && w.compare(0, name.size(), name) == 0) best = int(i), most = name.size();
    }
  if (exactly) *exactly = false;
  return best;
}
// Phones and chats turn plain quotes into others.
std::string plainQuotes(std::string s) {
  for (const auto& [fancy, plain] : {std::pair{"\xE2\x80\x9C", '"'}, std::pair{"\xE2\x80\x9D", '"'}, std::pair{"\xE2\x80\x9E", '"'}, std::pair{"\xE2\x80\x98", '\''}, std::pair{"\xE2\x80\x99", '\''}})
    for (size_t at = 0; (at = s.find(fancy, at)) != std::string::npos; ++at) s.replace(at, 3, 1, plain);
  return s;
}
bool startsWith(const std::string& s, size_t at, const char* word) { for (; *word; ++word, ++at) if (at >= s.size() || std::tolower(static_cast<unsigned char>(s[at])) != *word) return false; return true; }
constexpr const char* kOptional = "(optional)";
// What an item is bound to, by the Slot. Not the names of the abilities, which are free to change.
constexpr const char* kSlotWords[kInputSlots] = {"", "ability 1", "dash", "ability 2", "ability 3", "ultimate"};
int slotCalled(const std::string& word) { for (int s = 1; s < kInputSlots; ++s) if (bare(word) == bare(kSlotWords[s])) return s; return 0; }
// Takes "(on ability 2)" out of the name of an item.
int takeSlot(std::string& word) {
  const size_t open = word.find('('), shut = word.find(')', open);
  if (open == std::string::npos || shut == std::string::npos) return 0;
  const std::string said = trimmed(word.substr(open + 1, shut - open - 1));
  const int slot = startsWith(said, 0, "on ") ? slotCalled(said.substr(3)) : 0;
  if (slot > 0) word.erase(open, shut + 1 - open);
  return slot;
}
constexpr const char* kHead = "voracity build";
constexpr size_t kLongest = 12000;               // of a text that is looked through
}

size_t Plan::size() const { size_t n = 0; for (const Category& c : categories) n += c.items.size(); return n; }
Build Plan::all() const { Build b; for (const Category& c : categories) b.insert(b.end(), c.items.begin(), c.items.end()); return b; }
Build Plan::needed() const { Build b; for (const Category& c : categories) if (!c.optional) b.insert(b.end(), c.items.begin(), c.items.end()); return b; }
Plan::Place Plan::find(int item) const {
  for (size_t c = 0; c < categories.size(); ++c)
    for (size_t i = 0; i < categories[c].items.size(); ++i) if (categories[c].items[i] == item) return {int(c), int(i)};
  return {};
}
int Plan::number(int item) const {
  const Build b = all();
  const auto it = std::find(b.begin(), b.end(), item);
  return it == b.end() ? -1 : int(it - b.begin());
}
const std::string& Plan::note(int item) const {
  static const std::string kNone;
  const auto it = notes.find(item);
  return it == notes.end() ? kNone : it->second;
}
void Plan::remove(int item) {
  if (const Place p = find(item); p.there()) { Build& b = categories[size_t(p.category)].items; b.erase(b.begin() + p.at); }
  notes.erase(item), imbues.erase(item);
}
void Plan::put(int item, Place to) {
  const Place from = find(item);
  if (!to.there() || size_t(to.category) >= categories.size() || (!from.there() && full())) return;
  if (from.there()) { Build& b = categories[size_t(from.category)].items; b.erase(b.begin() + from.at); }
  Build& b = categories[size_t(to.category)].items;
  b.insert(b.begin() + std::clamp(to.at, 0, int(b.size())), item);
}
void Plan::shift(int item, int by) {
  const Place p = find(item);
  if (!p.there()) return;
  const int to = p.at + by;
  if (to >= 0 && size_t(to) < categories[size_t(p.category)].items.size()) put(item, {p.category, to});
  else if (const int c = p.category + by; c >= 0 && size_t(c) < categories.size()) put(item, {c, by > 0 ? 0 : int(categories[size_t(c)].items.size())});
}
void Plan::tidy() {
  if (categories.size() > kMostCategories) categories.resize(kMostCategories);
  if (categories.empty()) categories.resize(1);
  Build seen;
  for (Category& c : categories) {
    c.name = plainWords(c.name, kLongestName);
    std::erase_if(c.items, [&](int i) { if (in(seen, i) || seen.size() >= kMostPlanned) return true; seen.push_back(i); return false; });
  }
  for (auto& [item, note] : notes) note = plainWords(note, kLongestNote);
  std::erase_if(notes, [&](const auto& n) { return n.second.empty() || !in(seen, n.first); });
  std::erase_if(imbues, [&](const auto& i) { return i.second <= Slot::Attack || i.second >= kInputSlots || !in(seen, i.first); });
}
std::string plainWords(const std::string& raw, size_t most) {
  std::string out;
  for (const char c : plainQuotes(raw)) {
    const auto u = static_cast<unsigned char>(c);
    if (u >= 0x80 && u < 0xC0) continue;                                       // the rest of a letter that has its "?" already
    const char to = u >= 0x80 ? '?' : u <= 32 || u == 127 ? ' ' : c == '"' ? '\'' : c == '[' ? '(' : c == ']' ? ')' : c;
    if (to != ' ' || (!out.empty() && out.back() != ' ')) out += to;
    if (out.size() >= most) break;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

std::string shareText(const std::string& fighter, const ShopDef& shop, const Plan& plan) {
  std::string all = "Voracity build for " + fighter + ":";
  bool first = true;
  for (const Plan::Category& c : plan.categories) {
    if (c.items.empty()) continue;
    if (!first || !c.name.empty() || c.optional) all += " [" + c.name + "]" + (c.optional ? std::string(" ") + kOptional : "");
    first = false;
    for (size_t i = 0; i < c.items.size(); ++i) {
      all += (i ? " > " : " ") + shop.items[size_t(c.items[i])].name;
      if (const int slot = plan.imbue(c.items[i]); slot > 0) all += std::string(" (on ") + kSlotWords[slot] + ")";
      if (const std::string& note = plan.note(c.items[i]); !note.empty()) all += " \"" + note + "\"";
    }
  }
  return all;
}
SharedBuild readShared(const std::string& whole, const ShopDef& shop) {
  SharedBuild out;
  const std::string text = plainQuotes(whole.substr(0, kLongest));
  std::string low = text;
  for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
  const size_t head = low.find(kHead);
  if (head == std::string::npos) return out;
  const size_t colon = text.find(':', head), line = text.find('\n', head);
  if (colon == std::string::npos || line < colon) return out;
  const size_t name = low.find("for ", head);
  if (name < colon) out.fighter = trimmed(text.substr(name + 4, colon - name - 4)).substr(0, 40);
  for (char& c : out.fighter) if (c < 32 || c > 126) c = '?';                   // the game's letters are plain
  const std::string list = text.substr(colon + 1, line == std::string::npos ? line : line - colon - 1);
  Plan& plan = out.plan;
  for (size_t at = 0; at < list.size();) {
    if (list[at] == ' ' || list[at] == '>') { ++at; continue; }
    if (list[at] == '[') {
      const size_t shut = list.find(']', at);
      if (shut == std::string::npos) { ++at; continue; }
      Plan::Category c{plainWords(list.substr(at + 1, shut - at - 1), kLongestName), false, {}};
      for (at = shut + 1; at < list.size() && list[at] == ' ';) ++at;
      if (startsWith(list, at, kOptional)) c.optional = true, at += std::string(kOptional).size();
      if (plan.categories.back().items.empty()) plan.categories.back() = std::move(c);      // nobody shares empty ones
      else if (plan.categories.size() < kMostCategories) plan.categories.push_back(std::move(c));
      continue;
    }
    // An item, perhaps with a note in quotes, which may hold any sign.
    size_t end = at, quote = std::string::npos;
    std::string note;
    for (; end < list.size() && list[end] != '>' && list[end] != '['; ++end) {
      if (list[end] != '"' || quote != std::string::npos) continue;
      const size_t shut = list.find('"', end + 1);
      quote = end;
      if (shut != std::string::npos) note = list.substr(end + 1, shut - end - 1), end = shut;
    }
    std::string word = list.substr(at, std::min(quote, end) - at);
    const int slot = takeSlot(word);
    at = end;
    if (bare(word).empty()) continue;
    bool exactly = false;
    const int item = itemCalled(word, shop, end == list.size(), &exactly);     // after the last one somebody may have written more
    if (item < 0) { ++out.unknown; continue; }
    if (plan.find(item).there() || plan.full()) continue;
    plan.categories.back().items.push_back(item);
    if (exactly && !note.empty()) plan.notes[item] = note;
    if (slot > 0 && shop.items[size_t(item)].imbue) plan.imbues[item] = slot;
  }
  if (plan.categories.size() > 1 && plan.categories.back().items.empty()) plan.categories.pop_back();
  plan.tidy();
  out.found = !plan.empty();
  return out;
}

bool had(const World& w, const Fighter& f, int item) {
  const std::vector<ItemDef>& all = w.shop().items;
  const auto holds = [&](int has) { for (; has >= 0; has = all[size_t(has)].part) if (has == item) return true; return false; };
  for (int i = 0; i < kItems; ++i) if (const int has = f.items[i] - 1; has >= 0) {
    if (holds(has)) return true;
    for (const int part : all[size_t(has)].fuse.parts) if (holds(part)) return true;       // it went into something better
  }
  return all[size_t(item)].trick.kind == Trick::Egg && std::any_of(std::begin(f.boons), std::end(f.boons), [](uint16_t b) { return b > 0; });
}
int lacking(const World& w, const Fighter& f, int item) {
  if (w.fuses(item) && w.placeOf(f, item) < 0) for (const int part : w.shop().items[size_t(item)].fuse.parts) if (w.placeOf(f, part) < 0) return part;
  return -1;
}
bool waits(const World& w, const Fighter& f, int item) {
  return w.fuses(item) && w.placeOf(f, item) < 0 && w.parts(f, item) && w.quest(f, item) < w.shop().items[size_t(item)].fuse.amount;
}
Next nextOf(const World& w, const Fighter& f, const Build& b) {
  const std::vector<ItemDef>& all = w.shop().items;
  const auto open = [&](int i) { return w.suits(f, i) && !had(w, f, i); };
  Build kept;                                                // what something waits for its quest with
  for (const int i : b) if (open(i) && waits(w, f, i)) kept.insert(kept.end(), all[size_t(i)].fuse.parts.begin(), all[size_t(i)].fuse.parts.end());
  for (const int i : b) {
    if (!open(i) || waits(w, f, i)) continue;
    const int part = lacking(w, f, i), item = part >= 0 ? part : i, from = all[size_t(item)].part;
    if (from < 0 || w.placeOf(f, from) < 0 || !in(kept, from)) return {item, i};
  }
  return {};
}
Next nextOf(const World& w, const Fighter& f, const Plan& p) { return nextOf(w, f, p.needed()); }
int wanted(const World& w, const Fighter& f, const Plan& p, int item) {
  for (const int i : p.all()) if (const Build& parts = w.shop().items[size_t(i)].fuse.parts; in(parts, item) && w.fuses(i) && w.suits(f, i) && w.placeOf(f, i) < 0) return i;
  return -1;
}
int suggested(const World& w, const Fighter& f, const Plan& p, int item) {
  const int slot = p.imbue(item);
  return slot > 0 && w.imbues(f, item, slot) ? slot : 0;
}
int costOf(const ShopDef& shop, const Build& b) {
  int sum = 0;
  std::vector<bool> has(shop.items.size());
  for (const int i : b) {
    const ItemDef& d = shop.items[size_t(i)];
    has[size_t(i)] = true;
    if (d.fuse.exists()) { for (const int part : d.fuse.parts) { if (!has[size_t(part)]) sum += shop.value(part); has[size_t(part)] = false; } continue; }      // what is there already is used up
    sum += shop.price[d.tier - 1];
    if (d.part >= 0 && has[size_t(d.part)]) sum -= shop.price[shop.items[size_t(d.part)].tier - 1], has[size_t(d.part)] = false;
  }
  return sum;
}

Build Advice::all() const {
  Build b;
  for (const Build* part : {&start, &core, &late}) for (const int i : *part) if (!in(b, i) && b.size() < kMostPlanned) b.push_back(i);
  return b;
}
Plan Advice::plan() const {
  Plan p;
  p.categories.clear();
  int row = 0;
  for (const Build* part : {&start, &core, &late}) { if (!part->empty()) p.categories.push_back({kAdviceRows[row], false, *part}); ++row; }
  if (!other.empty()) p.categories.push_back({kAdviceRows[row], true, {}});
  for (const Pick& o : other) p.categories.back().items.push_back(o.item), p.notes[o.item] = o.when;
  p.tidy();
  return p;
}
bool loadAdvice(const std::string& path, const ShopDef& shop, std::map<std::string, Advice>& out, std::string& error) {
  try {
    const jsonio::Json file = jsonio::readFile(path);
    const jsonio::Node root{&file, ""};
    root.object();
    std::map<std::string, Advice> all;
    for (const auto& entry : file.items()) {
      const jsonio::Node n = root.at(entry.key());
      n.object().known({"tip", "start", "core", "late", "other"});
      Advice a;
      a.own = true, a.tip = n.at("tip").string();
      Build seen;
      const auto item = [&](const jsonio::Node& at) {
        const int i = shop.find(at.string());
        if (i < 0) at.fail("is \"" + at.string() + "\", which is no item");
        if (in(seen, i)) at.fail("is there twice");
        seen.push_back(i);
        return i;
      };
      for (const auto& [key, to] : {std::pair{"start", &a.start}, std::pair{"core", &a.core}, std::pair{"late", &a.late}}) {
        const jsonio::Node list = n.at(key);
        for (size_t i = 0; i < list.array(); ++i) to->push_back(item(list.at(i)));
      }
      const jsonio::Node other = n.at("other");
      for (size_t i = 0; i < other.array(); ++i) { const jsonio::Node one = other.at(i); one.object().known({"item", "when"}); a.other.push_back({item(one.at("item")), one.at("when").string()}); }
      all[entry.key()] = std::move(a);
    }
    out = std::move(all);
    return true;
  } catch (const std::exception& e) { error = std::string(e.what()); return false; }
}
Advice adviceFor(const std::map<std::string, Advice>& known, const World& w, const Fighter& f) {
  if (const auto it = known.find(w.def(f.self).id); it != known.end()) return it->second;
  Advice a;
  a.tip = "Nobody has written down what suits " + w.def(f.self).name + " yet. These are good for almost everybody.";
  const std::vector<ItemDef>& all = w.shop().items;
  for (int tier = 1; tier <= kTiers; ++tier)
    for (int group = 0; group < kItemGroups; ++group)
      for (size_t i = 0; i < all.size(); ++i)
        if (all[i].tier == tier && all[i].group == group && all[i].trick.kind == Trick::None && w.suits(f, int(i))) { (tier == 1 ? a.start : tier == kTiers ? a.late : a.core).push_back(int(i)); break; }
  return a;
}

void Builds::open(const std::string& file, const ShopDef& shop) {
  file_ = file;
  all_.clear(), written_.clear(), before_.clear(), ids_.clear();
  for (const ItemDef& d : shop.items) ids_.push_back(d.id);
  if (file.empty()) return;
  std::ifstream from(pathOf(file));
  const nlohmann::json j = nlohmann::json::parse(from, nullptr, false);
  if (!j.is_object()) return;
  const auto read = [&](const nlohmann::json& list, Build& to) {
    if (list.is_array()) for (const auto& id : list) if (id.is_string()) if (const int item = shop.find(id.get<std::string>()); item >= 0) to.push_back(item);
  };
  for (const auto& entry : j.items()) {
    const nlohmann::json& v = entry.value();
    written_[entry.key()] = v.dump();
    Plan p;
    if (v.is_array()) read(v, p.categories[0].items);                          // a plain list
    else if (v.is_object()) {
      p.categories.clear();
      if (const auto all = v.find("categories"); all != v.end() && all->is_array())
        for (const auto& c : *all) {
          if (!c.is_object()) continue;
          p.categories.emplace_back();
          if (const auto n = c.find("name"); n != c.end() && n->is_string()) p.categories.back().name = n->get<std::string>();
          if (const auto o = c.find("optional"); o != c.end() && o->is_boolean()) p.categories.back().optional = o->get<bool>();
          if (const auto i = c.find("items"); i != c.end()) read(*i, p.categories.back().items);
        }
      if (const auto all = v.find("notes"); all != v.end() && all->is_object())
        for (const auto& n : all->items()) if (const int item = shop.find(n.key()); item >= 0 && n.value().is_string()) p.notes[item] = n.value().get<std::string>();
      if (const auto all = v.find("imbues"); all != v.end() && all->is_object())
        for (const auto& i : all->items()) if (const int item = shop.find(i.key()); item >= 0 && shop.items[size_t(item)].imbue && i.value().is_string()) p.imbues[item] = slotCalled(i.value().get<std::string>());
    } else continue;
    p.tidy();
    all_[entry.key()] = std::move(p);
  }
}
const Plan& Builds::of(const std::string& fighter) const {
  static const Plan kNone;
  const auto it = all_.find(fighter);
  return it == all_.end() ? kNone : it->second;
}
void Builds::put(const std::string& fighter, Plan p) {
  const auto words = [&](const Build& b) { nlohmann::json list = nlohmann::json::array(); for (const int i : b) list.push_back(ids_[size_t(i)]); return list; };
  nlohmann::json out;
  if (p.categories.size() == 1 && p.categories[0].name.empty() && !p.categories[0].optional && p.notes.empty() && p.imbues.empty()) out = words(p.categories[0].items);      // as older versions wrote it
  else {
    out["categories"] = nlohmann::json::array();
    for (const Plan::Category& c : p.categories) {
      nlohmann::json one{{"name", c.name}, {"items", words(c.items)}};
      if (c.optional) one["optional"] = true;
      out["categories"].push_back(std::move(one));
    }
    for (const auto& [item, note] : p.notes) out["notes"][ids_[size_t(item)]] = note;
    for (const auto& [item, slot] : p.imbues) out["imbues"][ids_[size_t(item)]] = kSlotWords[slot];
  }
  written_[fighter] = out.dump(), all_[fighter] = std::move(p);
  save();
}
void Builds::set(const std::string& fighter, Plan p) {
  p.tidy();
  if (p == of(fighter)) return;
  constexpr size_t kRemembered = 30;
  std::vector<Plan>& before = before_[fighter];
  before.push_back(of(fighter));
  if (before.size() > kRemembered) before.erase(before.begin());
  put(fighter, std::move(p));
}
void Builds::undo(const std::string& fighter) {
  if (!undoable(fighter)) return;
  Plan p = std::move(before_[fighter].back());
  before_[fighter].pop_back();
  put(fighter, std::move(p));
}
void Builds::toggle(const std::string& fighter, int item, int category) {
  Plan p = of(fighter);
  if (p.find(item).there()) p.remove(item);
  else p.put(item, {std::clamp(category, 0, int(p.categories.size()) - 1), int(kMostPlanned)});
  set(fighter, std::move(p));
}
// First beside it, so that nothing is lost if the game or the PC stops halfway.
void Builds::save() const {
  if (file_.empty()) return;
  const fs::path to = pathOf(file_), fresh = pathOf(file_ + ".new");
  {
    std::ofstream out(fresh);
    nlohmann::json all = nlohmann::json::object();
    for (const auto& [who, what] : written_) all[who] = nlohmann::json::parse(what);
    out << all.dump(2) << '\n';
    if (!out.flush()) { logLine("could not save the builds"); return; }
  }
  std::error_code ec;
  fs::rename(fresh, to, ec);
  if (ec) logLine("could not save the builds: " + ec.message());
}
}
