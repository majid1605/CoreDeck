# CoreDeck Project Analysis Report

> **Note to all agents:** This file serves as the running project report. Every agent MUST append their findings, analysis, and recommendations to this file at the end of each task. Do not overwrite — only append with a new dated section.

---

## 2026-12-12 — Initial Codebase Analysis (Agent: Nvidia)

### 1. Project Overview

**CoreDeck** is a native Qt 6 (C++20) desktop proxy client for managing multiple isolated proxy-core instances (Xray, sing-box) from a single application.

**Key Capabilities:**
- Multi-Instance management with independent ports, configs, processes, logs
- Profile/Server/Subscription workspaces with share-link import (VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS, NaiveProxy)
- Visual Proxy Chain builder with dependency-aware import/export
- DNS/Routing JSON editor with unknown-field preservation
- Core Manager: download/install/verify official Xray/sing-box releases (SHA-256)
- Monitoring: TCP latency, HTTP speed test, Xray StatsService, sing-box Clash API
- Backup/Restore bundles (SQLite + configs + logs + settings)
- Portable packaging: Linux AppImage, Windows ZIP

---

### 2. Architecture Layers

```
Presentation (QML)          → src/ui/qml/
    App.qml (Singleton adapter)
UI Controller               → src/ui/application_controller.h/cpp
    300+ Q_INVOKABLE methods, all backend ops exposed as coreDeck context property
Application Layer           → src/application/
    InstanceRegistry, PortAllocator
Domain Models               → src/domain/
    Instance, Profile, Server, Subscription (pure C++, no Qt)
Infrastructure              → src/infrastructure/
    SQLite repos, DatabaseConnection, StoragePaths
Core Adapters / Runtime     → src/core/, src/runtime/
    ConfigBuilders, Adapters, CoreProcessManager, LatencyProbe, RotatingLog
```

---

### 3. Critical Issues Identified

| # | Severity | Issue | Impact |
|---|----------|-------|--------|
| 1 | 🔴 **Critical** | **ApplicationController is a God Class** — 470-line header, 300+ Q_INVOKABLE, all domain logic in one class | Violates SRP, untestable, maintenance nightmare |
| 2 | 🔴 **Critical** | **Business logic in QML `App.qml`** — `createInstance`, `saveChain`, `routingRules`, `v2rayDns`, `trafficTimer` all in QML | Untestable, couples UI to logic, performance issues |
| 3 | 🔴 **Critical** | **Duplicate APIs** — `addInstance()` + `addInstanceFromUi()`, `startInstance()` + `startInstanceFromUi()`, etc. | Code duplication, inconsistency bugs |
| 4 | 🔴 **Critical** | **Hardcoded Iran-specific DNS/Routing in QML** — `v2rayDns`, `v2rayRules`, `routingPresets` baked into `App.qml` | Non-configurable, locale-coupled, untestable |
| 5 | 🔴 **Critical** | **System Tray only via `Qt.labs.platform`** — Unstable module, no fallback to `QSystemTrayIcon` | Wayland/Windows reliability issues |

| 6 | 🟠 **High** | `instancesData`/`profilesData` recomputed on every `revision`/`statsTick` change | O(N) full remap per frame, scales poorly |
| 7 | 🟠 **High** | `profilesData.servers` lazy-load triggers N+1 SQL queries via `Object.defineProperty` getter | UI jank, unbounded DB hits |
| 8 | 🟠 **High** | 1-second `trafficTimer` in QML increments `statsTick` → full UI re-evaluation | High idle CPU, unnecessary signal emission |
| 9 | 🟠 **High** | **No QML unit tests** — `test_qml_components` fails (module registration) | Business logic in QML completely untested |
| 10 | 🟠 **High** | `CoreReleaseManager` only supports x86_64 (hardcoded `arch != "x86_64" return false`) | No ARM/Apple Silicon support |
| 11 | 🟠 **High** | Sing-box NaiveProxy availability is build-time only, no runtime check | Silent launch failure if missing |

| 12 | 🟡 **Medium** | PortAllocator uses `netstat`/`ss` system calls for collision check | Non-portable, slow |
| 13 | 🟡 **Medium** | Subscription refresh interval in QSettings, not SQLite | Out-of-band with profile repo |
| 14 | 🟡 **Medium** | `testProgressFromUi()` polling-based, not event-driven | Inefficient progress updates |
| 15 | 🟡 **Medium** | Theme inconsistency: `Theme.qml` tokens vs `App.qml` direct `Theme.dark` toggle vs `ApplicationController::themeMode` | Confusing state management |
| 16 | 🟡 **Medium** | Chain validation only at save-time, no circular-dep/disabled-hop check | Invalid chains persist |
| 17 | 🟡 **Medium** | Backup manifest versioning manual, no migration path | Restore fragility |
| 18 | 🟡 **Medium** | WireGuard userspace only in sing-box, Xray adapter missing | Protocol gap |

| 19 | 🟢 **Low** | `FileReader` misnamed — only wraps `QSettings` | Misleading API |
| 20 | 🟢 **Low** | `json_syntax_highlighter` depends on `QSyntaxHighlighter` (Widgets) | Potential QML-only build conflict |
| 21 | 🟢 **Low** | `CMakeLists.txt` forces `QT_DEPLOY_USE_PATCHELF=ON` | Deploy fails on distros without patchelf |
| 22 | 🟢 **Low** | Missing `CODE_OF_CONDUCT.md`, `SECURITY.md` | Governance gaps |
| 23 | 🟢 **Low** | CI matrix only Ubuntu latest; no Windows/macOS | Platform regression risk |

---

### 4. Recommendations (Prioritized)

#### Phase 1 — Critical Refactor (Do First)
1. **Decompose `ApplicationController`** into focused controllers:
   - `InstanceController`, `ProfileController`, `ServerController`
   - `SubscriptionController`, `ChainController`, `CoreManagerController`
   - `BackupController`, `TrafficController`, `SettingsController`
2. **Extract all business logic from `App.qml`** to C++ controllers
3. **Remove duplicate `*FromUi()` APIs** — keep single canonical version

#### Phase 2 — Architecture Hardening
4. **Move DNS/Routing presets to Domain/Infrastructure** — configurable, persisted in SQLite, predefined in JSON resources
5. **Abstract System Tray** — `TrayService` interface with `PlatformTray` / `WidgetTray` implementations
6. **Add ARM/Apple Silicon support** to `CoreReleaseManager`

#### Phase 3 — Quality & Performance
7. **Replace computed `var` properties with `QAbstractListModel`** — role-based updates, no full recompute
8. **Write QML unit tests** by extracting logic to testable C++ classes
9. **PortAllocator**: use `QTcpServer::listen(0)` for free-port detection
10. **Expand CI matrix**: Ubuntu + Windows + macOS

---

### 5. Overall Assessment

| Dimension | Score | Notes |
|-----------|-------|-------|
| Feature Completeness | 85% | M0–M6 mostly delivered per ROADMAP.md |
| Code Quality / Maintainability | 35% | God Class, QML logic, massive duplication |
| Test Coverage | 60% | Good unit tests; integration/QML tests lacking |
| Portability | 70% | Linux/Win OK; ARM missing; Tray fragile |
| Documentation | 80% | README, AGENTS, ARCHITECTURE thorough |

**Verdict:** Feature-rich but **architecturally fragile**. Technical debt velocity will stall new features and ship subtle bugs (duplicate API inconsistency, QML timer CPU burn, Iran-hardcoded logic). **Phase 1 refactor is a prerequisite for sustainable development.**

---

## 2026-12-12 — GitHub Repository Replacement Task (Agent: Nvidia)

### Task Summary
Completely replace the GitHub repository `git@github.com:majid1605/CoreDeck.git` with the current local CoreDeck project.

### Actions Performed

1. **Initialized local git repository** at `/home/majid/Projects/CoreDeck-final`
2. **Created comprehensive `.gitignore`** covering build outputs, CMake files, IDE files, Qt artifacts, portable outputs, test outputs, and system files
3. **Configured SSH authentication** using existing `github-majid` host alias (resolves to `git@github.com` with `id_ed25519_majid` key)
4. **Added remote origin** pointing to `github-majid:majid1605/CoreDeck.git`
5. **Fetched existing remote state** — backed up 204 files from previous repository structure
6. **Committed local project** (168 files) as new root commit `93bf487`
7. **Force-pushed to master** — completely replaced remote contents
8. **Fixed test configuration** — added `enable_testing()` to root CMakeLists.txt and conditional `add_subdirectory(tests)` in src/CMakeLists.txt
9. **Built and tested** both Release and Debug configurations
10. **Pushed final changes** — commit `d211ba3`

### Verification Results

| Check | Result |
|-------|--------|
| SSH remote URL | `github-majid:majid1605/CoreDeck.git` ✓ |
| Latest commit hash | `d211ba3` ✓ |
| Local/remote commit match | Yes ✓ |
| Branch structure | Only `master` branch ✓ |
| Remote file count | 168 files (matches local) ✓ |
| Obsolete files removed | Yes (204 → 168 files) ✓ |
| Release build | Success ✓ |
| Debug build | Success ✓ |
| Release tests (22/22) | All passed ✓ |
| Debug tests (22/22) | All passed ✓ |
| No additional branches created | Confirmed ✓ |

### Files Added (Key Categories)
- **Source code**: 60+ C++ files across domain, application, infrastructure, core, runtime, ui layers
- **QML UI**: 29 QML files (Main, views, components, dialogs, layout, state, theme)
- **Documentation**: 33 markdown files (architecture, design-reference, packaging)
- **Tests**: 22 unit/integration test executables + fixtures
- **Build config**: CMakeLists.txt, CMakePresets.json, cmake/ modules
- **Assets**: 8 PNG design screenshots, tray.png

### Files Removed (from previous remote)
- `.clang-format`, `.clang-tidy`, `.editorconfig`
- `.github/workflows/` (3 CI workflow files)
- Old QML structure: `AppShell.qml`, `ChainBuilderDialog.qml`, `CoreDeckMenu*.qml`, `ImportServersDialog.qml`, `InstanceCard.qml`, `InstanceContextMenu.qml`, `LocalHopDialog.qml`, `NavItem.qml`, `ServerEditorDialog.qml`, `SidebarNavItem.qml`
- Old component structure: 27 component files (BandwidthChart, Chip, CodeEditor, CoreCard, CoreStatusRow, Fieldset, InstanceDashboardCard, InstanceListItem, LabeledField, LevelToggle, ManualServersTab, ModalDialog, OutboundBar, OutlineItem, ProfileCard, ProtocolBadge, RouteArrow, RoutePill, RoutePreviewPill, SegmentedControl, ServerTypeCard, SettingsSection, Sparkline, StatTile, StatusPill, SubscriptionCard, SubscriptionTab, Table, ValidationRow)
- Old dialog structure: `RoutingDnsDialog.qml`, `ServerDialog.qml`
- Old page structure: 9 page files (AppearancePage, ConfigEditorPage, CoreManagerPage, DashboardPage, InstancesPage, LogsPage, ProfilesPage, SettingsPage, TrafficPage)
- QML test: `src/tests/qml/test_qml_components.cpp`

### Notes
- The local project is the authoritative version per task requirements
- CI/CD workflows (`.github/workflows/`) were not present in local project and thus not included
- All build artifacts, CMake caches, and temporary files properly excluded via `.gitignore`
- Repository history rewritten (force push) as required for complete replacement

---
*End of task report. Subsequent agents must append their reports below this line.*