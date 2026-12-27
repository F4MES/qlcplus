/*
  Q Light Controller Plus
  TrackControlRoom.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713 (Tobias 12-25: "Taenker ogsaa at rummet skal tegnes paa desken paa vinduerne man kan tegne paa ligesom paa telefonen, det ser
// bare federe ud og goer det nemmere og se hvad man laver"): THE ROOM on CONTROL's two black surfaces - the drawing SETUP > ROOM has, with the light
// that is in the room now (TrackRoomView), and what his fingers leave on it (TrackRoomMarks). It fills the surface, in its
// own proportions; a finger beyond a wall means the nearest wall.
//
// It lies quiet behind the finger: no addresses, no list, the lamps step back while a finger is on it, and it is drawn 30 times a second at
// most - less often when the page has no time (TrackRoomView's every). Not seen = nothing is read, nothing is drawn.
import QtQuick

import org.qlcplus.classes 1.0

Item
{
    id: place
    property var host: null                                     // TrackControlCard
    property bool seen: false                                   // the page that has it is up
    property bool chips: false                                  // there are some along the back wall
    property bool finger: false                                 // one is on it
    property bool hand: false                                   // his light, his line or a spot of his is on it: the pools in their true size
    property real pool: 0                                       // how big the light at his finger is, across, in widths of the room (0: not told)
    property alias marks: marks
    property alias hands: hands                                 // TRACK_APP_HANDS_R714
    property alias view: view
    default property alias content: over.data                   // what else lies on the floor, in the room's own pixels

    readonly property var light: typeof trackRoom !== "undefined" ? trackRoom : null
    readonly property var shape: light && light.shape ? light.shape : ({})
    readonly property real aspect: shape.aspect > 0 ? shape.aspect : 0.625              // its width over its depth
    // it stands: the back wall up, the DJ at the bottom (Tobias 12-25 20:03: never on its side on the rig)
    readonly property real roomH: Math.max(1, Math.min(height, Math.floor(width / aspect + 0.5)))
    readonly property real roomW: Math.max(1, Math.min(width, Math.round(roomH * aspect)))
    readonly property real roomX: Math.round((width - roomW) / 2)
    readonly property real roomY: Math.round((height - roomH) / 2)

    // from the surface's pixels to a place in the room (x 0 left .. 1 right, y 0 the DJ .. 1 the back wall). raw*: also beyond the walls
    function rawX(x) { return (x - roomX) / roomW }
    function rawY(y) { return 1 - (y - roomY) / roomH }
    function inX(x) { return Math.max(0, Math.min(1, rawX(x))) }
    function inY(y) { return Math.max(0, Math.min(1, rawY(y))) }
    // ... and back: where a place in the room is on the surface
    function atX(u) { return roomX + u * roomW }
    function atY(v) { return roomY + (1 - v) * roomH }
    // how long a way is, in depths of the room
    function way(dx, dy) { dx *= aspect; return Math.sqrt(dx * dx + dy * dy) }
    // ... and in the measure of his hand: what is a stroke, a throw, standing still is a matter of the finger, not of how big the room is drawn.
    // hand: so many pixels are one of it
    property real hand1: roomH
    function swing(dx, dy) { return way(dx, dy) * roomH / Math.max(1, hand1) }

    // TRACK_APP_HANDS_R714: the engine says where they are, and it is asked with every picture (and at once when he has moved a finger)
    readonly property bool third: seen && host !== null && host.three
    function take(now)
    {
        if (!third) return
        hands.hands = host.engine.controlHands
        var meets = host.engine.controlNextAt
        hands.meets = meets !== undefined && meets.y !== undefined ? meets.y : -1
        if (hands.step(now, host.beatMs) || hands.meets >= 0) host.wake(100)
    }
    function rig() { if (!third) return; hands.strings = host.engine.controlStrings; hands.ring = host.engine.controlRing; take(Date.now()) }
    onThirdChanged: Qt.callLater(rig)
    readonly property string rigged: third ? host.typesOn.join() : ""
    onRiggedChanged: Qt.callLater(rig)
    Component.onCompleted: rig()
    // TRACK_APP_COLOURS_R727: a colour on its way over the floor, on all three pages (it was page 2's own): { x, y, reach, c, t, ms }
    readonly property bool inked: seen && host !== null && host.two
    property var pours: []
    // ("" = the room's own colours run back)
    function inkOf(colour) { var e = host.engine; return host.page.swatch(colour !== "" ? colour : e.controlHue !== undefined ? e.controlHue : e.currentColour) }
    function inkRead()
    {
        pours = []; marks.pours = []
        if (!inked) return
        // poured before this page was up (on another one, on the phone, on his controller): it is through on the 1
        var l = host.engine.controlPours, now = Date.now()
        for (var i = 0; i < l.length; i++)
            if (l[i].at < 1)
            {
                var rest = Math.max(1, 4 - Math.max(0, host.page.beatInBar)) * host.beatMs, ms = rest / (1 - l[i].at)
                pours.push({ x: l[i].x, y: l[i].y, reach: l[i].reach, c: inkOf(l[i].colour), t: now - ms * l[i].at, ms: ms })
            }
        if (pours.length > 0) host.wake(200)
    }
    onInkedChanged: Qt.callLater(inkRead)
    function inkStep(now)
    {
        if (pours.length === 0) return
        // out to where it is through, and a beat later it is gone from the floor
        var left = [], out = []
        for (var i = 0; i < pours.length; i++)
        {
            var p = pours[i], at = (now - p.t) / p.ms, over = (now - p.t - p.ms) / host.beatMs
            if (over >= 1) continue
            left.push(p)
            out.push({ x: p.x, y: p.y, r: Math.max(0.05, Math.min(1, at) * p.reach), c: p.c, a: Math.min(1, 1 - over), t: p.t })
            host.wake(100)
        }
        pours = left
        marks.pours = out
    }
    Connections
    {
        target: place.inked ? place.host.engine : null
        ignoreUnknownSignals: true
        function onControlPoured(colour, x, y, reach, ms)
        {
            place.pours.push({ x: x, y: y, reach: reach, c: place.inkOf(colour), t: Date.now(), ms: Math.max(60, ms) })
            place.host.wake(ms + 1.2 * place.host.beatMs)
        }
        // (AUTO took it back on its way: the engine has none any more)
        function onControlMoved() { if (place.pours.length > 0 && place.host.engine.controlPours.length === 0) { place.pours = []; marks.pours = [] } }
    }
    Connections
    {
        target: place.host
        function onStep(now) { place.take(now); place.inkStep(now) }
        function onGoingChanged() { if (place.third) place.host.wake(160) }
    }
    Connections
    {
        target: place.third ? place.host.engine : null
        ignoreUnknownSignals: true
        function onControlBurst(what, x, y, ms) { hands.burst(what, x, y, ms, Date.now()); place.host.wake(ms + 80) }
    }

    Item
    {
        id: floor
        objectName: "controlFloor"
        x: place.roomX; y: place.roomY; width: place.roomW; height: place.roomH
        readonly property int corner: Math.round(14 * (place.host ? place.host.ks : 1))          // it stands in the card's own corner
        Rectangle { anchors.fill: parent; radius: parent.corner; color: "#0D0E12" }    // (its floor, also where there is no rig to draw)
        TrackRoomView
        {
            id: view
            objectName: "controlRoomView"
            anchors.fill: parent
            visible: place.seen
            room: place.light
            every: 33
            quiet: place.finger
            real: place.hand
        }
        TrackRoomMarks
        {
            id: marks
            objectName: "controlMarks"
            anchors.fill: parent
            visible: place.seen
            ink: place.host ? place.host.tone : "#30C0D0"
            pen: Math.max(3.5, Math.min(6, place.roomW * 0.0095))
            reach: place.pool > 0 ? Math.max(9, place.pool * place.roomW / 2) : Math.max(14, place.roomW * 0.062)
            dial: Math.max(30, Math.min(54, place.roomW * 0.17))
        }
        // TRACK_APP_HANDS_R714: what runs of page 3 - the bell, the ball, the line between two fingers ... - and where two looks meet
        TrackRoomHands
        {
            id: hands
            objectName: "controlHandMarks"
            anchors.fill: parent
            visible: place.seen
            ink: place.host ? place.host.tone : "#30C0D0"
            other: place.host ? place.host.partner : "#D040C0"
        }
        // the walls: only just there
        Rectangle { anchors.fill: parent; radius: parent.corner; color: "transparent"; border.width: Math.max(1, Math.round(1.5 * (place.host ? place.host.ks : 1))); border.color: "#33363F" }
        Item { id: over; anchors.fill: parent; clip: true }
        TrackControlWords
        {
            objectName: "controlRoomBack"
            visible: place.host !== null && !place.chips            // the chips have its line
            anchors.horizontalCenter: parent.horizontalCenter; y: Math.round(7 * (place.host ? place.host.ks : 1))
            room: parent.width - 12; text: qsTr("BACK WALL"); px: place.host ? place.host.page.ts(13) : 13; air: 0.16; color: "#9A9DAA"
            style: Text.Outline; styleColor: "#0D0E12"
        }
        TrackControlWords
        {
            // TRACK_APP_CONTROLSTART_R719: the keys are dimmed: why
            objectName: "controlRoomWhy"
            visible: place.host !== null && place.host.why !== "" && !place.host.page.midiLearnOn
            anchors.centerIn: parent
            room: parent.width - 12; text: place.host ? place.host.why : ""; px: place.host ? place.host.page.ts(15) : 15; air: 0.12; color: "#9A9DAA"
            style: Text.Outline; styleColor: "#0D0E12"
        }
        TrackControlWords
        {
            objectName: "controlRoomDj"
            readonly property var dj: place.shape.dj !== undefined ? place.shape.dj : [0.236, 0.771, 0, 0.067]
            visible: place.host !== null
            x: Math.round((dj[0] + dj[1]) / 2 * parent.width - width / 2)
            anchors.baseline: parent.bottom; anchors.baselineOffset: -(3 + Math.ceil(0.2 * px))        // in the booth, under the ball. (The J's hook hangs 0.19 under the line: it stands clear of the wall)
            room: parent.width - 12; text: qsTr("DJ"); px: place.host ? place.host.page.ts(14) : 14; air: 0.12; color: "#E3B44F"
            style: Text.Outline; styleColor: "#0D0E12"
        }
    }
}
