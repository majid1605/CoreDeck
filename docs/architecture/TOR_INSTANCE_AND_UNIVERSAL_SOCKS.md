# Tor Instance and Universal SOCKS Dependency Design

Status: implemented on `master` for the Tor Classic engine and universal Instance SOCKS dependency path. The implementation and CI acceptance summary are recorded at the end of this document.

## Product behavior

Tor is a first-class CoreDeck Instance, not a global application toggle and not a special profile server.

- A Tor Instance is visible in the Dashboard and Instance Manager beside Xray and sing-box Instances.
- Each Tor Instance owns a unique loopback SOCKS5 listener, an optional HTTP tunnel listener, a ControlPort, and a private persistent Tor DataDirectory.
- Start, Stop, Restart, Auto-start, logs, resource statistics, and lifecycle state use the existing Instance actions and process supervision.
- Dashboard state must distinguish process-started from Tor bootstrap-complete. A live process is not considered connected until Tor reports `Bootstrapped 100%`.
- Exit IP/country are queried through that Tor Instance's own SOCKS listener. No system proxy changes are made by default.
- Tor's executable and pluggable-transport executables remain external runtime dependencies, consistent with CoreDeck's existing no-core-bundling policy. A dependency screen may show which optional executable is missing and where it was searched for.

## Tor runtime configuration

Initial engine: Tor Classic (the Tor Project's supported daemon), supervised as a per-Instance child process.

For each Tor Instance, generate a private torrc/config under CoreDeck's application data directory, keyed by stable Instance UUID. Minimum settings:

- `DataDirectory` unique to that Instance.
- `SocksPort 127.0.0.1:<instance socks port>`.
- `HTTPTunnelPort 127.0.0.1:<instance http port>` where supported/enabled.
- `ControlPort auto`, `CookieAuthentication 1`, and `ControlPortWriteToFile` in the Instance directory. CoreDeck reads the allocated loopback ControlPort from that file; Tor chooses an ephemeral control port independently for each process.
- `UseBridges`, `ClientTransportPlugin`, and `Bridge` entries derived from that Instance's saved options.
- No global proxy, DNS, firewall, or TUN changes in the first proxy-only milestone.

Use the Tor Control Protocol for bootstrap progress, traffic counters, connected bridge/relay diagnostics, and New Identity. Never log bridge fingerprints, bridge credentials, control-cookie contents, or full sensitive bridge lines.

A future Arti engine can implement the same Tor-runtime interface; it must not change the Instance-facing SOCKS contract.

## Bridge management and scanner

Implement a CoreDeck-owned C++ scanner and QML interface, using the public behavior of OnionHop/BridgeHop as design references rather than copying their implementation.

- Bridge input: paste, import/export plain text and torrc lines, and built-in/community source refresh with caching.
- Transport coverage: vanilla, obfs4, webtunnel, snowflake, meek, conjure, and dnstt where usable bridge definitions and required transport binaries are available.
- Scanner results stream as they complete, support cancellation, bounded concurrency, per-probe timeouts, scan history, and per-transport filters.
- Direct endpoints use DNS resolution + TCP connect timing.
- Fronted/broker transports probe the actual broker/front endpoint, not placeholder bridge IPs.
- WebTunnel requires a real WebSocket upgrade check against its configured URL; a successful TLS connection to a CDN front alone is not proof that the bridge works.
- A reachability scan is a preflight signal, not proof of a successful Tor circuit. Show this distinction in the UI.
- Deep verification, where practical, launches the relevant transport client and verifies a real handshake before a bridge is labelled verified.
- Keep source URLs, refresh time, cache freshness, probe method, latency, and error reason visible.
- Smart Connect can be a later milestone: use recent per-network outcomes, bounded attempts, cached bridge fallback, and cancellation; never block the UI while trying strategies.

## Universal SOCKS endpoint and Instance-to-Instance chaining

The current profile Server model already supports ordinary `socks` endpoints, and both core config builders can emit SOCKS outbounds. However, the current resolver only resolves Profile-owned Server IDs; it does not dynamically resolve another CoreDeck Instance's SOCKS port. This is the boundary that must be removed.

Introduce a stable SOCKS endpoint reference model with two sources:

1. External SOCKS endpoint: host, port, optional username/password and remote-DNS behavior.
2. CoreDeck Instance endpoint: stable target Instance UUID. Resolve its current loopback address and SOCKS port at config-build time; never snapshot a port into the referring Server record.

A SOCKS endpoint reference can be used as an ordinary Profile Server and therefore as any ordered Proxy Chain hop. It must work in Xray and sing-box config generation. Do not restrict the target to Tor; Xray, sing-box, Tor, and future managed engines all expose the same SOCKS contract.

Dependency rules:

- Build a directed dependency graph from each Instance to the CoreDeck Instances whose SOCKS endpoints it consumes.
- Detect self-reference and cycles before saving/starting; report the readable dependency path.
- Start upstream dependencies before dependents when the user starts a dependent Instance.
- If an upstream stops or fails, mark dependents as blocked/degraded and prevent silent direct fallback. Do not silently reroute around the selected dependency.
- Stop dependents before an upstream when using Stop All or removing an upstream. Explain affected dependents before destructive actions.
- Support multiple upstream SOCKS dependencies and arbitrary chain depth subject to core capabilities; no hard-coded Tor-only or two-hop restriction.
- Preserve stable UUID references through profile duplication/export/import. When a profile is duplicated, external Instance references remain references to the same Instance unless the user explicitly remaps them.
- Display dependency edges in Instance details and show the actual upstream Instance name and SOCKS port in Chain editor rows.

## UI requirements

All UI remains Qt Quick/QML; no Qt Widgets and no embedded web UI.

- Dashboard: a Tor Instance card uses the same dimensions, status language, and actions as other Instance cards, with Tor bootstrap state, SOCKS port, exit IP/country, bridge/transport and traffic where available.
- Instance creation/editing: offer Tor as a managed engine. Tor does not require a Profile Server selection; it owns its own Tor settings.
- Tor settings: engine, SOCKS/HTTP/Control ports, bridge mode, bridge list, transport binary paths, scanner, scan history, bootstrap/log view, New Identity, and safe defaults.
- Chain editor: allow selecting any Profile Server, external SOCKS endpoint, or CoreDeck Instance SOCKS endpoint. Show target identity and port; retain the selected dependency IDs and order on edit/save.
- No global Server navigation page: Profile-owned Servers and Chains stay in their existing Profile workflow.

## Persistence and migration

- Extend the existing Instance core type enum with Tor without changing the numeric values of existing Xray, sing-box, or External records.
- Store Tor-specific settings in the existing per-Instance `options_json` initially; migrate to dedicated columns/tables only if there is a demonstrated query or integrity need.
- Store bridge lists and scan history in CoreDeck application data/SQLite, not in the project directory.
- Keep one private Tor DataDirectory per Instance UUID and never share it between concurrent Tor processes.
- Migrations must preserve existing Instances, selected Profile/Server IDs, port reservations, and autostart state.

## Test and acceptance matrix

- Repository/registry tests: Tor core type survives database close/reopen; legacy enum values are unchanged; multiple Tor Instances reserve unique SOCKS/HTTP/Control ports.
- Runtime tests: generated torrc has the correct per-Instance ports/data directory, no wildcard bind by default, safe control-cookie auth, and valid bridge/transport directives; process stop cleans up child processes.
- Bootstrap parser tests: progress transitions, 100% completion, bootstrap failure, and unexpected process exit.
- Scanner tests: each transport's endpoint parsing, direct TCP timing, fronted host probing, WebSocket upgrade validation, cancellation, timeout, malformed lines, and private/loopback target rejection.
- SOCKS resolver tests: external endpoint, CoreDeck Instance reference, dynamic port changes, missing target, stopped target, self-cycle, multi-node cycle, and arbitrary-depth dependency graph.
- Config tests: equivalent SOCKS references serialize correctly to Xray and sing-box, including remote DNS and credentials.
- Integration tests: two local SOCKS listeners with a real Xray/sing-box process; Tor integration tests skip cleanly unless a Tor executable and network fixture are explicitly provided.
- UI smoke tests: Tor appears in Dashboard and Instance Manager; start/stop and scanner actions invoke real backend operations; no mock-only controls.
- Release acceptance on Linux: clean build, full CTest, portable QML startup, Tor process start/stop, bridge scan, exit-IP query through Tor, and a Chain using a Tor Instance SOCKS endpoint.

## Upstream research and licensing

Research references:
- OnionHop: https://github.com/center2055/OnionHop
- BridgeHop: https://github.com/center2055/BridgeHop

OnionHop and BridgeHop are GPL-3.0 projects, while CoreDeck is MIT-licensed. Treat them as behavioral/architectural references. Do not copy or link their GPL implementation into CoreDeck without an explicit licensing decision. Implement the scanner and Tor integration independently against Tor's documented protocols, or isolate an optional GPL component only after a deliberate license review.

## Suggested delivery order

1. Universal SOCKS endpoint references and Instance dependency graph (this is required for Tor to participate in Chains safely).
2. Tor as a first-class managed Instance with unique ports, persistent data directory, ControlPort bootstrap state, logs, and dashboard card.
3. Bridge manager and scanner with all transport-aware probe types, source cache, import/export, and saved results.
4. Tor settings, New Identity, exit IP/country, bridge selection, and dependency-aware start/stop.
5. Smart Connect and optional Arti engine after the first four milestones are tested.


## Implementation status — 2026-12-14

Implemented on `master` (code commit `927376ba4646c37d29031eb6a94012940b7acf83`).

### Tor Classic Instance

- Added `CoreType::Tor` without changing the existing Xray, sing-box, or External enum values or requiring a database schema migration.
- Tor can be created as an Instance without a Profile Server selection. It uses the normal Instance lifecycle, autostart, Start/Stop/Restart, logs, process supervision, Dashboard card, SOCKS/HTTP port fields, traffic counters, and exit-IP lookup.
- Each Tor Instance gets its own loopback SOCKS5 and HTTP tunnel ports, private persistent DataDirectory, and cookie-authenticated ControlPort. The ControlPort uses `auto` and is discovered from `ControlPortWriteToFile`.
- Tor bootstrap is distinct from process-running state. CoreDeck only marks Tor ready after parsing `Bootstrapped 100%`.
- Added New Identity through authenticated Tor Control Protocol commands.
- Added exit-node and strict-exit-node settings, configurable Tor executable path, and optional per-transport executable paths. Tor and pluggable transports remain external binaries; no core binaries are bundled.
- Tor process logs redact Bridge directives, fingerprints, and sensitive bridge attributes.

### Bridge manager and scanner

- Added public bridge-source fetching based on the OnionHop bridge collector's published data layout, with primary/mirror fetch, local cache fallback, built-in transport defaults, and IPv4/IPv6 source selection where the source publishes IPv6 lists.
- Added manual bridge editing and clipboard Copy/Paste for bridge import/export.
- Added bounded concurrent scanning, cancellation, per-probe timeout, latency results, and compact persisted scan history.
- Direct transports use endpoint TCP reachability; fronted transports probe the actual front/broker endpoint; WebTunnel verifies its TLS/WebSocket upgrade rather than treating a live CDN front as a verified bridge.
- Scanner output labels reachability as preflight only. Smart Connect orders reachable candidates by latency, tries them one at a time, and verifies success using Tor's real bootstrap state; it advances on bootstrap timeout or process failure.
- Transport executables are auto-detected from PATH or can be set explicitly. A configured bridge whose required transport binary is missing fails early with a clear error.

### Universal SOCKS references and Chain dependencies

- A Profile SOCKS Server can now reference either an external SOCKS endpoint or any CoreDeck Instance by stable UUID.
- The referenced Instance's current loopback SOCKS port is materialized at config-build/test time; the stored Server does not rely on a stale port snapshot.
- Xray and sing-box Chain generation both use the same materialized SOCKS endpoint. TCP tests, Real tests, and Speed tests resolve the current upstream port too.
- Added dependency-graph validation for missing targets and cycles, upstream-first start ordering, Tor-bootstrap readiness gating, downstream-first stop behavior, and no direct/system-proxy fallback.
- Removing an Instance that is still referenced by a Profile SOCKS Server is blocked with the affected references listed. Deleting a Tor Instance also cleans up its private data directory.
- Profile server rows and Chain hop rows show the referenced Instance name and live SOCKS port.

### Deliberate scope boundaries

- The managed engine in this delivery is Tor Classic. Arti/ArtiHop is not implemented yet.
- This is a SOCKS/HTTP proxy Instance; it does not alter system proxy settings and does not add TUN/VPN routing.
- The CI suite does not launch a live Tor daemon or contact public bridges. Runtime acceptance with the user's Tor and pluggable-transport binaries and network remains a local environment check.
- OnionHop and BridgeHop implementation code was not copied or linked. Their GPL-3.0 projects were used as behavioral references. The public bridge collector is used as a bridge-data source only; its code was not incorporated.

### Verification

All four CI workflows passed on code commit `927376ba4646c37d29031eb6a94012940b7acf83`:

| Workflow | Result | Tests |
|---|---|---:|
| Linux CI | Passed | 30/30 Release and 30/30 Debug |
| Windows CI | Passed | 30/30 Release and 30/30 Debug |
| Linux portable | Passed | 30/30; portable QML launch passed |
| Windows portable | Passed | 30/30; portable QML launch passed |

Portable artifacts:
- Linux: https://github.com/majid1605/CoreDeck/actions/runs/49256475002/artifacts/16736625903
- Windows: https://github.com/majid1605/CoreDeck/actions/runs/49256474979/artifacts/16735034651

The CI verifies compilation, unit/integration tests, portable layout, and QML startup. It does not replace a live Tor/bridge acceptance test on the target machine.
