import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: control
    property string coreName: "Xray"
    implicitWidth: badgeText.implicitWidth + 12
    implicitHeight: 18
    radius: 4
    color: coreName === "Xray"
           ? Qt.rgba(139/255, 92/255, 246/255, 0.15)
           : (coreName === "sing-box"
              ? Qt.rgba(6/255, 182/255, 212/255, 0.15)
              : (coreName === "Tor" ? Qt.rgba(34/255, 197/255, 94/255, 0.15) : (coreName === "Concord" ? Qt.rgba(20/255, 184/255, 166/255, 0.15) : Theme.bgElevated)))
    border.width: 1
    border.color: coreName === "Xray"
                  ? Qt.rgba(139/255, 92/255, 246/255, 0.3)
                  : (coreName === "sing-box"
                     ? Qt.rgba(6/255, 182/255, 212/255, 0.3)
                     : (coreName === "Tor" ? Qt.rgba(34/255, 197/255, 94/255, 0.3) : (coreName === "Concord" ? Qt.rgba(20/255, 184/255, 166/255, 0.3) : Theme.border)))

    Text {
        id: badgeText
        anchors.centerIn: parent
        text: parent.coreName
        font.family: "JetBrains Mono"
        font.pixelSize: 10
        font.weight: Font.DemiBold
        color: parent.coreName === "Xray"
               ? "#c4b5fd"
               : (parent.coreName === "sing-box" ? "#67e8f9" : (parent.coreName === "Tor" ? "#86efac" : (parent.coreName === "Concord" ? "#5eead4" : Theme.textMuted)))
    }
}
