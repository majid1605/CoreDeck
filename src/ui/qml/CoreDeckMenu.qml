import QtQuick
import QtQuick.Controls

Menu {
    id: root
    property color menuSurface: "#12161D"
    property color menuBorder: "#2A313C"
    property color menuText: "#E6EAF0"
    property color menuMuted: "#8B95A3"
    property color menuHover: "#1B2740"
    property color menuAccent: "#5B8CFF"

    // Item popup keeps context menus anchored to the invoking sidebar row.
    popupType: Popup.Item
    padding: 6
    implicitWidth: 236

    background: Rectangle {
        radius: 10
        color: root.menuSurface
        border.width: 1
        border.color: root.menuBorder
    }

    delegate: MenuItem {
        id: item
        implicitHeight: 34
        leftPadding: 10
        rightPadding: 10
        hoverEnabled: true

        contentItem: Text {
            text: item.text
            color: item.highlighted ? root.menuAccent : (item.enabled ? root.menuText : root.menuMuted)
            font.pixelSize: 13
            font.weight: item.highlighted ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 6
            color: item.highlighted ? root.menuHover : "transparent"
        }
    }
}
