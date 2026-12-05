import QtQuick

CoreDeckMenu {
    menuSurface: "#12161D"
    menuBorder: "#2A313C"
    menuText: "#E6EAF0"
    menuMuted: "#8B95A3"
    menuHover: "#1B2740"
    menuAccent: "#5B8CFF"
    id: root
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

    CoreDeckMenuItem { text: "Open Instance"; onTriggered: root.openRequested() }
    CoreDeckMenuItem { objectName: "addServerAction"; text: "Add Server"; enabled: !!root.instanceData.profileId; onTriggered: root.addServerRequested() }
    CoreDeckMenuSeparator {}
    CoreDeckMenuItem { objectName: "startInstanceAction"; text: "Start Instance"; enabled: root.canStart; onTriggered: root.startRequested() }
    CoreDeckMenuItem { objectName: "stopInstanceAction"; text: "Stop Instance"; enabled: root.canStop; onTriggered: root.stopRequested() }
    CoreDeckMenuItem { text: "Restart Instance"; enabled: root.canRestart; onTriggered: root.restartRequested() }
    CoreDeckMenuSeparator {}
    CoreDeckMenuItem { objectName: "editInstanceAction"; text: "Edit Instance"; enabled: root.inactive; onTriggered: root.editRequested() }
    CoreDeckMenuItem { text: "Duplicate Instance"; onTriggered: root.duplicateRequested() }
    CoreDeckMenuItem { text: root.instanceData.autoStart ? "Disable Auto-start" : "Enable Auto-start"; onTriggered: root.autoStartRequested() }
    CoreDeckMenuItem { text: "DNS & Routing…"; onTriggered: root.dnsRoutingRequested() }
    CoreDeckMenuItem { text: "View Logs"; onTriggered: root.logsRequested() }
    CoreDeckMenuSeparator {}
    CoreDeckMenuItem { objectName: "removeInstanceAction"; text: "Remove Instance"; enabled: root.inactive; onTriggered: root.removeRequested() }
}
