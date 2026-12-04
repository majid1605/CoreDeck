import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(920, parent ? parent.width - 40 : 920)
    title: "Add Server"
    signal typeSelected(string type)
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light"
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"
    readonly property color accent: lightTheme ? "#2F6BEF" : "#5B8CFF"
    standardButtons: Dialog.Cancel
    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: 16 }
    contentItem: ColumnLayout {
        spacing: 16
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 3
                Label { text: "Choose a server type"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
                Label { text: "Add a protocol server or define a reusable multi-hop Proxy Chain in this Profile."; color: root.mutedText; font.pixelSize: 11; wrapMode: Text.WordWrap }
            }
        }
        RowLayout {
            spacing: 10
            Rectangle { width: 25; height: 25; radius: 13; color: root.accent; Label { anchors.centerIn: parent; text: "1"; color: "#FFFFFF"; font.bold: true } }
            Label { text: "Type"; color: root.primaryText; font.pixelSize: 12; font.bold: true }
            Rectangle { width: 38; height: 1; color: root.borderColor }
            Rectangle { width: 25; height: 25; radius: 13; color: root.surface2; border.color: root.borderColor; Label { anchors.centerIn: parent; text: "2"; color: root.mutedText } }
            Label { text: "Parameters"; color: root.mutedText; font.pixelSize: 12 }
            Rectangle { width: 38; height: 1; color: root.borderColor }
            Rectangle { width: 25; height: 25; radius: 13; color: root.surface2; border.color: root.borderColor; Label { anchors.centerIn: parent; text: "3"; color: root.mutedText } }
            Label { text: "Chain & review"; color: root.mutedText; font.pixelSize: 12 }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: width > 760 ? 3 : 2
            columnSpacing: 10
            rowSpacing: 10
            Repeater {
                model: [
                    { name: "Proxy Chain", type: "chain", desc: "Create an ordered multi-hop route from servers in this Profile" },
                    { name: "VLESS", type: "vless", desc: "REALITY / Vision" },
                    { name: "VMess", type: "vmess", desc: "V2Ray protocol" },
                    { name: "Trojan", type: "trojan", desc: "TLS password auth" },
                    { name: "Shadowsocks", type: "shadowsocks", desc: "AEAD ciphers" },
                    { name: "SOCKS", type: "socks", desc: "SOCKS5 upstream" },
                    { name: "HTTP", type: "http", desc: "HTTP proxy" },
                    { name: "WireGuard", type: "wireguard", desc: "Tunnel outbound" },
                    { name: "Hysteria2", type: "hysteria2", desc: "QUIC transport" },
                    { name: "TUIC", type: "tuic", desc: "QUIC v5" },
                    { name: "ShadowTLS", type: "shadowtls", desc: "TLS camouflage" },
                    { name: "SSH", type: "ssh", desc: "SSH tunnel" },
                    { name: "Import", type: "import", desc: "Paste share links into this Profile" }
                ]
                delegate: Button {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 76
                    onClicked: { root.typeSelected(modelData.type); root.close() }
                    contentItem: Column {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4
                        Text { text: modelData.name; color: root.primaryText; font.bold: true; font.pixelSize: 12 }
                        Text { text: modelData.desc; color: root.mutedText; font.pixelSize: 9; wrapMode: Text.WordWrap }
                    }
                    background: Rectangle {
                        color: modelData.type === "chain" ? (root.lightTheme ? "#EAF0FF" : "#1B2740") : root.surface2
                        border.color: modelData.type === "chain" ? root.accent : root.borderColor
                        radius: 9
                    }
                }
            }
        }
    }
}