import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: root
    property bool collapsed: false
    color: Theme.bgSurface
    border.width: 1
    border.color: Theme.border

    function navigate(key) {
        App.activeView = key
    }
    function selected(key) { return App.activeView === key }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.collapsed ? 7 : 16
        anchors.rightMargin: root.collapsed ? 7 : 16
        anchors.topMargin: 10
        anchors.bottomMargin: 10
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            Item { Layout.fillWidth: true; visible: !root.collapsed }
            ActionButton {
                Layout.fillWidth: root.collapsed
                implicitWidth: root.collapsed ? 34 : 28
                implicitHeight: 30
                text: root.collapsed ? "›" : "‹"
                tooltip: root.collapsed ? qsTr("Expand sidebar") : qsTr("Collapse sidebar")
                onClicked: App.sidebarCollapsed = !root.collapsed
            }
        }

        component NavItem: Rectangle {
            property string route: ""
            property string caption: ""
            property string glyph: ""
            Layout.fillWidth: true
            implicitHeight: 36
            radius: 7
            color: root.selected(route) ? Qt.tint(Theme.primary, Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0.35))
                                        : (navMouse.containsMouse ? Theme.bgHover : "transparent")
            border.width: root.selected(route) ? 1 : 0
            border.color: Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0.32)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 9
                Text { text: glyph; color: root.selected(route) ? Theme.textMain : Theme.textMuted; font.pixelSize: 18; Layout.preferredWidth: 20; horizontalAlignment: Text.AlignHCenter }
                Text { visible: !root.collapsed; text: caption; color: root.selected(route) ? Theme.textMain : Theme.textMuted; font.pixelSize: 13; font.weight: root.selected(route) ? Font.DemiBold : Font.Normal; Layout.fillWidth: true }
            }
            MouseArea { id: navMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.navigate(route) }
        }

        NavItem { route: "dashboard"; caption: qsTr("Dashboard"); glyph: "⌂" }
        NavItem { route: "profiles"; caption: qsTr("Profile"); glyph: "♙" }
        NavItem { route: "tor"; caption: qsTr("Tor"); glyph: "◉" }
        NavItem { route: "warp"; caption: qsTr("WARP"); glyph: "◉" }
        NavItem { route: "instances"; caption: qsTr("Instance"); glyph: "▣" }
        NavItem { route: "config"; caption: qsTr("Edit Config File"); glyph: "⌁" }
        NavItem { route: "settings"; caption: qsTr("Settings"); glyph: "⚙" }
        NavItem { route: "logs"; caption: qsTr("Logs"); glyph: "▤" }
        NavItem { route: "help"; caption: qsTr("Help"); glyph: "?" }
        NavItem { route: "about"; caption: qsTr("About"); glyph: "ⓘ" }

        Item { Layout.fillHeight: true; Layout.minimumHeight: 12 }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.collapsed ? 62 : 150
            radius: 12
            color: Theme.bgElevated
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: root.collapsed ? 6 : 10
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle { width: 12; height: 12; radius: 6; color: App.liveTrafficColor }
                    Text { visible: !root.collapsed; text: App.instancesData.some(item => item.running) || App.torServiceData.running ? qsTr("Connected") : qsTr("Disconnected"); color: App.liveTrafficColor; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                }
                Text { visible: !root.collapsed; text: "↑ " + App.liveUpMbps.toFixed(2) + " MB/s"; color: Theme.textMuted; font.pixelSize: 12 }
                Text { visible: !root.collapsed; text: "↓ " + App.liveDownMbps.toFixed(2) + " MB/s"; color: Theme.textMuted; font.pixelSize: 12 }
                Spark { visible: !root.collapsed; Layout.fillWidth: true; Layout.fillHeight: true; points: App.downHistory; line: Theme.primary }
            }
        }

    }
}
