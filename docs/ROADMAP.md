# Roadmap

## M0 — Clean foundation
- [x] Establish C++20 / Qt6 / CMake project structure.
- [x] Define the first Instance domain type.
- [x] Implement in-memory registry validation.
- [x] Add unit tests for registry rules.
- [ ] Verify Linux and Windows CI builds.

## M1 — Persistent Instance management
- [ ] SQLite database and schema migrations.
- [ ] Repository interfaces and integration tests.
- [ ] Default Instance creation and last-active restoration.
- [ ] Port allocator with OS-level availability checks.

## M2 — Core process supervision
- [ ] Xray adapter and executable discovery.
- [ ] Per-Instance config generation and validation.
- [ ] Independent QProcess lifecycle and log capture.
- [ ] Start/stop/restart and bulk operations.

## M3 — Profiles and servers
- [ ] Profile workspace model and UI tabs.
- [ ] Server model and manual creation.
- [ ] Share-link parser and bulk import.
- [ ] Subscription providers, refresh, and safe updates.

## M4 — Advanced routing
- [ ] Xray chain builder and validation.
- [ ] Raw JSON editor with unknown-field preservation.
- [ ] Per-Instance DNS and routing rules.

## M5 — Operational UI
- [ ] Dashboard, logs, traffic counters, latency tests.
- [ ] Backup and restore.
- [ ] Startup preferences and crash recovery.

## M6 — Delivery
- [ ] Linux portable AppImage or equivalent.
- [ ] Windows portable ZIP.
- [ ] End-to-end tests, performance profiling, release documentation.
