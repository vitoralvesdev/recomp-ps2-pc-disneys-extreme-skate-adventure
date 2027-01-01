#!/usr/bin/env bash
# Builds the renderer test and runs it on the connected device or emulator (adb). The game is not started.
# Needs scripts/android/build.sh to have configured build/android once.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
adb="$sdk/platform-tools/adb"
cmake --build "$root/build/android" --target DisneyVulkanTest
"$adb" push "$root/build/android/DisneyVulkanTest" /data/local/tmp/DisneyVulkanTest >/dev/null
"$adb" shell 'chmod 755 /data/local/tmp/DisneyVulkanTest && /data/local/tmp/DisneyVulkanTest'
