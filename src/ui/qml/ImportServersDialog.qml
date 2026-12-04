import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(760, parent ? parent.width - 40 : 760)
    height: Math.min(620, parent ? parent.height - 40 : 620)
    title: "Import servers"
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"
    property string resultText: ""

    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: 16 }
    contentItem: ColumnLayout {
        spacing: 12
        ColumnLayout {
            spacing: 3
            Label { text: "Import share links"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
            Label { text: "Paste supported VLESS, VMess, Trojan, Shadowsocks, SOCKS, HTTP, Hysteria2, TUIC, AnyTLS or NaiveProxy links. One link per line."; color: root.mutedText; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        }
        TextArea {
            id: linksField
            Layout.fillWidth: true
            Layout.fillHeight: true
            placeholderText: "vless://…\nvmess://…\ntrojan://…"
            wrapMode: TextEdit.NoWrap
            selectByMouse: true
            color: root.primaryText
            font.family: "monospace"
            font.pixelSize: 12
            background: Rectangle { color: root.surface2; border.color: root.borderColor; radius: 8 }
        }
        Label { visible: root.resultText.length > 0; Layout.fillWidth: true; text: root.resultText; color: root.mutedText; font.pixelSize: 11; wrapMode: Text.WordWrap }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: "Import to Profile"
            highlighted: true
            enabled: linksField.text.trim().length > 0
            onClicked: {
                root.resultText = coreDeck.importServerLinksFromUi(linksField.text)
                var match = root.resultText.match(/Imported (\d+) server/)
                if (match && Number(match[1]) > 0 && root.resultText.indexOf("Line ") < 0) root.accept()
            }
        }
        onRejected: root.reject()
    }
    function openForCreate() {
        linksField.text = ""
        resultText = ""
        open()
    }
}
