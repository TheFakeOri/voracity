#include "mixer.h"
#include <algorithm>
#include <cmath>
namespace vor {
namespace {
constexpr float kCeiling = .89f;                         // -1 dB: leaves room for what a sound card's own filter adds
const float kGlide = 1 - std::exp(-1.f / (.012f * kSoundRate));      // gains move within about 12 ms, so nothing clicks
}
Mixer::Mixer() { need_.fill(1); held_.fill(1); }

bool Mixer::send(const Order& o) {
  const size_t head = head_.load(std::memory_order_relaxed), next = (head + 1) % kRing;
  if (next == tail_.load(std::memory_order_acquire)) return false;
  if (o.kind == Order::Start) o.clip->users.fetch_add(1, std::memory_order_relaxed);
  ring_[head] = o;
  head_.store(next, std::memory_order_release);
  return true;
}

void Mixer::obey(const Order& o) {
  switch (o.kind) {
    case Order::Start: {
      Voice* v = nullptr;
      for (Voice& x : voices_) if (!x.clip) { v = &x; break; }
      if (!v) {                                          // full: the quietest one makes room, but never a loop
        for (Voice& x : voices_) if (!x.loop && (!v || x.toL + x.toR < v->toL + v->toR)) v = &x;
        if (!v || v->toL + v->toR > o.left + o.right) { o.clip->users.fetch_sub(1, std::memory_order_release); return; }
        drop(*v);
      }
      *v = {};
      v->id = o.voice; v->clip = o.clip; v->rate = o.rate; v->at = o.from; v->toL = v->l = o.left; v->toR = v->r = o.right; v->dull = o.dull;
      v->delay = o.delay; v->owner = o.owner; v->bus = o.bus; v->loop = o.loop;
      if (o.fade > 0) { v->fade = 0; v->fadeBy = 1 / (o.fade * kSoundRate); }
      break;
    }
    case Order::Aim: for (Voice& v : voices_) if (v.clip && v.id == o.voice) { v.toL = o.left; v.toR = o.right; v.dull = o.dull; } break;
    case Order::Stop: case Order::StopOwner:
      for (Voice& v : voices_) {
        if (!v.clip || (o.kind == Order::Stop ? v.id != o.voice : v.owner != o.owner || v.loop || v.bus != Bus::World)) continue;
        if (v.delay > 0) drop(v);               // not heard yet
        else v.fadeBy = -1 / (std::max(.005f, o.fade) * kSoundRate);
      }
      break;
    case Order::Volume: volume_ = o.left; break;
    case Order::Levels: level_ = {o.left, o.right, o.dull, o.rate}; break;       // in the order of Bus
    case Order::Pause: shut_[size_t(Bus::World)] = o.loop, shut_[size_t(Bus::Music)] = o.music; break;
    case Order::Deafen: deaf_ = std::max(deaf_, o.fade); break;
  }
}

void Mixer::add(Voice& v, float* out, int frames) {
  int first = 0;
  if (v.delay > 0) {
    first = std::min(v.delay, frames);
    v.delay -= first;
    if (first == frames) return;
  }
  const Clip& c = *v.clip;
  const int64_t count = int64_t(c.frames());
  const int16_t* pcm = c.pcm.data();
  const int ch = c.channels;
  auto sample = [&](int64_t i, int channel) {
    if (v.loop) { i %= count; if (i < 0) i += count; }
    else if (i < 0 || i >= count) return 0.f;
    return float(pcm[i * ch + channel]) * (1 / 32768.f);
  };
  const bool straight = v.rate == 1.0 && v.at == std::floor(v.at);
  auto read = [&](int channel) {
    const int64_t i = int64_t(std::floor(v.at));
    if (straight) return sample(i, channel);
    const float t = float(v.at - double(i)), a = sample(i - 1, channel), b = sample(i, channel), d = sample(i + 1, channel), e = sample(i + 2, channel);
    return b + .5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));      // Catmull-Rom
  };
  for (int n = first; n < frames; ++n) {
    if (v.at >= double(count)) {
      if (!v.loop) { drop(v); return; }
      v.at -= double(count);
    }
    float l = read(0), r = ch > 1 ? read(1) : l;
    v.lowL += v.dull * (l - v.lowL); v.lowR += v.dull * (r - v.lowR);
    v.l += (v.toL - v.l) * kGlide; v.r += (v.toR - v.r) * kGlide;
    if (v.fadeBy != 0) {
      v.fade += v.fadeBy;
      if (v.fade <= 0) { drop(v); return; }
      if (v.fade >= 1) { v.fade = 1; v.fadeBy = 0; }
    }
    out[n * 2] += v.lowL * v.l * v.fade; out[n * 2 + 1] += v.lowR * v.r * v.fade;
    v.at += v.rate;
  }
}

// Volume, ringing ears, and a limiter that turns loud moments down before they arrive instead of cutting them off.
void Mixer::finish(float* out, int frames) {
  for (int n = 0; n < frames; ++n) {
    volumeNow_ += (volume_ - volumeNow_) * kGlide;
    deaf_ = std::max(0.f, deaf_ - 1.f / kSoundRate);
    deafNow_ += ((deaf_ > 0 ? std::min(1.f, deaf_ / .8f) : 0.f) - deafNow_) * kGlide;
    float l = out[n * 2] * volumeNow_, r = out[n * 2 + 1] * volumeNow_;
    const float open = 1 - .97f * deafNow_, down = 1 - .45f * deafNow_;
    deafL_ += open * (l - deafL_); deafR_ += open * (r - deafR_);
    l = deafL_ * down; r = deafR_ * down;

    const float peak = std::max(std::abs(l), std::abs(r));
    const int last = spot_;
    const float outL = late_[size_t(last) * 2], outR = late_[size_t(last) * 2 + 1];
    late_[size_t(last) * 2] = l; late_[size_t(last) * 2 + 1] = r;
    need_[size_t(last)] = peak > kCeiling ? kCeiling / peak : 1.f;
    float least = 1;
    if (env_ < 1 || peak > kCeiling || sum_ < kAhead - 1e-3) for (float x : need_) least = std::min(least, x);
    env_ = least < env_ ? least : env_ + (least - env_) * (1.f / (.09f * kSoundRate));
    if (env_ > .9999f && least >= 1) env_ = 1;
    const float gain = std::min(1.f, float(sum_ / kAhead));      // the average of what was needed since this sample came in
    sum_ += double(env_) - double(held_[size_t(last)]);
    held_[size_t(last)] = env_;
    spot_ = (last + 1) % kAhead;
    if (gain < squeezed_.load(std::memory_order_relaxed)) squeezed_.store(gain, std::memory_order_relaxed);
    out[n * 2] = outL * gain; out[n * 2 + 1] = outR * gain;
  }
}

void Mixer::mix(float* out, int frames) {
  for (size_t tail = tail_.load(std::memory_order_relaxed); tail != head_.load(std::memory_order_acquire); tail_.store(tail, std::memory_order_release)) {
    obey(ring_[tail]);
    tail = (tail + 1) % kRing;
  }
  std::fill(out, out + frames * 2, 0.f);
  float part[kBuses][kChunk * 2];
  for (int done = 0; done < frames; done += kChunk) {
    const int n = std::min(kChunk, frames - done);
    for (auto& bus : part) std::fill(bus, bus + n * 2, 0.f);
    for (Voice& v : voices_) {
      if (!v.clip) continue;
      if (!shut_[size_t(v.bus)] || gate_[size_t(v.bus)] > 0) add(v, part[size_t(v.bus)], n);
    }
    for (int i = 0; i < n; ++i) {
      for (int b = 0; b < kBuses; ++b) {
        levelNow_[size_t(b)] += (level_[size_t(b)] - levelNow_[size_t(b)]) * kGlide;
        gate_[size_t(b)] = std::clamp(gate_[size_t(b)] + (shut_[size_t(b)] ? -1.f : 1.f) / (.05f * kSoundRate), 0.f, 1.f);
        const float gain = levelNow_[size_t(b)] * gate_[size_t(b)];
        out[(done + i) * 2] += part[b][i * 2] * gain; out[(done + i) * 2 + 1] += part[b][i * 2 + 1] * gain;
      }
    }
    finish(out + done * 2, n);
  }
  int alive = 0;
  for (const Voice& v : voices_) alive += v.clip != nullptr;
  playing_.store(alive, std::memory_order_relaxed);
}
}
