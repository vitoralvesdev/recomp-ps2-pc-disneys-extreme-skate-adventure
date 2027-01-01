#!/usr/bin/env bash
# Developer shortcut: the app prepares the game data itself from the ISO. This installs the APK on the connected
# device (or emulator) and copies the files already extracted on this computer, to skip that step.
#
#   scripts/android/install.sh          APK and game files (about 3.2 GB)
#   scripts/android/install.sh --apk    APK only, to update the app
#
# Logs: adb logcat -s ps2x raylib
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

adb="${ANDROID_HOME:-$HOME/Library/Android/sdk}/platform-tools/adb"
[ -x "$adb" ] || adb="$(command -v adb)" || { echo "adb not found: set ANDROID_HOME." >&2; exit 2; }
apk="$(ls -1 dist/android/DisneySkate-*-android-arm64.apk 2>/dev/null | sort -V | tail -1)"
[ -f "$apk" ] || { echo "Missing $apk: run scripts/android/build.sh first." >&2; exit 2; }

"$adb" install -r "$apk"
[ "${1:-}" = "--apk" ] && exit 0

[ -f original/extracted/SLUS_206.07 ] || { echo "Missing original/extracted (files of your disc)." >&2; exit 2; }
data=/sdcard/Android/data/rec.highsky.disneyskate/files
"$adb" shell mkdir -p "$data/original" "$data/assets/native"
"$adb" push original/extracted "$data/original/"
[ -d assets/native/audio ] && "$adb" push assets/native/audio "$data/assets/native/"
"$adb" push languages "$data/"
echo "done: open the game on the device"
