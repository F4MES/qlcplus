/*
  Q Light Controller Plus
  TrackControlCard.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL_R711 (Tobias 12-25: "Lav det HELE, det ser for fedt ud", the mockup approved as drawn): CONTROL, the light
// played by hand. The button in the bottom line under the LOOK card turns that card round: four pads, the black surface,
// AGAIN, DARK TO THE 1, WIND UP, BALL and WAIT FOR. Turning it does nothing to the light.
//
// This item lies over the LOOK card's place in TrackView.qml and the bottom line under it, and has three parts: the card, the
// button (door), and the line that takes LOOK's first row while something waits for the next section (waitBar). It asks the engine
// for everything (control*, and nothing of it is remembered here); an engine without them: no button, nothing at all.
//
// A finger is this file's own business: each pad follows all its fingers, the surface its first one, and whatever takes
// them away - the card turned, SETUP, HELP, a list over the page, the window in the back, no track - lets go (cut()).
// Whatever moves is drawn by one clock (step()), some 28 pictures a second, and only while something moves.

import QtQuick
import QtQuick.Window

Item
{
    id: control
    objectName: "controlPlace"

    property var page: null                     // TrackView: the grid, the colours, the type, the beat
    property var engine: null
    property var manager: null
    property Item look: null                    // the LOOK card, on the other side
    property bool popup: false                  // the page's own: a dialog or a warning lies over it

    // ---------------------------------------------------------------- what the engine has
    readonly property bool has: page.trackApp && !!engine && engine.controlReady !== undefined
    readonly property bool ready: has && engine.controlReady === true
    // a deck that stands still has no 1 to give the light back on: there is nothing to play (AGAIN and WAIT FOR wait for the music)
    readonly property bool plays: ready && (!manager || manager.playing !== false)
    readonly property var types: has ? engine.controlTypes : []
    readonly property var typesOn: has ? engine.controlOn : []
    readonly property var held: has ? engine.controlHeld : []
    readonly property int darkBeats: has ? engine.controlDarkBeats : 0
    readonly property int againBars: has ? engine.controlAgainBars : 0
    readonly property bool againOn: has && engine.controlAgainOn === true
    readonly property bool windOn: has && engine.controlWindOn === true
    readonly property int windBeats: has ? engine.controlWindBeats : 0
    readonly property int ball: has ? engine.controlBallState : 0
    readonly property bool waiting: has && engine.controlWaiting === true
    readonly property string waitFor: has ? engine.controlWaitFor : ""
    readonly property int waitCount: has ? engine.controlWaitCount : 0

    // ---------------------------------------------------------------- which side is up. Forgotten when the app closes
    property bool up: false                     // the CONTROL card
    property bool back: false                   // it was up when WAIT FOR turned it round: it comes back when that is over
    readonly property bool shown: up && has && !page.helpOpen           // HELP explains LOOK
    readonly property bool waits: waiting && !shown                     // LOOK, with what waits on it
    readonly property bool live: shown && !page.setupOpen
    // CONTROL, with what still runs while its card is away
    readonly property bool runs: !up && (againOn || ball > 0 || waiting || (has && engine.controlRuns === true))

    // (Always by Qt.callLater(): a MultiPointTouchArea that is hidden while another finger's event is on its way keeps the
    // finger it had, and does not hear the next press)
    function turn()
    {
        page.aniListOpen = false
        // turned back with WAIT FOR open and nothing chosen: it was only a look
        if (up && waiting && waitCount === 0) engine.controlWait()
        up = !up
        back = up
    }
    // (The engine is never called while it is saying something - only after: it would have to say it again in the middle of it)
    onWaitingChanged: Qt.callLater(follow)
    function choose() { up = false; back = true }
    function follow()
    {
        half = true
        if (waiting) { remember(); up = false }             // LOOK, to choose on - also when a pad on his controller asked
        else if (back) up = true
    }
    onLiveChanged:
    {
        if (!live) cut()
        else { read(); wake(200) }
        Qt.callLater(tell)
    }
    function tell() { if (has && engine.controlShown !== live) engine.controlShown = live }
    // the page's list for ALL AUTO: what of his runs here, and the way to end it
    readonly property var byHand:
    {
        var l = []
        if (againOn) l.push(qsTr("AGAIN"))
        if (ball > 0) l.push(qsTr("BALL"))
        if (waiting) l.push(qsTr("WAIT FOR"))
        return l
    }
    function giveBack()
    {
        if (waiting) engine.controlWaitClear()              // first: until then the tiles' calls wait too
        if (againOn) engine.controlAgain()
        if (ball > 0) engine.controlBall()
    }

    // ---------------------------------------------------------------- the grid: ten columns over LOOK's seven rows
    readonly property real pad: page.cardPad
    readonly property real cg: page.cg
    readonly property real g: page.g
    readonly property real rowH: page.rowH
    readonly property real ks: page.ks
    readonly property real doorX: page && look ? look.x : 0          // in the page's column
    readonly property real cardH: page.deckH
    readonly property real col: (width - 2 * pad - 9 * cg) / 10
    function colX(i) { return pad + i * (col + cg) }
    function colW(n) { return n * col + (n - 1) * cg }
    function rowY(i) { return pad + i * (rowH + g) }
    function rowsH(n) { return n * rowH + (n - 1) * g }
    readonly property color tone: engine && engine.currentColour ? page.swatch(engine.currentColour) : "#3D86C4"        // the room's, as RIG's faders
    readonly property color partner: engine && engine.flashHue ? page.swatch(engine.flashHue) : tone                    // ... and the look's second one
    readonly property real beatMs: manager && manager.engineTempo > 40 ? 60000 / manager.engineTempo : manager && manager.liveBpm > 40 ? 60000 / manager.liveBpm : 480

    // ---------------------------------------------------------------- fingers taken away
    signal cut()
    onPlaysChanged: if (!plays) cut()
    readonly property bool inFront: Window.active
    onInFrontChanged: if (!inFront) cut()
    readonly property int overs: (popup ? 1 : 0) + (page.savedRecentOpen ? 1 : 0) + (page.planCardOpen ? 1 : 0) + (page.bltGuideOpen ? 1 : 0) + (page.midiLearnOn ? 1 : 0) + (page.aniListOpen ? 1 : 0)
    property int oversWas: 0
    onOversChanged: { if (overs > oversWas) cut(); oversWas = overs }
    Component.onDestruction: { cut(); if (has && engine.controlShown === true) engine.controlShown = false }

    // ---------------------------------------------------------------- the one clock
    property double till: 0                     // something moves until then
    property double stepped: 0
    signal step(double now)
    function wake(ms)
    {
        var now = Date.now()
        till = Math.max(till, now + ms)
        if (!clock.running && live) { if (now - stepped >= clock.interval) tick(now); clock.start() }
    }
    function tick(now)
    {
        stepped = now
        step(now)
        if (now >= till || !live) clock.stop()
    }
    Timer { id: clock; objectName: "controlClock"; interval: 36; repeat: true; onTriggered: control.tick(Date.now()) }

    // what moves by itself in the engine: taken as it comes, drawn by the clock
    property var spot: ({})                     // where a light stands: his finger, where he left it, AGAIN's
    property real againAt: 0
    property double againSaid: 0
    property real windAt: 0
    function read()
    {
        spot = engine.controlSpot
        againAt = engine.controlAgainPos
        againSaid = Date.now()
        windAt = engine.controlWindPos
    }
    Connections
    {
        target: control.has ? control.engine : null
        ignoreUnknownSignals: true
        function onControlMoved() { if (control.live) { control.read(); control.wake(160) } }
        function onControlHit(type, loop, ms) { if (control.live) control.hit(type, ms) }
        function onControlWave(x, y, x2, y2, ms, loop) { if (control.live) surface.wave(x, y, x2, y2, ms) }
    }
    signal hit(string type, int ms)

    // LOOK's tiles show what he has chosen for the coming section. What is not in the room yet blinks: on the beat the new, half
    // a beat later what still plays - every tile whose two are not the same. was: how they stood when he began to wait
    property var was: ({})
    readonly property var waitKeys: has ? engine.controlWaitKeys : []
    function remember()
    {
        var o = ({})
        var walk = function(it)
        {
            var c = it.children
            for (var i = 0; i < c.length; i++)
            {
                var n = c[i].objectName
                if (/^(energyAuto|positionAuto|position:|barsAuto|bars:|aniAuto|ani:|autoColour|colour:|colourMode|speed)/.test(n))
                    o[n] = c[i].active !== undefined ? c[i].active === true : c[i].mine === true
                else walk(c[i])
            }
        }
        if (look) walk(look)
        was = o
    }
    function shows(name, now) { return waits && !half && was[name] !== undefined ? was[name] : now }
    function leads(now) { return waits && !half && was["autoColour"] !== undefined ? was["autoColour"] : now }        // the engine's own colour, on its tile
    function energyShows(now) { return waits && !half && waitKeys.indexOf("energy") >= 0 ? !now : now }

    // the half beats: what waits, and the ball on its way, blink on them. On the beat: the new
    property bool half: true
    readonly property bool blinks: (waits && waitCount > 0) || (live && ball === 1)
    onBlinksChanged: half = true
    readonly property int beat: page.currentBeat
    onBeatChanged: if (blinks) { half = true; halves.restart() }
    Timer { id: halves; interval: control.beatMs / 2; repeat: true; running: control.blinks; onTriggered: control.half = !control.half }

    // ================================================================ pieces
    // a word on a tile: gets smaller where it does not fit, never cut
    component Words: Text
    {
        property real room: 100
        property real px: 14
        property real air: 0.08
        width: Math.min(Math.ceil(implicitWidth), Math.max(0, room))
        fontSizeMode: implicitWidth > room ? Text.HorizontalFit : Text.FixedSize
        minimumPixelSize: 9
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
        color: "#FFFFFF"
        font.weight: Font.ExtraBold
        font.pixelSize: px
        font.letterSpacing: px * air
        font.wordSpacing: 0.08 * px
    }

    // the mockup's own small drawings, on 24 x 24
    component Drawing: Canvas
    {
        property string kind: ""
        property color ink: "#FFFFFF"
        property real pen: 1.7
        height: width
        onKindChanged: requestPaint()
        onInkChanged: requestPaint()
        onPenChanged: requestPaint()
        onPaint:
        {
            var c = getContext("2d"); c.reset(); c.scale(width / 24, height / 24)
            c.strokeStyle = ink; c.lineWidth = pen; c.lineCap = "round"; c.lineJoin = "round"
            function round(x, y, r) { c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.stroke() }
            function draw(d) { c.path = d; c.stroke() }
            if (kind === "bars") draw("M3 18h18v4H3zM5 15L2 4M10 15L8 2M15 15L16 2M20 15L23 4")
            else if (kind === "strobes") { draw("M3 2h18v20H3z"); round(8, 7, 2); round(16, 7, 2); round(8, 17, 2); round(16, 17, 2) }
            else if (kind === "heads") { round(12, 9, 6.5); draw("M4 9v10h16V9M3 22h18") }
            else if (kind === "laser")
            {
                round(12, 12, 2)
                draw("M12 9C5 -1 18 -1 15 9M15 12c10 -7 10 6 0 3M12 15c7 10 -6 10 -3 0M9 12C-1 19 -1 6 9 9")
            }
            else if (kind === "ball") { draw("M12 1.5v3.5"); round(12, 14, 8.5); draw("M3.5 14h17M5 9.5h14M5 18.5h14M12 5.5c-5 5 -5 12 0 17M12 5.5c5 5 5 12 0 17") }
            else if (kind === "hand")
            {
                c.beginPath()
                c.moveTo(8, 13); c.lineTo(8, 5.2); c.arc(9.7, 5.2, 1.7, Math.PI, 0); c.lineTo(11.4, 11)
                c.moveTo(11.4, 10.5); c.lineTo(11.4, 3.7); c.arc(13.1, 3.7, 1.7, Math.PI, 0); c.lineTo(14.8, 11)
                c.moveTo(14.8, 6); c.arc(16.5, 6, 1.7, Math.PI, 0); c.lineTo(18.2, 14.5)
                c.bezierCurveTo(18.2, 19, 15.5, 21.5, 11.8, 21.5); c.bezierCurveTo(8.5, 21.5, 7, 20, 5.5, 17.3)
                c.lineTo(3.3, 13.2); c.bezierCurveTo(2.7, 12, 4.4, 10.7, 5.6, 11.9); c.lineTo(8, 14.3)
                c.stroke()
            }
        }
    }

    // the short line of a control his controller has (TrackView's MidiMark)
    component Mark: Rectangle
    {
        property var of: [ parent ? parent.objectName : "" ]
        property color ink: "#9DBAD6"
        readonly property bool on: { if (control.page.midiLearnOn) return false; for (var i = 0; i < of.length; i++) if (control.page.midiOf[of[i]] !== undefined) return true; return false }
        objectName: on ? "midiMark:" + of[0] : ""
        x: Math.round(10 * control.ks); y: Math.round(7 * control.ks)
        width: Math.max(8, Math.round(14 * control.ks)); height: Math.max(2, Math.round(3 * control.ks)); radius: height / 2
        antialiasing: true
        color: ink
        visible: on
        opacity: 0.75
    }

    // FINGERS. The mouse, and over it the touch points, as the page's TouchInput - but all the fingers on it count: a second
    // one is another hit, and it is let go when the last one leaves. A finger is this control's own as long as it is down,
    // wherever it slides. gone: they were taken away. Once a second it says that it is still there (the engine lets go of
    // a finger it has not heard of for 3 s)
    component Fingers: Item
    {
        id: fin
        anchors.fill: parent
        property bool on: true
        property bool down: false
        signal pressed(real x, real y)
        signal moved(real x, real y)
        signal released(real x, real y, bool inside)
        signal gone()
        signal still()
        signal next(real x, real y)             // the first one left, and the one that came after it is still there
        property var ids: []                    // the fingers, in the order they came. The mouse is -1
        property var at: ({})                   // ... and where each of them is
        property real px: 0
        property real py: 0
        function inside(x, y) { return x >= -4 && y >= -4 && x <= width + 4 && y <= height + 4 }
        property bool due: false                // gone is still to be said
        function land(id, x, y) { say(); if (!on || ids.indexOf(id) >= 0) return; ids.push(id); at[id] = [x, y]; if (ids[0] === id) { px = x; py = y } down = true; pressed(x, y) }
        function slide(id, x, y) { at[id] = [x, y]; if (ids[0] === id && (x !== px || y !== py)) { px = x; py = y; moved(x, y) } }
        function lift(id, x, y)
        {
            var i = ids.indexOf(id)
            if (i < 0) return
            ids.splice(i, 1)
            if (ids.length === 0) { down = false; released(x, y, inside(x, y)) }
            else if (i === 0) { px = at[ids[0]][0]; py = at[ids[0]][1]; next(px, py) }
        }
        function drop() { if (ids.length === 0) return; ids = []; down = false; due = true; Qt.callLater(say) }
        function say() { if (!due) return; due = false; gone() }
        onOnChanged: if (!on) drop()
        onVisibleChanged: if (!visible) drop()
        Connections { target: control; function onCut() { fin.drop() } }
        Component.onDestruction: { drop(); say() }
        Timer { interval: 1000; repeat: true; running: fin.down; onTriggered: fin.still() }
        MouseArea
        {
            anchors.fill: parent
            preventStealing: true
            onPressed: (m) => fin.land(-1, m.x, m.y)
            onPositionChanged: (m) => fin.slide(-1, m.x, m.y)
            onReleased: (m) => fin.lift(-1, m.x, m.y)
            onCanceled: fin.drop()
        }
        MultiPointTouchArea
        {
            anchors.fill: parent
            mouseEnabled: false
            maximumTouchPoints: 10
            onPressed: (pts) => { for (var i = 0; i < pts.length; i++) fin.land(pts[i].pointId, pts[i].x, pts[i].y) }
            onUpdated: (pts) => { for (var i = 0; i < pts.length; i++) fin.slide(pts[i].pointId, pts[i].x, pts[i].y) }
            onReleased: (pts) => { for (var i = 0; i < pts.length; i++) fin.lift(pts[i].pointId, pts[i].x, pts[i].y) }
            onCanceled: (pts) => fin.drop()
        }
    }

    // a tile that is tapped (BALL, WAIT FOR, CLEAR, ON THE 1): the page's look. A screen that bounces sends a tap twice: what
    // comes within 400 ms of the last one is that one
    component Tap: Rectangle
    {
        id: tp
        property bool gold: false
        property bool can: true
        property int tappedAt: -4
        readonly property color ink: gold ? control.page.cGoldInk : control.page.cInk
        readonly property color base: gold ? control.page.cGold : control.page.cBtn
        signal tapped()
        radius: control.page.tileR
        color: tpFin.down ? Qt.lighter(base, 1.3) : base
        scale: tpFin.down ? 0.97 : 1.0
        opacity: can ? 1.0 : 0.32
        Mark { ink: tp.gold ? tp.ink : "#9DBAD6" }
        Fingers
        {
            id: tpFin
            on: tp.can
            onReleased: (x, y, inside) => { if (!inside || control.page.bounced(tp.tappedAt)) return; tp.tapped(); tp.tappedAt = control.page.tapTaken() }
        }
    }

    // ================================================================ the card
    Rectangle
    {
        id: card
        objectName: "controlCard"
        width: parent.width; height: control.cardH
        visible: control.shown
        enabled: control.live
        opacity: control.page.setupOpen ? 0 : 1
        color: control.page.cCard
        radius: Math.round(14 * control.ks)

        // ------------------------------------------------ the surface: the light is where the finger is, a flick throws it
        Rectangle
        {
            id: surface
            objectName: "controlSurface"
            x: control.colX(0); y: control.rowY(0); width: control.colW(4); height: control.rowsH(6)
            radius: control.page.tileR
            color: "#07070A"
            opacity: control.plays ? 1 : 0.32
            clip: true

            // ---- his finger. x 0 left .. 1 right, y 0 the DJ .. 1 the back wall
            property var trace: []              // the last 120 ms of it: [ms, x, y]
            property double downAt: 0
            property real x0: 0
            property real y0: 0
            property bool lifted: false         // it left: a stroke or a throw is being decided
            function sx(x) { return Math.max(0, Math.min(1, x / width)) }
            function sy(y) { return Math.max(0, Math.min(1, 1 - y / height)) }
            function put(x, y)
            {
                var now = Date.now(), l = trace[trace.length - 1]
                if (l !== undefined && l[1] === x && l[2] === y) return false
                // (what comes within the same breath is one step: the page was busy, and the finger was not that fast)
                if (trace.length > 1 && now - l[0] < 4) { l[1] = x; l[2] = y; return true }
                trace.push([now, x, y])
                while (trace.length > 2 && now - trace[0][0] > 120) trace.shift()
                return true
            }
            // A stroke stands where it ended, a flick is thrown on: fast as it left, and not from standing still. The speed is
            // that of the last 120 ms. kept, rest: how long the finger was down and how long it had stood at the end, on the
            // screen's own clock (-1: not told) - the page may have been busy and got it all in one lump, and by its clock
            // every slow stroke would be a throw then
            function decide(kept, rest)
            {
                if (!lifted) return
                lifted = false
                var a = trace[0], z = trace[trace.length - 1], now = Date.now()
                var dt = Math.max(16, z[0] - a[0]), mine = z[0] - downAt, real = kept - rest
                if (kept >= 0 && real > mine + 40) dt *= real / Math.max(16, mine)
                var vx = (z[1] - a[1]) / dt * 1000, vy = (z[2] - a[2]) / dt * 1000, v = Math.sqrt(vx * vx + vy * vy)
                var still = (rest >= 0 ? rest : now - z[0]) > 130
                var way = Math.sqrt((z[1] - x0) * (z[1] - x0) + (z[2] - y0) * (z[2] - y0))
                if (!still && v > 0.9 && way > 0.1) control.engine.controlThrow(x0, y0, vx, vy, v > 2.2)
                else control.engine.controlTouch(2, z[1], z[2])
                control.read()
                dot.place(true)
                control.wake(160)
            }
            function begin(x, y, phase)
            {
                var a = sx(x), b = sy(y)
                lifted = false; trace = []; downAt = Date.now(); x0 = a; y0 = b
                put(a, b)
                control.engine.controlTouch(phase, a, b)
                dot.place(true)
            }
            Fingers
            {
                id: surfFin
                on: control.plays && !control.page.midiLearnOn
                onPressed: (x, y) => { if (ids.length === 1) surface.begin(x, y, 0) }       // one finger at a time ...
                onNext: (x, y) => surface.begin(x, y, 1)                                    // ... he walks with two: the light goes over to the one that is left
                onMoved: (x, y) =>
                {
                    var a = surface.sx(x), b = surface.sy(y)
                    if (surface.put(a, b)) { control.engine.controlTouch(1, a, b); control.wake(100) }
                }
                onReleased: (x, y, inside) => { surface.lifted = true; Qt.callLater(surface.decide, -1, -1) }
                onGone: { surface.lifted = false; control.engine.controlTouch(3, surface.sx(px), surface.sy(py)); control.read(); dot.place(true) }
                onStill: control.engine.controlTouch(1, surface.sx(px), surface.sy(py))
                // the screen's own clock: it hears of the finger's end after the two above, in the same breath
                Item
                {
                    anchors.fill: parent
                    PointHandler
                    {
                        onGrabChanged: (what, p) =>
                        {
                            if (what === PointerDevice.UngrabPassive && surface.lifted && p.timestamp > 0 && p.lastTimestamp >= p.pressTimestamp)
                                surface.decide(p.timestamp - p.pressTimestamp, p.timestamp - p.lastTimestamp)
                        }
                    }
                }
            }

            // ---- what is drawn on it
            Words
            {
                anchors.horizontalCenter: parent.horizontalCenter; y: Math.round(12 * control.ks)
                room: surface.width - 8; text: qsTr("BACK WALL"); px: control.page.ts(14); air: 0.2; color: "#4A4A55"
            }
            Words
            {
                anchors.horizontalCenter: parent.horizontalCenter; y: surface.height - height - Math.round(12 * control.ks)
                room: surface.width - 8; text: qsTr("DJ"); px: control.page.ts(14); air: 0.2; color: "#4A4A55"
            }
            Drawing
            {
                objectName: "controlHand"
                anchors.centerIn: parent
                visible: !dot.visible && !stripe.visible
                width: Math.round(84 * control.ks)
                kind: "hand"; ink: "#2B2B35"; pen: 1.4
            }
            Rectangle { visible: dot.visible; x: dot.x + dot.width / 2 - 1; width: 2; height: parent.height; color: "#2C2C36" }
            Rectangle { visible: dot.visible; y: dot.y + dot.height / 2 - 1; height: 2; width: parent.width; color: "#2C2C36" }
            Rectangle
            {
                id: dot
                objectName: "controlDot"
                visible: false
                width: Math.round(92 * control.ks); height: width; radius: width / 2
                color: control.tone
                function place(now)
                {
                    var f = surfFin.down, s = control.spot, there = f || s.x !== undefined
                    visible = there
                    if (!there) return
                    x = (f ? surface.sx(surfFin.px) : s.x) * surface.width - width / 2
                    y = (1 - (f ? surface.sy(surfFin.py) : s.y)) * surface.height - height / 2
                    opacity = f || s.down === true ? 1 : 0.6
                }
                Connections { target: control; function onStep(now) { dot.place(false) } }
            }
            // a throw: the line runs over the surface as the wave runs through the room
            function wave(x, y, x2, y2, ms)
            {
                if (ms <= 0) return
                stripe.a = Qt.point(x * width, (1 - y) * height); stripe.b = Qt.point(x2 * width, (1 - y2) * height)
                stripe.from = Date.now(); stripe.ms = ms
                stripe.rotation = Math.atan2(stripe.b.y - stripe.a.y, stripe.b.x - stripe.a.x) * 180 / Math.PI + 90
                stripe.place(stripe.from)
                control.wake(ms + 60)
            }
            Rectangle
            {
                id: stripe
                objectName: "controlStripe"
                property point a: Qt.point(0, 0)
                property point b: Qt.point(0, 0)
                property double from: 0
                property int ms: 0
                visible: false
                width: 2 * (surface.width + surface.height); height: Math.max(12, Math.round(26 * control.ks))
                antialiasing: true
                color: control.partner
                function place(now)
                {
                    var t = ms > 0 ? (now - from) / ms : 1
                    visible = t < 1
                    if (!visible) { ms = 0; return }
                    x = a.x + (b.x - a.x) * t - width / 2
                    y = a.y + (b.y - a.y) * t - height / 2
                }
                Connections { target: control; function onStep(now) { if (stripe.ms > 0) stripe.place(now) } }
            }
            Mark { of: [ "control:touch-x", "control:touch-y", "control:throw-away", "control:throw-back", "control:throw-left", "control:throw-right" ] }

            // MIDI LEARN: the surface's own targets, by name, and the two of WAIT FOR that stand on LOOK only while it waits
            Rectangle
            {
                anchors.fill: parent
                visible: control.page.midiLearnOn
                color: surface.color; radius: surface.radius
                Repeater
                {
                    model: [ { t: "control:throw-away",  a: qsTr("THROW"), b: qsTr("TO BACK WALL") },         { t: "control:throw-back",  a: qsTr("THROW"), b: qsTr("TO DJ") },
                             { t: "control:throw-left",  a: qsTr("THROW"), b: qsTr("LEFT") },         { t: "control:throw-right", a: qsTr("THROW"), b: qsTr("RIGHT") },
                             { t: "control:touch-x",     a: qsTr("TOUCH"), b: qsTr("LEFT \u2013 RIGHT") }, { t: "control:touch-y", a: qsTr("TOUCH"), b: qsTr("DJ \u2013 BACK WALL") },
                             { t: "control:clear",       a: qsTr("WAIT FOR"), b: qsTr("CLEAR") },     { t: "control:the1",        a: qsTr("WAIT FOR"), b: qsTr("ON THE 1") } ]
                    Rectangle
                    {
                        objectName: modelData.t
                        readonly property real gap: control.g
                        width: Math.floor((surface.width - 3 * gap) / 2); height: Math.floor((surface.height - 5 * gap) / 4)
                        x: gap + (index % 2) * (width + gap); y: gap + Math.floor(index / 2) * (height + gap)
                        radius: control.page.tileR
                        color: control.page.cBtn
                        // under the tag in its corner
                        Column
                        {
                            anchors.horizontalCenter: parent.horizontalCenter; y: Math.round((parent.height - height) * 0.68)
                            Words { anchors.horizontalCenter: parent.horizontalCenter; room: surface.width / 2 - 20; text: modelData.a; px: control.page.ts(12); air: 0.04; color: control.page.cSoft }
                            Words { anchors.horizontalCenter: parent.horizontalCenter; room: surface.width / 2 - 20; text: modelData.b; px: control.page.ts(14); air: 0.02; color: control.page.cInk }
                        }
                    }
                }
            }
        }

        // ------------------------------------------------ BALL and WAIT FOR, under it
        Tap
        {
            id: ballTile
            objectName: "control:ball"
            x: control.colX(0); y: control.rowY(6); width: control.colW(2); height: control.rowH
            can: control.plays || (control.ready && control.ball > 0)
            gold: control.ball === 2 || (control.ball === 1 && control.half)
            onTapped: control.engine.controlBall()
            Row
            {
                anchors.centerIn: parent
                spacing: Math.round(9 * control.ks)
                Drawing { anchors.verticalCenter: parent.verticalCenter; width: Math.max(18, Math.round(24 * control.ks)); kind: "ball"; pen: 2; ink: ballTile.ink }
                Words { anchors.verticalCenter: parent.verticalCenter; room: ballTile.width - Math.round(50 * control.ks); text: qsTr("BALL"); px: control.page.ts(14); air: control.page.tileAir; font.weight: Font.Bold; color: ballTile.ink }
            }
        }
        Tap
        {
            id: waitTile
            objectName: "control:wait"
            x: control.colX(2); y: control.rowY(6); width: control.colW(2); height: control.rowH
            can: control.ready && (control.waiting || control.waitFor !== "")
            gold: control.waiting
            // open already: only back to LOOK, where it is chosen
            onTapped: { if (control.waiting) Qt.callLater(control.choose); else control.engine.controlWait() }
            Column
            {
                anchors.centerIn: parent; anchors.verticalCenterOffset: control.page.midiLearnOn ? Math.round(6 * control.ks) : 0
                Words
                {
                    objectName: "controlWaitWords"
                    anchors.horizontalCenter: parent.horizontalCenter; room: waitTile.width - 8
                    text: !control.waiting ? qsTr("WAIT FOR") : control.waitCount === 1 ? qsTr("1 WAITS") : qsTr("%1 WAIT").arg(control.waitCount)
                    px: control.page.ts(13); air: 0.04; font.weight: Font.Bold; color: waitTile.ink
                }
                Words
                {
                    visible: text !== "" && !control.page.midiLearnOn       // LEARN's tag has the upper half
                    anchors.horizontalCenter: parent.horizontalCenter; room: waitTile.width - 8
                    text: !control.waiting ? control.waitFor.toUpperCase() : control.page.controlAhead(control.waitFor).toUpperCase()
                    px: control.page.ts(13); air: 0.04; font.weight: Font.Bold; color: waitTile.ink
                }
            }
        }

        // ------------------------------------------------ the pads: they hit as the finger lands
        Repeater
        {
            model: control.types.length
            Rectangle
            {
                id: tile
                readonly property string type: control.types[index] || ""
                objectName: "control:" + type
                readonly property int n: control.types.length
                readonly property bool can: control.plays && control.typesOn.indexOf(type) >= 0
                readonly property bool isHeld: padFin.down || control.held.indexOf(type) >= 0
                // two and two; the odd one last has the whole row
                readonly property bool wide: index === n - 1 && n % 2 === 1
                readonly property int row: Math.floor(index / 2)
                readonly property int tall: n > 2 ? 2 : 4
                x: control.colX(4 + (index % 2) * 3); width: control.colW(wide ? 6 : 3)
                y: control.rowY(row * tall); height: control.rowsH(tall)
                radius: control.page.tileR
                color: "#2B2B33"
                opacity: can ? 1 : 0.3
                property real glow: 0           // how much of the hit is left
                property double hitAt: 0
                property int hitMs: 0
                readonly property bool inked: glow > 0.5 && control.page.lum(control.tone) > 0.5
                readonly property color ink: inked ? "#0B0B0E" : "#FFFFFF"
                function fade(now)
                {
                    var t = hitMs > 0 ? (now - hitAt) / hitMs : 9
                    if (t > 1.5) { t = 9; hitMs = 0 }
                    glow = Math.max(padFin.down ? 0.22 : 0, t < 9 ? Math.pow(10, -Math.max(0, t)) : 0)
                }
                Connections
                {
                    target: control
                    function onHit(type, ms) { if (type !== tile.type) return; tile.hitAt = Date.now(); tile.hitMs = Math.max(60, ms); control.wake(1.5 * tile.hitMs + 60) }       // (under his finger it is drawn at once, below)
                    function onStep(now) { if (tile.glow > 0 || tile.hitMs > 0) tile.fade(now) }
                }
                Rectangle { objectName: "controlGlow:" + tile.type; anchors.fill: parent; radius: parent.radius; color: control.tone; opacity: tile.glow; visible: opacity > 0 }
                Column
                {
                    anchors.centerIn: parent
                    spacing: Math.round(8 * control.ks)
                    // drawn once in both inks: drawn anew at every hit it would cost a picture more
                    Item
                    {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.max(34, Math.round(52 * control.ks)); height: width
                        Drawing { width: parent.width; kind: tile.type; ink: "#FFFFFF"; opacity: tile.inked ? 0 : 1 }
                        Drawing { width: parent.width; kind: tile.type; ink: "#0B0B0E"; opacity: tile.inked ? 1 : 0 }
                    }
                    Words { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 12; text: tile.type.toUpperCase(); px: control.page.ts(19); color: tile.ink }
                }
                Rectangle { visible: tile.isHeld && tile.can; anchors.fill: parent; radius: parent.radius; color: "transparent"; border.width: Math.max(3, Math.round(4 * control.ks)); border.color: "#FFFFFF" }
                Mark { }
                Fingers
                {
                    id: padFin
                    on: tile.can && !control.page.midiLearnOn
                    onPressed: (x, y) => { if (ids.length > 1) control.engine.controlPad(tile.type, false); control.engine.controlPad(tile.type, true); tile.fade(Date.now()) }     // a second finger: another hit
                    onReleased: (x, y, inside) => { control.engine.controlPad(tile.type, false); control.wake(60); tile.fade(Date.now()) }
                    onGone: { control.engine.controlPad(tile.type, false); tile.fade(Date.now()) }
                    onStill: control.engine.controlPad(tile.type, true)
                }
            }
        }

        // ------------------------------------------------ AGAIN: what it has heard stands in the strip already
        Rectangle
        {
            id: again
            objectName: "control:again"
            readonly property bool can: control.ready && control.againBars > 0
            readonly property color base: control.againOn ? control.page.cGold : can ? control.page.cPick : control.page.cBtn
            readonly property color ink: control.againOn ? control.page.cGoldInk : can ? "#FFFFFF" : "#6B6B76"
            readonly property var marks: control.has && control.shown ? control.engine.controlAgainMarks : []
            property bool mine: false                       // this press did it
            property int pressAt: -4
            x: control.colX(4); y: control.rowY(4); width: control.colW(6); height: control.rowH
            radius: control.page.tileR
            color: againFin.down && can ? Qt.lighter(base, 1.25) : base
            opacity: control.ready ? 1 : 0.32
            Column
            {
                width: Math.round(176 * control.page.kw)
                anchors.verticalCenter: parent.verticalCenter
                Words { anchors.horizontalCenter: parent.horizontalCenter; room: parent.width - 12; text: qsTr("AGAIN"); px: control.page.ts(19); color: again.ink }
                Words
                {
                    objectName: "controlAgainBars"
                    visible: control.againBars > 0
                    anchors.horizontalCenter: parent.horizontalCenter; room: parent.width - 12
                    text: control.againBars === 1 ? qsTr("1 BAR") : qsTr("%1 BARS").arg(control.againBars)
                    px: control.page.ts(12); air: 0; font.weight: Font.DemiBold; color: again.ink; opacity: 0.85
                }
            }
            Rectangle
            {
                id: strip
                objectName: "controlStrip"
                x: Math.round(176 * control.page.kw); width: parent.width - x - Math.round(12 * control.ks)
                height: Math.round(0.64 * parent.height); anchors.verticalCenter: parent.verticalCenter
                radius: Math.round(6 * control.ks)
                color: "#0C0C10"
                clip: true
                function at(t) { return (0.01 + 0.976 * t) * width }
                readonly property int beats: 4 * control.againBars
                Repeater
                {
                    model: Math.max(0, strip.beats - 1)
                    Rectangle
                    {
                        readonly property bool bar: (index + 1) % 4 === 0
                        x: Math.round(strip.at((index + 1) / strip.beats)); width: bar ? 2 : 1; height: strip.height
                        color: bar ? "#5A5A66" : "#2A2A32"
                    }
                }
                Repeater
                {
                    model: again.marks.length
                    Rectangle
                    {
                        readonly property var m: again.marks[index] || ({ t: 0, k: "", w: 0 })
                        readonly property int lane: [ "bars", "strobes", "heads", "laser" ].indexOf(m.k)
                        x: Math.round(strip.at(m.t))
                        width: m.k === "touch" ? Math.max(3, Math.round(0.976 * (m.w || 0) * strip.width)) : Math.max(5, Math.round(9 * control.ks))
                        y: Math.round((lane >= 0 ? 0.04 + 0.24 * lane : m.k === "touch" ? 0.4 : 0.06) * strip.height)
                        height: Math.round((lane >= 0 ? 0.21 : m.k === "touch" ? 0.2 : 0.88) * strip.height)
                        radius: 2
                        color: control.againOn ? control.page.cGold : "#D6D6DC"
                    }
                }
                Rectangle
                {
                    id: line
                    objectName: "controlLine"
                    visible: control.againBars > 0
                    width: 3; height: strip.height
                    color: "#FFFFFF"
                    // the engine says it a few times a second; between them it runs on by itself, and stands when the music does
                    function place(now)
                    {
                        if (control.againBars < 1) return
                        var t = control.againAt + Math.min(200, now - control.againSaid) / (4 * control.againBars * control.beatMs)
                        x = Math.round(strip.at(t - Math.floor(t)))
                    }
                    Connections { target: control; function onStep(now) { line.place(now) } }
                }
            }
            Mark { ink: control.againOn ? again.ink : "#9DBAD6" }
            Fingers
            {
                id: againFin
                on: control.ready && !control.page.midiLearnOn
                onPressed: (x, y) =>
                {
                    if (ids.length > 1 || !again.can || control.page.bounced(again.pressAt)) return
                    again.mine = true
                    again.pressAt = control.page.tapTaken()
                    control.engine.controlAgain()
                    control.wake(160)
                }
                function leave() { if (again.mine) again.pressAt = control.page.tapTaken(); again.mine = false }
                onReleased: (x, y, inside) => leave()
                onGone: leave()
            }
        }

        // ------------------------------------------------ DARK TO THE 1
        Rectangle
        {
            id: darkTile
            objectName: "control:dark"
            readonly property bool on: control.darkBeats > 0
            property bool mine: false                       // this finger holds it
            property int upAt: -4
            x: control.colX(4); y: control.rowY(5); width: control.colW(3); height: control.rowsH(2)
            radius: control.page.tileR
            color: on ? "#F2F2F5" : darkFin.down ? "#1A1A1F" : "#08080A"
            opacity: control.plays ? 1 : 0.32
            Column
            {
                visible: !darkTile.on
                anchors.centerIn: parent
                Words { anchors.horizontalCenter: parent.horizontalCenter; room: darkTile.width - 12; text: qsTr("DARK"); px: control.page.ts(20); air: 0.06; height: Math.round(1.2 * px) }
                Words { anchors.horizontalCenter: parent.horizontalCenter; room: darkTile.width - 12; text: qsTr("TO THE 1"); px: control.page.ts(20); air: 0.06; height: Math.round(1.2 * px) }
            }
            Words
            {
                objectName: "controlDarkCount"
                visible: darkTile.on
                anchors.centerIn: parent; room: darkTile.width
                text: String(control.darkBeats); px: Math.round(0.9 * control.page.ts(70)); air: -0.02; color: "#0B0B0E"
            }
            Mark { ink: darkTile.on ? "#0B0B0E" : "#9DBAD6" }
            Fingers
            {
                id: darkFin
                on: control.plays && !control.page.midiLearnOn
                // (a bounce would take the dark away again)
                onPressed: (x, y) => { if (ids.length > 1 || control.page.bounced(darkTile.upAt)) return; darkTile.mine = true; control.engine.controlDark(true) }
                function leave() { if (!darkTile.mine) return; darkTile.mine = false; darkTile.upAt = control.page.tapTaken(); control.engine.controlDark(false) }
                onReleased: (x, y, inside) => leave()
                onGone: leave()
                onStill: if (darkTile.mine) control.engine.controlDark(true)
            }
        }

        // ------------------------------------------------ WIND UP: the light sinks as the room is pulled in towards the DJ
        Rectangle
        {
            id: windTile
            objectName: "control:wind"
            readonly property bool drop: control.has && control.engine.controlWindTo === "drop"
            readonly property bool inBars: control.windBeats > 8
            property real way: 0                            // never back
            x: control.colX(7); y: control.rowY(5); width: control.colW(3); height: control.rowsH(2)
            radius: control.page.tileR
            color: control.windOn ? "#08080A" : "#2B2B33"
            opacity: control.plays ? 1 : 0.32
            Connections
            {
                target: control
                function onWindOnChanged() { windTile.way = 0 }
                function onStep(now) { if (control.windOn && control.windAt > windTile.way) windTile.way = control.windAt }
            }
            Rectangle
            {
                objectName: "controlWindFill"
                visible: control.windOn
                width: parent.width; anchors.bottom: parent.bottom
                height: Math.round((1 - 0.88 * windTile.way) * parent.height)
                bottomLeftRadius: parent.radius; bottomRightRadius: parent.radius
                topLeftRadius: height > parent.height - parent.radius ? parent.radius : 0; topRightRadius: topLeftRadius
                readonly property color base: control.page.blend(Qt.color("#08080A"), control.tone, 0.58)
                color: windFin.down ? Qt.lighter(base, 1.25) : base
            }
            Words { visible: !control.windOn; anchors.centerIn: parent; room: windTile.width - 12; text: qsTr("WIND UP"); px: control.page.ts(20); air: 0.06 }
            Row
            {
                id: windCount
                objectName: "controlWindCount"
                visible: control.windOn
                anchors.centerIn: parent
                readonly property real px: Math.round(0.9 * control.page.ts(70))
                spacing: Math.round(0.3 * px)
                Words { visible: windTile.drop; anchors.verticalCenter: parent.verticalCenter; room: windTile.width / 2; text: qsTr("DROP"); px: Math.max(11, Math.round(0.36 * windCount.px)); air: 0.06 }
                Words { id: windNumber; room: windTile.width; text: String(Math.max(1, windTile.inBars ? Math.ceil(control.windBeats / 4) : control.windBeats)); px: windCount.px; air: -0.02 }
                Words { visible: windTile.inBars; anchors.verticalCenter: parent.verticalCenter; room: windTile.width / 2; text: qsTr("BARS"); px: Math.max(11, Math.round(0.36 * windCount.px)); air: 0.06 }
            }
            Mark { }
            Fingers
            {
                id: windFin
                on: control.plays && !control.page.midiLearnOn
                onPressed: (x, y) => { if (ids.length > 1) return; control.engine.controlWind(true); control.wake(160) }
                onReleased: (x, y, inside) => control.engine.controlWind(false)
                onGone: control.engine.controlWind(false)
                onStill: control.engine.controlWind(true)
            }
        }
    }

    // ================================================================ LOOK while something waits: its first row
    Item
    {
        id: waitBar
        objectName: "controlWaitBar"
        visible: control.waits
        enabled: !control.page.setupOpen && !control.page.helpOpen
        opacity: control.page.setupOpen ? 0 : 1
        x: control.pad; y: control.rowY(0); width: control.width - 2 * control.pad; height: control.rowH
        readonly property real nowW: Math.round(1.5 * control.page.autoW)
        readonly property string ahead: control.page.controlAhead(control.waitFor).toUpperCase()
        Tap
        {
            id: clearTile
            objectName: "control:clear"
            width: control.page.labW + control.cg + control.page.autoW; height: parent.height
            onTapped: control.engine.controlWaitClear()
            Words { anchors.centerIn: parent; room: clearTile.width - 8; text: qsTr("CLEAR"); px: control.page.ts(14); air: control.page.tileAir; font.weight: Font.Bold; color: clearTile.ink }
        }
        Rectangle
        {
            id: waitWords
            objectName: "controlWaitMessage"
            x: clearTile.width + control.cg; width: parent.width - x - waitBar.nowW - control.cg; height: parent.height
            radius: control.page.tileR
            color: "#3A3222"
            Row
            {
                anchors.centerIn: parent
                spacing: Math.round(0.7 * control.page.ts(17))
                Rectangle
                {
                    id: waitNumber
                    visible: control.waitCount > 0
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(height, waitNumberText.implicitWidth + control.page.ts(17)); height: Math.round(1.36 * control.page.ts(17))
                    radius: Math.round(6 * control.ks)
                    color: control.page.cGold
                    Words { id: waitNumberText; anchors.centerIn: parent; room: 60; text: String(control.waitCount); px: control.page.ts(17); air: 0.04; color: control.page.cGoldInk }
                }
                Words
                {
                    objectName: "controlWaitText"
                    anchors.verticalCenter: parent.verticalCenter
                    room: waitWords.width - Math.round(16 * control.ks) - (waitNumber.visible ? waitNumber.width + parent.spacing : 0)
                    readonly property string to: control.waitFor !== "" ? control.waitFor.toUpperCase() : qsTr("NEXT")
                    readonly property string way: waitBar.ahead !== "" ? " \u00B7 " + waitBar.ahead : ""
                    text: control.waitCount === 0 ? qsTr("PICK WHAT %1 GETS").arg(to) + way
                          : control.engine.controlWaitOnOne === true ? qsTr("FALL ON THE 1")
                          : (control.waitCount > 1 ? qsTr("WAIT FOR %1").arg(to) : qsTr("WAITS FOR %1").arg(to)) + way
                    px: control.page.ts(17); air: 0.04; color: "#F6D98A"
                }
            }
        }
        Tap
        {
            id: nowTile
            objectName: "control:the1"
            x: parent.width - waitBar.nowW; width: waitBar.nowW; height: parent.height
            can: control.waitCount > 0
            gold: control.has && control.engine.controlWaitOnOne === true
            onTapped: control.engine.controlWaitNow()
            Words { anchors.centerIn: parent; room: nowTile.width - 8; text: qsTr("ON THE 1"); px: control.page.ts(14); air: control.page.tileAir; font.weight: Font.Bold; color: nowTile.ink }
        }
    }

    // ================================================================ the button: the free place in the bottom line, right under the card
    readonly property real doorW: has ? Math.round(0.44 * width) : 0
    Rectangle
    {
        id: door
        objectName: "controlDoor"
        visible: control.has
        enabled: !control.page.setupOpen && !control.page.helpOpen
        opacity: control.page.setupOpen ? 0 : 1
        x: 0; width: control.doorW
        y: control.cardH + Math.round(0.55 * control.page.gapB)
        height: control.page.footH + control.page.gapB - Math.round(0.55 * control.page.gapB) - Math.max(3, Math.round(5 * control.ks))
        radius: control.page.tileR
        property int tappedAt: -4
        readonly property color ink: control.up ? control.page.cGoldInk : control.runs ? "#F6D98A" : control.page.cInk
        readonly property color base: control.up ? control.page.cGold : control.runs ? "#4E4229" : control.page.cBtn
        color: doorFin.down ? Qt.lighter(base, 1.3) : base
        Row
        {
            anchors.centerIn: parent
            spacing: Math.round(10 * control.ks)
            Drawing { anchors.verticalCenter: parent.verticalCenter; width: Math.max(16, Math.round(24 * control.ks)); kind: "hand"; pen: 2; ink: door.ink }
            Words
            {
                objectName: "controlDoorText"
                anchors.verticalCenter: parent.verticalCenter
                room: door.width - Math.round(60 * control.ks)
                text: qsTr("CONTROL") + (control.up ? "" : control.againOn ? " \u00B7 " + qsTr("AGAIN") : control.ball > 0 ? " \u00B7 " + qsTr("BALL") : "")
                px: control.page.ts(16); air: 0.14; color: door.ink
            }
        }
    }
    // the finger's place: the whole height of the line, and the card's edge over it. (Not inside the button: Qt looks for a
    // finger's target only where the parent is)
    Item
    {
        id: doorPlace
        visible: door.visible; enabled: door.enabled
        x: 0; width: door.width + 4
        y: control.cardH - Math.round(control.pad / 2); height: control.height - y
        Fingers
        {
            id: doorFin
            onReleased: (x, y, inside) => { if (!inside || control.page.bounced(door.tappedAt)) return; Qt.callLater(control.turn); door.tappedAt = control.page.tapTaken() }
        }
    }
    // MIDI LEARN has every tap on the page: one on the button turns the card, so that its pads can be learned
    function learnTap(from, x, y)
    {
        if (!has) return false
        var p = from.mapToItem(doorPlace, x, y)
        if (p.x < 0 || p.y < 0 || p.x > doorPlace.width || p.y > doorPlace.height) return false
        Qt.callLater(turn)
        return true
    }
}
