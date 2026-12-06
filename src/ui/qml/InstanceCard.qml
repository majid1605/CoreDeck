import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property var instanceData: ({})
    readonly property string runtimeState: instanceData.state || (instanceData.running ? "Running" : "Stopped")
    readonly property bool canStart: runtimeState === "Stopped" || runtimeState === "Failed"
    readonly property bool canStop: runtimeState === "Running" || runtimeState === "Starting"
    readonly property bool canRestart: runtimeState === "Running" || runtimeState === "Stopped" || runtimeState === "Failed"
    readonly property bool inactive: runtimeState === "Stopped" || runtimeState === "Failed"
    property Item popupTarget: null
    property color cardColor: "#12161D"
    property color borderColor: "#222934"
    property color primaryText: "#E6EAF0"
    property color secondaryText: "#B4BCC8"
    property color accentColor: "#5B8CFF"
    property color successColor: "#3FCF8E"
    property color successSoftColor: "#153426"
    property color warningColor: "#F5A524"
    property color warningSoftColor: "#332817"
    property color dangerColor: "#F26D6D"
    property color dangerSoftColor: "#3A2020"
    property color neutralSoftColor: "#202630"
    property color uploadColor: "#F5A524"
    property string monoFont: "monospace"
    property int cardPadding: 14
    property int cardRadius: 12
    property var history: []
    property string historyInstanceId: ""
    onInstanceDataChanged: {
        var nextId = instanceData.id || ""
        if (historyInstanceId !== nextId) { historyInstanceId = nextId; history = []; sparkline.requestPaint() }
    }
    signal focusRequested()
    signal startRequested()
    signal stopRequested()
    signal restartRequested()
    signal editRequested()
    signal addServerRequested()
    signal duplicateRequested()
    signal removeRequested()
    signal autoStartRequested()
    signal logsRequested()
    signal dnsRequested()
    signal testRequested()
    signal speedTestRequested()

    color: root.cardColor
    border.color: root.borderColor
    radius: root.cardRadius

    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        onTriggered: {
            var next = root.history.slice()
            next.push({ up: root.instanceData.uploadRate || 0, down: root.instanceData.downloadRate || 0 })
            if (next.length > 36) next.shift()
            root.history = next
            sparkline.requestPaint()
        }
    }

    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: function(point) {
            if (point.position.y < root.height - 54) root.editRequested()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.cardPadding
        spacing: 7
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text { text: root.instanceData.name || "Instance"; color: root.primaryText; font.bold: true; font.pixelSize: 15 }
            Rectangle {
                radius: 5
                color: root.cardColor
                border.color: root.borderColor
                Layout.preferredHeight: 22
                Layout.preferredWidth: coreBadge.implicitWidth + 14
                Text { id: coreBadge; anchors.centerIn: parent; text: root.instanceData.core || "Xray"; color: root.secondaryText; font.pixelSize: 9; font.bold: true }
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                radius: 10
                color: root.runtimeState === "Running" ? root.successSoftColor : ((root.runtimeState === "Starting" || root.runtimeState === "Stopping") ? root.warningSoftColor : (root.runtimeState === "Failed" ? root.dangerSoftColor : root.neutralSoftColor))
                Layout.preferredHeight: 22
                Layout.preferredWidth: statusLabel.implicitWidth + 18
                Text {
                    id: statusLabel
                    anchors.centerIn: parent
                    text: root.runtimeState.toUpperCase()
                    color: root.runtimeState === "Running" ? root.successColor : ((root.runtimeState === "Starting" || root.runtimeState === "Stopping") ? root.warningColor : (root.runtimeState === "Failed" ? root.dangerColor : root.secondaryText))
                    font.pixelSize: 9
                    font.bold: true
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 18
            rowSpacing: 6
            Text { text: "PROFILE"; color: root.secondaryText; font.pixelSize: 10 }
            Text { text: root.instanceData.profile || "No profile assigned"; color: root.primaryText; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
            Text { text: "OUTBOUND"; color: root.secondaryText; font.pixelSize: 10 }
            Text { text: root.instanceData.server || "No server selected"; color: root.primaryText; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
            Text { text: "ENDPOINT"; color: root.secondaryText; font.pixelSize: 10 }
            Text {
                text: root.instanceData.serverProtocol !== "chain" && root.instanceData.serverAddress
                    ? root.instanceData.serverAddress + ":" + root.instanceData.serverPort
                    : (root.instanceData.server || "—")
                color: root.primaryText
                font.pixelSize: 10
                font.family: root.monoFont
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
            Text { text: "CHAIN"; color: root.secondaryText; font.pixelSize: 10 }
            Text { text: root.instanceData.chain || "Direct"; color: root.primaryText; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
            Text { text: "PORTS"; color: root.secondaryText; font.pixelSize: 10 }
            Text { text: "SOCKS " + (root.instanceData.socksPort || "—") + " · HTTP " + (root.instanceData.httpPort || "—"); color: root.primaryText; font.family: root.monoFont; font.pixelSize: 10 }
        }
        Canvas {
            id: sparkline
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = root.borderColor
                ctx.lineWidth = 1
                ctx.beginPath()
                ctx.moveTo(0, height - 1)
                ctx.lineTo(width, height - 1)
                ctx.stroke()
                var samples = root.history
                if (samples.length < 2) return
                var maxRate = 1
                for (var i = 0; i < samples.length; ++i)
                    maxRate = Math.max(maxRate, samples[i].up, samples[i].down)
                function draw(key, color) {
                    ctx.beginPath()
                    ctx.strokeStyle = color
                    ctx.lineWidth = 1.8
                    for (var n = 0; n < samples.length; ++n) {
                        var x = n * width / (samples.length - 1)
                        var y = height - 4 - (samples[n][key] / maxRate) * (height - 8)
                        if (n === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                    }
                    ctx.stroke()
                }
                draw("down", root.accentColor)
                draw("up", root.uploadColor)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: "↓ " + ((root.instanceData.downloadRate || 0) / 1024).toFixed(1) + " KB/s"; color: root.accentColor; font.pixelSize: 10 }
            Item { Layout.fillWidth: true }
            Text { text: "↑ " + ((root.instanceData.uploadRate || 0) / 1024).toFixed(1) + " KB/s"; color: root.uploadColor; font.pixelSize: 10 }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: "↓ " + root.formatBytes(root.instanceData.downloadedBytes || 0); color: root.secondaryText; font.pixelSize: 9 }
            Item { Layout.fillWidth: true }
            Text { text: "UP " + (root.instanceData.uptime || "—"); color: root.secondaryText; font.pixelSize: 9; font.family: root.monoFont }
            Item { Layout.fillWidth: true }
            Text { text: "↑ " + root.formatBytes(root.instanceData.uploadedBytes || 0); color: root.secondaryText; font.pixelSize: 9 }
        }
        Text {
            visible: !!root.instanceData.testStatus
            Layout.fillWidth: true
            text: (root.instanceData.testStatus || "") + (root.instanceData.testMessage ? " · " + root.instanceData.testMessage : "")
            color: root.instanceData.testStatus === "Failed" ? root.dangerColor : (root.instanceData.testStatus === "Passed" ? root.successColor : root.secondaryText)
            font.pixelSize: 9
            wrapMode: Text.Wrap
            elide: Text.ElideRight
        }
        RowLayout {
            visible: root.instanceData.downloadMbps !== undefined || root.instanceData.uploadMbps !== undefined
            Layout.fillWidth: true
            Text { text: "↓ " + Number(root.instanceData.downloadMbps || 0).toFixed(2) + " Mbit/s"; color: root.accentColor; font.pixelSize: 9 }
            Item { Layout.fillWidth: true }
            Text { text: root.instanceData.uploadMbps === undefined ? (root.instanceData.testStatus === "Uploading" ? "↑ Testing…" : "↑ —") : "↑ " + Number(root.instanceData.uploadMbps).toFixed(2) + " Mbit/s"; color: root.uploadColor; font.pixelSize: 9 }
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Button {
                text: root.runtimeState === "Starting" ? "Starting…" : (root.runtimeState === "Stopping" ? "Stopping…" : (root.canStop ? "Stop" : "Start"))
                enabled: root.canStart || root.canStop
                Layout.fillWidth: true
                onClicked: root.canStop ? root.stopRequested() : root.startRequested()
            }
            Button { text: "Restart"; enabled: root.canRestart; Layout.fillWidth: true; onClicked: root.restartRequested() }
            Button { text: "Test tunnel"; Layout.fillWidth: true; enabled: !!root.instanceData.serverId; onClicked: root.testRequested() }
            Button { text: "Speed test"; Layout.fillWidth: true; enabled: root.runtimeState === "Running"; onClicked: root.speedTestRequested() }
        }
    }

    function formatBytes(value) {
        if (value >= 1073741824) return (value / 1073741824).toFixed(2) + " GB"
        if (value >= 1048576) return (value / 1048576).toFixed(1) + " MB"
        if (value >= 1024) return (value / 1024).toFixed(1) + " KB"
        return value + " B"
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        z: 2
        onClicked: function(mouse) { var point = root.popupTarget ? mapToItem(root.popupTarget, mouse.x, mouse.y) : mapToItem(root, mouse.x, mouse.y); contextMenu.popup(root.popupTarget || root, point.x, point.y) }
    }
    InstanceContextMenu {
        id: contextMenu
        instanceData: root.instanceData
        menuSurface: root.cardColor
        menuBorder: root.borderColor
        menuText: root.primaryText
        menuMuted: root.secondaryText
        menuHover: root.neutralSoftColor
        menuAccent: root.accentColor
        onOpenRequested: root.focusRequested()
        onAddServerRequested: root.addServerRequested()
        onStartRequested: root.startRequested()
        onStopRequested: root.stopRequested()
        onRestartRequested: root.restartRequested()
        onEditRequested: root.editRequested()
        onDuplicateRequested: root.duplicateRequested()
        onAutoStartRequested: root.autoStartRequested()
        onDnsRoutingRequested: root.dnsRequested()
        onLogsRequested: root.logsRequested()
        onRemoveRequested: root.removeRequested()
    }
}