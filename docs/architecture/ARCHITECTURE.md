# Architecture

## Principles
- Domain rules do not depend on widgets or a specific proxy core.
- Each runtime Instance owns a separate child process and generated configuration.
- Core-specific configuration and command-line construction stay behind core adapters/builders; the UI selects a runtime and requests a launch.
- Core-specific behavior is isolated behind adapters.
- Persistence is accessed through repositories, not directly from QML views.

## Layers
1. **Domain** — Instance, Profile, Server, Subscription, core type, and lifecycle state.
2. **Application** — Instance registry, port allocation, configuration building, and runtime orchestration.
3. **Infrastructure** — SQLite repositories, filesystem configuration store, QProcess supervision, network subscription fetches, and core adapters.
4. **Presentation** — Qt Quick/QML-only desktop shell with an Instance dashboard, Profile workspaces, protocol-aware server editor, and core management UI. C++ exposes backend operations; it does not provide a parallel Widgets UI.

## Runtime isolation
Every Instance has a stable UUID, independent SOCKS/HTTP ports, a dedicated data directory, a generated core config, and its own QProcess. The selected Profile and Server are persisted with the Instance. Start All uses each Instance's previously saved server selection. Auto-start preferences are persisted and evaluated when CoreDeck launches.

## Core adapter contract
Adapters provide core type metadata, executable name/discovery, command-line arguments, and configuration validation. Xray handles VLESS, VMess, Trojan, Shadowsocks, SOCKS and HTTP configurations. sing-box handles Hysteria2, TUIC, AnyTLS and NaiveProxy profiles, and its builder supports ordered multi-hop chains by linking outbounds with `detour`. Both builders are covered by unit tests; generated configurations are validated by the selected binary before launch, which also catches version/build-tag limitations such as NaiveProxy availability. WireGuard uses the modern Endpoint/TUN routing model.

## Subscription refresh
Enabled subscriptions are checked at startup and every minute against their configured refresh intervals. Subscription results are parsed into normalized Server records. A stable UUID is derived from Profile, Subscription, and endpoint data. Refresh replaces the records owned by that Subscription inside a SQLite transaction. If a response contains no valid links or the request fails, the existing server list is retained.

## Current implementation
The repository includes Instance/Profile/Server/Subscription persistence, a Qt Quick/QML UI (documented in `docs/UI_SPECIFICATION.md`), common share-link parsing, Xray and sing-box configuration builders, multi-core executable discovery, and asynchronous per-Instance process supervision. A Chain is stored as a Profile-owned Server entry with ordered stable Server IDs; Instance assignment and repository operations validate Profile ownership and protect assigned Servers and referenced Chain hops from unsafe deletion or disabling. The Instance schema enforces at most one assigned Instance per Profile with a partial unique index; the migration deterministically retains one assignment and detaches duplicate legacy assignments without deleting their Instances. Both Xray and sing-box builders generate multi-hop chains, and CI generates representative chain configurations and validates them with pinned Xray and sing-box binaries on Linux and Windows. The validated raw JSON override editor currently targets Xray. TCP endpoint latency probes, persistent process logs, Xray traffic counters, and SQLite backup/restore are implemented. Portable AppImage and Windows ZIP CI workflows are available; each new commit still requires a successful workflow run before its build is considered verified.


## UI source of truth

The current UI implementation under `src/ui/qml/` is authoritative. `docs/UI_SPECIFICATION.md` is the single maintained description of its layout, navigation, colors, themes, screens, dialogs, and interaction conventions. Legacy HTML/React prototypes, artboards, and exported canvas data are obsolete and are not part of the design or acceptance process.
