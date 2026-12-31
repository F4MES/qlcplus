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
// TRACK_APP_CONTROL2_R713: CONTROL has two pages. This card is LAMPS; PLACES is TrackControlPlaces.qml, and the key with two dots beside the button
// turns between them. The surface of both is the room itself (TrackControlRoom.qml). An engine without page 2: no key.
//
// TRACK_APP_HANDS_R714: and a third, HANDS (TrackControlHands.qml), and TWO FINGERS in the room of all three (TrackControlTwo.qml). An engine
// without page 3: two dots, and a second finger does nothing.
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
    // TRACK_APP_CONTROLSTART_R719: over the start scene he plays too, but for what needs the engine's own looks (NEXT LOOK, FLIP, WAIT FOR); and why
    // the keys are dimmed when they are. An engine without controlWhy: no word, as before
    readonly property bool starts: has && engine.controlWhy !== undefined && engine.startScene === true
    readonly property string why: !has || engine.controlWhy === undefined || plays || countIs !== "" ? "" : ready ? qsTr("NO TRACK PLAYING") : engine.controlWhy
    readonly property var types: has ? engine.controlTypes : []
    readonly property var typesOn: has ? engine.controlOn : []
    readonly property var held: has ? engine.controlHeld : []
    readonly property int darkBeats: has ? engine.controlDarkBeats : 0
    readonly property bool darkDrop: has && engine.controlDarkDrop === true        // TRACK_APP_LANDDROP_R726
    readonly property int againBars: has ? engine.controlAgainBars : 0
    readonly property bool againOn: has && engine.controlAgainOn === true
    readonly property bool windOn: has && engine.controlWindOn === true
    readonly property int windBeats: has ? engine.controlWindBeats : 0
    readonly property int ball: has ? engine.controlBallState : 0
    readonly property bool waiting: has && engine.controlWaiting === true
    readonly property string waitFor: has ? engine.controlWaitFor : ""
    readonly property int waitCount: has ? engine.controlWaitCount : 0
    // TRACK_APP_CONTROL2_R713: page 2
    readonly property bool two: has && engine.controlPlaces !== undefined
    readonly property int tapMs: two ? engine.controlTapMs : 440               // shorter is a tap: it stays
    readonly property int crowd: two ? engine.controlCrowdState : 0             // 0 off, 1 on, 2 on its way out
    readonly property int roof: two ? engine.controlRoofState : 0
    readonly property int flip: two ? engine.controlFlipState : 0
    readonly property bool flipped: two && engine.controlFlipped === true       // the lamps are changed over in this beat
    property bool flipSeen: false                                               // ... they have been, since he asked for it
    onFlippedChanged: if (flipped) flipSeen = true
    onFlipChanged: if (flip === 0) flipSeen = false
    // the spot whose light is on (0 none), and the one that goes out on the 1
    function spotIn(state) { var l = two ? engine.controlSpots : []; for (var i = 0; i < l.length; i++) if (l[i].state === state) return l[i].n; return 0 }
    readonly property int spotOn: spotIn(1)
    readonly property int spotGoes: spotIn(2)
    // everything of his that goes on by itself, and whether it waits for the beat it is given back on (0 no, 1 it runs, 2 it goes)
    readonly property var going: two && engine.controlGoing !== undefined ? engine.controlGoing : []
    function goes(what) { for (var i = 0; i < going.length; i++) if (going[i].what === what) return going[i].state; return 0 }
    // TRACK_APP_LANDDROP_R726: the beats to the drop it waits for (0: it waits for none)
    function dropIn(what) { for (var i = 0; i < going.length; i++) if (going[i].what === what) return going[i].drop || 0; return 0 }
    readonly property bool leaves: { for (var i = 0; i < going.length; i++) if (going[i].state === 2) return true; return false }
    readonly property int line: two && engine.controlFigure.points !== undefined ? engine.controlFigure.state : 0
    // TRACK_APP_HANDS_R714: page 3
    readonly property bool three: two && engine.controlKeys !== undefined && engine.controlKeys.length > 0
    readonly property var handWords: [ "TWO FINGERS", "ROULETTE", "FIRE", "BOUNCE", "SWING", "SPIN", "HARP", "PILLAR", "SNAKE", "THUNDER", "HOP", "GAMES" ]
    // TRACK_APP_MIDNIGHT_R717, TRACK_APP_ONTOP_R717: two that need no music. An engine without them: no key
    readonly property bool hasNight: has && engine.controlMidnightReady !== undefined
    readonly property bool nightReady: hasNight && engine.controlMidnightReady === true
    readonly property var count: hasNight && engine.controlCount ? engine.controlCount : ({})       // { state, left, frac }, or nothing
    readonly property string countIs: count.state !== undefined ? count.state : ""
    readonly property int countLeft: count.left !== undefined ? count.left : 0
    readonly property bool hasTop: has && engine.controlOnTop !== undefined
    readonly property bool onTop: hasTop && engine.controlOnTop === true
    readonly property bool hasWhite: hasTop && engine.controlWhite !== undefined        // TRACK_APP_WHITE_R718
    readonly property bool white: hasWhite && engine.controlWhite === true

    // ---------------------------------------------------------------- which side is up. Forgotten when the app closes
    property bool up: false                     // the CONTROL card
    property bool second: false                 // ... its second page: it opens on the one he left
    property bool third: false                  // ... its third (TRACK_APP_HANDS_R714)
    readonly property bool threeUp: three && third
    readonly property bool twoUp: two && second && !threeUp
    function leaf()
    {
        if (threeUp) { second = false; third = false }
        else if (twoUp && three) third = true
        else second = !second
        wake(200)
    }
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
        if (crowd === 1) l.push(qsTr("CROWD"))
        if (roof === 1) l.push(qsTr("ROOF"))
        if (spotOn > 0) l.push(qsTr("SPOT"))
        if (line === 1) l.push(qsTr("DRAW"))
        if (flip === 1) l.push(qsTr("FLIP"))
        if (three) for (var i = 0; i < handWords.length; i++) if (goes(handWords[i]) === 1) l.push(handWords[i])       // TRACK_APP_HANDS_R714
        if (waiting) l.push(qsTr("WAIT FOR"))
        if (white) l.push(qsTr("WHITE"))                    // TRACK_APP_WHITE_R718
        if (onTop) l.push(qsTr("ON TOP"))                   // TRACK_APP_ONTOP_R717
        return l
    }
    function giveBack()
    {
        if (waiting) engine.controlWaitClear()              // first: until then the tiles' calls wait too
        if (againOn) engine.controlAgain()
        if (ball > 0) engine.controlBall()
        if (crowd === 1) engine.controlCrowd(false, false)
        if (roof === 1) engine.controlRoof(false, false)
        if (spotOn > 0) engine.controlSpotGo(spotOn, false)
        if (line === 1) engine.controlDrawStop()
        if (flip === 1) engine.controlFlip(false, false)
        if (three)                                          // TRACK_APP_HANDS_R714: what runs, and the key
        {
            for (var i = 0; i < handWords.length; i++) if (goes(handWords[i]) === 1) engine.controlEnd(handWords[i])
            if (engine.controlKey !== "") engine.controlChoose("")
        }
        if (white) engine.controlWhite = false              // TRACK_APP_WHITE_R718
        if (onTop) engine.controlOnTop = false              // TRACK_APP_ONTOP_R717. (Last: what ran steps back once more with it.) MIDNIGHT is his alone to end
    }

    // ---------------------------------------------------------------- the grid: ten columns over LOOK's seven rows
    readonly property real pad: page.cardPad
    readonly property real cg: page.cg
    readonly property real g: page.g
    readonly property real rowH: page.rowH
    readonly property real ks: page.ks
    readonly property real doorX: page && look ? look.x : 0          // in the page's column
    // TRACK_APP_CONTROL2_R713 (Tobias 12-25 19:45: "goer waveformen lille naar man aabner control ... og control siden saa stikker lidt op over resten"):
    // open it is so much higher than LOOK, and its top is under the waveform card's row of names (TrackView says how much)
    property real rise: 0
    readonly property real lowY: has ? rise : 0                     // where LOOK's card begins
    readonly property real cardH: page.deckH + lowY
    property real grown: shown ? 1 : 0
    Behavior on grown { enabled: control.shown && control.page.animate === true; NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
    // it comes up from LOOK's height: what is in it stands where it will stand
    Item
    {
        id: stage
        objectName: "controlStage"
        width: parent.width; y: Math.round(control.lowY * (1 - control.grown)); height: control.cardH - y
        clip: control.grown < 1
        Item { id: stageIn; width: parent.width; height: control.cardH; y: -stage.y }
    }
    readonly property real col: (width - 2 * pad - 9 * cg) / 10
    function colX(i) { return pad + i * (col + cg) }
    function colW(n) { return n * col + (n - 1) * cg }
    function rowY(i) { return pad + i * (rowH + g) }
    function rowsH(n) { return n * rowH + (n - 1) * g }
    // ---- WHERE EVERYTHING STANDS (TRACK_APP_CONTROL2_R713; Tobias 12-25: "rummet ... saa stort som muligt paa siden, saa maa knapperne vaere lidt mindre", r27/LAYOUT.md
    // section 4). The same on every page here, what is a page's own under it (page 2's at the top of TrackControlPlaces.qml), and nowhere else.
    // The room at the left, as high as the card; beside it a strip exactly as long: a finger's height in it is its height in the room; then the
    // keys, from below: DARK, the block of what is hit in time, AGAIN, and what is left on top is each page's own
    readonly property real guard: 10                                // so much of the strip belongs to the room (a finger that misses its wall)
    readonly property real playH: Math.max(100, Math.round(0.155 * (cardH - 2 * pad)))                 // a row that is played
    readonly property real darkH: Math.round((hasWhite ? 0.24 : 0.155) * (cardH - 2 * pad))
    readonly property rect atFloor: Qt.rect(0, 0, Math.round(0.625 * cardH), cardH)
    readonly property rect atStrip: Qt.rect(atFloor.width + g, 0, ks > 0.8 ? Math.round(68 * page.kw) : 48, cardH)
    readonly property real keyX: atStrip.x + atStrip.width + g
    readonly property real keyW: width - pad - keyX
    readonly property rect atBlock: Qt.rect(keyX, cardH - pad - darkH - 2 * g - 2 * playH, keyW, 2 * playH + g)
    readonly property rect atDarkRow: Qt.rect(keyX, atBlock.y + atBlock.height + 18, keyW, darkH + g - 18)       // 18 away from what is played: hit too low it would be dark
    // TRACK_APP_CTLROWS_R743 (Tobias 12-31: "svaere at ramme med fingeren"): two and two, each half as wide as the keys over them: DARK and SLOW MO, under them WHITE and ON TOP.
    // (An engine without WHITE: DARK, SLOW MO and ON TOP in the one row)
    readonly property bool darkTwo: hasTop && hasWhite
    readonly property int upN: hasTop && !darkTwo ? 4 : 3
    readonly property real darkRowH: darkTwo ? Math.round((atDarkRow.height - g) / 2) : atDarkRow.height
    readonly property rect atDarkUp: Qt.rect(atDarkRow.x, atDarkRow.y, atDarkRow.width, darkRowH)
    readonly property rect atDarkLow: Qt.rect(atDarkRow.x, atDarkRow.y + atDarkRow.height - darkRowH, atDarkRow.width, darkRowH)
    readonly property rect atDark: beside(atDarkUp, 0, upN, cg)
    readonly property rect atSlow: beside(atDarkUp, 1, upN, cg)
    readonly property rect atBlinder: beside(atDarkUp, 2, upN, cg)       // TRACK_APP_BLINDER_R745: three in the upper row
    readonly property rect atWhite: beside(atDarkLow, 0, 2, cg)
    readonly property rect atTop: darkTwo ? beside(atDarkLow, 1, 2, cg) : beside(atDarkUp, 3, 4, cg)
    readonly property real freeH: atBlock.y - g - pad               // over the block
    readonly property real inkH: Math.max(44, Math.round(0.21 * (freeH - 2 * g - cg)))                 // two rows (page 2's colours stood in them until R727) and one ...
    readonly property real standH: Math.round(0.30 * (freeH - 2 * g - cg))
    readonly property real againH: freeH - 2 * g - cg - 2 * inkH - standH                              // ... and AGAIN has the rest
    readonly property rect atAgain: Qt.rect(keyX, atBlock.y - g - againH, keyW, againH)
    readonly property rect atOwn: Qt.rect(keyX, pad, keyW, atAgain.y - g - pad)
    // the i'th of n beside each other in r, whole pixels
    function beside(r, i, n, gap) { var w = (r.width - (n - 1) * gap) / n, a = Math.round(r.x + i * (w + gap)); return Qt.rect(a, r.y, Math.round(r.x + i * (w + gap) + w) - a, r.height) }
    // page 1's own
    readonly property rect atWait: Qt.rect(atOwn.x, atOwn.y, atOwn.width, Math.round((atOwn.height - g) / 2))
    readonly property rect atBallRow: Qt.rect(atOwn.x, atWait.y + atWait.height + g, atOwn.width, atOwn.height - g - atWait.height)
    readonly property rect atBall: hasNight ? beside(atBallRow, 0, 2, cg) : atBallRow                   // TRACK_APP_MIDNIGHT_R717: half and half
    readonly property rect atNight: beside(atBallRow, 1, 2, cg)
    // the pads two and two; the odd one last has the whole row
    function atPad(i, n)
    {
        var rows = n > 2 ? 2 : 1, h = (atBlock.height - (rows - 1) * g) / rows, y = atBlock.y + Math.floor(i / 2) * (h + g)
        return beside(Qt.rect(atBlock.x, y, atBlock.width, h), i === n - 1 && n % 2 === 1 ? 0 : i % 2, i === n - 1 && n % 2 === 1 ? 1 : 2, cg)
    }
    readonly property color tone: engine && engine.currentColour ? page.swatch(engine.currentColour) : "#3D86C4"        // the room's, as RIG's faders
    readonly property color partner: engine && engine.flashHue ? page.swatch(engine.flashHue) : tone                    // ... and the look's second one
    readonly property real beatMs: manager && manager.engineTempo > 40 ? 60000 / manager.engineTempo : manager && manager.liveBpm > 40 ? 60000 / manager.liveBpm : 480

    // ---------------------------------------------------------------- fingers taken away
    signal cut()
    property bool stops: false                  // TRACK_APP_HANDS_R714: it is only the deck that stops: LASER needs no beat, its fingers stay
    onPlaysChanged: if (!plays) { stops = true; cut(); stops = false }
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

    // TRACK_APP_COLOURS_R727 (Tobias 12-27, idea A): a colour carried out of its tile over LIVE (TrackControlAhead.qml): where in the room the finger is, on the page
    // that is up (null: not over it), and how many hang over it now - the lamps step back for them as for a finger
    property int inkOver: 0
    readonly property Item inkRoom: threeUp ? (hands.item ? hands.item.room : null) : twoUp ? (places.item ? places.item.room : null) : floor
    function inkAt(item, x, y)
    {
        if (!live || inkRoom === null) return null
        var p = item.mapToItem(inkRoom, x, y)
        return p.x < 0 || p.y < 0 || p.x > inkRoom.width || p.y > inkRoom.height ? null : Qt.point(inkRoom.inX(p.x), inkRoom.inY(p.y))
    }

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
    readonly property bool blinks: (waits && waitCount > 0) || (live && ball === 1) || (live && countIs === "armed") || (live && (leaves || (twoUp && (crowd === 2 || roof === 2 || flip === 1 || spotGoes > 0))))
    onBlinksChanged: half = true
    readonly property int beat: page.currentBeat
    onBeatChanged: if (blinks) { half = true; halves.restart() }
    Timer { id: halves; interval: control.beatMs / 2; repeat: true; running: control.blinks; onTriggered: control.half = !control.half }

    // ================================================================ pieces
    // (in files of their own since both pages have them: TRACK_APP_CONTROL2_R713)
    component Words: TrackControlWords { }
    component Drawing: TrackControlDrawing { }
    component Mark: TrackControlMark { host: control }
    component Fingers: TrackControlFingers { host: control }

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
        parent: stageIn
        objectName: "controlCard"
        width: parent.width; height: control.cardH
        visible: control.shown && !control.twoUp && !control.threeUp
        enabled: control.live
        opacity: control.page.setupOpen ? 0 : 1
        color: control.page.cCard
        radius: Math.round(14 * control.ks)

        // ------------------------------------------------ the surface: the light is where the finger is, a flick throws it
        Rectangle
        {
            id: surface
            objectName: "controlSurface"
            x: control.atFloor.x; y: control.atFloor.y; width: control.atFloor.width; height: control.atFloor.height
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
            property bool walks: false          // the light is with it (not: it is on a chip)
            property real chipX: 0
            property real chipY: 0
            // (TRACK_APP_CONTROL2_R713: it is the room, in its own proportions: a place on the drawing is that place in the room, and beyond a wall
            // the nearest place on it counts. How fast he goes is told by his finger alone, also where it has left the walls)
            function sx(x) { return floor.inX(x) }
            function sy(y) { return floor.inY(y) }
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
                var vx = (z[1] - a[1]) / dt * 1000, vy = (z[2] - a[2]) / dt * 1000, v = floor.swing(vx, vy)
                var still = (rest >= 0 ? rest : now - z[0]) > 130
                var way = floor.swing(z[1] - x0, z[2] - y0), ex = Math.max(0, Math.min(1, z[1])), ey = Math.max(0, Math.min(1, z[2]))
                if (!still && v > 0.9 && way > 0.1) control.engine.controlThrow(x0, y0, vx, vy, v > 2.2)
                else control.engine.controlTouch(2, ex, ey)
                control.read()
                dot.place(true)
                control.wake(160)
            }
            function begin(x, y, phase)
            {
                var a = sx(x), b = sy(y)
                lifted = false; trace = []; downAt = Date.now(); x0 = a; y0 = b
                walks = true
                put(floor.rawX(x), floor.rawY(y))
                control.engine.controlTouch(phase, a, b)
                dot.place(true)
            }
            Fingers
            {
                id: surfFin
                parent: surfPlace
                // (a deck that stands still: only a chip can be tapped)
                on: (control.plays || (chips.count > 0 && !surface.walks)) && !control.page.midiLearnOn
                onPressed: (x, y) =>                                                        // one finger at a time ...
                {
                    if (ids.length > 1) { chips.tap(chips.at(x, y)); return }               // (the other hand on a chip)
                    surface.walks = false
                    surface.chipX = x; surface.chipY = y
                    chips.pressed = chips.at(x, y)
                    if (chips.pressed === "" && control.plays) surface.begin(x, y, 0)
                }
                onNext: (x, y) =>                                                           // ... he walks with two: the light goes over to the one that is left
                {
                    if (both.has) return                                                    // (but for TWO FINGERS: that one does nothing more)
                    var on = surface.walks
                    chips.pressed = ""
                    if (control.plays) surface.begin(x, y, on ? 1 : 0)
                }
                onMoved: (x, y) =>
                {
                    if (chips.pressed !== "")
                    {
                        // a stroke that begins on a chip is still a stroke
                        if (Math.abs(x - surface.chipX) + Math.abs(y - surface.chipY) < 0.054 * floor.hand1) return
                        chips.pressed = ""
                        if (control.plays) surface.begin(surface.chipX, surface.chipY, 0)
                    }
                    if (!surface.walks || !surface.put(floor.rawX(x), floor.rawY(y))) return
                    control.engine.controlTouch(1, surface.sx(x), surface.sy(y))
                    dot.place(false)                                    // the ring goes with the finger, not with the clock
                    control.wake(100)
                }
                onReleased: (x, y, inside) =>
                {
                    var chip = chips.pressed
                    chips.pressed = ""
                    if (chip !== "") chips.tap(chip)
                    else if (surface.walks) { surface.lifted = true; Qt.callLater(surface.decide, -1, -1) }
                    surface.walks = false
                }
                onGone:
                {
                    chips.pressed = ""; surface.lifted = false
                    if (surface.walks) control.engine.controlTouch(3, surface.sx(px), surface.sy(py))
                    surface.walks = false
                    control.read()
                    dot.place(true)
                }
                onStill: if (surface.walks) control.engine.controlTouch(1, surface.sx(px), surface.sy(py))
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

            // TRACK_APP_HANDS_R714: a second finger, and all the heads stand between the two. No throw comes of it
            TrackControlTwo
            {
                id: both
                host: control; fin: surfFin; floor: floor; chips: chips
                first: surface.walks
                onBegins: { surface.walks = false; surface.lifted = false; surface.trace = []; chips.pressed = ""; dot.place(true) }
            }

            // ---- what is drawn on it: the room, with the light that is in it now, and over it what is his
            TrackControlRoom
            {
                id: floor
                anchors.fill: parent
                host: control
                seen: card.visible && control.live && !control.page.midiLearnOn
                finger: surfFin.down || control.inkOver > 0
                hand: dot.visible
                pool: control.spot.pool > 0 ? control.spot.pool : 0
                chips: chips.count > 0
                // between the pixels a flick had on the low card and as many times more as the room has grown: a big room is drawn on faster too
                hand1: Math.sqrt(control.rowsH(6) * roomH)
                marks.hand: dot.visible ? 1 : 0
                marks.resting: dot.opacity < 1
                // where the light is, over the whole floor: his finger hides the place itself
                Rectangle { visible: dot.visible; x: Math.round(dot.u * parent.width) - 1; width: 2; height: parent.height; color: "#FFFFFF"; opacity: 0.16 }
                Rectangle { visible: dot.visible; y: Math.round((1 - dot.v) * parent.height) - 1; height: 2; width: parent.width; color: "#FFFFFF"; opacity: 0.16 }
                // a throw's line (below)
                Rectangle
                {
                    id: stripe
                    objectName: "controlStripe"
                    property point a: Qt.point(0, 0)
                    property point b: Qt.point(0, 0)
                    property double from: 0
                    property int ms: 0
                    visible: false
                    width: 2 * (surface.width + surface.height); height: Math.max(10, Math.round(22 * control.ks))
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
            }
            // the light under his finger, and where he left it: TrackRoomMarks draws the ring, this knows where
            Item
            {
                id: dot
                objectName: "controlDot"
                property real u: 0
                property real v: 0
                visible: false
                width: 2 * floor.marks.reach; height: width
                x: floor.atX(u) - width / 2; y: floor.atY(v) - height / 2
                function place(now)
                {
                    // (page 2's light is page 2's)
                    var f = surfFin.down && surface.walks, s = control.spot, there = f || (s.x !== undefined && s.page !== 2)
                    visible = there
                    if (!there) return
                    u = f ? surface.sx(surfFin.px) : s.x
                    v = f ? surface.sy(surfFin.py) : s.y
                    opacity = f || s.down === true ? 1 : 0.6
                    floor.marks.finger = Qt.point(u, v)
                }
                Connections { target: control; function onStep(now) { dot.place(false) } }
            }
            // a throw: the line runs over the surface as the wave runs through the room
            function wave(x, y, x2, y2, ms)
            {
                if (ms <= 0) return
                stripe.a = Qt.point(x * floor.roomW, (1 - y) * floor.roomH); stripe.b = Qt.point(x2 * floor.roomW, (1 - y2) * floor.roomH)
                stripe.from = Date.now(); stripe.ms = ms
                stripe.rotation = Math.atan2(stripe.b.y - stripe.a.y, stripe.b.x - stripe.a.x) * 180 / Math.PI + 90
                stripe.place(stripe.from)
                control.wake(ms + 60)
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
                    id: learn
                    model: (control.hasNight ? [ { t: "control:count-in", a: qsTr("MIDNIGHT"), b: qsTr("TO THE DROP") } ] : []).concat([   // TRACK_APP_MIDNIGHT_R717
                             { t: "control:throw-away",  a: qsTr("THROW"), b: qsTr("TO BACK WALL") },         { t: "control:throw-back",  a: qsTr("THROW"), b: qsTr("TO DJ") },
                             { t: "control:throw-left",  a: qsTr("THROW"), b: qsTr("LEFT") },         { t: "control:throw-right", a: qsTr("THROW"), b: qsTr("RIGHT") },
                             { t: "control:touch-x",     a: qsTr("TOUCH"), b: qsTr("LEFT \u2013 RIGHT") }, { t: "control:touch-y", a: qsTr("TOUCH"), b: qsTr("DJ \u2013 BACK WALL") },
                             { t: "control:clear",       a: qsTr("WAIT FOR"), b: qsTr("CLEAR") },     { t: "control:the1",        a: qsTr("WAIT FOR"), b: qsTr("ON THE 1") } ])
                    Rectangle
                    {
                        objectName: modelData.t
                        readonly property real gap: control.g
                        readonly property int rows: Math.ceil(learn.count / 2)
                        width: Math.floor((surface.width - 3 * gap) / 2); height: Math.floor((surface.height - (rows + 1) * gap) / rows)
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

        // the finger's place reaches over the gap and WIND UP's first 10 pixels: a finger that aims at the wall never winds the room up
        Item { id: surfPlace; objectName: "controlSurfacePlace"; z: 2; x: surface.x; y: surface.y; width: control.atStrip.x + control.guard - x; height: surface.height }

        // ------------------------------------------------ what was begun on the other page has no key here (r23/GIVEBACK.md)
        TrackControlChips
        {
            id: chips
            objectName: "controlChips"
            host: control
            keys: control.hasNight ? [ "AGAIN", "BALL", "MIDNIGHT" ] : [ "AGAIN", "BALL" ]
            x: surface.x; y: surface.y; width: surface.width; height: surface.height
            visible: !control.page.midiLearnOn
            faint: surface.walks
        }

        // ------------------------------------------------ BALL and WAIT FOR, under it
        Tap
        {
            id: ballTile
            objectName: "control:ball"
            x: control.atBall.x; y: control.atBall.y; width: control.atBall.width; height: control.atBall.height
            can: control.plays || (control.ready && control.ball > 0)
            // on its way in and on its way out it blinks; tapped while it goes: at once
            gold: control.ball > 0 && ((control.ball === 2 && control.goes("BALL") !== 2) || control.half)
            onTapped: { if (control.goes("BALL") === 2) control.engine.controlEnd("BALL"); else control.engine.controlBall() }
            Row
            {
                anchors.centerIn: parent
                spacing: Math.round(9 * control.ks)
                Drawing { anchors.verticalCenter: parent.verticalCenter; width: Math.max(18, Math.round(24 * control.ks)); kind: "ball"; pen: 2; ink: ballTile.ink }
                Words { anchors.verticalCenter: parent.verticalCenter; room: ballTile.width - Math.round(50 * control.ks); text: qsTr("BALL"); px: control.page.ts(17); air: control.page.tileAir; font.weight: Font.Bold; color: ballTile.ink }
            }
        }
        // TRACK_APP_MIDNIGHT_R717, beside it
        Loader
        {
            x: control.atNight.x; y: control.atNight.y; width: control.atNight.width; height: control.atNight.height
            active: control.hasNight
            sourceComponent: TrackControlMidnight { host: control }
        }
        Tap
        {
            id: waitTile
            objectName: "control:wait"
            x: control.atWait.x; y: control.atWait.y; width: control.atWait.width; height: control.atWait.height
            can: control.ready && (control.waiting || control.waitFor !== "") && !control.starts
            gold: control.waiting
            // open already: only back to LOOK, where it is chosen
            onTapped: { if (control.waiting) Qt.callLater(control.choose); else control.engine.controlWait() }
            Column
            {
                anchors.centerIn: parent; anchors.verticalCenterOffset: control.page.midiLearnOn ? Math.round(6 * control.ks) : 0
                Words
                {
                    objectName: "controlWaitWords"
                    anchors.horizontalCenter: parent.horizontalCenter; room: waitTile.width - 16
                    text: !control.waiting ? qsTr("WAIT FOR") + (control.page.midiLearnOn || control.waitFor === "" ? "" : " " + control.waitFor.toUpperCase()) : control.waitCount === 1 ? qsTr("1 WAITS") : qsTr("%1 WAIT").arg(control.waitCount)
                    px: control.page.ts(17); air: 0.04; font.weight: Font.Bold; color: waitTile.ink
                }
                Words
                {
                    visible: control.waiting && text !== "" && !control.page.midiLearnOn       // LEARN's tag has the upper half
                    anchors.horizontalCenter: parent.horizontalCenter; room: waitTile.width - 8
                    text: !control.waiting ? control.waitFor.toUpperCase() : control.page.controlAhead(control.waitFor).toUpperCase()
                    px: control.page.ts(17); air: 0.04; font.weight: Font.Bold; color: waitTile.ink
                }
            }
        }

        // TRACK_APP_LASERSWITCH_R712: the LASER pad is dimmed (controlOn has no "laser") while RIG's CONTROL key for it is off: why
        Item
        {
            objectName: "controlLaserOff"
            readonly property int at: control.types.indexOf("laser")
            readonly property rect pad: control.atPad(Math.max(0, at), control.types.length)
            visible: at >= 0 && control.has && control.engine.aniControlOn === false && !control.page.midiLearnOn
            z: 1
            x: pad.x; y: pad.y; width: pad.width; height: pad.height
            Words
            {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom; anchors.bottomMargin: Math.max(3, Math.round(4 * control.ks))
                room: parent.width - 12
                text: qsTr("LASER OFF \u00B7 RIG"); px: control.page.ts(13); air: 0.04; color: control.page.cSoft
            }
        }

        // ------------------------------------------------ the pads: they hit as the finger lands
        Repeater
        {
            model: control.types.length
            TrackControlPad
            {
                objectName: "control:" + type
                host: control
                type: control.types[index] || ""
                can: control.plays && control.typesOn.indexOf(type) >= 0
                readonly property rect at: control.atPad(index, control.types.length)
                x: at.x; y: at.y; width: at.width; height: at.height
                iconPx: Math.max(34, Math.round(52 * control.ks)); px: control.page.ts(19); gap: Math.round(8 * control.ks)
            }
        }

        // ------------------------------------------------ AGAIN: what it has heard stands in the strip already
        TrackControlAgain
        {
            host: control
            seen: card.visible
            x: control.atAgain.x; y: control.atAgain.y; width: control.atAgain.width; height: control.atAgain.height
        }

        // ------------------------------------------------ DARK TO THE 1
        TrackControlDark { host: control; x: control.atDark.x; y: control.atDark.y; width: control.atDark.width; height: control.atDark.height }
        TrackControlSlow { host: control; x: control.atSlow.x; y: control.atSlow.y; width: control.atSlow.width; height: control.atSlow.height }     // TRACK_APP_SLOWMO_R742
        TrackControlBlinder { host: control; x: control.atBlinder.x; y: control.atBlinder.y; width: control.atBlinder.width; height: control.atBlinder.height }     // TRACK_APP_BLINDER_R745
        TrackControlWhite { host: control; visible: control.hasWhite; x: control.atWhite.x; y: control.atWhite.y; width: control.atWhite.width; height: control.atWhite.height }     // TRACK_APP_WHITE_R718
        TrackControlTop { host: control; visible: control.hasTop; x: control.atTop.x; y: control.atTop.y; width: control.atTop.width; height: control.atTop.height }     // TRACK_APP_ONTOP_R717

        // ------------------------------------------------ WIND UP: the light sinks as the room is pulled in towards the DJ
        Rectangle
        {
            id: windTile
            objectName: "control:wind"
            readonly property bool drop: control.has && control.engine.controlWindTo === "drop"
            readonly property bool inBars: control.windBeats > 8
            property real way: 0                            // never back
            x: control.atStrip.x; y: control.atStrip.y; width: control.atStrip.width; height: control.atStrip.height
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
            Column
            {
                visible: !control.windOn
                anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(18 * control.ks)
                spacing: Math.round(14 * control.ks)
                Drawing { anchors.horizontalCenter: parent.horizontalCenter; width: Math.max(30, Math.round(44 * control.ks)); rotation: 180; kind: "lift"; pen: 2; ink: "#9A9AA6" }
                Column
                {
                    anchors.horizontalCenter: parent.horizontalCenter
                    Words { anchors.horizontalCenter: parent.horizontalCenter; room: windTile.width - 6; text: qsTr("WIND"); px: control.page.ts(18); air: 0.05; height: Math.round(1.15 * px) }
                    Words { anchors.horizontalCenter: parent.horizontalCenter; room: windTile.width - 6; text: qsTr("UP"); px: control.page.ts(18); air: 0.05; height: Math.round(1.15 * px) }
                }
            }
            Column
            {
                id: windCount
                objectName: "controlWindCount"
                visible: control.windOn
                anchors.centerIn: parent
                readonly property real px: Math.min(Math.round(0.9 * control.page.ts(70)), Math.round(0.72 * windTile.width))
                Words { visible: windTile.drop; anchors.horizontalCenter: parent.horizontalCenter; room: windTile.width - 6; text: qsTr("DROP"); px: Math.max(12, Math.round(0.36 * windCount.px)); air: 0.06 }
                Words { id: windNumber; anchors.horizontalCenter: parent.horizontalCenter; room: windTile.width - 4; text: String(Math.max(1, windTile.inBars ? Math.ceil(control.windBeats / 4) : control.windBeats)); px: windCount.px; air: -0.02 }
                Words { visible: windTile.inBars; anchors.horizontalCenter: parent.horizontalCenter; room: windTile.width - 6; text: qsTr("BARS"); px: Math.max(12, Math.round(0.36 * windCount.px)); air: 0.06 }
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

    // ================================================================ page 2, in this card's place (TRACK_APP_CONTROL2_R713)
    Loader
    {
        id: places
        parent: stageIn
        objectName: "controlTwoPlace"
        width: parent.width; height: control.cardH
        active: control.two
        visible: control.shown && control.twoUp
        enabled: control.live
        opacity: control.page.setupOpen ? 0 : 1
        sourceComponent: TrackControlPlaces { host: control }
    }

    // ================================================================ page 3, in this card's place (TRACK_APP_HANDS_R714)
    Loader
    {
        id: hands
        parent: stageIn
        objectName: "controlThreePlace"
        width: parent.width; height: control.cardH
        active: control.three
        visible: control.shown && control.threeUp
        enabled: control.live
        opacity: control.page.setupOpen ? 0 : 1
        sourceComponent: TrackControlHands { host: control }
    }

    // ================================================================ LOOK while something waits: its first row
    Item
    {
        id: waitBar
        objectName: "controlWaitBar"
        visible: control.waits
        enabled: !control.page.setupOpen && !control.page.helpOpen
        opacity: control.page.setupOpen ? 0 : 1
        x: control.pad; y: control.lowY + control.rowY(0); width: control.width - 2 * control.pad; height: control.rowH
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
        x: 0; width: control.up && control.two ? Math.round(0.6 * control.doorW - control.cg / 2) : control.doorW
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
                readonly property string running: control.two ? control.engine.controlRunning : control.againOn ? qsTr("AGAIN") : control.ball > 0 ? qsTr("BALL") : ""
                text: qsTr("CONTROL") + (control.up || running === "" ? "" : " \u00B7 " + running)
                px: control.page.ts(16); air: 0.14; color: door.ink
            }
        }
    }
    // TRACK_APP_CONTROL2_R713: the key that turns the page, with two dots as HEADS / BARS / LASER has three. It names the page that is up
    Rectangle
    {
        id: leafKey
        objectName: "controlPage"
        visible: door.visible && control.up && control.two
        enabled: door.enabled
        opacity: door.opacity
        x: Math.round(0.6 * control.doorW + control.cg / 2); width: control.doorW - x
        y: door.y; height: door.height; radius: door.radius
        property int tappedAt: -4
        color: leafFin.down ? Qt.lighter(control.page.cBtn, 1.3) : control.page.cBtn
        Row
        {
            anchors.centerIn: parent
            spacing: Math.round(14 * control.ks)
            Words
            {
                objectName: "controlPageText"
                anchors.verticalCenter: parent.verticalCenter
                room: leafKey.width - leafDots.width - parent.spacing - 10
                text: control.threeUp ? qsTr("HANDS") : control.twoUp ? qsTr("PLACES") : qsTr("LAMPS")
                px: control.page.ts(15); air: 0.1; color: control.page.cInk
            }
            Row
            {
                id: leafDots
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.max(5, Math.round(8 * control.ks))
                Repeater
                {
                    model: control.three ? 3 : 2
                    Rectangle { width: Math.max(8, Math.round(11 * control.ks)); height: width; radius: width / 2; color: index === (control.threeUp ? 2 : control.twoUp ? 1 : 0) ? "#FFFFFF" : "#4C4C57" }
                }
            }
        }
    }
    Item
    {
        id: leafPlace
        visible: leafKey.visible; enabled: leafKey.enabled
        x: door.width + 1; width: control.doorW + 4 - x
        y: doorPlace.y; height: doorPlace.height
        Fingers
        {
            id: leafFin
            onReleased: (x, y, inside) => { if (!inside || control.page.bounced(leafKey.tappedAt)) return; Qt.callLater(control.leaf); leafKey.tappedAt = control.page.tapTaken() }
        }
    }
    // the finger's place: the whole height of the line, and the card's edge over it. (Not inside the button: Qt looks for a
    // finger's target only where the parent is)
    Item
    {
        id: doorPlace
        visible: door.visible; enabled: door.enabled
        x: 0; width: door.width + (leafKey.visible ? 1 : 4)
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
        if (p.x < 0 || p.y < 0 || p.x > control.doorW + 4 || p.y > doorPlace.height) return false
        Qt.callLater(leafKey.visible && p.x > doorPlace.width ? leaf : turn)
        return true
    }
}
