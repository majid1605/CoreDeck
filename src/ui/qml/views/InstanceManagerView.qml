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
    property bool autoSelecting: false
    property string autoSelectingInstanceId: ""
    property string autoSelectionStatus: ""
    property bool autoSelectionCancelling: false
    property bool networkChanged: false
    property string bridgeSourceTransport: "obfs4"
    property string bridgeSourceCategory: "Tested & Active"
    property string bridgeSourceIpVersion: "IPv4"
    FileDialog {
        id: concordProfilePicker
        title: qsTr("Import Clash YAML profile")
        nameFilters: ["YAML profiles (*.yaml *.yml)", "All files (*)"]
        fileMode: FileDialog.OpenFile
        onAccepted: coreDeck.importConcordProfileFromUi(view.inst.id, selectedFile)
    }
    function o(k, d) { return opt[k] === undefined ? d : opt[k] }
    function put(k, v) { const n = Object.assign({}, opt); n[k] = v; opt = n }
    readonly property var servers: visible && App.profilesData[profileId] ? App.profilesData[profileId].servers : []
    readonly property var server: servers.find(s => s.id === serverId)

    // Settings remain a draft until the user confirms or cancels.
    function load() {
        const i = App.getActiveInstance()
        if (!i.id) return
        profileId = i.profileId; serverId = i.activeServerId; coreName = i.core === "Concord" ? "Concord" : (i.core === "Xray" ? "Xray" : (i.core === "sing-box" ? "sing-box" : "External"))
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
        const selectedCore = coreName === "Xray" ? "xray" : (coreName === "Concord" ? "concord" : "singbox")
        if (!coreDeck.saveRoutingFromUi(i.id, JSON.stringify(rules), dns.text)) return
        if (!coreDeck.saveOptionsFromUi(i.id, JSON.stringify(opt))) return
        if (!coreDeck.saveInstanceSettingsAndServerFromUi(i.id, name.text.trim(), profileId,
                selectedCore, requestedSocks, requestedHttp, level.currentIndex,
                auto_.checked, serverId, i.running))
            return
        App.revision++
    }
    Connections {
        target: coreDeck
        function onNetworkFingerprintChanged(fingerprint) {
            view.networkChanged = true
        }
        function onAutoSelectionProgress(instanceId, completed, total, serverName) {
            view.autoSelecting = true
            view.autoSelectionCancelling = false
            view.autoSelectingInstanceId = instanceId
            view.autoSelectionStatus = qsTr("Testing %1/%2: %3").arg(completed).arg(total).arg(serverName)
        }
        function onAutoSelectionFinished(instanceId, success, message, selectedServerId) {
            if (instanceId !== view.autoSelectingInstanceId) return
            view.autoSelecting = false
            view.autoSelectionCancelling = false
            view.autoSelectingInstanceId = ""
            view.autoSelectionStatus = ""
            if (view.inst.id === instanceId && success) {
                view.serverId = selectedServerId
                view.networkChanged = false
                App.revision++
            }
            App.infoRequested(qsTr("Automatic server selection"), message)
        }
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
        title: qsTr("Instance color")
        property string targetInstanceId: ""
        onAccepted: {
            if (!targetInstanceId) return
            fileReader.setValue("instanceColor." + targetInstanceId, selectedColor.toString().toUpperCase())
            App.revision++
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Text { text: qsTr("Instances"); color: Theme.textMain; font.pixelSize: 22; font.bold: true; Layout.fillWidth: true }
        ActionButton { text: "+ Add Instance"; variant: "primary"; onClicked: App.newInstanceRequested() }
    }

    GridLayout {
        id: instancePickerGrid
        Layout.fillWidth: true
        columns: Math.max(1, Math.min(5, Math.floor((width + 10) / 190)))
        columnSpacing: 10
        rowSpacing: 10
        Repeater {
            model: App.instancesData
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 180
                Layout.minimumWidth: 130
                Layout.preferredHeight: 82
                radius: 9
                color: App.activeInstanceId === modelData.id ? Theme.bgElevated : Theme.bgSurface
                border.width: App.activeInstanceId === modelData.id ? 2 : 1
                border.color: App.activeInstanceId === modelData.id ? Theme.primary
                    : (modelData.dashboardColor.length > 0 ? modelData.dashboardColor : Theme.border)
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: Theme.textMain
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            width: 7; height: 7; radius: 4
                            color: modelData.running ? Theme.success : Theme.textDim
                        }
                    }
                    Text {
                        text: modelData.core + "  ·  :" + modelData.socksPort
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                    Text {
                        visible: modelData.warpEnabled === true
                        text: qsTr("WARP")
                        color: "#67c1f5"
                        font.pixelSize: 10
                    }
                    Text {
                        text: modelData.running ? qsTr("Running") : qsTr("Stopped")
                        color: modelData.running ? Theme.success : Theme.textDim
                        font.pixelSize: 10
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: App.selectInstance(modelData.id)
                }
                Button {
                    z: 2
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 5
                    width: 25
                    height: 25
                    text: "●"
                    padding: 0
                    background: Rectangle { color: "transparent"; radius: 12 }
                    contentItem: Text {
                        text: "●"
                        color: modelData.dashboardColor.length > 0 ? modelData.dashboardColor : Theme.textDim
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 13
                    }
                    onClicked: {
                        instanceColorDialog.targetInstanceId = modelData.id
                        instanceColorDialog.selectedColor = modelData.dashboardColor || "#3B82F6"
                        instanceColorDialog.open()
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
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { text: view.inst.name + (view.inst.running ? "  •  Running" : "  •  Stopped"); color: view.inst.running ? Theme.success : Theme.textMain; font.bold: true; font.pixelSize: 16; width: Math.min(250, parent.width); verticalAlignment: Text.AlignVCenter }
                ActionButton { width: 90; text: view.inst.running ? "■ Stop" : "▶ Start"; onClicked: App.toggleInstance(view.inst.id) }
                ActionButton { width: 100; text: "↻ Restart"; onClicked: App.restartInstance(view.inst.id) }
                ActionButton { width: 85; text: "Delete"; variant: "danger"; onClicked: App.deleteInstance(view.inst.id) }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                implicitHeight: warpRow.implicitHeight + 16
                radius: 8
                color: view.inst.warpEnabled ? Qt.rgba(0.18, 0.55, 0.9, 0.12) : Theme.bgCanvas
                border.color: view.inst.warpEnabled ? Qt.rgba(0.2, 0.6, 0.95, 0.45) : Theme.border
                border.width: 1

                RowLayout {
                    id: warpRow
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8
                    Text { text: "Cloudflare"; font.pixelSize: 14; color: view.inst.warpEnabled ? "#67c1f5" : Theme.textDim }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { text: qsTr("Cloudflare WARP"); color: Theme.textMain; font.pixelSize: 12; font.bold: true }
                        Text {
                            Layout.fillWidth: true
                            text: view.inst.warpEnabled
                                ? qsTr("On — every outbound dials through the managed WARP identity first.")
                                : qsTr("Off — this Instance connects directly to its selected server.")
                            color: Theme.textDim
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                        }
                    }
                    ActionButton {
                        text: view.inst.warpEnabled ? qsTr("Disable WARP") : qsTr("Enable WARP")
                        variant: view.inst.warpEnabled ? "secondary" : "primary"
                        enabled: !!view.inst.id && view.inst.core !== "tor" && view.inst.core !== "concord" && !App.isBusy(view.inst.id)
                        onClicked: App.setInstanceWarp(view.inst.id, !view.inst.warpEnabled)
                    }
                }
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
                Label { text: "Profile"; visible: view.coreName !== "Concord" }
                ComboBox {
                    visible: view.coreName !== "Concord"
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
                        model: ["Xray", "sing-box", "Concord"]
                        delegate: ActionButton {
                            required property string modelData
                            Layout.fillWidth: true
                            text: modelData
                            variant: view.coreName === modelData ? "primary" : "secondary"
                            onClicked: {
                                view.coreName = modelData
                                if (modelData === "Concord") { view.profileId = ""; view.serverId = "" }
                            }
                        }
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
            visible: view.coreName === "Concord"
            title: "Concord · Clash profile"
            helpText: "Concord uses its native Clash YAML format. Import a Clash profile or exported subscription; the selected Concord executable validates it before launch."
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Import or replace the Clash YAML profile used by this Instance. CoreDeck keeps the original profile content and validates it with Concord before launch.")
            }
            ActionButton {
                text: qsTr("Import Clash YAML")
                variant: "primary"
                onClicked: concordProfilePicker.open()
            }
        }
        Card {
            id: connCard
            visible: view.coreName !== "Concord"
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
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ActionButton {
                    text: view.autoSelecting && view.autoSelectingInstanceId === view.inst.id
                        ? (view.autoSelectionCancelling ? qsTr("Cancelling…") : qsTr("Cancel Auto Select"))
                        : qsTr("Auto Select Best")
                    enabled: !!view.inst.id && !view.inst.running &&
                        (!view.autoSelecting || (view.autoSelectingInstanceId === view.inst.id && !view.autoSelectionCancelling))
                    tooltip: qsTr("Actively test all compatible servers (up to the configured safety limit) through this Instance's selected Core, then choose the best verified tunnel. Cancel stops scheduling new probes.")
                    onClicked: {
                        if (view.autoSelecting && view.autoSelectingInstanceId === view.inst.id) {
                            view.autoSelectionCancelling = true
                            coreDeck.cancelAutoSelectBestServerForInstanceFromUi(view.inst.id)
                            return
                        }
                        const selected = coreDeck.autoSelectBestServerForInstanceFromUi(view.inst.id)
                        if (selected) { view.serverId = selected; App.revision++ }
                    }
                }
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
            Text {
                visible: view.networkChanged
                color: Theme.warning
                text: qsTr("Network changed. Re-run Auto Select to verify this route on the new network.")
                wrapMode: Text.Wrap
                Layout.fillWidth: true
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
            visible: view.coreName !== "Concord"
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
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ActionButton { text: "Preset: v2rayN rules"; onClicked: view.rules = App.v2rayRules.slice() }
                ActionButton { text: "Clear rules"; onClicked: view.rules = [] }
                ActionButton { text: "Rules → JSON"; onClicked: ruleJson.text = JSON.stringify(view.rules, null, 2) }
                ActionButton { text: "JSON → Rules"; onClicked: { try { const r = JSON.parse(ruleJson.text); if (Array.isArray(r)) view.rules = r } catch (e) { App.infoRequested("Routing", "Invalid JSON: " + e.message) } } }
            }
            TextArea {
                id: ruleJson
                Layout.fillWidth: true
                Layout.preferredHeight: 120
                font.family: "monospace"
                wrapMode: TextEdit.NoWrap
                placeholderText: "Raw routing rules (port, network, domain, ip, inboundTag, outboundTag)"
                background: Rectangle { color: Theme.bgConsole; border.color: Theme.border; radius: 6 }
                color: Theme.textMain
            }
        }
        Card {
            visible: view.coreName !== "Concord"
            title: "DNS (hosts and servers)"
            helpText: "Structured DNS policy: UDP/TCP/DoT/DoH, resolver selection and cache strategy. sing-box hostname endpoints require an explicit bootstrap addressResolver. Unsupported core-specific fields are rejected, not silently dropped."
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ActionButton { text: "Preset: v2rayN DNS"; onClicked: dns.text = JSON.stringify(App.v2rayDns, null, 2) }
                    ActionButton { text: "Preset: simple"; onClicked: dns.text = JSON.stringify({ servers: ["1.1.1.1", "8.8.8.8"] }, null, 2) }
                    ActionButton {
                        visible: view.coreName === "sing-box"
                        text: "Preset: DoH + bootstrap"
                        onClicked: dns.text = JSON.stringify({
                            strategy: "prefer_ipv4",
                            final: "cloudflare",
                            servers: [
                                { tag: "bootstrap", address: "udp://1.1.1.1:53", detour: "direct" },
                                { tag: "cloudflare", address: "https://cloudflare-dns.com/dns-query", addressResolver: "bootstrap", detour: "proxy" }
                            ]
                        }, null, 2)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: "Schema and core compatibility: docs/networking/DNS_POLICY.md"
                }
            }
            TextArea {
                id: dns
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                font.family: "monospace"
                wrapMode: TextEdit.NoWrap
                background: Rectangle { color: Theme.bgConsole; border.color: Theme.border; radius: 6 }
                color: Theme.textMain
            }
        }
        Card {
            visible: view.coreName === "Xray" || view.coreName === "sing-box"
            title: qsTr("Traffic Obfuscation / Anti-DPI")
            helpText: qsTr("Fragment TLS handshakes or early TCP writes to alter traffic framing. DPI is a network inspection technique, not a core toggle. Settings apply only to this instance.")
            Switch {
                text: qsTr("Enable traffic fragmentation")
                checked: view.o("fragmentEnabled", false)
                onToggled: view.put("fragmentEnabled", checked)
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: view.coreName === "Xray"
                    ? qsTr("Xray uses FinalMask TCP fragmentation. Requires an Xray build with FinalMask support.")
                    : qsTr("sing-box 1.15+ uses TLS fragmentation. It applies to TLS over TCP, not QUIC outbounds such as Hysteria2 or TUIC.")
            }
            RowLayout {
                visible: view.o("fragmentEnabled", false) && view.coreName === "Xray"
                Layout.fillWidth: true
                Label { text: qsTr("Packets"); color: Theme.textMuted }
                ComboBox {
                    Layout.fillWidth: true
                    model: ["tlshello", "1-3"]
                    currentIndex: model.indexOf(view.o("fragmentPackets", "tlshello"))
                    onActivated: view.put("fragmentPackets", currentText)
                }
            }
            GridLayout {
                visible: view.o("fragmentEnabled", false) && view.coreName === "Xray"
                Layout.fillWidth: true
                columns: view.width < 720 ? 1 : 2
                Label { text: qsTr("Fragment lengths (bytes)"); color: Theme.textMuted }
                TextField {
                    Layout.fillWidth: true
                    text: view.o("fragmentLengths", "3-5,6-8,10-20")
                    placeholderText: "3-5,6-8,10-20"
                    onTextEdited: view.put("fragmentLengths", text)
                }
                Label { text: qsTr("Delays (ms)"); color: Theme.textMuted }
                TextField {
                    Layout.fillWidth: true
                    text: view.o("fragmentDelays", "10-20")
                    placeholderText: "10-20"
                    onTextEdited: view.put("fragmentDelays", text)
                }
                Label { text: qsTr("Maximum splits"); color: Theme.textMuted }
                TextField {
                    Layout.fillWidth: true
                    text: view.o("fragmentMaxSplit", "3-6")
                    placeholderText: "3-6"
                    onTextEdited: view.put("fragmentMaxSplit", text)
                }
            }
            RowLayout {
                visible: view.o("fragmentEnabled", false) && view.coreName === "sing-box"
                Layout.fillWidth: true
                Label { text: qsTr("TLS fragment mode"); color: Theme.textMuted }
                ComboBox {
                    Layout.fillWidth: true
                    model: ["record", "segment", "disorder"]
                    currentIndex: model.indexOf(view.o("fragmentMode", "record"))
                    onActivated: view.put("fragmentMode", currentText)
                }
            }
            RowLayout {
                visible: view.o("fragmentEnabled", false) && view.coreName === "sing-box" && view.o("fragmentMode", "record") === "segment"
                Layout.fillWidth: true
                Label { text: qsTr("Fallback delay"); color: Theme.textMuted }
                TextField {
                    Layout.fillWidth: true
                    text: view.o("fragmentFallbackDelay", "500ms")
                    placeholderText: "500ms"
                    onTextEdited: view.put("fragmentFallbackDelay", text)
                }
            }
            RowLayout {
                visible: view.o("fragmentEnabled", false)
                Layout.fillWidth: true
                ActionButton {
                    text: qsTr("Conservative preset")
                    onClicked: {
                        view.put("fragmentPackets", "tlshello")
                        view.put("fragmentLengths", "3-5,6-8,10-20")
                        view.put("fragmentDelays", "10-20")
                        view.put("fragmentMaxSplit", "3-6")
                        view.put("fragmentMode", "record")
                        view.put("fragmentFallbackDelay", "500ms")
                    }
                }
            }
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
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ActionButton { text: "Set as System Proxy"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(view.inst.socksPort, view.inst.httpPort)) }
                ActionButton { text: "System Proxy Off"; onClicked: App.infoRequested("System proxy", fileReader.setSystemProxy(0)) }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ActionButton { text: "Edit Config File"; onClicked: App.activeView = "config" }
            ActionButton { text: "Cancel"; onClicked: view.load() }
            ActionButton { text: "Confirm changes"; variant: "primary"; onClicked: view.apply() }
        }
    }
}
