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
    Layout.preferredHeight: Math.max(44, Math.min(serversList.length * 44, 440))
    onServersListChanged: { const y = list.contentY; list.model = serversList; list.contentY = Math.min(y, Math.max(0, list.contentHeight - list.height)) }

    ListView {
        id: list
        anchors.fill: parent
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
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 8
                Text { text: row.modelData.name; color: Theme.textMain; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                Text { text: row.modelData.proto; color: Theme.textMain; Layout.preferredWidth: 90 }
                Text { text: row.modelData.hops.length ? row.modelData.net : row.modelData.addr; color: Theme.textMuted; Layout.preferredWidth: 190; elide: Text.ElideRight }
                Text { text: row.modelData.ping >= 0 ? row.modelData.ping + " ms" : (row.modelData.status === "Not tested" ? "—" : "Failed"); color: row.modelData.ping >= 0 ? App.pingColor(row.modelData.ping) : Theme.textDim; Layout.preferredWidth: 60 }
                ActionButton { text: "Ping"; enabled: row.modelData.hops.length === 0; onClicked: App.testServer(control.profileKey, row.modelData.id, "tcp") }
                ActionButton { text: row.modelData.favorite ? "★" : "☆"; onClicked: coreDeck.setFavoriteFromUi(control.profileKey, row.modelData.id, !row.modelData.favorite) }
                ActionButton { text: "⋮"; onClicked: row.openMenu() }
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
        MenuSeparator {}
        MenuItem { text: "Duplicate"; onTriggered: coreDeck.duplicateServerFromUi(control.profileKey, control.current.id) }
        MenuItem { text: "Copy"; onTriggered: coreDeck.copyServerToClipboardFromUi(control.profileKey, control.current.id) }
        MenuItem { text: control.current.enabled ? "Disable" : "Enable"; onTriggered: coreDeck.toggleServerEnabledFromUi(control.profileKey, control.current.id, !control.current.enabled) }
        MenuItem { text: "Delete…"; onTriggered: App.deleteServer(control.profileKey, control.current.id) }
    }
}
