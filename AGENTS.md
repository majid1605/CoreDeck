# CoreDeck — Agent Instructions

These instructions describe the repository as it exists on master. The
maintained application UI is QML-only under src/ui/qml/; do not recreate or
reference removed HTML/artboard design folders.

## Non-negotiable project rules

- Work directly on master; do not create extra branches or rewrite history.
- Keep the presentation layer in Qt Quick/QML. Do not introduce Qt Widgets UI.
- Keep persistence, proxy-core configuration, networking, process control, and
  diagnostics in C++ services/controllers rather than moving business logic into
  QML.
- Xray and sing-box executables are external runtime dependencies. Do not
  bundle or automatically download them during ordinary builds or CI.
- Every visible UI action must perform its real backend operation. Add or update
  relevant tests with each behavior change.
- Never claim a build, test, package, or runtime check passed unless its output
  is available.

## Repository layout

- src/domain/: domain models.
- src/application/: application use cases and registries.
- src/infrastructure/: SQLite repositories and storage paths.
- src/core/: Xray/sing-box adapters, config builders, parsers and validators.
- src/runtime/: process management, latency probes and rotating logs.
- src/ui/application_controller.*: C++ operations exposed to QML.
- src/ui/qml/: QML module, theme, state adapter, layout, views, components
  and dialogs.
- src/tests/unit/: unit tests.
- src/tests/integration/: optional live-core integration tests.
- src/tests/fixtures/: test fixtures and portable deployment checks.
- cmake/: portable deployment helper scripts.
- docs/UI_SPECIFICATION.md: current QML UI specification.
- docs/architecture/: architecture, product and technical documentation.

Do not refer to docs/design-reference/, legacy React prototypes, or removed
Qt Widgets screens as current source-of-truth material.

## Build and test

Requirements: CMake 3.21+, Qt 6.4+, C++20, Ninja (for presets), and patchelf
(recommended for Linux portable deployment).

```bash
cmake --preset release
cmake --build --preset release --parallel
ctest --preset release --output-on-failure
```

The default COREDECK_BUILD_PORTABLE=ON build assembles
build/release/dist/CoreDeck-Portable/. To skip staging, configure with
-DCOREDECK_BUILD_PORTABLE=OFF.

For a clean manual build:

```bash
cmake -S . -B build/check -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/check --parallel
ctest --test-dir build/check --output-on-failure
```

CTest includes portable layout verification and a QML startup smoke test when
portable staging is enabled. Live Xray/sing-box tests skip unless their
executable environment variables are explicitly supplied.

## QML rules

- Keep UI in src/ui/qml/; use the existing CoreDeck QML module.
- Use Theme.qml semantic tokens for shared colors.
- Keep Profile-owned servers and Proxy Chains inside Profile workflows; do not
  add a global Servers navigation page.
- A Chain is a Profile-owned server entry with ordered stable server IDs.
- Preserve Hop IDs and order during open/edit/save/reload unless the user
  explicitly changes the chain.
- Keep TCP reachability, real tunnel verification, and speed tests distinct.
- Use stable IDs, never display names or row indices, for persisted relations.

## Portable packaging

Qt's QML deployment API populates the portable directory, including imported
QML modules and platform plugins. The package includes a platform launcher,
bin/, qml/, plugins/, cores/, data/, and licenses/. Core binaries are
intentionally absent unless a user explicitly configures an external core for
a local package.

## Git hygiene

- Do not commit build/, binaries, portable archives, local IDE state, or
  user-specific configuration.
- Before committing, inspect git status --short and run git diff --check.
- Use focused commit messages and push only to origin master.
