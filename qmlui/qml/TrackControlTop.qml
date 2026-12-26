/*
  Q Light Controller Plus
  TrackControlTop.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_ONTOP_R717 (Tobias 12-26: "saet midnight og on top paa listen"): ON TOP, a switch beside DARK TO THE 1, at the same place on every page of CONTROL.
// On (gold): the room plays on at full, as the engine has it, and only the lamps he plays are his. Off: the rest steps back, as always.
import QtQuick

Rectangle
{
    id: tile
    objectName: "control:on-top"
    property var host: null                         // TrackControlCard
    readonly property bool on: host.onTop
    readonly property bool can: host.has
    readonly property color ink: on ? host.page.cGoldInk : "#FFFFFF"
    property int tappedAt: -4
    radius: host.page.tileR
    color: on ? (fin.down ? Qt.lighter(host.page.cGold, 1.15) : host.page.cGold) : fin.down ? "#3A3A45" : "#2B2B33"
    opacity: can || on ? 1 : 0.32
    Column
    {
        anchors.centerIn: parent
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 10; text: qsTr("ON"); px: tile.host.page.ts(18); air: 0.06; color: tile.ink; height: Math.round(1.2 * px) }
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 10; text: qsTr("TOP"); px: tile.host.page.ts(18); air: 0.06; color: tile.ink; height: Math.round(1.2 * px) }
    }
    TrackControlMark { host: tile.host; of: [ tile.objectName ]; ink: tile.on ? tile.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: (tile.can || tile.on) && !tile.host.page.midiLearnOn
        // at the touch, and what it shall be is said, never "the other way". (A screen that bounces sends a tap twice)
        onPressed: (x, y) =>
        {
            if (ids.length > 1 || tile.host.page.bounced(tile.tappedAt)) return
            tile.tappedAt = tile.host.page.tapTaken()
            tile.host.engine.controlOnTop = !tile.on
        }
    }
}
