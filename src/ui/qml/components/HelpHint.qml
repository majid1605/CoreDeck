import QtQuick
import QtQuick.Controls
import CoreDeck

Item {
    id: root
    property string description: ""
    implicitWidth: 22
    implicitHeight: 22

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: mouse.containsMouse ? Theme.bgHover : "transparent"
        border.color: Theme.border
        Text {
            anchors.centerIn: parent
            text: "?"
            color: Theme.textMuted
            font.pixelSize: 13
            font.bold: true
        }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.WhatsThisCursor
        }
        ToolTip.visible: mouse.containsMouse
        ToolTip.text: root.description
        ToolTip.delay: 350
        ToolTip.timeout: 10000
    }
}
