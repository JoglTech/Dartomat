import QtQuick
import Dartomat

// A dartboard drawn on a Canvas. When `interactive`, clicking/tapping a
// segment emits hit(sector, ring) -- that's the manual input for when no
// board is connected; the surround counts as a miss. `markers` shows the
// darts of the current turn (numbered 1-3) at the middle of their segment,
// since only sector/ring are known, not the exact position.
Item {
    id: root

    // [{ sector, ring }] -- ring is a GameController.Ring value
    property var markers: []
    property bool interactive: true

    // distanceMm: how far from the centre that is on a real board (the
    // rings are drawn wider here), for deciding a bull-off.
    signal hit(int sector, int ring, real distanceMm)

    implicitWidth: 320
    implicitHeight: 320

    // Clockwise from the top.
    readonly property var sectorOrder: [20, 1, 18, 4, 13, 6, 10, 15, 2, 17, 3, 19, 7, 16, 8, 11, 14, 9, 12, 5]

    // Radii as fractions of the double ring's outer edge. Treble, double
    // and bull are drawn much wider than on a real board, so they stay
    // hittable with a finger on a phone-sized board.
    readonly property real rInnerBull: 0.075
    readonly property real rOuterBull: 0.16
    readonly property real rTrebleIn: 0.50
    readonly property real rTrebleOut: 0.63
    readonly property real rDoubleIn: 0.86
    readonly property real rDoubleOut: 1.0
    readonly property real rNumbers: 1.18 // outer edge of the number ring

    readonly property real boardRadius: Math.min(width, height) / 2 / rNumbers

    // The zone under the mouse (desktop hover feedback), see zoneAt().
    property var hoverZone: null
    // Briefly highlighted after a click/tap.
    property var flashZone: null

    onMarkersChanged: canvas.requestPaint()
    onHoverZoneChanged: canvas.requestPaint()
    onFlashZoneChanged: canvas.requestPaint()
    onInteractiveChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    // A distance from the centre (as a fraction of the drawn double ring's
    // outer edge) in mm on a real board: piecewise between the ring edges.
    function realDistance(r) {
        const drawn = [0, rInnerBull, rOuterBull, rTrebleIn, rTrebleOut, rDoubleIn, rDoubleOut]
        const real = [0, 6.35, 15.9, 99, 107, 162, 170]
        for (let i = 1; i < drawn.length; ++i) {
            if (r <= drawn[i])
                return real[i - 1] + (r - drawn[i - 1]) / (drawn[i] - drawn[i - 1]) * (real[i] - real[i - 1])
        }
        return 170 * r
    }

    // Maps a point to { sector, ring, index, inner, outer }: index is the
    // position in sectorOrder (-1 for bull/miss), inner/outer the zone's
    // radii as board fractions (for highlighting).
    function zoneAt(x, y) {
        const dx = x - width / 2
        const dy = y - height / 2
        const r = Math.sqrt(dx * dx + dy * dy) / boardRadius

        if (r <= rInnerBull)
            return { sector: 25, ring: GameController.Ring.InnerBull, index: -1, inner: 0, outer: rInnerBull }
        if (r <= rOuterBull)
            return { sector: 25, ring: GameController.Ring.OuterBull, index: -1, inner: rInnerBull, outer: rOuterBull }
        if (r > rDoubleOut)
            return { sector: 0, ring: GameController.Ring.Miss, index: -1, inner: rDoubleOut, outer: rNumbers }

        let degrees = Math.atan2(dy, dx) * 180 / Math.PI + 99 // 0 = left edge of the 20
        degrees = ((degrees % 360) + 360) % 360
        const index = Math.floor(degrees / 18)
        const sector = sectorOrder[index]

        if (r >= rDoubleIn)
            return { sector: sector, ring: GameController.Ring.Double, index: index, inner: rDoubleIn, outer: rDoubleOut }
        if (r >= rTrebleOut)
            return { sector: sector, ring: GameController.Ring.Single, index: index, inner: rTrebleOut, outer: rDoubleIn }
        if (r >= rTrebleIn)
            return { sector: sector, ring: GameController.Ring.Treble, index: index, inner: rTrebleIn, outer: rTrebleOut }
        return { sector: sector, ring: GameController.Ring.Single, index: index, inner: rOuterBull, outer: rTrebleIn }
    }

    // Where to draw a marker for a dart: middle of its segment (outer
    // single area for singles, as that's the bigger one).
    // `slot`/`count`: position among the markers sharing this exact zone,
    // so repeated hits (e.g. T20, T20) sit side by side, not on top.
    function markerPosition(sector, ring, slot, count) {
        const R = boardRadius
        const cx = width / 2
        const cy = height / 2
        const spread = slot - (count - 1) / 2 // -1..1 for three, -0.5/0.5 for two, 0 alone
        if (ring === GameController.Ring.InnerBull)
            return { x: cx + spread * R * 0.08, y: cy }
        let radius
        let angle
        if (ring === GameController.Ring.OuterBull) {
            radius = (rInnerBull + rOuterBull) / 2
            angle = -90 + spread * 60
        } else {
            const index = sectorOrder.indexOf(sector)
            if (index < 0)
                return null
            angle = -90 + index * 18 + spread * 7
            if (ring === GameController.Ring.Double)
                radius = (rDoubleIn + rDoubleOut) / 2
            else if (ring === GameController.Ring.Treble)
                radius = (rTrebleIn + rTrebleOut) / 2
            else
                radius = (rTrebleOut + rDoubleIn) / 2
        }
        const a = angle * Math.PI / 180
        return { x: cx + Math.cos(a) * radius * R, y: cy + Math.sin(a) * radius * R }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        function annulus(ctx, cx, cy, inner, outer, a0, a1) {
            ctx.beginPath()
            ctx.arc(cx, cy, outer, a0, a1, false)
            ctx.arc(cx, cy, inner, a1, a0, true)
            ctx.closePath()
        }

        function highlight(ctx, zone, cx, cy, R, color) {
            if (!zone)
                return
            ctx.fillStyle = color
            if (zone.index < 0) {
                // Bull or miss ring: a full annulus.
                ctx.beginPath()
                ctx.arc(cx, cy, zone.outer * R, 0, 2 * Math.PI, false)
                if (zone.inner > 0)
                    ctx.arc(cx, cy, zone.inner * R, 2 * Math.PI, 0, true)
                ctx.closePath()
            } else {
                const a0 = (-99 + zone.index * 18) * Math.PI / 180
                annulus(ctx, cx, cy, zone.inner * R, zone.outer * R, a0, a0 + 18 * Math.PI / 180)
            }
            ctx.fill()
        }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()

            const cx = width / 2
            const cy = height / 2
            const R = root.boardRadius
            if (R <= 0)
                return

            // Surround with the number ring.
            ctx.fillStyle = Theme.colors.boardSurround
            ctx.beginPath()
            ctx.arc(cx, cy, R * root.rNumbers, 0, 2 * Math.PI)
            ctx.fill()

            const step = 18 * Math.PI / 180
            for (let i = 0; i < 20; ++i) {
                const a0 = (-99 + i * 18) * Math.PI / 180
                const a1 = a0 + step
                const even = i % 2 === 0
                const single = even ? Theme.colors.boardBlack : Theme.colors.boardCream
                const scoring = even ? Theme.colors.boardRed : Theme.colors.boardGreen

                ctx.fillStyle = single
                annulus(ctx, cx, cy, R * root.rOuterBull, R * root.rTrebleIn, a0, a1)
                ctx.fill()
                annulus(ctx, cx, cy, R * root.rTrebleOut, R * root.rDoubleIn, a0, a1)
                ctx.fill()

                ctx.fillStyle = scoring
                annulus(ctx, cx, cy, R * root.rTrebleIn, R * root.rTrebleOut, a0, a1)
                ctx.fill()
                annulus(ctx, cx, cy, R * root.rDoubleIn, R * root.rDoubleOut, a0, a1)
                ctx.fill()
            }

            ctx.fillStyle = Theme.colors.boardGreen
            ctx.beginPath()
            ctx.arc(cx, cy, R * root.rOuterBull, 0, 2 * Math.PI)
            ctx.fill()
            ctx.fillStyle = Theme.colors.boardRed
            ctx.beginPath()
            ctx.arc(cx, cy, R * root.rInnerBull, 0, 2 * Math.PI)
            ctx.fill()

            // Wires.
            ctx.strokeStyle = Theme.colors.boardWire
            ctx.lineWidth = Math.max(1, R * 0.006)
            for (let i = 0; i < 20; ++i) {
                const a = (-99 + i * 18) * Math.PI / 180
                ctx.beginPath()
                ctx.moveTo(cx + Math.cos(a) * R * root.rOuterBull, cy + Math.sin(a) * R * root.rOuterBull)
                ctx.lineTo(cx + Math.cos(a) * R, cy + Math.sin(a) * R)
                ctx.stroke()
            }
            for (const r of [root.rInnerBull, root.rOuterBull, root.rTrebleIn, root.rTrebleOut, root.rDoubleIn, root.rDoubleOut]) {
                ctx.beginPath()
                ctx.arc(cx, cy, R * r, 0, 2 * Math.PI)
                ctx.stroke()
            }

            // Numbers.
            ctx.fillStyle = Theme.colors.boardNumber
            ctx.font = "bold " + Math.round(R * 0.105) + "px \"" + Theme.fonts.family + "\""
            ctx.textAlign = "center"
            ctx.textBaseline = "middle"
            const numberRadius = R * (1 + root.rNumbers) / 2
            for (let i = 0; i < 20; ++i) {
                const a = (-90 + i * 18) * Math.PI / 180
                ctx.fillText(String(root.sectorOrder[i]), cx + Math.cos(a) * numberRadius, cy + Math.sin(a) * numberRadius)
            }

            if (root.interactive) {
                highlight(ctx, root.hoverZone, cx, cy, R, Qt.rgba(1, 1, 1, 0.22))
                highlight(ctx, root.flashZone, cx, cy, R, Qt.rgba(1, 0.85, 0.3, 0.55))
            }

            // Markers for this turn's darts.
            const markerRadius = Math.max(8, R * 0.048)
            ctx.font = "bold " + Math.round(markerRadius * 1.15) + "px \"" + Theme.fonts.family + "\""
            for (let i = 0; i < root.markers.length; ++i) {
                const dart = root.markers[i]
                let slot = 0
                let count = 0
                for (let j = 0; j < root.markers.length; ++j) {
                    if (root.markers[j].sector === dart.sector && root.markers[j].ring === dart.ring) {
                        if (j < i)
                            ++slot
                        ++count
                    }
                }
                const p = root.markerPosition(dart.sector, dart.ring, slot, count)
                if (!p)
                    continue // misses have no place on the board
                ctx.beginPath()
                ctx.arc(p.x, p.y, markerRadius, 0, 2 * Math.PI)
                ctx.fillStyle = "#ffd54f"
                ctx.fill()
                ctx.lineWidth = 2
                ctx.strokeStyle = "#1d1d1d"
                ctx.stroke()
                ctx.fillStyle = "#1d1d1d"
                ctx.fillText(String(i + 1), p.x, p.y + 1)
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.interactive
        hoverEnabled: true
        cursorShape: root.interactive && root.hoverZone ? Qt.PointingHandCursor : Qt.ArrowCursor

        function inBoardArea(x, y) {
            const dx = x - root.width / 2
            const dy = y - root.height / 2
            return Math.sqrt(dx * dx + dy * dy) <= root.boardRadius * root.rNumbers
        }

        onPositionChanged: (mouse) => root.hoverZone = inBoardArea(mouse.x, mouse.y) ? root.zoneAt(mouse.x, mouse.y) : null
        onExited: root.hoverZone = null
        onClicked: (mouse) => {
            if (!inBoardArea(mouse.x, mouse.y))
                return
            const zone = root.zoneAt(mouse.x, mouse.y)
            root.flashZone = zone
            flashTimer.restart()
            const dx = mouse.x - root.width / 2
            const dy = mouse.y - root.height / 2
            root.hit(zone.sector, zone.ring, root.realDistance(Math.sqrt(dx * dx + dy * dy) / root.boardRadius))
        }
    }

    Timer {
        id: flashTimer
        interval: 180
        onTriggered: root.flashZone = null
    }
}
