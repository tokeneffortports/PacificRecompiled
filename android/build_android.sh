#!/usr/bin/env bash
# Builds the Android (arm64) game library, libmain.so, from WSL or Linux.
#
#   android/build_android.sh            configure (first time) + build
#
# Needs (see android/README.md):
#   ANDROID_HOME   Android SDK with ndk;29.0.14206865 (default ~/android/sdk)
#   REX_ANDROID    the ReXGlue SDK built for Android and installed
#                  (default ~/android/rexglue-android-arm64, android/build_sdk.sh)
#   REX_HOST       a host (linux-amd64) ReXGlue SDK for code generation
#                  (default: the copy tools/build_linux.sh mirrors, or
#                  /mnt/c/rexglue/linux-amd64, or ~/rexglue/linux-amd64)
#   work/game      your own game files, as for the desktop build
#   generated/shader_cache.cpp   made by the desktop build (platform-neutral)
#   PR_DEPS_DIR    optional: a folder holding vulkanheaders-src, volk-src,
#                  zstd-src, smolv-src and adrenotools-src checkouts at the
#                  pinned commits, to build without downloading them
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SRC="$(cd -- "$SCRIPT_DIR/.." && pwd)"
ANDROID_HOME="${ANDROID_HOME:-$HOME/android/sdk}"
NDK="${ANDROID_NDK:-$ANDROID_HOME/ndk/29.0.14206865}"
REX_ANDROID="${REX_ANDROID:-$HOME/android/rexglue-android-arm64}"
BUILD_ROOT="${PR_ANDROID_BUILD_ROOT:-$HOME/pacificrim-android-build}"
PROJ="$BUILD_ROOT/pacificrim"
OUT="$PROJ/out/android-arm64"

# Host code generator. NTFS loses exec bits, so use (or make) a Linux-side copy.
REX_HOST="${REX_HOST:-}"
if [[ -z "$REX_HOST" ]]; then
    for candidate in "$HOME/pacificrim-deck-build/rexglue/linux-amd64" /mnt/c/rexglue/linux-amd64 "$HOME/rexglue/linux-amd64"; do
        [[ -f "$candidate/bin/rexglue" ]] && REX_HOST="$candidate" && break
    done
fi
[[ -n "$REX_HOST" ]] || { echo "Host ReXGlue SDK not found (set REX_HOST)" >&2; exit 1; }
mkdir -p "$BUILD_ROOT/host-rexglue"
rsync -a "$REX_HOST/" "$BUILD_ROOT/host-rexglue/sdk/"
chmod +x "$BUILD_ROOT/host-rexglue/sdk/bin/"* 2>/dev/null || true
HOST_REXGLUE="$BUILD_ROOT/host-rexglue/sdk/bin/rexglue"

for f in "$NDK/build/cmake/android.toolchain.cmake" "$REX_ANDROID/lib/cmake/rexglue/rexglueConfig.cmake" \
         "$SRC/work/game/default.xex" "$SRC/generated/shader_cache.cpp"; do
    [[ -f "$f" ]] || { echo "missing: $f (see android/README.md)" >&2; exit 1; }
done

DEPS_ARGS=()
if [[ -n "${PR_DEPS_DIR:-}" ]]; then
    DEPS_ARGS=(-DFETCHCONTENT_FULLY_DISCONNECTED=ON
               -DFETCHCONTENT_SOURCE_DIR_VULKANHEADERS="$PR_DEPS_DIR/vulkanheaders-src"
               -DFETCHCONTENT_SOURCE_DIR_VOLK="$PR_DEPS_DIR/volk-src"
               -DFETCHCONTENT_SOURCE_DIR_ZSTD="$PR_DEPS_DIR/zstd-src"
               -DFETCHCONTENT_SOURCE_DIR_SMOLV="$PR_DEPS_DIR/smolv-src"
               -DFETCHCONTENT_SOURCE_DIR_ADRENOTOOLS="$PR_DEPS_DIR/adrenotools-src")
fi

echo "== Mirroring the project to $PROJ =="
mkdir -p "$PROJ/generated" "$PROJ/work"
cd "$SRC"
rsync -a CMakeLists.txt CMakePresets.json pacificrim_manifest.toml pacificrim_overrides.toml switch_tables.toml "$PROJ/"
rsync -a --delete src "$PROJ/"
rsync -a --delete --exclude='build' --exclude='build-*' tools "$PROJ/"
rsync -a --delete work/game "$PROJ/work/"
rsync -a generated/rexglue.cmake generated/shader_cache.cpp "$PROJ/generated/"

echo "== Configuring (NDK $(basename "$NDK"), android-30, arm64-v8a) =="
# No build-machine paths in the library: the SDK's headers are spelled
# relative to its folder, anything else under $HOME from ~ (CMakeLists.txt
# maps the project itself).
PREFIX_MAP="-ffile-prefix-map=$REX_ANDROID=rexglue -ffile-prefix-map=$HOME=~"
cmake -S "$PROJ" -B "$OUT" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-30 -DANDROID_STL=c++_shared \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$REX_ANDROID" \
    -DCMAKE_FIND_ROOT_PATH="$REX_ANDROID" \
    -DPR_HOST_REXGLUE="$HOST_REXGLUE" \
    "${DEPS_ARGS[@]}" \
    -DCMAKE_C_FLAGS="$PREFIX_MAP" -DCMAKE_CXX_FLAGS="$PREFIX_MAP"
# A fresh tree generates the recompiled code during that first configure;
# configure once more so the SDK's file list sees it.
cmake "$OUT" > /dev/null

echo "== Building libmain.so =="
cmake --build "$OUT" --target pacificrim -j "${JOBS:-6}"
ls -la "$OUT/libmain.so"
