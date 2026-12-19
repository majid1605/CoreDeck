# CoreDeck Advanced Networking Guide

**Status:** research and integration specification. This document does not claim that the features marked planned are already implemented.

## 1. Design goals

CoreDeck must treat censorship resistance as a collection of independently testable transports and routing capabilities, not as a single “anti-DPI” switch. Networks in Iran, Russia and China do not apply one fixed filter: behavior differs by ISP, mobile/fixed access, destination, time and protocol. A connection that works today may be blocked or degraded later.

The application should therefore:
- test real end-to-end traffic, not only TCP connect, ICMP ping or a successful handshake;
- distinguish endpoint reachability, tunnel establishment, DNS correctness, data-plane transfer and exit-IP verification;
- offer manual controls and an opt-in automatic strategy, with an explanation of what was selected;
- never claim that a setting guarantees bypass or anonymity;
- expose a setting only when the selected core/version actually supports it.

## 2. What the current CoreDeck source already supports

The current `master` source has:
- Xray and sing-box as separate external processes, per-Instance configs and validation by the selected executable;
- VLESS/REALITY, TLS fingerprints and Xray transport settings through the Xray path;
- sing-box Hysteria2, TUIC, AnyTLS, NaiveProxy, ShadowTLS, Shadowsocks, SSH and userspace WireGuard Endpoint generation;
- Hysteria2 share-link parsing and port-hopping settings;
- Xray TLS fragmentation and sing-box TCP/TLS fragmentation modes;
- per-Instance DNS/routing JSON and ordered multi-hop chains;
- Proxy mode through local SOCKS/HTTP listeners.

The current registry and builders do **not** yet provide first-class MASQUE/WARP or AmneziaWG support. Current WireGuard is a userspace sing-box endpoint; it is not a system-wide TUN. There is no global system tunnel manager or complete kill-switch lifecycle yet.

## 3. Protocols and their real limits

### 3.1 VLESS + REALITY

REALITY is a TLS-handshake authentication/transport mechanism used with VLESS; it is not a separate VPN core. CoreDeck must preserve all server parameters exactly: UUID, server name/SNI, public key, short ID, fingerprint, flow and transport. Invalid or incomplete fields must fail validation before launch.

Current Xray and upstream sing-box configurations do not necessarily have identical support for newer Xray extensions. The sing-box-lx fork advertises compatibility work for current Xray REALITY, including the hybrid X25519MLKEM768 key share. That is version-specific behavior and must be gated by the installed core's real `check` result; do not silently rewrite or drop fields.

TLS fragmentation is relevant to TCP/TLS handshakes. It does not apply to QUIC in the same way. Fragmentation, ECH and fingerprints are not interchangeable, and none guarantees that a network will accept a connection.

### 3.2 Hysteria 2

Hysteria 2 is built on QUIC and therefore uses UDP. Its Salamander obfuscation scrambles QUIC datagrams; Gecko additionally fragments/pads handshake datagrams in supported implementations. Neither turns Hysteria2 into TCP. If UDP is completely blocked, Hysteria2 cannot solve that by enabling Salamander or Gecko.

CoreDeck already parses Hysteria2 links and builds sing-box outbounds, including port hopping. The exact obfuscation modes and optional fields must be validated against the selected core version. Do not expose a Gecko option unless the installed engine implements it.

### 3.3 AmneziaWG

AmneziaWG modifies WireGuard's externally visible packet characteristics while retaining WireGuard's cryptographic foundation. It is not a new cipher and does not make the tunnel anonymous. Client and server must use compatible versions and matching obfuscation parameters.

Version families are materially different:
- 1.x: junk packets, padding and substituted message types;
- 2.0: decoy packets and ranges, with additional mimicry;
- 3.x: header protection, content padding and timing variation.

The Amnezia documentation describes 3.1 as a response to newer statistical/behavioral blocking. Vanilla sing-box does not provide the fork's AmneziaWG implementation. The sing-box-lx fork carries AWG in its WireGuard implementation behind the `with_awg` build tag. If that tag is absent, configuration must fail clearly; it must never silently fall back to ordinary WireGuard.

### 3.4 MASQUE is a family, not one tunnel mode

Keep these concepts separate:
- **CONNECT-UDP (RFC 9298):** proxies UDP datagrams through HTTP.
- **CONNECT-IP (RFC 9484):** carries IP packets through HTTP and can provide a full IP tunnel.
- **HTTP CONNECT:** ordinary TCP proxying; it is not by itself MASQUE.

Cloudflare WARP's MASQUE mode uses CONNECT-IP. HTTP/3 runs over QUIC/UDP; HTTP/2 runs over TCP/TLS and can be useful where UDP/QUIC is unavailable. A profile that says “MASQUE” must state whether it is CONNECT-IP or CONNECT-UDP and which HTTP version is selected.

An SNI value is a TLS server name, not a universal DPI bypass switch. Arbitrarily entering an unrelated domain can fail certificate validation, pinning or service routing. CoreDeck should default to the engine/provider's correct SNI and allow overrides only with clear validation and a warning.

## 4. WARP: two integration paths

### 4.1 Aether engine as an external WARP service

The CluvexStudio Aether project is a Rust userspace WARP engine. Its Linux releases include x86_64, ARM64 and ARMv7 builds (glibc and static musl variants). It can run without a kernel VPN driver and exposes a local SOCKS5 proxy. It supports MASQUE over HTTP/3 and HTTP/2, WireGuard, endpoint discovery, data-plane validation, optional traffic obfuscation, routing rules and upstream proxying.

Aether is suitable as a **separate managed WARP service**:
1. CoreDeck locates or explicitly installs a verified external Aether executable.
2. It creates a dedicated private data directory for the WARP identity.
3. It starts Aether with a loopback-only SOCKS bind and user-selected options.
4. It monitors the child process and confirms traffic with an HTTP probe through that SOCKS port.
5. The SOCKS endpoint can be selected as a hop in an ordinary CoreDeck chain.

Important constraints:
- Aether's SOCKS listener has no authentication; bind it to loopback only.
- Persist its identity/config securely; these files contain credentials and private keys.
- Do not expose the listener on LAN interfaces by default.
- Its automatic endpoint scan is a provider feature; CoreDeck must display the selected mode and test result rather than inventing a “best country” guarantee.
- Aether is AGPL-3.0-only and has a separate trademark policy. CoreDeck should use it as an optional external executable, not copy its source into the MIT application or redistribute its binary without a separate license review. Do not reuse Aether branding/assets.

### 4.2 Native MASQUE outbound through sing-box-lx

The LxBox Android client uses a downstream sing-box fork, **sing-box-lx**. The fork documents:
- MASQUE/WARP as a native outbound;
- AmneziaWG 2.0/3.x;
- current Xray REALITY compatibility and XHTTP extensions;
- routing, DNS groups, detours/chains and core observability.

For the 1.14 line, the documented WARP outbound uses a registered ECDSA P-256 identity (private key, server public-key pin, assigned IPv4/IPv6 addresses), profile `cloudflare`, and `vhttp` set to `h3` or `h2`. The core itself does not register a WARP device in that mode; the client application must provision and store the identity. The private key must never be logged or exported by default.

**Version warning:** sing-box-lx 1.14.9-lx.56 is listed as a stable release. The 1.15.0-lx.1-rc.5 release is a prerelease and documents a changed upstream `masque-client` schema: WARP parameters moved to upstream-style fields, and the old `profile/private_key/public_key` fields no longer load for that client type. Do not mix 1.14 and 1.15 schemas. Initial CoreDeck support should pin and validate one stable core line, then add a separate schema adapter for 1.15 only after it becomes stable.

### 4.3 Recommended division of responsibility

Use both paths only where they provide distinct value:
- **Aether service:** WARP registration, adaptive endpoint discovery, H2/H3 selection and its own Smart Auto strategy; expose its loopback SOCKS endpoint to CoreDeck chains.
- **sing-box-lx:** native WARP/MASQUE outbound inside a sing-box profile/chain, AmneziaWG and protocol integration with existing CoreDeck profiles.
- **Upstream sing-box:** continue to support standard protocols, but do not advertise MASQUE/AWG unless the exact binary passes capability validation.

This avoids pretending that Aether's scan engine is part of sing-box or that ordinary sing-box supports AWG.

## 5. DPI-aware connection intelligence

The automatic mode should be a bounded decision process, not a magic country preset:
1. Gather the user's explicit candidates and available endpoints.
2. Run bounded parallel reachability probes with per-host limits and cancellation.
3. Test the actual tunnel handshake.
4. Send a small HTTP request through the tunnel and verify the response.
5. Measure latency, sustained download/upload, packet loss/timeouts and reconnect stability.
6. Rank only successful routes; include protocol, carrier (TCP/UDP), HTTP version, elapsed time and last-tested timestamp.
7. Save a per-network last-known-good route, but revalidate it after network changes.
8. Fall back only to a compatible mode. For example, H3 to H2 may be meaningful for MASQUE; Hysteria2 cannot fall back to TCP unless a different protocol/engine is selected.

A test result must be labeled accurately: TCP connect time is not tunnel latency; a successful handshake is not proof of working data-plane traffic; a speed test is not a guarantee of future performance.

## 6. DNS and leak protection

DNS routing must be a first-class policy system:
- DNS servers can be assigned to rules by domain, suffix, IP/CIDR, protocol and network scope;
- DNS requests for proxied destinations must use the intended tunnel/detour;
- support encrypted DNS transports only where the chosen core supports them;
- prevent DNS bootstrap loops and define a safe bootstrap resolver;
- make IPv4 and IPv6 behavior explicit.

Leak protection must test and control:
- IPv4 route leakage;
- IPv6 route leakage (including when the tunnel is IPv4-only);
- DNS requests escaping through the physical interface;
- traffic during startup, reconnect and shutdown;
- route/firewall cleanup after crash or forced termination.

A kill switch requires an explicit lifecycle and rollback plan. If tunnel startup fails, CoreDeck must restore the previous routes and firewall state; if strict mode is enabled, it must fail closed rather than silently reverting to direct traffic.

## 7. Proxy mode versus Global TUN

These are different operating modes:
- **Proxy mode:** only applications configured to use CoreDeck's local SOCKS/HTTP proxy are routed through an Instance.
- **Global TUN:** the operating system routes selected or all IP traffic through one TUN owner.

CoreDeck's current userspace WireGuard endpoint is not a system-wide TUN. Global TUN requires a dedicated Linux networking service for interface creation, routes, policy routing, DNS, firewall/nftables and rollback. Only one CoreDeck Instance may own the global TUN at a time. Other Instances remain available in Proxy mode and may be used as chain hops where the routing graph is valid.

The UI must distinguish “proxy active”, “TUN interface active”, “default route redirected” and “DNS protected”; changing a button color alone is not proof.

## 8. Proposed CoreDeck architecture

- Keep protocol parsing and domain records independent of any engine.
- Add a versioned capability profile for each executable: core name, version, build tags, supported protocols, transports, security modes and features.
- Add a separate sing-box-lx provider in Core Manager; verify official release checksums and run the selected binary's native config checker.
- Add an Aether service manager as an optional external runtime, with process supervision, private identity storage, loopback-only SOCKS and data-plane verification.
- Add first-class WARP/MASQUE records and AWG configuration models; preserve unknown fields during import/export.
- Keep the existing Xray adapter for Xray-specific REALITY/XHTTP features.
- Implement a single-owner Global TUN service with explicit privilege handling and rollback.
- Put routing/DNS policy and leak diagnostics in C++ services; QML should only display state and submit user choices.

## 9. Acceptance criteria before a feature is marked complete

- Import/export round-trip fixtures for each URI/config format.
- Generated config passes the exact installed core's native checker.
- Missing build tags and unsupported versions produce explicit errors.
- Live integration tests are authored for real traffic, but are not run automatically or claimed as passed without output.
- WARP identity files have restrictive permissions and secrets are redacted from logs/backups where appropriate.
- SOCKS listeners bind to loopback unless the user explicitly configures authenticated sharing.
- DNS/IPv4/IPv6 leak tests cover startup, reconnect, failure and shutdown.
- Only one Global TUN owner can start; failed transitions roll back routes and firewall state.
- Four-language guides explain settings, compatibility, security implications and troubleshooting.

## 10. Primary references

- [Aether engine](https://github.com/CluvexStudio/Aether) and [complete guide](https://github.com/CluvexStudio/Aether/blob/main/Docs/DOCS.en.md)
- [Aether trademark policy](https://github.com/CluvexStudio/Aether/blob/main/TRADEMARK.md)
- [LxBox](https://github.com/Leadaxe/LxBox), [protocol catalogue](https://github.com/Leadaxe/LxBox/blob/main/docs/PROTOCOLS.md), [core notes](https://github.com/Leadaxe/LxBox/blob/main/docs/KERNEL.md)
- [sing-box-lx](https://github.com/Leadaxe/sing-box-lx) and [AmneziaWG technical explanation](https://github.com/Leadaxe/sing-box-lx/blob/lx/docs-lx/amneziawg-explained.md)
- [AmneziaWG official documentation](https://docs.amnezia.org/documentation/amnezia-wg/)
- [Hysteria 2 client configuration](https://www.hy2.io/docs/advanced/Full-Client-Config/)
- [sing-box outbound documentation](https://sing-box.sagernet.org/en/docs/configuration/outbound/)
- [RFC 9298 — CONNECT-UDP](https://www.rfc-editor.org/rfc/rfc9298)
- [RFC 9484 — CONNECT-IP](https://www.rfc-editor.org/rfc/rfc9484)
- [Cloudflare WARP modes](https://developers.cloudflare.com/warp-client/warp-modes/)
- [OONI Russia censorship research](https://ooni.org/post/2024-russia-report/)
- [USENIX Security 2025: SNI-based QUIC censorship in China](https://www.usenix.org/conference/usenixsecurity25/presentation/zohaib)
- [Paderborn research: China extended SNI censorship to QUIC](https://upb-syssec.github.io/blog/2025/quic-china/)
- [OONI China blocking report](https://ooni.org/post/2023-china-blocks-ooni/)
- [OONI multi-stakeholder report on Iran's 2022 internet shutdowns and blocking analysis](https://ooni.org/documents/OONI-Iran-multi-stakeholder-report.pdf)
- [2025 IEEE S&P research on TLS-layer SNI censorship in China and Iran](https://censorbib-papers.t3.tigrisfiles.io/Niere2025a.pdf)
