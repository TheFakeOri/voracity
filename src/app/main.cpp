#include <cstdio>
#include <filesystem>
#include <GLFW/glfw3.h>
#include "content.h"
#include "game.h"
#include "input.h"
#include "mathx.h"
#include "menu.h"
#include "options.h"
#include "platform.h"
#include "script.h"
namespace vor {
namespace {
constexpr float kLongestFrame = 0.1f;     // a stall longer than this slows the game down instead of making it jump

struct Window {
  GLFWwindow* handle = nullptr;
  InputLayer input;
  bool live = true;                       // false while a script provides the input
  bool resized = true;
  int restore[4]{};
  bool fullscreen = false;
  ~Window() { if (handle) glfwDestroyWindow(handle); glfwTerminate(); }

  bool create(const Options& o, std::string& error) {
    static std::string reason;
    glfwSetErrorCallback([](int, const char* text) { reason = text; logLine(std::string("window system: ") + text); });
    if (!glfwInit()) { error = "The window system could not be started. " + reason; return false; }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    int w = o.width, h = o.height;
    if (GLFWmonitor* m = glfwGetPrimaryMonitor(); m && live) {      // the default size may not fit a small laptop screen
      int x, y, aw = 0, ah = 0;
      glfwGetMonitorWorkarea(m, &x, &y, &aw, &ah);
      if (aw > 0 && ah > 40 && (w > aw || h > ah - 40)) { const float k = std::min(float(aw) / float(w), float(ah - 40) / float(h)); w = int(float(w) * k); h = int(float(h) * k); }
    }
    handle = glfwCreateWindow(w, h, "voracity", nullptr, nullptr);
    if (!handle) { error = "The game window could not be opened. " + reason; return false; }
    glfwSetWindowSizeLimits(handle, 480, 270, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwSetWindowUserPointer(handle, this);
    if (GLFWcursor* c = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR)) aimCursor = c;
    glfwSetFramebufferSizeCallback(handle, [](GLFWwindow* g, int, int) { of(g).resized = true; });
    glfwSetKeyCallback(handle, [](GLFWwindow* g, int key, int, int action, int) {
      if (of(g).live && action != GLFW_REPEAT) of(g).input.key(key, action == GLFW_PRESS);
    });
    glfwSetMouseButtonCallback(handle, [](GLFWwindow* g, int b, int action, int) { if (of(g).live) of(g).input.button(b, action == GLFW_PRESS); });
    glfwSetCursorPosCallback(handle, [](GLFWwindow* g, double x, double y) { if (of(g).live) of(g).input.mouse({float(x), float(y)}); });
    glfwSetScrollCallback(handle, [](GLFWwindow* g, double, double y) { if (of(g).live) of(g).input.wheel(float(y)); });
    glfwSetWindowFocusCallback(handle, [](GLFWwindow* g, int gained) { if (of(g).live) of(g).input.focus(gained == GLFW_TRUE); });
    if (live) { double x, y; glfwGetCursorPos(handle, &x, &y); input.mouse({float(x), float(y)}); }
    else input.mouse({float(w) * .5f, float(h) * .5f});
    return true;
  }
  static Window& of(GLFWwindow* g) { return *static_cast<Window*>(glfwGetWindowUserPointer(g)); }
  void showCursor(bool aiming) const { glfwSetCursor(handle, aiming ? aimCursor : nullptr); }

  GLFWmonitor* monitor() const {          // the one holding most of the window
    int n = 0, x, y, w, h, best = -1;
    GLFWmonitor** all = glfwGetMonitors(&n);
    GLFWmonitor* found = glfwGetPrimaryMonitor();
    glfwGetWindowPos(handle, &x, &y); glfwGetWindowSize(handle, &w, &h);
    for (int i = 0; i < n; ++i) {
      int mx, my; glfwGetMonitorPos(all[i], &mx, &my);
      const GLFWvidmode* v = glfwGetVideoMode(all[i]);
      if (!v) continue;
      const int area = std::max(0, std::min(x + w, mx + v->width) - std::max(x, mx)) * std::max(0, std::min(y + h, my + v->height) - std::max(y, my));
      if (area > best) { best = area; found = all[i]; }
    }
    return found;
  }
  void toggleFullscreen() {               // borderless: an undecorated window covering the monitor, no mode switch
    if (fullscreen) {
      glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_TRUE);
      glfwSetWindowPos(handle, restore[0], restore[1]);
      glfwSetWindowSize(handle, restore[2], restore[3]);
      fullscreen = false;
      return;
    }
    GLFWmonitor* m = monitor();
    const GLFWvidmode* v = m ? glfwGetVideoMode(m) : nullptr;
    if (!v) return;
    glfwGetWindowPos(handle, &restore[0], &restore[1]); glfwGetWindowSize(handle, &restore[2], &restore[3]);
    int mx, my; glfwGetMonitorPos(m, &mx, &my);
    glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_FALSE);
    glfwSetWindowPos(handle, mx, my);
    glfwSetWindowSize(handle, v->width, v->height);
    fullscreen = true;
  }
  GLFWcursor* aimCursor = nullptr;
};

int run(const Options& options) {
  std::string error;
  Script script;
  const bool scripted = !options.script.empty();
  if (scripted && !script.load(options.script, error)) { showError(error); return 2; }
  const std::string assets = findAssets(options.assets, error);
  if (assets.empty()) { showError(error); return 1; }

  Window window;                          // declared before the renderer, so it outlives it
  window.live = !scripted;
  if (!window.create(options, error)) { showError(error); return 1; }
  Renderer renderer;
  RendererConfig config;
  config.window = window.handle;
  glfwGetFramebufferSize(window.handle, &config.width, &config.height);
  config.shadowSize = 4096;
  config.vsync = !scripted;
  config.validation = options.validation;
  config.assetDir = assets;
  if (!renderer.init(config, error)) { showError(error); return 1; }
  logLine("drawing with " + renderer.deviceName());
  Content content;
  if (!loadContent(renderer, assets, content, error)) { showError(error); return 1; }

  Game game(content, options.versusBot, options.seed, options.log);
  for (const auto& [id, set] : {std::pair{&options.character, &Game::setCharacter}, std::pair{&options.versus, &Game::setOpponent}}) {
    if (id->empty()) continue;
    if (content.find(*id) < 0) { showError("There is no character called " + *id + "."); return 2; }
    (game.*set)(content.find(*id));
  }
  if (!scripted) game.loadInBackground();
  if (options.zoom != 1) game.setZoom(options.zoom);
  PauseMenu menu;
  const TextMeasure measure = [&](const std::string& t, float size) { return renderer.textSize(t, size); };
  window.showCursor(true);
  bool stats = false, wasOpen = false, failed = false;
  float smoothMs = 0, accumulator = 0;
  double last = glfwGetTime(), scriptTime = 0;
  long frame = 0;
  FrameScene scene;

  for (bool running = true; running && !glfwWindowShouldClose(window.handle); ++frame) {
    glfwPollEvents();
    InputLayer& input = window.input;
    std::vector<ScriptCommand> commands;
    if (scripted) commands = script.advance(scriptTime, input);
    bool shot = false;
    for (const ScriptCommand& c : commands) {
      if (c.kind == ScriptCommand::Quit) running = false;
      if (c.kind == ScriptCommand::Shot) shot = true;
      if (c.kind == ScriptCommand::Resize) {
        glfwSetWindowSize(window.handle, int(c.pos.x), int(c.pos.y));
        for (int i = 0; i < 20; ++i) { glfwWaitEventsTimeout(0.01); int w, h; glfwGetWindowSize(window.handle, &w, &h); if (w == int(c.pos.x) && h == int(c.pos.y)) break; }
        window.resized = true;
      }
    }

    const double now = glfwGetTime();
    const float elapsed = float(now - last);
    last = now;
    smoothMs = smoothMs == 0 ? elapsed * 1000 : glm::mix(smoothMs, elapsed * 1000, .08f);
    const float dt = scripted ? World::kStep : std::min(elapsed, kLongestFrame);

    int fw, fh, ww, wh;
    glfwGetFramebufferSize(window.handle, &fw, &fh); glfwGetWindowSize(window.handle, &ww, &wh);
    if (window.resized) { renderer.resize(fw, fh); window.resized = false; }
    const bool minimised = fw <= 0 || fh <= 0;
    const glm::vec2 screen(std::max(fw, 1), std::max(fh, 1)), windowSize(std::max(ww, 1), std::max(wh, 1));
    const glm::vec2 pointer01 = input.mousePos() / windowSize, pointer = pointer01 * screen;
    const glm::vec2 ndc(pointer01.x * 2 - 1, 1 - pointer01.y * 2);

    if (input.keyPressed(GLFW_KEY_F11)) window.toggleFullscreen();
    if (input.keyPressed(GLFW_KEY_F3)) stats = !stats;
    if (menu.open()) {
      switch (menu.update(input, pointer, screen)) {
        case MenuAction::Resume: menu.hide(); break;
        case MenuAction::ToggleOpponent: game.setVersusBot(!game.versusBot()); break;
        case MenuAction::Quit: running = false; break;
        case MenuAction::None: break;
      }
      if (!menu.open()) { input.releaseAll(); accumulator = 0; }
    } else if (input.keyPressed(GLFW_KEY_ESCAPE) || input.focusLost() || minimised) {
      menu.show();
      input.releaseAll();
    } else {
      if (input.keyPressed(GLFW_KEY_TAB)) game.setVersusBot(!game.versusBot());
      for (int i = 0; i < 9; ++i) if (input.keyPressed(GLFW_KEY_1 + i)) game.setCharacter(i);
      if (input.keyPressed(GLFW_KEY_R)) game.newMatch();
    }
    if (menu.open() != wasOpen) { wasOpen = menu.open(); window.showCursor(!wasOpen); }

    game.setAspect(screen.x / screen.y);
    if (!menu.open()) {
      game.collectInput(input, ndc);
      if (scripted) { game.step(); game.update(dt, 1, ndc); }
      else {
        for (accumulator += dt; accumulator >= World::kStep; accumulator -= World::kStep) game.step();
        game.update(dt, accumulator / World::kStep, ndc);
      }
    }
    input.endFrame();
    scriptTime += World::kStep;

    if (minimised) { glfwWaitEventsTimeout(0.05); continue; }
    if (scripted && !shot && frame % options.drawEvery != 0) continue;
    scene.instances.clear(); scene.lights.clear(); scene.particles.clear(); scene.decals.clear(); scene.trails.clear(); scene.rects.clear(); scene.texts.clear(); scene.occluders.clear();
    game.build(scene, screen, measure, !menu.open());
    if (menu.open()) menu.draw(scene, screen, game.versusBot());
    if (stats) drawStats(scene, screen, smoothMs, renderer.deviceName());
    if (!renderer.draw(scene, error)) { showError(error); failed = true; break; }
    for (const ScriptCommand& c : commands)
      if (c.kind == ScriptCommand::Shot && !renderer.screenshot(c.path)) { logLine("could not write the screenshot " + c.path); failed = true; }
  }
  if (options.validation) logLine(std::to_string(renderer.validationErrors()) + " validation errors");
  return failed ? 1 : 0;
}
}
}

int main(int argc, char** argv) {
  vor::attachParentConsole();
  vor::Options options;
  std::string error;
  if (!vor::parseOptions(argc, argv, options, error)) { vor::showError(error); return 2; }
  if (options.help) { std::printf("%s", vor::usage()); return 0; }
  return vor::run(options);
}
