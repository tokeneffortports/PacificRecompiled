// pacificrim - stand-ins for Real Steel features the shared overlay still
// mentions (online play, mods, the robot lab). Pacific Rim has none of them
// yet: they report nothing, so their panels never open.
#include "pr_mods_pack.h"
#include "pr_netplay.h"
#include "pr_online.h"
#include "pr_robots.h"

namespace pr::netplay {
std::string LobbyStatus() { return std::string(); }
std::string ModsNotice() { return std::string(); }
uint16_t ServicePort() { return 0; }
}  // namespace pr::netplay

namespace pr::online {
bool Enabled() { return false; }
uint64_t SigninPolls() { return 0; }
}  // namespace pr::online

namespace pr::mods {
std::vector<std::string> Notices() { return {}; }
}  // namespace pr::mods

namespace pr::robots {
const std::vector<LabFeel>& LabFeels() {
  static const std::vector<LabFeel> none;
  return none;
}
std::vector<LabRobot> LabRobots() { return {}; }
void LabSet(int, int, int) {}
void LabClear(int, int) {}
void LabReset(int) {}
std::string LabSave(int) { return std::string(); }
const char* LabFigureName(int) { return ""; }
}  // namespace pr::robots
