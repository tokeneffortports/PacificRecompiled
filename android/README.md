# Pacific Recompiled on Android (experimental)

An arm64 Android build of the same recompiled game: native code, Vulkan,
SDL3 for the window, controllers and sound. It runs at 60 fps on a Retroid
Pocket Nova (Snapdragon, Adreno 740, 1280x960 at 4:3); other arm64 devices
with Vulkan should work but have not been tried.

## Installing

1. Copy your own Pacific Rim files from the Xbox 360 to the device's storage
   or SD card: the game (`000D0000`) and any add-ons (`00000002`) or save
   (`00000001`). The simplest is the whole
   `Content/0000000000000000/584112C1` folder from the console or USB stick.
2. Copy `PacificRecompiled-android-arm64-<version>.apk` to the device and
   install it (allow installs from that file manager when Android asks).
3. Open Pacific Recompiled, press **Allow file access** (Android's "All
   files access" setting: allow it and go back), then **Add game files**,
   and pick the folder from step 1. The installer (the same code as the PC
   launcher) finds the packages, even in sub-folders, and lays them out in
   `PacificRim/` at the top of the internal storage: `game/`, and the
   add-ons and save under `user/`. Afterwards the copied packages can be
   deleted.
4. Press **Start**.

Controls: any controller works, including a handheld's built-in one. With
no controller connected, on-screen touch controls appear (Settings,
Controls, Touch controls: Automatic / On / Off); the settings page opens with
L3 + R3 on a controller.

Logs are written to `PacificRim/logs/`. If something goes wrong, press
**Save diagnostics** in the launcher and send the zip it writes there (the
app's log, the newest game logs, the renderer's log, any crash report and
the settings). Settings are saved in `PacificRim/pr_settings.cfg`.

Graphics driver: the game uses the device's own Vulkan driver. On Qualcomm
(Adreno) devices **Graphics driver** in the launcher can load a custom driver
file you choose through libadrenotools. It is off unless you choose a file,
entirely at your own risk and unsupported: the driver runs inside the app
with its file access, and problems should be checked with the system driver
before they are reported.

## Building

From WSL or Linux, with your game files in `work/` and
`generated/shader_cache.cpp` made, as for the desktop build
([docs/building.md](../docs/building.md)):

1. `android/build_sdk.sh` - the ReXGlue SDK built for Android: the SDK
   source at the commit the desktop SDK was built from (509ed5b) plus
   `thirdparty/rexglue-android.patch`, cross-compiled with the NDK and
   installed to `~/android/rexglue-android-arm64`.
2. `android/build_android.sh` - cross-compiles the game to `libmain.so`
   (code generation runs with the host linux-amd64 SDK).
3. `android/build_apk.sh` - packages and signs
   `release/PacificRecompiled-android-arm64-<version>.apk` with the Android
   build-tools (no Gradle). It uses a debug key, created on first use.

Tools: Android SDK with `ndk;29.0.14206865`, `build-tools;35.0.0`,
`platforms;android-35`, and JDK 17.

## What the port changes

- SDK (`thirdparty/rexglue-android.patch`, shared with ReCompiled Steel):
  Android start-up, fibres without ucontext, libc++ clock conversions, no
  robust mutexes, logging to logcat, the ANativeWindow surface, the
  `SDL_main` entry point, and Android branches in the build.
- Game: the renderer creates a `VK_KHR_android_surface`; everything lives in
  `/sdcard/PacificRim` instead of beside the executable; the game is a shared
  library (`libmain.so`) loaded by SDL's activity
  (`java/com/pacificrecompiled/app/PacificActivity.java`), which keeps it in
  landscape.
- Optional custom GPU driver: `libadrenotools.so`, `libhook_impl.so` and
  `libmain_hook.so` (libadrenotools, fetched by CMake) are in the APK but
  only loaded by `src/pr_gpu_driver.cpp` when the launcher passes a chosen
  driver.

Prior art: luisxl15's Skate 3 Android port showed the way and listed the
traps.
