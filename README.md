# CoreDeck

CoreDeck is an independent desktop application for managing multiple isolated proxy environments from one interface.

This repository is being implemented from a clean start. It does not vendor, fork, or copy source code from another proxy client.

## Product direction
- Multiple independent Instances, each with its own core process, ports, configuration, and lifecycle.
- Xray is the first supported core; additional adapters are planned behind a stable interface.
- Separate Profiles/workspaces with their own server collections and subscriptions.
- Per-instance start, stop, restart, and bulk lifecycle controls.
- Linux and Windows are target platforms.

## Technology
C++20, Qt 6 Widgets, CMake, and Qt Test.

## Build
Configure with: cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
Build with: cmake --build build --parallel
Test with: ctest --test-dir build --output-on-failure

Qt 6 development packages and a C++20 compiler are required.

## Current status
The first commit establishes the domain model, an in-memory Instance registry, a minimal desktop shell, and unit tests. Core process launching, persistence, profiles, subscriptions, and real proxy traffic are not implemented yet.

See docs/PRODUCT_SPEC.md, docs/ARCHITECTURE.md, and docs/ROADMAP.md.
