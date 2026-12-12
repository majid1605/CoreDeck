# CoreDeck UI redesign — authoritative design specification

> This document is the binding implementation contract for the complete UI rewrite. The source HTML pages and artboard screenshots under `docs/design-reference/` are the visual source of truth. Do not substitute an independently invented design.

## Technology and implementation boundary

- **UI:** Qt 6 Quick / QML only. All windows, pages, menus, dialogs, popovers, tables, forms, and interactive visual components must be QML.
- **Backend:** C++20 and Qt services exposed to QML. Keep domain, persistence, runtime and process logic in C++; do not build a parallel QWidget UI.
- **Branch:** commit directly to `master`. Do not create feature branches.
- **Completion rule:** no visual-only controls. Every visible action must invoke real backend behavior, have failure/success feedback, and have relevant automated tests.

## Binding source hierarchy

1. **Artboard screenshots** in `docs/design-reference/artboards/` define exact visual appearance: geometry, alignment, spacing, dimensions, typography, colors, component hierarchy, states and visual details.
2. **Exported HTML pages** in `docs/design-reference/html/` define exact page structure and component details; use them to inspect behavior and layout, not as permission to approximate.
3. **This specification** defines product model, behavior, tokens, responsive/RTL/accessibility requirements and acceptance criteria.
4. Existing application UI is not a design reference. If it conflicts with the sources above, replace it.

Where screenshot and text disagree on appearance, follow the screenshot. Where they disagree on behavior, follow this specification. Reproduce all supplied screens and states; do not omit screens or invent new navigation/pages/components.

## Product model — non-negotiable

- There is **no global Servers page**. Every server belongs to one Profile and is accessed only through **Profiles & Servers**.
- Profiles expose two tabs: **Manual servers** and **Subscription**. Subscription servers are read-only; users may select, test and copy them, but not edit them.
- Chain is a server type created in the Add Server flow. A chain is an ordered list of hops and appears as a server in the profile's server list. Do not create a standalone Chain Builder page or sidebar item.
- One Instance uses one Profile; multiple Instances may share a Profile.
- Each Instance runs its own core process and has independent ports, config, logs and metrics.
- Saving changes to a running Instance's profile/config must offer **Save** and **Save & restart instance**.

## App shell and exact dimensions

- Window minimum: 1100×700; default: 1440×900.
- Top bar: 56 px.
- Sidebar: 240 px, background token `side`, border token `border`.
- Content padding: 28/32 px.
- Sidebar order:
  1. Focused instance card: FOCUSED INSTANCE label, RUNNING/STOPPED status, instance selector, mono ports, Start / Stop / icon-only Restart.
  2. RUNTIME: Dashboard, Instances (count), Traffic Monitor, Logs.
  3. CONFIGURE: Profiles & Servers (count), Config Editor, Core Manager.
  4. APP: Settings, Appearance.
  5. Flexible spacer, Start all, Stop all, running count.
- Nav item: 38 px high; 16 px stroke icon; 13.5 px label. Active item uses `accentSoft`, 1 px `accentRing`, `text`, `accentText`; inactive uses `text2` and `muted`.
- Top bar contains 28 px accent logo tile with diamond, CoreDeck wordmark, version pill, flexible spacer, and focused-instance status pill.
- Top-level menus/dropdowns must anchor to their trigger; never appear detached in the middle of the window.

## Design tokens

All component colors must come from theme tokens; no hard-coded component colors.

| Token | Dark | Light |
|---|---|---|
| bg | #0B0E13 | #F4F6F9 |
| side | #0E1218 | #FFFFFF |
| surface | #12161D | #FFFFFF |
| surface2 | #171C24 | #F0F2F5 |
| sunken | #0B0E13 | #F7F8FA |
| code | #0A0D12 | #F7F8FA |
| border | #222934 | #E1E5EB |
| borderStrong | #2A313C | #CDD3DB |
| rowDivider | #1A1F27 | #EEF1F4 |
| text | #E6EAF0 | #12161D |
| text2 | #B4BCC8 | #3B4350 |
| muted | #8B95A3 | #5E6875 |
| accent | #5B8CFF | #2F6BEF |
| accentText | #8FB0FF | #2556CC |
| onAccent | #0B0E13 | #FFFFFF |
| success | #3FCF8E | #0F7F50 |
| warn | #F5A524 | #A15C00 |
| danger | #F26D6D | #C9302C |

Additional tokens: accentSoft dark rgba(91,140,255,.14), light rgba(47,107,239,.10); accentRing dark rgba(91,140,255,.35), light rgba(47,107,239,.35); successSoft dark rgba(63,207,142,.12), light #E6F6EE; warnSoft dark rgba(245,165,36,.12), light #FFF3DF; dangerSoft dark rgba(242,109,109,.14), light #FDECEC; backdrop dark #06080B / rgba(4,6,9,.72), light rgba(18,22,29,.45).

Theme presets: Graphite, Midnight Navy, OLED Black, Paper Light, Sand Light. Accents: Blue, Teal, Violet, Amber, Rose. Follow-system must select the configured dark/light preset. Chart download=accent, upload=#F5A524, proxy=accent, direct=success, block=danger. JSON syntax and log-level colors are specified in the full implementation prompt retained in the source materials.

## Typography, controls and motion

- UI font Inter (400/500/600/700), system fallback; Persian uses Vazirmatn.
- Code font JetBrains Mono for ports, addresses, UUIDs, keys, URLs, JSON and logs.
- H1 26/700; dialog title 20/700; section caps 12–13/600–700; body 14; caption 11–12; stat value 30/700; code 12–12.5 with 19–22 line-height.
- 4 px spacing grid; typical gaps 6–24 px. Small control radius 6–8; cards/panels 12; dialogs 16; pills 999.
- Input/select/standard button 40 px; compact button 32–36; table row 52–54; hop row 54; nav item 38.
- Every interactive element has visible 2 px accent focus outline with 2 px offset.
- Hover/selection 120–160 ms ease-out; dialog 200 ms fade + 8 px rise; respect reduced motion.
- Primary buttons accent fill; secondary surface2 + borderStrong; danger and success styles use corresponding soft tokens.
- Selectable cards use surface2/border; selected accentSoft/accent border. Segmented controls have borderStrong outer border and accent selected segment. Status pills, protocol badges, table headers, tabs and icon rules follow the source HTML and full prompt.
- Text/background contrast >=4.5:1 (>=3:1 for text >=24 px). Color is never the only status signal.

## Required screens

Implement every source screen and corresponding states, including both themes:
1. Dashboard — stat tiles, responsive Instance cards with core/status/profile/outbound/chain/ports/sparklines/live throughput/uptime/actions, bandwidth chart, recent events, core status and system proxy.
2. Instances — left selectable Instance list and browser-port tip; right editor with name/profile/core/inbound/port clash/UDP/sniffing/auth/outbound chain/metrics/log level/autostart; Delete, Save, Save & restart.
3. Profiles & Servers — profile cards; selected profile header, selection strategy, Routing & DNS, overflow actions; Manual servers and Subscription tabs; search, paste, test all, add server; correct server table columns and context actions; subscription cards and read-only subscription servers.
4. Routing & DNS — domain strategy, ordered editable/reorderable rules, presets, remote/fallback DNS, query strategy and static hosts.
5. Add/Edit Server modal — max width 920, radius 16, exact stepper and footer. Normal protocols: Type → Parameters → Chain & review. Import: Type → Links → Chain & review. Chain: Type → Hops & review. Support all 13 server types and exact conditional fields from source specification. Editing starts at Parameters. Validate inline. Chain creation remains inside Add Server.
6. Config Editor — generated/read-only vs raw override, instance/template list, JSON editor, format/diff/copy, validation, outline navigation, export, save & restart.
7. Core Manager — Xray, sing-box, v2fly cards, checksum-verified install/update/custom binary, geo assets and update policy.
8. Traffic Monitor — instance chips, time range, stats tiles, throughput chart, outbound breakdown, live connections.
9. Logs — Core output/Access/CoreDeck tabs, filters, instance and level toggles, pause/follow, clear/export, virtualized 5,000-line ring buffer.
10. Settings — General, System proxy & TUN, Ports & instances, Updates, Backup & data, Advanced.
11. Appearance — theme presets, follow system, accent, density, UI/code fonts, radius/scale, live preview, import/export theme tokens.
12. Shared sidebar component.

## Responsive, RTL and accessibility

- Below 1100 px sidebar collapses to icons.
- Below 760 px two-column layouts stack.
- Wide tables scroll horizontally inside their own card.
- Persian RTL mirrors the entire shell (sidebar moves right, arrows flip, progress direction mirrors); code, addresses and JSON remain LTR.
- All strings use translation layer.
- Keyboard navigation everywhere; dialogs trap/restore focus; tabs and toggles expose correct accessible state; icon-only buttons have aria-label equivalents.

## Backend and acceptance rules

- Every action is wired to real C++ backend behavior; no placeholder or inert button/menu.
- One process per Instance; stdout/stderr to Logs; graceful SIGTERM then SIGKILL after 3 seconds; bounded restart policy.
- Check TCP and UDP port bindability and detect both app and foreign-process conflicts.
- Pure config generation for Xray and sing-box with protocol/transport/security/chain snapshot tests.
- Share-link parsers/serializers round-trip for every supported scheme.
- Latency test: TCP connect + real HTTP GET through temporary core; max 8 parallel; 5 s timeout.
- Subscription fetch supports configured User-Agent, optional proxy, base64/plain link list/sing-box JSON/Clash YAML, include/exclude regex and schedule.
- Secrets encrypted/keychain-backed, redacted in logs/exports unless explicitly included.
- Single state store; atomic writes with previous-file backup.
- No global Servers page; chain appears as a server in profile; no separate chain navigation.
- All screens dark/light; tokens only; contrast; runtime theme switching; RTL.
- Build, automated tests, QML load/runtime smoke test and screenshot comparison are required before calling the redesign complete.

## Asset import status

The 18 HTML pages, local runtime, package README and original `canvas.json` are checked in under `html/`. The 18 matching PNG screenshots are still pending import under `artboards/`; REDESIGN-001 remains open until those exact artboards are checked in and compared against the running QML application.

## Source assets

- `html/` contains the exact exported page source and canvas metadata.
- `artboards/` contains the supplied PNG artboards. These screenshots are authoritative and must be opened at full size during implementation.
- `CoreDeck-Implementation-Spec.md` is the full original implementation prompt with the stack line resolved to Qt 6 + QML (C++ backend).
