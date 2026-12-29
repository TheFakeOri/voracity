#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>
namespace vor {
constexpr int kSoundRate = 48000;
struct Clip { std::string path; std::vector<int16_t> pcm; int channels = 1; std::atomic<bool> ready{false};   // pcm is fixed once ready is set
  // A late clip is only in memory while somebody wants it. users: voices that have it, also those still on their way through the ring; pcm may only go when there are none.
  bool late = false, asked = false; double wanted = 0; mutable std::atomic<int> users{0};
  size_t frames() const { return pcm.size() / size_t(channels); } };
enum class Bus : uint8_t { World, Air, Menu, Music };   // World and Music can be stopped, each on its own; Air is the ambience; Menu always plays
struct Order {                                           // from the game thread to the mixer
  enum Kind : uint8_t { Start, Aim, Stop, StopOwner, Volume, Levels, Pause, Deafen } kind = Start;
  Bus bus = Bus::World; bool loop = false, music = false;       // Pause: loop stops the fight, music the music
  uint32_t voice = 0; int owner = -1; const Clip* clip = nullptr;
  float left = 1, right = 1, dull = 1;                   // dull: 1 = untouched, towards 0 = more treble is lost
  float rate = 1, fade = 0; int delay = 0, from = 0;     // fade: seconds; delay: frames until it starts; from: the frame of the clip it starts at
};
// Mixes on the audio thread. Never locks and never allocates there: orders come through a ring that one thread writes and one reads.
class Mixer {
public:
  Mixer();
  bool send(const Order&);                               // game thread; false when the ring is full
  void mix(float* stereo, int frames);                   // audio thread, or the game thread when there is no device
  int playing() const { return playing_.load(std::memory_order_relaxed); }
  float squeezed() const { return squeezed_.load(std::memory_order_relaxed); }   // lowest gain the limiter has used so far
private:
  struct Voice { uint32_t id = 0; const Clip* clip = nullptr; double at = 0, rate = 1; float l = 0, r = 0, toL = 0, toR = 0, dull = 1, lowL = 0, lowR = 0;
    float fade = 1, fadeBy = 0; int delay = 0, owner = -1; Bus bus = Bus::World; bool loop = false; };
  static void drop(Voice& v) { v.clip->users.fetch_sub(1, std::memory_order_release); v.clip = nullptr; }
  void obey(const Order&);
  void add(Voice&, float* out, int frames);
  void finish(float* out, int frames);
  static constexpr size_t kRing = 1024, kVoices = 96;
  static constexpr int kChunk = 256, kAhead = 192;       // the limiter looks 4 ms ahead
  std::array<Order, kRing> ring_; std::atomic<size_t> head_{0}, tail_{0};
  std::array<Voice, kVoices> voices_;
  static constexpr int kBuses = 4;
  std::array<float, kBuses> level_{1, 1, 1, 1}, levelNow_{1, 1, 1, 1};      // of each bus
  float volume_ = 1, volumeNow_ = 1; std::array<float, kBuses> gate_{1, 1, 1, 1}; std::array<bool, kBuses> shut_{};      // gate_: 0 while a bus is stopped
  float deaf_ = 0, deafNow_ = 0, deafL_ = 0, deafR_ = 0;
  std::array<float, kAhead * 2> late_{}; std::array<float, kAhead> need_{}, held_{}; int spot_ = 0; float env_ = 1; double sum_ = kAhead;
  std::atomic<int> playing_{0}; std::atomic<float> squeezed_{1};
};
}
