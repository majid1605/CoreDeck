# CoreDeck

CoreDeck is an independent Qt desktop proxy client for running multiple isolated proxy-core instances from one application. Each Instance has its own local SOCKS/HTTP ports, selected Profile/server, generated core configuration, process and logs. Xray is the first runtime; a sing-box adapter is being introduced for protocols that Xray does not implement.

## Implemented

- C++20, Qt 6 Widgets, CMake and SQLite persistence.
- Multiple Instances with independent ports, Start/Stop/Restart and Start All/Stop All.
- Profile workspaces, manual server entry, share-link import (VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS and NaiveProxy), and per-Profile server lists.
- HTTP(S) subscription add/edit/remove, refresh, automatic interval refresh, and transactional server replacement.
- Xray configuration generation, chain builder, DNS/routing JSON editor and validated raw JSON overrides.
- sing-box runtime adapter and generated configs for Hysteria2, TUIC, AnyTLS and NaiveProxy. The installed sing-box binary performs a real `sing-box check` before launch; NaiveProxy availability depends on the selected sing-box build.
- Protocol-specific Add > Server entries. WireGuard remains visible but disabled until the modern sing-box Endpoint/TUN routing model can be integrated safely.
- Xray and sing-box executable discovery, portable-core lookup, environment overrides and a Core Manager to select and validate both binaries.
- TCP endpoint reachability/latency checks. These are TCP connection timings, not ICMP ping.
- HTTP download and POST upload measurements routed through the selected Instance's local SOCKS5 proxy. Test endpoints are configurable; upload requires an endpoint that accepts HTTP POST.
- Per-Instance process logs with bounded rotation, traffic counters through Xray StatsService, bounded automatic recovery after unexpected core exits, and SQLite backup/restore.
- A refreshed dark desktop theme, scrollable protocol editor, File/Profiles/Add/View/Tools menus and a primary-action toolbar. Toolbar appearance (icon + text, icons only, text only, hidden) is configurable and persisted.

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
On Windows, launch `CoreDeck.cmd`. Core binaries are not bundled by default. Place `xray` and/or `sing-box` in the portable `cores/` directory, add them to PATH, or configure them through Tools > Core Manager. Environment overrides are `COREDECK_XRAY_PATH` and `COREDECK_SINGBOX_PATH`.

Windows builds require Visual Studio 2022 C++ tools, CMake, Ninja and Qt 6 for MSVC.
The same CMake build command creates `build\\dist\\CoreDeck-Portable\\`.

## Portable packages

The GitHub Actions workflows use the same CMake portable staging target as local builds:
- Linux x86_64 AppImage and `CoreDeck-Portable.tar.gz`.
- Windows x64 portable ZIP.

The CMake install/deployment step uses Qt's runtime deployment tooling to collect Qt libraries and platform plugins. The package layout contains `bin/`, `cores/`, `data/`, `licenses/`, a portable marker, and a platform launcher. Per-Instance JSON configurations and process logs live inside `data/instances/<id>/`. CI supplies pinned Xray-core v26.11.9, verifies its archive checksum, validates a generated configuration with Xray, and runs CTest including a portable-layout check. Artifacts are available under the corresponding successful GitHub Actions run. A workflow definition is not proof that a particular run or artifact succeeded; check the Actions run status before using a package. Both workflows run on pushes to `master` and can also be started manually from the Actions page.

Portable mode stores the SQLite database, QSettings preferences, and per-Instance JSON/log files under `data/` beside the launcher. Keep the entire `data/` directory when backing up or moving a portable installation.

## Current limitations

- sing-box support currently covers Hysteria2, TUIC, AnyTLS and NaiveProxy single-server profiles. Existing VLESS/VMess/Trojan/Shadowsocks/SOCKS/HTTP profiles still use the Xray adapter. sing-box chain generation and WireGuard Endpoint routing are not implemented yet.
- TCP latency and HTTP tunnel transfer measurements are separate tests. HTTP speed results depend on the configured test endpoints and are not a universal line-speed certification.
- The current backup/restore path protects the SQLite database. A complete portable backup that atomically includes all per-Instance generated/override JSON and selected logs, plus versioned schema migrations and relocation smoke tests, remains to be completed.
- The Core Manager selects and validates local Xray and sing-box executables; it is not yet a multi-vendor core catalogue/updater.
- Do not treat the application as release-ready until Linux and Windows CI/package workflows have passed and the resulting archives have been launched and tested on target systems.

## Project documents

- [Portable data layout](docs/PORTABLE_DATA_LAYOUT.md)
- [Product specification](docs/PRODUCT_SPEC.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Dependency and license notes](docs/DEPENDENCIES_AND_LICENSES.md)
