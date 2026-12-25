#include <chrono>
#include <cstdio>
#include <filesystem>
#include <thread>
#include <GLFW/glfw3.h>
#include "audio/audio.h"
#include "content.h"
#include "game.h"
#include "input.h"
#include "mathx.h"
#include "menu.h"
#include "net/session.h"
#include "net/steam.h"
#include "online_menu.h"
#include "options.h"
#include "platform.h"
#include "script.h"
#include "settings.h"
#include "sound_file.h"
#include "sounds.h"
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
    glfwSetScrollCallback(handle, [](GLFWwindow* g, double, double y) { if (of(g).live) of(g).input.wheel(float(y)); });
    glfwSetCursorPosCallback(handle, [](GLFWwindow* g, double x, double y) { if (of(g).live) of(g).input.mouse({float(x), float(y)}); });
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

  // Steam comes before the window, so that its overlay finds the game. Without Steam only online play is missing.
  struct SteamUse { ~SteamUse() { net::steam::stop(); } } steamUse;
  std::string noSteam;
  if ((!scripted || options.realTime) && !net::steam::start(noSteam)) logLine("no online play: " + noSteam);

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

  Settings settings;
  if (!scripted) settings.load();         // a script always runs the same, whatever this user has chosen
  Audio audio;
  Sounds sounds(audio);
  SoundFile recording;                    // a script has no sound device, so its sound goes to a file
  const bool recorded = scripted && !options.soundOut.empty();
  if (!options.mute && (!scripted || recorded)) audio.init(assets, !scripted, options.log);
  if (recorded) audio.finishLoading();
  bool away = false;                      // the player has gone to another window, so the game is quiet
  const auto setVolume = [&] { audio.volume(scripted ? 1.f : away ? 0.f : settings.loudness()); };
  setVolume();
  int chosen[] = {0, content.playable(1) ? 1 : 0};
  for (const auto& [id, index] : {std::pair{&options.character, &chosen[0]}, std::pair{&options.versus, &chosen[1]}}) {
    if (id->empty()) continue;
    if (*index = content.find(*id); !content.playable(*index)) { showError("There is no character called " + *id + "."); return 2; }
  }
  for (int i : chosen) if (!content.prepare(i, error)) { showError(error); return 1; }
  Game game(content, options.versusBot, options.seed, options.log, &sounds);
  if (chosen[0] != game.character() || chosen[1] != game.opponent()) game.choose(chosen[0], chosen[1]);
  if (!scripted) game.loadInBackground();
  if (options.zoom != 1) game.setZoom(options.zoom);
  PauseMenu menu;
  net::Session session(content.arena, content.defs, net::versionOf(content.rules, content.arena, content.defs));
  OnlineMenu lobby(session, content);
  session.update(glfwGetTime());
  session.choose(chosen[0]);
  if (options.host) session.hostLocal(options.host);
  else if (!options.join.empty()) session.joinLocal(options.join);
  else if (options.lobby) session.joinSteam(options.lobby);
  if (options.host || !options.join.empty() || options.lobby) lobby.show(game.character());
  const TextMeasure measure = [&](const std::string& t, float size) { return renderer.textSize(t, size); };
  window.showCursor(true);
  bool stats = false, wasOpen = false, failed = false, hadCompany = false, wasPaused = false;
  int matchNumber = 0;
  float smoothMs = 0, accumulator = 0, waiting = 0;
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

    if (scripted && options.realTime) std::this_thread::sleep_for(std::chrono::duration<double>(last + World::kStep - glfwGetTime()));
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
    if (input.keyPressed(GLFW_KEY_M)) { settings.muted = !settings.muted; settings.changed = true; setVolume(); }

    // What the other player and Steam have to say. A match opens and closes by itself.
    using Stage = net::Session::Stage;
    session.update(now);
    const auto openLobby = [&] { menu.hide(); lobby.show(game.character()); input.releaseAll(); };
    if (net::Rollback* match = session.match(); match && session.number() != matchNumber) {
      matchNumber = session.number();
      game.startOnline(*match, session.them().name);
      menu.hide(); lobby.hide();
      input.releaseAll();
      accumulator = waiting = 0;
    } else if (!match && game.online()) {
      game.endOnline();
      openLobby();
    }
    const bool company = session.stage() == Stage::Lobby && session.them().here;
    if (session.calledAway() || (company && !hadCompany)) openLobby();
    hadCompany = company;
    if (lobby.updateInvitation(input)) openLobby();
    const bool online = game.online();
    if (company) for (int i : {session.me().character, session.them().character}) if (content.playable(i)) content.begin(i);     // the match should not have to wait for them
    if (!scripted) content.proceed(.006f);

    if (lobby.open()) {
      const bool stay = lobby.update(input, pointer, screen, now);
      sounds.menu(lobby.sound());
      if (!stay) { lobby.hide(); input.releaseAll(); accumulator = 0; }
    } else if (menu.open()) {
      using Item = PauseMenu::Item;
      if (online) menu.setItems("Menu", {Item{MenuAction::Resume, "Resume"}, Item{MenuAction::Sound, settings.words()}, Item{MenuAction::LeaveMatch, "Leave the match"}, Item{MenuAction::Quit, "Quit"}});
      else menu.setItems("Paused", {Item{MenuAction::Resume, "Resume"}, Item{MenuAction::Online, session.stage() == Stage::Off ? "Play online" : "Back to the lobby"},
                                    Item{MenuAction::ToggleOpponent, game.versusBot() ? "Opponent: bot" : "Opponent: training dummy"}, Item{MenuAction::Sound, settings.words()}, Item{MenuAction::Quit, "Quit"}});
      const MenuAction action = menu.update(input, pointer, screen);
      switch (action) {
        case MenuAction::Resume: menu.hide(); break;
        case MenuAction::Online: openLobby(); break;
        case MenuAction::ToggleOpponent: game.setVersusBot(!game.versusBot()); break;
        case MenuAction::Sound: case MenuAction::SoundLess: case MenuAction::SoundMore: settings.turn(action == MenuAction::SoundLess ? -1 : 1, action == MenuAction::Sound); setVolume(); break;
        case MenuAction::LeaveMatch: session.leave(); game.endOnline(); openLobby(); break;
        case MenuAction::Quit: running = false; break;
        case MenuAction::None: break;
      }
      sounds.menu(menu.sound());
      if (!menu.open()) { input.releaseAll(); accumulator = 0; }
    } else if (input.keyPressed(GLFW_KEY_ESCAPE) || (!online && (input.focusLost() || minimised))) {
      menu.show();
      input.releaseAll();
    } else if (!online) {
      if (input.keyPressed(GLFW_KEY_TAB)) game.setVersusBot(!game.versusBot());
      if (input.keyPressed(GLFW_KEY_C)) game.nextCharacter();
      if (input.keyPressed(GLFW_KEY_X)) game.nextOpponent();
      if (input.keyPressed(GLFW_KEY_BACKSPACE)) game.newMatch();
    }
    const bool anyMenu = menu.open() || lobby.open(), paused = anyMenu && !game.online();      // an online match goes on behind the menu
    if (anyMenu != wasOpen) { wasOpen = anyMenu; window.showCursor(!wasOpen); if (!scripted) settings.save(); }
    if (paused != wasPaused) { wasPaused = paused; audio.pause(paused); }
    const bool gone = !scripted && paused && (minimised || !glfwGetWindowAttrib(window.handle, GLFW_FOCUSED));
    if (gone != away) { away = gone; setVolume(); }

    game.setAspect(screen.x / screen.y);
    if (!paused) {
      if (anyMenu) game.idle();
      else game.collectInput(input, ndc);
      if (game.online()) {
        game.catchUp();
        bool stuck = false;
        for (accumulator += dt * session.pace(); accumulator >= World::kStep && !stuck;) {
          stuck = !game.step();
          if (!stuck) accumulator -= World::kStep;
        }
        waiting = stuck ? waiting + dt : 0;
        if (stuck) accumulator = World::kStep;        // no hurry afterwards
        session.send();
        game.setLine(session.ping(), waiting);
        game.update(dt, std::min(1.f, accumulator / World::kStep), ndc);
      } else if (scripted) { game.step(); game.update(dt, 1, ndc); }
      else {
        for (accumulator += dt; accumulator >= World::kStep; accumulator -= World::kStep) game.step();
        game.update(dt, accumulator / World::kStep, ndc);
      }
    }
    input.endFrame();
    scriptTime += World::kStep;
    if (recorded) recording.add(audio);

    if (minimised) { glfwWaitEventsTimeout(session.stage() == Stage::Off ? 0.05 : 0.008); continue; }
    if (scripted && !shot && frame % options.drawEvery != 0) continue;
    scene.instances.clear(); scene.lights.clear(); scene.particles.clear(); scene.decals.clear(); scene.trails.clear(); scene.rects.clear(); scene.texts.clear(); scene.occluders.clear(); scene.hearing.sounds.clear();
    game.build(scene, screen, measure, !paused);
    if (menu.open()) menu.draw(scene, screen);
    if (lobby.open()) lobby.draw(scene, screen, measure);
    lobby.drawNotice(scene, screen, measure);
    if (settings.muted) drawSoundOff(scene, screen);
    if (stats) drawStats(scene, screen, smoothMs, renderer.deviceName());
    if (!renderer.draw(scene, error)) { showError(error); failed = true; break; }
    for (const ScriptCommand& c : commands)
      if (c.kind == ScriptCommand::Shot && !renderer.screenshot(c.path)) { logLine("could not write the screenshot " + c.path); failed = true; }
  }
  if (!scripted) settings.save();
  if (recorded) {
    if (!recording.save(options.soundOut)) { logLine("could not write the sound " + options.soundOut); failed = true; }
    logLine("sound: lowest gain of the limiter " + std::to_string(audio.squeezed()));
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
