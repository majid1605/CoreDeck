import QtQuick
import QtQuick.Controls

CoreDeckMenu {
    menuSurface: "#12161D"
    menuBorder: "#2A313C"
    menuText: "#E6EAF0"
    menuMuted: "#8B95A3"
    menuHover: "#1B2740"
    menuAccent: "#5B8CFF"
    id: root
    popupType: Popup.Window
    property var instanceData: ({})
    readonly property string runtimeState: instanceData.state || (instanceData.running ? "Running" : "Stopped")
    readonly property bool canStart: runtimeState === "Stopped" || runtimeState === "Failed"
    readonly property bool canStop: runtimeState === "Running" || runtimeState === "Starting"
    readonly property bool canRestart: runtimeState === "Running" || runtimeState === "Stopped" || runtimeState === "Failed"
    readonly property bool inactive: runtimeState === "Stopped" || runtimeState === "Failed"

    signal openRequested()
    signal addServerRequested()
    signal startRequested()
    signal stopRequested()
    signal restartRequested()
    signal editRequested()
    signal duplicateRequested()
    signal autoStartRequested()
    signal dnsRoutingRequested()
    signal logsRequested()
    signal removeRequested()

    MenuItem { text: "Open Instance"; onTriggered: root.openRequested() }
    MenuItem { objectName: "addServerAction"; text: "Add Server"; enabled: !!root.instanceData.profileId; onTriggered: root.addServerRequested() }
    MenuSeparator {}
    MenuItem { objectName: "startInstanceAction"; text: "Start Instance"; enabled: root.canStart; onTriggered: root.startRequested() }
    MenuItem { objectName: "stopInstanceAction"; text: "Stop Instance"; enabled: root.canStop; onTriggered: root.stopRequested() }
    MenuItem { text: "Restart Instance"; enabled: root.canRestart; onTriggered: root.restartRequested() }
    MenuSeparator {}
    MenuItem { objectName: "editInstanceAction"; text: "Edit Instance"; enabled: root.inactive; onTriggered: root.editRequested() }
    MenuItem { text: "Duplicate Instance"; onTriggered: root.duplicateRequested() }
    MenuItem { text: root.instanceData.autoStart ? "Disable Auto-start" : "Enable Auto-start"; onTriggered: root.autoStartRequested() }
    MenuItem { text: "DNS & Routing…"; onTriggered: root.dnsRoutingRequested() }
    MenuItem { text: "View Logs"; onTriggered: root.logsRequested() }
    MenuSeparator {}
    MenuItem { objectName: "removeInstanceAction"; text: "Remove Instance"; enabled: root.inactive; onTriggered: root.removeRequested() }
}
