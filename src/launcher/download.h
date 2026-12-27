#pragma once
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "files.h"
// Fetches files from the internet on a few threads. A file grows as <name>.part and gets its name once its content is right,
// so whatever interrupts the download, the next one goes on in the middle of the file.
namespace vor::launch {
class Download {
public:
  enum class Trouble { None, Connection, Busy, Gone, Disk };
  Download(std::filesystem::path root, const List& list, std::vector<size_t> need);
  ~Download();
  uint64_t total() const { return total_; }
  uint64_t done() const { return done_; }                    // bytes, with what earlier downloads left behind
  bool finished() const { return left_ == 0; }
  Trouble trouble() const { return trouble_; }               // why nothing arrives at the moment
  bool hopeless() const { return hopeless_; }                // the trouble doesn't pass by itself
  void stop() { stop_ = true; }                              // a thread may still wait for the server for a while
private:
  void work();
  Trouble fetch(void* connection, const File& f);           // None: the file is there
  bool rest(int seconds);                                    // false when the download is to stop
  std::filesystem::path root_;
  const List& list_;
  std::vector<size_t> need_;
  uint64_t total_ = 0;
  std::atomic<uint64_t> done_{0};
  std::atomic<size_t> next_{0}, left_{0};
  std::atomic<Trouble> trouble_{Trouble::None};
  std::atomic<int> wait_{0};                                 // seconds the server asked for
  std::atomic<bool> stop_{false}, hopeless_{false};
  std::wstring host_, folder_;
  unsigned short port_ = 0;
  bool secure_ = true;
  void* session_ = nullptr;
  std::vector<std::thread> threads_;
};
}
