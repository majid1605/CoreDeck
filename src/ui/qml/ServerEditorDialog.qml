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
    property string codeFontFamily: "monospace"
    width: Math.min(920 * uiScaleFactor, parent ? parent.width - 40 : 920 * uiScaleFactor)
    height: Math.min(820 * uiScaleFactor, parent ? parent.height - 40 : 820 * uiScaleFactor)
    title: editingServerId.length ? "Edit server" : (currentStep === 1 ? "Add server" : (chainType ? "New Visual Chain" : "New " + protocol.toUpperCase() + " server"))
    signal importRequested()
    property string protocol: "vless"
    property string editingServerId: ""
    property var localHopDialog: null
    property bool lightTheme: coreDeck.currentTheme === "light" || coreDeck.currentTheme === "paper-light" || coreDeck.currentTheme === "sand-light" || (coreDeck.currentTheme === "system" && coreDeck.systemPrefersLight)
    readonly property bool navyTheme: coreDeck.currentTheme === "midnight-navy"
    readonly property bool oledTheme: coreDeck.currentTheme === "oled-black"
    property bool showRawJson: false
    property var settingsModel: []
    property var selectedHops: []
    property int currentStep: 2
    readonly property bool chainType: protocol === "chain"
    readonly property bool chainStepVisible: chainType ? currentStep === 2 : currentStep === 3
    property string chainMode: "Direct"
    readonly property color surface: root.customThemeTokens.surface || (navyTheme ? "#18263F" : (oledTheme ? "#0D0D0F" : (lightTheme ? "#FFFFFF" : "#12161D")))
    readonly property color surface2: root.customThemeTokens.secondarySurface || (navyTheme ? "#1E2D49" : (oledTheme ? "#141418" : (lightTheme ? "#F0F2F5" : "#171C24")))
    readonly property color borderColor: root.customThemeTokens.border || (navyTheme ? "#2A3A57" : (oledTheme ? "#1F1F24" : (lightTheme ? "#E1E5EB" : "#222934")))
    readonly property color primaryText: root.customThemeTokens.text || (navyTheme ? "#E8EEF8" : (oledTheme ? "#F2F2F2" : (lightTheme ? "#12161D" : "#E6EAF0")))
    readonly property color secondaryText: root.customThemeTokens.secondaryText || (navyTheme ? "#C0CBDD" : (oledTheme ? "#B8B8C0" : (lightTheme ? "#3B4350" : "#B4BCC8")))
    readonly property color mutedText: root.customThemeTokens.muted || (navyTheme ? "#94A3BB" : (oledTheme ? "#8E8E96" : (lightTheme ? "#5E6875" : "#8B95A3")))
    readonly property color accent: {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#0E8577" : "#22B8A6"
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#6A4BD8" : "#9B7BFF"
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#A15C00" : "#F5A524"
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#C23A61" : "#F06A8D"
        return lightTheme ? "#2F6BEF" : "#5B8CFF"
    }
    readonly property color onAccent: root.customThemeTokens.onAccent || (lightTheme ? "#FFFFFF" : (oledTheme ? "#000000" : (navyTheme ? "#0F1A2B" : "#0B0E13")))
    function presetAccentSoft() {
        if (coreDeck.currentAccent === "teal") return lightTheme ? "#E3F6F3" : (navyTheme ? "#153B3A" : "#12332F")
        if (coreDeck.currentAccent === "violet") return lightTheme ? "#F0EBFF" : (navyTheme ? "#30264D" : "#29213F")
        if (coreDeck.currentAccent === "amber") return lightTheme ? "#FFF3DF" : (navyTheme ? "#3B301E" : "#332817")
        if (coreDeck.currentAccent === "rose") return lightTheme ? "#FDEBF0" : (navyTheme ? "#3C2535" : "#3A202B")
        return lightTheme ? "#EAF0FF" : (navyTheme ? "#203253" : "#1B2740")
    }
    readonly property color accentSoft: root.customThemeTokens.accentSoft || root.presetAccentSoft()
    readonly property color warn: lightTheme ? "#A15C00" : "#F5A524"
    readonly property color warnSoft: root.customThemeTokens.warningSoft || (navyTheme ? "#3A2D1C" : (oledTheme ? "#2C2113" : (lightTheme ? "#FFF3DF" : "#332817")))
    readonly property color danger: lightTheme ? "#C9302C" : "#F26D6D"
    readonly property color codeSurface: root.customThemeTokens.sunken || (navyTheme ? "#0F1A2B" : (oledTheme ? "#000000" : (lightTheme ? "#F7F8FA" : "#0A0D12")))

    function templateFor(type) {
        switch (type) {
        case "vless": return '{"user":"","flow":"xtls-rprx-vision","encryption":"none","net":"raw","headerType":"none","security":"reality","sni":"","fp":"chrome","pbk":"","sid":"","spx":"/","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "vmess": return '{"id":"","aid":"0","scy":"auto","net":"raw","headerType":"none","security":"none","sni":"","fp":"chrome","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "trojan": return '{"password":"","net":"raw","headerType":"none","security":"tls","sni":"","fp":"chrome","path":"/","host":"","serviceName":"","allowInsecure":false}'
        case "shadowsocks": return '{"method":"chacha20-ietf-poly1305","password":""}'
        case "socks": return '{"user":"","password":""}'
        case "http": return '{"user":"","password":"","tls":false}'
        case "wireguard": return '{"privateKey":"","peerPublicKey":"","preSharedKey":"","localAddress":"10.0.0.2/32","allowedIPs":"0.0.0.0/0, ::/0","keepalive":"25","mtu":"1408","reserved":""}'
        case "hysteria2": return '{"password":"","sni":"","alpn":"h3","fp":"chrome","allowInsecure":false,"obfsType":"","obfsPassword":"","upMbps":"50","downMbps":"200","portHoppingRange":"","hopInterval":"30s"}'
        case "tuic": return '{"uuid":"","password":"","congestionControl":"bbr","udpRelayMode":"native","zeroRtt":false,"sni":"","fp":"chrome","allowInsecure":false}'
        case "shadowtls": return '{"shadowtlsVersion":"3","shadowtlsPassword":"","innerMethod":"2022-blake3-aes-128-gcm","innerPassword":"","sni":"","fp":"chrome","allowInsecure":false}'
        case "ssh": return '{"sshUser":"root","sshPassword":"","sshPrivateKeyPath":"","sshHostKey":""}'
        }
        return "{}"
    }
    function loadSettings(json) {
        var parsed
        try { parsed = JSON.parse(json) } catch (error) { parsed = {} }
        selectedHops = Array.isArray(parsed.dialerServerIds) ? parsed.dialerServerIds : []
        chainMode = selectedHops.length === 0 ? "Direct" : (selectedHops.length === 1 ? "Through one server" : "Multi-hop chain")
        var rows = []
        Object.keys(parsed).forEach(function(key) { if (key !== "dialerServerIds") rows.push({ key: key, value: parsed[key] }) })
        settingsModel = rows
        settingsField.text = JSON.stringify(parsed, null, 2)
    }
    function protocolDescription(type) {
        var descriptions = {
            vless: "Lightweight; supports REALITY and XTLS Vision",
            vmess: "Classic V2Ray protocol with built-in encryption",
            trojan: "Password authentication over TLS",
            shadowsocks: "AEAD and 2022 ciphers, simple and fast",
            socks: "Upstream SOCKS proxy, often used as a chain hop",
            http: "Upstream HTTP or HTTPS proxy",
            wireguard: "WireGuard tunnel used as an outbound",
            hysteria2: "QUIC-based, fast on lossy links, port hopping",
            tuic: "QUIC-based v5 with UUID and password",
            shadowtls: "Hides Shadowsocks behind a real TLS handshake",
            ssh: "Tunnel through an SSH server",
            chain: "Visually build an ordered multi-hop proxy route from this Profile",
            import: "Paste share links or a subscription body"
        }
        return descriptions[type] || "Connection details"
    }
    function protocolAbbreviation(protocolName) {
        var abbreviations = { vless:"VL", vmess:"VM", trojan:"TJ", shadowsocks:"SS", socks:"S5", http:"HT", wireguard:"WG", hysteria2:"H2", tuic:"TU", shadowtls:"ST", ssh:"SH", chain:"⇢", "import":"⧉" }
        return abbreviations[protocolName] || protocolName.slice(0, 2).toUpperCase()
    }
    function optionsForSetting(key) {
        if (key === "net" && protocol === "vmess") return ["raw", "ws", "grpc", "http", "h2", "quic", "kcp", "domainsocket"]
        if (key === "security" && protocol === "vless") return ["none", "tls", "reality"]
        var choices = {
            net: ["raw", "ws", "grpc", "xhttp", "httpupgrade"],
            security: ["none", "tls"],
            headerType: ["none", "http"],
            flow: ["xtls-rprx-vision", "none"],
            encryption: ["none"],
            fp: ["chrome", "firefox", "safari", "ios", "edge", "random", "randomized"],
            scy: ["auto", "none", "zero", "aes-128-gcm", "chacha20-poly1305"],
            method: ["aes-128-gcm", "aes-256-gcm", "chacha20-ietf-poly1305", "2022-blake3-aes-128-gcm", "2022-blake3-aes-256-gcm", "2022-blake3-chacha20-poly1305"],
            obfsType: ["none", "salamander"],
            congestionControl: ["bbr", "cubic", "new_reno"],
            udpRelayMode: ["native", "quic", "hybrid"],
            shadowtlsVersion: ["1", "2", "3"],
            innerMethod: ["aes-128-gcm", "aes-256-gcm", "chacha20-ietf-poly1305", "2022-blake3-aes-128-gcm", "2022-blake3-aes-256-gcm"],
            mode: ["auto", "packet-up", "stream-up", "stream-one"]
        }
        return choices[key] || []
    }
    function settingVisible(key) {
        var net = String(settingValue("net", "raw"))
        var security = String(settingValue("security", (protocol === "trojan" || protocol === "tuic" || protocol === "shadowtls") ? "tls" : "none"))
        if (key === "headerType" && net !== "raw") return false
        if ((key === "path" || key === "host") && ["ws", "httpupgrade", "xhttp", "http", "h2"].indexOf(net) < 0) return false
        if (key === "serviceName" && net !== "grpc") return false
        if (key === "mode" && net !== "xhttp") return false
        if (key === "obfsPassword" && !settingValue("obfsType", "")) return false
        if (["sni", "fp", "allowInsecure", "alpn"].indexOf(key) >= 0) return security !== "none"
        if (["pbk", "sid", "spx"].indexOf(key) >= 0) return protocol === "vless" && security === "reality"
        if (key === "security" && ["vless", "vmess"].indexOf(protocol) < 0) return false
        return true
    }
    function settingValue(key, fallback) {
        try {
            var parsed = JSON.parse(settingsField.text)
            return Object.prototype.hasOwnProperty.call(parsed, key) ? parsed[key] : fallback
        } catch (error) {
            return fallback
        }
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
    function addSelectedHop() {
        if (hopSelector.currentIndex < 0) return
        var id = hopSelector.currentValue
        if (!id || selectedHops.indexOf(id) >= 0 || id === editingServerId) return
        if (chainMode === "Through one server") selectedHops = [id]
        else selectedHops = selectedHops.concat([id])
    }
    function moveHop(index, offset) {
        var next = selectedHops.slice()
        var target = index + offset
        if (index < 0 || index >= next.length || target < 0 || target >= next.length || target === index) return
        var value = next.splice(index, 1)[0]
        next.splice(target, 0, value)
        selectedHops = next
    }
    function saveDialerHops() {
        var parsed
        try { parsed = JSON.parse(settingsField.text) } catch (error) { parsed = {} }
        if (selectedHops.length > 0) parsed.dialerServerIds = selectedHops
        else delete parsed.dialerServerIds
        settingsField.text = JSON.stringify(parsed, null, 2)
    }
    function openForCreate(type) {
        var requestedType = type || ""
        protocol = requestedType.length ? requestedType : "vless"
        editingServerId = ""
        nameField.text = protocol === "chain" ? "New chain" : protocol.toUpperCase() + " Server"
        chainNameField.text = "New chain"
        addressField.text = ""
        portField.text = protocol === "socks" ? "1080" : (protocol === "http" ? "8080" : (protocol === "wireguard" ? "51820" : "443"))
        loadSettings(templateFor(protocol))
        showRawJson = false
        currentStep = requestedType.length ? 2 : 1
        chainMode = protocol === "chain" ? "Multi-hop chain" : "Direct"
        selectedHops = []
        open()
    }
    function openForEdit(data) {
        protocol = data.protocol.toLowerCase()
        editingServerId = data.id
        nameField.text = data.name
        chainNameField.text = data.name
        addressField.text = data.address
        portField.text = String(data.port)
        loadSettings(data.settingsJson)
        if (protocol === "chain") {
            selectedHops = Array.isArray(data.serverIds) ? data.serverIds : []
            chainMode = "Multi-hop chain"
            currentStep = 2
        } else {
            currentStep = 2
        }
        showRawJson = false
        open()
    }

    background: Rectangle { color: root.surface; border.color: root.borderColor; radius: root.cardRadius }
    header: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 18
            Layout.topMargin: 20
            ColumnLayout {
                spacing: 3
                Label { text: root.editingServerId.length ? (root.chainType ? "Edit chain" : "Edit " + root.protocol.toUpperCase() + " server") : (root.currentStep === 1 ? "Add server" : (root.chainType ? "New Visual Chain" : "New " + root.protocol.toUpperCase() + " server")); color: root.primaryText; font.pixelSize: 20; font.bold: true }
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
            Rectangle { width: 25; height: 25; radius: 13; color: root.currentStep === 1 ? root.accent : root.accentSoft; Label { anchors.centerIn: parent; text: root.currentStep > 1 ? "✓" : "1"; color: root.currentStep === 1 ? root.onAccent : root.accent; font.bold: true } }
            Label { text: "Type"; color: root.currentStep === 1 ? root.primaryText : root.mutedText; font.pixelSize: 12; font.bold: root.currentStep === 1 }
            Rectangle { width: 34; height: 1; color: root.borderColor }
            Rectangle { width: 25; height: 25; radius: 13; color: root.currentStep === 2 ? root.accent : root.surface2; border.color: root.currentStep === 2 ? root.accent : root.borderColor; Label { anchors.centerIn: parent; text: root.currentStep > 2 ? "✓" : "2"; color: root.currentStep === 2 ? root.onAccent : root.mutedText; font.bold: root.currentStep === 2 } }
            Label { text: root.chainType ? "Hops & review" : "Parameters"; color: root.currentStep === 2 ? root.primaryText : root.mutedText; font.pixelSize: 12; font.bold: root.currentStep === 2 }
            Rectangle { visible: !root.chainType; width: 34; height: 1; color: root.borderColor }
            Rectangle { visible: !root.chainType; width: 25; height: 25; radius: 13; color: root.currentStep === 3 ? root.accent : root.surface2; border.color: root.currentStep === 3 ? root.accent : root.borderColor; Label { anchors.centerIn: parent; text: "3"; color: root.currentStep === 3 ? root.onAccent : root.mutedText; font.bold: root.currentStep === 3 } }
            Label { visible: !root.chainType; text: "Chain & review"; color: root.currentStep === 3 ? root.primaryText : root.mutedText; font.pixelSize: 12; font.bold: root.currentStep === 3 }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: root.borderColor }
    }
    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: root.currentStep === 1 ? typeColumn.implicitHeight : (root.chainStepVisible ? chainColumn.implicitHeight : formColumn.implicitHeight)
        ColumnLayout {
            id: typeColumn
            x: 24
            width: Math.max(0, parent.width - 48)
            spacing: 14
            visible: root.currentStep === 1
            Label { text: "STANDARD · XRAY & SING-BOX"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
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
                        onClicked: root.protocol = modelData.type
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.accentSoft; border.color: root.borderColor; Label { anchors.centerIn: parent; text: modelData.abbr; color: root.accent; font.pixelSize: 10; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: modelData.core; color: root.mutedText; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.protocol === modelData.type ? root.accentSoft : root.surface2; border.color: root.protocol === modelData.type ? root.accent : root.borderColor; border.width: root.protocol === modelData.type ? 1.5 : 1; radius: 9 }
                    }
                }
            }
            Label { text: "QUIC & TUNNELS · NEEDS SING-BOX"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 760 ? 4 : 2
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
                        Layout.preferredHeight: 104
                        onClicked: root.protocol = modelData.type
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.warnSoft; border.color: root.borderColor; Label { anchors.centerIn: parent; text: modelData.abbr; color: root.warn; font.pixelSize: 10; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: "SING-BOX"; color: root.warn; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.protocol === modelData.type ? root.accentSoft : root.surface2; border.color: root.protocol === modelData.type ? root.accent : root.borderColor; border.width: root.protocol === modelData.type ? 1.5 : 1; radius: 9 }
                    }
                }
            }
            Label { text: "SPECIAL & PROXY ROUTING"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            GridLayout {
                Layout.fillWidth: true
                columns: width > 760 ? 4 : 2
                columnSpacing: 10
                rowSpacing: 10
                Repeater {
                    model: [
                        { name: "Visual Chain", type: "chain", abbr: "⇢", desc: "Build and reorder a multi-hop proxy route from this Profile's servers" },
                        { name: "Import", type: "import", abbr: "⧉", desc: "Paste share links, a subscription body, or scan a QR code" }
                    ]
                    delegate: Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        onClicked: root.protocol = modelData.type
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 5
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 30; radius: 8; color: root.accentSoft; border.color: root.borderColor; Label { anchors.centerIn: parent; text: modelData.abbr; color: root.accent; font.pixelSize: 13; font.bold: true } }
                                Label { text: modelData.name; color: root.primaryText; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Label { text: "BOTH"; color: root.accent; font.pixelSize: 8; font.bold: true }
                            }
                            Label { text: modelData.desc; color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                        background: Rectangle { color: root.protocol === modelData.type ? root.accentSoft : root.surface2; border.color: root.protocol === modelData.type ? root.accent : root.borderColor; border.width: root.protocol === modelData.type ? 1.5 : 1; radius: 9 }
                    }
                }
            }
        }
        ColumnLayout {
            id: formColumn
            x: 24
            width: Math.max(0, parent.width - 48)
            spacing: 16
            visible: root.currentStep === 2 && !root.chainType && root.protocol !== "import"
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                radius: 8
                color: root.accentSoft
                border.color: root.accentSoft
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 10
                    Rectangle {
                        width: 30; height: 30; radius: 8
                        color: root.accent
                        Label { anchors.centerIn: parent; text: root.protocolAbbreviation(root.protocol); color: root.onAccent; font.pixelSize: 10; font.bold: true }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: root.protocol === "chain" ? "Chain" : root.protocol.toUpperCase(); color: root.primaryText; font.pixelSize: 12; font.bold: true }
                        Label { text: root.protocolDescription(root.protocol) + " · " + coreDeck.selectedProfileName; color: root.mutedText; font.pixelSize: 10 }
                    }
                    Button { text: "Change type"; flat: true; onClicked: root.currentStep = 1 }
                }
            }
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
            ColumnLayout {
                visible: root.protocol === "vless"
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "UUID"; color: root.secondaryText; font.pixelSize: 11 }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: vlessUuidField; Layout.fillWidth: true; text: root.settingValue("user", ""); font.family: root.codeFontFamily; placeholderText: "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx"; onEditingFinished: root.updateSetting("user", text) }
                        Button { text: "Generate"; onClicked: { vlessUuidField.text = Qt.createUuid().toString().replace("{", "").replace("}", ""); root.updateSetting("user", vlessUuidField.text) } }
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    columnSpacing: 14
                    rowSpacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: "Flow"; color: root.secondaryText; font.pixelSize: 11 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: ["xtls-rprx-vision", "none"]
                            currentIndex: Math.max(0, model.indexOf(root.settingValue("flow", "xtls-rprx-vision") || "none"))
                            onActivated: root.updateSetting("flow", currentText === "none" ? "" : currentText)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: "Encryption"; color: root.secondaryText; font.pixelSize: 11 }
                        ComboBox {
                            Layout.fillWidth: true
                            model: ["none"]
                            currentIndex: 0
                            onActivated: root.updateSetting("encryption", currentText)
                        }
                    }
                }
                Label { text: "TRANSPORT"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: ["raw", "ws", "grpc", "xhttp", "httpupgrade"]
                        delegate: Button {
                            text: modelData
                            Layout.fillWidth: true
                            highlighted: root.settingValue("net", "raw") === modelData
                            onClicked: root.updateSetting("net", modelData)
                        }
                    }
                }
                GridLayout {
                    visible: root.settingValue("net", "raw") === "raw"
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: "Header type"; color: root.secondaryText; font.pixelSize: 11 }
                        ComboBox { Layout.fillWidth: true; model: ["none", "http"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("headerType", "none"))); onActivated: root.updateSetting("headerType", currentText) }
                    }
                }
                GridLayout {
                    visible: root.settingValue("net", "raw") === "ws" || root.settingValue("net", "raw") === "httpupgrade"
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Path"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("path", "/"); onEditingFinished: root.updateSetting("path", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Host"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("host", ""); onEditingFinished: root.updateSetting("host", text) } }
                }
                GridLayout {
                    visible: root.settingValue("net", "raw") === "grpc"
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Service name"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("serviceName", "grpc"); onEditingFinished: root.updateSetting("serviceName", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Authority"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("authority", ""); onEditingFinished: root.updateSetting("authority", text) } }
                    CheckBox { text: "Multi-mode"; checked: root.settingValue("multiMode", false); onToggled: root.updateSetting("multiMode", checked) }
                }
                GridLayout {
                    visible: root.settingValue("net", "raw") === "xhttp"
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Path"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("path", "/xh"); onEditingFinished: root.updateSetting("path", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Host"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("host", ""); onEditingFinished: root.updateSetting("host", text) } }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Label { text: "Mode"; color: root.secondaryText; font.pixelSize: 11 }
                        ComboBox { Layout.fillWidth: true; model: ["auto", "packet-up", "stream-up", "stream-one"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("mode", "auto"))); onActivated: root.updateSetting("mode", currentText) }
                    }
                }
                Label { text: "SECURITY"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                RowLayout {
                    spacing: 0
                    Repeater {
                        model: ["none", "tls", "reality"]
                        delegate: Button {
                            text: modelData.toUpperCase()
                            highlighted: root.settingValue("security", "reality") === modelData
                            onClicked: root.updateSetting("security", modelData)
                        }
                    }
                }
                GridLayout {
                    visible: root.settingValue("security", "reality") === "tls"
                    Layout.fillWidth: true
                    columns: width > 650 ? 2 : 1
                    ColumnLayout { Layout.fillWidth: true; Label { text: "SNI"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("sni", ""); onEditingFinished: root.updateSetting("sni", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Fingerprint (uTLS)"; color: root.secondaryText; font.pixelSize: 11 } ComboBox { Layout.fillWidth: true; model: ["chrome", "firefox", "safari", "ios", "edge", "random", "randomized"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("fp", "chrome"))); onActivated: root.updateSetting("fp", currentText) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "ALPN"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("alpn", "h2,http/1.1"); onEditingFinished: root.updateSetting("alpn", text) } }
                    CheckBox { text: "Allow insecure certificate"; checked: root.settingValue("allowInsecure", false); onToggled: root.updateSetting("allowInsecure", checked) }
                }
                GridLayout {
                    visible: root.settingValue("security", "reality") === "reality"
                    Layout.fillWidth: true
                    columns: width > 650 ? 4 : 1
                    ColumnLayout { Layout.fillWidth: true; Label { text: "SNI (target site)"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("sni", ""); onEditingFinished: root.updateSetting("sni", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Fingerprint"; color: root.secondaryText; font.pixelSize: 11 } ComboBox { Layout.fillWidth: true; model: ["chrome", "firefox", "safari", "ios", "edge", "random", "randomized"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("fp", "chrome"))); onActivated: root.updateSetting("fp", currentText) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Public key"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("pbk", ""); onEditingFinished: root.updateSetting("pbk", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Short ID"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("sid", ""); onEditingFinished: root.updateSetting("sid", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "SpiderX"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("spx", "/"); onEditingFinished: root.updateSetting("spx", text) } }
                }
            }
            ColumnLayout {
                visible: root.protocol === "hysteria2"
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: "Password"; color: root.secondaryText; font.pixelSize: 11 }
                    TextField { Layout.fillWidth: true; text: root.settingValue("password", ""); echoMode: TextInput.Password; placeholderText: "Authentication password"; onEditingFinished: root.updateSetting("password", text) }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: width > 650 ? 4 : 2
                    columnSpacing: 12
                    rowSpacing: 10
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Upload Mbps"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("upMbps", "50"); inputMethodHints: Qt.ImhDigitsOnly; onEditingFinished: root.updateSetting("upMbps", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Download Mbps"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("downMbps", "200"); inputMethodHints: Qt.ImhDigitsOnly; onEditingFinished: root.updateSetting("downMbps", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Obfs"; color: root.secondaryText; font.pixelSize: 11 } ComboBox { Layout.fillWidth: true; model: ["none", "salamander"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("obfsType", "") || "none")); onActivated: root.updateSetting("obfsType", currentText === "none" ? "" : currentText) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Obfs password"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; enabled: root.settingValue("obfsType", "") === "salamander"; text: root.settingValue("obfsPassword", ""); echoMode: TextInput.Password; placeholderText: "When obfs is on"; onEditingFinished: root.updateSetting("obfsPassword", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Port hopping range"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("portHoppingRange", ""); placeholderText: "Optional: 20000-30000 or 20000:30000, 30001:40000"; onEditingFinished: root.updateSetting("portHoppingRange", text) } }
                    ColumnLayout { Layout.fillWidth: true; visible: root.settingValue("portHoppingRange", "").length > 0; Label { text: "Hop interval"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("hopInterval", "30s"); placeholderText: "30s"; onEditingFinished: root.updateSetting("hopInterval", text) } }
                }
                Label { text: "SECURITY"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                GridLayout {
                    Layout.fillWidth: true
                    columns: width > 650 ? 3 : 1
                    columnSpacing: 12
                    ColumnLayout { Layout.fillWidth: true; Label { text: "SNI"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("sni", "") || addressField.text; onEditingFinished: root.updateSetting("sni", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "ALPN"; color: root.secondaryText; font.pixelSize: 11 } TextField { Layout.fillWidth: true; text: root.settingValue("alpn", "h3"); onEditingFinished: root.updateSetting("alpn", text) } }
                    ColumnLayout { Layout.fillWidth: true; Label { text: "Fingerprint (uTLS)"; color: root.secondaryText; font.pixelSize: 11 } ComboBox { Layout.fillWidth: true; model: ["chrome", "firefox", "safari", "ios", "edge", "random", "randomized"]; currentIndex: Math.max(0, model.indexOf(root.settingValue("fp", "chrome"))); onActivated: root.updateSetting("fp", currentText) } }
                }
                CheckBox { text: "Allow insecure certificate"; checked: root.settingValue("allowInsecure", false); onToggled: root.updateSetting("allowInsecure", checked) }
            }
            GridLayout {
                visible: root.protocol !== "vless" && root.protocol !== "hysteria2"
                Layout.fillWidth: true
                columns: width > 650 ? 2 : 1
                columnSpacing: 14
                rowSpacing: 10
                Repeater {
                    model: root.settingsModel
                    delegate: ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        visible: root.settingVisible(modelData.key)
                        Label { text: modelData.key.replace(/([A-Z])/g, " $1").replace(/^./, function(c) { return c.toUpperCase() }); color: root.secondaryText; font.pixelSize: 11 }
                        CheckBox {
                            visible: typeof modelData.value === "boolean"
                            checked: visible && modelData.value === true
                            text: "Enabled"
                            onToggled: root.updateSetting(modelData.key, checked)
                        }
                        ComboBox {
                            visible: typeof modelData.value !== "boolean" && root.optionsForSetting(modelData.key).length > 0
                            Layout.fillWidth: true
                            model: root.optionsForSetting(modelData.key)
                            currentIndex: Math.max(0, model.indexOf(String(modelData.value)))
                            onActivated: root.updateSetting(modelData.key, currentText)
                        }
                        TextField {
                            visible: typeof modelData.value !== "boolean" && root.optionsForSetting(modelData.key).length === 0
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
                font.family: root.codeFontFamily
                font.pixelSize: 11
                color: root.primaryText
                background: Rectangle { color: root.codeSurface; border.color: root.borderColor; radius: 8 }
            }
            Button { visible: root.showRawJson; text: "Apply JSON"; onClicked: if (!root.applyRawJson()) rawJsonError.visible = true; else rawJsonError.visible = false }
            Label { id: rawJsonError; visible: false; text: "Invalid JSON object. Correct it before applying."; color: root.danger; font.pixelSize: 10 }
            Label {
                text: "Credentials are saved with this Profile. Sensitive fields are hidden in the editor and redacted from logs."
                color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
        }
        ColumnLayout {
            id: chainColumn
            x: 24
            width: Math.max(0, parent.width - 48)
            spacing: 14
            visible: root.chainStepVisible
            ColumnLayout {
                visible: root.chainType
                Layout.fillWidth: true
                spacing: 5
                Label { text: "CHAIN NAME"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
                TextField { id: chainNameField; Layout.fillWidth: true; placeholderText: "e.g. Local → TR → DE" }
            }
            Label { text: root.chainType ? "VISUAL PROXY CHAIN · FIRST HOP → EXIT" : "HOW SHOULD THIS SERVER BE REACHED?"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            RowLayout {
                visible: !root.chainType
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: ["Direct", "Through one server", "Multi-hop chain"]
                    delegate: Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 72
                        highlighted: root.chainMode === modelData
                        onClicked: {
                            root.chainMode = modelData
                            if (modelData === "Direct") root.selectedHops = []
                            else if (modelData === "Through one server" && root.selectedHops.length > 1) root.selectedHops = [root.selectedHops[0]]
                        }
                        contentItem: ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 3
                            Label { text: modelData; color: root.primaryText; font.pixelSize: 12; font.bold: true }
                            Label {
                                Layout.fillWidth: true
                                text: modelData === "Direct" ? "Connect from this machine" : (modelData === "Through one server" ? "Use one saved server as a dialer" : "Use several ordered hops")
                                color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
            Label { text: root.chainType ? "VISUAL ROUTE PREVIEW" : "ROUTE PREVIEW"; color: root.mutedText; font.pixelSize: 11; font.bold: true }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Rectangle {
                    visible: root.chainType
                    radius: 6
                    color: root.accentSoft
                    border.color: root.borderColor
                    Layout.preferredHeight: 30
                    Layout.preferredWidth: 76
                    Label { anchors.centerIn: parent; text: "DEVICE"; color: root.accent; font.pixelSize: 9; font.bold: true }
                }
                Label { visible: root.chainType; text: "→"; color: root.mutedText }
                Repeater {
                    model: root.selectedHops
                    delegate: RowLayout {
                        spacing: 6
                        Rectangle {
                            radius: 6; color: root.surface2; border.color: root.borderColor
                            Layout.preferredHeight: 30
                            Layout.preferredWidth: Math.max(90, hopName.implicitWidth + 18)
                            Label {
                                id: hopName
                                anchors.centerIn: parent
                                text: {
                                    var hop = coreDeck.selectedProfileServers.find(function(server) { return server.id === modelData })
                                    return hop ? hop.address + ":" + hop.port : "Missing endpoint"
                                }
                                color: root.primaryText; font.pixelSize: 10
                            }
                        }
                        Label { visible: index < root.selectedHops.length - 1; text: "→"; color: root.mutedText }
                    }
                }
                Label { visible: root.selectedHops.length > 0; text: "→"; color: root.mutedText }
                Rectangle {
                    radius: 6; color: root.accent; Layout.preferredHeight: 30; Layout.preferredWidth: 140
                    Label { anchors.centerIn: parent; text: root.chainType ? "Visual Chain" : "This " + root.protocol.toUpperCase() + " server"; color: root.onAccent; font.pixelSize: 10; font.bold: true }
                }
                Label { text: "→ Internet"; color: root.mutedText; font.pixelSize: 10 }
                Item { Layout.fillWidth: true }
            }
            Label {
                text: root.chainMode === "Direct" ? "No dial-through dependency. This server connects directly." : (root.chainMode === "Through one server" ? "Choose one upstream server from this Profile." : "Choose and order multiple upstream servers from this Profile.")
                color: root.secondaryText; font.pixelSize: 11; wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                ComboBox {
                    id: hopSelector
                    Layout.fillWidth: true
                    model: coreDeck.selectedProfileServers.filter(function(server) { return !server.chain && server.enabled && server.id !== root.editingServerId && root.selectedHops.indexOf(server.id) < 0 }).map(function(server) { return { id: server.id, endpoint: server.address + ":" + server.port } })
                    textRole: "endpoint"
                    valueRole: "id"
                    enabled: root.chainType || (root.chainMode !== "Direct" && (root.chainMode !== "Through one server" || root.selectedHops.length === 0))
                }
                Button {
                    text: "+ Add hop"
                    enabled: hopSelector.currentIndex >= 0 && (root.chainType || (root.chainMode !== "Direct" && (root.chainMode !== "Through one server" || root.selectedHops.length === 0)))
                    onClicked: root.addSelectedHop()
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: "+ Local SOCKS / HTTP hop…"
                    onClicked: if (root.localHopDialog) root.localHopDialog.openForCreate()
                }
                Item { Layout.fillWidth: true }
            }
            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(48, Math.min(220, root.selectedHops.length * 58))
                visible: root.selectedHops.length > 0
                clip: true
                spacing: 5
                model: root.selectedHops
                delegate: Rectangle {
                    id: hopRow
                    property int hopIndex: index
                    property int dragStartIndex: index
                    width: ListView.view.width; height: 52; radius: 8
                    color: root.surface2; border.color: root.borderColor
                    Drag.active: hopHandleDrag.active
                    Drag.source: hopRow
                    Drag.hotSpot.x: width / 2
                    Drag.hotSpot.y: height / 2
                    DropArea {
                        anchors.fill: parent
                        onDropped: function(drag) {
                            if (drag.source && drag.source !== hopRow)
                                root.moveHop(drag.source.dragStartIndex, hopRow.hopIndex - drag.source.dragStartIndex)
                        }
                    }
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 8
                        Label {
                            text: "⋮⋮"; color: root.mutedText; font.pixelSize: 15
                            DragHandler { id: hopHandleDrag; target: null; onActiveChanged: { if (active) { hopRow.dragStartIndex = hopRow.hopIndex; hopRow.Drag.start() } else hopRow.Drag.drop() } }
                        }
                        Label { text: index + 1; color: root.accent; font.bold: true }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 2
                            Label {
                                text: {
                                    var hop = coreDeck.selectedProfileServers.find(function(server) { return server.id === modelData })
                                    return hop ? hop.name : "Missing hop"
                                }
                                color: root.primaryText; font.pixelSize: 11; font.bold: true
                            }
                            Label {
                                text: {
                                    var hop = coreDeck.selectedProfileServers.find(function(server) { return server.id === modelData })
                                    return hop ? hop.protocol + " · " + hop.address + ":" + hop.port : "Unavailable"
                                }
                                color: root.mutedText; font.family: root.codeFontFamily; font.pixelSize: 9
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
                                if (next.length === 0) root.chainMode = "Direct"
                            }
                        }
                    }
                }
            }
            Label {
                text: root.selectedHops.length > 0 ? "Hop dependencies are stored with this server and validated before the core starts." : "Add a hop to create a dial-through dependency."
                color: root.mutedText; font.pixelSize: 10; wrapMode: Text.WordWrap
            }
        }
        ScrollBar.vertical: ScrollBar {}
    }
    footer: Item {
        implicitHeight: footerRow.implicitHeight + 26
        RowLayout {
            id: footerRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.topMargin: 10
            spacing: 8
        Button {
            visible: root.currentStep === 2 || root.currentStep === 3
            text: "← Back"
            onClicked: root.currentStep = root.currentStep === 3 ? 2 : 1
        }
        Item { Layout.fillWidth: true }
        Button { text: "Cancel"; onClicked: root.reject() }
        Button {
            visible: root.currentStep === 1
            text: "Next →"
            highlighted: true
            onClicked: {
                if (root.protocol === "import") {
                    root.reject()
                    root.importRequested()
                } else {
                    nameField.text = root.protocol === "chain" ? "New chain" : root.protocol.toUpperCase() + " Server"
                    root.loadSettings(root.templateFor(root.protocol))
                    root.chainMode = root.protocol === "chain" ? "Multi-hop chain" : "Direct"
                    root.currentStep = 2
                }
            }
        }
        Button {
            visible: root.currentStep === 2 && !root.chainType
            text: "Next →"
            highlighted: true
            onClicked: root.currentStep = 3
        }
        Button {
            visible: root.chainType ? root.currentStep === 2 : root.currentStep === 3
            enabled: root.chainType ? root.selectedHops.length >= 2 : (root.chainMode === "Direct" || (root.chainMode === "Through one server" && root.selectedHops.length === 1) || (root.chainMode === "Multi-hop chain" && root.selectedHops.length >= 2))
            text: root.editingServerId.length ? "Save changes" : (root.chainType ? "Save chain to profile" : "Save to profile")
            highlighted: true
            onClicked: {
                if (root.chainType) {
                    if (coreDeck.saveChainFromUi(chainNameField.text, root.selectedHops, root.editingServerId)) root.accept()
                } else {
                    root.saveDialerHops()
                    if (coreDeck.saveServerFromUi(nameField.text, root.protocol, addressField.text, Number(portField.text), settingsField.text, root.editingServerId)) root.accept()
                }
            }
        }
        }
    }
}