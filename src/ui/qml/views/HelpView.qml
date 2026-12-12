import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    visible: App.activeView === "help"
    spacing: 10
    Label { text: "Documentation"; font.pixelSize: 16; font.bold: true }
    Repeater {
        model: [
            ["Instances", "Each instance runs its own core with its own SOCKS and HTTP ports."],
            ["Subscription profiles", "Paste a subscription link; servers are refreshed from it."],
            ["Manual profiles", "Add servers by hand, from the clipboard (Ctrl+V) or from a text file of share links."],
            ["Shortcuts", "Ctrl+N new instance • Ctrl+V import • F5 test latency • F11 full screen"]
        ]
        delegate: ColumnLayout {
            required property var modelData
            Label { text: modelData[0]; font.bold: true; color: Theme.primary }
            Label { text: modelData[1]; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }
}
