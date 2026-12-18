import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 460
    modal: true
    focus: true
    padding: 18
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }
    property string heading: ""
    property string body: ""
    property var action: null

    function show(title, text, fn) { heading = title; body = text; action = fn || null; open() }

    ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        width: parent.width
        spacing: 12
        Label { text: dlg.heading; font.bold: true; font.pixelSize: 15 }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(320, area.implicitHeight)
            TextArea { id: area; text: dlg.body; readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap }
        }
        ColumnLayout {
            Item { Layout.fillWidth: true }
            ActionButton { text: dlg.action ? "Cancel" : "Close"; onClicked: dlg.close() }
            ActionButton { visible: dlg.action !== null; text: "Confirm"; variant: "danger"; onClicked: { dlg.action(); dlg.close() } }
        }
    }
}
