import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 460
    modal: true
    focus: true
    padding: 18
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }

    property string profileId: ""
    property string editingId: ""
    property var hops: []
    readonly property var servers: App.profilesData[profileId] ? App.profilesData[profileId].servers : []
    readonly property var candidates: servers.filter(s => s.proto !== "CHAIN" && s.enabled && hops.indexOf(s.id) < 0)

    function openFor(profId, serverId) {
        profileId = profId
        editingId = serverId
        const s = servers.find(x => x.id === serverId)
        name.text = s ? s.name : ""
        hops = s ? s.hops.slice() : []
        open()
    }
    function move(i, d) {
        if (i + d < 0 || i + d >= hops.length) return
        const n = hops.slice(); const t = n[i]; n[i] = n[i + d]; n[i + d] = t; hops = n
    }

    ColumnLayout {
        width: parent.width
        spacing: 10
        Label { text: dlg.editingId ? "Edit Chain" : "New Chain Server"; font.bold: true; font.pixelSize: 15 }
        TextField { id: name; Layout.fillWidth: true; placeholderText: "Chain name" }
        Repeater {
            model: dlg.hops
            delegate: RowLayout {
                required property string modelData
                required property int index
                readonly property var srv: dlg.servers.find(s => s.id === modelData)
                Label { text: "Hop " + (index + 1) + " — " + (srv ? srv.name : "missing"); Layout.fillWidth: true }
                ActionButton { text: "▲"; onClicked: dlg.move(index, -1) }
                ActionButton { text: "▼"; onClicked: dlg.move(index, 1) }
                ActionButton { text: "✕"; variant: "danger"; onClicked: dlg.hops = dlg.hops.filter(h => h !== modelData) }
            }
        }
        RowLayout {
            ComboBox { id: add; Layout.fillWidth: true; model: dlg.candidates; textRole: "name"; valueRole: "id" }
            ActionButton { text: "Add Hop"; onClicked: if (add.currentIndex >= 0) dlg.hops = dlg.hops.concat([add.currentValue]) }
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: dlg.close() }
            ActionButton {
                text: "Save Chain"; variant: "primary"
                onClicked: if (App.saveChain(dlg.profileId, name.text, dlg.hops, dlg.editingId)) dlg.close()
            }
        }
    }
}
