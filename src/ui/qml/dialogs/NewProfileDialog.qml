import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 440
    modal: true
    focus: true
    padding: 18
    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }
    onOpened: { nameField.text = ""; urlField.text = "" }

    ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        width: parent.width
        spacing: 12
        Label { text: "New Profile"; font.bold: true; font.pixelSize: 15 }
        TextField { id: nameField; Layout.fillWidth: true; placeholderText: "Profile name" }
        TextField { id: urlField; Layout.fillWidth: true; placeholderText: "Subscription URL (optional)" }
        ColumnLayout {
            Item { Layout.fillWidth: true }
            ActionButton { text: "Cancel"; onClicked: dlg.close() }
            ActionButton {
                text: "Create"; variant: "primary"
                onClicked: {
                    const created = App.createNewProfile(nameField.text, urlField.text)
                    if (created) dlg.close()
                }
            }
        }
    }
}
