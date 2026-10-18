// What the setup half of the launcher does: puts the player's own Pacific
// Rim files where the game looks for them.
//
//   <game folder>/game/   the game package (default.xex, pac/, ...)
//   <game folder>/tu/     a title update's data files, if one is given
//   <user data>/0000000000000000/584112C1/00000002/<package>/   each add-on
//   <user data>/0000000000000000/584112C1/Headers/00000002/<package>.header
//   <user data>/B13EBABEBABEBABE/584112C1/00000001/<package>/   a save
//   <user data>/B13EBABEBABEBABE/584112C1/Headers/00000001/<package>.header
//
// <user data> is where the game keeps saves: Documents\pacificrim on
// Windows, ~/.local/share/pacificrim on Linux (the runtime's default).
// B13EBABEBABEBABE is the runtime's built-in profile.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace pr::setup {

constexpr uint32_t kTitleId = 0x584112C1;       // Pacific Rim
constexpr uint32_t kTypeGame = 0x000D0000;      // Xbox Live Arcade title
constexpr uint32_t kTypeUpdate = 0x000B0000;    // title update
constexpr uint32_t kTypeAddon = 0x00000002;     // marketplace content (DLC)
constexpr uint32_t kTypeSave = 0x00000001;      // saved game
constexpr const char* kProfile = "B13EBABEBABEBABE";

// Packages found under a folder (an Xbox 360 "Content" folder, a USB stick
// dump, ...), told apart by their headers.
struct Scan {
  std::filesystem::path game;
  std::filesystem::path update;
  std::vector<std::filesystem::path> addons;
  std::vector<std::filesystem::path> saves;
  size_t other_titles = 0;   // packages of other games, ignored
  size_t files_looked_at = 0;
};
Scan ScanFolder(const std::filesystem::path& dir);

// Where the game keeps saves and add-ons.
std::filesystem::path DefaultUserRoot();

struct Plan {
  std::filesystem::path game;                  // the game package (optional when installed)
  std::filesystem::path update;                // a title update package (optional)
  std::vector<std::filesystem::path> addons;   // add-on packages (optional)
  std::vector<std::filesystem::path> saves;    // save packages (optional)
  std::filesystem::path dest;                  // the game folder (pacificrim.exe's)
  std::filesystem::path user_root;             // DefaultUserRoot() unless overridden
};

using Log = std::function<void(const std::string& line)>;
using Progress = std::function<void(double fraction, const std::string& what)>;

// Runs the plan. Every step logs a line; false with |error| set on failure.
// An existing save is moved to <user data>/backups first.
bool Run(const Plan& plan, const Log& log, const Progress& progress, std::string* error);

// A one-line description of a package for the user ("PACIFIC RIM (game)").
std::string Describe(const std::filesystem::path& package);

// The game is installed in |dest| (game/default.xex present).
bool Installed(const std::filesystem::path& dest);

}  // namespace pr::setup
