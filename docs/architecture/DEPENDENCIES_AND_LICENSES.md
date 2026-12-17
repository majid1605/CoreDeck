# Dependencies and License Notes

## CoreDeck source

CoreDeck is distributed under the MIT License. See the repository-root
LICENSE file for the complete terms.

## Runtime dependencies

### Xray-core and sing-box

- Xray and sing-box are optional external runtime dependencies.
- Neither core is downloaded or bundled by default during configure, build, CI,
  or portable packaging.
- Users can install a core separately, place it in the portable cores/
  directory, add it to PATH, or select its executable in Tools > Core Manager.
- CoreDeck does not redistribute either core as part of its default artifacts.

## Build dependencies

- CMake 3.21 or newer.
- C++20 compiler (GCC 11+, Clang 13+, or MSVC 2022).
- Qt 6.4 or newer: Core, Gui, Sql, Network, Quick, Qml, QuickControls2,
  and QuickDialogs2.
- Qt Test is required when BUILD_TESTING=ON (the default).
- Ninja is used by the documented Linux and local preset builds.
- patchelf is recommended on Linux for Qt ELF runtime deployment.

The Linux and Windows CI workflows build the application, run CTest, verify
portable deployment (including the QtQuick.Controls QML plugin), and upload
platform-specific portable archives. Qt is dynamically deployed in those
archives. Before public redistribution, review the applicable Qt licensing
terms for the exact Qt build and deployment method. This document is a
dependency inventory, not legal advice.

## Supply-chain controls

- No third-party proxy-core executable is included in source control.
- The CI workflows do not download Xray or sing-box.
- Core binaries are obtained and managed separately by the user or through
  CoreDeck's explicit in-app Core Manager action.
