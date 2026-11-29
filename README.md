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
- Per-Instance process logs, traffic counters through Xray StatsService, and SQLite backup/restore.
- Standard File/View/Profiles/Tools menus and a compact primary-action toolbar. Toolbar appearance (icon + text, icons only, text only, hidden) is configurable and persisted.

## Build from source

Arch Linux dependencies:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Windows builds require Visual Studio 2022 C++ tools, CMake, Ninja and Qt 6 for MSVC.

## Portable packages

The GitHub Actions workflows `.github/workflows/portable-linux.yml` and `.github/workflows/portable-windows.yml` build:
- Linux x86_64 AppImage and portable directory archive.
- Windows x64 portable ZIP.

The workflows bundle Xray-core v26.11.9, verify its archive checksum, validate a generated smoke-test configuration with Xray, deploy the Qt runtime and run the test suite before packaging. Artifacts are available under the corresponding successful GitHub Actions run. A workflow definition is not proof that a particular run or artifact succeeded; check the Actions run status before using a package. Both workflows run on pushes to `master` and can also be started manually from the Actions page.

Portable mode stores the SQLite database and mutable data beside the application (or in the AppImage's writable sibling data directory). Keep the entire data directory when backing up a portable installation.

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
