pragma Singleton
import QtQuick

QtObject {
    // Base theme mode
    property bool dark: true
    // Accent color (can be customized)
    property string accent: "purple" // blue, green, purple, orange, red, teal
    
    // Accent color palette
    readonly property var accents: {
        "blue": { primary: "#3b82f6", hover: "#2563eb", glow: "#3b82f640" },
        "green": { primary: "#10b981", hover: "#059669", glow: "#10b98140" },
        "purple": { primary: "#8b5cf6", hover: "#7c3aed", glow: "#8b5cf640" },
        "orange": { primary: "#f97316", hover: "#ea580c", glow: "#f9731640" },
        "red": { primary: "#ef4444", hover: "#dc2626", glow: "#ef444440" },
        "teal": { primary: "#14b8a6", hover: "#0d9488", glow: "#14b8a640" }
    }
    
    // Computed accent colors
    readonly property var activeAccent: accents[accent] || accents.blue
    readonly property color primary: activeAccent.primary
    readonly property color primaryHover: activeAccent.hover
    readonly property color primaryGlow: activeAccent.glow
    
    // Semantic colors (adapt to dark/light)
    readonly property color bgCanvas: dark ? "#090d18" : "#f4f6fa"
    readonly property color bgSurface: dark ? "#171d30" : "#ffffff"
    readonly property color bgElevated: dark ? "#202a43" : "#eef1f6"
    readonly property color bgHover: dark ? "#29334f" : "#e2e8f2"
    readonly property color bgMenuBar: dark ? "#0b1020" : "#e9edf4"
    readonly property color bgConsole: dark ? "#090a0d" : "#ffffff"
    readonly property color border: dark ? "#303b56" : "#d3d9e4"
    readonly property color textMain: dark ? "#f4f5ff" : "#161b26"
    readonly property color textMuted: dark ? "#a7aec5" : "#4b5568"
    readonly property color textDim: dark ? "#737d9b" : "#8a93a5"
    readonly property color success: "#10b981"
    readonly property color warning: "#f59e0b"
    readonly property color danger: "#ef4444"
    readonly property color xray: "#8b5cf6"
    readonly property color singbox: "#06b6d4"
    
    // Preset themes
    readonly property var presets: [
        { id: "dark-blue", name: qsTr("Dark Blue"), dark: true, accent: "blue" },
        { id: "dark-green", name: qsTr("Dark Green"), dark: true, accent: "green" },
        { id: "dark-purple", name: qsTr("Dark Purple"), dark: true, accent: "purple" },
        { id: "dark-orange", name: qsTr("Dark Orange"), dark: true, accent: "orange" },
        { id: "dark-red", name: qsTr("Dark Red"), dark: true, accent: "red" },
        { id: "dark-teal", name: qsTr("Dark Teal"), dark: true, accent: "teal" },
        { id: "light-blue", name: qsTr("Light Blue"), dark: false, accent: "blue" },
        { id: "light-green", name: qsTr("Light Green"), dark: false, accent: "green" },
        { id: "light-purple", name: qsTr("Light Purple"), dark: false, accent: "purple" },
        { id: "light-orange", name: qsTr("Light Orange"), dark: false, accent: "orange" },
        { id: "light-red", name: qsTr("Light Red"), dark: false, accent: "red" },
        { id: "light-teal", name: qsTr("Light Teal"), dark: false, accent: "teal" }
    ]
    
    function applyPreset(presetId) {
        const p = presets.find(x => x.id === presetId)
        if (p) {
            dark = p.dark
            accent = p.accent
        }
    }
}
