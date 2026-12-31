/*
  Q Light Controller Plus
  TrackControlHands.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_HANDS_R714 (Tobias 12-25: "Alt er godkendt", the mockup of r24/src9): CONTROL's third page, HANDS. Seven keys, and a key is what his finger IS in the
// room: it draws with the lasers, plucks them, gives the light a push, rubs a fire, pulls a ball back, swings the room like a bell, turns it like a
// record. None chosen: one finger is TOUCH and two are TWO FINGERS, as on page 1. Beside the room NEXT LOOK's strip, and DARK TO THE 1 in its place.
//
// Every finger of his goes to the engine from the touch on, each under a number of its own and under the key it came down on (r25/CONTRACT.md);
// under LASER, HARP and FIRE all the places the glass has seen, not only the newest. The light and all that lasts is the engine's.
import QtQuick

import org.qlcplus.classes 1.0

Rectangle
{
    id: three
    objectName: "controlHandsCard"
    property var host: null                     // TrackControlCard: the grid, the clock, the state, the way fingers are taken away
    readonly property var page: host.page
    readonly property var engine: host.engine
    readonly property bool live: visible && host.live
    readonly property alias room: floor         // TRACK_APP_COLOURS_R727
    color: page.cCard
    radius: Math.round(14 * host.ks)

    readonly property var keys: host.three ? engine.controlKeys : []            // what this rig and this engine have
    readonly property var keysOn: host.three ? engine.controlKeysOn : []        // ... and has a lamp that is on
    readonly property string chosen: host.three ? engine.controlKey : ""
    // (LASER needs no beat: a deck that stands still does not end it)
    // (TRACK_APP_GAMES_R733: GAMES asks for no deck, as MIDNIGHT)
    function plays(word) { return keysOn.indexOf(word) >= 0 && (host.plays || (word === "LASER" && host.ready) || (word === "GAMES" && (host.nightReady || host.ready))) }
    readonly property int golds: { var n = 0; for (var i = 0; i < keys.length; i++) if (keys[i] === chosen || host.goes(keys[i]) > 0) n++; return n }

    // ---------------------------------------------------------------- WHERE EVERYTHING STANDS: the room, the strip, DARK and the block as on every page
    // (TrackControlCard.qml); this page's own: four keys in the block, the others over it, one a row
    readonly property var four: keys.filter(k => k !== "SPIN" && k !== "HARP" && k !== "LASER" && k !== "PILLAR")
    // TRACK_APP_PILLAR_R717: SPIN | PILLAR over HARP | LASER, two by two in the space of the three rows
    readonly property bool pairs: keys.indexOf("PILLAR") >= 0
    readonly property var over: pairs ? [ "SPIN", "PILLAR", "HARP", "LASER" ].filter(k => keys.indexOf(k) >= 0) : keys.filter(k => k === "SPIN" || k === "HARP" || k === "LASER")
    // TRACK_APP_SNAKE_R727: nine of them, over all of the space: three by three; where that is too narrow for their words, SNAKE over the eight as they stood
    readonly property bool thirds: host.keyW >= 3 * 84
    readonly property var nine: thirds ? [ "SPIN", "HARP", "LASER", "ROULETTE", "PILLAR", "SNAKE", "FIRE", "BOUNCE", "SWING" ]
                                       : [ "SNAKE", "", "SPIN", "PILLAR", "HARP", "LASER", "ROULETTE", "FIRE", "BOUNCE", "SWING" ]
    // TRACK_APP_THUNDER_R733: ten and more, one layout for all: in this order, three a row (two where that is too narrow for their words), and a last row that is not
    // full has its keys wider. A new key: its word here
    readonly property var order: [ "SPIN", "HARP", "LASER", "ROULETTE", "PILLAR", "SNAKE", "FIRE", "BOUNCE", "SWING", "THUNDER", "HOP", "GAMES" ].filter(k => keys.indexOf(k) >= 0)
    readonly property bool many: order.length > 9 && order.length === keys.length
    readonly property int across: thirds ? 3 : 2
    readonly property bool grid: keys.length === 9 && nine.every(k => k === "" || keys.indexOf(k) >= 0)
    function atKey(word)
    {
        if (many)
        {
            var on = order.indexOf(word), down = Math.ceil(order.length / across), full = host.freeH + host.g + host.atBlock.height, kh = (full - (down - 1) * host.g) / down
            var ky = host.pad + Math.floor(on / across) * (kh + host.g), left = order.length % across
            return host.beside(Qt.rect(host.keyX, Math.round(ky), host.keyW, Math.round(ky + kh) - Math.round(ky)), on % across, left > 0 && on >= order.length - left ? left : across, host.cg)
        }
        if (grid)
        {
            var at = nine.indexOf(word), n = thirds ? 3 : 2, lines = thirds ? 3 : 5, all = host.freeH + host.g + host.atBlock.height, th = (all - (lines - 1) * host.g) / lines
            var ty = host.pad + Math.floor(at / n) * (th + host.g)
            return host.beside(Qt.rect(host.keyX, Math.round(ty), host.keyW, Math.round(ty + th) - Math.round(ty)), at % n, nine[at + 1] === "" ? 1 : n, host.cg)
        }
        var i = four.indexOf(word)
        if (i >= 0) return host.atPad(i, four.length)
        i = over.indexOf(word)
        if (pairs)
        {
            var n = over.length, rows = Math.ceil(n / 2), rh = (host.freeH - (rows - 1) * host.g) / rows, ry = host.pad + Math.floor(i / 2) * (rh + host.g), alone = i === n - 1 && n % 2 === 1
            return host.beside(Qt.rect(host.keyX, Math.round(ry), host.keyW, Math.round(ry + rh) - Math.round(ry)), alone ? 0 : i % 2, alone ? 1 : 2, host.cg)
        }
        var h = (host.freeH - (over.length - 1) * host.g) / Math.max(1, over.length), y = host.pad + i * (h + host.g)
        return Qt.rect(host.keyX, Math.round(y), host.keyW, Math.round(y + h) - Math.round(y))
    }

    // the page opens with none chosen. (Not while the engine is saying something)
    onLiveChanged: { if (live) Qt.callLater(open); else surface.show(0) }
    property bool opened: false
    function open() { if (!live || opened) return; opened = true; engine.controlChoose("") }
    onVisibleChanged: if (!visible) opened = false

    // ================================================================ the room: every finger is what its key is
    Rectangle
    {
        id: surface
        objectName: "controlSurface3"
        x: three.host.atFloor.x; y: three.host.atFloor.y; width: three.host.atFloor.width; height: three.host.atFloor.height
        radius: three.page.tileR
        color: "#07070A"
        opacity: three.host.plays || surfFin.on || games.shown ? 1 : 0.32
        clip: true

        // his fingers, by the touch point's number: { chip, px, py: where it landed, key, n: its number for the engine, touch, u, v }
        property var hand: ({})
        property int playing: 0                     // fingers that make the room step back (all but LASER's)
        function number_()
        {
            var used = []
            for (var i in hand) if (hand[i].n >= 0) used.push(hand[i].n)
            for (var n = 0; n < 10; n++) if (used.indexOf(n) < 0) return n
            return -1
        }
        function first() { for (var i in hand) if (hand[i].touch || hand[i].rest) return parseInt(i); return -9 }
        function land(id, x, y)
        {
            var chip = chips.at(x, y), f = { chip: chip, px: x, py: y, key: "", n: -1, touch: false, rest: false, u: 0, v: 0 }
            hand[id] = f
            if (chip !== "") chips.pressed = chip
            else start(id, x, y)
            show(Date.now())
        }
        function start(id, x, y)
        {
            var f = hand[id], key = games.runs ? "GAMES" : three.engine.controlKey          // (TRACK_APP_GAMES_R733: under a game his fingers are the bats)
            f.chip = ""; f.u = floor.inX(x); f.v = floor.inY(y)
            if (key !== "")
            {
                f.n = three.plays(key) ? number_() : -1
                if (f.n < 0) return
                f.key = key
                if (all(key)) way.follow(id)
                three.engine.controlFinger(key, f.n, 0, f.u, f.v)
            }
            else if (three.host.plays)
            {
                // none chosen: as on page 1. One is TOUCH, and the second makes them two
                var other = first()
                if (other === -9) { f.touch = true; three.engine.controlTouch(0, f.u, f.v) }
                else if (!two.on && two.can)
                {
                    hand[other].touch = false; hand[other].rest = true; f.rest = true
                    two.begin(other, id)
                }
            }
            told()
        }
        // (they play with the whole way of his finger, the others with the place it is at)
        function all(key) { return key === "LASER" || key === "HARP" || key === "FIRE" }
        function told() { floor.take(Date.now()); three.host.wake(200) }
        function slide(id, x, y)
        {
            var f = hand[id]
            if (f === undefined) return
            if (f.chip !== "")
            {
                // a stroke that begins on a chip is still a stroke
                if (Math.abs(x - f.px) + Math.abs(y - f.py) < 0.054 * floor.hand1) return
                if (chips.pressed === f.chip) chips.pressed = ""
                start(id, f.px, f.py)
            }
            var u = floor.inX(x), v = floor.inY(y)
            if (f.key !== "") { if (all(f.key)) path(id, f, u, v); else if (u !== f.u || v !== f.v) three.engine.controlFinger(f.key, f.n, 1, u, v) }
            else if (two.on && (id === two.a || id === two.b)) two.tell(1)
            else if (f.touch && (u !== f.u || v !== f.v)) three.engine.controlTouch(1, u, v)
            f.u = u; f.v = v
            show(Date.now())
            told()
        }
        function path(id, f, u, v)
        {
            var p = way.take(id), l = []
            for (var i = 0; i + 1 < p.length; i += 2)
            {
                var a = floor.inX(p[i]), b = floor.inY(p[i + 1]), n = l.length
                if (n > 0 ? l[n - 2] !== a || l[n - 1] !== b : a !== f.u || b !== f.v) l.push(a, b)
            }
            // (the place the page itself was told is the newest one)
            var z = l.length
            if (z > 0 ? Math.abs(l[z - 2] - u) + Math.abs(l[z - 1] - v) > 0.0001 : u !== f.u || v !== f.v) l.push(u, v)
            if (l.length > 0) three.engine.controlFingerPath(f.key, f.n, l)
        }
        // it left (phase 2), or it was taken away (3)
        function leave(id, phase, x, y)
        {
            var f = hand[id]
            if (f === undefined) return
            var u = floor.inX(x), v = floor.inY(y)
            if (f.chip !== "")
            {
                if (chips.pressed === f.chip) chips.pressed = ""
                delete hand[id]
                if (phase === 2) chips.tap(f.chip)
                return show(Date.now())
            }
            if (f.key !== "")
            {
                if (phase === 2 && all(f.key)) path(id, f, u, v)
                way.leave(id)
                three.engine.controlFinger(f.key, f.n, phase, u, v)
            }
            else if (two.on && (id === two.a || id === two.b)) two.over(phase)
            else if (f.touch) three.engine.controlTouch(phase, u, v)
            delete hand[id]
            show(Date.now())
            told()
        }
        // the deck stopped: his fingers let go, but not LASER's
        function stopped()
        {
            for (var i in hand)
                if (hand[i].key !== "LASER" && hand[i].key !== "GAMES" && hand[i].chip === "") { var p = surfFin.at[i]; leave(parseInt(i), 3, p[0], p[1]) }
        }
        function still()
        {
            // once a second: they are there still
            var n = 0
            for (var i in hand)
            {
                var f = hand[i]
                if (f.key !== "") three.engine.controlFinger(f.key, f.n, 1, f.u, f.v)
                else if (f.touch) three.engine.controlTouch(1, f.u, f.v)
            }
            if (two.on) two.tell(1)
        }

        // the light under his finger while no key is chosen, as page 1 has it; and a ring at each finger that plays the beams
        function show(now)
        {
            var m = floor.marks, s = three.host.spot, l = [], n = 0, t = null
            for (var i in hand)
            {
                var f = hand[i]
                if (f.key === "LASER" || f.key === "HARP") l.push(f.u, f.v)
                if (f.key !== "" ? f.key !== "LASER" : f.touch || f.rest) n++
                if (f.touch) t = f
            }
            playing = n
            floor.hands.fingers = l
            var there = three.live && (t !== null || (s.x !== undefined && s.page !== 2))
            m.hand = there ? 1 : 0
            if (!there) return
            m.finger = Qt.point(t !== null ? t.u : s.x, t !== null ? t.v : s.y)
            m.resting = t === null && s.down !== true
        }
        Connections { target: three.host; function onStep(now) { if (three.visible) surface.show(now) } }

        TrackControlRoom
        {
            id: floor
            anchors.fill: parent
            host: three.host
            seen: three.visible && three.host.live && !three.page.midiLearnOn
            finger: surface.playing > 0 || three.host.inkOver > 0
            hand: surface.playing > 0 || floor.marks.hand > 0
            pool: three.host.spot.pool > 0 ? three.host.spot.pool : 0
            chips: chips.count > 0
            hand1: Math.sqrt(three.host.rowsH(6) * roomH)           // as page 1's
            hands.key: three.chosen !== "" ? three.chosen : two.can && !surfFin.down ? "TWO FINGERS" : ""
        }
        TrackTouchWay { id: way; parent: surfPlace; anchors.fill: parent }
        TrackControlFingers
        {
            id: surfFin
            parent: surfPlace
            // (what takes his fingers away takes them all; only a deck that stops leaves LASER's)
            on: three.live && !three.page.midiLearnOn && (three.host.plays || chips.count > 0 || three.plays("LASER") || games.runs) && !games.shown
            onEach: (id, phase, x, y) =>
            {
                if (phase === 0) surface.land(id, x, y)
                else if (phase === 1) surface.slide(id, x, y)
                else surface.leave(id, phase, x, y)
            }
            onGone: { way.leaveAll(); surface.hand = ({}); chips.pressed = ""; surface.show(0) }
            onStill: surface.still()
        }
        Connections
        {
            target: three.host
            function onCut() { if (three.host.stops) Qt.callLater(surface.stopped); else surfFin.drop() }
        }
        TrackControlTwo { id: two; host: three.host; fin: surfFin; floor: floor; chips: chips; wired: false }

        // MIDI LEARN: what has no key of its own, by name
        Rectangle
        {
            anchors.fill: parent
            visible: three.page.midiLearnOn
            color: surface.color; radius: surface.radius
            Repeater
            {
                model: [ { t: "control:hand-two",       a: qsTr("TWO FINGERS"), b: qsTr("POINT \u2013 WALL"), k: "" },  { t: "control:hand-two-go",    a: qsTr("TWO FINGERS"), b: qsTr("LET GO"), k: "" },
                         { t: "control:hand-spin-turn", a: qsTr("SPIN"),        b: qsTr("TURN"), k: "SPIN" },           { t: "control:hand-spin-back", a: qsTr("SPIN"),        b: qsTr("BACK"), k: "SPIN" },
                         { t: "control:hand-pillar-reach", a: qsTr("PILLAR"),   b: qsTr("REACH"), k: "PILLAR" } ]        // TRACK_APP_PILLAR_R717
                Rectangle
                {
                    objectName: modelData.t
                    readonly property real gap: three.host.g
                    visible: modelData.k === "" || three.keys.indexOf(modelData.k) >= 0
                    width: Math.floor((surface.width - 3 * gap) / 2); height: Math.floor((surface.height - 5 * gap) / 4)       // (room for eight)
                    x: gap + (index % 2) * (width + gap); y: gap + Math.floor(index / 2) * (height + gap)
                    radius: three.page.tileR
                    color: three.page.cBtn
                    // under the tag in its corner
                    Column
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; y: Math.round((parent.height - height) * 0.68)
                        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: surface.width / 2 - 20; text: modelData.a; px: three.page.ts(12); air: 0.04; color: three.page.cSoft }
                        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: surface.width / 2 - 20; text: modelData.b; px: three.page.ts(14); air: 0.02; color: three.page.cInk }
                    }
                }
            }
        }
    }

    // the finger's place reaches over the gap and the strip's first 10 pixels: a finger that aims at the wall never pulls the next look in
    Item { id: surfPlace; objectName: "controlSurfacePlace"; z: 2; x: surface.x; y: surface.y; width: three.host.atStrip.x + three.host.guard - x; height: surface.height }

    // what still runs and has no key here
    TrackControlChips
    {
        id: chips
        objectName: "controlChips"
        host: three.host
        keys: three.keys
        x: surface.x; y: surface.y; width: surface.width; height: surface.height
        visible: !three.page.midiLearnOn
        faint: surfFin.down && pressed === ""
    }

    // ================================================================ NEXT LOOK, the keys, DARK TO THE 1
    TrackControlNext
    {
        host: three.host
        seen: three.visible && three.host.live
        onTold: floor.take(Date.now())
        x: three.host.atStrip.x; y: three.host.atStrip.y; width: three.host.atStrip.width; height: three.host.atStrip.height
    }
    Repeater
    {
        model: three.keys.length
        TrackControlKey
        {
            word: three.keys[index] || ""
            objectName: "control:hand-" + word.toLowerCase()
            host: three.host
            readonly property rect at: three.atKey(word)
            x: at.x; y: at.y; width: at.width; height: at.height
            wide: three.many ? height < 1.35 * width && height < 100 * three.host.ks : three.grid ? three.nine[1] === "" && word === "SNAKE" : !three.pairs && three.over.indexOf(word) >= 0
            can: three.plays(word)
            chosen: word === "GAMES" ? games.up || games.open : three.chosen === word
            onGame: games.tap()                  // TRACK_APP_GAMES_R733
            others: three.golds > 1
        }
    }
    TrackControlGames { id: games; z: 3; host: three.host; seen: three.live && three.keys.indexOf("GAMES") >= 0; x: surface.x; y: surface.y; width: surface.width; height: surface.height }        // TRACK_APP_GAMES_R733
    TrackControlDark { host: three.host; x: three.host.atDark.x; y: three.host.atDark.y; width: three.host.atDark.width; height: three.host.atDark.height }
    TrackControlSlow { host: three.host; x: three.host.atSlow.x; y: three.host.atSlow.y; width: three.host.atSlow.width; height: three.host.atSlow.height }     // TRACK_APP_SLOWMO_R742
    TrackControlBlinder { host: three.host; x: three.host.atBlinder.x; y: three.host.atBlinder.y; width: three.host.atBlinder.width; height: three.host.atBlinder.height }     // TRACK_APP_BLINDER_R745
    TrackControlWhite { host: three.host; visible: three.host.hasWhite; x: three.host.atWhite.x; y: three.host.atWhite.y; width: three.host.atWhite.width; height: three.host.atWhite.height }     // TRACK_APP_WHITE_R718
    TrackControlTop { host: three.host; visible: three.host.hasTop; x: three.host.atTop.x; y: three.host.atTop.y; width: three.host.atTop.width; height: three.host.atTop.height }     // TRACK_APP_ONTOP_R717
}
