/*
  Q Light Controller Plus
  TrackControlNext.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_HANDS_R714: NEXT LOOK, the strip beside the room on CONTROL's third page (r25/CONTRACT.md, "NEXT"). What it shows is the look that waits: its two
// colours at both ends. Pulled in from either end, the two looks meet where his finger is, there in the room and here; past the middle,
// or with a push, the new one runs through and is there on the 1, else it goes back and nothing is taken. It is as long as the room, so the
// height of his finger in it is its height in the room.
import QtQuick

Rectangle
{
    id: strip
    objectName: "control:next"
    property var host: null                     // TrackControlCard
    property bool seen: false
    readonly property var page: host.page
    readonly property var engine: host.engine
    readonly property bool has: host.has && engine.controlNextLook !== undefined
    readonly property var look: has ? engine.controlNextLook : ({})
    readonly property bool can: host.plays && look.hue !== undefined        // (nothing to pull now: BLACKOUT, SOLO, HOLD ...)
    property var at: ({})                       // where the two meet now: { y, from, state, left }
    readonly property bool pulled: at.y !== undefined
    property bool mine: false                   // this finger holds it
    property real his: 0                        // ... here, along the room
    readonly property real line: mine ? his : pulled ? at.y : 0
    visible: has
    radius: page.tileR
    color: "#07070A"
    opacity: can || pulled ? 1 : 0.32
    clip: true

    signal told()                               // he has moved it: the room's line goes along at once
    function read() { at = has ? engine.controlNextAt : ({}) }
    onSeenChanged: read()
    Connections { target: strip.host; function onStep(now) { if (strip.seen) { strip.read(); if (strip.pulled) strip.host.wake(100) } } }
    function pull(phase, y)
    {
        his = Math.max(0, Math.min(1, 1 - y / height))
        engine.controlNextPull(phase, his)
        read()
        told()
        host.wake(200)
    }

    // a look: its two colours beside each other
    component Look: Item
    {
        id: lk
        property string hue: ""
        property string other: ""
        readonly property int edge: Math.max(5, Math.round(7 * strip.host.ks))
        Rectangle { x: lk.edge; width: Math.round(lk.width / 2) - lk.edge - 1; height: lk.height; color: strip.page.swatch(lk.hue !== "" ? lk.hue : "white") }
        Rectangle { x: Math.round(lk.width / 2) + 1; width: lk.width - lk.edge - x; height: lk.height; color: strip.page.swatch(lk.other !== "" ? lk.other : lk.hue !== "" ? lk.hue : "white") }
    }

    // ---- at rest: what waits, at both ends, and which way it is pulled
    readonly property int bar: Math.max(9, Math.round(11 * host.ks))
    readonly property int in_: Math.max(8, Math.round(12 * host.ks))
    Look { objectName: "controlNextTop"; visible: !strip.pulled && strip.look.hue !== undefined; y: strip.in_; width: strip.width; height: strip.bar; hue: strip.look.hue || ""; other: strip.look.other || "" }
    Look { objectName: "controlNextFoot"; visible: !strip.pulled && strip.look.hue !== undefined; y: strip.height - strip.in_ - strip.bar; width: strip.width; height: strip.bar; hue: strip.look.hue || ""; other: strip.look.other || "" }
    TrackControlDrawing { visible: !strip.pulled; anchors.horizontalCenter: parent.horizontalCenter; y: strip.in_ + strip.bar + Math.round(6 * strip.host.ks); width: Math.max(18, Math.round(24 * strip.host.ks)); kind: "down"; pen: 2.6; ink: "#8C8C96" }
    TrackControlDrawing { visible: !strip.pulled; anchors.horizontalCenter: parent.horizontalCenter; y: strip.height - strip.in_ - strip.bar - Math.round(6 * strip.host.ks) - height; width: Math.max(18, Math.round(24 * strip.host.ks)); kind: "down"; rotation: 180; pen: 2.6; ink: "#8C8C96" }
    TrackControlWords
    {
        objectName: "controlNextWords"
        visible: !strip.pulled
        anchors.centerIn: parent
        rotation: -90
        room: strip.height; text: qsTr("NEXT LOOK"); px: strip.page.ts(17); air: 0.08; color: "#E9E9EE"
    }

    // ---- pulled: the new look on its side of the line, what plays now, dim, on the other
    Item
    {
        objectName: "controlNextPulled"
        anchors.fill: parent
        visible: strip.pulled
        readonly property int lineY: Math.round((1 - strip.line) * strip.height)
        readonly property bool above: strip.at.from === 1            // it comes in from the back wall's end
        readonly property int thick: Math.max(5, Math.round(6 * strip.host.ks))
        Look
        {
            y: 0; width: strip.width; height: Math.max(0, parent.lineY)
            opacity: parent.above ? 1 : 0.28
            hue: (parent.above ? strip.look.hue : strip.look.nowHue) || ""; other: (parent.above ? strip.look.other : strip.look.nowOther) || ""
        }
        Look
        {
            y: parent.lineY; width: strip.width; height: Math.max(0, strip.height - parent.lineY)
            opacity: parent.above ? 0.28 : 1
            hue: (parent.above ? strip.look.nowHue : strip.look.hue) || ""; other: (parent.above ? strip.look.nowOther : strip.look.other) || ""
        }
        Rectangle { objectName: "controlNextLine"; y: parent.lineY - Math.round(parent.thick / 2); width: strip.width; height: parent.thick; color: "#FFFFFF" }
    }
    Rectangle
    {
        // TRACK_APP_LANDDROP_R726: the line runs until the drop
        objectName: "controlNextDrop"
        visible: strip.pulled && strip.at.drop > 0
        anchors.centerIn: parent; rotation: -90
        width: toDrop.width + Math.round(20 * strip.host.ks); height: toDrop.height + Math.round(8 * strip.host.ks); radius: 6; color: "#D0000000"
        TrackControlWords { id: toDrop; anchors.centerIn: parent; room: strip.height - 24; text: qsTr("DROP") + " " + (strip.at.drop || 1); px: strip.page.ts(17); air: 0.08; color: "#FFFFFF" }
    }
    TrackControlMark { host: strip.host; of: [ strip.objectName ] }
    TrackControlFingers
    {
        host: strip.host
        on: strip.has && (strip.can || strip.mine) && !strip.page.midiLearnOn
        onPressed: (x, y) => { if (ids.length > 1) return; strip.mine = true; strip.pull(0, y) }
        onMoved: (x, y) => { if (strip.mine) strip.pull(1, y) }
        onNext: (x, y) => { if (strip.mine) strip.pull(1, y) }              // he walks up with two fingers
        function leave(phase, y) { if (!strip.mine) return; strip.mine = false; strip.pull(phase, y) }
        onReleased: (x, y, inside) => leave(2, y)
        onGone: leave(3, py)
        onStill: if (strip.mine) strip.engine.controlNextPull(1, strip.his)
    }
}
