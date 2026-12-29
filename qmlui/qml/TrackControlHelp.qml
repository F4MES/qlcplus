/*
  Q Light Controller Plus
  TrackControlHelp.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_HANDS_R714: HELP opened from CONTROL's third page: what each of its keys does, one line each (r25/CONTRACT.md), where the card was
import QtQuick

Rectangle
{
    id: help
    property var host: null                     // TrackControlCard
    readonly property var page: host.page
    readonly property var keys: host.three ? host.engine.controlKeys : []
    readonly property var words: ({
        "ROULETTE": qsTr("Give the light a push: it runs from lamp to lamp and stops on a guest on the 1. Tap a table while it runs and it stops there."),
        "FIRE": qsTr("Rub the room: the quicker, the hotter. White all through it blows up on the next 1."),
        "BOUNCE": qsTr("Pull a ball back and let go: it hits a wall on every beat, softly pulled on every other. Catch it, or tap it and it bursts."),
        "SWING": qsTr("Pull the beams to one side and let go: they swing in time, the ends on the 1 and the 3."),
        "SPIN": qsTr("Turn the room like a record. A flick and it runs in time; a flick back spins it back and lands on the 1."),
        "PILLAR": qsTr("The heads beat on the pillar with the kick. Pull out from it: the light runs out in rings. Let go: it bursts through the room on the 1."),
        "SNAKE": qsTr("The heads trail your finger. Let go: it winds on round the room and bursts on the drop."),        // TRACK_APP_SNAKE_R727
        "HOP": qsTr("The heads take turns on the kick: one team blinks where it stands, the others go to a new place in the dark. Hold a finger in the room: they blink there."),        // TRACK_APP_HOP_R733
        "THUNDER": qsTr("A storm that follows the music. Tap: lightning strikes there. Hold it and let go: all the lamps, on the drop when it is near."),        // TRACK_APP_THUNDER_R733
        "GAMES": qsTr("Two phones play in the room: ping-pong, a bomb, a duel. They scan the code. Tap again and it is over."),        // TRACK_APP_GAMES_R733
        "HARP": qsTr("Draw a finger across the laser beams. Let go: all you touched ring together on the 1."),
        "LASER": qsTr("The laser bars' beams are where your finger is. Go to the side and they tip up.") })
    readonly property var lines:
    {
        var l = [ { h: qsTr("GOLD"), t: qsTr("Gold runs. Tap it again and the room has its look back on the 1, once more: at once.") },
                  { h: qsTr("TWO FINGERS"), t: qsTr("Two fingers in the room: all seven heads stand between them. Squeeze and let go: it bursts on the next beat. Turn and let go: it goes on turning.") } ]
        for (var i = 0; i < keys.length; i++) if (words[keys[i]] !== undefined) l.push({ h: keys[i], t: words[keys[i]] })
        if (host.two) l.push({ h: qsTr("COLOURS"), t: qsTr("Tap one: the room has it. Drag it into the room and let go: it runs out from there.") })        // TRACK_APP_COLOURS_R727
        if (host.has && host.engine.controlNextLook !== undefined)
            l.push({ h: qsTr("NEXT LOOK"), t: qsTr("Pull the strip: the next look comes in over the room. Past the middle, or with a push, it is there on the 1.") })
        // TRACK_APP_ONTOP_R717, TRACK_APP_MIDNIGHT_R717
        if (host.has && host.engine.controlOnTop !== undefined) l.push({ h: qsTr("ON TOP"), t: qsTr("The room plays on under what you play.") })
        if (host.has && host.engine.controlWhite !== undefined)          // TRACK_APP_WHITE_R718
            l.push({ h: qsTr("WHITE"), t: qsTr("What you play is white. Hold it: only as long as you hold.") })
        if (host.has && host.engine.controlCount !== undefined)
            l.push({ h: qsTr("MIDNIGHT"), t: qsTr("Tap on ten: ten lights, one goes out every second, and the room goes off in gold. Hold it: the last four beats before the drop.") })
        return l
    }
    radius: Math.round(14 * host.ks)
    color: "#0D0D11"
    border.width: 2; border.color: "#E3B44F"
    clip: true
    readonly property real pad: Math.round(14 * host.ks)
    // TRACK_APP_COLOURS_R727: each line as high as its words, and what is left between them: with one height for all, two lines of words ran into the next
    readonly property real spoken: { var h = 0; for (var i = 0; i < rows.count; i++) { var it = rows.itemAt(i); if (it) h += it.tall } return h }
    readonly property real air: Math.max(0, (height - 2 * pad - spoken) / Math.max(1, rows.count))
    function top_(n) { var y = pad; for (var i = 0; i < n; i++) { var it = rows.itemAt(i); if (it) y += it.tall + air } return y }
    readonly property real headW: Math.round(0.2 * width)
    Repeater
    {
        id: rows
        model: help.lines.length
        Item
        {
            readonly property real tall: said.implicitHeight
            objectName: "helpHands:" + help.lines[index].h
            x: help.pad; y: help.top_(index); width: help.width - 2 * help.pad; height: tall + help.air
            TrackControlWords
            {
                anchors.verticalCenter: parent.verticalCenter
                room: help.headW - 8; text: help.lines[index].h; px: help.page.ts(14); air: 0.04; color: "#E3B44F"
            }
            Text
            {
                id: said
                x: help.headW; width: parent.width - x; anchors.verticalCenter: parent.verticalCenter
                text: help.lines[index].t; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                color: "#F2F2F5"; font.bold: true; font.pixelSize: help.page.ts(13); lineHeight: 0.92
            }
        }
    }
}
