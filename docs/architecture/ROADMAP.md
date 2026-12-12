# Roadmap

## M0 — Clean foundation
- [x] C++20 / Qt6 / CMake project structure.
- [x] Instance domain type and registry.
- [x] Unit tests and Linux CI.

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
- [x] Real Xray configuration smoke test in CI using a pinned test binary.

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
- [x] Cross-Core Chain smoke validation with pinned Xray and sing-box binaries on Linux and Windows CI.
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
- [x] Add Linux AppImage packaging workflow (artifact verification pending).
- [x] Add Windows portable ZIP packaging workflow (artifact verification pending).
- [x] Portable Linux and Windows relocated-launch smoke tests in CI.
- [x] Restart-persistence regression tests for Instance, last-active preference, Profile, Server and Subscription records.
- [x] First-run portable data-root isolation test proving separate installations do not share SQLite state.
- [x] Complete backup bundle of SQLite + per-Instance generated/override JSON + logs + application settings, with manifest validation and pre-restore file/database safety copies.
- [x] Versioned schema migration registry for Instance (v1) and Profile/Subscription (v2) storage.
- [x] Transactional Instance and Profile/Subscription schema upgrades with automatic rollback on failure and regression tests for partial-upgrade failures.
- [x] Linux and Windows portable build, unit-test, relocated-launch and artifact packaging checks in CI.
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


## Next priorities — execution order (2026-12-12)

These priorities supersede older UI-redesign references. They are ordered by user impact and dependency. Do not mark an item complete without a reproducible test result; UI work also requires running-app verification.

### P0 — Restore dependable daily operation

1. **P0-1: Portable application launch.** Reproduce and fix the QtQuick.Controls QML plugin/import deployment failure in a clean Linux portable package. Verify the actual `CoreDeck` launcher, not only the C++ executable or build target.
2. **P0-2: Proxy Chain persistence.** Fix the reported case where editing an existing Chain loses or hides its member servers. Preserve ordered stable Hop IDs through open, edit, save, reload, subscription refresh, application restart, and backup/restore. Add repository and UI regression tests.
3. **P0-3: Server diagnostics must be distinct and observable.** Make TCP reachability/latency, real tunnel verification, and speed measurement separate operations with independent result fields, progress, cancellation, timestamps, and clear errors. Verify that every UI action starts the intended backend operation and returns a visible result.
4. **P0-4: Freeze and memory investigation.** Reproduce the reported UI freezes and high memory use with representative Profile/Server/Instance counts. Capture CPU/RAM profiles and identify the actual hot path before optimizing.

### P1 — Fix structural causes and scale

5. **P1-1: Remove business logic from `App.qml`.** Keep it as a thin presentation/state adapter; move Profile/Server/Chain rules, data transformations, test orchestration, and routing defaults into typed C++ services.
6. **P1-2: Decompose `ApplicationController`.** Split its responsibilities into focused controllers/services (Instance, Profile/Server, Chain, Subscription, Core, Diagnostics, Traffic, Backup, Settings) without changing behavior in one large rewrite. Remove duplicate UI-facing APIs after callers and tests are migrated.
7. **P1-3: Replace repeated full-list reconstruction.** Measure and reduce repeated `instancesData`/`profilesData` rebuilding, per-Profile N+1 server/subscription queries, and unnecessary polling. Introduce suitable `QAbstractListModel` models where profiling demonstrates value.
8. **P1-4: Add QML-level regression coverage.** Test QML module loading, page navigation, dialogs, Chain editing, server diagnostics, theme switching, and long lists. Fix test registration so QML tests run against the same module/import configuration as the app.
9. **P1-5: Complete the current UI QA pass.** Verify every existing screen and dialog in dark/light mode at minimum and normal window sizes. Fix functional or visual defects in the existing design; do not redesign from legacy assets.

### P2 — Reliability, delivery, and maintainability

10. **P2-1: Make CI authoritative.** Ensure Linux and Windows configure/build/CTest and portable launch checks run on every relevant change. Publish clear status and retain test artifacts/logs.
11. **P2-2: Add end-to-end and soak tests.** Cover concurrent Instances, crash/restart recovery, long-running traffic, subscription refresh, and backup/restore under load.
12. **P2-3: Reconcile documentation and task status.** Keep README, Architecture, Roadmap, Task Tracker, and UI Specification aligned with code and successful test evidence.
13. **P2-4: Improve accessibility and localization.** Verify keyboard/focus behavior, readable contrast, and RTL layout without changing the established visual design.

### P3 — Later enhancements

14. **P3-1: Broader platform/architecture support.** Evaluate ARM64 core acquisition and packaging after x86_64 launch/runtime behavior is stable.
15. **P3-2: Native Wayland and packaging refinements.** Evaluate platform-native launch paths and deployment trade-offs after the portable QML plugin issue is resolved.
16. **P3-3: Core release provenance and historical versions.** Add only after current Core Manager install/rollback behavior is fully tested.

**Execution rule:** complete P0 in order before broad refactoring or new features. Each item must have a focused commit on `master`, related automated tests, and a real application verification where applicable.

## Packaging policy
- Core binaries are excluded from default Linux and Windows portable downloads. Users place their own cores in `cores/` or configure an executable path.
