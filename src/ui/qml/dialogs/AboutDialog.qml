import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: aboutPopup
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 380
    modal: true
    padding: 18

    background: Rectangle {
        color: Theme.bgSurface
        border.color: Theme.border
        border.width: 1
        radius: 10
    }

    ColumnLayout {
        LayoutMirroring.enabled: aboutPopup.rtl
        LayoutMirroring.childrenInherit: true
        width: parent.width
        spacing: 10
        Text { text: "About CoreDeck"; font.pixelSize: 15; font.bold: true; color: Theme.primary }
        Text { text: "Version " + Qt.application.version; font.pixelSize: 11; color: Theme.textMuted }
        Text { text: "Multi-Instance Proxy Manager for Linux & Windows"; font.pixelSize: 12; color: Theme.textMain }
        Text { text: "Cores: Xray-core (Primary) & sing-box + Extensible Core Slot"; font.pixelSize: 12; color: Theme.textMuted }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: 6
            Item { Layout.fillWidth: true }
            ActionButton { text: "Close"; variant: "primary"; onClicked: aboutPopup.close() }
        }
    }
}
