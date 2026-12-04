import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(720, parent ? parent.width - 40 : 720)
    height: Math.min(760, parent ? parent.height - 40 : 760)
    title: editingServerId.length ? "Edit Server" : "Add Server"
    property string protocol: "vless"
    property string editingServerId: ""
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light"
    function templateFor(type) {
        switch (type) {
        case "vless": return '{"user":"","flow":"","net":"raw","headerType":"none","security":"none","sni":"","fp":"chrome","pbk":"","sid":"","spx":"/","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "vmess": return '{"id":"","aid":"0","scy":"auto","net":"raw","headerType":"none","security":"none","sni":"","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "trojan": return '{"password":"","net":"raw","headerType":"none","security":"tls","sni":"","fp":"chrome","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "shadowsocks": return '{"method":"chacha20-ietf-poly1305","password":""}'
        case "socks": return '{"user":"","password":""}'
        case "http": return '{"user":"","password":""}'
        case "wireguard": return '{"privateKey":"","peerPublicKey":"","preSharedKey":"","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0, ::/0","keepalive":"25","mtu":"1408","reserved":""}'
        case "hysteria2": return '{"password":"","sni":"","fp":"chrome","allowInsecure":false,"obfsType":"","obfsPassword":"","upMbps":"","downMbps":""}'
        case "tuic": return '{"uuid":"","password":"","congestionControl":"bbr","udpRelayMode":"native","zeroRtt":false,"sni":"","fp":"chrome","allowInsecure":false}'
        case "shadowtls": return '{"shadowtlsVersion":"3","shadowtlsPassword":"","innerMethod":"2022-blake3-aes-128-gcm","innerPassword":"","sni":"","fp":"chrome","allowInsecure":false}'
        case "ssh": return '{"sshUser":"root","sshPassword":"","sshPrivateKeyPath":"","sshHostKey":""}'
        }
        return "{}"
    }
    function openForCreate(type) {
        protocol = type
        editingServerId = ""
        nameField.text = type.toUpperCase() + " Server"
        addressField.text = ""
        portField.text = type === "socks" ? "1080" : (type === "http" ? "8080" : (type === "wireguard" ? "51820" : "443"))
        settingsField.text = templateFor(type)
        open()
    }
    function openForEdit(data) {
        protocol = data.protocol
        editingServerId = data.id
        nameField.text = data.name
        addressField.text = data.address
        portField.text = String(data.port)
        settingsField.text = data.settingsJson
        open()
    }
    background: Rectangle { color: root.lightTheme ? "#f8fafc" : "#151d27"; border.color: root.lightTheme ? "#d1dae4" : "#354655"; radius: 8 }
    contentItem: ColumnLayout {
        spacing: 10
        Label { text: protocol.toUpperCase() + " SERVER"; color: root.lightTheme ? "#1c2835" : "#e7edf5"; font.pixelSize: 17; font.bold: true }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            Label { text: "Name"; color: root.lightTheme ? "#5e6d7c" : "#a7b3c1" }
            TextField { id: nameField; Layout.fillWidth: true; placeholderText: "Server name" }
            Label { text: "Server address"; color: "#a7b3c1" }
            TextField { id: addressField; Layout.fillWidth: true; placeholderText: "example.com" }
            Label { text: "Port"; color: "#a7b3c1" }
            TextField { id: portField; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly; placeholderText: "443" }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: "PROTOCOL SETTINGS · JSON"; color: "#a7b3c1"; font.pixelSize: 9; font.bold: true }
            Item { Layout.fillWidth: true }
            Button { text: "Reset template"; onClicked: settingsField.text = root.templateFor(root.protocol) }
        }
        TextArea {
            id: settingsField
            Layout.fillWidth: true
            Layout.fillHeight: true
            selectByMouse: true
            wrapMode: TextEdit.NoWrap
            font.family: "monospace"
            font.pixelSize: 11
            color: "#e7edf5"
            background: Rectangle { color: root.lightTheme ? "#eef2f6" : "#0d141d"; border.color: root.lightTheme ? "#d1dae4" : "#354655"; radius: 5 }
        }
        Label { text: "Enter the protocol-specific fields as a JSON object. Credentials are stored in the Profile database and are not displayed in logs."; color: "#a7b3c1"; font.pixelSize: 9; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: root.editingServerId.length ? "Save Changes" : "Save Server"
            onClicked: if (coreDeck.saveServerFromUi(nameField.text, root.protocol, addressField.text, Number(portField.text), settingsField.text, root.editingServerId)) root.accept()
        }
        onRejected: root.reject()
    }
}