// Pacific Recompiled launcher (Windows): sets the game up from the player's
// own Xbox 360 files the first time, then starts it. One window:
//   Game files  - find packages in a folder (a console "Content" folder, a
//                 USB dump...) or add one package: the game, add-ons, saves.
//   Options     - the main settings, written to pr_settings.cfg (the same
//                 file the in-game settings page uses, F1 / L3+R3).
//   Debug       - a debug log for bug reports, and its folder.
//   Play
// Command line: PacificRecompiled.exe --play starts the game straight away.
#include "install.h"
#include "stfs.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

namespace fs = std::filesystem;
using namespace pr::setup;

constexpr const wchar_t* kTitle = L"Pacific Recompiled";
constexpr const char* kGameExe = "pacificrim.exe";
constexpr const char* kSettingsFile = "pr_settings.cfg";   // the game's (src/pr_overlay.cpp)
constexpr const char* kLauncherFile = "launcher.cfg";      // this program's own choices

std::wstring Wide(const std::string& utf8) {
  if (utf8.empty()) return std::wstring();
  const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), nullptr, 0);
  std::wstring out(size_t(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), int(utf8.size()), out.data(), n);
  return out;
}

fs::path ProgramDir() {
  wchar_t buf[MAX_PATH * 4];
  const DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
  return fs::path(std::wstring(buf, n)).parent_path();
}

// --- settings files: name=value lines --------------------------------------------
using KeyValues = std::vector<std::pair<std::string, std::string>>;  // file order kept

KeyValues ReadKeyValues(const fs::path& file) {
  KeyValues out;
  std::ifstream f(file);
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    out.emplace_back(line.substr(0, eq), line.substr(eq + 1));
  }
  return out;
}
std::string Get(const KeyValues& kv, const std::string& key, const std::string& fallback) {
  for (const auto& [k, v] : kv) {
    if (k == key) return v;
  }
  return fallback;
}
void Set(KeyValues& kv, const std::string& key, const std::string& value) {
  for (auto& [k, v] : kv) {
    if (k == key) {
      v = value;
      return;
    }
  }
  kv.emplace_back(key, value);
}
bool WriteKeyValues(const fs::path& file, const KeyValues& kv, const char* comment) {
  std::ofstream f(file, std::ios::trunc);
  if (!f) return false;
  f << comment << "\n";
  for (const auto& [k, v] : kv) f << k << "=" << v << "\n";
  return bool(f);
}

// --- the options shown here (a subset of the in-game page, same values) ----------------
struct Choice {
  const wchar_t* label;
  const char* value;
};
struct Option {
  const wchar_t* label;
  const char* cvar;
  const char* fallback;
  std::vector<Choice> choices;  // empty: a check box ("true" / "false")
};
const std::vector<Option>& Options() {
  static const std::vector<Option> options = {
      {L"Fullscreen", "fullscreen", "false", {}},
      {L"Resolution", "pr_native_resolution", "1280x720",
       {{L"540p (faster)", "960x540"},
        {L"720p (original)", "1280x720"},
        {L"900p", "1600x900"},
        {L"1080p", "1920x1080"},
        {L"1440p", "2560x1440"},
        {L"2160p / 4K", "3840x2160"}}},
      {L"V-sync", "pr_native_vsync", "auto",
       {{L"Automatic", "auto"}, {L"On", "on"}, {L"Off", "off"}}},
      {L"Anti-aliasing", "pr_native_aa", "msaa",
       {{L"MSAA (game default)", "msaa"},
        {L"MSAA + FXAA", "msaa_fxaa"},
        {L"FXAA (fast)", "fxaa"},
        {L"Off", "off"}}},
      {L"Texture filtering", "pr_native_anisotropy", "1",
       {{L"Original (trilinear)", "1"}, {L"Anisotropic 4x", "4"}, {L"Anisotropic 16x", "16"}}},
      {L"Frame rate", "pr_frame_rate", "60",
       {{L"30 fps", "30"}, {L"60 fps (default)", "60"}, {L"120 fps", "120"}}},
  };
  return options;
}

// --- window --------------------------------------------------------------------------------
enum Id {
  kFindButton = 101, kAddButton, kPlayButton, kCloseButton, kProgress, kStatus, kLog,
  kDebugCheck, kLogsButton, kOptionBase = 200,
};
constexpr UINT kMsgProgress = WM_APP + 1;  // wParam = per mille, lParam = std::wstring* (owned)
constexpr UINT kMsgLog = WM_APP + 2;       // lParam = std::wstring* (owned)
constexpr UINT kMsgDone = WM_APP + 3;      // wParam = ok, lParam = std::wstring* error (owned)

struct Window {
  HWND hwnd = nullptr;
  HWND status = nullptr, log = nullptr, progress = nullptr, play = nullptr, find = nullptr,
       add = nullptr, debug = nullptr;
  std::vector<HWND> option_controls;
  HFONT font = nullptr, big = nullptr;
  bool busy = false;
  fs::path dir;
};
Window g;

void Append(const std::wstring& line) {
  const int len = GetWindowTextLengthW(g.log);
  SendMessageW(g.log, EM_SETSEL, len, len);
  const std::wstring text = (len > 0 ? L"\r\n" : L"") + line;
  SendMessageW(g.log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
}
void PostLog(const std::string& line) {
  PostMessageW(g.hwnd, kMsgLog, 0, reinterpret_cast<LPARAM>(new std::wstring(Wide(line))));
}

void RefreshStatus() {
  const bool installed = Installed(g.dir);
  SetWindowTextW(g.status, installed
                               ? L"The game is installed. Add more add-ons or a save any time."
                               : L"First, point this at your Pacific Rim files (the game package "
                                 L"from your Xbox 360: a Content folder, a USB dump...).");
  EnableWindow(g.play, installed && !g.busy);
  EnableWindow(g.find, !g.busy);
  EnableWindow(g.add, !g.busy);
}

fs::path Pick(bool folders) {
  fs::path out;
  IFileOpenDialog* dialog = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dialog)))) {
    return out;
  }
  DWORD flags = 0;
  dialog->GetOptions(&flags);
  dialog->SetOptions(flags | (folders ? FOS_PICKFOLDERS : 0) | FOS_FORCEFILESYSTEM);
  dialog->SetTitle(folders ? L"Folder with your Pacific Rim files" : L"A Pacific Rim package");
  if (SUCCEEDED(dialog->Show(g.hwnd))) {
    IShellItem* item = nullptr;
    if (SUCCEEDED(dialog->GetResult(&item))) {
      PWSTR path = nullptr;
      if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        out = path;
        CoTaskMemFree(path);
      }
      item->Release();
    }
  }
  dialog->Release();
  return out;
}

// Finds packages under |where| (a folder or one file), asks, then installs.
void FindAndInstall(const fs::path& where) {
  if (where.empty()) return;
  SetCursor(LoadCursor(nullptr, IDC_WAIT));
  const Scan scan = ScanFolder(where);
  Plan plan;
  plan.dest = g.dir;
  plan.game = scan.game;
  plan.update = scan.update;
  plan.addons = scan.addons;
  plan.saves = scan.saves;
  std::wstring found;
  if (!scan.game.empty()) found += L"  the game: " + Wide(Describe(scan.game)) + L"\n";
  if (!scan.update.empty()) found += L"  a title update: " + Wide(Describe(scan.update)) + L"\n";
  for (const fs::path& a : scan.addons) found += L"  add-on: " + Wide(Describe(a)) + L"\n";
  for (const fs::path& s : scan.saves) found += L"  save: " + Wide(Describe(s)) + L"\n";
  if (found.empty()) {
    std::wstring text = L"No Pacific Rim packages in " + where.wstring() + L".";
    if (scan.other_titles != 0) {
      text += L"\n(" + std::to_wstring(scan.other_titles) + L" package(s) of other games were skipped.)";
    }
    MessageBoxW(g.hwnd, text.c_str(), kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  if (plan.game.empty() && !Installed(g.dir)) {
    MessageBoxW(g.hwnd,
                (L"Found:\n" + found +
                 L"\nbut not the game package itself, which is needed first. On the console it is "
                 L"under Content\\0000000000000000\\584112C1\\000D0000\\.")
                    .c_str(),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  std::wstring question = L"Found:\n" + found + L"\nInstall ";
  question += plan.game.empty() ? L"these?"
                                : L"these? The game goes into " + (g.dir / "game").wstring() + L".";
  if (!plan.saves.empty()) question += L"\nAn existing save is moved to the backups folder first.";
  if (MessageBoxW(g.hwnd, question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) != IDYES) return;

  g.busy = true;
  RefreshStatus();
  SendMessageW(g.progress, PBM_SETPOS, 0, 0);
  std::thread([plan] {
    std::string error;
    const bool ok = Run(
        plan, [](const std::string& line) { PostLog(line); },
        [](double fraction, const std::string& what) {
          PostMessageW(g.hwnd, kMsgProgress, WPARAM(fraction * 1000.0),
                       reinterpret_cast<LPARAM>(new std::wstring(Wide(what))));
        },
        &error);
    PostMessageW(g.hwnd, kMsgDone, ok ? 1 : 0, reinterpret_cast<LPARAM>(new std::wstring(Wide(error))));
  }).detach();
}

// --- options <-> pr_settings.cfg -----------------------------------------------------------
void LoadOptions() {
  const KeyValues kv = ReadKeyValues(g.dir / kSettingsFile);
  for (size_t i = 0; i < Options().size(); ++i) {
    const Option& o = Options()[i];
    const std::string value = Get(kv, o.cvar, o.fallback);
    HWND c = g.option_controls[i];
    if (o.choices.empty()) {
      SendMessageW(c, BM_SETCHECK, value == "true" ? BST_CHECKED : BST_UNCHECKED, 0);
    } else {
      // The game writes numbers its own way ("30.000000"): compare as numbers.
      auto same = [](const std::string& a, const std::string& b) {
        if (a == b) return true;
        char* ea = nullptr;
        char* eb = nullptr;
        const double da = std::strtod(a.c_str(), &ea);
        const double db = std::strtod(b.c_str(), &eb);
        return ea != a.c_str() && *ea == 0 && eb != b.c_str() && *eb == 0 && da == db;
      };
      int pick = -1;
      for (size_t k = 0; k < o.choices.size(); ++k) {
        if (same(value, o.choices[k].value)) pick = int(k);
      }
      if (pick < 0) {
        // A value set elsewhere (the in-game page has more): shown as is, kept.
        SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Wide("(" + value + ")").c_str()));
        pick = int(o.choices.size());
      }
      SendMessageW(c, CB_SETCURSEL, pick, 0);
    }
  }
  const KeyValues mine = ReadKeyValues(g.dir / kLauncherFile);
  SendMessageW(g.debug, BM_SETCHECK, Get(mine, "debug_log", "false") == "true" ? BST_CHECKED : BST_UNCHECKED, 0);
}

void SaveOptions() {
  KeyValues kv = ReadKeyValues(g.dir / kSettingsFile);
  for (size_t i = 0; i < Options().size(); ++i) {
    const Option& o = Options()[i];
    HWND c = g.option_controls[i];
    if (o.choices.empty()) {
      Set(kv, o.cvar, SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED ? "true" : "false");
    } else {
      const int pick = int(SendMessageW(c, CB_GETCURSEL, 0, 0));
      if (pick >= 0 && size_t(pick) < o.choices.size()) Set(kv, o.cvar, o.choices[size_t(pick)].value);
    }
  }
  WriteKeyValues(g.dir / kSettingsFile, kv, "# Pacific Rim settings (written by the in-game settings page)");
  KeyValues mine = ReadKeyValues(g.dir / kLauncherFile);
  Set(mine, "debug_log", SendMessageW(g.debug, BM_GETCHECK, 0, 0) == BST_CHECKED ? "true" : "false");
  WriteKeyValues(g.dir / kLauncherFile, mine, "# Pacific Recompiled launcher");
}

fs::path LogDir() { return g.dir / "logs"; }

bool Play() {
  SaveOptions();
  const fs::path exe = g.dir / kGameExe;
  std::wstring cmd = L"\"" + exe.wstring() + L"\"";
  if (SendMessageW(g.debug, BM_GETCHECK, 0, 0) == BST_CHECKED) {
    std::error_code ec;
    fs::create_directories(LogDir(), ec);
    cmd += L" --log_level=debug --log_file=\"" + (LogDir() / "pacificrim.log").wstring() + L"\"";
  }
  STARTUPINFOW si{sizeof(si)};
  PROCESS_INFORMATION pi{};
  std::vector<wchar_t> line(cmd.begin(), cmd.end());
  line.push_back(0);
  if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, g.dir.c_str(), &si,
                      &pi)) {
    MessageBoxW(g.hwnd, (L"Could not start " + exe.wstring()).c_str(), kTitle, MB_OK | MB_ICONERROR);
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

HWND Make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id,
          DWORD ex = 0) {
  HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, g.hwnd,
                           reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
  SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
  return c;
}

void Build() {
  const int m = 16, w = 560;
  int y = 12;
  HWND title = Make(L"STATIC", kTitle, 0, m, y, w, 30, 0);
  SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(g.big), TRUE);
  y += 36;
  g.status = Make(L"STATIC", L"", 0, m, y, w, 34, kStatus);
  y += 42;

  Make(L"BUTTON", L"Game files", BS_GROUPBOX, m, y, w, 64, 0);
  g.find = Make(L"BUTTON", L"Find my Pacific Rim files...", BS_PUSHBUTTON | WS_TABSTOP, m + 12, y + 24, 260,
                28, kFindButton);
  g.add = Make(L"BUTTON", L"Add one package (add-on, save)...", BS_PUSHBUTTON | WS_TABSTOP, m + 284, y + 24,
               264, 28, kAddButton);
  y += 76;

  const int rows = int(Options().size());
  Make(L"BUTTON", L"Options", BS_GROUPBOX, m, y, w, 30 + rows * 32, 0);
  int oy = y + 24;
  for (size_t i = 0; i < Options().size(); ++i) {
    const Option& o = Options()[i];
    if (o.choices.empty()) {
      g.option_controls.push_back(Make(L"BUTTON", o.label, BS_AUTOCHECKBOX | WS_TABSTOP, m + 12, oy, 300, 24,
                                       kOptionBase + int(i)));
    } else {
      Make(L"STATIC", o.label, 0, m + 12, oy + 4, 160, 22, 0);
      HWND combo = Make(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, m + 180, oy, 360, 300,
                        kOptionBase + int(i));
      for (const Choice& c : o.choices) SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(c.label));
      g.option_controls.push_back(combo);
    }
    oy += 32;
  }
  y += 30 + rows * 32 + 12;

  Make(L"BUTTON", L"Debug", BS_GROUPBOX, m, y, w, 64, 0);
  g.debug = Make(L"BUTTON", L"Write a debug log (for bug reports; a little slower)",
                 BS_AUTOCHECKBOX | WS_TABSTOP, m + 12, y + 26, 370, 24, kDebugCheck);
  Make(L"BUTTON", L"Open log folder", BS_PUSHBUTTON | WS_TABSTOP, m + 400, y + 24, 148, 28, kLogsButton);
  y += 76;

  g.log = Make(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, m, y, w, 96, kLog,
               WS_EX_CLIENTEDGE);
  y += 104;
  g.progress = Make(PROGRESS_CLASSW, L"", 0, m, y, w, 14, kProgress);
  SendMessageW(g.progress, PBM_SETRANGE32, 0, 1000);
  y += 26;
  g.play = Make(L"BUTTON", L"Play", BS_DEFPUSHBUTTON | WS_TABSTOP, m + w - 260, y, 120, 34, kPlayButton);
  Make(L"BUTTON", L"Close", BS_PUSHBUTTON | WS_TABSTOP, m + w - 128, y, 128, 34, kCloseButton);
  y += 52;

  RECT r{0, 0, w + 2 * m, y};
  AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
  SetWindowPos(g.hwnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
  LoadOptions();
  RefreshStatus();
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE:
      g.hwnd = hwnd;
      Build();
      return 0;
    case WM_COMMAND:
      switch (LOWORD(wp)) {
        case kFindButton:
          FindAndInstall(Pick(true));
          return 0;
        case kAddButton:
          FindAndInstall(Pick(false));
          return 0;
        case kLogsButton: {
          std::error_code ec;
          fs::create_directories(LogDir(), ec);
          ShellExecuteW(hwnd, L"open", LogDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
          return 0;
        }
        case kPlayButton:
          if (Play()) DestroyWindow(hwnd);
          return 0;
        case kCloseButton:
          SaveOptions();
          DestroyWindow(hwnd);
          return 0;
      }
      break;
    case kMsgProgress: {
      std::unique_ptr<std::wstring> what(reinterpret_cast<std::wstring*>(lp));
      SendMessageW(g.progress, PBM_SETPOS, wp, 0);
      SetWindowTextW(g.status, what->c_str());
      return 0;
    }
    case kMsgLog: {
      std::unique_ptr<std::wstring> line(reinterpret_cast<std::wstring*>(lp));
      Append(*line);
      return 0;
    }
    case kMsgDone: {
      std::unique_ptr<std::wstring> error(reinterpret_cast<std::wstring*>(lp));
      g.busy = false;
      RefreshStatus();
      if (wp == 0) {
        Append(L"Failed: " + *error);
        MessageBoxW(hwnd, error->c_str(), kTitle, MB_OK | MB_ICONERROR);
      } else {
        SendMessageW(g.progress, PBM_SETPOS, 1000, 0);
      }
      return 0;
    }
    case WM_CLOSE:
      if (g.busy) return 0;  // let the copy finish
      SaveOptions();
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
  g.dir = ProgramDir();
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool play_now = false;
  fs::path install_from;
  for (int i = 1; i < argc; ++i) {
    if (std::wstring(argv[i]) == L"--play") play_now = true;
    if (std::wstring(argv[i]) == L"--install" && i + 1 < argc) install_from = argv[++i];
  }
  LocalFree(argv);
  if (!install_from.empty()) {
    // --install <folder or package>: no questions; the result goes to
    // launcher_install.log next to the program (and the exit code).
    std::ofstream out(g.dir / "launcher_install.log", std::ios::trunc);
    const Scan scan = ScanFolder(install_from);
    Plan plan;
    plan.dest = g.dir;
    plan.game = scan.game;
    plan.update = scan.update;
    plan.addons = scan.addons;
    plan.saves = scan.saves;
    std::string error;
    const bool ok = Run(plan, [&out](const std::string& line) { out << line << '\n'; },
                        Progress(), &error);
    if (!ok) out << "Failed: " << error << '\n';
    return ok ? 0 : 1;
  }

  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);
  NONCLIENTMETRICSW ncm{sizeof(ncm)};
  SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
  g.font = CreateFontIndirectW(&ncm.lfMessageFont);
  LOGFONTW big = ncm.lfMessageFont;
  big.lfHeight = big.lfHeight * 2;
  big.lfWeight = FW_BOLD;
  g.big = CreateFontIndirectW(&big);

  WNDCLASSW wc{};
  wc.lpfnWndProc = WndProc;
  wc.hInstance = instance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = L"PacificRecompiledLauncher";
  RegisterClassW(&wc);
  HWND hwnd = CreateWindowExW(0, wc.lpszClassName, kTitle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                              CW_USEDEFAULT, CW_USEDEFAULT, 600, 700, nullptr, nullptr, instance, nullptr);
  if (play_now && Installed(g.dir)) {
    const bool ok = Play();
    DestroyWindow(hwnd);
    return ok ? 0 : 1;
  }
  ShowWindow(hwnd, show);
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (!IsDialogMessageW(hwnd, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  CoUninitialize();
  return 0;
}
