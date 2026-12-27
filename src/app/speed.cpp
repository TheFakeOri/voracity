#include "speed.h"
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <thread>
namespace vor {
namespace {
constexpr size_t kKept = 240;
float mean(const std::vector<float>& v) { return v.empty() ? 0 : std::accumulate(v.begin(), v.end(), 0.f) / float(v.size()); }
// The frame that only one in a hundred is slower than: what stutter feels like.
float slowest(std::vector<float> v) {
  if (v.empty()) return 0;
  const auto at = v.begin() + std::ptrdiff_t(v.size() - 1 - v.size() / 100);
  std::nth_element(v.begin(), at, v.end());
  return *at;
}
float rate(float ms) { return ms > 0 ? 1000 / ms : 0; }
std::string printed(const char* format, auto... values) { char line[256]; std::snprintf(line, sizeof line, format, values...); return line; }
std::string hardware(const Renderer& r) { return r.deviceName() + ", " + std::to_string(std::thread::hardware_concurrency()) + " processor threads"; }
}

void Speed::frame(float ms, float waited) {
  if (last_.size() < kKept) last_.push_back(ms); else last_[at_ = (at_ + 1) % kKept] = ms;
  const float busy = std::max(0.f, ms - waited);
  processor_ += (busy - processor_) * (processor_ > 0 ? .05f : 1.f);
}
void Speed::clear() { last_.clear(), at_ = 0, processor_ = 0; }
std::string Speed::words(const Renderer& r, bool automatic, int limit) const {
  const float ms = mean(last_), card = r.cardTime();
  std::string s = printed("%.0f fps (%.1f ms), slowest 1%%: %.0f fps\n", double(rate(ms)), double(ms), double(rate(slowest(last_))));
  const char* by = limit > 0 && ms < 1100.f / float(limit) ? "At your frame limit" : ms < 17.5f ? "Fast enough" : card > processor_ ? "Held up by: graphics card" : "Held up by: processor";
  s += card > 0 ? printed("%s. Graphics card %.1f ms, processor %.1f ms\n", by, double(card), double(processor_)) : printed("Processor %.1f ms\n", double(processor_));
  return s + hardware(r) + "\n" + (automatic ? "Quality is automatic. " : "") + r.report();
}

bool SpeedTest::update(Renderer& r, float ms, float waited) {
  constexpr float kSettle = 1.5f, kMeasure = 6;
  if (level_ < 0) report_ = "Voracity speed test\n" + hardware(r) + "\nSuggested quality: " + std::to_string(int(r.suggested())) + " (0 low, 1 medium, 2 high)\n";
  else {
    time_ += ms / 1000;
    if (time_ > kSettle) frames_.push_back(ms), processor_ += std::max(0.f, ms - waited);
    if (time_ < kSettle + kMeasure || frames_.size() < 5) return true;
    const float average = mean(frames_);
    report_ += printed("\n%.0f fps (%.1f ms), slowest 1%%: %.0f fps, graphics card %.1f ms, processor %.1f ms\n", double(rate(average)), double(average), double(rate(slowest(frames_))), double(r.cardTime()), double(processor_ / float(frames_.size()))) + r.report() + "\n";
    if (level_ == 2) return false;
  }
  r.setQuality(Quality(++level_));
  time_ = processor_ = 0, frames_.clear();
  return true;
}
}
