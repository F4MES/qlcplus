/*
  Q Light Controller Plus
  TrackControlTwo.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_HANDS_R714: TWO FINGERS in the room, on all three pages of CONTROL (r25/CONTRACT.md): the second finger lands, and all seven heads stand on
// the line between them. It takes over from what the first one did (that is not ended, only not spoken of any more). One of them leaves:
// the gesture is over, and the other does nothing until it is off as well - or the second comes back, then it is the two of them again.
//
// Page 1 and 2 leave it all to this (wired); page 3, where every finger may be something else, calls begin(), tell() and over() itself.
import QtQuick

Item
{
    id: two
    property var host: null                     // TrackControlCard
    property var fin: null                      // the surface's TrackControlFingers
    property var floor: null                    // ... its TrackControlRoom
    property var chips: null
    property bool wired: true
    property bool first: false                  // the first finger is on the floor (not on a chip, not on a dot's way out)
    property bool on: false                     // both of them are down
    property bool rest: false                   // one has left, and the other is still there
    property int a: -9
    property int b: -9
    readonly property bool has: on || rest
    // (without the moving heads two fingers are one, as before)
    readonly property bool can: !!host && host.three && host.plays && host.typesOn.indexOf("heads") >= 0
    signal begins()

    function tell(phase)
    {
        var p = fin.at[a], q = fin.at[b]
        host.engine.controlTwo(phase, floor.inX(p[0]), floor.inY(p[1]), floor.inX(q[0]), floor.inY(q[1]))
        floor.take(Date.now())
        host.wake(200)
    }
    function begin(x, y) { a = x; b = y; on = true; rest = false; tell(0) }
    function over(phase) { if (!on) return; on = false; tell(phase) }

    Connections
    {
        target: two.wired ? two.fin : null
        function onEach(id, phase, x, y)
        {
            var n = two.fin.ids.length
            if (phase === 0)
            {
                if (n === 1) two.rest = false
                else if (n === 2 && !two.on && two.can && (two.first || two.rest) && two.chips.at(x, y) === "") { two.begins(); two.begin(two.fin.ids[0], id) }
            }
            else if (two.on && (id === two.a || id === two.b))
            {
                if (phase === 1) two.tell(1)
                else { two.over(phase); two.rest = phase === 2 }
            }
            else if (phase === 3) two.rest = false
        }
        function onStill() { if (two.on) two.tell(1) }
    }
}
