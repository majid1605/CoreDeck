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
            title: qsTr("General"),
            items: [
                ["closeToTray", "Close button keeps CoreDeck in the tray", "1", "b"],
                ["startMinimized", "Start hidden in the tray", "0", "b"],
                ["confirmExit", "Confirm before exit", "1", "b"],
            ]
        },
        {
            id: "network",
            title: qsTr("Network & Testing"),
            items: [
                ["tcpParallel", "Parallel TCP tests (1-256)", "64", "t"],
                ["tcpTimeoutMs", "TCP test timeout (ms)", "3000", "t"],
                ["tcpTestUrl", "TCP ping target URL (blank uses each server address; URL path is ignored)", "", "t"],
                ["realTestUrl", "Real tunnel verification URL", "https://cp.cloudflare.com/generate_204", "t"],
                ["speedTestUrl", "Speed test download URL", "https://speed.cloudflare.com/__down?bytes=5000000", "t"],
                ["defaultDns", "DNS for new instances", "1.1.1.1, 8.8.8.8", "t"],
                ["ipCheckMinutes", "Exit IP check interval (minutes)", "5", "t"],
                ["lanDirect", "New instances: LAN direct", "1", "b"],
                ["irDirect", "New instances: .ir domains direct", "0", "b"]
            ]
        },
        {
            id: "api",
            title: qsTr("IP API"),
            items: [
                ["apiUrl", "IP API URL ({key} is replaced by the key)", "https://ipinfo.io/json?token={key}", "t"],
                ["apiKey", "IP API key", "", "t"],
                ["apiHeader", "API key header (optional, e.g. Authorization)", "", "t"]
            ]
        },
        {
            id: "ui",
            title: qsTr("Appearance"),
            items: [
                ["themePreset", "Theme preset", "dark-purple", "c", Theme.presets],
                ["themeAccent", "Accent color", "purple", "c", [
                    { id: "blue", name: qsTr("Blue") }, { id: "green", name: qsTr("Green") },
                    { id: "purple", name: qsTr("Purple") }, { id: "orange", name: qsTr("Orange") },
                    { id: "red", name: qsTr("Red") }, { id: "teal", name: qsTr("Teal") }
                ]],
                ["followSystem", "Follow system light/dark appearance", "0", "b"],
                ["toolbarVisible", "Show toolbar", "1", "b"],
                ["toolbarStyle", "Toolbar style", "0", "c", ["iconOnly", "textOnly", "iconAndText"]]
            ]
        },
        {
            id: "shortcuts",
            title: qsTr("Keyboard Shortcuts"),
            items: [
                ["shortcutNewInstance", "Create instance", "Ctrl+N", "t"],
                ["shortcutImportClipboard", "Import from clipboard", "Ctrl+V", "t"],
                ["shortcutPingAll", "Ping all servers", "F5", "t"],
                ["shortcutFullscreen", "Toggle fullscreen", "F11", "t"],
                ["shortcutSettings", "Open Settings", "Ctrl+S", "t"],
                ["shortcutSearch", "Focus global search", "Ctrl+F", "t"],
                ["shortcutNewProfile", "Create profile", "Ctrl+Shift+N", "t"],
                ["shortcutStopAll", "Stop all instances", "Ctrl+Shift+S", "t"],
                ["shortcutRefreshSubscriptions", "Refresh subscriptions", "Ctrl+Shift+R", "t"],
                ["shortcutCloseDialogs", "Close active dialog", "Escape", "t"]
            ]
        },
        {
            id: "subscriptions",
            title: qsTr("Subscriptions"),
            items: [
                ["subscriptions/allowInsecureHttp", "Allow insecure http subscription URLs", "0", "b"]
            ]
        },
        {
            id: "data",
            title: qsTr("Data & Backup"),
            items: []
        }
    ]

    property string activeCategory: "general"
    property var draft: ({})
    property string validationError: ""

    function setDraftValue(key, value) {
        const next = Object.assign({}, draft)
        next[key] = String(value)
        draft = next
    }

    function applyAppearanceDraft() {
        const selectedPreset = Theme.presets.find(preset =>
            preset.id === String(draft.themePreset || "") || preset.name === String(draft.themePreset || ""))
        const accent = String(draft.themeAccent || "purple")
        if (!Theme.accents[accent]) {
            validationError = qsTr("Select a valid accent color.")
            return false
        }

        const followSystem = draft.followSystem === "1"
        if (followSystem) {
            Theme.dark = !coreDeck.systemPrefersLight
            fileReader.setValue("themePreset", "")
        } else if (selectedPreset) {
            Theme.dark = selectedPreset.dark
            fileReader.setValue("themePreset", selectedPreset.id)
        }

        Theme.accent = accent
        fileReader.setValue("themeAccent", accent)
        fileReader.setDarkTheme(Theme.dark)
        coreDeck.setAppearancePreferencesFromUi({
            followSystem: followSystem,
            toolbarVisible: draft.toolbarVisible === "1",
            toolbarStyle: draft.toolbarStyle
        })
        App.revision++
        return true
    }

    function optionsFor(item) {
        if (!item || item.length < 5 || item[4] === undefined || item[4] === null)
            return []
        const value = item[4]
        return Array.isArray(value) ? value : []
    }

    function selectedOptionText(item) {
        if (!item || item.length < 5) return ""
        const options = optionsFor(item)
        const selected = String(draft[item[0]] === undefined ? "" : draft[item[0]])
        for (const option of options) {
            if (option && typeof option === "object") {
                if (String(option.id || option.name || "") === selected)
                    return String(option.label || option.name || option.id || "")
            } else if (String(option) === selected) {
                return String(option)
            }
        }
        return selected
    }

    function load() {
        const d = {}
        for (const cat of categories) {
            for (const i of cat.items) {
                if (i[0] === "toolbarVisible") {
                    d[i[0]] = coreDeck.toolbarVisible ? "1" : "0"
                } else if (i[0] === "toolbarStyle") {
                    const styles = ["iconOnly", "textOnly", "iconAndText"]
                    const styleIndex = Math.max(0, Math.min(2, Number(coreDeck.toolbarStyle) || 0))
                    d[i[0]] = styles[styleIndex]
                } else if (i[0] === "themeAccent") {
                    d[i[0]] = fileReader.value(i[0], Theme.accent || "purple")
                } else if (i[3] === "c") {
                    const options = optionsFor(i)
                    const firstOption = options.length ? options[0] : ""
                    const defaultValue = firstOption && typeof firstOption === "object" ? (firstOption.id || firstOption.name) : firstOption
                    d[i[0]] = fileReader.value(i[0], i[0] === "themePreset" ? "dark-purple" : defaultValue)
                    if (i[0] === "themePreset") {
                        const storedPreset = String(d[i[0]] || "")
                        const match = Theme.presets.find(preset => preset.id === storedPreset || preset.name === storedPreset)
                        // A blank preset means the toolbar theme toggle selected a custom
                        // dark/light mode. Reflect the live theme instead of silently
                        // resetting it to Dark Blue when Settings is opened or saved.
                        const livePreset = Theme.presets.find(preset =>
                            preset.dark === Theme.dark && preset.accent === Theme.accent)
                        d[i[0]] = match ? match.id : (livePreset ? livePreset.id : "")
                    }
                } else {
                    d[i[0]] = fileReader.value(i[0], i[2])
                }
            }
        }
        d.followSystem = coreDeck.followSystem ? "1" : "0"
        d.language = fileReader.value("language", "system")
        draft = d
        validationError = ""
    }

    function resetDefaults() {
        const category = categories.find(cat => cat.id === activeCategory)
        if (!category) return
        const defaults = Object.assign({}, draft)
        if (category.id === "general") defaults.language = "system"
        for (const item of category.items) {
            if (item[3] === "c") {
                const options = optionsFor(item)
                const firstOption = options.length ? options[0] : ""
                defaults[item[0]] = item[0] === "themePreset" || item[0] === "themeAccent"
                    ? item[2]
                    : (firstOption && typeof firstOption === "object" ? (firstOption.id || firstOption.name) : firstOption)
            } else {
                defaults[item[0]] = item[2]
            }
        }
        if (category.id === "ui") defaults.followSystem = "0"
        draft = defaults
        validationError = ""
        if (category.id === "ui") applyAppearanceDraft()
    }

    function validateDraft(categoryId) {
        if (categoryId === "network") {
            const parallel = Number(draft.tcpParallel)
            if (!Number.isInteger(parallel) || parallel < 1 || parallel > 256)
                return "Parallel TCP tests must be an integer between 1 and 256."
            const timeout = Number(draft.tcpTimeoutMs)
            if (!Number.isInteger(timeout) || timeout < 250 || timeout > 60000)
                return "TCP test timeout must be between 250 and 60000 milliseconds."
            const ipInterval = Number(draft.ipCheckMinutes)
            if (!Number.isInteger(ipInterval) || ipInterval < 1 || ipInterval > 1440)
                return "Exit IP check interval must be between 1 and 1440 minutes."
            for (const key of ["tcpTestUrl", "realTestUrl", "speedTestUrl"]) {
                const value = String(draft[key] || "").trim()
                if (key === "tcpTestUrl" && value.length === 0) continue
                if (!/^https?:\/\/[^\s/?#]+(?:[/?#][^\s]*)?$/i.test(value))
                    return "Test URLs must be valid HTTP or HTTPS URLs."
            }
            const dnsText = String(draft.defaultDns === undefined || draft.defaultDns === null ? "" : draft.defaultDns)
            const dnsParts = dnsText.split(",")
            if (dnsParts.length === 0)
                return "DNS for new instances must contain comma-separated, non-empty server entries."
            for (let i = 0; i < dnsParts.length; ++i) {
                if (dnsParts[i].trim().length === 0)
                    return "DNS for new instances must contain comma-separated, non-empty server entries."
            }
        }
        if (categoryId === "shortcuts") {
            const values = ["shortcutNewInstance", "shortcutImportClipboard", "shortcutPingAll", "shortcutFullscreen",
                "shortcutSettings", "shortcutSearch", "shortcutNewProfile", "shortcutStopAll",
                "shortcutRefreshSubscriptions", "shortcutCloseDialogs"].map(key => String(draft[key] || "").trim().toLowerCase())
            if (values.some(value => value.length === 0)) return "Every shortcut must have a key sequence."
            const validSequence = /^(?:(?:ctrl|alt|shift|meta)\+)*(?:[a-z0-9]|f(?:[1-9]|1[0-2])|escape|space|tab|backspace|delete|insert|home|end|pageup|pagedown|left|right|up|down)$/i
            if (values.some(value => !validSequence.test(value))) return "Use standard key sequences such as Ctrl+N, Ctrl+Shift+N, F5 or Escape."
            if (new Set(values).size !== values.length) return "Each shortcut must use a unique key sequence."
        }
        if (categoryId === "api") {
            const apiUrl = String(draft.apiUrl || "").trim()
            if (!(apiUrl.startsWith("https://") || apiUrl.startsWith("http://")) || apiUrl.indexOf(" ") >= 0)
                return "IP API URL must be a valid HTTP or HTTPS URL."
            if (String(draft.apiKey || "").trim().length > 0
                && apiUrl.indexOf("{key}") < 0
                && String(draft.apiHeader || "").trim().length === 0)
                return "Provide {key} in the API URL or configure an API key header."
            if (String(draft.apiHeader || "").indexOf("\n") >= 0
                || String(draft.apiHeader || "").indexOf("\r") >= 0)
                return "API key header must be a single line."
        }
        if (categoryId === "ui") {
            if (!["iconOnly", "textOnly", "iconAndText"].includes(String(draft.toolbarStyle)))
                return "Select a valid toolbar style."
            if (String(draft.themePreset || "") !== "" && !Theme.presets.some(preset => preset.id === draft.themePreset) && draft.followSystem !== "1")
                return "Select a valid theme preset."
            if (!["blue", "green", "purple", "orange", "red", "teal"].includes(String(draft.themeAccent)))
                return "Select a valid accent color."
        }
        return ""
    }

    function saveCategory(categoryId) {
        validationError = validateDraft(categoryId)
        if (validationError.length > 0) return false
        const category = categories.find(cat => cat.id === categoryId)
        if (!category) return false
        // Apply language before persisting the draft. A failed catalog load must
        // leave both the active language and its saved preference unchanged.
        if (categoryId === "general" && !languageManager.setLanguage(String(draft.language || "en"))) {
            validationError = "Could not load the selected language."
            return false
        }
        for (const item of category.items)
            fileReader.setValue(item[0], view.draft[item[0]])
        if (categoryId === "general") fileReader.setValue("language", String(view.draft.language || "system"))
        if (categoryId === "ui" && !applyAppearanceDraft())
            return false
        App.revision++
        return true
    }

    onVisibleChanged: if (visible) load()

    Text { text: qsTr("Settings"); color: Theme.textMain; font.pixelSize: 22; font.bold: true }

    // Category tabs
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: view.categories
            delegate: ActionButton {
                required property var modelData
                text: modelData.title
                variant: view.activeCategory === modelData.id ? "primary" : "secondary"
                onClicked: view.activeCategory = modelData.id
            }
        }
    }

    RowLayout {
        visible: view.activeCategory === "general"
        Layout.fillWidth: true
        Label { text: qsTr("Language"); color: Theme.textMain; Layout.fillWidth: true }
        ComboBox {
            id: languageSelector
            Layout.preferredWidth: 280
            model: [
                { value: "system", label: qsTr("System language") },
                { value: "en", label: "English" },
                { value: "fa", label: "فارسی" },
                { value: "ru", label: "Русский" },
                { value: "zh_CN", label: "中文" }
            ]
            textRole: "label"
            currentIndex: Math.max(0, model.findIndex(option => option.value === view.draft.language))
            onActivated: if (currentIndex >= 0) view.setDraftValue("language", model[currentIndex].value)
            contentItem: Text { text: parent.displayText; color: Theme.textMain; verticalAlignment: Text.AlignVCenter; leftPadding: 10 }
            background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
        }
    }

    // Theme preview is driven by the same singleton used by every page and control.
    Rectangle {
        visible: view.activeCategory === "ui"
        Layout.fillWidth: true
        Layout.preferredHeight: 76
        radius: 10
        color: Theme.bgElevated
        border.color: Theme.border
        RowLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12
            Rectangle {
                width: 42; height: 42; radius: 10
                color: {
                    const p = Theme.presets.find(x => x.id === String(view.draft.themePreset || ""))
                    const accent = String(view.draft.themeAccent || (p ? p.accent : Theme.accent))
                    return Theme.accents[accent] ? Theme.accents[accent].primary : Theme.primary
                }
                Text { anchors.centerIn: parent; text: "Aa"; color: "#ffffff"; font.bold: true; font.pixelSize: 17 }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text {
                    text: {
                        const p = Theme.presets.find(x => x.id === String(view.draft.themePreset || ""))
                        const accent = String(view.draft.themeAccent || Theme.accent)
                        return (p ? p.name : qsTr("Custom appearance")) + " · " + accent
                    }
                    color: Theme.textMain
                    font.bold: true
                }
                Text {
                    text: view.draft.followSystem === "1" ? qsTr("Following the system appearance") : qsTr("Appearance changes are applied immediately")
                    color: Theme.textMuted
                    font.pixelSize: 11
                }
            }
            Rectangle { width: 20; height: 20; radius: 10; color: Theme.bgCanvas; border.color: Theme.border }
            Rectangle { width: 20; height: 20; radius: 6; color: Theme.bgSurface; border.color: Theme.border }
            Rectangle { width: 20; height: 20; radius: 6; color: Theme.primary }
        }
    }

    Card {
        visible: view.activeCategory === "ui"
        Layout.fillWidth: true
        title: qsTr("Dark themes")
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: Theme.presets.filter(preset => preset.dark)
                delegate: Rectangle {
                    required property var modelData
                    width: 158; height: 62; radius: 8
                    color: view.draft.themePreset === modelData.id ? Theme.bgHover : Theme.bgCanvas
                    border.width: view.draft.themePreset === modelData.id ? 2 : 1
                    border.color: view.draft.themePreset === modelData.id ? Theme.primary : Theme.border
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 8; spacing: 8
                        Rectangle { width: 24; height: 40; radius: 5; color: "#090d18"; border.color: "#303b56"
                            Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 4; height: 5; color: Theme.accents[modelData.accent].primary; radius: 2 } }
                        ColumnLayout { Layout.fillWidth: true
                            Text { text: modelData.name; color: Theme.textMain; font.pixelSize: 12; font.bold: true }
                            Text { text: modelData.accent; color: Theme.textMuted; font.pixelSize: 10 }
                        }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                        onClicked: { view.setDraftValue("themePreset", modelData.id); view.setDraftValue("themeAccent", modelData.accent); view.setDraftValue("followSystem", "0"); view.applyAppearanceDraft() } }
                }
            }
        }
    }
    Card {
        visible: view.activeCategory === "ui"
        Layout.fillWidth: true
        title: qsTr("Light themes")
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: Theme.presets.filter(preset => !preset.dark)
                delegate: Rectangle {
                    required property var modelData
                    width: 158; height: 62; radius: 8
                    color: view.draft.themePreset === modelData.id ? Theme.bgHover : Theme.bgCanvas
                    border.width: view.draft.themePreset === modelData.id ? 2 : 1
                    border.color: view.draft.themePreset === modelData.id ? Theme.primary : Theme.border
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 8; spacing: 8
                        Rectangle { width: 24; height: 40; radius: 5; color: "#f4f6fa"; border.color: "#d3d9e4"
                            Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 4; height: 5; color: Theme.accents[modelData.accent].primary; radius: 2 } }
                        ColumnLayout { Layout.fillWidth: true
                            Text { text: modelData.name; color: Theme.textMain; font.pixelSize: 12; font.bold: true }
                            Text { text: modelData.accent; color: Theme.textMuted; font.pixelSize: 10 }
                        }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                        onClicked: { view.setDraftValue("themePreset", modelData.id); view.setDraftValue("themeAccent", modelData.accent); view.setDraftValue("followSystem", "0"); view.applyAppearanceDraft() } }
                }
            }
        }
    }
    Card {
        visible: view.activeCategory === "ui"
        Layout.fillWidth: true
        title: qsTr("Accent color")
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [{id:"blue",label:qsTr("Blue")},{id:"green",label:qsTr("Green")},{id:"purple",label:qsTr("Purple")},{id:"orange",label:qsTr("Orange")},{id:"red",label:qsTr("Red")},{id:"teal",label:qsTr("Teal")}]
                delegate: Rectangle {
                    required property var modelData
                    width: 108; height: 40; radius: 8
                    color: view.draft.themeAccent === modelData.id ? Theme.bgHover : Theme.bgCanvas
                    border.width: view.draft.themeAccent === modelData.id ? 2 : 1
                    border.color: view.draft.themeAccent === modelData.id ? Theme.primary : Theme.border
                    RowLayout { anchors.fill: parent; anchors.margins: 7; spacing: 7
                        Rectangle { width: 18; height: 18; radius: 9; color: Theme.accents[modelData.id].primary }
                        Text { text: modelData.label; color: Theme.textMain; font.pixelSize: 11 }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                        onClicked: { view.setDraftValue("themeAccent", modelData.id); view.applyAppearanceDraft() } }
                }
            }
        }
    }
    Card {
        visible: view.activeCategory === "ui"
        Layout.fillWidth: true
        title: qsTr("Toolbar icon and label layout")
        Flow {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [{id:"iconOnly",symbol:"⌂  ◉  ⚙",label:qsTr("Icons only")},{id:"textOnly",symbol:"Home  Profiles  Settings",label:qsTr("Text only")},{id:"iconAndText",symbol:"⌂ Home   ◉ Profiles",label:qsTr("Icons + text")}]
                delegate: Rectangle {
                    required property var modelData
                    width: 180; height: 60; radius: 8
                    color: view.draft.toolbarStyle === modelData.id ? Theme.bgHover : Theme.bgCanvas
                    border.width: view.draft.toolbarStyle === modelData.id ? 2 : 1
                    border.color: view.draft.toolbarStyle === modelData.id ? Theme.primary : Theme.border
                    ColumnLayout { anchors.fill: parent; anchors.margins: 7; spacing: 3
                        Text { text: modelData.symbol; color: Theme.primary; font.pixelSize: 12; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter }
                        Text { text: modelData.label; color: Theme.textMain; font.pixelSize: 11; Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter }
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                        onClicked: { view.setDraftValue("toolbarStyle", modelData.id); view.applyAppearanceDraft() } }
                }
            }
        }
    }

    // Settings content
    Card {
        visible: view.activeCategory !== "data"
        title: qsTr("Settings")
        helpText: qsTr("Edit the options in the selected category. Save this section to apply only these settings.")
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 12
            Repeater {
                model: (view.categories.find(c => c.id === view.activeCategory)?.items || []).filter(item => view.activeCategory !== "ui" || !["themePreset", "themeAccent", "toolbarStyle"].includes(item[0]))
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12
                    Label {
                        text: qsTr(modelData[1])
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.pixelSize: 13
                    }
                    Switch {
                        visible: modelData[3] === "b"
                        checked: view.draft[modelData[0]] === "1"
                        onToggled: { view.setDraftValue(modelData[0], checked ? "1" : "0"); if (view.activeCategory === "ui") view.applyAppearanceDraft() }
                    }
                    TextField {
                        visible: modelData[3] === "t"
                        Layout.preferredWidth: 300
                        text: view.draft[modelData[0]] || ""
                        onTextEdited: view.setDraftValue(modelData[0], text)
                        background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
                        color: Theme.textMain
                        placeholderTextColor: Theme.textDim
                    }
                    Item {
                        id: choiceControl
                        property string settingKey: modelData[0]
                        visible: modelData[3] === "c"
                        enabled: modelData[0] !== "themePreset" || view.draft.followSystem !== "1"
                        Layout.preferredWidth: 300
                        Layout.preferredHeight: 38
                        Button {
                            id: choiceButton
                            anchors.fill: parent
                            text: view.selectedOptionText(modelData)
                            font.pixelSize: 12
                            display: AbstractButton.TextOnly
                            onClicked: choicesPopup.open()
                            contentItem: RowLayout {
                                spacing: 8
                                Text {
                                    Layout.fillWidth: true
                                    text: choiceButton.text
                                    color: Theme.textMain
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                    verticalAlignment: Text.AlignVCenter
                                }
                                Text { text: "▾"; color: Theme.textMuted; font.pixelSize: 13 }
                            }
                            background: Rectangle {
                                color: Theme.bgCanvas
                                border.color: choiceButton.down ? Theme.primary : Theme.border
                                radius: 6
                            }
                        }
                        Popup {
                            id: choicesPopup
                            y: parent.height + 3
                            width: parent.width
                            padding: 4
                            height: Math.min(280, choicesList.contentHeight + padding * 2)
                            modal: false
                            focus: true
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                            background: Rectangle {
                                color: Theme.bgElevated
                                border.color: Theme.border
                                radius: 7
                            }
                            contentItem: ListView {
                                id: choicesList
                                clip: true
                                model: view.optionsFor(modelData)
                                boundsBehavior: Flickable.StopAtBounds
                                delegate: ItemDelegate {
                                    required property var modelData
                                    width: choicesList.width
                                    text: typeof modelData === "object"
                                        ? (modelData.label || modelData.name || modelData.id)
                                        : String(modelData)
                                    highlighted: (typeof modelData === "object"
                                        ? (modelData.id || modelData.name) : String(modelData))
                                        === String(view.draft[choiceControl.settingKey] || "")
                                    onClicked: {
                                        const selected = typeof modelData === "object"
                                            ? (modelData.id || modelData.name) : String(modelData)
                                        view.setDraftValue(choiceControl.settingKey, selected)
                                        if (view.activeCategory === "ui") {
                                            if (choiceControl.settingKey === "themePreset") {
                                                const preset = Theme.presets.find(entry => entry.id === selected)
                                                if (preset) view.setDraftValue("themeAccent", preset.accent)
                                            }
                                            view.applyAppearanceDraft()
                                        }
                                        choicesPopup.close()
                                    }
                                    contentItem: Text {
                                        text: parent.text
                                        color: Theme.textMain
                                        font.pixelSize: 12
                                        verticalAlignment: Text.AlignVCenter
                                        elide: Text.ElideRight
                                    }
                                    background: Rectangle {
                                        color: parent.highlighted ? Theme.bgHover : "transparent"
                                        radius: 4
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Label {
        visible: view.validationError.length > 0
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Theme.danger
        text: qsTr(view.validationError)
        font.pixelSize: 12
    }

    Card {
        visible: view.activeCategory === "data"
        Layout.fillWidth: true
        title: "Backup & Restore"
        helpText: "Back up the database together with its companion files folder. Keep both parts in the same location when moving a backup."
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("Backups include the database and a companion .sqlite.files folder containing preferences, Instance files, logs and Tor service data. Keep both together.")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ActionButton { Layout.preferredWidth: 115; text: qsTr("Backup Data"); onClicked: coreDeck.backupDataFromUi() }
            ActionButton { Layout.preferredWidth: 115; text: qsTr("Restore Data"); onClicked: coreDeck.restoreDataFromUi() }
            Item { Layout.fillWidth: true }
        }
    }

    // Keep actions relevant to the selected category only.
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ActionButton { visible: view.activeCategory === "api"; Layout.preferredWidth: 155; text: qsTr("Fetch IP details with API"); onClicked: { const instance = App.getActiveInstance(); if (instance) App.checkWithApi(instance.id) } }
        ActionButton { visible: view.activeCategory !== "data"; Layout.preferredWidth: 120; text: qsTr("Reset category"); onClicked: resetDialog.open() }
        ActionButton { visible: view.activeCategory !== "data" && view.activeCategory !== "ui"; Layout.preferredWidth: 90; text: qsTr("Cancel"); onClicked: view.load() }
        ActionButton { visible: view.activeCategory !== "data"; Layout.preferredWidth: 170; text: qsTr("Save section") + " · " + (view.categories.find(c => c.id === view.activeCategory)?.title || ""); variant: "primary"; onClicked: view.saveCategory(view.activeCategory) }
        Item { Layout.fillWidth: true }
    }

    Dialog {
        id: resetDialog
        title: qsTr("Reset settings to defaults?")
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        Label {
            text: qsTr("This resets the settings shown here. Existing Profiles, Instances, Servers and Core files are not changed.")
            wrapMode: Text.Wrap
            width: 360
        }
        onAccepted: view.resetDefaults()
    }
}