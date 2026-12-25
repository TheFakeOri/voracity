#include "settings.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <json.hpp>
#include "platform.h"
namespace vor {
namespace {
std::filesystem::path file() {
  const std::string folder = settingsFolder();
  return folder.empty() ? std::filesystem::path() : std::filesystem::path(std::u8string(folder.begin(), folder.end())) / "settings.json";
}
}
void Settings::load() {
  std::ifstream in(file());
  const nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
  if (!j.is_object()) return;
  if (const auto v = j.find("volume"); v != j.end() && v->is_number()) volume = int(std::clamp(v->get<double>(), 0., 100.) / 10 + .5) * 10;
  if (const auto m = j.find("muted"); m != j.end() && m->is_boolean()) muted = m->get<bool>();
}
void Settings::save() {
  if (!changed) return;
  changed = false;
  std::ofstream(file()) << nlohmann::json{{"volume", volume}, {"muted", muted}}.dump(2) << '\n';
}
void Settings::turn(int steps, bool wrap) {
  const int now = muted ? 0 : volume;
  volume = wrap && now >= 100 ? 0 : std::clamp(now + 10 * steps, 0, 100);
  muted = false;
  changed = true;
}
float Settings::loudness() const { const float v = muted ? 0 : float(volume) / 100; return v * v; }
std::string Settings::words() const { return muted || volume == 0 ? "Sound: off" : "Sound: " + std::to_string(volume) + "%"; }
}
