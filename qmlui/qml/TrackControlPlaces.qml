/*
  Q Light Controller Plus
  TrackControlPlaces.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713 (Tobias 12-25: "Alt godkendt", the mockup of r22 approved as drawn): CONTROL's second page, PLACES. The same card, the same
// seven rows as page 1 (TrackControlCard.qml): the surface at the left, under it the seven colours that can be poured, LIFT, the
// four places as pads, AGAIN, and CROWD, ROOF and FLIP.
//
// The surface is the room (TrackControlRoom.qml). What he does on it STAYS, and how it ends decides what it is: let go in the stroke and
// the heads run his line (DRAW); stand still for two beats and the place is kept as a dot with a number (SPOTS); a tap on a dot
// and the light goes there. The gesture is worked out here, the light and all that lasts is the engine's (r23/CONTRACT.md).
import QtQuick

Rectangle
{
    id: two
    objectName: "controlPlacesCard"
    property var host: null                     // TrackControlCard: the grid, the clock, the state, the way fingers are taken away
    readonly property var page: host.page
    readonly property var engine: host.engine
    readonly property bool live: visible && host.live
    readonly property real beatMs: host.beatMs
    color: page.cCard
    radius: Math.round(14 * host.ks)

    // ---------------------------------------------------------------- WHERE EVERYTHING STANDS: the room, the strip, DARK, the block and AGAIN as on every
    // page (TrackControlCard.qml); this page's own: LEFT and RIGHT as high as the block, BACK over DJ between them, as in the room; over
    // AGAIN the colours in two rows and CROWD, ROOF, FLIP
    readonly property int inkRows: 2
    readonly property rect atInks: Qt.rect(host.atOwn.x, host.atOwn.y, host.atOwn.width, 2 * host.inkH + host.cg)
    readonly property rect atStands: Qt.rect(host.atOwn.x, atInks.y + atInks.height + host.g, host.atOwn.width, host.standH)
    function atPlace(which)
    {
        var b = host.atBlock, side = Math.round(0.32 * (b.width - 2 * host.cg)), half = (b.height - host.g) / 2
        if (which === "left") return Qt.rect(b.x, b.y, side, b.height)
        if (which === "right") return Qt.rect(b.x + b.width - side, b.y, side, b.height)
        return Qt.rect(b.x + side + host.cg, which === "dj" ? b.y + half + host.g : b.y, b.width - 2 * (side + host.cg), half)
    }
    function atStand(i) { return host.beside(atStands, i, 3, host.cg) }
    // (within atInks) the i'th of n
    function atInk(i, n)
    {
        var columns = Math.max(2, Math.ceil(n / inkRows))
        return host.beside(Qt.rect(0, Math.floor(i / columns) * (host.inkH + host.cg), atInks.width, host.inkH), i % columns, columns, host.cg)
    }

    // the moving heads are there and on: without them no light can go to a finger, stand over people or be lifted
    readonly property bool heads: host.plays && host.typesOn.indexOf("heads") >= 0
    readonly property bool bars: host.plays && host.typesOn.indexOf("bars") >= 0

    // ---------------------------------------------------------------- what stands on the surface, from the engine
    readonly property var spots: host.two ? engine.controlSpots : []
    readonly property var figure: host.two ? engine.controlFigure : ({})
    readonly property bool runs: figure.points !== undefined
    property double fullAt: 0                   // there are six already: they blink
    property int freshSpot: 0                   // the one that was kept last, white for a moment
    property double freshAt: 0

    // ... what moves by itself: taken as it comes, drawn by the page's one clock
    property real figureAt: 0
    property double figureSaid: 0
    property real liftAt: 0
    property var pours: []                      // the colours on their way: { x, y, reach, c, t, ms }
    function read()
    {
        figureAt = engine.controlFigurePos
        figureSaid = Date.now()
        liftAt = engine.controlLiftAt
    }
    onLiveChanged:
    {
        pours = []; floor.marks.pours = []
        if (!live) return
        read()
        // poured before this page was up (on the phone, on his controller): it is through on the 1
        var l = engine.controlPours, now = Date.now()
        for (var i = 0; i < l.length; i++)
            if (l[i].at < 1)
            {
                var rest = Math.max(1, 4 - Math.max(0, page.beatInBar)) * beatMs, ms = rest / (1 - l[i].at)
                pours.push({ x: l[i].x, y: l[i].y, reach: l[i].reach, c: inkOf(l[i].colour), t: now - ms * l[i].at, ms: ms })
            }
        host.wake(200)
    }
    Connections
    {
        target: two.host.two ? two.engine : null
        ignoreUnknownSignals: true
        function onControlMoved() { if (two.live) { two.read(); if (two.runs || two.liftAt > 0) two.host.wake(160) } }
        function onControlSpotsFull() { two.full() }
        function onControlPoured(colour, x, y, reach, ms)
        {
            if (!two.live) return
            two.pours.push({ x: x, y: y, reach: reach, c: two.inkOf(colour), t: Date.now(), ms: Math.max(60, ms) })
            two.host.wake(ms + 1.2 * two.beatMs)
        }
    }
    // ("" = the room's own colours run back)
    function inkOf(colour) { return page.swatch(colour !== "" ? colour : engine.controlHue !== undefined ? engine.controlHue : engine.currentColour) }
    function full() { fullAt = Date.now(); if (live) host.wake(2 * beatMs + 60) }
    Connections
    {
        target: two.host
        function onStep(now) { if (two.visible) two.step(now) }
    }
    function step(now)
    {
        surface.step(now)
        // the ink: out to where it is through, and a beat later it is gone from the floor
        if (pours.length > 0)
        {
            var left = [], out = []
            for (var i = 0; i < pours.length; i++)
            {
                var p = pours[i], at = (now - p.t) / p.ms, over = (now - p.t - p.ms) / beatMs
                if (over >= 1) continue
                left.push(p)
                out.push({ x: p.x, y: p.y, r: Math.max(0.05, Math.min(1, at) * p.reach), c: p.c, a: Math.min(1, 1 - over), t: p.t })
            }
            pours = left
            floor.marks.pours = out
        }
        if (runs)
        {
            // the engine says where the first head is a few times a second; on a closed line it runs on by itself between them
            var f = figureAt + (figure.closed === true ? Math.min(200, now - figureSaid) / (Math.max(1, figure.beats) * beatMs) : 0)
            floor.marks.along = f - Math.floor(f)
        }
    }

    // ================================================================ the surface: draw, keep a place, pour
    Rectangle
    {
        id: surface
        objectName: "controlSurface2"
        x: two.host.atFloor.x; y: two.host.atFloor.y; width: two.host.atFloor.width; height: two.host.atFloor.height
        radius: two.page.tileR
        color: "#07070A"
        opacity: two.host.plays ? 1 : 0.32
        clip: true

        // ---- one finger, from it lands until it leaves. As the mockup: how far is a stroke, how little is standing still (in the measure of
        // his hand: TrackControlRoom.swing), after how many beats the light comes to a finger that only stands, and after how many the place is kept
        readonly property real strokeWay: 0.045
        readonly property real dragWay: 0.04
        readonly property real stillWay: 0.028
        readonly property real comes: 0.5
        readonly property real keeps: 2
        property var f: null
        property bool drawing: false            // the light is with the finger
        property int dragged: 0                 // the dot he moves (its number)
        property bool dropped: false            // ... it is over the edge: gone when he lets go
        property real dragX: 0
        property real dragY: 0
        readonly property real edge: Math.max(10, Math.round(14 * two.host.ks))
        readonly property real dotR: Math.max(20, Math.min(34, floor.roomW * 0.044))
        function dotX(u) { return Math.max(dotR + 2, Math.min(width - dotR - 2, floor.atX(u))) }
        function dotY(v) { return Math.max(dotR + 2, Math.min(height - dotR - 2, floor.atY(v))) }
        function dotAt(x, y)
        {
            var best = 0, most = Math.max(24, 1.15 * dotR)
            for (var i = 0; i < two.spots.length; i++)
            {
                var s = two.spots[i], dx = dotX(s.x) - x, dy = dotY(s.y) - y, d = Math.sqrt(dx * dx + dy * dy)
                if (d < most) { most = d; best = s.n }
            }
            return best
        }
        function down(x, y)
        {
            var now = Date.now(), u = floor.inX(x), v = floor.inY(y)
            chips.pressed = chips.at(x, y)
            f = { px: x, py: y, n: chips.pressed !== "" ? 0 : dotAt(x, y), x: u, y: v, x0: u, y0: v, at: now, began: now, sx: u, sy: v, since: now, seen: now, line: [ u, v ], kept: 0 }
            two.host.wake(200)
        }
        // the light comes to the finger (stood: it only stood there until now)
        function begin(now, stood)
        {
            drawing = true
            f.began = now
            if (stood) { f.sx = f.x; f.sy = f.y; f.since = now }
            two.engine.controlPoint(0, f.x, f.y)
        }
        function move(x, y)
        {
            if (f === null) return
            if (chips.pressed !== "")
            {
                // a stroke that begins on a chip is still a stroke
                if (Math.abs(x - f.px) + Math.abs(y - f.py) < strokeWay * floor.hand1 * 1.2) return
                chips.pressed = ""
            }
            if (!two.heads) return
            var now = Date.now(), u = floor.inX(x), v = floor.inY(y)
            var out = x < -edge || y < -edge || x > width + edge || y > height + edge
            var moved = u !== f.x || v !== f.y
            f.x = u; f.y = v
            var way = floor.swing(u - f.x0, v - f.y0)
            if (floor.swing(u - f.sx, v - f.sy) > stillWay) { f.sx = u; f.sy = v; f.since = now }
            if (f.n > 0)
            {
                if (dragged === 0 && (way > dragWay || out)) { dragged = f.n; drawing = true; two.engine.controlPoint(0, u, v) }
                else if (dragged > 0 && moved && !out) two.engine.controlPoint(1, u, v)
                if (dragged > 0) { dropped = out; if (!out) { dragX = u; dragY = v } }
            }
            else
            {
                if (!drawing && way > strokeWay) begin(now, false)
                else if (drawing && moved)
                {
                    if (f.line.length === 2 && way > 0.02) f.began = now - 0.05 * two.beatMs      // it only stood until now: the time his line takes begins here
                    two.engine.controlPoint(1, u, v)
                }
                if (drawing && moved) add(u, v)
            }
            show(now)
        }
        // his line as he drew it: a place where there is something new to say, 400 at most
        function add(u, v)
        {
            var l = f.line, n = l.length
            if (floor.way(u - l[n - 2], v - l[n - 1]) < 0.004) return
            if (n === 2) floor.marks.strokeAdd(l[0], l[1])
            l.push(u, v)
            floor.marks.strokeAdd(u, v)
            if (l.length >= 800)
            {
                var half = []
                for (var i = 0; i < l.length; i += 4) half.push(l[i], l[i + 1])
                f.line = half
            }
        }
        // it left. taken: the page, a list or the system took it away
        function up(taken)
        {
            if (f === null) return
            var g = f, was = drawing, n = dragged, gone = dropped && !taken, chip = chips.pressed
            chips.pressed = ""
            f = null; drawing = false; dragged = 0; dropped = false
            floor.marks.strokeClear()
            if (n > 0)
            {
                if (gone) two.engine.controlSpotDrop(n)
                else two.engine.controlSpotMove(n, dragX, dragY)
                two.engine.controlPoint(taken ? 3 : 2, dragX, dragY)
            }
            else if (was)
            {
                if (taken || g.kept !== 0) two.engine.controlPoint(taken ? 3 : 2, g.x, g.y)
                else if (g.line.length < 4) two.engine.controlPoint(2, g.x, g.y)
                else
                {
                    var l = g.line
                    if (l[l.length - 2] !== g.x || l[l.length - 1] !== g.y) l.push(g.x, g.y)
                    two.engine.controlDraw(l, Math.round(Math.max(1, Date.now() - g.began)))
                }
            }
            else if (!taken && chip !== "") chips.tap(chip)
            else if (!taken && !(g.n === tapped && two.page.bounced(tappedAt)))             // (a bounce would put out what the tap lit)
            {
                // a dot: the light goes there; one that is lit: back on the 1, and one more tap while it blinks: at once.
                // The empty floor ends his line the same way
                if (g.n > 0 && two.host.spotGoes === g.n) two.engine.controlEnd("SPOT")
                else if (g.n > 0) two.engine.controlSpotGo(g.n, two.host.spotOn !== g.n)
                else if (two.runs && two.figure.state === 1) two.engine.controlDrawStop()
                else if (two.runs) two.engine.controlEnd("DRAW")
                tapped = g.n
                tappedAt = two.page.tapTaken()
            }
            show(Date.now())
            two.host.wake(160)
        }
        function step(now)
        {
            if (f !== null)
            {
                two.host.wake(100)
                // (the page was busy for a while: that is not a finger that stood still)
                var gap = now - f.seen
                if (gap > 250) { f.since += gap; f.at += drawing ? 0 : gap }
                f.seen = now
                if (two.heads && f.n === 0 && chips.pressed === "")
                {
                    if (!drawing && now - f.at >= comes * two.beatMs) begin(now, true)
                    else if (drawing && f.kept === 0 && now - f.since >= keeps * two.beatMs)
                    {
                        var n = two.engine.controlSpotKeep(f.x, f.y)
                        f.kept = n > 0 ? n : -1
                        if (n > 0) { two.freshSpot = n; two.freshAt = now }
                        else two.full()
                    }
                }
            }
            blink = Math.floor(now / two.beatMs * 4) % 2 === 1
            flash = two.fullAt > 0 && now - two.fullAt < 2 * two.beatMs
            fresh = two.freshSpot > 0 && now - two.freshAt < 1.2 * two.beatMs ? two.freshSpot : 0
            if (flash || fresh > 0) two.host.wake(100)
            show(now)
        }
        property int tapped: -1                 // the dot of the last tap (0 the floor)
        property int tappedAt: -4
        property bool blink: false
        property bool flash: false
        property int fresh: 0
        // the finger as it is drawn: the light is with it, or it stands still and the ring closes round it
        function show(now)
        {
            var m = floor.marks
            if (f === null || !drawing || dragged > 0) { m.hand = 0; return }
            var still = now - f.since, stands = f.kept !== 0 || still > 0.55 * two.beatMs
            m.finger = Qt.point(f.x, f.y)
            m.still = f.kept > 0 ? 1 : Math.max(0, Math.min(0.999, still / (keeps * two.beatMs)))
            m.hand = stands ? 2 : 1
        }

        TrackControlRoom
        {
            id: floor
            anchors.fill: parent
            host: two.host
            seen: two.visible && two.host.live && !two.page.midiLearnOn
            finger: surfFin.down || inks.over > 0
            hand: surface.drawing || two.runs || two.host.spotOn > 0 || two.host.spotGoes > 0
            pool: two.host.spot.page === 2 && two.host.spot.pool > 0 ? two.host.spot.pool : 0
            marks.figure: two.runs ? two.figure.points : []
            marks.closed: two.figure.closed === true
            marks.faint: two.runs && two.figure.state === 2 && surface.blink
            marks.together: 4.6 * two.beatMs
            chips: chips.count > 0
            hand1: two.host.rowsH(5)            // as many pixels as on the low card
        }
        TrackControlFingers
        {
            id: surfFin
            parent: surfPlace
            host: two.host
            // a deck that stands still, the heads off: only what stands already can be ended
            on: (two.heads || (!surface.drawing && (two.runs || two.host.spotOn > 0 || two.host.spotGoes > 0 || chips.count > 0))) && !two.page.midiLearnOn
            property bool rest: false                                           // the first one left: the others do nothing until all are up
            onPressed: (x, y) => { if (ids.length > 1) chips.tap(chips.at(x, y)); else { rest = false; surface.down(x, y) } }       // (the other hand on a chip)
            onMoved: (x, y) => { if (!rest) surface.move(x, y) }
            onNext: (x, y) => { if (!rest && !both.has) surface.up(false); rest = true }
            onReleased: (x, y, inside) => { if (!rest) { surface.move(x, y); surface.up(false) } rest = false }
            onGone: { surface.up(true); rest = false }
            onStill: if (surface.f !== null && surface.drawing) two.engine.controlPoint(1, surface.f.x, surface.f.y)
        }
        // TRACK_APP_HANDS_R714
        TrackControlTwo
        {
            id: both
            host: two.host; fin: surfFin; floor: floor; chips: chips
            first: surface.f !== null && chips.pressed === ""
            onBegins:
            {
                surface.f = null; surface.drawing = false; surface.dragged = 0; surface.dropped = false
                floor.marks.strokeClear()
                surface.show(Date.now())
            }
        }
        // ---- the places he has kept
        Repeater
        {
            model: two.spots.length
            Rectangle
            {
                id: dot
                readonly property var s: two.spots[index] || ({ n: 0, x: 0, y: 0, state: 0 })
                readonly property bool drag: surface.dragged === s.n && s.n > 0
                readonly property bool gone: drag && surface.dropped
                readonly property bool lit: s.state === 1 || (s.state === 2 && two.host.half)
                readonly property bool white: !lit && ((surface.flash && surface.blink) || surface.fresh === s.n)
                readonly property color ink: gone ? "#E8A0A0" : lit || white ? "#1A1205" : "#FFFFFF"
                objectName: "controlSpot:" + s.n
                width: 2 * Math.round(surface.dotR); height: width; radius: width / 2
                // over the edge it goes with the finger, as far as there is a surface to be seen on
                x: gone ? Math.max(2, Math.min(parent.width - width - 2, surfFin.px - width / 2)) : surface.dotX(drag ? surface.dragX : s.x) - width / 2
                y: gone ? Math.max(2, Math.min(parent.height - height - 2, surfFin.py - height / 2)) : surface.dotY(drag ? surface.dragY : s.y) - height / 2
                z: drag ? 2 : 1
                visible: !two.page.midiLearnOn
                scale: drag ? 1.15 : 1
                color: gone ? "#3A1A1C" : lit ? two.page.cGold : white ? "#FFFFFF" : "#3D3D47"
                border.width: Math.max(2, 2.5 * two.host.ks); border.color: lit || white ? "#07070A" : gone ? "#E8A0A0" : "#FFFFFF"
                opacity: two.heads || s.state > 0 ? 1 : 0.4
                TrackControlWords { anchors.centerIn: parent; room: parent.width; text: dot.gone ? "\u00D7" : String(dot.s.n); px: Math.round(1.05 * surface.dotR); air: 0; color: dot.ink }
            }
        }
        TrackControlMark { host: two.host; of: [ "control:spot-1", "control:spot-2", "control:spot-3", "control:spot-4", "control:spot-5", "control:spot-6", "control:draw-end" ] }

        // MIDI LEARN: the surface's own targets, by name
        Rectangle
        {
            anchors.fill: parent
            visible: two.page.midiLearnOn
            color: surface.color; radius: surface.radius
            Repeater
            {
                model: 7
                Rectangle
                {
                    readonly property real gap: two.host.g
                    readonly property bool end: index === 6
                    objectName: end ? "control:draw-end" : "control:spot-" + (index + 1)
                    width: end ? surface.width - 2 * gap : Math.floor((surface.width - 3 * gap) / 2); height: Math.floor((surface.height - 5 * gap) / 4)
                    x: gap + (index % 2) * (width + gap); y: gap + Math.floor(index / 2) * (height + gap)
                    radius: two.page.tileR
                    color: two.page.cBtn
                    // under the tag in its corner
                    Column
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; y: Math.round((parent.height - height) * 0.68)
                        TrackControlWords { visible: parent.parent.end; anchors.horizontalCenter: parent.horizontalCenter; room: surface.width - 30; text: qsTr("DRAW"); px: two.page.ts(12); air: 0.04; color: two.page.cSoft }
                        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: surface.width / 2 - 20; text: parent.parent.end ? qsTr("END") : qsTr("SPOT %1").arg(index + 1); px: two.page.ts(14); air: 0.02; color: two.page.cInk }
                    }
                }
            }
        }
    }

    // the finger's place reaches over the gap and LIFT's first 10 pixels: a finger that aims at the wall never lifts the beams
    Item { id: surfPlace; objectName: "controlSurfacePlace"; z: 2; x: surface.x; y: surface.y; width: two.host.atStrip.x + two.host.guard - x; height: surface.height }

    // his line, a lit spot and BALL have no key here
    TrackControlChips
    {
        id: chips
        objectName: "controlChips"
        host: two.host
        keys: [ "AGAIN", "CROWD", "ROOF", "LIFT", "FLIP" ]
        x: surface.x; y: surface.y; width: surface.width; height: surface.height
        visible: !two.page.midiLearnOn
        faint: surface.drawing || inks.over > 0
    }

    // ================================================================ POUR: a colour is picked up and let go over the room; a tap pours it from the DJ
    Item
    {
        id: inks
        x: two.atInks.x; y: two.atInks.y; width: two.atInks.width; height: two.atInks.height
        readonly property var colours: two.engine && two.engine.palette ? two.engine.palette : []
        property int over: 0                    // colours that hang over the surface
        Repeater
        {
            model: inks.colours.length
            Rectangle
            {
                id: ink
                readonly property string key: inks.colours[index] || ""
                readonly property color tone: two.page.swatch(key)
                readonly property bool his: two.host.has && two.engine.colourOverrides.indexOf(key) >= 0
                readonly property bool plays: two.host.has && two.engine.colourOverrides.length === 0 && two.engine.currentColour === key
                readonly property color base: his ? tone : plays ? two.page.toned(tone) : two.page.cBtn
                objectName: "control:pour-" + key
                readonly property rect at: two.atInk(index, inks.colours.length + 1)
                x: at.x; y: at.y; width: at.width; height: at.height
                radius: two.page.tileR
                color: inkFin.down ? Qt.lighter(base, 1.2) : base
                opacity: two.host.plays ? 1 : 0.32
                property int tapAt: -4
                property bool carried: false                    // it has left its tile
                property point from: Qt.point(0, 0)
                property bool above: false                      // ... and hangs over the surface
                onAboveChanged: inks.over += above ? 1 : -1
                Component.onDestruction: if (above) inks.over--
                function carry(x, y)
                {
                    if (!carried && Math.abs(x - from.x) + Math.abs(y - from.y) > Math.max(12, 16 * two.host.ks)) carried = true
                    var p = mapToItem(surface, x, y)
                    above = carried && p.x >= 0 && p.y >= 0 && p.x <= surface.width && p.y <= surface.height
                    drop.x = x - drop.width / 2; drop.y = y - drop.height / 2
                }
                TrackControlDrawing
                {
                    anchors.centerIn: parent
                    width: Math.max(28, Math.round(38 * two.host.ks))
                    kind: "ink"; ink: ink.his ? two.page.inkOn(ink.tone) : ink.tone
                    opacity: ink.carried ? 0.25 : 1
                }
                TrackControlMark { host: two.host; of: [ ink.objectName ]; ink: ink.his ? two.page.inkOn(ink.tone) : "#9DBAD6" }
                // the colour under his finger
                Rectangle
                {
                    id: drop
                    objectName: "controlDrop:" + ink.key
                    visible: inkFin.down && ink.carried
                    parent: two; z: 10
                    width: Math.round((ink.above ? 74 : 58) * Math.max(0.8, two.host.ks)); height: width; radius: width / 2
                    color: ink.tone
                    border.width: ink.above ? 4 : 2; border.color: ink.above ? "#FFFFFF" : "#07070A"
                    transform: Translate { x: inks.x + ink.x; y: inks.y + ink.y }
                }
                TrackControlFingers
                {
                    id: inkFin
                    host: two.host
                    on: two.host.plays && !two.page.midiLearnOn
                    onPressed: (x, y) => { if (ids.length > 1) return; ink.from = Qt.point(x, y); ink.carried = false; ink.carry(x, y) }
                    onMoved: (x, y) => ink.carry(x, y)
                    onReleased: (x, y, inside) =>
                    {
                        ink.carry(px, py)
                        var there = ink.above, was = ink.carried, p = ink.mapToItem(surface, px, py)
                        ink.above = false; ink.carried = false
                        if (there) two.engine.controlPour(ink.key, floor.inX(p.x), floor.inY(p.y))
                        else if (!was && !two.page.bounced(ink.tapAt))
                        {
                            // a colour that is his already gives the room its own ones back, running out from the DJ
                            var back = ink.his
                            ink.tapAt = two.page.tapTaken()
                            if (back) two.engine.controlPourBack(); else two.engine.controlPour(ink.key, 0.5, 0.02)
                        }
                    }
                    onGone: { ink.above = false; ink.carried = false }
                }
            }
        }
        // the engine has the colours, or he has them and the same tile gives them back (as COLOUR's AUTO on LOOK)
        Rectangle
        {
            id: auto
            objectName: "autoColour"
            readonly property bool his: two.page.colourHand
            readonly property color base: his ? two.page.cGold : two.page.cAuto
            readonly property color ink: his ? two.page.cGoldInk : two.page.cAutoInk
            property int tapAt: -4
            readonly property int cells: Math.max(two.inkRows * 2, Math.ceil((inks.colours.length + 1) / two.inkRows) * two.inkRows)
            readonly property rect at: two.atInk(cells - 1, cells)                      // the last one, whatever the number of colours
            x: at.x; y: at.y; width: at.width; height: at.height
            radius: two.page.tileR
            color: autoFin.down ? Qt.lighter(base, 1.3) : base
            Row
            {
                visible: !auto.his
                anchors.centerIn: parent; spacing: Math.round(6 * two.host.ks)
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Math.max(6, Math.round(8 * two.host.ks)); height: width; radius: width / 2; color: two.page.cGreen }
                TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: auto.width - Math.round(22 * two.host.ks) - 4; text: qsTr("AUTO"); px: two.page.ts(13); air: 0.03; font.weight: Font.Bold; color: auto.ink }
            }
            Column
            {
                visible: auto.his
                anchors.centerIn: parent
                TrackControlDrawing { visible: !two.page.midiLearnOn; anchors.horizontalCenter: parent.horizontalCenter; width: Math.max(14, Math.round(18 * two.host.ks)); kind: "again"; pen: 2.6; ink: auto.ink }
                TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: auto.width - 6; text: qsTr("AUTO"); px: two.page.ts(13); air: 0.03; font.weight: Font.Bold; color: auto.ink }
            }
            TrackControlMark { host: two.host; of: [ auto.objectName ]; ink: auto.his ? auto.ink : "#9DBAD6" }
            TrackControlFingers
            {
                id: autoFin
                host: two.host
                on: two.host.ready && !two.page.midiLearnOn
                onReleased: (x, y, inside) => { if (!inside || two.page.bounced(auto.tapAt)) return; auto.tapAt = two.page.tapTaken(); two.engine.colourOverride = "" }
            }
        }
    }

    // ================================================================ LIFT: the height of the finger is the height of the beams
    Rectangle
    {
        id: lift
        objectName: "control:lift"
        readonly property int state_: two.host.two ? two.engine.controlLiftState : 0
        readonly property bool can: two.heads || two.bars
        property bool mine: false                       // this finger holds it
        property real at: 0                             // ... here
        x: two.host.atStrip.x; y: two.host.atStrip.y; width: two.host.atStrip.width; height: two.host.atStrip.height
        radius: two.page.tileR
        color: "#07070A"
        opacity: can ? 1 : 0.32
        clip: true
        // a drop takes it from under his finger: that finger does nothing more
        onState_Changed: if (state_ !== 1) mine = false
        function put(y, down)
        {
            at = Math.max(0, Math.min(1, (height - y) / height))            // the strip is as long as the room: his finger's height is the beams'
            two.engine.controlLift(at, down)
        }
        Rectangle
        {
            id: liftFill
            objectName: "controlLiftFill"
            visible: lift.state_ > 0 || lift.mine
            anchors.bottom: parent.bottom
            width: parent.width; height: Math.round((lift.mine ? lift.at : two.liftAt) * parent.height)
            readonly property real radius_: lift.radius
            bottomLeftRadius: radius_; bottomRightRadius: radius_
            topLeftRadius: height > parent.height - radius_ ? radius_ : 0; topRightRadius: topLeftRadius
            // the white edge at the finger, and the colour under it
            color: "transparent"
            Rectangle
            {
                width: parent.width; height: Math.min(parent.height, parent.radius_ + Math.max(5, Math.round(7 * two.host.ks)))
                topLeftRadius: parent.topLeftRadius; topRightRadius: parent.topLeftRadius
                color: "#FFFFFF"
            }
            Rectangle
            {
                y: Math.max(5, Math.round(7 * two.host.ks)); width: parent.width; height: Math.max(0, parent.height - y)
                bottomLeftRadius: parent.radius_; bottomRightRadius: parent.radius_
                color: two.page.blend(Qt.color("#08080A"), two.host.tone, 0.62)
            }
        }
        Column
        {
            anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(16 * two.host.ks)
            spacing: Math.round(14 * two.host.ks)
            TrackControlDrawing { anchors.horizontalCenter: parent.horizontalCenter; width: Math.max(30, Math.round(44 * two.host.ks)); kind: "lift"; pen: 2; ink: liftFill.visible ? "#FFFFFF" : "#6B6B76" }
            TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: lift.width - 4; text: qsTr("LIFT"); px: two.page.ts(18); air: 0.06 }
        }
        TrackControlMark { host: two.host; of: [ lift.objectName ] }
        TrackControlFingers
        {
            host: two.host
            on: lift.can && !two.page.midiLearnOn
            onPressed: (x, y) => { if (ids.length > 1) return; lift.mine = true; lift.put(y, true); two.host.wake(160) }
            onMoved: (x, y) => { if (lift.mine) lift.put(y, true) }
            onNext: (x, y) => { if (lift.mine) lift.put(y, true) }                 // he walks up with two fingers
            function leave() { if (!lift.mine) return; lift.mine = false; two.engine.controlLift(lift.at, false); two.host.wake(160) }
            onReleased: (x, y, inside) => leave()
            onGone: leave()
            onStill: if (lift.mine) two.engine.controlLift(lift.at, true)
        }
    }

    // ================================================================ PLACES: the lamps that hang there, whatever type
    Repeater
    {
        model: [ "left", "back", "dj", "right" ]
        TrackControlPad
        {
            readonly property rect at: two.atPlace(modelData)
            objectName: "control:place-" + modelData
            host: two.host
            type: modelData; place: true
            text: modelData === "left" ? qsTr("LEFT") : modelData === "right" ? qsTr("RIGHT") : modelData === "back" ? qsTr("BACK") : qsTr("DJ")
            x: at.x; y: at.y; width: at.width; height: at.height
            can: two.host.plays && two.host.two && two.engine.controlPlacesOn.indexOf(modelData) >= 0
            iconPx: Math.max(26, Math.round(34 * two.host.ks)); pen: 2; px: two.page.ts(17); air: 0.05; gap: Math.round(8 * two.host.ks)
        }
    }

    TrackControlDark { host: two.host; x: two.host.atDark.x; y: two.host.atDark.y; width: two.host.atDark.width; height: two.host.atDark.height }
    TrackControlWhite { host: two.host; visible: two.host.hasWhite; x: two.host.atWhite.x; y: two.host.atWhite.y; width: two.host.atWhite.width; height: two.host.atWhite.height }     // TRACK_APP_WHITE_R718
    TrackControlTop { host: two.host; visible: two.host.hasTop; x: two.host.atTop.x; y: two.host.atTop.y; width: two.host.atTop.width; height: two.host.atTop.height }     // TRACK_APP_ONTOP_R717

    // ================================================================ AGAIN, and the three that stand
    TrackControlAgain
    {
        host: two.host
        seen: two.visible && two.host.shown
        x: two.host.atAgain.x; y: two.host.atAgain.y; width: two.host.atAgain.width; height: two.host.atAgain.height
    }
    Repeater
    {
        model: [ "crowd", "roof", "flip" ]
        TrackControlStand
        {
            readonly property rect at: two.atStand(index)
            objectName: "control:" + modelData
            host: two.host
            kind: modelData
            x: at.x; y: at.y; width: at.width; height: at.height
            state_: !two.host.two ? 0 : kind === "crowd" ? two.engine.controlCrowdState : kind === "roof" ? two.engine.controlRoofState : two.engine.controlFlipState
            // (BLACKOUT takes the engine's light, not his: only FLIP, which is the engine's lamps, has nothing to turn then. r23/BLACKOUT.md)
            can: kind === "crowd" ? two.heads : kind === "roof" ? two.bars && two.engine.controlRoofHas === true : two.host.plays && two.engine.blackout !== true && !two.host.starts
            // FLIP is gold in the beats where the lamps are changed over, and blinks until the first of them
            lit: kind !== "flip" ? state_ === 1 || (state_ === 2 && two.host.half) : two.host.flipped || (state_ === 1 && !two.host.flipSeen && two.host.half)
            onAtOnce: two.engine.controlEnd(kind.toUpperCase())
            onAsk: (on, held) => { if (kind === "crowd") two.engine.controlCrowd(on, held); else if (kind === "roof") two.engine.controlRoof(on, held); else two.engine.controlFlip(on, held) }
        }
    }
}
