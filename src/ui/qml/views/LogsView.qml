import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck
import QtQuick.Dialogs

ColumnLayout {
    id: view
    visible: App.activeView === "logs" || App.activeView === "tor-logs"
    spacing: 10
    property bool paused: false
    property string selectedSource: "active"
    property var levels: ({ debug: true, info: true, warn: true, error: true })
    property var lines: []

    function sourceId() {
        if (selectedSource === "app") return ""
        if (selectedSource === "tor") return App.torServiceData.id
        if (selectedSource === "active") return App.getActiveInstance().id
        return selectedSource
    }
    function sourceLabel() {
        if (selectedSource === "app") return "CoreDeck events"
        if (selectedSource === "tor") return "Tor Service"
        if (selectedSource === "active") return "Active instance"
        const item = App.instancesData.find(i => i.id === selectedSource)
        return item ? item.name : "Instance"
    }
    function clean(l) { return l.replace(/[\x00-\x08\x0b-\x1f\x7f-\x9f]/g, "·") }
    function level(l) {
        const m = l.match(/\[(Debug|Info|Warning|Error)\]/i)
        if (m) return ({ debug: "debug", info: "info", warning: "warn", error: "error" })[m[1].toLowerCase()]
        const s = l.toLowerCase()
        return s.indexOf("error") >= 0 || s.indexOf("fail") >= 0 ? "error"
            : s.indexOf("warn") >= 0 ? "warn" : s.indexOf("debug") >= 0 ? "debug" : "info"
    }
    function reload() {
        if (!visible || paused) return
        const y = list.contentY
        const q = search.text.toLowerCase()
        const id = sourceId()
        let raw = ""
        if (selectedSource === "app") raw = coreDeck.getAppLogsFromUi(1000)
        else if (id) raw = coreDeck.getInstanceLogsFromUi(id, 1000)
        lines = String(raw).split("\n").map(clean).filter(l => l && levels[level(l)] && l.toLowerCase().indexOf(q) >= 0)
        if (follow.checked) Qt.callLater(list.positionViewAtEnd); else list.contentY = y
    }
    function clearSelected() {
        coreDeck.clearLogsFromUi(sourceId(), selectedSource === "app" ? "CoreDeck events" : "core")
        reload()
    }
    onVisibleChanged: { if (visible && App.activeView === "tor-logs") selectedSource = "tor"; reload() }
    onLevelsChanged: reload()
    onSelectedSourceChanged: reload()
    Connections {
        target: App
        function onLogTickChanged() { view.reload() }
        function onActiveInstanceIdChanged() { if (view.selectedSource === "active") view.reload() }
    }
    FileDialog {
        id: save
        fileMode: FileDialog.SaveFile
        defaultSuffix: "log"
        onAccepted: coreDeck.exportLogsFromUi(view.sourceId(), view.selectedSource === "app" ? "CoreDeck events" : "core", selectedFile)
    }

    ColumnLayout {
        Text { text: App.activeView === "tor-logs" ? "Tor · Service Logs" : "Logs"; color: Theme.textMain; font.pixelSize: 22; font.bold: true; Layout.fillWidth: true }
        Text { text: view.sourceLabel(); color: Theme.textMuted }
        ActionButton { text: view.paused ? "▶ Resume" : "❚❚ Pause"; onClicked: { view.paused = !view.paused; view.reload() } }
        ActionButton { text: "Clear"; onClicked: view.clearSelected() }
        ActionButton { text: "Export"; onClicked: save.open() }
    }
    ColumnLayout {
        visible: App.activeView === "logs"
        Layout.fillWidth: true
        spacing: 6
        ActionButton { text: "CoreDeck events"; variant: view.selectedSource === "app" ? "primary" : "secondary"; onClicked: view.selectedSource = "app" }
        ActionButton { visible: App.torServiceData.enabled; text: "Tor Service"; variant: view.selectedSource === "tor" ? "primary" : "secondary"; onClicked: view.selectedSource = "tor" }
        Repeater {
            model: App.instancesData
            delegate: ActionButton {
                required property var modelData
                text: modelData.name
                variant: view.sourceId() === modelData.id && view.selectedSource !== "app" ? "primary" : "secondary"
                onClicked: view.selectedSource = modelData.id
            }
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
        Layout.fillHeight: true
        Layout.minimumHeight: 280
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
