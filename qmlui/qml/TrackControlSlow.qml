/*
  Q Light Controller Plus
  TrackControlSlow.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_SLOWMO_R742 (Tobias 12-30): SLOW MO, held: the room is dark and the three white strobe lamps flash one at a time (trackslowmo.h). Beside DARK TO THE 1, on every page
import QtQuick

Rectangle
{
    id: tile
    objectName: "control:slow"
    property var host: null                         // TrackControlCard
    property bool mine: false                       // this finger holds it
    readonly property bool on: host.has && host.engine.controlSlowOn === true
    radius: host.page.tileR
    color: on ? "#F2F2F5" : "#2B2B33"
    opacity: host.has ? 1 : 0.32
    Column
    {
        anchors.centerIn: parent
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 10; text: qsTr("SLOW"); px: tile.host.page.ts(18); air: 0.06; color: tile.on ? "#0B0B0E" : "#FFFFFF"; height: Math.round(1.2 * px) }
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 10; text: qsTr("MO"); px: tile.host.page.ts(18); air: 0.06; color: tile.on ? "#0B0B0E" : "#FFFFFF"; height: Math.round(1.2 * px) }
    }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: tile.host.has && !tile.host.page.midiLearnOn
        onPressed: (x, y) => { if (ids.length > 1) return; tile.mine = true; tile.host.engine.controlSlow(1, true) }
        function leave() { if (!tile.mine) return; tile.mine = false; tile.host.engine.controlSlow(1, false) }
        onReleased: (x, y, inside) => leave()
        onGone: leave()
    }
    onVisibleChanged: if (!visible) fin.leave()
    Component.onDestruction: fin.leave()
}
