# CoreDeck original UI reference set

This folder is the canonical home for the user-supplied design export from 2026-12-04.

- `canvas.json` preserves the artboard positions, dimensions, titles, and interactive flags.
- The binding contract is `docs/design-reference/DESIGN_SOURCE_OF_TRUTH.md`; the original full prompt is `docs/design-reference/CoreDeck-Implementation-Spec.md`.
- The original HTML export contains 18 pages plus `_runtime/`, `canvas.json`, and its README. The extracted files are committed unchanged under `docs/design-reference/html/`.
- The matching PNG export contains 18 artboards. The screenshot payload is not yet committed; see `docs/design-reference/artboards/README.md` and keep REDESIGN-001 open until all 18 PNGs are checked in.

## Original artboards

| Screen | HTML page | PNG screenshot |
|---|---|---|
| Dashboard | `Main.dc.html` | `Dashboard.png` |
| Instances | `Instances.dc.html` | `Instances.png` |
| Profiles & Servers · Manual · dark | `Profiles.dc.html` | `Profiles & Servers - Manual tab (dark).png` |
| Profiles & Servers · Subscription · dark | `Profiles-Subscription.dc.html` | `Profiles - Subscription tab (dark).png` |
| Profiles & Servers · Manual · light | `Profiles-Light.dc.html` | `Profiles - Manual tab (light).png` |
| Add server wizard · dark | `ServerDialog.dc.html` | `Add server dialog (interactive - dark).png` |
| Server parameters · dark | `ServerDialog-Params.dc.html` | `Server dialog - step 2 parameters (dark).png` |
| Chain & review · dark | `ServerDialog-Chain.dc.html` | `Server dialog - step 3 chain & review (dark).png` |
| Chain builder · light | `ServerDialog-Light-Chain.dc.html` | `Server dialog - chain builder (light).png` |
| Type picker · light | `ServerDialog-Light-Type.dc.html` | `Server dialog - step 1 type (light).png` |
| Parameters · light | `ServerDialog-Light-Params.dc.html` | `Server dialog - step 2 Hysteria2 (light).png` |
| Config Editor | `ConfigEditor.dc.html` | `Config Editor (JSON).png` |
| Core Manager | `CoreManager.dc.html` | `Core Manager.png` |
| Traffic Monitor | `Traffic.dc.html` | `Traffic Monitor.png` |
| Logs | `Logs.dc.html` | `Logs.png` |
| Settings | `Settings.dc.html` | `Settings.png` |
| Appearance | `Themes.dc.html` | `Appearance - Themes.png` |
| Shared sidebar | `Sidebar.dc.html` | `Sidebar (shared component).png` |

**Import status:** All 18 HTML pages, their local runtime, the package README and `canvas.json` are committed under `docs/design-reference/html/`. The 18 PNG artboards remain pending binary import under `docs/design-reference/artboards/`. Preserve the source screenshots and do not close REDESIGN-001 until the full PNG set is committed and visually checked.
