import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 760, 760)
    height: Math.min(parent ? parent.height - 40 : 640, 640)
    modal: true
    focus: true
    padding: 18
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }

    property string profileId: ""
    property string editingId: ""
    property string tempId: ""
    property var hops: []
    property string lastChainTestMode: "tcp"
    readonly property var servers: { App.revision; return visible && App.profilesData[profileId] ? App.profilesData[profileId].servers : [] }
    readonly property string chainId: editingId || tempId
    readonly property var chain: servers.find(s => s.id === chainId)
    function byId(id) { return servers.find(s => s.id === id) }

    function openFor(profId, serverId) {
        profileId = profId; editingId = serverId; tempId = ""
        const s = App.loadServers(profId).find(x => x.id === serverId)
        name.text = s ? s.name : ""
        hops = s ? s.hops.slice() : []
        lastChainTestMode = "tcp"
        open()
    }
    function move(i, d) {
        if (i + d < 0 || i + d >= hops.length) return
        const n = hops.slice(); const t = n[i]; n[i] = n[i + d]; n[i + d] = t; hops = n
    }
    // Testing needs the chain to exist, so a new one is stored first and removed again on Cancel.
    function store() {
        if (hops.length < 2) { status.text = "A chain needs at least two servers."; return false }
        const before = App.loadServers(profileId).map(s => s.id)
        if (!App.saveChain(profileId, name.text.trim() || "Chain (testing)", hops, chainId)) return false
        if (!chainId) tempId = App.loadServers(profileId).map(s => s.id).find(id => before.indexOf(id) < 0) || ""
        App.revision++
        return true
    }
    function test(mode) {
        if (!store() || !chainId) return
        status.text = ""
        lastChainTestMode = mode

        // Every Chain test refreshes each member's TCP result independently.
        // Real/Speed results belong only to the Chain record, never to its hops.
        for (const hopId of hops)
            App.testServer(profileId, hopId, "tcp")

        if (mode === "real" || mode === "speed") {
            // Show per-member results alongside the result for the complete
            // route, so a failing hop can be isolated without guessing.
            for (const hopId of hops)
                App.testServer(profileId, hopId, mode)
            App.testServer(profileId, chainId, mode)
        }
    }
    function cancel() {
        if (tempId) coreDeck.removeServerFromUi(profileId, tempId)
        App.revision++
        close()
    }

    ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        anchors.fill: parent
        spacing: 10
        Text { text: editingId ? "Edit Chain" : "New Chain"; color: Theme.textMain; font.bold: true; font.pixelSize: 16 }
        Text { text: "Traffic goes through the servers in order; the last one is the exit."; color: Theme.textMuted }
        TextField { id: name; Layout.fillWidth: true; placeholderText: "Chain name" }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ColumnLayout {
                width: parent.width - 12
                spacing: 6
                Repeater {
                    model: dlg.hops
                    delegate: Rectangle {
                        id: hop
                        required property string modelData
                        required property int index
                        readonly property var srv: dlg.byId(modelData)
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: 8
                        color: Theme.bgElevated
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 10
                            Text { text: (hop.index + 1) + (hop.index === dlg.hops.length - 1 ? "  exit" : "  hop"); color: Theme.textDim; Layout.preferredWidth: 60 }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Text { text: hop.srv ? hop.srv.name + "   " + hop.srv.proto : "missing server"; color: Theme.textMain; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text {
                                    text: hop.srv ? (hop.srv.upstreamId
                                        ? hop.srv.upstreamCore + " · " + hop.srv.upstreamName + " · SOCKS 127.0.0.1:" + hop.srv.port
                                        : hop.srv.host + ":" + hop.srv.port) + " · " + hop.srv.net : ""
                                    color: Theme.textMuted; font.family: "monospace"
                                }
                            }
                            Text {
                                text: "TCP " + (App.isBusy(hop.modelData, "tcp") ? "…"
                                    : (hop.srv && hop.srv.tcp >= 0 ? App.ms(hop.srv.tcp) : (hop.srv ? hop.srv.tcpResult || "—" : "—")))
                                color: hop.srv ? App.pingColor(hop.srv.tcp) : Theme.textDim
                                Layout.preferredWidth: 90
                            }
                            Text {
                                text: "Real " + (App.isBusy(hop.modelData, "real") ? "…"
                                    : (hop.srv && hop.srv.real >= 0 ? App.ms(hop.srv.real) : (hop.srv ? hop.srv.realResult || "—" : "—")))
                                color: hop.srv ? App.pingColor(hop.srv.real) : Theme.textDim
                                Layout.preferredWidth: 90
                            }
                            Text {
                                text: "Speed " + (App.isBusy(hop.modelData, "speed") ? "…"
                                    : (hop.srv && hop.srv.speed > 0 ? Number(hop.srv.speed).toFixed(1) + " Mbps" : (hop.srv ? hop.srv.speedResult || "—" : "—")))
                                color: hop.srv && hop.srv.speed > 0 ? Theme.success : Theme.textDim
                                Layout.preferredWidth: 100
                            }
                            ActionButton { text: "▲"; onClicked: dlg.move(hop.index, -1) }
                            ActionButton { text: "▼"; onClicked: dlg.move(hop.index, 1) }
                            ActionButton { text: "✕"; variant: "danger"; onClicked: dlg.hops = dlg.hops.filter(h => h !== hop.modelData) }
                        }
                    }
                }
                ActionButton { text: "+ Add server (table)"; onClicked: picker.open() }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: res.implicitHeight + 20
            radius: 8; color: Theme.bgElevated
            ColumnLayout {
                id: res
                anchors.fill: parent; anchors.margins: 10
                Text { text: "Chain test"; color: Theme.textMain; font.bold: true }
                Text {
                    color: Theme.textMuted
                    text: !dlg.chain ? "Run a test to check this chain before saving it."
                        : dlg.lastChainTestMode === "tcp"
                            ? "TCP results are shown for every member; Real and Speed tests show each member plus the complete Chain."
                            : dlg.lastChainTestMode === "real"
                                ? "Chain Real Test: " + (App.isBusy(dlg.chainId, "real") ? "testing…" : (dlg.chain.real >= 0 ? App.ms(dlg.chain.real) : (dlg.chain.result || "Failed")))
                                : "Chain Speed Test: " + (App.isBusy(dlg.chainId, "speed") ? "testing…" : (dlg.chain.speed > 0 ? Number(dlg.chain.speed).toFixed(1) + " Mbps" : (dlg.chain.result || "Failed")))
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                BusyIndicator {
                    running: App.isBusy(dlg.chainId, "real") || App.isBusy(dlg.chainId, "speed")
                    visible: running; implicitHeight: 24; implicitWidth: 24
                }
            }
        }
        Text { id: status; color: Theme.danger; visible: text !== "" }
        ColumnLayout {
            ActionButton { text: "TCP Test (members)"; onClicked: dlg.test("tcp") }
            ActionButton { text: "Real Test"; onClicked: dlg.test("real") }
            ActionButton { text: "Speed Test"; onClicked: dlg.test("speed") }
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: dlg.cancel() }
            ActionButton { text: "Save Chain"; variant: "primary"; onClicked: { if (!name.text.trim() || name.text.trim() === "Chain (testing)") name.text = "Chain " + (dlg.servers.filter(s => s.hops.length).length + (dlg.chainId ? 0 : 1)); if (dlg.store()) { dlg.tempId = ""; dlg.close() } } }
        }
    }
    ServerPicker {
        id: picker
        servers: dlg.servers.filter(s => dlg.hops.indexOf(s.id) < 0 && s.id !== dlg.chainId)
        allowChains: false
        onPicked: id => dlg.hops = dlg.hops.concat([id])
    }
}
