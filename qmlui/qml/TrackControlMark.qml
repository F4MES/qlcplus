/*
  Q Light Controller Plus
  TrackControlMark.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713: the short line of a control his controller has (TrackView's MidiMark), for CONTROL's tiles
import QtQuick

Rectangle
{
    property var host: null                     // TrackControlCard
    property var of: [ parent ? parent.objectName : "" ]
    property color ink: "#9DBAD6"
    readonly property real ks: host ? host.ks : 1
    readonly property bool on: { if (!host || host.page.midiLearnOn) return false; for (var i = 0; i < of.length; i++) if (host.page.midiOf[of[i]] !== undefined) return true; return false }
    objectName: on ? "midiMark:" + of[0] : ""
    x: Math.round(10 * ks); y: Math.round(7 * ks)
    width: Math.max(8, Math.round(14 * ks)); height: Math.max(2, Math.round(3 * ks)); radius: height / 2
    antialiasing: true
    color: ink
    visible: on
    opacity: 0.75
}
