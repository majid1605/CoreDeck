# Dependencies and License Notes

## CoreDeck source

CoreDeck source is distributed under the MIT License. See the repository-root
`LICENSE` file.

## Runtime dependencies

### Credential storage

Credential encryption is part of the application, not an optional enhancement.

- Linux: `secret-tool` from libsecret and a working, unlocked Secret Service provider are required to create/read the Profile credential key. A provider such as GNOME Keyring can run under non-GNOME desktop sessions, but must be started and unlocked for the current user. CoreDeck intentionally has no plaintext-key-file fallback.
- Windows: DPAPI protects the Profile credential key for the current Windows user. Moving a portable folder to another user or machine does not migrate that user's DPAPI-protected key.
- macOS: the source contains a Keychain implementation, but macOS is not part of the current Linux/Windows portable CI release matrix.

If the OS credential store is unavailable, operations that need to create or decrypt encrypted credentials fail closed. Existing legacy plaintext rows can still be read; they are encrypted when saved again. They are not automatically rewritten on application startup.

### Proxy runtimes

- Xray-core and sing-box are optional external runtime dependencies. Core Manager can install supported stable releases and verifies upstream SHA-256 metadata before extraction.
- WARP requires the separately version-pinned sing-box-lx runtime because the MASQUE features used by CoreDeck are not assumed to exist in upstream sing-box. CoreDeck's WARP registration and account lifecycle are implemented by `WarpManager`.
- Concord is an optional external runtime distributed upstream under GPL-3.0-or-later. Users obtain the official executable separately, verify its published SHA-256 digest, and select it in Core Manager. CoreDeck does not bundle Concord.
- No Xray, sing-box, sing-box-lx, Concord or Aether executable is committed to source control or included in the default portable packages. Aether is not integrated as a CoreDeck runtime.
- Users can put supported executables in the portable `cores/` directory, add them to PATH, or select their paths through Tools > Core Manager, subject to the runtime's support and validation rules.

## Build dependencies

- CMake 3.21 or newer.
- C++20 compiler (GCC 11+, Clang 13+, or MSVC 2022).
- Qt 6.4 or newer: Core, Gui, Sql, Network, Concurrent, Quick, Qml, QuickControls2, QuickDialogs2 and LinguistTools.
- OpenSSL Crypto and SQLite.
- Qt Test when `BUILD_TESTING=ON` (the default).
- Ninja for the documented Linux and preset builds.
- `patchelf` is recommended on Linux for Qt ELF runtime deployment.
- Linux runtime credential storage additionally needs `libsecret` (`secret-tool`) and an unlocked Secret Service implementation; this is not a compile-time Qt dependency.

## Portable deployment and redistribution

The Linux and Windows workflows build the application, run CTest, verify the deployed Qt/QML components, launch the portable GUI in an offscreen smoke test, and upload platform-specific archives. The Linux package is a relocatable directory archive; the Windows package is a ZIP. CI artifacts expire and are not permanent releases.

Qt is dynamically deployed rather than statically linked. Portable packages now include the CoreDeck MIT license, the LGPL-3.0-only license text and a Qt third-party notice. These files are a minimum notice set, not a complete per-binary SBOM. Before distributing a binary package, identify every deployed Qt library, plugin and third-party component against the exact Qt build/SBOM, include all applicable license texts and notices, and satisfy the corresponding-source/source-offer, relinking and installation requirements of the licenses that apply (including LGPL obligations). The CoreDeck MIT license alone does not cover Qt or external runtime binaries. The current repository does not yet package the corresponding Qt library source or a written source offer, so the binary package must not be declared legally release-ready until that obligation is addressed. This document is an inventory, not legal advice.

## Supply-chain controls

- Third-party proxy-core binaries are not stored in the repository.
- CI obtains a pinned sing-box-lx build only for the Linux WARP unit/integration test setup; that test binary is not copied into the portable artifact.
- Runtime downloads are version-pinned or checked against upstream stable release metadata and SHA-256 digests before installation.
- Do not redistribute an external runtime without reviewing its license, notices, provenance and any source-offer obligations.
