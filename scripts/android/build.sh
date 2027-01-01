#!/usr/bin/env bash
# Build the Android APK (arm64-v8a) on a Mac or Linux computer.
#
#   scripts/android/build.sh
#     dist/android/DisneySkate-<version>-android-arm64.apk
#
# The .apk itself is the release asset RecompLauncher installs on Android. Updates only install over the same
# signing key: set DISNEY_ANDROID_KEYSTORE, DISNEY_ANDROID_KEYSTORE_PASS and DISNEY_ANDROID_KEY_ALIAS for a
# release. Without them the APK carries the Android debug key, good for your own device only.
#
# The game code must have been generated from your own disc first (scripts/Gerar-Codigo-Jogo.py, or
# scripts/mac/build.sh). Needs cmake, ninja, a JDK and the Android SDK with an NDK, build-tools 35+
# and a platform. The APK carries no file from the disc: the app asks for the ISO on the first start.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

for generated in src/generated-ghidra src/recovered src/host/recovered_functions.cpp \
    native/original/vu/generated native/original/iop/generated build/guest-batches; do
    [ -e "$generated" ] || { echo "Missing $generated: generate the game code from your disc first." >&2; exit 2; }
done

sdk="${ANDROID_HOME:-$HOME/Library/Android/sdk}"
[ -d "$sdk" ] || { echo "Android SDK not found: set ANDROID_HOME." >&2; exit 2; }
newest() { ls -1 "$1" 2>/dev/null | sort -V | tail -1; }
ndk="${ANDROID_NDK_HOME:-$sdk/ndk/$(newest "$sdk/ndk")}"
tools="$sdk/build-tools/$(newest "$sdk/build-tools")"
platform="$sdk/platforms/$(newest "$sdk/platforms")/android.jar"
for needed in "$ndk/build/cmake/android.toolchain.cmake" "$tools/aapt2" "$tools/zipalign" "$platform"; do
    [ -e "$needed" ] || { echo "Missing $needed in the Android SDK." >&2; exit 2; }
done

# Reuse sources already on this computer instead of downloading them again.
local_sources=()
for name in disney_glslang disney_spirv_cross raylib sse2neon disney_rcheevos; do
    source="${DISNEY_DEPS_DIR:-$root/build/macos/_deps}/$name-src"
    [ -d "$source" ] && local_sources+=("-DFETCHCONTENT_SOURCE_DIR_$(echo "$name" | tr a-z A-Z)=$source")
done

# The videos: the same minimal static FFmpeg as the Mac app.
ffmpeg="$root/build/ffmpeg-android/prefix"
[ -f "$ffmpeg/lib/libavcodec.a" ] || ANDROID_NDK_HOME="$ndk" scripts/android/ffmpeg.sh
export PKG_CONFIG_LIBDIR="$ffmpeg/lib/pkgconfig"

cmake -S . -B build/android -G Ninja -DPS2X_ENABLE_FFMPEG=ON -DCMAKE_FIND_ROOT_PATH="$ffmpeg" ${local_sources[@]+"${local_sources[@]}"} -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
    -DDISNEY_BUILD_ORIGINAL_AOT_CANDIDATE=ON
cmake --build build/android --target ps2EntryRunner DisneyImport

library="$(find build/android -name libDisneySkateRuntime.so -print -quit)"
[ -n "$library" ] || library="$(find runtime -name libDisneySkateRuntime.so -print -quit)"
[ -n "$library" ] || { echo "libDisneySkateRuntime.so was not produced." >&2; exit 1; }

out="$root/dist/android"
rm -rf "$out"
mkdir -p "$out/apk/lib/arm64-v8a"
cp "$library" "$(find build/android -name libDisneyImport.so -print -quit)" "$out/apk/lib/arm64-v8a/"
"$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip "$out"/apk/lib/arm64-v8a/*.so

# The setup screen, the only Java code.
mkdir -p "$out/classes" "$out/assets"
javac -source 8 -target 8 -Xlint:-options -encoding utf-8 -classpath "$platform" -d "$out/classes" \
    src/platform/android/java/rec/highsky/disneyskate/*.java
"$tools/d8" --min-api 28 --lib "$platform" --output "$out/apk" $(find "$out/classes" -name '*.class')
cp -R languages "$out/assets/languages"
cp "$ffmpeg/COPYING.LGPLv2.1" "$out/assets/FFmpeg-COPYING.LGPLv2.1"
# The launcher mods (the authoring tools and notes stay out).
for mod in disneys-extreme-skate-adventure-cj-skater disneys-extreme-skate-adventure-dante-skater; do
    mkdir -p "$out/assets/mods"
    cp -R "mods/$mod" "$out/assets/mods/$mod"
    rm -rf "$out/assets/mods/$mod/ferramentas" "$out/assets/mods/$mod/LEIA-ME.md"
    find "$out/assets/mods/$mod" -name '.DS_Store' -delete
done

version="$(sed -nE 's/.*VERSION_STRING_UTF8 +"([0-9.]+)".*/\1/p' src/launcher/version.h)"
# 0.10.3 is 1003: Android only updates to a higher number.
IFS=. read -r major minor patch <<< "$version"
version_code=$((10#$major * 10000 + 10#$minor * 100 + 10#$patch))
apk="$out/DisneySkate-$version-android-arm64.apk"
python3 src/platform/android/make_icon.py src/launcher/logo.ico "$out/res"
cp -R src/platform/android/res/. "$out/res/"
"$tools/aapt2" compile --dir "$out/res" -o "$out/res.zip"
"$tools/aapt2" link -o "$out/unaligned.apk" "$out/res.zip" --manifest src/platform/android/AndroidManifest.xml -I "$platform" -A "$out/assets" \
    --min-sdk-version 28 --target-sdk-version 34 --version-code "$version_code" --version-name "$version"
(cd "$out/apk" && zip -q -r ../unaligned.apk lib classes.dex)
"$tools/zipalign" -f -P 16 4 "$out/unaligned.apk" "$apk"

if [ -n "${DISNEY_ANDROID_KEYSTORE:-}" ]; then
    : "${DISNEY_ANDROID_KEYSTORE_PASS:?set the keystore password}" "${DISNEY_ANDROID_KEY_ALIAS:?set the key alias}"
    "$tools/apksigner" sign --ks "$DISNEY_ANDROID_KEYSTORE" --ks-pass env:DISNEY_ANDROID_KEYSTORE_PASS \
        --ks-key-alias "$DISNEY_ANDROID_KEY_ALIAS" "$apk"
else
    # The usual Android debug key.
    keystore="$HOME/.android/debug.keystore"
    if [ ! -f "$keystore" ]; then
        mkdir -p "$(dirname "$keystore")"
        keytool -genkeypair -keystore "$keystore" -storepass android -keypass android -alias androiddebugkey \
            -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
    fi
    "$tools/apksigner" sign --ks "$keystore" --ks-pass pass:android "$apk"
    echo "signed with the debug key: not for a release"
fi
rm -rf "$out/apk" "$out/classes" "$out/assets" "$out/res" "$out/res.zip" "$out/unaligned.apk"
echo "done: $apk"
