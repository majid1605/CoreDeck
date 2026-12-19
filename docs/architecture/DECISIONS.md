# Architecture Decisions

## DEC-001 — Independent implementation
CoreDeck is developed as a clean-room implementation. No source tree, assets, documentation, or commit history is imported from another proxy client.

## DEC-002 — Native application stack
Use C++20, Qt 6 Quick/QML, and CMake for the desktop application. The presentation layer is QML-only; Qt Widgets are not used. This keeps the application native and supports Linux and Windows.

## DEC-003 — Instance is the runtime isolation boundary
Every Instance has its own UUID, configuration, ports, selected Profile, logs, and core process. A Profile is a server workspace and is a distinct concept.

## DEC-004 — Xray first, adapters thereafter
Xray is the first core target. The architecture must permit sing-box and external runtimes without leaking core-specific details into the domain layer.

## DEC-005 — Tests gate milestones
A milestone is not complete until automated tests pass. Code inspection alone is not test evidence.

## DEC-006 — Core downloads use explicit GitHub trust boundaries
Core release metadata is fetched only from the official GitHub API. Release asset URLs must originate on `github.com`; redirects are followed manually and every destination must be one of the explicitly approved GitHub release asset hosts (`release-assets.githubusercontent.com` or `objects.githubusercontent.com`). HTTPS alone is not a trust decision. URL user-info, non-standard ports, untrusted hosts, excessive redirects, mismatched sizes, and SHA-256 mismatches are rejected before installation.


## DEC-007 — Capability-driven multi-core architecture
Core-specific protocol, transport, security-mode, and runtime-feature support is described by the shared CoreCapabilityRegistry. The registry drives server-editor protocol choices, while the selected executable remains the authority for version-specific configuration validation. Unknown external cores must not be assigned guessed capabilities. Tor is a singleton network service, not an ordinary Instance core.

## DEC-008 — Resource-bounded developer builds
Documented Linux build commands must use `scripts/build-limited.sh`, which enforces a 4 GiB memory ceiling, single-job compilation, and low CPU/I/O priority. Unbounded parallel build instructions are not permitted.


## CoreDeck-owned transport orchestration

Standalone VPN/proxy client applications are not runtime dependencies, managed services, or chain-hop providers. CoreDeck may use supported protocol cores (Xray, sing-box/sing-box-lx, Tor and supported core integrations), but all product behavior around endpoint discovery, connection testing, strategy selection, fallback, WARP identity lifecycle, DNS, routing, TUN and Kill Switch is owned by CoreDeck. Fork-specific features must be gated by the actual selected executable's version and build capabilities, not by a generic core-family label.
