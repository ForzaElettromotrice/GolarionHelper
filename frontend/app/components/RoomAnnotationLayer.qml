pragma ComponentBehavior: Bound
import QtQuick

Canvas {
    id: layer
    required property int plane
    required property var annotations
    required property var draft
    required property real cell
    required property real originX
    required property real originY
    function fontPixels(a) { return Math.max(1, Math.round(cell * a.size)) }
    function textWidth(a) {
        const ctx = getContext("2d")
        ctx.font = fontPixels(a) + "px sans-serif"
        return ctx.measureText(a.text).width
    }
    onAnnotationsChanged: requestPaint()
    onDraftChanged: requestPaint()
    onOriginXChanged: requestPaint()
    onOriginYChanged: requestPaint()
    onCellChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        function paint(a) {
            if (!a || a.layer !== plane || !a.points.length) return
            const x = p => originX + p.x * cell, y = p => originY + p.y * cell
            const first = a.points[0]
            ctx.fillStyle = a.color
            if (a.isText) {
                ctx.font = fontPixels(a) + "px sans-serif"
                ctx.textBaseline = "top"
                ctx.fillText(a.text, x(first), y(first))
                return
            }
            const thickness = Math.max(1, cell * (a.size ?? 0.065))
            ctx.beginPath()
            if (a.points.length === 1) {
                ctx.arc(x(first), y(first), thickness / 2, 0, Math.PI * 2)
                ctx.fill()
                return
            }
            ctx.strokeStyle = a.color; ctx.lineWidth = thickness; ctx.lineJoin = "round"; ctx.lineCap = "round"
            ctx.moveTo(x(first), y(first))
            for (let i = 1; i < a.points.length; ++i) ctx.lineTo(x(a.points[i]), y(a.points[i]))
            ctx.stroke()
        }
        for (const a of annotations) paint(draft?.id && draft.id === a.id ? draft : a)
        if (!draft?.id) paint(draft)
    }
}
