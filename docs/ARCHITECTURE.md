# Architecture

## Principles
- Domain rules do not depend on widgets or a specific proxy core.
- Each runtime Instance owns a separate child process and generated configuration.
- Core-specific configuration and command-line construction stay behind core adapters/builders; the UI selects a runtime and requests a launch.
- Core-specific behavior is isolated behind adapters.
- Persistence is accessed through repositories, not directly from widgets.

## Layers
1. **Domain** — Instance, Profile, Server, Subscription, core type, and lifecycle state.
2. **Application** — Instance registry, port allocation, configuration building, and runtime orchestration.
3. **Infrastructure** — SQLite repositories, filesystem configuration store, QProcess supervision, network subscription fetches, and core adapters.
4. **Presentation** — Qt Widgets desktop shell with an Instance dashboard, Profile workspaces, protocol-aware server editor, and core management UI.

## Runtime isolation
Every Instance has a stable UUID, independent SOCKS/HTTP ports, a dedicated data directory, a generated core config, and its own QProcess. The selected Profile and Server are persisted with the Instance. Start All uses each Instance's previously saved server selection. Auto-start preferences are persisted and evaluated when CoreDeck launches.

## Core adapter contract
Adapters provide core type metadata, executable name/discovery, command-line arguments, and configuration validation. Xray handles VLESS, VMess, Trojan, Shadowsocks, SOCKS and HTTP configurations. sing-box currently handles Hysteria2, TUIC, AnyTLS and NaiveProxy single-server profiles. Generated sing-box configurations are checked by the selected binary before launch, which also catches version/build-tag limitations such as NaiveProxy availability. WireGuard requires the modern Endpoint/TUN routing model and is deliberately not exposed as a connectable server yet.

## Subscription refresh
Enabled subscriptions are checked at startup and every minute against their configured refresh intervals. Subscription results are parsed into normalized Server records. A stable UUID is derived from Profile, Subscription, and endpoint data. Refresh replaces the records owned by that Subscription inside a SQLite transaction. If a response contains no valid links or the request fails, the existing server list is retained.

## Current implementation
The repository includes Instance/Profile/Server/Subscription persistence, a Qt desktop UI, common share-link parsing, Xray and sing-box configuration builders, multi-core executable discovery, and asynchronous per-Instance process supervision. The visual chain builder currently generates Xray chains; sing-box chains are not yet supported. The validated raw JSON override editor currently targets Xray. TCP endpoint latency probes, persistent process logs, Xray traffic counters, and SQLite backup/restore are implemented. Portable AppImage and Windows ZIP CI workflows are available; each new commit still requires a successful workflow run before its build is considered verified.
