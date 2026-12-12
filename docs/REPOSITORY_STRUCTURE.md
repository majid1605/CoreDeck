# CoreDeck Repository Structure

This document describes the final, frozen repository structure for CoreDeck.

## Directory Overview

```
CoreDeck/
├── src/                    # All application source code and automated tests
├── build/                  # Local build outputs only (never committed)
├── docs/                   # All documentation and design references
├── cmake/                  # Reusable CMake helper scripts
├── .github/                # CI/CD workflows
├── CMakeLists.txt          # Root CMake configuration
├── CMakePresets.json       # CMake presets
├── AGENTS.md               # Agent instructions
├── README.md               # Project overview
├── CONTRIBUTING.md         # Contribution guidelines
├── .gitignore              # Git ignore rules
├── LICENSE                 # MIT License
├── .editorconfig           # Editor configuration
├── .clang-format           # Clang format style
└── .clang-tidy             # Clang tidy checks
```

---

## `src/` — Application Source Code

All source code lives under `src/`. This directory is the only place where application code resides.

```
src/
├── application/            # Application orchestration and use cases
│   ├── instance_actions.h
│   ├── instance_registry.cpp/.h
│   └── port_allocator.cpp/.h
├── core/                   # Core adapters, config builders, parsers, validators
│   ├── chain_server_resolver.h
│   ├── core_adapter.h
│   ├── core_release_manager.cpp/.h
│   ├── core_validation_command.h
│   ├── share_link_parser.cpp/.h
│   ├── singbox_adapter.cpp/.h
│   ├── singbox_config_builder.cpp/.h
│   ├── subscription_payload_decoder.cpp/.h
│   ├── xray_adapter.cpp/.h
│   └── xray_config_builder.cpp/.h
├── domain/                 # Domain models and rules (no Qt dependencies)
│   ├── instance.h
│   └── profile.h
├── infrastructure/         # Persistence, repositories, filesystem
│   ├── database_connection.cpp/.h
│   ├── instance_repository.cpp/.h
│   ├── profile_repository.cpp/.h
│   └── storage_paths.cpp/.h
├── runtime/                # Process management, runtime supervision, logs
│   ├── core_process.cpp/.h
│   ├── core_process_manager.cpp/.h
│   ├── latency_probe.cpp/.h
│   └── rotating_log.cpp/.h
├── ui/                     # QML-facing controller and UI integration
│   ├── application_controller.cpp/.h
│   └── dashboard_layout.h
├── ui/qml/                 # QML module (CoreDeck 1.0)
│   ├── Main.qml
│   ├── AppShell.qml
│   ├── Sidebar.qml
│   ├── NavItem.qml
│   ├── Theme.qml
│   ├── ChainBuilderDialog.qml
│   ├── CoreDeckMenu.qml
│   ├── CoreDeckMenuItem.qml
│   ├── CoreDeckMenuSeparator.qml
│   ├── CoreDeckSubmenu.qml
│   ├── ImportServersDialog.qml
│   ├── InstanceCard.qml
│   ├── InstanceContextMenu.qml
│   ├── LocalHopDialog.qml
│   ├── ServerEditorDialog.qml
│   ├── pages/              # Page components (qmldir + 9 pages)
│   ├── components/         # Reusable components (qmldir + 27 components)
│   └── dialogs/            # Dialog components (qmldir + 2 dialogs)
├── tests/                  # All automated test source and fixtures
│   ├── unit/               # Unit tests (20 tests)
│   ├── integration/        # Integration tests (2 tests)
│   ├── qml/                # QML component tests (1 test)
│   └── fixtures/           # Test fixtures and generators
├── main.cpp                # Application entry point
└── CMakeLists.txt          # Source CMake configuration
```

### Source Responsibilities

| Directory | Responsibility |
|-----------|----------------|
| `application/` | Instance registry, port allocation, application use cases |
| `core/` | Xray/sing-box adapters, config builders, share link parsers, subscription decoders, core release management |
| `domain/` | Pure data structures: Instance, Profile |
| `infrastructure/` | SQLite repositories, database connection, storage paths |
| `runtime/` | Core process management, latency probe, rotating logs |
| `ui/` | ApplicationController (Q_PROPERTY/Q_INVOKABLE for QML) |
| `ui/qml/` | Pure QML/Qt Quick UI — no Qt Widgets |
| `tests/` | All test source code organized by type |

---

## `build/` — Local Build Outputs (Never Committed)

All generated files remain inside `build/`. This directory is created locally and never committed to Git.

```
build/
├── debug/                  # Debug build (CMake preset: debug)
│   ├── CMakeCache.txt
│   ├── CMakeFiles/
│   ├── src/coredeck        # Debug executable
│   ├── src/CoreDeck/       # Generated QML module
│   └── dist/CoreDeck-Portable/  # Debug portable package
├── release/                # Release build (CMake preset: release)
│   ├── CMakeCache.txt
│   ├── CMakeFiles/
│   ├── src/coredeck        # Release executable
│   ├── src/CoreDeck/       # Generated QML module
│   └── dist/CoreDeck-Portable/  # Release portable package
├── cores/                  # Local core binaries directory (created during build)
│   └── xray                # Manually supplied Xray executable (not downloaded automatically)
└── dist/                   # Portable package staging (per-configuration)
    └── CoreDeck-Portable/  # Final runnable portable directory
```

### Build Directory Rules

- **Never commit `build/`** — Added to `.gitignore`
- **Independent build directories** — Debug and Release use separate caches (`build/debug/`, `build/release/`)
- **Core directory creation** — `build/cores/` is created during normal build/configuration. It exists even when no Xray binary is installed.
- **No automatic downloads** — CMake does not download Xray during ordinary configure, build, or test steps.
- **Portable output** — Final runnable package at `build/<config>/dist/CoreDeck-Portable/`

### Portable Package Structure

```
build/release/dist/CoreDeck-Portable/
├── CoreDeck                # Launcher script (Linux)
├── CoreDeck.cmd            # Launcher script (Windows)
├── bin/
│   └── coredeck            # Application executable
├── lib/                    # Qt libraries (no system libraries)
├── qml/
│   ├── CoreDeck/           # CoreDeck QML module (qmldir, qmltypes)
│   └── QtQuick/Controls/   # QtQuick.Controls with all styles
├── plugins/                # Qt plugins (platforms, etc.)
├── cores/                  # Core binaries directory (empty if no Xray bundled)
├── data/                   # User data directory (separate from app files)
│   ├── instances/          # Instance configs and logs
│   ├── backups/            # Backup directory
│   └── settings/           # Portable application preferences
└── licenses/               # Third-party licenses (Xray license if bundled)
```

---

## `docs/` — Documentation and Design References

All documentation lives under `docs/`. The canonical design reference is `docs/design-reference/`.

```
docs/
├── REPOSITORY_STRUCTURE.md         # This file
├── architecture/                   # Architecture and design decisions
│   ├── ARCHITECTURE.md
│   ├── DECISIONS.md
│   ├── DEPENDENCIES_AND_LICENSES.md
│   ├── PORTABLE_DATA_LAYOUT.md
│   ├── PRODUCT_SPEC.md
│   ├── PROFILE_AND_CHAIN_ARCHIVES.md
│   ├── QML-MENU-SYSTEM.md
│   ├── ROADMAP.md
│   ├── SERVER_TESTING.md
│   ├── TASKS.md
│   └── UI_IMPLEMENTATION_SPEC.md
│   └── UI_REDESIGN_TASKS.md
├── cores/                          # Core binary documentation
│   └── EXTERNAL-CORES.md           # How to manually install Xray/sing-box
├── design-reference/               # Canonical UI design references (authoritative)
│   ├── CoreDeck-Implementation-Spec.md    # Full implementation prompt
│   ├── DESIGN_SOURCE_OF_TRUTH.md          # Binding design specification
│   ├── html/                                # 18 HTML prototypes + _runtime/
│   ├── artboards/                           # PNG artboards (pending import)
│   └── source/                              # Original design source (canvas.json)
└── packaging/                      # Portable packaging documentation
    ├── README-PORTABLE.txt         # Portable usage notes
    └── portable.mode               # Portable mode marker file
```

### Design Reference Policy

- **Authoritative sources** — `docs/design-reference/` is the single source of truth for UI design
- **Do not modify** — HTML prototypes, artboards, specifications are reference-only
- **Implementation must match** — QML implementation must match these references exactly
- **Missing artboards** — PNG artboards are pending import (tracked in REDESIGN-001)

---

## `cmake/` — CMake Helper Scripts

Only reusable build/deployment helper scripts belong here.

```
cmake/
├── FetchXray.cmake               # Opt-in Xray download (disabled by default)
└── FinalizePortable.cmake.in     # Portable bundle finalization template
```

- `FetchXray.cmake` is retained for explicit opt-in use only. It is **not** invoked by default presets or CI.
- `FinalizePortable.cmake.in` is used by the deployment pipeline to create the portable launcher and bundle Xray if provided.

---

## Core Download Policy

### Build-Time: No Automatic Downloads

- **No Xray download** during ordinary configure, build, or tests
- **No sing-box download** at build time
- **No bundled third-party core binaries** in Git
- **No hidden network requests** during normal build

The `COREDECK_FETCH_XRAY` CMake option defaults to `OFF` and is **not** enabled by any standard preset or CI workflow. It exists only for explicit opt-in scenarios.

### In-App Xray Download (Core Manager)

The application provides an explicit user-initiated download via **Tools → Core Manager**:

- Requires explicit user interaction (button click)
- Uses official Xray release source: `https://github.com/XTLS/Xray-core/releases`
- Uses HTTPS with TLS verification
- Obtains version information from GitHub Releases API
- Validates OS/architecture (x86_64 Linux/Windows)
- Verifies SHA256 checksum from release assets
- Rejects invalid/unexpected archives
- Extracts safely with path traversal prevention
- Installs atomically to `build/cores/xray` (or portable `cores/`)
- Preserves existing working core if update fails
- Reports progress, errors, and final installed version

**Implementation status**: `src/core/core_release_manager.cpp/h` implements this flow. See `tests/unit/test_core_release_manager.cpp` for verification tests.

### Manual Xray Installation

Users may manually install Xray by placing the executable in any of these locations (checked in order):

1. `COREDECK_XRAY_PATH` environment variable (absolute path)
2. `<CoreDeck application directory>/cores/xray` (Linux) or `cores/xray.exe` (Windows)
   - For local builds: `build/cores/xray`
   - For portable: `CoreDeck-Portable/cores/xray`
3. System `PATH` (executable named `xray` or `xray.exe`)

On Linux, ensure the binary is executable:
```bash
mkdir -p build/cores
cp /path/to/xray build/cores/xray
chmod +x build/cores/xray
```

---

## CMake Configuration

### Root `CMakeLists.txt`

Handles:
- Project setup, Qt finding, policies
- Deployment logic (Qt runtime, QML modules, plugins)
- Portable packaging (install rules, FinalizePortable)
- Test inclusion (`add_subdirectory(src/tests)`)

### `src/CMakeLists.txt`

Defines:
- `coredeck_domain` library (all backend code)
- `coredeck` executable (main.cpp + ApplicationController)
- CoreDeck QML module registration

### `src/tests/CMakeLists.txt`

Registers all tests organized by type (unit, integration, qml, fixtures).

### CMake Presets (`CMakePresets.json`)

| Preset | Description | Key Variables |
|--------|-------------|---------------|
| `debug` | Debug build with AddressSanitizer | `CMAKE_BUILD_TYPE=Debug`, `BUILD_TESTING=ON`, sanitizer flags |
| `release` | Optimized release build | `CMAKE_BUILD_TYPE=Release`, `BUILD_TESTING=ON` |
| `release-portable` | Release build assembling portable dir | Same as release (no FETCH_XRAY) |

**No preset enables `COREDECK_FETCH_XRAY=ON`.**

---

## Git Ignore Policy

The `.gitignore` excludes:

```
/build/
/cmake-build-*/
/.cache/
*.user
*.swp
.DS_Store
```

Additionally, these are never committed (enforced by convention and CI):
- All `build/` contents (CMake caches, object files, executables, portable packages)
- Generated QML resources and modules
- Test artifacts and reports
- Downloaded core binaries
- IDE local state (`.vscode/`, `.idea/`, `*.user`)
- AppImage, ZIP, tarball artifacts

The repository contains everything to **reproduce** the build, not the generated application.

---

## CI/CD Workflows

`.github/workflows/`:

| Workflow | Trigger | Purpose |
|----------|---------|---------|
| `ci.yml` | Push/PR to master/main | Cross-platform build, unit tests, integration tests with manually downloaded cores |
| `portable-linux.yml` | Push to master | Linux portable directory + AppImage |
| `portable-windows.yml` | Push to master | Windows portable ZIP |

**CI Core Policy**: Integration tests download pinned Xray/sing-box **only for testing**, not for bundling. The portable CI builds do **not** automatically include cores.

---

## Verification Checklist

Before considering the structure frozen, verify:

- [ ] No root `design/`, `packaging/`, `cores/`, `tests/`, or `dist/` directories
- [ ] Tests preserved under `src/tests/` with unit/integration/qml/fixtures organization
- [ ] All CMake paths updated (root → `src/tests`, packaging → `docs/packaging`)
- [ ] Only build output root is `build/`
- [ ] Debug and Release use independent build directories
- [ ] Debug configure/build succeeds
- [ ] Release configure/build succeeds
- [ ] Full test suite passes (23/24 tests, 1 pre-existing QML component test failure)
- [ ] `build/cores/` created during build (initially empty)
- [ ] Portable output at `build/<config>/dist/CoreDeck-Portable/`
- [ ] Portable `cores/` and `data/` directories exist
- [ ] Manually supplied Xray discovered correctly
- [ ] In-app Xray download flow implemented and tested
- [ ] Checksum validation and failure rollback verified
- [ ] Portable application launches (where environment permits)
- [ ] `git status --short` clean (no build outputs staged)
- [ ] `git diff --check` passes

---

## Structure Freeze

**This directory structure is frozen after this task.** Future work must focus on application features and stability. Structural changes require a demonstrated technical necessity and explicit user approval.

---

*Last updated: 2026-12-09*