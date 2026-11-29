# Architecture

## Principles
- Domain rules do not depend on widgets or a specific proxy core.
- Each runtime Instance owns a separate child process and generated configuration.
- UI code calls application services; it does not construct core command lines.
- Core-specific behavior is isolated behind adapters.
- Persistence is accessed through repositories, not directly from widgets.

## Layers
1. **Domain** — Instance, Profile, Server, Subscription, core type, and lifecycle state.
2. **Application** — Instance registry, port allocation, configuration building, and runtime orchestration.
3. **Infrastructure** — SQLite repositories, filesystem configuration store, QProcess supervision, network subscription fetches, and core adapters.
4. **Presentation** — Qt Widgets desktop shell with Instance dashboard and Profile workspace tabs.

## Runtime isolation
Every Instance has a stable UUID, independent SOCKS/HTTP ports, a dedicated data directory, a generated core config, and its own QProcess. The selected Profile and Server are persisted with the Instance. Start All uses each Instance's previously saved server selection. Auto-start preferences are persisted and evaluated when CoreDeck launches.

## Core adapter contract
Adapters provide core type metadata, executable name/discovery, command-line arguments, and configuration validation. Xray is the first adapter. sing-box and external runtime adapters are planned.

## Subscription refresh
Enabled subscriptions are checked at startup and every minute against their configured refresh intervals. Subscription results are parsed into normalized Server records. A stable UUID is derived from Profile, Subscription, and endpoint data. Refresh replaces the records owned by that Subscription inside a SQLite transaction. If a response contains no valid links or the request fails, the existing server list is retained.

## Current implementation
The repository includes Instance/Profile/Server/Subscription persistence, a Qt desktop UI, common share-link parsing, Xray config generation, and asynchronous per-Instance process supervision. The visual chain builder and validated raw JSON override editor are implemented. TCP endpoint latency probes and persistent process logs are implemented. Live traffic counters and backup/restore are not implemented. Portable AppImage and Windows ZIP CI workflows are in place and awaiting artifact verification.
