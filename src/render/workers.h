#pragma once
// A few threads that stay out of the game's way. Small jobs of something already begun go before new jobs.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#ifdef _WIN32
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread(void);
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void*, int);
#endif
namespace vor {
class Workers {
public:
  void start(unsigned count) {
    for (unsigned i = 0; i < count; ++i) threads_.emplace_back([this] {
#ifdef _WIN32
      SetThreadPriority(GetCurrentThread(), -1);   // below normal: the frame comes first
#endif
      for (;;) {
        std::function<void()> job;
        {
          std::unique_lock hold(lock_);
          wake_.wait(hold, [&] { return stop_ || !jobs_.empty(); });
          if (stop_) return;
          job = std::move(jobs_.front());
          jobs_.pop_front();
        }
        job();
      }
    });
  }
  // Whatever hasn't begun is dropped.
  void stop() {
    { const std::lock_guard hold(lock_); stop_ = true; jobs_.clear(); }
    wake_.notify_all();
    for (auto& t : threads_) t.join();
    threads_.clear();
  }
  ~Workers() { stop(); }
  void post(std::function<void()> job, bool first = false) {
    { const std::lock_guard hold(lock_); if (first) jobs_.push_front(std::move(job)); else jobs_.push_back(std::move(job)); }
    wake_.notify_one();
  }
  // Calls fn(0) .. fn(n - 1), here and on every thread that has nothing better to do, and returns when all are done. fn must not throw.
  void each(size_t n, const std::function<void(size_t)>& fn) {
    struct Shared { std::atomic<size_t> next{0}; size_t left; std::mutex lock; std::condition_variable done; const std::function<void(size_t)>* fn; };
    const auto s = std::make_shared<Shared>();
    s->left = n; s->fn = &fn;
    const auto work = [s, n] {        // a helper that comes too late finds nothing and never touches fn
      for (size_t i; (i = s->next.fetch_add(1)) < n;) { (*s->fn)(i); const std::lock_guard hold(s->lock); if (!--s->left) s->done.notify_all(); }
    };
    for (size_t i = 1; i < std::min(n, threads_.size() + 1); ++i) post(work, true);
    work();
    std::unique_lock hold(s->lock);
    s->done.wait(hold, [&] { return s->left == 0; });
  }
private:
  std::mutex lock_; std::condition_variable wake_; std::deque<std::function<void()>> jobs_; std::vector<std::thread> threads_; bool stop_ = false;
};
}
