# Portable Delivery and Data Storage Design

This document defines the intended portable package and persistence layout. It is a design target; it does not claim that every item is implemented yet.

## 1. Portable package

A successful release build should produce a separate delivery directory, not ask users to run the executable from the CMake build tree.

```text
CoreDeck-Portable/
├── CoreDeck                 # Windows: CoreDeck.exe
├── cores/
│   ├── xray                 # Windows: xray.exe
│   └── sing-box              # only after runtime support is implemented
├── data/
│   ├── coredeck.sqlite
│   ├── instances/
│   │   └── <instance-uuid>/
│   │       ├── config.json
│   │       ├── config.override.json
│   │       └── core.log
│   └── backups/
├── logs/
├── licenses/
└── README-PORTABLE.txt
```

The exact package is platform-specific. Windows should be delivered as a ZIP. Linux should use the existing AppImage workflow or a separately tested relocatable archive. Qt libraries and platform plugins must be deployed and smoke-tested; copying only the CoreDeck executable is not a portable build.

Third-party core binaries must be pinned to known versions, checksum-verified, and accompanied by their license notices. Never commit downloaded executable binaries into the source repository. sing-box must not be included as a usable core until its adapter, config builder/validator, and process integration are implemented.

## 2. Data storage choices

### SQLite — structured application data

Use one SQLite database as the source of truth for:

- Instances and their settings
- Profiles
- Servers and protocol settings
- Subscription sources and refresh metadata
- Application preferences and toolbar/test settings
- Schema version and migration history
- Test result summaries and metadata

SQLite is embedded, has no database server to install or run, and is suitable for this desktop application's relational data. Use prepared statements, foreign keys, transactions for multi-row changes, indexes for lookups, and explicit schema migrations. Enable WAL deliberately and define checkpoint/backup behavior. Keep one shared database service/connection policy rather than independently initializing multiple repository-owned databases.

### JSON — core configuration files

Generated Xray and future sing-box configurations belong in each Instance's directory:

`data/instances/<instance-uuid>/config.json`

Keep the optional user override separate as `config.override.json`. Write through a temporary file/atomic-save mechanism, validate before launch, and never make the JSON file the primary store for server lists or application settings.

### Text files — logs

Keep process logs as readable, rotating text files under the relevant Instance directory. Store metadata/path references in SQLite. Avoid unbounded log growth; provide size/retention limits and a UI action to open/export logs.

### Secrets

Do not put subscription passwords, tokens, or credentials into ordinary logs. Prefer the operating system's keyring/secret service when available. Any portable fallback that stores secrets beside the application must be explicit, opt-in, and clearly described as weaker protection.

## 3. Portable and installed data modes

- Portable mode: mutable data is stored in `data/` beside the application.
- Installed mode: use the platform's standard per-user data/config directories.
- Portable mode should be explicitly enabled by a marker file or launcher setting, not inferred merely because the executable happens to be in a writable folder.
- Show the active data directory in Settings.
- Do not silently move, merge, or overwrite existing data. Provide an explicit migration/import operation with a pre-migration backup.
- On first launch, create the required directories and initialize/migrate the SQLite schema automatically.

## 4. Backup and restore

A backup must be a consistent snapshot of the database and selected files. Use SQLite's online backup facilities or a safe checkpoint/close procedure; do not blindly copy only the main database file while WAL writes may be pending. Include Instance JSON overrides and optionally logs. Restore must validate the backup, create a safety copy of current data, and only then replace data.

## 5. Build output

A dedicated packaging step should stage only runtime deliverables into `dist/CoreDeck-Portable/`:

- CoreDeck executable
- Required Qt runtime libraries and plugins
- Required core executables and their license notices
- Empty data directory and portable README
- No source tree, CMake cache, object files, test binaries, or development headers

Linux and Windows artifacts must be built and tested separately. The package smoke test should launch with empty data, create sample Instance/Profile/server data, restart and verify persistence, then move the package to another directory and verify that portable data remains beside the executable.

## 6. Current repository state (before implementation)

- Instance and Profile repositories already persist records in SQLite.
- The repositories currently open and initialize the same database path through separate repository-owned connections. Consolidation behind one database service is the intended direction.
- The UI currently uses Qt `QStandardPaths::AppDataLocation`; data is therefore stored in the OS user data directory rather than the portable folder.
- Per-Instance Xray JSON and logs are already written beneath the AppDataLocation instance directory.
- The current root `CMakeLists.txt` defines build/test targets but no install/package rules.
- README and dependency documentation mention AppImage and Windows ZIP workflows. Their actual contents and smoke tests must be checked and aligned with this design before claiming portable data support.
