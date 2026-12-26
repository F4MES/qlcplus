/*
  Q Light Controller Plus
  TrackControlPad.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL_R711, a file of its own since TRACK_APP_CONTROL2_R713: a pad of CONTROL. It hits as the finger lands, once more on every beat
// while it is held, and glows with its own hit in the room's colour. Page 1's are lamp types, page 2's are places (place: true): the
// lamps that hang there, whatever type
import QtQuick

Rectangle
{
    id: tile
    property var host: null                     // TrackControlCard
    property string type: ""                    // the engine's word: "bars" ... or "back" ...
    property bool place: false
    property string text: type.toUpperCase()
    property bool can: false                    // a deck plays, and a lamp of it is on
    property real iconPx: 34
    property real pen: 1.7
    property real px: 19
    property real air: 0.08
    property real gap: 8
    readonly property bool isHeld: padFin.down || (host ? host.held.indexOf(type) >= 0 : false)
    readonly property color tone: host ? host.tone : "#30C0D0"
    radius: host ? host.page.tileR : 8
    color: "#2B2B33"
    opacity: can ? 1 : 0.3
    property real glow: 0                       // how much of the hit is left
    property double hitAt: 0
    property int hitMs: 0
    readonly property bool inked: glow > 0.5 && host.page.lum(tone) > 0.5
    readonly property color ink: inked ? "#0B0B0E" : "#FFFFFF"
    function say(down) { if (place) host.engine.controlPlace(type, down); else host.engine.controlPad(type, down) }
    function fade(now)
    {
        var t = hitMs > 0 ? (now - hitAt) / hitMs : 9
        if (t > 1.5) { t = 9; hitMs = 0 }
        glow = Math.max(padFin.down ? 0.22 : 0, t < 9 ? Math.pow(10, -Math.max(0, t)) : 0)
    }
    Connections
    {
        target: tile.host
        function onHit(type, ms) { if (type !== tile.type) return; tile.hitAt = Date.now(); tile.hitMs = Math.max(60, ms); if (tile.visible) tile.host.wake(1.5 * tile.hitMs + 60) }       // (under his finger it is drawn at once, below)
        function onStep(now) { if (tile.glow > 0 || tile.hitMs > 0) tile.fade(now) }
    }
    Rectangle { objectName: "controlGlow:" + tile.type; anchors.fill: parent; radius: parent.radius; color: tile.tone; opacity: tile.glow; visible: opacity > 0 }
    Column
    {
        anchors.centerIn: parent
        spacing: tile.gap
        // drawn once in both inks: drawn anew at every hit it would cost a picture more
        Item
        {
            anchors.horizontalCenter: parent.horizontalCenter
            width: tile.iconPx; height: width
            TrackControlDrawing { width: parent.width; kind: tile.type; pen: tile.pen; ink: "#FFFFFF"; opacity: tile.inked ? 0 : 1 }
            TrackControlDrawing { width: parent.width; kind: tile.type; pen: tile.pen; ink: "#0B0B0E"; opacity: tile.inked ? 1 : 0 }
        }
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 12; text: tile.text; px: tile.px; air: tile.air; color: tile.ink }
    }
    Rectangle { visible: tile.isHeld && tile.can; anchors.fill: parent; radius: parent.radius; color: "transparent"; border.width: Math.max(3, Math.round(4 * tile.host.ks)); border.color: "#FFFFFF" }
    TrackControlMark { host: tile.host; of: [ tile.objectName ] }
    TrackControlFingers
    {
        id: padFin
        host: tile.host
        on: tile.can && !tile.host.page.midiLearnOn
        onPressed: (x, y) => { if (ids.length > 1) tile.say(false); tile.say(true); tile.fade(Date.now()) }     // a second finger: another hit
        onReleased: (x, y, inside) => { tile.say(false); tile.host.wake(60); tile.fade(Date.now()) }
        onGone: { tile.say(false); tile.fade(Date.now()) }
        onStill: tile.say(true)
    }
}
