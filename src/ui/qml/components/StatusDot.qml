import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: control
    property bool running: false
    width: 8
    height: 8
    radius: 4
    color: running ? Theme.success : Theme.textDim
}
