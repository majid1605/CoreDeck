import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "profiles"
    spacing: 14
    readonly property var keys: App.getProfileKeys()
    readonly property string pid: App.profilesData[App.openProfileId] ? App.openProfileId : (keys[0] || "")
    readonly property var prof: pid ? App.profilesData[pid] : null
    property int tab: 1
    property int sortMode: 0
    function openNetworkDefaults() {
        const defaults = coreDeck.getProfileRoutingDns(view.pid)
        dnsDefaultsArea.text = defaults.dnsJson || ""
        routingDefaultsArea.text = defaults.routingRulesJson || ""
        networkDefaultsDialog.open()
    }
    function saveNetworkDefaults() {
        const saved = coreDeck.saveProfileRoutingDns(view.pid, {
            dnsJson: dnsDefaultsArea.text.trim(),
            routingRulesJson: routingDefaultsArea.text.trim()
        })
        if (saved) {
            App.revision++
            networkDefaultsDialog.close()
        }
    }
    readonly property var all: visible && prof ? prof.servers : []
    function ranked(items) {
        const copy = items.slice()
        const success = value => value === "success" ? 1 : 0
        const tie = (a, b) => String(a.name).localeCompare(String(b.name)) || String(a.id).localeCompare(String(b.id))
        copy.sort((a, b) => {
            if (sortMode === 1) {
                const ar = success(a.realTestStatus), br = success(b.realTestStatus)
                if (ar !== br) return br - ar
                const at = success(a.tcpTestStatus), bt = success(b.tcpTestStatus)
                if (at !== bt) return bt - at
                const al = Number(a.realLatency), bl = Number(b.realLatency)
                if (al >= 0 || bl >= 0) { if (al < 0) return 1; if (bl < 0) return -1; if (al !== bl) return al - bl }
                const ac = Number(a.latency), bc = Number(b.latency)
                if (ac >= 0 || bc >= 0) { if (ac < 0) return 1; if (bc < 0) return -1; if (ac !== bc) return ac - bc }
                const as = Number(a.downloadSpeedMbps), bs = Number(b.downloadSpeedMbps)
                if (as !== bs) return bs - as
            } else if (sortMode === 2) {
                const at = success(a.tcpTestStatus), bt = success(b.tcpTestStatus)
                if (at !== bt) return bt - at
                const al = Number(a.latency), bl = Number(b.latency)
                if (al < 0 && bl >= 0) return 1
                if (bl < 0 && al >= 0) return -1
                if (al !== bl) return al - bl
            } else if (sortMode === 3) {
                const at = success(a.speedTestStatus), bt = success(b.speedTestStatus)
                if (at !== bt) return bt - at
                const as = Number(a.downloadSpeedMbps), bs = Number(b.downloadSpeedMbps)
                if (as !== bs) return bs - as
            }
            return tie(a, b)
        })
        return copy
    }
    readonly property var lists: [all.filter(s => s.favorite), all.filter(s => !s.favorite && !s.subId), all.filter(s => !s.favorite && s.subId)]
    readonly property var subs: { App.revision; return visible && pid ? coreDeck.getProfileSubscriptions(pid) : [] }
    function users(id) { return App.instancesData.filter(i => i.profileId === id).length }

    Card {
        title: qsTr("Profiles")
        helpText: qsTr("Select a profile to manage its servers and settings.")
        ColumnLayout {
            Layout.fillWidth: true
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                ActionButton { text: "+ Create Profile"; variant: "primary"; onClicked: App.newProfileRequested() }
            }
            GridLayout {
        id: profileGrid
        Layout.fillWidth: true
        columns: Math.max(1, Math.min(5, Math.floor((width + 10) / 190)))
        columnSpacing: 10
        rowSpacing: 10
        Repeater {
            model: view.keys
            delegate: Rectangle {
                required property string modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 180
                Layout.minimumWidth: 130
                Layout.preferredHeight: 82
                radius: 9
                color: view.pid === modelData ? Theme.bgElevated : Theme.bgSurface
                border.width: view.pid === modelData ? 2 : 1
                border.color: view.pid === modelData ? Theme.primary : Theme.border
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 11
                    spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: App.profilesData[modelData] ? App.profilesData[modelData].name : qsTr("Profile")
                            color: Theme.textMain
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            radius: 8
                            color: Theme.bgCanvas
                            implicitWidth: countLabel.implicitWidth + 12
                            implicitHeight: 20
                            Text {
                                id: countLabel
                                anchors.centerIn: parent
                                text: App.profilesData[modelData] ? App.profilesData[modelData].count : 0
                                color: Theme.textMuted
                                font.pixelSize: 10
                            }
                        }
                    }
                    Text {
                        text: qsTr("%1 Instance(s)").arg(view.users(modelData))
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 3
                        radius: 2
                        color: view.pid === modelData ? Theme.primary : Theme.border
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        App.openProfileId = modelData
                        App.selectedProfileManageId = modelData
                        App.revision++
                    }
                }
            }
            }
        }
    }

    Dialog {
        id: networkDefaultsDialog
        title: "Profile Network Defaults"
        // These DNS and routing defaults are inherited by new instances that use this profile.
        modal: true
        width: Math.min(760, view.width - 40)
        height: Math.min(640, view.height - 40)
        standardButtons: Dialog.NoButton
        ColumnLayout {
            anchors.fill: parent
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: "These settings are inherited by new Instances using this Profile. Leave either field empty to use the application-wide default for that section."
            }
            Label { text: "DNS Policy JSON"; color: Theme.textMain; font.bold: true }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: "Use the CoreDeck DNS policy schema. Legacy Xray hosts/queryStrategy fields are preserved where possible; sing-box-specific TLS, detour and bootstrap fields are validated against the selected core. See docs/networking/DNS_POLICY.md."
            }
            TextArea {
                id: dnsDefaultsArea
                Layout.fillWidth: true
                Layout.preferredHeight: 130
                font.family: "monospace"
                placeholderText: "{ \"servers\": [\"1.1.1.1\", \"8.8.8.8\"] }"
                background: Rectangle { color: Theme.bgConsole; border.color: Theme.border; radius: 6 }
            }
            Label { text: "Routing rules JSON (array or object)"; color: Theme.textMain; font.bold: true }
            TextArea {
                id: routingDefaultsArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                font.family: "monospace"
                placeholderText: "[]"
                background: Rectangle { color: Theme.bgConsole; border.color: Theme.border; radius: 6 }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                ActionButton { text: "Use application defaults"; onClicked: { dnsDefaultsArea.text = ""; routingDefaultsArea.text = "" } }
                ActionButton { text: "Cancel"; onClicked: networkDefaultsDialog.close() }
                ActionButton { text: "Save"; variant: "primary"; onClicked: view.saveNetworkDefaults() }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        visible: !!view.prof
        spacing: 10
        Card {
            title: qsTr("Profile actions")
            helpText: qsTr("Rename this profile, choose it for the active instance, configure inherited network defaults or delete it.")
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    id: rename
                    Layout.fillWidth: true
                    Layout.maximumWidth: 420
                    placeholderText: qsTr("Profile name")
                    text: view.prof ? view.prof.name : ""
                }
                ActionButton {
                    text: qsTr("Rename")
                    onClicked: {
                        coreDeck.renameProfileFromUi(view.pid, rename.text.trim())
                        App.revision++
                    }
                }
                ActionButton {
                    text: "⋯"
                    implicitWidth: 38
                    tooltip: qsTr("More profile actions")
                    onClicked: profileActionsMenu.open()
                }
                Menu {
                    id: profileActionsMenu
                    MenuItem { text: qsTr("Use in Active Instance"); onTriggered: App.changeInstanceProfile(view.pid) }
                    MenuItem { text: qsTr("Network Defaults"); onTriggered: view.openNetworkDefaults() }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Delete Profile")
                        onTriggered: App.confirmRequested("Delete Profile", "Delete \"" + view.prof.name + "\"?", () => App.deleteProfile(view.pid))
                    }
                }
            }
        }

        Card {
            title: qsTr("Server groups")
            helpText: qsTr("Choose which servers to view and add servers or proxy chains to this profile.")
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: ["★ Favorites", "Manual", "Subscriptions"]
                        delegate: ActionButton {
                            required property string modelData
                            required property int index
                            Layout.fillWidth: true
                            text: modelData + "  " + view.lists[index].length
                            variant: view.tab === index ? "primary" : "secondary"
                            onClicked: view.tab = index
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: view.tab !== 2
                    ActionButton {
                        Layout.fillWidth: true
                        text: qsTr("Add Server")
                        variant: "primary"
                        onClicked: {
                            App.targetProfileId = view.pid
                            App.favoriteNext = view.tab === 0
                            App.newServerRequested()
                        }
                    }
                    ActionButton {
                        Layout.fillWidth: true
                        text: qsTr("Create Chain")
                        onClicked: App.chainEditRequested(view.pid, "")
                    }
                }
            }
        }

        Card {
            visible: view.tab === 2
            title: qsTr("Subscriptions")
            helpText: qsTr("Manage subscription URLs and refresh intervals belonging to this profile.")
            Repeater {
                model: view.subs
                delegate: ColumnLayout {
                    id: sub
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField { id: sname; Layout.preferredWidth: 150; Layout.minimumWidth: 90; text: sub.modelData.name }
                        TextField { id: surl; Layout.fillWidth: true; Layout.minimumWidth: 120; text: sub.modelData.url }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ComboBox {
                            id: hours
                            Layout.preferredWidth: 100
                            model: [1, 6, 12, 24]
                            displayText: currentValue + "h"
                            currentIndex: Math.max(0, model.indexOf(sub.modelData.refreshInterval / 60))
                        }
                        ActionButton {
                            text: qsTr("Apply")
                            onClicked: {
                                coreDeck.updateSubscriptionFromUi(view.pid, sub.modelData.id, sname.text, surl.text, hours.currentValue * 60)
                                App.revision++
                            }
                        }
                        ActionButton {
                            implicitWidth: 42
                            text: "↻"
                            variant: "primary"
                            tooltip: qsTr("Refresh")
                            onClicked: coreDeck.refreshSubscriptionFromUi(view.pid, sub.modelData.id)
                        }
                        ActionButton {
                            implicitWidth: 42
                            text: "✕"
                            variant: "danger"
                            tooltip: qsTr("Remove")
                            onClicked: App.confirmRequested("Subscription", "Remove this subscription?", () => coreDeck.removeSubscriptionFromUi(view.pid, sub.modelData.id))
                        }
                        Item { Layout.fillWidth: true }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField { id: newUrl; Layout.fillWidth: true; placeholderText: qsTr("New subscription URL") }
                ActionButton {
                    text: qsTr("+ Add Subscription")
                    onClicked: if (newUrl.text.trim()) {
                        coreDeck.addSubscriptionFromUi(view.pid, "Subscription " + (view.subs.length + 1), newUrl.text.trim(), 360)
                        newUrl.text = ""
                        App.revision++
                    }
                }
            }
        }

        Card {
            title: qsTr("Server tools")
            helpText: qsTr("Filter, sort, test and clean the servers in the selected group.")
            GridLayout {
                Layout.fillWidth: true
                columns: width < 720 ? 1 : 4
                columnSpacing: 8
                rowSpacing: 8
                TextField {
                    id: filter
                    Layout.fillWidth: true
                    Layout.minimumWidth: 120
                    placeholderText: qsTr("Filter name, IP, protocol…")
                }
                ComboBox {
                    Layout.fillWidth: true
                    model: [qsTr("Manual"), qsTr("Best overall"), qsTr("Lowest TCP"), qsTr("Highest speed")]
                    currentIndex: view.sortMode
                    onActivated: view.sortMode = currentIndex
                }
                ActionButton {
                    Layout.fillWidth: true
                    text: qsTr("Use Best")
                    enabled: App.getActiveInstance().profileId === view.pid &&
                             view.ranked(view.lists[view.tab].filter(s => s.enabled && (s.protocol !== "chain" || s.hops.length > 0))).length > 0
                    onClicked: {
                        const candidates = view.ranked(view.lists[view.tab].filter(s => s.enabled))
                        if (candidates.length > 0)
                            App.selectServer(view.pid, candidates[0].id)
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: App.progress; color: Theme.warning; visible: App.progress !== ""; Layout.fillWidth: true; elide: Text.ElideRight }
                    ActionButton {
                        text: "⋯"
                        implicitWidth: 38
                        tooltip: qsTr("More profile and server actions")
                        onClicked: profileToolsMenu.open()
                    }
                    Menu {
                        id: profileToolsMenu
                        MenuItem { text: qsTr("Import from Clipboard"); enabled: view.tab === 1; onTriggered: App.clipboardRequested(view.pid) }
                        MenuItem { text: qsTr("Import from File"); enabled: view.tab === 1; onTriggered: App.fileRequested(view.pid) }
                        MenuSeparator {}
                        MenuItem { text: qsTr("Ping All"); enabled: view.tab !== 2 && App.progress === ""; onTriggered: coreDeck.testAllServerLatenciesFromUi(view.pid) }
                        MenuItem { text: qsTr("Real Test All"); enabled: view.tab !== 2 && App.progress === ""; onTriggered: coreDeck.testAllServerTunnelsFromUi(view.pid) }
                        MenuItem { text: qsTr("Stop Tests"); enabled: App.progress !== ""; onTriggered: coreDeck.cancelTestsFromUi() }
                        MenuSeparator {}
                        MenuItem { text: qsTr("Remove Duplicates"); enabled: view.tab !== 2; onTriggered: App.confirmRequested("Duplicates", "Remove duplicate servers?", () => coreDeck.removeDuplicateServersFromUi(view.pid)) }
                        MenuItem { text: qsTr("Remove Failed"); enabled: view.tab !== 2; onTriggered: App.confirmRequested("Failed servers", "Remove only the servers whose test failed? Untested servers are kept.", () => coreDeck.removeTestedInvalidServersFromUi(view.pid)) }
                    }
                }
            }
        }
        ServerTableCard {
            profileKey: view.pid
            selectedServerId: App.getActiveInstance().activeServerId
            serversList: view.ranked(view.lists[view.tab].filter(s => {
                const local = (s.name + s.proto + s.addr).toLowerCase().indexOf(filter.text.toLowerCase()) >= 0
                const global = !App.globalSearchText || (s.name + s.proto + s.addr).toLowerCase().indexOf(App.globalSearchText.toLowerCase()) >= 0
                return local && global
            }))
        }
    }
}
}
