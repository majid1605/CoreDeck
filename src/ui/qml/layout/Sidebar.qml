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
        if (key === "about") App.aboutRequested()
        else App.activeView = key
    }
    function selected(key) { return App.activeView === key || (key === "profiles" && App.activeView === "config") }

    ActionButton {
        visible: root.collapsed
        z: 20
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 12
        width: 40
        height: 40
        text: "›"
        tooltip: qsTr("Expand sidebar")
        onClicked: App.sidebarCollapsed = false
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.collapsed ? 7 : 16
        anchors.rightMargin: root.collapsed ? 7 : 16
        anchors.topMargin: 17
        anchors.bottomMargin: 14
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 15
            spacing: 10
            Text { text: "◆"; color: Theme.primary; font.pixelSize: 30; font.bold: true }
            Text {
                visible: !root.collapsed
                text: "CoreDeck"
                color: Theme.textMain
                font.pixelSize: 22
                font.bold: true
                Layout.fillWidth: true
            }
            ActionButton {
                visible: !root.collapsed
                text: "‹"
                implicitWidth: 28
                tooltip: qsTr("Collapse sidebar")
                onClicked: App.sidebarCollapsed = true
            }
        }

        component NavItem: Rectangle {
            property string route: ""
            property string caption: ""
            property string glyph: ""
            Layout.fillWidth: true
            implicitHeight: 48
            radius: 10
            color: root.selected(route) ? Qt.tint(Theme.primary, Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0.35))
                                        : (navMouse.containsMouse ? Theme.bgHover : "transparent")
            border.width: root.selected(route) ? 1 : 0
            border.color: Qt.rgba(Theme.primary.r, Theme.primary.g, Theme.primary.b, 0.32)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 13
                anchors.rightMargin: 10
                spacing: 13
                Text { text: glyph; color: root.selected(route) ? Theme.textMain : Theme.textMuted; font.pixelSize: 21; Layout.preferredWidth: 22; horizontalAlignment: Text.AlignHCenter }
                Text { visible: !root.collapsed; text: caption; color: root.selected(route) ? Theme.textMain : Theme.textMuted; font.pixelSize: 14; font.weight: root.selected(route) ? Font.DemiBold : Font.Normal; Layout.fillWidth: true }
            }
            MouseArea { id: navMouse; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.navigate(route) }
        }

        NavItem { route: "dashboard"; caption: qsTr("Dashboard"); glyph: "⌂" }
        NavItem { route: "profiles"; caption: qsTr("Profile"); glyph: "♙" }
        NavItem { route: "instances"; caption: qsTr("Instance"); glyph: "▣" }
        NavItem { route: "config"; caption: qsTr("Connection"); glyph: "⌁" }
        NavItem { route: "settings"; caption: qsTr("Settings"); glyph: "⚙" }
        NavItem { route: "logs"; caption: qsTr("Logs"); glyph: "▤" }
        NavItem { route: "about"; caption: qsTr("About"); glyph: "ⓘ" }

        Item { Layout.fillHeight: true; Layout.minimumHeight: 12 }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.collapsed ? 74 : 205
            radius: 12
            color: Theme.bgElevated
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: root.collapsed ? 7 : 14
                spacing: 8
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
