// Linux / Steam Deck front end of the setup half: pacificrim-setup. Uses KDE's
// kdialog (the Deck's desktop mode) or zenity when a display is there, the
// terminal otherwise. Puts the player's own Pacific Rim files where the game
// looks for them (install.h), then the game is started with start.sh.
//
//   pacificrim-setup                      dialogs / terminal
//   pacificrim-setup --install <folder>   no questions; launcher_install.log
//                                         beside the program holds the result
#include "install.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using namespace pr::setup;

constexpr const char* kTitle = "Pacific Recompiled setup";

enum class Tool { kNone, kKdialog, kZenity };

fs::path ProgramDir() {
  char buf[PATH_MAX];
  const ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return fs::current_path();
  buf[n] = 0;
  return fs::path(buf).parent_path();
}

Tool FindTool() {
  if (std::getenv("DISPLAY") == nullptr && std::getenv("WAYLAND_DISPLAY") == nullptr) return Tool::kNone;
  if (std::system("command -v kdialog >/dev/null 2>&1") == 0) return Tool::kKdialog;
  if (std::system("command -v zenity >/dev/null 2>&1") == 0) return Tool::kZenity;
  return Tool::kNone;
}

std::string Quote(const std::string& s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') out += "'\\''";
    else out.push_back(c);
  }
  return out + "'";
}

// Runs a dialog command; its stdout (trimmed), |ok| from the exit status.
std::string Capture(const std::string& command, bool* ok) {
  std::string out;
  FILE* p = popen(command.c_str(), "r");
  if (p == nullptr) {
    *ok = false;
    return out;
  }
  char buf[4096];
  while (std::fgets(buf, sizeof(buf), p) != nullptr) out += buf;
  *ok = pclose(p) == 0;
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
  return out;
}

void Message(Tool tool, const std::string& text, bool error = false) {
  if (tool == Tool::kKdialog) {
    std::system(((error ? "kdialog --error " : "kdialog --msgbox ") + Quote(text) + " --title " + Quote(kTitle)).c_str());
  } else if (tool == Tool::kZenity) {
    std::system(((error ? "zenity --error --text=" : "zenity --info --text=") + Quote(text) +
                 " --title=" + Quote(kTitle) + " --width=420")
                    .c_str());
  } else {
    std::printf("%s\n", text.c_str());
  }
}

bool Question(Tool tool, const std::string& text) {
  if (tool == Tool::kKdialog) return std::system(("kdialog --yesno " + Quote(text) + " --title " + Quote(kTitle)).c_str()) == 0;
  if (tool == Tool::kZenity) return std::system(("zenity --question --text=" + Quote(text) + " --width=420").c_str()) == 0;
  std::printf("%s [y/N] ", text.c_str());
  std::fflush(stdout);
  std::string line;
  std::getline(std::cin, line);
  return !line.empty() && (line[0] == 'y' || line[0] == 'Y');
}

std::string PickFolder(Tool tool, const std::string& start) {
  if (tool == Tool::kNone) {
    std::printf("Folder holding your Pacific Rim files (empty = quit): ");
    std::fflush(stdout);
    std::string line;
    std::getline(std::cin, line);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) line.pop_back();
    return line;
  }
  bool ok = false;
  std::string cmd;
  if (tool == Tool::kKdialog) {
    cmd = "kdialog --getexistingdirectory " + Quote(start) + " --title " + Quote("Folder holding your Pacific Rim files");
  } else {
    cmd = "zenity --file-selection --directory --title=" + Quote("Folder holding your Pacific Rim files") +
          " --filename=" + Quote(start + "/");
  }
  const std::string picked = Capture(cmd, &ok);
  return ok ? picked : std::string();
}

// The plan for everything found in |from|: the game package when there is
// one (or the game is already installed), add-ons and saves.
bool MakePlan(const fs::path& from, const fs::path& dest, Plan* plan, std::string* error) {
  const Scan scan = ScanFolder(from);
  *plan = Plan();
  plan->dest = dest;
  plan->game = scan.game;
  plan->update = scan.update;
  plan->addons = scan.addons;
  plan->saves = scan.saves;
  if (plan->game.empty() && !Installed(dest)) {
    *error = "No Pacific Rim game package found in " + from.string() + " (" +
             std::to_string(scan.files_looked_at) + " file(s) looked at" +
             (scan.other_titles ? ", " + std::to_string(scan.other_titles) + " of other games" : "") +
             ").\nOn the console the files are under Content/0000000000000000/584112C1/.";
    return false;
  }
  if (plan->game.empty() && plan->addons.empty() && plan->saves.empty()) {
    *error = "Nothing to install was found in " + from.string() + ".";
    return false;
  }
  return true;
}

int Interactive(Tool tool, const fs::path& dir) {
  Message(tool,
          "This copies your own Pacific Rim files from your Xbox 360 into the game folder.\n\n"
          "On the console they are under Content/0000000000000000/584112C1/\n"
          "(000D0000 = the game, 00000002 = add-ons, 00000001 = saves).\n\n"
          "Next: pick the folder you copied them to (everything in it is found automatically).");
  const std::string home = std::getenv("HOME") ? std::getenv("HOME") : ".";
  Plan plan;
  std::string error;
  for (;;) {
    const std::string folder = PickFolder(tool, home);
    if (folder.empty()) return 1;
    if (MakePlan(folder, dir, &plan, &error)) break;
    if (!Question(tool, error + "\n\nPick another folder?")) return 1;
  }
  std::string summary = "Game: " + (plan.game.empty() ? std::string("already installed") : Describe(plan.game)) +
                        "\nAdd-ons: " + std::to_string(plan.addons.size()) + " package(s)\nSaves: " +
                        std::to_string(plan.saves.size()) + " package(s)\n\nInstall into " + dir.string() +
                        "\n(saves and add-ons go to " + DefaultUserRoot().string() + ") ?";
  if (!Question(tool, summary)) return 1;

  FILE* bar = nullptr;
  if (tool == Tool::kZenity) {
    bar = popen("zenity --progress --auto-close --no-cancel --title='Pacific Recompiled setup' --text='Copying...' --width=420", "w");
  }
  std::string log;
  const bool ok = Run(
      plan,
      [&](const std::string& line) {
        log += line + "\n";
        std::printf("%s\n", line.c_str());
      },
      [&](double fraction, const std::string& what) {
        if (bar != nullptr) {
          std::fprintf(bar, "%d\n# %s\n", int(fraction * 100.0), what.c_str());
          std::fflush(bar);
        }
      },
      &error);
  if (bar != nullptr) {
    std::fprintf(bar, "100\n");
    pclose(bar);
  }
  if (!ok) {
    Message(tool, "Setup failed:\n" + error, true);
    return 1;
  }
  Message(tool, "Done.\n\n" + log + "\nStart the game with start.sh (add it to Steam as a non-Steam game).");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path dir = ProgramDir();
  fs::path install_from;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--install" && i + 1 < argc) {
      install_from = argv[++i];
    } else if (a == "--help" || a == "-h") {
      std::printf("pacificrim-setup [--install <folder>]\n"
                  "Copies your own Pacific Rim files into the game folder. Without arguments it asks.\n");
      return 0;
    } else {
      std::printf("unknown argument: %s\n", a.c_str());
      return 2;
    }
  }
  if (!install_from.empty()) {
    std::ofstream out(dir / "launcher_install.log", std::ios::trunc);
    Plan plan;
    std::string error;
    bool ok = MakePlan(install_from, dir, &plan, &error);
    if (ok) {
      ok = Run(plan, [&out](const std::string& line) { out << line << '\n'; std::printf("%s\n", line.c_str()); },
               Progress(), &error);
    }
    if (!ok) {
      out << "Failed: " << error << '\n';
      std::printf("Failed: %s\n", error.c_str());
    }
    return ok ? 0 : 1;
  }
  return Interactive(FindTool(), dir);
}
