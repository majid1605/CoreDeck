import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(760, parent ? parent.width - 40 : 760)
    title: "Add Server"
    signal typeSelected(string type)
    standardButtons: Dialog.Cancel
    background: Rectangle { color: "#151d27"; border.color: "#354655"; radius: 8 }
    contentItem: ColumnLayout {
        spacing: 12
        Label { text: "Choose a server type"; color: "#e7edf5"; font.pixelSize: 18; font.bold: true }
        Label { text: "Select a protocol or create a multi-hop Proxy Chain in this same flow."; color: "#a7b3c1"; wrapMode: Text.WordWrap }
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            Repeater {
                model: [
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
                    { name: "Chain", type: "chain", desc: "Join saved servers into a multi-hop route" },
                    { name: "Import", type: "import", desc: "Paste share links" }
                ]
                delegate: Button {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 78
                    onClicked: { root.typeSelected(modelData.type); root.close() }
                    contentItem: Column {
                        spacing: 4
                        Text { text: modelData.name; color: "#e7edf5"; font.bold: true; font.pixelSize: 12 }
                        Text { text: modelData.desc; color: "#a7b3c1"; font.pixelSize: 9; wrapMode: Text.WordWrap }
                    }
                    background: Rectangle { color: "#202c38"; border.color: modelData.type === "chain" ? "#4b8ee8" : "#354655"; radius: 6 }
                }
            }
        }
    }
}