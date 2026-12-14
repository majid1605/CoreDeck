import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

import QtQuick.Dialogs

ColumnLayout {
    id: view
    visible: App.activeView === "cores"
    spacing: 10
    property int pick: 0
    readonly property var status: { App.revision; return coreDeck.getCoreStatusFromUi() }
    FileDialog { id: files; onAccepted: coreDeck.setCustomCorePathFromUi(view.pick, selectedFile) }
    Label { text: "Core Manager"; font.pixelSize: 14; font.bold: true }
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
            Label { Layout.fillWidth: true; elide: Text.ElideMiddle; text: modelData.ok ? modelData.path : "Not installed"; color: modelData.ok ? Theme.success : Theme.warning }
            ActionButton { text: "Install latest"; variant: "primary"; onClicked: coreDeck.installCoreFromUi(modelData.type) }
            ActionButton { text: "Manual download"; onClicked: Qt.openUrlExternally(modelData.releaseUrl) }
            ActionButton { text: "Choose binary"; onClicked: { view.pick = modelData.type; files.open() } }
        }
    }
}
