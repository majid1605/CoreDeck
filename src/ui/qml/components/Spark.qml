import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CoreDeck

Canvas {
    property var points: []
    property color line: Theme.primary
    property real peak: 0
    onPointsChanged: requestPaint()
    onPaint: {
        const c = getContext("2d"); c.reset()
        if (points.length < 2) return
        peak = Math.max(0.1, ...points)
        c.strokeStyle = line; c.lineWidth = 2; c.beginPath()
        points.forEach((v, i) => { const x = i * width / 59, y = height - 2 - (height - 4) * v / peak; i ? c.lineTo(x, y) : c.moveTo(x, y) })
        c.stroke()
    }
}
