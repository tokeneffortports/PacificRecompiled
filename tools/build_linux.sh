#!/usr/bin/env bash
# Linux / Steam Deck build of Pacific Recompiled. From Ubuntu (WSL is fine):
#   bash tools/build_linux.sh
#
# Needs the ReXGlue Linux SDK (REXSDK_LINUX_DIR, default /mnt/c/rexglue/linux-amd64
# or ~/rexglue/linux-amd64), clang 20, cmake, ninja, rsync, python3 and the
# game files in work/game (docs/building.md). The tree is mirrored to the
# Linux side (NTFS mounts are slow and lose exec bits), built with the native
# renderer, and the release folder is staged in
# release/PacificRecompiled-linux-x64/ (+ .tar.gz): copy that to the Deck,
# run pacificrim-setup there, add start.sh to Steam.
#
# The shader cache: generated/shader_cache.cpp is reused when it exists (a
# Windows build made it; it is platform-neutral); otherwise build XenosRecomp
# first (python3 tools/shaders/setup_xenosrecomp.py) or set PR_XENOSRECOMP.
# PR_DEPS_DIR (optional) holds vulkanheaders-src, volk-src, zstd-src and
# smolv-src checkouts at the pinned commits, to build without downloading them.
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"
SDK_SRC="${REXSDK_LINUX_DIR:-}"
if [[ -z "$SDK_SRC" ]]; then
    for candidate in /mnt/c/rexglue/linux-amd64 "$HOME/rexglue/linux-amd64"; do
        [[ -f "$candidate/lib/cmake/rexglue/rexglueConfig.cmake" ]] && SDK_SRC="$candidate" && break
    done
fi
BUILD_ROOT="${PR_BUILD_ROOT:-$HOME/pacificrim-deck-build}"
SDK="$BUILD_ROOT/rexglue/linux-amd64"
PROJ="$BUILD_ROOT/pacificrim"
PRESET="${PR_PRESET:-linux-amd64-release}"
VERSION=$(sed -n 's/.*kVersion = "\(.*\)".*/\1/p' "$ROOT/src/pr_version.h")

if [[ -z "$SDK_SRC" || ! -f "$SDK_SRC/lib/cmake/rexglue/rexglueConfig.cmake" ]]; then
    echo "ReXGlue Linux SDK not found. Set REXSDK_LINUX_DIR to the unpacked linux-amd64 SDK." >&2
    exit 1
fi
if [[ ! -f "$ROOT/work/game/default.xex" ]]; then
    echo "Game files not found in work/game (see docs/building.md, section 3)." >&2
    exit 1
fi

echo "== [1/5] Toolchain =="
missing=""
for tool in cmake ninja clang-20 rsync python3; do
    command -v "$tool" >/dev/null 2>&1 || missing="$missing $tool"
done
if [[ -n "$missing" ]]; then
    echo "Missing tools:$missing (apt: cmake ninja-build rsync python3; clang 20 from apt.llvm.org)" >&2
    exit 1
fi
clang-20 --version | head -1

echo "== [2/5] Mirroring the SDK =="
mkdir -p "$SDK"
rsync -a --delete "$SDK_SRC/" "$SDK/"
chmod +x "$SDK"/bin/* 2>/dev/null || true  # exec bits are lost on NTFS

echo "== [3/5] Mirroring the project =="
mkdir -p "$PROJ/generated" "$PROJ/work"
cd "$ROOT"
rsync -a CMakeLists.txt CMakePresets.json pacificrim_manifest.toml pacificrim_overrides.toml switch_tables.toml LICENSE "$PROJ/"
rsync -a --delete src packaging "$PROJ/"
rsync -a --delete --exclude='build' --exclude='build-*' tools "$PROJ/"
rsync -a --delete work/game "$PROJ/work/"
rsync -a generated/rexglue.cmake "$PROJ/generated/"
[[ -f generated/shader_cache.cpp ]] && rsync -a generated/shader_cache.cpp "$PROJ/generated/"
sed -i 's/\r$//' "$PROJ"/packaging/linux/*.sh   # scripts edited on Windows may carry CRLF

CONFIG_ARGS=(-DCMAKE_PREFIX_PATH="$SDK" -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON)
if [[ -n "${PR_XENOSRECOMP:-}" ]]; then
    CONFIG_ARGS+=(-DPR_XENOSRECOMP="$PR_XENOSRECOMP" -DPR_SHADER_CPUS="${PR_SHADER_CPUS:-0}")
elif [[ -x "$ROOT/thirdparty/XenosRecomp/build/XenosRecomp/XenosRecomp" ]]; then
    CONFIG_ARGS+=(-DPR_XENOSRECOMP="$ROOT/thirdparty/XenosRecomp/build/XenosRecomp/XenosRecomp" -DPR_SHADER_CPUS="${PR_SHADER_CPUS:-0}")
fi
if [[ -n "${PR_DEPS_DIR:-}" ]]; then
    CONFIG_ARGS+=(-DFETCHCONTENT_FULLY_DISCONNECTED=ON
                  -DFETCHCONTENT_SOURCE_DIR_VULKANHEADERS="$PR_DEPS_DIR/vulkanheaders-src"
                  -DFETCHCONTENT_SOURCE_DIR_VOLK="$PR_DEPS_DIR/volk-src"
                  -DFETCHCONTENT_SOURCE_DIR_ZSTD="$PR_DEPS_DIR/zstd-src"
                  -DFETCHCONTENT_SOURCE_DIR_SMOLV="$PR_DEPS_DIR/smolv-src")
fi

echo "== [4/5] Configuring and building ($PRESET) =="
cd "$PROJ"
cmake --preset "$PRESET" "${CONFIG_ARGS[@]}"
# PCH can go stale when codegen regenerates headers on first pass; build twice.
cmake --build --preset "$PRESET" || cmake --build --preset "$PRESET"
cmake -S tools/launcher -B out/launcher -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
    -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$PROJ=. -ffile-prefix-map=$HOME=~"
cmake --build out/launcher

echo "== [5/5] Staging the release folder =="
DEST="$ROOT/release/PacificRecompiled-linux-x64"
rm -rf "$DEST"
mkdir -p "$DEST"
for f in "$PROJ/out/build/$PRESET/pacificrim" "$PROJ/out/launcher/pacificrim-setup" "$SDK/lib/librexruntime.so"; do
    [[ -f "$f" ]] || { echo "missing build output: $f" >&2; exit 1; }
    cp "$f" "$DEST/"
done
cp "$PROJ/packaging/linux/start.sh" "$DEST/start.sh"
cp "$PROJ/packaging/README.txt" "$PROJ/LICENSE" "$DEST/"
cp -r "$PROJ/packaging/licenses" "$DEST/licenses"
chmod +x "$DEST/pacificrim" "$DEST/pacificrim-setup" "$DEST/start.sh"
ARCHIVE="$DEST-$VERSION.tar.gz"
rm -f "$ARCHIVE"
# Owners blank / root, so the archive names nobody.
tar -C "$ROOT/release" --owner=0 --group=0 --numeric-owner -czf "$ARCHIVE" "PacificRecompiled-linux-x64"
echo ""
echo "DONE. Linux package: $DEST (and $ARCHIVE)."
echo "On the Steam Deck: unpack it in Desktop Mode, run pacificrim-setup, add start.sh"
echo "to Steam as a non-Steam game."
