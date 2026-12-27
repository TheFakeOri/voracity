#include "files.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <sstream>
#include <unordered_set>
namespace fs = std::filesystem;
namespace vor::launch {
namespace {
class Sha1 {
public:
  void add(const void* data, size_t n) {
    const auto* p = static_cast<const uint8_t*>(data);
    total_ += n;
    while (n) {
      const size_t part = std::min(n, block_.size() - used_);
      std::memcpy(block_.data() + used_, p, part);
      used_ += part; p += part; n -= part;
      if (used_ == block_.size()) { turn(); used_ = 0; }
    }
  }
  std::string hex() {
    const uint64_t bits = total_ * 8;
    const uint8_t one = 0x80, zero = 0;
    add(&one, 1);
    while (used_ != 56) add(&zero, 1);
    uint8_t length[8];
    for (int i = 0; i < 8; ++i) length[i] = uint8_t(bits >> (56 - 8 * i));
    add(length, 8);
    std::string out;
    for (const uint32_t word : h_) for (int shift = 28; shift >= 0; shift -= 4) out += "0123456789abcdef"[word >> shift & 15];
    return out;
  }
private:
  static uint32_t roll(uint32_t v, int n) { return v << n | v >> (32 - n); }
  void turn() {
    uint32_t w[80];
    for (int i = 0; i < 16; ++i) w[i] = uint32_t(block_[i * 4]) << 24 | uint32_t(block_[i * 4 + 1]) << 16 | uint32_t(block_[i * 4 + 2]) << 8 | block_[i * 4 + 3];
    for (int i = 16; i < 80; ++i) w[i] = roll(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4];
    for (int i = 0; i < 80; ++i) {
      const uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
      const uint32_t k = i < 20 ? 0x5a827999u : i < 40 ? 0x6ed9eba1u : i < 60 ? 0x8f1bbcdcu : 0xca62c1d6u;
      const uint32_t t = roll(a, 5) + f + e + k + w[i];
      e = d; d = c; c = roll(b, 30); b = a; a = t;
    }
    h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e;
  }
  std::array<uint32_t, 5> h_{0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u};
  std::array<uint8_t, 64> block_{};
  size_t used_ = 0;
  uint64_t total_ = 0;
};
// A path from the list may only lead to places inside the game's folder.
bool safe(const std::string& path) {
  if (path.empty() || path.front() == '/' || path.find_first_of("\\:") != std::string::npos) return false;
  std::istringstream parts(path);
  for (std::string part; std::getline(parts, part, '/');) if (part.empty() || part == "." || part == "..") return false;
  return true;
}
fs::path receipt(const fs::path& root) { return root / "installed.txt"; }
bool hasSize(const fs::path& file, uint64_t size) {
  std::error_code ec;
  const auto n = fs::file_size(file, ec);
  return !ec && n == size;
}
}

fs::path place(const fs::path& root, const std::string& path) { return root / fs::path(std::u8string(path.begin(), path.end())); }

bool readList(const fs::path& file, List& out, std::string& error) {
  std::ifstream in(file, std::ios::binary);
  if (!in) { error = "The list of files is missing."; return false; }
  out = {};
  std::string line, word;
  bool good = std::getline(in, line) && std::istringstream(line) >> word >> out.source && word == "source";
  while (good && std::getline(in, line)) {
    std::istringstream parts(line);
    File f;
    good = parts >> f.sha >> f.size && parts.get() == ' ' && std::getline(parts, f.path) && f.sha.size() == 40 && safe(f.path);
    out.files.push_back(std::move(f));
  }
  if (!good || out.files.empty()) { error = "The list of files is damaged."; return false; }
  return true;
}

std::string shaOf(const fs::path& file) {
  std::error_code ec;
  const auto size = fs::file_size(file, ec);
  std::ifstream in(file, std::ios::binary);
  if (ec || !in) return {};
  Sha1 sha;
  const std::string head = "blob " + std::to_string(size);
  sha.add(head.c_str(), head.size() + 1);
  std::vector<char> part(1 << 18);
  while (in.read(part.data(), std::streamsize(part.size())), in.gcount() > 0) sha.add(part.data(), size_t(in.gcount()));
  return in.bad() ? std::string() : sha.hex();
}

bool complete(const fs::path& root, const List& list) {
  List had;
  std::string error;
  if (!readList(receipt(root), had, error) || had.files.size() != list.files.size()) return false;
  for (size_t i = 0; i < list.files.size(); ++i) {
    const File &a = had.files[i], &b = list.files[i];
    if (a.sha != b.sha || a.path != b.path || !hasSize(place(root, b.path), b.size)) return false;
  }
  return true;
}
void setComplete(const fs::path& root, const List& list) {
  std::ofstream out(receipt(root), std::ios::binary);
  out << "source " << list.source << '\n';
  for (const File& f : list.files) out << f.sha << ' ' << f.size << ' ' << f.path << '\n';
}
void removeDropped(const fs::path& root, const List& list) {
  List had;
  std::string error;
  if (!readList(receipt(root), had, error)) return;
  std::unordered_set<std::string> wanted;
  for (const File& f : list.files) wanted.insert(f.path);
  std::error_code ec;
  for (const File& f : had.files) if (!wanted.count(f.path)) fs::remove(place(root, f.path), ec);
}

std::vector<fs::path> olderCopies(const fs::path& root) {
  std::vector<fs::path> found;
  std::error_code ec;
  const auto look = [&](const fs::path& folder) {
    if (fs::is_directory(folder / "assets" / "characters", ec) && !fs::equivalent(folder, root, ec)) found.push_back(folder);
  };
  // `root` is <somewhere>/<name of the zip>/Voracity/game, so an older copy is one to three folders up and down again.
  fs::path up = root.parent_path();
  for (int i = 0; i < 3 && up.has_relative_path(); ++i, up = up.parent_path()) {
    look(up);
    for (fs::directory_iterator it(up, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
      std::error_code no;
      if (!it->is_directory(no)) continue;
      for (const char* below : {"", "voracity", "game", "voracity/game"}) look(*below ? it->path() / below : it->path());
    }
  }
  std::sort(found.begin(), found.end());
  found.erase(std::unique(found.begin(), found.end()), found.end());
  return found;
}

std::vector<size_t> missing(const fs::path& root, const List& list, const std::vector<fs::path>& older, const std::function<void(size_t)>& step) {
  std::vector<size_t> need;
  for (size_t i = 0; i < list.files.size(); ++i) {
    step(i);
    const File& f = list.files[i];
    const fs::path here = place(root, f.path);
    if (hasSize(here, f.size) && shaOf(here) == f.sha) continue;
    bool copied = false;
    for (const fs::path& from : older) {
      const fs::path there = place(from, f.path);
      if (!hasSize(there, f.size) || shaOf(there) != f.sha) continue;
      std::error_code ec;
      fs::create_directories(here.parent_path(), ec);
      if (fs::copy_file(there, here, fs::copy_options::overwrite_existing, ec) && !ec) { copied = true; break; }
    }
    if (!copied) need.push_back(i);
  }
  std::stable_sort(need.begin(), need.end(), [&](size_t a, size_t b) { return list.files[a].size > list.files[b].size; });
  return need;
}
}
