#!/usr/bin/env bash
# Build the runtime that goes inside the Mac app, so that players need nothing but their disc: no Xcode, no
# Homebrew. The counterpart of the prebuilt runtime in the Windows package. Run scripts/mac/build.sh <iso>
# once before, which generates the game code from the disc.
#
#   scripts/mac/dist.sh          into build/macos-dist/runtime
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
[ -d src/generated-ghidra ] || { echo "Build from the disc first: scripts/mac/build.sh <game .iso>" >&2; exit 2; }

[ -f build/ffmpeg-mac/prefix/lib/libavcodec.a ] || scripts/mac/ffmpeg.sh

# Only the FFmpeg built above: pkg-config must not find the Homebrew one.
export PKG_CONFIG_LIBDIR="$root/build/ffmpeg-mac/prefix/lib/pkgconfig"
unset PKG_CONFIG_PATH
export MACOSX_DEPLOYMENT_TARGET=14.0

# Reuse the dependencies already downloaded by the developer build.
reuse=()
for dependency in raylib sse2neon disney_glslang disney_spirv_cross disney_rcheevos; do
    source="$root/build/macos/_deps/$dependency-src"
    [ -d "$source" ] && reuse+=("-DFETCHCONTENT_SOURCE_DIR_$(echo "$dependency" | tr '[:lower:]' '[:upper:]')=$source")
done

cmake -S . -B build/macos-dist -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
    -DDISNEY_BUILD_ORIGINAL_AOT_CANDIDATE=ON -Ddisney_runtime_output_dir="$root/build/macos-dist/runtime" \
    ${reuse[@]+"${reuse[@]}"}
cmake --build build/macos-dist --target ps2EntryRunner

cmake -S scripts/music-recovery -B build/macos-dist/music-recovery -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0
cmake --build build/macos-dist/music-recovery

# A library from outside the system would be missing on the player's Mac.
for binary in build/macos-dist/runtime/DisneySkateRuntime build/macos-dist/music-recovery/DisneyMusicRecover; do
    if otool -L "$binary" | tail -n +2 | grep -Ev '^[[:space:]]+(/usr/lib/|/System/)'; then
        echo "error: $binary depends on the libraries above" >&2
        exit 1
    fi
done
