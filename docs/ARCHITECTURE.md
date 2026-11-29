# Architecture

## Principles
- Domain rules must not depend on widgets or a specific proxy core.
- Each runtime Instance owns a separate child process and generated configuration.
- UI code calls application services; it does not construct core command lines.
- Core-specific behavior is isolated behind adapters.
- Persistence is accessed through repositories, not directly from widgets.

## Layers
1. Domain: Instance identity, core type, lifecycle state, Profile and Server value objects.
2. Application: use cases and orchestration, including Instance creation, port allocation, and runtime lifecycle.
3. Infrastructure: SQLite repositories, filesystem configuration store, QProcess supervision, and core adapters.
4. Presentation: Qt Widgets desktop shell.

## Planned core adapter contract
An adapter exposes capability metadata, configuration validation, configuration generation, executable discovery, and process arguments. The process supervisor owns QProcess lifetime and maps process events to Instance lifecycle state.

## Isolation boundary
Each Instance has a stable UUID and dedicated data directory. Its generated config, logs, selected Profile, allocated ports, and child process are scoped to that UUID. Shared UI state must never become shared runtime state accidentally.

## Current implementation
The initial commit contains only the domain Instance value type, an in-memory registry, a minimal Qt shell, and registry unit tests. Persistence and process supervision are future milestones.
