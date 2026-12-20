import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: root
    visible: App.activeView === "warp"
    spacing: 14

    readonly property var status: { App.revision; return coreDeck.warpStatusFromUi() }
    property string proxyInstanceId: ""
    property bool termsAccepted: false
    property string licenseDraft: ""
    property string socksPortDraft: "17890"
    property string httpPortDraft: "17891"
    property bool autoStartDraft: false
    property string endpointModeDraft: "auto"
    property string endpointDraft: ""
    property string endpointPortDraft: "443"
    property string vhttpDraft: "auto"
    property string sniDraft: "www.cloudflare.com"
    property string uriDraft: "https://cloudflareaccess.com"
    property string mtuDraft: "1280"
    property string selectedExitServerId: ""
    property string serviceLogText: ""
    readonly property var exitServerOptions: App.getActiveProfile().servers.filter(s => s.proto !== "chain" && s.proto !== "masque" && s.upstreamId !== App.warpServiceData.id)
    onVisibleChanged: if (visible && status.registered) { socksPortDraft = String(status.serviceSocksPort || 17890); httpPortDraft = String(status.serviceHttpPort || 17891); autoStartDraft = !!status.serviceAutoStart; endpointModeDraft = status.endpointMode || "auto"; endpointDraft = status.manualEndpoint || ""; endpointPortDraft = String(status.manualEndpointPort || 443); vhttpDraft = status.vhttp || "auto"; sniDraft = status.sni || "www.cloudflare.com"; uriDraft = status.uri || "https://cloudflareaccess.com"; mtuDraft = String(status.mtu || 1280) }
    readonly property var proxyOptions: {
        const options = [{ id: "", text: qsTr("Direct connection") }]
        for (const instance of App.instancesData) {
            if (instance.running)
                options.push({ id: String(instance.id), text: instance.name + " · SOCKS " + instance.socksPort })
        }
        const tor = App.torServiceData
        if (tor.running)
            options.push({ id: String(tor.id), text: "Tor · SOCKS " + tor.socksPort })
        const warp = App.warpServiceData
        if (warp.running)
            options.push({ id: String(warp.id), text: "WARP · SOCKS " + warp.socksPort })
        return options
    }

    Timer {
        interval: 1500
        repeat: true
        running: root.visible && root.status.serviceEnabled
        onTriggered: root.serviceLogText = coreDeck.getInstanceLogsFromUi(root.status.serviceId, 120)
    }

    Label {
        text: qsTr("Cloudflare WARP · MASQUE")
        color: Theme.textMain
        font.pixelSize: 23
        font.bold: true
    }
    Label {
        Layout.fillWidth: true
        text: qsTr("CoreDeck keeps WARP identity separate from proxy Instances. A dedicated sing-box-lx process exposes local SOCKS5 and HTTP ports; use it directly or as the first hop in a WARP → exit-server Chain. No separate VPN client is installed.")
        color: Theme.textMuted
        wrapMode: Text.WordWrap
    }

    Rectangle {
        Layout.fillWidth: true
        radius: 12
        color: Theme.bgSurface
        border.color: Theme.border
        implicitHeight: setupColumn.implicitHeight + 28
        ColumnLayout {
            id: setupColumn
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            Label { text: qsTr("API connection"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
            Label {
                Layout.fillWidth: true
                text: qsTr("Cloudflare's enrollment API may be unreachable on a filtered network. Select a running CoreDeck Instance or Tor service to send registration requests through its local SOCKS5 port.")
                color: Theme.textMuted
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: qsTr("Route requests through"); color: Theme.textMain }
                ComboBox {
                    id: proxyPicker
                    Layout.fillWidth: true
                    model: root.proxyOptions
                    textRole: "text"
                    onActivated: root.proxyInstanceId = root.proxyOptions[currentIndex].id
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Theme.border
            }

            Label { text: qsTr("WARP device"); color: Theme.textMain; font.pixelSize: 16; font.bold: true }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: root.status.registered
                        ? qsTr("Registered · %1").arg(root.status.accountType || qsTr("Unknown plan"))
                        : qsTr("No WARP device registered")
                    color: root.status.registered ? Theme.success : Theme.textMuted
                    font.bold: true
                }
                Label {
                    visible: root.status.busy
                    text: qsTr("Working…")
                    color: Theme.primary
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                visible: root.status.registered
                columnSpacing: 12
                rowSpacing: 7
                Label { text: qsTr("Device ID"); color: Theme.textMuted }
                Label { text: root.status.deviceId || "—"; color: Theme.textMain; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
                Label { text: qsTr("IPv4"); color: Theme.textMuted }
                Label { text: root.status.addressV4 || "—"; color: Theme.textMain }
                Label { text: qsTr("IPv6"); color: Theme.textMuted }
                Label { text: root.status.addressV6 || "—"; color: Theme.textMain; wrapMode: Text.WrapAnywhere }
                Label { text: qsTr("MASQUE endpoint"); color: Theme.textMuted }
                Label {
                    text: root.status.endpointV4 || root.status.endpointV6 || "—"
                    color: Theme.textMain
                    wrapMode: Text.WrapAnywhere
                }
                Label { text: qsTr("WARP+ data"); color: Theme.textMuted }
                Label { text: root.status.premiumData !== undefined ? Number(root.status.premiumData).toLocaleString(Qt.locale()) + " bytes" : "—"; color: Theme.textMain }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: root.status.registered
                TextField {
                    id: licenseField
                    Layout.fillWidth: true
                    placeholderText: qsTr("WARP+ license key (optional)")
                    text: root.licenseDraft
                    onTextEdited: root.licenseDraft = text
                }
                Button {
                    text: qsTr("Apply license")
                    enabled: root.status.registered && !root.status.busy && licenseField.text.trim().length > 0
                    onClicked: coreDeck.setWarpLicenseFromUi(licenseField.text, root.proxyInstanceId)
                }
            }

            CheckBox {
                id: termsCheck
                visible: !root.status.registered
                checked: root.termsAccepted
                onToggled: root.termsAccepted = checked
                text: qsTr("I have read and accept Cloudflare's application terms.")
            }
            RowLayout {
                Layout.fillWidth: true
                visible: !root.status.registered
                Button {
                    text: qsTr("Open Cloudflare terms")
                    onClicked: Qt.openUrlExternally(root.status.termsUrl)
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Register WARP device")
                    enabled: !root.status.busy && root.termsAccepted
                    onClicked: coreDeck.registerWarpDeviceFromUi(root.proxyInstanceId, root.termsAccepted)
                }
            }

            Rectangle {
                Layout.fillWidth: true
                visible: root.status.registered
                radius: 10
                color: Theme.bgSurface
                border.color: Theme.border
                implicitHeight: endpointSettings.implicitHeight + 20
                ColumnLayout {
                    id: endpointSettings
                    anchors.fill: parent
                    anchors.margins: 10
                    Label { text: qsTr("MASQUE endpoint"); color: Theme.textMain; font.bold: true }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField { id: endpointCandidates; Layout.fillWidth: true
                            placeholderText: qsTr("Additional endpoint IPs (comma or semicolon separated)") }
                        Button {
                            text: root.status.endpointScanBusy ? qsTr("Scanning…") : qsTr("Scan endpoints")
                            enabled: !root.status.endpointScanBusy && !root.status.serviceRunning && !root.status.serviceStarting
                            onClicked: coreDeck.scanWarpEndpointsFromUi(endpointCandidates.text)
                        }
                        Button {
                            text: (root.status.endpointScanResults || []).filter(r => r.reachable && r.usable).length > 1
                            ? qsTr("Use fastest + failover") : qsTr("Use fastest")
                            enabled: !root.status.endpointScanBusy && !root.status.serviceRunning && !root.status.serviceStarting
                                && (root.status.endpointScanResults || []).some(r => r.reachable && r.usable)
                            onClicked: {
                                if (coreDeck.autoSelectFastestWarpEndpointFromUi())
                                    root.endpointModeDraft = "auto"
                            }
                        }
                        Button { visible: root.status.endpointScanBusy; text: qsTr("Cancel")
                            onClicked: coreDeck.cancelWarpEndpointScanFromUi() }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: root.status.endpointMode === "auto" && root.status.autoEndpointCount > 0
                        text: root.status.autoEndpointCount > 1
                            ? qsTr("Automatic failover pool: %1 endpoints · lowest TCP latency: %2:%3")
                                .arg(root.status.autoEndpointCount).arg(root.status.autoEndpoint).arg(root.status.autoEndpointPort)
                            : qsTr("Automatic endpoint: %1:%2")
                                .arg(root.status.autoEndpoint).arg(root.status.autoEndpointPort)
                        color: Theme.success
                    }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("TCP scan is preliminary only. When at least two endpoints are reachable, Auto saves up to 16 candidates; sing-box-lx checks real HTTPS traffic through each MASQUE tunnel and switches automatically when an endpoint fails. With one candidate, no endpoint failover is possible. Check exit IP to verify the WARP tunnel.")
                        color: Theme.textMuted
                        wrapMode: Text.WordWrap
                    }
                    Repeater {
                        model: root.status.endpointHealth || []
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: modelData.host + ":" + modelData.port + " · "
                                    + (modelData.tested ? modelData.latencyMs + " ms" : qsTr("Awaiting HTTPS check"))
                                    + (modelData.active ? " · " + qsTr("Selected") : "")
                                color: modelData.active ? Theme.success : modelData.tested ? Theme.textMain : Theme.textMuted
                                elide: Text.ElideRight
                            }
                        }
                    }
                    Repeater {
                        model: root.status.endpointScanResults || []
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: modelData.host
                                    ? modelData.host + ":" + modelData.port + " · "
                                        + (modelData.reachable ? modelData.latencyMs + " ms" : modelData.message)
                                    : modelData.input + " · " + modelData.message
                                color: modelData.reachable ? Theme.success : Theme.textMuted
                                elide: Text.ElideRight
                            }
                            Button {
                                visible: !!modelData.reachable && !!modelData.usable && !!modelData.host
                                text: qsTr("Use")
                                enabled: !root.status.serviceRunning && !root.status.serviceStarting
                                onClicked: coreDeck.applyWarpScannedEndpointFromUi(modelData.host, modelData.port)
                            }
                        }
                    }
                    RowLayout {
                        Label { text: qsTr("Mode"); color: Theme.textMuted }
                        ComboBox {
                            Layout.preferredWidth: 120
                            model: [qsTr("Auto"), qsTr("Manual")]
                            currentIndex: root.endpointModeDraft === "manual" ? 1 : 0
                            onActivated: root.endpointModeDraft = currentIndex === 1 ? "manual" : "auto"
                        }
                        Label { text: qsTr("Transport"); color: Theme.textMuted }
                        ComboBox {
                            Layout.preferredWidth: 120
                            model: ["auto", "h2", "h3"]
                            currentIndex: Math.max(0, model.indexOf(root.vhttpDraft))
                            onActivated: root.vhttpDraft = model[currentIndex]
                        }
                        Item { Layout.fillWidth: true }
                    }
                    RowLayout {
                        visible: root.endpointModeDraft === "manual"
                        Label { text: qsTr("Endpoint IP"); color: Theme.textMuted }
                        TextField { Layout.fillWidth: true; text: root.endpointDraft; placeholderText: "IPv4 or IPv6"; onTextEdited: root.endpointDraft = text }
                        Label { text: qsTr("Port"); color: Theme.textMuted }
                        TextField { Layout.preferredWidth: 90; text: root.endpointPortDraft; inputMethodHints: Qt.ImhDigitsOnly; onTextEdited: root.endpointPortDraft = text }
                    }
                    RowLayout {
                        Label { text: qsTr("TLS SNI"); color: Theme.textMuted }
                        TextField { Layout.fillWidth: true; text: root.sniDraft; onTextEdited: root.sniDraft = text }
                        Label { text: qsTr("MTU"); color: Theme.textMuted }
                        TextField { Layout.preferredWidth: 90; text: root.mtuDraft; inputMethodHints: Qt.ImhDigitsOnly; onTextEdited: root.mtuDraft = text }
                    }
                    RowLayout {
                        Label { text: qsTr("CONNECT-IP URI"); color: Theme.textMuted }
                        TextField { Layout.fillWidth: true; text: root.uriDraft; onTextEdited: root.uriDraft = text }
                        Button {
                            text: qsTr("Save endpoint")
                            enabled: !root.status.serviceRunning && !root.status.serviceStarting && !root.status.busy
                            onClicked: coreDeck.saveWarpEndpointSettingsFromUi(root.endpointModeDraft, root.endpointDraft,
                                Number(root.endpointPortDraft), root.vhttpDraft, root.sniDraft, root.uriDraft, Number(root.mtuDraft))
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: root.status.registered
                Label { text: qsTr("Service SOCKS port"); color: Theme.textMuted }
                TextField { Layout.preferredWidth: 100; text: root.socksPortDraft; inputMethodHints: Qt.ImhDigitsOnly; onTextEdited: root.socksPortDraft = text }
                Label { text: qsTr("HTTP port"); color: Theme.textMuted }
                TextField { Layout.preferredWidth: 100; text: root.httpPortDraft; inputMethodHints: Qt.ImhDigitsOnly; onTextEdited: root.httpPortDraft = text }
                Switch { text: qsTr("Auto-start"); checked: root.autoStartDraft; onToggled: root.autoStartDraft = checked }
                Button {
                    text: qsTr("Save")
                    onClicked: {
                        const socks = Number(root.socksPortDraft)
                        const http = Number(root.httpPortDraft)
                        if (!Number.isInteger(socks) || !Number.isInteger(http)) return
                        if (coreDeck.saveWarpServiceSettingsFromUi(socks, http, root.autoStartDraft)) App.revision++
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: root.status.registered
                Button {
                    text: root.status.serviceRunning ? qsTr("WARP service running") : (root.status.serviceStarting ? qsTr("Starting WARP…") : qsTr("Start WARP service"))
                    enabled: !root.status.serviceRunning && !root.status.serviceStarting && !root.status.busy && root.status.runtimeVerified
                    onClicked: coreDeck.startWarpServiceFromUi()
                }
                Button {
                    text: qsTr("Stop WARP service")
                    visible: root.status.serviceRunning || root.status.serviceStarting
                    enabled: !root.status.busy
                    onClicked: coreDeck.stopWarpServiceFromUi()
                }
                Label { text: qsTr("SOCKS %1 · HTTP %2").arg(root.status.serviceSocksPort || "—").arg(root.status.serviceHttpPort || "—"); color: Theme.textMuted }
                Label {
                    visible: !!root.status.activeEndpoint
                    Layout.fillWidth: true
                    text: qsTr("Selected endpoint: %1").arg(root.status.activeEndpoint)
                    elide: Text.ElideRight
                    color: Theme.textMuted
                }
                Label {
                    text: root.status.exitIp ? qsTr("Exit: %1 · %2").arg(root.status.exitIp).arg(root.status.exitCountry || "—")
                        : (root.status.exitCheckBusy ? qsTr("Checking exit IP…") : qsTr("Exit IP not checked"))
                    color: root.status.exitIp ? Theme.success : Theme.textMuted
                }
                Button {
                    text: qsTr("Check exit IP")
                    enabled: root.status.serviceRunning && !root.status.exitCheckBusy
                    onClicked: coreDeck.checkWarpExitFromUi()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                visible: root.status.registered
                radius: 10
                color: Theme.bgSurface
                border.color: Theme.border
                implicitHeight: warpChainColumn.implicitHeight + 20
                ColumnLayout {
                    id: warpChainColumn
                    anchors.fill: parent
                    anchors.margins: 10
                    Label { text: qsTr("WARP-first exit Chain"); color: Theme.textMain; font.bold: true }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Select one exit server. CoreDeck creates a Chain with WARP SOCKS5 first and that server second.")
                        color: Theme.textMuted
                        wrapMode: Text.WordWrap
                    }
                    RowLayout {
                        ComboBox {
                            Layout.fillWidth: true
                            model: root.exitServerOptions
                            textRole: "name"
                            valueRole: "id"
                            onActivated: root.selectedExitServerId = root.exitServerOptions[index].id
                        }
                        Button {
                            text: qsTr("Create Chain")
                            enabled: root.exitServerOptions.length > 0 && !root.status.busy
                            onClicked: {
                                const selected = root.selectedExitServerId || (root.exitServerOptions.length ? root.exitServerOptions[0].id : "")
                                if (selected) coreDeck.createWarpExitChainFromUi(selected)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Button {
                            text: qsTr("Auto-select best WARP exit for active Instance")
                            enabled: root.status.serviceRunning && App.getActiveInstance().id
                                && !App.getActiveInstance().running
                                && ["xray", "sing-box"].includes(String(App.getActiveInstance().core).toLowerCase())
                            onClicked: coreDeck.autoSelectBestWarpExitForInstanceFromUi(App.getActiveInstance().id)
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: root.status.registered
                Button {
                    text: qsTr("Refresh account")
                    enabled: !root.status.busy
                    onClicked: coreDeck.refreshWarpDeviceFromUi(root.proxyInstanceId)
                }
                Button {
                    text: qsTr("Add WARP to selected Profile")
                    enabled: !root.status.busy && root.status.runtimeVerified
                    onClicked: coreDeck.addWarpServerToActiveProfileFromUi()
                }
                Button {
                    text: qsTr("Add WARP SOCKS5 hop")
                    enabled: !root.status.busy
                    onClicked: coreDeck.addWarpSocksHopToActiveProfileFromUi()
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Remove device")
                    enabled: !root.status.busy
                    onClicked: App.confirmRequested(
                        qsTr("Remove WARP device"),
                        qsTr("Delete this device from Cloudflare and remove its encrypted local credentials? Existing Profile entries will remain but cannot connect."),
                        () => coreDeck.removeWarpDeviceFromUi(root.proxyInstanceId))
                }
            }

            Label {
                visible: root.status.exitError && root.status.exitError.length > 0
                Layout.fillWidth: true
                text: root.status.exitError
                color: Theme.warning
                wrapMode: Text.WordWrap
            }
            Rectangle {
                Layout.fillWidth: true
                visible: root.status.serviceEnabled
                radius: 10
                color: Theme.bgSurface
                border.color: Theme.border
                implicitHeight: serviceLogsColumn.implicitHeight + 20
                ColumnLayout {
                    id: serviceLogsColumn
                    anchors.fill: parent
                    anchors.margins: 10
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("WARP service logs"); color: Theme.textMain; font.bold: true }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTr("Refresh")
                            onClicked: root.serviceLogText = coreDeck.getInstanceLogsFromUi(root.status.serviceId, 120)
                        }
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 180
                        clip: true
                        TextArea {
                            width: parent.width
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.NoWrap
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.textMuted
                            text: root.serviceLogText
                        }
                    }
                }
            }

            Label {
                visible: !root.status.runtimeVerified
                Layout.fillWidth: true
                text: qsTr("Install and select the verified sing-box-lx runtime in Core Manager before adding WARP as a server.")
                color: Theme.warning
                wrapMode: Text.WordWrap
            }
            Label {
                visible: root.status.error && root.status.error.length > 0
                Layout.fillWidth: true
                text: root.status.error
                color: Theme.danger
                wrapMode: Text.WordWrap
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        radius: 12
        color: Theme.bgSurface
        border.color: Theme.border
        implicitHeight: infoColumn.implicitHeight + 24
        ColumnLayout {
            id: infoColumn
            anchors.fill: parent
            anchors.margins: 14
            spacing: 6
            Label { text: qsTr("Security and routing"); color: Theme.textMain; font.bold: true }
            Label {
                Layout.fillWidth: true
                text: qsTr("The WARP account is encrypted with AES-256-GCM. Its encryption key is stored in the Linux desktop Secret Service or Windows DPAPI, never as a plaintext key file beside the ciphertext. If the operating-system secret store is unavailable, registration is refused. WARP credentials are not stored in the Profile database or ordinary backups; a managed WARP server stores only a reference, and credentials are injected into the temporary Core configuration at start.")
                color: Theme.textMuted
                wrapMode: Text.WordWrap
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("A registered device is not proof that the tunnel works on this network. Verify the resulting tunnel and exit IP with the connection tests after adding it to a Profile.")
                color: Theme.textMuted
                wrapMode: Text.WordWrap
            }
        }
    }
}
