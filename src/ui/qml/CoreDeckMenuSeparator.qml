import QtQuick

Rectangle {
    implicitHeight: 1
    height: 1
    width: parent ? parent.width : 224
    color: parent && parent.menuBorder ? parent.menuBorder : "#2A313C"
    opacity: 0.72
}
