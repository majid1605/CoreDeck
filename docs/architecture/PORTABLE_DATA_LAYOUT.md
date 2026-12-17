# Portable Delivery and Data Storage Design

This document defines the portable package and persistence layout. The implementation includes a shared path resolver, portable launchers/package staging, portable QSettings, and one application-owned SQLite connection shared by the Instance and Profile repositories. Full data-aware backup/restore and restart-persistence smoke coverage remain follow-up work.

## 1. Portable package

Every normal CMake build now assembles `build/dist/CoreDeck-Portable/` using the same install rules used by CI. The user launches the root-level wrapper; the actual executable and Qt runtime are deployed beneath `bin/`.

```text
CoreDeck-Portable/
├── CoreDeck                 # Linux launcher
├── CoreDeck.cmd             # Windows launcher
├── bin/
│   ├── coredeck             # Windows: coredeck.exe
│   ├── Qt runtime libraries
│   └── platforms/ or plugins/
├── cores/
│   ├── xray                 # Windows: xray.exe, when supplied
│   └── geoip.dat / geosite.dat (optional)
├── data/
│   ├── coredeck.sqlite
│   ├── settings/                 (QSettings preferences)
│   ├── instances/<instance-uuid>/
│   │   ├── config.json
│   │   ├── config.override.json
│   │   └── core.log
│   └── backups/
├── licenses/
├── portable.mode
└── README-PORTABLE.txt
```

The exact Qt plugin and library subdirectories are platform-specific. Qt's CMake deployment script gathers the runtime dependencies for the host platform. Linux is delivered as an AppImage and a relocatable directory archive; Windows is delivered as a ZIP. The CTest `portable_layout` check verifies the launcher, executable, data directories, Qt platform plugin, SQLite driver plugin, and bundled Xray when configured. CI also launches a relocated copy of each portable package and verifies that the application creates its SQLite database.

Third-party core binaries must be pinned to known versions, checksum-verified, and accompanied by their license notices. Never commit downloaded executable binaries into the source repository. sing-box must not be included as a usable core until its adapter, config builder/validator, and process integration are implemented.

## 2. Data storage choices

### SQLite — structured application data

Use one SQLite database as the source of truth for:

- Instances and their settings
- Profiles
- Servers and protocol settings
- Subscription sources and refresh metadata
- Application preferences and toolbar/test settings (QSettings in portable `data/settings/`)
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
- Portable mode is explicitly enabled by `portable.mode` beside the launcher (the executable may live in the child `bin/` directory) or by `COREDECK_PORTABLE_DATA_DIR` supplied by a launcher. It is not inferred merely because the executable happens to be in a writable folder.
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

## 6. Implementation status

- Instance and Profile repositories already persist records in SQLite.
- `DatabaseConnection` now owns the single SQLite connection used by both repositories. It enables foreign keys, WAL journaling, `synchronous=NORMAL`, and a 5-second busy timeout before repository schema initialization. Repository constructors accepting a shared `QSqlDatabase` do not close or remove the shared connection.
- `StoragePaths::configureSettings()` switches portable QSettings to INI files below `data/settings/`, rather than the host user's global config or Windows registry.

`StoragePaths` now resolves data paths in this order: `COREDECK_PORTABLE_DATA_DIR`, `portable.mode` beside the executable or one directory above it (using the corresponding `data/`), then Qt `QStandardPaths::AppDataLocation`.
- The main window now uses `StoragePaths` for the SQLite database and per-Instance generated config, override config, and process logs.
- The shared CMake portable staging step creates the launcher, `portable.mode`, `data/`, `licenses/`, and `cores/` on both Linux and Windows. Its launcher sets `COREDECK_PORTABLE_DATA_DIR` to the adjacent writable `data/` directory. The AppImage launcher uses a writable sibling directory named `<AppImage>.data`, because an AppImage cannot safely write into its read-only mounted image.
- Both repositories now share the `DatabaseConnection` owned by the main window. Schema initialization remains repository-specific and idempotent; a versioned migration registry is still needed.
- The root `CMakeLists.txt` now defines install rules and a `coredeck_portable` ALL target. A normal `cmake --build build` refreshes `build/dist/CoreDeck-Portable/`; CI archives this exact directory instead of maintaining a separate Windows/Linux directory assembly.
- README and dependency documentation mention AppImage and Windows ZIP workflows. Their actual contents and smoke tests must be checked and aligned with this design before claiming portable data support.

## 7. Remaining work

- Add a versioned schema migration registry and move schema upgrades out of repository constructors.
- Add data-aware backup/restore covering SQLite WAL-safe snapshots, per-Instance JSON, and selected logs.
- Extend package smoke coverage to restart the application and verify that database records and QSettings preferences survive, not just first-launch database creation and relocation.
- Launch the Linux and Windows package artifacts on clean target machines/VMs and verify first-run initialization, restart persistence, and relocation. The CTest layout check is structural; it does not replace these runtime smoke tests.
