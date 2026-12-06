import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(920, parent ? parent.width - 40 : 920)
    height: Math.min(820, parent ? parent.height - 40 : 820)
    title: editingChainId.length ? "Edit chain" : "New chain"
    property var selectedHops: []
    property string editingChainId: ""
    property var localHopDialog: null
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color borderStrong: lightTheme ? "#CDD3DB" : "#2A313C"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color secondaryText: lightTheme ? "#3B4350" : "#B4BCC8"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"
    readonly property color accent: lightTheme ? "#2F6BEF" : "#5B8CFF"
    readonly property color accentSoft: lightTheme ? "#EAF0FF" : "#1B2740"

    function openForCreate() {
        editingChainId = ""
        chainName.text = "Proxy Chain"
        selectedHops = []
        open()
    }
    function openForEdit(data) {
        editingChainId = data.id
        chainName.text = data.name
        selectedHops = data.serverIds || []
        open()
    }
    function moveHop(index, offset) {
        var next = selectedHops.slice()
        var target = index + offset
        if (target < 0 || target >= next.length) return
        var value = next[index]
        next[index] = next[target]
        next[target] = value
        selectedHops = next
    }
    function serverFor(id) {
        return coreDeck.selectedProfileServers.find(function(server) { return server.id === id })
    }

    background: Rectangle {
        color: root.surface
        border.color: root.borderColor
        radius: 16
    }
    header: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 18
            Layout.topMargin: 20
            ColumnLayout {
                spacing: 3
                Label { text: root.editingChainId.length ? "Edit chain" : "New chain"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
                Label { text: "to profile " + coreDeck.selectedProfileName + " · Manual servers"; color: root.mutedText; font.pixelSize: 12 }
            }
            Item { Layout.fillWidth: true }
            ToolButton { text: "×"; font.pixelSize: 20; onClicked: root.reject() }
        }
        RowLayout {
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.bottomMargin: 14
            spacing: 10
            Repeater {
                model: ["1  Type", "2  Hops & review"]
                delegate: RowLayout {
                    spacing: 8
                    Rectangle {
                        width: 25; height: 25; radius: 13
                        color: index === 1 ? root.accent : root.accentSoft
                        Text { anchors.centerIn: parent; text: index === 1 ? "2" : "✓"; color: index === 1 ? "#FFFFFF" : root.accent; font.bold: true; font.pixelSize: 11 }
                    }
                    Label { text: modelData.substring(3); color: index === 1 ? root.primaryText : root.mutedText; font.pixelSize: 12; font.bold: index === 1 }
                    Rectangle { visible: index === 0; Layout.preferredWidth: 34; height: 1; color: root.borderStrong }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: root.borderColor }
    }
    contentItem: ColumnLayout {
        spacing: 14
        Label { text: "CHAIN NAME"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
        TextField { id: chainName; Layout.fillWidth: true; placeholderText: "e.g. DE → TR double hop" }
        Label { text: "HOPS (FIRST → EXIT)"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
        Label {
            text: "Select enabled servers from this profile. The order below is the exact connection order."
            color: root.secondaryText; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 150
            clip: true
            spacing: 4
            model: coreDeck.selectedProfileServers.filter(function(server) {
                return !server.chain && server.enabled && server.protocol !== "subscription"
            })
            delegate: Rectangle {
                width: ListView.view.width
                height: 62
                radius: 8
                color: root.selectedHops.indexOf(modelData.id) >= 0 ? root.accentSoft : root.surface2
                border.color: root.selectedHops.indexOf(modelData.id) >= 0 ? root.accent : root.borderColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 12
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
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Label { text: modelData.name + " · " + modelData.address + ":" + modelData.port; color: root.primaryText; font.family: "monospace"; font.pixelSize: 11; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { text: modelData.protocol + " · " + modelData.transportDetails + " · TCP " + modelData.tcpResult + " · REAL " + modelData.realResult + " · SPEED " + modelData.speedResult; color: root.secondaryText; font.pixelSize: 9; elide: Text.ElideRight; Layout.fillWidth: true }
                        Label { text: modelData.lastTestedLabel; color: root.mutedText; font.pixelSize: 8 }
                    }
                    Label { text: root.selectedHops.indexOf(modelData.id) >= 0 ? "SELECTED" : ""; color: root.accent; font.pixelSize: 9; font.bold: true }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Button { text: "+ Local SOCKS / HTTP hop…"; onClicked: if (root.localHopDialog) root.localHopDialog.openForCreate() }
            Item { Layout.fillWidth: true }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "ROUTE ORDER · " + root.selectedHops.length + " HOPS"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            Item { Layout.fillWidth: true }
            Label { text: "Use arrows to reorder"; color: root.mutedText; font.pixelSize: 10 }
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(54, Math.min(180, root.selectedHops.length * 58))
            clip: true
            spacing: 5
            model: root.selectedHops
            delegate: Rectangle {
                width: ListView.view.width
                height: 52
                radius: 8
                color: root.surface2
                border.color: root.borderColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 10
                    Rectangle {
                        width: 26; height: 26; radius: 13
                        color: root.accentSoft
                        Label { anchors.centerIn: parent; text: index + 1; color: root.accent; font.bold: true; font.pixelSize: 11 }
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Label {
                            text: {
                                var server = root.serverFor(modelData)
                                return server ? server.address + ":" + server.port : "Missing endpoint"
                            }
                            color: root.primaryText; font.family: "monospace"; font.pixelSize: 12; font.bold: true
                        }
                    }
                    ToolButton { text: "↑"; enabled: index > 0; onClicked: root.moveHop(index, -1) }
                    ToolButton { text: "↓"; enabled: index < root.selectedHops.length - 1; onClicked: root.moveHop(index, 1) }
                    ToolButton {
                        text: "×"
                        onClicked: {
                            var next = root.selectedHops.slice()
                            next.splice(index, 1)
                            root.selectedHops = next
                        }
                    }
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 66
            radius: 8
            color: root.surface2
            border.color: root.borderColor
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6
                Label { text: "ROUTE PREVIEW"; color: root.mutedText; font.pixelSize: 10; font.bold: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: root.selectedHops
                        delegate: RowLayout {
                            spacing: 6
                            Rectangle {
                                radius: 6
                                color: root.accentSoft
                                border.color: root.borderColor
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: Math.max(74, hopLabel.implicitWidth + 18)
                                Label { id: hopLabel; anchors.centerIn: parent; text: root.serverFor(modelData) ? root.serverFor(modelData).address + ":" + root.serverFor(modelData).port : "Missing endpoint"; color: root.primaryText; font.family: "monospace"; font.pixelSize: 10 }
                            }
                            Label { visible: index < root.selectedHops.length - 1; text: "→"; color: root.mutedText; font.pixelSize: 13 }
                        }
                    }
                    Label { visible: root.selectedHops.length > 0; text: "→ Internet"; color: root.mutedText; font.pixelSize: 10 }
                    Item { Layout.fillWidth: true }
                }
            }
        }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: "Save to profile"
            highlighted: true
            enabled: chainName.text.trim().length > 0 && root.selectedHops.length >= 2 && root.selectedHops.every(function(id) { return !!root.serverFor(id) })
            onClicked: if (coreDeck.saveChainFromUi(chainName.text, root.selectedHops, root.editingChainId)) root.accept()
        }
        onRejected: root.reject()
    }
}