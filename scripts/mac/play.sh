#!/usr/bin/env bash
# Start the game built by scripts/mac/build.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

runtime="$root/runtime/DisneySkateRuntime"
[ -x "$runtime" ] || { echo "Build first: scripts/mac/build.sh <game .iso>" >&2; exit 2; }

# What the Windows launcher would set; a value already in the environment wins.
export DISNEY_RENDERER="${DISNEY_RENDERER:-software}"
export DISNEY_NATIVE_VBLANK="${DISNEY_NATIVE_VBLANK:-1}"
export DISNEY_WIDESCREEN="${DISNEY_WIDESCREEN:-1}"
export DISNEY_TEXTURES="${DISNEY_TEXTURES:-1}"
export DISNEY_IDIOMAS_DIR="${DISNEY_IDIOMAS_DIR:-$root/languages}"
export DISNEY_SAVE_ROOT="${DISNEY_SAVE_ROOT:-$root/original/extracted/mc0}"
mkdir -p "$DISNEY_SAVE_ROOT"

exec "$runtime" "$root/original/extracted/SLUS_206.07" "$@"
