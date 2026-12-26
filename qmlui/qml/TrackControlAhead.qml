/*
  Q Light Controller Plus
  TrackControlAhead.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713 (Tobias 12-25 19:45: "goer waveformen lille naar man aabner control", r27/LAYOUT.md section 4): the waveform's card while CONTROL
// stands up over the middle of it. It is not made lower and nothing in it is drawn anew - this lies over it and parts it in three:
// the row of names with the line of now over the whole width, the near wave over RIG, and over LIVE how far it is to the next section,
// with the two after it. The page's own keys (PLAN, WAVE, MIX, SAVED, the thumbs) stay where they are and work.
import QtQuick

Item
{
    id: ahead
    property var page: null                     // TrackView
    property var deck: null                     // TrackWaveCard: the sections, the count, the kinds' colours
    property bool on: false                     // CONTROL is up
    property real rigW: 0
    property real liveW: 0
    property real railH: 0                      // the row of keys at the bottom stays free
    readonly property real gap: page.gapB
    readonly property real top_: deck.liveY + gap                       // where the three cards under the names begin
    readonly property real round_: Math.round(14 * page.ks)
    readonly property color ground: page.color
    visible: on
    opacity: on ? 1 : 0
    Behavior on opacity { enabled: ahead.on && ahead.page.animate === true; NumberAnimation { duration: 150 } }

    // ---- the page shows between them, and their corners are round. A frame round a card: as thick as the gap, its inner edge is the card's
    component Frame: Rectangle
    {
        property rect card: Qt.rect(0, 0, 0, 0)
        x: card.x - ahead.gap; y: card.y - ahead.gap; width: card.width + 2 * ahead.gap; height: card.height + 2 * ahead.gap
        radius: ahead.round_ + ahead.gap; color: "transparent"; border.width: ahead.gap; border.color: ahead.ground
    }
    Rectangle { y: ahead.top_ - ahead.gap; width: parent.width; height: ahead.gap; color: ahead.ground }
    Rectangle { x: ahead.rigW; y: ahead.top_ - ahead.gap; width: parent.width - ahead.rigW - ahead.liveW; height: parent.height - y; color: ahead.ground }
    // ---- over LIVE
    Rectangle
    {
        id: count
        objectName: "controlAhead"
        x: parent.width - ahead.liveW; y: ahead.top_; width: ahead.liveW; height: parent.height - ahead.railH - y
        color: "#111115"
        readonly property real u: ahead.deck.u
        readonly property int m: Math.round(11 * u)
        readonly property real between: Math.max(6, ahead.page.g)
        readonly property real room: height - m
        readonly property int bigH: Math.round((room - between) * 0.58)
        // what comes: the next one, and the two after it. bars from here, as the page counts them
        readonly property var next:
        {
            var d = ahead.deck, l = []
            if (d.beatCount < 1) return l
            var far_ = function(beat) { return Math.max(1, Math.ceil((beat - d.cur) / 4)) }
            for (var i = d.nextI; i >= 0 && i < d.flags.length && l.length < 3; i++) l.push({ kind: d.kindOf(d.flags[i].type), bars: far_(d.flags[i].beat) })
            if (l.length < 3) l.push({ kind: null, bars: far_(d.beatCount + 1) })
            return l
        }
        Rectangle
        {
            id: big
            objectName: "controlAheadNext"
            readonly property var s: count.next[0] || null
            readonly property color ink: s && s.kind ? ahead.deck.cInk : "#E3E5E8"
            visible: s !== null
            x: count.m; y: count.m; width: count.width - 2 * count.m; height: count.bigH
            radius: ahead.page.tileR
            color: s && s.kind ? s.kind.c : ahead.deck.cTile
            readonly property real px: Math.max(15, Math.min(26 * count.u, height * 0.34))
            readonly property real side: (width - bigNum.width) / 2 - 1.1 * px
            Row
            {
                anchors.centerIn: parent
                spacing: Math.round(0.72 * big.px)
                TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: big.width * 0.4; text: big.s ? (big.s.kind ? big.s.kind.name : qsTr("END")) : ""; px: Math.round(big.px); air: 0.03; color: big.ink }
                TrackControlWords { id: bigNum; objectName: "controlAheadBars"; anchors.verticalCenter: parent.verticalCenter; room: big.width * 0.4; text: big.s ? String(big.s.bars) : ""; px: Math.round(Math.min(big.height * 0.62, 88 * count.u)); air: -0.02; color: big.ink }
                TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: big.width * 0.25; text: big.s && big.s.bars === 1 ? qsTr("BAR") : qsTr("BARS"); px: Math.round(big.px); air: 0.03; color: big.ink }
            }
        }
        Repeater
        {
            model: 2
            Rectangle
            {
                id: then
                objectName: "controlAheadThen"
                readonly property var s: count.next[index + 1] || null
                readonly property color ink: s && s.kind ? s.kind.t : "#A9A9B3"
                visible: s !== null
                readonly property bool alone: count.next.length < 3
                width: alone ? count.width - 2 * count.m : Math.round((count.width - 2 * count.m - count.between) / 2); height: count.room - count.between - count.bigH
                x: index === 0 ? count.m : count.width - count.m - width; y: count.m + count.bigH + count.between
                radius: ahead.page.tileR
                color: s && s.kind ? s.kind.tone : ahead.deck.cTile
                readonly property real px: Math.max(13, Math.min(22 * count.u, height * 0.42))
                Row
                {
                    anchors.centerIn: parent
                    spacing: Math.round(0.55 * then.px)
                    TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: then.width * 0.6; text: then.s ? (then.s.kind ? then.s.kind.name : qsTr("END")) : ""; px: Math.round(then.px); air: 0.03; color: then.ink }
                    TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: then.width * 0.3; text: then.s ? String(then.s.bars) : ""; px: Math.round(1.35 * then.px); air: 0; color: then.ink }
                }
            }
        }
    }
    Item
    {
        // (cut off at the bottom: the card's own corners are there)
        anchors.fill: parent
        Frame { card: Qt.rect(0, 0, ahead.width, ahead.top_ - ahead.gap) }
        Frame { card: Qt.rect(0, ahead.top_, ahead.rigW, ahead.height - ahead.top_) }
        Frame { card: Qt.rect(ahead.width - ahead.liveW, ahead.top_, ahead.liveW, ahead.height - ahead.top_) }
    }
}
