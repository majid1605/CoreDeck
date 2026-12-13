import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

RowLayout {
    id: view
    visible: App.activeView === "profiles"
    spacing: 14
    readonly property var keys: App.getProfileKeys()
    readonly property string pid: App.profilesData[App.openProfileId] ? App.openProfileId : (keys[0] || "")
    readonly property var prof: pid ? App.profilesData[pid] : null
    property int tab: 1
    readonly property var all: visible && prof ? prof.servers : []
    readonly property var lists: [all.filter(s => s.favorite), all.filter(s => !s.favorite && !s.subId), all.filter(s => !s.favorite && s.subId)]
    readonly property var subs: { App.revision; return visible && pid ? coreDeck.getProfileSubscriptions(pid) : [] }
    function users(id) { return App.instancesData.filter(i => i.profileId === id).length }

    ColumnLayout {
        Layout.alignment: Qt.AlignTop
        Layout.preferredWidth: 230
        Layout.maximumWidth: 230
        spacing: 8
        ActionButton { text: "+ Create Profile"; variant: "primary"; Layout.fillWidth: true; onClicked: App.newProfileRequested() }
        Repeater {
            model: view.keys
            delegate: Rectangle {
                required property string modelData
                readonly property var p: App.profilesData[modelData]
                Layout.fillWidth: true
                implicitHeight: 66
                radius: 10
                color: modelData === view.pid ? Theme.bgHover : Theme.bgSurface
                border.color: modelData === view.pid ? Theme.primary : Theme.border
                Column {
                    anchors.fill: parent; anchors.margins: 12; spacing: 6
                    Text { text: p ? p.name : ""; color: Theme.textMain; font.bold: true; width: parent.width; elide: Text.ElideRight }
                    Text { text: p ? p.count + " servers · " + view.users(modelData) + " instances" : ""; color: Theme.textMuted; font.pixelSize: 12 }
                }
                MouseArea { anchors.fill: parent; onClicked: { App.openProfileId = modelData; App.selectedProfileManageId = modelData } }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        visible: !!view.prof
        spacing: 10
        Card {
            RowLayout {
                TextField { id: rename; Layout.fillWidth: true; text: view.prof ? view.prof.name : "" }
                ActionButton { text: "Rename"; onClicked: { coreDeck.renameProfileFromUi(view.pid, rename.text.trim()); App.revision++ } }
                ActionButton { text: "Use in Active Instance"; onClicked: App.changeInstanceProfile(view.pid) }
                ActionButton { text: "Delete"; variant: "danger"; onClicked: App.confirmRequested("Delete Profile", "Delete \"" + view.prof.name + "\"?", () => App.deleteProfile(view.pid)) }
            }
        }
        RowLayout {
            Repeater {
                model: ["★ Favorites", "Manual", "Subscriptions"]
                delegate: ActionButton { required property string modelData; required property int index; text: modelData + "  " + view.lists[index].length; variant: view.tab === index ? "primary" : "secondary"; onClicked: view.tab = index }
            }
        }
        RowLayout {
            visible: view.tab !== 2
            ActionButton { text: "+ Add Server"; onClicked: { App.targetProfileId = view.pid; App.favoriteNext = view.tab === 0; App.newServerRequested() } }
            ActionButton { visible: view.tab === 1; text: "From Clipboard"; onClicked: App.clipboardRequested(view.pid) }
            ActionButton { visible: view.tab === 1; text: "From File"; onClicked: App.fileRequested(view.pid) }
            ActionButton { text: "+ Chain"; onClicked: App.chainEditRequested(view.pid, "") }
        }
        Card {
            visible: view.tab === 2
            title: "Subscriptions"
            Repeater {
                model: view.subs
                delegate: RowLayout {
                    id: sub
                    required property var modelData
                    TextField { id: sname; Layout.preferredWidth: 130; text: sub.modelData.name }
                    TextField { id: surl; Layout.fillWidth: true; text: sub.modelData.url }
                    ComboBox { id: hours; Layout.preferredWidth: 90; model: [1, 6, 12, 24]; displayText: currentValue + "h"; currentIndex: Math.max(0, model.indexOf(sub.modelData.refreshInterval / 60)) }
                    ActionButton { text: "Apply"; onClicked: { coreDeck.updateSubscriptionFromUi(view.pid, sub.modelData.id, sname.text, surl.text, hours.currentValue * 60); App.revision++ } }
                    ActionButton { text: "↻"; variant: "primary"; onClicked: coreDeck.refreshSubscriptionFromUi(view.pid, sub.modelData.id) }
                    ActionButton { text: "✕"; variant: "danger"; onClicked: App.confirmRequested("Subscription", "Remove this subscription?", () => coreDeck.removeSubscriptionFromUi(view.pid, sub.modelData.id)) }
                }
            }
            RowLayout {
                TextField { id: newUrl; Layout.fillWidth: true; placeholderText: "New subscription URL" }
                ActionButton { text: "+ Add Subscription"; onClicked: if (newUrl.text.trim()) { coreDeck.addSubscriptionFromUi(view.pid, "Subscription " + (view.subs.length + 1), newUrl.text.trim(), 360); newUrl.text = ""; App.revision++ } }
            }
        }
        RowLayout {
            TextField { id: filter; Layout.fillWidth: true; placeholderText: "Filter name, IP, protocol…" }
            Text { text: App.progress; color: Theme.warning }
            ActionButton { text: "Ping All"; variant: "success"; onClicked: coreDeck.testAllServerLatenciesFromUi(view.pid) }
            ActionButton { text: "Real All"; onClicked: coreDeck.testAllServerTunnelsFromUi(view.pid) }
            ActionButton { text: "■ Stop"; variant: "danger"; enabled: App.progress !== ""; onClicked: coreDeck.cancelTestsFromUi() }
            ActionButton { text: "Duplicates"; onClicked: App.confirmRequested("Duplicates", "Remove duplicate servers?", () => coreDeck.removeDuplicateServersFromUi(view.pid)) }
            ActionButton { text: "Remove Failed"; onClicked: App.confirmRequested("Failed servers", "Remove only the servers whose test failed? Untested servers are kept.", () => coreDeck.removeTestedInvalidServersFromUi(view.pid)) }
        }
        ServerTableCard {
            profileKey: view.pid
            selectedServerId: App.getActiveInstance().activeServerId
            serversList: view.lists[view.tab].filter(s => {
                const local = (s.name + s.proto + s.addr).toLowerCase().indexOf(filter.text.toLowerCase()) >= 0
                const global = !App.globalSearchText || (s.name + s.proto + s.addr).toLowerCase().indexOf(App.globalSearchText.toLowerCase()) >= 0
                return local && global
            })
        }
    }
}
