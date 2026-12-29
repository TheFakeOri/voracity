#include "audio.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <json.hpp>
#include "device.h"
#include "mixer.h"
extern "C" int stb_vorbis_decode_memory(const unsigned char* mem, int len, int* channels, int* sample_rate, short** output);
namespace vor {
namespace {
using Json = nlohmann::json;
constexpr size_t kLoaders = 3;
constexpr float kWide = 11;                 // metres to the side at which a sound is panned as far as it goes
float loud(float db) { return std::pow(10.f, db / 20); }
void note(const std::string& s) { std::fprintf(stderr, "voracity: %s\n", s.c_str()); std::fflush(stderr); }

struct Sound {
  std::string name;
  std::vector<Clip*> clips;
  float volume = 1, vary = 0, reach = 11, gap = 0;
  int voices = 4; bool loop = false; Bus bus = Bus::World;
  struct Playing { uint32_t voice; double end; };
  size_t last = size_t(-1); double started = -100; std::vector<Playing> playing;  // oldest first
};
struct Part { Sound* sound = nullptr; float at = 0, of = 0, volume = 1, pitch = 1, chance = 1; };
struct Held { uint32_t voice = 0; const Sound* sound = nullptr; float volume = 1; bool wanted = false; Clip* clip = nullptr; double began = 0; float pitch = 1; };    // began: for music, the moment at which the loop was at its beginning
constexpr double kAhead = .035, kApart = .03, kPatience = .5;     // seconds: what the way to the ears takes; how far music may be off; how long it is left alone after it was put right
constexpr double kKeeps = 6; constexpr size_t kLateMost = 80u << 20;      // how long a late recording stays after its last use, and how much of them may lie around unused
}

struct Audio::Impl {
  Mixer mixer;
  ma_device device{}; bool open = false, silent = true, log = false;
  std::deque<Clip> clips;                   // a deque never moves them
  std::map<std::string, Sound, std::less<>> sounds;
  std::map<std::string, std::vector<Part>, std::less<>> cues;
  std::vector<std::thread> loaders; std::atomic<size_t> nextClip{0}; std::atomic<bool> quit{false}; std::atomic<int> broken{0};
  std::thread worker; std::mutex guard; std::condition_variable woken; std::deque<std::function<void()>> jobs;      // for what is only made when it is wanted
  std::unordered_map<uint64_t, std::vector<Held>> held;
  glm::vec2 ear{0}, right{1, 0}; double now = 0, moved = -1; bool shifted = false; uint32_t nextVoice = 1, rng = 2463534242u;

  struct Made : Clip { std::vector<Take> takes; Score score; };      // music that is put together here, see compose(). It has no file
  std::deque<Made> made;
  void mix(Made& m) {
    std::vector<Take> takes = m.takes;
    if (open) for (const Take& t : takes) for (int i = 0; i < 2000 && !quit && !t.clip->ready.load(std::memory_order_acquire); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(2));      // right after the start they are still being read
    std::erase_if(takes, [](const Take& t) { return !t.clip->ready.load(std::memory_order_acquire); });
    m.pcm = mixDown(takes, m.score.seconds, m.score.hall, m.score.tail, m.score.dark, m.score.volume);
    m.channels = 2;
    m.ready.store(true, std::memory_order_release);
  }

  float random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return float(rng >> 8) * (1 / 16777216.f); }

  static void feed(ma_device* d, void* out, const void*, ma_uint32 frames) { static_cast<Impl*>(d->pUserData)->mixer.mix(static_cast<float*>(out), int(frames)); }

  void load() { for (size_t i; !quit && (i = nextClip++) < clips.size();) if (!clips[i].late) load(clips[i]); }
  void load(Clip& c) {
    if (c.path.empty()) return mix(static_cast<Made&>(c));
    std::ifstream in(c.path, std::ios::binary);
    const std::vector<char> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    int channels = 0, rate = 0; short* pcm = nullptr;
    const int n = data.empty() ? -1 : stb_vorbis_decode_memory(reinterpret_cast<const unsigned char*>(data.data()), int(data.size()), &channels, &rate, &pcm);
    if (n > 0 && (channels == 1 || channels == 2) && rate == kSoundRate) {
      c.pcm.assign(pcm, pcm + size_t(n) * size_t(channels));
      c.channels = channels;
      c.ready.store(true, std::memory_order_release);
    } else {
      ++broken;
      note("cannot use the sound " + c.path + (n > 0 ? ": it must be 48000 Hz with one or two channels" : ""));
    }
    std::free(pcm);
  }

  // Work for a thread of its own, one thing after the other. Without a device it is done at once, so that a script always sounds the same.
  void later(std::function<void()> job) {
    if (!open) { job(); return; }
    { const std::lock_guard lock(guard); jobs.push_back(std::move(job)); }
    woken.notify_one();
    if (!worker.joinable()) worker = std::thread([this] { work(); });
  }
  void work() {
    for (std::unique_lock lock(guard);;) {
      woken.wait(lock, [this] { return quit || !jobs.empty(); });
      if (quit) return;
      const std::function<void()> job = std::move(jobs.back());      // what was asked for last is what is wanted now
      jobs.pop_back();
      lock.unlock(), job(), lock.lock();
    }
  }
  bool there(Clip& c) {                      // and if not, it is on its way
    c.wanted = now;
    if (c.late && !c.asked) c.asked = true, later([this, &c] { load(c); });
    return c.ready.load(std::memory_order_acquire);
  }
  template <class F> void eachClip(F&& f) { for (Clip& c : clips) f(c); for (Made& m : made) f(static_cast<Clip&>(m)); }
  size_t late() { size_t sum = 0; eachClip([&](const Clip& c) { if (c.late && c.ready.load(std::memory_order_acquire)) sum += c.pcm.size() * sizeof(int16_t); }); return sum; }
  void tidy() {                              // forgets what nobody plays any more, the longest unused first
    for (size_t all = late(); all > 0;) {
      Clip* oldest = nullptr;
      eachClip([&](Clip& c) { if (c.late && c.wanted < now && c.ready.load(std::memory_order_acquire) && c.users.load(std::memory_order_acquire) == 0 && (!oldest || c.wanted < oldest->wanted)) oldest = &c; });
      if (!oldest || (now - oldest->wanted < kKeeps && all <= kLateMost)) return;
      all -= oldest->pcm.size() * sizeof(int16_t);
      oldest->ready.store(false, std::memory_order_relaxed), oldest->asked = false;
      std::vector<int16_t>().swap(oldest->pcm);
    }
  }

  bool read(const std::string& dir) {
    std::ifstream in(dir + "/sounds.json");
    const Json j = Json::parse(in, nullptr, false, true);
    if (!j.is_object() || !j.contains("sounds") || !j["sounds"].is_object()) { note("no sound: " + dir + "/sounds.json is missing or damaged"); return false; }
    const auto number = [](const Json& o, const char* key, float fallback) { const auto i = o.find(key); return i != o.end() && i->is_number() ? i->get<float>() : fallback; };
    std::map<std::string, Clip*> known;
    for (const auto& [name, o] : j["sounds"].items()) {
      if (!o.is_object()) continue;
      Sound& s = sounds[name];
      s.name = name;
      s.volume = loud(number(o, "volume", 0)); s.vary = number(o, "vary", .03f); s.reach = std::max(.5f, number(o, "reach", 11)); s.gap = number(o, "gap", 0);
      s.voices = std::max(1, int(number(o, "voices", 4)));
      s.loop = o.contains("loop") && o["loop"] == true;
      if (o.contains("bus")) s.bus = o["bus"] == "air" ? Bus::Air : o["bus"] == "menu" ? Bus::Menu : o["bus"] == "music" ? Bus::Music : Bus::World;
      if (o.contains("files") && o["files"].is_array())
        for (const Json& f : o["files"]) {
          if (!f.is_string()) continue;
          const std::string file = f.get<std::string>();
          Clip*& c = known[file];
          if (!c) { c = &clips.emplace_back(); c->path = dir + "/" + file; c->late = o.contains("late") && o["late"] == true; }
          s.clips.push_back(c);
        }
    }
    if (!j.contains("cues") || !j["cues"].is_object()) return true;
    for (const auto& [name, list] : j["cues"].items()) {
      std::vector<Part>& parts = cues[name];
      for (const Json& p : list.is_array() ? list : Json::array({list})) {
        const std::string sound = p.is_string() ? p.get<std::string>() : p.is_object() && p.contains("play") && p["play"].is_string() ? p["play"].get<std::string>() : std::string();
        const auto s = sounds.find(sound);
        if (s == sounds.end()) { note("the sound cue " + name + " asks for \"" + sound + "\", which isn't in sounds.json"); continue; }
        Part part; part.sound = &s->second;
        if (p.is_object()) part.at = number(p, "at", 0), part.of = number(p, "of", 0), part.volume = loud(number(p, "volume", 0)), part.pitch = number(p, "pitch", 1), part.chance = number(p, "chance", 1);
        parts.push_back(part);
      }
    }
    return true;
  }

  const std::vector<Part>* find(std::string_view kind, std::string_view what) const {
    std::string key(kind);
    for (;;) {
      key.resize(kind.size());
      if (!what.empty()) { key += '.'; key += what; }
      if (const auto i = cues.find(key); i != cues.end()) return &i->second;
      if (what.empty()) return nullptr;
      const size_t cut = what.rfind('_');
      what = cut == std::string_view::npos ? std::string_view() : what.substr(0, cut);
    }
  }

  // How loud a sound is in each ear, and how much treble the distance takes.
  void place(Order& o, const Sound& s, const Play& p, float volume) const {
    volume *= s.volume * p.volume;
    if (!p.placed) { o.left = o.right = volume; return; }
    const glm::vec2 d = p.pos - ear;
    const float far = glm::length(d), k = far / s.reach;
    volume /= 1 + k * k;
    const float side = .6f * std::clamp(glm::dot(d, right) / kWide, -1.f, 1.f), angle = (side + 1) * .78539816f;
    o.left = volume * 1.41421356f * std::cos(angle); o.right = volume * 1.41421356f * std::sin(angle);
    o.dull = std::clamp(1.05f - far / 34, .25f, 1.f);
  }

  Clip* pick(Sound& s) {
    const size_t n = s.clips.size();
    if (!n) return nullptr;
    size_t i = std::min(n - 1, size_t(random() * float(n)));
    if (n > 1 && i == s.last) i = (i + 1 + std::min(n - 2, size_t(random() * float(n - 1)))) % n;
    s.last = i;
    return there(*s.clips[i]) ? s.clips[i] : nullptr;
  }

  // Starts music `at` seconds into its loop, or moves it there.
  void begin(Held& h, const Play& p, double at, float fade) {
    Order o;
    place(o, *h.sound, p, h.volume);
    const double length = double(h.clip->frames()) / kSoundRate, from = at + (open ? kAhead : 0);
    o.clip = h.clip; o.loop = true; o.bus = h.sound->bus; o.voice = h.voice = nextVoice++; o.rate = h.pitch; o.fade = fade;
    o.from = int((from - std::floor(from / length) * length) * kSoundRate) % std::max(1, int(h.clip->frames()));
    h.began = now - at;
    mixer.send(o);
  }

  void start(const Part& part, const Play& p) {
    Sound& s = *part.sound;
    const double at = now + std::max(0.f, part.at + part.of * p.seconds);
    if (part.chance < 1 && random() >= part.chance) return;
    if (std::abs(at - s.started) < s.gap) return;
    const Clip* c = pick(s);
    if (!c || !c->frames()) return;
    Order o;
    place(o, s, p, part.volume);
    if (o.left + o.right < .002f) return;
    o.clip = c; o.bus = s.bus; o.owner = p.owner; o.voice = nextVoice++;
    o.rate = std::clamp(part.pitch * p.pitch * (1 + s.vary * (random() * 2 - 1)), .25f, 4.f);
    o.delay = int((at - now) * kSoundRate);
    s.started = at;
    std::erase_if(s.playing, [&](const Sound::Playing& x) { return x.end <= now; });
    if (int(s.playing.size()) >= s.voices) {            // the newest matters most
      Order stop; stop.kind = Order::Stop; stop.voice = s.playing.front().voice; stop.fade = .04f;
      mixer.send(stop);
      s.playing.erase(s.playing.begin());
    }
    s.playing.push_back({o.voice, at + double(c->frames()) / kSoundRate / double(o.rate)});
    mixer.send(o);
  }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() {
  { const std::lock_guard lock(impl_->guard); impl_->quit = true; }
  impl_->woken.notify_all();
  if (impl_->open) ma_device_uninit(&impl_->device);      // the callback has returned for good after this
  for (std::thread& t : impl_->loaders) t.join();
  if (impl_->worker.joinable()) impl_->worker.join();
}

void Audio::init(const std::string& assetDir, bool device, bool log) {
  Impl& a = *impl_;
  a.log = log;
  if (!a.read(assetDir + "/sounds")) return;
  if (device) {
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32; config.playback.channels = 2; config.sampleRate = kSoundRate;
    config.periodSizeInMilliseconds = 10; config.noClip = MA_TRUE;
    config.dataCallback = Impl::feed; config.pUserData = &a;
    if (ma_device_init(nullptr, &config, &a.device) != MA_SUCCESS) { note("no sound: no sound device could be opened"); return; }
    a.open = true;
    if (ma_device_start(&a.device) != MA_SUCCESS) { note("no sound: the sound device could not be started"); return; }
  }
  a.silent = false;
  for (size_t i = 0; i < kLoaders; ++i) a.loaders.emplace_back([&a] { a.load(); });
}
void Audio::finishLoading() { for (std::thread& t : impl_->loaders) t.join(); impl_->loaders.clear(); }

bool Audio::composed(const std::string& name) {
  if (impl_->silent) return true;
  const auto s = impl_->sounds.find("score." + name);
  if (s == impl_->sounds.end()) return false;
  return impl_->there(*s->second.clips.front()), true;
}
void Audio::compose(const std::string& name, const Score& score, float reach) {
  Impl& a = *impl_;
  if (score.seconds <= 0 || composed(name)) return;
  Impl::Made& m = a.made.emplace_back();
  m.late = true, m.score = score;
  for (const Score::Stroke& s : score.strokes) {
    const std::vector<Part>* parts = a.find("band", s.sound);
    if (!parts) continue;
    for (const Part& part : *parts) {
      if (part.sound->clips.empty()) continue;
      const float volume = s.volume * part.sound->volume * part.volume, side = std::clamp(s.pan, 0.f, 1.f) * 1.5707963f;
      m.takes.push_back({part.sound->clips.front(), part.sound->loop, s.at, s.length, double(s.pitch * part.pitch), volume * 1.4142f * std::cos(side), volume * 1.4142f * std::sin(side), s.attack, s.release});
    }
  }
  Sound& sound = a.sounds["score." + name];
  sound.name = "score." + name, sound.clips = {&m}, sound.reach = reach, sound.loop = true;
  a.cues["score." + name] = {Part{&sound}};
  a.there(m);
}

bool Audio::has(std::string_view kind, std::string_view what) const { return impl_->find(kind, what) != nullptr; }
bool Audio::cue(std::string_view kind, std::string_view what, const Play& p) {
  if (impl_->silent) return false;
  const std::vector<Part>* parts = impl_->find(kind, what);
  if (impl_->log) std::printf("%.2f sound %.*s.%.*s%s\n", impl_->now, int(kind.size()), kind.data(), int(what.size()), what.data(), parts ? "" : " (none)");
  if (parts) for (const Part& part : *parts) impl_->start(part, p);
  return parts != nullptr;
}
void Audio::hold(uint64_t key, std::string_view kind, std::string_view what, const Play& p) {
  Impl& a = *impl_;
  if (a.silent) return;
  std::vector<Held>& layers = a.held[key];
  if (layers.empty()) {
    const std::vector<Part>* parts = a.find(kind, what);
    if (!parts) { a.held.erase(key); return; }
    for (const Part& part : *parts) {
      Clip* c = a.pick(*part.sound);
      if (!c) continue;                                   // still being read; the next frame tries again
      Order o;
      a.place(o, *part.sound, p, part.volume);
      o.clip = c; o.loop = true; o.bus = part.sound->bus; o.voice = a.nextVoice++; o.rate = part.pitch * p.pitch; o.fade = .15f;
      a.mixer.send(o);
      layers.push_back({o.voice, part.sound, part.volume, true, c});
    }
    if (layers.empty()) a.held.erase(key);
    return;
  }
  for (Held& h : layers) {
    Order o;
    o.kind = Order::Aim; o.voice = h.voice; h.wanted = true;
    a.place(o, *h.sound, p, h.volume);
    a.mixer.send(o);
  }
}
void Audio::follow(uint64_t key, std::string_view kind, std::string_view what, const Play& p, double at) {
  Impl& a = *impl_;
  if (a.silent) return;
  std::vector<Held>& layers = a.held[key];
  if (layers.empty()) {
    if (const std::vector<Part>* parts = a.find(kind, what)) for (const Part& part : *parts) {
      Clip* c = a.pick(*part.sound);
      if (!c || !c->frames()) continue;
      Held h{0, part.sound, part.volume, true, c, 0, part.pitch};
      a.begin(h, p, at, .03f);
      layers.push_back(h);
    }
    if (layers.empty()) a.held.erase(key);
    return;
  }
  for (Held& h : layers) {
    h.wanted = true;
    const double length = double(h.clip->frames()) / kSoundRate, off = std::remainder(a.now - at - h.began, length);
    if (std::abs(off) > kApart && a.now - a.moved > kPatience) {
      Order o; o.kind = Order::Stop; o.voice = h.voice; o.fade = .05f;
      a.mixer.send(o);
      a.begin(h, p, at, .05f);
      a.shifted = true;
    } else {
      Order o; o.kind = Order::Aim; o.voice = h.voice;
      a.place(o, *h.sound, p, h.volume);
      a.mixer.send(o);
    }
  }
}
void Audio::hush(int owner, float fade) { Order o; o.kind = Order::StopOwner; o.owner = owner; o.fade = fade; if (!impl_->silent) impl_->mixer.send(o); }
void Audio::ear(glm::vec2 pos, glm::vec2 right) { impl_->ear = pos, impl_->right = right; }
void Audio::update(float dt) {
  Impl& a = *impl_;
  if (std::exchange(a.shifted, false)) a.moved = a.now;      // all music moves in the same frame
  a.now += double(dt);
  for (auto i = a.held.begin(); i != a.held.end();) {
    bool wanted = false;
    for (Held& h : i->second) {
      wanted |= h.wanted;
      if (h.wanted) h.clip->wanted = a.now;
      if (!h.wanted) { Order o; o.kind = Order::Stop; o.voice = h.voice; o.fade = .25f; a.mixer.send(o); }
      h.wanted = false;
    }
    i = wanted ? std::next(i) : a.held.erase(i);
  }
  a.tidy();
}
void Audio::volume(float v) { Order o; o.kind = Order::Volume; o.left = std::clamp(v, 0.f, 1.f); if (!impl_->silent) impl_->mixer.send(o); }
void Audio::levels(float world, float air, float menu, float music) {
  Order o;
  o.kind = Order::Levels, o.left = std::clamp(world, 0.f, 1.f), o.right = std::clamp(air, 0.f, 1.f), o.dull = std::clamp(menu, 0.f, 1.f), o.rate = std::clamp(music, 0.f, 1.f);
  if (!impl_->silent) impl_->mixer.send(o);
}
void Audio::pause(bool fight, bool music) { Order o; o.kind = Order::Pause; o.loop = fight, o.music = music; if (!impl_->silent) impl_->mixer.send(o); }
void Audio::deafen(float seconds) { Order o; o.kind = Order::Deafen; o.fade = seconds; if (!impl_->silent) impl_->mixer.send(o); }
void Audio::render(float* stereo, int frames) { if (!impl_->open) impl_->mixer.mix(stereo, frames); }
bool Audio::ready(std::string_view kind, std::string_view what) {
  const std::vector<Part>* parts = impl_->silent ? nullptr : impl_->find(kind, what);
  bool all = parts != nullptr;
  if (parts) for (const Part& p : *parts) for (Clip* c : p.sound->clips) all &= impl_->there(*c);
  return all;
}
size_t Audio::late() const { return impl_->late(); }
int Audio::broken() const { return impl_->broken.load(); }
float Audio::squeezed() const { return impl_->mixer.squeezed(); }
int Audio::playing() const { return impl_->mixer.playing(); }
void Audio::reset() {
  Impl& a = *impl_;
  for (int owner = -1; owner < 16; ++owner) hush(owner, .15f);
  for (auto& [name, s] : a.sounds) { s.playing.clear(); s.started = -100; }
}
}
