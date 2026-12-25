#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include "audio/audio.h"
#include "sim/sim.h"
namespace vor {
// Collects the sound of a script, one simulation step at a time, for a .wav file.
class SoundFile {
public:
  void add(Audio& audio) {
    constexpr int kFrames = int(48000 * World::kStep + .5f);
    float mix[kFrames * 2];
    audio.render(mix, kFrames);
    for (float x : mix) pcm_.push_back(int16_t(x * 32767.f + (x < 0 ? -.5f : .5f)));
  }
  bool save(const std::string& path) const {
    std::ofstream out(path, std::ios::binary);
    auto number = [&](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out.put(char(v >> (8 * i))); };
    const uint32_t size = uint32_t(pcm_.size() * 2);
    out << "RIFF"; number(size + 36, 4); out << "WAVEfmt "; number(16, 4); number(1, 2); number(2, 2); number(48000, 4); number(48000 * 4, 4); number(4, 2); number(16, 2);
    out << "data"; number(size, 4);
    for (int16_t x : pcm_) number(uint16_t(x), 2);
    return bool(out);
  }
private:
  std::vector<int16_t> pcm_;
};
}
