import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "cores" || App.activeView === "tor-transports"
    spacing: 12
    readonly property bool torOnly: App.activeView === "tor-transports"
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
    FolderDialog {
        id: torBundleFolderDialog
        title: "Import Tor Expert Bundle"
        onAccepted: {
            coreDeck.importTorBundleFromUi(selectedFolder)
            Qt.callLater(function() { App.revision++ })
        }
    }
    Component.onCompleted: selectedTransports = view.status.torEnabledTransports || ["obfs4", "snowflake", "webtunnel", "meek_lite", "conjure", "dnstt"]
    onVisibleChanged: if (visible) selectedTransports = view.status.torEnabledTransports || selectedTransports

    Label { text: view.torOnly ? "Tor · Core & Transports" : "Core & Dependency Manager"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
    Label {
        text: view.torOnly ? "Manage the Tor Expert Bundle, runtime executable and pluggable transports used by the standalone Tor service." : "All engines, Tor runtime files, pluggable transports and executable paths are managed here. Runtime data is stored in CoreDeck's data directory."
        color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
    }

    Card {
        Layout.fillWidth: true
        title: "Tunnel cores"
        visible: !view.torOnly
        Repeater {
            model: [
                { name: "Xray", type: 0, ok: view.status.xrayInstalled, path: view.status.xrayPath,
                  version: view.status.xrayVersion || "Unknown",
                  releaseUrl: "https://github.com/XTLS/Xray-core/releases/latest" },
                { name: "sing-box", type: 1, ok: view.status.singBoxInstalled, path: view.status.singBoxPath,
                  version: view.status.singBoxVersion || "Unknown",
                  releaseUrl: "https://github.com/SagerNet/sing-box/releases/latest" },
                { name: "sing-box-lx", type: 4, ok: view.status.singBoxLxInstalled, verified: view.status.singBoxLxVerified, path: view.status.singBoxLxPath,
                  version: view.status.singBoxLxVerified ? (view.status.singBoxLxVerifiedVersion || view.status.singBoxLxVersion || "Unknown") : "Unverified",
                  releaseUrl: "https://github.com/Leadaxe/sing-box-lx/releases/latest" },
                { name: "Concord", type: 3, ok: view.status.concordInstalled, path: view.status.concordPath,
                  version: "Manual install",
                  releaseUrl: "https://github.com/concord-net/concord/releases/latest" }
            ]
            delegate: RowLayout {
                required property var modelData
                CoreBadge { coreName: modelData.name; Layout.preferredWidth: 90 }
                Label {
                    Layout.fillWidth: true; elide: Text.ElideMiddle
                    text: !modelData.ok ? "Not installed" : (modelData.type === 4 && !modelData.verified ? "Installed but not verified — reselect or reinstall" : modelData.path)
                    color: modelData.ok && (modelData.type !== 4 || modelData.verified) ? Theme.success : Theme.warning
                }
                Label {
                    text: modelData.ok ? modelData.version : "—"
                    color: Theme.textMuted
                    font.family: "monospace"
                    Layout.preferredWidth: 90
                }
                ActionButton { visible: modelData.type !== 3; text: "Install / Update"; variant: "primary"; onClicked: coreDeck.installCoreFromUi(modelData.type) }
                ActionButton {
                    visible: modelData.type === 4
                    text: view.status.useSingBoxLx ? "Active for sing-box" : "Use as sing-box runtime"
                    enabled: modelData.ok && view.status.singBoxLxVerified
                    tooltip: view.status.singBoxLxVerified ? qsTr("Verified version and build tags") : qsTr("The selected binary must match the pinned sing-box-lx version and build-tag manifest")
                    variant: view.status.useSingBoxLx ? "success" : "secondary"
                    onClicked: coreDeck.setSingBoxLxEnabledFromUi(!view.status.useSingBoxLx)
                }
                ActionButton { text: modelData.type === 3 ? "Official releases" : "Manual download"; onClicked: Qt.openUrlExternally(modelData.releaseUrl) }
                ActionButton { text: "Choose"; onClicked: { view.pick = modelData.type; binaryPicker.open() } }
                ActionButton { text: "Use managed"; onClicked: coreDeck.clearCustomCorePathFromUi(modelData.type) }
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
                text: "Download / Repair Tor + transports"
                variant: "primary"
                enabled: Qt.platform.os === "linux" || Qt.platform.os === "windows"
                onClicked: coreDeck.installCoreFromUi(2)
            }
            ActionButton {
                text: "Manual download"
                onClicked: Qt.openUrlExternally("https://www.torproject.org/download/tor/")
            }
            ActionButton {
                text: "Import bundle"
                variant: "primary"
                onClicked: torBundleFolderDialog.open()
            }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            text: "Import a complete Tor Expert Bundle here. CoreDeck copies it into its private cores directory, validates Tor with the bundled libraries, and automatically detects the bundled transports."
            color: Theme.textMuted
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 18
            rowSpacing: 6
            Label { text: "Tor version"; color: Theme.textMuted }
            Label { text: view.status.torVersion || "Unknown"; color: Theme.textMain; font.family: "monospace" }
            Label { text: "Lyrebird"; color: Theme.textMuted }
            Label { text: view.status.lyrebirdVersion || "Not detected"; color: Theme.textMain; font.family: "monospace" }
            Label { text: "Conjure"; color: Theme.textMuted }
            Label { text: view.status.conjureVersion || "Not detected"; color: Theme.textMain; font.family: "monospace" }
            Label { text: "DNSTT"; color: Theme.textMuted }
            Label { text: view.status.dnsttVersion || "Not detected"; color: Theme.textMain; font.family: "monospace" }
        }
        RowLayout {
            Label { text: "Lyrebird"; font.bold: true; Layout.preferredWidth: 105 }
            Label {
                Layout.fillWidth: true; elide: Text.ElideMiddle
                text: (view.status.torTransports || ({})).lyrebird || "Not installed"
                color: (view.status.torTransports || ({})).lyrebird ? Theme.success : Theme.warning
            }
            ActionButton {
                text: "Choose Lyrebird"
                onClicked: { view.transportPick = "lyrebird"; transportPicker.open() }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 12
            Repeater {
                model: ["obfs4", "snowflake", "webtunnel", "meek_lite"]
                delegate: CheckBox {
                    required property string modelData
                    text: modelData
                    checked: view.selectedTransports.indexOf(modelData) >= 0
                    onToggled: view.saveTransportSelection(modelData, checked)
                }
            }
        }
        Repeater {
            model: [
                { key: "conjure", label: "Conjure", file: "conjure-client" },
                { key: "dnstt", label: "DNSTT", file: "dnstt-client" }
            ]
            delegate: RowLayout {
                required property var modelData
                Label { text: modelData.label; font.bold: true; Layout.preferredWidth: 105 }
                CheckBox {
                    text: "Enabled"
                    checked: view.selectedTransports.indexOf(modelData.key) >= 0
                    onToggled: view.saveTransportSelection(modelData.key, checked)
                }
                Label {
                    Layout.fillWidth: true; elide: Text.ElideMiddle
                    text: (view.status.torTransports || ({}))[modelData.key] || "Not installed"
                    color: (view.status.torTransports || ({}))[modelData.key] ? Theme.success : Theme.warning
                }
                ActionButton {
                    text: "Choose " + modelData.file
                    onClicked: { view.transportPick = modelData.key; transportPicker.open() }
                }
            }
        }
        Label {
            text: "Select the Lyrebird executable once for obfs4, Snowflake, WebTunnel and meek_lite. Conjure and DNSTT use separate executables and separate paths."
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
    }
}