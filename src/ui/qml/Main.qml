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
    property string pendingWireGuardProfileId: ""
    property string pendingWireGuardContent: ""
    property string pendingWireGuardSourceName: ""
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
        if (coreDeck.followSystem) {
            Theme.dark = !coreDeck.systemPrefersLight
            fileReader.setDarkTheme(Theme.dark)
        } else if (savedPresetEntry) {
            Theme.applyPreset(savedPresetEntry.id)
            fileReader.setValue("themePreset", savedPresetEntry.id)
        } else {
            Theme.dark = fileReader.darkTheme()
        }
        const savedAccent = String(fileReader.value("themeAccent", "purple"))
        Theme.accent = Theme.accents[savedAccent] ? savedAccent : "purple"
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
        onAccepted: App.importText(fileReader.read(selectedFile), window.importTarget, selectedFile.toString().split("/").pop())
    }
    Dialog {
        id: wireGuardImportDialog
        title: qsTr("Import WireGuard / AmneziaWG configuration")
        modal: true
        width: Math.min(560, window.width - 40)
        standardButtons: Dialog.NoButton
        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Choose the exact protocol generation from the source provider. CoreDeck will reject unsupported fields instead of guessing.")
            }
            Label { text: qsTr("Configuration generation"); color: Theme.textMain }
            ComboBox {
                id: wireGuardGeneration
                Layout.fillWidth: true
                textRole: "label"
                valueRole: "value"
                model: [
                    { "label": qsTr("Standard WireGuard"), "value": "" },
                    { "label": qsTr("AmneziaWG 2.0"), "value": "2.0" },
                    { "label": qsTr("AmneziaWG 3.x"), "value": "3.x" }
                ]
                currentIndex: 0
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.warning
                text: qsTr("DNS from the file is reported as a warning and must be configured in Profile network settings. Shell hooks and unknown fields are rejected.")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: wireGuardImportDialog.close() }
                Button {
                    text: qsTr("Import peers")
                    highlighted: true
                    onClicked: {
                        const imported = coreDeck.importWireGuardConfigFromUi(
                            window.pendingWireGuardProfileId,
                            window.pendingWireGuardContent,
                            wireGuardGeneration.currentValue,
                            window.pendingWireGuardSourceName)
                        if (imported >= 0) {
                            if (imported > 0) App.revision++
                            wireGuardImportDialog.close()
                        }
                    }
                }
            }
        }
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

    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutNewInstance", "Ctrl+N") : "Ctrl+N"
        onActivated: App.newInstanceRequested()
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutImportClipboard", "Ctrl+V") : "Ctrl+V"
        onActivated: App.importFromClipboard()
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutPingAll", "F5") : "F5"
        onActivated: App.testAllLatency()
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutFullscreen", "F11") : "F11"
        onActivated: App.fullScreenRequested()
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutSettings", "Ctrl+S") : "Ctrl+S"
        onActivated: App.activeView = "settings"
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutSearch", "Ctrl+F") : "Ctrl+F"
        onActivated: { App.activeView = "dashboard"; Qt.callLater(() => globalSearch.forceActiveFocus()) }
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutNewProfile", "Ctrl+Shift+N") : "Ctrl+Shift+N"
        onActivated: App.newProfileRequested()
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutStopAll", "Ctrl+Shift+S") : "Ctrl+Shift+S"
        onActivated: App.toggleAllInstances(false)
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutRefreshSubscriptions", "Ctrl+Shift+R") : "Ctrl+Shift+R"
        onActivated: App.refreshAllSubscriptionsFromUi(App.manualTarget(App.targetProfileId))
    }
    Shortcut {
        sequence: App.revision >= 0 ? fileReader.value("shortcutCloseDialogs", "Escape") : "Escape"
        onActivated: { if (newInstanceDialog.visible) newInstanceDialog.close(); if (serverEditor.visible) serverEditor.close(); if (newProfileDialog.visible) newProfileDialog.close(); if (chainDialog.visible) chainDialog.close(); if (apiResultDialog.visible) apiResultDialog.close(); if (wireGuardImportDialog.visible) wireGuardImportDialog.close() }
    }

    Connections {
        target: App
        function onServerEditRequested(profId, serverId) { serverEditor.openFor(profId, serverId) }
        function onChainEditRequested(profId, serverId) { chainDialog.openFor(profId, serverId) }
        function onInfoRequested(title, body) { message.show(title, body) }
        function onConfirmRequested(title, body, action) { confirmDialog.show(title, body, action, "danger") }
        function onClipboardRequested(profId) { clip.text = ""; clip.paste(); App.importText(clip.text, profId) }
        function onFileRequested(profId) { window.importTarget = profId; fileDialog.open() }
        function onWireGuardImportRequested(profId, content, sourceName) {
            window.pendingWireGuardProfileId = profId
            window.pendingWireGuardContent = content
            window.pendingWireGuardSourceName = sourceName
            wireGuardGeneration.currentIndex = 0
            wireGuardImportDialog.open()
        }
        function onNewInstanceRequested() { newInstanceDialog.open() }
        function onNewServerRequested() { serverEditor.openNew(App.manualTarget(App.targetProfileId)); App.targetProfileId = "" }
        function onNewProfileRequested() { newProfileDialog.open() }
        function onAboutRequested() { App.activeView = "about" }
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
            border.width: 1
            border.color: Theme.border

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
                    MenuItem { text: qsTr("Dark Blue"); onTriggered: window.applyThemePreset("dark-blue") }
                    MenuItem { text: qsTr("Dark Green"); onTriggered: window.applyThemePreset("dark-green") }
                    MenuItem { text: qsTr("Dark Purple"); onTriggered: window.applyThemePreset("dark-purple") }
                    MenuItem { text: qsTr("Dark Orange"); onTriggered: window.applyThemePreset("dark-orange") }
                    MenuItem { text: qsTr("Dark Teal"); onTriggered: window.applyThemePreset("dark-teal") }
                    MenuItem { text: qsTr("Dark Red"); onTriggered: window.applyThemePreset("dark-red") }
                    MenuItem { text: qsTr("Light Blue"); onTriggered: window.applyThemePreset("light-blue") }
                    MenuItem { text: qsTr("Light Green"); onTriggered: window.applyThemePreset("light-green") }
                    MenuItem { text: qsTr("Light Purple"); onTriggered: window.applyThemePreset("light-purple") }
                    MenuItem { text: qsTr("Light Orange"); onTriggered: window.applyThemePreset("light-orange") }
                    MenuItem { text: qsTr("Light Red"); onTriggered: window.applyThemePreset("light-red") }
                    MenuItem { text: qsTr("Light Teal"); onTriggered: window.applyThemePreset("light-teal") }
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
                Layout.preferredWidth: App.sidebarCollapsed ? 56 : 238
                Layout.minimumWidth: App.sidebarCollapsed ? 56 : 238
                visible: !App.sidebarCollapsed || App.sidebarCollapsed
                Sidebar { anchors.fill: parent; collapsed: App.sidebarCollapsed }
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
                        WarpManagerView { Layout.fillWidth: true }
                        CoreManagerView { Layout.fillWidth: true }
                        TrafficView { Layout.fillWidth: true }
                        LogsView { Layout.fillWidth: true }
                        SettingsView { Layout.fillWidth: true }
                        StatisticsView { Layout.fillWidth: true }
                        HelpView { Layout.fillWidth: true }
                        AboutView { Layout.fillWidth: true }
                        ConfigEditorView { id: configEditorView; Layout.fillWidth: true }
                    }
                }
            }
        }

        AppStatusBar { Layout.fillWidth: true; visible: App.activeView !== "dashboard" }
    }

    NewInstanceDialog { id: newInstanceDialog; rtl: window.rtlUi }
    ServerEditorDialog { id: serverEditor; rtl: window.rtlUi }
    NewProfileDialog { id: newProfileDialog; rtl: window.rtlUi }
    ChainDialog { id: chainDialog; rtl: window.rtlUi }
    ApiResultDialog { id: apiResultDialog; rtl: window.rtlUi }
}
