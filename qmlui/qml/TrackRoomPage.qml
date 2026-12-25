/*
  Q Light Controller Plus
  TrackRoomPage.qml

  SETUP > ROOM (TRACK_APP_ROOMLIGHT_R710). Tobias 12-25: "opdater lige baade rummet paa baade mobil og paa desken til at vaere praecis
  ligesom det du lavede i artifakten, med straaler og lys-kegler, fades osv. Det ser for fedt ud."
  The room is TrackRoomView's (trackroom.cpp): the mockup's drawing, lit by what QLC+ sends now. Here is what lies over it - the
  words, each lamp's DMX address, quiet, the white ring round the one he looks for - and the list. TrackSetup.qml loads the
  page when it is opened and lets it go when it is left: closed, nothing of it runs. Only reads: nothing here sends anything.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

import QtQuick

import org.qlcplus.classes 1.0

Rectangle
{
    id: page
    objectName: "roomPanel"

    /** the light and the lamps (TrackRoom); a test bench may stand without it */
    property var light: typeof trackRoom !== "undefined" ? trackRoom : null
    readonly property var lamps: light ? light.lamps : []
    readonly property var levels: light ? light.levels : []
    readonly property var shape: light ? light.shape : ({})
    property int pick: -1                            // the address he looks for (-1 none)
    readonly property var picked:
    {
        for (var i = 0; i < lamps.length; i++)
            if (lamps[i].dmx === pick)
                return lamps[i]
        return null
    }
    function choose(dmx) { pick = pick === dmx ? -1 : dmx }

    /** TRACK_APP_ROOMAIM_R710: AIM, the small correction of where a moving head's light lands (TrackRoomAim) */
    readonly property var aim: light && light.aim !== undefined ? light.aim : null
    property bool aiming: false
    readonly property bool crossing: aiming && aim !== null && aim.head > 0
    onAimingChanged: { pick = -1; if (!aiming && aim) aim.take(0) }
    Component.onDestruction: if (aim) aim.take(0)
    component Tile: Rectangle
    {
        id: tile
        property string text: ""
        property bool on: false
        property bool live: true
        property int mark: 0                         // small dots under the text: his places for this head
        signal tapped()
        height: 44; radius: 8
        color: on ? "#4FA3E3" : (tileMouse.pressed ? "#34343E" : "#24242C"); opacity: live ? 1 : 0.4
        Text { anchors.centerIn: parent; text: tile.text; color: tile.on ? "#101010" : "#D6D6DC"; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.6 }
        Row
        {
            anchors.horizontalCenter: parent.horizontalCenter; y: parent.height - 9; spacing: 3
            Repeater { model: tile.mark; Rectangle { width: 4; height: 4; radius: 2; color: tile.on ? "#101010" : "#4FA3E3" } }
        }
        MouseArea { id: tileMouse; anchors.fill: parent; enabled: tile.live; onClicked: tile.tapped() }
    }

    // the room, as high as the page: the drawing's own shape
    Item
    {
        id: room
        objectName: "roomMap"
        readonly property real aspect: page.shape.aspect !== undefined ? page.shape.aspect : 0.625
        readonly property real k: height / 900       // the mockup's measure
        x: 3; y: 3; height: Math.floor(Math.min(parent.height - 6, parent.width * 0.55 / aspect)); width: Math.round(height * aspect)

        function px(v) { return v * width }
        function py(v) { return (1 - v) * height }
        /** how much room a lamp takes, for its address and its ring */
        function lampW(l) { return (l.k === "strobe" ? (l.r === "v" ? 20 : 46) : l.k === "bar" ? 13 : l.k === "wash" ? 26 : l.k === "laser" ? 26 : l.k === "eyes" ? 14 : 12) * k }
        function lampH(l) { return l.k === "strobe" ? (l.r === "v" ? 46 : 20) * k : l.k === "bar" ? 0.085 * height : lampW(l) }
        /** beside the lamp: right (0), left (1), under (2) or over it (3), where no other lamp and no wall is in the way */
        function labelAt(l, w, h)
        {
            var X = px(l.x), Y = py(l.y), a = lampW(l) / 2 + 3, b = lampH(l) / 2 + 1
            var tries = l.x > 0.8 ? [1, 2, 3, 0] : [0, 1, 2, 3]
            for (var t = 0; t < 4; t++)
            {
                var s = tries[t]
                var x0 = s === 0 ? X + a : (s === 1 ? X - a - w : Math.max(4, Math.min(width - 4 - w, X - w / 2)))
                var y0 = s === 2 ? Y + b : (s === 3 ? Y - b - h : Y - h / 2)
                if (x0 < 3 || x0 + w > width - 3 || y0 < 3 || y0 + h > height - 0.031 * height)
                    continue
                var free = true
                for (var i = 0; i < page.lamps.length && free; i++)
                {
                    var o = page.lamps[i]
                    if (o.dmx === l.dmx)
                        continue
                    var ow = lampW(o) / 2 + 1, oh = lampH(o) / 2 + 1, ox = px(o.x), oy = py(o.y)
                    free = x0 >= ox + ow || x0 + w <= ox - ow || y0 >= oy + oh || y0 + h <= oy - oh
                }
                var ball = page.shape.ball
                if (free && ball !== undefined)
                    free = x0 >= px(ball[0]) + 12 * k || x0 + w <= px(ball[0]) - 12 * k || y0 >= py(ball[1]) + 12 * k || y0 + h <= py(ball[1]) - 12 * k
                if (free)
                    return Qt.point(Math.round(x0), Math.round(y0))
            }
            return Qt.point(Math.round(tries[0] === 1 ? X - a - w : X + a), Math.round(Y - h / 2))
        }
        function lampNear(x, y)
        {
            var best = -1, most = Math.max(26, 34 * k)
            for (var i = 0; i < page.lamps.length; i++)
            {
                var l = page.lamps[i]
                // to the lamp's own edge, not to its middle: a bar is long
                var dx = Math.max(0, Math.abs(x - px(l.x)) - lampW(l) / 2), dy = Math.max(0, Math.abs(y - py(l.y)) - lampH(l) / 2)
                var d = Math.sqrt(dx * dx + dy * dy)
                if (d < most) { most = d; best = l.dmx }
            }
            return best
        }

        TrackRoomView
        {
            id: view
            objectName: "roomView"
            anchors.fill: parent
            room: page.light
        }
        Text
        {
            anchors.horizontalCenter: parent.horizontalCenter; y: Math.max(12, 22 * room.k) - height / 2
            text: qsTr("BACK WALL"); color: "#5C606E"; font.weight: Font.ExtraBold; font.pixelSize: Math.max(10, Math.round(14 * room.k))
        }
        Text
        {
            readonly property var dj: page.shape.dj !== undefined ? page.shape.dj : [0.236, 0.771, 0, 0.067]
            x: room.px((dj[0] + dj[1]) / 2) - width / 2; y: room.height - 0.0144 * room.height - height / 2
            text: "DJ"; color: "#E3B44F"; font.weight: Font.ExtraBold; font.pixelSize: Math.max(11, Math.round(15 * room.k))
        }
        // each lamp's DMX address: there when he looks for it, no more
        Repeater
        {
            model: page.lamps
            Text
            {
                readonly property point at: room.labelAt(modelData, implicitWidth, implicitHeight)
                objectName: "roomLabel:" + modelData.dmx
                visible: page.pick !== modelData.dmx
                x: at.x; y: at.y
                text: modelData.dmx
                color: "#FFFFFF"; opacity: page.pick >= 0 ? 0.22 : 0.42
                font.pixelSize: Math.max(9, Math.round(11 * room.k))
            }
        }
        // found: a white ring, and what it is
        Rectangle
        {
            objectName: "roomRing"
            visible: page.picked !== null
            readonly property real r: page.picked ? Math.max(20 * room.k, Math.max(room.lampW(page.picked), room.lampH(page.picked)) / 2 + 8 * room.k) : 0
            x: page.picked ? room.px(page.picked.x) - r : 0; y: page.picked ? room.py(page.picked.y) - r : 0
            width: 2 * r; height: 2 * r; radius: r
            color: "transparent"; border.width: 2.5; border.color: "#FFFFFF"
        }
        Rectangle
        {
            objectName: "roomFound"
            visible: page.picked !== null
            readonly property real r: page.picked ? Math.max(20 * room.k, room.lampW(page.picked) / 2 + 8 * room.k) + 6 : 0
            width: foundText.implicitWidth + 14; height: foundText.implicitHeight + 6; radius: 4; color: "#0D0E12"
            x: page.picked ? (room.px(page.picked.x) + r + width < room.width - 4 ? room.px(page.picked.x) + r : room.px(page.picked.x) - r - width) : 0
            y: page.picked ? Math.max(4, Math.min(room.height - height - 4, room.py(page.picked.y) - height / 2)) : 0
            Text
            {
                id: foundText
                anchors.centerIn: parent
                text: page.picked ? page.picked.dmx + (page.picked.t !== "" ? "  ·  " + page.picked.t : "") : ""
                color: "#FFFFFF"; font.bold: true; font.pixelSize: Math.max(12, Math.round(14 * room.k))
            }
        }
        MouseArea
        {
            anchors.fill: parent
            enabled: !page.crossing
            onClicked: (mouse) => { var n = room.lampNear(mouse.x, mouse.y); page.pick = n === page.pick ? -1 : n }
        }
        // AIM: the cross he drags to where the light really lands. It keeps its distance to the finger: nothing jumps, nothing is hidden
        Item
        {
            objectName: "aimCross"
            visible: page.crossing
            readonly property real r: Math.max(16, 20 * room.k)
            x: page.crossing ? room.px(page.aim.cross.x) : 0; y: page.crossing ? room.py(page.aim.cross.y) : 0
            Rectangle { x: -parent.r; y: -parent.r; width: 2 * parent.r; height: width; radius: parent.r; color: "transparent"; border.width: 2.5; border.color: "#FFFFFF" }
            Rectangle { x: -1; y: -parent.r * 1.6; width: 2; height: parent.r * 3.2; color: "#FFFFFF" }
            Rectangle { x: -parent.r * 1.6; y: -1; width: parent.r * 3.2; height: 2; color: "#FFFFFF" }
        }
        MouseArea
        {
            objectName: "aimHand"
            anchors.fill: parent
            enabled: page.crossing
            preventStealing: true
            property real dx: 0
            property real dy: 0
            onPressed: (mouse) =>
            {
                var c = page.aim.cross, x = room.px(c.x), y = room.py(c.y)
                var close = Math.abs(mouse.x - x) < 60 && Math.abs(mouse.y - y) < 60
                dx = close ? x - mouse.x : 0; dy = close ? y - mouse.y : 0
                go(mouse)
            }
            onPositionChanged: (mouse) => go(mouse)
            onReleased: page.aim.drop()
            function go(mouse) { page.aim.move((mouse.x + dx) / width, 1 - (mouse.y + dy) / height) }
        }
        Rectangle
        {
            anchors.fill: parent; anchors.margins: -3
            color: "transparent"; radius: 7; border.width: 3; border.color: "#4A4E5B"
        }
    }

    // beside it: what it is, and every address with how lit it is now
    Item
    {
        id: side
        x: room.x + room.width + 28; width: parent.width - x - 2; height: parent.height
        Text { id: title; y: 8; text: page.aiming ? qsTr("ROOM  ·  AIM") : qsTr("ROOM"); color: "#E6E6EA"; font.bold: true; font.pixelSize: 18; font.letterSpacing: 1.2 }
        Tile
        {
            objectName: "roomAim"
            visible: page.aim !== null
            x: parent.width - width - 2; width: 84; height: 36; y: 2
            text: page.aiming ? qsTr("DONE") : qsTr("AIM"); on: page.aiming
            onTapped: page.aiming = !page.aiming
        }
        Text
        {
            id: sub
            y: 44; width: parent.width; wrapMode: Text.WordWrap
            text: page.aiming ? qsTr("Where a moving head's light lands is worked out from your own scenes. If one is off, show it here once: the head lights alone and sharp, and you drag the cross to where its light really lands.")
                              : qsTr("Seen from above, the DJ at the bottom: the light QLC+ sends now. Tap a lamp or a row to find it.")
            color: "#8A8A94"; font.pixelSize: 13
        }
        Grid
        {
            id: list
            objectName: "roomList"
            visible: !page.aiming
            readonly property int rows1: Math.ceil(page.lamps.length / 2)
            readonly property real cell: Math.min(480, (parent.width - columnSpacing) / 2)
            y: sub.y + sub.height + 14
            columns: 2; flow: Grid.TopToBottom; rows: rows1; columnSpacing: 12; rowSpacing: 4
            readonly property real cellH: Math.max(24, Math.min(46, Math.floor((side.height - y - 2 - (rows1 - 1) * rowSpacing) / Math.max(1, rows1))))
            Repeater
            {
                model: page.lamps
                Rectangle
                {
                    readonly property bool picked: page.pick === modelData.dmx
                    readonly property var now: page.levels[index] !== undefined ? page.levels[index] : [0, "#FFFFFF"]
                    objectName: "roomRow:" + modelData.dmx
                    width: list.cell; height: list.cellH; radius: 6
                    color: picked ? "#2E3A52" : "#17171C"
                    Text
                    {
                        x: 10; anchors.verticalCenter: parent.verticalCenter
                        text: modelData.dmx; color: "#E6E6EA"; font.bold: true; font.pixelSize: 14
                    }
                    Text
                    {
                        x: 52; width: bar.x - x - 8; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight
                        text: modelData.kind + (modelData.t !== "" && modelData.k !== "haze" ? "  ·  " + modelData.t : "")
                              + (modelData.on === false ? "  ·  " + qsTr("not in the show") : "")
                        color: modelData.on === false ? "#C07A5A" : (parent.picked ? "#E6E6EA" : "#A8A8B2"); font.bold: true; font.pixelSize: 12; font.letterSpacing: 0.4
                    }
                    Rectangle
                    {
                        id: bar
                        visible: modelData.k !== "haze"
                        x: parent.width - width - 10; anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(90, parent.width * 0.2); height: 6; radius: 3; color: "#24242C"
                        Rectangle { width: Math.round(parent.width * parent.parent.now[0]); height: parent.height; radius: 3; color: parent.parent.now[1] }
                    }
                    MouseArea { anchors.fill: parent; onClicked: page.choose(modelData.dmx) }
                }
            }
        }
        Column
        {
            id: aimCol
            objectName: "aimPanel"
            visible: page.aiming
            y: sub.y + sub.height + 18; width: Math.min(parent.width, 620); spacing: 14
            readonly property bool can: page.aim !== null && page.aim.can
            readonly property int step: page.aim ? page.aim.step : 0
            Text
            {
                visible: !aimCol.can; width: parent.width; wrapMode: Text.WordWrap
                text: qsTr("SHOW is on. Switch it off first: the head lights alone."); color: "#E3B44F"; font.bold: true; font.pixelSize: 14
            }
            Row
            {
                spacing: 8
                Repeater
                {
                    model: page.aim && page.aiming ? page.aim.heads : []
                    Tile
                    {
                        objectName: "aimHead:" + modelData.dmx
                        width: Math.floor((aimCol.width - 6 * 8) / 7); height: 54; live: aimCol.can
                        text: modelData.dmx; mark: modelData.points; on: page.aim.head === modelData.dmx
                        onTapped: page.aim.take(modelData.dmx)
                    }
                }
            }
            Row
            {
                visible: page.crossing; spacing: 8
                Repeater
                {
                    model: [qsTr("PLACE 1"), qsTr("PLACE 2"), qsTr("TRY")]
                    Tile { objectName: "aimStep:" + index; width: Math.floor((aimCol.width - 3 * 8) / 4); text: modelData; on: aimCol.step === index; onTapped: page.aim.choose(index) }
                }
                Tile { objectName: "aimReset"; width: Math.floor((aimCol.width - 3 * 8) / 4); text: qsTr("RESET"); onTapped: page.aim.reset() }
            }
            Text
            {
                objectName: "aimText"
                visible: page.crossing; width: parent.width; wrapMode: Text.WordWrap; lineHeight: 1.2
                text: !page.crossing ? "" : page.aim.odd ? qsTr("The two places do not fit together, so this one was not kept. Drag the cross again, or RESET and start over.")
                      : aimCol.step === 2 ? qsTr("Drag the cross: the head goes there. RESET gives the worked-out aim back.")
                      : page.aim.kept ? qsTr("Kept. Drag again if it is not right, take the other place too, or TRY it.")
                      : qsTr("Look where the light lands at the height of a person, and drag the cross to that place. One place is enough, two are better.")
                color: page.crossing && page.aim.odd ? "#E3B44F" : "#A8A8B2"; font.pixelSize: 14
            }
        }
    }
}
