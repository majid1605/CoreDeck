import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "cores"
    spacing: 12
    property int pick: 0
    property var torOptions: ({})
    readonly property var status: { App.revision; return coreDeck.getCoreStatusFromUi() }
    readonly property var torService: App.torServiceData

    function loadTorOptions() {
        try { torOptions = JSON.parse(torService.options || "{}") }
        catch (e) { torOptions = ({}) }
        torSocks.text = String(torService.socksPort || 9050)
        torHttp.text = String(torService.httpPort || 9051)
        torAutoStart.checked = !!torService.autoStart
        torExecutable.text = torOptions.torExecutable || ""
        exitNodes.text = torOptions.exitNodes || ""
        strictNodes.checked = !!torOptions.strictNodes
    }
    function setTransportPath(name, value) {
        const next = Object.assign({}, torOptions)
        const paths = Object.assign({}, next.transportPlugins || ({}))
        paths[name] = value
        next.transportPlugins = paths
        torOptions = next
    }
    function saveTorSettings() {
        const next = Object.assign({}, torOptions)
        next.torExecutable = torExecutable.text.trim()
        next.exitNodes = exitNodes.text.trim()
        next.strictNodes = strictNodes.checked
        const ok = coreDeck.saveTorCoreSettingsFromUi(Number(torSocks.text), Number(torHttp.text),
            torAutoStart.checked, JSON.stringify(next))
        if (ok) App.revision++
    }

    FileDialog {
        id: binaryPicker
        title: "Choose core executable"
        fileMode: FileDialog.OpenFile
        onAccepted: coreDeck.setCustomCorePathFromUi(view.pick, selectedFile)
    }
    Component.onCompleted: Qt.callLater(loadTorOptions)
    onVisibleChanged: if (visible) Qt.callLater(loadTorOptions)

    Label { text: "Core & Dependency Manager"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
    Label {
        text: "All engines, Tor runtime files, pluggable transports and executable paths are managed here. Runtime data is stored in CoreDeck's data directory."
        color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
    }

    Card {
        Layout.fillWidth: true
        title: "Tunnel cores"
        Repeater {
            model: [
                { name: "Xray", type: 0, ok: view.status.xrayInstalled, path: view.status.xrayPath,
                  releaseUrl: "https://github.com/XTLS/Xray-core/releases/latest" },
                { name: "sing-box", type: 1, ok: view.status.singBoxInstalled, path: view.status.singBoxPath,
                  releaseUrl: "https://github.com/SagerNet/sing-box/releases/latest" }
            ]
            delegate: RowLayout {
                required property var modelData
                CoreBadge { coreName: modelData.name; Layout.preferredWidth: 90 }
                Label {
                    Layout.fillWidth: true; elide: Text.ElideMiddle
                    text: modelData.ok ? modelData.path : "Not installed"
                    color: modelData.ok ? Theme.success : Theme.warning
                }
                ActionButton { text: "Install / Update"; variant: "primary"; onClicked: coreDeck.installCoreFromUi(modelData.type) }
                ActionButton { text: "Manual download"; onClicked: Qt.openUrlExternally(modelData.releaseUrl) }
                ActionButton { text: "Choose"; onClicked: { view.pick = modelData.type; binaryPicker.open() } }
            }
        }
    }

    Card {
        Layout.fillWidth: true
        title: "Tor runtime and pluggable transports"
        RowLayout {
            CoreBadge { coreName: "Tor"; Layout.preferredWidth: 90 }
            Label {
                Layout.fillWidth: true; elide: Text.ElideMiddle
                text: view.status.torInstalled ? view.status.torPath : "Not installed"
                color: view.status.torInstalled ? Theme.success : Theme.warning
            }
            ActionButton { text: "Download / Repair Tor + transports"; variant: "primary"; onClicked: coreDeck.installCoreFromUi(2) }
            ActionButton {
                text: "Manual download"
                onClicked: Qt.openUrlExternally("https://dist.torproject.org/torbrowser/16.0.4/tor-expert-bundle-linux-x86_64-16.0.4.tar.gz")
            }
            ActionButton { text: "Choose"; onClicked: { view.pick = 2; binaryPicker.open() } }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            text: "Download / Repair fetches one verified official Tor Expert Bundle. It installs the Tor executable, matching libevent/OpenSSL libraries, GeoIP data and every bundled pluggable transport (obfs4, Snowflake, WebTunnel, meek, Conjure and dnstt where supplied). If Qt TLS is closed by a CDN or proxy, CoreDeck retries with curl; install curl if the fallback is unavailable."
            color: Theme.textMuted
        }
        Label { text: "Transport executables"; color: Theme.textMain; font.bold: true }
        Repeater {
            model: ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
            delegate: RowLayout {
                required property string modelData
                Label { text: modelData; Layout.preferredWidth: 110; color: Theme.textMain }
                Label {
                    Layout.preferredWidth: 190
                    text: (view.status.torTransports || ({}))[modelData]
                        ? "Installed · managed bundle" : "Not found in managed bundle"
                    color: (view.status.torTransports || ({}))[modelData] ? Theme.success : Theme.warning
                }
                TextField {
                    Layout.fillWidth: true
                    placeholderText: "Custom executable path (optional)"
                    text: (view.torOptions.transportPlugins || ({}))[modelData] || ""
                    onTextEdited: view.setTransportPath(modelData, text)
                }
            }
        }
        Label {
            text: "Custom paths override the managed bundle. The transport files are installed under cores/tor/transports."
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
    }

    Card {
        Layout.fillWidth: true
        title: "Tor service configuration"
        visible: view.torService.enabled
        GridLayout {
            columns: 2
            Layout.fillWidth: true
            Label { text: "SOCKS port" }
            TextField { id: torSocks; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "HTTP port" }
            TextField { id: torHttp; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly }
            Label { text: "Tor executable override" }
            TextField { id: torExecutable; Layout.fillWidth: true; placeholderText: "Use managed Tor core" }
            Label { text: "Exit nodes" }
            TextField { id: exitNodes; Layout.fillWidth: true; placeholderText: "{us},{de}" }
        }
        Switch { id: torAutoStart; text: "Start Tor automatically with CoreDeck" }
        Switch { id: strictNodes; text: "Strict exit-node selection" }
        RowLayout {
            ActionButton { text: "Save Tor configuration"; variant: "primary"; onClicked: view.saveTorSettings() }
            Label { text: "Stop Tor before changing its proxy ports."; color: Theme.textMuted }
        }
    }
    Card {
        Layout.fillWidth: true
        title: "Tor service configuration"
        visible: !view.torService.enabled
        Label {
            text: "Install the Tor runtime above, then create the standalone Tor service to configure its proxy ports and runtime options."
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        ActionButton {
            text: "Create Tor service"; variant: "primary"
            onClicked: { App.createTorService(); App.activeView = "cores"; Qt.callLater(view.loadTorOptions) }
        }
    }
}