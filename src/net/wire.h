#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
// Little-endian bytes of the messages between players.
namespace vor::net {
using Bytes = std::vector<uint8_t>;
class Writer {
public:
  Writer& u8(uint8_t v) { out.push_back(v); return *this; }
  Writer& u16(uint16_t v) { return u8(uint8_t(v)).u8(uint8_t(v >> 8)); }
  Writer& u32(uint32_t v) { return u16(uint16_t(v)).u16(uint16_t(v >> 16)); }
  Writer& text(const std::string& s) { const size_t n = s.size() < 255 ? s.size() : 255; u8(uint8_t(n)); return raw(s.data(), n); }
  Writer& raw(const void* p, size_t n) { const auto* b = static_cast<const uint8_t*>(p); out.insert(out.end(), b, b + n); return *this; }
  Bytes out;
};
// Reading past the end gives zeros and turns ok() false, so a message is read in one go and checked once.
class Reader {
public:
  Reader(const uint8_t* data, size_t size) : p_(data), left_(size) {}
  explicit Reader(const Bytes& b) : Reader(b.data(), b.size()) {}
  uint8_t u8() { if (!left_) { ok_ = false; return 0; } --left_; return *p_++; }
  uint16_t u16() { const uint16_t lo = u8(); return uint16_t(lo | u8() << 8); }
  uint32_t u32() { const uint32_t lo = u16(); return lo | uint32_t(u16()) << 16; }
  std::string text() { const size_t n = u8(); std::string s(reinterpret_cast<const char*>(p_), n <= left_ ? n : 0); skip(n); return s; }
  Bytes raw(size_t n) { Bytes b(p_, p_ + (n <= left_ ? n : 0)); skip(n); return b; }
  size_t left() const { return left_; }
  bool ok() const { return ok_; }
  bool done() const { return ok_ && left_ == 0; }
private:
  void skip(size_t n) { if (n > left_) ok_ = false, n = left_; p_ += n; left_ -= n; }
  const uint8_t* p_;
  size_t left_;
  bool ok_ = true;
};
}
