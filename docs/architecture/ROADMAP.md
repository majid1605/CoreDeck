# Roadmap

> Repository policy: GitHub Actions workflow definitions are retained for future use and are manual-only (`workflow_dispatch`). Push and pull-request triggers are intentionally disabled. Do not dispatch workflows or execute tests unless the maintainer explicitly requests it.

## M0 — Clean foundation
- [x] C++20 / Qt6 / CMake project structure.
- [x] Instance domain type and registry.
- [x] Unit-test suite and CTest registration.
- [x] Linux and Windows build/test workflow definitions are retained as manual-only workflows; automatic triggers are disabled.

## M1 — Persistent Instance management
- [x] SQLite persistence and uniqueness/port constraints.
- [x] Load saved Instances and create a Default Instance.
- [x] Remember last active Instance.
- [x] Persist per-Instance auto-start preference and restore auto-start Instances when CoreDeck launches.
- [x] Port probing and collision-free port pairs.
- [x] Persist selected Profile and Server per Instance.
- [x] Edit and delete UI; duplicate Instance action; independent Instance context menu.

## M2 — Xray core integration
- [x] Core adapter contract and Xray executable discovery.
- [x] Per-Instance Xray configuration generation.
- [x] Independent QProcess supervision.
- [x] Start/Stop and Start All/Stop All UI controls.
- [x] Process state persistence and error reporting.
- [x] Persistent per-Instance log viewer.
- [ ] Real-core configuration smoke test (test implementation only; do not execute in GitHub automation).

## M3 — Profiles, servers, and subscriptions
- [x] Independent Profile and Server persistence.
- [x] Profile tabs and basic server management UI.
- [x] VLESS, VMess, Trojan, and Shadowsocks share-link parsing.
- [x] Subscription storage and HTTP refresh.
- [x] Transactional subscription server replacement.
- [x] Automatic refresh according to each subscription's configured interval.
- [x] Share-link parser compatibility tests for supported Xray and sing-box URI schemes.
- [x] Edit, enable/disable, and reorder servers; server context menu and double-click editing.
- [x] Duplicate Profile with its subscriptions and servers.

## M4 — Advanced routing
- [x] Visual Xray chain builder with ordered hop selection and per-Instance persistence.
- [x] Raw JSON override editor with validation and preservation of unknown fields.
- [x] Per-Instance DNS and additional routing rules with persistent JSON validation.
- [x] sing-box adapter and runtime launch path for supported single-server protocols.
- [x] sing-box config generation for Hysteria2, TUIC, AnyTLS and NaiveProxy, with validation by the selected binary before launch.
- [x] Modern userspace sing-box WireGuard Endpoint routing and ordered multi-hop sing-box chains using outbound detours.
- [x] Cross-Core integration test definitions exist; execution/verification is intentionally not performed by GitHub automation.
- [ ] External core adapters.
- [x] Xray and sing-box executable selection, version validation, and persisted custom paths in Core Manager.

## M5 — Operations and delivery
- [x] Sequential TCP reachability and latency tests with per-server results (clearly labeled TCP, not ICMP).
- [x] Per-Instance Xray StatsService traffic-counter polling.
- [x] Selected-Instance HTTP tunnel verification and configurable download/upload measurements through its SOCKS5 inbound.
- [x] Sequential SOCKS5 tunnel verification for every enabled server in a Profile, using the matching Xray/sing-box core, configurable HTTP probe URL, progress and cancellation.
- [x] Consistent SQLite backup export using VACUUM INTO.
- [x] Validated restore workflow with schema checks and a pre-restore safety copy.
- [x] Bounded crash recovery: unexpected non-zero exits trigger up to three automatic restarts with 1s/3s/8s backoff; clean stops are not restarted.
- [x] Per-Instance rotating text logs (5 MiB active file plus three retained rotations).
- [x] Linux portable tar.gz packaging scripts/configuration are present; GitHub workflow definitions are retained as manual-only; automatic triggers are disabled.
- [x] Windows portable ZIP packaging scripts/configuration are present; GitHub workflow definitions are retained as manual-only and automatic triggers are disabled.
- [x] Portable directory layout and QML startup smoke test definitions exist; workflow definitions are manual-only; do not dispatch them unless explicitly requested.
- [x] Restart-persistence regression tests for Instance, last-active preference, Profile, Server and Subscription records.
- [x] First-run portable data-root isolation test proving separate installations do not share SQLite state.
- [x] Complete backup bundle of SQLite + per-Instance generated/override JSON + logs + application settings, with manifest validation and pre-restore file/database safety copies.
- [x] Versioned schema migration registry for Instance (v1) and Profile/Subscription (v2) storage.
- [x] Transactional Instance and Profile/Subscription schema upgrades with automatic rollback on failure and regression tests for partial-upgrade failures.
- [x] Linux and Windows portable build, unit-test, deployment verification and packaging definitions exist; automatic workflow triggers are disabled; no workflow run is implied.
- [ ] Long-running end-to-end tests, crash/restart soak testing and performance profiling.

## M6 — UI polish and core operations
- [x] Standard File/View/Profiles/Add/Tools menus with protocol-specific Add > Server actions.
- [x] Persisted toolbar presentation modes: icon + text, icons only, text only, hidden.
- [x] Compact toolbar with primary actions; advanced actions remain in menus.
- [x] Multi-core manager with Xray and sing-box executable selection and version validation.
- [x] Refreshed desktop theme, improved table presentation, and scrollable protocol-specific server editor.
- [x] Latest stable official Xray/sing-box release installation with published SHA-256 verification, staging extraction, executable validation and rollback-safe replacement.
- [x] Install Xray geoip/geosite data and preserve relative core discovery when a portable folder is moved.
- [ ] Historical version selection, multi-vendor catalogue and signed release provenance.


## Packaging policy
- Core binaries are excluded from default Linux and Windows portable downloads. Users place their own cores in `cores/` or configure an executable path.


## Strategic roadmap — multi-core and transport intelligence

The product roadmap is organized around independent runtime engines, protocol/transport capabilities, network tools, connection intelligence, and network management. A protocol name must never be treated as a core or transport unless it is implemented at that layer.

### Phase 1 — Stabilize existing engines
- [x] Introduce a shared Core Capability Registry separating protocols, transports, security modes, and runtime features.
- [x] Add registry regression tests and register them with CTest.
- [x] Register Xray/sing-box config generation, chain resolution, and share-link parser tests with CTest.
- [x] Add ShadowTLS share-link parsing with validation for versions 1–3.
- [x] Verify generated Xray protocol/transport JSON against pinned real Xray binaries on Linux and Windows (Xray 26.11.9; VLESS TLS/REALITY+Vision/XHTTP/WebSocket, VMess gRPC, Trojan, Shadowsocks, SOCKS and HTTP).
- [x] Verify sing-box config generation against pinned sing-box 1.13.0 and 1.14.9 releases on Linux and Windows; expose remaining version-specific capability limits in the editor as a follow-up.
- [x] Persist Tor bridge candidates, tested results, scan history and opaque future options; scanner supports transport/status filtering, multi-select, bounded async probes and cancellation. Connected status is gated by a successful SOCKS request to check.torproject.org with IsTor=true. Live bridge/bootstrap acceptance on the user's network remains a manual runtime check.
- [x] Preserve Profile DNS and routing JSON (including unknown fields) in version-1 Profile archives; preserve complete per-Server settings and remap Profile-owned Chain/Dial-through IDs on import. Xray raw outbound round-trip is retained.
- [x] Add full Xray/sing-box JSON import/export in the Instance Config Editor. Imported source text is preserved verbatim (including unknown future fields); selected-Core structural validation runs on import and save. This is a raw Instance config workflow, not an outbound-to-Profile-Server converter.
- [x] Accept valid sing-box configs with optional inbounds/route sections and any existing route.final outbound/endpoint tag; reject malformed structures and dangling final tags.
- [ ] Add cross-core chain smoke tests with real Xray and sing-box binaries (bidirectional Xray → sing-box and sing-box → Xray SOCKS traffic test added; not executed by GitHub automation).

### Phase 2 — Expand sing-box protocol coverage
- [x] Hysteria2, TUIC, AnyTLS, NaiveProxy, Shadowsocks and ShadowTLS config-builder coverage exists in the current codebase.
- [x] Validate each generated Instance configuration with the exact selected Xray/sing-box executable before starting its listener; report the selected binary's validation output for version-specific rejection.
- [ ] Expose per-protocol unsupported-version reasons in the server editor before save.
- [ ] Complete protocol-specific share-link import/export fixtures and round-trip tests.
- [ ] Add a capability-aware server editor so unsupported combinations are not offered.

### Phase 3 — Connection Intelligence
- [ ] Independent TCP, tunnel verification, and speed measurements with distinct result types.
- [ ] Bounded parallel testing with cancellation and per-host concurrency limits.
- [x] Persisted per-Server TCP/real/speed test history with timestamps, status, metric and result; newest-first query with 500-row retention. Core version is not yet attached to individual rows.
- [x] Deterministic, opt-in best-overall / lowest-TCP / highest-speed ranking in Profile Manager; explicit Use Best action only changes the active Instance when it belongs to the displayed Profile.

### Phase 4 — Advanced network management
- [ ] AmneziaWG integration assessment and supported-core decision.
- [ ] Xray XHTTP combinations and REALITY/Vision regression coverage.
- [ ] Advanced routing, DNS policy, and TUN lifecycle management.

### Phase 5 — CoreDeck-native transport and network intelligence
- [ ] Implement endpoint discovery, active probes, connection scoring and compatible fallback inside CoreDeck.
- [ ] Complete WARP identity provisioning and native MASQUE through the selected sing-box-lx core.
- [ ] Complete version/build-tag-aware AmneziaWG, XHTTP and REALITY compatibility.
- [ ] Keep Tor pluggable transports within the Tor core integration; do not add standalone VPN/proxy client runtimes.
- [ ] Implement DNS leak protection, Kill Switch and Linux Global TUN in CoreDeck.

### Registry policy
The registry is descriptive metadata, not a substitute for runtime validation. Core version/build tags can remove or change features; before launch, CoreDeck must validate generated configuration with the selected executable. Unknown external cores must not be presented as supporting a feature until capabilities are explicitly discovered or configured.

## M7 — General stability and maintainability

> For the current verified audit, P0–P4 priorities and acceptance criteria, see [PROJECT_AUDIT_AND_PRIORITY.md](../PROJECT_AUDIT_AND_PRIORITY.md).
- [x] Keep Linux/Windows CI and Portable workflow definitions available for future manual dispatch; automatic push/pull-request triggers remain disabled.
- [x] Split Instance, Profile, Server, backup UI, view-state properties, settings, preferences, model, logs, traffic, and Core Manager controller responsibilities into dedicated translation units.
- [x] Remove unused placeholder/no-op QML facade methods and legacy invokable exposure while retaining C++ APIs; move default Profile target resolution and Profile/initial Subscription creation into C++, and consolidate duplicate Instance settings persistence behind one atomic API.
- [x] Batch per-Server test results, per-Subscription Server counts, and Instance Profile/Server view data instead of repeated full-list reads.
- [x] Validate backup companion manifests strictly before restoring files; reject unknown, duplicate, non-string, missing, symlink, or wrong-type entries.
- [x] Add regression coverage for malformed backup manifests, default Profile target resolution, Profile detachment, atomic Profile/Subscription creation, atomic Instance settings, Follow System persistence, and custom core path metadata; tests are authored but not executed.
- [x] Persist manual light/dark mode toggles independently from saved theme presets, add a native system-appearance preference, and apply RTL mirroring from the application root and modal content layouts.
- [x] Let portable Linux users override the default XWayland Qt backend with an explicit Wayland selection.
- [x] Complete the general ApplicationController split for non-runtime responsibilities; the facade now coordinates runtime lifecycle while dedicated units own management, models, preferences, backup UI, settings, logs, traffic, and Core Manager concerns. Unused legacy invokables remain C++-callable but are no longer exposed to QML.
- [x] Apply RTL direction to the application root, shared layouts, and modal content layouts; visual confirmation on a running desktop remains a manual release check.
- [x] Keep portable Linux/Windows deployment verification fixtures and manual-only workflows available; no build, test, or workflow execution was performed.
