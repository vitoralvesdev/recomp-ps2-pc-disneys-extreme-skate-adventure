#!/usr/bin/env bash
# Build the Mac launcher and its installer. They carry the port and, as on Windows, the mod files;
# no file from the game disc is included.
#
#   scripts/mac/package.sh
#     dist/mac/DisneySkateSetup.pkg   installer: puts the launcher in /Applications
#     dist/mac/DisneySkate.dmg        the same launcher, to drag into Applications
#     dist/mac/DisneySkate-<version>-macos-arm64.zip    the same launcher, for RecompLauncher
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

version="$(sed -nE 's/.*VERSION_STRING_UTF8 +"([0-9.]+)".*/\1/p' src/launcher/version.h)"
out="$root/dist/mac"
name="Disney's Extreme Skate Adventure"
app="$out/image/$name.app"
rm -rf "$out"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$out/icon.iconset" "$out/pkgroot"

swiftc -parse-as-library -O -target arm64-apple-macos14.0 \
    src/platform/macos/launcher/*.swift -o "$app/Contents/MacOS/DisneyLauncher"

sips -s format png src/launcher/logo.ico --out "$out/logo.png" >/dev/null
for size in 16 32 128 256 512; do
    sips -z $size $size "$out/logo.png" --out "$out/icon.iconset/icon_${size}x${size}.png" >/dev/null
    sips -z $((size * 2)) $((size * 2)) "$out/logo.png" --out "$out/icon.iconset/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$out/icon.iconset" -o "$app/Contents/Resources/AppIcon.icns"
cp docs/capa-jogo.png "$app/Contents/Resources/capa-jogo.png"
cp "docs/releases/$version.md" "$app/Contents/Resources/releases.md"
# Lets the launcher tell that the installed copy of the sources is from another build.
git rev-parse HEAD >"$app/Contents/Resources/source-commit"

cat >"$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key><string>DisneyLauncher</string>
    <key>CFBundleIdentifier</key><string>rec.highsky.disneyskate.launcher</string>
    <key>CFBundleName</key><string>$name</string>
    <key>CFBundleIconFile</key><string>AppIcon</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>LSMinimumSystemVersion</key><string>14.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

# The port's sources, as tracked by git, with the mods. tools/ only contributes what runs on the Mac.
{
    git ls-files -- . ':!tools' ':!docs' ':!publicacao'
    git ls-files -- tools/PS2Recomp tools/aot
} >"$out/sources.txt"
COPYFILE_DISABLE=1 tar -czf "$app/Contents/Resources/source.tar.gz" -T "$out/sources.txt"

codesign --force --deep --sign - "$app"

# Installer. Not relocatable, so that it always installs into /Applications.
cp -R "$app" "$out/pkgroot/"
pkgbuild --analyze --root "$out/pkgroot" "$out/component.plist" >/dev/null
plutil -replace 0.BundleIsRelocatable -bool NO "$out/component.plist"
pkgbuild --root "$out/pkgroot" --component-plist "$out/component.plist" --install-location /Applications \
    --identifier rec.highsky.disneyskate.launcher --version "$version" "$out/DisneySkateSetup.pkg" >/dev/null

ln -s /Applications "$out/image/Applications"
hdiutil create -volname "Disney Skate" -srcfolder "$out/image" -ov -format UDZO "$out/DisneySkate.dmg" >/dev/null
rm -rf "$out/pkgroot" "$out/icon.iconset" "$out/component.plist" "$out/logo.png"
# RecompLauncher (recomplauncher.com): the app at the top of a zip, with recomplauncher.json beside it.
zip="$out/DisneySkate-$version-macos-arm64.zip"
mkdir -p "$out/recomp"
ditto "$app" "$out/recomp/$name.app"
cp recomplauncher.json "$out/recomp/"
ditto -c -k --norsrc --noextattr "$out/recomp" "$zip"
rm -rf "$out/recomp"
echo "created $out/DisneySkateSetup.pkg, $out/DisneySkate.dmg and $zip"
