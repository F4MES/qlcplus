/*
  Q Light Controller Plus
  TrackControlAgain.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL_R711, a file of its own since TRACK_APP_CONTROL2_R713: AGAIN, on both pages of CONTROL. What it has heard stands in the strip
// already, in four lanes: BARS STROBES HEADS LASER, and page 2's BACK LEFT RIGHT DJ in the same ones
import QtQuick

Rectangle
{
    id: again
    objectName: "control:again"
    property var host: null                         // TrackControlCard
    property bool seen: false                       // the page that has it is up
    readonly property real edge: Math.round(8 * host.ks)
    readonly property real px: page.ts(height > 84 ? 18 : 15)
    readonly property var page: host.page
    readonly property bool can: host.ready && host.againBars > 0
    readonly property color base: host.againOn ? page.cGold : can ? page.cPick : page.cBtn
    readonly property color ink: host.againOn ? page.cGoldInk : can ? "#FFFFFF" : "#6B6B76"
    readonly property var marks: host.has && seen ? host.engine.controlAgainMarks : []
    property bool mine: false                       // this press did it
    property int pressAt: -4
    radius: page.tileR
    color: againFin.down && can ? Qt.lighter(base, 1.25) : base
    opacity: host.ready ? 1 : 0.32
    Row
    {
        id: words
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round((strip.y - height) / 2) + 1
        spacing: Math.round(9 * again.host.ks)
        TrackControlWords { id: name; room: again.width - 90; text: qsTr("AGAIN"); px: again.px; color: again.ink }
        TrackControlWords
        {
            objectName: "controlAgainBars"
            visible: again.host.againBars > 0
            anchors.baseline: name.baseline; room: 80
            text: again.host.againBars === 1 ? qsTr("1 BAR") : qsTr("%1 BARS").arg(again.host.againBars)
            px: again.page.ts(12); air: 0; font.weight: Font.DemiBold; color: again.ink; opacity: 0.85
        }
    }
    Rectangle
    {
        id: strip
        objectName: "controlStrip"
        x: again.edge; width: parent.width - 2 * again.edge
        height: Math.round(0.54 * parent.height); y: parent.height - height - again.edge
        radius: Math.round(6 * again.host.ks)
        color: "#0C0C10"
        clip: true
        function at(t) { return (0.01 + 0.976 * t) * width }
        readonly property int beats: 4 * again.host.againBars
        readonly property var lanes: ({ bars: 0, strobes: 1, heads: 2, laser: 3, back: 0, left: 1, right: 2, dj: 3 })
        Repeater
        {
            model: Math.max(0, strip.beats - 1)
            Rectangle
            {
                readonly property bool bar: (index + 1) % 4 === 0
                x: Math.round(strip.at((index + 1) / strip.beats)); width: bar ? 2 : 1; height: strip.height
                color: bar ? "#5A5A66" : "#2A2A32"
            }
        }
        Repeater
        {
            model: again.marks.length
            Rectangle
            {
                readonly property var m: again.marks[index] || ({ t: 0, k: "", w: 0 })
                readonly property int lane: strip.lanes[m.k] !== undefined ? strip.lanes[m.k] : -1
                x: Math.round(strip.at(m.t))
                width: m.k === "touch" ? Math.max(3, Math.round(0.976 * (m.w || 0) * strip.width)) : Math.max(5, Math.round(9 * again.host.ks))
                y: Math.round((lane >= 0 ? 0.04 + 0.24 * lane : m.k === "touch" ? 0.4 : 0.06) * strip.height)
                height: Math.round((lane >= 0 ? 0.21 : m.k === "touch" ? 0.2 : 0.88) * strip.height)
                radius: 2
                color: again.host.againOn ? again.page.cGold : "#D6D6DC"
            }
        }
        Rectangle
        {
            id: line
            objectName: "controlLine"
            visible: again.host.againBars > 0
            width: 3; height: strip.height
            color: "#FFFFFF"
            // the engine says it a few times a second; between them it runs on by itself, and stands when the music does
            function place(now)
            {
                if (again.host.againBars < 1 || !again.seen) return
                var t = again.host.againAt + Math.min(200, now - again.host.againSaid) / (4 * again.host.againBars * again.host.beatMs)
                x = Math.round(strip.at(t - Math.floor(t)))
            }
            Connections { target: again.host; function onStep(now) { line.place(now) } }
        }
    }
    TrackControlMark { host: again.host; of: [ again.objectName ]; ink: again.host.againOn ? again.ink : "#9DBAD6" }
    TrackControlFingers
    {
        id: againFin
        host: again.host
        on: again.host.ready && !again.page.midiLearnOn
        onPressed: (x, y) =>
        {
            if (ids.length > 1 || !again.can || again.page.bounced(again.pressAt)) return
            again.mine = true
            again.pressAt = again.page.tapTaken()
            again.host.engine.controlAgain()
            again.host.wake(160)
        }
        function leave() { if (again.mine) again.pressAt = again.page.tapTaken(); again.mine = false }
        onReleased: (x, y, inside) => leave()
        onGone: leave()
    }
}
