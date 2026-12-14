# Tor Instance and Universal SOCKS Dependency Design

Status: implementation plan; not a claim that Tor support is already implemented.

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
- `ControlPort 127.0.0.1:<instance control port>`, `CookieAuthentication 1`, and `ControlPortWriteToFile` inside the private data directory.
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
