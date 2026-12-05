import QtQuick
import QtQuick.Controls

Item {
    id: root
    property string title: ""
    property var popupLayer: parent ? parent.popupLayer : null
    property string sourceProfileId: ""
    property string sourceServerId: ""
    property color menuSurface: parent && parent.menuSurface ? parent.menuSurface : "#12161D"
    property color menuBorder: parent && parent.menuBorder ? parent.menuBorder : "#2A313C"
    property color menuText: parent && parent.menuText ? parent.menuText : "#E6EAF0"
    property color menuMuted: parent && parent.menuMuted ? parent.menuMuted : "#8B95A3"
    property color menuHover: parent && parent.menuHover ? parent.menuHover : "#1B2740"
    property color menuAccent: parent && parent.menuAccent ? parent.menuAccent : "#5B8CFF"
    property color menuDanger: parent && parent.menuDanger ? parent.menuDanger : "#F26D6D"
    default property alias menuContent: submenuMenu.menuContent

    implicitHeight: 34
    height: implicitHeight
    width: parent ? parent.width : 224
    opacity: enabled ? 1.0 : 0.46
    activeFocusOnTab: true
    Accessible.role: Accessible.MenuItem
    Accessible.name: title

    function openSubmenu() {
        if (!enabled) return
        const layer = root.popupLayer
        if (!layer) return
        const topLeft = root.mapToItem(layer, 0, 0)
        const rightPoint = root.mapToItem(layer, root.width + 3, 0)
        const edge = 8
        const submenuWidth = submenuMenu.width
        const submenuHeight = submenuMenu.implicitHeight
        const rtl = Qt.application.layoutDirection === Qt.RightToLeft
        let x = rtl ? topLeft.x - submenuWidth - 3 : rightPoint.x
        if (rtl && x < edge)
            x = rightPoint.x
        else if (!rtl && x + submenuWidth > layer.width - edge)
            x = topLeft.x - submenuWidth - 3
        submenuMenu.x = Math.round(Math.max(edge, Math.min(x, layer.width - submenuWidth - edge)))
        submenuMenu.y = Math.round(Math.max(edge, Math.min(topLeft.y, layer.height - submenuHeight - edge)))
        submenuMenu.open()
    }

    Keys.onReturnPressed: openSubmenu()
    Keys.onEnterPressed: openSubmenu()
    Keys.onSpacePressed: openSubmenu()
    Keys.onRightPressed: openSubmenu()

    CoreDeckMenu {
        id: submenuMenu
        title: root.title
        parentMenu: root.parent ? root.parent.ownerMenu : null
        popupLayer: root.popupLayer
        menuSurface: root.menuSurface
        menuBorder: root.menuBorder
        menuText: root.menuText
        menuMuted: root.menuMuted
        menuHover: root.menuHover
        menuAccent: root.menuAccent
        menuDanger: root.menuDanger
        enabled: root.enabled
    }
    Rectangle {
        anchors.fill: parent
        radius: 6
        color: mouseArea.containsMouse && root.enabled ? root.menuHover : "transparent"
    }
    Text {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.right: arrow.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: root.title
        color: root.enabled ? root.menuText : root.menuMuted
        font.pixelSize: 13
        elide: Text.ElideRight
    }
    Text {
        id: arrow
        anchors.right: parent.right
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        text: Qt.application.layoutDirection === Qt.RightToLeft ? "‹" : "›"
        color: root.menuMuted
        font.pixelSize: 19
    }
    MouseArea {
        id: mouseArea
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.openSubmenu()
    }
}
