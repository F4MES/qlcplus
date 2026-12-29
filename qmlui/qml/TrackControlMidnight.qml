/*
  Q Light Controller Plus
  TrackControlMidnight.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_MIDNIGHT_R717 (Tobias 12-26: "saet midnight og on top paa listen"): MIDNIGHT. A tap on "ten!": ten lights, one goes out every second, and the
// room goes off in gold. Held 0.6 s: the last four beats before the next drop count instead (TO THE DROP). Which of the two it is, the engine
// decides (controlMidnight); this key says when his finger came and went, and shows what controlCount says: the number fills it.
//
// TRACK_APP_NEWYEAR_R730: on New Year's night (and the two nights before it) the town hall rings after the bang: the key says BELLS, each tap is one
// swell of the room in gold, and the number is how many he has rung. (The engine knows: here a tap is a tap.)
// It works with no track and a deck that stands still as well (controlMidnightReady) - so a deck that stops does not take his finger away.
import QtQuick

Rectangle
{
    id: night
    objectName: "control:midnight"
    property var host: null                         // TrackControlCard
    readonly property string state_: host.countIs           // "", "count", "bang", "glow", "armed", "drop", "bell"
    readonly property bool counts: (state_ === "count" || state_ === "drop" || state_ === "bell") && host.countLeft > 0
    readonly property bool can: host.nightReady
    readonly property bool gold: state_ === "armed" ? host.half : state_ !== ""
    readonly property color ink: gold ? host.page.cGoldInk : host.page.cInk
    property int tappedAt: -4
    property bool mine: false                       // this finger was told of
    radius: host.page.tileR
    color: gold ? (fin.down ? Qt.lighter(host.page.cGold, 1.15) : host.page.cGold) : fin.down ? "#3A3A45" : host.page.cBtn
    opacity: can || state_ !== "" ? 1 : 0.32
    Row
    {
        visible: !night.counts
        anchors.centerIn: parent
        spacing: Math.round(7 * night.host.ks)
        TrackControlDrawing { id: pic; visible: night.state_ !== "armed"; anchors.verticalCenter: parent.verticalCenter; width: Math.max(16, Math.round(22 * night.host.ks)); kind: "midnight"; pen: 2; ink: night.ink }
        TrackControlWords
        {
            objectName: "controlMidnightWords"
            anchors.verticalCenter: parent.verticalCenter
            room: night.width - 12 - (pic.visible ? pic.width + parent.spacing : 0)
            text: night.state_ === "armed" ? qsTr("TO THE DROP") : night.state_ === "bell" ? qsTr("BELLS") : qsTr("MIDNIGHT"); px: night.host.page.ts(17); air: 0.04; font.weight: Font.Bold; color: night.ink
        }
    }
    TrackControlWords
    {
        objectName: "controlMidnightCount"
        visible: night.counts
        anchors.centerIn: parent; room: night.width - 8
        text: String(night.host.countLeft); px: Math.min(Math.round(0.94 * night.height), Math.round(0.6 * night.width)); air: -0.02; color: night.ink
    }
    TrackControlMark { host: night.host; of: [ "control:midnight", "control:count-in" ]; ink: night.gold ? night.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: fin
        on: (night.can || night.state_ !== "") && !night.host.page.midiLearnOn
        // (a bounce would end what the tap began; and one at the end of a long hold as well)
        onPressed: (x, y) =>
        {
            if (ids.length > 1 || night.host.page.bounced(night.tappedAt)) return
            night.tappedAt = night.host.page.tapTaken()
            night.mine = true
            night.host.engine.controlMidnight(0)
            night.host.wake(200)
        }
        function leave(phase) { if (!night.mine) return; night.mine = false; night.tappedAt = night.host.page.tapTaken(); night.host.engine.controlMidnight(phase); night.host.wake(200) }
        onReleased: (x, y, inside) => leave(2)
        onGone: leave(3)
        onStill: if (night.mine) night.host.engine.controlMidnight(1)
    }
    Connections { target: night.host; function onCut() { if (!night.host.stops) fin.drop() } }
}
