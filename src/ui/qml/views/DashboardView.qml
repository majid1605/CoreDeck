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
    function last(a) { return a.length ? a[a.length - 1].toFixed(2) : "0.00" }
    function total(k) { return (all.reduce((s, i) => s + i[k], 0) / 1073741824).toFixed(2) }
    function matchesSearch(inst) {
        if (!searchText) return true
        const s = searchText.toLowerCase()
        return inst.name.toLowerCase().includes(s) ||
               inst.core.toLowerCase().includes(s) ||
               (inst.profileName || "").toLowerCase().includes(s) ||
               (inst.serverName || "").toLowerCase().includes(s)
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

    RowLayout {
        ColumnLayout {
            Layout.fillWidth: true
            Text { text: "Dashboard"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
            Text { text: view.all.length + " instances · " + view.running + " running"; color: Theme.textMuted }
        }
        TextField {
            id: dashboardSearch
            Layout.preferredWidth: 200
            placeholderText: "Search instances (Ctrl+F)..."
            text: view.searchText
            onTextEdited: view.searchText = text
            background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
            color: Theme.textMain
            placeholderTextColor: Theme.textDim
        }
        ActionButton { text: "■ Stop All"; onClicked: App.toggleAllInstances(false) }
        ActionButton { text: "+ New Instance"; onClicked: App.newInstanceRequested() }
        ActionButton { text: "▶ Start All"; variant: "primary"; onClicked: App.toggleAllInstances(true) }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: view.width < 1050 ? 2 : 4
        columnSpacing: 12
        rowSpacing: 12
        Stat { label: "Running instances"; value: view.running + " of " + view.all.length; note: (view.all.length - view.running) + " stopped" }
        Stat { label: "Download"; value: view.last(App.downHistory) + " MB/s"; series: App.downHistory }
        Stat { label: "Upload"; value: view.last(App.upHistory) + " MB/s"; series: App.upHistory; tint: Theme.success }
        Stat { label: "Transferred total"; value: (Number(view.total("down")) + Number(view.total("up"))).toFixed(2) + " GB"; note: "↓ " + view.total("down") + "  ↑ " + view.total("up") }
    }
    RowLayout {
        Repeater {
            model: ["all", "running", "stopped"]
            delegate: ActionButton { required property string modelData; text: modelData; variant: view.filter === modelData ? "primary" : "secondary"; onClicked: view.filter = modelData }
        }
    }
    GridLayout {
        id: grid
        Layout.fillWidth: true
        columns: Math.max(1, Math.min(4, Math.floor((grid.width + columnSpacing) / 270)))
        columnSpacing: 12
        rowSpacing: 12
        Repeater {
            model: view.visible ? view.all.filter(i => {
                const filterMatch = view.filter === "all" || i.running === (view.filter === "running")
                const searchMatch = view.matchesSearch(i)
                return filterMatch && searchMatch
            }) : []
            delegate: Card {
                id: card
                required property var modelData
                readonly property var prof: App.profilesData[modelData.profileId]
                readonly property var srv: prof ? prof.servers.find(s => s.id === modelData.activeServerId) : undefined
                readonly property var spd: App.speeds[modelData.id] || ({ up: 0, down: 0 })
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: true
                Layout.minimumWidth: 238
                Layout.preferredWidth: 258
                Layout.maximumWidth: 300
                readonly property color dashboardColor: card.modelData.dashboardColor.length > 0 ? Qt.color(card.modelData.dashboardColor) : Theme.border
                surfaceColor: card.modelData.dashboardColor.length > 0 ? Qt.tint(Theme.bgSurface, Qt.rgba(dashboardColor.r, dashboardColor.g, dashboardColor.b, 0.50)) : Theme.bgSurface
                borderColor: card.modelData.dashboardColor.length > 0 ? dashboardColor : Theme.border
                RowLayout {
                    Text { text: (card.modelData.running ? "● " : "○ ") + card.modelData.name; color: card.modelData.dashboardColor.length > 0 ? card.dashboardColor : (card.modelData.running ? Theme.success : Theme.textMain); font.bold: true; font.pixelSize: 15; Layout.fillWidth: true; elide: Text.ElideRight }
                    CoreBadge { coreName: card.modelData.core }
                    ActionButton { text: "●"; width: 28; tooltip: qsTr("Choose card color"); onClicked: view.editCardColor(card.modelData) }
                    ActionButton { text: "⚙"; visible: card.modelData.core !== "Tor"; onClicked: App.instanceSettingsRequested(card.modelData.id) }
                    ActionButton { text: "⚙"; visible: card.modelData.core === "Tor"; tooltip: qsTr("Tor settings"); onClicked: App.activeView = "tor" }
                }
                Text { visible: card.modelData.core !== "Tor"; text: "Server: " + (card.srv ? card.srv.name + "  " + card.srv.proto : "none"); color: Theme.textMain; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { visible: card.modelData.core !== "Tor"; text: card.srv ? card.srv.addr : "—"; color: Theme.textMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { visible: card.modelData.core !== "Tor"; text: "Ping: " + (card.srv && card.srv.ping >= 0 ? card.srv.ping + " ms" : "—") + "   Test: " + (card.srv ? card.srv.status : "—"); color: Theme.textMuted }
                Text {
                    visible: card.modelData.core === "Tor"
                    text: !card.modelData.enabled ? "Not configured" :
                        (!card.modelData.running ? "Stopped" :
                        (card.modelData.torBootstrapped ? "Connected · Bootstrap 100%" : "Tor bootstrap · " + card.modelData.torBootstrapPercent + "%"))
                    color: !card.modelData.enabled ? Theme.textMuted : (card.modelData.torBootstrapped ? Theme.success : Theme.warning)
                }
                Text {
                    text: card.modelData.core === "Tor"
                        ? ("SOCKS " + (card.modelData.enabled ? card.modelData.socksPort : "—") + " · Tor")
                        : ("SOCKS " + card.modelData.socksPort + " · HTTP " + card.modelData.httpPort + " · " + (card.prof ? card.prof.name : "no profile"))
                    color: Theme.textDim
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: card.modelData.core === "Tor"
                    text: (App.torServiceData.id && App.exitInfo[App.torServiceData.id] && App.exitInfo[App.torServiceData.id].v4)
                        ? "Exit IP: " + App.exitInfo[App.torServiceData.id].v4 + " · " + (App.exitInfo[App.torServiceData.id].country || App.exitInfo[App.torServiceData.id].code || "Unknown country")
                        : "Exit IP: not checked"
                    color: Theme.textMuted
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                ActionButton { visible: card.modelData.core === "Tor"; text: "Check exit"; enabled: card.modelData.running && card.modelData.torBootstrapped && App.torServiceData.id.length > 0; onClicked: App.checkExit(App.torServiceData.id) }
                Text { text: "↓ " + card.spd.down.toFixed(2) + " MB/s   ↑ " + card.spd.up.toFixed(2) + " MB/s"; color: Theme.textMain; font.family: "monospace" }
                RowLayout {
                    ActionButton { text: card.modelData.running ? "■ Stop" : "▶ Start"; onClicked: App.toggleInstance(card.modelData.id) }
                    ActionButton { visible: card.modelData.core !== "Tor"; text: "↻"; onClicked: App.restartInstance(card.modelData.id) }
                    Item { Layout.fillWidth: true }
                    Text { visible: card.modelData.core !== "Tor"; text: "Auto start · " + (card.modelData.autoStart ? "On" : "Off"); color: Theme.textDim }
                    Text { visible: card.modelData.core === "Tor"; text: card.modelData.enabled ? "Tor service" : "Always available · not configured"; color: Theme.textDim }
                }
            }
        }
    Card {
        visible: view.all.length === 0
        Layout.fillWidth: true
        Layout.columnSpan: grid.columns
        title: "No instances yet"
        Text {
            text: "Create an independent Instance to start routing traffic. You can assign a Profile and server now or configure them later."
            color: Theme.textMuted
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        ActionButton { text: "+ Create first Instance"; variant: "primary"; onClicked: App.newInstanceRequested() }
    }
    }
}
