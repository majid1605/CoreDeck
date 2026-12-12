import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck
import QtQuick.Dialogs
import Qt.labs.platform as Platform

ApplicationWindow {
    id: window
    width: 1240
    height: 800
    minimumWidth: 960
    minimumHeight: 620
    visible: true
    title: "CoreDeck — Multi-Instance Proxy Manager"
    color: Theme.bgCanvas

    palette.window: Theme.bgElevated
    palette.windowText: Theme.textMain
    palette.base: Theme.bgCanvas
    palette.text: Theme.textMain
    palette.button: Theme.bgElevated
    palette.buttonText: Theme.textMain
    palette.highlight: Theme.primary
    palette.highlightedText: "#ffffff"
    palette.light: Theme.bgHover
    palette.midlight: Theme.bgHover
    palette.mid: Theme.border
    palette.dark: Theme.textMuted
    palette.placeholderText: Theme.textDim

    property string importTarget: ""
    property bool quitting: false
    function toTray() { if (tray.available) window.hide(); else window.showMinimized() }
    function restore() { window.show(); window.raise(); window.requestActivate() }
    onClosing: close => { if (!quitting && tray.available && fileReader.value("closeToTray", "1") === "1") { close.accepted = false; window.hide() } }
    Component.onCompleted: { Theme.dark = fileReader.darkTheme(); if (tray.available && fileReader.value("startMinimized", "0") === "1") Qt.callLater(window.hide) }

    Platform.SystemTrayIcon {
        id: tray
        visible: true
        icon.source: "qrc:/CoreDeck/ui/qml/tray.png"
        tooltip: "CoreDeck"
        onActivated: window.restore()
        menu: Platform.Menu {
            Platform.MenuItem { text: "Show"; onTriggered: window.restore() }
            Platform.MenuItem { text: "Start All"; onTriggered: App.toggleAllInstances(true) }
            Platform.MenuItem { text: "Stop All"; onTriggered: App.toggleAllInstances(false) }
            Platform.MenuItem { text: "Exit"; onTriggered: { window.quitting = true; Qt.quit() } }
        }
    }

    TextEdit { id: clip; visible: false }
    FileDialog {
        id: fileDialog
        title: "Select server file"
        nameFilters: ["Text files (*.txt *.conf)", "All files (*)"]
        onAccepted: App.importText(fileReader.read(selectedFile), window.importTarget)
    }
    FileDialog {
        id: restoreDialog
        title: "Select backup file to restore"
        nameFilters: ["SQLite database (*.sqlite)", "All files (*)"]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            if (!coreDeck.restoreDataFromFile(selectedFile)) {
                // Error is shown via operationCompleted signal
            }
        }
    }
    InfoDialog { id: message }

    Shortcut { sequence: "Ctrl+N"; onActivated: App.newInstanceRequested() }
    Shortcut { sequence: "Ctrl+V"; onActivated: App.importFromClipboard() }
    Shortcut { sequence: "F5"; onActivated: App.testAllLatency() }
    Shortcut { sequence: "F11"; onActivated: App.fullScreenRequested() }

    Connections {
        target: App
        function onServerEditRequested(profId, serverId) { serverEditor.openFor(profId, serverId) }
        function onChainEditRequested(profId, serverId) { chainDialog.openFor(profId, serverId) }
        function onInfoRequested(title, body) { message.show(title, body) }
        function onConfirmRequested(title, body, action) { message.show(title, body, action) }
        function onClipboardRequested(profId) { clip.text = ""; clip.paste(); App.importText(clip.text, profId) }
        function onFileRequested(profId) { window.importTarget = profId; fileDialog.open() }
        function onNewInstanceRequested() { newInstanceDialog.open() }
        function onNewServerRequested() { serverEditor.openNew(App.manualTarget(App.targetProfileId)); App.targetProfileId = "" }
        function onNewProfileRequested() { newProfileDialog.open() }
        function onAboutRequested() { aboutDialog.open() }
        function onInstanceSettingsRequested(instId) { App.selectInstance(instId); App.activeView = "instances" }
        function onFullScreenRequested() {
            window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
        }
        function onRestoreRequested() { restoreDialog.open() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { text: "CoreDeck"; color: Theme.textMain; font.bold: true; Layout.fillWidth: true; Layout.margins: 10 }
            ActionButton { text: Theme.dark ? "☀ Light" : "🌙 Dark"; onClicked: { Theme.dark = !Theme.dark; fileReader.setDarkTheme(Theme.dark) } }
            ActionButton { text: "▼ Tray"; Layout.rightMargin: 8; Layout.leftMargin: 6; onClicked: window.toTray() }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Sidebar { Layout.fillHeight: true }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0


                ScrollView {
                    id: scroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    contentHeight: pages.implicitHeight + 32
                    clip: true

                    ColumnLayout {
                        id: pages
                        width: scroll.availableWidth - 32
                        x: 16
                        y: 16
                        spacing: 16

                        DashboardView { Layout.fillWidth: true }
                        InstanceManagerView { Layout.fillWidth: true }
                        ProfileManagerView { Layout.fillWidth: true }
                        CoreManagerView { Layout.fillWidth: true }
                        TrafficView { Layout.fillWidth: true }
                        LogsView { Layout.fillWidth: true }
                        SettingsView { Layout.fillWidth: true }
                        StatisticsView { Layout.fillWidth: true }
                        HelpView { Layout.fillWidth: true }
                        ConfigEditorView { Layout.fillWidth: true }
                    }
                }
            }
        }

        AppStatusBar { Layout.fillWidth: true }
    }

    NewInstanceDialog { id: newInstanceDialog }
    ServerEditorDialog { id: serverEditor }
    NewProfileDialog { id: newProfileDialog }
    AboutDialog { id: aboutDialog }
    ChainDialog { id: chainDialog }
    ApiResultDialog { id: apiResultDialog }
}
