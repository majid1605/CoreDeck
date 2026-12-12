pragma Singleton
import QtQuick

QtObject {
    property bool dark: true
    readonly property color bgCanvas: dark ? "#0f1115" : "#f4f6fa"
    readonly property color bgSurface: dark ? "#161920" : "#ffffff"
    readonly property color bgElevated: dark ? "#1e222b" : "#eef1f6"
    readonly property color bgHover: dark ? "#252a35" : "#e2e8f2"
    readonly property color bgMenuBar: dark ? "#0b0d10" : "#e9edf4"
    readonly property color bgConsole: dark ? "#090a0d" : "#ffffff"
    readonly property color border: dark ? "#2a303c" : "#d3d9e4"
    readonly property color textMain: dark ? "#f1f5f9" : "#161b26"
    readonly property color textMuted: dark ? "#94a3b8" : "#4b5568"
    readonly property color textDim: dark ? "#64748b" : "#8a93a5"
    readonly property color primary: "#3b82f6"
    readonly property color primaryHover: "#2563eb"
    readonly property color success: "#10b981"
    readonly property color warning: "#f59e0b"
    readonly property color danger: "#ef4444"
    readonly property color xray: "#8b5cf6"
    readonly property color singbox: "#06b6d4"
}
