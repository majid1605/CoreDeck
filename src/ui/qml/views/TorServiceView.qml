import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "tor"
    spacing: 14
    readonly property var service: App.torServiceData
    property var options: ({})
    property var bridgeResults: []
    property var scanHistory: []
    property string scanStatus: "Not scanned"
    property string identityStatus: ""
    property string transport: "obfs4"
    property string category: "Tested & Active"
    property string ipVersion: "IPv4"

    function readOptions() {
        try { options = JSON.parse(service.options || "{}") } catch (e) { options = ({}) }
        bridgeInput.text = (options.bridges || []).join("\n")
        scanHistory = options.bridgeScanHistory || []
        socks.text = String(service.socksPort || 0)
        http.text = String(service.httpPort || 0)
        autoStart.checked = !!service.autoStart
        bridgeResults = []
        scanStatus = "Ready"
    }
    function setOption(key, value) {
        const next = Object.assign({}, options)
        next[key] = value
        options = next
    }
    function save() {
        const next = Object.assign({}, options)
        next.bridges = bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)
        options = next
        const ok = coreDeck.saveTorServiceSettingsFromUi(Number(socks.text), Number(http.text), autoStart.checked, JSON.stringify(options))
        if (ok) App.revision++
    }
    function ensureService() {
        if (!service.enabled) {
            const id = App.createTorService()
            if (id) Qt.callLater(readOptions)
        }
    }
    onVisibleChanged: if (visible) Qt.callLater(readOptions)
    onServiceChanged: if (visible) Qt.callLater(readOptions)

    Connections {
        target: coreDeck
        function onTorBridgeResult(result) { view.bridgeResults = view.bridgeResults.concat([result]) }
        function onTorBridgeScanProgress(completed, total) { view.scanStatus = "Scanned " + completed + " / " + total }
        function onTorBridgeScanFinished(reachable, total, cancelled) {
            view.scanStatus = (cancelled ? "Cancelled · " : "Finished · ") + reachable + " / " + total + " reachable (preflight)"
            const next = Object.assign({}, view.options)
            const history = (next.bridgeScanHistory || []).slice()
            history.push({ at: Date.now(), reachable: reachable, total: total })
            next.bridgeScanHistory = history.slice(-10)
            next.bridges = bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)
            view.options = next
            view.scanHistory = next.bridgeScanHistory
            coreDeck.saveTorServiceSettingsFromUi(view.service.socksPort, view.service.httpPort, view.service.autoStart, JSON.stringify(next))
        }
        function onTorBridgeSourceProgress(status) { view.scanStatus = status }
        function onTorBridgeSourceFetched(lines, source, error) {
            if (lines.length) {
                bridgeInput.text = lines.join("\n")
                view.scanStatus = "Loaded " + lines.length + " bridges · " + source + (error ? " · " + error : "")
            } else view.scanStatus = error || "No bridge lines received"
        }
        function onTorIdentityFinished(instanceId, success, message) {
            if (instanceId === view.service.id) view.identityStatus = message
        }
        function onTorSmartConnectFinished(instanceId, success, message) {
            if (instanceId !== view.service.id) return
            view.identityStatus = message
            if (success) Qt.callLater(view.readOptions)
        }
    }

    RowLayout {
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            Text { text: "Tor Service"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
            Text { text: "A standalone Tor proxy service. It is not an Instance and can be selected as a SOCKS upstream in any Profile or Chain."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
        }
        ActionButton { visible: !view.service.enabled; text: "Enable Tor"; variant: "primary"; onClicked: view.ensureService() }
        ActionButton { visible: view.service.enabled; text: view.service.running ? "■ Stop" : "▶ Start"; variant: "primary"; onClicked: view.service.running ? App.stopTorService() : App.startTorService() }
        ActionButton { visible: view.service.enabled; text: "New Identity"; enabled: view.service.running && view.service.torBootstrapped; onClicked: { view.identityStatus = "Requesting new identity…"; coreDeck.requestTorNewIdentityFromUi(view.service.id) } }
    }

    Card {
        Layout.fillWidth: true
        title: "Connection status"
        visible: view.service.enabled
        RowLayout {
            Text {
                text: !view.service.running ? "Stopped" : (view.service.torBootstrapped ? "Connected · 100%" : "Bootstrapping · " + view.service.torBootstrapPercent + "%")
                color: view.service.torBootstrapped ? Theme.success : Theme.warning
                font.bold: true
                Layout.fillWidth: true
            }
            Text { text: "SOCKS 127.0.0.1:" + view.service.socksPort; color: Theme.textMain; font.family: "monospace" }
            Text { text: "HTTP 127.0.0.1:" + view.service.httpPort; color: Theme.textMain; font.family: "monospace" }
        }
        ProgressBar { Layout.fillWidth: true; from: 0; to: 100; value: view.service.torBootstrapPercent; visible: view.service.running }
        RowLayout {
            Text { text: "Exit IP"; color: Theme.textMuted }
            Text {
                Layout.fillWidth: true
                text: App.exitInfo[view.service.id] && App.exitInfo[view.service.id].v4
                    ? App.exitInfo[view.service.id].v4 + " · " + (App.exitInfo[view.service.id].country || App.exitInfo[view.service.id].code || "Unknown")
                    : "Not checked"
                color: Theme.textMain
            }
            ActionButton { text: "Check exit IP"; enabled: view.service.running && view.service.torBootstrapped; onClicked: App.checkExit(view.service.id) }
        }
        RowLayout {
            Text { text: "Traffic"; color: Theme.textMuted }
            Text { text: "↓ " + App.gb(view.service.down) + "   ↑ " + App.gb(view.service.up); color: Theme.textMain; Layout.fillWidth: true }
            Text { text: view.identityStatus; color: Theme.textMuted; wrapMode: Text.Wrap }
        }
        ActionButton {
            text: "Smart Connect"
            enabled: view.service.enabled && (view.bridgeResults.some(r => r.reachable) || bridgeInput.text.trim().length > 0)
            onClicked: {
                const reachable = view.bridgeResults.filter(r => r.reachable)
                    .sort((a,b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0)).map(r => r.line)
                const candidates = reachable.length ? reachable : bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)
                view.identityStatus = "Trying bridge candidates…"
                coreDeck.smartConnectTorFromUi(view.service.id, candidates)
            }
        }
    }

    Card {
        Layout.fillWidth: true
        title: "Tor settings"
        visible: view.service.enabled
        GridLayout {
            columns: 2
            Label { text: "SOCKS port" }
            TextField { id: socks; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "HTTP port" }
            TextField { id: http; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "Tor executable" }
            TextField { Layout.fillWidth: true; placeholderText: "Auto-detect from PATH"; text: view.options.torExecutable || ""; onTextEdited: view.setOption("torExecutable", text) }
            Label { text: "Exit nodes" }
            TextField { Layout.fillWidth: true; placeholderText: "{us},{de}"; text: view.options.exitNodes || ""; onTextEdited: view.setOption("exitNodes", text) }
            Label { text: "Transport binaries" }
            ColumnLayout {
                Layout.fillWidth: true
                Repeater {
                    model: ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
                    delegate: RowLayout {
                        required property string modelData
                        Label { text: modelData; Layout.preferredWidth: 100 }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: "Auto-detect or enter executable path"
                            text: (view.options.transportPlugins || ({}))[modelData] || ""
                            onTextEdited: {
                                const map = Object.assign({}, view.options.transportPlugins || ({}))
                                map[modelData] = text
                                view.setOption("transportPlugins", map)
                            }
                        }
                    }
                }
            }
        }
        Switch { id: autoStart; text: "Start Tor automatically with CoreDeck" }
        Switch { text: "Strict exit-node selection"; checked: !!view.options.strictNodes; onToggled: view.setOption("strictNodes", checked) }
        RowLayout {
            ActionButton { text: "Save settings"; variant: "primary"; onClicked: view.save() }
            Text { text: "Stop Tor before changing its proxy ports."; color: Theme.textDim }
        }
    }

    Card {
        Layout.fillWidth: true
        title: "Bridge sources and scanner"
        visible: view.service.enabled
        Text { text: "Bridge scans are reachability preflight checks. A successful Tor bootstrap is the actual connection test."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
        RowLayout {
            ComboBox { Layout.fillWidth: true; model: ["obfs4", "snowflake", "webtunnel", "vanilla", "meek-azure", "conjure", "dnstt"]; currentIndex: model.indexOf(view.transport); onActivated: view.transport = currentText }
            ComboBox { Layout.fillWidth: true; model: ["Tested & Active", "Fresh (72h)", "Full Archive"]; currentIndex: model.indexOf(view.category); onActivated: view.category = currentText }
            ComboBox { Layout.preferredWidth: 90; model: ["IPv4", "IPv6"]; currentIndex: model.indexOf(view.ipVersion); onActivated: view.ipVersion = currentText }
        }
        RowLayout {
            ActionButton { text: "Fetch bridges"; onClicked: { view.scanStatus = "Fetching…"; coreDeck.fetchTorBridgeSource(view.transport, view.category, view.ipVersion) } }
            ActionButton { text: "Cancel fetch"; onClicked: coreDeck.cancelTorBridgeSourceFetch() }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 160
            TextArea { id: bridgeInput; font.family: "monospace"; wrapMode: TextEdit.NoWrap; placeholderText: "One Bridge line per row" }
        }
        RowLayout {
            ActionButton { text: "Scan bridges"; onClicked: { view.bridgeResults = []; view.scanStatus = "Scanning…"; coreDeck.scanTorBridges(bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)) } }
            ActionButton { text: "Cancel scan"; onClicked: coreDeck.cancelTorBridgeScan() }
            ActionButton { text: "Copy"; onClicked: coreDeck.setClipboardTextFromUi(bridgeInput.text) }
            ActionButton { text: "Paste"; onClicked: bridgeInput.text = coreDeck.clipboardTextFromUi() }
            Text { text: view.scanStatus; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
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
            ActionButton {
                text: "Use reachable bridges"
                enabled: view.bridgeResults.some(r => r.reachable)
                onClicked: {
                    const sorted = view.bridgeResults.filter(r => r.reachable).sort((a,b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0))
                    bridgeInput.text = sorted.map(r => r.line).join("\n")
                }
            }
            ActionButton { text: "Clear"; onClicked: bridgeInput.text = "" }
            Text { text: "Saved scans: " + view.scanHistory.length; color: Theme.textMuted }
        }
    }

    Card {
        Layout.fillWidth: true
        title: "Tor logs"
        visible: view.service.enabled
        TextArea {
            Layout.fillWidth: true
            Layout.preferredHeight: 180
            readOnly: true
            wrapMode: TextEdit.Wrap
            text: { App.logTick; App.revision; view.service.id ? coreDeck.getInstanceLogsFromUi(view.service.id, 120) : "" }
            color: Theme.textMain
            font.family: "monospace"
        }
    }
    Item { Layout.fillHeight: true }
}
