# Standalone Tor Service and Universal SOCKS Dependencies

Status: implementation committed to `master`; automated verification is running. This document supersedes the earlier design that treated Tor as a user-created Instance.

## Product contract

Tor is a single, independent CoreDeck service. It is not a Profile, Server, or user Instance.

- The Dashboard contains one compact Tor service card showing service state, bootstrap progress, exit IP/country, SOCKS and HTTP proxy ports, and traffic counters.
- The Sidebar contains a dedicated **Tor Service** page. Bridge sources, manual bridges, scanning, Smart Connect, transport paths, exit-node policy, executable path, New Identity, and Tor logs live there.
- The regular Instance Manager and New Instance dialog contain only Xray and sing-box.
- Tor has its own persistent service configuration and data directory. It does not create a row in the generic `instances` table.
- Tor is a SOCKS endpoint provider. Any Xray or sing-box Instance may select the Tor service as an upstream SOCKS Server in a Profile; that Server may also be used as any hop in a Chain.
- Tor does not change the system proxy, DNS, firewall, or TUN configuration by default.

## Persistence and migration

The singleton is stored in the dedicated SQLite `tor_service` table through `TorServiceRepository`, using the `TorService` domain record:

- Stable service UUID
- SOCKS and HTTP ports
- Auto-start preference
- Tor options JSON (bridge list, transport executable paths, exit-node policy, Tor executable)

Tor runtime files, Tor DataDirectory, ControlPort file, torrc, and service logs are stored under CoreDeck's dedicated `tor/` application-data directory, not under `instances/<uuid>/`.

On startup, CoreDeck migrates old Tor rows from the generic Instance table into `tor_service`, preserving the UUID, proxy ports, options, auto-start preference, bridge state, Tor DataDirectory, torrc, ControlPort file, and logs. Existing Profile SOCKS references are rewritten to the canonical service UUID when necessary. The migrated rows are then removed from the generic Instance table. New writes of `CoreType::Tor` through `InstanceRepository` are rejected.

The process supervisor and dependency graph currently consume a short-lived internal runtime adapter for the Tor process. This adapter is not persisted, is never exposed in the user Instance list, and cannot be created, edited, duplicated, or deleted through generic Instance actions. The domain and persistence boundary remains `TorService`.

## Runtime lifecycle

Engine: Tor Classic, launched as a supervised child process. Tor and pluggable-transport executables remain external dependencies and are not bundled.

- One loopback SOCKS5 listener and one loopback HTTP tunnel listener are allocated for the service.
- Tor uses `ControlPort auto`, cookie authentication, and `ControlPortWriteToFile`; the control port is independent of the proxy ports.
- Process-running and bootstrap-ready are distinct states. A service is not considered connected until Tor reports `Bootstrapped 100%`.
- Exit-IP requests use the Tor service's own SOCKS listener. Traffic counters are read through the authenticated ControlPort.
- New Identity uses the Tor Control Protocol `SIGNAL NEWNYM`.
- Tor bridge credentials, fingerprints, and sensitive bridge attributes are redacted from logs.
- Changing proxy ports while Tor is running is rejected. Other saved settings indicate that a restart is required to apply runtime changes.
- Auto-start starts the Tor service independently at CoreDeck startup. A dependent Instance can also trigger Tor startup when required.

Arti is not implemented. TUN/VPN routing is not part of this proxy-only service.

## Bridges and transports

The Tor page provides bridge source selection and refresh, a local/manual bridge editor, clipboard copy/paste, bounded asynchronous scans, cancellation, latency results, scan history, and Smart Connect.

Supported bridge transport families in the UI include vanilla, obfs4, Snowflake, WebTunnel, Meek, Conjure, and dnstt, subject to valid bridge lines and installed transport binaries.

A scanner result is explicitly a reachability preflight, not proof that Tor can build a circuit. Smart Connect orders reachable candidates by measured latency, tries them one at a time, and accepts a candidate only after Tor reaches bootstrap 100%. Required transport executables are external and can be auto-detected or configured by path.

## Universal SOCKS dependency contract

A Profile SOCKS Server may reference either:
1. An external SOCKS endpoint; or
2. A CoreDeck-managed endpoint by stable UUID, including any Xray/sing-box Instance or the standalone Tor service.

CoreDeck resolves the referenced endpoint's current loopback address and SOCKS port at config-build and probe time. It does not store a stale port snapshot.

- Dependencies are represented as a directed graph; missing targets, self-reference, and cycles fail closed.
- Upstreams start before dependents. If the Tor service is stopped, crashes, or fails to bootstrap, dependent Instances are stopped or blocked; there is no direct/system-proxy fallback.
- Dependents stop before their upstream endpoint.
- The same dependency resolver is used for Xray and sing-box config generation, TCP/real/speed probes, and exit-IP requests.
- The graph supports arbitrary depth subject to core capabilities; there is no Tor-only target restriction.

## QML surface

All UI is Qt Quick/QML; no Qt Widgets or embedded web UI.

- Dashboard: standalone Tor status card.
- Sidebar: dedicated Tor Service navigation item.
- Tor page: service status, bootstrap progress, exit IP, ports, traffic, executable and transport settings, bridge sources/editor/scanner, Smart Connect, New Identity, and logs.
- Instance creation and Instance Manager: Xray and sing-box only.
- Profile Server editor: Tor Service appears as a CoreDeck SOCKS upstream target when enabled.
- Chain editor: can include the Profile SOCKS Server that references Tor, preserving its stable service UUID.

## Automated verification

A dedicated `TorServiceRepository` unit test covers singleton persistence, restart persistence, removal, and invalid service shapes. The generic Instance repository test now verifies that Tor cannot be persisted as an Instance. Existing Tor config/scanner/control-client and dependency-graph tests remain part of the test suite.

CI is the acceptance gate for compilation, QML module startup, and all unit tests. CI does not launch a live Tor network or validate public bridges; a live Arch Linux acceptance run is still required after pulling the code.
