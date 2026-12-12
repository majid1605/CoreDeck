import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

import QtQuick.Dialogs

ColumnLayout {
    id: view
    visible: App.activeView === "logs"
    spacing: 10
    property bool paused: false
    property var levels: ({ debug: true, info: true, warn: true, error: true })
    property var lines: []
    function clean(l) { return l.replace(/[\x00-\x08\x0b-\x1f\x7f-\x9f]/g, "·") }
    function level(l) {
        const m = l.match(/\[(Debug|Info|Warning|Error)\]/i)
        if (m) return ({ debug: "debug", info: "info", warning: "warn", error: "error" })[m[1].toLowerCase()]
        const s = l.toLowerCase(); return s.indexOf("error") >= 0 || s.indexOf("fail") >= 0 ? "error" : s.indexOf("warn") >= 0 ? "warn" : s.indexOf("debug") >= 0 ? "debug" : "info" }
    function reload() {
        if (!visible || paused) return
        const y = list.contentY
        const q = search.text.toLowerCase()
        const raw = String(coreDeck.getInstanceLogsFromUi(App.getActiveInstance().id, 500)).split("\n")
        lines = raw.map(clean).filter(l => l && levels[level(l)] && l.toLowerCase().indexOf(q) >= 0)
        if (follow.checked) Qt.callLater(list.positionViewAtEnd); else list.contentY = y
    }
    onVisibleChanged: reload()
    onLevelsChanged: reload()
    Connections { target: App; function onLogTickChanged() { view.reload() } function onActiveInstanceIdChanged() { view.reload() } }
    FileDialog { id: save; fileMode: FileDialog.SaveFile; defaultSuffix: "log"; onAccepted: if (!fileReader.write(selectedFile, view.lines.join("\n"))) App.infoRequested("Logs", "Could not write the file.") }

    RowLayout {
        Text { text: "Logs"; color: Theme.textMain; font.pixelSize: 22; font.bold: true; Layout.fillWidth: true }
        ActionButton { text: view.paused ? "▶ Resume" : "❚❚ Pause"; onClicked: { view.paused = !view.paused; view.reload() } }
        ActionButton { text: "Clear"; onClicked: { App.clearLogs(); view.paused = false; view.reload() } }
        ActionButton { text: "Export"; onClicked: save.open() }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: App.instancesData
            delegate: ActionButton { required property var modelData; text: modelData.name; variant: modelData.id === App.activeInstanceId ? "primary" : "secondary"; onClicked: App.selectInstance(modelData.id) }
        }
    }
    RowLayout {
        Repeater {
            model: ["debug", "info", "warn", "error"]
            delegate: ActionButton {
                required property string modelData
                text: modelData.toUpperCase()
                variant: view.levels[modelData] ? "primary" : "secondary"
                onClicked: { const n = Object.assign({}, view.levels); n[modelData] = !n[modelData]; view.levels = n }
            }
        }
        TextField { id: search; Layout.fillWidth: true; placeholderText: "Filter log lines"; onTextChanged: view.reload() }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 420
        color: Theme.bgConsole
        border.color: Theme.border
        radius: 8
        ListView {
            id: list
            anchors.fill: parent
            anchors.margins: 8
            clip: true
            model: view.lines
            ScrollBar.vertical: ScrollBar {}
            delegate: Text {
                required property string modelData
                width: list.width - 12
                text: modelData
                wrapMode: Text.WrapAnywhere
                font.family: "monospace"
                color: ({ error: Theme.danger, warn: Theme.warning, debug: Theme.textDim, info: Theme.textMain })[view.level(modelData)]
            }
        }
    }
    RowLayout {
        Text { text: view.lines.length + " lines"; color: Theme.textMuted; Layout.fillWidth: true }
        Switch { id: follow; text: "Auto-scroll"; checked: true }
    }
}
