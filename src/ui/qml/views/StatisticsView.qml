import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    visible: App.activeView === "statistics"
    spacing: 8
    Label { text: "Statistics"; font.pixelSize: 14; font.bold: true }
    Repeater {
        model: App.instancesData
        delegate: Rectangle {
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: 48
            radius: 8
            color: Theme.bgSurface
            border.color: Theme.border
            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                Label { text: modelData.name; Layout.fillWidth: true; font.bold: true }
                Label { text: "Upload  " + modelData.totalUpGb; Layout.preferredWidth: 160; color: Theme.primary }
                Label { text: "Download  " + modelData.totalDownGb; Layout.preferredWidth: 180; color: Theme.success }
                Label { text: "CPU " + modelData.cpuPct + "  •  " + modelData.memMb; color: Theme.textMuted }
            }
        }
    }
}
