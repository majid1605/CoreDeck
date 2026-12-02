# Architecture Decisions

## DEC-001 — Independent implementation
CoreDeck is developed as a clean-room implementation. No source tree, assets, documentation, or commit history is imported from another proxy client.

## DEC-002 — Native application stack
Use C++20, Qt 6 Widgets, and CMake for the desktop application. This keeps the initial implementation native and supports Linux and Windows.

## DEC-003 — Instance is the runtime isolation boundary
Every Instance has its own UUID, configuration, ports, selected Profile, logs, and core process. A Profile is a server workspace and is a distinct concept.

## DEC-004 — Xray first, adapters thereafter
Xray is the first core target. The architecture must permit sing-box and external runtimes without leaking core-specific details into the domain layer.

## DEC-005 — Tests gate milestones
A milestone is not complete until automated tests pass. Code inspection alone is not test evidence.

## DEC-006 — Core downloads use explicit GitHub trust boundaries
Core release metadata is fetched only from the official GitHub API. Release asset URLs must originate on `github.com`; redirects are followed manually and every destination must be one of the explicitly approved GitHub release asset hosts (`release-assets.githubusercontent.com` or `objects.githubusercontent.com`). HTTPS alone is not a trust decision. URL user-info, non-standard ports, untrusted hosts, excessive redirects, mismatched sizes, and SHA-256 mismatches are rejected before installation.
