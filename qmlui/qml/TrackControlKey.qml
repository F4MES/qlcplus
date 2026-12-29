/*
  Q Light Controller Plus
  TrackControlKey.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_HANDS_R714: a key of CONTROL's third page: what his finger IS in the room from now on. A tap chooses it, a tap on the chosen one lets go of it,
// and what it ran gives the room its look back on the 1 (r23/GIVEBACK.md). Gold: it runs, or it is chosen; it blinks while it waits for the 1; the
// dark dot says which one his finger is when more than one is gold. What a tap does is worked out in the engine (controlKeyTap).
import QtQuick

Rectangle
{
    id: tile
    property var host: null                     // TrackControlCard
    property string word: ""                    // the engine's: "SWING" ...
    property bool wide: false                   // the drawing beside the word, not over it
    property bool can: false
    property bool chosen: false
    property bool others: false                 // another key is gold as well
    readonly property int state_: host ? host.goes(word) : 0        // 0 nothing of it runs, 1 it runs, 2 it goes on the 1
    readonly property bool gold: state_ === 2 ? host.half : state_ === 1 || chosen
    readonly property color ink: gold ? host.page.cGoldInk : "#FFFFFF"
    readonly property int drop: host ? host.dropIn(word) : 0        // TRACK_APP_LANDDROP_R726
    property int tappedAt: -4
    signal game()                               // TRACK_APP_GAMES_R733: GAMES opens a card of its own
    radius: host ? host.page.tileR : 8
    color: gold ? host.page.cGold : fin.down ? "#3A3A45" : "#2B2B33"
    opacity: can || state_ > 0 ? 1 : 0.3
    scale: fin.down ? 0.98 : 1
    Item
    {
        anchors.centerIn: parent
        readonly property real gap: tile.wide ? Math.round(11 * tile.host.ks) : Math.round(6 * tile.host.ks)
        width: tile.wide ? pic.width + gap + name.width : Math.max(pic.width, name.width)
        height: tile.wide ? Math.max(pic.height, name.height) : pic.height + gap + name.height
        TrackControlDrawing
        {
            id: pic
            width: tile.wide ? Math.max(20, Math.round(28 * tile.host.ks)) : Math.max(32, Math.round(50 * tile.host.ks)); height: width
            x: tile.wide ? 0 : Math.round((parent.width - width) / 2); y: tile.wide ? Math.round((parent.height - height) / 2) : 0
            kind: "hand" + tile.word; pen: 1.9; ink: tile.ink
        }
        TrackControlWords
        {
            id: name
            x: tile.wide ? pic.width + parent.gap : Math.round((parent.width - width) / 2); y: tile.wide ? Math.round((parent.height - height) / 2) : pic.height + parent.gap
            room: tile.width - 12 - (tile.wide ? pic.width + parent.gap : 0)
            text: tile.drop > 0 ? qsTr("DROP") + " " + tile.drop : tile.word; px: tile.host.page.ts(18); air: 0.06; color: tile.ink
        }
    }
    Rectangle
    {
        objectName: "controlMine:" + tile.word
        visible: tile.chosen && tile.gold && tile.others
        width: Math.max(9, Math.round(13 * tile.host.ks)); height: width; radius: width / 2
        x: tile.width - width - Math.round(10 * tile.host.ks); y: Math.round(10 * tile.host.ks)
        color: tile.host.page.cGoldInk
    }
    TrackControlMark { host: tile.host; of: [ tile.objectName ]; ink: tile.gold ? tile.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: (tile.can || tile.state_ > 0 || tile.chosen) && !tile.host.page.midiLearnOn
        // at the touch, as everything that is played. (A screen that bounces sends a tap twice: the second would take back what the first one did)
        onPressed: (x, y) =>
        {
            if (ids.length > 1 || tile.host.page.bounced(tile.tappedAt)) return
            tile.tappedAt = tile.host.page.tapTaken()
            if (tile.word === "GAMES") tile.game()
            else tile.host.engine.controlKeyTap(tile.word)
            tile.host.wake(200)
        }
    }
}
