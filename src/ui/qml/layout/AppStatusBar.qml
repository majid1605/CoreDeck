import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    Layout.fillWidth: true
    height: 28
    color: Theme.bgSurface

    Rectangle {
        anchors.top: parent.top
        width: parent.width; height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 16

        Text {
            readonly property var inst: App.getActiveInstance()
            text: inst.running ? "● RUNNING (" + inst.name + ")" : "○ STOPPED (" + inst.name + ")"
            font.family: "JetBrains Mono"
            font.pixelSize: 11
            color: inst.running ? Theme.success : Theme.danger
        }

        Text {
            text: "Core: " + App.getActiveInstance().core
            font.family: "JetBrains Mono"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Text {
            readonly property var inst: App.getActiveInstance()
            text: "SOCKS5: 127.0.0.1:" + inst.socksPort + " | HTTP: " + inst.httpPort
            font.family: "JetBrains Mono"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Item { Layout.fillWidth: true }

        Text {
            readonly property var srv: App.getActiveServer()
            text: srv ? ("Outbound: " + srv.name + " (" + srv.proto + ")") : "Outbound: None"
            font.family: "JetBrains Mono"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Text {
            text: App.liveTrafficText
            font.family: "JetBrains Mono"
            font.pixelSize: 11
            color: App.liveTrafficColor
        }
    }
}
