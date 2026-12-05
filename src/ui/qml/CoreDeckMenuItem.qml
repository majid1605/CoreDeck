import QtQuick

Item {
    id: root
    property string text: ""
    property bool destructive: false
    property bool checked: false
    property bool checkable: false
    property string shortcut: ""
    signal triggered()

    activeFocusOnTab: true
    Accessible.role: Accessible.MenuItem
    Accessible.name: text

    implicitHeight: 34
    height: implicitHeight
    width: parent ? parent.width : 224
    opacity: enabled ? 1.0 : 0.46

    function activate() {
        if (!enabled) return
        triggered()
        var owner = parent ? parent.ownerMenu : null
        while (owner) {
            const parentMenu = owner.parentMenu
            owner.close()
            owner = parentMenu
        }
    }

    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
    Keys.onSpacePressed: activate()

    Rectangle {
        anchors.fill: parent
        radius: 6
        border.width: root.activeFocus ? 2 : 0
        border.color: root.parent && root.parent.menuAccent ? root.parent.menuAccent : "#5B8CFF"
        color: mouseArea.containsMouse && root.enabled ? (root.parent && root.parent.menuHover ? root.parent.menuHover : "#1B2740") : "transparent"
    }
    Text {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.right: shortcutLabel.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: (root.checkable ? (root.checked ? "✓  " : "    ") : "") + root.text
        color: root.destructive ? (root.parent && root.parent.menuDanger ? root.parent.menuDanger : "#F26D6D") : (root.enabled ? (root.parent && root.parent.menuText ? root.parent.menuText : "#E6EAF0") : (root.parent && root.parent.menuMuted ? root.parent.menuMuted : "#8B95A3"))
        font.pixelSize: 13
        font.weight: mouseArea.containsMouse ? Font.DemiBold : Font.Normal
        elide: Text.ElideRight
    }
    Text {
        id: shortcutLabel
        anchors.right: parent.right
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        text: root.shortcut
        color: root.parent && root.parent.menuMuted ? root.parent.menuMuted : "#8B95A3"
        font.pixelSize: 11
        visible: text.length > 0
    }
    MouseArea {
        id: mouseArea
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.activate()
    }
}
