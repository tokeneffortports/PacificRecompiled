<div align="center">

# Pacific Recompiled

### Pacific Rim: The Video Game (Xbox 360, 2013) running natively on Windows, Linux / Steam Deck and Android through static recompilation, with a native Vulkan renderer.

[![Latest release](https://img.shields.io/github/v/release/tokeneffortports/PacificRecompiled?style=for-the-badge&label=release&color=1c7f8a&labelColor=0a1014&cacheSeconds=300)](https://github.com/tokeneffortports/PacificRecompiled/releases/latest)
![Platforms](https://img.shields.io/badge/platforms-Windows%20x64%20%7C%20Linux%20x86__64%20%7C%20Android%20arm64-46d7e1?style=for-the-badge&labelColor=0a1014)

<sub>The original Xbox 360 game code, statically recompiled to native code with the <a href="https://github.com/rexglue/rexglue-sdk">ReXGlue SDK</a>. <b>No game files included</b>: bring your own copy of Pacific Rim from your Xbox 360.</sub>

</div>

A sister project of [ReCompiled Steel](https://github.com/tokeneffortports/ReCompiledSteel):
Yuke's made Pacific Rim on the same engine as Real Steel, so the same
renderer, settings and Android port carry over. This is an early release:
the game runs from the title screen through its missions and menus, and it
needs players to find what still looks wrong (local multiplayer has not been
tried yet).

## What you need

- **Windows** 10 or 11 (64-bit) with a Vulkan 1.3 graphics card, **or**
  64-bit Linux / a Steam Deck, **or** an arm64 Android device with Vulkan
  (tested on a Retroid Pocket Nova)
- **Your own copy of Pacific Rim** from an Xbox 360: the Xbox Live Arcade
  game, plus the add-on packs and your save if you have them

| | |
| --- | --- |
| Game | Pacific Rim, Xbox Live Arcade (Yuke's, 2013) |
| Title ID | `584112C1` |
| Game package | `000D0000` (Xbox Live Arcade) |
| Add-ons | `00000002`, optional |
| Saves | `00000001`, optional |
| `default.xex` | 6,565,888 bytes, CRC32 `6C644CA7`, SHA-256 `A499BD510901AC2E8941A0C54F6721555CF5B42C0D8A312C0B8CF5A505310682` |

The port is built from the game as released; no title update is needed.

On the console the files are under `Content\0000000000000000\584112C1\`.
Copy them off with FTP from a console running Aurora or FSD, or with a PC
tool that reads Xbox 360 storage (Party Buffalo or Xplorer360 for a hard
drive, USBXTAFGUI for a USB stick).

## Installing

1. Download **PacificRecompiled-windows-x64-….zip** from the
   [latest release](https://github.com/tokeneffortports/PacificRecompiled/releases/latest)
   and extract it anywhere you can write to.
2. Run **PacificRecompiled.exe**, press **Find my Pacific Rim files...** and
   pick the folder with your Xbox 360 files. It finds the game, add-ons and
   save by itself, puts the game in `game/` next to the program and the
   add-ons and save where the game keeps its saves.
3. Press **Play** (or start **pacificrim.exe**).

Saves are in `Documents\pacificrim`. Every launch backs them up to
`backups\` next to them (the newest five are kept).

### Linux and Steam Deck

Download **PacificRecompiled-linux-x64-….tar.gz** and extract it. On a Steam
Deck, do this in **Desktop Mode**. Run **pacificrim-setup** (it uses the
desktop's file dialogs, or the terminal), then start **start.sh**. On the
Deck, add `start.sh` with **Games > Add a Non-Steam Game to My Library** and
play it from **Game Mode**. Saves are in `~/.local/share/pacificrim`.

### Android

1. Copy your Xbox 360 files (the game and any add-ons, for example the whole
   `Content` folder from your console or USB stick) to the device's storage
   or SD card.
2. Install **PacificRecompiled-android-arm64-….apk** and open it.
3. Press **Allow file access**, then **Add game files**, and pick the folder
   you copied. The installer finds the game and add-ons by itself and puts
   them in a `PacificRim` folder.
4. Press **Start**.

A built-in controller works as-is, and touch controls appear when no
controller is connected. More in [android/README.md](android/README.md).

**Graphics driver** (Qualcomm/Adreno devices): the game uses the device's own
driver. The launcher can load a custom Vulkan driver file you choose instead,
through [libadrenotools](https://github.com/bylaws/libadrenotools). It is off
unless you pick a file, entirely at your own risk, and not supported by this
project: check any problem with the system driver before reporting it.

### Windows SmartScreen

The release is not digitally signed, so Windows may warn the first time. If
you downloaded it from this repository's releases page, choose **More info**,
then **Run anyway**.

## Features

- **No GPU emulation.** The game still builds its Xbox 360 command stream,
  and a renderer written for these games draws it directly with Vulkan,
  using the game's own shaders translated ahead of time.
- **Internal resolution** from 360p up to 5K, MSAA, FXAA or both,
  anisotropic filtering up to 16x, sharpening, v-sync on or off, HDR output
  on HDR displays
- **Any screen shape**: 16:9, 16:10, 21:9 and 4:3. The 3D view widens or
  grows taller instead of stretching.
- **Frame rate** 30, 60 or 120, with the game at its normal speed in each.
  60 is the game's own mode and the default.
- **Settings page** anywhere in the game: **F1** or both stick clicks.
  Display, Graphics, Audio and Controls; **F11** toggles fullscreen and
  **F12** saves a screenshot.
- **Options for slower devices**, all off by default: lower internal
  resolutions, half-size textures, and "keep game speed" (fewer frames
  instead of slow motion).
- **Keyboard controls** you can rebind, next to any controller; **touch
  controls** on Android you can resize and rearrange.
- **Achievements**: the main menu's ACHIEVEMENTS opens the list, and unlocks
  pop up in the game.
- **Saves** from your console load, and are backed up on every launch.
- **Android**: 60 fps on a Retroid Pocket Nova at its native 1280x960, with
  the launcher installing your files and saving a diagnostics zip when
  something goes wrong.

## Known issues

- The Xbox LIVE features (online multiplayer, leaderboards) are not
  available.
- On Android, holding the arm cannon's aim can briefly show a darker
  rectangle in the top-left of the screen.
- At 120 fps some timers that count frames run twice as fast (a few dialogs
  close sooner, the title screen's rain is thinner).
- The Linux build has not yet been tried on a Steam Deck. Reports welcome.

## Reporting problems

Open an issue with what you did, what you saw (a screenshot helps), your
platform and graphics card / device, and the log: on Windows tick **Write a
debug log** in the launcher and send `logs/pacificrim.log`; on Android press
**Save diagnostics** and attach the zip.

## Why a recompilation, and not Xenia?

Xenia emulates the Xbox 360 and runs this game with graphical problems. A
static recompilation turns the game's PowerPC code into native code once,
ahead of time, and the renderer here draws the game's own command stream
with Vulkan instead of emulating the Xbox GPU. The result runs at full speed
on a handheld, and every fix is a fix in this one port.

## Building it yourself

See [docs/building.md](docs/building.md). Nothing from the game is in this
repository: the build takes your own copy of the game and produces the
recompiled code and the shader cache from it on your machine.

## Credits

- **Pacific Rim: The Video Game** (2013) by **Yuke's Co., Ltd.** for Xbox
  Live Arcade. Pacific Rim is a trademark and copyright of Legendary Pictures
  and Warner Bros. Entertainment. This is an unofficial fan project, not
  affiliated with or endorsed by Yuke's, Legendary, Warner Bros. or
  Microsoft, and it contains none of their files.
- **[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)** by tomcl7 and
  contributors: the static recompiler and the runtime the game runs on, which
  build on **[Xenia](https://github.com/xenia-project/xenia)**,
  **[XenonRecomp](https://github.com/hedge-dev/XenonRecomp)** and rexdex's
  recompiler work.
- **[XenosRecomp](https://github.com/hedge-dev/XenosRecomp)** by hedge-dev, the
  Xbox 360 shader translator (used with `thirdparty/XenosRecomp-pacificrim.patch`),
  and **[Unleashed Recompiled](https://github.com/hedge-dev/UnleashedRecomp)**,
  which showed how a recompiled port should work.
- **[Skate 3 Android port](https://github.com/luisxl15/SKATE-3-ANDROID-PORT)** by
  luisxl15, whose notes on Android guided ours.
- Libraries, all downloaded by the build or part of the SDK (none are kept in
  this repository): [volk](https://github.com/zeux/volk), [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers),
  [zstd](https://github.com/facebook/zstd), [smol-v](https://github.com/aras-p/smol-v),
  [libadrenotools](https://github.com/bylaws/libadrenotools) (Android),
  and through the SDK [Dear ImGui](https://github.com/ocornut/imgui), [SDL3](https://github.com/libsdl-org/SDL),
  FFmpeg and more. Every one, with its
  licence, is in [packaging/licenses](packaging/licenses/THIRD-PARTY-LICENSES.txt).
- The engineering was done with **Claude** (Anthropic), through Claude Code.

## License

GPL-3.0 ([LICENSE](LICENSE)). The third-party pieces keep their own licences.
Nothing here grants any right to the game itself.
