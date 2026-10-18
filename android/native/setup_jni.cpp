// libprsetup.so - the launcher's installer (tools/launcher: stfs + install)
// for the Android launcher: finds the game, add-ons and saves in a folder the
// player picks and lays them out in /sdcard/PacificRim the way the PC
// launcher does. The launcher calls it on a background thread.
#include <jni.h>

#include <string>

#include "../../tools/launcher/install.h"

namespace {

std::string ToString(JNIEnv* env, jstring s) {
  if (s == nullptr) return {};
  const char* chars = env->GetStringUTFChars(s, nullptr);
  std::string out = chars != nullptr ? chars : "";
  if (chars != nullptr) env->ReleaseStringUTFChars(s, chars);
  return out;
}

}  // namespace

extern "C" {

// What a folder holds, one "key=value" per line: game (description, empty
// when missing), addons, saves (counts), looked (files looked at), other
// (packages of other games).
JNIEXPORT jstring JNICALL Java_com_pacificrecompiled_app_Installer_scan(JNIEnv* env, jclass,
                                                                        jstring folder) {
  const pr::setup::Scan scan = pr::setup::ScanFolder(ToString(env, folder));
  std::string out;
  out += "game=" + (scan.game.empty() ? std::string() : pr::setup::Describe(scan.game)) + "\n";
  out += "addons=" + std::to_string(scan.addons.size()) + "\n";
  out += "saves=" + std::to_string(scan.saves.size()) + "\n";
  out += "looked=" + std::to_string(scan.files_looked_at) + "\n";
  out += "other=" + std::to_string(scan.other_titles) + "\n";
  return env->NewStringUTF(out.c_str());
}

// Installs everything found in |folder| into |dest| (game/) and |user_root|
// (add-ons, saves). |listener| gets onProgress(double, String) and
// onLog(String). Returns "" on success, else the reason it stopped.
JNIEXPORT jstring JNICALL Java_com_pacificrecompiled_app_Installer_install(JNIEnv* env, jclass,
                                                                           jstring folder,
                                                                           jstring dest,
                                                                           jstring user_root,
                                                                           jobject listener) {
  const pr::setup::Scan scan = pr::setup::ScanFolder(ToString(env, folder));
  pr::setup::Plan plan;
  plan.game = scan.game;
  plan.update = scan.update;
  plan.addons = scan.addons;
  plan.saves = scan.saves;
  plan.dest = ToString(env, dest);
  plan.user_root = ToString(env, user_root);

  jclass cls = env->GetObjectClass(listener);
  jmethodID on_progress = env->GetMethodID(cls, "onProgress", "(DLjava/lang/String;)V");
  jmethodID on_log = env->GetMethodID(cls, "onLog", "(Ljava/lang/String;)V");
  auto log = [&](const std::string& line) {
    jstring text = env->NewStringUTF(line.c_str());
    env->CallVoidMethod(listener, on_log, text);
    env->DeleteLocalRef(text);
  };
  double last = -1.0;
  auto progress = [&](double fraction, const std::string& what) {
    if (fraction - last < 0.002 && fraction < 1.0) return;  // the UI needs no more
    last = fraction;
    jstring text = env->NewStringUTF(what.c_str());
    env->CallVoidMethod(listener, on_progress, fraction, text);
    env->DeleteLocalRef(text);
  };
  std::string error;
  const bool ok = pr::setup::Run(plan, log, progress, &error);
  return env->NewStringUTF(ok ? "" : (error.empty() ? "The install failed." : error.c_str()));
}

}  // extern "C"
