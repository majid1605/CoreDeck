import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 900, 900)
    height: Math.min(parent ? parent.height - 40 : 560, 560)
    modal: true
    padding: 16
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }
    property var servers: []
    property string selectedId: ""
    property bool allowChains: true
    signal picked(string serverId)
    readonly property var cols: [["Name", 0, 200], ["Type / Transport", 1, 130], ["IP / Host", 2, 170], ["Port", 3, 60], ["TCP", 4, 70], ["Real", 5, 70], ["Speed", 6, 80]]
    contentItem: ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        spacing: 8
        Text { text: "Choose a server"; color: Theme.textMain; font.bold: true; font.pixelSize: 15 }
        TextField { id: q; Layout.fillWidth: true; placeholderText: "Search name, IP, type…" }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 28; color: Theme.bgElevated; radius: 6
            Row {
                anchors.fill: parent; anchors.leftMargin: 10; spacing: 8
                Repeater { model: dlg.cols; delegate: Text { required property var modelData; width: modelData[2]; height: 28; verticalAlignment: Text.AlignVCenter; text: modelData[0]; color: Theme.textMuted; font.bold: true } }
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            ScrollBar.vertical: ScrollBar {}
            model: dlg.visible ? dlg.servers.filter(s => s.enabled && (dlg.allowChains || !s.hops.length) && (s.name + s.host + s.proto).toLowerCase().indexOf(q.text.toLowerCase()) >= 0) : []
            delegate: Rectangle {
                id: row
                required property var modelData
                width: ListView.view.width - 10
                height: 32
                radius: 5
                color: modelData.id === dlg.selectedId ? Theme.bgHover : (hover.containsMouse ? Theme.bgElevated : "transparent")
                MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; onClicked: { dlg.picked(row.modelData.id); dlg.close() } }
                Row {
                    anchors.fill: parent; anchors.leftMargin: 10; spacing: 8
                    Text { width: 200; height: 32; verticalAlignment: Text.AlignVCenter; text: row.modelData.name; color: Theme.textMain; elide: Text.ElideRight; font.bold: true }
                    Text { width: 130; height: 32; verticalAlignment: Text.AlignVCenter; text: row.modelData.proto + (row.modelData.net ? " · " + row.modelData.net : ""); color: Theme.textMuted; elide: Text.ElideRight }
                    Text { width: 170; height: 32; verticalAlignment: Text.AlignVCenter; text: row.modelData.hops.length ? row.modelData.hops.length + " hops" : row.modelData.host; color: Theme.textMuted; elide: Text.ElideRight }
                    Text { width: 60; height: 32; verticalAlignment: Text.AlignVCenter; text: row.modelData.hops.length ? "" : row.modelData.port; color: Theme.textMuted }
                    Text { width: 70; height: 32; verticalAlignment: Text.AlignVCenter; text: App.ms(row.modelData.tcp); color: App.pingColor(row.modelData.tcp) }
                    Text { width: 70; height: 32; verticalAlignment: Text.AlignVCenter; text: App.ms(row.modelData.real); color: App.pingColor(row.modelData.real) }
                    Text { width: 80; height: 32; verticalAlignment: Text.AlignVCenter; text: row.modelData.speed ? Number(row.modelData.speed).toFixed(1) + " Mbps" : "—"; color: Theme.textMuted }
                }
            }
        }
        RowLayout { Item { Layout.fillWidth: true } ActionButton { text: "Close"; onClicked: dlg.close() } }
    }
}
