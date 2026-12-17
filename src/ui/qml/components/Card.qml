import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: root
    default property alias content: body.data
    property string title: ""
    property string helpText: ""
    property color surfaceColor: Theme.bgSurface
    property color borderColor: Theme.border
    function helpFor(section) {
        const descriptions = ({
            "Instance controls": "Starts, stops, restarts or removes the selected instance.",
            "Profile actions": "Renames, selects, configures or deletes the current profile.",
            "Connection status": "Shows whether Tor is connected and its current bootstrap state.",
            "Tor network configuration": "Controls Tor network behavior, bridges and connection options.",
            "Tor service settings": "Configures the separate Tor service and its local proxy listeners.",
            "Tor service": "Displays and controls the independent Tor service.",
            "Bridge sources and scanner": "Selects bridge providers and tests bridge candidates before use.",
            "Bridge Scanner": "Finds and checks Tor bridges that may help establish a connection.",
            "Tunnel cores": "Manages Xray and sing-box executables used by proxy instances.",
            "Tor runtime and pluggable transports": "Manages Tor runtime files and transport executables such as obfs4 and Snowflake.",
            "Download, last 60 seconds": "Shows recent download throughput over the last minute.",
            "Per instance": "Breaks traffic totals and live throughput down by individual instance.",
            "Concepts": "Explains profiles, instances, servers, chains and how they relate.",
            "Keyboard Shortcuts": "Lists keyboard shortcuts for common CoreDeck actions.",
            "Mouse Actions": "Explains context menus and mouse interactions in the interface.",
            "Troubleshooting": "Provides checks for common startup, core and connection problems.",
            "Subscriptions": "Manages subscription URLs and refresh intervals belonging to this profile.",
            "Profiles": "Select a profile to manage its servers, subscriptions, favorites and proxy chains.",
            "Instances": "Choose an instance to configure. Pending settings are applied only after confirmation.",
            "Instance Settings": "Sets the instance name, assigned profile, proxy core and diagnostic log level.",
            "Ports & Startup": "Configures local SOCKS and HTTP listener ports and automatic startup.",
            "Connection": "Selects the outbound server or chain and displays connection test results.",
            "Exit IP (what websites see after this instance)": "Shows the public IP address and location visible to websites through this instance.",
            "Routing (this instance only)": "Defines rules that send traffic direct, through the proxy, or block it.",
            "DNS (hosts and servers)": "Configures DNS servers and host overrides for this instance.",
            "Inbound, mux and system": "Configures inbound listeners, authentication, UDP, sniffing, multiplexing and system proxy integration."
        })
        return descriptions[section] || ("Information and controls for " + section + ".")
    }
    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + 32
    color: surfaceColor
    border.color: borderColor
    radius: 10
    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            visible: title !== "" || helpText !== ""
            Text { text: qsTr(title); visible: title !== ""; color: Theme.textMain; font.bold: true; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.Wrap }
            HelpHint { visible: title !== "" || helpText.length > 0; description: qsTr(helpText.length > 0 ? helpText : root.helpFor(title)) }
        }
    }
}
