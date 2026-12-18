import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Popup {
    id: dlg
    property bool rtl: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 400
    modal: true
    focus: true
    padding: 18

    background: Rectangle { color: Theme.bgSurface; border.color: Theme.border; radius: 10 }

    property string heading: ""
    property string body: ""
    property var action: null
    property string variant: "danger"  // danger, warning, primary

    function show(title, text, fn, v) {
        heading = title
        body = text
        action = fn || null
        variant = v || "danger"
        open()
    }

    ColumnLayout {
        LayoutMirroring.enabled: dlg.rtl
        LayoutMirroring.childrenInherit: true
        width: parent.width
        spacing: 12

        Label {
            text: dlg.heading
            font.bold: true
            font.pixelSize: 15
            color: variant === "danger" ? Theme.danger : (variant === "warning" ? Theme.warning : Theme.primary)
        }

        Label {
            text: dlg.body
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMain
        }

        ColumnLayout {
            Item { Layout.fillWidth: true }
            ActionButton {
                text: "Cancel"
                onClicked: dlg.close()
            }
            ActionButton {
                text: "Confirm"
                variant: dlg.variant
                onClicked: {
                    if (action) action()
                    dlg.close()
                }
            }
        }
    }
}