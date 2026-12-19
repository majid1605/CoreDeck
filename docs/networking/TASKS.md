# Advanced Networking — Implementation Tasks

This plan is based on the source review of CoreDeck master and the upstream projects linked in the four-language guides. Checkboxes describe repository work, not promises about upstream behavior.

## Research baseline

- [x] Review CoreDeck's current adapters, builders, share-link parser, capability registry, roadmap and dependency/license policy.
- [x] Review Aether's Linux engine, CLI, identity provisioning, MASQUE H2/H3, endpoint scan, SOCKS exposure, settings and AGPL/trademark terms.
- [x] Review L×Box protocol documentation and its sing-box-lx engine integration.
- [x] Review sing-box-lx stable and prerelease schema differences for MASQUE.
- [x] Review AmneziaWG 1.x/2.0/3.x differences and build-tag requirements.
- [x] Review Hysteria 2 obfuscation and UDP limitations.
- [x] Distinguish MASQUE CONNECT-UDP (RFC 9298) from CONNECT-IP (RFC 9484).
- [x] Review Cloudflare WARP behavior and privacy limitations.
- [x] Review censorship measurement research for Iran, Russia and China.
- [x] Publish guides in Persian, English, Russian and Simplified Chinese.

## Phase 0 — Dependency and version policy

- [ ] Define a supported sing-box-lx stable release pin for each supported OS/architecture.
- [ ] Verify release assets and SHA-256 files; never install an unverified binary.
- [ ] Add a distinct Core Manager provider for sing-box-lx; do not silently replace upstream sing-box.
- [ ] Define an optional Aether external-runtime provider with explicit user installation/verification.
- [ ] Review AGPL-3.0-only, GPL-3.0 and Aether trademark implications before redistributing any third-party source or binary.
- [ ] Record core version, build tags, architecture, checksum and source in installed-core metadata.

## Phase 1 — Capability discovery and protocol models

- [ ] Extend the capability registry with build-tag-aware MASQUE, AmneziaWG, XHTTP and REALITY key-share capabilities.
- [ ] Detect exact engine version and native schema/checker support before showing protocol controls.
- [ ] Add first-class WARP/MASQUE profile data with secret-aware persistence.
- [ ] Add AmneziaWG configuration model and import support for supported .conf formats.
- [ ] Add MASQUE URI import/export only after the selected schema is pinned.
- [ ] Preserve unknown JSON fields during import/edit/export.
- [ ] Add version-aware Hysteria2 Salamander/Gecko capability handling; never infer Gecko support from generic Hysteria2 support.
- [ ] Add VLESS/REALITY validation for UUID, SNI, public key, short ID, fingerprint, flow, transport and hybrid key-share mode.
- [ ] Add explicit unsupported-version/build-tag diagnostics.

## Phase 2 — WARP service and native MASQUE

- [ ] Implement Aether process manager: locate executable, configure isolated data path, start/stop/restart, log redaction and exit handling.
- [ ] Bind Aether SOCKS/HTTP listeners to loopback only; prevent accidental LAN exposure.
- [ ] Persist WARP identity with restrictive filesystem permissions; avoid exposing private keys in UI/logs/export.
- [ ] Add WARP settings for transport (Smart/MASQUE/WireGuard), H2/H3, scan mode, IP family, endpoint override, reconnect, MTU/keepalive and supported obfuscation options.
- [ ] Add real data-plane verification through the WARP local proxy and exit-IP lookup.
- [ ] Expose the managed WARP SOCKS endpoint as a selectable chain hop.
- [ ] Implement native sing-box-lx MASQUE outbound and its version-specific config schema.
- [ ] Implement WARP registration/key provisioning only with a documented, reviewed protocol and secure secret handling.
- [ ] Do not assume arbitrary SNI or a generic detour makes WARP reachable.

## Phase 3 — AmneziaWG and anti-DPI capabilities

- [ ] Add AWG 1.x/2.0/3.x settings only where the selected engine implements the matching version.
- [ ] Validate interdependent parameters and reject invalid ranges before launch.
- [ ] Ensure AWG never silently falls back to plain WireGuard.
- [ ] Add current Xray REALITY hybrid-key-share compatibility when supported by the selected core.
- [ ] Keep TCP TLS fragmentation separate from QUIC and UDP obfuscation.
- [ ] Add a bounded connection strategy: endpoint probes, real handshake, HTTP data-plane check, latency, throughput, loss and stability.
- [ ] Add per-network last-known-good state with revalidation after network changes.
- [ ] Clearly distinguish TCP connect, tunnel verification and speed-test results.

## Phase 4 — DNS routing and leak protection

- [ ] Introduce typed DNS policies with per-rule resolver, transport, detour and bootstrap behavior.
- [ ] Prevent DNS bootstrap loops and resolver leakage outside the selected tunnel.
- [ ] Add IPv4 and IPv6 route-policy handling.
- [ ] Add DNS, IPv4 and IPv6 leak diagnostics.
- [ ] Implement firewall/route state transactions with rollback on startup failure or crash.
- [ ] Add normal and strict Kill Switch modes with explicit fail-open/fail-closed behavior.
- [ ] Verify route cleanup after forced termination and application restart.

## Phase 5 — Proxy and Global TUN

- [ ] Keep Proxy mode separate from Global TUN in domain state and UI.
- [ ] Implement a dedicated Linux TUN/network service with explicit privilege handling.
- [ ] Enforce a single Global TUN owner across all CoreDeck Instances.
- [ ] Implement route, policy-routing, DNS and nftables setup/restore as one transaction.
- [ ] Ensure other Instances remain usable in Proxy mode and chain hops.
- [ ] Add startup, reconnect, crash, shutdown and rollback integration tests.
- [ ] Do not mark Global mode active until the interface, routes, DNS and data plane are verified.

## Phase 6 — Documentation and verification

- [x] Create Persian, English, Russian and Simplified Chinese networking guides.
- [x] Document protocol distinctions and known limitations.
- [ ] Add screenshots and step-by-step UI instructions after the UI is implemented.
- [ ] Add import/export round-trip tests for each supported format.
- [ ] Add config validation tests against supported core versions.
- [ ] Add tests for secret redaction, file permissions and loopback-only listeners.
- [ ] Add integration tests for WARP, MASQUE H2/H3, AWG, DNS and Global TUN.
- [ ] Update the guides with actual UI field names and tested compatibility matrix.
- [ ] Do not execute tests or builds unless explicitly requested by the maintainer; never report tests as passed without captured output.

## Implementation order

1. Core Manager/provider and capability discovery.
2. Aether managed WARP service (fastest route to a working WARP profile and chain hop).
3. Native sing-box-lx MASQUE and WARP profile support.
4. AmneziaWG and REALITY version compatibility.
5. DNS policy and leak protection.
6. Single-owner Global TUN and Kill Switch.

## Acceptance rule

A feature is complete only when its UI, backend operation, persistence, native core validation, error handling, documentation and tests all exist. A visual control or a generated config that has not passed the selected core's native checker is not a completed feature.
