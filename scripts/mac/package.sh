#!/usr/bin/env bash
# Build the Mac launcher and put it in a .dmg. The image carries only the port: no file from the disc,
# and none of the mod files that come from other games.
#
#   scripts/mac/package.sh        -> dist/mac/DisneySkate.dmg
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

out="$root/dist/mac"
app="$out/image/Disney's Extreme Skate Adventure.app"
rm -rf "$out"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"

swiftc -parse-as-library -O -target arm64-apple-macos13.0 \
    src/platform/macos/launcher/DisneyLauncher.swift -o "$app/Contents/MacOS/DisneyLauncher"

cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>DisneyLauncher</string>
    <key>CFBundleIdentifier</key><string>rec.highsky.disneyskate.launcher</string>
    <key>CFBundleName</key><string>Disney's Extreme Skate Adventure</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>0.7.0</string>
    <key>LSMinimumSystemVersion</key><string>13.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

# The port's sources, as tracked by git. tools/ only contributes what runs on the Mac.
{
    git ls-files -- . ':!tools' ':!docs' ':!publicacao' \
        ':!mods/*/models' ':!mods/*/musica' ':!mods/*/video' ':!mods/*/vozes' ':!mods/*/foto*'
    git ls-files -- tools/PS2Recomp tools/aot
} >"$out/sources.txt"
tar -czf "$app/Contents/Resources/source.tar.gz" -T "$out/sources.txt"

codesign --force --deep --sign - "$app"
ln -s /Applications "$out/image/Applications"
hdiutil create -volname "Disney Skate" -srcfolder "$out/image" -ov -format UDZO "$out/DisneySkate.dmg"
echo "created $out/DisneySkate.dmg"
