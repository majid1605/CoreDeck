# Architecture

## Principles
- Domain rules do not depend on a presentation toolkit or a specific proxy core.
- Each runtime Instance owns a separate child process and generated configuration.
- Core-specific configuration and command-line construction stay behind core adapters/builders; the UI selects a runtime and requests a launch.
- Persistence is accessed through repositories, not directly from QML.

## Layers
1. **Domain** — Instance, Profile, Server, Subscription, core type, and lifecycle state.
2. **Application** — Instance registry, port allocation, configuration building, and runtime orchestration.
3. **Infrastructure** — SQLite repositories, filesystem configuration store, QProcess supervision, network subscription fetches, and core adapters.
4. **Presentation** — Qt Quick/QML application shell, views, dialogs, reusable components, and the QML-facing ApplicationController.

## Runtime isolation
Every Instance has a stable UUID, independent SOCKS/HTTP ports, a dedicated data directory, a generated core config, and its own QProcess. The selected Profile and Server are persisted with the Instance. Start All uses each Instance's previously saved server selection. Auto-start preferences are persisted and evaluated when CoreDeck launches.

## Core adapter contract
Adapters provide core type metadata, executable name/discovery, command-line arguments, and configuration validation. Xray handles VLESS, VMess, Trojan, Shadowsocks, SOCKS and HTTP configurations. sing-box handles Hysteria2, TUIC, AnyTLS and NaiveProxy profiles, and its builder supports ordered multi-hop chains by linking outbounds with detour. Both builders are covered by unit tests; generated configurations are validated by the selected binary before launch, which also catches version/build-tag limitations such as NaiveProxy availability. WireGuard uses the modern Endpoint/TUN routing model.

## Subscription refresh
Enabled subscriptions are checked at startup and every minute against their configured refresh intervals. Subscription results are parsed into normalized Server records. A stable UUID is derived from Profile, Subscription, and endpoint data. Refresh replaces the records owned by that Subscription inside a SQLite transaction. If a response contains no valid links or the request fails, the existing server list is retained.

## Current implementation
The repository includes Instance/Profile/Server/Subscription persistence, a QML-only Qt Quick UI, common share-link parsing, Xray and sing-box configuration builders, multi-core executable discovery, and asynchronous per-Instance process supervision. A Chain is stored as a Profile-owned Server entry with ordered stable Server IDs; Instance assignment and repository operations validate Profile ownership and protect assigned Servers and referenced Chain hops from unsafe deletion or disabling. The Instance schema enforces at most one assigned Instance per Profile with a partial unique index; the migration deterministically retains one assignment and detaches duplicate legacy assignments without deleting their Instances. Both Xray and sing-box builders generate multi-hop chains. TCP endpoint latency probes, persistent process logs, Xray traffic counters, and SQLite backup/restore are implemented.

## Build and verification
The root CMake project enables CTest and includes the test suite when BUILD_TESTING=ON. The default build also assembles a portable directory using Qt's QML deployment API. The Linux and Windows GitHub Actions workflows build, test, verify the portable layout (including QtQuick.Controls deployment), run a portable QML startup smoke test, and upload portable archives. A successful workflow run is required before a given commit can be described as CI-verified.
