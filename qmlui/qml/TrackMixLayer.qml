/*
  Q Light Controller Plus
  TrackMixLayer.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_MIXVIEW_R704 (Tobias 12-24: "nice, build it all", prototype approved): two songs against one line. While the
// DJ mixes, the song that was there first stands on the line and the one that comes in hangs under it, each with its
// whole song on its own side and its next change riding in. LIGHT at the playhead sits on the song the light follows,
// the other one is dimmed.
//
// It lies over the wave of TrackWaveCard, which loads it (a second deck plays), folds it in and out (card.mixA) and calls
// frame() once a frame. Neither song ever changes side in a mix. It only shows: a finger on it does nothing.

import QtQuick

import org.qlcplus.classes 1.0

Item
{
    id: mixer
    objectName: "mixLayer"

    property var card: null                     // TrackWaveCard: the sizes, the colours, the zoom
    readonly property var manager: card.manager
    readonly property int style: manager.waveStyle === 2 ? 2 : 1
    readonly property int lightOn: manager.mixLight === 1 ? 1 : 0
    readonly property bool playing: upper.playing || lower.playing
    /** both songs' waves are painted: it can fold in without an empty lane */
    readonly property bool ready: upper.painted && lower.painted

    width: card.width; height: card.px(lastY + 3)
    // one picture that melts over the card's, and only when it has folded back half the way
    opacity: card.clamp(fold * 2, 0, 1)
    layer.enabled: opacity > 0 && opacity < 1

    // ---------------------------------------------------------------- places: 0 = the card's own, 1 = the mix
    readonly property real fold: card.mixA
    function way(a, b) { return card.px(a + (b - a) * fold) }
    readonly property int lastY: card.ribY0 + card.ribH                             // the foot of the sections down there
    readonly property int secY: lastY - card.orH
    readonly property int overH: Math.max(16, Math.round(36 * card.v))
    readonly property int overY: secY - Math.round(3 * card.v) - overH
    readonly property int topY1: card.laneY + card.owH + Math.round(9 * card.v)     // the PLAN's lane is away in a mix
    readonly property int endY1: overY - Math.round(5 * card.v)
    readonly property int midY1: Math.round((topY1 + endY1) / 2)
    readonly property real hair: card.px(1)                                         // half the line between them, whole px of the screen
    readonly property real laneH1: card.px(midY1) - card.px(topY1) - 2 * hair
    // folded back the line lies where the card's own wave has its middle (drawing 1) or its ground (drawing 2): the song
    // that is left grows into it. Drawing 2 has nothing big under its ground: the lower song then takes the whole height
    readonly property real backY: style === 1 ? 0.5 : card.mixSide === 1 ? 0 : 0.745
    readonly property real topY: way(card.liveY, topY1)
    readonly property real endY: way(card.ribY0 - 2, endY1)
    readonly property real midY: way(card.liveY + (card.ribY0 - 2 - card.liveY) * backY, midY1)
    readonly property real z1: Math.min(card.u, (laneH1 + 2) / 99)                  // the type in a lane
    readonly property real zt: Math.max(z1, 0.6)                                    // ... and the air beside it: the type stops at 11 px
    function fs(n) { return Math.max(11, Math.round(n * z1)) }
    readonly property int tagH: Math.max(22, Math.round(34 * z1))
    readonly property int tagIn: Math.round(10 * z1)
    readonly property real tagRoom: card.lineX - (card.low ? 0 : light.width) - 2 * card.ox          // a name goes up to the LIGHT tag, never under it

    // the light goes over to the other song: the tag slides, the one gets dark and the other lights up
    property real over: lightOn
    Behavior on over { enabled: mixer.card.animate && mixer.fold > 0; NumberAnimation { duration: 380; easing.type: Easing.InOutCubic } }

    // ---------------------------------------------------------------- one frame
    property int idle: 0
    property int apart: 0                       // the lower lane against the upper one, whole px of the screen
    readonly property real kFrame: card.kFrame   // px a ms of the clock on the wall, the same for both
    /** says whether something still moves (or it may rest while both songs stand) */
    function frame(dt)
    {
        if (card.mixShows) idle = 0
        else if (idle++ % 60) return false      // not shown yet: only where to paint first
        var a = upper.playing || !lower.playing ? upper : lower, b = a === upper ? lower : upper
        var moves = a.look(dt)
        moves = b.look(dt) || moves
        // one of them leads, the other keeps its distance: beat-matched songs move as one, no px between them trembles
        var at = a.want, n = Math.round(at)
        if (a.playing && a.off !== 1e9)
        {
            var s = a.off + Math.round(dt * kFrame * card.dpr)
            if (Math.abs(s - at) < 0.95) n = s
        }
        var d = b.want - at
        if (Math.abs(d - apart) > 0.75) apart = Math.round(d)
        a.put(n)
        b.put(a.playing && !b.playing ? Math.round(b.want) : n + apart)        // one that stands, stands: the other's steps are not its own
        return moves
    }
    /** the speed the light's song is painted for: the card's own wave takes it over while it lies under this */
    readonly property real litPitch: lightOn === 1 ? lower.taken : upper.taken
    onReadyChanged: card.wake()
    onStyleChanged: card.wake()
    Component.onCompleted: { idle = 0; frame(16) }

    // ================================================================ pieces
    component Ink: Text { color: "#0C0C10"; font.bold: true; textFormat: Text.PlainText }

    // one song: its half of the big wave with its bars, its changes and its name
    component Lane: Item
    {
        id: lane
        property var deck: null
        property bool up: true
        property real lit: 1                    // 1 = the light follows it, 0 = the other one
        property bool songPainted: false        // ... the whole song beside it
        property bool followed: false           // the light's song: only its loop is known
        readonly property bool playing: !!deck && deck.playing === true
        readonly property bool painted: wave.ready && songPainted
        readonly property var card: mixer.card
        width: mixer.width
        y: up ? mixer.topY : mixer.midY + mixer.hair
        height: Math.max(0, up ? mixer.midY - mixer.topY - mixer.hair : mixer.endY - mixer.midY - mixer.hair)

        // ---- the song
        property int tick: 0                    // its beats' places changed
        readonly property int beats: deck ? deck.beatCount : 0
        readonly property int downbeat: deck ? deck.downbeat : 0
        readonly property real lengthMs: deck ? Math.max(1, deck.waveLengthMs) : 1
        readonly property var flags:
        {
            var dep = tick, mk = deck ? deck.markers : [], o = []
            for (var i = 0; i < mk.length; i++)
                o.push({ beat: mk[i].beat, type: mk[i].type, own: mk[i].own === true, ms: deck.waveMs(mk[i].beat) })
            o.sort(function(a, b) { return a.beat - b.beat })
            return o
        }
        property int cur: 1
        readonly property int hereI: { var r = -1; for (var i = 0; i < flags.length; i++) if (flags[i].beat <= cur) r = i; return r }
        readonly property int hereBeat: flags[hereI] !== undefined ? flags[hereI].beat : 0
        // the next CHANGE, as the card's: a flag of the kind that plays is not one
        readonly property int nextI:
        {
            var now = flags[hereI] !== undefined ? flags[hereI].type : "normal"
            for (var i = 0; i < flags.length; i++)
                if (flags[i].beat > cur && flags[i].type !== now) return i
            return -1
        }
        readonly property int nextBeat: flags[nextI] !== undefined ? flags[nextI].beat : 0
        readonly property real nextMs: flags[nextI] !== undefined ? flags[nextI].ms : 0
        readonly property var kd: flags[nextI] !== undefined ? card.kindOf(flags[nextI].type) : null
        readonly property int nextBars: Math.max(1, Math.ceil(((nextBeat > 0 ? nextBeat : beats + 1) - cur) / 4))
        property string key: deck ? deck.title + "|" + deck.player : ""
        onKeyChanged: { taken = 0; off = 1e9; slip.stop(); slid = 0; card.wake() }              // another song in this lane
        Connections
        {
            target: lane.deck
            function onWaveChanged() { lane.tick++; lane.card.wake() }
            function onDeckChanged() { lane.card.wake() }
            function onPlayingChanged() { lane.card.wake() }
            function onRateChanged() { lane.card.wake() }
        }

        // ---- the zoom: both songs move as many px a second, so matched beats stand under each other. The tiles are
        //      painted for the speed it has kept for 4 s; until then the picture is drawn out to fit
        property real taken: 0
        property real rate: 1
        property real seen: 0
        property real seenAt: 0
        readonly property real k: mixer.kFrame / rate
        // ---- the place
        property real posMs: 0
        property real want: 0                   // where the song's left edge would be, px of the screen
        property real off: 1e9                  // ... and the whole px it stands on
        property real leftMs: 0
        property real sceneX: 0
        property int bar0: 0
        property real riderX: 0
        property real slid: 0                   // the next one comes in from the side
        NumberAnimation { id: slip; target: lane; property: "slid"; from: 260 * lane.card.u; to: 0; duration: 420; easing.type: Easing.OutExpo }
        onNextBeatChanged: if (mixer.fold === 1 && card.animate && off !== 1e9) slip.restart()

        function look(dt)
        {
            if (!deck) return false
            var r = deck.rate, now = Date.now()
            if (!(r > 0.4 && r < 2.1)) r = 1
            if (taken === 0) { taken = Math.abs(r - card.pitch) < 0.001 ? card.pitch : r; rate = taken; seen = r; seenAt = now }
            if (Math.abs(r - seen) > 0.001) { seen = r; seenAt = now }
            else if (Math.abs(r - taken) > 0.001 && now - seenAt > 4000) taken = r
            var to = Math.abs(r - taken) > 0.001 ? r : taken
            if (rate !== to) { var q = rate + (to - rate) * (card.animate ? 1 - Math.exp(-dt / 250) : 1); rate = Math.abs(q - to) < 0.0001 ? to : q }
            posMs = deck.wavePosMs()
            want = (posMs * k - card.lineX) * card.dpr
            var b = deck.beatNow()
            if (b > 0 && b !== cur) cur = b
            return rate !== to || slid !== 0
        }
        function put(n)
        {
            off = n
            leftMs = n / card.dpr / k
            sceneX = -n / card.dpr
            var b0 = Math.floor(((deck ? deck.waveBeat(leftMs) : 1) - 1 - downbeat) / 4)
            if (b0 !== bar0) bar0 = b0
            // the next change: it waits at the right edge, its pole picks it up, it rides in
            var dock = width - card.ox - rider.width
            riderX = card.px(card.clamp(Math.min(dock, (nextBeat > 0 ? nextMs * k + sceneX : 1e7) - 2), card.ox, dock) + slid)
        }

        // ---- the bars
        Item
        {
            x: lane.sceneX; height: lane.height
            Repeater
            {
                model: Math.max(1, Math.min(60, Math.ceil(lane.width / Math.max(20, mixer.kFrame * 1300)) + 2))
                Rectangle
                {
                    required property int index
                    readonly property int n: lane.bar0 + index
                    readonly property int beat: lane.downbeat + 1 + 4 * n
                    visible: n >= 0 && beat <= lane.beats
                    x: { var dep = lane.tick; return visible ? lane.card.px(lane.deck.waveMs(beat) * lane.k) - 1 : 0 }
                    width: 2; height: lane.height
                    color: n % 4 === 0 ? "#2A2A33" : "#1A1A21"
                }
            }
        }
        // ---- its half of the wave
        TrackWave
        {
            id: wave
            objectName: lane.up ? "mixWaveUp" : "mixWaveDown"
            manager: lane.deck
            view: "roll"
            drawing: mixer.style
            half: lane.up ? "up" : "down"
            width: lane.width; y: lane.up ? mixer.hair : 0; height: Math.max(1, lane.height - mixer.hair)
            paintHeight: mixer.laneH1
            pxPerMs: mixer.kFrame / (lane.taken > 0 ? lane.taken : 1)
            shownPxPerMs: lane.rate === lane.taken ? 0 : lane.k
            leftMs: lane.leftMs
            // another song in this lane: the old picture goes at once, the new one comes up when it is painted
            opacity: wave.ready ? 1 : 0
            Behavior on opacity { enabled: wave.ready && lane.card.animate; NumberAnimation { duration: 180 } }
        }
        // ---- played
        Rectangle { width: lane.card.lineX; height: lane.height; color: Qt.rgba(12 / 255, 12 / 255, 16 / 255, 0.68) }
        // ---- where it changes
        Item
        {
            x: lane.sceneX
            Repeater
            {
                model: lane.flags.length
                Rectangle
                {
                    required property int index
                    readonly property var f: lane.flags[index] !== undefined ? lane.flags[index] : ({ beat: 0, type: "normal", ms: 0 })
                    visible: index !== lane.nextI
                    x: lane.card.px(f.ms * lane.k) - 1.5; width: 3; height: lane.height
                    color: f.beat <= lane.cur ? lane.card.kindOf(f.type).past : lane.card.kindOf(f.type).tone
                }
            }
        }
        // ---- the song the light does not follow
        Rectangle { objectName: lane.up ? "mixDimUp" : "mixDimDown"; x: lane.card.lineX; width: lane.width - x; height: lane.height; color: "#0C0C10"; opacity: 0.5 * (1 - lane.lit) }
        // ---- the next change
        Rectangle { visible: lane.nextBeat > 0 && x < lane.width + 4; x: lane.card.px(lane.nextMs * lane.k) + lane.sceneX - 2; width: 4; height: lane.height; color: lane.kd ? lane.kd.c : "#202027" }
        Rectangle
        {
            id: rider
            objectName: lane.up ? "mixNextUp" : "mixNextDown"
            readonly property bool rides: lane.nextBeat > 0 && Math.abs(lane.nextMs * lane.k + lane.sceneX - 2 - lane.riderX) < 3
            readonly property color ink: lane.kd ? "#0C0C10" : "#E3E5E8"
            // folding in, the upper one grows out of the card's own big flag
            readonly property real big: lane.up && lane.card.mixSide === 0 ? 1 - mixer.fold : 0
            function sz(n, m) { return n * mixer.z1 + (m * lane.card.bigU - n * mixer.z1) * big }
            function air(n, m) { return n * mixer.zt + (m * lane.card.bigU - n * mixer.zt) * big }
            readonly property real mid: height / 2
            visible: lane.beats > 0
            x: lane.riderX
            y: lane.up ? 0 : lane.height - height
            width: Math.round(2 * air(15, 18) + nextName.implicitWidth + air(12, 16) + numRoom.advanceWidth + air(6, 7) + unitRoom.advanceWidth)
            height: Math.max(28, Math.round(sz(46, 62)))
            radius: Math.round(8 * lane.card.u)
            color: lane.kd ? lane.kd.c : "#202027"
            Rectangle { visible: rider.rides; width: rider.radius; height: parent.height; color: parent.color }       // on its pole: that side is straight
            TextMetrics { id: numRoom; font: nextNum.font; text: String(lane.nextBars).replace(/./g, "8") }
            TextMetrics { id: unitRoom; font: nextUnit.font; text: qsTr("BARS") }
            Ink { id: nextName; objectName: rider.objectName + "Name"; x: Math.round(rider.air(15, 18)); anchors.baseline: parent.top; anchors.baselineOffset: Math.round(rider.mid + rider.sz(7, 8))
                  text: lane.kd ? lane.kd.name : qsTr("END"); color: rider.ink; font.pixelSize: Math.max(11, Math.round(rider.sz(18, 22))); font.weight: Font.ExtraBold }
            Ink { id: nextNum; objectName: rider.objectName + "Bars"; x: Math.round(nextName.x + nextName.implicitWidth + rider.air(12, 16)); anchors.baseline: parent.top; anchors.baselineOffset: Math.round(rider.mid + rider.sz(12, 16))
                  text: lane.nextBars; color: rider.ink; font.pixelSize: Math.max(18, Math.round(rider.sz(34, 46))); font.weight: Font.ExtraBold }
            Ink { id: nextUnit; x: Math.round(nextNum.x + numRoom.advanceWidth + rider.air(6, 7)); anchors.baseline: nextNum.baseline
                  text: lane.nextBars === 1 ? qsTr("BAR") : qsTr("BARS"); color: rider.ink; font.pixelSize: Math.max(11, Math.round(rider.sz(14, 16))) }
        }
        // ---- which deck, which song
        Rectangle
        {
            id: tag
            objectName: lane.up ? "mixTagUp" : "mixTagDown"
            readonly property real gap: deckName.text !== "" ? Math.round(12 * mixer.zt) : 0
            readonly property real pad: Math.round(13 * mixer.zt)
            visible: lane.beats > 0
            x: lane.card.ox; y: lane.up ? mixer.tagIn : lane.height - mixer.tagIn - height
            width: Math.ceil(songName.x + songName.width + loopRoom + pad); height: mixer.tagH
            // the DJ holds it in a loop: the lane goes back at every turn and its next change does not come nearer
            readonly property bool loops: lane.followed && lane.card.loopOn
            readonly property real loopRoom: loops ? gap + loopChip.width : 0
            radius: Math.round(7 * lane.card.u)
            color: "#202027"
            Ink { id: deckName; x: tag.pad; anchors.verticalCenter: parent.verticalCenter
                  text: lane.deck && lane.deck.player > 0 ? qsTr("DECK") + " " + lane.deck.player : ""
                  color: lane.card.mix(Qt.color("#8C8C96"), Qt.color("#FFFFFF"), lane.lit); font.pixelSize: mixer.fs(15); font.weight: Font.ExtraBold }
            Ink { id: songName; objectName: tag.objectName + "Song"; x: Math.round(deckName.x + deckName.implicitWidth + tag.gap); anchors.verticalCenter: parent.verticalCenter
                  width: Math.max(0, Math.min(implicitWidth, mixer.tagRoom - x - tag.pad - tag.loopRoom)); elide: Text.ElideRight
                  text: lane.deck ? lane.deck.shortTitle : ""
                  color: lane.card.mix(Qt.color("#8C8C96"), Qt.color("#DADDE1"), lane.lit); font.pixelSize: mixer.fs(15); font.weight: Font.DemiBold }
            Rectangle
            {
                id: loopChip
                objectName: tag.objectName + "Loop"
                visible: tag.loops
                x: Math.round(songName.x + songName.width + tag.gap); y: Math.round((tag.height - height) / 2)
                width: Math.round(loopWord.implicitWidth + 14 * mixer.zt); height: tag.height - 2 * Math.max(2, Math.round(6 * mixer.z1))
                radius: Math.round(4 * lane.card.u)
                color: "#A5A5AF"                // as the loop's words on the card
                Ink { id: loopWord; anchors.centerIn: parent; text: qsTr("LOOP") + "  " + lane.card.loopName; font.pixelSize: mixer.fs(13) }
            }
        }
    }

    // a whole song with its sections, as the card's own on top
    component Whole: Item
    {
        id: whole
        property var lane: null
        property int secY: 0
        property real waveY: 0
        property int waveH: 40
        readonly property var card: mixer.card
        readonly property bool ready: song.ready
        readonly property real ovK: (width - 2 * card.ox) / lane.lengthMs
        readonly property real nowX: card.px(card.ox + lane.posMs * ovK)
        readonly property real y0: Math.min(secY, waveY)
        readonly property real y1: Math.max(secY + card.orH, waveY + waveH)
        width: mixer.width
        // equal neighbours are one block, a notch shows each flag inside it (TrackWaveCard's blocks)
        readonly property var blocks:
        {
            var fl = lane.flags, out = [], c = card
            if (fl.length > 0 && fl[0].beat > lane.downbeat + 1) fl = [ { beat: 0, type: "normal", ms: 0 } ].concat(fl)
            for (var i = 0; i < fl.length; )
            {
                var j = i + 1, notch = []
                while (j < fl.length && fl[j].type === fl[i].type) { notch.push(c.px(c.ox + fl[j].ms * ovK)); j++ }
                var x0 = c.px(i > 0 ? c.ox + fl[i].ms * ovK : c.ox), x1 = (j < fl.length ? c.px(c.ox + fl[j].ms * ovK) : width - c.ox) - 2
                out.push({ beat: fl[i].beat, end: j < fl.length ? fl[j].beat : 1e9, type: fl[i].type, x: x0, w: Math.max(2, x1 - x0), notch: notch })
                i = j
            }
            return out
        }
        Repeater
        {
            model: whole.blocks.length
            Rectangle
            {
                id: block
                required property int index
                readonly property var b: whole.blocks[index] !== undefined ? whole.blocks[index] : ({ type: "normal", beat: 0, end: 0, x: 0, w: 0, notch: [] })
                readonly property var kd: whole.card.kindOf(b.type)
                readonly property bool here: b.beat <= whole.lane.hereBeat && whole.lane.hereBeat < b.end
                readonly property bool past: b.end <= whole.lane.hereBeat
                x: b.x; y: whole.secY; width: b.w; height: whole.card.orH; radius: Math.round(5 * whole.card.u)
                color: here ? kd.c : past ? kd.past : kd.tone
                Behavior on color { enabled: whole.card.animate; ColorAnimation { duration: 150 } }
                Repeater { model: block.b.notch; Rectangle { required property var modelData; x: modelData - block.x - 1.5; y: block.height - height; width: 3; height: Math.round(7 * whole.card.v); color: whole.card.cCard } }
                Ink
                {
                    readonly property real home: Math.round(8 * whole.card.u)
                    readonly property real line: whole.nowX - block.x
                    // the name steps aside for the line
                    readonly property bool aside: block.here && line > home - 5 && line < home + implicitWidth + 5 && line + 8 + implicitWidth + 6 < block.width
                    visible: implicitWidth + 14 * whole.card.u < block.width
                    x: aside ? line + 8 : home; y: (block.height - height) / 2
                    text: block.kd.name; color: block.here ? "#0C0C10" : block.past ? block.kd.pt : block.kd.t
                    font.pixelSize: Math.max(11, Math.round(16 * whole.card.v))
                }
            }
        }
        Repeater
        {
            model: whole.lane.flags.length
            Rectangle
            {
                required property int index
                readonly property var f: whole.lane.flags[index] !== undefined ? whole.lane.flags[index] : ({ own: false, ms: 0 })
                visible: f.own                  // his own flags
                x: whole.card.px(whole.card.ox + f.ms * whole.ovK); y: whole.secY; width: 3; height: whole.card.orH; color: "#FFFFFF"
            }
        }
        // the part its lane shows, then the song itself
        Rectangle
        {
            readonly property real a: whole.card.px(whole.card.clamp(whole.card.ox + whole.lane.leftMs * whole.ovK, whole.card.ox - 4, whole.width - whole.card.ox))
            x: a; width: whole.card.px(whole.card.clamp(whole.card.ox + (whole.lane.leftMs + whole.width / whole.lane.k) * whole.ovK, whole.card.ox, whole.width - whole.card.ox + 4)) - a
            y: whole.waveY - 1; height: whole.waveH + 3; radius: Math.round(5 * whole.card.u); color: "#24242C"
        }
        TrackWave
        {
            id: song
            manager: whole.lane.deck
            view: "overview"
            x: whole.card.ox; y: whole.waveY; width: whole.width - 2 * whole.card.ox; height: whole.waveH
            opacity: song.ready ? 1 : 0
        }
        Rectangle { x: whole.card.ox - 4; y: whole.waveY - 1; width: Math.max(0, whole.nowX - x); height: whole.waveH + 3; color: Qt.rgba(17 / 255, 17 / 255, 21 / 255, 0.62) }
        Rectangle { x: whole.nowX - 1.5; width: 3; y: whole.y0 - 2; height: whole.y1 - whole.y0 + (whole.secY > whole.waveY ? 4 : 3); color: "#FFFFFF" }
    }

    // ================================================================ the picture
    // the card's own is gone under it (its round corners up there are the page's: this ground stays off them)
    Rectangle { x: mixer.card.ox - 5; y: mixer.card.orY - 3; width: mixer.width - 2 * x; height: mixer.topY - y; color: mixer.card.cCard }
    Rectangle { objectName: "mixWell"; y: mixer.topY; width: mixer.width; height: mixer.endY - mixer.topY; color: mixer.card.cWell }
    Rectangle { y: mixer.endY; width: mixer.width; height: mixer.height - y; color: mixer.card.cCard }

    Lane { id: upper; objectName: "mixUp"; deck: mixer.manager.mixTop; up: true; lit: 1 - mixer.over; followed: mixer.lightOn === 0; songPainted: upperSong.ready }
    Lane { id: lower; objectName: "mixDown"; deck: mixer.manager.mixBottom; up: false; lit: mixer.over; followed: mixer.lightOn === 1; songPainted: lowerSong.ready }
    Rectangle { objectName: "mixLine"; y: mixer.midY - mixer.hair; width: mixer.width; height: 2 * mixer.hair; color: mixer.card.cCard }

    Whole { id: upperSong; objectName: "mixSongUp"; lane: upper; secY: mixer.card.orY; waveY: mixer.way(mixer.card.owY, mixer.card.laneY); waveH: mixer.card.owH }
    Whole { id: lowerSong; objectName: "mixSongDown"; lane: lower; y: mixer.way(Math.round(26 * mixer.card.v), 0); secY: mixer.secY; waveY: mixer.overY; waveH: mixer.overH }

    // ---- now, and the song the light follows
    Rectangle
    {
        id: light
        objectName: "mixLight"
        width: Math.round(lightWord.implicitWidth + 26 * mixer.zt); height: mixer.tagH
        x: mixer.card.low ? mixer.card.lineX + 1 : mixer.card.lineX - width + 1
        y: mixer.card.px(mixer.topY + mixer.tagIn + (mixer.endY - mixer.topY - 2 * mixer.tagIn - height) * mixer.over)
        radius: Math.round(7 * mixer.card.u)
        color: mixer.card.cLight
        Ink { id: lightWord; anchors.verticalCenter: parent.verticalCenter; x: Math.round(13 * mixer.zt); text: qsTr("LIGHT"); font.pixelSize: mixer.fs(16); font.weight: Font.ExtraBold }
    }
    Rectangle { objectName: "mixNow"; x: mixer.card.lineX - 1.5; y: mixer.topY; width: 3; height: mixer.endY - mixer.topY; color: "#FFFFFF" }
}
