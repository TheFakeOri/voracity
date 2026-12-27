// "Play Voracity.exe", the small program people start. The first time it downloads the game's files, with a window that shows how far it is;
// after that it starts the game at once. The download can be interrupted at any point and goes on from there.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <memory>
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include "download.h"
#include "files.h"
namespace fs = std::filesystem;
namespace vor::launch {
namespace {
constexpr int kWidth = 620, kHeight = 330;                   // of the window's inside, at 96 dpi
constexpr COLORREF kBack = RGB(17, 16, 21), kInk = RGB(238, 232, 220), kDim = RGB(158, 150, 146), kRed = RGB(200, 44, 48), kHot = RGB(224, 66, 66), kTrack = RGB(44, 41, 50);
constexpr uint64_t kSpare = 200'000'000;                     // room that should stay free on the disk

fs::path folderOfProgram() {
  std::vector<wchar_t> buf(32768);
  const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
  return fs::path(std::wstring(buf.data(), n)).parent_path();
}
void complain(const std::wstring& text) { MessageBoxW(nullptr, text.c_str(), L"Voracity", MB_OK | MB_ICONERROR | MB_SETFOREGROUND); }
bool play(const fs::path& root, const std::wstring& arguments) {
  const fs::path exe = root / L"voracity.exe";
  std::wstring line = L"\"" + exe.wstring() + L"\"" + (arguments.empty() ? L"" : L" " + arguments);
  STARTUPINFOW start{};
  start.cb = sizeof start;
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &start, &process)) {
    complain(L"voracity.exe could not be started. Unpack the download again. If it is gone after that, your virus scanner may have removed it.");
    return false;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
}
std::wstring megabytes(uint64_t bytes) { return std::to_wstring((bytes + 500'000) / 1'000'000); }

class Window {
public:
  Window(fs::path root, List list, std::wstring arguments) : root_(std::move(root)), list_(std::move(list)), arguments_(std::move(arguments)) {}
  bool open(HINSTANCE instance) {
    DWORD fonts = 0;
    const HRSRC found = FindResourceW(instance, MAKEINTRESOURCEW(2), RT_RCDATA);
    if (found) AddFontMemResourceEx(LockResource(LoadResource(instance, found)), SizeofResource(instance, found), nullptr, &fonts);
    WNDCLASSW c{};
    c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
      if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
      auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(h, GWLP_USERDATA));
      return self ? self->handle(h, m, w, l) : DefWindowProcW(h, m, w, l);
    };
    c.hInstance = instance;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = L"VoracityLauncher";
    RegisterClassW(&c);
    dpi_ = GetDpiForSystem();
    const RECT r = frame();
    const int w = r.right - r.left, h = r.bottom - r.top;
    window_ = CreateWindowExW(0, c.lpszClassName, L"Voracity", kStyle, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, instance, this);
    if (!window_) return false;
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(window_, 20, &dark, sizeof dark);  // DWMWA_USE_IMMERSIVE_DARK_MODE, a dark title bar
    ShowWindow(window_, SW_SHOW);
    SetTimer(window_, 1, 100, nullptr);
    checker_ = std::thread([this] {
      need_ = missing(root_, list_, olderCopies(root_), [this](size_t n) { checked_ = n; });
      ready_ = true;
    });
    return true;
  }
private:
  enum class Stage { Checking, Loading, Done, Failed };
  static constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  int px(double v) const { return int(std::lround(v * dpi_ / 96)); }
  RECT frame() const {
    RECT r{0, 0, px(kWidth), px(kHeight)};
    AdjustWindowRectExForDpi(&r, kStyle, FALSE, 0, dpi_);
    return r;
  }
  RECT button() const { return {px(kWidth / 2 - 90), px(258), px(kWidth / 2 + 90), px(304)}; }

  LRESULT handle(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
      case WM_TIMER: tick(); return 0;
      case WM_ERASEBKGND: return 1;
      case WM_PAINT: paint(h); return 0;
      case WM_DPICHANGED: {
        dpi_ = HIWORD(w);
        const RECT& r = *reinterpret_cast<const RECT*>(l);
        SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      case WM_MOUSEMOVE: {
        const POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        const RECT b = button();
        if (const bool over = PtInRect(&b, p); over != over_) { over_ = over; InvalidateRect(h, nullptr, FALSE); }
        return 0;
      }
      case WM_LBUTTONUP: {
        const POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        const RECT b = button();
        if (stage_ == Stage::Done && PtInRect(&b, p)) start();
        return 0;
      }
      case WM_KEYDOWN:
        if (stage_ == Stage::Done && (w == VK_RETURN || w == VK_SPACE)) start();
        return 0;
      case WM_DESTROY:
        SetThreadExecutionState(ES_CONTINUOUS);
        PostQuitMessage(0);
        return 0;
      default: return DefWindowProcW(h, m, w, l);
    }
  }
  void start() { if (play(root_, arguments_)) DestroyWindow(window_); }
  void fail(std::wstring why) { stage_ = Stage::Failed; note_ = std::move(why); SetThreadExecutionState(ES_CONTINUOUS); }
  void finish() {
    removeDropped(root_, list_);
    setComplete(root_, list_);
    stage_ = Stage::Done;
    SetThreadExecutionState(ES_CONTINUOUS);
    FLASHWINFO flash{sizeof flash, window_, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0};
    FlashWindowEx(&flash);
  }
  void tick() {
    if (stage_ == Stage::Checking && ready_) {
      checker_.join();
      if (need_.empty()) finish();
      else {
        uint64_t room = 0;
        for (const size_t i : need_) room += list_.files[i].size;
        ULARGE_INTEGER free{};
        if (GetDiskFreeSpaceExW(root_.c_str(), &free, nullptr, nullptr) && free.QuadPart < room + kSpare)
          fail(L"There isn't enough room on this disk. Make " + megabytes(room + kSpare) + L" MB free and start this again.");
        else {
          download_ = std::make_unique<Download>(root_, list_, need_);
          stage_ = Stage::Loading;
          SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);      // no falling asleep in the middle of it
        }
      }
    } else if (stage_ == Stage::Loading) {
      const auto now = std::chrono::steady_clock::now();
      const uint64_t done = download_->done();
      if (past_.empty() || now - past_.back().first > std::chrono::seconds(1)) past_.push_back({now, done});
      while (past_.size() > 30) past_.pop_front();
      if (download_->finished()) { download_.reset(); finish(); }
      else if (download_->hopeless()) {
        const bool gone = download_->trouble() == Download::Trouble::Gone;
        download_->stop();
        fail(gone ? L"The files of this version are no longer online. Ask for the newest download."
                  : L"The files can't be saved here. Move the Voracity folder somewhere else, such as the desktop, and start this again.");
      }
    }
    InvalidateRect(window_, nullptr, FALSE);
  }
  std::wstring left(uint64_t done, uint64_t total) const {
    if (past_.size() < 5) return {};
    const double seconds = std::chrono::duration<double>(past_.back().first - past_.front().first).count();
    const double speed = double(past_.back().second - std::min(past_.back().second, past_.front().second)) / seconds;
    if (speed < 1000) return {};
    const int minutes = int(std::ceil(double(total - done) / speed / 60));
    if (minutes > 24 * 60) return {};
    if (minutes >= 90) return L",  about " + std::to_wstring((minutes + 30) / 60) + L" hours left";
    return minutes <= 1 ? L",  about a minute left" : L",  about " + std::to_wstring(minutes) + L" minutes left";
  }

  void text(HDC dc, const std::wstring& s, double y, double height, double size, COLORREF color, const wchar_t* face = L"Segoe UI", int weight = FW_NORMAL) const {
    const HFONT font = CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    const HGDIOBJ before = SelectObject(dc, font);
    SetTextColor(dc, color);
    RECT r{px(40), px(y), px(kWidth - 40), px(y + height)};
    DrawTextW(dc, s.c_str(), int(s.size()), &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
    DeleteObject(SelectObject(dc, before));
  }
  static void fill(HDC dc, const RECT& r, COLORREF color) {
    const HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &r, brush);
    DeleteObject(brush);
  }
  void paint(HWND h) {
    PAINTSTRUCT ps;
    const HDC screen = BeginPaint(h, &ps), dc = CreateCompatibleDC(screen);
    const RECT all{0, 0, px(kWidth), px(kHeight)};
    const HBITMAP picture = CreateCompatibleBitmap(screen, all.right, all.bottom);
    const HGDIOBJ before = SelectObject(dc, picture);
    SetBkMode(dc, TRANSPARENT);
    fill(dc, all, kBack);
    text(dc, L"VORACITY", 30, 90, 64, kInk, L"Voracity Wordmark");

    std::wstring head, below;
    double part = 0;
    if (stage_ == Stage::Checking) {
      head = L"Looking at the files";
      below = L"What is already on this computer doesn't have to be downloaded again.";
      part = double(checked_) / double(list_.files.size());
    } else if (stage_ == Stage::Loading) {
      const uint64_t done = std::min(download_->done(), download_->total()), total = download_->total();
      uint64_t whole = 0;                                    // the bar also counts what was there before, so it goes on where it stopped too
      for (const File& f : list_.files) whole += f.size;
      part = 1 - double(total - done) / double(whole);
      switch (download_->trouble()) {
        case Download::Trouble::Connection: head = L"No connection. It goes on by itself as soon as there is one."; break;
        case Download::Trouble::Busy: head = L"The server asks for a break. It goes on by itself in a moment."; break;
        default: head = L"Downloading the game:  " + megabytes(total - done) + L" MB to go" + left(done, total);
      }
      below = L"You can close this window at any time, or switch the computer off. The next time you start it, the download goes on where it stopped.";
    } else if (stage_ == Stage::Done) {
      head = L"The game is ready.";
      part = 1;
    } else head = note_;
    text(dc, head, 138, 48, 17, kInk);
    if (stage_ != Stage::Failed) {
      const RECT track{px(40), px(196), px(kWidth - 40), px(206)};
      fill(dc, track, kTrack);
      RECT bar = track;
      bar.right = track.left + int((track.right - track.left) * std::clamp(part, 0.0, 1.0));
      fill(dc, bar, kRed);
    }
    if (stage_ == Stage::Done) {
      const RECT b = button();
      fill(dc, b, over_ ? kHot : kRed);
      text(dc, L"Play", 268, 34, 19, RGB(255, 255, 255), L"Segoe UI", FW_SEMIBOLD);
    } else text(dc, below, 226, 60, 14, kDim);

    BitBlt(screen, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    DeleteObject(SelectObject(dc, before));
    DeleteDC(dc);
    EndPaint(h, &ps);
  }

  const fs::path root_;
  const List list_;
  const std::wstring arguments_;
  HWND window_ = nullptr;
  UINT dpi_ = 96;
  Stage stage_ = Stage::Checking;
  std::wstring note_;
  bool over_ = false;
  std::thread checker_;
  std::vector<size_t> need_;
  std::atomic<size_t> checked_{0};
  std::atomic<bool> ready_{false};
  std::unique_ptr<Download> download_;
  std::deque<std::pair<std::chrono::steady_clock::time_point, uint64_t>> past_;      // how much was there in the last half minute
};
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int) {
  using namespace vor::launch;
  const fs::path root = folderOfProgram() / L"game";
  List list;
  std::string error;
  if (!readList(root / L"files.txt", list, error)) {
    complain(L"Please unpack the download first: right-click the zip, choose \"Extract All\", and start Play Voracity in the new folder.");
    return 1;
  }
  if (complete(root, list)) return play(root, arguments) ? 0 : 1;
  const HANDLE one = CreateMutexW(nullptr, TRUE, L"VoracityLauncher");
  if (one && GetLastError() == ERROR_ALREADY_EXISTS) {       // it is already downloading: show that window instead
    if (const HWND other = FindWindowW(L"VoracityLauncher", nullptr)) { ShowWindow(other, SW_RESTORE); SetForegroundWindow(other); }
    return 0;
  }
  Window window(root, std::move(list), arguments);
  if (!window.open(instance)) return 1;
  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
  ExitProcess(0);                                            // without waiting for a server that doesn't answer; what has arrived is on the disk
}
