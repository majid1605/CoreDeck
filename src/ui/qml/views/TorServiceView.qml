import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "tor"
    spacing: 14
    readonly property var service: App.torServiceData
    property var options: ({})
    property var bridgeResults: []
    property var scanningBridgeLines: []
    property var scanHistory: []
    property string scanStatus: "Not scanned"
    property string identityStatus: ""
    property string transport: "obfs4"
    property string category: "Tested & Active"
    property string ipVersion: "IPv4"
    property var selectedTransports: ["obfs4", "webtunnel", "snowflake", "meek_lite", "conjure", "dnstt", "vanilla"]
    property var selectedBridgeLines: ({})
    property string bridgeStatusFilter: "All"
    property string bridgeSort: "Latency"

    function filteredBridgeResults() {
        let rows = bridgeResults.filter(r => {
            const transport = String(r.transport || "unknown").toLowerCase()
            const transportOk = selectedTransports.map(view.normalizedTransport).indexOf(view.normalizedTransport(transport)) >= 0
            const status = !r.tested ? "Untested" : (r.reachable ? "Working" : (String(r.status || "").toLowerCase().indexOf("timed out") >= 0 ? "Timeout" : "Failed"))
            return transportOk && (bridgeStatusFilter === "All" || status === bridgeStatusFilter)
        })
        rows.sort((a,b) => bridgeSort === "Latency"
            ? (a.reachable === b.reachable ? Number(a.latencyMs || 999999) - Number(b.latencyMs || 999999) : (a.reachable ? -1 : 1))
            : Number(b.testedAt || 0) - Number(a.testedAt || 0))
        return rows
    }
    function normalizedTransport(value) {
        const name = String(value || "").toLowerCase()
        if (name === "meek-azure") return "meek_lite"
        return name
    }
    function bridgeTransport(line) {
        let value = String(line || "").trim().replace(/^Bridge\s+/i, "")
        const first = (value.split(/\s+/)[0] || "vanilla").toLowerCase()
        return first.indexOf(":") >= 0 || first.startsWith("[") ? "vanilla" : normalizedTransport(first)
    }
    function selectedLines() { return Object.keys(selectedBridgeLines).filter(k => selectedBridgeLines[k]) }
    function addSelectedBridges() {
        const lines = selectedLines()
        if (!lines.length) return
        const merged = bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)
        lines.forEach(line => { if (merged.indexOf(line) < 0) merged.push(line) })
        bridgeInput.text = merged.join("\n")
        const next = Object.assign({}, options); next.bridges = merged; options = next; save()
    }
    function scanFilteredBridges() {
        if (selectedTransports.length === 0) {
            scanStatus = "Select at least one transport to scan."
            return
        }
        const merged = bridgeResults.map(r => r.line)
        bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length).forEach(line => {
            if (merged.indexOf(line) < 0) merged.push(line)
        })
        const lines = merged.filter(line => selectedTransports.map(view.normalizedTransport).indexOf(view.bridgeTransport(line)) >= 0)
        if (lines.length === 0) {
            scanStatus = "No bridge candidates match the selected transports. Fetch bridges or paste bridge lines first."
            return
        }
        bridgeResults = bridgeResults.map(r => lines.indexOf(r.line) >= 0
            ? Object.assign({}, r, { tested: false, reachable: false, latencyMs: null, status: "Not tested", testedAt: 0 })
            : r)
        selectedBridgeLines = ({})
        scanningBridgeLines = lines.slice()
        scanStatus = "Scanning " + lines.length + " bridges…"
        coreDeck.scanTorBridgesFromUi(lines.join("\n"))
    }

    function readOptions() {
        try { options = JSON.parse(service.options || "{}") } catch (e) { options = ({}) }
        bridgeInput.text = (options.bridges || []).join("\n")
        socksPortInput.text = String(service.socksPort || 9050)
        httpPortInput.text = String(service.httpPort || 9051)
        autoStartInput.checked = !!service.autoStart
        torExecutableInput.text = options.torExecutable || ""
        exitNodesInput.text = options.exitNodes || ""
        strictNodesInput.checked = !!options.strictNodes
        scanHistory = options.bridgeScanHistory || []
        bridgeResults = options.bridgeTestResults || []
        selectedBridgeLines = ({})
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
        next.torExecutable = torExecutableInput.text.trim()
        next.exitNodes = exitNodesInput.text.trim()
        next.strictNodes = strictNodesInput.checked
        options = next
        const ok = coreDeck.saveTorServiceSettingsFromUi(Number(socksPortInput.text), Number(httpPortInput.text),
            autoStartInput.checked, JSON.stringify(options))
        if (ok) App.revision++
    }
    function ensureService() {
        if (!service.enabled) {
            const id = App.createTorService()
            if (id) Qt.callLater(readOptions)
        }
    }
    FolderDialog {
        id: torBundleFolderDialog
        title: "Import Tor Expert Bundle"
        onAccepted: coreDeck.importTorBundleFromUi(selectedFolder)
    }

    onVisibleChanged: if (visible) Qt.callLater(readOptions)

    Connections {
        target: coreDeck
        function onTorBridgeResult(result) {
            const enriched = Object.assign({}, result, { tested: true, testedAt: Date.now(), testMethod: result.testMethod || (result.transport === "webtunnel" ? "TLS + WebSocket" : "TCP connect") })
            const next = view.bridgeResults.slice()
            const index = next.findIndex(r => r.line === enriched.line)
            if (index >= 0) next[index] = Object.assign({}, next[index], enriched)
            else next.push(enriched)
            view.bridgeResults = next
        }
        function onTorBridgeScanProgress(completed, total) { view.scanStatus = "Scanned " + completed + " / " + total }
        function onTorBridgeScanFinished(reachable, total, cancelled) {
            // Every submitted candidate must leave the Untested state when the run ends.
            // If the backend omitted a terminal event, expose that as a diagnostic row.
            const terminalAt = Date.now()
            const completedLines = view.scanningBridgeLines.slice()
            const nextResults = view.bridgeResults.slice()
            completedLines.forEach(line => {
                const index = nextResults.findIndex(r => r.line === line)
                if (index >= 0 && nextResults[index].tested) return
                const diagnostic = {
                    line: line,
                    transport: view.bridgeTransport(line),
                    host: "",
                    port: 0,
                    reachable: false,
                    tested: true,
                    latencyMs: null,
                    status: cancelled ? "Cancelled before probe completed" : "No result received from scanner",
                    testMethod: "Scanner diagnostic",
                    testedAt: terminalAt
                }
                if (index >= 0) nextResults[index] = Object.assign({}, nextResults[index], diagnostic)
                else nextResults.push(diagnostic)
            })
            view.bridgeResults = nextResults
            view.scanningBridgeLines = []
            const testedCount = completedLines.filter(line => {
                const result = view.bridgeResults.find(r => r.line === line)
                return !!(result && result.tested)
            }).length
            view.scanStatus = (cancelled ? "Cancelled · " : "Finished · ") + testedCount + " / " + total + " tested · " + reachable + " reachable (preflight)"
            const next = Object.assign({}, view.options)
            const history = (next.bridgeScanHistory || []).slice()
            history.push({ at: Date.now(), reachable: reachable, total: total })
            next.bridgeScanHistory = history.slice(-10)
            next.bridgeTestResults = view.bridgeResults
            next.bridges = bridgeInput.text.split("\n").map(x => x.trim()).filter(x => x.length)
            view.options = next
            view.scanHistory = next.bridgeScanHistory
            coreDeck.saveTorServiceSettingsFromUi(view.service.socksPort, view.service.httpPort, view.service.autoStart, JSON.stringify(next))
        }
        function onTorBridgeSourceProgress(status) { view.scanStatus = status }
        function onTorBridgeSourceFetched(lines, source, error) {
            if (lines.length) {
                view.bridgeResults = lines.map(line => ({
                    line: line,
                    transport: view.bridgeTransport(line),
                    host: "",
                    port: 0,
                    reachable: false,
                    tested: false,
                    latencyMs: null,
                    status: "Not tested",
                    source: source
                }))
                view.selectedBridgeLines = ({})
                view.selectedTransports = view.transport.toLowerCase() === "all"
                    ? ["obfs4", "webtunnel", "vanilla", "snowflake", "meek_lite", "conjure", "dnstt"]
                    : [view.normalizedTransport(view.transport)]
                view.scanStatus = "Loaded " + lines.length + " bridge candidates · starting reachability scan…"
                // Fetch is the first half of the old two-step flow. Automatically start the
                // actual probes so users never get stranded with a table full of "Untested".
                Qt.callLater(function() { view.scanFilteredBridges() })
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
        title: "Tor service settings"
        visible: view.service.enabled
        GridLayout {
            columns: 2
            Layout.fillWidth: true
            Label { text: "SOCKS proxy port"; color: Theme.textMain }
            TextField { id: socksPortInput; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "HTTP proxy port"; color: Theme.textMain }
            TextField { id: httpPortInput; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "Tor executable override"; color: Theme.textMain }
            TextField { id: torExecutableInput; Layout.fillWidth: true; placeholderText: "Use managed Core installation" }
            Label { text: "Exit nodes"; color: Theme.textMain }
            TextField { id: exitNodesInput; Layout.fillWidth: true; placeholderText: "{us},{de}" }
        }
        Switch { id: autoStartInput; text: "Start Tor automatically with CoreDeck" }
        Switch { id: strictNodesInput; text: "Strict exit-node selection" }
        RowLayout {
            ActionButton { text: "Save Tor settings"; variant: "primary"; onClicked: view.save() }
            ActionButton { text: "Import Tor folder"; onClicked: torBundleFolderDialog.open() }
            Label { text: "Stop Tor before changing proxy ports."; color: Theme.textMuted }
            ActionButton { text: "Manage cores & transports"; onClicked: App.activeView = "cores" }
        }
    }
    Card {
        Layout.fillWidth: true
        title: "Tor service"
        visible: !view.service.enabled
        Text { text: "Create the standalone Tor service first. Core and transport downloads are managed separately in Core."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
        ActionButton { text: "Create Tor service"; variant: "primary"; onClicked: view.ensureService() }
        ActionButton { text: "Import Tor folder"; onClicked: torBundleFolderDialog.open() }
        ActionButton { text: "Open Core manager"; onClicked: App.activeView = "cores" }
    }

    Card {
        Layout.fillWidth: true
        title: "Bridge sources and scanner"
        visible: view.service.enabled
        Text { text: "Bridge scans are reachability preflight checks. A successful Tor bootstrap is the actual connection test."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
        RowLayout {
            ComboBox { Layout.fillWidth: true; model: ["All", "obfs4", "snowflake", "webtunnel", "vanilla", "meek-azure", "conjure", "dnstt"]; currentIndex: model.indexOf(view.transport); onActivated: view.transport = currentText }
            ComboBox { Layout.fillWidth: true; model: ["Tested & Active", "Fresh (72h)", "Full Archive"]; currentIndex: model.indexOf(view.category); onActivated: view.category = currentText }
            ComboBox { Layout.preferredWidth: 90; model: ["IPv4", "IPv6"]; currentIndex: model.indexOf(view.ipVersion); onActivated: view.ipVersion = currentText }
        }
        RowLayout {
            ActionButton { text: "Fetch & scan bridges"; variant: "primary"; onClicked: { view.scanStatus = "Fetching bridge candidates…"; coreDeck.fetchTorBridgeSource(view.transport, view.category, view.ipVersion) } }
            ActionButton { text: "Cancel fetch"; onClicked: coreDeck.cancelTorBridgeSourceFetch() }
        }
        RowLayout {
            ActionButton { text: "Official bridge guide"; onClicked: Qt.openUrlExternally("https://support.torproject.org/little-t-tor/circumvention/using-bridges/") }
            ActionButton { text: "Manage Tor core & transports"; onClicked: App.activeView = "cores" }
        }
        Label { text: "Transport filter — select one or more technologies to scan"; color: Theme.textMuted }
        Flow {
            Layout.fillWidth: true
            spacing: 10
            Repeater {
                model: ["obfs4", "webtunnel", "snowflake", "meek_lite", "conjure", "dnstt", "vanilla"]
                delegate: CheckBox {
                    required property string modelData
                    text: modelData === "meek_lite" ? "meek_lite / meek-azure" : modelData
                    checked: view.selectedTransports.indexOf(view.normalizedTransport(modelData)) >= 0
                    onToggled: {
                        const next = view.selectedTransports.slice()
                        const key = view.normalizedTransport(modelData)
                        const index = next.indexOf(key)
                        if (checked && index < 0) next.push(key)
                        else if (!checked && index >= 0) next.splice(index, 1)
                        view.selectedTransports = next
                    }
                }
            }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 125
            TextArea { id: bridgeInput; font.family: "monospace"; wrapMode: TextEdit.NoWrap; placeholderText: "One Bridge line per row"; selectByMouse: true }
        }
        RowLayout {
            ActionButton { text: "Re-scan selected"; variant: "primary"; onClicked: view.scanFilteredBridges() }
            ActionButton { text: "Cancel scan"; onClicked: coreDeck.cancelTorBridgeScan() }
            ActionButton { text: "Copy"; onClicked: coreDeck.setClipboardTextFromUi(bridgeInput.text) }
            ActionButton { text: "Paste"; onClicked: bridgeInput.text = coreDeck.clipboardTextFromUi() }
            Text { text: view.scanStatus; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
        RowLayout {
            Label { text: "Results: " + view.filteredBridgeResults().length; color: Theme.textMuted }
            ComboBox { model: ["All", "Untested", "Working", "Failed", "Timeout"]; currentIndex: model.indexOf(view.bridgeStatusFilter); onActivated: view.bridgeStatusFilter = currentText }
            ComboBox { model: ["Latency", "Newest"]; currentIndex: model.indexOf(view.bridgeSort); onActivated: view.bridgeSort = currentText }
            ActionButton {
                text: "Select visible"
                onClicked: {
                    const next = Object.assign({}, view.selectedBridgeLines)
                    view.filteredBridgeResults().forEach(r => next[r.line] = true)
                    view.selectedBridgeLines = next
                }
            }
            ActionButton { text: "Clear selection"; onClicked: view.selectedBridgeLines = ({}) }
            ActionButton { text: "Add selected (" + view.selectedLines().length + ")"; variant: "primary"; enabled: view.selectedLines().length > 0; onClicked: view.addSelectedBridges() }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 5
            columnSpacing: 12
            Label { text: "Select"; font.bold: true }
            Label { text: "Technology"; font.bold: true }
            Label { text: "Bridge endpoint"; font.bold: true; Layout.fillWidth: true }
            Label { text: "Latency"; font.bold: true }
            Label { text: "Last test"; font.bold: true }
            Repeater {
                model: view.filteredBridgeResults()
                delegate: RowLayout {
                    required property var modelData
                    Layout.columnSpan: 5
                    Layout.fillWidth: true
                    CheckBox {
                        checked: !!view.selectedBridgeLines[modelData.line]
                        onToggled: {
                            const next = Object.assign({}, view.selectedBridgeLines)
                            if (checked) next[modelData.line] = true
                            else delete next[modelData.line]
                            view.selectedBridgeLines = next
                        }
                    }
                    Label { text: modelData.transport || "unknown"; Layout.preferredWidth: 105; color: Theme.textMain }
                    Label { text: modelData.host ? modelData.host + ":" + modelData.port : modelData.line; Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textMuted }
                    Label { text: modelData.reachable ? Number(modelData.latencyMs) + " ms" : "N/A"; Layout.preferredWidth: 75; color: modelData.reachable ? Theme.success : Theme.warning }
                    Label { text: (modelData.tested ? (modelData.status || "Tested") + " · " + (modelData.testMethod || "probe") + " · " + Qt.formatDateTime(new Date(modelData.testedAt), "HH:mm:ss") : "Untested"); Layout.preferredWidth: 205; color: Theme.textMuted; elide: Text.ElideRight }
                }
            }
        }
        RowLayout {
            ActionButton {
                text: "Use fastest working bridges"
                enabled: view.bridgeResults.some(r => r.reachable)
                onClicked: {
                    const sorted = view.bridgeResults.filter(r => r.reachable).sort((a,b) => Number(a.latencyMs || 0) - Number(b.latencyMs || 0))
                    bridgeInput.text = sorted.map(r => r.line).join("\n")
                }
            }
            ActionButton { text: "Clear list"; onClicked: { bridgeInput.text = ""; view.bridgeResults = []; view.selectedBridgeLines = ({}) } }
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
