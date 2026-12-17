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
    property string previousText: ""
    property string savedText: ""
    readonly property string previousKey: "previousConfig." + instanceId
    function load() {
        if (visible && instanceId) {
            coreDeck.openConfigEditorFromUi(instanceId, "raw")
            area.text = coreDeck.getConfigEditorTextFromUi()
            savedText = area.text
            previousText = fileReader.value(previousKey, "")
        }
    }
    function push() { coreDeck.setConfigEditorTextFromUi(area.text) }
    function rememberSavedVersion() {
        if (!instanceId) return
        previousText = savedText
        fileReader.setValue(previousKey, previousText)
    }
    function saveOverride() {
        push()
        coreDeck.validateConfigEditorFromUi()
        if (!coreDeck.configEditorValid) return
        rememberSavedVersion()
        coreDeck.saveConfigEditorFromUi(false)
        savedText = area.text
    }
    function restorePrevious() {
        if (!previousText.length) return
        const target = previousText
        rememberSavedVersion()
        area.text = target
        push()
        coreDeck.validateConfigEditorFromUi()
        if (!coreDeck.configEditorValid) {
            area.text = savedText
            push()
            return
        }
        coreDeck.saveConfigEditorFromUi(false)
        savedText = target
        load()
    }
    onVisibleChanged: load()
    onInstanceIdChanged: load()

    RowLayout {
        Label { text: "Config — " + App.getActiveInstance().name; font.bold: true; Layout.fillWidth: true }
        ActionButton { text: "Import JSON"; onClicked: importDialog.open() }
        ActionButton { text: "Export JSON"; onClicked: { view.push(); exportDialog.open() } }
        ActionButton { text: "Validate"; onClicked: { view.push(); coreDeck.validateConfigEditorFromUi() } }
        ActionButton { text: "Save Override"; variant: "primary"; onClicked: view.saveOverride() }
        ActionButton { text: "Restore previous"; enabled: view.previousText.length > 0 && view.previousText !== area.text; onClicked: App.confirmRequested("Config", "Restore the previous saved configuration version?", () => view.restorePrevious()) }
        ActionButton { text: "Back to Generated"; variant: "danger"; onClicked: App.confirmRequested("Config", "Discard the manual override?", () => { view.rememberSavedVersion(); coreDeck.discardConfigOverrideFromUi(); view.load() }) }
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
        onAccepted: { coreDeck.importConfigEditorFromUi(selectedFile); area.text = coreDeck.getConfigEditorTextFromUi(); view.push() }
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
