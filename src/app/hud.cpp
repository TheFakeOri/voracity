#include "hud.h"
#include <cstdio>
#include "mathx.h"
namespace vor {
namespace {
constexpr float kHint = 9.f, kNumberLife = .85f;
constexpr size_t kMaxNumbers = 24;
const glm::vec4 kPanel(.035f, .042f, .06f, .78f), kText(.93f, .95f, .98f, 1), kDim(.68f, .73f, .8f, 1), kGold(1.f, .8f, .42f, 1);
glm::vec4 faded(glm::vec4 c, float a) { c.a *= a; return c; }
void rect(FrameScene& s, glm::vec2 pos, glm::vec2 size, glm::vec4 color, float radius = 0) {
  UiRect r; r.pos = pos; r.size = size; r.color = color; r.radius = radius;
  s.rects.push_back(r);
}
std::string whole(float v) { char b[16]; std::snprintf(b, sizeof b, "%d", int(std::ceil(v - 1e-3f))); return b; }
}
float uiScale(glm::vec2 screen) { return std::clamp(std::pow(std::min(screen.x / 1600.f, screen.y / 900.f), .8f), .5f, 4.f); }

void label(FrameScene& s, glm::vec2 pos, float size, glm::vec4 color, const std::string& text, int align) {
  UiText t; t.pos = pos; t.size = size; t.color = color; t.text = text; t.align = align;
  s.texts.push_back(std::move(t));
}

void Hud::reset() { *this = {}; }
void Hud::damage(glm::vec3 pos, float amount, bool toPlayer, float side) {
  for (Number& n : numbers_)      // hits in quick succession add up instead of printing over each other
    if (n.toPlayer == toPlayer && n.age < .2f && glm::length(n.pos - pos) < 1.2f) { n.amount += amount; n.pos = pos; n.age = 0; return; }
  if (numbers_.size() >= kMaxNumbers) numbers_.erase(numbers_.begin());
  spread_ = (spread_ + 1) % 5;
  numbers_.push_back({pos, amount, (float(spread_) - 2) * .22f, 0, toPlayer, side});
}
void Hud::roundWon(int winner, int player) { bannerKind_ = winner < 0 ? 3 : winner == player ? 1 : 2; banner_ = 0; }
void Hud::roundStarted() { fight_ = .8f; }
void Hud::update(float dt, const World& world, int player) {
  hintTime_ += dt;
  banner_ += dt;
  if (world.phase() != Phase::RoundOver) bannerKind_ = 0;
  fight_ = std::max(0.f, fight_ - dt);
  for (Number& n : numbers_) n.age += dt;
  std::erase_if(numbers_, [](const Number& n) { return n.age >= kNumberLife; });
  const Fighter& f = world.fighters()[size_t(player)];
  for (int s = 0; s < SlotCount; ++s) {
    ready_[s] = std::max(0.f, ready_[s] - dt * 3);
    if (wasCooling_[s] > 0 && f.cooldown[s] <= 0 && s != Attack) ready_[s] = 1;
    wasCooling_[s] = f.cooldown[s];
  }
}

glm::vec2 Hud::barRoom(glm::vec2 screen) { return glm::vec2(122, 37) * uiScale(screen); }
void Hud::bar(FrameScene& s, glm::vec2 at, glm::vec2 screen, const std::string& name, float health, float maxHealth, const HealthView& view, glm::vec3 color, bool stunned) const {
  const float k = uiScale(screen), w = std::round(112 * k), h = std::round(11 * k), b = std::max(1.f, std::round(2 * k));
  at = glm::round(at - glm::vec2(w / 2, h));
  const float ratio = saturate(health / std::max(1.f, maxHealth));
  rect(s, at - b, glm::vec2(w, h) + 2 * b, {.02f, .025f, .035f, .88f}, 3 * k);
  if (view.chip > ratio) rect(s, at + glm::vec2(w * ratio, 0), {w * (view.chip - ratio), h}, {1.f, .9f, .72f, .95f}, 1);
  if (ratio > 0) {
    rect(s, at, {w * ratio, h}, glm::vec4(color * .82f + .04f, 1), 1.5f * k);
    rect(s, at, {w * ratio, h * .42f}, {1, 1, 1, .17f}, 1.5f * k);
  }
  for (float tick = 25; tick < maxHealth - 1; tick += 25)
    rect(s, at + glm::vec2(std::round(w * tick / maxHealth), h * .45f), {std::max(1.f, k), h * .55f}, {0, 0, 0, .55f});
  label(s, at + glm::vec2(w / 2, -19 * k), 15 * k, stunned ? kGold : kText, stunned ? "Stunned" : name, 1);
}

void Hud::abilities(FrameScene& s, glm::vec2 screen, const World& world, const Fighter& f) const {
  const float k = uiScale(screen), box = std::round(66 * k), gap = std::round(14 * k), b = std::round(2 * k);
  const CharacterDef& def = world.def(f.def);
  const char* keys[SlotCount] = {"Left click", "Q", "Space"};
  const float total = box * 3 + gap * 2, top = screen.y - box - 34 * k;
  float x = std::round((screen.x - total) / 2);
  // Own health, large enough to read without looking for the bar over the head.
  const float hw = total + 70 * k, hh = std::round(16 * k), hy = std::round(top - hh - 14 * k), hx = std::round((screen.x - hw) / 2);
  const float ratio = saturate(f.health / std::max(1.f, def.health));
  const glm::vec4 fill = ratio < .28f ? glm::vec4(.95f, .24f, .16f, 1) : glm::vec4(.17f, .6f, .95f, 1);
  rect(s, {hx - b, hy - b}, {hw + 2 * b, hh + 2 * b}, kPanel, 5 * k);
  if (ratio > 0) { rect(s, {hx, hy}, {hw * ratio, hh}, fill, 3 * k); rect(s, {hx, hy}, {hw * ratio, hh * .4f}, {1, 1, 1, .15f}, 3 * k); }
  label(s, {screen.x / 2, hy + hh / 2 - 8 * k}, 14 * k, kText, whole(f.health) + " / " + whole(def.health), 1);
  for (int i = 0; i < SlotCount; ++i, x += box + gap) {
    const bool cooling = f.cooldown[i] > 0, casting = f.castSlot == i;
    const glm::vec4 edge = casting ? kGold : cooling ? glm::vec4(.24f, .27f, .33f, .9f) : glm::vec4(.55f, .62f, .72f, .95f);
    rect(s, {x - b, top - b}, glm::vec2(box + 2 * b), edge, 10 * k);
    rect(s, {x, top}, glm::vec2(box), {.06f, .072f, .1f, 1}, 8 * k);
    UiRect icon; icon.pos = {x + box * .14f, top + box * .14f}; icon.size = glm::vec2(box * .72f); icon.icon = i;
    icon.color = f.act == Act::Dead ? glm::vec4(.35f, .37f, .42f, 1) : cooling && i != Attack ? glm::vec4(.5f, .53f, .6f, 1) : glm::vec4(glm::mix(def.color, glm::vec3(1), .5f), 1);
    s.rects.push_back(icon);
    if (cooling) {
      UiRect wedge; wedge.pos = {x, top}; wedge.size = glm::vec2(box); wedge.color = {0, 0, 0, .62f}; wedge.radius = 8 * k;
      wedge.radial = saturate(f.cooldown[i] / std::max(.01f, world.ability(f, i).cooldown));
      s.rects.push_back(wedge);
      if (f.cooldown[i] > .05f && world.ability(f, i).cooldown >= 1.5f) {
        char left[16];
        if (f.cooldown[i] >= 1) std::snprintf(left, sizeof left, "%d", int(std::ceil(f.cooldown[i])));
        else std::snprintf(left, sizeof left, "%.1f", double(f.cooldown[i]));
        label(s, {x + box / 2, top + box / 2 - 15 * k}, 27 * k, kText, left, 1);
      }
    }
    if (ready_[i] > 0) rect(s, {x, top}, glm::vec2(box), {1, 1, 1, .5f * ready_[i]}, 8 * k);
    label(s, {x + box / 2, top + box + 6 * k}, 15 * k, cooling && i != Attack ? kDim : kText, keys[i], 1);
  }
}

void Hud::hint(FrameScene& s, glm::vec2 screen, const TextMeasure& measure, const World& world, const Fighter& f, bool versusBot, const KitView& kit) const {
  if (hintTime_ > kHint) return;
  const float k = uiScale(screen), a = saturate((kHint - hintTime_) / .6f) * saturate(hintTime_ / .25f), size = 16 * k, line = 25 * k, pad = 16 * k;
  const std::vector<std::pair<std::string, std::string>> rows = {
    {"WASD", "Move"}, {"Mouse", "Aim"}, {"Left click", world.ability(f, Attack).name}, {"Right click or Q", world.ability(f, Skill).name},
    {"Space or Shift", world.ability(f, Dash).name}, {kit.characters > 2 ? "1 - " + std::to_string(kit.characters) : "1 / 2", "Change character"}, {"Tab", versusBot ? "Train on the dummy" : "Fight the bot"},
    {"R", "Restart"}, {"Esc", "Menu"}};
  float left = 0, right = 0;
  for (const auto& r : rows) { left = std::max(left, measure(r.first, size).x); right = std::max(right, measure(r.second, size).x); }
  const glm::vec2 panel(left + right + 18 * k + 2 * pad, line * float(rows.size()) + 2 * pad - 6 * k);
  glm::vec2 pos(std::round(24 * k), std::round(screen.y - panel.y - 24 * k));
  if (pos.x + panel.x > screen.x / 2 - 155 * k) pos.y -= std::round(120 * k);   // narrow window: sit above the ability bar
  rect(s, pos, panel, faded(kPanel, a), 10 * k);
  float y = pos.y + pad;
  for (const auto& r : rows) {
    label(s, {pos.x + pad, y}, size, faded(kGold, a), r.first);
    label(s, {pos.x + pad + left + 18 * k, y}, size, faded(kText, a), r.second);
    y += line;
  }
}

void Hud::kitPanel(FrameScene& s, glm::vec2 screen, const TextMeasure& measure, const KitView& kit) const {
  std::vector<std::pair<std::string, std::string>> rows;
  if (!kit.weapon.empty()) rows.push_back({kit.weapons > 1 ? "F" : "", kit.weapon});
  if (!kit.action.empty()) { rows.push_back({"E", kit.action}); rows.push_back({"Wheel or Z / X", "Next"}); }
  if (!kit.group.empty()) rows.push_back({"C", kit.group});
  if (rows.empty()) return;
  const float k = uiScale(screen), size = 16 * k, line = 25 * k, pad = 14 * k;
  float left = 0, right = 0;
  for (const auto& r : rows) { left = std::max(left, measure(r.first, size).x); right = std::max(right, measure(r.second, size).x); }
  const glm::vec2 panel(left + right + 16 * k + 2 * pad, line * float(rows.size()) + 2 * pad - 6 * k), pos = glm::round(screen - panel - 24 * k);
  rect(s, pos, panel, kPanel, 10 * k);
  float y = pos.y + pad;
  for (const auto& r : rows) {
    label(s, {pos.x + pad, y}, size, kGold, r.first);
    label(s, {pos.x + pad + left + 16 * k, y}, size, kText, r.second);
    y += line;
  }
}

void Hud::draw(FrameScene& s, const ViewCamera& camera, glm::vec2 screen, const TextMeasure& measure, const World& world, int player, bool versusBot, const KitView& kit) const {
  const float k = uiScale(screen);
  const Fighter& me = world.fighters()[size_t(player)];
  for (const Number& n : numbers_) {
    glm::vec2 at;
    const float t = n.age / kNumberLife, rise = 1 - (1 - t) * (1 - t);
    if (!camera.project(n.pos, screen, at)) continue;
    const float pop = 1 + .55f * std::max(0.f, 1 - n.age / .12f), size = (24 + std::min(n.amount, 30.f) * .5f) * k * pop;
    const float halfWidth = size * .3f * float(whole(n.amount).size());
    at += glm::vec2(n.side * (halfWidth + (68 + std::abs(n.drift) * 40 * (1 + t)) * k), (-4 - rise * 46) * k);   // beside the health bar, never over it
    const glm::vec4 c = n.toPlayer ? glm::vec4(1.f, .36f, .28f, 1) : glm::vec4(1.f, .92f, .62f, 1);
    label(s, at - glm::vec2(0, size / 2), size, faded(c, saturate((1 - t) * 2.5f)), whole(n.amount), 1);
  }
  abilities(s, screen, world, me);
  hint(s, screen, measure, world, me, versusBot, kit);
  kitPanel(s, screen, measure, kit);
  const float cx = screen.x / 2;
  // Score, or what this mode is for
  if (versusBot) {
    const glm::vec2 size(190 * k, 52 * k), pos(std::round(cx - size.x / 2), std::round(14 * k));
    rect(s, pos, size, kPanel, 10 * k);
    rect(s, pos + glm::vec2(8 * k, size.y - 6 * k), {size.x / 2 - 12 * k, 3 * k}, {.17f, .6f, .95f, .95f}, k);
    rect(s, pos + glm::vec2(size.x / 2 + 4 * k, size.y - 6 * k), {size.x / 2 - 12 * k, 3 * k}, {.95f, .24f, .16f, .95f}, k);
    char a[16], b[16];
    std::snprintf(a, sizeof a, "%d", world.score(me.team)); std::snprintf(b, sizeof b, "%d", world.score(1 - me.team));
    label(s, {cx - 24 * k, pos.y + 8 * k}, 30 * k, kText, a, 2);
    label(s, {cx, pos.y + 8 * k}, 28 * k, kDim, ":", 1);
    label(s, {cx + 24 * k, pos.y + 8 * k}, 30 * k, kText, b, 0);
    label(s, {pos.x - 10 * k, pos.y + 14 * k}, 18 * k, kText, "You", 2);
    label(s, {pos.x + size.x + 10 * k, pos.y + 14 * k}, 18 * k, kText, "Bot", 0);
  } else {
    label(s, {cx, 16 * k}, 22 * k, kText, "Training", 1);
    label(s, {cx, 44 * k}, 15 * k, kDim, "Press Tab to fight the bot", 1);
  }
  if (!kit.loading.empty()) label(s, {cx, 74 * k}, 20 * k, faded(kText, .65f + .35f * std::sin(s.time * 5)), "Loading " + kit.loading, 1);
  // Countdown and banners
  if (world.phase() == Phase::Countdown) {
    const float left = std::max(0.f, World::kCountdown - world.phaseTime()), unit = World::kCountdown / 3;
    const int n = std::clamp(int(std::ceil(left / unit)), 1, 3);
    const float into = 1 - (left / unit - float(n - 1)), size = (92 + 60 * std::max(0.f, 1 - into * 5)) * k;
    label(s, {cx, screen.y * .27f - size / 2}, size, faded(kText, saturate((1 - into) * 4 + .15f)), std::to_string(n), 1);
  } else if (fight_ > 0) {
    const float age = .8f - fight_, size = (84 + 70 * std::max(0.f, 1 - age * 9)) * k;
    label(s, {cx, screen.y * .27f - size / 2}, size, faded(kGold, saturate(fight_ * 4)), "Fight", 1);
  }
  if (bannerKind_) {
    const float in = saturate(banner_ / .18f), size = (76 + 50 * (1 - in)) * k, h = 150 * k, y = screen.y * .27f - h / 2;
    rect(s, {0, y}, {screen.x, h}, {.02f, .025f, .04f, .62f * in});
    const glm::vec4 c = bannerKind_ == 1 ? kGold : bannerKind_ == 2 ? glm::vec4(1.f, .36f, .28f, 1) : kText;
    rect(s, {0, y}, {screen.x, 2 * k}, faded(c, .7f * in)); rect(s, {0, y + h - 2 * k}, {screen.x, 2 * k}, faded(c, .7f * in));
    label(s, {cx, y + 48 * k - size / 2 + 12 * k}, size, faded(c, in), bannerKind_ == 1 ? "You win" : bannerKind_ == 2 ? "You lose" : "Draw", 1);
    label(s, {cx, y + h - 38 * k}, 18 * k, faded(kDim, in), "Next round starts soon", 1);
  }
}

void drawStats(FrameScene& s, glm::vec2 screen, float ms, const std::string& device) {
  const float k = uiScale(screen);
  char line[64];
  std::snprintf(line, sizeof line, "%.1f ms   %.0f fps", double(ms), ms > 0 ? 1000.0 / double(ms) : 0.0);
  label(s, {12 * k, 10 * k}, 16 * k, kText, line);
  label(s, {12 * k, 32 * k}, 14 * k, kDim, device);
}
}
