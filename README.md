# CoreDeck

CoreDeck is an independent native desktop proxy client designed to manage multiple isolated proxy environments from one application.

**Clean-start project:** no source code, assets, documentation, or history from another proxy client is imported into this repository.

## Implemented foundation

- C++20, Qt 6 Widgets, CMake.
- Independent Instances with unique IDs, separate SOCKS/HTTP ports, SQLite persistence, last-active restoration, and per-Instance auto-start.
- Per-Instance Xray configuration generation, multi-hop outbound chaining, and a validated raw JSON override editor.
- Asynchronous process supervision with independent QProcess objects, state transitions, and Start/Stop/Start All/Stop All controls.
- Profile workspaces with separate server lists and subscription sources.
- VLESS, VMess, Trojan, and Shadowsocks share-link parsing, bulk import, and manual protocol-settings JSON.
- HTTP(S) subscription refresh with base64 decoding, per-subscription server ownership, transactional replacement, and automatic interval-based refresh while CoreDeck is running.
- TCP endpoint latency testing, persistent per-Instance logs, restart controls, visual Xray chain builder, and validated raw JSON overrides.
- Automated unit and integration tests through GitHub Actions.

## Build on Linux (Arch Linux)

Install dependencies:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base
```

Build and test:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Build on Windows

Use Visual Studio 2022 C++ tools, CMake, Ninja, and Qt 6 development packages.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Xray runtime

CoreDeck looks for Xray in this order:

1. The `COREDECK_XRAY_PATH` environment variable.
2. `cores/xray` (or `cores/xray.exe`) next to the application.
3. The system `PATH`.

Select an Instance in the Instances tab, open a Profile tab, select a server, and use **Start Instance**. The Instance remembers the selected Profile and server. **Start All** starts Instances that already have a saved server selection.

The current implementation generates local SOCKS and HTTP inbounds and starts Xray as a separate child process per Instance. Portable Linux and Windows packages bundle the pinned Xray v26.11.9 runtime. Source builds can use a bundled `cores/xray`, `COREDECK_XRAY_PATH`, or system `PATH`. sing-box and external-core runtime support are not implemented yet.

## Current limitations

- DNS/routing UI, live traffic counters, backup/restore and live traffic counters remain planned.
- Portable Linux AppImage and Windows ZIP workflows have been added; their artifacts are available after the corresponding packaging workflows pass.
- The current CI verifies Linux build and tests. Windows CI and packaging are being added separately.
- A successful CI build does not replace testing against a real Xray binary and real proxy endpoints.

## Project documents

- [Dependencies and license notes](docs/DEPENDENCIES_AND_LICENSES.md)

- [Product specification](docs/PRODUCT_SPEC.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)


### Current UI and network controls
- Dark desktop theme with icon-bearing toolbars and categorized CoreDeck, Profiles, and Tools menus.
- Right-click actions for Instances, Profile tabs, servers, and subscriptions.
- Duplicate Instance and Profile actions; Profile duplication copies its subscriptions and servers.
- Per-Instance DNS JSON and additional Xray routing rules, persisted in SQLite.
- Server enable/disable, ordering, double-click editing, and sequential TCP latency tests.\n- Per-Instance live Xray traffic counters (upload/download bytes) queried from the local StatsService.

Backup export and validated restore are available (restore retains a safety copy); sing-box runtime support and full tunnel-level server verification are not yet implemented.
