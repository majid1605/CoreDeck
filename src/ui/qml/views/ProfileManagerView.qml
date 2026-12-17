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
        helpText: "Select a profile to manage its servers, subscriptions, favorites and proxy chains."
        Layout.fillWidth: true
        Flow {
            width: parent.width
            spacing: 8
            ActionButton {
                text: "+ Create Profile"
                variant: "primary"
                width: Math.min(210, parent.width)
                onClicked: App.newProfileRequested()
            }
            Repeater {
                model: view.keys
                delegate: ActionButton {
                    required property string modelData
                    readonly property var profile: App.profilesData[modelData]
                    width: Math.min(240, parent.width)
                    text: (profile ? profile.name : "Profile") + " · " + (profile ? profile.count : 0) + " servers · " + view.users(modelData) + " instances"
                    variant: modelData === view.pid ? "primary" : "secondary"
                    onClicked: { App.openProfileId = modelData; App.selectedProfileManageId = modelData }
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
            Label { text: "DNS JSON object"; color: Theme.textMain; font.bold: true }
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
            title: "Profile actions"
            helpText: "Rename this profile, choose it for the active instance, configure inherited network defaults or delete it."
            Flow {
                width: parent.width
                spacing: 8
                TextField { id: rename; width: Math.min(220, parent.width); text: view.prof ? view.prof.name : "" }
                ActionButton { width: 100; text: "Rename"; onClicked: { coreDeck.renameProfileFromUi(view.pid, rename.text.trim()); App.revision++ } }
                ActionButton { width: 170; text: "Use in Active Instance"; onClicked: App.changeInstanceProfile(view.pid) }
                ActionButton { width: 145; text: "Network Defaults"; onClicked: view.openNetworkDefaults() }
                ActionButton { width: 90; text: "Delete"; variant: "danger"; onClicked: App.confirmRequested("Delete Profile", "Delete \"" + view.prof.name + "\"?", () => App.deleteProfile(view.pid)) }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            Repeater {
                model: ["★ Favorites", "Manual", "Subscriptions"]
                delegate: ActionButton { required property string modelData; required property int index; width: 160; text: modelData + "  " + view.lists[index].length; variant: view.tab === index ? "primary" : "secondary"; onClicked: view.tab = index }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            visible: view.tab !== 2
            ActionButton { text: "+ Add Server"; onClicked: { App.targetProfileId = view.pid; App.favoriteNext = view.tab === 0; App.newServerRequested() } }
            ActionButton { visible: view.tab === 1; text: "From Clipboard"; onClicked: App.clipboardRequested(view.pid) }
            ActionButton { visible: view.tab === 1; text: "From File"; onClicked: App.fileRequested(view.pid) }
            ActionButton { text: "+ Chain"; onClicked: App.chainEditRequested(view.pid, "") }
        }
        Card {
            visible: view.tab === 2
            title: qsTr("Subscriptions")
            helpText: "Manage subscription URLs and refresh intervals belonging to this profile."
        // Manage subscription sources and refresh intervals for this profile.
            Repeater {
                model: view.subs
                delegate: Flow {
                    id: sub
                    required property var modelData
                    width: parent.width
                    spacing: 8
                    TextField { id: sname; width: 130; text: sub.modelData.name }
                    TextField { id: surl; width: Math.max(110, parent.width - 420); text: sub.modelData.url }
                    ComboBox { id: hours; width: 80; model: [1, 6, 12, 24]; displayText: currentValue + "h"; currentIndex: Math.max(0, model.indexOf(sub.modelData.refreshInterval / 60)) }
                    ActionButton { width: 80; text: "Apply"; onClicked: { coreDeck.updateSubscriptionFromUi(view.pid, sub.modelData.id, sname.text, surl.text, hours.currentValue * 60); App.revision++ } }
                    ActionButton { width: 45; text: "↻"; variant: "primary"; onClicked: coreDeck.refreshSubscriptionFromUi(view.pid, sub.modelData.id) }
                    ActionButton { width: 45; text: "✕"; variant: "danger"; onClicked: App.confirmRequested("Subscription", "Remove this subscription?", () => coreDeck.removeSubscriptionFromUi(view.pid, sub.modelData.id)) }
                }
            }
            Flow {
                width: parent.width
                spacing: 8
                TextField { id: newUrl; width: Math.min(300, parent.width); placeholderText: "New subscription URL" }
                ActionButton { text: "+ Add Subscription"; onClicked: if (newUrl.text.trim()) { coreDeck.addSubscriptionFromUi(view.pid, "Subscription " + (view.subs.length + 1), newUrl.text.trim(), 360); newUrl.text = ""; App.revision++ } }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            TextField { id: filter; width: Math.min(230, parent.width); placeholderText: "Filter name, IP, protocol…" }
            ComboBox { width: 165; model: ["Manual", "Best overall", "Lowest TCP", "Highest speed"]; currentIndex: view.sortMode; onActivated: view.sortMode = currentIndex }
            ActionButton {
                text: "Use Best"
                enabled: App.getActiveInstance().profileId === view.pid && view.ranked(view.lists[view.tab].filter(s => s.enabled && s.protocol !== "chain" || s.enabled && s.hops.length > 0)).length > 0
                onClicked: {
                    const candidates = view.ranked(view.lists[view.tab].filter(s => s.enabled))
                    if (candidates.length > 0) App.selectServer(view.pid, candidates[0].id)
                }
            }
            Text { text: App.progress; color: Theme.warning }
            ActionButton { width: 95; text: "Ping All"; variant: "success"; onClicked: coreDeck.testAllServerLatenciesFromUi(view.pid) }
            ActionButton { width: 90; text: "Real All"; onClicked: coreDeck.testAllServerTunnelsFromUi(view.pid) }
            ActionButton { width: 85; text: "■ Stop"; variant: "danger"; enabled: App.progress !== ""; onClicked: coreDeck.cancelTestsFromUi() }
            ActionButton { width: 100; text: "Duplicates"; onClicked: App.confirmRequested("Duplicates", "Remove duplicate servers?", () => coreDeck.removeDuplicateServersFromUi(view.pid)) }
            ActionButton { width: 115; text: "Remove Failed"; onClicked: App.confirmRequested("Failed servers", "Remove only the servers whose test failed? Untested servers are kept.", () => coreDeck.removeTestedInvalidServersFromUi(view.pid)) }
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
