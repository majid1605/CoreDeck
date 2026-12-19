# Advanced Networking — Implementation Tasks

This plan follows the CoreDeck architecture rule: CoreDeck manages supported protocol engines (Xray, sing-box/sing-box-lx and Tor where applicable). All orchestration, diagnostics, discovery, connection strategy, persistence, UI and Linux networking integration are implemented in CoreDeck itself.

CoreDeck must not embed or supervise third-party VPN/client applications as additional transports. Lantern, Psiphon, Aether and similar standalone clients are not runtime dependencies, managed services, or chain-hop providers. Reuse of protocol specifications and interoperable core capabilities is allowed; importing another application's service layer is not.

## Architecture decision — 2026-12-19

- [x] Use protocol cores as execution engines only; keep product behavior and service management in CoreDeck.
- [x] Exclude Lantern Headless, Psiphon CLI, Aether and similar standalone clients from the runtime architecture.
- [ ] Keep a clear adapter boundary for Xray, upstream sing-box, sing-box-lx and Tor; do not make a fork-specific feature appear available on an incompatible engine.
- [ ] Implement CoreDeck-owned transport orchestration, endpoint discovery, active probing, connection scoring, fallback and last-known-good selection.
- [ ] Implement CoreDeck-owned WARP identity provisioning only after its protocol, API terms and secure credential flow have been reviewed; use native sing-box-lx MASQUE/WireGuard capabilities for data plane execution where supported.
- [ ] Implement CoreDeck-owned Linux TUN, DNS, route, firewall and Kill Switch management; do not delegate these responsibilities to another desktop client.
- [ ] Keep every local proxy listener loopback-only unless the user explicitly configures otherwise.

## Implementation progress — 2026-12-19

### Implemented in CoreDeck master (not yet build- or test-verified)

- Added a separate sing-box-lx release provider in Core Manager; it selects a stable architecture-matched asset, verifies the published SHA-256 digest and exact archive size, stages extraction, checks the executable version, and replaces the managed binary with rollback.
- Added Linux x86_64, ARM64, ARMv7 and 386 asset selection; Windows x64, ARM64 and legacy 386 selection.
- Added an explicit Core Manager switch to choose sing-box-lx as the sing-box runtime. The upstream sing-box remains the default unless the user selects the fork.
- Added capability entries and config generation for WARP/MASQUE, XHTTP and optional REALITY `key_share`; MASQUE and XHTTP generation are blocked unless sing-box-lx is selected.
- Added AmneziaWG endpoint-field mapping for junk, padding, header, decoy and v3 header-protection settings. Those fields are rejected when the upstream sing-box runtime is selected.
- Added unit-test cases for release asset naming, capability discovery, MASQUE, XHTTP and AmneziaWG. Tests were written but intentionally not executed.

### Not complete yet

- The sing-box-lx provider currently tracks the latest stable upstream release; a reviewed version pin and explicit compatibility matrix are still needed.
- The CoreDeck capability registry currently gates fork-specific features by the selected runtime, not by probing the installed binary's exact build tags. Native `sing-box check` must validate generated configs before launch; exact version/build-tag detection is still required.
- WARP identity registration/key provisioning is not implemented. MASQUE profile creation currently requires the user to supply WARP private/public DER keys and assigned IP prefixes.
- CoreDeck-native endpoint discovery, network fingerprinting, active DPI/connectivity diagnostics, transport selection, fallback and connection recovery are not implemented.
- CoreDeck-native DNS policy, leak prevention, IPv4/IPv6 routing, Kill Switch and Global TUN transaction management are not implemented.
- Tor remains a separately managed CoreDeck subsystem, not an ordinary removable Instance; its bridge acquisition, transport lifecycle, diagnostics and chain integration must remain implemented in CoreDeck around the Tor core.
- No standalone third-party client (including Lantern, Psiphon or Aether) is to be integrated as a managed runtime or chain hop.

### Research references

- [sing-box-lx stable release](https://github.com/Leadaxe/sing-box-lx/releases/latest)
- [sing-box-lx feature and configuration reference](https://github.com/Leadaxe/sing-box-lx)
- [IRBlock — USENIX Security 2025 measurement of Iran's filtering](https://www.usenix.org/conference/usenixsecurity25/presentation/tai)
- [Tor Project guidance for censored regions, including Iran and China](https://support.torproject.org/tor-browser/circumvention/connecting-from-censored-regions/)

## Research baseline

- [x] Review CoreDeck's current adapters, builders, share-link parser, capability registry, roadmap and dependency/license policy.
- [x] Review sing-box-lx feature and configuration surface.
- [x] Review sing-box-lx stable and prerelease schema differences for MASQUE.
- [x] Review AmneziaWG 1.x/2.0/3.x differences and build-tag requirements.
- [x] Review Hysteria 2 obfuscation and UDP limitations.
- [x] Distinguish MASQUE CONNECT-UDP (RFC 9298) from CONNECT-IP (RFC 9484).
- [x] Review Cloudflare WARP behavior and privacy limitations.
- [x] Review censorship measurement research for Iran, Russia and China.
- [x] Publish guides in Persian, English, Russian and Simplified Chinese.

## Phase 0 — Core and version policy

- [ ] Define a supported sing-box-lx stable release pin for each supported OS/architecture.
- [ ] Verify release assets and SHA-256 files; never install an unverified binary.
- [ ] Keep upstream sing-box and sing-box-lx as distinct providers; do not silently replace upstream sing-box.
- [ ] Record core version, build tags, architecture, checksum and source in installed-core metadata.
- [ ] Probe exact engine version, build tags and native schema support before enabling protocol controls.
- [ ] Preserve license notices and source obligations for every distributed core.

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

## Phase 2 — CoreDeck-native WARP and MASQUE

- [ ] Implement WARP identity provisioning in CoreDeck only after reviewing the registration protocol, service terms and secure credential lifecycle.
- [ ] Persist WARP identity with restrictive filesystem permissions; never expose private keys in UI/logs/export.
- [ ] Add WARP profile settings for supported transport, H2/H3, IP family, endpoint override, reconnect and MTU/keepalive.
- [ ] Implement native sing-box-lx MASQUE outbound and its version-specific config schema.
- [ ] Add real data-plane verification through the selected CoreDeck Instance and exit-IP lookup.
- [ ] Expose eligible CoreDeck-managed local proxy endpoints as selectable chain hops.
- [ ] Do not assume arbitrary SNI or a generic detour makes WARP reachable.

## Phase 3 — CoreDeck-native anti-DPI and connection strategy

- [ ] Add AWG 1.x/2.0/3.x settings only where the selected engine implements the matching version.
- [ ] Validate interdependent parameters and reject invalid ranges before launch.
- [ ] Ensure AWG never silently falls back to plain WireGuard.
- [ ] Add current Xray REALITY hybrid-key-share compatibility when supported by the selected core.
- [ ] Keep TCP TLS fragmentation separate from QUIC and UDP obfuscation.
- [ ] Implement bounded endpoint discovery and active probes for DNS, TCP, TLS, QUIC/UDP and actual tunnel handshakes.
- [ ] Add HTTP data-plane verification, latency, throughput, loss and stability measurements.
- [ ] Build a transparent connection-scoring and fallback strategy with user-visible reasons.
- [ ] Persist per-network last-known-good state and revalidate after network changes.
- [ ] Clearly distinguish TCP connect, TLS handshake, tunnel verification and speed-test results.
- [ ] Do not claim a transport can bypass a network until the real data plane is verified.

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

- [x] Document protocol distinctions and known limitations.
- [ ] Add screenshots and step-by-step UI instructions after the UI is implemented.
- [ ] Add import/export round-trip tests for each supported format.
- [ ] Add config validation tests against supported core versions.
- [ ] Add tests for secret redaction, file permissions and loopback-only listeners.
- [ ] Add integration tests for WARP, MASQUE H2/H3, AWG, DNS and Global TUN.
- [ ] Update the guides with actual UI field names and tested compatibility matrix.
- [ ] Do not execute tests or builds unless explicitly requested by the maintainer; never report tests as passed without captured output.

## Implementation order

1. Audit and harden the already-added sing-box-lx provider and native config validation.
2. Complete exact core version/build-tag capability detection.
3. Implement CoreDeck-native WARP identity provisioning and MASQUE profile lifecycle.
4. Implement CoreDeck-native endpoint discovery, diagnostics, scoring and fallback.
5. Complete AmneziaWG and REALITY version compatibility.
6. Implement DNS policy, leak protection, Kill Switch and Global TUN.

## Acceptance rule

A feature is complete only when its UI, CoreDeck-owned backend operation, persistence, native core validation, error handling, documentation and tests all exist. A visual control or generated config that has not passed the selected core's native checker is not a completed feature. Standalone third-party client applications are not accepted as substitutes for CoreDeck implementation.
