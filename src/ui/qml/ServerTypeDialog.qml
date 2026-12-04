import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(920, parent ? parent.width - 40 : 920)
    height: Math.min(820, parent ? parent.height - 40 : 820)
    title: "Add Server"
    signal typeSelected(string type)
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"
    readonly property color accent: lightTheme ? "#2F6BEF" : "#5B8CFF"
    property string selectedType: "vless"
    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: 16 }
    contentItem: ColumnLayout {
        spacing: 16
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 3
                Label { text: "Add server"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
                Label { text: "to profile " + coreDeck.selectedProfileName + " · Manual servers"; color: root.mutedText; font.pixelSize: 12; wrapMode: Text.WordWrap }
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
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 14
            Label { text: "STANDARD"; color: root.mutedText; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
            Label { text: "Xray & sing-box"; color: root.mutedText; font.pixelSize: 10 }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 760 ? 4 : 2
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    model: [
                        { name: "VLESS", type: "vless", abbr: "VL", desc: "Lightweight; supports REALITY and XTLS Vision", core: "BOTH" },
                        { name: "VMess", type: "vmess", abbr: "VM", desc: "Classic V2Ray protocol with built-in encryption", core: "BOTH" },
                        { name: "Trojan", type: "trojan", abbr: "TJ", desc: "Password auth that looks like normal HTTPS", core: "BOTH" },
                        { name: "Shadowsocks", type: "shadowsocks", abbr: "SS", desc: "AEAD and 2022 ciphers, simple and fast", core: "BOTH" },
                        { name: "SOCKS", type: "socks", abbr: "S5", desc: "Upstream SOCKS5 proxy, often a chain hop", core: "BOTH" },
                        { name: "HTTP", type: "http", abbr: "HT", desc: "Upstream HTTP / HTTPS proxy", core: "BOTH" },
                        { name: "WireGuard", type: "wireguard", abbr: "WG", desc: "WireGuard tunnel used as an outbound", core: "BOTH" }
                    ]
                    delegate: Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        onClicked: root.selectedType = modelData.type
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.lightTheme ? "#EAF0FF" : "#1B2740"; border.color: root.borderColor; Label { anchors.centerIn: parent; text: modelData.abbr; color: root.accent; font.pixelSize: 10; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: modelData.core; color: root.mutedText; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.selectedType === modelData.type ? (root.lightTheme ? "#EAF0FF" : "#1B2740") : root.surface2; border.color: root.selectedType === modelData.type ? root.accent : root.borderColor; border.width: root.selectedType === modelData.type ? 1.5 : 1; radius: 9 }
                    }
                }
            }
            Label { text: "QUIC & TUNNELS"; color: root.mutedText; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
            Label { text: "Needs sing-box"; color: root.mutedText; font.pixelSize: 10 }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 760 ? 3 : 2
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    model: [
                        { name: "Hysteria2", type: "hysteria2", abbr: "H2", desc: "QUIC-based, fast on lossy links, port hopping" },
                        { name: "TUIC", type: "tuic", abbr: "TU", desc: "QUIC-based v5 with UUID + password" },
                        { name: "ShadowTLS", type: "shadowtls", abbr: "ST", desc: "Hides Shadowsocks behind a real TLS handshake" },
                        { name: "SSH", type: "ssh", abbr: "SH", desc: "Tunnel through an SSH server" }
                    ]
                    delegate: Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 82
                        onClicked: { root.typeSelected(modelData.type); root.close() }
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.lightTheme ? "#FFF3DF" : "#332817"; border.color: root.borderColor; Label { anchors.centerIn: parent; text: modelData.abbr; color: "#F5A524"; font.pixelSize: 10; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: "SING-BOX"; color: "#F5A524"; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.selectedType === modelData.type ? (root.lightTheme ? "#EAF0FF" : "#1B2740") : root.surface2; border.color: root.selectedType === modelData.type || hovered ? root.accent : root.borderColor; border.width: root.selectedType === modelData.type || hovered ? 1.5 : 1; radius: 9 }
                    }
                }
            }
            Label { text: "SPECIAL"; color: root.mutedText; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 760 ? 3 : 2
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    model: [
                        { name: "Chain", type: "chain", abbr: "⇢", desc: "Join existing servers into one ordered multi-hop route" },
                        { name: "Import", type: "import", abbr: "⧉", desc: "Paste share links, a subscription body, or scan a QR code" }
                    ]
                    delegate: Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 82
                        onClicked: { root.typeSelected(modelData.type); root.close() }
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.lightTheme ? "#EAF0FF" : "#1B2740"; border.color: root.accent; Label { anchors.centerIn: parent; text: modelData.abbr; color: root.accent; font.pixelSize: 14; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: "BOTH"; color: root.accent; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.selectedType === modelData.type ? (root.lightTheme ? "#EAF0FF" : "#1B2740") : root.surface2; border.color: root.selectedType === modelData.type ? root.accent : root.borderColor; border.width: root.selectedType === modelData.type ? 1.5 : 1; radius: 9 }
                    }
                }
            }
        }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: "Next →"
            highlighted: true
            onClicked: {
                root.typeSelected(root.selectedType)
                root.accept()
            }
        }
    }
    }
}