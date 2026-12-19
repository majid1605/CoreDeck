# CoreDeck

CoreDeck is an independent Qt desktop proxy client for running multiple isolated proxy-core instances from one application. Each Instance has its own local SOCKS/HTTP ports, selected Profile/server, generated core configuration, process and logs. Xray is the primary runtime, with sing-box support for additional protocols and modern WireGuard endpoints.

## Implemented

- C++20 backend, Qt 6.4+ Quick/QML presentation (QML-only UI; no Qt Widgets dependency), CMake and SQLite persistence.
- Multiple Instances with independent ports, Start/Stop/Restart and Start All/Stop All.
- Profile workspaces, manual server entry, share-link import (VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS, NaiveProxy and ShadowTLS), per-Profile server lists, direct-server JSON clipboard copy/paste, and standalone Profile archives. Routed servers and Proxy Chains use dependency-aware archives; Profile archives include all server dependencies, omit subscription sources, and import managed server entries as manual servers.
- HTTP(S) subscription add/edit/remove, refresh, automatic interval refresh, and transactional server replacement.
- Xray configuration generation, ordered Proxy Chain builder with dependency-safe import/export, DNS/routing JSON editor and validated raw JSON overrides. sing-box Hysteria2 includes validated port hopping ranges and hop intervals. Concord can run as an independent Instance from an imported Clash YAML profile; CoreDeck rewrites its SOCKS/HTTP and loopback controller ports per Instance, validates with Concord’s native profile checker, and manages its process/log lifecycle.
- sing-box runtime adapter for Hysteria2, TUIC, AnyTLS, NaiveProxy, ShadowTLS, Shadowsocks, SSH and userspace WireGuard Endpoint, including ordered multi-hop chains. The installed sing-box binary performs a real `sing-box check` before launch; NaiveProxy availability depends on the selected sing-box build.
- Protocol-specific Add > Server entries, including a manual WireGuard Endpoint editor. WireGuard runs in userspace mode and does not create a system-wide TUN interface.
- Xray and sing-box executable discovery, portable-core lookup, environment overrides and a Core Manager to select/validate binaries or install the latest stable official release with SHA-256 verification, staging extraction, executable checks, Xray geoip/geosite data installation and rollback-safe replacement. Portable managed cores use relative discovery so moving the whole folder does not pin the installation to an old absolute path.
- TCP endpoint reachability/latency checks. These are TCP connection timings, not ICMP ping.
- HTTP download and POST upload measurements routed through the selected Instance's local SOCKS5 proxy. Test endpoints are configurable; upload requires an endpoint that accepts HTTP POST.
- Per-Instance process logs with bounded rotation, traffic counters through Xray StatsService and authenticated, loopback-only sing-box Clash API streaming, bounded automatic recovery after unexpected core exits, and full backup/restore bundles (SQLite + Instance configs/logs + app settings).
- A refreshed dark desktop theme, scrollable protocol editor, File/Profiles/Add/View/Tools menus and a primary-action toolbar. Toolbar appearance (icon + text, icons only, text only, hidden) is configurable and persisted.

## UI

The QML UI lives in `src/ui/qml/` (`theme`, `state`, `components`, `layout`, `views`, `dialogs`). `state/App.qml` is the only adapter between the UI and the C++ `ApplicationController`. The current QML implementation and docs/UI_SPECIFICATION.md define the maintained UI.

## Build from source

Arch Linux dependencies:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative patchelf
# Optional: explicitly bundle a manually supplied Xray executable by adding
# -DCOREDECK_XRAY_EXECUTABLE=/absolute/path/to/xray to the CMake configure command.
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCOREDECK_BUILD_PORTABLE=ON
./scripts/build-limited.sh build/release
ctest --test-dir build/release --output-on-failure
```

**With the default COREDECK_BUILD_PORTABLE=ON, every normal CMake build assembles a runnable directory at**
`build/release/dist/CoreDeck-Portable/`. Launch it with `./CoreDeck` on Linux.
On Windows, launch `CoreDeck.cmd`. Core binaries are not bundled by default. Place `xray` and/or `sing-box` in the portable `cores/` directory, add them to PATH, or configure them through Tools > Core Manager. Environment overrides are `COREDECK_XRAY_PATH` and `COREDECK_SINGBOX_PATH`.

Windows builds require Visual Studio 2022 C++ tools, CMake and Qt 6.4+ for MSVC. Use the Visual Studio 17 2022 x64 generator and build the Release configuration. The portable directory is assembled under build/dist/CoreDeck-Portable/.

## Portable packages

The GitHub Actions workflows in .github/workflows/portable-linux.yml and .github/workflows/portable-windows.yml use the same CMake portable staging target as local builds:
- Linux x86_64 `CoreDeck-Portable.tar.gz`.
- Windows x64 portable ZIP.

The CMake install/deployment step uses Qt's QML deployment tooling to collect Qt libraries, platform plugins, and imported QML modules such as QtQuick.Controls. The package layout contains `bin/`, `qml/`, `plugins/`, `cores/`, `data/`, `licenses/`, a portable marker, and a platform launcher. Per-Instance JSON configurations and process logs live inside `data/instances/<id>/`. The workflows build the project, run CTest (including portable-layout and QML startup checks), and package the portable directory. Xray and sing-box binaries are intentionally not downloaded or bundled by CI. Artifacts are available under the corresponding successful GitHub Actions run. A workflow definition is not proof that a particular run or artifact succeeded; check the Actions run status before using a package. Both workflows run on pushes and pull requests targeting `master`, and can also be started manually from the Actions page.

Portable mode stores the SQLite database, QSettings preferences, and per-Instance JSON/log files under `data/` beside the launcher. Keep the entire `data/` directory when backing up or moving a portable installation.

## Current limitations

- Concord currently runs imported Clash YAML profiles as an independent core Instance. Its executable must be installed manually from the official releases; automatic download/update and conversion of CoreDeck-native Server/Chain records into Clash YAML are not implemented. Concord uses its own Clash proxy groups and rules inside the imported profile.\n- sing-box supports Hysteria2, TUIC, AnyTLS, NaiveProxy and modern userspace WireGuard Endpoint profiles, plus ordered multi-hop proxy chains using outbound detours. Existing VLESS/VMess/Trojan/Shadowsocks/SOCKS/HTTP profiles use the Xray adapter. WireGuard system-interface mode is intentionally not enabled; its userspace endpoint is routed through each Instance's local SOCKS/HTTP inbounds.
- TCP latency and HTTP tunnel transfer measurements are separate tests. Profile context menus also provide sequential SOCKS5 tunnel verification for every enabled server, with cancellation and a configurable probe URL. HTTP speed results depend on the configured test endpoints and are not a universal line-speed certification.
- Backup creates a SQLite snapshot plus a sibling `.files` directory containing per-Instance configs/logs, app settings and a versioned manifest. Restore validates the manifest/database and retains a safety copy of both database and files. A schema migration registry records Instance and Profile/Subscription versions. Schema upgrades execute transactionally and roll back completely on failure, covered by regression tests. Restart-persistence and first-run portable data-isolation regression tests are included in CI; long-running crash/restart soak tests and performance profiling remain planned.
- The Core Manager selects platform- and architecture-matched stable Xray and sing-box releases (x86_64, ARM64, 32-bit x86 and Linux ARM variants where published) from their official GitHub repositories and verifies the published SHA-256 digest before extraction. Concord is currently supplied as a separate upstream executable: install it from the official Concord releases, verify its published SHA-256 digest, then select it in Core Manager. CoreDeck does not bundle Concord. It is not yet a historical-version picker or multi-vendor core catalogue; managed archive extraction requires `unzip` for Linux Xray ZIP releases and `tar` for sing-box archives; Windows uses its built-in `tar` utility.
- Do not treat the application as release-ready until Linux and Windows CI/package workflows have passed and the resulting archives have been launched and tested on target systems.

## Project documents

- [Portable data layout](docs/architecture/PORTABLE_DATA_LAYOUT.md)
- [Product specification](docs/architecture/PRODUCT_SPEC.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [Roadmap](docs/architecture/ROADMAP.md)
- [Dependency and license notes](docs/architecture/DEPENDENCIES_AND_LICENSES.md)
- [Advanced networking guide (FA/EN/RU/ZH)](docs/networking/README.md)
- [Advanced networking implementation tasks](docs/networking/TASKS.md)
