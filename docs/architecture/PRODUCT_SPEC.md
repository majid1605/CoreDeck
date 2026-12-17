# CoreDeck Product Specification

## Purpose
CoreDeck is a native desktop control plane for multiple independent proxy environments. One application manages many isolated Instances without requiring multiple copies of a GUI client.

## Core concepts
- **Instance:** an isolated runtime boundary with its own core process, configuration, ports, selected Profile/server, logs, and lifecycle.
- **Profile:** a workspace/tab containing its own server collection and subscription sources. Instances may select a Profile; Profiles and Instances are distinct concepts.
- **Server:** a normalized proxy endpoint imported from a supported share link, subscription, or entered manually.
- **Core adapter:** an implementation boundary for Xray, sing-box, or a future compatible runtime.

## Required behavior
1. Create, edit, duplicate, delete, start, stop, and restart Instances independently.
2. Start All and Stop All with per-instance results and clear error reporting.
3. Give each Instance independent SOCKS/HTTP ports and prevent collisions.
4. Persist the default Instance and restore the last active Instance on next launch.
5. Keep Profiles as separate workspaces, each with its own server list and subscription configuration.
6. Support manual server entry, single share-link import, bulk link import, and subscription refresh.
7. Provide a visual chain builder and raw core JSON editing.
8. Preserve unknown JSON fields when editing configurations.
9. Show per-Instance logs, process status, TCP reachability/latency-test results, and Xray StatsService traffic counters.
10. Export and restore a validated SQLite database backup, retaining a safety copy before restore.
11. Keep core adapters extensible; Xray is the first core target and sing-box is the secondary runtime for protocols outside Xray's support.
12. Target Linux and Windows. Portable Linux packaging is a first-class delivery target. Core binaries are excluded from default portable packages; users provide their own Xray/sing-box binaries.

## Non-functional requirements
- No hidden coupling between Instance processes or their runtime state.
- Never report a core as running until process startup is confirmed.
- Validate ports and configuration before launching a core.
- Avoid blocking the UI during process, network, or filesystem operations.
- Persist changes safely and recover from interrupted writes.
- Unit and integration tests are required for domain rules, persistence, configuration generation, and process supervision.

## Current implementation boundary
The application currently provides persistent Instances, Profile/server/subscription workspaces, share-link parsing for VLESS/VMess/Trojan/Shadowsocks/SOCKS/HTTP/Hysteria2/TUIC/AnyTLS/NaiveProxy, subscription HTTP refresh, Xray configuration generation and real Xray smoke validation in CI, independent child-process lifecycle controls, bounded crash-restart backoff, rotating per-Instance logs, visual Xray/sing-box chain editing, raw Xray JSON override editing, per-Instance DNS and additional routing rules, TCP reachability checks, Xray traffic counters, selected-Instance HTTP tunnel measurements, and full backup/restore bundles containing the SQLite snapshot, per-Instance configs/logs and application settings. The sing-box adapter generates Hysteria2, TUIC, AnyTLS and NaiveProxy outbounds, modern userspace WireGuard Endpoints and multi-hop chains; the selected sing-box executable validates generated configs before launch. Core Manager can install the latest stable official Xray and sing-box x86_64 releases after verifying GitHub's published SHA-256 digest, extracting to a staging directory, installing Xray geoip/geosite data, validating the executable before replacement, and preserving relative discovery in portable bundles. Profile-wide sequential SOCKS5 tunnel verification and a versioned schema registry are implemented; schema upgrades are transactional and rollback on failure, with regression tests. Restart-persistence and first-run portable-root isolation regression tests are now covered in CI. Remaining work includes broader provider-specific subscription compatibility tests, long-running crash/restart soak tests, performance profiling, historical core version selection and a multi-vendor core catalogue.
