pragma Singleton
import QtQuick

QtObject {
    // Base theme mode
    property bool dark: true
    // Accent color (can be customized)
    property string accent: "blue" // blue, green, purple, orange, red, teal
    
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
    readonly property color success: "#10b981"
    readonly property color warning: "#f59e0b"
    readonly property color danger: "#ef4444"
    readonly property color xray: "#8b5cf6"
    readonly property color singbox: "#06b6d4"
    
    // Preset themes
    readonly property var presets: [
        { id: "dark-blue", name: "Dark Blue", dark: true, accent: "blue" },
        { id: "dark-green", name: "Dark Green", dark: true, accent: "green" },
        { id: "dark-purple", name: "Dark Purple", dark: true, accent: "purple" },
        { id: "dark-orange", name: "Dark Orange", dark: true, accent: "orange" },
        { id: "dark-red", name: "Dark Red", dark: true, accent: "red" },
        { id: "dark-teal", name: "Dark Teal", dark: true, accent: "teal" },
        { id: "light-blue", name: "Light Blue", dark: false, accent: "blue" },
        { id: "light-green", name: "Light Green", dark: false, accent: "green" },
        { id: "light-purple", name: "Light Purple", dark: false, accent: "purple" },
        { id: "light-orange", name: "Light Orange", dark: false, accent: "orange" },
        { id: "light-red", name: "Light Red", dark: false, accent: "red" },
        { id: "light-teal", name: "Light Teal", dark: false, accent: "teal" }
    ]
    
    function applyPreset(presetId) {
        const p = presets.find(x => x.id === presetId)
        if (p) {
            dark = p.dark
            accent = p.accent
        }
    }
}
