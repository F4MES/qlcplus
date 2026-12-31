/*
  Q Light Controller Plus
  TrackControlBlinder.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_BLINDER_R745 (Tobias 12-31): BLINDER, held: the three white strobe lamps at once at full, let go: slowly out (trackblinder.h). Beside SLOW MO, on every page
import QtQuick

Rectangle
{
    id: tile
    objectName: "control:blinder"
    property var host: null                         // TrackControlCard
    property bool mine: false                       // this finger holds it
    readonly property bool on: host.has && host.engine.controlBlinderOn === true
    readonly property color hue: host.has && host.engine.controlWhite !== true ? host.tone : "#F2F2F5"
    radius: host.page.tileR
    color: on ? hue : "#2B2B33"
    opacity: host.has ? 1 : 0.32
    TrackControlWords { anchors.centerIn: parent; anchors.verticalCenterOffset: -Math.round(0.05 * tile.height); room: tile.width - 10; text: qsTr("BLINDER"); px: tile.host.page.ts(18); air: 0.04; color: tile.on ? tile.host.page.inkOn(tile.hue) : "#FFFFFF" }
    Rectangle
    {
        visible: !tile.on
        x: Math.round(0.12 * tile.width); width: tile.width - 2 * x; height: Math.max(5, Math.round(9 * tile.host.ks)); radius: height / 2
        y: Math.round(0.79 * tile.height); color: tile.hue
    }
    TrackControlFingers
    {
        id: fin
        host: tile.host
        on: tile.host.has && !tile.host.page.midiLearnOn
        onPressed: (x, y) => { if (ids.length > 1) return; tile.mine = true; tile.host.engine.controlBlinder(1, true) }
        function leave() { if (!tile.mine) return; tile.mine = false; tile.host.engine.controlBlinder(1, false) }
        onReleased: (x, y, inside) => leave()
        onGone: leave()
    }
    onVisibleChanged: if (!visible) fin.leave()
    Component.onDestruction: fin.leave()
}
