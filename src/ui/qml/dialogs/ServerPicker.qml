import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 680
    height: 460
    modal: true
    padding: 16
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }
    property var servers: []
    signal picked(string serverId)
    contentItem: ColumnLayout {
        TextField { id: q; Layout.fillWidth: true; placeholderText: "Search name, IP, protocol…" }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            ScrollBar.vertical: ScrollBar {}
            model: dlg.visible ? dlg.servers.filter(s => (s.name + s.addr + s.proto).toLowerCase().indexOf(q.text.toLowerCase()) >= 0) : []
            delegate: ItemDelegate {
                required property var modelData
                width: ListView.view.width - 10
                contentItem: Column {
                    Text { text: modelData.name + "   " + modelData.proto; color: Theme.textMain; font.bold: true }
                    Text { text: (modelData.hops.length ? modelData.net : modelData.addr) + "   ping: " + (modelData.ping >= 0 ? modelData.ping + " ms" : "—") + "   test: " + modelData.status; color: Theme.textMuted }
                }
                onClicked: { dlg.picked(modelData.id); dlg.close() }
            }
        }
    }
}
