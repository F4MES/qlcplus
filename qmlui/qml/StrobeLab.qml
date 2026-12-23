/*
  Q Light Controller Plus
  StrobeLab.qml

  STROBE LAB (runde 436, mockup 10b): the strobes' AUTO programmes one at a
  time, with SHOW OFF - BREAK, GROOVE and DROP as the engine files them. NO
  bans one in the show, GOOD has it drawn more often (RATINGS), SKIP decides
  later. Nothing is deleted. The engine half is track_runtime/strobelab.inc.cpp
  (trackEngine.slab*). Loaded by TrackSetup.qml over the whole Track page, from
  SETUP > LAB. Flat (the r403 tones): no gradients, no glow, no shadows.
  R440_BARS_LAB: the same page is BARS LAB (trackEngine.slabKind 1) - the
  laser bars on their home aim, the laser rules in a box, ORDER (MOST SEEN /
  NOT JUDGED / ALL) and a strip in pages of 48 for the long lists.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

import QtQuick

Rectangle
{
    id: slabRoot
    objectName: "strobeLab"
    color: "#0A0A0D"

    // nothing under the lab takes a finger
    MouseArea { anchors.fill: parent }

    readonly property var eng: trackEngine
    readonly property int tab: eng ? eng.slabTab : 0
    readonly property var counts: eng ? eng.slabTabCounts : [0, 0, 0]
    readonly property color cCard: "#141418"
    readonly property color cBtn: "#202027"
    readonly property color cText: "#E9E9EE"
    readonly property color cMute: "#8C8C96"
    readonly property color cDim: "#5E5E68"
    readonly property color cGreen: "#6ECD82"
    readonly property color cRed: "#E0555A"
    readonly property color cGold: "#E3B44F"
    readonly property color cBlue: "#4FA3E3"
    readonly property real pad: 18
    readonly property var tabNames: [ qsTr("BREAK"), qsTr("GROOVE"), qsTr("DROP") ]
    readonly property bool bars: eng ? eng.slabKind === 1 : false      // R440_BARS_LAB

    function swatch(c)
    {
        switch (c)
        {
        case "white": return "#F2F2F5"
        case "red":   return slabRoot.cRed
        case "blue":  return "#3E6FE8"
        case "green": return slabRoot.cGreen
        }
        return "#B8B8C4"
    }

    component LabTile: Rectangle
    {
        id: tile
        property string text: ""
        property string sub: ""
        property bool on: false
        property color tone: slabRoot.cGreen
        property real fontPx: 15
        property bool bar: false
        signal tapped()
        radius: 10
        color: on ? tone : (tileArea.pressed ? "#2C2C33" : slabRoot.cBtn)
        opacity: enabled ? 1.0 : 0.35
        readonly property color ink: on ? (0.299 * tone.r + 0.587 * tone.g + 0.114 * tone.b > 0.5 ? "#101010" : "#FFFFFF") : "#D6D6DC"
        Column
        {
            anchors.centerIn: parent
            width: parent.width - 12
            spacing: 6
            Text
            {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: tile.text
                color: tile.ink
                font.bold: true; font.pixelSize: tile.fontPx; font.letterSpacing: tile.fontPx * 0.08
            }
            Text
            {
                visible: tile.sub !== ""
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: tile.sub
                color: tile.on ? tile.ink : slabRoot.cMute
                font.pixelSize: 16
            }
        }
        Rectangle
        {
            visible: tile.bar && !tile.on
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            anchors.leftMargin: 14; anchors.rightMargin: 14; anchors.bottomMargin: 7
            height: 5; radius: 2.5; color: tile.tone
        }
        MouseArea { id: tileArea; anchors.fill: parent; onClicked: tile.tapped() }
    }
    component Label: Text
    {
        color: slabRoot.cMute; font.bold: true; font.pixelSize: 15; font.letterSpacing: 1.6
    }
    // TRACK_APP_UI_R700: the top of a lab, as a page of SETTINGS - the way back, the name, and one sentence
    component Head: Item
    {
        id: head
        property string title: ""
        property string what: ""
        property string sub: ""
        property string backName: ""
        property bool canBack: true
        property real taken: 160            // what the tiles at the right edge take
        signal back()
        x: 20; y: 16; width: 2008; height: 64
        LabTile { objectName: head.backName; visible: head.canBack; y: 4; width: 120; height: 56; text: "‹ " + qsTr("LAB"); onTapped: head.back() }
        Text { id: headTitle; x: head.canBack ? 146 : 2; y: 0; text: head.title; color: "#E6E6EA"; font.bold: true; font.pixelSize: 26; font.letterSpacing: 1.7 }
        Text { x: headTitle.x + headTitle.width + 22; anchors.baseline: headTitle.baseline; text: head.what; color: slabRoot.cText; font.pixelSize: 20 }
        Text
        {
            x: headTitle.x; y: 37; width: head.width - x - head.taken; elide: Text.ElideRight
            text: head.sub; color: slabRoot.cMute; font.pixelSize: 17
        }
    }
    component Card: Rectangle
    {
        property string title: ""
        color: slabRoot.cCard; radius: 14
        property string note: ""
        Label { id: cardTitle; x: slabRoot.pad + 2; y: slabRoot.pad - 1; text: parent.title }
        Text
        {
            x: cardTitle.x + cardTitle.width + 16; anchors.baseline: cardTitle.baseline
            width: parent.width - x - slabRoot.pad; elide: Text.ElideRight
            text: parent.note; color: slabRoot.cMute; font.pixelSize: 16
        }
    }

    // the mockup's 2048 x 1152 board, scaled to the page
    Item
    {
        id: board
        width: 2048; height: 1152
        readonly property real ks: Math.min(slabRoot.width / 2048, slabRoot.height / 1152)
        scale: ks
        transformOrigin: Item.TopLeft
        x: Math.round((slabRoot.width - 2048 * ks) / 2)
        y: Math.round((slabRoot.height - 1152 * ks) / 2)

        // ---------------- top bar ----------------
        Head
        {
            title: slabRoot.bars ? "BARS LAB" : "STROBE LAB"
            what: (eng ? eng.slabGroup : "") + "  ·  " + (eng ? eng.slabLampCount : 0)
                  + (slabRoot.bars ? ((eng && eng.slabLampCount === 1) ? " bar" : " bars") : ((eng && eng.slabLampCount === 1) ? " lamp" : " lamps"))
            sub: qsTr("SHOW is OFF and the rig is yours. Everything is saved as you go.")
            backName: "slabBackToLab"
            taken: 720
            onBack: if (eng) eng.slabClose()
            Row
            {
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; spacing: 10
                Repeater
                {
                    model: 3
                    LabTile
                    {
                        objectName: "slabTab:" + index
                        width: 170; height: 56; text: slabRoot.tabNames[index] + "  " + (slabRoot.counts.length > index ? slabRoot.counts[index] : 0)
                        on: slabRoot.tab === index; tone: slabRoot.cBlue; fontPx: 16
                        onTapped: if (eng) eng.slabSetTab(index)
                    }
                }
                Item { width: 18; height: 1 }
                LabTile { objectName: "slabClose"; width: 130; height: 56; text: qsTr("CLOSE"); fontPx: 16; onTapped: if (eng) eng.slabClose() }
            }
        }

        // ---------------- left: what plays now ----------------
        Card
        {
            id: nowCard
            title: qsTr("NOW PLAYING") + "  ·  " + slabRoot.tabNames[slabRoot.tab]
            x: 20; y: 100; width: 1240; height: 640

            Text
            {
                objectName: "slabTitle"
                x: 40; y: text.length > 16 ? 50 : 38; width: 1160
                elide: Text.ElideRight
                text: eng ? (eng.slabCount > 0 ? eng.slabTitle : qsTr("Nothing of this kind")) : ""
                color: slabRoot.cText; font.bold: true
                font.pixelSize: text.length > 16 ? 56 : 72
            }
            Text
            {
                objectName: "slabDetail"
                x: 44; y: 150; width: 1150
                elide: Text.ElideRight
                text: eng ? eng.slabDetail : ""
                color: slabRoot.cMute; font.pixelSize: 20
            }
            Row
            {
                x: 40; y: 190; spacing: 10
                Repeater
                {
                    model: eng ? eng.slabChips : []
                    Rectangle
                    {
                        height: 34; width: chipT.implicitWidth + 28; radius: 17
                        color: modelData === "BANNED" ? "#3A1416" : "#1C1C22"
                        Text
                        {
                            id: chipT; anchors.centerIn: parent; text: modelData
                            color: modelData === "BANNED" ? "#F05050" : slabRoot.cMute
                            font.bold: true; font.pixelSize: 15; font.letterSpacing: 1.2
                        }
                    }
                }
            }

            // the decision - three big tiles
            Row
            {
                x: 40; y: 246; spacing: 16
                enabled: eng ? eng.slabCount > 0 : false
                LabTile
                {
                    objectName: "slabBan"            // R437_BAN: it bans the light
                    width: 330; height: 150; text: "✕  " + qsTr("BAN"); sub: qsTr("out of the show - never drawn")
                    tone: slabRoot.cRed; bar: true; fontPx: 36
                    on: eng ? eng.slabVerdict === -1 : false
                    onTapped: if (eng) eng.slabDecide(-1)
                }
                LabTile
                {
                    objectName: "slabSkip"
                    width: 330; height: 150; text: "→  " + qsTr("SKIP"); sub: qsTr("decide later")
                    tone: slabRoot.cDim; bar: true; fontPx: 36
                    onTapped: if (eng) eng.slabDecide(0)
                }
                LabTile
                {
                    objectName: "slabGood"
                    width: 480; height: 150; text: "✓  " + qsTr("GOOD")
                    sub: slabRoot.bars ? qsTr("kept - drawn more often") : qsTr("a favourite - half the draws")   // R542_GOOD_SUB
                    tone: slabRoot.cGreen; bar: true; fontPx: 40
                    on: eng ? eng.slabVerdict === 1 : false
                    onTapped: if (eng) eng.slabDecide(1)
                }
            }
            Text
            {
                x: 44; y: 410; width: 1150
                wrapMode: Text.WordWrap
                // R542_GOOD_HELP: the strobes' GOOD are favourites (R541_FAV); the bars' GOOD are up-votes as before
                text: slabRoot.bars
                      ? qsTr("BAN takes it out of the show - the engine never draws it. GOOD has it drawn more often (with RATINGS on). The same tile again takes it back. Nothing is deleted from the show file.")
                      : qsTr("BAN takes it out of the show - the engine never draws it. GOOD makes it a favourite: half the strobes' programmes in its kind of section come from your GOOD ones. The same tile again takes it back. Nothing is deleted from the show file.")
                color: slabRoot.cMute; font.pixelSize: 17
            }
            Text
            {
                objectName: "slabMessage"
                x: 44; y: 464; width: 1150
                elide: Text.ElideRight
                visible: text !== ""
                text: eng ? eng.slabMessage : ""
                color: slabRoot.cGold; font.bold: true; font.pixelSize: 17
            }

            // the strip: every programme of the kind, where you are - tap to jump
            // (R440_STRIP_PAGES: more than 100, and it shows the 48 around you)
            Label
            {
                x: 40; y: 521
                text: slabRoot.tabNames[slabRoot.tab] + "  ·  "
                      + (eng && eng.slabCount > 0 ? (eng.slabIndex + 1) : 0) + " " + qsTr("OF") + " " + (eng ? eng.slabCount : 0)
                      + "  ·  ✓ " + (eng ? eng.slabGood : 0) + "   ✕ " + qsTr("BANNED") + " " + (eng ? eng.slabNo : 0)
            }
            // R440_ORDER: MOST SEEN / NOT JUDGED / ALL
            Row
            {
                x: 616; y: 506; spacing: 10
                Label { anchors.verticalCenter: parent.verticalCenter; text: qsTr("ORDER") }
                Repeater
                {
                    model: [ [ qsTr("MOST SEEN"), 1 ], [ qsTr("NOT JUDGED"), 2 ], [ qsTr("ALL"), 0 ] ]
                    LabTile
                    {
                        objectName: "slabOrder:" + modelData[1]
                        width: 160; height: 48; text: modelData[0]; fontPx: 15
                        on: eng ? eng.slabOrder === modelData[1] : modelData[1] === 0; tone: slabRoot.cBlue
                        onTapped: if (eng) eng.slabSetOrder(modelData[1])
                    }
                }
            }
            Item
            {
                id: strip
                objectName: "slabStrip"
                x: 40; y: 568; width: 1160; height: 50
                readonly property var all: eng ? eng.slabStrip : []
                readonly property bool paged: all.length > 100
                readonly property int page: paged && eng ? Math.floor(eng.slabIndex / 48) : 0
                readonly property int from: paged ? page * 48 : 0
                readonly property var marks: paged ? all.slice(from, from + 48) : all
                readonly property int n: marks.length
                readonly property int more: paged ? Math.max(0, all.length - (from + n)) : 0
                readonly property real gap: n > 0 && width / n >= 6 ? 3 : (n > 0 && width / n >= 3 ? 1 : 0)
                readonly property real w: n > 0 ? Math.min(14, (paged ? 860 : width) / n - gap) : 9
                Row
                {
                    spacing: strip.gap
                    Repeater
                    {
                        model: strip.n
                        Rectangle
                        {
                            width: Math.max(1, strip.w); height: 50; radius: strip.w >= 4 ? 2 : 0
                            readonly property int v: strip.marks[index]
                            color: eng && index + strip.from === eng.slabIndex ? "#FFFFFF"
                                 : v === 1 ? slabRoot.cGreen
                                 : v === -1 ? slabRoot.cRed : "#26262E"
                        }
                    }
                }
                MouseArea
                {
                    anchors.fill: parent
                    onClicked: (mouse) => {
                        if (!eng || strip.n === 0) return
                        var i = Math.floor(mouse.x / Math.max(1, strip.w + strip.gap))
                        if (i < strip.n) eng.slabGoto(strip.from + i)
                        else if (strip.more > 0) eng.slabGoto(strip.from + strip.n)     // "+ N more": the next page
                    }
                }
                Text
                {
                    objectName: "slabMore"
                    visible: strip.more > 0 || strip.from > 0
                    x: strip.n * (strip.w + strip.gap) + 18; anchors.verticalCenter: parent.verticalCenter
                    text: (strip.from > 0 ? qsTr("%1 before  ·  ").arg(strip.from) : "") + (strip.more > 0 ? qsTr("+ %1 more  →").arg(strip.more) : "")
                    color: slabRoot.cMute; font.pixelSize: 17
                }
            }
        }

        // ---------------- right: how it plays ----------------
        Card
        {
            id: playCard
            title: qsTr("PLAY")
            x: 1280; y: 100; width: parent.width - 1300; height: 640
            readonly property real inX: 20
            readonly property real inW: width - 40

            Row
            {
                x: playCard.inX; y: 56; spacing: 12
                LabTile { objectName: "slabBack"; width: (playCard.inW - 24) / 3; height: 70; text: "←  " + qsTr("BACK"); fontPx: 18; onTapped: if (eng) eng.slabBack() }
                LabTile
                {
                    objectName: "slabHold"
                    width: (playCard.inW - 24) / 3; height: 70; text: "❚❚  " + qsTr("HOLD"); fontPx: 18
                    on: eng ? eng.slabHold : false; tone: slabRoot.cGold
                    onTapped: if (eng) eng.slabToggleHold()
                }
                LabTile { objectName: "slabNext"; width: (playCard.inW - 24) / 3; height: 70; text: qsTr("NEXT") + "  →"; fontPx: 18; onTapped: if (eng) eng.slabNext() }
            }
            Label { x: playCard.inX + 2; y: 143; text: qsTr("AUTO-PLAY") }
            Row
            {
                x: playCard.inX; y: 172; spacing: 12
                Repeater
                {
                    model: [ qsTr("OFF"), qsTr("2 s"), qsTr("4 s"), qsTr("8 BEATS") ]
                    LabTile
                    {
                        objectName: "slabAuto:" + index
                        width: (playCard.inW - 36) / 4; height: 62; text: modelData; fontPx: 16
                        on: eng ? eng.slabAuto === index : index === 0; tone: slabRoot.cBlue
                        onTapped: if (eng) eng.slabSetAuto(index)
                    }
                }
            }
            Label { x: playCard.inX + 2; y: 253; text: qsTr("SPEED") }
            Row
            {
                x: playCard.inX; y: 282; spacing: 12
                Repeater
                {
                    model: [ qsTr("AS MADE"), "½×", "2×" ]
                    LabTile
                    {
                        objectName: "slabSpeed:" + index
                        width: (playCard.inW - 24) / 3; height: 62; text: modelData; fontPx: 16
                        enabled: index === 0 || (eng ? eng.slabCanSpeed : false)
                        // R437_SPEED_ON: what plays - AS MADE, when it cannot change pace
                        on: eng ? (eng.slabCanSpeed ? eng.slabSpeed === index : index === 0) : index === 0; tone: slabRoot.cBlue
                        onTapped: if (eng) eng.slabSetSpeed(index)
                    }
                }
            }
            Label
            {
                x: playCard.inX + 2; y: 363
                text: (eng && eng.slabOwnColour) ? qsTr("COLOUR  ·  THIS ONE PAINTS ITS OWN") : qsTr("COLOUR")
            }
            Row
            {
                x: playCard.inX; y: 392; spacing: 12
                enabled: eng ? !eng.slabOwnColour : true
                Repeater
                {
                    model: eng ? eng.slabColours : [ "room", "red", "blue", "white" ]
                    LabTile
                    {
                        objectName: "slabColour:" + modelData
                        width: (playCard.inW - 36) / 4; height: 62; text: modelData.toUpperCase(); fontPx: 15
                        tone: slabRoot.swatch(modelData); bar: modelData !== "room"
                        on: eng ? eng.slabColour === modelData : modelData === "room"
                        onTapped: if (eng) eng.slabSetColour(modelData)
                    }
                }
            }
            LabTile
            {
                objectName: "slabTest"
                x: playCard.inX; y: 486; width: (playCard.inW - 12) * 0.55; height: 120
                text: qsTr("TEST: ALL LAMPS ON"); fontPx: 17; tone: slabRoot.cGold
                on: eng ? eng.slabTest : false
                onTapped: if (eng) eng.slabToggleTest()
            }
            Rectangle
            {
                objectName: "slabStop"
                x: playCard.inX + (playCard.inW - 12) * 0.55 + 12; y: 486
                width: (playCard.inW - 12) * 0.45; height: 120; radius: 10
                readonly property bool dark: eng ? eng.slabDark : true
                color: stopArea.pressed ? "#8E2626" : (dark ? slabRoot.cBtn : "#B03030")
                Text
                {
                    anchors.centerIn: parent
                    text: parent.dark ? "▶  " + qsTr("PLAY") : qsTr("STOP")
                    color: "#FFFFFF"; font.bold: true; font.pixelSize: 34; font.letterSpacing: 4
                }
                MouseArea { id: stopArea; anchors.fill: parent; onClicked: if (eng) eng.slabStop() }
            }
        }

        // ---------------- bottom: what the engine does with it ----------------
        Card
        {
            id: factCard
            title: qsTr("WHAT THE ENGINE DOES WITH IT")
            x: 20; y: 760; width: parent.width - 40; height: 330
            // TRACK_APP_UI_R700: rows as in SETTINGS - the section, and what happens there
            Column
            {
                x: 20; y: 52; spacing: 8
                Repeater
                {
                    model: slabRoot.bars
                           ? [ [ qsTr("BREAK"), qsTr("Above 45 % ENERGY one of these may play beside the base light.") ],
                               [ qsTr("GROOVE"), qsTr("From 40 % ENERGY they lead the rhythm, with a new figure every 8 bars.") ],
                               [ qsTr("DROP"), qsTr("At high ENERGY they lead about 95 % of the drops. BAN some here to thin that out.") ] ]
                           : [ [ qsTr("BREAK"), qsTr("When the strobes play in a break, it is one of these 7 times in 10.") ],
                               [ qsTr("GROOVE"), qsTr("Plays in about one groove in three, from 30 % ENERGY.") ],
                               [ qsTr("DROP"), qsTr("Plays in about half the drops, and never with every lamp on full.") ] ]
                    Rectangle
                    {
                        width: slabRoot.bars ? 1220 : factCard.width - 40; height: 66; radius: 10; color: slabRoot.cBtn
                        Text { x: 20; anchors.verticalCenter: parent.verticalCenter; text: modelData[0]; color: slabRoot.cText; font.bold: true; font.pixelSize: 17; font.letterSpacing: 1.2 }
                        Text { x: 160; width: parent.width - 180; elide: Text.ElideRight; anchors.verticalCenter: parent.verticalCenter; text: modelData[1]; color: "#B4B4BE"; font.pixelSize: 18 }
                    }
                }
            }
            Text
            {
                x: 22; y: 288; width: factCard.width - 44
                elide: Text.ElideRight
                visible: !slabRoot.bars
                text: qsTr("The lab never uses the strobes' own strobe effect: the programmes blink with the dimmer, and the shutter stays shut under them.")
                color: slabRoot.cMute; font.pixelSize: 17
            }
            // R440_BARS_LAB: the laser rules, in plain sight
            Rectangle
            {
                objectName: "barsSafety"
                visible: slabRoot.bars
                x: factCard.width - 748; y: 52; width: 728; height: 214; radius: 10
                color: slabRoot.cBtn
                Column
                {
                    x: 20; y: 18; spacing: 14
                    Text { text: qsTr("LASER SAFETY: THE SAME RULES AS IN THE SHOW"); color: slabRoot.cText; font.bold: true; font.pixelSize: 17; font.letterSpacing: 1.2 }
                    Repeater
                    {
                        model: [ qsTr("The bars only move while they are dark, never while lit."),
                                 qsTr("They play on their home aim. No programme here writes pan or tilt."),
                                 qsTr("Their built-in effects stay off."),
                                 qsTr("Never together with the animation laser: the lab lights one type.") ]
                        Text { text: "·  " + modelData; color: "#B4B4BE"; font.pixelSize: 18 }
                    }
                }
            }
        }
    }
}
