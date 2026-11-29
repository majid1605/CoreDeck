# Roadmap

## M0 — Clean foundation
- [x] C++20 / Qt6 / CMake project structure.
- [x] Instance domain type and in-memory registry.
- [x] Registry unit tests.
- [x] Initial Linux CI build and tests.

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

## M2 — Xray core integration
- [x] Define a core adapter contract and Xray executable discovery.
- [x] Generate per-Instance SOCKS/HTTP inbound and proxy outbound configs.
- [x] Add configuration validation tests.
- [x] Add isolated asynchronous process supervision per Instance.
- [x] Add process failure and multi-process manager tests.
- [ ] Wire process lifecycle controls into the Instance dashboard.
- [ ] Capture per-Instance logs in a persistent log viewer.

## M3 — Profiles, servers, and subscriptions
- [x] Independent Profile and Server persistence.
- [x] Profile tabs and basic server management UI.
- [x] VLESS, VMess, Trojan, and Shadowsocks share-link parsing.
- [x] Subscription source storage and HTTP refresh.
- [x] Transactional subscription server replacement to avoid duplicates.
- [ ] Subscription refresh scheduling and richer provider format support.

## M4 — Advanced routing
- [ ] Xray chain builder and validation.
- [ ] Raw core JSON editor with unknown-field preservation.
- [ ] Per-Instance DNS and routing rules.

## M5 — Operations and delivery
- [ ] Dashboard, traffic counters, latency tests.
- [ ] Backup and restore; crash recovery.
- [ ] Linux portable package and Windows portable ZIP.
- [ ] End-to-end tests, performance profiling, release documentation.
