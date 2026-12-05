import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: control
    property string label: ""
    property string iconName: "dashboard"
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
        Canvas {
            id: iconCanvas
            property color iconColor: control.active ? control.accentColor : control.mutedText
            width: 16
            height: 16
            Layout.preferredWidth: 18
            Layout.preferredHeight: 16
            Layout.fillWidth: control.compact
            onIconColorChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = iconColor
                ctx.lineWidth = 1.5
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                function line(x1, y1, x2, y2) {
                    ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x2, y2); ctx.stroke()
                }
                switch (control.iconName) {
                case "dashboard":
                    ctx.strokeRect(1.5, 1.5, 6, 6); ctx.strokeRect(9.5, 1.5, 5, 6)
                    ctx.strokeRect(1.5, 9.5, 6, 5); ctx.strokeRect(9.5, 9.5, 5, 5)
                    break
                case "instances":
                    ctx.strokeRect(2, 1.5, 12, 13)
                    line(5, 5, 11, 5); line(5, 8, 11, 8); line(5, 11, 9, 11)
                    break
                case "traffic":
                    line(1.5, 13.5, 14.5, 13.5)
                    ctx.beginPath(); ctx.moveTo(1.5, 10.5); ctx.lineTo(5, 7.5); ctx.lineTo(8, 9); ctx.lineTo(12, 3); ctx.lineTo(14.5, 5); ctx.stroke()
                    break
                case "logs":
                    line(2, 3, 14, 3); line(2, 7, 12, 7); line(2, 11, 14, 11); line(2, 14, 9, 14)
                    break
                case "profiles":
                    ctx.beginPath(); ctx.moveTo(1.5, 5); ctx.lineTo(6, 5); ctx.lineTo(7.5, 3); ctx.lineTo(14.5, 3); ctx.lineTo(14.5, 13.5); ctx.lineTo(1.5, 13.5); ctx.closePath(); ctx.stroke()
                    break
                case "config":
                    line(5.5, 3, 2, 8); line(2, 8, 5.5, 13)
                    line(10.5, 3, 14, 8); line(14, 8, 10.5, 13)
                    line(9, 2.5, 7, 13.5)
                    break
                case "cores":
                    ctx.strokeRect(4, 4, 8, 8)
                    for (var p = 0; p < 4; ++p) {
                        var q = 5 + p * 2
                        line(q, 1.5, q, 4); line(q, 12, q, 14.5)
                        line(1.5, q, 4, q); line(12, q, 14.5, q)
                    }
                    break
                case "settings":
                    ctx.beginPath(); ctx.arc(8, 8, 5.5, 0, Math.PI * 2); ctx.stroke()
                    ctx.beginPath(); ctx.arc(8, 8, 1.8, 0, Math.PI * 2); ctx.stroke()
                    for (var a = 0; a < 8; ++a) {
                        var angle = a * Math.PI / 4
                        line(8 + Math.cos(angle) * 6.5, 8 + Math.sin(angle) * 6.5,
                             8 + Math.cos(angle) * 7.8, 8 + Math.sin(angle) * 7.8)
                    }
                    break
                case "appearance":
                    ctx.beginPath(); ctx.arc(8, 8, 6, -Math.PI / 2, Math.PI * 1.5); ctx.stroke()
                    ctx.beginPath(); ctx.arc(10, 6, 5, -Math.PI / 2, Math.PI * 1.5); ctx.stroke()
                    break
                case "focus":
                    ctx.beginPath(); ctx.arc(8, 8, 5.5, 0, Math.PI * 2); ctx.stroke()
                    ctx.beginPath(); ctx.arc(8, 8, 1.5, 0, Math.PI * 2); ctx.stroke()
                    line(8, 0.5, 8, 2); line(8, 14, 8, 15.5)
                    break
                }
            }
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
