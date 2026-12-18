import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

ColumnLayout {
    visible: App.activeView === "help"
    spacing: 16

    Label { text: "Documentation & Shortcuts"; font.pixelSize: 18; font.bold: true; color: Theme.textMain }

    Card {
        title: "Concepts"
        ColumnLayout {
            spacing: 12
            Repeater {
                model: [
                    ["Instances", "Each instance runs its own core (Xray or sing-box) with independent SOCKS/HTTP ports and routing."],
                    ["Profiles", "A profile owns servers and subscriptions. Multiple instances can share one profile."],
                    ["Servers", "Can be manual (added by hand) or from subscriptions. Can be chained into Proxy Chains."],
                    ["Chains", "Ordered list of servers. Traffic flows through each hop sequentially."],
                    ["Subscriptions", "Remote server lists that auto-refresh. Server IDs are preserved when unchanged."],
                    ["Traffic Stats", "Xray uses /debug/vars; sing-box uses Clash API. Both show real-time up/down speeds."],
                    ["CPU/Memory", "Per-instance CPU% and RSS memory shown in Statistics view (updates every 3s)."]
                ]
                delegate: ColumnLayout {
                    required property var modelData
                    Label { text: modelData[0]; font.bold: true; color: Theme.primary }
                    Label { text: modelData[1]; Layout.fillWidth: true; wrapMode: Text.Wrap }
                }
            }
        }
    }

    Card {
        title: "Keyboard Shortcuts"
        ColumnLayout {
            spacing: 8
            Repeater {
                model: {
                    App.revision
                    return [
                        [fileReader.value("shortcutNewInstance", "Ctrl+N"), qsTr("New Instance")],
                        [fileReader.value("shortcutNewProfile", "Ctrl+Shift+N"), qsTr("New Profile")],
                        [fileReader.value("shortcutImportClipboard", "Ctrl+V"), qsTr("Import servers from clipboard")],
                        [fileReader.value("shortcutSettings", "Ctrl+S"), qsTr("Open Settings")],
                        [fileReader.value("shortcutSearch", "Ctrl+F"), qsTr("Focus Dashboard search")],
                        [fileReader.value("shortcutPingAll", "F5"), qsTr("Test all server latencies")],
                        [fileReader.value("shortcutFullscreen", "F11"), qsTr("Toggle fullscreen")],
                        [fileReader.value("shortcutStopAll", "Ctrl+Shift+S"), qsTr("Stop All instances")],
                        [fileReader.value("shortcutRefreshSubscriptions", "Ctrl+Shift+R"), qsTr("Refresh all subscriptions for active profile")],
                        [fileReader.value("shortcutCloseDialogs", "Escape"), qsTr("Close all dialogs")]
                    ]
                }
                delegate: RowLayout {
                    required property var modelData
                    Text { text: modelData[0]; font.family: "monospace"; color: Theme.textMuted; Layout.preferredWidth: 140 }
                    Text { text: modelData[1]; color: Theme.textMain }
                }
            }
        }
    }

    Card {
        title: "Mouse Actions"
        ColumnLayout {
            spacing: 8
            Repeater {
                model: [
                    ["Double-click instance", "Open instance settings"],
                    ["Click sidebar instance", "Select & switch to Instances view"],
                    ["Drag server row", "Reorder servers (sortOrder)"],
                    ["Right-click server", "Context menu: edit, delete, pin, test"],
                    ["Click chain badge", "Open chain editor"]
                ]
                delegate: RowLayout {
                    required property var modelData
                    Text { text: modelData[0]; font.family: "monospace"; color: Theme.textMuted; Layout.preferredWidth: 160 }
                    Text { text: modelData[1]; color: Theme.textMain }
                }
            }
        }
    }

    Card {
        title: "Troubleshooting"
        ColumnLayout {
            spacing: 8
            Repeater {
                model: [
                    ["Instance won't start", "Check Core binary exists (Cores view), ports free, profile/server selected."],
                    ["No traffic stats", "For Xray: ensure instance has outbound. For sing-box: Clash API auto-enabled."],
                    ["Subscription refresh fails", "Check URL reachable, payload decodes (base64/URL-safe)."],
                    ["TCP test times out", "Increase timeout in Settings; some protocols need tunnel test."],
                    ["High CPU/memory", "Check instance logs; reduce parallel tests; check for config loops."]
                ]
                delegate: ColumnLayout {
                    required property var modelData
                    Label { text: modelData[0]; font.bold: true; color: Theme.warning }
                    Label { text: modelData[1]; Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted }
                }
            }
        }
    }
}