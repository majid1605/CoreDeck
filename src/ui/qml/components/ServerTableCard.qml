import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Item {
    id: control
    property string profileKey: ""
    property var serversList: []
    property string selectedServerId: ""
    property var current: ({ id: "", name: "", result: "", favorite: false, enabled: true, hops: [] })
    Layout.fillWidth: true
    Layout.preferredHeight: Math.max(44, Math.min(serversList.length * 44, 440)) + (serversList.some(s => s.pinned) ? 18 : 0)
    onServersListChanged: { const y = list.contentY; list.model = serversList; list.contentY = Math.min(y, Math.max(0, list.contentHeight - list.height)) }

    Text {
        visible: control.serversList.some(s => s.pinned)
        anchors.left: parent.left
        anchors.top: parent.top
        height: 16
        text: "Pinned · drag to reorder"
        color: Theme.textDim
        font.pixelSize: 10
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: control.serversList.some(s => s.pinned) ? 18 : 0
        clip: true
        spacing: 4
        reuseItems: true
        ScrollBar.vertical: ScrollBar {}
        delegate: Rectangle {
            id: row
            required property var modelData
            width: list.width - 10
            height: 40
            radius: 6
            opacity: modelData.enabled ? 1 : 0.5
            color: modelData.id === control.selectedServerId ? Theme.bgHover : Theme.bgSurface
            border.color: modelData.id === control.selectedServerId ? Theme.primary : Theme.border
            function openMenu() { control.current = modelData; menu.popup() }
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: mouse => { if (mouse.button === Qt.RightButton) row.openMenu(); else App.selectServer(control.profileKey, row.modelData.id) }
            }
            DragHandler { id: pinDrag; enabled: row.modelData.pinned; target: null }
            Drag.active: pinDrag.active
            Drag.keys: ["coredeck-pinned-server"]
            Drag.supportedActions: Qt.MoveAction
            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 8
                Text { text: row.modelData.name; color: Theme.textMain; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { text: row.modelData.proto; color: Theme.textMain; Layout.preferredWidth: 90 }
                Text { text: row.modelData.hops.length ? row.modelData.net : row.modelData.addr; color: Theme.textMuted; Layout.preferredWidth: 190; elide: Text.ElideRight }
                Text { text: row.modelData.ping >= 0 ? row.modelData.ping + " ms" : (row.modelData.status === "Not tested" ? "—" : "Failed"); color: row.modelData.ping >= 0 ? App.pingColor(row.modelData.ping) : Theme.textDim; Layout.preferredWidth: 60 }
                ActionButton { text: "Ping"; enabled: row.modelData.hops.length === 0; onClicked: App.testServer(control.profileKey, row.modelData.id, "tcp") }
                ActionButton { text: row.modelData.pinned ? "★" : "☆"; tooltip: row.modelData.pinned ? "Unpin server" : "Pin server"; onClicked: coreDeck.setServerPinnedFromUi(control.profileKey, row.modelData.id, !row.modelData.pinned) }
                ActionButton { text: "⋮"; onClicked: row.openMenu() }
            }
            DropArea {
                anchors.fill: parent
                keys: ["coredeck-pinned-server"]
                onDropped: function(drop) {
                    drop.acceptProposedAction()
                    const source = drop.source && drop.source.modelData
                    if (!source || !source.pinned || !row.modelData.pinned || source.id === row.modelData.id) return
                    const profile = App.profilesData[control.profileKey]
                    const ids = profile ? profile.servers.filter(s => s.pinned).map(s => s.id) : []
                    const from = ids.indexOf(source.id)
                    if (from < 0 || ids.indexOf(row.modelData.id) < 0) return
                    const movedId = ids.splice(from, 1)[0]
                    const to = ids.indexOf(row.modelData.id)
                    if (to < 0) return
                    ids.splice(to, 0, movedId)
                    coreDeck.reorderPinnedServersFromUi(control.profileKey, ids)
                    App.revision++
                }
            }
        }
    }
    Text { visible: control.serversList.length === 0; text: "No servers here."; color: Theme.textDim }

    Menu {
        id: menu
        MenuItem { text: "Edit Server…"; enabled: control.current.hops.length === 0; onTriggered: App.serverEditRequested(control.profileKey, control.current.id) }
        MenuItem { text: "Edit Chain / Hops"; enabled: control.current.hops.length > 0; onTriggered: App.chainEditRequested(control.profileKey, control.current.id) }
        MenuItem { text: "TCP Test"; onTriggered: App.testServer(control.profileKey, control.current.id, "tcp") }
        MenuItem { text: "Real Test"; onTriggered: App.testServer(control.profileKey, control.current.id, "real") }
        MenuItem { text: "Speed Test"; onTriggered: App.testServer(control.profileKey, control.current.id, "speed") }
        MenuItem { text: "Last Result"; onTriggered: App.infoRequested(control.current.name, control.current.result) }
        MenuItem { text: "Test History…"; onTriggered: { historyPopup.serverName = control.current.name; historyPopup.serverId = control.current.id; historyPopup.historyRows = coreDeck.serverTestHistoryFromUi(control.current.id, 100); historyPopup.open() } }
        MenuSeparator {}
        MenuItem { text: control.current.pinned ? "Unpin" : "Pin"; onTriggered: coreDeck.setServerPinnedFromUi(control.profileKey, control.current.id, !control.current.pinned) }
        MenuItem { text: "Duplicate"; onTriggered: coreDeck.duplicateServerFromUi(control.profileKey, control.current.id) }
        MenuItem { text: "Copy"; onTriggered: coreDeck.copyServerToClipboardFromUi(control.profileKey, control.current.id) }
        MenuItem { text: control.current.enabled ? "Disable" : "Enable"; onTriggered: coreDeck.toggleServerEnabledFromUi(control.profileKey, control.current.id, !control.current.enabled) }
        MenuItem { text: "Delete…"; onTriggered: App.deleteServer(control.profileKey, control.current.id) }
    }

    Popup {
        id: historyPopup
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 560
        height: 420
        modal: true
        focus: true
        padding: 16
        property string serverName: ""
        property string serverId: ""
        property var historyRows: []
        background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 8 }
        contentItem: ColumnLayout {
            spacing: 10
            Label { text: "Test history — " + historyPopup.serverName; font.bold: true; color: Theme.textMain; Layout.fillWidth: true; elide: Text.ElideRight }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Mode"; color: Theme.textMuted; Layout.preferredWidth: 75 }
                Label { text: "Result"; color: Theme.textMuted; Layout.fillWidth: true }
                Label { text: "Date (UTC)"; color: Theme.textMuted; Layout.preferredWidth: 175 }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: historyPopup.historyRows
                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: 38
                    radius: 4
                    color: Theme.bgElevated
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        Label { text: modelData.mode.toUpperCase(); color: Theme.textMain; Layout.preferredWidth: 75 }
                        Label { text: modelData.result; color: modelData.status === "success" ? Theme.textMain : Theme.textMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                        Label { text: modelData.testedAtUtc; color: Theme.textMuted; Layout.preferredWidth: 175; font.pixelSize: 10 }
                    }
                }
            }
            Label { visible: historyPopup.historyRows.length === 0; text: "No test history yet."; color: Theme.textMuted }
            RowLayout { Layout.fillWidth: true; Item { Layout.fillWidth: true } ActionButton { text: "Close"; onClicked: historyPopup.close() } }
        }
    }
}
