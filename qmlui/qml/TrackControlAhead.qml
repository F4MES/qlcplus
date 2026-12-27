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
// the row of names with the line of now over the whole width, the near wave over RIG, and over LIVE how far it is to the next section
// and the room's colours (TRACK_APP_COLOURS_R727). The page's own keys (PLAN, WAVE, MIX, SAVED, the thumbs) stay where they are and work.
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
    property var engine: null                   // TRACK_APP_COLOURS_R727: the palette
    property var host: null                     // ... TrackControlCard: the beat, and the room a colour is let go over
    property Component autoTile: null           // ... LOOK's own two kinds of tile
    property Component colourTile: null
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
    // (the bar's words: twice, in light under what is full and in its ink on it)
    component Says: Row
    {
        property color ink: "#FFFFFF"
        x: Math.round(0.32 * bar.height); height: bar.height
        spacing: Math.round(0.22 * bar.height)
        TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: bar.width * 0.6; text: bar.kind ? bar.kind.name : qsTr("END"); px: Math.round(0.37 * bar.height); air: 0.03; color: parent.ink }
        TrackControlWords { anchors.verticalCenter: parent.verticalCenter; room: bar.width * 0.25; text: String(bar.d.nextBars); px: Math.round(0.56 * bar.height); air: -0.01; color: parent.ink }
    }
    // ---- over LIVE
    // TRACK_APP_COLOURS_R727 (Tobias 12-27: "fjerne det, og tilfoeje rummets farver der, ligesom det er paa forsiden ... Derudover skal der bare vaere en
    // lille counter"): the three countdowns are gone. On top one bar that runs full to the next section, under it LOOK's own COLOUR tiles, four in a row
    Rectangle
    {
        id: count
        objectName: "controlAhead"
        x: parent.width - ahead.liveW; y: ahead.top_; width: ahead.liveW; height: parent.height - ahead.railH - y
        color: "#111115"
        enabled: ahead.on && ahead.page.setupOpen !== true && ahead.page.helpOpen !== true
        readonly property real u: ahead.deck.u
        readonly property int m: Math.round(11 * u)
        readonly property int between: Math.max(5, Math.round(ahead.page.g * 0.9))
        readonly property int barH: Math.max(34, Math.round((height - m) * 0.2))

        // ================ the next section and the bars to it, as the page counts them. Empty where it changed last, full where it changes next
        Rectangle
        {
            id: bar
            objectName: "controlAheadNext"
            readonly property var d: ahead.deck
            readonly property bool has: d.beatCount > 0
            readonly property var kind: d.nextI >= 0 ? d.kindOf(d.nextType) : null           // null: nothing more comes, it is the track's end
            readonly property int to: d.nextI >= 0 ? d.nextBeat : d.beatCount + 1
            // (a flag of the same kind is no change: the deck says the same of the next one)
            readonly property int from:
            {
                var i = d.hereI, l = d.flags
                while (i > 0 && l[i - 1].type === l[i].type) i--
                return i >= 0 && l[i] !== undefined ? l[i].beat : 1
            }
            readonly property color full: kind ? kind.c : "#A9A9B3"
            x: count.m; y: count.m; width: count.width - 2 * count.m; height: count.barH
            radius: ahead.page.tileR
            color: !has ? d.cWell : kind ? kind.tone : "#3A3A43"
            function part(beat) { return Math.max(0, Math.min(1, (beat - from) / Math.max(1, to - from))) }
            // on every beat it is where that beat is, and runs evenly to the next one
            property real at: 0
            readonly property string stands: d.cur + "|" + from + "|" + to + "|" + d.playing + "|" + ahead.on
            onStandsChanged: Qt.callLater(go)
            Component.onCompleted: go()
            function go()
            {
                run.stop()
                at = part(d.cur)
                if (!ahead.on || !d.playing || !d.animate || !has) return
                run.from = at; run.to = part(d.cur + 1); run.duration = ahead.host ? ahead.host.beatMs : 480
                run.start()
            }
            NumberAnimation { id: run; target: bar; property: "at" }

            Says { visible: bar.has; ink: bar.kind ? bar.kind.t : "#C9C9D1" }
            // what is full, and the same words on it in its ink
            Item
            {
                objectName: "controlAheadFull"
                visible: bar.has
                width: Math.round(bar.at * bar.width); height: bar.height
                clip: true
                Rectangle
                {
                    width: bar.width; height: bar.height; radius: bar.radius; color: bar.full
                    Says { ink: ahead.deck.cInk }
                }
            }
        }

        // ================ AUTO and the room's colours: LOOK's own tiles (TrackView gives them), so they are what they are there. A tap is a tap there;
        // carried out of its tile a colour hangs under the finger, and let go over the room it runs out from there (controlPour), whatever page is up
        Item
        {
            id: tiles
            objectName: "controlColours"
            x: count.m; y: bar.y + bar.height + count.between
            width: bar.width; height: count.height - y
            readonly property var colours: ahead.engine && ahead.engine.palette ? ahead.engine.palette : []
            // four in a row and as many rows as that takes (eight colours or more on a small screen: not under 34 px, or their names are cut); AUTO is so
            // much wider that every row is full
            readonly property int cells: colours.length + 1
            readonly property int rows: Math.max(1, Math.min(Math.ceil(cells / 4), Math.floor((height + count.between) / (34 + count.between))))
            readonly property int columns: Math.ceil(cells / rows)
            readonly property int autoCells: 1 + rows * columns - cells
            readonly property real cw: (width + ahead.page.cg) / columns
            readonly property real ch: (height + count.between) / rows
            function place(i, n)
            {
                var c = i % columns, r = Math.floor(i / columns), a = Math.round(c * cw), b = Math.round(r * ch)
                return Qt.rect(a, b, Math.round((c + n) * cw - ahead.page.cg) - a, Math.round((r + 1) * ch - count.between) - b)
            }
            Loader
            {
                readonly property rect at: tiles.place(0, tiles.autoCells)
                x: at.x; y: at.y; width: at.width; height: at.height
                sourceComponent: ahead.autoTile
            }
            Repeater
            {
                model: tiles.colours
                Loader
                {
                    id: slot
                    readonly property string key: modelData || ""
                    readonly property rect at: tiles.place(tiles.autoCells + index, 1)
                    x: at.x; y: at.y; width: at.width; height: at.height
                    sourceComponent: ahead.colourTile
                    onLoaded: { item.key = slot.key; item.cells = Qt.binding(() => tiles.columns > 4 ? 8 : 7) }          // (as wide as with seven, or eight, in LOOK's row)

                    // ---- carried
                    property bool above: false              // it hangs over the room
                    readonly property bool out: item !== null && item.carried && item.input.down
                    onAboveChanged: if (ahead.host) ahead.host.inkOver += above ? 1 : -1
                    Component.onDestruction: if (above && ahead.host) ahead.host.inkOver--
                    function carry(x, y)
                    {
                        if (!item.carried && item.input.inside(x, y)) return
                        item.carried = true
                        var p = item.mapToItem(ahead.page, x, y)
                        drop.cx = p.x; drop.cy = p.y
                        above = ahead.host.inkAt(ahead.page, p.x, p.y) !== null
                    }
                    function leave() { above = false; if (item) item.gone = true }
                    Connections
                    {
                        target: slot.item ? slot.item.input : null
                        function onPressedAt(x, y) { slot.item.carried = false; slot.item.gone = false }
                        function onMovedTo(x, y) { if (!slot.item.gone) slot.carry(x, y) }
                        function onReleasedAt(x, y, inside)
                        {
                            if (slot.item.gone) return
                            // (the place it hung at last: the tile has its full size again by now, and what is told in its pixels is some way off)
                            if (!slot.item.carried) slot.carry(x, y)
                            var there = slot.item.carried ? ahead.host.inkAt(ahead.page, drop.cx, drop.cy) : null
                            slot.leave()
                            if (there !== null) ahead.engine.controlPour(slot.key, there.x, there.y)
                        }
                        function onCanceled() { slot.leave() }
                    }
                    // (a list or a warning over the page, LEARN, the window in the back: what he holds is put down)
                    Connections { target: ahead.host; function onCut() { if (!ahead.host.stops) slot.leave() } }
                    Rectangle
                    {
                        id: drop
                        objectName: "controlDrop:" + slot.key
                        property real cx: 0
                        property real cy: 0
                        visible: slot.out && !slot.item.gone
                        parent: ahead.page; z: 62                  // over the waveform's card and CONTROL's, under what opens over the page
                        width: Math.round((slot.above ? 74 : 58) * Math.max(0.8, ahead.page.ks)); height: width; radius: width / 2
                        x: cx - width / 2; y: cy - height / 2
                        color: ahead.page.swatch(slot.key)
                        border.width: slot.above ? 4 : 2; border.color: slot.above ? "#FFFFFF" : "#07070A"
                    }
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
