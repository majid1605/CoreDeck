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
    property string transportPick: "obfs4"
    property var selectedTransports: []
    readonly property var status: { App.revision; return coreDeck.getCoreStatusFromUi() }

    function saveTransportSelection(name, enabled) {
        const next = selectedTransports.slice()
        const index = next.indexOf(name)
        if (enabled && index < 0) next.push(name)
        if (!enabled && index >= 0) next.splice(index, 1)
        selectedTransports = next
        coreDeck.saveTorTransportSelectionFromUi(next)
    }

    FileDialog {
        id: binaryPicker
        title: "Choose core executable"
        fileMode: FileDialog.OpenFile
        onAccepted: coreDeck.setCustomCorePathFromUi(view.pick, selectedFile)
    }
    FileDialog {
        id: transportPicker
        title: "Choose pluggable transport executable"
        fileMode: FileDialog.OpenFile
        onAccepted: {
            coreDeck.setTorTransportPathFromUi(view.transportPick, selectedFile)
            App.revision++
        }
    }
    Component.onCompleted: selectedTransports = view.status.torEnabledTransports || ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
    onVisibleChanged: if (visible) selectedTransports = view.status.torEnabledTransports || selectedTransports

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
            ActionButton {
                text: "Download / Repair selected transports"
                variant: "primary"
                enabled: Qt.platform.os === "linux" || Qt.platform.os === "windows"
                onClicked: coreDeck.installCoreFromUi(2)
            }
            ActionButton {
                text: "Manual download"
                onClicked: Qt.openUrlExternally(Qt.platform.os === "windows"
                    ? "https://dist.torproject.org/torbrowser/16.0.4/tor-expert-bundle-windows-x86_64-16.0.4.tar.gz"
                    : "https://dist.torproject.org/torbrowser/16.0.4/tor-expert-bundle-linux-x86_64-16.0.4.tar.gz")
            }
            ActionButton { text: "Choose"; onClicked: { view.pick = 2; binaryPicker.open() } }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            text: "The official Expert Bundle supplies Tor and its matching runtime dependencies. Select the transports you intend to use; Download installs the verified platform-specific bundle. Custom executable paths are saved automatically."
            color: Theme.textMuted
        }
        Repeater {
            model: ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
            delegate: RowLayout {
                required property string modelData
                CheckBox {
                    text: modelData === "meek_lite" ? "meek_lite" : modelData
                    checked: view.selectedTransports.indexOf(modelData) >= 0
                    onToggled: view.saveTransportSelection(modelData, checked)
                }
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    text: (view.status.torTransports || ({}))[modelData] || "Not installed"
                    color: (view.status.torTransports || ({}))[modelData] ? Theme.success : Theme.warning
                }
                ActionButton {
                    text: "Choose path"
                    onClicked: { view.transportPick = modelData; transportPicker.open() }
                }
                ActionButton {
                    text: "Download"
                    enabled: Qt.platform.os === "linux" || Qt.platform.os === "windows"
                    onClicked: coreDeck.installCoreFromUi(2)
                }
            }
        }
        Label {
            text: "Some protocols share the official lyrebird executable (obfs4, Snowflake, WebTunnel and meek_lite). The same saved executable path can serve more than one protocol."
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
    }
}