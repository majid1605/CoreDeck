CoreDeck Portable
=================

Launch:
  Linux:   ./CoreDeck
  Windows: double-click CoreDeck.cmd

The application binary and Qt runtime are stored under bin/. The Xray runtime,
when supplied at build time, is stored under cores/. User data is stored in
data/ beside the launcher and remains separate from application files.

Portable data:
  data/coredeck.sqlite
  data/settings/                 (portable application preferences)
  data/instances/<instance-id>/  (config.json, overrides, and core.log)
  data/backups/
  licenses/

Build from source:
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --parallel

Every normal build creates dist/CoreDeck-Portable/. If Xray is not found on PATH,
CMake downloads and checksum-verifies the pinned Xray-core v26.11.9 by default.
To supply another Xray, configure with
-DCOREDECK_XRAY_EXECUTABLE=/absolute/path/to/xray (or xray.exe). Disable the
automatic download with -DCOREDECK_FETCH_XRAY=OFF.

If Xray is not bundled, use Tools > Core Manager in the application to select
a compatible Xray executable. Keep the entire data/ directory when backing up
or moving this portable installation.
