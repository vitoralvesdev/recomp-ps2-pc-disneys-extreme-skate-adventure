#!/usr/bin/env bash
# Static, LGPL, minimal FFmpeg for the distributed Mac app: only what the game's videos need (MPEG-2), for
# macOS 14 and newer. The Homebrew build cannot be shipped: it is GPL and only runs on the system it was made for.
#
#   scripts/mac/ffmpeg.sh        builds into build/ffmpeg-mac/prefix
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
version=7.1.1
sha256=733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
work="$root/build/ffmpeg-mac"
archive="$work/dl/ffmpeg-$version.tar.xz"
mkdir -p "$work/dl"
[ -f "$archive" ] || curl -fL -o "$archive" "https://ffmpeg.org/releases/ffmpeg-$version.tar.xz"
echo "$sha256  $archive" | shasum -a 256 -c - >/dev/null
rm -rf "$work/ffmpeg-$version" "$work/prefix"
tar -xf "$archive" -C "$work"
cd "$work/ffmpeg-$version"
./configure --prefix="$work/prefix" --enable-static --disable-shared --disable-programs --disable-doc \
    --disable-network --disable-autodetect --disable-everything --disable-avdevice --disable-avfilter \
    --enable-decoder=mpeg2video --enable-parser=mpegvideo \
    --extra-cflags=-mmacosx-version-min=14.0 --extra-ldflags=-mmacosx-version-min=14.0 >"$work/configure.log"
make -j"$(sysctl -n hw.ncpu)" >"$work/make.log" 2>&1
make install >>"$work/make.log" 2>&1
cp COPYING.LGPLv2.1 "$work/prefix/"
