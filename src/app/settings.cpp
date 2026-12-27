#include "settings.h"
#include <algorithm>
#include <cmath>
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
  const auto flag = [&](const char* key, bool& to) { if (const auto it = j.find(key); it != j.end() && it->is_boolean()) to = it->get<bool>(); };
  const auto number = [&](const char* key, int& to, int most, int step) { if (const auto it = j.find(key); it != j.end() && it->is_number()) to = int(std::clamp(it->get<double>(), 0., double(most)) / step + .5) * step; };
  const auto text = [&](const char* key, std::string& to) { if (const auto it = j.find(key); it != j.end() && it->is_string()) to = it->get<std::string>(); };
  number("volume", volume, 100, 10), number("shake", shake, 100, 50), number("look", look, 300, 10), number("rounds", rounds, 10, 1), number("bot", level, 3, 1);
  if (const auto it = j.find("songs"); it != j.end() && it->is_number_integer()) songs = std::clamp(it->get<int>(), 0, 15);
  if (const auto it = j.find("beat"); it != j.end() && it->is_number()) beat = int(std::lround(std::clamp(it->get<double>(), -100., 150.) / 10)) * 10;
  number("fight", fight, 100, 10), number("surroundings", around, 100, 10), number("menus", menus, 100, 10), number("scale", scale, 100, 10), number("limit", limit, 240, 1);
  if (scale > 0) scale = std::max(50, scale);
  if (std::find(std::begin(kLimits), std::end(kLimits), limit) == std::end(kLimits)) limit = 0;
  int q = 0;                                // saved one higher, 0 = automatic
  number("quality", q, 3, 1), quality = q - 1;
  q = 0;
  number("suits", q, 3, 1), suits = q - 1;
  text("card", card);
  flag("muted", muted), flag("vsync", vsync), flag("fullscreen", fullscreen), flag("numbers", numbers), flag("frames", frames), flag("aim_help", aimHelp), flag("draft", draft), flag("camps", camps);
  text("fighter", fighter), text("rival", rival);
  rounds = std::max(1, rounds), look = std::max(20, look);
}
void Settings::save() {
  if (!changed) return;
  changed = false;
  std::ofstream(file()) << nlohmann::json{{"volume", volume}, {"muted", muted}, {"fight", fight}, {"surroundings", around}, {"menus", menus}, {"scale", scale}, {"vsync", vsync}, {"limit", limit}, {"fullscreen", fullscreen}, {"shake", shake}, {"look", look}, {"beat", beat}, {"songs", songs}, {"quality", quality + 1}, {"suits", suits + 1}, {"card", card}, {"numbers", numbers}, {"frames", frames}, {"aim_help", aimHelp},
                                        {"rounds", rounds}, {"bot", level}, {"draft", draft}, {"camps", camps}, {"fighter", fighter}, {"rival", rival}}.dump(2) << '\n';
}
void Settings::turn(int steps, bool wrap) {
  const int now = muted ? 0 : volume;
  volume = wrap && now >= 100 ? 0 : std::clamp(now + 10 * steps, 0, 100);
  muted = false;
  changed = true;
}
float Settings::loudness() const { return muted ? 0.f : loudness(volume); }
}
