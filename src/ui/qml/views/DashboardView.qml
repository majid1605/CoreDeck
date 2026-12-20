import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "dashboard"
    spacing: 12

    readonly property var all: [App.dashboardTorData].concat(App.warpServiceData.enabled ? [App.dashboardWarpData] : []).concat(App.instancesData)
    readonly property var filteredCards: {
        const query = String(App.globalSearchText || "").trim().toLowerCase()
        if (!query) return all
        return all.filter(item => String(item.name || "").toLowerCase().includes(query) ||
                                  String(item.core || "").toLowerCase().includes(query) ||
                                  String((App.profilesData[item.profileId] || {}).name || "").toLowerCase().includes(query))
    }
    readonly property int running: all.filter(item => item.running).length
    readonly property int gap: 12
    readonly property int columns: Math.max(1, Math.min(4, Math.floor((width + gap) / (270 + gap))))
    readonly property int cardWidth: Math.min(342, Math.floor((width - gap * (columns - 1)) / columns))
    readonly property var active: App.getActiveInstance()
    readonly property var activeProfile: App.profilesData[active.profileId] || null
    readonly property var activeServer: App.getActiveServer()
    readonly property var activeSpeed: App.speeds[active.id] || ({ up: 0, down: 0 })

    function total(key) {
        return all.reduce((sum, item) => sum + Number(item[key] || 0), 0)
    }
    function mb(bytes) { return (Number(bytes || 0) / 1048576).toFixed(1) + " MB" }
    function gb(bytes) { return (Number(bytes || 0) / 1073741824).toFixed(2) + " GB" }
    function serverLabel(server) {
        if (!server) return qsTr("No server selected")
        return server.name + "  ·  " + (server.host || server.addr || "—") + ":" + server.port
    }
    function cardColor(item, index) {
        const saved = item.dashboardColor || ""
        const palette = ["#8B5CF6", "#26B9E8", "#20C997", "#269EE8", "#F5A623", "#A855F7", "#06B6D4", "#22C55E"]
        if (saved.length) return Qt.color(saved)
        return Qt.color(String(item.core).toLowerCase() === "tor" ? "#8B5CF6" : (String(item.core).toLowerCase() === "warp" ? "#7C3AED" : palette[index % palette.length]))
    }
    function cardIcon(item, index) {
        if (String(item.core).toLowerCase() === "tor") return "◉"
        if (String(item.core).toLowerCase() === "warp") return "☁"
        const icons = ["➤", "⬡", "◎", "▣", "ϟ", "☁", "⌁", "◇"]
        return icons[(index - 1 + icons.length) % icons.length]
    }
    function cardStatus(item) {
        if (String(item.core).toLowerCase() === "tor") {
            if (!item.enabled) return qsTr("Not configured")
            if (!item.running) return qsTr("Stopped")
            return item.torBootstrapped ? qsTr("Connected · Always On") : qsTr("Connecting · ") + item.torBootstrapPercent + "%"
        }
        if (String(item.core).toLowerCase() === "warp") {
            if (!item.enabled) return qsTr("Not registered")
            return item.running ? qsTr("Connected · WARP MASQUE") : qsTr("Stopped")
        }
        return item.running ? qsTr("Connected") : qsTr("Disconnected")
    }
    function cardAddress(item) {
        if (String(item.core).toLowerCase() === "tor")
            return item.enabled ? "127.0.0.1:" + item.socksPort : qsTr("Configure Tor service")
        if (String(item.core).toLowerCase() === "warp")
            return "SOCKS5 127.0.0.1:" + item.socksPort + " · " + (item.exitIp || qsTr("Exit IP pending")) + (item.exitCountry ? " · " + item.exitCountry : "")
        const profile = App.profilesData[item.profileId]
        const server = profile ? profile.servers.find(s => s.id === item.activeServerId) : null
        return server ? (server.host || server.addr || "127.0.0.1") + ":" + server.port : "127.0.0.1:" + item.socksPort
    }

    ColorDialog {
        id: colorDialog
        title: qsTr("Instance color")
        property string targetId: ""
        onAccepted: {
            if (!targetId) return
            fileReader.setValue("instanceColor." + targetId, selectedColor.toString().toUpperCase())
            App.revision++
        }
    }
    // Dashboard toolbar
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        TextField {
            id: dashboardSearch
            Layout.fillWidth: true
            Layout.maximumWidth: 480
            Layout.preferredHeight: 42
            placeholderText: qsTr("⌕   Search instances, profiles...")
            color: Theme.textMain
            placeholderTextColor: Theme.textDim
            background: Rectangle {
                radius: 13
                color: Theme.bgElevated
                border.color: dashboardSearch.activeFocus ? Theme.primary : Theme.border
            }
            onTextEdited: App.globalSearchText = text
        }
        Item { Layout.fillWidth: true }
        ActionButton {
            text: "▣  " + qsTr("New Instance")
            variant: "primary"
            onClicked: App.newInstanceRequested()
        }
        ActionButton {
            text: "▤  " + qsTr("New Profile")
            onClicked: App.newProfileRequested()
        }
        ActionButton {
            text: "▥"
            iconOnly: true
            implicitWidth: 36
            implicitHeight: 32
            tooltip: qsTr("Traffic Monitor")
            onClicked: App.activeView = "traffic"
        }
        ActionButton {
            text: "▶"
            iconOnly: true
            implicitWidth: 36
            implicitHeight: 32
            variant: "success"
            tooltip: qsTr("Start All")
            onClicked: App.toggleAllInstances(true)
        }
        ActionButton {
            text: "■"
            iconOnly: true
            implicitWidth: 36
            implicitHeight: 32
            variant: "danger"
            tooltip: qsTr("Stop All")
            onClicked: App.toggleAllInstances(false)
        }
    }

    // Responsive instance tiles
    GridLayout {
        id: instanceGrid
        Layout.fillWidth: true
        columns: view.columns
        columnSpacing: view.gap
        rowSpacing: view.gap

        Repeater {
            model: view.filteredCards
            delegate: Rectangle {
                id: tile
                required property var modelData
                required property int index
                readonly property bool tor: String(modelData.core).toLowerCase() === "tor"
                readonly property bool warp: String(modelData.core).toLowerCase() === "warp"
                readonly property color accent: view.cardColor(modelData, index)
                Layout.fillWidth: true
                Layout.preferredWidth: view.cardWidth
                Layout.minimumWidth: 270
                Layout.maximumWidth: 342
                Layout.preferredHeight: 126
                radius: 13
                color: Qt.tint(Theme.bgSurface, Qt.rgba(accent.r, accent.g, accent.b, (tor || warp) ? 0.30 : 0.10))
                border.width: 1
                border.color: Qt.tint(Theme.border, Qt.rgba(accent.r, accent.g, accent.b, 0.35))
                clip: true

                Rectangle {
                    width: 7
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    radius: 4
                    color: tile.accent
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 14
                    anchors.topMargin: 5
                    anchors.bottomMargin: 5
                    spacing: 1

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Text {
                            text: "⠿"
                            visible: !tile.tor && !tile.warp
                            color: Theme.textDim
                            font.pixelSize: 17
                        }
                        Text {
                            text: view.cardIcon(tile.modelData, tile.index)
                            color: tile.accent
                            font.pixelSize: 20
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: tile.tor ? "★" : "⋮"
                            color: tile.tor ? Theme.warning : Theme.textMuted
                            font.pixelSize: 20
                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (tile.tor) {
                                        colorDialog.targetId = "tor-service"
                                        colorDialog.currentColor = tile.modelData.dashboardColor || "#8B5CF6"
                                        colorDialog.open()
                                    } else tileMenu.open()
                                }
                            }
                        }
                        Menu {
                            id: tileMenu
                            MenuItem {
                                text: qsTr("Choose color")
                                onTriggered: {
                                    colorDialog.targetId = tile.modelData.id
                                    colorDialog.currentColor = tile.modelData.dashboardColor || "#3B82F6"
                                    colorDialog.open()
                                }
                            }
                            MenuItem {
                                text: tile.warp ? qsTr("WARP settings") : qsTr("Instance settings")
                                onTriggered: {
                                    if (tile.warp) App.activeView = "warp"
                                    else App.instanceSettingsRequested(tile.modelData.id)
                                }
                            }
                            MenuItem {
                                visible: !tile.warp
                                text: qsTr("Restart")
                                onTriggered: App.restartInstance(tile.modelData.id)
                            }
                        }
                    }

                    Text {
                        text: tile.modelData.name
                        color: Theme.textMain
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        Layout.leftMargin: 34
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        Layout.leftMargin: 34
                        spacing: 5
                        Rectangle {
                            width: 7; height: 7; radius: 4
                            color: tile.modelData.running ? Theme.success : Theme.textDim
                        }
                        Text {
                            text: view.cardStatus(tile.modelData)
                            color: tile.modelData.running ? Theme.textMuted : Theme.textDim
                            font.pixelSize: 10
                        }
                    }
                    Text {
                        Layout.leftMargin: 34
                        Layout.fillWidth: true
                        text: view.cardAddress(tile.modelData)
                        color: Theme.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    Item { Layout.fillHeight: true }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 34
                        spacing: 8
                        Text {
                            Layout.fillWidth: true
                            text: "↓ " + view.mb((App.speeds[tile.modelData.id] || ({down:0})).down * 1048576)
                            color: Theme.textDim
                            font.pixelSize: 10
                        }
                        ActionButton {
                            text: tile.modelData.running ? "●" : "▶"
                            iconOnly: true
                            implicitWidth: 42
                            implicitHeight: 25
                            variant: tile.modelData.running ? "success" : "primary"
                            tooltip: tile.modelData.running ? qsTr("Stop") : qsTr("Start")
                            onClicked: App.toggleInstance(tile.modelData.id)
                        }
                        ActionButton {
                            visible: tile.tor
                            text: "⚙"
                            iconOnly: true
                            implicitWidth: 36
                            implicitHeight: 29
                            onClicked: App.activeView = "tor"
                        }
                        ActionButton {
                            visible: tile.warp
                            text: "⚙"
                            iconOnly: true
                            implicitWidth: 36
                            implicitHeight: 29
                            onClicked: App.activeView = "warp"
                        }
                        ActionButton {
                            visible: !tile.tor && !tile.warp
                            text: "⚙"
                            iconOnly: true
                            implicitWidth: 36
                            implicitHeight: 29
                            onClicked: App.instanceSettingsRequested(tile.modelData.id)
                        }
                    }
                }
            }
        }
    }

    // Connection and selected-instance configuration
    GridLayout {
        Layout.fillWidth: true
        columns: width < 850 ? 1 : 2
        columnSpacing: 14
        rowSpacing: 12

        Card {
            Layout.fillWidth: true
            Layout.preferredHeight: 210
            title: "◉   " + qsTr("Connection")
            ComboBox {
                id: instancePicker
                Layout.fillWidth: true
                model: App.instancesData
                textRole: "name"
                currentIndex: Math.max(0, App.instancesData.findIndex(item => item.id === App.activeInstanceId))
                onActivated: if (currentIndex >= 0 && currentIndex < model.length) App.selectInstance(model[currentIndex].id)
            }
            Label {
                visible: view.active.core === "Concord"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Concord uses its imported Clash YAML profile for server selection and routing.")
            }
            ComboBox {
                id: serverPicker
                visible: view.active.core !== "Concord"
                Layout.fillWidth: true
                model: view.activeProfile ? view.activeProfile.servers : []
                textRole: "name"
                currentIndex: view.activeProfile ? view.activeProfile.servers.findIndex(server => server.id === view.active.activeServerId) : -1
                enabled: model.length > 0
                onActivated: if (view.activeProfile && currentIndex >= 0) App.selectServer(view.active.profileId, model[currentIndex].id)
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ActionButton {
                    visible: view.active.core !== "Concord"
                    Layout.fillWidth: true
                    text: "⇄  " + qsTr("Change Server")
                    variant: "primary"
                    onClicked: App.activeView = "profiles"
                }
                ActionButton {
                    visible: view.active.core !== "Concord"
                    Layout.fillWidth: true
                    text: "✎  " + qsTr("Edit")
                    onClicked: App.activeView = "config"
                }
                ActionButton {
                    visible: view.active.core !== "Concord"
                    Layout.fillWidth: true
                    text: "ϟ  " + qsTr("Test")
                    enabled: serverPicker.enabled && serverPicker.currentIndex >= 0
                    onClicked: App.testServer(view.active.profileId, serverPicker.model[serverPicker.currentIndex].id, "real")
                }
                ActionButton {
                    visible: view.active.core === "Concord"
                    Layout.fillWidth: true
                    text: qsTr("Manage Clash profile")
                    variant: "primary"
                    onClicked: App.activeView = "instances"
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.preferredHeight: 210
            title: "⚙   " + qsTr("Instance Settings")
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 9
                Text { text: qsTr("Core:"); color: Theme.textMuted }
                Text { text: view.active.core || "—"; color: Theme.textMain }
                Text { text: qsTr("SOCKS:"); color: Theme.textMuted }
                Text { text: String(view.active.socksPort || "—"); color: Theme.textMain; font.family: "monospace" }
                Text { text: qsTr("HTTP:"); color: Theme.textMuted }
                Text { text: String(view.active.httpPort || "—"); color: Theme.textMain; font.family: "monospace" }
                Text { text: qsTr("Profile:"); color: Theme.textMuted }
                Text { text: view.activeProfile ? view.activeProfile.name : qsTr("Not assigned"); color: Theme.textMain; elide: Text.ElideRight }
            }
            RowLayout {
                Layout.fillWidth: true
                ActionButton {
                    Layout.fillWidth: true
                    text: qsTr("Open Instance Settings")
                    onClicked: App.instanceSettingsRequested(view.active.id)
                }
                ActionButton {
                    Layout.fillWidth: true
                    text: qsTr("Config Editor")
                    onClicked: App.activeView = "config"
                }
            }
        }
    }

    // Traffic statistics and quick actions
    GridLayout {
        Layout.fillWidth: true
        columns: width < 850 ? 1 : 3
        columnSpacing: 14
        rowSpacing: 12

        Card {
            Layout.fillWidth: true
            Layout.columnSpan: parent.width < 850 ? 1 : 2
            Layout.preferredHeight: 145
            title: "▥   " + qsTr("Statistics")
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 14
                Text { text: qsTr("Total Traffic"); color: Theme.textMuted; font.pixelSize: 11 }
                Text { text: qsTr("Upload"); color: Theme.textMuted; font.pixelSize: 11 }
                Text { text: qsTr("Download"); color: Theme.textMuted; font.pixelSize: 11 }
                Text { text: view.gb(view.total("up") + view.total("down")); color: Theme.textMain; font.pixelSize: 18; font.bold: true }
                Text { text: view.gb(view.total("up")); color: Theme.textMain; font.pixelSize: 18; font.bold: true }
                Text { text: view.gb(view.total("down")); color: Theme.textMain; font.pixelSize: 18; font.bold: true }
            }
            Spark { Layout.fillWidth: true; Layout.preferredHeight: 34; points: App.downHistory; line: Theme.primary }
        }

        Card {
            Layout.fillWidth: true
            Layout.preferredHeight: 145
            title: "ϟ   " + qsTr("Quick Actions")
            Flow {
                Layout.fillWidth: true
                spacing: 7
                ActionButton { text: "↻  " + qsTr("Restart Active"); onClicked: App.restartInstance(view.active.id) }
                ActionButton { text: "▤  " + qsTr("Clear Logs"); onClicked: App.clearLogs() }
                ActionButton { text: "⇩  " + qsTr("Export Logs"); onClicked: App.exportLogsToConsole() }
            }
        }
    }
}
