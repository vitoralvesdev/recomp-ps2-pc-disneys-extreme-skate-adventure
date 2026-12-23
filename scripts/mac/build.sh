#!/usr/bin/env bash
# Build and run the port on an Apple Silicon Mac from the player's own disc image.
#
#   scripts/mac/build.sh "/path/to/Disney's Extreme Skate Adventure (USA).iso"
#   scripts/mac/play.sh
#
# Needs the Xcode command line tools and Homebrew. Everything generated from the disc stays on this machine.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

iso="${1:-}"
[ -f "$iso" ] || { echo "usage: scripts/mac/build.sh <game .iso>" >&2; exit 2; }
xcode-select -p >/dev/null 2>&1 || { echo "Install the command line tools first: xcode-select --install" >&2; exit 2; }
command -v brew >/dev/null || { echo "Install Homebrew first: https://brew.sh" >&2; exit 2; }
for package in cmake ninja pkg-config ffmpeg python; do
    brew list --versions "$package" >/dev/null 2>&1 || brew install "$package"
done

echo "== 1/5 disc tools"
cmake -S tools/aot -B build/aot-tools -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/aot-tools
cmake -S tools/PS2Recomp -B build/recompiler -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_RUNTIME=OFF
cmake --build build/recompiler --target ps2_recomp

echo "== 2/5 game files and code from the disc"
python3 scripts/Gerar-Codigo-Jogo.py --iso "$iso" --extract-to original/extracted

echo "== 3/5 audio"
python3 scripts/mac/extract_vags.py
python3 scripts/Instalar-Audios-Originais.py "$root"
if cmake -S scripts/music-recovery -B build/music-recovery -G Ninja -DCMAKE_BUILD_TYPE=Release &&
    cmake --build build/music-recovery; then
    mkdir -p build/music-recovery/output
    DISNEY_GAME_DIR="$root/original/extracted" build/music-recovery/DisneyMusicRecover "$root" \
        build/music-recovery/output >build/music-recovery/output/decoded.tsv
    python3 scripts/music-recovery/install_music.py "$root" build/music-recovery/output
else
    echo "warning: the soundtrack converter did not build; the game will run without music" >&2
fi

echo "== 4/5 game"
cmake -S . -B build/macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DDISNEY_BUILD_ORIGINAL_AOT_CANDIDATE=ON
cmake --build build/macos --target ps2EntryRunner

echo "== 5/5 done: run scripts/mac/play.sh"
