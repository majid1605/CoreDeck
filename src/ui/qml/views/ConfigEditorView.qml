import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "config"
    spacing: 10

    property string selectedInstanceId: ""
    property string savedText: ""
    property string previousText: ""
    property string pendingInstanceId: ""
    property string pendingView: ""
    property bool pendingExit: false
    readonly property bool dirty: area.text !== savedText
    readonly property var editableInstances: App.instancesData.filter(i => i.core === "Xray" || i.core === "sing-box")
    readonly property string previousKey: "previousConfig." + selectedInstanceId

    function loadInstance(id) {
        const target = editableInstances.find(i => i.id === id)
        if (!target) return false
        selectedInstanceId = id
        coreDeck.openConfigEditorFromUi(id, "raw")
        area.text = coreDeck.getConfigEditorTextFromUi()
        savedText = area.text
        previousText = fileReader.value(previousKey, "")
        return true
    }

    function requestInstance(id) {
        if (!id || id === selectedInstanceId) return
        if (dirty) {
            pendingInstanceId = id
            pendingView = ""
            pendingExit = false
            unsavedDialog.open()
        } else {
            loadInstance(id)
        }
    }

    function saveOverride() {
        if (!selectedInstanceId) return false
        coreDeck.setConfigEditorTextFromUi(area.text)
        coreDeck.validateConfigEditorFromUi()
        if (!coreDeck.configEditorValid) return false
        if (!coreDeck.saveConfigEditorFromUi(false)) return false
        previousText = savedText
        fileReader.setValue(previousKey, previousText)
        savedText = area.text
        return true
    }

    function discardDraft() {
        if (selectedInstanceId) loadInstance(selectedInstanceId)
    }

    function continuePending() {
        const nextId = pendingInstanceId
        const nextView = pendingView
        const shouldExit = pendingExit
        pendingInstanceId = ""
        pendingView = ""
        pendingExit = false
        if (nextId) {
            loadInstance(nextId)
        } else if (nextView) {
            App.activeView = nextView
        } else if (shouldExit) {
            Qt.quit()
        }
    }

    function resolveSave() {
        if (!saveOverride()) return
        unsavedDialog.close()
        continuePending()
    }

    function resolveDiscard() {
        discardDraft()
        unsavedDialog.close()
        continuePending()
    }

    function requestExit() {
        if (!dirty) {
            Qt.quit()
            return
        }
        pendingInstanceId = ""
        pendingView = ""
        pendingExit = true
        unsavedDialog.open()
    }

    function restorePrevious() {
        if (!previousText.length) return
        const target = previousText
        coreDeck.setConfigEditorTextFromUi(target)
        coreDeck.validateConfigEditorFromUi()
        if (!coreDeck.configEditorValid) return
        if (coreDeck.saveConfigEditorFromUi(false)) {
            previousText = savedText
            fileReader.setValue(previousKey, previousText)
            savedText = target
            area.text = target
        }
    }

    onVisibleChanged: {
        if (visible) {
            if (!selectedInstanceId || !editableInstances.some(i => i.id === selectedInstanceId)) {
                if (editableInstances.length) loadInstance(editableInstances[0].id)
            }
        } else if (dirty) {
            pendingView = App.activeView
            pendingInstanceId = ""
            pendingExit = false
            App.activeView = "config"
            unsavedDialog.open()
        }
    }

    Card {
        title: "Configuration editor"
        helpText: "Choose an instance below. The editor loads and saves only that instance's generated or overridden core configuration."
        Layout.fillWidth: true
        Flow {
            width: parent.width
            spacing: 8
            Repeater {
                model: view.editableInstances
                delegate: ActionButton {
                    required property var modelData
                    width: Math.min(220, parent.width)
                    text: modelData.name + " · " + modelData.core
                    variant: modelData.id === view.selectedInstanceId ? "primary" : "secondary"
                    onClicked: view.requestInstance(modelData.id)
                }
            }
        }
        Label {
            visible: view.editableInstances.length === 0
            text: "Create an Xray or sing-box instance to edit its configuration."
            color: Theme.textMuted
            wrapMode: Text.Wrap
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Label {
            text: {
                const item = view.editableInstances.find(i => i.id === view.selectedInstanceId)
                return item ? "Config — " + item.name : "No instance selected"
            }
            font.bold: true
            color: Theme.textMain
            Layout.fillWidth: true
        }
        Label {
            visible: view.dirty
            text: "● Unsaved changes"
            color: Theme.warning
        }
        ActionButton { text: "Import JSON"; enabled: !!view.selectedInstanceId; onClicked: importDialog.open() }
        ActionButton { text: "Export JSON"; enabled: !!view.selectedInstanceId; onClicked: exportDialog.open() }
        ActionButton { text: "Validate with Core"; enabled: !!view.selectedInstanceId; onClicked: { coreDeck.setConfigEditorTextFromUi(area.text); coreDeck.validateConfigEditorWithCoreFromUi() } }
        ActionButton { text: "Save"; enabled: !!view.selectedInstanceId && view.dirty; variant: "primary"; onClicked: view.saveOverride() }
        ActionButton {
            text: "Restore previous"
            enabled: !!view.selectedInstanceId && !view.dirty && view.previousText.length > 0 && view.previousText !== area.text
            onClicked: App.confirmRequested("Config", "Restore the previous saved configuration version?", () => view.restorePrevious())
        }
        ActionButton {
            text: "Back to Generated"
            enabled: !!view.selectedInstanceId
            variant: "danger"
            onClicked: App.confirmRequested("Config", "Discard this instance's manual override and return to generated configuration?", () => {
                if (view.dirty) view.discardDraft()
                coreDeck.discardConfigOverrideFromUi()
                view.loadInstance(view.selectedInstanceId)
            })
        }
    }

    Label {
        text: coreDeck.configEditorStatus + "  " + coreDeck.configEditorCoreStatus
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: coreDeck.configEditorValid ? Theme.success : Theme.warning
    }

    ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 280
        TextArea {
            id: area
            enabled: !!view.selectedInstanceId
            font.family: "monospace"
            selectByMouse: true
            wrapMode: TextEdit.NoWrap
            background: Rectangle { color: Theme.bgConsole; border.color: view.dirty ? Theme.warning : Theme.border }
            color: Theme.textMain
            onTextChanged: {
                if (view.selectedInstanceId && text !== coreDeck.getConfigEditorTextFromUi())
                    coreDeck.setConfigEditorTextFromUi(text)
            }
        }
    }

    Dialog {
        id: unsavedDialog
        modal: true
        title: "Unsaved configuration changes"
        standardButtons: Dialog.NoButton
        closePolicy: Popup.NoAutoClose
        anchors.centerIn: Overlay.overlay
        width: Math.min(440, parent ? parent.width - 32 : 440)
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "This configuration has changes that have not been saved. Save them before continuing, discard them, or stay in the editor."
                color: Theme.textMain
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "Cancel"; onClicked: { view.pendingInstanceId = ""; view.pendingView = ""; view.pendingExit = false; unsavedDialog.close() } }
                Button { text: "Discard"; onClicked: view.resolveDiscard() }
                Button { text: "Save"; highlighted: true; onClicked: view.resolveSave() }
            }
        }
    }

    FileDialog {
        id: importDialog
        title: "Import Core configuration"
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON files (*.json)", "All files (*)"]
        onAccepted: {
            coreDeck.importConfigEditorFromUi(selectedFile)
            area.text = coreDeck.getConfigEditorTextFromUi()
        }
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
