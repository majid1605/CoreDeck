import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    default property alias content: body.data
    property string title: ""
    property string helpText: ""
    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + 32
    color: Theme.bgSurface
    border.color: Theme.border
    radius: 10
    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            visible: title !== "" || helpText !== ""
            Text { text: title; visible: title !== ""; color: Theme.textMain; font.bold: true; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.Wrap }
            HelpHint { visible: helpText.length > 0; description: helpText }
        }
    }
}
