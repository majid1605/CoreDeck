import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: root
    property bool collapsed: false
    property bool torExpanded: true
    property bool workspaceExpanded: true
    function isTorRoute(key) { return ["tor", "tor-scanner", "tor-settings", "tor-transports", "tor-logs"].indexOf(key) >= 0 }
    function isWorkspaceRoute(key) { return key === "instances" || key === "profiles" }
    color: Theme.bgSurface

    component Section: Text {
        visible: !root.collapsed
        color: Theme.textDim
        font.pixelSize: 11
        font.bold: true
        font.letterSpacing: 1
        Layout.leftMargin: 8
        Layout.topMargin: 10
    }

    component SubNav: Rectangle {
        property string key
        property string label
        property string group: "tor"
        Layout.fillWidth: true
        Layout.leftMargin: 18
        implicitHeight: 29
        radius: 6
        visible: !root.collapsed && (group === "workspace" ? root.workspaceExpanded : root.torExpanded)
        color: App.activeView === key ? Theme.bgHover : (hover.containsMouse ? Theme.bgElevated : "transparent")
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: label
            color: App.activeView === key ? Theme.textMain : Theme.textMuted
            font.pixelSize: 12
            font.bold: App.activeView === key
        }
        MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; onClicked: App.activeView = key }
    }

    component Nav: Rectangle {
        property string key
        property string label
        property string badge: ""
        Layout.fillWidth: true
        implicitHeight: 34
        radius: 7
        color: (App.activeView === key || (key === "tor" && root.isTorRoute(App.activeView)) || (key === "workspace" && root.isWorkspaceRoute(App.activeView))) ? Theme.bgHover : (hover.containsMouse ? Theme.bgElevated : "transparent")
        Text {
            visible: !root.collapsed
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            text: label
            color: (App.activeView === key || (key === "tor" && root.isTorRoute(App.activeView)) || (key === "workspace" && root.isWorkspaceRoute(App.activeView))) ? Theme.textMain : Theme.textMuted
            font.bold: App.activeView === key || (key === "tor" && root.isTorRoute(App.activeView)) || (key === "workspace" && root.isWorkspaceRoute(App.activeView))
        }
        Text {
            visible: !root.collapsed
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: badge
            color: Theme.textDim
        }
        // Icon for collapsed mode
        Text {
            visible: root.collapsed
            anchors.centerIn: parent
            text: {
                switch (key) {
                    case "dashboard": return "🏠"
                    case "workspace": return "▦"
                    case "tor": return "🧅"
                    case "cores": return "⚙"
                    case "logs": return "📜"
                    case "traffic": return "📊"
                    case "statistics": return "📈"
                    case "config": return "📝"
                    case "settings": return "🔧"
                    case "help": return "❓"
                    default: return "•"
                }
            }
            font.pixelSize: 18
        }
        MouseArea {
            id: hover
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                if (key === "tor") { root.torExpanded = true; App.activeView = "tor" }
                else if (key === "workspace") { root.workspaceExpanded = !root.workspaceExpanded; App.activeView = "instances" }
                else App.activeView = key
            }
        }
    }

    ScrollView {
        id: sidebarScroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            x: root.collapsed ? 6 : 10
            width: Math.max(0, sidebarScroll.availableWidth - (root.collapsed ? 12 : 20))
            spacing: 3

            ActionButton {
                Layout.fillWidth: true
                text: root.collapsed ? "☰" : "‹  " + qsTr("Collapse sidebar")
                variant: "secondary"
                tooltip: root.collapsed ? qsTr("Expand sidebar") : qsTr("Collapse sidebar")
                onClicked: App.sidebarCollapsed = !App.sidebarCollapsed
            }

            Section { text: qsTr("WORKSPACE") }
            Nav { key: "dashboard"; label: qsTr("Dashboard") }
            Nav { key: "workspace"; label: qsTr("Workspace"); badge: App.instancesData.length + " / " + App.getProfileKeys().length }
            SubNav { key: "instances"; label: qsTr("Instances"); group: "workspace" }
            SubNav { key: "profiles"; label: qsTr("Profiles"); group: "workspace" }
            Nav { key: "tor"; label: qsTr("Tor Service"); badge: App.torServiceData.running ? "●" : (App.torServiceData.enabled ? "○" : "") }
            SubNav { key: "tor"; label: qsTr("Overview") }
            SubNav { key: "tor-scanner"; label: qsTr("Bridge Scanner") }
            SubNav { key: "tor-settings"; label: qsTr("Service Settings") }
            SubNav { key: "tor-transports"; label: qsTr("Core & Transports") }
            SubNav { key: "tor-logs"; label: qsTr("Tor Logs") }
            Nav { key: "cores"; label: qsTr("Cores") }
    
            Section { text: qsTr("MONITOR") }
            Nav { key: "logs"; label: qsTr("Logs") }
            Nav { key: "traffic"; label: qsTr("Traffic Monitor") }
            Nav { key: "statistics"; label: qsTr("Statistics") }
    
            Item { implicitHeight: 8 }

            Nav { key: "config"; label: qsTr("Config Editor") }
            Nav { key: "settings"; label: qsTr("Settings") }
            Nav { key: "help"; label: qsTr("Help") }
            ActionButton {
                visible: !root.collapsed
                text: qsTr("⏻ Exit")
                variant: "danger"
                Layout.fillWidth: true
                onClicked: { if (fileReader.value("confirmExit", "1") === "1") App.confirmRequested("Exit", "Stop CoreDeck and quit?", () => Qt.quit()); else Qt.quit() }
            }
        }
    }
}