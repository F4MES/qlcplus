/*
  Q Light Controller Plus
  TrackControlChips.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713 (Tobias 12-25: "Ser ikke ud som om man kan trykke paa en knap igen for at give looket tilbage", r23/GIVEBACK.md): what of his goes on by
// itself and has no key on the page that is up - his line, a spot, what was begun on the other page - stands as a chip with its
// name and a cross at the back wall's side of the surface, only while it runs. A tap and the room has its look back on the 1; it
// blinks until then, and one more tap is at once. Two or more: ALL as well.
//
// The chips take no finger themselves: the surface under them asks at(), so that a stroke that begins on one is still a stroke.
import QtQuick

Item
{
    id: chips
    property var host: null                     // TrackControlCard
    property var keys: []                       // what has a key of its own on this page
    property bool faint: false                  // a finger is on the drawing: they step back
    property string pressed: ""                 // the one that is under a finger
    readonly property var list:
    {
        var l = [], all = host.going
        for (var i = 0; i < all.length; i++)
            if (keys.indexOf(all[i].what) < 0) l.push(all[i])
        if (l.length > 1) l.push({ what: "ALL", state: 1 })
        return l
    }
    // a chip keeps its place as long as it is there: one that goes does not push the others in under his finger. One row along the back
    // wall from the left, all of one width; what has no room there stands in a second one
    property var places: []
    property var words: []                      // TRACK_APP_HANDS_R714: whose place it is, also when that one has gone: its width stays
    readonly property int count: list.length
    onListChanged:
    {
        var now = list.map(c => c.what), p = places.map(w => now.indexOf(w) >= 0 ? w : "")
        for (var i = 0; i < now.length; i++)
            if (p.indexOf(now[i]) < 0)
            {
                var free = -1
                for (var k = 0; k < p.length && free < 0; k++) if (p[k] === "" && (words[k] === now[i] || wide(words[k]) === wide(now[i]))) free = k
                if (free < 0) p.push(now[i]); else p[free] = now[i]
            }
        while (p.length > 0 && p[p.length - 1] === "") p.pop()
        words = p.map((w, k) => w !== "" ? w : words[k])
        places = p
    }
    function stateOf(what) { for (var i = 0; i < list.length; i++) if (list[i].what === what) return list[i].state; return 0 }
    readonly property real chipH: Math.max(40, Math.round(44 * host.ks))
    readonly property real edge: Math.max(5, Math.round(7 * host.ks))
    readonly property real chipW: Math.ceil(widest.advanceWidth) + Math.round(20 * host.ks) + Math.round(6 * host.ks) + Math.max(11, Math.round(14 * host.ks)) + 4
    // (the words of page 3 are longer; the others share one width)
    readonly property var long_: ({ "TWO FINGERS": m1.advanceWidth, "ROULETTE": m2.advanceWidth, "BOUNCE": m3.advanceWidth, "MIDNIGHT": m4.advanceWidth })     // MIDNIGHT: TRACK_APP_MIDNIGHT_R717
    function wide(word) { var w = long_[word]; return w === undefined ? chipW : Math.max(chipW, Math.ceil(chipW - widest.advanceWidth + w)) }
    component Long: TextMetrics { font.family: sample.font.family; font.weight: sample.font.weight; font.pixelSize: sample.font.pixelSize; font.letterSpacing: sample.font.letterSpacing }
    Long { id: m1; text: "TWO FINGERS" }
    Long { id: m2; text: "ROULETTE" }
    Long { id: m3; text: "BOUNCE" }
    Long { id: m4; text: "MIDNIGHT" }
    // where the index'th stands: one row along the back wall from the left, then the next
    function spot(index)
    {
        var x = edge, y = edge
        for (var i = 0; i <= index && i < words.length; i++)
        {
            var w = wide(words[i])
            if (x > edge && x + w > width - edge) { x = edge; y += chipH + 5 }
            if (i === index) break
            x += w + 5
        }
        return Qt.point(x, y)
    }
    TextMetrics { id: widest; font.family: sample.font.family; font.weight: sample.font.weight; font.pixelSize: sample.font.pixelSize; font.letterSpacing: sample.font.letterSpacing; text: "CROWD" }
    TrackControlWords { id: sample; visible: false; room: 200; text: "CROWD"; px: chips.host.page.ts(13); air: 0.04 }
    /** the word of the chip at this place, "" = none */
    function at(x, y)
    {
        for (var i = 0; i < rep.count; i++)
        {
            var c = rep.itemAt(i)
            if (c && c.what !== "" && x >= c.x - 3 && y >= c.y - 3 && x <= c.x + c.width + 3 && y <= c.y + c.height + 3) return c.what
        }
        return ""
    }
    property int tappedAt: -4
    property string tappedLast: ""
    function tap(what)
    {
        // a bounce would take "on the 1" for "at once"
        if (what === "" || (what === tappedLast && host.page.bounced(tappedAt))) return
        host.engine.controlEnd(what)
        tappedLast = what
        tappedAt = host.page.tapTaken()
    }
    Repeater
    {
        id: rep
        model: chips.places.length
        Rectangle
        {
            readonly property string what: chips.places[index] || ""
            readonly property bool all: what === "ALL"
            readonly property bool lit: chips.stateOf(what) !== 2 || chips.host.half
            readonly property color ink: all ? "#FFFFFF" : lit ? chips.host.page.cGoldInk : "#F6D98A"
            objectName: "controlChip:" + what
            visible: what !== ""
            readonly property point spot: chips.spot(index)
            width: chips.wide(what); height: chips.chipH
            x: spot.x; y: spot.y
            radius: chips.host.page.tileR
            readonly property color base: all ? chips.host.page.cPick : lit ? chips.host.page.cGold : "#4E4229"
            color: chips.pressed === what && what !== "" ? Qt.lighter(base, 1.25) : base
            opacity: chips.faint && chips.pressed === "" ? 0.35 : 1
            Row
            {
                id: inside
                anchors.centerIn: parent
                spacing: Math.round(6 * chips.host.ks)
                TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: 120; text: parent.parent.what; px: chips.host.page.ts(13); air: 0.04; color: parent.parent.ink }
                TrackControlDrawing { anchors.verticalCenter: parent.verticalCenter; width: Math.max(11, Math.round(14 * chips.host.ks)); kind: "cross"; pen: 3.4; ink: parent.parent.ink }
            }
        }
    }
}
