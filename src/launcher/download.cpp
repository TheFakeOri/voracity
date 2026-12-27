#include "download.h"
#include <algorithm>
#include <chrono>
#include <windows.h>
#include <winhttp.h>
namespace fs = std::filesystem;
namespace vor::launch {
namespace {
constexpr int kThreads = 6, kTries = 4;
constexpr int kPatience = 30000;                             // milliseconds without a byte before a connection counts as dead
std::wstring widen(const std::string& s) {
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring w(size_t(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
  return w;
}
struct Request {
  HINTERNET h;
  ~Request() { if (h) WinHttpCloseHandle(h); }
};
struct Output {
  HANDLE h;
  ~Output() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
DWORD number(HINTERNET request, DWORD what) {
  DWORD value = 0, size = sizeof value;
  return WinHttpQueryHeaders(request, what | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &value, &size, WINHTTP_NO_HEADER_INDEX) ? value : 0;
}
fs::path partOf(fs::path file) { return file += L".part"; }
uint64_t sizeOf(const fs::path& file) {
  std::error_code ec;
  const auto n = fs::file_size(file, ec);
  return ec ? 0 : n;
}
}

Download::Download(fs::path root, const List& list, std::vector<size_t> need) : root_(std::move(root)), list_(list), need_(std::move(need)), left_(need_.size()) {
  for (const size_t i : need_) {
    const File& f = list_.files[i];
    total_ += f.size;
    done_ += std::min(f.size, sizeOf(partOf(place(root_, f.path))));
  }
  const std::wstring url = widen(list_.source);
  wchar_t host[256], folder[1024];
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof parts;
  parts.lpszHostName = host; parts.dwHostNameLength = DWORD(std::size(host));
  parts.lpszUrlPath = folder; parts.dwUrlPathLength = DWORD(std::size(folder));
  if (WinHttpCrackUrl(url.c_str(), 0, 0, &parts)) { host_ = host; folder_ = folder; port_ = parts.nPort; secure_ = parts.nScheme == INTERNET_SCHEME_HTTPS; }
  session_ = WinHttpOpen(L"Voracity", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session_) session_ = WinHttpOpen(L"Voracity", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session_ || host_.empty()) { trouble_ = Trouble::Connection; return; }
  WinHttpSetTimeouts(session_, kPatience, kPatience, kPatience, kPatience);
  for (int i = 0; i < kThreads; ++i) threads_.emplace_back([this] { work(); });
}
Download::~Download() {
  stop_ = true;
  for (std::thread& t : threads_) t.join();
  if (session_) WinHttpCloseHandle(session_);
}

bool Download::rest(int seconds) {
  for (int i = 0; i < seconds * 10 && !stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return !stop_;
}
void Download::work() {
  const HINTERNET connection = WinHttpConnect(session_, host_.c_str(), port_, 0);
  for (size_t n; !stop_ && (n = next_++) < need_.size();) {
    const File& f = list_.files[need_[n]];
    for (int pause = 1, hard = 0; !stop_; pause = std::min(pause * 2, 30)) {
      const uint64_t before = done_;
      const Trouble now = connection ? fetch(connection, f) : Trouble::Connection;
      if (now == Trouble::None) { --left_; break; }
      trouble_ = now;
      // A virus scanner can hold a file for a moment, so even these get a few tries.
      if ((now == Trouble::Gone || now == Trouble::Disk) && ++hard == kTries) { hopeless_ = true; return; }
      if (done_ > before) pause = 1;                         // it does get on, only in pieces
      const int asked = wait_.exchange(0);
      if (!rest(std::max(pause, std::min(asked, 300)))) break;
    }
  }
  if (connection) WinHttpCloseHandle(connection);
}

Download::Trouble Download::fetch(void* connection, const File& f) {
  const fs::path file = place(root_, f.path), part = partOf(file);
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  Output out{CreateFileW(part.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
  if (out.h == INVALID_HANDLE_VALUE) return Trouble::Disk;
  uint64_t have = sizeOf(part);
  const auto restart = [&] {                                 // what is there can't be used
    done_ -= std::min(have, f.size);
    have = 0;
    SetFilePointerEx(out.h, {}, nullptr, FILE_BEGIN);
    SetEndOfFile(out.h);
  };
  if (have > f.size) restart();
  LARGE_INTEGER end{};
  SetFilePointerEx(out.h, end, nullptr, FILE_END);

  if (have < f.size) {
    const std::wstring path = folder_ + widen(f.path);
    const Request request{WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure_ ? WINHTTP_FLAG_SECURE : 0)};
    const std::wstring range = have ? L"Range: bytes=" + std::to_wstring(have) + L"-" : std::wstring();
    if (!request.h || !WinHttpSendRequest(request.h, range.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : range.c_str(), DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr)) return Trouble::Connection;
    const DWORD status = number(request.h, WINHTTP_QUERY_STATUS_CODE);
    if (status == 404) return Trouble::Gone;
    if (status == 416) { restart(); return Trouble::Connection; }
    if (status != 200 && status != 206) {
      wait_ = int(number(request.h, WINHTTP_QUERY_RETRY_AFTER));
      return Trouble::Busy;
    }
    if (status == 200 && have) restart();                    // the server sends everything from the start
    std::vector<char> data(1 << 16);
    while (have < f.size) {
      DWORD n = 0, written = 0;
      if (stop_) return Trouble::Connection;
      if (!WinHttpReadData(request.h, data.data(), DWORD(std::min<uint64_t>(data.size(), f.size - have)), &n) || !n) return Trouble::Connection;
      if (!WriteFile(out.h, data.data(), n, &written, nullptr) || written != n) return Trouble::Disk;
      have += n; done_ += n;
      trouble_ = Trouble::None;
    }
  }
  CloseHandle(out.h);
  out.h = INVALID_HANDLE_VALUE;
  if (shaOf(part) != f.sha) {
    done_ -= f.size;
    fs::remove(part, ec);
    return Trouble::Connection;
  }
  if (!MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) return Trouble::Disk;
  return Trouble::None;
}
}
