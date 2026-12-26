/*
  Q Light Controller Plus
  TrackWaveCard.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_LIVEDECK_R702 (Tobias 12-23: "kan bedst lide live deck, saa byg det hele med den", prototype approved):
// the track on the Track page. On top the whole song, standing still, with its sections; under it the wave rolls in
// under a fixed line, 12 bars ahead, and the next change rides in as a big flag that counts down. What is touched is
// what is changed: hold = a new flag, tap a flag = its kinds and REMOVE, drag = move, pulled down and out = gone.
//
// The wave itself is TrackWave (qmlui/trackwave.cpp): pictures painted once, here only moved. frame() runs once a
// frame while the song plays and the card is seen, and sets a handful of numbers; the flags, bar lines and poles
// are children of one Item (scene) that slides. Nothing here is asked by the light: the engine never waits for it.
// TRACK_APP_MIXVIEW_R704: WAVE 1 / 2 = which drawing the big wave has (manager.waveStyle). While the DJ mixes, two songs
// stand against one line: TrackMixLayer.qml, loaded over the wave as soon as a second deck plays, and gone after it.

import QtQuick

import org.qlcplus.classes 1.0

Item
{
    id: card
    clip: true

    // ---------------------------------------------------------------- from the page
    property var page: null                     // trackViewRoot: ks, currentBeat, barOf(), the PLAN's model and card
    property var manager: null                  // trackManager
    property var engine: null                   // trackEngine
    property real stripY: height - 56           // the strip's buttons (PLAN, SAVED, the thumbs are the page's own) ...
    property real stripH: 48
    property real stripFrom: 0                  // ... and the free room between them, for the seven kinds
    property real stripTo: width
    property bool covered: false                // SETTINGS, HELP or the closing warning lies over the card
    signal touched()                            // a finger on a flag or a hold: the page closes what is open in the strip

    readonly property bool busy: mode !== "roll"
    readonly property bool stripTaken: mode === "drag" || mode === "place"
    readonly property bool rowOpen: mode === "placed" || mode === "chosen"
    readonly property int beatCount: manager ? manager.beatCount : 0
    readonly property bool playing: !!manager && manager.playing === true
    readonly property bool editable: !!manager && manager.roleMode === true
    readonly property bool animate: page ? page.animate : true
    readonly property bool planOn: page && !low ? page.planShown : false
    // TRACK_APP_CONTROL2_R713: CONTROL stands up over the middle (TrackControlAhead.qml): of the rolling wave only lowW is seen, so the line of now
    // goes to lowX, PLAN's lane folds away, and nothing here can be touched or changed. The card keeps its size, nothing is painted anew
    property bool low: false
    property real lowW: width
    property real lowX: 0
    property real lowE: low ? 1 : 0
    Behavior on lowE { enabled: card.animate; NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
    onLowChanged: { if (low) drop(); wake() }
    visible: beatCount > 0

    // ---------------------------------------------------------------- sizes: the prototype's, drawn at 1920 x 1080
    readonly property real ks: page ? page.ks : 0.931
    readonly property real u: ks / 0.93103
    readonly property real v: Math.min(u, height / 423)        // a low card (1366 x 768): the overview gives first
    readonly property real dpr: Math.max(1, Screen.devicePixelRatio)
    function px(x) { return Math.round(x * dpr) / dpr }
    function fs(n) { return Math.max(11, Math.round(n * u)) }
    readonly property int ox: Math.round(11 * u)
    readonly property int orY: Math.round(6 * v)
    readonly property int orH: Math.max(20, Math.round(30 * v))
    readonly property int laneH: planOn ? Math.max(18, Math.round(26 * v)) : 0
    readonly property int laneY: orY + orH + Math.round(3 * v)
    readonly property int owY: laneY + (planOn ? laneH + Math.round(3 * v) : 0)
    readonly property int owH: Math.max(18, Math.round(40 * v))
    readonly property int liveY: owY + owH + Math.round(9 * v)
    readonly property int ribH: Math.max(44, Math.round(48 * u))
    readonly property int ribGap: Math.max(5, Math.round(7 * u))
    readonly property int ribY0: Math.round(stripY) - ribGap - ribH
    readonly property int kindH: Math.round(Math.max(stripH, 60 * u))
    readonly property int lift: kindH > stripH + 1 ? Math.round(kindH - stripH + 2 * u) : 0
    readonly property int numH: Math.max(15, Math.round(20 * u))
    readonly property real ribY: px(ribY0 - lift * rowE)
    readonly property real liveH: ribY - 2 - liveY
    readonly property int lineX: Math.round(470 * u + (lowX - 470 * u) * lowE)           // where the music is
    onLineXChanged: wake()
    readonly property real tagMin: Math.max(80, Math.round(98 * u))
    readonly property real bigH: Math.max(36, Math.round(62 * Math.min(u, (ribY0 - liveY) / 130)))
    readonly property real bigU: bigH / 62

    // the strip's row of kinds comes in (0 .. 1)
    property real rowE: rowOpen ? 1 : 0
    Behavior on rowE { enabled: card.animate; NumberAnimation { duration: 190; easing.type: Easing.OutCubic } }

    // ---------------------------------------------------------------- colours
    readonly property color cCard: "#111115"
    readonly property color cWell: "#0C0C10"
    readonly property color cTile: "#202027"
    readonly property color cLight: "#F4F4F6"
    readonly property color cInk: "#0C0C10"
    readonly property color cGold: "#E3B44F"
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    readonly property var order: [ "normal", "drive", "break", "build", "drop", "intro", "outro" ]
    readonly property var kinds:
    {
        var c = { "normal": [ "#9AA0A6", "#DADDE1" ], "drive": [ "#C2566E", "#F3A0B2" ], "break": [ "#2F7FD0", "#86C0FF" ],
                  "build": [ "#E0921A", "#FFC56B" ], "drop": [ "#E23B3B", "#FF9C96" ], "intro": [ "#5FB37A", "#9BE0B2" ],
                  "outro": [ "#8C6BB1", "#D0B4F0" ] }
        var o = ({}), base = Qt.color("#111115")
        for (var k in c)
        {
            var a = Qt.color(c[k][0]), t = Qt.color(c[k][1])
            o[k] = { name: k.toUpperCase(), c: a, t: t, tone: mix(base, a, 0.42), here: mix(base, a, 0.33), deep: mix(base, a, 0.22),
                     past: mix(base, a, 0.15), pastTag: mix(mix(base, a, 0.15), a, 0.12), pt: mix(base, t, 0.5) }
        }
        return o
    }
    readonly property var noKind: ({ name: "NEW", c: cLight, t: cInk, tone: "#4A4A55", here: "#2A2A32", deep: "#2A2A32", past: "#2A2A32", pastTag: "#2A2A32", pt: cInk })
    function kindOf(type) { return type === "" ? noKind : (kinds[type] !== undefined ? kinds[type] : kinds["normal"]) }

    // ---------------------------------------------------------------- the flags, in order, each with its place in the song
    property int gridTick: 0                    // the beats' places changed (a new track, or its grid came)
    readonly property var flags:
    {
        var dep = gridTick, mk = manager ? manager.markers : [], out = []
        for (var i = 0; i < mk.length; i++)
            out.push({ beat: mk[i].beat, type: mk[i].type, own: mk[i].own === true, key: mk[i].beat, ms: manager.waveMs(mk[i].beat) })
        out.sort(function(a, b) { return a.beat - b.beat })
        return out
    }
    function flagAt(beat) { for (var i = 0; i < flags.length; i++) if (flags[i].beat === beat) return flags[i]; return null }
    // the song's first flag, in its first bar: it takes another kind, but it stays (0: the song starts without one)
    readonly property int lockBeat: flags.length > 0 && flags[0].beat <= downbeat + 1 && flags[0].beat !== walked ? flags[0].beat : 0
    property int walked: 0                      // a flag the arrows brought to the start: still in the hand, so it can walk back
    // the flag a finger at the beat b means, n the bar line nearest to it: one that stands for that bar (on it, up to two beats
    // early or one late) or that is nearer than it - not a second flag beside it. Of more the nearest. but: the one in the hand
    function flagBy(n, b, but)
    {
        var r = 0
        for (var i = 0; i < flags.length; i++)
        {
            var f = flags[i].beat
            if ((f >= n - 2 && f <= n + 1 || Math.abs(f - b) < Math.abs(n - b)) && f !== but && (r === 0 || Math.abs(f - b) < Math.abs(r - b))) r = f
        }
        return r
    }
    readonly property int cur: Math.max(1, page ? page.currentBeat : 1)
    readonly property int downbeat: manager ? (manager.downbeat || 0) : 0
    readonly property int hereI: { var r = -1; for (var i = 0; i < flags.length; i++) if (flags[i].beat <= cur) r = i; return r }
    readonly property int hereBeat: flags[hereI] !== undefined ? flags[hereI].beat : 0     // 0: before the first flag, which plays as NORMAL
    // the next CHANGE: a flag of the same kind is not one (the top bar's "Next:" says the same)
    readonly property int nextI:
    {
        var now = flags[hereI] !== undefined ? flags[hereI].type : "normal"
        for (var i = 0; i < flags.length; i++)
            if (flags[i].beat > cur && flags[i].type !== now) return i
        return -1
    }
    readonly property int nextBeat: nextI >= 0 ? flags[nextI].beat : 0
    readonly property string nextType: nextI >= 0 ? flags[nextI].type : ""
    readonly property int nextBars: Math.max(1, Math.ceil(((nextI >= 0 ? nextBeat : beatCount + 1) - cur) / 4))

    // ---------------------------------------------------------------- what is being done
    //  roll | place (a finger sets a new flag) | placed (let go: pick its kind) | chosen (a flag, its kinds) | drag | done
    property string mode: "roll"
    property int sel: 0                         // the chosen / dragged flag, by its BEAT
    property int draftBeat: 0                   // where the new or the dragged flag would stand
    property int draftOn: 0                     // a new one where a flag stands already (flagBy): that flag
    property bool draftOver: false              // the finger is on the whole song still
    property real draftDx: 0
    property bool draftHeld: false              // the flag keeps its distance to the finger (draftDx)
    property string likely: ""                  // the kind the music suggests
    property bool hot: false                    // the finger is down in the strip: let go = away
    property bool calling: false                // our own call to the manager: its markersChanged is expected
    property var ptr: null                      // the finger
    property real fingerX: 0
    property real fingerY: 0
    readonly property bool editing: mode === "place" || mode === "placed" || mode === "drag" || mode === "chosen"
    readonly property int editBeat: mode === "chosen" ? sel : draftOn > 0 ? draftOn : draftBeat
    readonly property int heldKey: mode === "chosen" || mode === "drag" ? sel : 0       // the flag in the hand
    readonly property var editKind:
    {
        var f = heldKey > 0 ? flagAt(sel) : (editing && draftOn > 0 ? flagAt(draftOn) : null)
        return f ? kindOf(f.type) : null
    }

    // the flags as they will be if he lets go now
    readonly property var shown:
    {
        var o = flags, n = null, i
        if (mode === "drag")
        {
            o = []
            for (i = 0; i < flags.length; i++) if (flags[i].beat !== sel) o.push(flags[i]); else n = flags[i]
            if (!hot && n) o.push({ beat: draftBeat, type: n.type, own: n.own, key: n.beat, ms: manager.waveMs(draftBeat) })
        }
        else if (((mode === "place" && !hot) || mode === "placed") && draftOn === 0)
        {
            o = flags.slice()
            o.push({ beat: draftBeat, type: "", own: false, key: -1, ms: manager.waveMs(draftBeat) })
        }
        else
            return flags
        o.sort(function(a, b) { return a.beat - b.beat })
        return o
    }

    // ---------------------------------------------------------------- words
    function inBar(b) { return ((b - 1 - downbeat) % 4 + 4) % 4 }
    function barName(b) { var r = inBar(b); return qsTr("BAR") + " " + (page ? page.barOf(b) : 1) + (r ? "." + (r + 1) : "") }
    function distName(b)
    {
        var d = b - cur, a = Math.abs(d)
        if (d === 0) return qsTr("NOW")
        var beats = d > 0 ? a <= 4 : a < 4
        var n = beats ? a : (d > 0 ? Math.ceil(a / 4) : Math.round(a / 4))
        var s = n + " " + (beats ? (n === 1 ? qsTr("BEAT") : qsTr("BEATS")) : (n === 1 ? qsTr("BAR") : qsTr("BARS")))
        return d > 0 ? qsTr("IN") + " " + s : s + " " + qsTr("AGO")
    }
    // the bar line a finger means, as TrackManager::snapBar(); own: a flag may go back to the beat it came from
    function snap(b, own)
    {
        var db = downbeat, last = beatCount - (((beatCount - 1 - db) % 4) + 4) % 4
        var c = [ Math.max(db + 1, Math.min(last, db + 1 + 4 * Math.round((b - 1 - db) / 4))) ]
        if (own > 0) c.push(own)
        if (b < db + 2.2) c.push(1)
        var r = c[0]
        for (var i = 1; i < c.length; i++) if (Math.abs(c[i] - b) < Math.abs(r - b)) r = c[i]
        return r
    }
    FontMetrics { id: fmTag; font.pixelSize: card.fs(18); font.bold: true }
    FontMetrics { id: fmLane; font.pixelSize: card.fs(12); font.bold: true }
    FontMetrics { id: fmChip; font.pixelSize: card.fs(13); font.bold: true }

    // ---------------------------------------------------------------- where each flag's tag stands: at its pole,
    //  pushed aside only when two would touch. In px of the song at zoom camK (scene slides them)
    property var lay: []
    property bool layOld: true
    onShownChanged: layOld = true
    onUChanged: { layOld = true; wake() }
    onHeldKeyChanged: layOld = true
    onTagMinChanged: layOld = true
    function arrange()
    {
        layOld = false
        var fl = shown, k = camK, n = fl.length, r = [], cl = [], run = 0, i
        for (i = 0; i < n; i++)
        {
            var w = Math.ceil(Math.max(tagMin, fmTag.advanceWidth(kindOf(fl[i].type).name) + 42 * u))
            var pole = fl[i].ms * k, want = pole - run, wt = (fl[i].key === heldKey || fl[i].key === -1) ? 60 : 1
            r.push({ beat: fl[i].beat, type: fl[i].type, own: fl[i].own, key: fl[i].key, w: w, run: run, x: 0, pole: pole,
                     endPole: i + 1 < n ? fl[i + 1].ms * k : lengthMs * k + 3 * u, endBeat: i + 1 < n ? fl[i + 1].beat : beatCount + 1000 })
            run += w + 4
            var c = { s: want * wt, w: wt, a: i, b: i }
            while (cl.length > 0 && cl[cl.length - 1].s / cl[cl.length - 1].w > c.s / c.w)
            {
                var p = cl.pop()
                c = { s: p.s + c.s, w: p.w + c.w, a: p.a, b: i }
            }
            cl.push(c)
        }
        for (var q = 0; q < cl.length; q++)
            for (i = cl[q].a; i <= cl[q].b; i++) r[i].x = px(cl[q].s / cl[q].w + r[i].run)
        lay = r
    }

    // ---------------------------------------------------------------- the camera
    //  rolling: the music under a fixed line.  open: the wave stands, about 8 bars wide.  camE runs from the one to the
    //  other, and the place that was touched stays under the finger all the way.
    readonly property real lengthMs: { var dep = gridTick; return manager ? Math.max(1, manager.waveLengthMs) : 1 }
    readonly property real barMs: { var dep = gridTick; return manager && beatCount > 8 ? Math.max(400, (manager.waveMs(beatCount) - manager.waveMs(1)) / (beatCount - 1) * 4) : 1900 }
    // one px (or a whole number of them) a frame at 60 Hz: nothing is resampled, nothing shimmers. pitch: the deck's own
    // tempo against the song's, so that holds on a pitched deck too (followed slowly: see pitchLook)
    property real pitch: 1.0
    readonly property real kFrame: Math.max(1, Math.round(0.06 * u * dpr * 1000 / 60)) / (dpr * 1000 / 60)
    readonly property real k0: kFrame / pitch
    readonly property int drawing: manager && manager.waveStyle === 2 ? 2 : 1       // TRACK_APP_MIXVIEW_R704: his WAVE button
    readonly property real k1: width / 8 / barMs
    property real camE: 0
    property real camK: 0.06
    property real camLeft: 0                    // the song's ms at the left edge
    property real sceneX: 0
    property real nowX: lineX                   // the music, on the card
    property real posMs: 0
    property var cam: ({ from: 0, to: 0, ts: 0, dur: 1, aT: 0, t0: 0, t0T: 0, lag: 0, lag0: 0, lagTs: -1, frozen: false, off: null, base: 0, loop: false, fresh: true })
    property real poleX: -1                     // the pole in the hand: it springs from bar to bar
    property real bigX: 0                       // the next change
    property real bigOff: 0
    property bool bigOut: false                 // no room for it beside the tag in the hand
    property bool bigRides: false               // ... it hangs on its pole
    property real aimMs: 0                      // the open wave's left edge, where it is going
    property int stickI: -1                     // the section he is in: its flag waits at the left edge
    property real stickX: 0
    property bool stickGone: false              // ... its pole has left the picture
    property int bar0: 0
    readonly property bool opened: camE > 0.98
    onK0Changed: { cam.off = null; layOld = true; wake() }
    onK1Changed: { layOld = true; wake() }
    onWidthChanged: { cam.off = null; layOld = true; wake() }
    onHeightChanged: wake()

    function xOf(ms) { return (ms - camLeft) * camK }
    function xBeat(b) { return (manager.waveMs(b) - camLeft) * camK }
    function clamp(x, a, b) { return x < a ? a : (x > b ? b : x) }
    function easeIO(t) { return t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2 }
    function go(to, ms) { cam.from = camE; cam.to = to; cam.ts = Date.now(); cam.dur = animate ? ms * Math.max(0.35, Math.abs(to - camE)) : 1; wake() }
    function cut() { if (animate) cutFade.restart() }

    function openAt(t, x)                       // open the wave so that the song's t stands at x
    {
        var W = width
        if (camE < 0.02)
        {
            cam.aT = t
            cam.t0 = cam.t0T = t - x / k1
            var xr = lineX + (t - (cam.base - cam.lag)) * k0
            if (Math.abs(xr - x) > 1.3 * W) { cam.lag = cam.base - (t - ((xr > x ? 1.1 * W + x : x - 1.1 * W) - lineX) / k0); cut() }
            cam.lagTs = -1
            cam.frozen = true
        }
        else
        {
            var nt = t - x / k1
            if (Math.abs(nt - cam.t0) * k1 > 1.3 * W) { cam.t0 = nt - Math.sign(nt - cam.t0) * 0.8 * W / k1; cut() }
            cam.t0T = nt
            if (camE > 0.98) cam.aT = t
        }
        if (cam.to !== 1) go(1, 280)
    }
    function closeCam()
    {
        if (cam.to === 0 && camE === 0) { unfreeze(); return }
        var W = width
        if (camE > 0.98)
        {
            cam.t0T = cam.t0
            cam.aT = clamp(cam.base, cam.t0, cam.t0 + W / k1)
            cam.lag = 0
            var xr = lineX + (cam.aT - cam.base) * k0, xo = (cam.aT - cam.t0) * k1
            if (Math.abs(xr - xo) > 1.4 * W)
            {
                cam.aT = cam.base + (xo + Math.sign(xr - xo) * 1.1 * W - lineX) / k0
                cam.t0 = cam.t0T = cam.aT - xo / k1
                cut()
            }
        }
        unfreeze()
        go(0, 460)
    }
    function unfreeze() { if (cam.frozen) { cam.frozen = false; runHome() } }
    function runHome() { cam.lag0 = cam.lag; cam.lagTs = Date.now(); wake() }

    // the DJ's loop: the wave stands and the line walks round in it - rolling, it would jump back at every turn
    readonly property int loopA: manager && manager.loopFromBeat !== undefined ? manager.loopFromBeat : -1
    readonly property int loopB: manager && manager.loopToBeat !== undefined ? manager.loopToBeat : -1
    readonly property bool loopOn: loopA > 0 && loopB >= loopA
    readonly property real loopMs0: { var dep = gridTick; return loopOn ? manager.waveMs(loopA) : 0 }
    readonly property real loopMs1: { var dep = gridTick; return loopOn ? manager.waveMs(loopB + 1) : 0 }
    readonly property string loopName: { var n = loopOn ? loopB - loopA + 1 : 0; return n % 4 === 0 ? n / 4 + " " + (n === 4 ? qsTr("BAR") : qsTr("BARS")) : n + " " + (n === 1 ? qsTr("BEAT") : qsTr("BEATS")) }
    readonly property bool loopStands: loopOn && (loopMs1 - loopMs0) * k0 < (low ? lowW : width) - lineX - 60 * u

    function camera(dt, real)
    {
        var W = width, now = Date.now(), base = loopStands ? loopMs0 : posMs, step = base - cam.base
        if (cam.fresh) { cam.lag = 0; cam.lagTs = -1; cam.off = null; cam.loop = loopStands; cam.fresh = false; step = 0; if (cam.to === 0) cam.frozen = false }
        else if (cam.loop !== loopStands || Math.abs(step - (loopStands ? 0 : real * pitch)) > 140)
        {
            // a jump (a hot cue, a loop let go): the wave runs there; too long a way is a cut
            cam.loop = loopStands
            if (!cam.frozen && cam.to === 0)
            {
                if (Math.abs(cam.lag + step) * k0 < 1.3 * W && animate) { cam.lag += step; cam.lag0 = cam.lag; cam.lagTs = now }
                else { cam.lag = 0; cam.lagTs = -1; cut() }
            }
            cam.off = null
        }
        cam.base = base
        if (camE !== cam.to)
        {
            var p = clamp((now - cam.ts) / cam.dur, 0, 1)
            camE = p >= 1 ? cam.to : cam.from + (cam.to - cam.from) * easeIO(p)
        }
        if (cam.frozen) cam.lag = camE === 1 ? 0 : cam.lag + step
        else if (cam.lag !== 0)
        {
            var q = cam.lagTs < 0 || !animate ? 1 : clamp((now - cam.lagTs) / clamp(260 + Math.abs(cam.lag0) * 0.25, 260, 640), 0, 1)
            cam.lag = q >= 1 ? 0 : cam.lag0 * (1 - easeIO(q))
        }
        cam.t0 += (cam.t0T - cam.t0) * (animate ? 1 - Math.exp(-dt / 60) : 1)
        if (Math.abs(cam.t0T - cam.t0) * k1 < 0.3) cam.t0 = cam.t0T
        var at = base - cam.lag, k, l
        if (camE === 0)
        {
            k = k0
            var o = (at * k0 - lineX) * dpr, n = Math.round(o)
            if (playing && cam.lag === 0 && cam.off !== null)
            {
                var s = cam.off + (loopStands ? 0 : Math.round(dt * pitch * k0 * dpr))
                if (Math.abs(s - o) < 0.95) n = s
            }
            cam.off = n
            l = n / dpr / k0
        }
        else
        {
            cam.off = null
            k = k0 * Math.pow(k1 / k0, camE)
            var xr = lineX + (cam.aT - at) * k0, xo = (cam.aT - cam.t0) * k1
            l = cam.aT - (xr + (xo - xr) * camE) / k
            if (camE === 1) l = Math.round(l * k1 * dpr) / (k1 * dpr)
        }
        if (k !== camK) { camK = k; layOld = true }
        camLeft = l
        sceneX = camE === 0 || camE === 1 ? -Math.round(l * k * dpr) / dpr : -l * k
        nowX = camE === 0 && cam.lag === 0 && !loopStands ? lineX : px((posMs - l) * k)
    }

    // ---------------------------------------------------------------- one frame
    property bool settling: true                // something still moves (or was touched) while the song stands
    property int stillFrames: 0
    function wake() { stillFrames = 0; settling = true }
    readonly property bool seen: visible && !covered && width > 0 && !!manager
                                 && card.Window.visibility !== Window.Minimized && card.Window.visibility !== Window.Hidden
    onSeenChanged: { cam.fresh = true; if (!seen) drop(); wake() }
    onPlayingChanged: wake()
    onCurChanged: if (!playing) wake()          // moved by hand while paused
    FrameAnimation
    {
        id: clock
        objectName: "liveDeckClock"
        running: card.seen && (card.playing || card.settling || card.ptr !== null || card.mixRolls)
        onRunningChanged: if (running) card.cam.fresh = true
        onTriggered: card.frame(frameTime * 1000)
    }
    function frame(real)
    {
        var dt = clamp(real, 1, 60), W = width, i
        if (cam.fresh) { real = 16.7; dt = 16.7 }
        posMs = manager.wavePosMs()
        if (ptr && !ptr.go && !ptr.dead && !ptr.pan && Date.now() - ptr.ts >= (ptr.h.k === "over" ? holdOver : holdMs)) held()
        if (ptr && ptr.go) follow(dt, ptr)
        camera(dt, real)
        if (layOld) arrange()

        // the bar lines in sight
        var b0 = Math.floor((manager.waveBeat(camLeft) - 1 - downbeat) / 4)
        if (b0 !== bar0) bar0 = b0

        // the section he is in: its flag stays at the left edge until the next one pushes it out
        var st = -1
        for (i = 0; i < lay.length && lay[i].pole + sceneX <= 0; i++) st = i
        if (st < 0 && lay.length > 0) st = 0
        var sx = 0, gone = false
        if (st >= 0 && lay[st].x + sceneX < ox && lay[st].key !== heldKey)
        {
            sx = ox
            gone = lay[st].pole + sceneX < -2
            if (st + 1 < lay.length) sx = Math.min(sx, lay[st + 1].x + sceneX - lay[st].w - 4)
        }
        else st = -1
        stickX = sx; stickGone = gone; stickI = st

        // the pole in the hand
        if (editing && !hot)
        {
            var xt = rowOpen && camE === 1 ? (manager.waveMs(editBeat) - cam.t0T) * k1 : xBeat(editBeat)
            if (poleX < -1e5 || camE < 1 || !animate || Math.abs(poleX - xt) > W * 0.4) poleX = xt
            else { var nx = poleX + (xt - poleX) * (1 - Math.exp(-dt / 38)); poleX = Math.abs(nx - xt) < 0.6 ? xt : nx }
        }
        else poleX = -1e6

        // the next change: it waits at the right edge, its pole picks it up, it rides in
        var dock = W - ox - bigFlag.width, xp = nextI >= 0 ? xOf(flags[nextI].ms) : 1e7
        if (mode === "drag" && sel === nextBeat) xp = 1e7
        var bx = clamp(Math.min(dock, xp - 2), ox, dock), out = false
        if ((mode === "chosen" || mode === "drag") && nextI >= 0 && sel === nextBeat && !hot) out = true      // the tag on its pole says it already
        else if (editing && !hot)
        {
            var a0 = editTag.x - (rowOpen ? arrowW + 4 : 0), a1 = editTag.x + editTag.width + (rowOpen ? arrowW + 4 : 0)
            var over = function(a) { return a < a1 + 8 && a + bigFlag.width > a0 - 8 }
            if (over(bx)) { if (!over(dock)) bx = dock; else if (!over(ox)) bx = ox; else out = true }
        }
        if (!out && !bigOut && (camE > 0 || editing) && Math.abs(bx - bigGo) > 60 * u && Math.abs(bigOff) < 200 * u) bigOff += clamp(bigGo - bx, -300, 300)
        bigGo = bx
        bigOff = Math.abs(bigOff) < 0.4 || !animate ? 0 : bigOff * Math.exp(-dt / 70)
        bigOut = out
        bigX = px(bx + bigOff)
        bigRides = nextI >= 0 && Math.abs(xp - 2 - bigX) < 3
        aimMs = cam.t0T

        // at rest and the song stands: nothing more to draw until something happens
        var still = !ptr && mode === "roll" && camE === cam.to && cam.lag === 0 && !cam.frozen && bigOff === 0 && rowE === (rowOpen ? 1 : 0)
        if (editing && !ptr && camE === cam.to && cam.t0 === cam.t0T && bigOff === 0 && Math.abs(poleX - xBeat(editBeat)) < 0.6) still = true
        if (mixLoad.item && mixLoad.item.frame(dt)) still = false          // TRACK_APP_MIXVIEW_R704
        stillFrames = still ? stillFrames + 1 : 0
        if (stillFrames > 6 && settling) settling = false
    }
    property real bigGo: 0

    // the deck's pitch, read off the song's own clock (Link's tempo can be another deck's): taken over when two looks
    // of 4 s agree, never in the middle of a pitch, a loop or an edit
    Timer
    {
        id: pitchLook
        property real last: 0
        property real ms: 0
        property real at: 0
        interval: 4000; repeat: true; running: card.seen && card.playing && !card.busy && !card.loopOn && !card.mixUp
        onRunningChanged: { at = 0; last = 0 }
        onTriggered:
        {
            var now = Date.now(), pos = card.manager.wavePosMs(), was = at
            var r = was > 0 && now > was ? (pos - ms) / (now - was) : 0
            at = now; ms = pos
            if (r < 0.8 || r > 1.25) { last = 0; return }
            if (Math.abs(r - last) < 0.002 && Math.abs(r - card.pitch) > 0.003) card.pitch = Math.abs(r - 1) < 0.002 ? 1 : (r + last) / 2
            last = r
        }
    }

    // ---------------------------------------------------------------- two songs at once (TRACK_APP_MIXVIEW_R704)
    //  The manager says when (mixView) and which songs (mixTop, mixBottom); here it is folded in and out. It comes when
    //  both waves are painted and nothing is in the hand (a flag, a finger, the PLAN's open card), and goes when the big
    //  wave under it has its song
    readonly property bool mixAsked: !!manager && manager.mixView === true && beatCount > 0
    readonly property bool mixComes: !!manager && manager.mixShown === true && !!manager.mixTop && !!manager.mixBottom
                                     && manager.mixTop.waveReady === true && manager.mixBottom.waveReady === true
    readonly property bool mixFree: mode === "roll" && camE === 0 && ptr === null && !(page && page.planCardOpen === true)
    readonly property bool mixPainted: mixLoad.item !== null && mixLoad.item.ready === true
    readonly property bool mixBack: songThere && songIn >= 1
    property bool mixUp: false
    property int mixSide: 0                     // the song the light follows as it folds: 0 the upper, 1 the lower one
    property real mixA: mixUp ? 1 : 0           // 0 = the card as ever, 1 = the two songs
    Behavior on mixA { enabled: card.animate; NumberAnimation { duration: 350; easing.type: Easing.InOutCubic } }
    readonly property bool mixShows: mixUp || mixA > 0
    readonly property bool mixRolls: mixShows && mixLoad.item !== null && mixLoad.item.playing === true
    readonly property real under: mixA >= 0.5 ? 0 : 1       // all of it lies under the mix: nothing here is drawn then
    onMixAskedChanged: mixLook()
    onMixFreeChanged: Qt.callLater(mixLook)     // after the finger's own: letting go of a flag may open it
    onMixPaintedChanged: mixLook()
    onMixShowsChanged: { if (mixShows && mixLoad.item) mixLoad.item.frame(16); wake() }     // at its place from the first picture on
    function mixLook()
    {
        if (mixAsked)
        {
            mixLeave.stop()
            if (!mixUp && mixFree && mixPainted) { mixSide = manager.mixLight === 1 ? 1 : 0; mixUp = true }
        }
        else if (mixUp && manager && manager.mixShown === false && mixBack) mixEnd()       // MIX OFF: at once
        else if (mixUp && !mixLeave.running) { mixLeave.n = 0; mixLeave.start() }
    }
    function mixEnd() { mixLeave.stop(); mixSide = manager && manager.mixLight === 1 ? 1 : 0; mixUp = false }
    // the mix is over (or blinked: another song came in on that deck). The wave under it gets a second to have its song
    Timer { id: mixLeave; property int n: 0; interval: 200; repeat: true; onTriggered: if (card.mixBack || ++n >= 5) card.mixEnd() }
    // the wave under it is painted for the speed its lane has: nothing jumps when it comes up
    readonly property real mixPitch: mixUp && mixLoad.item !== null ? mixLoad.item.litPitch : 0
    onMixPitchChanged: if (mixPitch > 0.4 && Math.abs(mixPitch - pitch) > 0.0001) pitch = mixPitch
    Loader
    {
        id: mixLoad
        z: 3
        active: card.mixComes || card.mixAsked || card.mixShows
        asynchronous: true
        Component.onCompleted: setSource("TrackMixLayer.qml", { card: card })
    }

    // ---------------------------------------------------------------- the hand
    readonly property int holdMs: 400
    readonly property int holdOver: 650         // on the whole song a tap is a bigger thing: a slow one is no new flag
    // the tap that chose a flag. A double tap's second half lands where the wave has moved on: it would shut it, take the
    // flag next to it, or move it a beat (the arrows come up there)
    property var tapped: ({ at: 0, x: 0, y: 0 })
    function twice(ts, x, y) { return mode === "chosen" && ts - tapped.at < 500 && Math.abs(x - tapped.x) < 60 * u && Math.abs(y - tapped.y) < 60 * u }
    // TRACK_APP_NUDGESAVE_R703: he lets go of the flag: the taps on its arrows are saved at once
    function setMode(m) { if (mode === "chosen" && m !== "chosen") manager.nudgeDone(); mode = m; if (m !== "chosen") walked = 0; away.restart(); wake() }
    Timer { id: away; interval: 12000; running: false; onTriggered: if (card.rowOpen && !card.ptr) card.leave() }    // left alone: it closes
    function reset()                            // another track: nothing of the old one stays in the hand
    {
        ptr = null; hot = false; sel = 0; likely = ""; draftOn = 0; draftHeld = false; walked = 0
        mode = "roll"
        camE = 0; cam.to = 0; cam.frozen = false; cam.fresh = true
        wipeRun.stop(); wipeP = 1; landRun.stop(); landW = 0
        bigOff = 0; lastNext = null
        wake()
    }
    function drop() { if (ptr) cancel(); if (mode !== "roll") leave() }      // SETTINGS, HELP, a warning over the card: no edit lands
    function leave() { setMode("roll"); draftOn = 0; sel = 0; hot = false; draftHeld = false; closeCam() }
    function choose(beat, keep)
    {
        var f = flagAt(beat)
        if (!f) return
        touched()
        draftOn = 0; hot = false; likely = ""; walked = 0; sel = beat
        setMode("chosen")
        var x = xOf(f.ms)
        openAt(f.ms, keep && x > 0 && x < width ? x : clamp(x, width * 0.2, width * 0.8))
    }
    Timer { id: done; interval: 420; onTriggered: if (card.mode === "done") card.leave() }
    function finish(beat, from, at)             // the edit is in: it lands, then the wave closes by itself
    {
        hot = false
        if (from !== "") { wipeBeat = beat; wipeFrom = from; wipeAt = at; if (animate) wipeRun.restart(); else wipeP = 1 }
        setMode("done")
        done.restart()
    }
    function call(f) { calling = true; var r = f(); calling = false; return r }
    function setKind(k)
    {
        if (mode === "placed")
        {
            var under = "", b = draftBeat
            for (var i = 0; i < flags.length; i++) if (flags[i].beat < b) under = flags[i].type
            if (call(function() { return manager.addMarker(b, k, true) }) === 0) { leave(); return }
            sel = b
            finish(b, under, b)
            return
        }
        var f = flagAt(sel), was = f ? f.type : ""
        if (!f || was === k) { leave(); return }
        call(function() { manager.setMarkerType(manager.markerAt(card.sel), k) })
        finish(sel, was, sel)
    }
    function removeFlag()
    {
        var f = flagAt(sel), at = sel, was = f ? f.type : "", before = 0
        if (!f || sel === lockBeat) { leave(); return }
        for (var i = 0; i < flags.length; i++) if (flags[i].beat < at) before = flags[i].beat
        call(function() { manager.removeMarker(manager.markerAt(at)) })
        sel = 0
        finish(before, was, at)
    }
    function nudge(d)
    {
        away.restart()
        wake()
        var was = manager.waveMs(editBeat)
        if (mode === "placed")
        {
            var b = draftBeat + d
            while (flagAt(b)) b += d
            if (b < 1 || b > beatCount) return
            draftBeat = b
            likely = manager.waveSuggest(b)
        }
        else if (mode === "chosen" && sel !== lockBeat)
        {
            var to = flagAt(sel) ? sel + d : 0
            while (to > 0 && flagAt(to)) to += d
            if (to <= lockBeat || to > beatCount) return
            walked = to
            var nb = call(function() { return manager.nudgeMarker(manager.markerAt(card.sel), d) })
            if (nb > 0) sel = nb
        }
        // the wave slides a beat, the tag and its arrows stay under the finger: two taps are two beats
        var ms = manager.waveMs(editBeat), x = (was - cam.t0T) * k1
        cam.t0T = x < width * 0.08 || x > width * 0.92 ? ms - width / 2 / k1 : cam.t0T + ms - was
    }
    function undo() { if (mode !== "roll") leave(); call(function() { manager.undoMarkers() }) }

    // what lies under a finger: the flags first, then the whole song on top, else the wave
    function hitAt(x, y)
    {
        var i, l
        if (editing && !hot && editTag.visible && x >= editTag.x - 6 && x < editTag.x + editTag.width + 6 && y >= editTag.y - 4 && y < editTag.y + editTag.height + 4)
            return { k: "none" }
        if (bigFlag.visible && nextI >= 0 && x >= bigX && x < bigX + bigFlag.width && y >= liveY && y < liveY + Math.max(48, bigH))
            return { k: "flag", beat: nextBeat, fixed: Math.abs(xOf(flags[nextI].ms) - 2 - bigX) > 3 }
        if (y >= ribY - 3 && y < ribY + ribH + 4)
        {
            if (stickI >= 0 && x >= stickX - 2 && x < stickX + lay[stickI].w + 2)
                return { k: "flag", beat: lay[stickI].key, fixed: stickGone || lay[stickI].key === lockBeat }
            for (i = lay.length - 1; i >= 0; i--)
            {
                l = lay[i].x + sceneX
                if (i !== stickI && x >= l - 2 && x < l + lay[i].w + 2)
                    return { k: "flag", beat: lay[i].key, fixed: lay[i].key === lockBeat }
            }
            return { k: "wave", plan: planAt((x - sceneX) / camK) }
        }
        if (y < liveY - 5)
            return { k: "over", plan: planOn && y >= laneY ? planAt((x - ox) / ovK) : 0 }
        return { k: "wave", plan: 0 }
    }
    // PLAN on: the coming section at the song's ms whose lamps he may pick (0: none)
    function planAt(ms)
    {
        if (!planOn) return 0
        var b = manager.waveBeat(ms), m = page.planModel
        for (var i = 0; i < m.length; i++)
            if (b >= m[i].beat && b < m[i].end) return page.planEditable(m[i]) ? m[i].beat : 0
        return 0
    }
    function press(x, y)
    {
        if (ptr || beatCount <= 0 || !editable) return      // the classic page (no roles) has no flags to touch
        if (mixShows) return                                // two songs: a finger does nothing, for as long as it stays down
        var h = hitAt(x, y)
        ptr = { x: x, y: y, x0: x, y0: y, ts: Date.now(), h: h, go: false, dead: false, pan: false, t0: cam.t0T }
        fingerX = x; fingerY = y
        away.restart(); wake()
        if ((h.k === "wave" || h.k === "flag") && cam.to === 0) { cam.frozen = true; cam.lagTs = -1 }       // a hand on the record: the wave stops, the clock goes on
    }
    function move(x, y)
    {
        var p = ptr
        if (!p) return
        p.x = x; p.y = y
        fingerX = x; fingerY = y
        away.restart(); wake()
        if (p.go || p.dead) return
        var d = Math.sqrt((x - p.x0) * (x - p.x0) + (y - p.y0) * (y - p.y0)), h = p.h
        if (h.k === "flag")
        {
            if (d > Math.max(10, 11 * u)) { if (h.fixed) p.dead = true; else startDrag() }
            return
        }
        if (h.k !== "none" && d > Math.max(11, 13 * u))
        {
            if (h.k === "wave" && cam.to === 1 && mode !== "done") p.pan = true
            else if (!p.pan) { p.dead = true; if (cam.to === 0) unfreeze() }
        }
        if (p.pan) cam.t0 = cam.t0T = clamp(p.t0 - (x - p.x0) / k1, -width / 2 / k1, lengthMs - width / 2 / k1)
    }
    function release(x, y)
    {
        var p = ptr
        if (!p) return
        move(x, y)
        ptr = null
        wake()
        if (p.go) { follow(1, p); letGo(); return }
        if (cam.to === 0) unfreeze()
        if (p.dead || p.pan) return
        if (twice(p.ts, p.x0, p.y0)) return
        var h = p.h
        if (h.k === "flag")
        {
            if (h.beat < 0) return
            if (mode === "chosen" && sel === h.beat) leave()
            else { choose(h.beat, false); tapped = { at: Date.now(), x: x, y: y } }
        }
        else if (h.plan > 0 && mode === "roll") pickPlan(h.plan)
        else if (h.k === "over")
        {
            var b = manager.waveBeat((x - ox) / ovK), f = lockBeat
            for (var i = 0; i < flags.length; i++) if (flags[i].beat <= b) f = flags[i].beat
            choose(f, false)
        }
        else if (h.k === "wave" && rowOpen) leave()
    }
    function pickPlan(beat) { var m = page.planModel; for (var i = 0; i < m.length; i++) if (m[i].beat === beat) { page.planTap(m[i]); return } }
    function cancel()
    {
        var p = ptr
        ptr = null
        hot = false
        if (!p) return
        if (mode === "place" || mode === "drag") leave()
        else if (cam.to === 0) unfreeze()
    }
    function held()                             // the finger stayed: a new flag, or the one under it in the hand
    {
        var h = ptr.h
        if (h.k === "flag") { if (!h.fixed) startDrag() }
        else if (h.k !== "none") startPlace()
    }
    function startDrag()
    {
        var p = ptr, h = p.h, x
        p.go = true
        hot = false
        touched()
        if (h.beat < 0)                         // the new one, not yet given a kind: move it once more
        {
            p.own = draftBeat
            draftDx = xBeat(draftBeat) - p.x0; draftHeld = true; draftOver = false
            setMode("place")
            return
        }
        var f = flagAt(h.beat)
        if (!f) { p.go = false; p.dead = true; return }
        x = xOf(f.ms)
        sel = f.beat; draftBeat = f.beat; draftOn = 0; draftOver = false; likely = ""; draftHeld = false
        setMode("drag")
        if (x < -40 || x > width + 40 || cam.to === 0) openAt(f.ms, clamp(p.x, width * 0.05, width * 0.95))
        else { draftDx = x - p.x; draftHeld = true }
    }
    function startPlace()
    {
        var p = ptr, over = p.h.k === "over", W = width
        p.go = true
        hot = false
        touched()
        var b = manager.waveBeat(over ? (p.x - ox) / ovK : camLeft + p.x / camK)
        draftBeat = snap(b, 0)
        draftOver = over; draftHeld = false; likely = ""; sel = 0
        draftOn = flagBy(draftBeat, b, 0)
        setMode("place")
        if (over) openAt(manager.waveMs(draftBeat), clamp(p.x, W * 0.1, W * 0.9))
        else if (cam.to === 0) openAt(manager.waveMs(draftBeat), clamp(p.x, W * 0.04, W * 0.96))
    }
    function follow(dt, p)
    {
        var W = width, b
        hot = p.y > ribY + ribH + 10 * u && !(draftOver && p.y < liveY)
        if (draftOver)
        {
            if (p.y > liveY + 8) draftOver = false
            else b = manager.waveBeat(clamp(p.x - ox, 0, W - 2 * ox) / ovK)
        }
        if (!draftOver)
        {
            if (camE > 0.5 && !hot)             // at the edge the wave walks on
            {
                var m = 90 * u, e = p.x < m ? -(m - p.x) / m : (p.x > W - m ? (p.x - W + m) / m : 0)
                if (e !== 0) cam.t0T = clamp(cam.t0T + clamp(e, -1.2, 1.2) * dt * 1.1 * u / k1, -W * 0.4 / k1, lengthMs - W * 0.6 / k1)
            }
            if (camE < 1 && !draftHeld) b = mode === "drag" ? draftBeat : manager.waveBeat(cam.t0T + p.x / k1)
            else b = manager.waveBeat(camLeft + (p.x + (draftHeld ? draftDx : 0)) / camK)
        }
        // bar lines, and the beat it was taken from (the arrows may have put it off the bar)
        var own = mode === "drag" ? sel : p.own > 0 ? p.own : 0, n = snap(clamp(b, 1, beatCount), own)
        if (mode === "drag") { if (n > lockBeat && (n === sel || flagBy(n, b, sel) === 0)) draftBeat = n }      // it steps over the others
        else { draftBeat = n; draftOn = n === own ? 0 : flagBy(n, b, 0) }
        if (draftOver) cam.t0T = manager.waveMs(draftBeat) - clamp(p.x, W * 0.1, W * 0.9) / k1
    }
    function letGo()
    {
        if (mode === "place")
        {
            if (hot) { leave(); return }
            draftOver = false; draftHeld = false
            if (draftOn > 0) { sel = draftOn; draftOn = 0; likely = ""; setMode("chosen"); return }         // on a flag that is there: that one is chosen
            likely = manager.waveSuggest(draftBeat)
            setMode("placed")
        }
        else if (mode === "drag")
        {
            var from = sel, to = draftBeat
            if (hot) { removeFlag(); return }
            if (to === from) { choose(from, true); return }
            if (call(function() { return manager.moveMarker(manager.markerAt(from), to, true) }) > 0) { sel = to; finish(to, "", to) }
            else leave()
        }
    }

    // the flags changed under us: the phone, UNDO, a new analysis
    onFlagsChanged:
    {
        wake()
        if (calling) return
        if ((mode === "chosen" || mode === "drag") && !flagAt(sel)) { if (ptr) ptr.dead = true; cancel(); leave() }
        else if (mode === "placed" && flagAt(draftBeat)) { sel = draftBeat; likely = ""; setMode("chosen") }
    }
    property string trackKey: ""
    Connections
    {
        target: card.manager
        ignoreUnknownSignals: true
        function onTrackChanged()
        {
            var k = card.manager.title + "|" + card.manager.beatCount
            card.gridTick++
            if (k !== card.trackKey) { card.trackKey = k; card.reset() }                // the same one sent again leaves his edit open
            card.wake()
        }
        function onWaveChanged() { card.gridTick++; card.layOld = true; card.wake() }
    }
    Component.onCompleted: { if (manager) trackKey = manager.title + "|" + manager.beatCount; wake() }

    // the next change arrives: the big flag lands on its pole, the one after it slides in
    property var lastNext: null
    onNextIChanged: nextMoved()
    onNextBeatChanged: nextMoved()
    function nextMoved()
    {
        var o = lastNext, n = nextBeat
        if (o && o.beat === n) { lastNext = { beat: n, type: nextType }; return }
        if (o && o.beat > 0 && o.beat <= cur && flagAt(o.beat) && mode === "roll" && camE === 0 && animate && seen)
        {
            landMs = flagAt(o.beat).ms; landKind = kindOf(o.type); landRun.restart()
        }
        if (o && animate) bigOff = 260 * u
        lastNext = { beat: n, type: nextType }
        wake()
    }
    property real landMs: 0
    property var landKind: noKind
    property real landW: 0
    NumberAnimation { id: landRun; target: card; property: "landW"; from: card.bigH; to: 0; duration: 240; easing.type: Easing.OutCubic }
    // a section takes its new colour from its flag and out
    property int wipeBeat: 0
    property int wipeAt: 0
    property string wipeFrom: ""
    property real wipeP: 1
    NumberAnimation { id: wipeRun; target: card; property: "wipeP"; from: 0; to: 1; duration: 320; easing.type: Easing.OutCubic }

    // ---------------------------------------------------------------- pieces
    // A finger of its own per control, as the page's TouchInput (TrackView.qml): the mouse, and over it the touch
    // points - so a kind can be picked while the other hand holds FLASH. The first finger counts, others are ignored
    component Finger: Item
    {
        id: fin
        anchors.fill: parent
        readonly property bool down: mouseIn.pressed || touchIn.pid >= 0
        signal pressedAt(real x, real y)
        signal movedTo(real x, real y)
        signal releasedAt(real x, real y, bool inside)
        signal canceled()
        function within(x, y) { return x >= 0 && y >= 0 && x <= width && y <= height }
        MouseArea
        {
            id: mouseIn
            anchors.fill: parent
            preventStealing: true
            onPressed: (m) => { if (touchIn.pid >= 0) { m.accepted = false; return } fin.pressedAt(m.x, m.y) }
            onPositionChanged: (m) => { if (pressed) fin.movedTo(m.x, m.y) }
            onReleased: (m) => fin.releasedAt(m.x, m.y, fin.within(m.x, m.y))
            onCanceled: fin.canceled()
            onEnabledChanged: if (!enabled && pressed) fin.canceled()
        }
        MultiPointTouchArea
        {
            id: touchIn
            anchors.fill: parent
            mouseEnabled: false
            maximumTouchPoints: 10
            property int pid: -1
            function mine(pts) { for (var i = 0; i < pts.length; i++) if (pts[i].pointId === pid) return pts[i]; return null }
            onPressed: (pts) => { if (pid >= 0 || mouseIn.pressed) return; pid = pts[0].pointId; fin.pressedAt(pts[0].x, pts[0].y) }
            onUpdated: (pts) => { var p = mine(pts); if (p) fin.movedTo(p.x, p.y) }
            onReleased: (pts) => { var p = mine(pts); if (!p) return; pid = -1; fin.releasedAt(p.x, p.y, fin.within(p.x, p.y)) }
            onCanceled: (pts) => forget()
            function forget() { if (pid < 0) return; pid = -1; fin.canceled() }
            onEnabledChanged: if (!enabled) forget()
            onVisibleChanged: if (!visible) forget()
        }
    }
    // small marks, painted once
    component Glyph: Canvas
    {
        property string kind: ""
        property color ink: "#F4F4F6"
        width: Math.round(20 * card.u); height: width
        onInkChanged: requestPaint()
        onKindChanged: requestPaint()
        onPaint:
        {
            var c = getContext("2d"); c.reset(); c.scale(width / 24, height / 24)
            c.strokeStyle = ink; c.fillStyle = ink; c.lineWidth = 2.4; c.lineCap = "round"; c.lineJoin = "round"
            c.beginPath()
            if (kind === "x") { c.lineWidth = 2.8; c.moveTo(5.5, 5.5); c.lineTo(18.5, 18.5); c.moveTo(18.5, 5.5); c.lineTo(5.5, 18.5); c.stroke() }
            else if (kind === "bin")
            {
                c.moveTo(4, 6.5); c.lineTo(20, 6.5); c.moveTo(9, 6); c.lineTo(9, 3.5); c.lineTo(15, 3.5); c.lineTo(15, 6)
                c.moveTo(6.2, 7); c.lineTo(7.2, 20.5); c.lineTo(16.8, 20.5); c.lineTo(17.8, 7); c.stroke()
            }
            else if (kind === "bolt") { c.moveTo(14, 2); c.lineTo(5, 13.5); c.lineTo(11, 13.5); c.lineTo(9, 22); c.lineTo(19, 9.5); c.lineTo(13, 9.5); c.lineTo(15.5, 2); c.closePath(); c.fill() }
            else if (kind === "<") { c.moveTo(16.5, 4); c.lineTo(6, 12); c.lineTo(16.5, 20); c.closePath(); c.fill() }
            else { c.moveTo(7.5, 4); c.lineTo(18, 12); c.lineTo(7.5, 20); c.closePath(); c.fill() }
        }
    }
    component Words: Text { color: card.cInk; font.bold: true; textFormat: Text.PlainText }

    // a flag's tag on the ground: its kind, a grip, a white edge when he set it himself
    component Tag: Rectangle
    {
        id: tag
        property var f: ({ type: "", own: false, w: 80, beat: 0, key: 0 })
        property var kd: card.kindOf(f.type)
        property bool full: false               // the section that plays, or the flag in the hand
        property bool gone: false               // played
        property bool gripOn: true
        readonly property color ground: f.type === "" ? card.cLight : full ? kd.c : gone ? kd.pastTag : kd.tone
        readonly property color ink: f.type === "" || full ? card.cInk : gone ? kd.pt : kd.t
        width: f.w; height: card.ribH
        radius: Math.round(8 * card.u)
        color: ground
        Behavior on color { enabled: card.animate && !tag.f.own; ColorAnimation { duration: 150 } }
        Rectangle { visible: tag.f.own; width: 2 * parent.radius; height: parent.height; radius: parent.radius; color: "#FFFFFF" }
        Rectangle { visible: tag.f.own; x: Math.round(5 * card.u); width: 2 * parent.radius; height: parent.height; color: tag.ground }
        Row
        {
            anchors.verticalCenter: parent.verticalCenter
            x: Math.round((parent.width - width) / 2 + (tag.f.own ? 2 : 0))
            spacing: Math.round(8 * card.u)
            Column
            {
                visible: tag.gripOn
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(3 * card.u)
                opacity: 0.6
                Repeater { model: 3; Rectangle { width: Math.round(11 * card.u); height: 2; color: tag.ink } }
            }
            Words { text: tag.kd.name; color: tag.ink; font.pixelSize: card.fs(18) }
        }
    }

    // a tile in the strip
    component Tile: Rectangle
    {
        id: tile
        property string label: ""
        property color ink: "#DADDE1"
        property color bar: "transparent"       // the kind's colour along the foot
        property bool barOn: false
        property string glyph: ""
        property int order: 0
        signal tapped()
        height: card.kindH
        radius: Math.round(8 * card.u)
        transform: Translate { id: tileUp }
        onVisibleChanged: if (visible && card.animate) tileIn.restart()
        SequentialAnimation
        {
            id: tileIn
            PropertyAction { target: tile; property: "opacity"; value: 0 }
            PauseAnimation { duration: tile.order * 9 }
            ParallelAnimation
            {
                NumberAnimation { target: tile; property: "opacity"; to: 1; duration: 170; easing.type: Easing.OutCubic }
                NumberAnimation { target: tileUp; property: "y"; from: 14 * card.u; to: 0; duration: 170; easing.type: Easing.OutCubic }
            }
        }
        Rectangle { anchors.fill: parent; radius: parent.radius; color: "#FFFFFF"; opacity: 0.16; visible: tileFin.down }
        Row
        {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: tile.barOn ? -Math.round(4 * card.u) : 0
            spacing: Math.round(8 * card.u)
            Glyph { visible: tile.glyph !== ""; kind: tile.glyph; ink: tile.ink; anchors.verticalCenter: parent.verticalCenter }
            Words { visible: text !== ""; text: tile.label; color: tile.ink; font.pixelSize: card.fs(16); anchors.verticalCenter: parent.verticalCenter }
        }
        Rectangle
        {
            visible: tile.barOn
            x: Math.round(10 * card.u); width: parent.width - 2 * x; height: Math.max(3, Math.round(5 * card.u)); radius: height / 2
            y: parent.height - height - Math.round(8 * card.u)
            color: tile.bar
        }
        Finger { id: tileFin; onReleasedAt: (x, y, inside) => { if (inside) tile.tapped() } }
    }

    // ================================================================ the live wave
    Rectangle { objectName: "liveWell"; x: 0; y: card.liveY; width: card.width; height: card.liveH; color: card.cWell }

    // the bars: as many as fit, the same ones moved on as the song rolls
    Item
    {
        opacity: card.under
        x: card.sceneX; y: card.liveY; height: card.liveH
        Repeater
        {
            model: Math.max(1, Math.min(60, Math.ceil(card.width / Math.max(20, card.k0 * card.barMs * 0.94)) + 2))
            Item
            {
                id: barLine
                required property int index
                readonly property int n: card.bar0 + index                     // 0 = the first bar
                readonly property int beat: card.downbeat + 1 + 4 * n
                readonly property bool on: n >= 0 && beat <= card.beatCount
                readonly property bool big: n % 4 === 0
                readonly property real ms: { var dep = card.gridTick; return on ? card.manager.waveMs(beat) : 0 }
                readonly property real numbers: card.clamp((card.camE - 0.4) * 2, 0, 1)
                visible: on
                x: card.px(ms * card.camK); height: parent.height
                Rectangle { x: -1; width: 2; height: parent.height; color: barLine.big ? "#23232B" : "#17171D" }
                Words
                {
                    // whole or not at all: the tag in the hand and its arrows stand up there too
                    visible: barLine.numbers > 0 && !(editTag.visible && barLine.x + card.sceneX + x + width > editTag.x - editTag.side - 4
                                                      && barLine.x + card.sceneX + x < editTag.x + editTag.width + editTag.side + 4)
                    opacity: barLine.numbers
                    x: Math.round(7 * card.u); y: Math.round(2 * card.u)
                    text: barLine.n + 1
                    color: barLine.big ? "#A5A5AF" : "#6C6C78"
                    font.pixelSize: card.fs(14)
                }
                Repeater
                {
                    model: 3
                    Rectangle
                    {
                        required property int index
                        readonly property int b: barLine.beat + index + 1
                        visible: barLine.numbers > 0 && barLine.on && b <= card.beatCount
                        opacity: barLine.numbers
                        x: visible ? card.px((card.manager.waveMs(b) - barLine.ms) * card.camK) - 0.5 : 0
                        y: barLine.height - height
                        width: 1.5; height: Math.round(9 * card.u); color: "#3A3A45"
                    }
                }
            }
        }
    }

    // another song: the old picture goes at once (its flags are gone too), the new one comes up as soon as it is painted
    property real songIn: 0
    readonly property bool songThere: roll.ready
    onSongThereChanged: { songRun.stop(); songIn = songThere && !animate ? 1 : 0; if (songThere && animate) songRun.restart() }
    NumberAnimation { id: songRun; target: card; property: "songIn"; from: 0; to: 1; duration: 180 }
    readonly property real waveY: liveY + Math.round(numH * camE)
    readonly property real waveH: liveY + liveH - waveY
    TrackWave
    {
        id: roll
        objectName: "waveRoll"
        manager: card.manager
        view: "roll"
        drawing: card.drawing
        width: card.width; y: card.waveY; height: card.waveH
        paintHeight: card.ribY0 - 2 - card.liveY
        pxPerMs: card.k0
        shownPxPerMs: card.camE > 0 ? card.camK : 0
        leftMs: card.camLeft
        opacity: card.under * card.songIn * (card.camE < 0.35 ? 1 : card.clamp(1 - (card.camE - 0.35) / 0.3, 0, 1))
        visible: card.camE < 0.7
    }
    TrackWave
    {
        id: open
        objectName: "waveOpen"
        manager: card.manager
        view: "open"
        drawing: card.drawing
        width: card.width; y: card.waveY; height: card.waveH
        paintHeight: card.ribY0 - 2 - card.liveY - card.lift - card.numH
        pxPerMs: card.k1
        shownPxPerMs: card.camE < 1 ? card.camK : 0
        leftMs: card.camE > 0 ? card.camLeft : Math.round(card.camLeft / 2000) * 2000                      // hidden: where it paints first
        opacity: card.songIn * card.clamp((card.camE - 0.3) / 0.3, 0, 1)
        visible: card.camE > 0.3
    }
    // what has played
    Rectangle { objectName: "livePast"; x: 0; y: card.liveY; width: card.clamp(card.nowX, 0, card.width); height: card.liveH; color: Qt.rgba(12 / 255, 12 / 255, 16 / 255, 0.68) }
    // a cut (the wave was somewhere else): it comes up from the ground
    Rectangle
    {
        id: cutVeil
        x: 0; y: card.liveY; width: card.width; height: card.liveH; color: card.cWell
        opacity: 0; visible: opacity > 0
        NumberAnimation on opacity { id: cutFade; running: false; from: 1; to: 0; duration: 200 }
    }

    // ================================================================ what slides with the wave: sections, poles, flags
    Item
    {
        id: scene
        objectName: "liveScene"
        opacity: card.under
        x: card.sceneX
        // ---- the ground: every section, from its flag to the next
        Repeater
        {
            model: card.lay.length
            Rectangle
            {
                id: ground
                required property int index
                readonly property var f: card.lay[index] !== undefined ? card.lay[index] : ({ type: "", key: 0, pole: 0, endPole: 0, endBeat: 0 })
                readonly property var kd: card.kindOf(f.type)
                readonly property bool past: f.endBeat <= card.cur
                x: card.px(f.pole); y: card.ribY
                width: Math.max(0, card.px(f.endPole) - 3 - x); height: card.ribH
                radius: Math.round(6 * card.u)
                color: past ? kd.past : f.key === card.hereBeat ? kd.here : kd.deep
                Behavior on color { enabled: card.animate && !card.busy; ColorAnimation { duration: 150 } }
                // the colour it had, wiped away from the flag and out
                Rectangle
                {
                    readonly property real from: ground.f.key === card.wipeBeat && card.wipeP < 1 ? card.clamp(card.manager.waveMs(card.wipeAt) * card.camK - ground.x, 0, parent.width) : 0
                    visible: card.wipeP < 1 && ground.f.key === card.wipeBeat
                    x: from + (parent.width - from) * card.wipeP; width: parent.width - x; height: parent.height; radius: parent.radius
                    color: ground.past ? card.kindOf(card.wipeFrom).past : card.kindOf(card.wipeFrom).deep
                }
            }
        }
        // ---- where the learnt sections are unsure (R529): stripes on the ground there
        Repeater
        {
            model: card.unsure.length
            Image
            {
                required property int index
                readonly property var zone: card.unsure[index] !== undefined ? card.unsure[index] : ({ a: 0, b: 0 })
                objectName: "unsure:" + zone.beat
                x: card.px(zone.a * card.camK); y: card.ribY
                width: Math.max(0, card.px(zone.b * card.camK) - 3 - x); height: card.ribH
                source: card.stripes; fillMode: Image.Tile; opacity: 0.55
                horizontalAlignment: Image.AlignLeft; verticalAlignment: Image.AlignTop
            }
        }
        // ---- the poles
        Repeater
        {
            model: card.lay.length
            Rectangle
            {
                required property int index
                readonly property var f: card.lay[index] !== undefined ? card.lay[index] : ({ type: "", key: 0, beat: 0, pole: 0 })
                readonly property var kd: card.kindOf(f.type)
                readonly property bool next: f.key === card.nextBeat && card.nextI >= 0
                visible: f.type !== "" && !(card.editing && !card.hot && f.key === card.heldKey)
                x: card.px(f.pole) - width / 2; y: card.liveY
                width: next ? 4 : 3; height: card.ribY - card.liveY
                color: next ? kd.c : f.beat <= card.cur ? kd.past : kd.tone
            }
        }
        // the change that just came lands on its pole
        Rectangle { visible: card.landW > 0; x: card.landMs * card.camK - 2; y: card.liveY; width: card.landW + 4; height: card.bigH; color: card.landKind.c }
        Rectangle { visible: card.landW > 0; x: card.landMs * card.camK - 2; y: card.liveY; width: 4; height: card.liveH; color: card.landKind.c }
        // ---- the flags
        Repeater
        {
            model: card.lay.length
            Tag
            {
                id: flagTag
                required property int index
                f: card.lay[index] !== undefined ? card.lay[index] : ({ type: "", own: false, w: 80, beat: 0, key: 0, x: 0, pole: 0, endBeat: 0 })
                objectName: "flag:" + f.key
                visible: index !== card.stickI
                x: f.x; y: card.ribY
                full: card.editing && !card.hot && f.key === card.heldKey || f.key === card.hereBeat
                gone: f.endBeat <= card.cur
                gripOn: f.key !== card.lockBeat && card.u > 0.6
                // pushed aside: a foot from the tag to its pole
                Rectangle
                {
                    readonly property real p: card.px(flagTag.f.pole) - flagTag.f.x
                    visible: flagTag.f.type !== "" && (p < 0 || p > flagTag.width - 3)
                    x: p < 0 ? p - 1.5 : flagTag.width - 8; y: 0; z: -1
                    width: p < 0 ? 9.5 - p : p - flagTag.width + 9.5; height: 4
                    color: flagTag.ground
                }
            }
        }
        // ---- PLAN: the lamps of each section beside its flag (a tap on them = its card)
        Repeater
        {
            model: card.planOn ? card.lay.length : 0
            Row
            {
                id: groundPlan
                required property int index
                readonly property var f: card.lay[index] !== undefined ? card.lay[index] : ({ type: "", key: 0, x: 0, w: 0, endPole: 0 })
                readonly property var md: card.planOf(f.key)
                readonly property real room: (card.lay[index + 1] !== undefined ? Math.min(card.lay[index + 1].x, f.endPole) : f.endPole) - f.x - f.w - 20 * card.u
                readonly property var kd: card.kindOf(f.type)
                // all of the section's lamps or none (half a list reads as the whole one; the lane on top has them); whose choice it is comes last, if it fits
                readonly property var words: { var o = [], c = md ? md.chips : [], w = 0, tg = card.planTag(md); for (var i = 0; i <= c.length; i++) { var s = i < c.length ? c[i].short : tg; if (s === "") break; w += fmChip.advanceWidth(s) + 24 * card.u; if (w > room) { if (i < c.length) o = []; break } o.push(i < c.length ? c[i] : null) } return o }
                visible: index !== card.stickI && md !== null && f.type !== ""
                x: f.x + f.w + Math.round(12 * card.u); y: card.ribY + (card.ribH - height) / 2
                spacing: Math.round(6 * card.u)
                Repeater
                {
                    model: groundPlan.words
                    Lamp { objectName: modelData ? "planGround:" + groundPlan.f.key + ":" + modelData.key : ""; md: groundPlan.md; chip: modelData ? modelData : null; label: modelData ? "" : card.planTag(groundPlan.md); ink: groundPlan.kd.t }
                }
            }
        }
        // ---- the DJ's loop
        Item
        {
            objectName: "loopMark"
            visible: card.loopOn
            x: card.px(card.loopMs0 * card.camK); y: card.liveY
            width: Math.max(4, card.px((card.loopMs1 - card.loopMs0) * card.camK)); height: card.liveH
            Rectangle { width: 3; height: parent.height; color: "#A5A5AF" }
            Rectangle { x: parent.width - 3; width: 3; height: parent.height; color: "#A5A5AF" }
            Rectangle { y: parent.height - 4; width: parent.width; height: 4; color: "#A5A5AF" }
        }
    }
    // the section he is in, its flag at the edge
    Tag
    {
        objectName: "flagHere"
        visible: card.stickI >= 0 && card.lay[card.stickI] !== undefined
        f: visible ? card.lay[card.stickI] : ({ type: "", own: false, w: 80, beat: 0, key: 0 })
        x: card.px(card.stickX); y: card.ribY
        full: f.key === card.hereBeat
        gone: visible && card.lay[card.stickI].endBeat <= card.cur
        gripOn: !card.stickGone && f.key !== card.lockBeat && card.u > 0.6
    }

    // ---- the last track: where the lasers and the strobes go out (R458)
    readonly property int lastStage: engine ? engine.lastTrack : 0
    readonly property int lastFrom:
    {
        var best = -1
        for (var i = 0; i < flags.length; i++) if (flags[i].type === "outro") best = flags[i].beat
        var end = engine && engine.lastTrackEnd > 0 ? engine.lastTrackEnd : beatCount       // R479: the music's end, not the file's
        return best > 0 ? best : Math.max(1, end - 31)
    }
    readonly property bool lastOn: lastStage === 1 || lastStage === 2
    Item
    {
        id: lastOutro
        objectName: "lastOutro"
        readonly property real at: card.lastOn ? card.manager.waveMs(card.lastFrom) * card.camK + card.sceneX : 0
        visible: card.lastOn && at < card.width
        x: Math.max(0, card.px(at)); y: card.liveY; width: Math.max(0, card.width - x); height: card.liveH
        Rectangle { visible: lastOutro.at > 0; x: -2; width: 4; height: parent.height; color: card.cGold }
        Rectangle
        {
            // on its own pole at the foot; the next change hangs from the top
            x: lastOutro.at > 0 ? -2 : card.ox
            anchors.bottom: parent.bottom
            anchors.bottomMargin: lastOutro.at > 0 ? 0 : Math.round(8 * card.u)
            width: lastWords.implicitWidth + Math.round(28 * card.u); height: lastWords.implicitHeight + Math.round(12 * card.u)
            color: card.cGold
            Column
            {
                id: lastWords
                anchors.centerIn: parent
                Words { text: qsTr("LAST TRACK  ·  OUTRO"); font.pixelSize: card.fs(16) }
                Words { text: qsTr("lasers and strobes out  ·  full warm white at the end"); font.pixelSize: card.fs(13); font.bold: false }
            }
        }
    }

    // ================================================================ the next change
    Rectangle
    {
        id: bigFlag
        objectName: "nextFlag"
        readonly property var kd: card.nextI >= 0 ? card.kindOf(card.nextType) : null
        readonly property real pad: Math.round(18 * card.bigU)
        visible: !card.bigOut && card.beatCount > 0
        x: card.bigX; y: card.liveY
        width: Math.round(2 * pad + bigName.implicitWidth + 16 * card.bigU + bigNumRoom.advanceWidth + 7 * card.bigU + bigUnitRoom.advanceWidth)
        height: card.bigH
        radius: card.bigRides ? 0 : Math.round(8 * card.u)
        color: kd ? kd.c : card.cTile
        readonly property color ink: kd ? card.cInk : "#E3E5E8"
        // the room is the number's widest, so nothing shifts as it counts
        TextMetrics { id: bigNumRoom; font: bigNum.font; text: String(card.nextBars).replace(/./g, "8") }
        TextMetrics { id: bigUnitRoom; font: bigUnit.font; text: qsTr("BARS") }
        Text { id: bigName; objectName: "nextFlagName"; x: bigFlag.pad; anchors.baseline: parent.top; anchors.baselineOffset: Math.round(bigFlag.height / 2 + 8 * card.bigU)
                text: bigFlag.kd ? bigFlag.kd.name : qsTr("END"); color: bigFlag.ink; font.pixelSize: Math.max(12, Math.round(22 * card.bigU)); font.weight: Font.ExtraBold }
        Text { id: bigNum; objectName: "nextFlagBars"; x: Math.round(bigName.x + bigName.implicitWidth + 16 * card.bigU); anchors.baseline: parent.top; anchors.baselineOffset: Math.round(bigFlag.height / 2 + 16 * card.bigU)
                text: card.nextBars; color: bigFlag.ink; font.pixelSize: Math.round(46 * card.bigU); font.weight: Font.ExtraBold }
        Words { id: bigUnit; x: Math.round(bigNum.x + bigNumRoom.advanceWidth + 7 * card.bigU); anchors.baseline: bigNum.baseline
                text: card.nextBars === 1 ? qsTr("BAR") : qsTr("BARS"); color: bigFlag.ink; font.pixelSize: Math.max(11, Math.round(16 * card.bigU)) }
    }
    // DROP HIT armed: under the drop it is for (R445)
    readonly property int hitKind: engine && engine.hitKind !== undefined ? engine.hitKind : 0
    readonly property int hitAtBeat: { for (var i = 0; i < flags.length; i++) if (flags[i].type === "drop" && flags[i].beat > (page ? page.currentBeat : 0)) return flags[i].beat; return 0 }
    Rectangle
    {
        id: hitTag
        objectName: "hitTag"
        readonly property bool onBig: card.hitAtBeat === card.nextBeat && bigFlag.visible
        readonly property real at: card.hitKind > 0 && card.hitAtBeat > 0 ? card.manager.waveMs(card.hitAtBeat) * card.camK + card.sceneX : 1e7
        visible: card.hitKind > 0 && card.hitAtBeat > 0 && !card.editing && (onBig || at < card.width - 20)
        x: onBig ? Math.min(card.bigX, card.width - card.ox - width) : card.px(Math.max(0, Math.min(at - 2, card.width - card.ox - width))); y: card.liveY + card.bigH
        width: onBig ? Math.max(bigFlag.width, hitRow.implicitWidth + Math.round(24 * card.u)) : hitRow.implicitWidth + Math.round(24 * card.u)
        height: Math.max(20, Math.round(30 * card.bigU))
        color: card.kinds["drop"].tone
        Row
        {
            id: hitRow
            anchors.centerIn: parent
            spacing: Math.round(6 * card.u)
            Glyph { anchors.verticalCenter: parent.verticalCenter; width: Math.round(16 * card.u); kind: "bolt"; ink: card.kinds["drop"].t }
            Words { text: qsTr("HIT") + "  ·  " + (card.page ? card.page.hitName(card.hitKind) : ""); color: card.kinds["drop"].t; font.pixelSize: card.fs(14) }
        }
    }

    // ================================================================ now, and the pole in the hand
    Rectangle { objectName: "liveNow"; visible: card.nowX > -4 && card.nowX < card.width + 4; x: card.nowX - 1.5; y: card.liveY; width: 3; height: card.liveH + (card.loopOn ? 0 : 2); color: "#FFFFFF" }
    // the loop's words, over the line: it walks behind them (a one-bar loop is no wider than they are)
    Rectangle
    {
        objectName: "loopWords"
        readonly property real x0: card.px(card.loopMs0 * card.camK) + card.sceneX
        readonly property real loopW: card.px((card.loopMs1 - card.loopMs0) * card.camK)
        readonly property real wordW: loopText.implicitWidth + Math.round(20 * card.u)
        visible: card.loopOn
        x: Math.max(x0, Math.min(card.ox, x0 + loopW - width))
        y: card.liveY + card.liveH - height; width: loopW > wordW && loopW < wordW + 24 * card.u ? loopW : wordW; height: Math.max(20, Math.round(28 * card.u)); color: "#A5A5AF"
        Words { id: loopText; anchors.centerIn: parent; font.pixelSize: card.fs(14)
                text: qsTr("LOOP") + "  ·  " + card.loopName }
    }
    // the pole that rises under a finger that stays
    readonly property bool rising: ptr !== null && mode !== "place" && mode !== "drag" && riseP > 0
    property real riseP: 0
    property bool riseOver: false
    Connections
    {
        target: card
        function onPtrChanged()
        {
            riseRun.stop(); card.riseP = 0
            if (card.ptr && !card.ptr.dead && (card.ptr.h.k === "wave" || card.ptr.h.k === "over")) { card.riseOver = card.ptr.h.k === "over"; riseRun.restart() }
        }
        function onFingerXChanged() { if (card.riseP > 0 && card.ptr && (card.ptr.dead || card.ptr.pan)) { riseRun.stop(); card.riseP = 0 } }
        function onModeChanged() { if (card.riseP > 0) { riseRun.stop(); card.riseP = 0 } }
    }
    SequentialAnimation { id: riseRun; PauseAnimation { duration: 90 } NumberAnimation { target: card; property: "riseP"; from: 0; to: 1; duration: (card.riseOver ? card.holdOver : card.holdMs) - 90; easing.type: Easing.OutCubic } }
    Rectangle { visible: card.rising && !card.riseOver; x: card.px(card.fingerX) - 2; width: 4; height: (card.ribY - card.liveY) * card.riseP; y: card.ribY - height; color: "#FFFFFF" }

    readonly property color poleInk: editKind ? editKind.c : "#FFFFFF"
    Rectangle { visible: card.editing && !card.hot; x: card.px(card.poleX) - 2.5; y: card.liveY; width: 5; height: card.ribY - card.liveY; color: card.poleInk }
    Rectangle { visible: card.rowOpen && card.rowE > 0.2; x: card.px(card.poleX) - 2.5; y: card.ribY + card.ribH - 1; width: 5; height: (Math.round(card.stripY + card.stripH) - card.kindH - card.ribY - card.ribH + 2) * card.rowE; color: card.poleInk }

    // the wave stands and the music is outside it: the way back
    Rectangle
    {
        objectName: "liveNowButton"
        readonly property bool before: card.nowX < 0
        visible: card.camE > 0.6 && (card.nowX < 0 || card.nowX > card.width) && !card.stripTaken
        opacity: card.clamp((card.camE - 0.6) * 3, 0, 1)
        x: before ? card.ox : card.width - card.ox - width; y: Math.round(card.waveY + card.waveH / 2 - height / 2)
        width: Math.max(80, Math.round(96 * card.u)); height: Math.max(44, Math.round(48 * card.u)); radius: Math.round(8 * card.u)
        color: card.cLight
        Row
        {
            anchors.centerIn: parent; spacing: Math.round(8 * card.u); layoutDirection: parent.before ? Qt.LeftToRight : Qt.RightToLeft
            Glyph { anchors.verticalCenter: parent.verticalCenter; width: Math.round(16 * card.u); kind: parent.parent.before ? "<" : ">"; ink: card.cInk }
            Words { text: qsTr("NOW"); font.pixelSize: card.fs(16) }
        }
        z: 5
        Finger { onReleasedAt: (x, y, inside) => { if (inside) card.leave() } }
    }

    // the big tag on that pole: where, and how far away; its arrows = one beat
    readonly property real arrowW: Math.max(44, Math.round(54 * u))
    readonly property bool canNudge: rowOpen && !(mode === "chosen" && sel === lockBeat)
    Rectangle
    {
        id: editTag
        objectName: "editTag"
        visible: card.editing && !card.hot
        readonly property real side: card.canNudge ? card.arrowW + 4 : 0
        width: Math.max(Math.round(250 * card.u), editWords.implicitWidth + Math.round(40 * card.u)); height: Math.max(40, Math.round(48 * card.u))
        x: Math.round(card.clamp(card.poleX - width / 2, card.ox + side, card.width - card.ox - side - width)); y: card.liveY - Math.round(7 * card.v)
        radius: Math.round(8 * card.u)
        color: card.editKind ? card.editKind.c : card.cLight
        Words { id: editWords; objectName: "editTagText"; anchors.centerIn: parent; font.pixelSize: card.fs(20)
                text: card.editing ? (card.editKind ? card.editKind.name + "  ·  " : "") + card.barName(card.editBeat) + "  ·  " + card.distName(card.editBeat) : "" }
    }
    Repeater
    {
        model: [ -1, 1 ]
        Rectangle
        {
            required property int modelData
            objectName: "nudge:" + modelData
            visible: card.canNudge && editTag.visible
            opacity: card.rowE
            z: 5
            x: modelData < 0 ? editTag.x - 4 - width : editTag.x + editTag.width + 4; y: editTag.y
            width: card.arrowW; height: editTag.height; radius: editTag.radius
            color: nudgeFin.down ? "#6A6A76" : card.editKind ? card.editKind.tone : "#4A4A55"
            Glyph { anchors.centerIn: parent; kind: parent.modelData < 0 ? "<" : ">"; ink: card.editKind ? card.editKind.t : card.cLight }
            // the finger's target goes up over the edge of the wave: 44 px at the least
            Item { x: -2; y: -4; width: parent.width + 4; height: parent.height + 8
                   Finger { id: nudgeFin; onReleasedAt: (x, y, inside) => { var q = mapToItem(card, x, y); if (inside && !card.twice(Date.now(), q.x, q.y)) card.nudge(modelData) } } }
        }
    }

    // ================================================================ the whole song, on top: it never moves
    readonly property real ovK: (width - 2 * ox) / lengthMs
    readonly property real ovNow: px(ox + posMs * ovK)
    // equal neighbours are one block here; a notch shows each flag inside it
    readonly property var blocks:
    {
        var fl = shown, out = [], W = width, dep = ovK
        // a song that starts without a flag plays as NORMAL until its first one
        if (fl.length > 0 && fl[0].beat > downbeat + 1) fl = [ { beat: 0, type: "normal", key: 0, ms: 0 } ].concat(fl)
        for (var i = 0; i < fl.length; )
        {
            var j = i + 1, notch = [], here = fl[i].key === hereBeat
            while (j < fl.length && fl[j].type === fl[i].type) { notch.push(px(ox + fl[j].ms * ovK)); if (fl[j].key === hereBeat) here = true; j++ }
            var x0 = px(i > 0 ? ox + fl[i].ms * ovK : ox), x1 = (j < fl.length ? px(ox + fl[j].ms * ovK) : W - ox) - 2
            out.push({ beat: fl[i].beat, type: fl[i].type, x: x0, w: Math.max(2, x1 - x0), here: here, past: j < fl.length && fl[j].beat <= hereBeat, notch: notch })
            i = j
        }
        return out
    }
    Item
    {
        objectName: "overview"
        opacity: card.under
        width: card.width; height: card.liveY - 5
        Repeater
        {
            model: card.blocks.length
            Rectangle
            {
                id: block
                required property int index
                readonly property var b: card.blocks[index] !== undefined ? card.blocks[index] : ({ type: "", x: 0, w: 0, notch: [] })
                readonly property var kd: card.kindOf(b.type)
                objectName: "overSection:" + b.beat
                x: b.x; y: card.orY; width: b.w; height: card.orH; radius: Math.round(5 * card.u)
                color: b.type === "" ? "#4A4A55" : b.here ? kd.c : b.past ? kd.past : kd.tone
                Behavior on color { enabled: card.animate; ColorAnimation { duration: 150 } }
                Repeater { model: block.b.notch; Rectangle { required property var modelData; x: modelData - block.x - 1.5; y: block.height - height; width: 3; height: Math.round(7 * card.v); color: card.cCard } }
            }
        }
        Repeater
        {
            model: card.unsure.length
            Image
            {
                required property int index
                readonly property var zone: card.unsure[index] !== undefined ? card.unsure[index] : ({ a: 0, b: 0 })
                x: card.px(card.ox + zone.a * card.ovK); y: card.orY; width: Math.max(0, card.px(card.ox + zone.b * card.ovK) - 2 - x); height: card.orH
                source: card.stripes; fillMode: Image.Tile; opacity: 0.6
                horizontalAlignment: Image.AlignLeft; verticalAlignment: Image.AlignTop
            }
        }
        Repeater
        {
            model: card.blocks.length
            Words
            {
                required property int index
                readonly property var b: card.blocks[index] !== undefined ? card.blocks[index] : ({ type: "", x: 0, w: 0 })
                readonly property var kd: card.kindOf(b.type)
                readonly property real home: b.x + Math.round(8 * card.u)
                // the name steps aside for the line
                readonly property bool crossed: b.here === true && card.ovNow > home - 5 && card.ovNow < home + implicitWidth + 5
                readonly property bool aside: crossed && card.ovNow + 8 + implicitWidth + 6 < b.x + b.w
                visible: b.type !== "" && implicitWidth + 14 * card.u < b.w
                x: aside ? card.ovNow + 8 : home; y: card.orY + (card.orH - height) / 2
                text: kd.name; color: b.here ? card.cInk : b.past ? kd.pt : kd.t
                font.pixelSize: Math.max(11, Math.round(16 * card.v))
            }
        }
        // his own flags
        Repeater
        {
            model: card.shown.length
            Rectangle
            {
                required property int index
                readonly property var f: card.shown[index] !== undefined ? card.shown[index] : ({ own: false, type: "", ms: 0 })
                visible: f.own && f.type !== ""
                x: card.px(card.ox + f.ms * card.ovK); y: card.orY; width: 3; height: card.orH; color: "#FFFFFF"
            }
        }
        // DROP HIT's bolt on its drop, wherever it is
        Glyph
        {
            objectName: "hitMark"
            visible: card.hitKind > 0 && card.hitAtBeat > 0
            width: Math.round(18 * card.v); kind: "bolt"; ink: "#FFFFFF"
            readonly property var b: { for (var i = card.blocks.length - 1; i >= 0; i--) if (card.blocks[i].beat <= card.hitAtBeat) return card.blocks[i]; return null }
            x: b ? b.x + b.w - width - 4 : 0; y: card.orY + (card.orH - height) / 2
        }

        // PLAN on: every section's lamps, the whole track (R443 / R484): a tap on a coming one opens its card
        Item
        {
            id: planLane
            objectName: "planLane"
            visible: card.planOn
            y: card.laneY; width: card.width; height: card.laneH
            Repeater
            {
                model: card.planOn ? card.page.planModel : []
                Rectangle
                {
                    id: sec
                    readonly property var md: modelData ? modelData : ({ beat: 0, end: 0, type: "", mode: "", next: false, chips: [] })
                    objectName: "planSec:" + md.beat
                    readonly property bool tappable: card.page.planEditable(md)
                    readonly property string tag: card.planTag(md)
                    readonly property real x0: card.px(card.ox + card.manager.waveMs(md.beat) * card.ovK)
                    readonly property int n: Math.max(1, md.chips.length)
                    readonly property real gap: Math.max(2, Math.round(3 * card.u))
                    readonly property real tagRoom: tag !== "" ? fmLane.advanceWidth(tag) + Math.round(10 * card.u) + gap : 0
                    readonly property real wordW: fmLane.advanceWidth("WASH") + Math.round(8 * card.u)
                    // a word each where they fit, else a colour each
                    readonly property bool compact: (width - tagRoom - gap) / n - gap < wordW
                    x: x0; width: Math.max(0, card.px(Math.min(card.width - card.ox, card.ox + card.manager.waveMs(md.end) * card.ovK)) - x0 - 2); height: parent.height
                    radius: Math.round(4 * card.u); clip: true
                    color: card.page.planCardOpen && card.page.planCardBeat === md.beat ? "#34343E" : tappable ? "#1C1C22" : "transparent"
                    Row
                    {
                        x: sec.gap; anchors.verticalCenter: parent.verticalCenter; spacing: sec.gap
                        Repeater
                        {
                            model: sec.md.chips
                            Lamp
                            {
                                objectName: "planChip:" + sec.md.beat + ":" + modelData.key
                                md: sec.md; chip: modelData; lane: true; bare: sec.compact
                                width: sec.compact ? Math.max(4, Math.min(Math.round(14 * card.u), Math.floor((sec.width - sec.gap) / sec.n) - sec.gap)) : sec.wordW
                                height: planLane.height - Math.round(6 * card.v)
                            }
                        }
                        Lamp { objectName: "planTag:" + sec.md.beat; visible: label !== "" && !sec.compact; md: sec.md; label: sec.tag; lane: true; height: planLane.height - Math.round(6 * card.v) }
                    }
                }
            }
        }

        // the part the big wave shows, then the song itself
        Rectangle
        {
            readonly property real a: card.px(card.clamp(card.ox + card.camLeft * card.ovK, card.ox - 4, card.width - card.ox))
            x: a; width: card.px(card.clamp(card.ox + (card.camLeft + (card.width + (card.lowW - card.width) * card.lowE) / card.camK) * card.ovK, card.ox, card.width - card.ox + 4)) - a
            y: card.owY - 1; height: card.owH + 3; radius: Math.round(5 * card.u); color: "#24242C"
        }
        TrackWave
        {
            id: over
            objectName: "waveOver"
            manager: card.manager
            view: "overview"
            x: card.ox; y: card.owY; width: card.width - 2 * card.ox; height: card.owH
            opacity: card.songIn
        }
        Rectangle { objectName: "overPast"; x: card.ox - 4; y: card.owY - 1; width: Math.max(0, card.ovNow - x); height: card.owH + 3; color: Qt.rgba(17 / 255, 17 / 255, 21 / 255, 0.62) }
        // the DJ's loop, and the last track's end
        Rectangle { visible: card.loopOn; x: card.px(card.ox + card.loopMs0 * card.ovK); width: Math.max(4, (card.loopMs1 - card.loopMs0) * card.ovK); y: card.owY + card.owH - 2; height: 4; color: "#A5A5AF" }
        Rectangle { objectName: "lastOver"; visible: card.lastOn; x: card.px(card.ox + (card.lastOn ? card.manager.waveMs(card.lastFrom) : 0) * card.ovK); width: Math.max(4, card.width - card.ox - x); y: card.owY + card.owH - 3; height: 5; color: card.cGold }
        // the flag in the hand
        Rectangle
        {
            visible: card.editing && !card.hot
            x: card.px(card.ox + (visible ? card.manager.waveMs(card.editBeat) : 0) * card.ovK) - 2; width: 4
            y: card.orY - 3; height: card.owY + card.owH - y + 1; color: card.poleInk
        }
        Rectangle { visible: card.rising && card.riseOver; x: card.px(card.fingerX) - 2; width: 4; height: (card.owY + card.owH - card.orY) * card.riseP; y: card.owY + card.owH - height; color: "#FFFFFF" }
        Rectangle { objectName: "overNow"; x: card.ovNow - 1.5; width: 3; y: card.orY - 2; height: card.owY + card.owH - y + 1; color: "#FFFFFF" }
    }

    // a lamp in the PLAN: grey = ran, its kind's colour = on now or his pick, toned = the plan, dim = the engine's guess
    component Lamp: Rectangle
    {
        id: lamp
        property var md: null
        property var chip: null
        property string label: ""               // YOURS / MEM / SAVED: whose choice this is
        property color ink: "#D0D0D8"
        property bool lane: false
        property bool bare: false
        readonly property string m: md ? md.mode : ""
        readonly property bool his: m === "saved" || m === "his" || m === "mem" || m === "onhis"
        readonly property bool lit: his || m === "on"
        readonly property color kc: chip && card.page ? card.page.kindColour(chip.kind) : "#4A4A55"
        width: lampText.implicitWidth + Math.round(18 * card.u); height: Math.max(18, Math.round(26 * card.u))
        radius: Math.round(4 * card.u)
        color: chip === null ? "#5A1A1D" : lit ? kc : m === "ran" ? "#1E1E24" : bare ? card.mix(card.cCard, kc, m === "next" ? 0.6 : 0.36) : (lane ? "#2C2C35" : Qt.rgba(12 / 255, 12 / 255, 16 / 255, 0.55))
        Words
        {
            id: lampText
            visible: !lamp.bare
            anchors.centerIn: parent
            text: lamp.chip ? lamp.chip.short : lamp.label
            font.pixelSize: card.fs(lamp.lane ? 12 : 13)
            color: lamp.chip === null ? "#FF9C96" : lamp.lit ? card.cInk : lamp.m === "ran" ? "#6C6C78" : lamp.m === "next" || !lamp.lane ? lamp.ink : "#8C8C96"
        }
        Rectangle { visible: lamp.his && lamp.chip !== null; anchors.bottom: parent.bottom; width: parent.width; height: Math.max(2, Math.round(3 * card.u)); color: "#E23B3B" }
    }
    function planTag(md)
    {
        var m = md ? md.mode : ""
        return m === "saved" ? qsTr("SAVED") : m === "mem" ? qsTr("MEM") : (m === "his" || m === "onhis") ? qsTr("YOURS") : ""
    }
    function planOf(beat) { var m = page ? page.planModel : []; for (var i = 0; i < m.length; i++) if (m[i].beat === beat) return m[i]; return null }
    // where the PLAN's card hangs (the page's): under the lane, at its section
    function planSpot(beat) { return Qt.point(ox + manager.waveMs(beat) * ovK, laneY + laneH) }

    // the learnt sections it is unsure of (under 0.60), never over a set he made himself (R529_AI_UNSURE)
    readonly property var unsure:
    {
        var dep = gridTick, dep2 = flags, out = []
        var conf = manager && manager.aiConf && !(typeof manager.markersManual === "function" && manager.markersManual()) ? manager.aiConf : []
        for (var i = 0; i < conf.length; i++)
        {
            if (conf[i][1] >= 0.60) continue
            var j = i
            while (j + 1 < conf.length && conf[j + 1][1] < 0.60) j++
            out.push({ beat: conf[i][0], a: manager.waveMs(conf[i][0]), b: j + 1 < conf.length ? manager.waveMs(conf[j + 1][0]) : lengthMs })
            i = j
        }
        return out
    }
    readonly property string stripes: "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAwAAAAMCAYAAABWdVznAAAAZklEQVR42pXPMQ6CUBAE0LdLYUvnJYwNd/D0XIeCamn8FkYJO/WbTCaq6oUNa0TsvlJVExbMkB0MUVW3qxhb+JF/GGt2cETs2cHj9MCBxxn+FN74ifsZhuzgsXAZV9WUHYwlOxjzAaoFTJVAN3N3AAAAAElFTkSuQmCC"

    // ================================================================ the finger on the wave and the whole song
    Finger
    {
        id: waveFin
        objectName: "waveformInput"
        anchors.fill: undefined
        width: card.width; height: card.ribY + card.ribH + 4
        enabled: card.seen && !card.low
        z: 4
        onPressedAt: (x, y) => card.press(x, y)
        onMovedTo: (x, y) => card.move(x, y)
        onReleasedAt: (x, y, inside) => card.release(x, y)
        onCanceled: card.cancel()
    }

    // ================================================================ the strip: the seven kinds, or where a flag goes away
    Item
    {
        id: kindsRow
        objectName: "flagKinds"
        visible: card.rowOpen
        z: 6
        readonly property bool chosen: card.mode === "chosen"
        readonly property bool first: chosen && card.sel === card.lockBeat
        readonly property string now: { var f = chosen ? card.flagAt(card.sel) : null; return f ? f.type : "" }
        readonly property int gap: Math.max(4, Math.round(6 * card.u))
        readonly property real room: card.stripTo - card.stripFrom - 2 * Math.round(12 * card.u)
        readonly property real closeW: Math.max(46, Math.round(60 * card.u))
        readonly property real removeW: chosen ? Math.round(136 * card.u) + gap : 0
        readonly property real kindW: Math.floor(Math.min(126 * card.u, (room - removeW - closeW - 9 * gap - 16 * card.u) / 7))
        readonly property real fullW: 7 * (kindW + gap) + Math.round(8 * card.u) + (chosen ? removeW + Math.round(8 * card.u) : 0) + closeW
        width: fullW; height: card.kindH
        y: Math.round(card.stripY + card.stripH) - card.kindH
        // under the flag, as far as PLAN and SAVED let it
        x: Math.round(card.clamp((card.rowOpen ? (card.manager.waveMs(card.editBeat) - card.aimMs) * card.k1 : 0) - (7 * kindW + 6 * gap) / 2,
                                 card.stripFrom + Math.round(12 * card.u), Math.max(card.stripFrom + Math.round(12 * card.u), card.stripTo - Math.round(12 * card.u) - fullW)))
        Behavior on x { enabled: card.animate && card.rowE === 1; NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Repeater
        {
            model: card.order
            Tile
            {
                required property int index
                required property string modelData
                readonly property var kd: card.kindOf(modelData)
                readonly property bool on: kindsRow.now === modelData
                objectName: "flagKind:" + modelData
                order: index
                x: index * (kindsRow.kindW + kindsRow.gap); width: kindsRow.kindW
                label: kd.name
                color: on ? kd.c : (!kindsRow.chosen && card.likely === modelData ? kd.tone : "#26262E")
                ink: on ? card.cInk : kd.t
                bar: kd.c; barOn: !on
                onTapped: card.setKind(modelData)
            }
        }
        Tile
        {
            objectName: "flagRemove"
            visible: kindsRow.chosen
            order: 7
            x: 7 * (kindsRow.kindW + kindsRow.gap) + Math.round(8 * card.u); width: Math.round(136 * card.u)
            label: qsTr("REMOVE"); glyph: "bin"
            color: kindsRow.first ? "#18181D" : "#34343E"; ink: kindsRow.first ? "#4A4A55" : card.cLight
            onTapped: if (!kindsRow.first) card.removeFlag()
        }
        Tile
        {
            objectName: "flagClose"
            order: 8
            x: kindsRow.fullW - width; width: kindsRow.closeW
            glyph: "x"; color: card.cTile
            onTapped: card.leave()
        }
    }
    Rectangle
    {
        objectName: "flagAway"
        visible: card.stripTaken
        z: 6
        x: card.ox; width: card.width - 2 * card.ox; y: card.stripY; height: card.stripH; radius: Math.round(8 * card.u)
        color: card.hot ? card.cLight : card.cTile
        MouseArea { anchors.fill: parent }       // PLAN, SAVED and the thumbs are under it
        Row
        {
            anchors.centerIn: parent; spacing: Math.round(10 * card.u)
            Glyph { anchors.verticalCenter: parent.verticalCenter; kind: card.mode === "drag" ? "bin" : "x"; ink: card.hot ? card.cInk : "#A5A5AF" }
            Words
            {
                objectName: "flagAwayText"
                font.pixelSize: card.fs(17); color: card.hot ? card.cInk : "#A5A5AF"
                text: card.mode === "drag" ? (card.hot ? qsTr("LET GO  ·  %1 IS REMOVED").arg(card.editKind ? card.editKind.name : "") : qsTr("PULL DOWN HERE TO REMOVE"))
                                           : (card.hot ? qsTr("LET GO  ·  NOTHING IS SET") : qsTr("PULL DOWN HERE TO CANCEL"))
            }
        }
    }
    // pulled out: the flag hangs on the finger
    Rectangle
    {
        visible: card.hot && card.stripTaken
        z: 7
        x: Math.round(card.clamp(card.fingerX - width / 2, 4, card.width - width - 4)); y: Math.round(Math.min(card.fingerY - 78 * card.u, card.stripY - height - 4))
        width: Math.max(card.tagMin, awayName.implicitWidth + Math.round(42 * card.u)); height: card.ribH; radius: Math.round(8 * card.u)
        color: card.editKind ? card.editKind.c : card.cLight
        Words { id: awayName; anchors.centerIn: parent; font.pixelSize: card.fs(18); text: card.editKind ? card.editKind.name : qsTr("NEW") }
    }
}
