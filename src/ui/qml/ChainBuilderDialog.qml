import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(720, parent ? parent.width - 40 : 720)
    height: Math.min(720, parent ? parent.height - 40 : 720)
    title: editingChainId.length ? "Edit Proxy Chain" : "Create Proxy Chain"
    property var selectedHops: []
    property string editingChainId: ""
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light"
    function openForCreate() { editingChainId = ""; chainName.text = "Proxy Chain"; selectedHops = []; open() }
    function openForEdit(data) { editingChainId = data.id; chainName.text = data.name; selectedHops = data.serverIds || []; open() }
    function moveHop(index, offset) {
        var next = selectedHops.slice()
        var target = index + offset
        if (target < 0 || target >= next.length) return
        var value = next[index]
        next[index] = next[target]
        next[target] = value
        selectedHops = next
    }
    background: Rectangle { color: root.lightTheme ? "#f8fafc" : "#151d27"; border.color: root.lightTheme ? "#d1dae4" : "#354655"; radius: 8 }
    contentItem: ColumnLayout {
        spacing: 10
        Label { text: "Build a multi-hop route"; color: root.lightTheme ? "#1c2835" : "#e7edf5"; font.pixelSize: 18; font.bold: true }
        Label { text: "Choose at least two enabled, non-chain servers from " + coreDeck.selectedProfileName + ". Selection order defines entry-to-exit routing."; color: root.lightTheme ? "#5e6d7c" : "#a7b3c1"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        TextField { id: chainName; Layout.fillWidth: true; placeholderText: "Proxy Chain name"; text: "Proxy Chain" }
        Label { text: "AVAILABLE SERVERS"; color: "#a7b3c1"; font.pixelSize: 9; font.bold: true }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 210
            clip: true
            spacing: 4
            model: coreDeck.selectedProfileServers.filter(function(server) { return !server.chain && server.enabled })
            delegate: ItemDelegate {
                width: ListView.view.width
                height: 38
                contentItem: RowLayout {
                    CheckBox {
                        checked: root.selectedHops.indexOf(modelData.id) >= 0
                        onToggled: {
                            var next = root.selectedHops.slice()
                            var at = next.indexOf(modelData.id)
                            if (checked && at < 0) next.push(modelData.id)
                            else if (!checked && at >= 0) next.splice(at, 1)
                            root.selectedHops = next
                        }
                    }
                    Text { text: modelData.name + "  ·  " + modelData.protocol; color: "#e7edf5"; font.pixelSize: 11; Layout.fillWidth: true }
                    Text { text: modelData.address + ":" + modelData.port; color: "#a7b3c1"; font.pixelSize: 9 }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "ROUTE ORDER  ·  " + root.selectedHops.length + " Hops"; color: "#a7b3c1"; font.pixelSize: 9; font.bold: true }
            Item { Layout.fillWidth: true }
            Label { text: "Use arrows to reorder"; color: "#a7b3c1"; font.pixelSize: 9 }
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 3
            model: root.selectedHops
            delegate: Rectangle {
                width: ListView.view.width
                height: 34
                radius: 4
                color: root.lightTheme ? "#eef2f6" : "#202c38"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 4
                    Text { text: (index + 1) + "."; color: "#4b8ee8"; font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        color: "#e7edf5"
                        font.pixelSize: 10
                        text: {
                            var found = coreDeck.selectedProfileServers.find(function(server) { return server.id === modelData })
                            return found ? found.name : "Missing server"
                        }
                    }
                    ToolButton { text: "↑"; enabled: index > 0; onClicked: root.moveHop(index, -1) }
                    ToolButton { text: "↓"; enabled: index < root.selectedHops.length - 1; onClicked: root.moveHop(index, 1) }
                }
            }
        }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: "Save Chain"
            enabled: chainName.text.trim().length > 0 && root.selectedHops.length >= 2
            onClicked: if (coreDeck.saveChainFromUi(chainName.text, root.selectedHops, root.editingChainId)) root.accept()
        }
        onRejected: root.reject()
    }
}