# CoreDeck — Agent Instructions

> The current QML implementation in `src/ui/qml/` is the UI source of truth. Read `docs/UI_SPECIFICATION.md` before changing any screen, component, navigation, color, or theme. Legacy HTML/React exports and artboards are obsolete and have been removed.

This file provides canonical instructions for AI agents working on the CoreDeck repository.

## Repository Structure

```
CoreDeck/
├── CMakeLists.txt              # Root CMake configuration
├── CMakePresets.json           # CMake presets for debug/release/portable builds
├── README.md                   # Project overview and build instructions
├── AGENTS.md                   # This file
├── CONTRIBUTING.md             # Contribution guidelines
├── LICENSE                     # License (MIT)
├── .gitignore                  # Git ignore rules
├── .editorconfig               # Editor configuration
├── .clang-format               # Clang format style
├── .clang-tidy                 # Clang tidy checks
├── cmake/                      # Custom CMake modules
│   ├── FetchXray.cmake         # Opt-in Xray download (disabled by default)
│   └── FinalizePortable.cmake.in  # Portable bundle finalization
├── docs/                       # All documentation and design references
│   ├── REPOSITORY_STRUCTURE.md # Final repository structure (source of truth)
│   ├── architecture/           # Architecture and design decisions
│   │   ├── ARCHITECTURE.md
│   │   ├── DECISIONS.md
│   │   ├── DEPENDENCIES_AND_LICENSES.md
│   │   ├── PORTABLE_DATA_LAYOUT.md
│   │   ├── PRODUCT_SPEC.md
│   │   ├── PROFILE_AND_CHAIN_ARCHIVES.md
│   │   ├── QML-MENU-SYSTEM.md
│   │   ├── ROADMAP.md
│   │   ├── SERVER_TESTING.md
│   │   ├── TASKS.md
│   │   ├── UI_IMPLEMENTATION_SPEC.md
│   │   └── UI_REDESIGN_TASKS.md
│   ├── cores/                  # Core binary documentation
│   │   └── EXTERNAL-CORES.md   # Manual Xray/sing-box installation
│   ├── design-reference/       # Authoritative UI design references
│   │   ├── CoreDeck-Implementation-Spec.md  # Full implementation prompt
│   │   ├── DESIGN_SOURCE_OF_TRUTH.md        # Binding design specification
│   │   ├── html/                # 18 HTML prototypes + _runtime/
│   │   ├── artboards/           # PNG artboards (pending import)
│   │   └── source/              # Original design source (canvas.json)
│   └── packaging/              # Portable packaging documentation
│       ├── README-PORTABLE.txt # Portable usage notes
│       └── portable.mode       # Portable mode marker
├── src/                        # All application source code and tests
│   ├── CMakeLists.txt          # Source CMake configuration
│   ├── main.cpp                # Application entry point
│   ├── application/            # Application layer (instance registry, port allocator)
│   ├── core/                   # Core adapters (Xray, sing-box, config builders)
│   ├── domain/                 # Domain models (Instance, Profile)
│   ├── infrastructure/         # Infrastructure (repositories, database, storage)
│   ├── runtime/                # Runtime components (process manager, latency probe)
│   ├── ui/                     # UI layer (ApplicationController, QML)
│   │   ├── application_controller.cpp
│   │   ├── application_controller.h
│   │   └── dashboard_layout.h
│   │   └── qml/                # QML module (CoreDeck)
│   │       ├── Main.qml
│   │       ├── AppShell.qml
│   │       ├── Sidebar.qml
│   │       ├── NavItem.qml
│   │       ├── Theme.qml
│   │       ├── ChainBuilderDialog.qml
│   │       ├── CoreDeckMenu.qml
│   │       ├── CoreDeckMenuItem.qml
│   │       ├── CoreDeckMenuSeparator.qml
│   │       ├── CoreDeckSubmenu.qml
│   │       ├── ImportServersDialog.qml
│   │       ├── InstanceCard.qml
│   │       ├── InstanceContextMenu.qml
│   │       ├── LocalHopDialog.qml
│   │       ├── ServerEditorDialog.qml
│   │       ├── pages/          # Page components (qmldir + 9 pages)
│   │       ├── components/     # Reusable components (qmldir + 27 components)
│   │       └── dialogs/        # Dialog components (qmldir + 2 dialogs)
│   └── tests/                  # All automated test source
│       ├── unit/               # Unit tests (20 tests)
│       ├── integration/        # Integration tests (2 tests)
│       ├── qml/                # QML component tests (1 test)
│       └── fixtures/           # Test fixtures and generators
├── build/                      # Local build outputs only (never committed)
│   ├── debug/                  # Debug build artifacts
│   ├── release/                # Release build artifacts
│   ├── cores/                  # Local core binaries (manual install)
│   └── dist/                   # Portable package staging
└── .github/
    ├── workflows/              # CI/CD workflows
    │   ├── ci.yml
    │   ├── portable-linux.yml
    │   └── portable-windows.yml
    ├── ISSUE_TEMPLATE/
    └── PULL_REQUEST_TEMPLATE/
```

## Build Commands

### Debug Build (with AddressSanitizer)
```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

### Release Build
```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

### Portable Build (Linux)
```bash
cmake --preset release-portable
cmake --build --preset release-portable
# Output: build/release/dist/CoreDeck-Portable/
./build/release/dist/CoreDeck-Portable/CoreDeck
```

### Manual CMake (without presets)
```bash
# Debug
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure

# Release
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

## Test Commands

```bash
# Run all tests
ctest --test-dir build/release --output-on-failure

# Run specific test
ctest --test-dir build/release -R instance_repository --output-on-failure

# Run QML component tests (offscreen)
QT_QPA_PLATFORM=offscreen ctest --test-dir build/release -R qml_components --output-on-failure
```

## QML Architecture Rules

1. **Pure QML/Qt Quick only** — No Qt Widgets in UI layer
2. **Module: CoreDeck** — All QML files import `CoreDeck 1.0`
3. **qmldir files** — Each subdirectory (pages/, components/, dialogs/) has a qmldir
4. **RESOURCE_PREFIX "/"** — QML resources registered at `qrc:/CoreDeck/...`
5. **ApplicationController** — Exposed as `coreDeck` context property, all backend ops via Q_PROPERTY/Q_INVOKABLE
6. **Theme singleton** — `Theme.qml` provides design tokens (colors, spacing, fonts, radii)
7. **No Qt.rect()** — Use individual margin/padding properties (leftMargin, rightMargin, etc.)
8. **Responsive layouts** — Follow the implemented sizing rules in `docs/UI_SPECIFICATION.md`; do not assume breakpoints or collapse behavior that are not present in QML.

## UI source of truth

- `src/ui/qml/` is the actual UI implementation.
- `docs/UI_SPECIFICATION.md` is the only canonical UI design/behavior document.
- Do not use, recreate, restore, or refer to legacy HTML prototypes, React runtime exports, canvas JSON, or artboards.
- Keep the specification synchronized with approved QML changes.
- The presentation layer is QML/Qt Quick only; do not introduce Qt Widgets UI.

## Backend Implementation Expectations

- **Domain models** (`src/domain/`): Pure data structures, no Qt dependencies
- **Infrastructure** (`src/infrastructure/`): SQLite repositories, storage paths, database connection
- **Core adapters** (`src/core/`): Xray/sing-box config builders, share link parsers, subscription decoders, core release manager
- **Runtime** (`src/runtime/`): Core process management, latency probe, rotating logs
- **Application layer** (`src/application/`): Instance registry, port allocator
- **UI controller** (`src/ui/application_controller.cpp`): All Q_PROPERTY/Q_INVOKABLE for QML

## Core Download Policy

### Build-Time: No Automatic Downloads
- `COREDECK_FETCH_XRAY` defaults to `OFF` and is not enabled by any preset or CI
- No Xray/sing-box download during configure, build, or tests
- No bundled third-party core binaries in Git

### In-App Xray Download (Core Manager)
- Requires explicit user interaction via Tools → Core Manager
- Uses official Xray releases (HTTPS, TLS verified)
- Validates OS/architecture (x86_64)
- Verifies SHA256 checksum from release metadata
- Atomic install with rollback on failure
- Implemented in `src/core/core_release_manager.cpp/h`

### Manual Xray Installation
Users place Xray in one of these locations (checked in order):
1. `COREDECK_XRAY_PATH` environment variable
2. `build/cores/xray` (local build) or `CoreDeck-Portable/cores/xray` (portable)
3. System PATH (`xray` or `xray.exe`)

## Git Workflow

- Work directly on `master` branch
- No feature branches, no force pushes, no history rewrites
- Keep commits focused and understandable
- Verify `git status --short` and `git diff --check` before commit
- **Never commit build output, binaries, or portable packages**
- Push to `origin/master` only after all checks pass

## Local-Only Build Output Policy

The following must **never** be committed:
- `build/` directory and all subdirectories
- `*.o`, `*.a`, `*.so`, `*.dll`, `*.exe` files
- `CMakeCache.txt`, `CMakeFiles/`, `Makefile`
- `dist/CoreDeck-Portable/` and any portable output
- AppImage, ZIP, tarball artifacts
- IDE local state (`.vscode/`, `.idea/`, `*.user`)

The repository contains everything to reproduce the build, not the generated application.

## Key Files to Understand

- `src/main.cpp` — Application entry point, QML engine setup
- `src/ui/application_controller.h/cpp` — All backend operations exposed to QML
- `src/ui/qml/Main.qml` — Root QML component, page routing, theme tokens
- `src/ui/qml/theme/Theme.qml` — Color/theme singleton
- `CMakeLists.txt` (root) — Main build configuration, portable deployment
- `src/CMakeLists.txt` — Source subdirectory configuration (coredeck_domain, coredeck, QML module)
- `src/tests/CMakeLists.txt` — Test registration

## Common Tasks

### Adding a new QML component
1. Create `.qml` file in appropriate subdirectory (`pages/`, `components/`, `dialogs/`)
2. Add to corresponding `qmldir` file
3. Add to `qt_add_qml_module()` in `src/CMakeLists.txt`
4. Rebuild

### Adding a new C++ backend operation
1. Add method to `ApplicationController` (Q_INVOKABLE or Q_PROPERTY)
2. Implement in `application_controller.cpp`
3. Expose via context property `coreDeck` in `main.cpp`
4. Call from QML as `coreDeck.methodName(args)`

### Running the portable app locally
```bash
cmake --preset release-portable
cmake --build --preset release-portable
./build/release/dist/CoreDeck-Portable/CoreDeck
```

## Pre-existing Known Issues

1. **Portable QML runtime** — Verify that a clean portable build contains and resolves the QtQuick.Controls QML plugin. A successful C++ build alone does not prove that the QML application launches.
2. **Runtime/UI QA** — Verify all screens and dialogs in dark and light themes; do not claim the full UI is verified until the portable application has been launched and exercised.
3. **Performance** — Profile the current all-pages-in-one-scroll-view composition and QML data refresh behavior before increasing supported server/instance scale.
4. **Architecture** — Reduce business logic in `App.qml` and split the oversized `ApplicationController` incrementally, preserving backend behavior and tests.

---

*See `docs/REPOSITORY_STRUCTURE.md` for the current structure, directory responsibilities, build locations, core discovery, Core Manager download behavior, Portable output, and Git exclusion policy.*