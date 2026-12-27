/*
  Q Light Controller Plus
  TrackControlDark.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL_R711, a file of its own since TRACK_APP_CONTROL2_R713: DARK TO THE 1, at the same place on every page of CONTROL: the biggest key, the lowest
import QtQuick

Rectangle
{
    id: dark
    objectName: "control:dark"
    property var host: null                         // TrackControlCard
    readonly property bool on: dark.host.darkBeats > 0
    property bool mine: false                       // this finger holds it
    property int upAt: -4
    radius: dark.host.page.tileR
    color: on ? "#F2F2F5" : darkFin.down ? "#1A1A1F" : "#08080A"
    opacity: dark.host.plays ? 1 : 0.32
    Column
    {
        visible: !dark.on
        anchors.centerIn: parent
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: dark.width - 12; text: qsTr("DARK"); px: dark.host.page.ts(20); air: 0.06; height: Math.round(1.2 * px) }
        TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: dark.width - 12; text: qsTr("TO THE 1"); px: dark.host.page.ts(20); air: 0.06; height: Math.round(1.2 * px) }
    }
    TrackControlWords
    {
        objectName: "controlDarkCount"
        visible: dark.on
        anchors.centerIn: parent; room: dark.width
        text: String(dark.host.darkBeats); px: Math.round(0.9 * dark.host.page.ts(70)); air: -0.02; color: "#0B0B0E"
    }
    TrackControlWords
    {
        // TRACK_APP_LANDDROP_R726: what it counts down to
        objectName: "controlDarkDrop"
        visible: dark.on && dark.host.darkDrop
        anchors.horizontalCenter: parent.horizontalCenter; y: Math.round(8 * dark.host.ks); room: dark.width
        text: qsTr("DROP"); px: dark.host.page.ts(17); air: 0.08; color: "#0B0B0E"
    }
    TrackControlMark { host: dark.host; of: [ dark.objectName ]; ink: dark.on ? "#0B0B0E" : "#9DBAD6" }
    TrackControlFingers
    {
        id: darkFin
        host: dark.host
        on: dark.host.plays && !dark.host.page.midiLearnOn
        // (a bounce would take the dark away again)
        onPressed: (x, y) => { if (ids.length > 1 || dark.host.page.bounced(dark.upAt)) return; dark.mine = true; dark.host.engine.controlDark(true) }
        function leave() { if (!dark.mine) return; dark.mine = false; dark.upAt = dark.host.page.tapTaken(); dark.host.engine.controlDark(false) }
        onReleased: (x, y, inside) => leave()
        onGone: leave()
        onStill: if (dark.mine) dark.host.engine.controlDark(true)
    }
}
