# Dependencies and License Notes

## CoreDeck source

CoreDeck is an independent clean-start implementation. No source code or assets from another desktop proxy client are imported.

**The license for CoreDeck's own source code has not yet been selected.** Until a license is added to the repository, do not assume that the project grants permission to redistribute or modify CoreDeck source.

## Runtime dependency

### Xray-core

- Pinned portable-build version: **v26.11.9**
- Upstream: https://github.com/XTLS/Xray-core/tree/v26.11.9
- License: **Mozilla Public License 2.0 (MPL-2.0)**
- The portable Linux AppImage and Windows ZIP workflows download the official release archive, verify its SHA-256 checksum, and include the Xray executable and its license notice.
- The Xray binary is not modified by CoreDeck.
- The workflows retain the upstream license text in the generated portable package.

## Build dependencies

- Qt 6 Widgets, SQL, Network, and Test modules.
- CMake 3.21 or newer.
- C++20 compiler (GCC or MSVC).
- Ninja is used by CI.

Qt is dynamically deployed in the portable artifacts. Before public redistribution, review the applicable Qt licensing terms for the exact Qt build and deployment method. This document is a dependency inventory, not legal advice.

## Supply-chain controls

- CI pins the Xray release version.
- CI verifies the downloaded Linux and Windows Xray archives against their published SHA-256 digests before using them.
- No Xray source code is copied into the CoreDeck source tree.
