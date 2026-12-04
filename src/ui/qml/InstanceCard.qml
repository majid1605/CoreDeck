import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property var instanceData: ({})
    property color cardColor: "#151e28"
    property color borderColor: "#354655"
    property color primaryText: "#e7edf5"
    property color secondaryText: "#a7b3c1"
    signal startRequested()
    signal stopRequested()
    signal restartRequested()
    signal editRequested()
    signal addServerRequested()
    signal duplicateRequested()
    signal removeRequested()
    signal autoStartRequested()
    signal logsRequested()
    signal dnsRequested()
    color: root.cardColor
    border.color: root.borderColor
    radius: 7
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 11
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Text { text: root.instanceData.name || "Instance"; color: root.primaryText; font.bold: true; font.pixelSize: 13 }
            Item { Layout.fillWidth: true }
            Text { text: (root.instanceData.state || "Stopped").toUpperCase(); color: root.instanceData.running ? "#55c78a" : "#b5bdc8"; font.bold: true; font.pixelSize: 8 }
        }
        Text { text: "PROFILE  ·  " + (root.instanceData.profile || "No Profile"); color: root.secondaryText; font.pixelSize: 9 }
        Text { text: "OUTBOUND  ·  " + (root.instanceData.server || "No server selected"); color: root.secondaryText; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
        RowLayout {
            Layout.fillWidth: true
            Text { text: root.instanceData.core || "Xray"; color: root.primaryText; font.bold: true; font.pixelSize: 10 }
            Item { Layout.fillWidth: true }
            Text { text: "SOCKS " + (root.instanceData.socksPort || "—") + " / HTTP " + (root.instanceData.httpPort || "—"); color: "#a7b3c1"; font.pixelSize: 9 }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: "↑ " + ((root.instanceData.uploadRate || 0) / 1024).toFixed(1) + " KB/s"; color: "#5b9cf0"; font.pixelSize: 8 }
            Item { Layout.fillWidth: true }
            Text { text: "↓ " + ((root.instanceData.downloadRate || 0) / 1024).toFixed(1) + " KB/s"; color: "#55c78a"; font.pixelSize: 8 }
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Button { text: "Start"; enabled: !root.instanceData.running; onClicked: root.startRequested() }
            Button { text: "Stop"; enabled: root.instanceData.running; onClicked: root.stopRequested() }
            Button { text: "Restart"; onClicked: root.restartRequested() }
            Item { Layout.fillWidth: true }
            ToolButton { text: "⋮"; onClicked: contextMenu.popup(root.width - contextMenu.width, 0) }
        }
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        z: 2
        onClicked: function(mouse) { contextMenu.popup(mouse.x, mouse.y) }
    }
    Menu {
        id: contextMenu
        MenuItem { text: "Add Server"; onTriggered: root.addServerRequested() }
        MenuItem { text: "Edit Instance"; onTriggered: root.editRequested() }
        MenuSeparator {}
        MenuItem { text: "Start Instance"; enabled: !root.instanceData.running; onTriggered: root.startRequested() }
        MenuItem { text: "Stop Instance"; enabled: root.instanceData.running; onTriggered: root.stopRequested() }
        MenuItem { text: "Restart Instance"; onTriggered: root.restartRequested() }
        MenuSeparator {}
        MenuItem { text: "Duplicate Instance"; onTriggered: root.duplicateRequested() }
        MenuItem { text: root.instanceData.autoStart ? "Disable Auto-start" : "Enable Auto-start"; onTriggered: root.autoStartRequested() }
        MenuItem { text: "DNS & Routing…"; onTriggered: root.dnsRequested() }
        MenuItem { text: "View Logs"; onTriggered: root.logsRequested() }
        MenuSeparator {}
        MenuItem { text: "Remove Instance"; onTriggered: root.removeRequested() }
    }
}