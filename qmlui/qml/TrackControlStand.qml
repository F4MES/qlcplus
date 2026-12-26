/*
  Q Light Controller Plus
  TrackControlStand.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713: one of the three big tiles of CONTROL's second page: CROWD, ROOF and FLIP. A tap and it stays until the next tap, a hold
// and it goes with the finger. What is asked of the engine is the state he wants, never "the other one" (r23/CONTRACT.md: on, held).
// Gold while it stands: a tap gives it back on the 1, it blinks until then, and one more tap is at once (r23/GIVEBACK.md)
import QtQuick

Rectangle
{
    id: tile
    property var host: null                     // TrackControlCard
    property string kind: ""                    // the drawing, and the engine's word
    property int state_: 0                      // 0 off, 1 on, 2 on its way out
    property bool lit: state_ === 1 || (state_ === 2 && host.half)
    property bool can: true
    signal ask(bool on, bool held)
    signal atOnce()
    property bool mine: false                   // this finger began it and holds it
    property double downAt: 0
    property int upAt: -4
    readonly property color ink: lit ? host.page.cGoldInk : "#FFFFFF"
    radius: host.page.tileR
    color: lit ? host.page.cGold : fin.down ? "#3A3A45" : "#2B2B33"
    opacity: can || state_ > 0 ? 1 : 0.3
    Column
    {
        anchors.centerIn: parent
        spacing: Math.round(6 * tile.host.ks)
        TrackControlDrawing { anchors.horizontalCenter: parent.horizontalCenter; width: Math.max(26, Math.round(42 * tile.host.ks)); kind: tile.kind; pen: 1.6; ink: tile.ink }
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 12; text: tile.kind.toUpperCase(); px: tile.host.page.ts(16); air: 0.05; color: tile.ink }
    }
    TrackControlMark { host: tile.host; of: [ tile.objectName ]; ink: tile.lit ? tile.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: (tile.can || tile.state_ > 0) && !tile.host.page.midiLearnOn
        onPressed: (x, y) =>
        {
            // (a screen that bounces sends a tap twice: the second would end what the first began)
            if (ids.length > 1 || tile.host.page.bounced(tile.upAt)) return
            if (tile.state_ > 0)
            {
                tile.upAt = tile.host.page.tapTaken()
                if (tile.state_ === 1) tile.ask(false, false); else tile.atOnce()
                return
            }
            tile.mine = true
            tile.downAt = Date.now()
            tile.ask(true, true)
        }
        function leave(taken)
        {
            if (!tile.mine) return
            tile.mine = false
            tile.upAt = tile.host.page.tapTaken()
            tile.ask(!taken && Date.now() - tile.downAt < tile.host.tapMs, false)
        }
        onReleased: (x, y, inside) => leave(false)
        onGone: leave(true)
        onStill: if (tile.mine) tile.ask(true, true)
    }
}
