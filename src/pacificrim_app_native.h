// pacificrim - ReXGlue Recompiled Project (the app layer from Real Steel's
// realsteel_app.h: built-in GPU service + native renderer, settings overlay,
// the installed layout beside the executable, save backups).
#pragma once

#include "pr_version.h"

#include "pr_gpu.h"
#include "pr_host_window.h"
#include "pr_native_present.h"
#include "pr_native_render.h"
#include "pr_overlay.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>

#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#ifndef _WIN32
#include <SDL3/SDL.h>
#endif
#ifdef __ANDROID__
#include <unistd.h>
#endif

class PacificrimApp : public rex::ReXApp {
 public:
  // Every launch copies the profiles (saves, achievements) to
  // <user data>/backups/<date>, keeping the newest five.
  static void BackupSaves(const std::filesystem::path& root) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (root.empty() || !fs::is_directory(root, ec)) return;
    std::vector<fs::path> profiles;
    for (const auto& entry : fs::directory_iterator(root, ec)) {
      const std::string name = entry.path().filename().string();
      const bool hex16 = name.size() == 16 && name.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos;
      if (entry.is_directory(ec) && hex16 && name != "0000000000000000") profiles.push_back(entry.path());
    }
    if (profiles.empty()) return;
    const std::time_t now = std::time(nullptr);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", std::localtime(&now));
    const fs::path backups = root / "backups";
    const fs::path target = backups / stamp;
    fs::create_directories(target, ec);
    if (ec) return;
    for (const fs::path& profile : profiles)
      fs::copy(profile, target / profile.filename(), fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    std::vector<fs::path> old;
    for (const auto& entry : fs::directory_iterator(backups, ec))
      if (entry.is_directory(ec)) old.push_back(entry.path());
    std::sort(old.begin(), old.end());
    while (old.size() > 5) {
      fs::remove_all(old.front(), ec);
      old.erase(old.begin());
    }
    REXLOG_INFO("Saves backed up to {}", target.string());
  }

  using rex::ReXApp::ReXApp;

  // Where the game keeps everything: game/, settings, logs. Desktop: the
  // executable's folder. Android: a public folder (PACIFICRIM_ROOT overrides).
  static std::filesystem::path AppRoot() {
#ifdef __ANDROID__
    if (const char* root = std::getenv("PACIFICRIM_ROOT"); root != nullptr && *root != 0) return root;
    return "/sdcard/PacificRim";
#else
    return rex::filesystem::GetExecutableFolder();
#endif
  }

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    std::error_code ec;
#ifdef __ANDROID__
    std::filesystem::create_directories(AppRoot(), ec);
    std::filesystem::current_path(AppRoot(), ec);
    if (ec || access(".", W_OK) != 0) {
      if (const char* internal = SDL_GetAndroidInternalStoragePath()) {
        std::error_code ec2;
        std::filesystem::current_path(internal, ec2);
      }
    }
    if (rex::cvar::GetFlagSource("user_data_root") < rex::cvar::Source::kEnvironment) {
      std::error_code ec3;
      const auto user = std::filesystem::current_path(ec3) / "user";
      rex::cvar::SetFlagByName("user_data_root", user.string());
    }
#else
    std::filesystem::current_path(AppRoot(), ec);
#endif
    return std::unique_ptr<PacificrimApp>(new PacificrimApp(ctx, "pacificrim", PPCImageConfig));
  }

  void OnPostInitLogging() override {
    REXLOG_INFO("Pacific Rim recompiled");
    pr::host_window::RemoveStaleGuestMemoryFiles();
    pr::overlay::LoadSavedSettings();
    if (rex::cvar::GetFlagSource("license_mask") < rex::cvar::Source::kEnvironment) {
      rex::cvar::SetFlagByName("license_mask", "1");
    }
  }
  // --pr_native_gpu=true: the built-in command-stream service replaces the
  // GPU emulation plugin (pr_gpu.h).
  void OnPreSetup(rex::RuntimeConfig& config) override {
    if (pr::gpu::Enabled()) {
      config.graphics = pr::gpu::Create();
      config.gpu_plugin.clear();
    }
  }
  void OnPostSetup() override { pr::native_render::Install(); }
  void OnPreLaunchModule() override {
    if (pr::gpu::Enabled() && window() != nullptr) {
      pr::host_window::Attach(window());
      pr::overlay::Init(window(), &app_context(), runtime());
    }
  }
  void OnWindowPixelSizeChanged(uint32_t pixel_width, uint32_t pixel_height) override {
    pr::native_present::SetHostWindowSize(pixel_width, pixel_height);
  }
  void OnShutdown() override { pr::overlay::Shutdown(); }
  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
    (void)resume;
    rex::PathConfig paths = defaults;
    const std::filesystem::path exe = AppRoot();
    std::error_code ec;
#ifdef __ANDROID__
    if (paths.user_data_root.empty()) paths.user_data_root = exe / "user";
    std::filesystem::create_directories(paths.user_data_root, ec);
#endif
    if (paths.game_data_root.empty() && std::filesystem::is_regular_file(exe / "game" / "default.xex", ec)) {
      paths.game_data_root = exe / "game";
    }
    if (paths.game_data_root.empty()) {
      const char* what =
          "The game files are not installed yet. Run PacificRecompiled.exe (next to this "
          "program) and point it at your Pacific Rim files.";
      REXLOG_ERROR("{}", what);
#ifdef _WIN32
      MessageBoxA(nullptr, what, pr::kProductName, MB_OK | MB_ICONINFORMATION);
#else
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, pr::kProductName, what, nullptr);
#endif
      rex::FlushLogging();
      std::exit(1);
    }
    BackupSaves(paths.user_data_root);
    return paths;
  }
};
