# Roadmap

## M0 — Clean foundation
- [x] C++20 / Qt6 / CMake project structure.
- [x] Instance domain type and in-memory registry.
- [x] Registry unit tests.
- [x] First Linux CI build and tests passed.

## M1 — Persistent Instance management
- [x] SQLite repository and initial schema.
- [x] Persistence, uniqueness, and port-constraint tests.
- [x] Load saved Instances at application startup.
- [x] Create a persisted Default Instance on first launch.
- [x] Persist Instance creation and deletion.
- [x] Recover stale runtime states after an unclean exit.
- [x] Remember and restore the last selected Instance.
- [x] Probe the OS for available adjacent SOCKS/HTTP port pairs.
- [ ] Edit and reorder Instances.

## M2 — Core integration
- [x] Define a core adapter contract.
- [x] Implement Xray executable discovery and command construction.
- [x] Add structural Xray JSON validation tests.
- [ ] Generate full per-Instance Xray configurations.
- [ ] Independent QProcess lifecycle and log capture.
- [ ] Start/stop/restart and bulk operations.

## M3 — Profiles, servers, and subscriptions
- [x] Define independent Profile and Server domain entities.
- [x] Persist Profiles and profile-scoped server collections.
- [x] Parse VLESS, VMess, Trojan, and Shadowsocks share links.
- [x] Persist subscription sources per Profile and update metadata.
- [x] Validate subscription URLs and refresh intervals.
- [ ] Profile workspace tabs and server management UI.
- [ ] Subscription HTTP fetch, decoding, and safe refresh workflow.

## M4 — Advanced routing
- [ ] Xray chain builder and validation.
- [ ] Raw core JSON editor with unknown-field preservation.
- [ ] Per-Instance DNS and routing rules.

## M5 — Operations and delivery
- [ ] Dashboard, logs, traffic counters, latency tests.
- [ ] Backup and restore; crash recovery.
- [ ] Linux portable package and Windows portable ZIP.
- [ ] End-to-end tests, performance profiling, release documentation.
