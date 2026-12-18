import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "dashboard"
    spacing: 14
    property string filter: "all"
    property string searchText: ""
    readonly property var all: App.instancesData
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
    Card {
        Layout.fillWidth: true
        title: "Tor Service"
        RowLayout {
            Text {
                text: !App.torServiceData.enabled ? "Not configured" :
                    (!App.torServiceData.running ? "Stopped" :
                    (App.torServiceData.torBootstrapped ? "Connected · Bootstrap 100%" : "Connecting · " + App.torServiceData.torBootstrapPercent + "%"))
                color: App.torServiceData.torBootstrapped ? Theme.success : Theme.warning
                font.bold: true
                Layout.fillWidth: true
            }
            ActionButton { text: "Tor settings"; onClicked: App.activeView = "tor" }
            ActionButton {
                text: !App.torServiceData.enabled ? "Enable Tor" : (App.torServiceData.running ? "■ Stop" : "▶ Start")
                variant: "primary"
                onClicked: {
                    if (!App.torServiceData.enabled) App.createTorService()
                    else if (App.torServiceData.running) App.stopTorService()
                    else App.startTorService()
                }
            }
        }
        RowLayout {
            Text { text: "SOCKS 127.0.0.1:" + (App.torServiceData.socksPort || "—"); color: Theme.textMain; font.family: "monospace" }
            Text { text: "HTTP 127.0.0.1:" + (App.torServiceData.httpPort || "—"); color: Theme.textMain; font.family: "monospace" }
            Text { text: "↓ " + App.gb(App.torServiceData.down) + "   ↑ " + App.gb(App.torServiceData.up); color: Theme.textMuted; Layout.fillWidth: true }
            ActionButton { text: "Check exit IP"; enabled: App.torServiceData.running && App.torServiceData.torBootstrapped; onClicked: App.checkExit(App.torServiceData.id) }
        }
        Text {
            text: App.torServiceData.enabled && App.exitInfo[App.torServiceData.id] && App.exitInfo[App.torServiceData.id].v4
                ? "Exit IP: " + App.exitInfo[App.torServiceData.id].v4 + " · " + (App.exitInfo[App.torServiceData.id].country || App.exitInfo[App.torServiceData.id].code || "Unknown country")
                : "Exit IP: not checked"
            color: Theme.textMuted
            visible: App.torServiceData.enabled
        }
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
        columns: Math.max(1, Math.min(4, Math.floor((grid.width + columnSpacing) / 312)))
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
                Layout.minimumWidth: 270
                Layout.preferredWidth: 300
                Layout.maximumWidth: 340
                readonly property color dashboardColor: card.modelData.dashboardColor.length > 0 ? Qt.color(card.modelData.dashboardColor) : Theme.border
                surfaceColor: card.modelData.dashboardColor.length > 0 ? Qt.tint(Theme.bgSurface, Qt.rgba(dashboardColor.r, dashboardColor.g, dashboardColor.b, 0.22)) : Theme.bgSurface
                borderColor: card.modelData.dashboardColor.length > 0 ? dashboardColor : Theme.border
                RowLayout {
                    Text { text: (card.modelData.running ? "● " : "○ ") + card.modelData.name; color: card.modelData.dashboardColor.length > 0 ? card.dashboardColor : (card.modelData.running ? Theme.success : Theme.textMain); font.bold: true; font.pixelSize: 15; Layout.fillWidth: true; elide: Text.ElideRight }
                    CoreBadge { coreName: card.modelData.core }
                    ActionButton { text: "⚙"; onClicked: App.instanceSettingsRequested(card.modelData.id) }
                }
                Text { visible: card.modelData.core !== "Tor"; text: "Server: " + (card.srv ? card.srv.name + "  " + card.srv.proto : "none"); color: Theme.textMain; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { visible: card.modelData.core !== "Tor"; text: card.srv ? card.srv.addr : "—"; color: Theme.textMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { visible: card.modelData.core !== "Tor"; text: "Ping: " + (card.srv && card.srv.ping >= 0 ? card.srv.ping + " ms" : "—") + "   Test: " + (card.srv ? card.srv.status : "—"); color: Theme.textMuted }
                Text { visible: card.modelData.core === "Tor"; text: card.modelData.torBootstrapped ? "Tor connected · Bootstrap 100%" : "Tor bootstrap · " + card.modelData.torBootstrapPercent + "%"; color: card.modelData.torBootstrapped ? Theme.success : Theme.warning }
                Text { text: "SOCKS " + card.modelData.socksPort + (card.modelData.core === "Tor" ? " · Tor" : " · HTTP " + card.modelData.httpPort + " · " + (card.prof ? card.prof.name : "no profile")); color: Theme.textDim; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { visible: card.modelData.core === "Tor"; text: (App.exitInfo[card.modelData.id] && App.exitInfo[card.modelData.id].v4) ? "Exit IP: " + App.exitInfo[card.modelData.id].v4 + " · " + (App.exitInfo[card.modelData.id].country || App.exitInfo[card.modelData.id].code || "Unknown country") : "Exit IP: not checked"; color: Theme.textMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                ActionButton { visible: card.modelData.core === "Tor"; text: "Check exit"; enabled: card.modelData.running && card.modelData.torBootstrapped; onClicked: App.checkExit(card.modelData.id) }
                Text { text: "↓ " + card.spd.down.toFixed(2) + " MB/s   ↑ " + card.spd.up.toFixed(2) + " MB/s"; color: Theme.textMain; font.family: "monospace" }
                RowLayout {
                    ActionButton { text: card.modelData.running ? "■ Stop" : "▶ Start"; onClicked: App.toggleInstance(card.modelData.id) }
                    ActionButton { text: "↻"; onClicked: App.restartInstance(card.modelData.id) }
                    Item { Layout.fillWidth: true }
                    Text { text: "Auto start · " + (card.modelData.autoStart ? "On" : "Off"); color: Theme.textDim }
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
