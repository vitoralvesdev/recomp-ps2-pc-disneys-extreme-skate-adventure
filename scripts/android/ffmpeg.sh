#!/usr/bin/env bash
# Static, LGPL, minimal FFmpeg for the Android APK: only what the game's videos need (MPEG-2), as on the Mac
# (scripts/mac/ffmpeg.sh).
#
#   scripts/android/ffmpeg.sh        builds into build/ffmpeg-android/prefix
#
# FFMPEG_ARCHIVE points to an already downloaded ffmpeg-7.1.1.tar.xz; otherwise the Mac build's copy is used, and only
# without one is it downloaded from ffmpeg.org.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
version=7.1.1
sha256=733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
work="$root/build/ffmpeg-android"
archive="${FFMPEG_ARCHIVE:-$root/build/ffmpeg-mac/dl/ffmpeg-$version.tar.xz}"
if [ ! -f "$archive" ]; then
    archive="$work/dl/ffmpeg-$version.tar.xz"
    mkdir -p "$work/dl"
    [ -f "$archive" ] || curl -fL -o "$archive" "https://ffmpeg.org/releases/ffmpeg-$version.tar.xz"
fi
echo "$sha256  $archive" | shasum -a 256 -c - >/dev/null

sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
ndk="${ANDROID_NDK_HOME:-$(ls -d "$sdk"/ndk/* | sort -V | tail -1)}"
toolchain="$(ls -d "$ndk"/toolchains/llvm/prebuilt/* | head -1)"
jobs="$(sysctl -n hw.ncpu 2>/dev/null || nproc)"

rm -rf "$work/ffmpeg-$version" "$work/prefix"
mkdir -p "$work"
tar -xf "$archive" -C "$work"
cd "$work/ffmpeg-$version"
./configure --prefix="$work/prefix" --enable-static --disable-shared --disable-programs --disable-doc \
    --disable-network --disable-autodetect --disable-everything --disable-avdevice --disable-avfilter \
    --enable-decoder=mpeg2video --enable-parser=mpegvideo \
    --enable-cross-compile --target-os=android --arch=aarch64 --enable-pic \
    --cc="$toolchain/bin/aarch64-linux-android28-clang" --cxx="$toolchain/bin/aarch64-linux-android28-clang++" \
    --ar="$toolchain/bin/llvm-ar" --nm="$toolchain/bin/llvm-nm" --ranlib="$toolchain/bin/llvm-ranlib" \
    --strip="$toolchain/bin/llvm-strip" >"$work/configure.log"
make -j"$jobs" >"$work/make.log" 2>&1
make install >>"$work/make.log" 2>&1
cp COPYING.LGPLv2.1 "$work/prefix/"
echo "done: $work/prefix"
