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
int itemCalled(const std::string& word, const ShopDef& shop, bool goesOn) {
  const std::string w = bare(word);
  int best = -1;
  size_t most = 0;
  for (size_t i = 0; i < shop.items.size(); ++i)
    for (const std::string& name : {bare(shop.items[i].name), bare(shop.items[i].id)}) {
      if (w == name) return int(i);
      if (goesOn && name.size() > most && w.compare(0, name.size(), name) == 0) best = int(i), most = name.size();
    }
  return best;
}
constexpr const char* kHead = "voracity build";
constexpr size_t kLongest = 4000;                // of a text that is looked through
}

std::string shareText(const std::string& fighter, const ShopDef& shop, const Build& items) {
  std::string all = "Voracity build for " + fighter + ":";
  for (size_t i = 0; i < items.size(); ++i) all += (i ? " > " : " ") + shop.items[size_t(items[i])].name;
  return all;
}
SharedBuild readShared(const std::string& whole, const ShopDef& shop) {
  SharedBuild out;
  const std::string text = whole.substr(0, kLongest);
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
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find('>', at), list.size());
    const std::string word = list.substr(at, end - at);
    at = end + 1;
    if (bare(word).empty()) continue;
    const int item = itemCalled(word, shop, end == list.size());               // after the last one somebody may have written more
    if (item < 0) ++out.unknown;
    else if (!in(out.items, item) && out.items.size() < kMostPlanned) out.items.push_back(item);
  }
  out.found = !out.items.empty();
  return out;
}

bool had(const World& w, const Fighter& f, int item) {
  const std::vector<ItemDef>& all = w.shop().items;
  for (int i = 0; i < kItems; ++i) for (int has = f.items[i] - 1; has >= 0; has = all[size_t(has)].part) if (has == item) return true;
  return all[size_t(item)].trick.kind == Trick::Egg && std::any_of(std::begin(f.boons), std::end(f.boons), [](uint16_t b) { return b > 0; });
}
int nextOf(const World& w, const Fighter& f, const Build& b) {
  for (size_t i = 0; i < b.size(); ++i) if (w.suits(f, b[i]) && !had(w, f, b[i])) return int(i);
  return -1;
}
int costOf(const ShopDef& shop, const Build& b) {
  int sum = 0;
  std::vector<bool> has(shop.items.size());
  for (const int i : b) {
    const ItemDef& d = shop.items[size_t(i)];
    sum += shop.price[d.tier - 1], has[size_t(i)] = true;
    if (d.part >= 0 && has[size_t(d.part)]) sum -= shop.price[shop.items[size_t(d.part)].tier - 1], has[size_t(d.part)] = false;
  }
  return sum;
}

Build Advice::all() const {
  Build b;
  for (const Build* part : {&start, &core, &late}) for (const int i : *part) if (!in(b, i) && b.size() < kMostPlanned) b.push_back(i);
  return b;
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
  for (const auto& entry : j.items()) {
    if (!entry.value().is_array()) continue;
    Build b;
    std::vector<std::string>& words = written_[entry.key()];
    for (const auto& id : entry.value()) {
      if (!id.is_string()) continue;
      words.push_back(id.get<std::string>());
      const int item = shop.find(words.back());
      if (item >= 0 && !in(b, item) && b.size() < kMostPlanned) b.push_back(item);
    }
    all_[entry.key()] = std::move(b);
  }
}
const Build& Builds::of(const std::string& fighter) const {
  static const Build kNone;
  const auto it = all_.find(fighter);
  return it == all_.end() ? kNone : it->second;
}
int Builds::placeIn(const std::string& fighter, int item) const {
  const Build& b = of(fighter);
  const auto it = std::find(b.begin(), b.end(), item);
  return it == b.end() ? -1 : int(it - b.begin());
}
void Builds::put(const std::string& fighter, Build b) {
  std::vector<std::string> words;
  for (const int i : b) words.push_back(ids_[size_t(i)]);
  written_[fighter] = std::move(words), all_[fighter] = std::move(b);
  save();
}
void Builds::set(const std::string& fighter, Build b) {
  if (b == of(fighter)) return;
  constexpr size_t kRemembered = 30;
  std::vector<Build>& before = before_[fighter];
  before.push_back(of(fighter));
  if (before.size() > kRemembered) before.erase(before.begin());
  put(fighter, std::move(b));
}
void Builds::undo(const std::string& fighter) {
  if (!undoable(fighter)) return;
  Build b = std::move(before_[fighter].back());
  before_[fighter].pop_back();
  put(fighter, std::move(b));
}
void Builds::toggle(const std::string& fighter, int item) {
  Build b = of(fighter);
  if (const int at = placeIn(fighter, item); at >= 0) b.erase(b.begin() + at);
  else if (b.size() < kMostPlanned) b.push_back(item);
  set(fighter, std::move(b));
}
void Builds::insert(const std::string& fighter, int item, int place) {
  Build b = of(fighter);
  if (const int at = placeIn(fighter, item); at >= 0) b.erase(b.begin() + at);
  else if (b.size() >= kMostPlanned) return;
  b.insert(b.begin() + std::clamp(place, 0, int(b.size())), item);
  set(fighter, std::move(b));
}
// First beside it, so that nothing is lost if the game or the PC stops halfway.
void Builds::save() const {
  if (file_.empty()) return;
  const fs::path to = pathOf(file_), fresh = pathOf(file_ + ".new");
  {
    std::ofstream out(fresh);
    out << nlohmann::json(written_).dump(2) << '\n';
    if (!out.flush()) { logLine("could not save the builds"); return; }
  }
  std::error_code ec;
  fs::rename(fresh, to, ec);
  if (ec) logLine("could not save the builds: " + ec.message());
}
}
