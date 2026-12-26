/*
  Q Light Controller Plus
  TrackControlFingers.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL_R711: FINGERS. The mouse, and over it the touch points, as the page's TouchInput - but all the fingers on it count: a second
// one is another hit, and it is let go when the last one leaves. A finger is this control's own as long as it is down,
// wherever it slides. gone: they were taken away. Once a second it says that it is still there (the engine lets go of
// a finger it has not heard of for 3 s)
import QtQuick

Item
{
    id: fin
    property var host: null                     // TrackControlCard: its cut() takes every finger away
    anchors.fill: parent
    property bool on: true
    property bool down: false
    signal pressed(real x, real y)
    signal moved(real x, real y)
    signal released(real x, real y, bool inside)
    signal gone()
    signal still()
    signal next(real x, real y)             // the first one left, and the one that came after it is still there
    // TRACK_APP_HANDS_R714: every one of them, said before the signals above: phase 0 it lands, 1 it moves, 2 it leaves, 3 it is taken away.
    // (At 2 it is in ids still; at 3 `at` has where it was)
    signal each(int id, int phase, real x, real y)
    property var lost: []                   // ... taken away, and not said yet
    property var ids: []                    // the fingers, in the order they came. The mouse is -1
    property var at: ({})                   // ... and where each of them is
    property real px: 0
    property real py: 0
    function inside(x, y) { return x >= -4 && y >= -4 && x <= width + 4 && y <= height + 4 }
    property bool due: false                // gone is still to be said
    function land(id, x, y) { say(); if (!on || ids.indexOf(id) >= 0) return; ids.push(id); at[id] = [x, y]; if (ids[0] === id) { px = x; py = y } down = true; each(id, 0, x, y); pressed(x, y) }
    function slide(id, x, y) { var was = at[id]; at[id] = [x, y]; if (was !== undefined && (was[0] !== x || was[1] !== y) && ids.indexOf(id) >= 0) each(id, 1, x, y); if (ids[0] === id && (x !== px || y !== py)) { px = x; py = y; moved(x, y) } }
    function lift(id, x, y)
    {
        var i = ids.indexOf(id)
        if (i < 0) return
        at[id] = [x, y]
        each(id, 2, x, y)
        i = ids.indexOf(id)
        if (i < 0) return
        ids.splice(i, 1)
        if (ids.length === 0) { down = false; released(x, y, inside(x, y)) }
        else if (i === 0) { px = at[ids[0]][0]; py = at[ids[0]][1]; next(px, py) }
    }
    function drop() { if (ids.length === 0) return; lost = lost.concat(ids); ids = []; down = false; due = true; Qt.callLater(say) }
    function say() { if (!due) return; due = false; var l = lost; lost = []; for (var i = 0; i < l.length; i++) each(l[i], 3, at[l[i]][0], at[l[i]][1]); gone() }
    onOnChanged: if (!on) drop()
    onVisibleChanged: if (!visible) drop()
    Connections { target: fin.host; function onCut() { fin.drop() } }
    Component.onDestruction: { drop(); say() }
    Timer { interval: 1000; repeat: true; running: fin.down; onTriggered: fin.still() }
    MouseArea
    {
        anchors.fill: parent
        preventStealing: true
        onPressed: (m) => fin.land(-1, m.x, m.y)
        onPositionChanged: (m) => fin.slide(-1, m.x, m.y)
        onReleased: (m) => fin.lift(-1, m.x, m.y)
        onCanceled: fin.drop()
    }
    MultiPointTouchArea
    {
        anchors.fill: parent
        mouseEnabled: false
        maximumTouchPoints: 10
        onPressed: (pts) => { for (var i = 0; i < pts.length; i++) fin.land(pts[i].pointId, pts[i].x, pts[i].y) }
        onUpdated: (pts) => { for (var i = 0; i < pts.length; i++) fin.slide(pts[i].pointId, pts[i].x, pts[i].y) }
        onReleased: (pts) => { for (var i = 0; i < pts.length; i++) fin.lift(pts[i].pointId, pts[i].x, pts[i].y) }
        onCanceled: (pts) => fin.drop()
    }
}
