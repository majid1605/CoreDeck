# Portable Delivery and Data Storage Design

This document describes the implemented portable package and data-storage behavior. It distinguishes automated package checks from manual acceptance that CI cannot provide.

## 1. Portable package

A normal CMake build with `COREDECK_BUILD_PORTABLE=ON` assembles
`build/<configuration>/dist/CoreDeck-Portable/` using the same install rules
used by CI. Users launch the root wrapper; the executable and deployed Qt
runtime are beneath `bin/`.

```text
CoreDeck-Portable/
├── CoreDeck                 # Linux launcher
├── CoreDeck.cmd             # Windows launcher
├── bin/
│   ├── coredeck             # Windows: coredeck.exe
│   ├── Qt runtime libraries
│   ├── platforms/ or plugins/
│   └── Qt QML imports
├── cores/                   # optional user-installed proxy runtimes
├── data/
│   ├── coredeck.sqlite
│   ├── settings/             # portable QSettings
│   ├── instances/<uuid>/     # generated config, overrides and logs
│   ├── tor/
│   ├── logs/
│   └── backups/
├── licenses/
├── portable.mode
└── README-PORTABLE.txt
```

The precise Qt plugin/QML directories are recorded in `bin/qt.conf` and vary
by platform. The release workflow currently creates a Linux x64 `.tar.gz`
and a Windows x64 `.zip`; it does not create an AppImage. Third-party proxy
core executables are not bundled in the default artifacts.

The portable-layout CTest checks the launcher, executable, Qt platform and
SQLite plugins, QML modules, directories and absence of development build
files. The release workflow additionally starts the GUI in an offscreen
environment and checks that QML loads without startup errors. These checks do
not prove live proxy connectivity or test on a user's desktop.

## 2. Data storage

### SQLite

The shared application-owned SQLite connection is used by the Instance and
Profile repositories. It enables foreign keys, WAL journaling,
`synchronous=NORMAL`, and a busy timeout. Schema migrations are versioned
and applied transactionally.

Server protocol settings saved to SQLite are sealed with AES-256-GCM using
the `enc:v1:` envelope. Reads authenticate/decrypt them before Server objects
are returned to the application. Malformed or unauthenticated encrypted values
are treated as unreadable, not downgraded to plaintext. Save operations refuse
to overwrite records whose credentials could not be decrypted.

### OS credential key

The 256-bit key is stored outside SQLite:

- Linux: Secret Service via `secret-tool`. The user session must have an
  available and unlocked Secret Service provider.
- Windows: a DPAPI-protected key file under the private data directory; DPAPI
  binds it to the current Windows user context.
- macOS: Keychain implementation exists in source, but macOS is outside the
  current supported portable release/CI matrix.

There is deliberately no plaintext key-file fallback. If the keyring is
missing, locked, inaccessible or the key has been rotated, encrypted records
remain unreadable and writes fail closed. Backups do not contain the OS key.
Restore checks whether the current key can decrypt encrypted credential rows
and refuses an unsafe restore.

Older databases may contain legacy plaintext server settings. They remain
readable for compatibility and are encrypted when those records are next
saved; startup does not silently rewrite all legacy rows. Users should back up
before upgrading and re-save legacy servers after the OS credential store is
available.

### Runtime configuration and backups

The selected proxy core needs credentials in its runtime configuration.
Generated per-Instance configs therefore contain plaintext runtime secrets
while present on disk; CoreDeck writes them with owner-only permissions where
supported. The application data directory must be treated as sensitive.

Backup creation stores a consistent SQLite snapshot and a companion
`.files` directory containing selected Instance/Tor/log files and portable
settings. Files/directories are owner-restricted where supported. Companion
files may include generated runtime configs with plaintext secrets. Backups
must therefore be protected like credentials. The WARP OS key and Profile
credential key are not exported with the backup. A backup containing encrypted
Profile settings is restorable only in the same OS credential-key context.

## 3. Portable and installed data modes

- Portable mode stores mutable application data in `data/` beside the
  launcher. The launchers set `COREDECK_PORTABLE_DATA_DIR` explicitly.
- Installed mode uses Qt's per-user application data location.
- Portable mode is enabled by the portable marker or explicit environment
  override; it is not inferred merely because the executable is in a writable
  directory.
- The active data directory is exposed in Settings.
- Moving the portable directory moves the SQLite database and application
  files, but it does not move the OS credential-store key. Keep the same
  Windows user context or Linux keyring entry when moving encrypted data.
- Do not delete `data/secrets` or the matching Secret Service/DPAPI/Keychain
  entries while the database or WARP account is still needed.

## 4. Backup and restore

Backup creates a SQLite snapshot and companion files, applies private file
permissions, and validates database integrity. Restore validates the
database and manifest, verifies encrypted credential rows against the current
OS key, creates a safety backup, stages companion files, and rolls back on
failure. The OS key itself is never copied into the backup.

## 5. Build and delivery

The root CMake project defines install rules and a `coredeck_portable` target.
A normal build refreshes `build/<configuration>/dist/CoreDeck-Portable/`.
The CI release workflow archives this exact staged directory:

- Linux x64: `CoreDeck-Portable-linux-x64.tar.gz`
- Windows x64: `CoreDeck-Portable-windows-x64.zip`

A tagged `v*` push triggers publication of both packages and SHA-256
checksums. Ordinary workflow artifacts are temporary and expire after the
configured retention period.

The package includes the CoreDeck MIT license, LGPL-3.0-only license text,
Qt third-party notice and portable README. These files are a minimum notice
set, not a complete per-binary SBOM. The corresponding Qt library source or
written source offer and LGPL relinking/installation obligations are not yet
packaged; do not treat the CI artifact as legally cleared for public
redistribution until those obligations and all component-specific notices are
fulfilled.

## 6. Implemented behavior and remaining acceptance

Implemented and covered by automated tests/package checks:

- Shared SQLite connection, foreign keys, WAL and busy timeout.
- Versioned transactional schema migration registry.
- Portable QSettings and explicit portable data-path resolution.
- AES-256-GCM server-settings encryption, OS-backed key lifecycle and
  fail-closed handling for unreadable credentials.
- Backup snapshot integrity, companion files, private permissions and
  credential-key verification on restore.
- Linux/Windows portable layout and GUI startup smoke checks.

Still requires acceptance outside ordinary CI:

- Live Cloudflare WARP registration and real MASQUE traffic on networks with
  both QUIC/UDP and TCP-only paths.
- Real proxy connectivity with the external Xray/sing-box/Concord binaries
  and user-supplied server credentials.
- Launching the exact downloaded Linux and Windows artifacts on clean target
  machines, including a non-GNOME Linux session with an unlocked Secret
  Service provider and a Windows standard-user account.
- Final review of Qt and any other bundled third-party license notices before
  publishing a public binary release.
