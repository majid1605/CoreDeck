import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, parent ? parent.width - 32 : 520)
    title: "Add local proxy hop"
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"

    function openForCreate() {
        nameField.text = "Local SOCKS hop"
        addressField.text = "127.0.0.1"
        portField.text = "10830"
        protocolBox.currentIndex = 0
        open()
    }

    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: 14 }
    header: ColumnLayout {
        spacing: 4
        Label { text: "Add local proxy hop"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
        Label { text: "Save a local SOCKS or HTTP endpoint as a reusable server in " + coreDeck.selectedProfileName + "."; color: root.mutedText; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    }
    contentItem: ColumnLayout {
        spacing: 12
        Label { text: "PROTOCOL"; color: root.mutedText; font.pixelSize: 10; font.bold: true }
        ComboBox {
            id: protocolBox
            Layout.fillWidth: true
            model: [{label:"SOCKS5",value:"socks"},{label:"HTTP",value:"http"}]
            textRole: "label"
            valueRole: "value"
            onActivated: nameField.text = currentValue === "socks" ? "Local SOCKS hop" : "Local HTTP hop"
        }
        Label { text: "REMARK"; color: root.mutedText; font.pixelSize: 10; font.bold: true }
        TextField { id: nameField; Layout.fillWidth: true; placeholderText: "Local proxy name" }
        Label { text: "LISTEN ADDRESS"; color: root.mutedText; font.pixelSize: 10; font.bold: true }
        TextField { id: addressField; Layout.fillWidth: true; placeholderText: "127.0.0.1" }
        Label { text: "PORT"; color: root.mutedText; font.pixelSize: 10; font.bold: true }
        TextField { id: portField; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly; placeholderText: "10830" }
        Label { text: "Credentials can be added later by editing this server."; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: "Save hop to profile"
            highlighted: true
            enabled: nameField.text.trim().length > 0 && addressField.text.trim().length > 0 && Number(portField.text) >= 1 && Number(portField.text) <= 65535
            onClicked: {
                var settings = "{}"
                if (coreDeck.saveServerFromUi(nameField.text, protocolBox.currentValue, addressField.text, Number(portField.text), settings, "")) root.accept()
            }
        }
        onRejected: root.reject()
    }
}
