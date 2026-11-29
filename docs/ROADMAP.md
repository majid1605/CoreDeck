# Roadmap

## M0 — Clean foundation
- [x] C++20 / Qt6 / CMake project structure.
- [x] Instance domain type and in-memory registry.
- [x] Registry unit tests.
- [x] Linux CI build and tests passed on the first milestone.

## M1 — Persistent Instance management
- [x] SQLite repository and initial schema.
- [x] Repository integration tests.
- [x] Load saved Instances at application startup.
- [x] Create a persisted Default Instance on first launch.
- [x] Persist Instance creation and deletion.
- [ ] Edit and reorder Instances.
- [ ] Default/last-active Instance selection.
- [ ] OS-level port availability checks and transactional allocation.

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
