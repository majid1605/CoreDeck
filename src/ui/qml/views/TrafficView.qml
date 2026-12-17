import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "traffic"
    spacing: 14
    function last(a) { return a.length ? a[a.length - 1].toFixed(2) : "0.00" }
    readonly property real sum: App.instancesData.reduce((s, i) => s + i.up + i.down, 0)
    Text { text: "Traffic Monitor"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
    RowLayout {
        spacing: 12
        Stat { label: "Download now"; value: view.last(App.downHistory) + " MB/s" }
        Stat { label: "Upload now"; value: view.last(App.upHistory) + " MB/s"; tint: Theme.success }
        Stat { label: "Total"; value: (view.sum / 1073741824).toFixed(2) + " GB" }
        Stat { label: "Running instances"; value: String(App.instancesData.filter(i => i.running).length) }
    }
    Card {
        title: "Download, last 60 seconds"
        Spark { Layout.fillWidth: true; Layout.preferredHeight: 130; points: App.downHistory }
        Text { text: "Upload"; color: Theme.textMuted }
        Spark { Layout.fillWidth: true; Layout.preferredHeight: 60; points: App.upHistory; line: Theme.success }
    }
    Card {
        title: "Per instance"
        Repeater {
            model: App.instancesData
            delegate: ColumnLayout {
                required property var modelData
                readonly property var spd: App.speeds[modelData.id] || ({ up: 0, down: 0 })
                readonly property real share: view.sum ? (modelData.up + modelData.down) / view.sum : 0
                RowLayout {
                    Text { text: modelData.name; color: Theme.textMain; Layout.fillWidth: true }
                    Text { text: "↓ " + spd.down.toFixed(2) + "  ↑ " + spd.up.toFixed(2) + " MB/s    " + ((modelData.up + modelData.down) / 1073741824).toFixed(2) + " GB · " + Math.round(share * 100) + "%"; color: Theme.textMuted; font.family: "monospace" }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 6; radius: 3; color: Theme.bgElevated
                    Rectangle { width: parent.width * share; height: 6; radius: 3; color: Theme.primary } }
            }
        }
    }
}
