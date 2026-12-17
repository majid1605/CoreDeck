import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import CoreDeck

ColumnLayout {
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
    property string colorTargetInstanceId: ""
    function saveInstanceColor(id, color) { const target = App.getInstanceById(id); if (!target || !id) return; let options = {}; try { options = JSON.parse(target.options || "{}") } catch (e) { options = {} }; options.dashboardColor = color.toString().toUpperCase(); if (coreDeck.saveOptionsFromUi(id, JSON.stringify(options))) App.revision++ }
    function o(k, d) { return opt[k] === undefined ? d : opt[k] }
    function put(k, v) { const n = Object.assign({}, opt); n[k] = v; opt = n }
    readonly property var servers: visible && App.profilesData[profileId] ? App.profilesData[profileId].servers : []
    readonly property var server: servers.find(s => s.id === serverId)

    // Settings remain a draft until the user confirms or cancels.
    function load() {
        const i = App.getActiveInstance()
        if (!i.id) return
        profileId = i.profileId; serverId = i.activeServerId; coreName = i.core === "Xray" ? "Xray" : (i.core === "sing-box" ? "sing-box" : "External")
        name.text = i.name; socks.text = i.socksPort; http.text = i.httpPort
        auto_.checked = i.autoStart; level.currentIndex = i.logLevel
        try { rules = JSON.parse(i.routingRules) } catch (e) { rules = [] }
        dns.text = JSON.stringify(JSON.parse(i.dns || "{}"), null, 2)
        try { opt = JSON.parse(i.options) } catch (e) { opt = {} }
    }
    function apply() {
        const i = App.getActiveInstance()
        if (!i.id) return
        App.confirmRequested("Confirm Instance changes",
            "Apply the pending settings to " + i.name + "?\nSOCKS: " + socks.text
                + "   HTTP: " + http.text + "\nCore: " + coreName,
            () => applyConfirmed())
    }
    function applyConfirmed() {
        const i = App.getActiveInstance()
        if (!i.id) return
        const requestedSocks = Number(socks.text)
        const requestedHttp = Number(http.text)
        // Validate port ownership and OS-level bind availability before persisting
        // routing, DNS, options, or other Instance settings.
        if (!coreDeck.validateInstancePortsFromUi(i.id, requestedSocks, requestedHttp)) return
        const selectedCore = coreName === "Xray" ? "xray" : "singbox"
        if (!coreDeck.saveRoutingFromUi(i.id, JSON.stringify(rules), dns.text)) return
        if (!coreDeck.saveOptionsFromUi(i.id, JSON.stringify(opt))) return
        if (!coreDeck.saveInstanceSettingsAndServerFromUi(i.id, name.text.trim(), profileId,
                selectedCore, requestedSocks, requestedHttp, level.currentIndex,
                auto_.checked, serverId, i.running))
            return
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

    ColorDialog {
        id: instanceColorDialog
        title: "Instance dashboard card color"
        onAccepted: view.saveInstanceColor(view.colorTargetInstanceId, selectedColor)
    }

    Card {
        title: "Instances"
        helpText: "Choose an instance to configure. The selected instance's settings remain pending until you confirm them."
        Layout.fillWidth: true
        Flow {
            width: parent.width
            spacing: 8
            ActionButton {
                text: "+ Add Instance"
                variant: "primary"
                width: Math.min(210, parent.width)
                onClicked: App.newInstanceRequested()
            }
            Repeater {
                model: App.instancesData.filter(i => {
                    const s = App.globalSearchText.toLowerCase()
                    return !s || i.name.toLowerCase().includes(s) || i.core.toLowerCase().includes(s) || String(i.socksPort).includes(s)
                })
                delegate: RowLayout {
                    required property var modelData
                    spacing: 4
                    ActionButton {
                        Layout.preferredWidth: Math.min(205, view.width - 80)
                        text: (modelData.running ? "● " : "○ ") + modelData.name + "  :" + modelData.socksPort
                        variant: modelData.id === view.inst.id ? "primary" : "secondary"
                        customColor: modelData.dashboardColor.length > 0 ? modelData.dashboardColor : "transparent"
                        onClicked: App.selectInstance(modelData.id)
                    }
                    ActionButton {
                        Layout.preferredWidth: 42
                        text: "●"
                        customColor: modelData.dashboardColor.length > 0 ? modelData.dashboardColor : "transparent"
                        tooltip: "Choose this instance dashboard card color"
                        onClicked: {
                            view.colorTargetInstanceId = modelData.id
                            instanceColorDialog.currentColor = modelData.dashboardColor || "#3B82F6"
                            instanceColorDialog.open()
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        visible: !!view.inst.id
        spacing: 12

        Card {
            title: "Instance controls"
            helpText: "Start, stop, restart or remove the currently selected instance."
            Flow {
                width: parent.width
                spacing: 8
                Text { text: view.inst.name + (view.inst.running ? "  •  Running" : "  •  Stopped"); color: view.inst.running ? Theme.success : Theme.textMain; font.bold: true; font.pixelSize: 16; width: Math.min(250, parent.width); verticalAlignment: Text.AlignVCenter }
                ActionButton { width: 90; text: view.inst.running ? "■ Stop" : "▶ Start"; onClicked: App.toggleInstance(view.inst.id) }
                ActionButton { width: 100; text: "↻ Restart"; onClicked: App.restartInstance(view.inst.id) }
                ActionButton { width: 85; text: "Delete"; variant: "danger"; onClicked: App.deleteInstance(view.inst.id) }
            }
        }
        GridLayout {
            columns: view.width < 860 ? 1 : 2
            columnSpacing: 12
            rowSpacing: 12
            Card {
                title: "Instance Settings"
                helpText: "Set the instance name, assigned profile, proxy core and diagnostic log level."
                Layout.alignment: Qt.AlignTop
                Label { text: "Name" } TextField { id: name; Layout.fillWidth: true }
                Label { text: "Profile" }
                ComboBox {
                    Layout.fillWidth: true
                    property var profileOptions: App.getProfileKeys().map(id => ({ id: id, name: App.profilesData[id].name }))
                    model: profileOptions
                    textRole: "name"
                    currentIndex: profileOptions.findIndex(option => option.id === view.profileId)
                    onActivated: { view.profileId = profileOptions[currentIndex].id; view.serverId = "" }
                }
                Label { text: "Core" }
                RowLayout {
                    Repeater {
                        model: ["Xray", "sing-box"]
                        delegate: ActionButton { required property string modelData; Layout.fillWidth: true; text: modelData; variant: view.coreName === modelData ? "primary" : "secondary"; onClicked: view.coreName = modelData }
                    }
                }
                Label { text: "Log level" }
                ComboBox { id: level; Layout.fillWidth: true; model: ["Debug", "Info", "Warning", "Error"] }
            }
            Card {
                title: "Ports & Startup"
                helpText: "Configure local SOCKS and HTTP listener ports and whether this instance starts with CoreDeck."
                Layout.alignment: Qt.AlignTop
                Label { text: "SOCKS port" } TextField { id: socks; Layout.fillWidth: true }
                Label { text: "HTTP port" } TextField { id: http; Layout.fillWidth: true }
                Switch { id: auto_; text: "Auto start with CoreDeck" }
            }
        }
        Card {
            id: connCard
            title: "Connection"
            helpText: "Select the outbound server or chain and inspect its connectivity and speed test results."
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
            Flow {
                width: parent.width
                spacing: 8
                ActionButton { width: 130; text: "Change Server"; onClicked: picker.open() }
                ServerPicker {
                    id: picker
                    servers: view.servers
                    selectedId: view.serverId
                    onPicked: id => {
                        view.serverId = id
                        // Keep server selection as a draft. It is persisted together
                        // with the other Instance changes only after the user confirms.
                    }
                }
                ActionButton { width: 75; text: "Edit"; enabled: !!view.server; onClicked: view.server.hops.length ? App.chainEditRequested(view.profileId, view.serverId) : App.serverEditRequested(view.profileId, view.serverId) }
                ActionButton { width: 85; text: "TCP Test"; enabled: !!view.server && !view.server.hops.length && !App.isBusy(view.serverId, "tcp"); onClicked: App.testServer(view.profileId, view.serverId, "tcp") }
                ActionButton { width: 85; text: "Real Test"; enabled: !!view.server && !App.isBusy(view.serverId, "real"); onClicked: App.testServer(view.profileId, view.serverId, "real") }
                ActionButton { width: 90; text: "Speed Test"; enabled: !!view.server && !App.isBusy(view.serverId, "speed"); onClicked: App.testServer(view.profileId, view.serverId, "speed") }
            }
        }
        Card {
            id: exitCard
            title: "Exit IP (what websites see after this instance)"
            helpText: "Check the public IPv4/IPv6 address and geolocation visible to websites through this instance."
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
                ActionButton { text: "Check now"; enabled: view.inst.running && (true); onClicked: App.checkExit(view.inst.id) }
                ActionButton { text: "API details…"; enabled: view.inst.running && (true); onClicked: App.checkWithApi(view.inst.id) }
            }
        }
        Card {
            title: "Routing (this instance only)"
            helpText: "Create routing rules that apply only to this instance; rules can send traffic direct, through the proxy, or block it."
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
            Flow {
                width: parent.width
                spacing: 8
                ActionButton { text: "Preset: v2rayN rules"; onClicked: view.rules = App.v2rayRules.slice() }
                ActionButton { text: "Clear rules"; onClicked: view.rules = [] }
                ActionButton { text: "Rules → JSON"; onClicked: ruleJson.text = JSON.stringify(view.rules, null, 2) }
                ActionButton { text: "JSON → Rules"; onClicked: { try { const r = JSON.parse(ruleJson.text); if (Array.isArray(r)) view.rules = r } catch (e) { App.infoRequested("Routing", "Invalid JSON: " + e.message) } } }
            }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 120; TextArea { id: ruleJson; font.family: "monospace"; placeholderText: "Raw routing rules (port, network, domain, ip, inboundTag, outboundTag)" } }
        }
        Card {
            title: "DNS (hosts and servers)"
            helpText: "Edit DNS servers and host overrides used by this instance."
                        Flow {
                width: parent.width
                spacing: 8
                ActionButton { text: "Preset: v2rayN DNS"; onClicked: dns.text = JSON.stringify(App.v2rayDns, null, 2) }
                ActionButton { text: "Preset: simple"; onClicked: dns.text = JSON.stringify({ servers: ["1.1.1.1", "8.8.8.8"] }, null, 2) }
            }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 180; TextArea { id: dns; font.family: "monospace" } }
        }
        Card {
            title: "Inbound, mux and system"
            helpText: "Configure inbound listener behavior, authentication, UDP, sniffing, multiplexing and system proxy integration."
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
            Flow {
                width: parent.width
                spacing: 8
                ActionButton { text: "Set as System Proxy"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(view.inst.socksPort, view.inst.httpPort)) }
                ActionButton { text: "System Proxy Off"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(0)) }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            ActionButton { text: "Edit Config File"; onClicked: App.activeView = "config" }
            ActionButton { text: "Cancel"; onClicked: view.load() }
            ActionButton { text: "Confirm changes"; variant: "primary"; onClicked: view.apply() }
        }
    }
}
