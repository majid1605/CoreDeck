# CoreDeck

CoreDeck is an independent Qt desktop proxy client for running multiple isolated Xray instances from one application. Each Instance has its own local SOCKS/HTTP ports, selected Profile/server, generated Xray configuration, process and logs.

## Implemented

- C++20, Qt 6 Widgets, CMake and SQLite persistence.
- Multiple Instances with independent ports, Start/Stop/Restart and Start All/Stop All.
- Profile workspaces, manual server entry, share-link import (VLESS, VMess, Trojan and Shadowsocks), and per-Profile server lists.
- HTTP(S) subscription add/edit/remove, refresh, automatic interval refresh, and transactional server replacement.
- Xray configuration generation, chain builder, DNS/routing JSON editor and validated raw JSON overrides.
- Xray executable discovery, bundled-core lookup, environment override and a Core Manager to select and validate an Xray executable.
- TCP endpoint reachability/latency checks. These are TCP connection timings, not ICMP ping.
- HTTP download and POST upload measurements routed through the selected Instance's local SOCKS5 proxy. Test endpoints are configurable; upload requires an endpoint that accepts HTTP POST.
- Per-Instance process logs with bounded rotation, traffic counters through Xray StatsService, bounded automatic recovery after unexpected core exits, and SQLite backup/restore.
- Standard File/View/Profiles/Tools menus and a compact primary-action toolbar. Toolbar appearance (icon + text, icons only, text only, hidden) is configurable and persisted.

## Build from source

Arch Linux dependencies:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base
# Optional: install Xray locally so the portable bundle can include it.
# sudo pacman -S xray  # only if available from your configured repositories
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

**Every normal CMake build now assembles a runnable directory at**
`build/dist/CoreDeck-Portable/`. Launch it with `./CoreDeck` on Linux.
On Windows, launch `CoreDeck.cmd`. If no local Xray executable is found,
CMake downloads Xray-core v26.11.9 and verifies its SHA-256 checksum by default.
To supply a different core, pass
`-DCOREDECK_XRAY_EXECUTABLE=/absolute/path/to/xray`; the optional
`-DCOREDECK_XRAY_LICENSE=/path/to/LICENSE` adds its license notice.
Use `-DCOREDECK_FETCH_XRAY=OFF` to disable automatic downloading. The build
still completes without a core, but you must select one through Tools > Core Manager.

Windows builds require Visual Studio 2022 C++ tools, CMake, Ninja and Qt 6 for MSVC.
The same CMake build command creates `build\\dist\\CoreDeck-Portable\\`.

## Portable packages

The GitHub Actions workflows use the same CMake portable staging target as local builds:
- Linux x86_64 AppImage and `CoreDeck-Portable.tar.gz`.
- Windows x64 portable ZIP.

The CMake install/deployment step uses Qt's runtime deployment tooling to collect Qt libraries and platform plugins. The package layout contains `bin/`, `cores/`, `data/`, `licenses/`, a portable marker, and a platform launcher. Per-Instance JSON configurations and process logs live inside `data/instances/<id>/`. CI supplies pinned Xray-core v26.11.9, verifies its archive checksum, validates a generated configuration with Xray, and runs CTest including a portable-layout check. Artifacts are available under the corresponding successful GitHub Actions run. A workflow definition is not proof that a particular run or artifact succeeded; check the Actions run status before using a package. Both workflows run on pushes to `master` and can also be started manually from the Actions page.

Portable mode stores the SQLite database, QSettings preferences, and per-Instance JSON/log files under `data/` beside the launcher. Keep the entire `data/` directory when backing up or moving a portable installation.

## Current limitations

- Xray is the only implemented runtime adapter. sing-box is not yet supported; it is not bundled as a functional core.
- TCP latency and HTTP tunnel transfer measurements are separate tests. HTTP speed results depend on the configured test endpoints and are not a universal line-speed certification.
- The current backup/restore path protects the SQLite database. A complete portable backup that atomically includes all per-Instance generated/override JSON and selected logs, plus versioned schema migrations and relocation smoke tests, remains to be completed.
- The Core Manager currently manages Xray executable selection and validation; it is not yet a multi-vendor core catalogue/updater.
- Do not treat the application as release-ready until Linux and Windows CI/package workflows have passed and the resulting archives have been launched and tested on target systems.

## Project documents

- [Portable data layout](docs/PORTABLE_DATA_LAYOUT.md)
- [Product specification](docs/PRODUCT_SPEC.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Dependency and license notes](docs/DEPENDENCIES_AND_LICENSES.md)
