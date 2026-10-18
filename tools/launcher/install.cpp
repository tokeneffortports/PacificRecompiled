#include "install.h"

#include "stfs.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <memory>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif

namespace pr::setup {
namespace {

namespace fs = std::filesystem;

std::string Hex8(uint32_t v) {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%08X", v);
  return buf;
}

// ASCII / BMP UTF-8 -> UTF-16BE, NUL-padded to |bytes|.
std::vector<uint8_t> Utf16Be(const std::string& text, size_t bytes) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i < text.size() && out.size() + 2 <= bytes - 2;) {
    const uint8_t c = uint8_t(text[i]);
    uint32_t code = c;
    size_t len = 1;
    if (c >= 0xF0) {
      code = c & 0x07;
      len = 4;
    } else if (c >= 0xE0) {
      code = c & 0x0F;
      len = 3;
    } else if (c >= 0xC0) {
      code = c & 0x1F;
      len = 2;
    }
    for (size_t k = 1; k < len && i + k < text.size(); ++k) code = (code << 6) | (uint8_t(text[i + k]) & 0x3F);
    i += len;
    if (code > 0xFFFF) code = '?';
    out.push_back(uint8_t(code >> 8));
    out.push_back(uint8_t(code));
  }
  out.resize(bytes, 0);
  return out;
}

void Put32(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(uint8_t(v >> 24));
  out.push_back(uint8_t(v >> 16));
  out.push_back(uint8_t(v >> 8));
  out.push_back(uint8_t(v));
}

bool IsTitle(const stfs::Identity& id) { return id.stfs && id.title_id == kTitleId; }

bool Fail(std::string* error, const std::string& text) {
  if (error) *error = text;
  return false;
}

// The content manager's header file: an XCONTENT_AGGREGATE_DATA (0x148
// bytes, big-endian: device id, content type, display name UTF-16, 42-char
// file name, xuid, title id). Add-ons are followed by a licence mask; saves
// are not (the game's own save headers are exactly 0x148 bytes).
bool WriteHeader(const fs::path& file, const stfs::Identity& id, const std::string& name,
                 bool licence, std::string* error) {
  std::vector<uint8_t> data;
  Put32(data, 1);
  Put32(data, id.content_type);
  const std::vector<uint8_t> display = Utf16Be(id.display_name, 256);
  data.insert(data.end(), display.begin(), display.end());
  std::string file_name = name.substr(0, 42);
  file_name.resize(44, '\0');
  data.insert(data.end(), file_name.begin(), file_name.end());
  data.resize(0x138, 0);
  Put32(data, 0);
  Put32(data, 0);  // xuid (none: the runtime's profile)
  Put32(data, id.title_id);
  Put32(data, 0);
  if (data.size() != 0x148) return Fail(error, "internal: header size");
  if (licence) Put32(data, 0xFFFFFFFFu);
  std::ofstream f(file, std::ios::binary | std::ios::trunc);
  if (!f || !f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()))) {
    return Fail(error, "cannot write " + file.string());
  }
  return true;
}

std::string Stamp() {
  const std::time_t t = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char buf[32];
  std::strftime(buf, sizeof(buf), "%Y%m%d-%H%M%S", &tm);
  return buf;
}

}  // namespace

Scan ScanFolder(const fs::path& dir) {
  Scan scan;
  std::error_code ec;
  auto take = [&](const fs::path& file, uint64_t size) {
    const stfs::Identity id = stfs::Identify(file);
    if (!id.stfs) return;
    if (!IsTitle(id)) {
      ++scan.other_titles;
      return;
    }
    if (id.content_type == kTypeGame) {
      if (scan.game.empty() || size > fs::file_size(scan.game, ec)) scan.game = file;
    } else if (id.content_type == kTypeUpdate) {
      if (scan.update.empty() || size > fs::file_size(scan.update, ec)) scan.update = file;
    } else if (id.content_type == kTypeAddon) {
      scan.addons.push_back(file);
    } else if (id.content_type == kTypeSave) {
      scan.saves.push_back(file);
    }
  };
  if (fs::is_regular_file(dir, ec)) {
    scan.files_looked_at = 1;
    take(dir, fs::file_size(dir, ec));
    return scan;
  }
  for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
       it != end; it.increment(ec)) {
    if (ec) break;
    if (!it->is_regular_file(ec)) continue;
    const uint64_t size = it->file_size(ec);
    if (ec || size < 0xB000) continue;  // smaller than a package header
    ++scan.files_looked_at;
    take(it->path(), size);
  }
  std::sort(scan.addons.begin(), scan.addons.end());
  std::sort(scan.saves.begin(), scan.saves.end());
  return scan;
}

fs::path DefaultUserRoot() {
#ifdef _WIN32
  PWSTR documents = nullptr;
  fs::path root;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &documents))) {
    root = fs::path(documents);
  }
  if (documents != nullptr) CoTaskMemFree(documents);
  if (root.empty()) {
    if (const char* profile = std::getenv("USERPROFILE")) root = fs::path(profile) / "Documents";
  }
  return root / "pacificrim";
#else
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg != nullptr && *xdg != 0) {
    return fs::path(xdg) / "pacificrim";
  }
  const char* home = std::getenv("HOME");
  if (home == nullptr || *home == 0) {
    if (const passwd* pw = getpwuid(getuid())) home = pw->pw_dir;
  }
  return fs::path(home != nullptr ? home : ".") / ".local" / "share" / "pacificrim";
#endif
}

std::string Describe(const fs::path& package) {
  const stfs::Identity id = stfs::Identify(package);
  if (!id.stfs) return package.filename().string() + " (not an Xbox 360 package)";
  std::string kind;
  if (id.content_type == kTypeGame) kind = "game";
  else if (id.content_type == kTypeUpdate) kind = "title update";
  else if (id.content_type == kTypeAddon) kind = "add-on";
  else if (id.content_type == kTypeSave) kind = "save";
  else kind = "content type " + Hex8(id.content_type);
  std::string text = id.display_name + " (" + kind;
  if (id.title_id != kTitleId) text += ", title " + Hex8(id.title_id) + " - not Pacific Rim";
  return text + ")";
}

bool Installed(const fs::path& dest) {
  std::error_code ec;
  return fs::is_regular_file(dest / "game" / "default.xex", ec);
}

bool Run(const Plan& plan, const Log& log, const Progress& progress, std::string* error) {
  std::error_code ec;
  if (plan.dest.empty()) return Fail(error, "No destination folder.");
  if (plan.game.empty() && plan.addons.empty() && plan.saves.empty() && plan.update.empty()) {
    return Fail(error, "Nothing to install: choose the game package, add-ons or a save.");
  }
  const fs::path user_root = plan.user_root.empty() ? DefaultUserRoot() : plan.user_root;

  // Open everything first so a bad file stops the run before anything is written.
  stfs::Package game;
  if (!plan.game.empty()) {
    if (!game.Open(plan.game, error)) return false;
    if (game.identity().title_id != kTitleId) {
      return Fail(error, plan.game.filename().string() + " is " + game.identity().display_name +
                             " (title " + Hex8(game.identity().title_id) + "), not Pacific Rim.");
    }
    if (game.Find("default.xex") == nullptr) {
      return Fail(error, plan.game.filename().string() +
                             " is not the game itself (no default.xex inside): " + Describe(plan.game));
    }
  } else if (!Installed(plan.dest)) {
    return Fail(error, "The game is not installed yet: choose the Pacific Rim game package first.");
  }
  stfs::Package update;
  if (!plan.update.empty()) {
    if (!update.Open(plan.update, error)) return false;
    if (update.identity().title_id != kTitleId || update.Find("default.xexp") == nullptr) {
      return Fail(error, plan.update.filename().string() + " is not a Pacific Rim title update: " +
                             Describe(plan.update));
    }
  }
  struct Content {
    fs::path file;
    stfs::Identity id;
    std::unique_ptr<stfs::Package> package;
  };
  auto open_all = [&](const std::vector<fs::path>& files, uint32_t type) {
    std::vector<Content> out;
    for (const fs::path& file : files) {
      Content c{file, stfs::Identify(file), std::make_unique<stfs::Package>()};
      std::string why;
      if (!c.package->Open(file, &why) || c.id.title_id != kTitleId || c.id.content_type != type) {
        log("Skipping " + file.filename().string() + ": " + (why.empty() ? Describe(file) : why));
        continue;
      }
      out.push_back(std::move(c));
    }
    return out;
  };
  std::vector<Content> addons = open_all(plan.addons, kTypeAddon);
  std::vector<Content> saves = open_all(plan.saves, kTypeSave);

  uint64_t total = (plan.game.empty() ? 0 : game.total_bytes()) +
                   (plan.update.empty() ? 0 : update.total_bytes());
  for (const Content& c : addons) total += c.package->total_bytes();
  for (const Content& c : saves) total += c.package->total_bytes();
  uint64_t done_before = 0;
  auto report = [&](const std::string& what) {
    return [&, what](uint64_t done, uint64_t) {
      if (progress && total != 0) progress(double(done_before + done) / double(total), what);
    };
  };

  if (!plan.game.empty()) {
    const fs::path game_dir = plan.dest / "game";
    log("Game: " + game.identity().display_name + " -> " + game_dir.string());
    if (!game.Extract(game_dir, error, report("Copying the game"))) return false;
    done_before += game.total_bytes();
  }
  if (!plan.update.empty()) {
    const fs::path tu_dir = plan.dest / "tu";
    log("Title update: " + update.identity().display_name + " -> " + tu_dir.string());
    if (!update.Extract(tu_dir, error, report("Copying the title update"))) return false;
    done_before += update.total_bytes();
    fs::copy_file(tu_dir / "default.xexp", plan.dest / "game" / "default.xexp",
                  fs::copy_options::overwrite_existing, ec);
    if (ec) return Fail(error, "cannot copy default.xexp into the game folder");
  }

  // Add-ons: marketplace content, not tied to a profile.
  if (!addons.empty()) {
    const fs::path base = user_root / "0000000000000000" / Hex8(kTitleId);
    const fs::path header_dir = base / "Headers" / Hex8(kTypeAddon);
    fs::create_directories(header_dir, ec);
    if (ec) return Fail(error, "cannot create " + header_dir.string());
    for (Content& c : addons) {
      const std::string name = c.file.filename().string();
      const fs::path target = base / Hex8(kTypeAddon) / name;
      log("Add-on: " + c.id.display_name + " -> " + target.string());
      if (!c.package->Extract(target, error, report("Copying " + c.id.display_name))) return false;
      done_before += c.package->total_bytes();
      if (!WriteHeader(header_dir / (name + ".header"), c.id, name, true, error)) return false;
    }
    log(std::to_string(addons.size()) + " add-on package(s) installed in " + user_root.string());
  }

  // Saves: the runtime's profile; an existing save of the same name is kept
  // in backups/ first.
  if (!saves.empty()) {
    const fs::path base = user_root / kProfile / Hex8(kTitleId);
    const fs::path header_dir = base / "Headers" / Hex8(kTypeSave);
    fs::create_directories(header_dir, ec);
    if (ec) return Fail(error, "cannot create " + header_dir.string());
    for (Content& c : saves) {
      const std::string name = c.file.filename().string();
      const fs::path target = base / Hex8(kTypeSave) / name;
      if (fs::exists(target, ec)) {
        const fs::path backup = user_root / "backups" / ("import-" + Stamp()) / name;
        fs::create_directories(backup.parent_path(), ec);
        fs::rename(target, backup, ec);
        if (ec) return Fail(error, "cannot move the old save aside to " + backup.string());
        log("Old save kept in " + backup.string());
      }
      log("Save: " + c.id.display_name + " -> " + target.string());
      if (!c.package->Extract(target, error, report("Copying the save"))) return false;
      done_before += c.package->total_bytes();
      if (!WriteHeader(header_dir / (name + ".header"), c.id, name, false, error)) return false;
    }
  }
  if (progress) progress(1.0, "Done");
  log("Done.");
  return true;
}

}  // namespace pr::setup
