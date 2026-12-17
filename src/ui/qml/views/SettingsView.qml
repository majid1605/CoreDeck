import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "settings"
    spacing: 12

    // Settings organized by categories
    readonly property var categories: [
        {
            id: "general",
            title: "General",
            items: [
                ["closeToTray", "Close button keeps CoreDeck in the tray", "1", "b"],
                ["startMinimized", "Start hidden in the tray", "0", "b"],
                ["confirmExit", "Confirm before exit", "1", "b"],
                ["language", "Language", "system", "c", ["system", "en", "fa", "zh", "ru", "tr"]]
            ]
        },
        {
            id: "network",
            title: "Network & Testing",
            items: [
                ["tcpParallel", "Parallel TCP tests (1-256)", "64", "t"],
                ["tcpTimeoutMs", "TCP test timeout (ms)", "3000", "t"],
                ["defaultDns", "DNS for new instances", "1.1.1.1, 8.8.8.8", "t"],
                ["ipCheckMinutes", "Exit IP check interval (minutes)", "5", "t"],
                ["lanDirect", "New instances: LAN direct", "1", "b"],
                ["irDirect", "New instances: .ir domains direct", "0", "b"]
            ]
        },
        {
            id: "api",
            title: "IP API",
            items: [
                ["apiUrl", "IP API URL ({key} is replaced by the key)", "https://ipinfo.io/json?token={key}", "t"],
                ["apiKey", "IP API key", "", "t"],
                ["apiHeader", "API key header (optional, e.g. Authorization)", "", "t"]
            ]
        },
        {
            id: "ui",
            title: "Appearance",
            items: [
                ["themePreset", "Theme preset", "dark-blue", "c", Theme.presets],
                ["followSystem", "Follow system light/dark appearance", "0", "b"],
                ["toolbarVisible", "Show toolbar", "1", "b"],
                ["toolbarStyle", "Toolbar style", "0", "c", ["iconOnly", "textOnly", "iconAndText"]]
            ]
        }
    ]

    property string activeCategory: "general"
    property var draft: ({})

    function load() {
        const d = {}
        for (const cat of categories) {
            for (const i of cat.items) {
                if (i[3] === "c") {
                    d[i[0]] = fileReader.value(i[0], i[4][0]) // combo box default is first option
                } else {
                    d[i[0]] = fileReader.value(i[0], i[2])
                }
            }
        }
        d.followSystem = coreDeck.followSystem ? "1" : "0"
        draft = d
    }

    function save() {
        for (const cat of categories) {
            for (const i of cat.items) {
                fileReader.setValue(i[0], view.draft[i[0]])
            }
        }
        coreDeck.setAppearancePreferenceFromUi("followSystem", draft.followSystem === "1")
        // Apply theme preset if changed
        if (draft.followSystem === "1") {
            Theme.dark = !coreDeck.systemPrefersLight
            fileReader.setValue("themePreset", "")
            fileReader.setDarkTheme(Theme.dark)
        } else if (draft.themePreset) {
            Theme.applyPreset(draft.themePreset)
            fileReader.setValue("themeAccent", Theme.accent)
            fileReader.setDarkTheme(Theme.dark)
        }
        load()
        App.revision++
    }

    onVisibleChanged: if (visible) load()

    Text { text: "Settings"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }

    // Category tabs
    RowLayout {
        spacing: 4
        Repeater {
            model: view.categories
            delegate: ActionButton {
                required property var modelData
                text: modelData.title
                variant: view.activeCategory === modelData.id ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: view.activeCategory = modelData.id
            }
        }
    }

    // Settings content
    Card {
        Layout.fillWidth: true
        ColumnLayout {
            spacing: 12
            Repeater {
                model: view.categories.find(c => c.id === view.activeCategory)?.items || []
                delegate: RowLayout {
                    required property var modelData
                    spacing: 12
                    Label {
                        text: modelData[1]
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.pixelSize: 13
                    }
                    Switch {
                        visible: modelData[3] === "b"
                        checked: view.draft[modelData[0]] === "1"
                        onToggled: view.draft[modelData[0]] = checked ? "1" : "0"
                    }
                    TextField {
                        visible: modelData[3] === "t"
                        Layout.preferredWidth: 300
                        text: view.draft[modelData[0]] || ""
                        onTextEdited: view.draft[modelData[0]] = text
                        background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
                        color: Theme.textMain
                        placeholderTextColor: Theme.textDim
                    }
                    ComboBox {
                        visible: modelData[3] === "c"
                        enabled: modelData[0] !== "themePreset" || view.draft.followSystem !== "1"
                        Layout.preferredWidth: 300
                        model: Array.isArray(modelData[4]) ? modelData[4] : modelData[4].map(x => x.name)
                        textRole: Array.isArray(modelData[4]) && typeof modelData[4][0] === "object" ? "name" : undefined
                        currentIndex: {
                            const val = view.draft[modelData[0]]
                            const opts = Array.isArray(modelData[4]) ? modelData[4] : modelData[4].map(x => x.name)
                            if (typeof opts[0] === "object") {
                                return opts.findIndex(x => x.name === val)
                            }
                            return opts.indexOf(val)
                        }
                        onActivated: {
                            const opts = Array.isArray(modelData[4]) ? modelData[4] : modelData[4].map(x => x.name)
                            if (typeof opts[currentIndex] === "object") {
                                view.draft[modelData[0]] = opts[currentIndex].name
                            } else {
                                view.draft[modelData[0]] = opts[currentIndex]
                            }
                        }
                        contentItem: Text { text: parent.displayText; font.pixelSize: 12; color: Theme.textMain; verticalAlignment: Text.AlignVCenter; leftPadding: 10 }
                        background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
                        delegate: ItemDelegate {
                            required property string modelData
                            width: parent.width
                            text: typeof modelData === "object" ? modelData.name : modelData
                        }
                    }
                }
            }
        }
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.textMuted
        text: "Backups include the database and a companion .sqlite.files folder containing preferences, Instance files, logs and Tor service data. Keep both together."
        font.pixelSize: 11
    }

    // Action buttons
    RowLayout {
        ActionButton { text: "Fetch IP details with API"; onClicked: App.checkWithApi(App.getActiveInstance().id) }
        ActionButton { text: "Backup Data"; onClicked: coreDeck.backupDataFromUi() }
        ActionButton { text: "Restore Data"; onClicked: coreDeck.restoreDataFromUi() }
        Item { Layout.fillWidth: true }
        ActionButton { text: "Cancel"; onClicked: view.load() }
        ActionButton { text: "Apply"; variant: "primary"; onClicked: view.save() }
    }
}