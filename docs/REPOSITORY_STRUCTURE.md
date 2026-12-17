# CoreDeck Repository Structure

This document describes the current repository layout on master. The
maintained application UI is QML-only; removed HTML/artboard design references
are not part of this repository.

## Top-level layout

```
CoreDeck/
├── CMakeLists.txt
├── CMakePresets.json
├── src/
│   ├── application/
│   │   ├── profile_defaults.cpp/.h
│   │   └── ui_preferences.cpp/.h
│   ├── core/
│   ├── domain/
│   ├── infrastructure/
│   ├── runtime/
│   ├── ui/
│   │   ├── application_controller.cpp/.h
│   │   ├── application_controller_backup.cpp
│   │   ├── application_controller_view_state.cpp
│   │   ├── application_controller_preferences.cpp
│   │   ├── application_controller_profiles.cpp
│   │   ├── application_controller_models.cpp
│   │   ├── application_controller_cores.cpp
│   │   ├── application_controller_logs.cpp
│   │   ├── application_controller_settings.cpp
│   │   ├── application_controller_traffic.cpp
│   │   ├── application_controller_ui.cpp
│   │   ├── application_controller_instances.cpp
│   │   ├── application_controller_servers.cpp
│   │   └── qml/
│   │       ├── Main.qml
│   │       ├── components/
│   │       ├── dialogs/
│   │       ├── layout/
│   │       ├── state/
│   │       ├── theme/
│   │       └── views/
│   ├── tests/
│   │   ├── fixtures/
│   │   ├── integration/
│   │   └── unit/
│   └── CMakeLists.txt
├── cmake/
│   ├── FetchXray.cmake
│   └── FinalizePortable.cmake.in
├── docs/
│   ├── architecture/
│   ├── packaging/
│   ├── UI_SPECIFICATION.md
│   └── REPOSITORY_STRUCTURE.md
├── .github/workflows/
│   ├── ci-linux.yml
│   ├── ci-windows.yml
│   ├── portable-linux.yml
│   └── portable-windows.yml
├── AGENTS.md
├── CONTRIBUTING.md
├── LICENSE
└── README.md
```

## Source responsibilities

| Path | Responsibility |
|---|---|
| src/domain/ | Domain models and rules |
| src/application/ | Application use cases, registries, and port allocation |
| src/infrastructure/ | SQLite persistence, repositories, storage paths, consistent database snapshots, and backup companion files |
| src/core/ | Xray/sing-box adapters, configuration builders, parsers, and validation |
| src/runtime/ | Core processes, latency probes, and rotating logs |
| src/ui/ | C++ ApplicationController facade split into lifecycle, Instance/Profile/Server, backup, preferences, model, and QML adapter units |
| src/ui/qml/ | All presentation: theme, state adapter, navigation, views, dialogs, components |
| src/tests/unit/ | Unit tests |
| src/tests/integration/ | Live-core integration tests; skipped unless the matching core executable is configured |
| src/tests/fixtures/ | Process fixtures, config generators, and portable verification scripts |
| cmake/ | Portable deployment helpers |
| docs/UI_SPECIFICATION.md | Current QML UI behavior and visual specification |
| docs/architecture/ | Architecture, product, dependency, ApplicationController boundaries, and roadmap documentation |

## Build behavior

- CMake 3.21+ and Qt 6.4+ are the declared minimum versions.
- include(CTest) enables test registration when BUILD_TESTING=ON.
- src/tests/ is included only when testing is enabled.
- COREDECK_BUILD_PORTABLE defaults to ON. The default build assembles
  build/dist/CoreDeck-Portable/ using Qt's QML deployment API.
- Set -DCOREDECK_BUILD_PORTABLE=OFF to skip portable staging.
- Xray and sing-box are not downloaded or bundled by default.

## Portable package layout

```
CoreDeck-Portable/
├── CoreDeck                 # Linux launcher
├── CoreDeck.cmd             # Windows launcher
├── bin/                     # CoreDeck executable and Qt runtime
├── qml/                     # Imported QML modules and QML plugins
├── plugins/                 # Qt platform and SQL plugins
├── cores/                   # Empty unless an external core is supplied
├── data/
│   ├── coredeck.db
│   ├── instances/
│   ├── backups/
│   └── settings/
├── licenses/
├── portable.mode
└── README-PORTABLE.txt
```

All four workflow definitions are retained for future use and are manual-only (`workflow_dispatch`); push and pull-request triggers are disabled. The CI workflows contain Linux/Windows build and test jobs. The Portable workflows contain package creation and portable layout/startup checks. Do not dispatch them or run tests unless the maintainer explicitly requests it. A workflow definition alone is not evidence that a run passed.

## Git hygiene

Never commit build/, generated binaries, portable packages, CMake caches,
test output, IDE-local files, or user-specific configuration.
