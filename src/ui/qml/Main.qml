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
    minimumWidth: 640
    minimumHeight: 540
    visible: true
    title: "CoreDeck v" + coreDeck.getVersion() + " — " + qsTr("Multi-Instance Proxy Manager")
    color: Theme.bgCanvas
    LayoutMirroring.enabled: rtlUi
    LayoutMirroring.childrenInherit: true

    onWidthChanged: App.checkResponsive(width)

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
    readonly property int toolbarMode: Number(coreDeck.toolbarStyle)
    readonly property bool rtlUi: {
        App.revision
        const selected = String(languageManager.language || "en").toLowerCase()
        const language = selected === "system" ? String(Qt.locale().name).slice(0, 2).toLowerCase() : selected
        return ["fa", "ar", "he", "ur"].indexOf(language) >= 0
    }
    function toTray() { if (tray.available) window.hide(); else window.showMinimized() }
    function restore() { window.show(); window.raise(); window.requestActivate() }
    function applyThemePreset(presetId) {
        Theme.applyPreset(presetId)
        fileReader.setValue("themePreset", presetId)
        fileReader.setValue("themeAccent", Theme.accent)
        coreDeck.setAppearancePreferenceFromUi("followSystem", false)
        fileReader.setDarkTheme(Theme.dark)
    }
    onClosing: close => {
        if (!quitting && configEditorView.dirty) {
            close.accepted = false
            configEditorView.requestExit()
            return
        }
        if (!quitting && tray.available && fileReader.value("closeToTray", "1") === "1") {
            close.accepted = false
            window.hide()
            return
        }
        if (!quitting && fileReader.value("confirmExit", "1") === "1") {
            close.accepted = false
            App.confirmRequested("Exit CoreDeck", "Are you sure you want to exit CoreDeck?", () => {
                window.quitting = true
                Qt.quit()
            })
        }
    }
    Component.onCompleted: {
        const savedPreset = String(fileReader.value("themePreset", ""))
        const savedPresetEntry = Theme.presets.find(preset => preset.id === savedPreset || preset.name === savedPreset)
        Theme.accent = String(fileReader.value("themeAccent", "blue"))
        if (coreDeck.followSystem) {
            Theme.dark = !coreDeck.systemPrefersLight
            fileReader.setDarkTheme(Theme.dark)
        } else if (savedPresetEntry) {
            Theme.applyPreset(savedPresetEntry.id)
            fileReader.setValue("themePreset", savedPresetEntry.id)
        } else {
            Theme.dark = fileReader.darkTheme()
        }
        if (tray.available && fileReader.value("startMinimized", "0") === "1") Qt.callLater(window.hide)
        App.checkResponsive(width)
    }

    Platform.SystemTrayIcon {
        id: tray
        visible: true
        icon.source: "qrc:/CoreDeck/ui/qml/tray.png"
        tooltip: "CoreDeck"
        onActivated: window.restore()
        menu: Platform.Menu {
            Platform.MenuItem { text: qsTr("Show"); onTriggered: window.restore() }
            Platform.MenuItem { text: qsTr("Start All"); onTriggered: App.toggleAllInstances(true) }
            Platform.MenuItem { text: qsTr("Stop All"); onTriggered: App.toggleAllInstances(false) }
            Platform.MenuItem { text: qsTr("Exit"); onTriggered: {
                if (configEditorView.dirty) { window.restore(); configEditorView.requestExit() }
                else if (fileReader.value("confirmExit", "1") === "1")
                    App.confirmRequested("Exit CoreDeck", "Are you sure you want to exit CoreDeck?", () => { window.quitting = true; Qt.quit() })
                else { window.quitting = true; Qt.quit() }
            } }
        }
    }

    TextEdit { id: clip; visible: false }
    FileDialog {
        id: fileDialog
        title: qsTr("Import server list or Xray JSON")
        nameFilters: ["Server lists (*.txt *.conf)", "Xray configuration (*.json)", "All files (*)"]
        onAccepted: App.importText(fileReader.read(selectedFile), window.importTarget)
    }
    FileDialog {
        id: restoreDialog
        title: qsTr("Select backup file to restore")
        nameFilters: ["SQLite database (*.sqlite)", "All files (*)"]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            if (!coreDeck.restoreDataFromFile(selectedFile)) {
                // Error is shown via operationCompleted signal
            }
        }
    }
    InfoDialog { id: message; rtl: window.rtlUi }
    ConfirmDialog { id: confirmDialog; rtl: window.rtlUi }

    Shortcut { sequence: "Ctrl+N"; onActivated: App.newInstanceRequested() }
    Shortcut { sequence: "Ctrl+V"; onActivated: App.importFromClipboard() }
    Shortcut { sequence: "F5"; onActivated: App.testAllLatency() }
    Shortcut { sequence: "F11"; onActivated: App.fullScreenRequested() }
    Shortcut { sequence: "Ctrl+S"; onActivated: App.activeView === "settings" ? () => {} : App.activeView = "settings" }
    Shortcut { sequence: "Ctrl+F"; onActivated: App.activeView === "dashboard" ? () => dashboardSearch.focus = true : App.activeView = "dashboard" }
    Shortcut { sequence: "Ctrl+Shift+N"; onActivated: App.newProfileRequested() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: App.toggleAllInstances(false) }
    Shortcut { sequence: "Ctrl+Shift+R"; onActivated: App.refreshAllSubscriptionsFromUi(App.manualTarget(App.targetProfileId)) }
    Shortcut { sequence: "Escape"; onActivated: { if (newInstanceDialog.visible) newInstanceDialog.close(); if (serverEditor.visible) serverEditor.close(); if (newProfileDialog.visible) newProfileDialog.close(); if (chainDialog.visible) chainDialog.close(); if (aboutDialog.visible) aboutDialog.close(); if (apiResultDialog.visible) apiResultDialog.close() } }

    Connections {
        target: App
        function onServerEditRequested(profId, serverId) { serverEditor.openFor(profId, serverId) }
        function onChainEditRequested(profId, serverId) { chainDialog.openFor(profId, serverId) }
        function onInfoRequested(title, body) { message.show(title, body) }
        function onConfirmRequested(title, body, action) { confirmDialog.show(title, body, action, "danger") }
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
    }

    // restoreRequested belongs to the C++ controller, not the App singleton.
    Connections {
        target: coreDeck
        function onRestoreRequested() { restoreDialog.open() }
    }

    ColumnLayout {
        anchors.fill: parent
        LayoutMirroring.enabled: window.rtlUi
        LayoutMirroring.childrenInherit: true
        spacing: 0

        // Toolbar
        Rectangle {
            Layout.fillWidth: true
            height: 40
            visible: coreDeck.toolbarVisible
            color: Theme.bgMenuBar

            // Bottom border
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                Text { text: "CoreDeck"; color: Theme.textMain; font.bold: true; font.pixelSize: 14 }
                Text { text: "v" + coreDeck.getVersion(); color: Theme.textMuted; font.pixelSize: 11; font.family: "monospace" }

                Item { Layout.fillWidth: true }

                // Global search
                TextField {
                    id: globalSearch
                    Layout.preferredWidth: App.compactLayout ? 130 : 220
                    visible: !App.compactLayout
                    placeholderText: qsTr("Search... (Ctrl+F)")
                    background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
                    color: Theme.textMain
                    placeholderTextColor: Theme.textDim
                    onTextEdited: App.globalSearchText = text
                }

                // Theme toggle
                Menu {
                    id: themeMenu
                    MenuItem { text: "Dark Blue"; onTriggered: window.applyThemePreset("dark-blue") }
                    MenuItem { text: "Dark Green"; onTriggered: window.applyThemePreset("dark-green") }
                    MenuItem { text: "Dark Purple"; onTriggered: window.applyThemePreset("dark-purple") }
                    MenuItem { text: "Dark Orange"; onTriggered: window.applyThemePreset("dark-orange") }
                    MenuItem { text: "Dark Teal"; onTriggered: window.applyThemePreset("dark-teal") }
                    MenuItem { text: "Light Blue"; onTriggered: window.applyThemePreset("light-blue") }
                    MenuItem { text: "Light Green"; onTriggered: window.applyThemePreset("light-green") }
                    MenuItem { text: "Light Purple"; onTriggered: window.applyThemePreset("light-purple") }
                }
                ActionButton {
                    text: window.toolbarMode === 1 ? "Theme" : (window.toolbarMode === 2 ? (Theme.dark ? "🌙 Theme" : "☀ Theme") : (Theme.dark ? "🌙" : "☀"))
                    tooltip: qsTr("Theme (click for presets)")
                    onClicked: {
                        Theme.dark = !Theme.dark
                        // A manually toggled mode must take precedence over a previously selected preset.
                        fileReader.setValue("themePreset", "")
                        fileReader.setValue("themeAccent", Theme.accent)
                        coreDeck.setAppearancePreferenceFromUi("followSystem", false)
                        fileReader.setDarkTheme(Theme.dark)
                    }
                    onPressAndHold: themeMenu.open()
                }

                // Tray
                ActionButton { visible: !App.compactLayout; text: window.toolbarMode === 1 ? "Tray" : (window.toolbarMode === 2 ? "▼ Tray" : "▼"); onClicked: window.toTray() }

                // Fullscreen
                ActionButton { visible: !App.compactLayout; text: window.toolbarMode === 1 ? "Fullscreen" : (window.toolbarMode === 2 ? "⛶ Fullscreen" : "⛶"); onClicked: App.fullScreenRequested() }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Sidebar (collapsible on narrow screens)
            Item {
                id: sidebarContainer
                Layout.fillHeight: true
                Layout.preferredWidth: App.sidebarCollapsed ? 56 : 220
                Layout.minimumWidth: App.sidebarCollapsed ? 56 : 220
                visible: !App.sidebarCollapsed || App.sidebarCollapsed
                Sidebar { anchors.fill: parent; collapsed: App.sidebarCollapsed }
            }

            // Toggle sidebar button (shown when collapsed)
            Rectangle {
                width: 44
                height: 44
                visible: App.sidebarCollapsed
                color: "transparent"
                border.color: Theme.border
                radius: 6
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: sidebarContainer.right
                anchors.leftMargin: 4
                MouseArea { anchors.fill: parent; onClicked: App.sidebarCollapsed = false }
                Text { anchors.centerIn: parent; text: "☰"; color: Theme.textMain; font.pixelSize: 18 }
            }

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
                        width: Math.max(0, scroll.availableWidth - (App.compactLayout ? 16 : 32))
                        x: App.compactLayout ? 8 : 16
                        y: App.compactLayout ? 8 : 16
                        spacing: 16

                        DashboardView { Layout.fillWidth: true }
                        InstanceManagerView { Layout.fillWidth: true }
                        TorServiceView { Layout.fillWidth: true }
                        ProfileManagerView { Layout.fillWidth: true }
                        CoreManagerView { Layout.fillWidth: true }
                        TrafficView { Layout.fillWidth: true }
                        LogsView { Layout.fillWidth: true }
                        SettingsView { Layout.fillWidth: true }
                        StatisticsView { Layout.fillWidth: true }
                        HelpView { Layout.fillWidth: true }
                        ConfigEditorView { id: configEditorView; Layout.fillWidth: true }
                    }
                }
            }
        }

        AppStatusBar { Layout.fillWidth: true }
    }

    NewInstanceDialog { id: newInstanceDialog; rtl: window.rtlUi }
    ServerEditorDialog { id: serverEditor; rtl: window.rtlUi }
    NewProfileDialog { id: newProfileDialog; rtl: window.rtlUi }
    AboutDialog { id: aboutDialog; rtl: window.rtlUi }
    ChainDialog { id: chainDialog; rtl: window.rtlUi }
    ApiResultDialog { id: apiResultDialog; rtl: window.rtlUi }
}
