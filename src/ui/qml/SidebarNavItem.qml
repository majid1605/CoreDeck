import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: control
    property string label: ""
    property string glyph: ""
    property bool active: false
    property color accentColor: "#5B8CFF"
    property color accentBackground: "#1B2740"
    property color hoverBackground: "#171C24"
    property color primaryText: "#E6EAF0"
    property color mutedText: "#8B95A3"
    property color activeBorder: "#595B8CFF"
    signal activated()

    Layout.fillWidth: true
    implicitHeight: 38
    highlighted: active
    hoverEnabled: true
    onClicked: activated()

    background: Rectangle {
        radius: 8
        color: control.active ? control.accentBackground
                              : (control.hovered ? control.hoverBackground : "transparent")
        border.width: control.active ? 1 : 0
        border.color: control.active ? Qt.alpha(control.palette.highlight, 0.38) : "transparent"
        Rectangle {
            visible: control.active
            width: 3
            radius: 2
            color: control.palette.highlight
            anchors.left: parent.left
            anchors.leftMargin: 1
            anchors.verticalCenter: parent.verticalCenter
            height: 20
        }
    }

    contentItem: RowLayout {
        spacing: 10
        Item { width: 5 }
        Text {
            text: control.glyph
            color: control.active ? control.palette.highlight : control.mutedText
            font.pixelSize: 16
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            Layout.preferredWidth: 18
        }
        Text {
            text: control.label
            color: control.primaryText
            font.pixelSize: 13
            font.weight: control.active ? Font.DemiBold : Font.Medium
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Text {
            visible: control.countText.length > 0
            text: control.countText
            color: control.active ? control.palette.highlight : control.palette.mid
            font.pixelSize: 11
        }
        Item { width: 4 }
    }
}
