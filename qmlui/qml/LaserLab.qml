/*
  Q Light Controller Plus
  LaserLab.qml

  LASER LAB (runde 410): the animation laser's looks, one at a time, with SHOW
  OFF. ATLAS walks the laser's channels in steps, VARIANTS tries ways of moving
  each kept look, APPROVED lists what is kept. Every kept look becomes AUTO
  programmes of the show. The engine half is track_runtime/tracklab.inc.cpp
  (trackEngine.lab*). Loaded by TrackSetup.qml over the whole Track page.
  Flat (the r403 tones): no gradients, no glow, no shadows.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

import QtQuick

Rectangle
{
    id: labRoot
    objectName: "laserLab"
    color: "#0A0A0D"

    // nothing under the lab takes a finger
    MouseArea { anchors.fill: parent }

    readonly property var eng: trackEngine
    readonly property int pass: eng ? eng.labPass : 0
    readonly property bool kept: eng ? eng.labTagTitle !== "" : false
    // UI7: explain the actual selection and dark state; never start output here.
    readonly property bool hasLook: eng ? eng.labCount > 0 : false
    readonly property bool outputDark: eng ? eng.labDark : true
    readonly property string emptyTitle: pass === 2 ? qsTr("NO APPROVED LOOKS")
                                         : pass === 1 ? qsTr("NO LOOKS TO VARY") : qsTr("NO ATLAS LOOKS")
    readonly property string emptyDetail: pass === 2 ? qsTr("Keep a look in ATLAS first, then return to APPROVED.")
                                          : pass === 1 ? qsTr("Keep a look in ATLAS first, then return to VARIANTS.")
                                          : qsTr("The atlas is empty. Close LAB and reopen it; check the show if it stays empty.")
    readonly property color cCard: "#141418"
    readonly property color cBtn: "#202027"
    readonly property color cText: "#E9E9EE"
    readonly property color cMute: "#8C8C96"
    readonly property color cDim: "#5E5E68"
    readonly property color cGreen: "#6ECD82"
    readonly property color cRed: "#E0555A"
    readonly property color cGold: "#E3B44F"
    readonly property color cBlue: "#4FA3E3"
    readonly property color cCyan: "#3CC8D8"
    readonly property real pad: 18
    // TRACK_APP_LABTOP_R559: the ON TOP card (rotation, height) - the TRACK app's engine only
    readonly property bool appTop: typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true
                                   && !!eng && eng.labCanRotate !== undefined

    function swatch(c)
    {
        switch (c)
        {
        case "white":   return "#F2F2F5"
        case "red":     return labRoot.cRed
        case "blue":    return "#3E6FE8"
        case "cyan":    return labRoot.cCyan
        case "green":   return "#30C050"
        case "magenta": return "#D040C0"
        case "yellow":  return "#E0D030"
        case "orange":  return "#E08030"
        }
        return labRoot.cDim
    }
    function has(list, v) { return list ? list.indexOf(v) >= 0 : false }

    component LabTile: Rectangle
    {
        id: tile
        property string text: ""
        property bool on: false
        property color tone: labRoot.cGreen
        property real fontPx: 15
        property bool bar: false
        signal tapped()
        radius: 10
        color: on ? tone : (tileArea.pressed ? "#2C2C33" : labRoot.cBtn)
        opacity: enabled ? 1.0 : 0.35
        Text
        {
            anchors.centerIn: parent
            width: parent.width - 12
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: tile.text
            color: tile.on ? (0.299 * tile.tone.r + 0.587 * tile.tone.g + 0.114 * tile.tone.b > 0.5 ? "#101010" : "#FFFFFF") : "#D6D6DC"
            font.bold: true; font.pixelSize: tile.fontPx; font.letterSpacing: tile.fontPx * 0.08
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
        color: labRoot.cMute; font.bold: true; font.pixelSize: 15; font.letterSpacing: 1.6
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
        Text { x: headTitle.x + headTitle.width + 22; anchors.baseline: headTitle.baseline; text: head.what; color: labRoot.cText; font.pixelSize: 20 }
        Text
        {
            x: headTitle.x; y: 37; width: head.width - x - head.taken; elide: Text.ElideRight
            text: head.sub; color: labRoot.cMute; font.pixelSize: 17
        }
    }
    component Card: Rectangle
    {
        property string title: ""
        color: labRoot.cCard; radius: 14
        property string note: ""
        Label { id: cardTitle; x: labRoot.pad + 2; y: labRoot.pad - 1; text: parent.title }
        Text
        {
            x: cardTitle.x + cardTitle.width + 16; anchors.baseline: cardTitle.baseline
            width: parent.width - x - labRoot.pad; elide: Text.ElideRight
            text: parent.note; color: labRoot.cMute; font.pixelSize: 16
        }
    }

    // the mockup's 2048 x 1152 board, scaled to the page
    Item
    {
        id: board
        width: 2048; height: 1152      // TRACK_APP_LABS_R560: ON TOP fits in the board as it was
        readonly property real ks: Math.min(labRoot.width / 2048, labRoot.height / height)
        scale: ks
        transformOrigin: Item.TopLeft
        x: Math.round((labRoot.width - 2048 * ks) / 2)
        y: Math.round((labRoot.height - height * ks) / 2)

        // ---------------- top bar ----------------
        Head
        {
            title: "LASER LAB"
            what: (eng ? eng.labGroup : "") + "  ·  " + (eng ? eng.labLampCount : 0) + ((eng && eng.labLampCount === 1) ? " lamp" : " lamps")
            sub: qsTr("SHOW is OFF and the rig is yours. Everything is saved as you go.")
            backName: "labBackToLab"
            canBack: labRoot.appTop         // TRACK_APP_LABS_R560: back to the lab menu, as STROBE / BARS LAB
            taken: 700
            onBack: if (eng) eng.labClose()
            Row
            {
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; spacing: 10
                Repeater
                {
                    model: [ qsTr("ATLAS"), qsTr("VARIANTS"), qsTr("APPROVED") + "  " + (eng ? eng.labApprovedCount : 0) ]
                    LabTile
                    {
                        objectName: "labPass:" + index
                        width: index === 2 ? 190 : 150; height: 56; text: modelData
                        on: labRoot.pass === index; tone: labRoot.cBlue; fontPx: 16
                        onTapped: if (eng) eng.labSetPass(index)
                    }
                }
                Item { width: 18; height: 1 }
                LabTile { objectName: "labClose"; width: 130; height: 56; text: qsTr("CLOSE"); fontPx: 16; onTapped: if (eng) eng.labClose() }
            }
        }

        // ---------------- left: what plays now ----------------
        Card
        {
            id: nowCard
            title: [qsTr("NOW PLAYING  ·  ATLAS"), qsTr("NOW PLAYING  ·  VARIANTS"), qsTr("NOW PLAYING  ·  APPROVED")][labRoot.pass]
            x: 20; y: 100; width: 1240; height: labRoot.appTop ? 620 : 640

            Text
            {
                objectName: "labTitle"
                x: 40; y: 60; width: 1160
                elide: Text.ElideRight
                text: !labRoot.hasLook ? labRoot.emptyTitle
                      : labRoot.outputDark ? qsTr("OUTPUT DARK") : eng.labTitle
                color: labRoot.cText; font.bold: true
                font.pixelSize: text.length > 14 ? 52 : 84
            }
            Text
            {
                objectName: "labDetail"
                x: 44; y: 168; width: 1150
                elide: Text.ElideRight
                text: !labRoot.hasLook ? labRoot.emptyDetail
                      : labRoot.outputDark ? qsTr("A look is selected, but DARK is on. Tap PLAY to preview it.") : eng.labDetail
                color: labRoot.cMute; font.pixelSize: 20
            }
            Row
            {
                x: 40; y: 212; spacing: 10
                Repeater
                {
                    model: eng ? eng.labLocked : []
                    Rectangle
                    {
                        height: 34; width: chipT.implicitWidth + 28; radius: 17; color: "#1C1C22"
                        Text { id: chipT; anchors.centerIn: parent; text: modelData; color: labRoot.cMute; font.bold: true; font.pixelSize: 15; font.letterSpacing: 1.2 }
                    }
                }
            }

            // the decision - three big tiles
            Row
            {
                x: 40; y: 300; spacing: 16
                enabled: eng ? eng.labCount > 0 : false
                LabTile
                {
                    objectName: "labNo"
                    width: 330; height: 150; text: "✕  " + qsTr("NO"); tone: labRoot.cRed; bar: true; fontPx: 34
                    on: eng ? eng.labVerdict === -1 : false
                    onTapped: if (eng) eng.labDecide(-1)
                }
                LabTile
                {
                    objectName: "labSame"
                    width: 330; height: 150; tone: labRoot.cDim; bar: true; fontPx: 28
                    text: labRoot.pass === 0 ? "=  " + qsTr("SAME AS LAST") : "½×  " + qsTr("TRY SLOWER")
                    on: eng ? (labRoot.pass === 0 ? eng.labVerdict === 2 : eng.labSlower) : false
                    onTapped: if (eng) { if (labRoot.pass === 0) eng.labDecide(2); else eng.labToggleSlower() }
                }
                LabTile
                {
                    objectName: "labGood"
                    width: 480; height: 150; text: "✓  " + qsTr("GOOD"); tone: labRoot.cGreen; bar: true; fontPx: 40
                    on: eng ? eng.labVerdict === 1 : false
                    onTapped: if (eng) eng.labDecide(1)
                }
            }
            Text
            {
                x: 44; y: 461; width: 1150
                wrapMode: Text.WordWrap
                text: labRoot.pass === 0
                      ? qsTr("SAME AS LAST: this is still the pattern before it. That is how the atlas learns where one pattern ends and the next begins.")
                      : (labRoot.pass === 1
                         ? qsTr("Every variant you keep becomes an AUTO programme of its own for the Track page. TRY SLOWER plays it again at half pace.")
                         : qsTr("What you keep plays on the Track page, in the room's colour. NO takes it out again."))
                color: labRoot.cMute; font.pixelSize: 17
            }
            Text
            {
                objectName: "labMessage"
                x: 44; y: 487; width: 1150
                elide: Text.ElideRight
                visible: text !== ""
                // Real warnings (for example TOO LOW) take priority over the hint.
                text: eng && eng.labMessage !== "" ? eng.labMessage + (labRoot.hasLook && labRoot.outputDark ? " · " + eng.labTitle : "")
                      : !labRoot.hasLook ? qsTr("OUTPUT DARK · No look is selected.")
                      : labRoot.outputDark ? eng.labTitle + " · " + eng.labDetail : ""
                color: labRoot.cGold; font.bold: true; font.pixelSize: 17
            }

            // the strip: every candidate, where you are - tap to jump
            Label
            {
                x: 40; y: 522
                text: [qsTr("ATLAS"), qsTr("VARIANTS"), qsTr("APPROVED")][labRoot.pass] + "  ·  "
                      + (eng && eng.labCount > 0 ? (eng.labIndex + 1) : 0) + " " + qsTr("OF") + " " + (eng ? eng.labCount : 0)
                      + "  ·  ✓ " + (eng ? eng.labGood : 0) + "   ✕ " + (eng ? eng.labNo : 0)
                      + (labRoot.pass === 0 ? "   = " + (eng ? eng.labSame : 0) : "")
            }
            Item
            {
                id: strip
                objectName: "labStrip"
                x: 40; y: 550; width: 1160; height: 46
                readonly property var marks: eng ? eng.labStrip : []
                readonly property int n: marks.length
                readonly property real gap: n > 0 && width / n >= 6 ? 3 : (n > 0 && width / n >= 3 ? 1 : 0)
                readonly property real w: n > 0 ? Math.min(9, width / n - gap) : 9
                Row
                {
                    spacing: strip.gap
                    Repeater
                    {
                        model: strip.n
                        Rectangle
                        {
                            width: Math.max(1, strip.w); height: 46; radius: strip.w >= 4 ? 2 : 0
                            readonly property int v: strip.marks[index]
                            color: eng && index === eng.labIndex ? "#FFFFFF"
                                 : v === 1 ? labRoot.cGreen
                                 : v === -1 ? labRoot.cRed
                                 : v === 2 ? labRoot.cDim : "#26262E"
                        }
                    }
                }
                MouseArea
                {
                    anchors.fill: parent
                    onClicked: (mouse) => {
                        if (!eng || strip.n === 0) return
                        eng.labGoto(Math.floor(mouse.x / Math.max(1, strip.w + strip.gap)))
                    }
                }
            }
        }

        // ---------------- right: how it plays ----------------
        Card
        {
            id: playCard
            title: qsTr("PLAY")
            x: 1280; y: 100; width: parent.width - 1300; height: labRoot.appTop ? 620 : 640
            readonly property real inX: 20
            readonly property real inW: width - 40

            Row
            {
                x: playCard.inX; y: 56; spacing: 12
                enabled: labRoot.hasLook
                LabTile { objectName: "labBack"; width: (playCard.inW - 24) / 3; height: 70; text: "←  " + qsTr("BACK"); fontPx: 18; onTapped: if (eng) eng.labBack() }
                LabTile
                {
                    objectName: "labHold"
                    width: (playCard.inW - 24) / 3; height: 70; text: "❚❚  " + qsTr("HOLD"); fontPx: 18
                    on: eng ? eng.labHold : false; tone: labRoot.cGold
                    onTapped: if (eng) eng.labToggleHold()
                }
                LabTile { objectName: "labNext"; width: (playCard.inW - 24) / 3; height: 70; text: qsTr("NEXT") + "  →"; fontPx: 18; onTapped: if (eng) eng.labNext() }
            }
            Label { x: playCard.inX + 2; y: 143; text: qsTr("AUTO-PLAY") }
            Row
            {
                x: playCard.inX; y: 172; spacing: 12
                enabled: labRoot.hasLook
                Repeater
                {
                    model: [ qsTr("OFF"), qsTr("2 s"), qsTr("4 s"), qsTr("8 BEATS") ]
                    LabTile
                    {
                        objectName: "labAuto:" + index
                        width: (playCard.inW - 36) / 4; height: 62; text: modelData; fontPx: 16
                        on: eng ? eng.labAuto === index : index === 0; tone: labRoot.cBlue
                        onTapped: if (eng) eng.labSetAuto(index)
                    }
                }
            }
            Label { x: playCard.inX + 2; y: 253; text: qsTr("TRY IN COLOUR") }
            Row
            {
                id: colourRow
                enabled: labRoot.hasLook
                x: playCard.inX; y: 282; spacing: 12
                readonly property var colours: eng ? eng.labColours : []
                Repeater
                {
                    model: colourRow.colours
                    LabTile
                    {
                        objectName: "labColour:" + modelData
                        width: (playCard.inW - 12 * (colourRow.colours.length - 1)) / Math.max(1, colourRow.colours.length); height: 62
                        text: modelData.toUpperCase(); tone: labRoot.swatch(modelData); bar: true
                        fontPx: colourRow.colours.length > 4 ? 14 : 15
                        on: eng ? eng.labColour === modelData : false
                        onTapped: if (eng) eng.labSetColour(modelData)
                    }
                }
            }
            Label { x: playCard.inX + 2; y: 363; text: qsTr("LAMPS") }
            Row
            {
                x: playCard.inX; y: 392; spacing: 12
                enabled: labRoot.hasLook
                Repeater
                {
                    model: [ qsTr("BOTH"), qsTr("LEFT"), qsTr("RIGHT") ]
                    LabTile
                    {
                        objectName: "labLamps:" + index
                        width: (playCard.inW - 24) / 3; height: 62; text: modelData; fontPx: 15
                        enabled: index === 0 || (eng ? eng.labLampCount >= 2 : false)
                        on: eng ? eng.labLamps === index : index === 0; tone: labRoot.cBlue
                        onTapped: if (eng) eng.labSetLamps(index)
                    }
                }
            }
            // the two safety tiles
            LabTile
            {
                objectName: "labBan"
                enabled: labRoot.hasLook
                x: playCard.inX; y: 486; width: (playCard.inW - 12) * 0.55; height: 120
                text: "⚠  " + qsTr("TOO LOW / AUDIENCE"); tone: "#C9782C"; bar: true; fontPx: 17
                onTapped: if (eng) eng.labBan()
            }
            Rectangle
            {
                objectName: "labStop"
                // STOP stays reachable even if the current list becomes empty.
                enabled: labRoot.hasLook || !labRoot.outputDark
                opacity: enabled ? 1.0 : 0.35
                x: playCard.inX + (playCard.inW - 12) * 0.55 + 12; y: 486
                width: (playCard.inW - 12) * 0.45; height: 120; radius: 10
                readonly property bool dark: eng ? eng.labDark : false
                color: stopArea.pressed ? "#8E2626" : (dark ? labRoot.cBtn : "#B03030")
                Text
                {
                    anchors.centerIn: parent
                    text: parent.dark ? "▶  " + qsTr("PLAY") : qsTr("STOP")
                    color: "#FFFFFF"; font.bold: true; font.pixelSize: 34; font.letterSpacing: 4
                }
                MouseArea { id: stopArea; anchors.fill: parent; onClicked: if (eng) eng.labStop() }
            }
        }


        // ---------------- TRACK_APP_LABTOP_R559: on top of the look ----------------
        // Tobias 11-05: "ligge en rotation (samt fart paa rotation) oven paa et program, samt at vi kan vaelge
        // hoejden op/ned paa programmet. Du bestemmer hvordan det skal laves UI maessigt." TRACK app only
        Card
        {
            id: topCard
            objectName: "labTop"
            visible: labRoot.appTop
            title: qsTr("ON TOP")
            note: labRoot.kept ? qsTr("Kept with %1. A change is saved at once.").arg(eng.labTagTitle)
                               : qsTr("ROTATION turns the picture, HEIGHT moves it 16 a tap. You see it at once; ✓ GOOD keeps it with the look.")
            x: 20; y: 736; width: parent.width - 40; height: 120
            readonly property real cX: 180
            readonly property int rot: eng && labRoot.appTop ? eng.labRot : 0
            readonly property int speed: eng && labRoot.appTop ? eng.labRotSpeed : 4
            readonly property int height_: eng && labRoot.appTop ? eng.labHeight : -1
            readonly property int home: eng && labRoot.appTop ? eng.labHome : -1

            Item
            {
                anchors.fill: parent
                enabled: labRoot.hasLook        // TRACK_APP_UI_R700: the tiles dim themselves (dimmed three times over, the chosen one was gone)

                Label { x: 32; y: 70; text: qsTr("ROTATION") }
                Row
                {
                    x: topCard.cX; y: 48; spacing: 12
                    enabled: eng && labRoot.appTop ? eng.labCanRotate : false
                    LabTile
                    {
                        objectName: "labRot:off"
                        width: 150; height: 58; text: qsTr("OFF"); tone: labRoot.cBlue; fontPx: 15
                        on: topCard.rot === 0
                        onTapped: if (eng) eng.labSetRotation(0)
                    }
                    LabTile
                    {
                        objectName: "labRot:left"
                        width: 180; height: 58; text: "⟲  " + qsTr("LEFT"); tone: labRoot.cCyan; fontPx: 15
                        on: topCard.rot < 0
                        onTapped: if (eng) eng.labSetRotation(-1)
                    }
                    LabTile
                    {
                        objectName: "labRot:right"
                        width: 180; height: 58; text: qsTr("RIGHT") + "  ⟳"; tone: labRoot.cCyan; fontPx: 15
                        on: topCard.rot > 0
                        onTapped: if (eng) eng.labSetRotation(1)
                    }
                    Item { width: 24; height: 1 }
                    Label { anchors.verticalCenter: parent.verticalCenter; text: qsTr("SPEED") }
                    LabTile
                    {
                        objectName: "labSpeed:down"
                        width: 70; height: 58; text: "−"; fontPx: 26
                        enabled: topCard.speed > 1
                        onTapped: if (eng) eng.labRotationSpeed(-1)
                    }
                    Rectangle
                    {
                        width: 120; height: 58; radius: 10; color: "#0A0A0D"; opacity: enabled ? 1.0 : 0.35
                        Text
                        {
                            objectName: "labSpeedText"
                            anchors.centerIn: parent
                            text: topCard.speed + " / 8"
                            color: topCard.rot !== 0 ? labRoot.cCyan : labRoot.cMute; font.bold: true; font.pixelSize: 22
                        }
                    }
                    LabTile
                    {
                        objectName: "labSpeed:up"
                        width: 70; height: 58; text: "+"; fontPx: 26
                        enabled: topCard.speed < 8
                        onTapped: if (eng) eng.labRotationSpeed(1)
                    }
                }

                Label { x: 1190; y: 70; text: qsTr("HEIGHT") }
                Row
                {
                    x: 1300; y: 48; spacing: 12
                    enabled: topCard.home >= 0
                    LabTile
                    {
                        objectName: "labHeight:down"
                        width: 130; height: 58; text: "− 16"; fontPx: 18
                        enabled: topCard.height_ - 16 >= 0
                        onTapped: if (eng) eng.labHeightStep(-1)
                    }
                    Rectangle
                    {
                        width: 230; height: 58; radius: 10; color: "#0A0A0D"; opacity: enabled ? 1.0 : 0.35
                        Text
                        {
                            objectName: "labHeightText"
                            anchors.centerIn: parent
                            text: topCard.home < 0 ? "–" : topCard.height_ === topCard.home ? topCard.height_ + "  ·  " + qsTr("HOME")
                                  : topCard.height_ + "  (" + (topCard.height_ > topCard.home ? "+" : "−") + Math.abs(topCard.height_ - topCard.home) + ")"
                            color: topCard.height_ === topCard.home ? labRoot.cMute : labRoot.cGold; font.bold: true; font.pixelSize: 22
                        }
                    }
                    LabTile
                    {
                        objectName: "labHeight:up"
                        width: 130; height: 58; text: "+ 16"; fontPx: 18
                        enabled: topCard.height_ + 16 <= 255
                        onTapped: if (eng) eng.labHeightStep(1)
                    }
                    LabTile
                    {
                        objectName: "labHeight:home"
                        width: 130; height: 58; text: qsTr("HOME"); fontPx: 15; tone: labRoot.cGold
                        enabled: topCard.height_ !== topCard.home
                        onTapped: if (eng) eng.labHeightHome()
                    }
                }
                Text
                {
                    visible: false               // TRACK_APP_LABS_R560: said in the title
                    x: 32; y: 122; width: topCard.width - 64
                    elide: Text.ElideRight
                    text: qsTr("ROTATION turns the picture about its centre over what the look does itself. HEIGHT moves it 16 a tap from your own height - watch it: TOO LOW / AUDIENCE darkens at once.")
                    color: labRoot.cDim; font.pixelSize: 15
                }
            }
        }

        // ---------------- bottom: where it belongs ----------------
        Card
        {
            id: tagCard
            objectName: "labTags"
            title: qsTr("WHERE IT BELONGS")
            note: labRoot.kept ? qsTr("For %1.").arg(eng.labTagTitle) : qsTr("Keep a look first: tap ✓ GOOD.")
            x: 20; y: labRoot.appTop ? 872 : 760; width: parent.width - 40; height: labRoot.appTop ? 266 : 330
            readonly property real tY: labRoot.appTop ? -10 : 0          // TRACK_APP_LABS_R560: the rows closer
            readonly property real tG: labRoot.appTop ? 64 : 70
            readonly property real cX: 180

            Item
            {
                anchors.fill: parent
                enabled: labRoot.kept

                Label { x: 32; y: 76 + tagCard.tY; text: qsTr("SECTION") }
                Row
                {
                    x: tagCard.cX; y: 56 + tagCard.tY; spacing: 12
                    Repeater
                    {
                        model: [ ["BREAK", "break", "#4F8FE3"], ["GROOVE", "groove", "#9A9AA6"], ["BUILD", "build", "#E0921A"], ["DROP", "drop", "#E0555A"], ["ANYWHERE", "any", "#6ECD82"] ]
                        LabTile
                        {
                            objectName: "labSec:" + modelData[1]
                            width: 190; height: 58; text: qsTr(modelData[0]); tone: modelData[2]; bar: true; fontPx: 15
                            on: eng ? (modelData[1] === "any" ? labRoot.kept && eng.labSections.length === 0 : labRoot.has(eng.labSections, modelData[1])) : false
                            onTapped: if (eng) eng.labToggleTag("sec", modelData[1])
                        }
                    }
                }
                Label { x: 32; y: 76 + tagCard.tY + tagCard.tG; text: qsTr("ENERGY") }
                Row
                {
                    x: tagCard.cX; y: 56 + tagCard.tY + tagCard.tG; spacing: 12
                    Repeater
                    {
                        model: [ ["LOW · 0–80 %", "low"], ["MID · 75–90 %", "mid"], ["HIGH · 85 %+", "high"], ["TOP · 95 %+", "top"] ]
                        LabTile
                        {
                            objectName: "labEn:" + modelData[1]
                            width: 190; height: 58; text: modelData[0]; tone: labRoot.cGold; bar: true; fontPx: 15
                            on: eng ? labRoot.has(eng.labEnergy, modelData[1]) : false
                            onTapped: if (eng) eng.labToggleTag("en", modelData[1])
                        }
                    }
                }
                Label { x: 32; y: 76 + tagCard.tY + 2 * tagCard.tG; text: qsTr("CHARACTER") }
                Row
                {
                    x: tagCard.cX; y: 56 + tagCard.tY + 2 * tagCard.tG; spacing: 12
                    Repeater
                    {
                        model: [ ["CALM", "calm"], ["BUSY", "busy"], ["HARD", "hard"], ["WIDE", "wide"], ["TIGHT", "tight"] ]
                        LabTile
                        {
                            objectName: "labCh:" + modelData[1]
                            width: 150; height: 58; text: qsTr(modelData[0]); tone: labRoot.cBlue; fontPx: 15
                            on: eng ? labRoot.has(eng.labCharacter, modelData[1]) : false
                            onTapped: if (eng) eng.labToggleTag("ch", modelData[1])
                        }
                    }
                }
                Label { x: tagCard.width - 560; y: 72 + tagCard.tY; text: qsTr("HOW OFTEN") }
                Row
                {
                    x: tagCard.width - 560; y: 98 + tagCard.tY; spacing: 12
                    Repeater
                    {
                        model: [ "★", "★★", "★★★" ]
                        LabTile
                        {
                            objectName: "labStars:" + (index + 1)
                            width: 168; height: 58; text: modelData; tone: labRoot.cGold; fontPx: 20
                            on: eng ? (eng.labStars === index + 1 || (index === 0 && labRoot.kept && eng.labStars === 0)) : false
                            onTapped: if (eng) eng.labSetStars(index + 1)
                        }
                    }
                }
                Label { x: tagCard.width - 560; y: 173 + tagCard.tY - (labRoot.appTop ? 10 : 0); text: qsTr("NOTE") }
                Rectangle
                {
                    x: tagCard.width - 560; y: 198 + tagCard.tY - (labRoot.appTop ? 10 : 0); width: 528; height: 58; radius: 10; color: "#0A0A0D"
                    TextInput
                    {
                        id: noteInput
                        objectName: "labNote"
                        x: 18; width: parent.width - 60; anchors.verticalCenter: parent.verticalCenter
                        color: labRoot.cText; font.pixelSize: 17
                        clip: true
                        maximumLength: 200
                        text: eng ? eng.labNote : ""
                        onEditingFinished: if (eng) eng.labSetNote(text)
                        onActiveFocusChanged: if (!activeFocus && eng) eng.labSetNote(text)
                    }
                    Text
                    {
                        x: 18; anchors.verticalCenter: parent.verticalCenter
                        visible: noteInput.text.length === 0 && !noteInput.activeFocus
                        text: qsTr("Where it fits, what it goes with …"); color: labRoot.cMute; font.pixelSize: 17
                    }
                    Text { anchors.right: parent.right; anchors.rightMargin: 16; anchors.verticalCenter: parent.verticalCenter; text: "⌨"; color: labRoot.cMute; font.pixelSize: 22 }
                    Connections
                    {
                        target: eng
                        function onLabChanged() { if (!noteInput.activeFocus) noteInput.text = eng.labNote }
                    }
                }
            }
            Text
            {
                x: 32; y: labRoot.appTop ? 240 : 282; width: tagCard.width - 64 - (labRoot.appTop ? 560 : 0)
                elide: Text.ElideRight
                text: qsTr("Tags are optional. A plain ✓ GOOD is a look for anywhere, with one ★. The engine uses ★ as it does for the show's other programmes.")
                color: labRoot.cMute; font.pixelSize: 16
            }
        }
    }
}
