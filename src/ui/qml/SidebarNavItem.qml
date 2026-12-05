import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: control
    property string label: ""
    property string glyph: ""
    property bool active: false
    property bool compact: false
    property color accentColor: "#5B8CFF"
    property color accentBackground: "#1B2740"
    property color hoverBackground: "#171C24"
    property color primaryText: "#E6EAF0"
    property color mutedText: "#8B95A3"
    property color activeBorder: "#595B8CFF"
    property string badgeText: ""
    property bool expandable: false
    property bool expanded: false
    signal activated()

    Layout.fillWidth: true
    implicitHeight: 38
    highlighted: active
    hoverEnabled: true
    onClicked: activated()
    ToolTip.visible: control.hovered && control.compact
    ToolTip.text: control.label
    ToolTip.delay: 450

    background: Rectangle {
        radius: 8
        color: control.active ? control.accentBackground
                              : (control.hovered ? control.hoverBackground : "transparent")
        border.width: control.active ? 1 : 0
        border.color: control.active ? control.activeBorder : "transparent"
        Rectangle {
            visible: control.active
            width: 3
            radius: 2
            color: control.accentColor
            anchors.left: parent.left
            anchors.leftMargin: 1
            anchors.verticalCenter: parent.verticalCenter
            height: 20
        }
    }

    contentItem: RowLayout {
        spacing: control.compact ? 0 : 10
        Item { width: control.compact ? 0 : 5 }
        Text {
            text: control.glyph
            color: control.active ? control.accentColor : control.mutedText
            font.pixelSize: 16
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            Layout.preferredWidth: control.compact ? 0 : 18
            Layout.fillWidth: control.compact
        }
        Text {
            visible: !control.compact
            text: control.label
            color: control.primaryText
            font.pixelSize: 13
            font.weight: control.active ? Font.DemiBold : Font.Medium
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Text {
            visible: !control.compact && control.badgeText.length > 0
            text: control.badgeText
            color: control.active ? control.accentColor : control.mutedText
            font.pixelSize: 11
        }
        Text {
            visible: !control.compact && control.expandable
            text: control.expanded ? "⌄" : "›"
            color: control.mutedText
            font.pixelSize: 15
        }
        Item { width: 4 }
    }
}
