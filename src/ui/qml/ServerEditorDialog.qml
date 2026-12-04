import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(920, parent ? parent.width - 40 : 920)
    height: Math.min(820, parent ? parent.height - 40 : 820)
    title: editingServerId.length ? "Edit server" : "Add server"
    property string protocol: "vless"
    property string editingServerId: ""
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light"
    property bool showRawJson: false
    property var settingsModel: []
    readonly property color surface: lightTheme ? "#FFFFFF" : "#12161D"
    readonly property color surface2: lightTheme ? "#F0F2F5" : "#171C24"
    readonly property color borderColor: lightTheme ? "#E1E5EB" : "#222934"
    readonly property color primaryText: lightTheme ? "#12161D" : "#E6EAF0"
    readonly property color secondaryText: lightTheme ? "#3B4350" : "#B4BCC8"
    readonly property color mutedText: lightTheme ? "#5E6875" : "#8B95A3"
    readonly property color accent: lightTheme ? "#2F6BEF" : "#5B8CFF"

    function templateFor(type) {
        switch (type) {
        case "vless": return '{"user":"","flow":"","net":"raw","headerType":"none","security":"none","sni":"","fp":"chrome","pbk":"","sid":"","spx":"/","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "vmess": return '{"id":"","aid":"0","scy":"auto","net":"raw","headerType":"none","security":"none","sni":"","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "trojan": return '{"password":"","net":"raw","headerType":"none","security":"tls","sni":"","fp":"chrome","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "shadowsocks": return '{"method":"chacha20-ietf-poly1305","password":""}'
        case "socks": return '{"user":"","password":""}'
        case "http": return '{"user":"","password":"","tls":false}'
        case "wireguard": return '{"privateKey":"","peerPublicKey":"","preSharedKey":"","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0, ::/0","keepalive":"25","mtu":"1408","reserved":""}'
        case "hysteria2": return '{"password":"","sni":"","fp":"chrome","allowInsecure":false,"obfsType":"","obfsPassword":"","upMbps":"","downMbps":""}'
        case "tuic": return '{"uuid":"","password":"","congestionControl":"bbr","udpRelayMode":"native","zeroRtt":false,"sni":"","fp":"chrome","allowInsecure":false}'
        case "shadowtls": return '{"shadowtlsVersion":"3","shadowtlsPassword":"","innerMethod":"2022-blake3-aes-128-gcm","innerPassword":"","sni":"","fp":"chrome","allowInsecure":false}'
        case "ssh": return '{"sshUser":"root","sshPassword":"","sshPrivateKeyPath":"","sshHostKey":""}'
        }
        return "{}"
    }
    function loadSettings(json) {
        var parsed
        try { parsed = JSON.parse(json) } catch (error) { parsed = {} }
        var rows = []
        Object.keys(parsed).forEach(function(key) { rows.push({ key: key, value: parsed[key] }) })
        settingsModel = rows
        settingsField.text = JSON.stringify(parsed, null, 2)
    }
    function updateSetting(key, value) {
        var parsed
        try { parsed = JSON.parse(settingsField.text) } catch (error) { parsed = {} }
        parsed[key] = value
        loadSettings(JSON.stringify(parsed))
    }
    function applyRawJson() {
        try {
            var parsed = JSON.parse(settingsField.text)
            if (parsed === null || Array.isArray(parsed) || typeof parsed !== "object") return false
            loadSettings(JSON.stringify(parsed))
            return true
        } catch (error) {
            return false
        }
    }
    function openForCreate(type) {
        protocol = type
        editingServerId = ""
        nameField.text = type.toUpperCase() + " Server"
        addressField.text = ""
        portField.text = type === "socks" ? "1080" : (type === "http" ? "8080" : (type === "wireguard" ? "51820" : "443"))
        loadSettings(templateFor(type))
        showRawJson = false
        open()
    }
    function openForEdit(data) {
        protocol = data.protocol.toLowerCase()
        editingServerId = data.id
        nameField.text = data.name
        addressField.text = data.address
        portField.text = String(data.port)
        loadSettings(data.settingsJson)
        showRawJson = false
        open()
    }

    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: 16 }
    header: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 18
            Layout.topMargin: 20
            ColumnLayout {
                spacing: 3
                Label { text: root.editingServerId.length ? "Edit " + root.protocol.toUpperCase() + " server" : "New " + root.protocol.toUpperCase() + " server"; color: root.primaryText; font.pixelSize: 20; font.bold: true }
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
            Rectangle { width: 25; height: 25; radius: 13; color: root.accent; Label { anchors.centerIn: parent; text: "✓"; color: "#FFFFFF"; font.bold: true } }
            Label { text: "Type"; color: root.mutedText; font.pixelSize: 12 }
            Rectangle { width: 34; height: 1; color: root.borderColor }
            Rectangle { width: 25; height: 25; radius: 13; color: root.accent; Label { anchors.centerIn: parent; text: "2"; color: "#FFFFFF"; font.bold: true } }
            Label { text: "Parameters"; color: root.primaryText; font.pixelSize: 12; font.bold: true }
            Rectangle { width: 34; height: 1; color: root.borderColor }
            Rectangle { width: 25; height: 25; radius: 13; color: root.surface2; border.color: root.borderColor; Label { anchors.centerIn: parent; text: "3"; color: root.mutedText } }
            Label { text: "Chain & review"; color: root.mutedText; font.pixelSize: 12 }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: root.borderColor }
    }
    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: formColumn.implicitHeight
        ColumnLayout {
            id: formColumn
            width: parent.width
            spacing: 16
            Label { text: "CONNECTION & AUTH"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 650 ? 2 : 1
                columnSpacing: 14
                rowSpacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "Remark"; color: root.secondaryText; font.pixelSize: 11 }
                    TextField { id: nameField; Layout.fillWidth: true; placeholderText: "Server name" }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "Address"; color: root.secondaryText; font.pixelSize: 11 }
                    TextField { id: addressField; Layout.fillWidth: true; placeholderText: "example.com" }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "Port"; color: root.secondaryText; font.pixelSize: 11 }
                    TextField { id: portField; Layout.fillWidth: true; inputMethodHints: Qt.ImhDigitsOnly; placeholderText: "443" }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "PROTOCOL PARAMETERS"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                Item { Layout.fillWidth: true }
                Button { text: "Reset template"; onClicked: root.loadSettings(root.templateFor(root.protocol)) }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 650 ? 2 : 1
                columnSpacing: 14
                rowSpacing: 10
                Repeater {
                    model: root.settingsModel
                    delegate: ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Label { text: modelData.key.replace(/([A-Z])/g, " $1").replace(/^./, function(c) { return c.toUpperCase() }); color: root.secondaryText; font.pixelSize: 11 }
                        CheckBox {
                            visible: typeof modelData.value === "boolean"
                            checked: visible && modelData.value === true
                            text: "Enabled"
                            onToggled: root.updateSetting(modelData.key, checked)
                        }
                        TextField {
                            visible: typeof modelData.value !== "boolean"
                            Layout.fillWidth: true
                            text: modelData.value === null ? "" : String(modelData.value)
                            placeholderText: modelData.key
                            echoMode: /password|privateKey|publicKey|secret/i.test(modelData.key) ? TextInput.Password : TextInput.Normal
                            onEditingFinished: root.updateSetting(modelData.key, text)
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "ADVANCED · RAW JSON"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                Item { Layout.fillWidth: true }
                Button { text: root.showRawJson ? "Hide JSON" : "Edit JSON"; onClicked: root.showRawJson = !root.showRawJson }
            }
            TextArea {
                id: settingsField
                visible: root.showRawJson
                Layout.fillWidth: true
                Layout.preferredHeight: 180
                selectByMouse: true
                wrapMode: TextEdit.NoWrap
                font.family: "monospace"
                font.pixelSize: 11
                color: root.primaryText
                background: Rectangle { color: root.lightTheme ? "#F7F8FA" : "#0A0D12"; border.color: root.borderColor; radius: 8 }
            }
            Button { visible: root.showRawJson; text: "Apply JSON"; onClicked: if (!root.applyRawJson()) rawJsonError.visible = true; else rawJsonError.visible = false }
            Label { id: rawJsonError; visible: false; text: "Invalid JSON object. Correct it before applying."; color: root.lightTheme ? "#C9302C" : "#F26D6D"; font.pixelSize: 10 }
            Label {
                text: "Credentials are saved with this Profile. Sensitive fields are hidden in the editor and redacted from logs."
                color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
        }
        ScrollBar.vertical: ScrollBar {}
    }
    footer: DialogButtonBox {
        standardButtons: DialogButtonBox.Cancel
        Button {
            text: root.editingServerId.length ? "Save changes" : "Save to profile"
            highlighted: true
            onClicked: if (coreDeck.saveServerFromUi(nameField.text, root.protocol, addressField.text, Number(portField.text), settingsField.text, root.editingServerId)) root.accept()
        }
        onRejected: root.reject()
    }
}