# CoreDeck — Implementation Prompt

> Hand this whole file to the implementing AI together with the screenshots of every artboard.
> Fill in the one line marked **[STACK]** before sending.

---

## 0. Your role and inputs

You are a senior desktop-app engineer. Build the UI and app logic for **CoreDeck**, a desktop client for V2Ray-family proxy cores. It is **multi-core** (Xray-core and sing-box side by side) and **multi-instance**: each instance is its own core process with its own ports, outbound chain and routing profile.

- **Tech stack:** Qt 6 Quick / QML (C++ backend)
- **Screenshots attached:** each one is named after its screen (see §6). Treat them as the visual source of truth. Where a screenshot and this text disagree on looks, follow the screenshot. Where they disagree on behaviour, follow this text.
- Build **both a dark and a light theme** from the tokens in §3. Never hard-code a colour in a component. Every colour comes from a token.
- UI copy is English. The layout must also work right-to-left (Persian) when the language setting is فارسی (see §5.9).

Deliver working code, not a mock. Mock only the network/core parts you cannot run (they must sit behind interfaces so a real implementation can replace them).

### 0.1 Authoritative source package and precedence

The user-supplied design package is the visual source of truth:

- `CoreDeck Redesign-project14050912.zip`: the `.dc.html` artboards, `canvas.json`, and their local runtime.
- `CoreDeck Redesign-png.zip`: the matching artboard screenshots.
- Repository copy of the HTML export: `docs/design-reference/html/` (18 pages, `_runtime/`, `canvas.json`, and README).
- Repository destination for screenshots: `docs/design-reference/artboards/` (all 18 original PNGs; import still pending).
- The package README and `canvas.json` define the artboard names, dimensions, and layout. The pages include Dashboard, Instances, Profiles & Servers (manual and subscription variants), Add Server / Chain Builder, Config Editor, Core Manager, Traffic Monitor, Logs, Settings, Appearance, and the shared Sidebar.

Use the screenshots for exact layout, spacing, typography, colour, density, and component appearance. Use the HTML prototypes to understand states and interactions. Prototype sample rows and sample metrics are **not production data**: never copy them into the running application as fake values. Every displayed live value must come from the backend. If the backend does not expose a value, show a truthful unavailable/empty state rather than invented rows or counters.

The following later user clarifications override any conflicting prototype detail:

1. Xray is the first-priority core; sing-box is secondary. Core binaries are external, manually supplied, and must not be bundled. Do not add v2fly unless the user explicitly requests it.
2. There is no global Servers page. Every server belongs to a Profile. The Profiles page shows one card per Profile; selecting a Profile opens its Manual servers and Subscription tabs.
3. The Dashboard shows one card per Instance. The Instances page is for Instance configuration and lifecycle.
4. Chain is a server type created inside the Add Server flow (the Chain & review step). Do not add a standalone Chain item to the sidebar.
5. Subscription servers remain read-only. Subscription import is not part of the current UI scope.
6. Profile and Instance sidebar submenus must expose their respective lists. Keep shared context-menu actions consistent between sidebar items and cards.
7. Every visible control must execute its real backend action and have a relevant test. A visual-only button, mock menu, fake progress indicator, or fabricated table row is not a completed feature.
8. Commit directly to `master`; do not create extra branches.

### 0.2 QML page-shell invariant

All top-level pages (Dashboard, Profile, Instances, Core Manager, Traffic Monitor, Logs, Config Editor, Appearance, Settings) must be sibling page roots inside the same main content container. The Dashboard ScrollView must close before the next page root. A page must never be nested under the Dashboard ScrollView, and the main content container and shell layouts must close only after the final page. Keep a QML load/navigation test so a future page edit cannot silently break the shell hierarchy.


---

## 1. Product model (read this first)

```
App
 ├─ Instances (N)          one running core process each
 │    ├─ core: xray | sing-box
 │    ├─ profileId  ──────────────┐
 │    ├─ inbound: listen, SOCKS port, HTTP port | mixed port, UDP, sniffing, auth
 │    ├─ metrics/stats port
 │    └─ autostart, logLevel
 ├─ Profiles (N)  ◄───────────────┘
 │    ├─ manualServers[]      user-defined servers (editable)
 │    ├─ subscriptions[]      each: url, interval, include/exclude regex, UA, fetchVia
 │    │     └─ servers[]      read-only, replaced on every refresh
 │    ├─ activeServerId       the server in use (manual OR subscription)
 │    ├─ selection: manual | lowest-latency | round-robin | fallback
 │    ├─ routing: domainStrategy + ordered rules[]
 │    └─ dns: remote, direct/fallback, queryStrategy, static hosts
 └─ Cores: xray, sing-box, v2fly (install / update / custom binary) + geo assets
```

Hard rules:

1. **There is no global Servers page.** Every server belongs to exactly one profile. Users reach servers only through *Profiles & Servers*.
2. Each profile shows servers in **two tabs**: **Manual servers** and **Subscription**. Subscription servers are read-only: they can be selected, tested and copied, never edited.
3. A server can be dialled **through other servers** (chaining). A **Chain** is also a server type of its own: an ordered list of hops that together act as one server.
4. One instance uses one profile. Two instances may share a profile.
5. Saving a running instance's profile or config asks: **Save** or **Save & restart instance**.

---

## 2. App shell

- **Window:** min 1100×700. Default 1440×900.
- **Top bar** (56 px): logo mark (28 px rounded square in `accent` with a diamond glyph in `onAccent`), the "CoreDeck" wordmark, a version pill, a flexible spacer, then a status pill: green dot + "Focused: {instance} · {core} · SOCKS {port}".
- **Sidebar** (240 px, background `side`, right border `border`), from top to bottom:
  1. **Focused instance card:** label "FOCUSED INSTANCE" plus a status ("● RUNNING" in `success` or "○ STOPPED" in `muted`). Below it, an instance dropdown, the ports in mono, and Start / Stop / Restart buttons (Restart is icon-only and needs an aria-label).
  2. **Nav groups** with 11 px uppercase headings:
     - **RUNTIME:** Dashboard · Instances (count badge) · Traffic Monitor · Logs
     - **CONFIGURE:** Profiles & Servers (count badge) · Config Editor · Core Manager
     - **APP:** Settings · Appearance
  3. **Spacer**, then the **Start all** (success style) and **Stop all** (danger style) buttons, and an "N / M instances running" caption.
- **Nav item:** 38 px high, 16 px stroke icon, 13.5 px label.
  - **Active:** `accentSoft` background, 1 px inner ring `accentRing`, text `text`, icon `accentText`.
  - **Inactive:** text `text2`, icon `muted`.
- **Content area:** padding 28/32 px. Every page starts with an H1 (26 px/700), a one-line description in `muted`, and primary actions aligned right.

---

## 3. Design tokens

### 3.1 Colour — both themes

| Token | Dark | Light | Use |
|---|---|---|---|
| `bg` | `#0B0E13` | `#F4F6F9` | window background |
| `side` | `#0E1218` | `#FFFFFF` | sidebar, top bar |
| `surface` | `#12161D` | `#FFFFFF` | cards, panels, dialog |
| `surface2` | `#171C24` | `#F0F2F5` | secondary buttons, nested cards |
| `sunken` | `#0B0E13` | `#F7F8FA` | inputs, code wells |
| `code` | `#0A0D12` | `#F7F8FA` | JSON/log viewers |
| `border` | `#222934` | `#E1E5EB` | panel borders, dividers |
| `borderStrong` | `#2A313C` | `#CDD3DB` | input & button borders |
| `rowDivider` | `#1A1F27` | `#EEF1F4` | table row lines |
| `text` | `#E6EAF0` | `#12161D` | primary text |
| `text2` | `#B4BCC8` | `#3B4350` | secondary text, field labels |
| `muted` | `#8B95A3` | `#5E6875` | captions, headings in caps |
| `accent` | `#5B8CFF` | `#2F6BEF` | primary buttons, focus, selection |
| `accentText` | `#8FB0FF` | `#2556CC` | links, accent-coloured text |
| `onAccent` | `#0B0E13` | `#FFFFFF` | text on `accent` |
| `accentSoft` | `rgba(91,140,255,.14)` | `rgba(47,107,239,.10)` | selected rows/cards, active nav |
| `accentRing` | `rgba(91,140,255,.35)` | `rgba(47,107,239,.35)` | active nav inner ring |
| `success` | `#3FCF8E` | `#0F7F50` | running, good ping, ✓ |
| `successSoft` | `rgba(63,207,142,.12)` | `#E6F6EE` | running pill bg |
| `warn` | `#F5A524` | `#A15C00` | 100–199 ms ping, "needs sing-box", warnings |
| `warnSoft` | `rgba(245,165,36,.12)` | `#FFF3DF` | |
| `danger` | `#F26D6D` | `#C9302C` | errors, timeouts, destructive |
| `dangerSoft` | `rgba(242,109,109,.14)` | `#FDECEC` | |
| `backdrop` | `#06080B` (or `rgba(4,6,9,.72)` over the app) | `rgba(18,22,29,.45)` | modal backdrop |
| `shadowModal` | `0 24px 64px rgba(0,0,0,.6)` | `0 24px 64px rgba(18,22,29,.25)` | dialogs |

**Chart series** (both themes): Download = `accent`, Upload = **amber** `#F5A524`. Proxy = `accent`, Direct = `success`, Block = `danger`.

**JSON syntax colours:**

| Token | Dark | Light |
|---|---|---|
| key | `#8FB0FF` | `#2556CC` |
| string | `#9DD49A` | `#1F7A3A` |
| number | `#F5B86A` | `#A15C00` |
| literal (true/false/null) | `#D99BF0` | `#8A3FB8` |
| punctuation | `#8B95A3` | `#5E6875` |

**Log levels:**

| Level | Dark | Light |
|---|---|---|
| DEBUG | `#8B95A3` | `#5E6875` |
| INFO | `#8FB0FF` | `#2556CC` |
| WARNING | `#F5B86A` | `#A15C00` |
| ERROR | `#F59A9A` | `#C9302C` |

In both themes, an ERROR row also gets a `dangerSoft` background tint at 8 % opacity.

**Ping colour:** < 100 ms → `success`, 100–999 ms → `warn`, timeout/error → `danger`.

**Contrast requirement:** every text/background pair must reach ≥ 4.5 : 1 (≥ 3 : 1 for text ≥ 24 px). The tokens above already pass. Keep that true if you add any.

### 3.2 Extra theme presets (Appearance page)

These only replace the neutral tokens. The accent is chosen separately.

- **Graphite:** the dark values above (default dark).
- **Midnight Navy:** bg `#0F1A2B`, side `#13203A`, surface `#18263F`, border `#2A3A57`, text `#E8EEF8`, muted `#94A3BB`.
- **OLED Black:** bg `#000000`, side `#050505`, surface `#0D0D0F`, border `#1F1F24`, text `#F2F2F2`, muted `#8E8E96`.
- **Paper Light:** the light values above (default light).
- **Sand Light:** bg `#F5F1EA`, side `#FBF8F3`, surface `#FFFDF9`, border `#E2DACB`, text `#2A2520`, muted `#6B6257`.

**Accent choices:**

| Accent | Dark | Light |
|---|---|---|
| Blue | `#5B8CFF` | `#2F6BEF` |
| Teal | `#22B8A6` | `#0E8577` |
| Violet | `#9B7BFF` | `#6A4BD8` |
| Amber | `#F5A524` | `#A15C00` |
| Rose | `#F06A8D` | `#C23A61` |

Derive `accentText`, `accentSoft` and `accentRing` from the chosen accent the same way as for Blue.

"Follow system" switches between the chosen dark preset and the chosen light preset automatically.

### 3.3 Typography

- **UI font:** Inter (400/500/600/700). Fallback: system-ui. For Persian, use Vazirmatn.
- **Code font:** JetBrains Mono (400/500). Use it for ports, addresses, UUIDs, keys, URLs, JSON and logs.

| Role | Size / weight | Notes |
|---|---|---|
| H1 | 26 / 700 | letter-spacing −0.02em |
| Dialog title | 20 / 700 | |
| Section heading in caps | 12–13 / 600–700 | uppercase, letter-spacing 0.06em, colour `muted` |
| Body | 14 | |
| Table secondary text | 12–13 | |
| Caption | 11–12 | |
| Stat value | 30 / 700 | |
| Code | 12–12.5 | line-height 19–22 px |

### 3.4 Spacing, radius, size

- **Spacing:** 4-px grid. Typical gaps are 6, 8, 10, 12, 14, 16, 18, 20, 24.
- **Radius:** small controls 6–8, cards and panels 12, dialog 16, pills 999.
- **Control heights:**

| Control | Height |
|---|---|
| Input / select / standard button | 40 |
| Compact button | 32–36 |
| Table row | 52–54 |
| Hop row | 54 |
| Nav item | 38 |

- **Focus:** a 2 px `accent` outline with 2 px offset on every interactive element. Visible in both themes.
- **Motion:** 120–160 ms ease-out on hover and selection; 200 ms for the dialog open/close (fade plus 8 px rise). Respect reduced-motion.

### 3.5 Component styles

- **Primary button:** `accent` fill, `onAccent` text, weight 700.
- **Secondary button:** `surface2` fill, 1 px `borderStrong` border, `text` colour.
- **Danger button:** transparent or `dangerSoft` fill, `danger` text, danger border.
- **Success button:** "Start all" uses `successSoft` / `success`.
- **Selectable card** (type picker, profile card, mode card):
  - Default: `surface2` with a 1.5 px `border`.
  - Selected: `accentSoft` with a 1.5 px `accent` border.
  - Hover: border `borderStrong`.
- **Segmented control** (TLS/REALITY, ranges, editor mode): 1 px `borderStrong` outer border. Selected segment is `accent` fill with `onAccent` text; others are `sunken` with `text2`.
- **Chip** (transport, filters): 34 px high, radius 8. Selected looks like a selected card.
- **Status pill:** 11 px/700 caps on a soft background of the same hue (`success`/`successSoft`, `muted`/neutral, `warn`/`warnSoft`, `danger`/`dangerSoft`).
- **Protocol badge:** 11 px/700, 1 px `borderStrong` border, radius 6.
  - `accentText`: VLESS, VMess, Trojan, Chain
  - `success`: Shadowsocks, WireGuard
  - `warn`: Hysteria2, TUIC, ShadowTLS, SSH (they need sing-box)
  - `text2`: SOCKS, HTTP
- **Table:** caps header row in `muted` 11 px/700, `rowDivider` lines, selected row gets `accentSoft` plus a radio dot (14 px ring; filled ring 4 px `accent` when active).
- **Tabs:** 42 px high, active = `text` 600 with a 2 px `accent` underline; inactive = `muted`. Each tab can carry a count pill (accent when active, `surface2` otherwise).
- **Icons:** 1.8 px stroke line icons, 16 px in nav and 14–15 px in rows. Icon-only buttons need `aria-label`. No emoji.

---

## 4. Screens

Each heading below names its screenshot.

### 4.1 Dashboard — `Main`
- **Stat tiles:** Instances · Running (`success`) · Saved servers (total across profiles, with "x subscriptions · y manual") · Traffic today.
- **"Your instances":** a responsive grid of cards. Each card shows:
  - name, core badge, status pill;
  - Profile / Outbound / Chain / Ports rows;
  - a two-line sparkline (download `accent`, upload amber);
  - live ↑/↓ and uptime;
  - Start|Stop, Restart and Test buttons.
- **Bandwidth chart:** all instances, 60 s, download area plus line and upload line, with a legend.
- **Recent events:** time (mono), coloured verb (Started/Updated/Warning/Error), text. Plus an "Open logs" link.
- **Proxy cores** status list, plus an "Open Core Manager" button.
- **System proxy** toggle: "Route system traffic through the focused instance", showing the current target address and the bypass summary.

### 4.2 Instances — `Instances`
- **Left:** a list of instance rows (status dot, name, core · server, `:port`). The selected row is highlighted. Below the list, a tip card about pointing a browser at the instance port (for example `--proxy-server=socks5://127.0.0.1:10808`).
- **Right:** the editor panel.
  - **Header:** name, status pill, "Open JSON", Start/Stop.
  - **Fields:**
    - Instance name.
    - Profile dropdown.
    - Core picker: two selectable cards, "Xray · Ready" and "sing-box · Not installed (warn)". Picking an uninstalled core shows an inline "Install in Core Manager" link.
    - **INBOUND fieldset:** Listen address · Type (SOCKS + HTTP | Mixed) · SOCKS/mixed port · HTTP port (hidden or "—" for Mixed). Below it, a live port check: "✓ Ports free · no clash with other instances", or a `danger` message naming the clashing instance or process. Then checkboxes: UDP, Sniffing (http, tls), Route only, Require auth (which reveals user/pass).
    - **OUTBOUND CHAIN fieldset:** a read-only route diagram, `Browser → :port → [hops…] → [server] → Internet`. Under it, the Main server (from the profile, or "Auto · lowest latency in profile") and the dialer proxy.
    - Metrics/stats port, log level, and a "Start with CoreDeck" checkbox.
  - **Footer:** Delete instance (danger) · Save · Save & restart (primary).
- **New instance:** pre-fills free ports from the Settings port range (base + 10 × n), core Xray and the first profile.

### 4.3 Profiles & Servers — `Profiles` (manual, dark), `Profiles-Subscription` (dark), `Profiles-Light` (light)
- **Header:** H1 "Profiles & Servers", the description, and "+ New profile".
- **Profile cards row:** name, running state of the instance that uses it, "{n} manual · {m} from subscription · {strategy}". Click to select.
- **Profile panel:**
  - **Header:** profile name, "Used by instance …", a Selection dropdown (Manual / Lowest latency / Round-robin / Fallback), a **Routing & DNS** button (opens §4.3.3) and a ⋯ menu (Rename, Duplicate, Export, Delete).
  - **Tabs:** `Manual servers (n)` | `Subscription (m)`.

#### 4.3.1 Manual servers tab
- **Toolbar:** search · Paste link(s) (imports from the clipboard straight into this tab) · Test all · **+ Add server** (primary; opens the Server dialog, §4.4).
- **Table columns:**
  - radio (active)
  - SERVER: name, plus address in mono
  - TYPE badge
  - TRANSPORT · SECURITY (e.g. "raw · REALITY")
  - CHAIN: "direct" in `muted`, or "via {hop}" / "TR → DE" in `accentText`
  - PING
  - actions: edit (pencil), ⋯ (Duplicate, Copy share link, Show QR, Test, Move to profile…, Delete)
- **Row interactions:** click a row to make it active (when Selection = Manual). Double-click to edit. Drag rows to reorder (the order matters for Fallback).
- Servers that act as chain hops show "chain hop" in the CHAIN column. Deleting a server that other servers use as a hop asks for confirmation and lists the dependants.

#### 4.3.2 Subscription tab
- **One card per subscription:**
  - status dot, name, "{count} servers · updated {time} · every {interval}";
  - Update now · Edit · Remove (danger);
  - the URL in mono (mask the token part after 12 characters, with a reveal button);
  - tags for include regex, exclude regex and User-Agent.
- **Empty state:** "No subscription in this profile yet. Add one below — its servers appear here and refresh on schedule."
- **"+ Add subscription"** expander, with these fields:
  - Name
  - URL (full width)
  - Auto-update: 6 h / 12 h / daily / manual
  - Fetch through: Direct / This profile's active server
  - Include regex, Exclude regex
  - Buttons: "Fetch & preview" (shows the parsed count and errors before adding) · Add.
- **Read-only server table:** radio, server (name + address), type, transport · security, ping. You can select or test a row, never edit it.
- **On refresh:** keep the active server if its identity (protocol + address + port + credential hash) still exists; otherwise fall back according to the selection strategy and log it.

#### 4.3.3 Routing & DNS (side sheet or dialog from the profile header)
- **Domain strategy:** IPIfNonMatch / AsIs / IPOnDemand.
- **Ordered rule table:** `#`, MATCH (network, inboundTag, domain, ip, port, process, domain + ip, default), VALUE (mono), ACTION pill (PROXY `accent`, DIRECT `success`, BLOCK `danger`). Rows can be reordered by drag; add, edit and delete are supported.
- **Presets:** Bypass Iran (`geosite:ir`, `geoip:ir` → direct) · Block ads (`geosite:category-ads-all` → block) · Global proxy.
- **DNS:** Remote DNS (DoH URL, through proxy) · Fallback/direct DNS · Query strategy (UseIPv4/UseIP/UseIPv6) · Static hosts editor.
- **Selection strategy extras:** probe URL (default `https://www.gstatic.com/generate_204`) and interval (default 60 s). These map to the Xray observatory + balancer, or to sing-box `urltest`.

### 4.4 Server dialog — `ServerDialog` (interactive), `ServerDialog-Params`, `ServerDialog-Chain`, `ServerDialog-Light-Type`, `ServerDialog-Light-Params`, `ServerDialog-Light-Chain`

- **Frame:** a modal over a `backdrop`, max-width 920, radius 16, `shadowModal`.
- **Header:** title ("Add server" → "New {Protocol} server" / "New chain" / "Import servers"), the subtitle "to profile **{name}** · Manual servers", and a close button (Esc closes it; ask for confirmation if fields are dirty).
- **Stepper:** numbered dots joined by 28 px lines. Completed steps show ✓ in `accent`. Users can click back to earlier steps, but not forward past an invalid step.

| Type | Steps |
|---|---|
| Normal protocols | 1 Type → 2 Parameters → 3 Chain & review |
| Import | 1 Type → 2 Links → 3 Chain & review |
| Chain | 1 Type → 2 Hops & review |

- **Footer:** ← Back (from step 2 on) · on the last step "Test connection" plus the result ("✓ 84 ms" in `success` or an error in `danger`) · spacer · Cancel · primary button: Next → / Save to profile / Import N servers.
- **Editing an existing server** opens directly on step 2. Step 1 is then hidden; the type is shown as a banner with "Change type", which keeps the shared fields.

#### Step 1 — choose the type
A grid of selectable cards (min 196 px each). Each card has a 32 px rounded abbreviation tile, the name, a core tag (BOTH in `muted`, SING-BOX in `warn`) and a one-line description. Picking a card moves straight to step 2.

| Group | Type | Abbr | Description | Core |
|---|---|---|---|---|
| STANDARD · Xray & sing-box | VLESS | VL | Lightweight; supports REALITY and XTLS Vision | both |
| | VMess | VM | Classic V2Ray protocol with built-in encryption | both |
| | Trojan | TJ | Password auth that looks like normal HTTPS | both |
| | Shadowsocks | SS | AEAD and 2022 ciphers, simple and fast | both |
| | SOCKS | S5 | Upstream SOCKS5 proxy, often a chain hop | both |
| | HTTP | HT | Upstream HTTP / HTTPS proxy | both |
| | WireGuard | WG | WireGuard tunnel used as an outbound | both |
| QUIC & TUNNELS · needs sing-box | Hysteria2 | H2 | QUIC-based, fast on lossy links, port hopping | sing-box |
| | TUIC | TU | QUIC-based v5 with UUID + password | sing-box |
| | ShadowTLS | ST | Hides Shadowsocks behind a real TLS handshake | sing-box |
| | SSH | SH | Tunnel through an SSH server | sing-box |
| SPECIAL | Chain | ⇢ | Join existing servers into one multi-hop route | both |
| | Import | ⧉ | Paste share links, a subscription body, or scan a QR code | both |

If the profile's instance runs Xray and the user picks a sing-box-only type, show a `warn` note: "{Type} runs on the sing-box core — the instance using this profile must switch to sing-box." Offer "Install sing-box" when it isn't installed.

#### Step 2 — parameters
- **Type banner** (`accentSoft`): tile, name, description, "Change type".
- **CONNECTION & AUTH**, in a 2–3 column responsive grid. Common fields: **Remark** (full width), **Address**, **Port**.
- Validate every field inline, with the message under the field in `danger`.

| Type | Protocol fields (defaults in brackets) |
|---|---|
| VLESS | UUID (full width, "Generate" button), Flow [`xtls-rprx-vision`, none], Encryption [none] |
| VMess | UUID, alterId [0], Security [auto, aes-128-gcm, chacha20-poly1305, none, zero] |
| Trojan | Password |
| Shadowsocks | Method [2022-blake3-aes-128-gcm, 2022-blake3-aes-256-gcm, 2022-blake3-chacha20-poly1305, aes-128-gcm, aes-256-gcm, chacha20-ietf-poly1305, xchacha20-ietf-poly1305, none], Password (for 2022 ciphers: base64 key of the right length, with a "Generate" button), Plugin (sing-box) [none, obfs-local, v2ray-plugin] + plugin options, ☐ UDP over TCP |
| SOCKS | Version [5, 4a, 4], Username, Password |
| HTTP | Username, Password (TLS toggle in Security) |
| WireGuard | Private key, Peer public key, Pre-shared key (opt.), Local address IPv4 [10.0.0.2/32], Local address IPv6 (opt.), MTU [1420], Reserved (opt., e.g. 0,0,0) |
| Hysteria2 | Password, Upload Mbps [50], Download Mbps [200], Obfs [none, salamander], Obfs password (enabled only for salamander), Port hopping range (opt., e.g. 20000-50000) |
| TUIC | UUID, Password, Congestion control [bbr, cubic, new_reno], UDP relay mode [native, quic], ☐ Zero-RTT handshake |
| ShadowTLS | Version [3, 2, 1], ShadowTLS password, Inner SS method, Inner SS password |
| SSH | User [root], Password or Private key path, Host key (opt.) |

**TRANSPORT** (VLESS, VMess and Trojan only) — chips: `raw · ws · grpc · xhttp · httpupgrade`.

| Transport | Fields |
|---|---|
| raw | Header type [none, http] |
| ws | Path [/ws], Host |
| grpc | serviceName [grpc], Authority (opt.), ☐ multiMode |
| xhttp | Path [/xh], Host, Mode [auto, packet-up, stream-up, stream-one] |
| httpupgrade | Path [/up], Host |

**SECURITY** — the segmented options depend on the type:

| Type | Options |
|---|---|
| VLESS | NONE · TLS · REALITY (default REALITY) |
| VMess | NONE · TLS |
| Trojan | TLS · REALITY |
| HTTP | NONE · TLS |
| Hysteria2 · TUIC · ShadowTLS | TLS only (no switch, fields shown) |
| everything else | section hidden |

| Security | Fields |
|---|---|
| TLS | SNI (defaults to Address), ALPN [h2,http/1.1; h3 for QUIC types], Fingerprint (uTLS) [chrome, firefox, safari, ios, edge, random, randomized], ☐ Allow insecure certificate (label in `danger`) |
| REALITY | SNI (target site), Fingerprint, Public key, Short ID (hex, ≤ 16 chars), SpiderX [/] |

**Advanced** (collapsed): Domain strategy [AsIs, UseIPv4, UseIPv6, UseIP] · Mux concurrency [off / 1–1024; disabled when Flow = vision] · ☐ TCP Fast Open.

**Import — step 2 (Links):**
- A textarea (mono) for one link per line, or a raw/base64 subscription body. Accepted schemes: `vless://`, `vmess://` (base64 JSON), `ss://` (SIP002 and legacy), `trojan://`, `hy2://`/`hysteria2://`, `tuic://`, `wireguard://`, `socks://`, `http(s)://user:pass@host:port`.
- Buttons: Paste from clipboard · Scan QR from screen · Open image….
- Live parse list: ✓ name + "Protocol · Security" (with "needs sing-box" when relevant), or ✕ the raw text + "could not decode" in `danger`. Only valid rows are imported.

#### Step 3 — chain & review (step 2 for the Chain type)

- **"HOW SHOULD THIS SERVER BE REACHED?"** — three selectable cards:
  1. **Direct:** connect to this server straight from your machine.
  2. **Through one server:** dial via another server or a local SOCKS hop (`dialerProxy`).
  3. **Multi-hop chain:** several hops in order before reaching this server.
- **ROUTE PREVIEW:** pills joined by "→", e.g. `Brave · :10808 → Local FireFox hop → [This VLESS server] → Internet`.
  - Instance and hops: `surface2` with a `borderStrong` border.
  - This server: `accent` fill with `onAccent` text.
  - Internet: dashed `borderStrong`, `muted`.
- **Hop list** (hidden for Direct). Title: "DIAL THROUGH" (one), "HOPS BEFORE THIS SERVER" (multi) or "HOPS (FIRST → EXIT)" (Chain type).
  - Each row: number badge (`accentSoft` / `accentText`), hop name, "Protocol · host:port" in mono, and icon buttons Move up / Remove (drag to reorder too).
  - Below the list:
    - a dropdown of the **other servers in the same profile**, both manual and subscription (excluding this server and any choice that would create a cycle), plus "+ Add hop";
    - "+ Local SOCKS / HTTP hop…", which creates a lightweight SOCKS or HTTP hop (e.g. `127.0.0.1:10830`) and saves it as a manual server in the profile.
  - Picking a second hop while in "Through one server" switches the mode to Multi-hop automatically.
- **GENERATED OUTBOUND:** a read-only JSON well with syntax colours (§3.1) and a "Copy JSON" button. It updates live from every field.
- **Last step:** Test connection, then **Save to profile** (or **Import N servers**, which applies the chosen chain mode to all imported servers).

**Chain semantics — the core generator must implement these exactly:**
- **Xray:** each hop becomes its own outbound with a unique tag (`hop-1 … hop-n`, or the server's stable tag). Hop *k* (k ≥ 2) sets `streamSettings.sockopt.dialerProxy = "hop-(k-1)"`. The target server sets `sockopt.dialerProxy = "hop-n"`.
- **sing-box:** the same order expressed with `detour`. Hop *k* has `"detour": "hop-(k-1)"` and the target has `"detour": "hop-n"`.
- A **Chain-type server** compiles to its hops, with the last hop exposed under the chain's tag. Routing rules that send traffic to "proxy" use that tag.
- Reject cycles and self-references, and say which hop causes the problem.
- If a hop is a local service (for example `127.0.0.1:10830`), mark it as a **dependency**. The instance waits for it: try the port, then retry 3× with 1 s back-off before reporting "chain hop down". This matches the error shown in Logs.

Example — this config already exists for the "Mozilla" profile and must be reproduced exactly:

```json
"outbounds": [
  { "tag": "proxy", "protocol": "shadowsocks",
    "settings": { "address": "141.98.101.181", "port": 443, "method": "aes-128-gcm", "password": "<secret>" },
    "streamSettings": { "network": "raw", "sockopt": { "dialerProxy": "chain-proxy-1-FireFox" } } },
  { "tag": "chain-proxy-1-FireFox", "protocol": "socks",
    "settings": { "address": "127.0.0.1", "port": 10830 } },
  { "tag": "block", "protocol": "blackhole" }
]
```

### 4.5 Config Editor — `ConfigEditor`
- **Mode switch** (segmented): **Generated from form** (read-only) | **Raw override** (editable). The file header pill reads "GENERATED · read-only" in `muted` or "RAW OVERRIDE · editable" in `warn`.
- **Left list:** INSTANCE CONFIGS (filename in mono + "Instance · core") and TEMPLATES (xray-base.json, singbox-base.json, chain-socks-hop.json).
- **Centre:** a code editor with line numbers, JSON highlighting, folding, Format · Diff (generated vs raw) · Copy, and a status bar (lines · UTF-8 · JSON · ✓ valid / ✕ error at line:col).
- **Right panel:**
  - VALIDATION: JSON syntax; `xray run -test` / `sing-box check`; inbound ports free; chain hop reachability as a warning.
  - OUTLINE: log, dns, inbounds (count + ports), outbounds (count + protocols), routing.rules, metrics. Each entry is clickable and jumps to its line.
  - A note about overrides, then Export .json and **Save & restart instance**.
- In raw override mode, form edits are blocked for fields that were overridden; a banner offers "Discard override".
- Mask passwords and keys as `********` in the generated view; they are revealed only in raw mode after confirmation.

### 4.6 Core Manager — `CoreManager`
- **Cards:** Xray-core, sing-box, v2fly-core. Each card has a 40 px chip-icon tile, name, capabilities line, status pill (READY `success` / NOT INSTALLED `warn` / INSTALLING `accent`), and these rows: Installed version, Channel (Stable/Pre-release), Binary path (mono), Used by.
- **Actions:**
  - Installed: Check update / Update.
  - Not installed: Install, which shows a progress bar and "Downloading… n % · verifying checksum next" and turns the button into Cancel.
  - Always: "Use custom binary…".
- **Geo assets table:** FILE, SOURCE, SIZE, UPDATED (colour by age: ≤ 3 days `success`, ≤ 14 days `warn`, missing `danger`), plus Update all. Files: `geoip.dat`, `geosite.dat`, `iran.dat`, and sing-box rule-sets (`.srs`).
- **Update policy:** check on launch; include pre-releases; download through a running instance; geo interval; cores folder.
- Always verify the SHA-256 checksum or signature before replacing a binary. Never replace the binary of a running instance; schedule the swap for its next restart.

### 4.7 Traffic Monitor — `Traffic`
- **Instance chips:** All / each instance. **Range segmented control:** 1m / 15m / 1h / 24h.
- **Tiles:** Download now (`accentText`), Upload now (amber), Session total, Open connections.
- **Throughput chart:** y-axis labels, gridlines and a legend. Data comes from the stats API (Xray `StatsService` / metrics endpoint, sing-box Clash API), polled every 1 s.
- **"By outbound tag":** bars for proxy / direct / block.
- **Live connections table:** HOST (mono), INSTANCE, ROUTE (coloured), RULE, ↓, ↑. Refreshes every 2 s; the table scrolls horizontally on narrow widths.

### 4.8 Logs — `Logs`
- **Tabs:** Core output · Access log · CoreDeck events.
- **Toolbar:** filter (text or regex) · instance dropdown · level toggles Debug/Info/Warning/Error (`aria-pressed`; off = dashed border in `muted`) · Pause/Resume (follow tail) · Clear · Export .log.
- **Log line:** time (mono `muted`) · level (coloured) · instance · message.
- **Footer:** "n lines shown · buffer 5,000 lines · ● following tail / paused".
- Use a virtualised list. Keep a 5,000-line ring buffer per instance.

### 4.9 Settings — `Settings`
- **Left:** section nav (General, System proxy & TUN, Ports & instances, Updates, Backup & data, Advanced, Appearance →).
- **General:**
  - Language: English / فارسی (RTL).
  - Close behaviour: minimise to tray and keep instances / quit and stop all / ask.
  - Start at login; restore running instances; crash notifications.
- **System proxy & TUN:**
  - Mode: follow focused instance / fixed instance / off / PAC.
  - TUN stack: mixed/system/gvisor (sing-box).
  - Bypass list (textarea).
  - Enable TUN (needs sing-box and admin rights).
- **Ports & instances:** auto-assign from 10800 to 10899, step 10; max running instances 8; port-clash check; auto-restart a crashed core (max 3 times in 5 min); start chain hops before the instances that depend on them.
- **Updates:** app version + Check now; update subscriptions automatically; link to Core Manager.
- **Backup & data:** data folder; Export everything (.zip); Import backup; Import from v2rayN / Nekoray; encrypt passwords and keys at rest (use the OS keychain).
- **Advanced** (border tinted danger): allow LAN (listen on 0.0.0.0, with a confirmation warning); enable stats/metrics for all instances; Reset all settings (danger, with confirmation).

### 4.10 Appearance — `Themes`
- Theme preset cards with mini previews (§3.2) · Follow system · Accent swatches (44 px circles; the selected one has a 3 px `text` ring) · Density (Compact 10 / Comfortable 14 / Spacious 20 px card padding) · UI font · Code font · Corner radius slider (0–20) · UI scale slider (80–140 %).
- **Live preview:** a mini app (top bar, nav, instance card, sparkline, buttons, JSON snippet) rendered with the chosen tokens.
- **Theme tokens:** a JSON panel with Export .json and Import theme….
- Apply saves the theme and re-themes the whole app instantly, without a restart.

---

## 5. Behaviour and engineering requirements

1. **Process model:** one core process per running instance, each with its own generated config file named `config_{instanceIndex}_{port}.json`. Capture stdout/stderr into Logs. On a crash, auto-restart per Settings. A clean Stop sends SIGTERM, then SIGKILL after 3 s.
2. **Ports:** check bind-ability before start (TCP and, when UDP is on, UDP). Detect clashes with other instances and with foreign processes, and name the process when possible.
3. **Config generation:** a pure function `(instance, profile, servers, settings, core) → JSON`, with separate Xray and sing-box emitters and snapshot tests for every protocol × transport × security × chain combination in §4.4.
4. **Share links:** a parser and serialiser for every scheme in §4.4 that round-trips (parse → serialise → parse gives the same server). The share link and QR code shown in the UI come from the serialiser.
5. **Latency test:** TCP connect plus a real HTTP GET to the probe URL through a temporary core. Run at most 8 tests in parallel; time out after 5 s.
6. **Subscriptions:** fetch with the chosen User-Agent, optionally through the profile's active server. Decode base64, plain-text link lists, sing-box JSON and Clash YAML. Apply the include/exclude regexes. Update on the configured schedule.
7. **Secrets:** store passwords, UUIDs and keys in the OS keychain or encrypted at rest, never in logs. Redact them in exports unless the user ticks "include secrets".
8. **State:** a single store (profiles, instances, settings, runtime status). The UI subscribes to it. Write to disk with atomic writes plus a backup of the previous file.
9. **i18n / RTL:** every string goes through the translation layer. In RTL, mirror the layout (the sidebar moves to the right, arrows "→" flip, progress fills from the right). Code, addresses and JSON stay LTR.
10. **Accessibility:** keyboard reachable everywhere; dialogs trap focus and restore it on close; tabs use `role=tablist/tab` + `aria-selected`; toggles use `aria-pressed`; icon buttons have `aria-label`; colour is never the only signal (add text or icons such as ✓ / ✕ / ●).
11. **Responsiveness:** below 1100 px the sidebar collapses to icons; below 760 px the two-column layouts stack. Wide tables scroll horizontally inside their card.

---

## 6. Screenshot → screen map

| Screenshot (artboard) | What it shows |
|---|---|
| `Main` | Dashboard, dark |
| `Instances` | Instances list + editor, dark |
| `Profiles` | Profiles & Servers, Manual servers tab, dark |
| `Profiles-Subscription` | Subscription tab, dark |
| `Profiles-Light` | Manual servers tab, light |
| `ServerDialog` | Server dialog, step 1 (type picker), dark |
| `ServerDialog-Params` | Step 2, VLESS + REALITY parameters, dark |
| `ServerDialog-Chain` | Step 3, chain & review with generated JSON, dark |
| `ServerDialog-Light-Type` | Step 1, light |
| `ServerDialog-Light-Params` | Step 2, Hysteria2, light |
| `ServerDialog-Light-Chain` | Chain type, hops & review, light |
| `ConfigEditor` | JSON editor, dark |
| `CoreManager` | Cores + geo assets, dark |
| `Traffic` | Traffic monitor, dark |
| `Logs` | Logs, dark |
| `Settings` | Settings, dark |
| `Themes` | Appearance, dark |
| `Sidebar` | The shared sidebar component |

Screens shown only in dark must be built for light as well, by swapping tokens per §3.1. No layout changes are needed.

---

## 7. Acceptance checklist

- [ ] No global Servers page. Servers live only inside a profile, under the Manual / Subscription tabs.
- [ ] The server dialog follows Type → Parameters → Chain & review, and each of the 13 types shows exactly the fields in §4.4.
- [ ] Transport and Security sections appear only for the types listed, and switching them updates the fields and the generated JSON live.
- [ ] A chain of 1–n hops generates a correct `dialerProxy` (Xray) / `detour` (sing-box) sequence, and cycles are rejected.
- [ ] The Mozilla example config in §4.4 is reproduced byte-for-byte (except the secret).
- [ ] Every screen works in dark and light, and all text meets 4.5 : 1 contrast.
- [ ] Every colour comes from a token; the theme switches at runtime without a restart.
- [ ] Share links round-trip for every scheme.
- [ ] Multiple instances run at once on different ports with independent logs and stats.
- [ ] The RTL (فارسی) layout mirrors correctly.