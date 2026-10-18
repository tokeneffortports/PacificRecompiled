# Pacific Recompiled 0.1.0

The first release: Pacific Rim: The Video Game (Xbox 360, 2013) as a native
program for **Windows**, **Linux / Steam Deck** and **Android** (arm64). It
contains no game data. The launcher copies your own copy of the game from
files you took off your Xbox 360.

This is an early release of a sister project of ReCompiled Steel: the game
runs from the title screen through its missions and menus, and it needs
players to report what still looks wrong.

## What's in it

- **The whole game, recompiled**: missions, customisation, add-ons,
  achievements and saves (saves from a console load).
- **A native Vulkan renderer** in place of the Xbox GPU:
  - internal resolution from 360p up to 5K, MSAA, FXAA or both, anisotropic
    filtering up to 16x, sharpening;
  - v-sync on or off, and HDR output on HDR displays;
  - any screen shape (16:9, 16:10, 21:9, 4:3), the 3D view widened instead
    of stretched.
- **Frame rate 30, 60 or 120** with the game at its normal speed in each
  (60 is the game's own mode and the default).
- **Settings page** anywhere in the game: F1 or both stick clicks. F11
  toggles fullscreen, F12 saves a screenshot.
- **Controls**: rebindable keyboard controls next to any controller; on
  Android, touch controls you can resize and rearrange.
- **Achievements**: the list in the main menu, and unlock pop-ups.
- **Android**: 60 fps on a Retroid Pocket Nova; the launcher installs your
  files and saves a diagnostics zip when something goes wrong.

## Known issues

- No Xbox LIVE features (online multiplayer, leaderboards).
- On Android, holding the arm cannon's aim can briefly show a darker
  rectangle in the top-left of the screen.
- At 120 fps some timers that count frames run twice as fast.
- The Linux build has not been tried on a Steam Deck yet.

## Downloads

| File | For | SHA-256 |
| --- | --- | --- |
| `PacificRecompiled-windows-x64-0.1.0.zip` | Windows 10/11, 64-bit | `f4d67a562067d3cb46c134840ae11c82e1ae6699e2209c6be45f4700ed9b23c8` |
| `PacificRecompiled-linux-x64-0.1.0.tar.gz` | Linux x86_64 / Steam Deck | `75e8d31c03f23fe890e276b2b34032b7b61a343b14afbdd387bc0490d9e7f55c` |
| `PacificRecompiled-android-arm64-0.1.0.apk` | Android arm64 | `967b278ac7157a0bee39b9dc718221ec533888d1f0540dba14c01a54045b9d4c` |

**Windows**: extract the zip, run `PacificRecompiled.exe`, press **Find my
Pacific Rim files...**, then **Play**. **Linux / Steam Deck**: extract, run
`pacificrim-setup`, then `start.sh`. **Android**: install the APK, **Allow
file access**, **Add game files**, **Start**. Details in the README.
