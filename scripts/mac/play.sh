#!/usr/bin/env bash
# Start the game built by scripts/mac/build.sh. Settings come from the launcher's config.ini
# (~/Library/Application Support/HighSky/DisneySkate/launcher); variables already set win.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"

runtime="$root/runtime/DisneySkateRuntime"
[ -x "$runtime" ] || { echo "Build first: scripts/mac/build.sh <game .iso>" >&2; exit 2; }

# Performance report ([frame-pacing] and [gs-metal] lines), also kept in build/mac-perf.log.
export DISNEY_FRAME_PACING="${DISNEY_FRAME_PACING:-1}"
mkdir -p "$root/build"
exec "$runtime" "$root/original/extracted/SLUS_206.07" "$@" 2> >(tee "$root/build/mac-perf.log" >&2)
