import QtQuick

Item {
    id: root

    property var popupLayer: null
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

    parent: popupLayer
    visible: false
    width: 236
    implicitWidth: 236
    implicitHeight: menuColumn.implicitHeight + 12
    height: implicitHeight
    clip: true
    focus: visible

    Rectangle {
        anchors.fill: parent
        radius: 9
        color: root.menuSurface
        border.width: 1
        border.color: root.menuBorder
    }

    Column {
        id: menuColumn
        anchors.fill: parent
        anchors.margins: 6
        spacing: 2

        property color menuSurface: root.menuSurface
        property color menuBorder: root.menuBorder
        property color menuText: root.menuText
        property color menuMuted: root.menuMuted
        property color menuHover: root.menuHover
        property color menuAccent: root.menuAccent
        property color menuDanger: root.menuDanger
        property var ownerMenu: root
        property var popupLayer: root.popupLayer
    }

    function open() {
        if (!popupLayer)
            return
        if (!visible) {
            z = 100 + popupLayer.openMenuCount
            visible = true
            popupLayer.openMenuCount += 1
        }
        forceActiveFocus()
        Qt.callLater(function() {
            for (let i = 0; i < menuColumn.children.length; ++i) {
                const entry = menuColumn.children[i]
                if (entry.visible && entry.enabled && entry.activeFocusOnTab) {
                    entry.forceActiveFocus()
                    break
                }
            }
        })
    }

    function close() {
        if (!visible)
            return
        visible = false
        if (popupLayer)
            popupLayer.openMenuCount = Math.max(0, popupLayer.openMenuCount - 1)
    }

    function openAt(item, localX, localY) {
        if (!popupLayer || !item)
            return
        const point = item.mapToItem(popupLayer, localX, localY)
        const edge = 8
        const popupWidth = Math.min(width, popupLayer.width - edge * 2)
        const popupHeight = Math.min(implicitHeight, popupLayer.height - edge * 2)
        x = Math.round(Math.max(edge, Math.min(point.x, popupLayer.width - popupWidth - edge)))
        y = Math.round(Math.max(edge, Math.min(point.y, popupLayer.height - popupHeight - edge)))
        open()
    }

    Keys.onEscapePressed: if (popupLayer) popupLayer.closeAllMenus()
}
