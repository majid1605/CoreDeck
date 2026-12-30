import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: newInstancePopup
    property bool rtl: false
    property bool creating: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 420
    modal: true
    focus: true
    padding: 18

    background: Rectangle {
        color: Theme.bgSurface
        border.color: Theme.border
        border.width: 1
        radius: 10
    }

    onOpened: {
        creating = false
        newInstNameField.text = "";
        newInstPortField.text = "";
        newInstCoreCombo.currentIndex = 0;
        newInstProfCombo.profileOptions = App.getProfileKeys().map(id => ({ id: id, name: App.profilesData[id] ? App.profilesData[id].name : id }));
        newInstProfCombo.currentIndex = newInstProfCombo.profileOptions.length > 0 ? 0 : -1;
        newInstServerCombo.currentValue = "";
    }

    ColumnLayout {
        LayoutMirroring.enabled: newInstancePopup.rtl
        LayoutMirroring.childrenInherit: true
        width: parent.width
        spacing: 14

        Text { text: "Create New Independent Instance"; font.pixelSize: 15; font.bold: true; color: Theme.textMain }

        ColumnLayout {
            Layout.fillWidth: true; spacing: 6
            Text { text: "Instance Name"; font.pixelSize: 12; color: Theme.textMuted }
            TextField {
                id: newInstNameField
                Layout.fillWidth: true
                placeholderText: "e.g., Gaming or Browser-Work"
                color: Theme.textMain
                placeholderTextColor: Theme.textDim
                background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true; spacing: 6
            Text { text: "Proxy Core Engine"; font.pixelSize: 12; color: Theme.textMuted }
            ComboBox {
                id: newInstCoreCombo
                Layout.fillWidth: true
                model: ["Xray", "sing-box", "Concord"]
                onActivated: {
                    if (currentText === "Concord") {
                        newInstProfCombo.currentIndex = -1
                        newInstServerCombo.currentValue = ""
                    } else if (newInstProfCombo.currentIndex < 0 && newInstProfCombo.profileOptions.length > 0) {
                        newInstProfCombo.currentIndex = 0
                    }
                }
                contentItem: Text { text: newInstCoreCombo.currentText; font.pixelSize: 12; color: Theme.textMain; verticalAlignment: Text.AlignVCenter; leftPadding: 10 }
                background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true; spacing: 6
            Text { text: "Local SOCKS5 Port (leave empty for automatic allocation)"; font.pixelSize: 12; color: Theme.textMuted }
            TextField {
                id: newInstPortField
                Layout.fillWidth: true
                text: "10820"
                color: Theme.textMain
                background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
            }
        }

        ColumnLayout {
                        Layout.fillWidth: true; spacing: 6
            Text { text: "Assigned Profile Workspace"; font.pixelSize: 12; color: Theme.textMuted }
            ComboBox {
                id: newInstProfCombo
                Layout.fillWidth: true
                property var profileOptions: App.getProfileKeys().map(id => ({ id: id, name: App.profilesData[id] ? App.profilesData[id].name : id }))
                readonly property string selectedProfileId: currentIndex >= 0 && currentIndex < profileOptions.length ? profileOptions[currentIndex].id : ""
                model: profileOptions
                textRole: "name"
                delegate: ItemDelegate { required property var modelData; width: newInstProfCombo.width; text: modelData.name }
                onActivated: newInstServerCombo.currentValue = ""
                contentItem: Text { text: newInstProfCombo.currentText; font.pixelSize: 12; color: Theme.textMain; verticalAlignment: Text.AlignVCenter; leftPadding: 10 }
                background: Rectangle { color: Theme.bgCanvas; border.color: Theme.border; radius: 6 }
            }
        }

            Label { text: "Server (from the selected profile)"; color: Theme.textMuted }
            ActionButton {
                                id: newInstServerCombo
                property string currentValue: ""
                property var picked: App.profilesData[newInstProfCombo.selectedProfileId] ? App.profilesData[newInstProfCombo.selectedProfileId].servers.find(s => s.id === currentValue) : null
                Layout.fillWidth: true
                enabled: newInstCoreCombo.currentText !== "Concord"
                text: newInstCoreCombo.currentText === "Concord" ? qsTr("Import a Clash YAML profile after creating this Instance") : (picked ? App.serverSummary(picked) : "Choose a server…")
                onClicked: newInstPicker.open()
                ServerPicker {
                    rtl: newInstancePopup.rtl
                    id: newInstPicker
                    servers: App.profilesData[newInstProfCombo.selectedProfileId] ? App.profilesData[newInstProfCombo.selectedProfileId].servers : []
                    selectedId: newInstServerCombo.currentValue
                    onPicked: id => newInstServerCombo.currentValue = id
                }
            }

        CheckBox {
            id: newInstWarpCheck
            Layout.fillWidth: true
            enabled: newInstCoreCombo.currentText === "sing-box"
            checked: false
            text: qsTr("Route all traffic through Cloudflare WARP")
            contentItem: Text {
                text: newInstWarpCheck.text
                font.pixelSize: 12
                color: Theme.textMain
                verticalAlignment: Text.AlignVCenter
                leftPadding: newInstWarpCheck.indicator ? newInstWarpCheck.indicator.width + 6 : 0
            }
        }
        Text {
            Layout.fillWidth: true
            visible: newInstCoreCombo.currentText !== "sing-box"
            text: qsTr("Cloudflare WARP needs the sing-box core and a verified sing-box-lx runtime.")
            font.pixelSize: 10
            color: Theme.textDim
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: 6
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; variant: "secondary"; onClicked: newInstancePopup.close() }
            ActionButton {
                text: creating ? "Creating…" : "Create Instance"
                variant: "primary"
                enabled: !creating
                onClicked: {
                    if (creating) return
                    creating = true
                    const rawPort = newInstPortField.text.trim()
                    const requestedPort = rawPort.length ? Number(rawPort) : 0
                    if (rawPort.length && (!Number.isInteger(requestedPort) || requestedPort < 1 || requestedPort > 45535)) {
                        creating = false
                        App.infoRequested("Create Instance", "Enter a valid SOCKS port between 1 and 45535, or leave it empty for automatic allocation.")
                        return
                    }
                    if (!newInstNameField.text.trim().length) {
                        creating = false
                        App.infoRequested("Create Instance", "Enter an Instance name.")
                        return
                    }
                    try {
                        const created = App.createInstance(newInstNameField.text.trim(), newInstCoreCombo.currentText,
                            requestedPort, newInstProfCombo.selectedProfileId,
                            newInstServerCombo.currentValue || "")
                        if (created) {
                            if (newInstWarpCheck.checked && newInstCoreCombo.currentText === "sing-box")
                                App.setInstanceWarp(App.getActiveInstance().id, true)
                            newInstancePopup.close()
                        } else creating = false
                    } catch (error) {
                        creating = false
                        console.error("[InstanceCreate] dialog handler failed:", error)
                        App.infoRequested("Instance creation failed", String(error))
                    }
                }
            }
        }
    }
}
