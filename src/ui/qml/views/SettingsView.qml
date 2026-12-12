import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    id: view
    visible: App.activeView === "settings"
    spacing: 12
    // key, label, default, type (b = switch, t = number or text)
    readonly property var items: [["closeToTray","Close button keeps CoreDeck in the tray","1","b"],["startMinimized","Start hidden in the tray","0","b"],["confirmExit","Confirm before exit","1","b"],["tcpParallel","Parallel TCP tests (1-256)","64","t"],["tcpTimeoutMs","TCP test timeout (ms)","3000","t"],["defaultDns","DNS for new instances","1.1.1.1, 8.8.8.8","t"],["ipCheckMinutes","Exit IP check interval (minutes)","5","t"],["apiUrl","IP API URL ({key} is replaced by the key)","https://ipinfo.io/json?token={key}","t"],["apiKey","IP API key","","t"],["apiHeader","API key header (optional, e.g. Authorization)","","t"],["lanDirect","New instances: LAN direct","1","b"],["irDirect","New instances: .ir domains direct","0","b"]]
    property var draft: ({})
    function load() { const d = {}; for (const i of items) d[i[0]] = fileReader.value(i[0], i[2]); draft = d }
    onVisibleChanged: if (visible) load()

    Text { text: "Settings"; color: Theme.textMain; font.pixelSize: 22; font.bold: true }
    Card {
        Repeater {
            model: view.items
            delegate: RowLayout {
                required property var modelData
                Label { text: modelData[1]; Layout.fillWidth: true }
                Switch { visible: modelData[3] === "b"; checked: view.draft[modelData[0]] === "1"; onToggled: view.draft[modelData[0]] = checked ? "1" : "0" }
                TextField { visible: modelData[3] === "t"; Layout.preferredWidth: 220; text: view.draft[modelData[0]] || ""; onTextEdited: view.draft[modelData[0]] = text }
            }
        }
    }
    RowLayout {
        ActionButton { text: "Fetch IP details with API"; onClicked: App.checkWithApi(App.getActiveInstance().id) }
        ActionButton { text: "Backup Data"; onClicked: coreDeck.backupDataFromUi() }
        ActionButton { text: "Restore Data"; onClicked: coreDeck.restoreDataFromUi() }
        Item { Layout.fillWidth: true }
        ActionButton { text: "Cancel"; onClicked: view.load() }
        ActionButton { text: "Apply"; variant: "primary"; onClicked: { for (const i of view.items) fileReader.setValue(i[0], view.draft[i[0]]); view.load() } }
    }
}
