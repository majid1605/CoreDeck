import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    implicitWidth: 220
    color: Theme.bgSurface

    component Section: Text { color: Theme.textDim; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1; Layout.leftMargin: 8; Layout.topMargin: 10 }
    component Nav: Rectangle {
        property string key
        property string label
        property string badge: ""
        Layout.fillWidth: true
        implicitHeight: 34
        radius: 7
        color: App.activeView === key ? Theme.bgHover : (hover.containsMouse ? Theme.bgElevated : "transparent")
        Text { x: 12; anchors.verticalCenter: parent.verticalCenter; text: label; color: App.activeView === key ? Theme.textMain : Theme.textMuted; font.bold: App.activeView === key }
        Text { anchors.right: parent.right; anchors.rightMargin: 10; anchors.verticalCenter: parent.verticalCenter; text: badge; color: Theme.textDim }
        MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; onClicked: App.activeView = key }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 3
        Section { text: "WORKSPACE" }
        Nav { key: "dashboard"; label: "Dashboard" }
        Nav { key: "instances"; label: "Instances"; badge: App.instancesData.length }
        Nav { key: "profiles"; label: "Profiles"; badge: App.getProfileKeys().length }
        Nav { key: "cores"; label: "Cores" }
        Section { text: "MONITOR" }
        Nav { key: "logs"; label: "Logs" }
        Nav { key: "traffic"; label: "Traffic Monitor" }
        Nav { key: "statistics"; label: "Statistics" }
        Section { text: "QUICK STATUS" }
        Repeater {
            model: App.instancesData
            delegate: Item {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 24
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { App.selectInstance(modelData.id); App.activeView = "instances" } }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    Text { text: modelData.running ? "●" : "○"; color: modelData.running ? Theme.success : Theme.textDim }
                    Text { text: modelData.name; color: Theme.textMain; Layout.fillWidth: true; elide: Text.ElideRight }
                    Text { text: ":" + modelData.socksPort; color: Theme.textDim; font.family: "monospace" }
                }
            }
        }
        Item { Layout.fillHeight: true }
        Nav { key: "config"; label: "Config Editor" }
        Nav { key: "settings"; label: "Settings" }
        Nav { key: "help"; label: "Help" }
        ActionButton { text: "⏻ Exit"; variant: "danger"; Layout.fillWidth: true; onClicked: { if (fileReader.value("confirmExit", "1") === "1") App.confirmRequested("Exit", "Stop CoreDeck and quit?", () => Qt.quit()); else Qt.quit() } }
    }
}
