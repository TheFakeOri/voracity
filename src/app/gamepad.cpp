#include "gamepad.h"
#include "platform.h"
namespace vor {
namespace {
constexpr float kAlone = .5f;                          // seconds a controller has to be in use in only one of the two lists until that list is taken
constexpr float kShown = 5, kLook = 1;                 // seconds a notice stays, and between two looks at what else there is
bool active(const Pads& pads) { for (const PadReport& p : pads) if (p.usable && p.state.active()) return true; return false; }
}
const PadReport* PadChoice::choose(const Pads& own, const Pads& other, float dt) {
  const bool a = anyUsable(own), b = anyUsable(other), was = helped_;
  const Pads *used = helped_ ? &other : &own, *unused = helped_ ? &own : &other;
  alone_ = active(*unused) && !active(*used) ? alone_ + dt : 0;
  if (!a || !b) helped_ = b;
  else if (id_ < 0) helped_ = true;
  else if (alone_ > kAlone) helped_ = !helped_;
  if (helped_ != was) alone_ = 0, id_ = -1;
  const Pads& pads = helped_ ? other : own;
  if (id_ >= 0 && !pads[size_t(id_)].usable) id_ = -1;
  if (id_ < 0 || !pads[size_t(id_)].state.active())
    for (int i = 0; i < int(pads.size()); ++i) if (pads[size_t(i)].usable && (id_ < 0 || pads[size_t(i)].state.active())) { id_ = i; if (pads[size_t(i)].state.active()) break; }
  const std::string name = id_ >= 0 ? pads[size_t(id_)].name : "";
  changed_ = name != name_;
  name_ = name;
  return id_ >= 0 ? &pads[size_t(id_)] : nullptr;
}

Gamepads::Gamepads() = default;
Gamepads::~Gamepads() = default;
void Gamepads::begin(const std::string& assets) { assets_ = assets; reader_ = std::make_unique<PadReader>(); }
void Gamepads::tell(const std::string& what) { notice_ = what, shown_ = kShown; }
void Gamepads::poll(InputLayer& in, bool listening, float dt) {
  if (!mapped_) learnControllers(assets_), mapped_ = true;      // once GLFW runs
  readPads(own_);
  if (!reader_ || !reader_->read(other_, dt)) other_ = {};
  const PadReport* pad = choice_.choose(own_, other_, dt);
  if (choice_.changed()) {
    if (pad) tell("Controller connected: " + std::string(pad->name));
    else tell("The controller is gone");
    name_ = pad ? pad->name : "";
  }
  shown_ -= dt;
  if ((since_ -= dt) <= 0) {
    since_ = kLook;
    if (const std::string now = report(); now != told_) logLine(told_ = now);
  }
  if (pad) {
    there_ = true;
    PadState now = pad->state;
    if (!listening) now = {}, now.kind = pad->state.kind;
    in.pad(now, dt);
  } else if (there_) there_ = false, in.padGone();
}
std::string Gamepads::report() const {
  std::string out = "controller in use: " + (name_.empty() ? "none" : name_);
  for (const auto& [pads, who] : {std::pair{&own_, "game"}, std::pair{&other_, "helper"}}) {
    bool any = false;
    for (const PadReport& p : *pads) if (p.there) any = true, out += "\n" + std::string(who) + " sees " + p.name + (p.usable ? "" : ", which it doesn't know") + " (" + p.id + ")";
    if (!any) out += "\n" + std::string(who) + " sees no controller";
  }
  return out;
}
}
