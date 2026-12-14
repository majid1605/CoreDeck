import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

RowLayout {
    id: view
    visible: App.activeView === "instances"
    spacing: 16
    readonly property var inst: App.getActiveInstance()
    property string profileId: ""
    property string serverId: ""
    property string coreName: "Xray"
    property var rules: []
    property var opt: ({})
    property var bridgeResults: []
    property string bridgeScanStatus: "Not scanned"
    property string bridgeSourceTransport: "obfs4"
    property string bridgeSourceCategory: "Tested & Active"
    property string bridgeSourceIpVersion: "IPv4"
    property string torIdentityStatus: ""
    property var bridgeScanHistory: []
    function o(k, d) { return opt[k] === undefined ? d : opt[k] }
    function put(k, v) { const n = Object.assign({}, opt); n[k] = v; opt = n }
    readonly property var servers: visible && App.profilesData[profileId] ? App.profilesData[profileId].servers : []
    readonly property var server: servers.find(s => s.id === serverId)

    // Settings remain a draft until Apply/Cancel; same-Profile server picks save immediately.
    function load() {
        const i = App.getActiveInstance()
        if (!i.id) return
        profileId = i.profileId; serverId = i.activeServerId; coreName = i.core === "Xray" ? "Xray" : (i.core === "sing-box" ? "sing-box" : (i.core === "Tor" ? "Tor" : "External"))
        name.text = i.name; socks.text = i.socksPort; http.text = i.httpPort
        auto_.checked = i.autoStart; level.currentIndex = i.logLevel
        try { rules = JSON.parse(i.routingRules) } catch (e) { rules = [] }
        dns.text = JSON.stringify(JSON.parse(i.dns || "{}"), null, 2)
        try { opt = JSON.parse(i.options) } catch (e) { opt = {} }
        torBridges.text = (opt.bridges || []).join("\n")
        bridgeResults = []; bridgeScanHistory = opt.bridgeScanHistory || []; bridgeScanStatus = "Not scanned"
    }
    function apply() {
        const i = App.getActiveInstance()
        put("bridges", torBridges.text.split("\n").map(x => x.trim()).filter(x => x.length))
        const selectedCore = coreName === "Xray" ? "xray" : (coreName === "Tor" ? "tor" : "singbox")
        if (!coreDeck.saveRoutingFromUi(i.id, JSON.stringify(rules), dns.text)) return
        if (!coreDeck.saveOptionsFromUi(i.id, JSON.stringify(opt))) return
        coreDeck.saveInstanceSettingsFromUi(i.id, name.text.trim(), coreName === "Tor" ? "" : profileId, selectedCore, Number(socks.text), Number(http.text), level.currentIndex, auto_.checked, i.running)
        if (coreName !== "Tor" && serverId) coreDeck.selectServerForInstanceFromUi(i.id, serverId)
        App.revision++
    }
    readonly property string instanceId: inst.id
    onInstanceIdChanged: load()
    onVisibleChanged: if (visible) load()
    function has(name) { const p = JSON.stringify(App.routingPresets[name]); return rules.some(r => JSON.stringify(r) === p) }
    function preset(name, on) {
        const p = JSON.stringify(App.routingPresets[name])
        const rest = rules.filter(r => JSON.stringify(r) !== p)
        rules = on ? rest.concat([App.routingPresets[name]]) : rest
    }

    Connections {
        target: coreDeck
        function onTorBridgeResult(result) { view.bridgeResults = view.bridgeResults.concat([result]) }
        function onTorBridgeScanProgress(completed, total) { view.bridgeScanStatus = "Scanned " + completed + " / " + total }
        function onTorBridgeScanFinished(reachable, total, cancelled) {
            view.bridgeScanStatus = (cancelled ? "Cancelled · " : "Finished · ") + reachable + " / " + total + " TCP reachable"
            const next = Object.assign({}, view.opt)
            const history = (next.bridgeScanHistory || []).slice()
            history.push({ at: Date.now(), reachable: reachable, total: total, results: view.bridgeResults.filter(r => r.reachable).sort((a, b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0)).slice(0, 10) })
            next.bridgeScanHistory = history.slice(-10)
            next.bridges = torBridges.text.split("\n").map(x => x.trim()).filter(x => x.length)
            view.opt = next
            view.bridgeScanHistory = next.bridgeScanHistory
            coreDeck.saveOptionsFromUi(view.inst.id, JSON.stringify(next))
        }
        function onTorBridgeSourceProgress(status) { view.bridgeScanStatus = status }
        function onTorIdentityFinished(instanceId, success, message) { if (instanceId === view.inst.id) view.torIdentityStatus = message }
        function onTorSmartConnectFinished(instanceId, success, message) {
            if (instanceId !== view.inst.id) return
            view.torIdentityStatus = message
            if (success) Qt.callLater(function() {
                const current = App.getInstanceById(instanceId)
                try {
                    const saved = JSON.parse(current.options || "{}")
                    view.opt = saved
                    torBridges.text = (saved.bridges || []).join("\n")
                } catch (e) {}
            })
        }
        function onTorBridgeSourceFetched(lines, source, error) {
            if (lines.length) {
                torBridges.text = lines.join("\n")
                view.bridgeScanStatus = "Loaded " + lines.length + " bridges · " + source + (error ? " · " + error : "")
            } else {
                view.bridgeScanStatus = error || "No bridge lines received"
            }
        }
    }

    ColumnLayout {
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: 240
        Layout.maximumWidth: 240
        ActionButton { text: "+ Add Instance"; variant: "primary"; Layout.fillWidth: true; onClicked: App.newInstanceRequested() }
        Repeater {
            model: App.instancesData.filter(i => {
                const s = App.globalSearchText.toLowerCase()
                return !s || i.name.toLowerCase().includes(s) || i.core.toLowerCase().includes(s) || String(i.socksPort).includes(s)
            })
            delegate: ActionButton {
                required property var modelData
                Layout.fillWidth: true
                text: (modelData.running ? "● " : "○ ") + modelData.name + "  :" + modelData.socksPort
                variant: modelData.id === view.inst.id ? "primary" : "secondary"
                onClicked: App.selectInstance(modelData.id)
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        visible: !!view.inst.id
        spacing: 12

        Card {
            RowLayout {
                Text { text: view.inst.name + (view.inst.running ? "  •  Running" : "  •  Stopped"); color: view.inst.running ? Theme.success : Theme.textMain; font.bold: true; font.pixelSize: 16; Layout.fillWidth: true }
                ActionButton { text: view.inst.running ? "■ Stop" : "▶ Start"; onClicked: App.toggleInstance(view.inst.id) }
                ActionButton { text: "↻ Restart"; onClicked: App.restartInstance(view.inst.id) }
                ActionButton { text: "Delete"; variant: "danger"; onClicked: App.deleteInstance(view.inst.id) }
            }
        }
        RowLayout {
            spacing: 12
            Card {
                title: "Instance Settings"
                Layout.alignment: Qt.AlignTop
                Label { text: "Name" } TextField { id: name; Layout.fillWidth: true }
                Label { visible: view.coreName !== "Tor"; text: "Profile" }
                ComboBox {
                    visible: view.coreName !== "Tor"
                    Layout.fillWidth: true
                    model: App.getProfileKeys().map(k => ({ id: k, name: App.profilesData[k].name }))
                    textRole: "name"
                    currentIndex: App.getProfileKeys().indexOf(view.profileId)
                    onActivated: { view.profileId = App.getProfileKeys()[currentIndex]; view.serverId = "" }
                }
                Label { text: "Core" }
                RowLayout {
                    Repeater {
                        model: ["Xray", "sing-box", "Tor"]
                        delegate: ActionButton { required property string modelData; Layout.fillWidth: true; text: modelData; variant: view.coreName === modelData ? "primary" : "secondary"; onClicked: view.coreName = modelData }
                    }
                }
                Label { text: "Log level" }
                ComboBox { id: level; Layout.fillWidth: true; model: ["Debug", "Info", "Warning", "Error"] }
            }
            Card {
                title: "Ports & Startup"
                Layout.alignment: Qt.AlignTop
                Label { text: "SOCKS port" } TextField { id: socks; Layout.fillWidth: true }
                Label { text: "HTTP port" } TextField { id: http; Layout.fillWidth: true }
                Switch { id: auto_; text: "Auto start with CoreDeck" }
            }
        }
        Card {
            id: connCard
            title: "Connection"
            visible: view.coreName !== "Tor"
            readonly property var s: view.server
            readonly property var chainHops: s && s.hops.length ? s.hops.map(h => view.servers.find(x => x.id === h)).filter(x => x) : []
            Text { text: view.server ? view.server.name + "   " + view.server.proto : "No server selected"; color: Theme.textMain; font.bold: true; font.pixelSize: 15 }
            Text { visible: !!view.server && !view.server.hops.length; color: Theme.textMuted; font.family: "monospace"; text: view.server ? view.server.host + ":" + view.server.port : "" }
            Repeater {
                model: connCard.chainHops
                delegate: RowLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Text { text: (index + 1) + "."; color: Theme.textDim; Layout.preferredWidth: 22 }
                    Text { text: modelData.name; color: Theme.textMain; Layout.preferredWidth: 160; elide: Text.ElideRight }
                    Text { text: modelData.host + ":" + modelData.port; color: Theme.textMuted; font.family: "monospace"; Layout.fillWidth: true }
                    Text { text: "TCP " + App.ms(modelData.tcp); color: App.pingColor(modelData.tcp) }
                }
            }
            RowLayout {
                spacing: 18
                Text { color: App.isBusy(view.serverId, "tcp") ? Theme.warning : (view.server ? App.pingColor(view.server.tcp) : Theme.textDim); font.bold: true
                    text: "TCP: " + (App.isBusy(view.serverId, "tcp") ? "testing…" : (view.server && view.server.hops.length ? "n/a for chains" : App.ms(view.server ? view.server.tcp : -1))) }
                Text { color: App.isBusy(view.serverId, "real") ? Theme.warning : (view.server ? App.pingColor(view.server.real) : Theme.textDim); font.bold: true
                    text: "Real: " + (App.isBusy(view.serverId, "real") ? "testing…" : App.ms(view.server ? view.server.real : -1)) }
                Text { color: Theme.textMuted; text: "Speed: " + (App.isBusy(view.serverId, "speed") ? "testing…" : (view.server && view.server.speed ? Number(view.server.speed).toFixed(1) + " Mbps" : "—")) }
                BusyIndicator { visible: running; running: App.isBusy(view.serverId, "tcp") || App.isBusy(view.serverId, "real") || App.isBusy(view.serverId, "speed"); implicitHeight: 22; implicitWidth: 22 }
            }
            RowLayout {
                ActionButton { visible: view.coreName !== "Tor"; text: "Change Server"; onClicked: picker.open() }
                ServerPicker {
                    id: picker
                    servers: view.servers
                    selectedId: view.serverId
                    onPicked: id => {
                        view.serverId = id
                        // Persist immediately when the assigned Profile is unchanged.
                        // A Profile change stays a draft until Apply, so ownership is
                        // validated against the new Profile before the server is saved.
                        if (view.inst.id && view.profileId === view.inst.profileId) {
                            if (coreDeck.selectServerForInstanceFromUi(view.inst.id, id))
                                App.revision++
                            else
                                view.serverId = view.inst.activeServerId
                        }
                    }
                }
                ActionButton { text: "Edit"; enabled: !!view.server; onClicked: view.server.hops.length ? App.chainEditRequested(view.profileId, view.serverId) : App.serverEditRequested(view.profileId, view.serverId) }
                ActionButton { text: "TCP Test"; enabled: !!view.server && !view.server.hops.length && !App.isBusy(view.serverId, "tcp"); onClicked: App.testServer(view.profileId, view.serverId, "tcp") }
                ActionButton { text: "Real Test"; enabled: !!view.server && !App.isBusy(view.serverId, "real"); onClicked: App.testServer(view.profileId, view.serverId, "real") }
                ActionButton { text: "Speed Test"; enabled: !!view.server && !App.isBusy(view.serverId, "speed"); onClicked: App.testServer(view.profileId, view.serverId, "speed") }
            }
        }
        Card {
            id: exitCard
            title: "Exit IP (what websites see after this instance)"
            readonly property var e: App.exitInfo[view.inst.id] || ({})
            Text { visible: !!exitCard.e.error; text: exitCard.e.error || ""; color: Theme.warning; wrapMode: Text.Wrap; Layout.fillWidth: true }
            GridLayout {
                columns: 2; columnSpacing: 14; rowSpacing: 4
                Text { text: "IPv4"; color: Theme.textMuted } Text { text: exitCard.e.v4 || "—"; color: Theme.textMain; font.family: "monospace" }
                Text { text: "IPv6"; color: Theme.textMuted } Text { text: exitCard.e.v6 || "—"; color: Theme.textMain; font.family: "monospace" }
                Text { text: "Country"; color: Theme.textMuted } Text { text: exitCard.e.code ? App.flag(exitCard.e.code) + "  " + (exitCard.e.country || exitCard.e.code) + " (" + exitCard.e.code + ")" : "—"; color: Theme.textMain }
                Text { text: "City"; color: Theme.textMuted } Text { text: exitCard.e.city ? exitCard.e.city + (exitCard.e.region ? ", " + exitCard.e.region : "") : "—"; color: Theme.textMain }
                Text { text: "Time zone"; color: Theme.textMuted }
                Text { text: exitCard.e.timezone ? exitCard.e.timezone + "   " + clock.now : "—"; color: Theme.textMain
                    Timer { id: clock; property string now: ""; interval: 15000; running: true; repeat: true; triggeredOnStart: true; onTriggered: now = exitCard.e.timezone ? coreDeck.timeInZone(exitCard.e.timezone) : "" } }
                Text { text: "Provider"; color: Theme.textMuted } Text { text: exitCard.e.org || "—"; color: Theme.textMain; wrapMode: Text.Wrap; Layout.fillWidth: true }
            }
            RowLayout {
                BusyIndicator { visible: running; running: !!exitCard.e.busy; implicitHeight: 22; implicitWidth: 22 }
                Text { color: Theme.textDim; text: exitCard.e.at ? "Checked " + Qt.formatTime(exitCard.e.at, "hh:mm:ss") : "Not checked yet" }
                Item { Layout.fillWidth: true }
                ActionButton { text: "Check now"; enabled: view.inst.running && (view.inst.core !== "Tor" || view.inst.torBootstrapped); onClicked: App.checkExit(view.inst.id) }
                ActionButton { text: "API details…"; enabled: view.inst.running && (view.inst.core !== "Tor" || view.inst.torBootstrapped); onClicked: App.checkWithApi(view.inst.id) }
            }
        }
        Card {
            visible: view.coreName === "Tor"
            Text {
                text: !view.inst.running ? "Tor is stopped" : (view.inst.torBootstrapped ? "Connected · Bootstrap 100%" : "Bootstrapping · " + view.inst.torBootstrapPercent + "%")
                color: view.inst.torBootstrapped ? Theme.success : Theme.warning
            }
                   RowLayout {
                ActionButton {
                    text: "Smart Connect"
                    enabled: view.coreName === "Tor"
                        && (view.bridgeResults.some(r => r.reachable) || torBridges.text.trim().length > 0)
                    onClicked: {
                        const reachable = view.bridgeResults.filter(r => r.reachable)
                            .sort((a, b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0))
                            .map(r => r.line)
                        const candidates = reachable.length ? reachable : torBridges.text.split("\n").map(x => x.trim()).filter(x => x.length)
                        view.torIdentityStatus = "Smart Connect is testing bridge candidates…"
                        coreDeck.smartConnectTorFromUi(view.inst.id, candidates)
                    }
                }
                Text { text: view.bridgeScanHistory.length ? "Saved scans: " + view.bridgeScanHistory.length + " · Last: " + view.bridgeScanHistory[view.bridgeScanHistory.length - 1].reachable + "/" + view.bridgeScanHistory[view.bridgeScanHistory.length - 1].total : "No saved bridge scans"; color: Theme.textMuted }
            }
            RowLayout {
                ActionButton { text: "New Identity"; enabled: view.inst.running && view.inst.torBootstrapped; onClicked: { view.torIdentityStatus = "Requesting new Tor circuit…"; coreDeck.requestTorNewIdentityFromUi(view.inst.id) } }
                ActionButton { text: "Check exit IP"; enabled: view.inst.running && view.inst.torBootstrapped; onClicked: App.checkExit(view.inst.id) }
                Text { text: view.torIdentityStatus; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            }
     title: "Tor · Bridges and Transports"
            Text { text: "Bridge lines (one per line). Scanner results are TCP reachability only; successful TCP does not prove a Tor circuit works."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            RowLayout {
                Label { text: "Source" }
                ComboBox { Layout.fillWidth: true; model: ["obfs4", "webtunnel", "vanilla", "snowflake", "meek-azure", "conjure", "dnstt"]; currentIndex: model.indexOf(view.bridgeSourceTransport); onActivated: view.bridgeSourceTransport = currentText }
                ComboBox { Layout.fillWidth: true; model: ["Tested & Active", "Fresh (72h)", "Full Archive"]; currentIndex: model.indexOf(view.bridgeSourceCategory); onActivated: view.bridgeSourceCategory = currentText }
                ComboBox { Layout.preferredWidth: 90; model: ["IPv4", "IPv6"]; currentIndex: model.indexOf(view.bridgeSourceIpVersion); onActivated: view.bridgeSourceIpVersion = currentText }
            }
            RowLayout {
                ActionButton { text: "Fetch Bridge List"; onClicked: { view.bridgeScanStatus = "Fetching bridge list…"; coreDeck.fetchTorBridgeSource(view.bridgeSourceTransport, view.bridgeSourceCategory, view.bridgeSourceIpVersion) } }
                ActionButton { text: "Cancel Fetch"; onClicked: coreDeck.cancelTorBridgeSourceFetch() }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 140
                TextArea {
                    id: torBridges
                    font.family: "monospace"
                    placeholderText: "obfs4 192.0.2.1:443 FINGERPRINT cert=...\nwebtunnel 192.0.2.2:443 FINGERPRINT url=https://example.com/..."
                    wrapMode: TextEdit.NoWrap
                }
            }
            RowLayout {
                ActionButton { text: "Scan Bridge Reachability"; onClicked: { view.bridgeResults = []; view.bridgeScanStatus = "Scanning…"; coreDeck.scanTorBridges(torBridges.text.split("\n").map(x => x.trim()).filter(x => x.length)) } }
                ActionButton { text: "Cancel Scan"; onClicked: coreDeck.cancelTorBridgeScan() }
                ActionButton { text: "Copy"; onClicked: coreDeck.setClipboardTextFromUi(torBridges.text) }
                ActionButton { text: "Paste"; onClicked: torBridges.text = coreDeck.clipboardTextFromUi() }
                Text { text: view.bridgeScanStatus; color: Theme.textMuted; Layout.fillWidth: true }
            }
            Repeater {
                model: view.bridgeResults
                delegate: RowLayout {
                    required property var modelData
                    Text { text: modelData.transport || "unknown"; color: Theme.textMain; Layout.preferredWidth: 90 }
                    Text { text: modelData.host ? modelData.host + ":" + modelData.port : modelData.line; color: Theme.textMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                    Text { text: modelData.reachable ? Number(modelData.latencyMs || 0) + " ms" : (modelData.status || "—"); color: modelData.reachable ? Theme.success : Theme.warning }
                }
            }
            RowLayout {
                Label { text: "Exit nodes (ISO country codes, comma-separated)" }
                TextField { Layout.fillWidth: true; placeholderText: "{us},{de}"; text: view.o("exitNodes", ""); onTextEdited: view.put("exitNodes", text) }
            }
            Switch { text: "Strict exit-node selection"; checked: view.o("strictNodes", false); onToggled: view.put("strictNodes", checked) }
            RowLayout {
                ActionButton {
                    text: "Use reachable bridges only"
                    enabled: view.bridgeResults.some(r => r.reachable)
                    onClicked: {
                        const sorted = view.bridgeResults.filter(r => r.reachable).sort((a, b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0))
                        torBridges.text = sorted.map(r => r.line).join("\n")
                        view.bridgeScanStatus = "Selected " + sorted.length + " TCP-reachable bridge(s); Tor bootstrap still needs to verify them."
                    }
                }
                ActionButton { text: "Clear bridges"; onClicked: torBridges.text = "" }
            }
            Label { text: "Tor executable (optional; leave empty to use PATH)" }
            TextField { Layout.fillWidth: true; placeholderText: "/usr/bin/tor"; text: view.o("torExecutable", ""); onTextEdited: view.put("torExecutable", text) }
            Label { text: "Transport executable paths (optional; leave empty to use Tor's configured defaults)" }
            Repeater {
                model: ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
                delegate: RowLayout {
                    required property string modelData
                    Label { text: modelData; Layout.preferredWidth: 100 }
                    TextField { Layout.fillWidth: true; placeholderText: "/usr/bin/transport-client"; text: view.o("transportPlugins", ({}))[modelData] || ""; onTextEdited: { const p = Object.assign({}, view.o("transportPlugins", ({}))); p[modelData] = text; view.put("transportPlugins", p) } }
                }
            }
        }
        Card {
            title: "Routing (this instance only)"
            visible: view.coreName !== "Tor"
            Switch { text: "LAN / private addresses direct"; checked: view.has("lan"); onToggled: view.preset("lan", checked) }
            Switch { text: ".ir domains direct"; checked: view.has("iran"); onToggled: view.preset("iran", checked) }
            Switch { text: "Block ads (Xray only, needs geosite.dat)"; checked: view.has("ads"); onToggled: view.preset("ads", checked) }
            Repeater {
                model: view.rules
                delegate: RowLayout {
                    required property var modelData
                    required property int index
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.textMuted; text: (modelData.outboundTag || "?") + " ← " + (modelData.domain || []).concat(modelData.ip || []).join(", ") }
                    ActionButton { text: "✕"; onClicked: view.rules = view.rules.filter((r, i) => i !== index) }
                }
            }
            RowLayout {
                TextField { id: ruleText; Layout.fillWidth: true; placeholderText: "domain:example.com, full:a.com, 1.2.3.0/24" }
                ComboBox { id: target; model: ["direct", "proxy", "block"] }
                ActionButton {
                    text: "Add Rule"
                    onClicked: {
                        const items = ruleText.text.split(",").map(s => s.trim()).filter(s => s)
                        const isIp = s => s.startsWith("geoip:") || /^[0-9.\/]+$/.test(s) || /^[0-9a-f]*:[0-9a-f:]+(\/\d+)?$/i.test(s)
                        const add = []
                        const ips = items.filter(isIp), domains = items.filter(s => !isIp(s))
                        if (domains.length) add.push({ type: "field", domain: domains, outboundTag: target.currentText })
                        if (ips.length) add.push({ type: "field", ip: ips, outboundTag: target.currentText })
                        view.rules = view.rules.concat(add); ruleText.text = ""
                    }
                }
            }
            RowLayout {
                ActionButton { text: "Preset: v2rayN rules"; onClicked: view.rules = App.v2rayRules.slice() }
                ActionButton { text: "Clear rules"; onClicked: view.rules = [] }
                ActionButton { text: "Rules → JSON"; onClicked: ruleJson.text = JSON.stringify(view.rules, null, 2) }
                ActionButton { text: "JSON → Rules"; onClicked: { try { const r = JSON.parse(ruleJson.text); if (Array.isArray(r)) view.rules = r } catch (e) { App.infoRequested("Routing", "Invalid JSON: " + e.message) } } }
            }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 120; TextArea { id: ruleJson; font.family: "monospace"; placeholderText: "Raw routing rules (port, network, domain, ip, inboundTag, outboundTag)" } }
        }
        Card {
            title: "DNS (hosts and servers)"
            visible: view.coreName !== "Tor"
            RowLayout {
                ActionButton { text: "Preset: v2rayN DNS"; onClicked: dns.text = JSON.stringify(App.v2rayDns, null, 2) }
                ActionButton { text: "Preset: simple"; onClicked: dns.text = JSON.stringify({ servers: ["1.1.1.1", "8.8.8.8"] }, null, 2) }
            }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 180; TextArea { id: dns; font.family: "monospace" } }
        }
        Card {
            title: "Inbound, mux and system"
            visible: view.coreName !== "Tor"
            Label { text: "Listen address (0.0.0.0 shares with the LAN)" }
            TextField { Layout.fillWidth: true; text: view.o("listen", "127.0.0.1"); onTextEdited: view.put("listen", text) }
            RowLayout {
                TextField { Layout.fillWidth: true; placeholderText: "Proxy user (optional)"; text: view.o("user", ""); onTextEdited: view.put("user", text) }
                TextField { Layout.fillWidth: true; placeholderText: "Proxy password"; echoMode: TextInput.Password; text: view.o("pass", ""); onTextEdited: view.put("pass", text) }
            }
            Switch { text: "UDP"; checked: view.o("udp", true); onToggled: view.put("udp", checked) }
            Switch { text: "Sniffing"; checked: view.o("sniffing", true); onToggled: view.put("sniffing", checked) }
            Switch { text: "Sniffing for routing only"; checked: view.o("routeOnly", false); onToggled: view.put("routeOnly", checked) }
            Switch { text: "Mux (Xray)"; checked: view.o("mux", false); onToggled: view.put("mux", checked) }
            Switch { text: "TUN mode (sing-box core, needs cap_net_admin)"; checked: view.o("tun", false); onToggled: view.put("tun", checked) }
            RowLayout {
                Label { text: "Domain strategy" }
                ComboBox { model: ["AsIs", "IPIfNonMatch", "IPOnDemand"]; currentIndex: model.indexOf(view.o("domainStrategy", "AsIs")); onActivated: view.put("domainStrategy", currentText) }
            }
            RowLayout {
                ActionButton { text: "Set as System Proxy"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(view.inst.socksPort, view.inst.httpPort)) }
                ActionButton { text: "System Proxy Off"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(0)) }
            }
        }
        RowLayout {
            ActionButton { visible: view.coreName !== "Tor"; text: "Edit Config File"; onClicked: App.activeView = "config" }
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: view.load() }
            ActionButton { text: "Apply"; variant: "primary"; onClicked: view.apply() }
        }
    }
}
