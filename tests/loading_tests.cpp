// Every fighter arrives in the background while the game goes on, and the one that is wanted now overtakes the others.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include "app/content.h"
using namespace vor;
namespace vor { void logLine(const std::string& line) { std::printf("log: %s\n", line.c_str()); } }

int main() {
  std::string error;
  RendererConfig c;
  c.width = 320; c.height = 180; c.assetDir = VOR_ASSETS; c.quality = Quality::Low;
  c.validation = std::getenv("VALIDATE") != nullptr;
  if (const char* q = std::getenv("QUALITY")) c.quality = std::string(q) == "high" ? Quality::High : Quality::Medium;
  Renderer r;
  if (!r.init(c, error)) { std::printf("no graphics card to test with: %s\n", error.c_str()); return 77; }
  const auto t0 = std::chrono::steady_clock::now();
  const auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  Content content;
  if (!loadContent(r, VOR_ASSETS, content, error)) { std::printf("%s\n", error.c_str()); return 1; }
  std::printf("the map after %.2f s\n", since());
  std::vector<int> all;
  for (int i = 0; i < int(content.defs.size()); ++i) if (content.playable(i)) all.push_back(i);
  for (int i : all) content.begin(i);
  content.begin(all.back(), true);
  int bad = 0;
  const auto check = [&](bool ok, const std::string& what) { if (!ok) std::printf("WRONG: %s\n", what.c_str()), ++bad; };
  std::vector<int> order;
  double longest = 0;
  for (bool done = false; !done;) {
    const double before = since();
    done = content.proceed(.006f);
    longest = std::max(longest, since() - before);
    for (int i : all) if (content.state(i) != Content::Ready::No && std::find(order.begin(), order.end(), i) == order.end()) {
      order.push_back(i);
      std::printf("%-8s after %5.2f s\n", content.defs[size_t(i)].id.c_str(), since());
      check(content.state(i) == Content::Ready::Yes, content.defs[size_t(i)].id + ": " + content.problem(i));
    }
    if (since() > 120) { check(false, "still loading after two minutes"); break; }
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
  }
  std::printf("longest pause %.0f ms\n%s\n", longest * 1000, r.report().c_str());
  check(order.size() == all.size(), "somebody is missing");
  for (int i = int(content.arenas.size()); i-- > 0;)      // the map in the corner is the last picture to be read, so it is the one that is missing when there are too many
    if (content.enter(i); !content.arena.look.chart.empty()) check(content.chart >= 0, "no room for the map in the corner of " + content.arena.name + ", see kIconRows");
  // Some were under way already, more of them the more threads there are. But the wanted one overtakes whoever still waits, like the one with the most files.
  const auto size = [&](int i) { return content.family(i).size(); };
  const int biggest = *std::max_element(all.begin(), all.end(), [&](int a, int b) { return size(a) < size(b); });
  check(std::find(order.begin(), order.end(), all.back()) < std::find(order.begin(), order.end(), biggest), "the wanted fighter had to wait");
  check(content.idle(), "not idle at the end");
  for (int i : all) for (int f : content.family(i)) {
    const ModelId model = content.looks[size_t(f)].model;
    std::string ignored;
    check(model >= 0 && model != r.loadModel("models/placeholder_fighter.glb", ignored), content.defs[size_t(f)].id + " has no model of its own");
  }
  // Whoever has eyes can shut them, and the clip for that is no move.
  for (int i : all) {
    const std::string& id = content.defs[size_t(i)].id;
    const ModelId model = content.looks[size_t(i)].model;
    const bool blind = id == "strafe" || id == "phase" || id == "fulmar" || id == "vesna" || id == "aldane" || id == "vane";      // a mask, and one eye in the dark of a bell
    for (const char* name : {"lid.L", "lid.R"}) {
      const int lid = r.node(model, name);
      check((lid < 0) == blind, id + (blind ? " has eyelids now, so this test is out of date" : " has no " + std::string(name) + ", see tools/make_lids.py"));
      Instance in;
      in.model = model;
      glm::mat4 open, shut;
      if (lid < 0 || !r.nodeTransform(in, lid, open)) continue;
      in.blink = 1;
      check(r.nodeTransform(in, lid, shut) && open != shut, id + " can't move " + name);
    }
    for (const ClipInfo& c : r.info(model).clips) check(c.name != "Blink", id + " has blinking among its moves");
  }
  // Something without any model is told, not waited for forever.
  check(content.state(-1) == Content::Ready::Failed && !content.problem(-1).empty(), "nobody is not a failure");
  FrameScene s;
  s.env.sunColor = {3, 3, 3};
  for (int i : all) { Instance in; in.model = content.looks[size_t(i)].model; in.transform[3] = {float(i) * 1.5f - 6, 0, 0, 1}; s.instances.push_back(in); }
  for (Quality q : {Quality::Medium, Quality::High, Quality::Low}) { r.setQuality(q); check(r.draw(s, error) && r.draw(s, error) && r.quality() == q, "a level can't be drawn: " + error); }
  check(r.validationErrors() == 0, "validation");
  return bad ? 1 : 0;
}
