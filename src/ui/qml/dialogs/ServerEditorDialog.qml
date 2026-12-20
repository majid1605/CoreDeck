import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 520
    height: Math.min(parent ? parent.height - 40 : 640, 640)
    modal: true
    focus: true
    padding: 18
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }

    property string profileId: ""
    property string serverId: ""
    property var data_: ({ protocol: "", settings: {} })
    property var values: ({})
    readonly property var warpServiceStatus: { App.revision; return coreDeck.warpStatusFromUi() }
    readonly property var instanceTargetModel: [{ id: "", label: "External SOCKS endpoint" }]
        .concat(App.instancesData.map(i => ({ id: i.id, label: i.name + " · 127.0.0.1:" + i.socksPort })))
        .concat(App.torServiceData.enabled ? [{ id: App.torServiceData.id, label: "Tor Service · 127.0.0.1:" + App.torServiceData.socksPort }] : [])
        .concat(warpServiceStatus.serviceEnabled ? [{ id: warpServiceStatus.serviceId, label: "WARP Service · 127.0.0.1:" + warpServiceStatus.serviceSocksPort }] : [])
    readonly property bool isNew: serverId === ""
    readonly property bool warpManaged: !!values.warpManaged
    readonly property bool singBoxLxVerified: coreDeck.getCoreStatusFromUi().singBoxLxVerified === true
    readonly property bool xhttpSupported: coreDeck.isCoreInstalled(0) || singBoxLxVerified
    readonly property var protocols: coreDeck.supportedServerProtocolsFromUi().concat(["chain"])
    function openNew(profId) {
        profileId = profId; serverId = ""; values = {}; data_ = { protocol: "vless", settings: {} }
        name.text = ""; addr.text = ""; port.text = "443"; link.text = ""; error.text = ""; proto.currentIndex = 0
        open()
    }

    readonly property var stream: {
        const fields = [
            ["type", xhttpSupported ? "Transport (tcp/ws/grpc/httpupgrade/xhttp)" : "Transport (tcp/ws/grpc/httpupgrade)"],
            ["security","Security (none/tls/reality)"],["sni","SNI"],["host","Host header"],["path","Path"],
            ["serviceName","gRPC service name"],["alpn","ALPN"],["fp","Fingerprint"],["pbk","REALITY public key"],
            ["sid","REALITY short ID"],["realityKeyShare","REALITY key share (hybrid/classical, sing-box-lx)"],
            ["xhttpMode","XHTTP mode (auto/packet-up/stream-up/stream-one)"],
            ["xhttpHost","XHTTP Host"],["xhttpHeaders","XHTTP headers (JSON object)"],["xmux","XHTTP connection pool (JSON object)"],
            ["sessionPlacement","XHTTP session placement"],["sessionKey","XHTTP session key"],
            ["seqPlacement","XHTTP sequence placement"],["seqKey","XHTTP sequence key"],
            ["sessionTable","XHTTP session alphabet"],["sessionLength","XHTTP session length/range"],
            ["uplinkDataPlacement","XHTTP upload placement"],["uplinkDataKey","XHTTP upload key"],
            ["uplinkChunkSize","XHTTP upload chunk size/range"],["uplinkHttpMethod","XHTTP upload HTTP method"],
            ["xPaddingBytes","XHTTP padding bytes/range"],["xPaddingObfsMode","XHTTP configurable padding (true/false)"],
            ["xPaddingPlacement","XHTTP padding placement"],["xPaddingKey","XHTTP padding key"],
            ["xPaddingHeader","XHTTP padding header"],["xPaddingMethod","XHTTP padding method (repeat-x/tokenish)"],
            ["noGrpcHeader","XHTTP omit gRPC content type (true/false)"],
            ["scMaxEachPostBytes","XHTTP split upload threshold/range"],["scMinPostsIntervalMs","XHTTP upload interval/range"],
            ["allowInsecure","Allow insecure (0/1)"]
        ]
        const xhttpOnly = ["xhttpMode","xhttpHost","xhttpHeaders","xmux","sessionPlacement","sessionKey",
            "seqPlacement","seqKey","sessionTable","sessionLength","uplinkDataPlacement","uplinkDataKey","uplinkChunkSize",
            "uplinkHttpMethod","xPaddingBytes","xPaddingObfsMode","xPaddingPlacement","xPaddingKey","xPaddingHeader",
            "xPaddingMethod","noGrpcHeader","scMaxEachPostBytes","scMinPostsIntervalMs"]
        return fields.filter(field => {
            if (!singBoxLxVerified && field[0] === "realityKeyShare") return false
            if (!xhttpSupported && xhttpOnly.includes(field[0])) return false
            return true
        })
    }
    readonly property var schema: ({
        vless: [["uuid","UUID"],["flow","Flow"],["encryption","Encryption"]].concat(stream),
        vmess: [["uuid","UUID"],["alterId","Alter ID"],["security","Cipher"]].concat(stream.filter(f => f[0] !== "security")).concat([["tls","TLS (tls / empty)"]]),
        trojan: [["password","Password"]].concat(stream),
        shadowsocks: [["method","Encryption method"],["password","Password"]],
        hysteria2: [["password","Password"],["sni","SNI"],["obfsType","Obfs type"],["obfsPassword","Obfs password"],["allowInsecure","Allow insecure (0/1)"]],
        tuic: [["uuid","UUID"],["password","Password"],["congestionControl","Congestion control"],["udpRelayMode","UDP relay mode"],["sni","SNI"],["alpn","ALPN"],["allowInsecure","Allow insecure (0/1)"]],
        anytls: [["password","Password"],["sni","SNI"],["allowInsecure","Allow insecure (0/1)"]],
        naive: [["username","Username"],["password","Password"],["sni","SNI"]],
        socks: [["user","Username"],["password","Password"]],
        http: [["user","Username"],["password","Password"]],
        wireguard: [
            ["awgVersion","AmneziaWG generation (2.0 or 3.x; required when AWG fields are used)"],
            ["privateKey","Private key"],["peerPublicKey","Peer public key"],["preSharedKey","Pre-shared key"],
            ["localAddress","Local addresses (comma)"],["allowedIPs","Allowed IPs"],["reserved","Reserved (3 bytes)"],
            ["mtu","MTU"],["keepalive","Persistent keepalive (seconds or AWG 3.x range)"],
            ["jc","AWG junk count"],["jmin","AWG junk min"],["jmax","AWG junk max"],
            ["s1","AWG S1"],["s2","AWG S2"],["s3","AWG S3"],["s4","AWG S4"],
            ["h1","AWG H1 (uint32 or range)"],["h2","AWG H2 (uint32 or range)"],
            ["h3","AWG H3 (uint32 or range)"],["h4","AWG H4 (uint32 or range)"],
            ["i1","AWG I1 decoy"],["i2","AWG I2 decoy"],["i3","AWG I3 decoy"],["i4","AWG I4 decoy"],["i5","AWG I5 decoy"],
            ["id","AWG masquerade domain"],["ip","AWG masquerade protocol (quic/dns/stun/sip)"],["ib","AWG browser (chrome/firefox/curl)"],
            ["headerProtectionKey","AWG 3.x header protection key (Base64 32 bytes; S1–S4 >= 12)"],
            ["contentPaddingAddition","AWG 3.x content padding (uint32 or range)"],
            ["rekeyAfterTime","AWG 3.x rekey after time (seconds/range)"],["rekeyTimeout","AWG 3.x rekey timeout (seconds/range)"],
            ["rejectAfterTime","AWG 3.x reject after time (seconds/range)"],["keepaliveTimeout","AWG 3.x keepalive timeout (seconds/range)"],
            ["maxHandshakeAttempts","AWG 3.x max handshake attempts (number/range)"],
            ["randomTrailers","AWG 3.1 random trailers (true/false)"],["disableCookies","AWG 3.1 disable cookies (true/false)"]
        ].filter(field => dlg.singBoxLxVerified || !["awgVersion","jc","jmin","jmax","s1","s2","s3","s4","h1","h2","h3","h4","i1","i2","i3","i4","i5","id","ip","ib","headerProtectionKey","contentPaddingAddition","rekeyAfterTime","rekeyTimeout","rejectAfterTime","keepaliveTimeout","maxHandshakeAttempts","randomTrailers","disableCookies"].includes(field[0])),
        masque: [
            ["privateKey","WARP P-256 private key (Base64 SEC1 DER)"],["publicKey","WARP P-256 endpoint key (Base64 PKIX DER)"],
            ["ip","Assigned IPv4/prefix"],["ipv6","Assigned IPv6/prefix"],["vhttp","MASQUE transport (auto/h3/h2)"],
            ["uri","CONNECT-IP URI (HTTPS)"],["sni","TLS server name (SNI)"],["mtu","Inner MTU (576–16000)"],
            ["networkList","Tunnel networks (tcp,udp)"],["idleTimeout","Idle timeout (e.g. 5m; off by default)"],
            ["keepAlivePeriod","QUIC keepalive (e.g. 30s; negative disables)"],["udpFragment","Allow outer UDP fragmentation (true/false)"]
        ],
        ssh: [["user","User"],["password","Password"],["privateKeyPath","Private key file"]],
        shadowtls: [["version","Version (1–3)"],["password","ShadowTLS password"],["sni","SNI"],["allowInsecure","Allow insecure (0/1)"]]
    })
    // Unknown protocols still expose every stored key.
    readonly property var fields: schema[String(data_.protocol).toLowerCase()] || Object.keys(data_.settings).map(k => [k, k])

    function openFor(profId, id) {
        profileId = profId; serverId = id; error.text = ""; link.text = ""
        const d = coreDeck.serverDetailsFromUi(profId, id)
        values = Object.assign({}, d.settings)
        data_ = d
        name.text = d.name; addr.text = d.address; port.text = d.port
        open()
    }
    function apply() {
        if (isNew && link.text.trim()) { App.importText(link.text.trim(), profileId); close(); return }
        const p = Number(port.text)
        if (!name.text.trim() || !addr.text.trim() || !(p >= 1 && p <= 65535)) { error.text = "Name, address and a port from 1 to 65535 are required."; return }
        if (isNew) App.addServer(profileId, data_.protocol, name.text.trim(), addr.text.trim(), p, JSON.stringify(values))
        else coreDeck.updateServerFromUi(profileId, serverId, { name: name.text.trim(), address: addr.text.trim(), port: p, settingsJson: JSON.stringify(values) })
        App.revision++
        close()
    }

    contentItem: ColumnLayout {
        spacing: 10
        Text { text: (dlg.isNew ? "Add Server — " : "Edit Server — ") + String(dlg.data_.protocol).toUpperCase(); color: Theme.textMain; font.bold: true; font.pixelSize: 15 }
        ComboBox {
            id: proto
            visible: dlg.isNew
            Layout.fillWidth: true
            model: dlg.protocols
            onActivated: {
                if (currentText === "chain") { dlg.close(); App.chainEditRequested(dlg.profileId, ""); return }
                dlg.values = {}; dlg.data_ = { protocol: currentText, settings: {} }
            }
        }
        TextField { id: link; visible: dlg.isNew; Layout.fillWidth: true; placeholderText: "Or paste a share link and press Apply" }
        Text { visible: !dlg.isNew; text: "TCP: " + (dlg.data_.tcp || "—") + "    Real: " + (dlg.data_.real || "—") + "    Speed: " + (dlg.data_.speed || "—"); color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
        ScrollView {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            GridLayout {
                width: scroll.availableWidth
                columns: 2
                Label { text: "Name" } TextField { id: name; Layout.fillWidth: true }
                Label { visible: !dlg.warpManaged; text: "Address / IP" }
                TextField { id: addr; visible: !dlg.warpManaged; enabled: !dlg.warpManaged; Layout.fillWidth: true }
                Label { visible: !dlg.warpManaged; text: "Port" }
                TextField { id: port; visible: !dlg.warpManaged; enabled: !dlg.warpManaged; Layout.fillWidth: true }
                Label {
                    visible: dlg.warpManaged
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    text: qsTr("This WARP server is managed by CoreDeck. Its private key and endpoint pin are stored in encrypted local storage and injected only into the temporary Core configuration.")
                    color: Theme.textMuted
                    wrapMode: Text.WordWrap
                }
                Label { visible: dlg.data_.protocol === "socks"; text: "Upstream source" }
                ComboBox {
                    visible: dlg.data_.protocol === "socks"
                    Layout.fillWidth: true
                    Layout.columnSpan: 2
                    model: dlg.instanceTargetModel
                    textRole: "label"
                    currentIndex: { let index = 0; for (let i = 0; i < dlg.instanceTargetModel.length; ++i) if (dlg.instanceTargetModel[i].id === String(dlg.values.coreDeckInstanceId || "")) index = i; index }
                    onActivated: {
                        const targetId = dlg.instanceTargetModel[currentIndex].id
                        const next = Object.assign({}, dlg.values)
                        if (targetId) {
                            const target = targetId === String(dlg.warpServiceStatus.serviceId || "")
                                ? { socksPort: dlg.warpServiceStatus.serviceSocksPort }
                                : App.getInstanceById(targetId)
                            if (!target || !target.socksPort) { error.text = "The selected CoreDeck SOCKS service is unavailable."; return }
                            if (!next.coreDeckInstanceId) {
                                next.externalAddress = addr.text
                                next.externalPort = port.text
                            }
                            next.coreDeckInstanceId = targetId
                            addr.text = "127.0.0.1"
                            port.text = String(target.socksPort)
                        } else {
                            delete next.coreDeckInstanceId
                            addr.text = next.externalAddress !== undefined ? String(next.externalAddress) : ""
                            port.text = next.externalPort !== undefined ? String(next.externalPort) : ""
                            delete next.externalAddress
                            delete next.externalPort
                        }
                        dlg.values = next
                    }
                }
                Repeater {
                    model: dlg.warpManaged ? 0 : dlg.fields.length * 2
                    delegate: Loader {
                        required property int index
                        readonly property var field: dlg.fields[Math.floor(index / 2)]
                        Layout.fillWidth: index % 2 === 1
                        sourceComponent: index % 2 === 0 ? caption : input
                        Component { id: caption; Label { text: field[1] } }
                        Component { id: input; TextField { text: dlg.values[field[0]] === undefined ? "" : String(dlg.values[field[0]]); onTextEdited: dlg.values[field[0]] = text } }
                    }
                }
            }
        }
        Text { id: error; color: Theme.danger }
        RowLayout {
            ActionButton { visible: !dlg.isNew; text: "TCP Test"; onClicked: App.testServer(dlg.profileId, dlg.serverId, "tcp") }
            ActionButton { visible: !dlg.isNew; text: "Real Test"; onClicked: App.testServer(dlg.profileId, dlg.serverId, "real") }
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: dlg.close() }
            ActionButton { text: "Apply"; variant: "primary"; onClicked: dlg.apply() }
        }
    }
}
