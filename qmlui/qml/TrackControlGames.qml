/*
  Q Light Controller Plus
  TrackControlGames.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_GAMES_R733: GAMES on the desk, over the room of CONTROL's third page. First the three to choose from, then the code the players scan (the show
// plays on), and while one is played the room itself: his fingers are the bats, and the score stands at the back wall. All of it is the engine's
// (trackcontrolgames.h); the guests' page is track_game.html.
import QtQuick

Item
{
    id: card
    objectName: "controlGames"
    property var host: null                                     // TrackControlCard
    property bool seen: false
    readonly property var page: host.page
    readonly property var engine: host.engine
    property bool up: false                                     // his key: the three to choose from
    property var now: ({})                                      // engine.controlGame()
    property var guest: ({})
    readonly property bool open: now.state === "open"
    readonly property bool runs: now.state !== undefined && !open
    readonly property bool shown: up || open                    // it covers the room
    readonly property bool room: runs && (now.w0 === 0 || now.w1 === 0)         // an end the engine plays: there is still a code
    readonly property var hues: ({ red: "#FF2F4A", blue: "#2F8DFF", cyan: "#30D0E0", green: "#30D060", magenta: "#E040D0", orange: "#FF8A28" })
    function hue(side) { return hues[side ? now.c1 : now.c0] || "#FFFFFF" }
    function read()
    {
        var was = now.state
        now = engine.controlGame()
        if (now.state === undefined) { if (guest.key !== undefined) guest = ({}) }
        else if (guest.key === undefined || was === undefined) guest = engine.controlGuest()
        if (now.state !== undefined) up = false
    }
    // his finger on the key: the card is up, it is away, or the game is over on the 1
    function tap() { read(); if (now.state !== undefined) engine.controlGameOpen(""); else up = !up; read() }
    Timer { interval: card.runs ? 50 : 250; repeat: true; running: card.seen; triggeredOnStart: true; onTriggered: card.read() }
    onSeenChanged: if (!seen) up = false

    component Tile: Rectangle
    {
        id: tile
        property string word: ""
        property string line: ""
        property color back: "#2B2B33"
        signal tapped()
        radius: card.page.tileR
        color: fin.down ? Qt.lighter(back, 1.35) : back
        Column
        {
            anchors.centerIn: parent
            spacing: Math.round(6 * card.host.ks)
            TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: tile.width - 20; text: tile.word; px: card.page.ts(22); air: 0.06 }
            Text
            {
                visible: tile.line !== ""
                width: tile.width - 28; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; textFormat: Text.PlainText
                text: tile.line; color: "#C9CCD6"; font.pixelSize: card.page.ts(14); font.weight: Font.DemiBold
            }
        }
        TrackControlFingers { id: fin; host: card.host; on: tile.visible && !card.page.midiLearnOn; onReleased: (x, y, inside) => { if (inside) tile.tapped() } }
    }
    component Code: Rectangle
    {
        id: code
        color: "#FFFFFF"
        readonly property int size: card.guest.size || 0
        readonly property string bits: card.guest.bits || ""
        visible: size > 0
        height: width
        Canvas
        {
            anchors.fill: parent
            readonly property string sig: code.bits + width
            onSigChanged: requestPaint()
            onPaint:
            {
                var c = getContext("2d"), n = code.size, q = Math.max(1, Math.floor(width / (n + 6))), o = Math.floor((width - n * q) / 2)
                c.fillStyle = "#FFFFFF"; c.fillRect(0, 0, width, height); c.fillStyle = "#000000"
                for (var i = 0; i < code.bits.length; i++) if (code.bits.charAt(i) === "1") c.fillRect(o + (i % n) * q, o + Math.floor(i / n) * q, q, q)
            }
        }
    }

    // the three to choose from, or the code
    Rectangle
    {
        anchors.fill: parent
        visible: card.shown
        radius: card.page.tileR
        color: "#0D0D11"
        // (what is not a key here is nothing: no finger goes through to the room)
        TrackControlFingers { host: card.host; on: card.shown }
        Column
        {
            id: choice
            visible: card.up && !card.open
            readonly property real gap: Math.round(12 * card.host.ks)
            anchors { fill: parent; margins: gap }
            spacing: gap
            Repeater
            {
                model: [ { w: "PONG", t: qsTr("The ball is a light. Be where it lands. First to three.") },
                         { w: "BOMB", t: qsTr("Throw it to the other one. Do not have it on the drop.") },
                         { w: "DUEL", t: qsTr("All goes dark. The first to tap when the room flashes wins.") } ].filter(m => card.engine.controlGames().indexOf(m.w) >= 0)
                Tile
                {
                    objectName: "controlGame:" + modelData.w
                    width: choice.width; height: Math.floor((choice.height - 2 * choice.gap) / 3)
                    word: modelData.w; line: modelData.t
                    onTapped: { card.engine.controlGameOpen(modelData.w); card.read() }
                }
            }
        }
        Column
        {
            visible: card.open
            anchors.centerIn: parent
            spacing: Math.round(10 * card.host.ks)
            TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: card.width - 24; text: (card.now.name || "") + "  " + qsTr("SCAN TO PLAY"); px: card.page.ts(20); air: 0.05 }
            Code { anchors.horizontalCenter: parent.horizontalCenter; width: Math.round(Math.min(card.width * 0.72, card.height * 0.46)) }
            TrackControlWords { anchors.horizontalCenter: parent.horizontalCenter; room: card.width - 24; text: qsTr("On the same Wi-Fi as this PC"); px: card.page.ts(14); air: 0; color: "#C9CCD6" }
            Repeater
            {
                model: 2
                Row
                {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 10
                    Rectangle { width: 16; height: 16; radius: 8; anchors.verticalCenter: parent.verticalCenter; color: card.hue(index) }
                    TrackControlWords
                    {
                        text: (index ? qsTr("BACK WALL") : qsTr("BY THE DJ")) + ": " + ((index ? card.now.w1 : card.now.w0) === 1 ? qsTr("READY") : qsTr("FREE"))
                        room: card.width - 60; px: card.page.ts(15); air: 0.02; color: (index ? card.now.w1 : card.now.w0) === 1 ? "#FFFFFF" : "#8C8C96"
                    }
                }
            }
            Row
            {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.round(10 * card.host.ks)
                Tile { objectName: "controlGameCancel"; width: Math.round(card.width * 0.38); height: Math.max(56, Math.round(64 * card.host.ks)); word: qsTr("CANCEL"); onTapped: { card.engine.controlGameOpen(""); card.read() } }
                Tile { objectName: "controlGameGo"; width: Math.round(card.width * 0.38); height: Math.max(56, Math.round(64 * card.host.ks)); word: qsTr("START"); back: "#2E6B3A"; onTapped: { card.engine.controlGameGo(); card.read() } }
            }
        }
    }

    // it is played: the score at the back wall, the fuse, and the code while the engine plays one of the ends
    Row
    {
        visible: card.runs
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: Math.round(30 * card.host.ks) }
        spacing: Math.round(14 * card.host.ks)
        TrackControlWords { visible: card.now.name === "PONG"; room: 90; text: "" + (card.now.p0 || 0); px: card.page.ts(34); color: card.hue(0) }
        TrackControlWords
        {
            anchors.verticalCenter: parent.verticalCenter; room: card.width * 0.6
            text: card.now.state === "end" ? (card.now.win ? qsTr("BACK WALL WINS") : qsTr("DJ'S END WINS")) : card.now.name || ""
            px: card.page.ts(17); color: card.now.state === "end" ? card.hue(card.now.win) : "#C9CCD6"
        }
        TrackControlWords { visible: card.now.name === "PONG"; room: 90; text: "" + (card.now.p1 || 0); px: card.page.ts(34); color: card.hue(1) }
    }
    Code
    {
        visible: card.room && size > 0 && card.now.state !== "end"
        width: Math.round(Math.min(card.width * 0.30, 150 * card.host.ks))
        anchors { right: parent.right; top: parent.top; margins: Math.round(8 * card.host.ks) }
    }
}
