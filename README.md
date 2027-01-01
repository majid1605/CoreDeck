# CoreDeck

CoreDeck is a Linux- and Windows-first Qt desktop proxy manager for running multiple isolated proxy-core Instances from one application. Each Instance has its own local SOCKS/HTTP ports, selected Profile/server, generated core configuration, process lifecycle and logs. The interface is Qt Quick/QML; the backend is C++20 with SQLite persistence.

## Features

- Multiple independent Instances with Start/Stop/Restart and Start All/Stop All.
- Profile workspaces, manual server entry, share-link import (VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS, NaiveProxy and ShadowTLS), per-Profile server lists, subscriptions and dependency-aware Proxy Chain import/export.
- Xray configuration generation and sing-box runtime integration for Hysteria2, TUIC, AnyTLS, NaiveProxy, ShadowTLS, Shadowsocks, SSH and userspace WireGuard Endpoint. The selected installed runtime validates its configuration before launch.
- Concord can run an imported Clash YAML profile as a separate Instance. Its executable is obtained separately and selected in Core Manager.
- Xray and sing-box Core Manager: executable discovery, portable-core lookup, explicit path selection and stable release installation with published SHA-256 verification. CoreDeck does not bundle third-party proxy-core binaries in its default packages.
- Per-Instance Cloudflare WARP routing through the managed MASQUE identity. WARP uses the verified, version-pinned sing-box-lx runtime; the carrier preference supports automatic selection, HTTP/3 over QUIC/UDP and HTTP/2 over TCP. WARP can be used as an Instance's first hop or through the dedicated local SOCKS5/HTTP service. Endpoint TCP scanning is preliminary; sing-box-lx URL testing checks tunnel traffic and the exit-IP action provides an end-to-end check.
- Per-Instance logs, bounded log rotation, traffic counters where supported, authenticated loopback-only sing-box Clash API streaming, and bounded recovery after unexpected core exits.
- TCP endpoint reachability/latency checks (not ICMP ping), plus HTTP download and POST-upload measurements routed through an Instance's local SOCKS5 proxy.
- SQLite backup/restore with integrity checks, companion files, safety backup before restore, and encrypted-credential key verification.
- Portable data mode with a relocatable launcher, per-installation SQLite/QSettings/config/log storage and Qt runtime deployment.

## Security and credentials

- Server protocol settings saved to SQLite are encrypted with AES-256-GCM. The 256-bit encryption key is held by the operating-system credential store: Linux Secret Service, Windows DPAPI, or macOS Keychain where built.
- On Linux, saving server credentials requires `secret-tool` and an unlocked Secret Service provider. On Arch Linux, install `libsecret` and configure/unlock a provider such as `gnome-keyring`. CoreDeck deliberately fails closed rather than writing a plaintext key-file fallback.
- Windows protects the key with DPAPI for the current Windows user. The protected key file is under the private application data directory; copying the portable folder to another Windows user or machine does not transfer the ability to decrypt it.
- Older databases may contain legacy plaintext server settings. They remain readable for compatibility and are encrypted when those servers are next saved; they are not silently rewritten during startup. Back up existing data before upgrading and save/update legacy servers after the OS credential store is available.
- Generated per-Instance runtime configuration files necessarily contain the credentials needed by the external proxy core. CoreDeck restricts these files and the data directory to the current user where supported. Treat the entire data directory as sensitive.
- Backup companion files can include generated Instance configurations and logs. They are owner-restricted but may contain plaintext runtime credentials. Store backup files securely. The OS credential key itself is not copied into a backup. Restoring a backup containing encrypted server settings requires the same OS credential key/user context; CoreDeck checks this and refuses an unsafe restore.
- WARP identity credentials are separately encrypted and are not stored as ordinary Profile server credentials. Losing the OS keyring entry can make the local WARP identity unreadable; do not delete/reset credential-store entries while CoreDeck data is still needed.

## Build from source

### Arch Linux

Install build dependencies and the Linux runtime secret-store components:

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative openssl sqlite patchelf libsecret gnome-keyring
```

A working Secret Service session is required when adding or saving servers with credentials. The keyring must be unlocked in the same desktop user session.

Configure, build and test:

```bash
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCOREDECK_BUILD_PORTABLE=ON
./scripts/build-limited.sh build/release
ctest --test-dir build/release --output-on-failure
```

The default `COREDECK_BUILD_PORTABLE=ON` target assembles `build/release/dist/CoreDeck-Portable/`. Launch it with `./CoreDeck`. On Windows, launch `CoreDeck.cmd`.

### Windows

Build with Visual Studio 2022 C++ tools, CMake, Qt 6.8.3 (or the supported Qt 6.4+ development baseline), and OpenSSL. Use the Visual Studio 17 2022 x64 generator and build the Release configuration. The portable directory is assembled under `build/release/dist/CoreDeck-Portable/`.

## Portable packages and CI

- `.github/workflows/build-and-test.yml` builds and runs unit/integration tests on Linux and Windows.
- `.github/workflows/release.yml` builds portable Linux x64 and Windows x64 packages, runs tests, verifies deployed Qt/QML components, and performs a GUI startup smoke test. Linux output is a `.tar.gz` directory archive; Windows output is a `.zip`.
- Workflow artifacts are temporary CI downloads, not signed or permanent releases. A tagged `v*` push triggers publication of both packages and a `SHA256SUMS` file.
- Qt is dynamically deployed. Packages include the LGPL-3.0-only text and a Qt third-party notice, but the per-binary SBOM, corresponding Qt source/source offer and LGPL relinking/installation obligations still require release review. Do not treat a green CI run as legal clearance to redistribute binaries. See [dependency and license notes](docs/architecture/DEPENDENCIES_AND_LICENSES.md).

Portable mode stores the SQLite database, QSettings preferences, generated Instance configurations, and logs below `data/` beside the launcher. Keep the entire data directory when moving or backing up an installation. The portable launcher sets `COREDECK_PORTABLE_DATA_DIR`; moving the directory does not move or export the OS credential-store key.

## Current limitations and boundaries

- CoreDeck's Cloudflare WARP path is the native sing-box-lx MASQUE integration. The separate Aether project/runtime is not currently integrated or bundled; it must not be described as an interchangeable backend. The WARP account and key lifecycle currently belong to CoreDeck's WarpManager.
- MASQUE HTTP/3 requires a usable UDP/QUIC path. HTTP/2 over TCP is available as an alternative where UDP is blocked. A successful TCP endpoint scan alone does not prove a MASQUE handshake or end-to-end WARP traffic.
- Concord runs imported Clash YAML as an independent Instance. Automatic Concord download/update and conversion of CoreDeck-native Server/Chain records to Clash YAML are not implemented.
- WireGuard uses userspace Endpoint mode; CoreDeck does not create a system-wide TUN interface.
- TCP latency and HTTP tunnel transfer measurements are separate tests. HTTP speed results depend on the configured test endpoints and are not a universal line-speed certification.
- Core Manager is not a historical-version picker or multi-vendor catalogue. Some upstream archives require platform tools such as `unzip` or `tar`.
- CI verifies compilation, automated tests, package structure and GUI startup in its runner environment. It does not certify connectivity through a user's ISP, Cloudflare account registration, third-party proxy credentials, or all hardware/desktop environments. Test the actual downloaded package on the target machine before relying on it.

## Project documents

- [Portable data layout](docs/architecture/PORTABLE_DATA_LAYOUT.md)
- [Product specification](docs/architecture/PRODUCT_SPEC.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [Roadmap](docs/architecture/ROADMAP.md)
- [Dependency and license notes](docs/architecture/DEPENDENCIES_AND_LICENSES.md)
- [Advanced networking guide (FA/EN/RU/ZH)](docs/networking/README.md)
- [Advanced networking implementation tasks](docs/networking/TASKS.md)
