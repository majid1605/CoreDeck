import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "dashboard"
    spacing: 14
    property string filter: "all"
    property string searchText: ""
    readonly property var all: App.instancesData.concat([App.dashboardTorData])
    readonly property int running: all.filter(i => i.running).length
    readonly property int gridGap: grid.width < 600 ? 12 : 16
    readonly property int gridColumns: Math.max(1, Math.floor((grid.width + gridGap) / (240 + gridGap)))
    readonly property int cardWidth: Math.floor((grid.width - gridGap * (gridColumns - 1)) / gridColumns)

    function last(a) { return a.length ? Number(a[a.length - 1]).toFixed(2) : "0.00" }
    function total(k) { return (all.reduce((s, i) => s + Number(i[k] || 0), 0) / 1073741824).toFixed(2) }
    function matchesSearch(inst) {
        if (!searchText) return true
        const s = searchText.toLowerCase()
        return String(inst.name).toLowerCase().includes(s) ||
               String(inst.core).toLowerCase().includes(s) ||
               String(inst.profileName || "").toLowerCase().includes(s) ||
               String(inst.serverName || "").toLowerCase().includes(s)
    }
    function readIds(key) {
        const raw = String(fileReader.value(key, "") || "")
        return raw ? raw.split("|").filter(value => value.length > 0) : []
    }
    function writeIds(key, ids) {
        fileReader.setValue(key, ids.join("|"))
        App.revision++
    }
    function pinnedIds() { return readIds("dashboardPinnedInstanceIds") }
    function orderedIds() { return readIds("dashboardInstanceOrder") }
    function isPinned(id) { return pinnedIds().indexOf(String(id)) >= 0 }
    function ordered(items) {
        const pins = pinnedIds()
        const ids = orderedIds()
        const indexOf = id => {
            const index = ids.indexOf(String(id))
            if (index >= 0) return index
            const sourceIndex = items.findIndex(item => String(item.id) === String(id))
            return 1000000 + Math.max(0, sourceIndex)
        }
        return items.slice().sort((a, b) => {
            const aTor = String(a.core).toLowerCase() === "tor"
            const bTor = String(b.core).toLowerCase() === "tor"
            if (aTor !== bTor) return aTor ? -1 : 1
            if (aTor) return 0
            const ap = pins.indexOf(String(a.id)) >= 0
            const bp = pins.indexOf(String(b.id)) >= 0
            if (ap !== bp) return ap ? -1 : 1
            const order = indexOf(a.id) - indexOf(b.id)
            return order || String(a.name).localeCompare(String(b.name))
        })
    }
    function togglePin(id) {
        const next = pinnedIds()
        const index = next.indexOf(String(id))
        if (index >= 0) next.splice(index, 1)
        else next.push(String(id))
        writeIds("dashboardPinnedInstanceIds", next)
    }
    function reorderCards(sourceId, targetId) {
        if (!sourceId || !targetId || sourceId === targetId) return
        const source = all.find(item => String(item.id) === String(sourceId))
        const target = all.find(item => String(item.id) === String(targetId))
        if (!source || !target || source.core === "Tor" || target.core === "Tor") return
        if (isPinned(sourceId) !== isPinned(targetId)) return
        const ids = ordered(all).filter(item => item.core !== "Tor").map(item => String(item.id))
        const from = ids.indexOf(String(sourceId))
        const to = ids.indexOf(String(targetId))
        if (from < 0 || to < 0) return
        ids.splice(to, 0, ids.splice(from, 1)[0])
        writeIds("dashboardInstanceOrder", ids)
    }
    readonly property var visibleCards: {
        const filtered = all.filter(i => {
            const filterMatch = filter === "all" || i.running === (filter === "running")
            return filterMatch && matchesSearch(i)
        })
        return ordered(filtered)
    }

    ColorDialog {
        id: dashboardColorDialog
        title: qsTr("Instance color")
        property string targetInstanceId: ""
        onAccepted: {
            if (!targetInstanceId) return
            fileReader.setValue("instanceColor." + targetInstanceId, selectedColor.toString().toUpperCase())
            App.revision++
        }
    }
    function editCardColor(inst) {
        dashboardColorDialog.targetInstanceId = inst.core === "Tor" ? "tor-service" : inst.id
        dashboardColorDialog.selectedColor = inst.dashboardColor || (inst.core === "Tor" ? "#8B5CF6" : "#3B82F6")
        dashboardColorDialog.open()
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text { text: qsTr("Dashboard"); color: Theme.textMain; font.pixelSize: 22; font.bold: true }
                Text { text: view.all.length + " " + qsTr("instances") + " · " + view.running + " " + qsTr("running"); color: Theme.textMuted }
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                id: dashboardSearch
                width: 200
                placeholderText: qsTr("Search instances (Ctrl+F)...")
                text: view.searchText
                onTextEdited: view.searchText = text
                background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
                color: Theme.textMain
                placeholderTextColor: Theme.textDim
            }
            ActionButton { text: qsTr("New Instance"); variant: "primary"; onClicked: App.newInstanceRequested() }
            ActionButton { text: qsTr("New Profile"); onClicked: App.newProfileRequested() }
            ActionButton { text: "⋯"; width: 34; tooltip: qsTr("More dashboard actions"); onClicked: dashboardActions.open() }
            Menu {
                id: dashboardActions
                MenuItem { text: qsTr("Start All"); onTriggered: App.toggleAllInstances(true) }
                MenuItem { text: qsTr("Stop All"); onTriggered: App.toggleAllInstances(false) }
                MenuItem { text: qsTr("Open Traffic Monitor"); onTriggered: App.activeView = "traffic" }
                MenuItem { text: qsTr("Open Logs"); onTriggered: App.activeView = "logs" }
            }
        }
    }
    GridLayout {
        id: statsGrid
        Layout.fillWidth: true
        columns: statsGrid.width < 520 ? 1 : (statsGrid.width < 800 ? 2 : 4)
        columnSpacing: 12
        rowSpacing: 12
        Stat { label: qsTr("Running instances"); value: view.running + " of " + view.all.length; note: (view.all.length - view.running) + " stopped" }
        Stat { label: qsTr("Download"); value: view.last(App.downHistory) + " MB/s"; series: App.downHistory }
        Stat { label: qsTr("Upload"); value: view.last(App.upHistory) + " MB/s"; series: App.upHistory; tint: Theme.success }
        Stat { label: qsTr("Transferred total"); value: (Number(view.total("down")) + Number(view.total("up"))).toFixed(2) + " GB"; note: "↓ " + view.total("down") + "  ↑ " + view.total("up") }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: ["all", "running", "stopped"]
            delegate: ActionButton {
                required property string modelData
                text: qsTr(modelData)
                variant: view.filter === modelData ? "primary" : "secondary"
                onClicked: view.filter = modelData
            }
        }
    }

    GridLayout {
        id: grid
        Layout.fillWidth: true
        columns: view.gridColumns
        columnSpacing: view.gridGap
        rowSpacing: view.gridGap

        Repeater {
            model: view.visible ? view.visibleCards : []
            delegate: Card {
                id: card
                required property var modelData
                readonly property var prof: App.profilesData[modelData.profileId]
                readonly property var srv: prof ? prof.servers.find(s => s.id === modelData.activeServerId) : undefined
                readonly property var spd: App.speeds[modelData.id] || ({ up: 0, down: 0 })
                readonly property color dashboardColor: card.modelData.dashboardColor && card.modelData.dashboardColor.length > 0 ? Qt.color(card.modelData.dashboardColor) : Theme.border
                readonly property bool torCard: String(card.modelData.core).toLowerCase() === "tor"
                Layout.fillWidth: true
                Layout.minimumWidth: view.cardWidth
                Layout.preferredWidth: view.cardWidth
                Layout.maximumWidth: view.cardWidth
                Layout.minimumHeight: 240
                Layout.preferredHeight: 240
                Layout.maximumHeight: 240
                surfaceColor: card.modelData.dashboardColor && card.modelData.dashboardColor.length > 0
                    ? Qt.tint(Theme.bgSurface, Qt.rgba(dashboardColor.r, dashboardColor.g, dashboardColor.b, 0.13))
                    : Theme.bgSurface
                borderColor: card.modelData.dashboardColor && card.modelData.dashboardColor.length > 0
                    ? Qt.tint(Theme.border, Qt.rgba(dashboardColor.r, dashboardColor.g, dashboardColor.b, 0.45))
                    : Theme.border

                DropArea {
                    anchors.fill: parent
                    keys: ["coredeck-instance-card"]
                    onDropped: function(drop) {
                        if (drop.source && drop.source.instanceId)
                            view.reorderCards(drop.source.instanceId, card.modelData.id)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    Item {
                        id: dragHandleItem
                        visible: !card.torCard
                        width: 20
                        height: 26
                        Text { anchors.centerIn: parent; text: "⠿"; color: Theme.textDim; font.pixelSize: 18 }
                        Drag.active: dragHandle.pressed
                        Drag.dragType: Drag.Automatic
                        property string instanceId: card.modelData.id
                        Drag.keys: ["coredeck-instance-card"]
                        Drag.hotSpot.x: width / 2
                        Drag.hotSpot.y: height / 2
                        MouseArea {
                            id: dragHandle
                            anchors.fill: parent
                            cursorShape: Qt.SizeAllCursor
                            onPressed: card.grabToImage(function(result) { dragHandleItem.Drag.imageSource = result.url })
                        }
                    }
                    Text {
                        text: (card.modelData.running ? "● " : "○ ") + card.modelData.name
                        color: card.modelData.dashboardColor && card.modelData.dashboardColor.length > 0 ? card.dashboardColor : (card.modelData.running ? Theme.success : Theme.textMain)
                        font.bold: true
                        font.pixelSize: 14
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    CoreBadge { coreName: card.modelData.core }
                    ActionButton {
                        visible: !card.torCard
                        text: view.isPinned(card.modelData.id) ? "★" : "☆"
                        width: 28
                        tooltip: view.isPinned(card.modelData.id) ? qsTr("Unpin instance") : qsTr("Pin instance")
                        enabled: !card.torCard
                        onClicked: view.togglePin(card.modelData.id)
                    }
                    ActionButton {
                        text: "⋯"
                        width: 30
                        tooltip: qsTr("More actions")
                        onClicked: cardMenu.open()
                    }
                    Menu {
                        id: cardMenu
                        MenuItem { text: qsTr("Choose color"); onTriggered: view.editCardColor(card.modelData) }
                        MenuItem {
                            text: qsTr("Instance settings")
                            visible: !card.torCard
                            onTriggered: App.instanceSettingsRequested(card.modelData.id)
                        }
                        MenuItem {
                            text: qsTr("Tor settings")
                            visible: card.torCard
                            onTriggered: App.activeView = "tor"
                        }
                        MenuItem {
                            text: qsTr("Restart")
                            visible: !card.torCard
                            onTriggered: App.restartInstance(card.modelData.id)
                        }
                    }
                }

                Text {
                    visible: !card.torCard
                    text: qsTr("Server: ") + (card.srv ? card.srv.name + " · " + card.srv.proto : qsTr("none"))
                    color: Theme.textMain
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: !card.torCard
                    text: card.srv ? card.srv.addr : "—"
                    color: Theme.textMuted
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: !card.torCard
                    text: qsTr("Ping: ") + (card.srv && card.srv.ping >= 0 ? card.srv.ping + " ms" : "—") + " · " + (card.srv ? card.srv.status : "—")
                    color: Theme.textMuted
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: card.torCard
                    text: !card.modelData.enabled ? qsTr("Not configured") :
                        (!card.modelData.running ? qsTr("Stopped") :
                        (card.modelData.torBootstrapped ? qsTr("Connected · Bootstrap 100%") : qsTr("Tor bootstrap · ") + card.modelData.torBootstrapPercent + "%"))
                    color: !card.modelData.enabled ? Theme.textMuted : (card.modelData.torBootstrapped ? Theme.success : Theme.warning)
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    text: card.torCard
                        ? ("SOCKS " + (card.modelData.enabled ? card.modelData.socksPort : "—") + " · Tor")
                        : ("SOCKS " + card.modelData.socksPort + " · HTTP " + card.modelData.httpPort + " · " + (card.prof ? card.prof.name : qsTr("no profile")))
                    color: Theme.textDim
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: card.torCard
                    text: (App.torServiceData.id && App.exitInfo[App.torServiceData.id] && App.exitInfo[App.torServiceData.id].v4)
                        ? "Exit IP: " + App.exitInfo[App.torServiceData.id].v4 + " · " + (App.exitInfo[App.torServiceData.id].country || App.exitInfo[App.torServiceData.id].code || qsTr("Unknown country"))
                        : qsTr("Exit IP: not checked")
                    color: Theme.textMuted
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    text: "↓ " + Number(card.spd.down).toFixed(2) + " MB/s   ↑ " + Number(card.spd.up).toFixed(2) + " MB/s"
                    color: Theme.textMain
                    font.family: "monospace"
                    font.pixelSize: 11
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Item { Layout.fillHeight: true; Layout.minimumHeight: 4 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    ActionButton {
                        Layout.fillWidth: true
                        text: card.modelData.running ? qsTr("Stop") : qsTr("Start")
                        onClicked: App.toggleInstance(card.modelData.id)
                    }
                    ActionButton {
                        visible: card.torCard
                        Layout.fillWidth: true
                        text: qsTr("Check exit")
                        enabled: card.modelData.running && card.modelData.torBootstrapped && App.torServiceData.id.length > 0
                        onClicked: App.checkExit(App.torServiceData.id)
                    }
                    Text {
                        visible: !card.torCard
                        text: card.modelData.autoStart ? qsTr("Auto start") : ""
                        color: Theme.textDim
                        font.pixelSize: 10
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }
        Card {
            visible: view.all.length === 0
            Layout.fillWidth: true
            Layout.columnSpan: grid.columns
            title: qsTr("No instances yet")
            Text {
                text: qsTr("Create an independent Instance to start routing traffic. You can assign a Profile and server now or configure them later.")
                color: Theme.textMuted
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ActionButton { text: qsTr("Create first Instance"); variant: "primary"; onClicked: App.newInstanceRequested() }
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: width < 900 ? 1 : 2
        columnSpacing: 12
        rowSpacing: 12

        Card {
            Layout.fillWidth: true
            title: qsTr("Connection")
            helpText: qsTr("Select the active Instance and its Profile server.")
            ComboBox {
                id: dashboardInstancePicker
                Layout.fillWidth: true
                model: App.instancesData
                textRole: "name"
                currentIndex: Math.max(0, App.instancesData.findIndex(i => i.id === App.activeInstanceId))
                onActivated: if (currentIndex >= 0 && currentIndex < model.length) App.selectInstance(model[currentIndex].id)
            }
            ComboBox {
                id: dashboardServerPicker
                Layout.fillWidth: true
                readonly property var active: App.getActiveInstance()
                readonly property var profile: active.profileId ? App.profilesData[active.profileId] : null
                model: profile ? profile.servers : []
                textRole: "name"
                currentIndex: profile ? profile.servers.findIndex(s => s.id === active.activeServerId) : -1
                enabled: model.length > 0
                onActivated: if (profile && currentIndex >= 0 && currentIndex < model.length) App.selectServer(active.profileId, model[currentIndex].id)
            }
            RowLayout {
                Layout.fillWidth: true
                ActionButton { Layout.fillWidth: true; text: qsTr("Change Server"); variant: "primary"; onClicked: App.activeView = "profiles" }
                ActionButton { Layout.fillWidth: true; text: qsTr("Edit"); onClicked: App.activeView = "config" }
                ActionButton {
                    Layout.fillWidth: true
                    text: qsTr("Test")
                    enabled: dashboardServerPicker.model.length > 0 && dashboardServerPicker.currentIndex >= 0
                    onClicked: {
                        const active = App.getActiveInstance()
                        App.testServer(active.profileId, dashboardServerPicker.model[dashboardServerPicker.currentIndex].id, "real")
                    }
                }
            }
        }

        Card {
            Layout.fillWidth: true
            title: qsTr("Instance Settings")
            helpText: qsTr("Current settings for the selected Instance.")
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 8
                Text { text: qsTr("Core"); color: Theme.textMuted }
                Text { text: App.getActiveInstance().core || "—"; color: Theme.textMain }
                Text { text: qsTr("SOCKS port"); color: Theme.textMuted }
                Text { text: String(App.getActiveInstance().socksPort || "—"); color: Theme.textMain; font.family: "monospace" }
                Text { text: qsTr("HTTP port"); color: Theme.textMuted }
                Text { text: String(App.getActiveInstance().httpPort || "—"); color: Theme.textMain; font.family: "monospace" }
                Text { text: qsTr("Profile"); color: Theme.textMuted }
                Text { text: App.getActiveInstance().profileName || qsTr("Not assigned"); color: Theme.textMain; elide: Text.ElideRight }
            }
            RowLayout {
                Layout.fillWidth: true
                ActionButton { Layout.fillWidth: true; text: qsTr("Open Instance Settings"); variant: "primary"; onClicked: App.activeView = "instances" }
                ActionButton { Layout.fillWidth: true; text: qsTr("Config Editor"); onClicked: App.activeView = "config" }
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: width < 900 ? 1 : 2
        columnSpacing: 12
        rowSpacing: 12
        Card {
            Layout.fillWidth: true
            title: qsTr("Statistics")
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 16
                Text { text: qsTr("Total Traffic"); color: Theme.textMuted }
                Text { text: qsTr("Upload"); color: Theme.textMuted }
                Text { text: qsTr("Download"); color: Theme.textMuted }
                Text { text: (Number(view.total("up")) + Number(view.total("down"))).toFixed(2) + " GB"; color: Theme.textMain; font.pixelSize: 20; font.bold: true }
                Text { text: view.total("up") + " GB"; color: Theme.success; font.pixelSize: 20; font.bold: true }
                Text { text: view.total("down") + " GB"; color: Theme.primary; font.pixelSize: 20; font.bold: true }
            }
            Spark { Layout.fillWidth: true; Layout.preferredHeight: 44; points: App.downHistory; line: Theme.primary }
        }
        Card {
            Layout.fillWidth: true
            title: qsTr("Quick Actions")
            Flow {
                Layout.fillWidth: true
                spacing: 8
                ActionButton { text: qsTr("Start All"); variant: "primary"; onClicked: App.toggleAllInstances(true) }
                ActionButton { text: qsTr("Stop All"); onClicked: App.toggleAllInstances(false) }
                ActionButton { text: qsTr("Restart Active"); onClicked: App.restartInstance(App.getActiveInstance().id) }
                ActionButton { text: qsTr("Clear Logs"); onClicked: App.clearLogs() }
                ActionButton { text: qsTr("Export Logs"); onClicked: App.exportLogsToConsole() }
            }
        }
    }

}
