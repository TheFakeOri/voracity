#pragma once
// Reading the game's JSON files, with complaints that name the place in the file.
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <json.hpp>
#include <glm/glm.hpp>
namespace vor::jsonio {
using Json = nlohmann::json;
inline constexpr float kDeg = 3.14159265f / 180.f;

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

inline Json readFile(const std::string& path) {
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

template <class Fn> void each(const Node& n, const char* key, Fn fn) {
  if (!n.has(key)) return;
  const Node list = n.at(key);
  for (size_t i = 0, count = list.array(); i < count; ++i) fn(list.at(i));
}
}  // namespace vor::jsonio
