import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: control
    property string label: ""
    property string glyph: ""
    property bool active: false
    property string countText: ""
    signal activated()

    Layout.fillWidth: true
    implicitHeight: 38
    highlighted: active
    hoverEnabled: true
    onClicked: activated()

    background: Rectangle {
        radius: 8
        color: control.active ? Qt.alpha(control.palette.highlight, 0.13)
                              : (control.hovered ? control.palette.midlight : "transparent")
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
            color: control.active ? control.palette.highlight : control.palette.mid
            font.pixelSize: 16
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            Layout.preferredWidth: 18
        }
        Text {
            text: control.label
            color: control.palette.text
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
