# ApplicationController boundaries

`ApplicationController` remains the Qt/QML-facing facade and owns runtime coordination. Its implementation is being separated by responsibility so QML-facing APIs stay stable while persistence, presentation assembly, and management workflows move into focused units.

## Current source split

| File | Responsibility |
|---|---|
| `application_controller.cpp` | Runtime orchestration, lifecycle coordination, and shared facade behavior |
| `application_controller_backup.cpp` | Backup/restore UI actions and user-facing operation results |
| `application_controller_view_state.cpp` | Focused-Instance, selected-Profile, status, and config-editor view properties |
| `application_controller_preferences.cpp` | Load/save and validation of UI preferences through `UiPreferences` |
| `application_controller_profiles.cpp` | Profile CRUD, atomic Profile/Subscription creation, default workspace selection, and Server deletion dependency analysis |
| `application_controller_models.cpp` | Batched Instance, Profile, Server, and Subscription view-model assembly and map conversion |
| `application_controller_cores.cpp` | Core Manager paths, managed release versions, installation status, and local executable selection |
| `application_controller_logs.cpp` | Log reading, clearing, and export |
| `application_controller_settings.cpp` | General settings and theme-token import/export |
| `application_controller_traffic.cpp` | Traffic model assembly and refresh coordination |
| `application_controller_ui.cpp` | Remaining QML-facing API adapters and view actions |
| `application_controller_instances.cpp` | Instance create/update/delete and atomic Profile/Server assignment workflows |
| `application_controller_servers.cpp` | Server create/delete data-management operations |
| `application/profile_defaults.cpp` | Shared Profile defaults applied to an Instance |

## Layer responsibilities

- `src/domain/` owns data types and invariants.
- `src/application/` owns application use-case helpers such as Instance registry, port allocation, and UI preference value objects.
- `src/infrastructure/` owns SQLite repositories, consistent online snapshots, and companion-file backup/restore.
- `src/runtime/` owns process supervision and runtime probes.
- `src/ui/` adapts those services to Qt properties, invokable actions, and QML presentation.

## Current improvements

- Profile list construction uses one aggregate statistics query rather than one server/subscription query per Profile.
- Subscription view models use one grouped per-Profile Server-count query; they no longer reload the entire Server list once per Subscription, and each feed reports its own Server count.
- Instance view-model assembly preloads Profile names and per-Profile Server maps once, instead of re-querying Profiles and Servers for each Instance. All map conversion and collection assembly now live in the dedicated models unit.
- Server list loading reads all three persisted test result types through one grouped join, rather than issuing multiple correlated lookups per Server.
- Backup/restore entry points and read-only view-state properties are isolated from the main controller unit; the infrastructure service validates companion manifests before replacing user files.
- Instance/Profile/Server CRUD and backup UI adapters are compiled as dedicated controller translation units, with corresponding regression-test sources registered but not executed.
- Instance creation, update, and deletion are grouped in a dedicated unit. Edits persist Profile and selected Server together, validate their ownership, update the runtime registry, and only restart a running Instance when runtime-relevant fields changed.
- Server deletion dependencies are calculated and enforced in C++, not duplicated in QML.
- Profile CRUD and Server CRUD are grouped into separate controller units.
- Profile creation, case-insensitive unique-name allocation, optional initial Subscription persistence (one SQLite transaction), and default manual-workspace target resolution are handled in C++.
- QML-facing API adapters, log workflows, settings/theme tokens, and traffic refresh are separated into dedicated translation units.
- The QML meta-object surface was reduced to methods actually called by the shipped QML; legacy service methods remain public C++ methods for internal callers and tests, but are no longer unnecessarily exposed as QML invokables.
- QML remains responsible for presentation, user confirmation, and layout; persistence and cross-record integrity rules belong in C++.

## Follow-up extraction boundaries

The remaining large runtime/controller implementation should be moved incrementally into focused application services (Instance lifecycle coordination, subscription refresh orchestration, and runtime event handling). Keep the existing QML API stable during those extractions, preserve transaction boundaries, and add regression tests before moving each responsibility. Do not mix UI refactoring with changes to runtime semantics.
