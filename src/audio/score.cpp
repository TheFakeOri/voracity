#include "score.h"
#include <algorithm>
#include <array>
#include <cmath>
#include "mixer.h"
namespace vor {
namespace {
constexpr size_t kLines = 8;
constexpr std::array<size_t, kLines> kDelays = {1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797};      // frames, without a common divisor

void lay(const Take& t, std::vector<float>& tape) {
  const size_t whole = tape.size() / 2, count = t.clip->frames();
  if (!whole || count < 2 || t.rate <= 0) return;
  const int ch = t.clip->channels;
  const int16_t* pcm = t.clip->pcm.data();
  const double seconds = t.length > 0 ? t.length + double(t.release) : double(count) / kSoundRate / t.rate;
  const size_t frames = t.loop ? size_t(seconds * kSoundRate) : std::min(size_t(seconds * kSoundRate), size_t(double(count - 1) / t.rate));
  const double hold = t.length > 0 ? t.length * kSoundRate : double(frames);
  const float in = 1 / std::max(1.f, t.attack * kSoundRate), out = 1 / std::max(1.f, t.release * kSoundRate);
  size_t to = size_t(std::llround(t.at * kSoundRate)) % whole;
  double at = 0;
  for (size_t i = 0; i < frames; ++i) {
    size_t k = size_t(at), next = k + 1;
    const float part = float(at - double(k));
    if (next >= count) next = t.loop ? 0 : k;
    const auto read = [&](int c) { return (float(pcm[k * size_t(ch) + size_t(c)]) * (1 - part) + float(pcm[next * size_t(ch) + size_t(c)]) * part) * (1 / 32768.f); };
    const float l = read(0), r = ch > 1 ? read(1) : l;
    float env = std::min(1.f, float(i) * in);
    if (double(i) > hold) { const float k2 = std::max(0.f, 1 - float(double(i) - hold) * out); env *= k2 * k2; }
    tape[to * 2] += l * env * t.left, tape[to * 2 + 1] += r * env * t.right;
    if (++to == whole) to = 0;
    at += t.rate;
    if (at >= double(count)) at -= double(count);
  }
}
}

std::vector<int16_t> mixDown(const std::vector<Take>& takes, double seconds, float hall, float tail, float dark, float volume) {
  const size_t whole = size_t(std::llround(seconds * kSoundRate));
  std::vector<float> tape(whole * 2, 0.f);
  for (const Take& t : takes) if (t.clip) lay(t, tape);
  // The echo of a hall: eight lines that feed each other. It goes round twice, so that the end of the loop still rings at its beginning.
  std::vector<int16_t> out(whole * 2);
  std::array<std::vector<float>, kLines> line;
  std::array<size_t, kLines> spot{};
  std::array<float, kLines> gain{}, soft{};
  for (size_t i = 0; i < kLines; ++i) line[i].assign(kDelays[i], 0.f), gain[i] = std::pow(10.f, -3 * float(kDelays[i]) / kSoundRate / std::max(.2f, tail));
  const float open = 1 - .85f * dark;
  const size_t early = std::min(whole, size_t(double(tail) * kSoundRate));
  const auto pass = [&](size_t from, bool heard) {
    for (size_t n = from; n < whole; ++n) {
      const float l = tape[n * 2], r = tape[n * 2 + 1];
      float all = 0;
      std::array<float, kLines> now;
      for (size_t i = 0; i < kLines; ++i) {
        const float x = line[i][spot[i]];
        soft[i] += open * (x - soft[i]);
        now[i] = soft[i] * gain[i], all += now[i];
      }
      all *= 2.f / float(kLines);
      float wl = 0, wr = 0;
      for (size_t i = 0; i < kLines; ++i) {
        line[i][spot[i]] = now[i] - all + (i % 2 ? r : l);
        if (++spot[i] == kDelays[i]) spot[i] = 0;
        (i % 2 ? wr : wl) += i % 4 < 2 ? now[i] : -now[i];
      }
      if (!heard) continue;
      out[n * 2] = int16_t(std::lround(std::tanh((l + wl * hall) * volume) * 32000)), out[n * 2 + 1] = int16_t(std::lround(std::tanh((r + wr * hall) * volume) * 32000));
    }
  };
  if (hall > 0) pass(whole - early, false);
  pass(0, true);
  return out;
}
}
