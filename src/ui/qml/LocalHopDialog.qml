import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    property real uiScaleFactor: 1
    property int cardRadius: 12
    property var customThemeTokens: ({})
    width: Math.min(520 * uiScaleFactor, parent ? parent.width - 32 : 520 * uiScaleFactor)
    title: "Add local proxy hop"
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property bool navyTheme: coreDeck.currentTheme === "midnight-navy"
    readonly property bool oledTheme: coreDeck.currentTheme === "oled-black"
    readonly property color surface: root.customThemeTokens.surface || (navyTheme ? "#18263F" : (oledTheme ? "#0D0D0F" : (lightTheme ? "#FFFFFF" : "#12161D")))
    readonly property color surface2: root.customThemeTokens.secondarySurface || (navyTheme ? "#1E2D49" : (oledTheme ? "#141418" : (lightTheme ? "#F0F2F5" : "#171C24")))
    readonly property color borderColor: root.customThemeTokens.border || (navyTheme ? "#2A3A57" : (oledTheme ? "#1F1F24" : (lightTheme ? "#E1E5EB" : "#222934")))
    readonly property color primaryText: root.customThemeTokens.text || (navyTheme ? "#E8EEF8" : (oledTheme ? "#F2F2F2" : (lightTheme ? "#12161D" : "#E6EAF0")))
    readonly property color mutedText: root.customThemeTokens.muted || (navyTheme ? "#94A3BB" : (oledTheme ? "#8E8E96" : (lightTheme ? "#5E6875" : "#8B95A3")))

    function openForCreate() {
        nameField.text = "Local SOCKS hop"
        addressField.text = "127.0.0.1"
        portField.text = "10830"
        protocolBox.currentIndex = 0
        open()
    }

    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: root.cardRadius }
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
