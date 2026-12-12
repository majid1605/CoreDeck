# CoreDeck UI Redesign — Technical Task Breakdown

**Source of Truth:** `docs/UI_IMPLEMENTATION_SPEC.md` + 18 HTML artboards in `docs/design-reference/html/`
**Current State:** QML partially implemented (~40% of screens), monolithic Main.qml (238K lines), backend feature-complete
**Target:** Production-quality QML UI matching all 18 design references, both themes, RTL support

---

## Phase 0: Foundation & Infrastructure (Week 1)

### 0.1 QML Architecture Refactor
- [ ] **ARCH-001** Split monolithic `Main.qml` into modular components:
  - `AppShell.qml` — window, top bar, sidebar, content area
  - `Sidebar.qml` — focused instance card, nav groups, start/stop all
  - `pages/DashboardPage.qml`
  - `pages/InstancesPage.qml`
  - `pages/ProfilesPage.qml`
  - `pages/ConfigEditorPage.qml`
  - `pages/CoreManagerPage.qml`
  - `pages/TrafficPage.qml`
  - `pages/LogsPage.qml`
  - `pages/SettingsPage.qml`
  - `pages/AppearancePage.qml`
- [ ] **ARCH-002** Create `Theme.qml` singleton with all design tokens (§3.1-3.5)
  - Dark/Light base themes + 4 presets (Graphite, Midnight Navy, OLED Black, Paper Light, Sand Light)
  - 5 accent choices (Blue, Teal, Violet, Amber, Rose)
  - Derived tokens: `accentText`, `accentSoft`, `accentRing`, `onAccent`
  - Runtime theme switching without restart
- [ ] **ARCH-003** Create reusable component library:
  - `Card.qml` — selectable card with states (default/selected/hover)
  - `StatusPill.qml` — running/stopped/warning/error states
  - `ProtocolBadge.qml` — colored per protocol type
  - `Table.qml` — virtualized, sortable, with radio selection
  - `SegmentedControl.qml` — TLS/REALITY, editor modes
  - `Chip.qml` — transport, filters
  - `CodeEditor.qml` — syntax highlighting, line numbers, folding
  - `Sparkline.qml` — dual-series (download/upload)
  - `ModalDialog.qml` — backdrop, 920px max, radius 16, focus trap

### 0.2 Design Token System
- [ ] **TOKEN-001** Implement all colour tokens from §3.1 table (both themes)
- [ ] **TOKEN-002** Implement theme presets (§3.2) and accent choices
- [ ] **TOKEN-003** Implement typography scale (§3.3) — Inter + JetBrains Mono, Persian: Vazirmatn
- [ ] **TOKEN-004** Implement spacing/radius/size tokens (§3.4)
- [ ] **TOKEN-005** Implement component styles (§3.5) — buttons, cards, tables, tabs, icons

---

## Phase 1: App Shell & Navigation (Week 1-2)

### 1.1 Top Bar (56px)
- [ ] **SHELL-001** Logo mark (28px rounded square, accent bg, diamond glyph)
- [ ] **SHELL-002** "CoreDeck" wordmark + version pill
- [ ] **SHELL-003** Flexible spacer
- [ ] **SHELL-004** Status pill: green dot + "Focused: {instance} · {core} · SOCKS {port}"
- [ ] **SHELL-005** Window controls (drag, minimize, maximize, close) — frameless window

### 1.2 Sidebar (240px)
- [ ] **SHELL-006** Background `side`, right border `border`
- [ ] **SHELL-007** Focused Instance Card:
  - "FOCUSED INSTANCE" label + status pill (● RUNNING/○ STOPPED)
  - Instance dropdown, ports in mono, Start/Stop/Restart buttons
- [ ] **SHELL-008** Nav Groups (11px uppercase headings):
  - **RUNTIME:** Dashboard · Instances (badge) · Traffic Monitor · Logs
  - **CONFIGURE:** Profiles & Servers (badge) · Config Editor · Core Manager
  - **APP:** Settings · Appearance
- [ ] **SHELL-009** Nav Item: 38px, 16px icon, 13.5px label
  - Active: `accentSoft` bg, `accentRing` inner ring, `accentText` icon
  - Inactive: `text2` label, `muted` icon
- [ ] **SHELL-010** Spacer + Start All (success style) / Stop All (danger style) + "N/M running"
- [ ] **SHELL-011** Responsive collapse: <1100px → icons only, <760px → drawer

### 1.3 Content Area
- [ ] **SHELL-012** Padding 28/32px, H1 (26px/700), description in `muted`, actions right-aligned
- [ ] **SHELL-013** Page routing via `coreDeck.openPageFromUi(index)` + `StackLayout`/`Loader`

---

## Phase 2: Dashboard Page — `Main` (Week 2)

### 2.1 Stat Tiles (4 cards, responsive grid)
- [ ] **DASH-001** Instances count
- [ ] **DASH-002** Running (success color)
- [ ] **DASH-003** Saved servers (total + "x subscriptions · y manual")
- [ ] **DASH-004** Traffic today (GB, with up/down breakdown)

### 2.2 Instance Cards Grid
- [ ] **DASH-005** Responsive grid: min 300px, max 340px per card
- [ ] **DASH-006** Card content:
  - Name, core badge, status pill
  - Profile / Outbound / Chain / Ports rows
  - Two-line sparkline (download `accent`, upload amber)
  - Live ↑/↓ + uptime
  - Start|Stop, Restart, Test buttons
- [ ] **DASH-007** Context menu on right-click (Start/Stop/Restart/Edit/Duplicate/Logs/Delete)
- [ ] **DASH-008** Empty state: "No instances yet" + "+ New instance" CTA

### 2.3 Bandwidth Chart (all instances, 60s)
- [ ] **DASH-009** Area (download, `accentSoft`) + line (download `accent`) + line (upload amber)
- [ ] **DASH-010** Legend, y-axis labels, gridlines, time labels (-60s to now)

### 2.4 Recent Events
- [ ] **DASH-011** Time (mono), coloured verb (Started/Updated/Warning/Error), text
- [ ] **DASH-012** "Open logs" link → Logs page

### 2.5 Proxy Cores Status
- [ ] **DASH-013** Xray/sing-box cards with status, version, instance count
- [ ] **DASH-014** "Open Core Manager" button

### 2.6 System Proxy Toggle
- [ ] **DASH-015** Checkbox: "Route system traffic through focused instance"
- [ ] **DASH-016** Current target address + bypass summary

---

## Phase 3: Instances Page — `Instances` (Week 2-3)

### 3.1 Left Panel: Instance List
- [ ] **INST-001** List rows: status dot, name, core · server, `:port`
- [ ] **INST-002** Selected row highlighted (`accentSoft` + `accent` border)
- [ ] **INST-003** Tip card: browser proxy example `--proxy-server=socks5://127.0.0.1:10808`

### 3.2 Right Panel: Instance Editor
- [ ] **INST-004** Header: name, status pill, "Open JSON", Start/Stop
- [ ] **INST-005** Fields:
  - Instance name input
  - Profile dropdown
  - Core picker: 2 selectable cards (Xray/sing-box) with status badges
  - **INBOUND fieldset:** Listen, Type (SOCKS+HTTP|Mixed), ports, live port clash check, UDP, Sniffing, Route only, Require auth
  - **OUTBOUND CHAIN fieldset:** Route diagram (pills: Browser → :port → [hops] → [server] → Internet), Main server dropdown, Dialer proxy dropdown
  - Metrics port, log level, "Start with CoreDeck" checkbox
- [ ] **INST-006** Footer: Delete (danger), Save, Save & restart (primary)
- [ ] **INST-007** New instance: pre-fills free ports, core Xray, first profile

---

## Phase 4: Profiles & Servers Page — `Profiles` / `Profiles-Subscription` / `Profiles-Light` (Week 3-4)

### 4.1 Profile Cards Row
- [ ] **PROF-001** Name, running state of using instance, "{n} manual · {m} sub · {strategy}"
- [ ] **PROF-002** Click to select, "+ New profile" button

### 4.2 Profile Panel
- [ ] **PROF-003** Header: name, "Used by instance…", Selection dropdown, "Routing & DNS" button, ⋯ menu
- [ ] **PROF-004** Tabs: `Manual servers (n)` | `Subscription (m)` (42px, accent underline when active)

### 4.3 Manual Servers Tab
- [ ] **PROF-005** Toolbar: search, Paste link(s), Test all, + Add server (primary)
- [ ] **PROF-006** Table columns: radio, SERVER (name+addr mono), TYPE badge, TRANSPORT·SECURITY, CHAIN, PING, actions
- [ ] **PROF-007** Row interactions: click→active (Manual mode), double-click→edit, drag→reorder
- [ ] **PROF-008** Chain hop indicator in CHAIN column, delete confirmation for depended-on servers

### 4.4 Subscription Tab
- [ ] **PROF-009** One card per subscription: status, name, count/updated/interval, Update/Edit/Remove, masked URL, tags
- [ ] **PROF-010** Empty state + "+ Add subscription" expander (all fields per spec)
- [ ] **PROF-011** Read-only server table: radio, server, type, transport·security, ping (select/test only)

### 4.5 Routing & DNS (side sheet/dialog)
- [ ] **PROF-012** Domain strategy, ordered rule table (drag reorder), presets (Bypass Iran, Block ads, Global proxy)
- [ ] **PROF-013** DNS: Remote DoH, fallback, query strategy, static hosts
- [ ] **PROF-014** Selection strategy extras: probe URL, interval

---

## Phase 5: Server Dialog — `ServerDialog` + variants (Week 4-5)

### 5.1 Modal Frame & Stepper
- [ ] **SRV-001** Modal: backdrop, max-width 920, radius 16, `shadowModal`
- [ ] **SRV-002** Header: title, subtitle "to profile {name} · Manual servers", close (Esc, dirty confirmation)
- [ ] **SRV-003** Stepper: numbered dots + 28px lines, ✓ for completed, clickable back

| Type | Steps |
|---|---|
| Normal protocols | 1 Type → 2 Parameters → 3 Chain & review |
| Import | 1 Type → 2 Links → 3 Chain & review |
| Chain | 1 Type → 2 Hops & review |

- [ ] **SRV-004** Footer: ← Back, Test connection + result, Cancel, primary (Next/Save/Import)

### 5.2 Step 1: Type Picker
- [ ] **SRV-005** Grid of selectable cards (min 196px), 32px abbr tile, name, core tag, description
- [ ] **SRV-006** 13 types in 3 groups (Standard, QUIC&Tunnels, Special) — exact data from §4.4 table
- [ ] **SRV-007** Warn note if Xray instance + sing-box-only type picked

### 5.3 Step 2: Parameters
- [ ] **SRV-008** Type banner (`accentSoft`) with "Change type"
- [ ] **SRV-009** CONNECTION & AUTH: responsive 2-3 column grid, inline validation (danger under field)
- [ ] **SRV-010** Per-protocol fields exactly per §4.4 table (VLESS UUID+Flow+Encryption, VMess UUID+alterId+Security, etc.)
- [ ] **SRV-011** TRANSPORT chips (VLESS/VMess/Trojan): raw/ws/grpc/xhttp/httpupgrade with fields
- [ ] **SRV-012** SECURITY segmented: per-type options, TLS/REALITY fields per spec
- [ ] **SRV-013** Advanced (collapsed): Domain strategy, Mux, TCP Fast Open
- [ ] **SRV-014** Import mode: textarea + Paste/QR/Image, live parse list with ✓/✕

### 5.4 Step 3: Chain & Review
- [ ] **SRV-015** "HOW SHOULD THIS SERVER BE REACHED?" — 3 mode cards (Direct, One server, Multi-hop)
- [ ] **SRV-016** ROUTE PREVIEW: pills joined by → (instance/hops surface2, this server accent, Internet dashed muted)
- [ ] **SRV-017** Hop list: number badge, name, protocol·host:port, move up/remove, drag reorder
- [ ] **SRV-018** Hop dropdown: other servers in profile (no cycles), + Local SOCKS/HTTP hop
- [ ] **SRV-019** GENERATED OUTBOUND: syntax-coloured JSON well + Copy button, live update
- [ ] **SRV-020** Test connection → Save to profile / Import N servers

### 5.5 Chain Semantics (Backend Validation)
- [ ] **SRV-021** Xray: `dialerProxy` chain, sing-box: `detour` chain — validate config matches §4.4 examples
- [ ] **SRV-022** Reject cycles/self-references with specific hop identification
- [ ] **SRV-023** Local hop dependency: wait for port, retry 3×1s, "chain hop down" error

---

## Phase 6: Config Editor — `ConfigEditor` (Week 5)

### 6.1 Editor
- [ ] **CFG-001** Mode switch: Generated (read-only) | Raw override (editable)
- [ ] **CFG-002** Left list: Instance configs + Templates (xray-base, singbox-base, chain-socks-hop)
- [ ] **CFG-003** Centre: Code editor (line numbers, JSON highlighting, folding, Format/Diff/Copy, status bar)
- [ ] **CFG-004** Right panel: Validation (JSON, core binary check, ports, chain hops), Outline (clickable), Export/Save&restart
- [ ] **CFG-005** Mask secrets in generated view, reveal in raw mode after confirmation
- [ ] **CFG-006** Discard override banner

---

## Phase 7: Core Manager — `CoreManager` (Week 5-6)

### 7.1 Core Cards
- [ ] **CORE-001** Xray/sing-box/v2fly cards: 40px icon, name, capabilities, status pill
- [ ] **CORE-002** Rows: Installed version, Channel, Binary path (mono), Used by
- [ ] **CORE-003** Actions: Check update/Update (installed), Install+progress (not installed), Custom binary

### 7.2 Geo Assets
- [ ] **CORE-004** Table: FILE, SOURCE, SIZE, UPDATED (age-coloured), Update all
- [ ] **CORE-005** Files: geoip.dat, geosite.dat, iran.dat, sing-box .srs rule-sets

### 7.3 Update Policy
- [ ] **CORE-006** Check on launch, pre-releases, download through instance, geo interval, cores folder
- [ ] **CORE-007** SHA-256 verification, no replace running binary, schedule swap on restart

---

## Phase 8: Traffic Monitor — `Traffic` (Week 6)

### 8.1 UI
- [ ] **TRAF-001** Instance chips: All / each instance
- [ ] **TRAF-002** Range segmented: 1m/15m/1h/24h
- [ ] **TRAF-003** Tiles: Download now (accentText), Upload now (amber), Session total, Open connections
- [ ] **TRAF-004** Throughput chart: y-axis, gridlines, legend, 1s polling
- [ ] **TRAF-005** By outbound tag: proxy/direct/block bars
- [ ] **TRAF-006** Live connections table: HOST, INSTANCE, ROUTE (coloured), RULE, ↓, ↑ (2s refresh, horizontal scroll)

---

## Phase 9: Logs — `Logs` (Week 6)

### 9.1 UI
- [ ] **LOG-001** Tabs: Core output / Access log / CoreDeck events
- [ ] **LOG-002** Toolbar: filter (text/regex), instance dropdown, level toggles (Debug/Info/Warning/Error, aria-pressed), Pause/Resume, Clear, Export
- [ ] **LOG-003** Log line: time (mono muted), level (coloured), instance, message
- [ ] **LOG-004** Footer: "n lines shown · buffer 5,000 · ● following / paused"
- [ ] **LOG-005** Virtualized list, 5,000-line ring buffer per instance

---

## Phase 10: Settings — `Settings` (Week 6-7)

### 10.1 Sections (Left nav)
- [ ] **SET-001** General: Language (EN/FA RTL), Close behaviour, Start at login, restore instances, crash notifications
- [ ] **SET-002** System proxy & TUN: Mode, TUN stack, Bypass list, Enable TUN
- [ ] **SET-003** Ports & instances: Auto-assign 10800-10899 step 10, max 8, clash check, auto-restart, start hops first
- [ ] **SET-004** Updates: App version + Check now, auto-update subscriptions, Core Manager link
- [ ] **SET-005** Backup & data: Data folder, Export/Import zip, Import from v2rayN/Nekoray, OS keychain encryption
- [ ] **SET-006** Advanced (danger border): Allow LAN (confirm), enable metrics, Reset all (confirm)

---

## Phase 11: Appearance — `Themes` (Week 7)

### 11.1 UI
- [ ] **APP-001** Theme preset cards with mini previews
- [ ] **APP-002** Follow system, Accent swatches (44px circles, 3px ring when selected)
- [ ] **APP-003** Density (Compact/Comfortable/Spacious), UI font, Code font, Corner radius (0-20), UI scale (80-140%)
- [ ] **APP-004** Live preview: mini app (top bar, nav, instance card, sparkline, buttons, JSON)
- [ ] **APP-005** Theme tokens JSON panel: Export/Import .json
- [ ] **APP-006** Apply → instant re-theme, no restart

---

## Phase 12: Cross-Cutting Concerns (Week 7-8)

### 12.1 RTL Persian Support
- [ ] **RTL-001** Mirror layout: sidebar right, arrows flip, progress fills right
- [ ] **RTL-002** Code/addresses/JSON stay LTR
- [ ] **RTL-003** Vazirmatn font for Persian

### 12.2 Accessibility
- [ ] **A11Y-001** Keyboard reachable everywhere, dialog focus trap + restore
- [ ] **A11Y-002** ARIA roles: tablist/tab, aria-selected, aria-pressed, aria-label on icon buttons
- [ ] **A11Y-003** Colour never sole signal (add ✓/✕/● icons)

### 12.3 Responsive Layout
- [ ] **RESP-001** <1100px: sidebar collapses to icons
- [ ] **RESP-002** <760px: two-column layouts stack, tables horizontal scroll
- [ ] **RESP-003** High-DPI, UI scale 80-140%

### 12.4 Integration & Tests
- [ ] **INT-001** Connect every QML control to C++ backend (no placeholders)
- [ ] **INT-002** Automated QML component tests (loading, navigation, dialogs, theme switch)
- [ ] **INT-003** Interaction tests: profile/server ops, chain create/import/export, instance actions
- [ ] **INT-004** Portable launcher smoke tests (Linux/Windows), dark/light, multiple sizes

---

## Acceptance Gates (from UI_IMPLEMENTATION_SPEC.md §7)

- [ ] **GATE-001** No global Servers page — servers only inside Profile Manual/Subscription tabs
- [ ] **GATE-002** Server dialog follows Type→Parameters→Chain&review, all 13 types with exact fields
- [ ] **GATE-003** Transport/Security conditional fields, live JSON update
- [ ] **GATE-004** Chain 1-n hops → correct dialerProxy (Xray) / detour (sing-box), cycles rejected
- [ ] **GATE-005** Mozilla example config reproduced byte-for-byte (except secret)
- [ ] **GATE-006** All screens work dark/light, 4.5:1 contrast minimum
- [ ] **GATE-007** All colours from tokens, runtime theme switch no restart
- [ ] **GATE-008** Share links round-trip for every scheme
- [ ] **GATE-009** Multiple instances run simultaneously, independent logs/stats
- [ ] **GATE-010** RTL (فارسی) layout mirrors correctly

---

## Implementation Order

1. **ARCH-001..003, TOKEN-001..005** — Foundation (no visual regression possible)
2. **SHELL-001..013** — App shell (sidebar, top bar, routing)
3. **DASH-001..016** — Dashboard (validates shell + instance cards)
4. **INST-001..007** — Instances page (list + editor)
5. **PROF-001..014** — Profiles & Servers (most complex page)
6. **SRV-001..023** — Server dialog (most complex dialog)
7. **CFG-001..006** — Config Editor
8. **CORE-001..007** — Core Manager
9. **TRAF-001..006** — Traffic Monitor
10. **LOG-001..005** — Logs
11. **SET-001..006** — Settings
12. **APP-001..006** — Appearance
13. **RTL/A11Y/RESP/INT** — Cross-cutting

---

## Notes

- **Do not mark complete** until: visual QA vs HTML/PNG in both themes, automated tests pass, portable runs
- **Work on `master` only** — focused commits, each with passing tests
- **Preserve design references** — never modify `docs/design-reference/`
- **Backend is ready** — every UI action must call existing C++ invokables
- **18 PNG artboards still pending import** — REDESIGN-001 remains open until committed