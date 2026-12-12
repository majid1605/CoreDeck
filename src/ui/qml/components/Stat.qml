import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Card {
    property string label
    property string value
    property string note
    property var series: null
    property color tint: Theme.primary
    Layout.preferredWidth: 100
    Layout.fillHeight: true
    Text { text: label; color: Theme.textMuted }
    Text { text: value; color: Theme.textMain; font.pixelSize: 24; font.bold: true; font.family: "monospace" }
    Text { visible: note !== ""; text: note; color: Theme.textDim }
    Spark { visible: series !== null; points: series || []; line: tint; Layout.fillWidth: true; Layout.preferredHeight: 28 }
}
