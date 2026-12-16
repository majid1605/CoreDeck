import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "config"
    spacing: 8
    readonly property string instanceId: App.getActiveInstance().id
    function load() { if (visible && instanceId) { coreDeck.openConfigEditorFromUi(instanceId, "raw"); area.text = coreDeck.getConfigEditorTextFromUi() } }
    function push() { coreDeck.setConfigEditorTextFromUi(area.text) }
    onVisibleChanged: load()
    onInstanceIdChanged: load()

    RowLayout {
        Label { text: "Config — " + App.getActiveInstance().name; font.bold: true; Layout.fillWidth: true }
        ActionButton { text: "Import JSON"; onClicked: importDialog.open() }
        ActionButton { text: "Export JSON"; onClicked: { view.push(); exportDialog.open() } }
        ActionButton { text: "Validate"; onClicked: { view.push(); coreDeck.validateConfigEditorFromUi() } }
        ActionButton { text: "Save Override"; variant: "primary"; onClicked: { view.push(); coreDeck.saveConfigEditorFromUi(false) } }
        ActionButton { text: "Back to Generated"; variant: "danger"; onClicked: App.confirmRequested("Config", "Discard the manual override?", () => { coreDeck.discardConfigOverrideFromUi(); view.load() }) }
    }
    Label { text: coreDeck.configEditorStatus + "  " + coreDeck.configEditorCoreStatus; Layout.fillWidth: true; wrapMode: Text.Wrap; color: coreDeck.configEditorValid ? Theme.success : Theme.warning }
    ScrollView {
        Layout.fillWidth: true
        Layout.preferredHeight: 440
        TextArea { id: area; font.family: "monospace"; selectByMouse: true; background: Rectangle { color: Theme.bgConsole; border.color: Theme.border } }
    }
    FileDialog {
        id: importDialog
        title: "Import Core configuration"
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON files (*.json)", "All files (*)"]
        onAccepted: coreDeck.importConfigEditorFromUi(selectedFile)
    }
    FileDialog {
        id: exportDialog
        title: "Export Core configuration"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: ["JSON files (*.json)"]
        onAccepted: coreDeck.exportConfigEditorFromUi(selectedFile)
    }
}
