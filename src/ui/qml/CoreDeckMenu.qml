import QtQuick
import QtQuick.Controls

Popup {
    id: root

    property color menuSurface: "#12161D"
    property color menuBorder: "#2A313C"
    property color menuText: "#E6EAF0"
    property color menuMuted: "#8B95A3"
    property color menuHover: "#1B2740"
    property color menuAccent: "#5B8CFF"
    property color menuDanger: "#F26D6D"
    property string title: ""
    property var parentMenu: null

    default property alias menuContent: menuColumn.data

    parent: Overlay.overlay
    popupType: Popup.Item
    modal: false
    focus: true
    padding: 6
    margins: 8
    width: 236
    implicitWidth: 236
    contentWidth: width - leftPadding - rightPadding
    contentHeight: menuColumn.implicitHeight
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        radius: 9
        color: root.menuSurface
        border.width: 1
        border.color: root.menuBorder
        layer.enabled: true
    }

    contentItem: Column {
        id: menuColumn
        width: root.contentWidth
        spacing: 2
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        property color menuSurface: root.menuSurface
        property color menuBorder: root.menuBorder
        property color menuText: root.menuText
        property color menuMuted: root.menuMuted
        property color menuHover: root.menuHover
        property color menuAccent: root.menuAccent
        property color menuDanger: root.menuDanger
        property var ownerMenu: root
    }

    onOpened: {
        forceActiveFocus()
        for (let i = 0; i < menuColumn.children.length; ++i) {
            const entry = menuColumn.children[i]
            if (entry.visible && entry.enabled && entry.activeFocusOnTab) {
                entry.forceActiveFocus()
                break
            }
        }
    }

    function openAt(item, localX, localY) {
        if (!item || !Overlay.overlay)
            return
        const overlay = Overlay.overlay
        const point = item.mapToItem(overlay, localX, localY)
        const edge = 8
        const popupWidth = Math.min(width, overlay.width - edge * 2)
        const popupHeight = Math.min(implicitHeight, overlay.height - edge * 2)
        x = Math.round(Math.max(edge, Math.min(point.x, overlay.width - popupWidth - edge)))
        y = Math.round(Math.max(edge, Math.min(point.y, overlay.height - popupHeight - edge)))
        open()
    }
}
