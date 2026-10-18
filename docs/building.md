# Building Pacific Recompiled from source

Nothing from the game is in this repository. The build takes **your own copy
of Pacific Rim** and produces the recompiled code and the shader cache from
it on your machine. You need the game's Xbox Live Arcade package.

Two things are generated and never checked in:

| Generated | From | By |
| --- | --- | --- |
| `generated/default/` (the game's code as C++) | `work/game/default.xex` | `rexglue codegen`, run by the build |
| `generated/shader_cache.cpp` (the game's shaders as SPIR-V) | `work/game/pac/` | `tools/shaders/build_shader_cache.py` + XenosRecomp, run by the build |

## 1. Tools

**Windows**

* Visual Studio 2022 Build Tools with the Windows SDK (headers only; the
  compiler is clang)
* LLVM / clang 18 or newer (`winget install LLVM.LLVM`)
* CMake 3.25+ and Ninja (`winget install Kitware.CMake Ninja-build.Ninja`)
* Python 3.8+ (`winget install Python.Python.3.12`)
* git

**Linux (Ubuntu 24.04 / the Steam Deck build)**

```bash
sudo apt-get install -y cmake ninja-build git python3 rsync libgtk-3-dev libvulkan-dev
# clang 20 from https://apt.llvm.org:  wget https://apt.llvm.org/llvm.sh && sudo bash llvm.sh 20
```

## 2. The ReXGlue SDK

The recompiler and runtime are the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)
(open source). Download a release zip for your platform from its GitHub
Releases page (`rexglue-sdk-<version>-win-amd64.zip` /
`-linux-amd64.zip`) and unpack it, for example to `C:\rexglue\win-amd64` or
`~/rexglue/linux-amd64`. This project was made with **0.10.0** (nightly
`0.10.0-dev.g509ed5b`); a newer 0.10.x nightly should work, anything else may
need `generated/rexglue.cmake` regenerated with `rexglue init`.

## 3. Your game files

Copy the Pacific Rim game package from your Xbox 360 to the PC (FTP from a
console running Aurora or FSD, or a PC tool that reads Xbox 360 storage such
as Party Buffalo, Xplorer360 or USBXTAFGUI). It is under
`Content\0000000000000000\584112C1\000D0000\` (one file named with 40 hex
characters). Then lay it out in `work/`:

```bash
python tools/pac/stfs_extract.py --work work <path to the game package>
```

which gives `work/game/` (with `default.xex`, `pac/`, ...). Add-ons and saves
are not needed to build; the launcher installs them for playing.

## 4. XenosRecomp (shader translator)

```bash
python tools/shaders/setup_xenosrecomp.py
```

clones [hedge-dev/XenosRecomp](https://github.com/hedge-dev/XenosRecomp) at
the pinned commit into `thirdparty/XenosRecomp` (about 250 MB with its
submodules), applies `thirdparty/XenosRecomp-pacificrim.patch` and builds it
with clang. The game build finds the executable there by itself;
`-DPR_XENOSRECOMP=<path>` points it elsewhere.

XenosRecomp runs one shader compiler per CPU core at once. On a machine with
little memory (under about 16 GB, or WSL's default 8 GB) configure the game
with `-DPR_SHADER_CPUS=3` on Linux to keep it to three cores.

Windows Defender's heuristics sometimes flag the freshly built, unsigned
`XenosRecomp.exe`. It is a false positive on a command-line tool you just
compiled from public source; restore it from quarantine or add the folder to
the exclusions, then build again.

## 5. Build

**Windows** (a "x64 Native Tools" prompt is not needed, clang finds the SDK):

```bat
cmake --preset win-amd64-release -DCMAKE_PREFIX_PATH=C:/rexglue/win-amd64
cmake --build --preset win-amd64-release
```

The first configure runs `rexglue codegen` (a few seconds) and downloads the
libraries the renderer uses (Vulkan-Headers, volk, zstd, smol-v) at pinned
commits. The first build then translates the shaders (a few minutes) and
compiles the 21,000 recompiled functions (several minutes). If a build ever
stops on a stale precompiled header right after codegen re-ran, run the build
command again.

Outputs: `out/build/win-amd64-release/pacificrim.exe` (with
`rexruntime.dll`). The launcher (setup, options, play) builds on its own,
without the SDK:

```bat
cmake -S tools/launcher -B tools/launcher/build -G Ninja
cmake --build tools/launcher/build
```

**Linux / Steam Deck**: `bash tools/build_linux.sh` does the equivalent with
the `linux-amd64-release` preset (set `REXSDK_LINUX_DIR` to the SDK folder;
the script mirrors the tree to `~/pacificrim-deck-build` because NTFS mounts
under WSL are slow) and stages a ready-to-run folder in
`release/PacificRecompiled-linux-x64/`.

**Android** (arm64, built from WSL or Linux): see
[android/README.md](../android/README.md).

## 6. Run

A built `pacificrim.exe` looks for `game/` beside itself; during development
point it at `work/` instead:

```bat
out\build\win-amd64-release\pacificrim.exe --game_data_root=work/game
```

Settings are on the in-game page (F1, or click both sticks); logs land in
the working folder.

## 7. Release packages

```bash
python tools/release/package.py
```

zips the Windows build with the launcher, the player readme and the
third-party licences into `release/PacificRecompiled-windows-x64-<version>.zip`;
on Linux `tools/build_linux.sh` leaves
`release/PacificRecompiled-linux-x64-<version>.tar.gz`. Neither contains any
game data: the launcher copies the player's own files in.

## Layout

| Folder | What |
| --- | --- |
| `src/` | the game's host side: hooks, native renderer glue, settings page, keyboard and touch input, frame-rate modes |
| `tools/replayer/` | the Vulkan renderer, compiled into the game |
| `tools/launcher/` | the launcher and setup program (STFS package reader, Windows window / Linux dialogs) |
| `tools/shaders/` | the shader cache build and the XenosRecomp fetch script |
| `tools/pac/` | the STFS extractor and the readers for Yuke's archives (BPE) |
| `tools/release/` | release packaging and the icon |
| `android/` | the Android app (Java launcher, native glue, build scripts) |
| `thirdparty/` | our patches to XenosRecomp and (for Android) the ReXGlue SDK |
