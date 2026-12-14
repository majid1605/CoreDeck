#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${1:-build}"
shift || true

if ! command -v systemd-run >/dev/null 2>&1; then
    echo "Error: systemd-run is required to enforce the 4 GiB build memory ceiling." >&2
    exit 2
fi

cd "$ROOT"
exec systemd-run --user --scope --quiet \
    -p MemoryHigh=3G \
    -p MemoryMax=4G \
    -p CPUWeight=20 \
    -p IOWeight=10 \
    -- nice -n 10 ionice -c 2 -n 7 \
       env CMAKE_BUILD_PARALLEL_LEVEL=1 \
       cmake --build "$BUILD_DIR" --parallel 1 "$@"
