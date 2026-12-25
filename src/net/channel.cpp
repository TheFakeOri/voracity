#include "channel.h"
#include <algorithm>
#include <random>
namespace vor::net {
namespace {
constexpr uint32_t kMagic = 0x31524f56;           // "VOR1"
constexpr size_t kHead = 23, kPiece = 1000, kInFlight = 64;
constexpr uint32_t kFarAhead = 256;               // pieces this far ahead of what is expected can't be honest
constexpr uint16_t kUnknown = 0xffff;
constexpr double kResend = .06, kKeepAlive = .2;
enum Kind : uint8_t { Quick, Part, Last };
uint32_t clock(double now) { return uint32_t(uint64_t(now * 1000) & 0xffffffffu); }
}

Channel::Channel() : tag_(std::random_device{}() | 1) {}
void Channel::reliable(const Bytes& m) {
  for (size_t at = 0;;) {
    const size_t n = std::min(kPiece, m.size() - at);
    Piece p{nextId_++, Bytes(m.begin() + std::ptrdiff_t(at), m.begin() + std::ptrdiff_t(at + n)), at + n >= m.size()};
    waiting_.push_back(std::move(p));
    at += n;
    if (at >= m.size()) return;
  }
}
void Channel::quick(const Bytes& m) { if (m.size() <= kQuick) quick_.push_back(m); }

// Datagram: magic, the sender's tag, its clock, the latest clock it saw from us and how long ago, the first piece it still misses, how many entries; then for each its kind, the id of a piece, length and bytes.
bool Channel::receive(const uint8_t* data, size_t size, double now) {
  Reader r(data, size);
  if (r.u32() != kMagic) return false;
  const uint32_t tag = r.u32(), stamp = r.u32(), echo = r.u32();
  const uint16_t held = r.u16();
  const uint32_t has = r.u32();
  const int entries = r.u8();
  if (!r.ok() || !tag || (theirs_ && tag != theirs_) || has > nextId_) return false;
  theirs_ = tag;
  if (heard_ < 0 || int32_t(stamp - stamp_) >= 0) stamp_ = stamp;
  if (held != kUnknown) {
    const float took = float(std::clamp(int32_t(clock(now) - echo) - int32_t(held), 0, 3000)) / 1000;
    roundTrip_ += (took - roundTrip_) * (measured_ ? .08f : 1.f);
    measured_ = true;
  }
  while (!waiting_.empty() && waiting_.front().id < has) waiting_.pop_front();
  for (int i = 0; i < entries; ++i) {
    const uint8_t kind = r.u8();
    const uint32_t id = kind == Quick ? 0 : r.u32();
    Bytes body = r.raw(r.u16());
    if (!r.ok() || kind > Last) return false;
    if (kind == Quick) { ready_.push_back(std::move(body)); continue; }
    owesAnswer_ = true;
    if (id >= expected_ && id - expected_ < kFarAhead) early_[id] = {std::move(body), kind == Last};
  }
  for (auto it = early_.find(expected_); it != early_.end(); it = early_.find(expected_)) {
    partial_.insert(partial_.end(), it->second.first.begin(), it->second.first.end());
    if (partial_.size() > kLongest) return false;
    if (it->second.second) { ready_.push_back(std::move(partial_)); partial_.clear(); }
    early_.erase(it);
    ++expected_;
  }
  heard_ = now;
  return true;
}
bool Channel::next(Bytes& m) {
  if (ready_.empty()) return false;
  m = std::move(ready_.front());
  ready_.pop_front();
  return true;
}
void Channel::flush(double now, std::vector<Bytes>& datagrams) {
  Writer w;
  int entries = 0;
  const uint16_t held = heard_ < 0 ? kUnknown : uint16_t(std::clamp((now - heard_) * 1000, 0., 5000.));
  const auto open = [&] { w.out.clear(); w.u32(kMagic).u32(tag_).u32(clock(now)).u32(stamp_).u16(held).u32(expected_).u8(0); entries = 0; };
  const auto close = [&] { w.out[kHead - 1] = uint8_t(entries); datagrams.push_back(w.out); sent_ = now; owesAnswer_ = false; };
  const auto add = [&](uint8_t kind, uint32_t id, const Bytes& body) {
    if (w.out.size() + body.size() + 7 > kDatagram || entries == 255) close(), open();
    w.u8(kind);
    if (kind != Quick) w.u32(id);
    w.u16(uint16_t(body.size())).raw(body.data(), body.size());
    ++entries;
  };
  open();
  const double again = std::max(kResend, 1.5 * double(roundTrip_));
  for (size_t i = 0; i < std::min(waiting_.size(), kInFlight); ++i) {
    Piece& p = waiting_[i];
    if (p.sent >= 0 && now - p.sent < again) continue;
    add(p.last ? Last : Part, p.id, p.data);
    p.sent = now;
  }
  for (const Bytes& m : quick_) add(Quick, 0, m);
  quick_.clear();
  if (entries || owesAnswer_ || sent_ < 0 || now - sent_ >= kKeepAlive) close();
}
}
