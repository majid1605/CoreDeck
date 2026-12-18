CoreDeck Portable
=================

Launch:
  Linux:   ./CoreDeck
  Windows: double-click CoreDeck.cmd

The application binary and Qt runtime are stored under bin/. Imported QML
modules (including QtQuick.Controls) and platform plugins are deployed at the
paths recorded in bin/qt.conf (commonly qml/ and plugins/). Keep those runtime
directories together with bin/; do not move them separately. User data is
stored in data/ beside the launcher. Linux defaults to XWayland (`xcb`); set `QT_QPA_PLATFORM=wayland` before launching to request the Wayland backend when its Qt plugin is available.

Portable data:
  data/coredeck.db
  data/settings/                 (portable application preferences)
  data/instances/<instance-id>/  (config.json, overrides, and core.log)
  data/backups/
  licenses/

Backup files contain a consistent SQLite snapshot plus a companion
<backup-name>.sqlite.files/ directory with application preferences, Instance
configuration/log directories, Tor service data, and application logs. Keep the
SQLite file and its companion directory together when moving a backup. Older
SQLite-only backups remain restorable.

Build from source:
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
  cmake --build build --parallel
  ctest --test-dir build --output-on-failure

The default COREDECK_BUILD_PORTABLE=ON assembles build/dist/CoreDeck-Portable/.
Set -DCOREDECK_BUILD_PORTABLE=OFF to skip portable staging. GitHub Actions definitions are manual-only; tests are not run automatically.

Xray and sing-box are NOT downloaded or bundled during configure, build, or CI.
Place a compatible core in the portable cores/ directory, add it to PATH, or
select it through Tools > Core Manager. Keep the entire data/ directory when
backing up or moving this portable installation.
