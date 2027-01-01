import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "about"
    spacing: 16

    Text {
        text: qsTr("About CoreDeck")
        color: Theme.textMain
        font.pixelSize: 24
        font.bold: true
        Layout.fillWidth: true
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 150
        radius: 14
        color: Theme.bgSurface
        border.color: Theme.border

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 8

            Text {
                text: "CoreDeck"
                color: Theme.primary
                font.pixelSize: 28
                font.bold: true
            }
            Text {
                text: qsTr("A multi-instance proxy manager for configuring, running and monitoring independent proxy connections.")
                color: Theme.textMain
                font.pixelSize: 14
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("Version") + "  " + coreDeck.getVersion()
                color: Theme.textMuted
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: width < 680 ? 1 : 2
        columnSpacing: 14
        rowSpacing: 14

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 170
            radius: 12
            color: Theme.bgSurface
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 9
                Text { text: qsTr("What it does"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: qsTr("Create separate Instances with their own ports and settings. Organize servers in Profiles, build proxy chains, edit generated JSON configurations, and monitor connection status and traffic.")
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 170
            radius: 12
            color: Theme.bgSurface
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 9
                Text { text: qsTr("Supported components"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: qsTr("Xray-core and sing-box power proxy Instances. Tor is managed as a separate service. Supported protocol and transport options depend on the selected core.")
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 150
            radius: 12
            color: Theme.bgSurface
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 9
                Text { text: qsTr("Application details"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
                GridLayout {
                    columns: 2
                    columnSpacing: 18
                    rowSpacing: 7
                    Text { text: qsTr("Application version"); color: Theme.textMuted }
                    Text { text: coreDeck.getVersion(); color: Theme.textMain; font.family: "monospace" }
                    Text { text: qsTr("Qt runtime"); color: Theme.textMuted }
                    Text { text: coreDeck.qtRuntimeVersion(); color: Theme.textMain; font.family: "monospace" }
                    Text { text: qsTr("Platform"); color: Theme.textMuted }
                    Text { text: Qt.platform.os; color: Theme.textMain }
                    Text { text: qsTr("License"); color: Theme.textMuted }
                    Text { text: "MIT"; color: Theme.textMain }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 150
            radius: 12
            color: Theme.bgSurface
            border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 9
                Text { text: qsTr("Technology"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: qsTr("Built with Qt 6, Qt Quick / QML, C++20 and SQLite. The interface uses Qt Quick Controls; no Qt Widgets are used. Qt is dynamically linked and has separate LGPL/third-party license terms; see the licenses directory shipped with this package.")
                }
            }
        }
    }
}
