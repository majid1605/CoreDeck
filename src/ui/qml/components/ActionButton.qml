import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Rectangle {
    id: control
    property string text: ""
    property bool iconOnly: false
    property string variant: "secondary"
    property string tooltip: ""
    property color customColor: "transparent"
    function contrastingText(c) { const luminance = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; return luminance > 0.58 ? "#111827" : "#ffffff" }
    signal clicked()
    signal pressAndHold()
    readonly property bool hasTextLabel: !iconOnly && /[A-Za-z0-9\\u00C0-\\uFFFF]/.test(text)
    readonly property int standardTextButtonHeight: 32
    TextMetrics {
        id: minimumLabelMetrics
        font: btnLabel.font
        text: "00000000000000000000"
    }
    implicitWidth: hasTextLabel
        ? Math.max(Math.ceil(btnLabel.implicitWidth), Math.ceil(minimumLabelMetrics.width)) + 4
        : btnLabel.implicitWidth + 24
    Layout.maximumWidth: hasTextLabel ? implicitWidth : 16777215
    implicitHeight: hasTextLabel ? standardTextButtonHeight : 30
    height: hasTextLabel ? standardTextButtonHeight : implicitHeight
    radius: 6

    color: {
        if (customColor.a > 0) return btnMouse.containsMouse ? Qt.darker(customColor, 1.12) : customColor
        if (btnMouse.containsMouse) {
            if (variant === "primary") return Theme.primaryHover;
            if (variant === "success") return Qt.rgba(16/255, 185/255, 129/255, 0.25);
            if (variant === "danger") return Qt.rgba(239/255, 68/255, 68/255, 0.25);
            return Theme.bgHover;
        }
        if (variant === "primary") return Theme.primary;
        if (variant === "success") return Qt.rgba(16/255, 185/255, 129/255, 0.15);
        if (variant === "danger") return Qt.rgba(239/255, 68/255, 68/255, 0.15);
        return Theme.bgElevated;
    }
    border.width: customColor.a > 0 ? 1 : (variant === "primary" ? 0 : 1)
    border.color: {
        if (customColor.a > 0) return Qt.darker(customColor, 1.2)
        if (variant === "success") return Qt.rgba(16/255, 185/255, 129/255, 0.3);
        if (variant === "danger") return Qt.rgba(239/255, 68/255, 68/255, 0.3);
        return Theme.border;
    }

    Text {
        id: btnLabel
        anchors.centerIn: parent
        text: parent.text
        font.pixelSize: 12
        font.weight: Font.Medium
        color: {
            if (customColor.a > 0) return control.contrastingText(customColor)
            if (variant === "primary") return "#ffffff";
            if (variant === "success") return Theme.success;
            if (variant === "danger") return Theme.danger;
            return Theme.textMain;
        }
    }

    MouseArea {
        id: btnMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: parent.clicked()
        onPressAndHold: parent.pressAndHold()
    }

    ToolTip {
        text: control.tooltip
        visible: control.tooltip !== "" && btnMouse.containsMouse
        delay: 500
    }
}
