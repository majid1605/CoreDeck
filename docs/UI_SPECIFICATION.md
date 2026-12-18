# CoreDeck UI Specification

> **Canonical UI reference.** This document describes the UI that is currently implemented in `src/ui/qml/`. The QML source code is the implementation source of truth; this document records its visible structure, design tokens, theme behavior, and interaction conventions. When this document and the QML code differ, inspect the running application and update this document alongside the approved code change.
>
> The previous HTML prototypes, React runtime, exported canvas data, and artboard package are obsolete. They are not design references, acceptance criteria, or implementation dependencies. Do not recreate or compare the current UI against them.

## 1. UI technology and source layout

CoreDeck's presentation layer is **Qt Quick / QML only**. C++ supplies application services and backend operations; it must not introduce a parallel Qt Widgets UI.

| Responsibility | Canonical source |
|---|---|
| Application window, top bar, page composition, tray integration | `src/ui/qml/Main.qml` |
| Color palette and dark/light mode | `src/ui/qml/theme/Theme.qml` |
| UI state and calls into the C++ controller | `src/ui/qml/state/App.qml` |
| Main navigation | `src/ui/qml/layout/Sidebar.qml` |
| Bottom status information | `src/ui/qml/layout/AppStatusBar.qml` |
| Reusable cards, buttons, badges, stats and server table | `src/ui/qml/components/` |
| Screens | `src/ui/qml/views/` |
| Modal workflows | `src/ui/qml/dialogs/` |
| C++ operations exposed to QML | `src/ui/application_controller.h/.cpp` |

Current QML screens:

- `DashboardView.qml`
- `InstanceManagerView.qml`
- `ProfileManagerView.qml`
- `CoreManagerView.qml`
- `LogsView.qml`
- `TrafficView.qml`
- `StatisticsView.qml`
- `ConfigEditorView.qml`
- `SettingsView.qml`
- `HelpView.qml`

Shared dialogs include About, Chain, Info, New Instance, New Profile, Server Editor, and Server Picker. Shared components include ActionButton, Card, CoreBadge, ServerTableCard, Stat, Spark, and StatusDot.

## 2. Application shell and layout

The current root window is defined in `Main.qml`:

- Initial size: **1240 × 800**.
- Minimum size: **960 × 620**.
- The application background is `Theme.bgCanvas`.
- The application toolbar remains available on the Dashboard and other pages; it displays global search, theme presets, tray, and fullscreen actions when enabled.
- The main body is a horizontal composition: a **220 px** navigation sidebar and a scrollable page area.
- The page area uses **16 px** outer content offsets and **16 px** vertical spacing between page components.
- The shared `AppStatusBar` sits at the bottom of the window.
- Pages are composed in the root scroll view; each view controls visibility through `App.activeView`.
- The Dashboard grid calculates its column count from available width using a 320 px layout basis. This is the current responsive behavior; do not document unimplemented breakpoints as if they exist.

The tray menu currently exposes Show, Start All, Stop All, and Exit. Closing the window can hide it to the tray according to the persisted preference.

## 3. Navigation structure

The sidebar is currently a fixed-width, 220 px QML component with 10 px outer margins and compact 3 px item spacing.

Navigation groups and entries:

### Workspace
- Dashboard
- Workspace contains the Instance and Profile collections in the primary sidebar.
- Instances and Profiles are navigation entries in the primary sidebar; each page provides its own horizontal selector at the top.
- The Instances page selector includes a per-Instance color picker; selecting an Instance focuses its settings without adding another vertical navigation rail.
- The Profiles page selector opens that Profile's server workspace.
- Cores

### Monitor
- Logs
- Traffic Monitor
- Statistics

### Bottom actions
- Config Editor
- Settings
- Help
- About
- Exit

There is **no standalone Servers navigation page**. Server management belongs to the selected Profile workspace. Profile and Instance data remain distinct: a Profile owns its server collection; an Instance selects a Profile and one server from that Profile.

The active navigation item uses `Theme.bgHover` and `Theme.textMain`; inactive entries use `Theme.textMuted`. Hover uses `Theme.bgElevated`.

## 4. Color system and themes

All shared semantic colors are defined in `theme/Theme.qml`. Dark mode is the default (`Theme.dark = true`). The user's selection is loaded and persisted through the settings bridge.

### 4.1 Theme-dependent tokens

| Token | Dark | Light | Purpose |
|---|---|---|---|
| `bgCanvas` | `#090d18` | `#f4f6fa` | Main window/page background |
| `bgSurface` | `#171d30` | `#ffffff` | Cards, sidebar and surfaces |
| `bgElevated` | `#202a43` | `#eef1f6` | Buttons and elevated controls |
| `bgHover` | `#29334f` | `#e2e8f2` | Hover and selected surfaces |
| `bgMenuBar` | `#0b1020` | `#e9edf4` | Menu-bar surface token |
| `bgConsole` | `#090a0d` | `#ffffff` | Console/editor surface |
| `border` | `#303b56` | `#d3d9e4` | Borders and separators |
| `textMain` | `#f1f5f9` | `#161b26` | Primary text |
| `textMuted` | `#94a3b8` | `#4b5568` | Secondary text |
| `textDim` | `#64748b` | `#8a93a5` | Tertiary/quiet text |

### 4.2 Semantic colors (shared by both themes)

| Token | Value | Meaning |
|---|---|---|
| `primary` | `#3b82f6` | Primary action, selection, links |
| `primaryHover` | `#2563eb` | Hovered primary action |
| `success` | `#10b981` | Running/healthy/success state |
| `warning` | `#f59e0b` | Warning or in-progress state |
| `danger` | `#ef4444` | Error, destructive action |
| `xray` | `#8b5cf6` | Xray identity |
| `singbox` | `#06b6d4` | sing-box identity |

### 4.3 Theme rules

1. Use semantic `Theme.*` tokens for shared UI colors; do not scatter new hard-coded palette values through QML.
2. Both themes must remain readable. Main text, muted text, dim text, borders, hover states, and selected states must be checked in both modes.
3. Cards and controls should be visually distinct from the page background without introducing arbitrary bright surfaces in dark mode.
4. Status colors must communicate state consistently: success for healthy/running, warning for caution/progress, danger for errors/destructive actions.
5. The theme switch must apply at runtime without restarting the application and must persist the selection. Manual presets/toggles disable follow-system mode; when follow-system is enabled, startup uses the native Qt system palette.
6. If a new semantic color is needed, add it to `Theme.qml` and document it here.

## 5. Typography, spacing, shape, and controls

The current theme singleton centralizes **colors and the dark/light flag**. It does not yet define a complete typography, spacing, or radius token system. Those values currently live in individual QML components; do not claim otherwise.

Observed conventions in the current implementation:

- Main page headings commonly use 22 px bold text.
- Dialog headings commonly use 15 px bold text.
- Standard ActionButton labels use 12 px medium-weight text.
- Supporting labels commonly use 12 px text.
- Numeric counters, ports, rates, and console data use monospace fonts where appropriate.
- The status bar uses JetBrains Mono at 11 px.
- The shared ActionButton is 30 px high with a 6 px radius.
- Centered modal surfaces commonly use a 10 px radius and 18 px padding.
- Sidebar outer margins are 10 px; its navigation rows are 34 px high.
- Profile list entries are 66 px high with a 10 px radius.
- Layouts generally use compact spacing (3–16 px depending on hierarchy).

Use existing shared components before introducing new one-off controls. If typography, spacing, or shape tokens are later centralized, update this document with their exact values.

## 6. Shared components

### Card
A shared surface for grouped information and controls. Uses `Theme.bgSurface` and `Theme.border`; optional title text is displayed above its content.

### ActionButton
A compact 30 px action control with these variants:

- `primary`: filled blue background and white label.
- `secondary`: elevated surface, border, and main text.
- `success`: subtle green surface/border and success-colored label.
- `danger`: subtle red surface/border and danger-colored label.

Hover states use the corresponding semantic hover/surface color.

### Stat and Spark
Stat cards show a muted label, prominent monospace value, optional note, and optional compact trend sparkline.

### CoreBadge, StatusDot, ServerTableCard
These components communicate the selected core, operational state, and Profile-owned server list. Server rows display the server name, protocol, endpoint/chain summary, latency/test state, and available row actions.

## 7. Screen descriptions

### Dashboard
- Page heading and total/running Instance count.
- Stop All, New Instance, and Start All actions.
- Four summary cards: running Instances, download rate, upload rate, and transferred total.
- Header actions expose New Instance and New Profile directly; Start All, Stop All, and monitor navigation are grouped in the overflow menu.
- The lower dashboard workspace includes live active-Instance and Profile-server selectors, real navigation to server/Instance/config editors, per-Instance core/port/Profile information, traffic totals, and operational quick actions (start/stop all, restart active, clear/export logs).
- Filters for all/running/stopped Instances.
- A responsive RTL-aware equal-cell grid with a 240 px minimum card width, 16 px desktop / 12 px compact spacing, and a column count derived from the actual grid container width (not the application window width).
- Every Instance card has the same fixed 240 px height and equal width within the grid; the final row is not stretched and remains aligned to the RTL start edge.
- Tor is a permanent, non-removable dashboard card and is always the first card, independent of pin state and user ordering.
- Non-Tor Instance cards can be pinned and reordered by dragging the dedicated grip. Pin state and manual order persist in user settings; pinned cards are grouped immediately after Tor.
- Each card uses a subtle tint derived from its Instance color. Card actions are grouped into a compact header and a primary footer action; secondary actions live in the three-dot menu.
- Each Instance card shows its name/state, Core, selected server/protocol, endpoint, latency/test state, local SOCKS/HTTP ports, Profile, current traffic, auto-start state, and available Start/Stop actions.

### Instances
- A horizontal Instance selector at the top of the page, including each Instance's independent color control, followed by selected Instance details.
- Start/Stop/Restart/Delete controls.
- Instance settings including name, Core, log level, local ports, and startup behavior.
- Selected Profile/server summary and server picker/edit/test actions.
- Per-Instance routing editor with rule list, presets, and JSON conversion.
- DNS hosts/servers editor with presets.
- Inbound, mux, domain strategy, and system-proxy controls.
- Apply/Cancel and generated/manual configuration navigation.

### Profiles
- Profile selection is owned by the primary sidebar; the Profile page does not render a second Profile navigation column. The page header retains the Create Profile action.
- Main column: rename, use in active Instance, and delete actions.
- Profile content tabs: Favorites, Manual, and Subscriptions.
- Manual server actions: Add Server, From Clipboard, From File, and Chain.
- Subscription controls: name, URL, refresh interval, Apply, Refresh, Remove, and Add Subscription.
- Server tools: filter, Ping All, Real All, cancel tests, remove duplicates, and remove tested failures.
- ServerTableCard displays the selected tab's servers.
- A Chain is a Server entry owned by the current Profile; it is not a separate global resource.

### Core Manager
Shows Xray and sing-box installation/path state and provides install-latest and choose-binary actions.

### Logs
Shows the selected Instance's logs with Instance switching, pause/resume, clear, export, level filters, search, and a console-style output surface.

### Traffic Monitor
Shows recent download/upload history and per-Instance traffic/rate distribution.

### Statistics
Shows per-Instance upload/download totals and the available CPU/memory status fields.

### Config Editor
Shows the selected Instance's raw configuration with Validate, Save Override, Back to Generated, validity/status feedback, and a monospace editor surface.

### Settings
- General: startup, tray behavior, exit confirmation, and language.
- Network & Testing: TCP concurrency/timeout, optional TCP ping target URL (host and port are used; URL path is ignored), independently configurable real-tunnel verification and speed-download URLs, DNS defaults, and routing defaults.
- IP API: endpoint, key, and optional key header.
- Appearance: all twelve dark/light presets, independent accent color (blue, green, purple, orange, red, teal), follow-system mode, toolbar visibility, and toolbar style. The selected accent is applied through the shared Theme singleton and persisted independently of the preset.
- Keyboard Shortcuts: editable sequences for the actual application shortcuts; empty or duplicate sequences are rejected. Defaults: Ctrl+N, Ctrl+V, F5, F11, Ctrl+S, Ctrl+F, Ctrl+Shift+N, Ctrl+Shift+S, Ctrl+Shift+R, and Escape.
- Data & Backup: Backup Data and Restore Data.
- Each category has independent Save, Cancel, and Reset actions.

### Help
Shows concise in-app documentation for Instances, Profiles/Subscriptions, manual imports, and keyboard shortcuts.

## 8. Dialogs and modal workflows

- **New Instance:** Instance name, Core selection, SOCKS port, Profile selection, and a server from that Profile.
- **New Profile:** Profile name and optional subscription URL.
- **Server Editor:** protocol selection for new entries, optional pasted share link, name/address/port, protocol-specific fields, and TCP/Real test actions when editing. The editor supports the protocol list defined in the QML source.
- **Chain Dialog:** Chain name and ordered Hop list, add/remove/reorder Hop actions, and Save Chain. Existing Hop IDs must be loaded and preserved when editing.
- **Server Picker:** choose a server belonging to the selected Profile.
- **Info/About:** information, confirmation, and application details.

Centered dialogs are intentional modal surfaces. Menus and contextual actions must remain anchored to their invoking controls; they must not unexpectedly appear in the center of the application.

## 9. Interaction and implementation rules

1. Keep the UI in QML/Qt Quick. Do not add a Qt Widgets-based parallel UI.
2. Keep domain rules, persistence, network work, process control, and test execution in C++ services/controllers. QML should present state and dispatch user intent, not become the owner of business rules.
3. Every visible action must perform its real advertised operation. No visual-only buttons, fake success messages, or placeholder actions.
4. Use the shared `App` adapter for UI state and the `coreDeck` context object for backend operations, while progressively reducing business logic in `App.qml`.
5. Use stable IDs for Profile, Server, Chain Hop, and Instance relationships. Never rely on display names or row indices for persistence.
6. A Chain is a Profile-owned Server entry. Editing it must preserve its Hop IDs and order unless the user changes them.
7. Do not add a global Servers navigation item; manage servers inside Profiles.
8. Keep the three diagnostic operations distinct: TCP reachability/latency, real tunnel verification, and speed measurement. Their result, progress, cancellation, and last-run details must be visible.
9. Preserve keyboard navigation, focus visibility, clear disabled states, and safe confirmation for destructive operations.
10. Update this document whenever an approved UI change changes a screen, token, navigation item, dialog, or shared component.

## 10. Known implementation gaps (not design requirements)

These are issues to fix, not features to copy:

- The color tokens are centralized, but typography/spacing/radius tokens are not yet centralized.
- The sidebar is currently fixed-width; the current implementation does not provide a complete responsive collapse system.
- The root QML file composes all views in one scrollable column and switches visibility; profile/instance scale and hidden-page costs need profiling.
- `App.qml` still contains business decisions and data transformations that belong in C++.
- `ApplicationController` exposes a very large QML-facing API; responsibilities need gradual separation.
- QML loading and portable Qt Quick Controls plugin deployment must be verified with a clean portable launch.
- UI interaction tests and visual verification in both themes are not yet sufficient to certify every page.

## 11. Acceptance checklist for UI changes

- [ ] The affected screen matches the current CoreDeck visual language and this specification.
- [ ] Dark and light themes are both checked.
- [ ] The action is connected to real backend behavior.
- [ ] Loading, empty, error, disabled, and success states are handled.
- [ ] Keyboard/focus behavior remains usable.
- [ ] Relevant automated tests pass.
- [ ] The portable application launches and the affected screen is checked at minimum and normal window sizes.
- [ ] This document is updated if the visible UI or tokens changed.

## 8. Localization and RTL

- The Settings language preference accepts System, English, Persian, Chinese, and Russian. RTL layout direction is enabled for Persian, Arabic, Hebrew, and Urdu selections (and for a matching system locale when System is selected).
- RTL mirroring is applied at the application-window root with child inheritance so shared page layouts follow the selected direction. Nested dialogs, context menus, tables, and popup placement still require visual review on a real GUI session.
- Text translation is not yet complete; enabling RTL changes layout direction and does not imply that every visible string has been localized.
- The Appearance category exposes a Follow system light/dark option. A manually selected preset or toolbar toggle turns this option off so a saved manual choice remains stable across restarts.
