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
- [ ] Real Xray smoke test in CI using a pinned test binary.

## M3 — Profiles, servers, and subscriptions
- [x] Independent Profile and Server persistence.
- [x] Profile tabs and basic server management UI.
- [x] VLESS, VMess, Trojan, and Shadowsocks share-link parsing.
- [x] Subscription storage and HTTP refresh.
- [x] Transactional subscription server replacement.
- [x] Automatic refresh according to each subscription's configured interval.
- [ ] Provider format compatibility tests.
- [x] Edit, enable/disable, and reorder servers; server context menu and double-click editing.\n- [x] Duplicate Profile with its subscriptions and servers.

## M4 — Advanced routing
- [x] Visual Xray chain builder with ordered hop selection and per-Instance persistence.
- [x] Raw JSON override editor with validation and preservation of unknown fields.
- [x] Per-Instance DNS and additional routing rules with persistent JSON validation.
- [ ] sing-box and external core adapters.

## M5 — Operations and delivery
- [x] Sequential TCP reachability and latency tests with per-server results.\n- [x] Per-Instance Xray StatsService traffic-counter polling.\n- [ ] Full tunnel-level server checks.
- [x] Consistent SQLite backup export using VACUUM INTO.\n- [x] Validated restore workflow with schema checks and a pre-restore safety copy.\n- [ ] Crash recovery.
- [x] Add Linux AppImage packaging workflow (artifact verification pending).
- [x] Add Windows portable ZIP packaging workflow (artifact verification pending).
- [ ] Windows CI, end-to-end tests, performance profiling, release documentation.
