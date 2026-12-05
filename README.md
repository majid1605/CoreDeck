# CoreDeck

CoreDeck is an independent Qt desktop proxy client for running multiple isolated proxy-core instances from one application. Each Instance has its own local SOCKS/HTTP ports, selected Profile/server, generated core configuration, process and logs. Xray is the primary runtime, with sing-box support for additional protocols and modern WireGuard endpoints.

## Implemented

- C++20 backend, Qt 6.8+ Quick/QML presentation (Qt Widgets retained only for native integration), CMake and SQLite persistence.
- Multiple Instances with independent ports, Start/Stop/Restart and Start All/Stop All.
- Profile workspaces, manual server entry, share-link import (VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS and NaiveProxy), per-Profile server lists, direct-server JSON clipboard copy/paste, and standalone Profile archives. Routed servers and Proxy Chains use dependency-aware archives; Profile archives include all server dependencies, omit subscription sources, and import managed server entries as manual servers.
- HTTP(S) subscription add/edit/remove, refresh, automatic interval refresh, and transactional server replacement.
- Xray configuration generation, ordered Proxy Chain builder with dependency-safe import/export, DNS/routing JSON editor and validated raw JSON overrides. sing-box Hysteria2 includes validated port hopping ranges and hop intervals.
- sing-box runtime adapter for Hysteria2, TUIC, AnyTLS, NaiveProxy and userspace WireGuard Endpoint, including ordered multi-hop chains. The installed sing-box binary performs a real `sing-box check` before launch; NaiveProxy availability depends on the selected sing-box build.
- Protocol-specific Add > Server entries, including a manual WireGuard Endpoint editor. WireGuard runs in userspace mode and does not create a system-wide TUN interface.
- Xray and sing-box executable discovery, portable-core lookup, environment overrides and a Core Manager to select/validate binaries or install the latest stable official release with SHA-256 verification, staging extraction, executable checks, Xray geoip/geosite data installation and rollback-safe replacement. Portable managed cores use relative discovery so moving the whole folder does not pin the installation to an old absolute path.
- TCP endpoint reachability/latency checks. These are TCP connection timings, not ICMP ping.
- HTTP download and POST upload measurements routed through the selected Instance's local SOCKS5 proxy. Test endpoints are configurable; upload requires an endpoint that accepts HTTP POST.
- Per-Instance process logs with bounded rotation, traffic counters through Xray StatsService and authenticated, loopback-only sing-box Clash API streaming, bounded automatic recovery after unexpected core exits, and full backup/restore bundles (SQLite + Instance configs/logs + app settings).
- A refreshed dark desktop theme, scrollable protocol editor, File/Profiles/Add/View/Tools menus and a primary-action toolbar. Toolbar appearance (icon + text, icons only, text only, hidden) is configurable and persisted.

## UI redesign — authoritative references

The complete UI rewrite is governed by the checked-in design reference package. **Do not treat the current UI as the design source and do not invent or simplify layouts.**

- [Binding design specification](docs/design-reference/DESIGN_SOURCE_OF_TRUTH.md)
- [Original full implementation prompt](docs/design-reference/CoreDeck-Implementation-Spec.md)
- [Profile and Proxy Chain archive formats and dependency rules](docs/PROFILE_AND_CHAIN_ARCHIVES.md)
- [Reference asset index and original artboard manifest](design/reference/README.md)
- [Artboard canvas metadata](design/reference/canvas.json)
- [Imported HTML prototypes](docs/design-reference/html/README.md)
- [PNG artboard import status](docs/design-reference/artboards/README.md)

The original 18-page HTML export, local React runtime, package README and canvas metadata are checked in under `docs/design-reference/html/`. The matching 18 PNG artboards are still pending import under `docs/design-reference/artboards/`; do not treat the HTML export alone as completion of the visual audit.

Implementation stack for the redesign is **Qt 6 Quick / QML (UI only) with the existing C++ backend**. The supplied artboards are the visual source of truth; the HTML exports are the structural source. Where visuals conflict with prose, screenshots win; where behavior conflicts, the implementation prompt wins. The UI must cover every supplied screen, dark/light themes, RTL and responsive states. No global Servers page; Proxy Chain is created within Add Server and appears as a server in the selected Profile.

All UI controls must invoke real backend operations and be covered by relevant tests. QWidget-based visual UI is not part of the target architecture. The rewrite is not complete until the QML app loads, build/tests pass, runtime interactions work, and the screens have been checked against the supplied artboards.

## Build from source

Arch Linux dependencies:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative unzip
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

- sing-box supports Hysteria2, TUIC, AnyTLS, NaiveProxy and modern userspace WireGuard Endpoint profiles, plus ordered multi-hop proxy chains using outbound detours. Existing VLESS/VMess/Trojan/Shadowsocks/SOCKS/HTTP profiles use the Xray adapter. WireGuard system-interface mode is intentionally not enabled; its userspace endpoint is routed through each Instance's local SOCKS/HTTP inbounds.
- TCP latency and HTTP tunnel transfer measurements are separate tests. Profile context menus also provide sequential SOCKS5 tunnel verification for every enabled server, with cancellation and a configurable probe URL. HTTP speed results depend on the configured test endpoints and are not a universal line-speed certification.
- Backup creates a SQLite snapshot plus a sibling `.files` directory containing per-Instance configs/logs, app settings and a versioned manifest. Restore validates the manifest/database and retains a safety copy of both database and files. A schema migration registry records Instance and Profile/Subscription versions. Schema upgrades execute transactionally and roll back completely on failure, covered by regression tests. Restart-persistence and first-run portable data-isolation regression tests are included in CI; long-running crash/restart soak tests and performance profiling remain planned.
- The Core Manager installs the latest stable Xray and sing-box x86_64 releases from their official GitHub repositories and verifies the published SHA-256 digest before extraction. It is not yet a historical-version picker or multi-vendor core catalogue; managed archive extraction requires `unzip` for Linux Xray ZIP releases and `tar` for sing-box archives; Windows uses its built-in `tar` utility.
- Do not treat the application as release-ready until Linux and Windows CI/package workflows have passed and the resulting archives have been launched and tested on target systems.

## Project documents

- [Portable data layout](docs/PORTABLE_DATA_LAYOUT.md)
- [Product specification](docs/PRODUCT_SPEC.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Dependency and license notes](docs/DEPENDENCIES_AND_LICENSES.md)
