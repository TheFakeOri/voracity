#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>
#include <GLFW/glfw3.h>
#include "audio/audio.h"
#include "content.h"
#include "front.h"
#include "game.h"
#include "gamepad.h"
#include "input.h"
#include "mathx.h"
#include "menu.h"
#include "net/session.h"
#include "net/steam.h"
#include "online_menu.h"
#include "options.h"
#include "platform.h"
#include "roster.h"
#include "script.h"
#include "settings.h"
#include "sound_file.h"
#include "sounds.h"
#include "speed.h"
#include "stage.h"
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
      if (!of(g).live) return;
      if (action == GLFW_REPEAT) of(g).input.repeat(key);
      else of(g).input.key(key, action == GLFW_PRESS);
    });
    glfwSetCharCallback(handle, [](GLFWwindow* g, unsigned letter) { if (of(g).live) of(g).input.letter(letter); });
    glfwSetMouseButtonCallback(handle, [](GLFWwindow* g, int b, int action, int) { if (of(g).live) of(g).input.button(b, action == GLFW_PRESS); });
    glfwSetScrollCallback(handle, [](GLFWwindow* g, double, double y) { if (of(g).live) of(g).input.wheel(float(y)); });
    glfwSetCursorPosCallback(handle, [](GLFWwindow* g, double x, double y) { if (of(g).live) of(g).input.mouse({float(x), float(y)}); });
    glfwSetWindowFocusCallback(handle, [](GLFWwindow* g, int gained) { if (of(g).live) of(g).input.focus(gained == GLFW_TRUE); });
    if (live) { double x, y; glfwGetCursorPos(handle, &x, &y); input.mouse({float(x), float(y)}); }
    else input.mouse({float(w) * .5f, float(h) * .5f});
    return true;
  }
  static Window& of(GLFWwindow* g) { return *static_cast<Window*>(glfwGetWindowUserPointer(g)); }
  void showCursor(bool aiming, bool hidden, bool captured = false) {
    glfwSetCursor(handle, aiming ? aimCursor : nullptr);
    input.jump();
    if (captured) {                       // it never reaches an edge, and only tells how far it was moved
      glfwSetInputMode(handle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
      if (glfwRawMouseMotionSupported()) glfwSetInputMode(handle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
      return;
    }
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(handle, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
    glfwSetInputMode(handle, GLFW_CURSOR, hidden ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
  }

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

  Gamepads gamepads;                      // before Steam, which would keep the controllers from it
  if (!scripted) openLog(), gamepads.begin(assets);

  // Steam comes before the window, so that its overlay finds the game. Without Steam only online play is missing.
  struct SteamUse { ~SteamUse() { net::steam::stop(); } } steamUse;
  std::string noSteam;
  if ((!scripted || options.realTime) && !net::steam::start(noSteam)) logLine("no online play: " + noSteam);

  Window window;                          // declared before the renderer, so it outlives it
  window.live = !scripted;
  if (!window.create(options, error)) { showError(error); return 1; }
  Renderer renderer;
  Settings settings;
  const bool measured = !options.speedTest.empty();
  if (!scripted && !measured) settings.load();         // a script always runs the same, whatever this user has chosen
  RendererConfig config;
  config.window = window.handle;
  glfwGetFramebufferSize(window.handle, &config.width, &config.height);
  config.shadowSize = 4096;
  config.adaptive = !scripted && !measured, config.vsync = config.adaptive && settings.vsync, config.pictures = scripted || !options.portraits.empty();
  config.validation = options.validation;
  config.assetDir = assets;
  if (!renderer.init(config, error)) { showError(error); return 1; }
  logLine("drawing with " + renderer.deviceName());
  int quality = settings.quality;
  const auto setQuality = [&] {
    if (scripted) return;
    if ((quality = settings.quality) < 0 && (settings.suits < 0 || settings.card != renderer.deviceName())) settings.suits = int(renderer.suggested()), settings.card = renderer.deviceName(), settings.changed = true;
    renderer.setQuality(Quality(quality < 0 ? settings.suits : quality));
  };
  if (options.portraits.empty()) setQuality();   // before the textures, which follow it
  const auto setPicture = [&] { if (!scripted && !measured && options.portraits.empty()) renderer.setScale(float(settings.scale) / 100), renderer.setVsync(settings.vsync); };
  Content content;
  if (!loadContent(renderer, assets, content, error)) { showError(error); return 1; }

  Audio audio;
  Sounds sounds(audio);
  SoundFile recording;                    // a script has no sound device, so its sound goes to a file
  const bool recorded = scripted && !options.soundOut.empty();
  if (!options.mute && (!scripted || recorded)) audio.init(assets, !scripted, options.log), sounds.load(assets);
  if (recorded) audio.finishLoading();
  bool away = false;                      // the player has gone to another window, so the game is quiet
  const auto setVolume = [&] { audio.volume(scripted ? 1.f : away ? 0.f : settings.loudness()), audio.levels(Settings::loudness(settings.fight), Settings::loudness(settings.around), Settings::loudness(settings.menus), Settings::loudness(settings.music)); };
  setVolume();
  int chosen[] = {0, content.playable(1) ? 1 : 0};
  for (const auto& [id, index] : {std::pair{&options.character, &chosen[0]}, std::pair{&options.versus, &chosen[1]}}) {
    if (id->empty()) continue;
    if (*index = content.find(*id); !content.playable(*index)) { showError("There is no character called " + *id + "."); return 2; }
  }
  int map = 0;
  if (!options.map.empty()) {
    const std::vector<std::string> names{"knellwater", "ruins"};
    map = int(std::find(names.begin(), names.end(), options.map) - names.begin());
    if (map >= int(content.arenas.size())) { showError("There is no arena called " + options.map + "."); return 2; }
  }
  const bool begins = options.menu || !options.direct;      // with the title screen, else straight in a fight
  const Roster roster = loadRoster(content);
  FightKeys::use(&settings.keys);
  Stage stage;
  stage.load(content);
  if (!options.portraits.empty()) {
    renderer.resize(config.width, config.height);
    for (const RosterEntry& r : roster.list) {
      if (!content.prepare(r.def, error)) { showError(error); return 1; }
      const float tall = content.looks[size_t(r.def)].height;
      logLine(content.defs[size_t(r.def)].id + " is " + std::to_string(tall) + " m tall");
      stage.face = r.face.z > 0 ? r.face : glm::vec3(0, tall * .87f, tall * .40f);
      stage.shot(Stage::Shot::Portrait, true);
      stage.turn = r.turn;
      stage.one.set(r.def);
      for (int i = 0; i < 90; ++i) stage.update(content, World::kStep, {0, 0});
      // Four pictures: with and without the fighter, over dark and over light. tools/cut_portraits.py finds out from them what is fighter and what is not.
      for (const auto& [name, there, back] : {std::tuple{"dark", true, 0.f}, std::tuple{"light", true, .20f}, std::tuple{"dark_empty", false, 0.f}, std::tuple{"light_empty", false, .20f}}) {
        FrameScene scene;
        stage.build(scene, content, {config.width, config.height});
        scene.env.fogColor = glm::vec3(back);
        if (!there) scene.instances.clear();
        if (!renderer.draw(scene, error)) { showError(error); return 1; }
        if (!renderer.screenshot(options.portraits + "/" + content.defs[size_t(r.def)].id + "." + name + ".png")) { showError("The pictures could not be written to " + options.portraits + "."); return 1; }
      }
    }
    return 0;
  }
  Lessons lessons;
  if (!lessons.load(assets + "/ui/lessons.json", content.defs, error)) logLine("there is no practice: " + error);
  Mastery mastery;
  if (!mastery.load(assets + "/ui/mastery.json", content.defs, error)) logLine("there is nothing to earn: " + error);
  Progress progress(mastery);
  if (!scripted && !measured) progress.open(settingsFolder().empty() ? "" : settingsFolder() + "/progress.json", content.defs);
  else if (!options.progress.empty()) progress.open(options.progress, content.defs);
  Front front(content, roster, settings, stage, progress);
  if (begins && options.character.empty()) chosen[0] = front.plan.me;
  if (begins && options.versus.empty()) chosen[1] = front.plan.rival;
  front.plan.me = chosen[0], front.plan.rival = chosen[1];
  if (!options.versus.empty()) front.invite(chosen[1]);
  if (scripted) front.repeat(options.seed);
  for (int i : chosen) if (!content.prepare(i, error)) { showError(error); return 1; }
  if (options.map.empty() && begins) map = front.plan.map; else front.plan.map = map;
  content.enter(map);
  Game game(content, roster, options.versusBot, options.level < 0 ? front.plan.level : options.level, options.seed, options.log, &sounds);
  game.selfPlay(scripted && options.selfPlay);
  game.keep(&progress);
  Game again(content, roster, &sounds);      // plays the last seconds of a round once more
  bool showing = false, wasShowing = false;
  game.setSongs(settings.songs);
  Builds& builds = game.builds();
  if (!content.shop.items.empty() && !loadAdvice(assets + "/builds.json", content.shop, builds.advice, error)) logLine("no items are recommended for anybody: " + error);
  const std::string own = scripted ? "" : settingsFolder();      // as with the settings
  builds.open(own.empty() ? "" : own + "/builds.json", content.shop);
  builds.copy = [&](const std::string& text) { glfwSetClipboardString(window.handle, text.c_str()); };
  builds.paste = [&] { const char* text = glfwGetClipboardString(window.handle); return std::string(text ? text : ""); };
  if (options.rounds) front.plan.rounds = options.rounds;
  if (options.level >= 0) front.plan.level = options.level;
  if (options.mode) front.plan.kind = options.mode;
  if (!begins && options.rounds) front.plan = {chosen[0], chosen[1], options.rounds, front.plan.level, false, options.draft, options.camps, options.mode, map}, front.settle(), game.start(front.plan, true);
  else if (chosen[0] != game.character() || chosen[1] != game.opponent()) game.choose(chosen[0], chosen[1]);
  if (!scripted) game.loadInBackground();
  if (options.zoom != 1) game.setZoom(options.zoom);
  PauseMenu menu;
  net::Session session(content.arenas[0], content.defs, net::versionOf(content.rules, content.arenas[0], content.defs, content.shop), content.shop);
  for (size_t i = 1; i < content.arenas.size(); ++i) session.alsoAt(content.arenas[i]);
  OnlineMenu lobby(session, content, roster, stage, mastery);
  session.update(glfwGetTime());
  session.choose(chosen[0]);
  session.beginWithPicks(settings.picks);
  if (options.host) {
    session.hostLocal(options.host);
    if (!options.map.empty()) { net::Session::Rules r = session.rules(); r.map = map; session.setRules(r); }
  }
  else if (!options.join.empty()) session.joinLocal(options.join);
  else if (options.lobby) session.joinSteam(options.lobby);
  if (options.host || !options.join.empty() || options.lobby) lobby.show(chosen[0]);
  else if (begins) {
    front.title();
    if (!scripted) for (const RosterEntry& r : roster.list) content.begin(r.def);      // the rest arrives while the player looks at the menu
  }
  window.showCursor(false, false);
  bool aiming = false, cursorless = false, captured = false, failed = false, hadCompany = false, hadToWait = false;
  int wasStill = 0;                       // 1: the fight stands still, 2: its music as well
  constexpr float kHeld = .35f;
  float viewed = 0;                       // how long the button of the controller has been held
  int matchNumber = 0;
  float accumulator = 0, waiting = 0;
  double last = glfwGetTime(), scriptTime = 0;
  long frame = 0;
  FrameScene scene, second;
  Speed speed;
  SpeedTest speedTest;
  double copied = -10;
  const auto speedWords = [&] { return speed.words(renderer, quality < 0, settings.limit) + "\n" + gamepads.report(); };

  double due = 0;                         // when the next picture may begin, with a limit

  for (bool running = true; running && !glfwWindowShouldClose(window.handle); ++frame) {
    float rested = 0;
    if (!scripted && !measured && settings.limit > 0) {      // before the keys are looked at, so that what is drawn is as fresh as can be
      const double begun = glfwGetTime(), each = 1. / settings.limit;
      rest(std::min(due - begun, each));
      const double woken = glfwGetTime();
      due = std::max(due + each, woken + each * .5);         // a late picture is not made up for
      rested = float(woken - begun) * 1000;
    }
    glfwPollEvents();
    InputLayer& input = window.input;
    std::vector<ScriptCommand> commands;
    if (scripted) commands = script.advance(scriptTime, input, World::kStep);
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
    speed.frame(elapsed * 1000, renderer.waited() + rested);
    if (measured && frame > 0 && !speedTest.update(renderer, elapsed * 1000, renderer.waited())) {
      logLine(speedTest.report());
      std::ofstream(std::filesystem::path(std::u8string(options.speedTest.begin(), options.speedTest.end()))) << speedTest.report();
      break;
    }
    const float dt = scripted ? World::kStep : std::min(elapsed, kLongestFrame), frameTime = dt;
    if (!scripted) gamepads.poll(input, glfwGetWindowAttrib(window.handle, GLFW_FOCUSED) == GLFW_TRUE, dt);
    prompts(input.padded(), input.padKind(), gamepads.name());

    int fw, fh, ww, wh;
    glfwGetFramebufferSize(window.handle, &fw, &fh); glfwGetWindowSize(window.handle, &ww, &wh);
    if (window.resized) { renderer.resize(fw, fh); window.resized = false; }
    const bool minimised = fw <= 0 || fh <= 0;
    const glm::vec2 screen(std::max(fw, 1), std::max(fh, 1)), windowSize(std::max(ww, 1), std::max(wh, 1));
    const glm::vec2 pointer01 = input.mousePos() / windowSize, pointer = pointer01 * screen;
    const glm::vec2 ndc(pointer01.x * 2 - 1, 1 - pointer01.y * 2);

    if (!front.open() && !lobby.open() && !menu.open() && game.writing()) input.hush();
    const bool caught = SettingsPage::caught();
    if (!caught && input.keyPressed(GLFW_KEY_F11)) settings.fullscreen = !settings.fullscreen, settings.changed = true;
    if (window.live && settings.fullscreen != window.fullscreen) { window.toggleFullscreen(); settings.fullscreen = window.fullscreen; }
    if (quality != settings.quality) setQuality(), speed.clear();
    setPicture();
    // Automatic quality goes down for good when even its lowest resolution is too slow. That stops the picture for a moment, so not in the middle of a fight.
    if (quality < 0 && settings.suits > 0 && renderer.struggling() && (front.open() || lobby.open() || menu.open() || game.shopping() || game.opening())) --settings.suits, settings.changed = true, setQuality(), speed.clear();
    if (settings.frames && input.keyPressed(GLFW_KEY_F4)) glfwSetClipboardString(window.handle, speedWords().c_str()), copied = now;
    if (!caught && input.keyPressed(GLFW_KEY_F3)) settings.frames = !settings.frames, settings.changed = true;
    if (!caught && input.keyPressed(GLFW_KEY_M)) { settings.muted = !settings.muted; settings.changed = true; setVolume(); }

    // What the other players and Steam have to say. A match opens and closes by itself.
    using Stage = net::Session::Stage;
    session.update(now);
    { const Look look = progress.look(session.me().character); session.wear(look.dye, look.title); }
    const auto openLobby = [&] { menu.hide(); front.close(); lobby.show(game.online() ? game.character() : front.plan.me); input.releaseAll(); };
    if (net::Rollback* match = session.match(); match && session.number() != matchNumber) {
      matchNumber = session.number();
      game.startOnline(*match, session.names());
      std::vector<Game::Worn> worn;
      for (const net::Session::Shown& s : session.shown()) worn.push_back({mastery.color(s.dye), mastery.title(s.character, s.title)});
      game.wear(std::move(worn));
      menu.hide(); lobby.hide(); front.close();
      input.releaseAll();
      accumulator = waiting = 0;
    } else if (!match && game.online()) {
      const MatchReport report = game.report();
      game.endOnline();
      if (session.stage() == Stage::Lobby && session.result().there) menu.hide(), front.results(report, progress.finish(report, 0)), sounds.menu(report.won() ? "victory" : "defeat");
      else openLobby();
    }
    const bool company = session.company(), waitedFor = session.stage() == Stage::Lobby && session.matchIsOn();
    if (session.calledAway() || (company && !hadCompany && session.stage() == Stage::Lobby) || (hadToWait && !waitedFor && session.stage() == Stage::Lobby)) openLobby();
    hadCompany = company, hadToWait = waitedFor;
    for (const std::string& line : session.told()) if (game.online()) game.tell(line); else lobby.tell(line);
    if (const bool invited = session.invitation().has_value(); lobby.updateInvitation(input)) openLobby();
    else if (invited && !session.invitation() && input.padPressed(Pad::Menu)) input.releaseAll();       // "Not now" doesn't open the menu as well
    const bool online = game.online();
    for (const net::Session::Seat& s : session.seats()) if (content.playable(s.character) && content.state(s.character) == Content::Ready::No) content.begin(s.character);     // the match should not have to wait for them
    if (session.stage() == Stage::Lobby) content.approach(session.rules().map);
    if (!scripted) content.proceed(.006f);
    else if (front.open() || lobby.open()) while (!content.proceed(1)) std::this_thread::sleep_for(std::chrono::milliseconds(2));      // a script always sees the same

    const auto toFight = [&] { input.releaseAll(); accumulator = 0; };
    if (lobby.open()) {
      session.beginWithPicks(settings.picks);
      const OnlineMenu::Went went = lobby.update(input, pointer, screen, now, dt);
      sounds.menu(lobby.sound());
      if (content.playable(session.me().character)) front.plan.me = session.me().character;
      if (went == OnlineMenu::Went::Back) { lobby.hide(); front.menu(); input.releaseAll(); }
      if (went == OnlineMenu::Went::Practise) {
        lobby.hide();
        MatchPlan plan = front.plan;
        plan.training = true;
        game.start(plan, false);
        game.setVersusBot(true);
        toFight();
      }
    } else if (front.open()) {
      const Front::Ask ask = front.update(input, pointer, screen, dt, session.stage() != Stage::Off);
      sounds.menu(front.sound());
      if (!front.chose().empty()) sounds.flat("lockin", front.chose().c_str());
      switch (ask) {
        case Front::Ask::Fight:
          game.start(front.fight(), true);
          game.wear({{mastery.color(progress.look(front.plan.me).dye), mastery.title(front.plan.me, progress.look(front.plan.me).title)}});
          if (front.plan.practice) game.practise(lessons);
          toFight();
          break;
        case Front::Ask::Online: case Front::Ask::Lobby: openLobby(); break;
        case Front::Ask::Quit: running = false; break;
        case Front::Ask::None: break;
      }
    } else if (menu.open()) {
      using Item = PauseMenu::Item;
      const std::string pair = content.defs[size_t(game.character())].name + " against " + (online && game.fighting() == 2 ? session.names()[size_t(1 - session.match()->me())] : game.fighting() > 2 ? std::to_string(game.fighting() - 1) + " others" : content.defs[size_t(game.opponent())].name);
      std::vector<Item> items{{MenuAction::Resume, "Resume"}};
      if (online) {
        items.push_back({MenuAction::Settings, "Settings"});
        if (session.hosting()) items.push_back({MenuAction::EndMatch, company ? "End the match for all" : "End the match"});
        items.push_back({MenuAction::LeaveMatch, session.hosting() ? "Close the lobby" : "Leave the lobby"});
      } else {
        const bool run = front.plan.run && !game.training();
        if (session.stage() != Stage::Off && !run) items.push_back({MenuAction::Online, "Back to the lobby"});
        if (game.training()) items.push_back({MenuAction::ToggleOpponent, game.versusBot() ? "Opponent: bot" : "Opponent: dummy"});
        if (game.training()) items.push_back({MenuAction::Items, "Items"});
        if (game.practising() && !game.practised()) items.push_back({MenuAction::Skip, "Skip this step"});
        if (game.training()) items.push_back({MenuAction::Match, "Start a real match"});
        if (run) items.insert(items.end(), {Item{MenuAction::Settings, "Settings"}, Item{MenuAction::GiveUp, "Give up this fight, for a life"}});
        else items.insert(items.end(), {Item{MenuAction::Restart, "Start over"}, Item{MenuAction::Change, "Change fighters"}, Item{MenuAction::Settings, "Settings"}, Item{MenuAction::MainMenu, "Main menu"}});
      }
      menu.setItems(online ? "Menu" : "Paused", pair, std::move(items));
      const MenuAction action = menu.update(input, pointer, screen, settings, dt);
      sounds.menu(menu.sound());
      switch (action) {
        case MenuAction::Resume: menu.hide(); break;
        case MenuAction::Restart: menu.hide(); game.newMatch(); break;
        case MenuAction::GiveUp: menu.hide(); front.fought(game.report(), false, {}, game.world().fighters()[0]); break;
        case MenuAction::Online: openLobby(); break;
        case MenuAction::ToggleOpponent: game.setVersusBot(!game.versusBot()); break;
        case MenuAction::Skip: menu.hide(), game.skipStep(); break;
        case MenuAction::Items: menu.hide(), game.toggleShop(); break;
        case MenuAction::EndMatch: session.endMatch(); game.endOnline(); openLobby(); break;
        case MenuAction::LeaveMatch: session.leave(); game.endOnline(); openLobby(); break;
        case MenuAction::Change: case MenuAction::Match: case MenuAction::MainMenu:
          menu.hide();
          front.plan.me = game.character(), front.plan.rival = game.opponent(), front.plan.training = game.training() && action != MenuAction::Match;
          if (action == MenuAction::Match && game.practising()) front.against();
          else if (action != MenuAction::MainMenu) front.choose(); else front.menu();
          break;
        case MenuAction::Settings: case MenuAction::None: break;
      }
      if (!menu.open()) toFight();
    } else if (showing && (input.confirmed() || input.back() || input.keyPressed(GLFW_KEY_ESCAPE) || input.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))) {
      showing = false, input.releaseAll();
    } else if (game.shopping() && input.back() && game.shopBack()) {
      input.releaseAll();
    } else if (game.training() && game.shopping() && (input.back() || settings.keys.translate(input, game.eyed()).keyPressed(GLFW_KEY_B))) {
      game.toggleShop(), sounds.menu("back"), input.releaseAll();
    } else if (input.keyPressed(GLFW_KEY_ESCAPE) || input.padPressed(Pad::Menu) || (game.shopping() && input.back()) || (!online && (input.focusLost() || input.padLost() || minimised))) {
      menu.show(), game.letGo(), sounds.menu("opens");
      input.releaseAll();
    } else if (game.shopping()) {
      game.shop(input, pointer, screen, dt);
      if (!game.shopping()) toFight();
    } else {
      const InputLayer keys = settings.keys.translate(input, game.eyed());
      if (keys.keyPressed(GLFW_KEY_H)) game.toggleMoves();
      if (!online && game.opening() && (input.confirmed() || input.buttonPressed(GLFW_MOUSE_BUTTON_LEFT))) game.skipOpening(), input.releaseAll();
      if (input.confirmed()) game.skipEnding(), game.goOn();
      viewed = input.padDown(Pad::View) ? viewed + dt : 0;
      if (viewed >= kHeld && viewed - dt < kHeld && !game.training()) game.toggleMoves();       // a tap lists the abilities, holding it shows the scores
      game.showScores(!game.training() && (keys.keyDown(GLFW_KEY_TAB) || viewed >= kHeld));
      game.hurry(input.keyDown(GLFW_KEY_SPACE) || input.padDown(Pad::A));
      if (game.practised() && !progress.of(game.character()).practised) progress.practised(game.character());
      if (game.practising() && input.keyPressed(GLFW_KEY_ENTER)) {
        if (game.practised()) front.plan.me = game.character(), front.against(), sounds.menu("press"), input.releaseAll();
        else game.skipStep();
      }
      if (game.training()) {
        if (keys.keyPressed(GLFW_KEY_TAB)) game.setVersusBot(!game.versusBot());
        if (keys.keyPressed(GLFW_KEY_PAGE_UP)) game.nextCharacter();
        if (keys.keyPressed(GLFW_KEY_PAGE_DOWN)) game.nextOpponent();
        if (keys.keyPressed(GLFW_KEY_BACKSPACE)) game.newMatch();
        if (keys.keyPressed(GLFW_KEY_B)) game.toggleShop(), sounds.menu("press"), input.releaseAll();
      }
      if (game.finished()) {
        const MatchPlan now = front.fight();
        Progress::Gain gain = progress.finish(game.report(), now.level, now.map, now.run);
        if (now.run) front.fought(game.report(), game.report().won(), std::move(gain), game.world().fighters()[0]); else front.results(game.report(), std::move(gain));
        sounds.menu(game.report().won() ? "victory" : "defeat"), input.releaseAll();
      }
    }
    // Either a fight is on the screen, or the stage behind the menus.
    const bool staged = front.open() || lobby.open(), anyMenu = menu.open() || staged, paused = anyMenu && !game.online();      // an online match goes on behind the menu
    if (staged) stage.update(content, dt, input.padded() ? glm::vec2(0) : ndc), sounds.menuFrame(dt, front.open() ? front.theme() : "", !front.open() || !front.titled(), settings.music > 0);
    setVolume();
    game.setTaste(float(settings.shake) / 100, settings.numbers, settings.aimHelp), game.setLook(float(settings.look) / 100), game.setBeat(settings.beat), game.setCalm(settings.calm), again.setCalm(settings.calm), sides(settings.sides), hudSize(float(settings.hud) / 100);
    if (settings.songs != game.songs()) settings.songs = game.songs(), settings.changed = true;
    const bool pointing = anyMenu || game.shopping();
    const bool capture = !pointing && window.live && game.looking();
    if (aiming == pointing || cursorless != input.padded() || captured != capture) {
      if (aiming == pointing && !scripted && !measured) settings.save();
      aiming = !pointing, cursorless = input.padded(), captured = capture;
      window.showCursor(aiming, cursorless, captured);
    }
    if (const int still = paused ? staged ? 1 : 2 : 0; still != wasStill) wasStill = still, audio.pause(still > 0, still > 1);      // the menus have music of their own
    const bool gone = !scripted && paused && (minimised || !glfwGetWindowAttrib(window.handle, GLFW_FOCUSED));
    if (gone != away) { away = gone; setVolume(); }

    game.setAspect(screen.x / screen.y);
    if (!paused && !showing && (scripted ? options.replays : settings.replays) && game.rerun()) { showing = again.replay(game); if (showing) sounds.flat("replay", "begins"); }
    if (showing && (staged || game.shopping() || !game.rerunning())) showing = false;      // online the match does not wait
    game.quiet(showing);
    again.setAspect(screen.x / screen.y), again.setTaste(float(settings.shake) / 100, settings.numbers, false);
    if (showing && !paused) showing = again.playBack(frameTime);
    if (std::exchange(wasShowing, showing) && !showing) game.replayed();
    if (!paused && !(showing && !game.online())) {
      if (anyMenu || showing || game.opening() || game.shopping()) game.idle();
      else game.collectInput(settings.keys.translate(input, game.eyed()), ndc, dt);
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
        game.setLine(session.ping(), waiting, waiting > 0 ? session.waitingFor() : "");
        game.update(dt, std::min(1.f, accumulator / World::kStep), ndc);
      } else if (scripted && game.pace() == 1) { game.step(); game.update(dt, 1, ndc); }
      else {
        const float dt = game.pace() * frameTime;           // the last blow of a match falls in slow motion
        for (accumulator += dt; accumulator >= World::kStep; accumulator -= World::kStep) game.step();
        game.update(dt, accumulator / World::kStep, ndc);
      }
    }
    input.endFrame();
    scriptTime += World::kStep;
    if (recorded) recording.add(audio);

    if (minimised) { glfwWaitEventsTimeout(session.stage() == Stage::Off ? 0.05 : 0.008); continue; }
    if (scripted && !shot && frame % options.drawEvery != 0) continue;
    scene.scenery = scene.page = false, scene.instances.clear(); scene.lights.clear(); scene.particles.clear(); scene.decals.clear(); scene.trails.clear(); scene.energies.clear(); scene.rects.clear(); scene.texts.clear(); scene.layers.clear(); scene.occluders.clear(); scene.hearing.sounds.clear();
    if (staged) {
      scene.hearing.strength = 0;
      stage.build(scene, content, screen);
      if (lobby.open()) lobby.draw(scene, screen); else front.draw(scene, screen);
    } else {
      game.point(anyMenu || input.padded() ? glm::vec2(-1) : pointer);
      (showing ? again : game).build(scene, screen, !paused);
      if (menu.open()) scene.env.bent = 0, menu.draw(scene, screen, content, roster.of(game.character()), settings, game.world(), game.me());
    }
    lobby.drawNotice(scene, screen);
    drawNote(scene, screen, gamepads.notice());
    if (settings.muted) drawSoundOff(scene, screen);
    if (settings.frames) drawStats(scene, screen, speedWords(), now - copied < 2);
    const bool inset = !staged && !showing && game.inset(second);
    if (!renderer.draw(scene, error, inset ? &second : nullptr, staged ? nullptr : &(showing ? again : game).views(scene, screen))) { showError(error); failed = true; break; }
    for (const ScriptCommand& c : commands)
      if (c.kind == ScriptCommand::Shot && !renderer.screenshot(c.path)) { logLine("could not write the screenshot " + c.path); failed = true; }
  }
  if (!scripted && !measured) settings.save();
  progress.save();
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
  if (argc > 1 && std::string(argv[1]) == vor::PadReader::kOption) return vor::PadReader::serve(argc, argv);
  vor::attachParentConsole();
  vor::Options options;
  std::string error;
  if (!vor::parseOptions(argc, argv, options, error)) { vor::showError(error); return 2; }
  if (options.help) { std::printf("%s", vor::usage()); return 0; }
  return vor::run(options);
}
