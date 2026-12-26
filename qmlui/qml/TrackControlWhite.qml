/*
  Q Light Controller Plus
  TrackControlWhite.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_WHITE_R718 (Tobias 12-26: "maaske skal vi ogsaa have en hvid i control paa hver side"): WHITE, a switch between DARK TO THE 1 and ON TOP, at the
// same place on every page of CONTROL. On (gold): what he plays is white, the rest of the room keeps its colours. A tap turns it on, the next one off; held it
// is white only as long as he holds. Which of the two it was, the engine decides (controlWhiteKey): this key says when his finger came and went.
import QtQuick

Rectangle
{
    id: tile
    objectName: "control:white"
    property var host: null                         // TrackControlCard
    readonly property bool on: host.white
    readonly property bool can: host.has
    readonly property color ink: on ? host.page.cGoldInk : "#FFFFFF"
    property int tappedAt: -4
    property bool mine: false                       // this finger was told of
    radius: host.page.tileR
    color: on ? (fin.down ? Qt.lighter(host.page.cGold, 1.15) : host.page.cGold) : fin.down ? "#3A3A45" : "#2B2B33"
    opacity: can || on ? 1 : 0.32
    TrackControlWords
    {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter; anchors.verticalCenterOffset: -Math.round(6 * tile.host.ks)
        room: tile.width - 10; text: qsTr("WHITE"); px: tile.host.page.ts(18); air: 0.06; color: tile.ink
    }
    // the line FLASH WHITE has on LIVE: what it gives, also while it is off
    Rectangle
    {
        objectName: "controlWhiteLine"
        x: Math.round(0.12 * tile.width); width: tile.width - 2 * x
        anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(10 * tile.host.ks)
        height: Math.max(5, Math.round(9 * tile.host.ks)); radius: height / 2
        color: "#F2F2F5"
    }
    TrackControlMark { host: tile.host; of: [ tile.objectName ]; ink: tile.on ? tile.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: (tile.can || tile.on) && !tile.host.page.midiLearnOn
        // (a screen that bounces sends a tap twice: the second would take it off again)
        onPressed: (x, y) =>
        {
            if (ids.length > 1 || tile.host.page.bounced(tile.tappedAt)) return
            tile.tappedAt = tile.host.page.tapTaken()
            tile.mine = true
            tile.host.engine.controlWhiteKey(0)
        }
        function leave(phase) { if (!tile.mine) return; tile.mine = false; tile.tappedAt = tile.host.page.tapTaken(); tile.host.engine.controlWhiteKey(phase) }
        onReleased: (x, y, inside) => leave(2)
        onGone: leave(3)
        onStill: if (tile.mine) tile.host.engine.controlWhiteKey(1)
    }
}
