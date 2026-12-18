import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 760, 760)
    height: Math.min(parent ? parent.height - 40 : 600, 600)
    modal: true
    padding: 16
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }
    readonly property var key: /vpn|proxy|tor|relay|hosting|datacenter|data_center|risk|fraud|abuse|score|threat|bot|residential|mobile|blacklist|anonym/i
    readonly property var rows: App.apiResult.rows
    Connections { target: App; function onApiResultReady() { dlg.open() } }
    contentItem: ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        spacing: 8
        Text { text: App.apiResult.title; color: Theme.textMain; font.bold: true; font.pixelSize: 15; Layout.fillWidth: true; elide: Text.ElideRight }
        Text { text: dlg.rows.length + " fields found automatically; security-related ones are on top."; color: Theme.textMuted }
        TextField { id: q; Layout.fillWidth: true; placeholderText: "Filter fields…" }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.vertical: ScrollBar {}
            model: dlg.rows.filter(r => (r[0] + r[1]).toLowerCase().indexOf(q.text.toLowerCase()) >= 0)
                       .sort((a, b) => (dlg.key.test(b[0]) ? 1 : 0) - (dlg.key.test(a[0]) ? 1 : 0))
            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width - 10
                height: Math.max(28, val.implicitHeight + 8)
                color: dlg.key.test(modelData[0]) ? Theme.bgHover : "transparent"
                radius: 4
                Row {
                    anchors.fill: parent; anchors.margins: 4; spacing: 10
                    Text { width: 240; text: modelData[0]; color: Theme.textMuted; font.family: "monospace"; elide: Text.ElideRight }
                    Text { id: val; width: parent.width - 260; text: modelData[1]; color: Theme.textMain; wrapMode: Text.Wrap }
                }
            }
        }
        RowLayout { Item { Layout.fillWidth: true } ActionButton { text: "Close"; onClicked: dlg.close() } }
    }
}
