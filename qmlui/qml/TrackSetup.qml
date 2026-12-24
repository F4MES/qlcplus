/*
  Q Light Controller Plus
  TrackSetup.qml

  Setup for the automatic busker: what each look DOES (colour, motion,
  position, flash), which fixture groups may be used, and how calm the
  palette is. One tap per row. The engine handles the rest.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

import QtQuick
import QtQuick.Dialogs          // TRACK_APP_SHOW_R558: CHANGE's file dialog
import QtQuick.Layouts

import org.qlcplus.classes 1.0
import "."

Rectangle
{
    id: setupRoot
    // TRACK_APP_STYLE_R557: the Track page's card in the TRACK app
    color: setupRoot.trackApp ? "#141418" : "#262626"
    radius: setupRoot.trackApp ? 14 : 4

    // First child, so every control below sits above it: a plain Rectangle
    // lets a touch through to the page underneath, and the gaps between the
    // SETUP tiles lie over SHOW ON/OFF, START SCENE and the waveform - a
    // finger slightly off a tile switched the show off mid-set, or dragged a
    // section flag (runde 176).
    MouseArea { anchors.fill: parent }

    // ================================================= TRACK_APP_SETTINGS_R699: the building blocks
    // Tobias 12-23: "ryd op i 'settings', UI'et er alt for rodet". One column of pages on the left, one kind of
    // page on the right: a title and a line of help, grey headings, a row per setting - its name, what it does, the
    // control at the right edge. Blue = chosen, green = ON, gold = SURE? (and an update that waits, and what is
    // learned); a button that only does something is grey. What throws something away stands last on its page,
    // under CAREFUL, and still asks SURE?

    // TRACK_APP_SHOWTAP_R705: the second half of a double tap is not SURE? answered (as UPDATE and SHOW ON on the page).
    // A SURE? here says sureAsk() when it comes up, and takes its answer from 400 ms after
    property real sureAt: 0
    function sureAsk() { sureAt = Date.now() }
    function sureSoon() { var ms = Date.now() - sureAt; return ms >= 0 && ms < 400 }

    // a page in the column on the left
    component NavTile: Rectangle
    {
        id: nav
        property string page: ""
        property string text: ""
        readonly property bool open: setupRoot.page === page
        width: parent ? parent.width : 0; height: navPanel.tileH; radius: 8
        color: navMouse.pressed ? (open ? "#7FBDEB" : "#2A2A33") : (open ? "#4FA3E3" : "transparent")
        Text
        {
            x: 14; width: parent.width - 20; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight
            text: nav.text; color: nav.open ? "#101010" : "#D6D6DC"
            font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7
        }
        MouseArea { id: navMouse; anchors.fill: parent; onClicked: setupRoot.openPage(nav.page) }
    }

    // the top of a page; what stands in it goes to its right edge
    component PageHead: Item
    {
        id: head
        property string title: ""
        property string sub: ""
        default property alias tools: headTools.data
        width: parent ? parent.width : 0; height: 48
        Text { id: headTitle; x: 2; y: 8; text: head.title; color: "#E6E6EA"; font.bold: true; font.pixelSize: 18; font.letterSpacing: 1.2 }
        Text
        {
            x: headTitle.width + 20; width: parent.width - x - headTools.width - 16; y: 20 - height / 2
            text: head.sub; color: "#8A8A94"; font.pixelSize: 13
            wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
        }
        Row { id: headTools; anchors.right: parent.right; height: 40; spacing: 8 }
    }

    // a page of rows; longer than the screen: it scrolls (the thin bar at the edge says so)
    component SetPage: Item
    {
        id: sp
        property string page: ""
        property string title: ""
        property string sub: ""
        default property alias rows: spCol.data
        visible: setupRoot.page === page
        anchors.fill: pageArea
        PageHead { title: sp.title; sub: sp.sub }
        Flickable
        {
            id: spFlick
            y: 48; width: parent.width; height: parent.height - y
            contentWidth: width; contentHeight: spCol.height
            clip: true
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            Column { id: spCol; width: spFlick.width; spacing: 6 }
        }
        Rectangle
        {
            visible: spFlick.interactive
            x: parent.width + 4; width: 4; radius: 2; color: "#3A3A44"
            y: spFlick.y + spFlick.visibleArea.yPosition * spFlick.height
            height: spFlick.visibleArea.heightRatio * spFlick.height
        }
    }

    // a heading inside a page
    component Sect: Item
    {
        id: sect
        property string title: ""
        property string note: ""
        width: parent ? parent.width : 0; height: 30
        Text { id: sectTitle; x: 2; anchors.bottom: parent.bottom; anchors.bottomMargin: 4; text: sect.title; color: "#8A8A94"; font.bold: true; font.pixelSize: 12; font.letterSpacing: 1.6 }
        Text
        {
            x: sectTitle.width + 14; width: parent.width - x; anchors.baseline: sectTitle.baseline; elide: Text.ElideRight
            text: sect.note; color: "#6E6E78"; font.pixelSize: 12
        }
    }

    // a setting: its name, one line of what it does, the control at the right edge
    component SetRow: Rectangle
    {
        id: sr
        property string name: ""
        property string help: ""
        property alias helpName: srHelp.objectName
        property alias nameItem: srName
        default property alias controls: srCtl.data
        width: parent ? parent.width : 0; height: Math.max(56, srHelp.implicitHeight + 16)
        radius: 10; color: "#202027"
        Text
        {
            id: srName
            x: 16; width: Math.min(implicitWidth, 190); anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight
            text: sr.name; color: "#E6E6EA"; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7
        }
        Text
        {
            id: srHelp
            x: 214; width: parent.width - x - srCtl.width - 28; anchors.verticalCenter: parent.verticalCenter
            text: sr.help; color: "#A0A0AA"; font.pixelSize: 13
            wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
        }
        Row { id: srCtl; anchors.right: parent.right; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter; spacing: 8 }
    }

    // ON / OFF: the same switch everywhere (as the groups' in RIG)
    component OnOff: TrackTile
    {
        id: onoff
        width: 120; height: 40; radius: 20
        label: active ? qsTr("ON") : qsTr("OFF")
        activeColor: "#6ECD82"
        Rectangle
        {
            width: 28; height: 28; radius: 14; y: 6; x: onoff.active ? onoff.width - width - 6 : 6
            color: onoff.active ? "#123012" : "#7E7E86"
        }
    }

    // two taps: the first asks SURE?, the second within 4 s does it
    component SureTile: TrackTile
    {
        id: sure
        property string text: ""
        property bool armed: false
        signal confirmed()
        width: 170; height: 40
        label: armed ? qsTr("SURE?") : text
        active: armed
        activeColor: "#E3B44F"
        onTapped:
        {
            if (armed === false) { armed = true; setupRoot.sureAsk(); sureArm.restart(); return }
            if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
            armed = false
            sure.confirmed()
        }
        Timer { id: sureArm; interval: 4000; onTriggered: sure.armed = false }
    }

    // under a clock's points: what the edges mean, and LEARN - then a tap on a point gives that point back to the learning
    component LearnBar: Item
    {
        id: lb
        property string own: ""
        property bool can: false
        property string tileName: ""
        property bool armed: false
        width: parent ? parent.width : 0; height: 40
        Row
        {
            x: 4; anchors.verticalCenter: parent.verticalCenter; spacing: 8
            Rectangle { width: 5; height: 16; color: "#E3B44F"; anchors.verticalCenter: parent.verticalCenter }
            Text { text: qsTr("learned from your hand"); color: "#A0A0AA"; font.pixelSize: 12 }
            Item { width: 8; height: 1 }
            Rectangle { width: 5; height: 16; color: "#FFFFFF"; anchors.verticalCenter: parent.verticalCenter }
            Text { text: lb.own; color: "#A0A0AA"; font.pixelSize: 12 }
        }
        Text
        {
            visible: lb.can
            anchors.right: parent.right; anchors.rightMargin: 186; anchors.verticalCenter: parent.verticalCenter
            text: lb.armed ? qsTr("now tap the point it should learn again") : qsTr("LEARN, then a point: it learns that one again"); color: "#A0A0AA"; font.pixelSize: 12
        }
        TrackTile
        {
            objectName: lb.tileName
            visible: lb.can
            anchors.right: parent.right; width: 170; height: 40
            label: lb.armed ? qsTr("TAP A POINT") : qsTr("LEARN")
            active: lb.armed
            activeColor: "#E3B44F"
            onTapped: { lb.armed = !lb.armed; if (lb.armed) lbArm.restart() }
            Timer { id: lbArm; interval: 6000; onTriggered: lb.armed = false }
        }
    }

    // R436_LAB_MENU: one lab on the LAB page
    component LabCard: SetRow
    {
        id: card
        property bool showOn: false
        property string sub: ""
        property string line1: ""
        property string line2: ""
        property bool can: true
        property string openName: ""
        signal open()
        help: sub + "\n" + line1 + "  ·  " + line2
        TrackTile
        {
            objectName: card.openName
            width: 170; height: 40
            label: !card.can ? qsTr("NOT IN THIS SHOW") : (card.showOn ? qsTr("SHOW OFF FIRST") : qsTr("OPEN"))
            active: card.can && !card.showOn
            activeColor: setupRoot.cGo
            onTapped: if (card.can && !card.showOn) card.open()
        }
    }

    // The TrackView page. Set by the Loader that brings this panel up - an id
    // from the other file is not in scope here, see the note at the Loader.
    property var host: null

    readonly property color cText: trackApp ? "#E6E6EA" : "#EEEEEE"     // TRACK_APP_STYLE_R557
    readonly property color cDim:  trackApp ? "#8A8A94" : "#9A9A9A"
    readonly property color cLine: trackApp ? "#2A2A33" : (setupRoot.trackApp ? "#2A2A33" : "#555555")

    // TRACK_APP_SETTINGS_R699: a button that does something, and a clock's point that is in use (the tiles' text is dark outside the TRACK app)
    readonly property color cGo:    trackApp ? "#3E3E49" : "#4FA3E3"
    readonly property color cPoint: trackApp ? "#22374D" : "#4FA3E3"
    property string filter: ""
    // TRACK_APP_SETUP_R550: the TRACK app's SETUP - no RE-GUESS / FULL AUTO / SELF TEST up top, RE-GUESS ROLES
    // on SYSTEM, and a group switches on / off with two taps
    readonly property bool trackApp: typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true
    // TRACK_APP_SETTINGS_R699: the open page - one at a time. It opens on YOUR LOOKS as before
    property string page: trackApp ? "looks" : "programmes"
    function openPage(name)
    {
        if (name === page)
            return
        page = name
        if (name === "cache" && trackManager)    // BLT's analysis cache: asked for when it is opened
            trackManager.requestCache()
    }
    readonly property bool cacheOpen: page === "cache"
    readonly property bool roomOpen: page === "room"           // TRACK_APP_UI_R560: the room map
    readonly property bool casambiOpen: page === "casambi"     // TRACK_APP_CASAMBIPAGE_R632: the restaurant's lights
    // TRACK_APP_ROOMLIGHT_R637: ROOM LIGHT - its scenes for the DJ; the page is there only where Casambi is set up (casambi.json and the helper)
    readonly property var casRoom: trackApp && !!trackEngine && trackEngine.casambiRoom !== undefined ? trackEngine.casambiRoom : ({})
    readonly property bool roomLightHere: casRoom.available === true
    onRoomLightHereChanged: if (!roomLightHere && page === "roomlight") openPage("looks")
    readonly property bool learnedOpen: page === "learned"     // R436_LEARNED
    readonly property bool midiOpen: page === "midi"           // R486_MI_SETUP_OPEN
    // TRACK_APP_LIST_R557 (Tobias 11-04: "gemme listen over alle programmer under show all og maaske kun vise en
    // liste over sidste gemte og manuelt vaegtede looks/programmer"): YOUR LOOKS is SAVED LOOKS + YOUR CHANGES;
    // ALL PROGRAMMES is the full list (HIDDEN: the hidden ones too)
    readonly property bool fullList: page === "programmes"
    readonly property bool listMine: page === "looks"
    property var handRows: []
    function reloadHand()
    {
        handRows = (trackApp && trackEngine && typeof trackEngine.handChanges === "function") ? trackEngine.handChanges() : []
    }
    // EDIT on a row of YOUR CHANGES: the full list, searched for it
    function editProgramme(name)
    {
        openPage("programmes")
        if (trackEngine && trackEngine.showAll === false)
            trackEngine.showAll = true           // TRACK_APP_FIX_R570: the hidden ones too
        filterInput.text = name
    }
    property bool midiMap: true          // TRACK_APP_MIDIMAP_R611: SETUP > MIDI shows the controller drawing (LIST: the list)
    property string ioMessage: ""
    property bool ioImport: false        // the message is IMPORT's (else EXPORT's)
    function roleColor(role)
    {
        switch (role)
        {
        case 0: return "#4FA3E3"   // colour
        case 1: return "#7ED07E"   // motion
        case 2: return "#E3B44F"   // position
        case 3: return "#E36B6B"   // flash
        case 4: return "#9A7ED0"   // start scene
        }
        return "#5A5A5A"
    }

    function roleShort(role)
    {
        switch (role)
        {
        case 0: return qsTr("COLOUR")
        case 1: return qsTr("MOTION")
        case 2: return qsTr("POSITION")
        case 3: return qsTr("FLASH")
        case 4: return qsTr("START")
        }
        return "–"
    }

    function swatch(name)
    {
        switch (name)
        {
        case "red":     return "#E03030"
        case "green":   return "#30C050"
        case "blue":    return "#3060E0"
        case "cyan":    return "#30C0D0"
        case "magenta": return "#D040C0"
        case "yellow":  return "#E0D030"
        case "orange":  return "#E08030"
        case "amber":   return "#E0A040"
        case "uv":      return "#7030C0"
        case "white":   return "#E8E8E8"
        }
        return (setupRoot.trackApp ? "#202027" : "#3A3A3A")
    }

    // every function with its role, fetched when the table really changes -
    // not on every keystroke in the search box (it marshals the whole project)
    property var allRows: []
    function reloadRows()
    {
        allRows = trackEngine ? trackEngine.table() : []
        rowsDirty = false                // TRACK_APP_SPEED_R571
    }
    // TRACK_APP_SPEED_R571: the full list only while it is on screen (ALL PROGRAMMES); a change while it is not
    // marks it, and showing it fetches it
    property bool rowsDirty: true
    readonly property bool rowsShown: fullList
    onRowsShownChanged: if (rowsShown && rowsDirty) reloadRows()

    Component.onCompleted:
    {
        // guess anything not placed yet, so the page works on a project it
        // has never seen
        if (trackEngine)
            trackEngine.autoAssign(false)
        if (rowsShown)                   // TRACK_APP_SPEED_R571
            reloadRows()
        reloadHand()                     // TRACK_APP_LIST_R557
    }

    Connections
    {
        target: trackEngine
        function onTableChanged()
        {
            // a rebuilt model puts the ListView back at the top, so remember
            // where the finger was
            var y = funcList.contentY
            if (setupRoot.rowsShown)     // TRACK_APP_SPEED_R571
                setupRoot.reloadRows()
            else
                setupRoot.rowsDirty = true
            setupRoot.reloadHand()       // TRACK_APP_LIST_R557
            Qt.callLater(function() { funcList.contentY = Math.min(y, Math.max(0, funcList.contentHeight - funcList.height)) })
        }
    }
    // ================================================= TRACK_APP_SETTINGS_R699: the pages, always in sight
    Rectangle
    {
        id: navPanel
        objectName: "setupNav"
        x: 8; y: 8; width: Math.round(Math.max(168, Math.min(210, setupRoot.width * 0.12))); height: parent.height - 16
        radius: 10; color: "#0E0E11"
        // TRACK_APP_UI_R700: 13 pages with ROOM LIGHT - they fit at 1280x720, 44 px each
        readonly property real gap: height < 680 ? 5 : 18
        readonly property int pages: setupRoot.roomLightHere ? 13 : 12
        readonly property real tileH: Math.max(44, Math.min(54, Math.floor((height - 12 - 4 * gap - (pages + 3) * navCol.spacing) / pages)))
        Column
        {
            id: navCol
            x: 6; y: 6; width: parent.width - 12; spacing: navPanel.height < 680 ? 0 : 2
            NavTile { objectName: "looksTile"; page: "looks"; text: qsTr("YOUR LOOKS"); visible: setupRoot.trackApp }
            NavTile { objectName: "showAllTile"; page: "programmes"; text: qsTr("ALL PROGRAMMES") }
            NavTile { objectName: "learnedTile"; page: "learned"; text: qsTr("LEARNED") }
            Item { width: 1; height: navPanel.gap }
            NavTile { objectName: "showTile"; page: "show"; text: qsTr("SHOW") }
            NavTile { objectName: "clockTile"; page: "clock"; text: qsTr("CLOCK & HAZE") }
            Item { width: 1; height: navPanel.gap }
            NavTile { objectName: "musicTile"; page: "music"; text: qsTr("MUSIC & CDJ") }
            NavTile { objectName: "cacheTile"; page: "cache"; text: qsTr("CACHE") }
            Item { width: 1; height: navPanel.gap }
            NavTile { objectName: "labTile"; page: "lab"; text: qsTr("LAB"); visible: trackEngine ? true : false }   // R467_MIC_CHECK: MIC CHECK needs no lamps
            NavTile { objectName: "roomTile"; page: "room"; text: qsTr("ROOM"); visible: setupRoot.trackApp }
            NavTile { objectName: "roomLightTile"; page: "roomlight"; text: qsTr("ROOM LIGHT"); visible: setupRoot.roomLightHere }   // TRACK_APP_UI_R700
            NavTile { objectName: "casambiTile"; page: "casambi"; text: qsTr("CASAMBI"); visible: setupRoot.trackApp }
            Item { width: 1; height: navPanel.gap }
            NavTile { objectName: "midiTile"; page: "midi"; text: qsTr("MIDI") }
            NavTile { objectName: "systemTile"; page: "system"; text: qsTr("SYSTEM") }
        }
    }
    // where a page stands
    Item { id: pageArea; x: navPanel.x + navPanel.width + 14; y: 8; width: parent.width - x - 14; height: parent.height - 16 }

    // ================================================= MIDI (R486_MI_SETUP)
    // Tobias 10-21 (mockups 1 + 6 approved): where QLC+ hears MIDI, the last message
    // (input only - the one feedback there is), LEARN, the list with CLEAR, CLEAR ALL (SURE?)
    SetPage
    {
        page: "midi"
        title: qsTr("MIDI CONTROLLER")
        sub: qsTr("Input only - nothing is sent back. A fader takes over when it passes the value on the screen.")
        Rectangle
        {
            id: midiPanel
            objectName: "midiPanel"
            width: parent.width; height: headH + (setupRoot.midiMap ? 8 + mapH : 36 + Math.max(1, rows.length) * 48)
            readonly property real headH: Math.max(56, midiStatus.height + 16)
            readonly property var rows: trackManager && trackManager.midiMappings ? trackManager.midiMappings : []
            readonly property string listen: trackManager && trackManager.midiListen ? trackManager.midiListen : ""
            // TRACK_APP_MIDIMAP_R611: the drawing, and a line for each learned control that is not on it
            readonly property real mapH: 448 + (mapRest > 0 ? 28 + mapRest * 20 : 0)
            readonly property int mapRest: setupRoot.midiMap && midiMapView.placed ? midiMapView.placed["_rest"].length : 0
            visible: setupRoot.midiOpen
            onVisibleChanged: if (visible && trackManager) trackManager.midiRefresh()
            color: "transparent"
            readonly property real cName: 190
            readonly property real cFrom: 300
            readonly property real cKind: 96

            Rectangle { width: parent.width; height: midiPanel.headH; radius: 10; color: "#202027" }
            // TRACK_APP_MIDIMAP_R611 (Tobias 11-14, forslag 9, mockup approved: "Ja byg 5 og 9"): MAP draws the Akai
            // MIDImix as it leaves the factory (knobs CC 16-31 / 46-61 three a strip, the strips' faders 19 23 27 31 49 53
            // 57 61, the master fader 62; MUTE notes 1 4 .. 22, REC ARM 3 6 .. 24, BANK LEFT 25, BANK RIGHT 26, SOLO 27) and
            // writes on each control what it does in TRACK - blue = learned, grey = not. Faders and knobs stand where the
            // controller last was. A control learned from somewhere else (a remapped MIDImix, another controller) is
            // listed under the drawing. LIST is the list as before
            TrackTile
            {
                objectName: "midiMapTile"
                x: parent.width - 8 - 130 - 24 - 90 - 8 - 90; y: 8; width: 90; height: 40
                label: qsTr("MAP"); active: setupRoot.midiMap; activeColor: "#4FA3E3"
                onTapped: setupRoot.midiMap = true
            }
            TrackTile
            {
                objectName: "midiListTile"
                x: parent.width - 8 - 130 - 24 - 90; y: 8; width: 90; height: 40
                label: qsTr("LIST"); active: !setupRoot.midiMap; activeColor: "#4FA3E3"
                onTapped: setupRoot.midiMap = false
            }
            Item
            {
                id: midiMapView
                objectName: "midiMapView"
                visible: setupRoot.midiMap
                x: 0; y: midiPanel.headH + 8; width: parent.width; height: midiPanel.mapH
                // the factory layout: CC / note -> place
                function placeOf(r)
                {
                    var knobs = [16, 20, 24, 28, 46, 50, 54, 58]
                    if (r.cc !== undefined && r.cc >= 0)
                    {
                        if (r.cc === 62) return "fm"
                        for (var s = 0; s < 8; s++)
                        {
                            var b = knobs[s]
                            if (r.cc >= b && r.cc <= b + 2) return "k" + (r.cc - b + 1) + "_" + (s + 1)
                            if (r.cc === b + 3) return "f" + (s + 1)
                        }
                        return ""
                    }
                    if (r.note !== undefined && r.note >= 0)
                    {
                        if (r.note === 25) return "bl"
                        if (r.note === 26) return "br"
                        if (r.note === 27) return "solo"
                        if (r.note >= 1 && r.note <= 24)
                        {
                            var strip = Math.floor((r.note - 1) / 3) + 1, which = (r.note - 1) % 3
                            if (which === 0) return "m" + strip
                            if (which === 2) return "r" + strip
                        }
                    }
                    return ""
                }
                readonly property var placed:
                {
                    var out = ({ "_rest": [] })
                    var rows = midiPanel.rows
                    for (var i = 0; i < rows.length; i++)
                    {
                        var k = placeOf(rows[i])
                        if (k === "" || out[k] !== undefined) out["_rest"].push(rows[i])
                        else out[k] = rows[i]
                    }
                    return out
                }
                readonly property real stripW: (width - 150) / 8
                readonly property color cOn: "#4FA3E3"
                readonly property color cOff: "#3A3A42"

                component Knob: Item
                {
                    property string key
                    readonly property var row: midiMapView.placed[key]
                    width: midiMapView.stripW; height: 50
                    Rectangle
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; width: 26; height: 26; radius: 13
                        color: "#1E1E22"; border.width: 2; border.color: row ? midiMapView.cOn : midiMapView.cOff
                        Rectangle
                        {
                            visible: !!row && row.at >= 0; width: 2; height: 9; color: "#FFFFFF"; x: 12; y: 3
                            transform: Rotation { origin.x: 1; origin.y: 10; angle: -135 + 2.7 * (row && row.at >= 0 ? row.at : 0) }
                        }
                    }
                    Text
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 30; width: parent.width - 4
                        horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                        text: row ? row.n : "-"; color: row ? setupRoot.cText : "#55555E"; font.pixelSize: 10; font.bold: !!row
                    }
                }
                component Pad: Item
                {
                    property string key
                    property string name
                    readonly property var row: midiMapView.placed[key]
                    width: midiMapView.stripW; height: 36
                    Rectangle
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; width: parent.width - 18; height: 22; radius: 4
                        color: row ? "#1B2A38" : "transparent"; border.width: 1; border.color: row ? midiMapView.cOn : midiMapView.cOff
                        Text
                        {
                            anchors.centerIn: parent; width: parent.width - 6; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                            text: row ? row.n : parent.parent.name; color: row ? setupRoot.cText : "#55555E"; font.pixelSize: 10; font.bold: !!row
                        }
                    }
                }
                component Slider: Item
                {
                    property string key
                    readonly property var row: midiMapView.placed[key]
                    width: midiMapView.stripW; height: 128
                    Rectangle { id: slot; anchors.horizontalCenter: parent.horizontalCenter; width: 4; height: 96; radius: 2; color: "#2E2E36" }
                    Rectangle
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; width: 30; height: 12; radius: 2
                        y: slot.y + (slot.height - height) * (1 - (row && row.at >= 0 ? row.at / 100 : 0))
                        color: row ? "#DADAE2" : "#3A3A42"; border.width: 1; border.color: row ? midiMapView.cOn : "#4A4A52"
                    }
                    Text
                    {
                        anchors.horizontalCenter: parent.horizontalCenter; y: 104; width: parent.width - 4
                        horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                        text: row ? row.n : "-"; color: row ? setupRoot.cText : "#55555E"; font.pixelSize: 11; font.bold: !!row
                    }
                }

                Rectangle { width: parent.width; height: 448; radius: 8; color: "#151518"; border.width: 1; border.color: "#2A2A30" }
                Text { x: 14; y: 8; text: qsTr("AKAI MIDIMIX"); color: "#6A6A74"; font.bold: true; font.pixelSize: 11; font.letterSpacing: 1.5 }
                Row
                {
                    x: midiMapView.width - 370; y: 8; spacing: 16
                    Row
                    {
                        spacing: 6
                        Rectangle { width: 10; height: 10; radius: 5; color: midiMapView.cOn; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: qsTr("learned"); color: "#9A9AA4"; font.pixelSize: 11 }
                    }
                    Row
                    {
                        spacing: 6
                        Rectangle { width: 10; height: 10; radius: 5; color: "transparent"; border.width: 1; border.color: "#5A5A64"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: qsTr("not learned - LEARN, tap a control, move it"); color: "#9A9AA4"; font.pixelSize: 11 }
                    }
                }
                Row
                {
                    x: 14; y: 30
                    Repeater
                    {
                        model: 8
                        Column
                        {
                            spacing: 2
                            Text { width: midiMapView.stripW; horizontalAlignment: Text.AlignHCenter; text: index + 1; color: "#55555E"; font.pixelSize: 10; font.bold: true }
                            Knob { key: "k1_" + (index + 1) }
                            Knob { key: "k2_" + (index + 1) }
                            Knob { key: "k3_" + (index + 1) }
                            Pad { key: "m" + (index + 1); name: qsTr("MUTE") }
                            Pad { key: "r" + (index + 1); name: qsTr("REC ARM") }
                            Slider { key: "f" + (index + 1) }
                        }
                    }
                    Item { width: 14; height: 1 }
                    Column
                    {
                        spacing: 2
                        Item { width: 120; height: 114 }
                        Pad { key: "bl"; name: qsTr("BANK LEFT"); width: 120 }
                        Pad { key: "br"; name: qsTr("BANK RIGHT"); width: 120 }
                        Pad { key: "solo"; name: qsTr("SOLO"); width: 120 }
                        Slider { key: "fm"; width: 120 }
                    }
                }
                // learned, but not on the drawing (a remapped MIDImix, another controller, a Program Change)
                Text
                {
                    visible: midiMapView.placed["_rest"].length > 0
                    x: 4; y: 458; text: qsTr("NOT ON THE DRAWING"); color: "#6A6A74"; font.bold: true; font.pixelSize: 11; font.letterSpacing: 1
                }
                Column
                {
                    x: 4; y: 478; spacing: 2
                    Repeater
                    {
                        model: midiMapView.placed["_rest"]
                        Text
                        {
                            width: midiMapView.width - 8; elide: Text.ElideRight; font.pixelSize: 13
                            text: "<b>" + modelData.n + "</b>  <font color='#4FA3E3'>" + modelData.f + "</font>"
                            textFormat: Text.StyledText; color: setupRoot.cText
                        }
                    }
                }
            }
            TrackTile
            {
                objectName: "midiLearnTile"
                x: parent.width - 8 - 130; y: 8; width: 130; height: 40
                label: qsTr("LEARN"); active: true; activeColor: setupRoot.cGo
                onTapped:
                {
                    if (!trackManager) return
                    trackManager.midiLearnStart()
                    // the controls are on the page: SETUP closes
                    if (setupRoot.host) setupRoot.host.setupOpen = false
                }
            }
            // where QLC+ hears MIDI
            Rectangle { x: 16; y: 14; width: 10; height: 10; radius: 5; color: (trackManager && trackManager.midiOk === true) ? "#6ECD82" : "#F05050" }   // TRACK_APP_FIX_R590 (#15)
            Column
            {
            id: midiStatus
            x: 36; y: 8; width: parent.width - x - 370; spacing: 2
            Text
            {
                objectName: "midiListen"
                width: parent.width; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight
                text: midiPanel.listen !== "" ? midiPanel.listen
                      : (typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true)   // TRACK_APP_NAME_R549
                        ? qsTr("No MIDI input patched in the show - patch your controller once in QLC+ under Inputs/Outputs and save the show")
                        : qsTr("No MIDI input patched in QLC+ - patch your controller under Inputs/Outputs (start QLC+ once without -k, then save the show)")
                color: midiPanel.listen !== "" ? setupRoot.cText : "#F05050"; font.pixelSize: 14; font.bold: midiPanel.listen === ""
            }
            Text
            {
                objectName: "midiLast"
                width: parent.width; elide: Text.ElideRight
                text: trackManager && trackManager.midiLast ? trackManager.midiLast : qsTr("Last heard: nothing yet")
                color: "#8A8A94"; font.pixelSize: 13
            }
            }
            Repeater
            {
                model: [ { x: 8, t: qsTr("CONTROL") }, { x: 8 + midiPanel.cName, t: qsTr("FROM YOUR CONTROLLER") },
                         { x: 8 + midiPanel.cName + midiPanel.cFrom, t: qsTr("KIND") },
                         { x: 8 + midiPanel.cName + midiPanel.cFrom + midiPanel.cKind, t: qsTr("NOW") } ]
                Text { visible: !setupRoot.midiMap   // TRACK_APP_MIDIMAP_R611
                       x: modelData.x; y: midiPanel.headH + 12; text: modelData.t; color: "#6A6A74"; font.bold: true; font.pixelSize: 11; font.letterSpacing: 1 }
            }
            Text
            {
                visible: midiPanel.rows.length === 0 && !setupRoot.midiMap   // TRACK_APP_MIDIMAP_R611
                x: 8; y: midiPanel.headH + 32; width: parent.width - 16; height: 38; verticalAlignment: Text.AlignVCenter
                text: qsTr("Nothing learned yet. Tap LEARN, tap a control on the page, then move a fader or press a button on your controller.")
                color: setupRoot.cDim; font.pixelSize: 14; elide: Text.ElideRight
            }
            ListView
            {
                visible: !setupRoot.midiMap      // TRACK_APP_MIDIMAP_R611
                y: midiPanel.headH + 32; width: parent.width; height: contentHeight
                clip: true
                interactive: false               // the page scrolls
                // R491_M_CLEAR_TAP: the rows by index - a new list (a mapped fader moving, 10 a second) rebuilt
                // every row, and a CLEAR under the finger died between press and release
                model: midiPanel.rows.length
                delegate: Rectangle
                {
                    id: mrow
                    readonly property var r: midiPanel.rows[index] || ({})
                    objectName: "midiRow:" + mrow.r.t
                    width: ListView.view.width; height: 48
                    color: "transparent"
                    Rectangle
                    {
                        anchors.fill: parent; anchors.bottomMargin: 4; radius: 10
                        color: "#202027"
                    }
                    Text { x: 8; width: midiPanel.cName - 12; y: 12; elide: Text.ElideRight
                           text: mrow.r.n; color: setupRoot.cText; font.bold: true; font.pixelSize: 14 }
                    Text { x: 8 + midiPanel.cName; width: midiPanel.cFrom - 12; y: 12; elide: Text.ElideRight
                           text: mrow.r.f; color: "#4FA3E3"; font.pixelSize: 14 }
                    Rectangle
                    {
                        x: 8 + midiPanel.cName + midiPanel.cFrom; y: 12
                        width: 70; height: 20; radius: 3; color: "transparent"; border.width: 1; border.color: "#4A4A52"
                        Text { anchors.centerIn: parent; text: mrow.r.k; color: setupRoot.cDim; font.bold: true; font.pixelSize: 11 }
                    }
                    Text { x: 8 + midiPanel.cName + midiPanel.cFrom + midiPanel.cKind; width: mrow.width - x - 112; y: 13
                           elide: Text.ElideRight; text: mrow.r.s; color: mrow.r.w ? "#E3B44F" : setupRoot.cDim; font.pixelSize: 13 }
                    TrackTile
                    {
                        objectName: "midiClear:" + mrow.r.t
                        anchors.right: parent.right; anchors.rightMargin: 8; y: 2
                        width: 92; height: 40; label: qsTr("CLEAR")
                        onTapped: if (trackManager) trackManager.midiClear(mrow.r.t)
                    }
                }
            }
        }
        Sect { title: qsTr("CAREFUL"); note: qsTr("two taps") }
        SetRow
        {
            name: qsTr("CLEAR ALL")
            help: qsTr("Every learned fader, knob and button is forgotten.")
            SureTile
            {
                objectName: "midiClearAll"
                text: qsTr("CLEAR ALL")
                enabled: midiPanel.rows.length > 0
                onConfirmed: if (trackManager) trackManager.midiClearAll()
            }
        }
    }

    // ================================================= LEARNED (R436_LEARNED): from the taps in RIG
    SetPage
    {
        page: "learned"
        title: qsTr("LEARNED")
        sub: qsTr("Each tap on a name in RIG teaches the engine what that kind of section should hold. It glides 10 % back to neutral every night.")

        // Do the thumbs count? Off by default. The verdicts are recorded
        // either way - this only decides whether they steer what gets
        // picked. Off is the honest starting point: nobody has looked at
        // the numbers yet, and a night should not go quiet because of a
        // score that has three votes behind it.
        SetRow
        {
            name: qsTr("RATINGS")
            help: qsTr("ON: your thumbs steer what the engine picks, and it learns from your taps in RIG. OFF: the thumbs are only written down.")
            OnOff
            {
                objectName: "ratingsTile"
                active: trackEngine ? trackEngine.ratingEnabled : false
                onTapped: if (trackEngine) trackEngine.ratingEnabled = !trackEngine.ratingEnabled
            }
        }
        Rectangle
        {
            id: learnedPanel
            objectName: "learnedPanel"
            width: parent.width; height: 30 + rows.length * 54 + 44
            readonly property var rows: trackEngine && setupRoot.learnedOpen ? trackEngine.tasteTable : []      // TRACK_APP_SETTINGS_R699: built when the page is opened
            visible: setupRoot.learnedOpen
            color: "transparent"
            readonly property var kinds: [ "break", "build", "normal", "drop" ]
            readonly property real nameW: 250
            readonly property real cellW: Math.max(120, Math.min(400, (width - nameW - 32 - 3 * 16) / 4))

            Repeater
            {
                model: learnedPanel.kinds
                Text
                {
                    x: 16 + learnedPanel.nameW + index * (learnedPanel.cellW + 16); y: 6
                    width: learnedPanel.cellW; horizontalAlignment: Text.AlignHCenter
                    text: modelData.toUpperCase(); color: setupRoot.cDim; font.bold: true; font.pixelSize: 13
                }
            }
            Repeater
            {
                model: learnedPanel.rows
                Item
                {
                    id: lrow
                    x: 16; y: 30 + index * 54
                    width: learnedPanel.width - 32; height: 46
                    readonly property var md: modelData ? modelData : ({ key: "", base: false, cells: [] })
                    Text
                    {
                        width: learnedPanel.nameW - 12; y: lrow.md.base ? 4 : 12; elide: Text.ElideRight
                        text: lrow.md.key; color: lrow.md.base ? "#4FA3E3" : setupRoot.cText; font.bold: true; font.pixelSize: 15
                    }
                    Text { visible: lrow.md.base === true; y: 26; text: qsTr("the base is never learned"); color: "#6A6A74"; font.pixelSize: 11 }
                    Repeater
                    {
                        model: 4
                        Rectangle
                        {
                            id: cell
                            objectName: "taste:" + learnedPanel.kinds[index] + ":" + lrow.md.key
                            readonly property real v: lrow.md.cells && lrow.md.cells.length > index ? lrow.md.cells[index] : 1.0
                            // 0 more often, 1 less often, 2 left out, 3 the base, 4 neutral
                            readonly property int kind: lrow.md.base === true ? 3 : (v < 0.60 ? 2 : (v < 0.995 ? 1 : (v > 1.005 ? 0 : 4)))
                            readonly property string label: cell.kind === 0 ? "▲  " + qsTr("more often") + "  " + cell.v.toFixed(2)
                                                          : cell.kind === 1 ? "▼  " + qsTr("less often") + "  " + cell.v.toFixed(2)
                                                          : cell.kind === 2 ? "✕  " + qsTr("LEFT OUT") + "  " + cell.v.toFixed(2)
                                                          : cell.kind === 3 ? qsTr("BASE") : "—  " + qsTr("neutral")
                            x: learnedPanel.nameW + index * (learnedPanel.cellW + 16)
                            width: learnedPanel.cellW; height: 46; radius: 6
                            color: cell.kind === 0 ? "#18341F" : cell.kind === 1 ? "#2E2416" : cell.kind === 2 ? "#3A1416"
                                 : cell.kind === 3 ? "#1E1E21" : "#28282E"
                            border.width: cell.kind === 3 ? 1 : 0
                            border.color: "#3A3A42"
                            Rectangle
                            {
                                visible: cell.kind < 3
                                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                                height: 4
                                color: cell.kind === 0 ? "#6ECD82" : cell.kind === 1 ? "#E3B44F" : "#E03030"
                            }
                            Text
                            {
                                anchors.centerIn: parent
                                width: parent.width - 10; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                                text: cell.label
                                color: cell.kind === 0 ? "#6ECD82" : cell.kind === 1 ? "#E3B44F" : cell.kind === 2 ? "#F05050"
                                     : cell.kind === 3 ? "#45698C" : "#6A6A74"
                                font.bold: cell.kind !== 4; font.pixelSize: 14
                            }
                            MouseArea
                            {
                                anchors.fill: parent
                                enabled: cell.kind < 3
                                onClicked: if (trackEngine) trackEngine.resetSectionTaste(learnedPanel.kinds[index], lrow.md.key)
                            }
                        }
                    }
                }
            }
            Text
            {
                x: 16; y: learnedPanel.height - 42; width: parent.width - 32; elide: Text.ElideRight
                text: qsTr("Tap a box = back to neutral (that box only).   ▲ above 1.0 = drawn more often.   ▼ under 1.0 = less often.   ✕ under 0.60 = left out (a wash out of breaks, the strobes not in front).")
                color: setupRoot.cDim; font.pixelSize: 12
            }
            Text
            {
                x: 16; y: learnedPanel.height - 22; width: parent.width - 32; elide: Text.ElideRight
                text: qsTr("Learns only with RATINGS on (now %1).").arg(trackEngine && trackEngine.ratingEnabled ? qsTr("ON") : qsTr("OFF"))
                      + "   " + ((trackEngine && trackEngine.tasteNight !== "") ? qsTr("Last glided back: %1.").arg(trackEngine.tasteNight) : "")
                      + "   " + qsTr("Your tap in RIG always wins over what it learned.")
                color: setupRoot.cDim; font.pixelSize: 12
            }
        }
        Sect { title: qsTr("CAREFUL"); note: qsTr("two taps") }
        SetRow
        {
            name: qsTr("RESET ALL")
            help: qsTr("Every box back to neutral. What it learned is gone.")
            SureTile
            {
                objectName: "tasteResetAll"
                text: qsTr("RESET ALL")
                onConfirmed: if (trackEngine) trackEngine.resetSectionTaste("", "")
            }
        }
    }

    // ================================================= LAB (R436_LAB_MENU, Tobias 10-12: "lav laser-lab om til at
    // hedde LAB"). A lab opens with SHOW OFF only (its OPEN says so)
    SetPage
    {
        page: "lab"
        title: qsTr("LAB")
        sub: qsTr("One lamp type at a time - see every look on the rig, keep it or not.")
        Column
        {
            id: labMenu
            objectName: "labMenu"
            width: parent.width; spacing: 6
            readonly property bool showOn: trackManager ? trackManager.autoRun : false
            // R440_BARS_LAB: each card from its own summary (strobes [0], bars [1])
            readonly property var sums: trackEngine && setupRoot.page === "lab" ? trackEngine.slabSummaries : []
            function sum(kind, field, dflt) { return (sums.length > kind && sums[kind][field] !== undefined) ? sums[kind][field] : dflt }

            Sect { title: qsTr("THE LABS"); note: qsTr("SHOW OFF only") }
            LabCard
            {
                name: qsTr("LASER LAB")
                showOn: labMenu.showOn
                sub: qsTr("The animation laser")
                can: trackEngine ? trackEngine.labAvailable : false
                line1: qsTr("%1 approved looks").arg(trackEngine ? trackEngine.labApprovedCount : 0)
                line2: trackEngine && trackEngine.labMessage !== "" ? trackEngine.labMessage
                       : qsTr("height held at yours · no tilt toward the room")
                openName: "labOpen:laser"
                onOpen: if (trackEngine) trackEngine.labOpen()
            }
            LabCard
            {
                name: qsTr("STROBE LAB")
                showOn: labMenu.showOn
                sub: labMenu.sum(0, "group", "") !== ""
                     ? labMenu.sum(0, "group", "") + "  ·  " + labMenu.sum(0, "lamps", 0) + " " + qsTr("lamps") : qsTr("The strobes")
                can: labMenu.sum(0, "available", false)
                line1: qsTr("%1 calm break  ·  %2 groove  ·  %3 drop").arg(labMenu.sum(0, "counts", [0, 0, 0])[0]).arg(labMenu.sum(0, "counts", [0, 0, 0])[1]).arg(labMenu.sum(0, "counts", [0, 0, 0])[2])
                line2: trackEngine && trackEngine.slabKind === 0 && trackEngine.slabMessage !== "" ? trackEngine.slabMessage
                       : qsTr("✕ %1 banned  ·  ✓ %2 kept").arg(labMenu.sum(0, "banned", 0)).arg(labMenu.sum(0, "good", 0))
                openName: "labOpen:strobe"
                onOpen: if (trackEngine) trackEngine.slabOpenKind(0)
            }
            // R440_BARS_LAB
            LabCard
            {
                name: qsTr("BARS LAB")
                showOn: labMenu.showOn
                sub: labMenu.sum(1, "group", "") !== ""
                     ? labMenu.sum(1, "group", "") + "  ·  " + labMenu.sum(1, "lamps", 0) + " " + qsTr("bars") : qsTr("The laser bars")
                can: labMenu.sum(1, "available", false)
                line1: qsTr("%1 break  ·  %2 groove  ·  %3 drop").arg(labMenu.sum(1, "counts", [0, 0, 0])[0]).arg(labMenu.sum(1, "counts", [0, 0, 0])[1]).arg(labMenu.sum(1, "counts", [0, 0, 0])[2])
                line2: trackEngine && trackEngine.slabKind === 1 && trackEngine.slabMessage !== "" ? trackEngine.slabMessage
                       : qsTr("✕ %1 banned  ·  ✓ %2 kept").arg(labMenu.sum(1, "banned", 0)).arg(labMenu.sum(1, "good", 0))
                openName: "labOpen:bars"
                onOpen: if (trackEngine) trackEngine.slabOpenKind(1)
            }
            // R440_COLOUR_LAB
            LabCard
            {
                name: qsTr("COLOUR LAB")
                showOn: labMenu.showOn
                sub: qsTr("Every lamp type, one colour at a time")
                can: trackEngine ? trackEngine.clabColours.length > 0 : false
                line1: qsTr("how bright each group is IN each colour")
                line2: trackEngine && trackEngine.clabMessage !== "" ? trackEngine.clabMessage
                       : trackEngine && trackEngine.clabChanges > 0 ? qsTr("%1 levels set by you").arg(trackEngine.clabChanges)   // R542_CLAB_CARD
                                                                 : qsTr("every colour as it has always been")
                openName: "labOpen:colour"
                onOpen: if (trackEngine) trackEngine.clabOpen()
            }

            Sect { title: qsTr("CHECKS"); note: qsTr("any time - SHOW ON is fine") }
            // R467_MIC_CHECK: only listens, so SHOW ON is fine
            LabCard
            {
                name: qsTr("MIC CHECK")
                showOn: false
                sub: qsTr("This PC's microphone")
                can: true
                line1: qsTr("the level, 16 bands, the room's shape against the track")
                line2: trackEngine && trackEngine.micRecs.length > 0 ? qsTr("%1 recordings tonight").arg(trackEngine.micRecs.length)
                                                                    : qsTr("only listens - nothing on the rig changes")
                openName: "labOpen:mic"
                onOpen: if (trackEngine) trackEngine.micOpen()
            }
            // R470_SYNC: the light against the sound - live, the show on is fine
            LabCard
            {
                name: qsTr("SYNC")
                showOn: false
                sub: qsTr("Is the light on time with the sound?")
                can: true
                line1: qsTr("two rounds of 16 taps with the music playing")
                line2: trackEngine && trackEngine.syncOffset !== 0 ? qsTr("the light is moved %1 ms").arg((trackEngine.syncOffset > 0 ? "+" : "") + trackEngine.syncOffset)
                                                                 : qsTr("the light runs as it always did (0 ms)")
                openName: "labOpen:sync"
                onOpen: if (trackEngine) trackEngine.syncOpen()
            }
        }
    }

    // ================================================= CACHE: which tracks are known, hand-corrected
    // or automatic, and a way to forget one (re-analyse next time)
    Item
    {
        visible: setupRoot.cacheOpen
        anchors.fill: pageArea
        PageHead
        {
            title: qsTr("CACHE")
            sub: !trackManager ? ""
                              : (trackManager.connected === false
                                 ? ((typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true) ? qsTr("TRACK's CDJ reader is not running - the cache lives there")   // TRACK_APP_UI_R548
                                                                   : qsTr("Beat Link Trigger is not connected - the cache lives there"))
                                 : ((typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true) ? qsTr("%1 tracks in the cache - MANUAL ones are your corrections and never re-analysed").arg(trackManager.cacheList.length)
                                                                   : qsTr("%1 tracks in BLT's cache - MANUAL ones are your corrections and never re-analysed").arg(trackManager.cacheList.length)))
            TrackTile
            {
                objectName: "cacheRefresh"
                width: 130; height: 40
                label: qsTr("REFRESH")
                onTapped: if (trackManager) trackManager.requestCache()
            }
        }
        Rectangle
        {
            y: 48; width: parent.width; height: parent.height - y - 98          // TRACK_APP_CACHE_R557: the whole page
            color: "transparent"

            ColumnLayout
            {
                anchors.fill: parent
                spacing: 4

                ListView
                {
                    id: cacheView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    boundsBehavior: Flickable.StopAtBounds
                    // TRACK_APP_FIX_R701: a new list puts a ListView back at the top - after every FORGET, and when the reader sent
                    // one on its own. It stays on the track that stood on top (or the place, if that one is gone)
                    property var rows: []
                    readonly property bool shown: setupRoot.cacheOpen          // TRACK_APP_SPEED_R571: nothing while it is not shown
                    onShownChanged: take()
                    Component.onCompleted: take()
                    function take()
                    {
                        var i = contentY > 0 ? indexAt(10, contentY + 1) : -1, it = i >= 0 ? itemAtIndex(i) : null
                        var kept = !!it, off = it ? contentY - it.y : 0, title = it && rows[i] ? rows[i].title : ""
                        rows = shown && trackManager ? trackManager.cacheList : []
                        if (!kept || rows.length === 0) return
                        for (var k = 0; k < rows.length; k++)
                            if (rows[k].title === title) { i = k; break }
                        positionViewAtIndex(Math.min(i, rows.length - 1), ListView.Beginning)
                        contentY = Math.max(originY, Math.min(contentY + off, originY + Math.max(0, contentHeight - height)))
                    }
                    Connections { target: trackManager; function onCacheChanged() { cacheView.take() } }
                    model: rows

                    // A date line above the first row of each day. cacheList is
                    // a plain list, not a model with roles, so ListView's own
                    // `section` cannot see into it - the delegate compares its
                    // own day with the row above instead. BLT sends the list
                    // newest first, so the days come out in order by themselves.
                    delegate: Column
                    {
                        width: ListView.view.width
                        // a model reset re-evaluates the bindings below while
                        // the row is already gone; without a fallback that is a
                        // TypeError per binding per row, on every reset.
                        property var md: modelData ? modelData
                                                   : ({ title: "", flags: 0, manual: false, playedAt: 0 })

                        function dayOf(ms)
                        {
                            if (!ms || ms <= 0) return ""
                            return Qt.formatDate(new Date(ms), "yyyy-MM-dd")
                        }
                        property string thisDay: dayOf(md.playedAt)
                        // "\u0000" and not "": an entry with no play time has
                        // an empty day, and the first of THOSE needs its heading
                        // too - comparing against "" would swallow it.
                        property string prevDay:
                            (index > 0 && cacheView.rows[index - 1])
                                ? dayOf(cacheView.rows[index - 1].playedAt)
                                : "\u0000"

                        Text
                        {
                            width: parent.width
                            visible: thisDay !== prevDay
                            height: visible ? 24 : 0
                            verticalAlignment: Text.AlignBottom
                            leftPadding: 2; bottomPadding: 3
                            text:
                            {
                                if (thisDay === "")
                                    return qsTr("earlier - no play time recorded")
                                var today = Qt.formatDate(new Date(), "yyyy-MM-dd")
                                var y = new Date(); y.setDate(y.getDate() - 1)
                                if (thisDay === today) return qsTr("today")
                                if (thisDay === Qt.formatDate(y, "yyyy-MM-dd")) return qsTr("yesterday")
                                return thisDay
                            }
                            color: "#8A8A94"
                            font.bold: true
                            font.pixelSize: 12
                        }

                        Rectangle
                        {
                        width: parent.width
                        height: 48
                        color: (setupRoot.trackApp ? "#202027" : "#1F1F1F")
                        radius: setupRoot.trackApp ? 8 : 3

                        RowLayout
                        {
                            anchors.fill: parent
                            anchors.margins: 4
                            anchors.leftMargin: 16
                            spacing: 8

                            Text
                            {
                                Layout.fillWidth: true
                                text: md.title
                                color: setupRoot.cText
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            Text
                            {
                                Layout.preferredWidth: 70
                                text: md.flags + " " + qsTr("flags")
                                color: setupRoot.cDim
                                font.pixelSize: 12
                            }
                            Rectangle
                            {
                                Layout.preferredWidth: 72
                                Layout.preferredHeight: 22
                                radius: 11
                                color: md.manual ? "#4FA3E3" : (setupRoot.trackApp ? "#2A2A33" : "#3A3A3A")
                                Text
                                {
                                    anchors.centerIn: parent
                                    text: md.manual ? qsTr("MANUAL") : qsTr("AUTO")
                                    color: md.manual ? "#101010" : "#AAAAAA"
                                    font.bold: true
                                    font.pixelSize: 10
                                }
                            }
                            // two taps, and a target a finger can hit: this
                            // throws away the flags for that track for good,
                            // and it sits in a list the operator flicks
                            SureTile
                            {
                                Layout.preferredWidth: 100
                                Layout.preferredHeight: 40
                                text: qsTr("FORGET")
                                onConfirmed: if (trackManager) trackManager.forgetTrack(md.title)
                            }
                        }
                        }
                    }
                }
            }
        }
        Column
        {
            width: parent.width; anchors.bottom: parent.bottom; spacing: 6
            Sect { title: qsTr("CAREFUL"); note: qsTr("two taps") }
            // two taps, like RE-GUESS: one throws away every analysis
            // of the night, rekordbox' too (runde 209)
            SetRow
            {
                name: qsTr("FORGET ALL")
                help: qsTr("Every automatic analysis is thrown away, rekordbox' too. MANUAL ones stay.")
                SureTile
                {
                    objectName: "forgetAuto"
                    width: 210
                    text: qsTr("FORGET ALL AUTOMATIC")
                    onConfirmed: if (trackManager) trackManager.forgetAutomatic()
                }
            }
        }
    }

    // ================================================= SHOW
    SetPage
    {
        page: "show"
        title: qsTr("SHOW")
        sub: qsTr("Which lamps play, and how the show behaves.")

        Sect { title: qsTr("GROUPS"); note: setupRoot.trackApp ? qsTr("two taps: on / off  ·  press and hold: BASE, the lamps that are always lit")   // TRACK_APP_SETUP_R550
                                                              : qsTr("tap: on / off  ·  press and hold: BASE, the lamps that are always lit") }   // runde 234 changed the tap (fixed runde 248)
        // ------------------------------------------------- groups
        RowLayout
        {
            width: parent.width; height: 60
            spacing: 6

            Repeater
            {
                // the property's own NOTIFY is tableChanged: no extra trigger
                model: trackEngine ? trackEngine.groups : []

                Rectangle
                {
                    id: groupTile
                    // the model is rebuilt on every tableChanged, and a
                    // delegate can evaluate its bindings while modelData is
                    // already gone: read it once, through a stand-in
                    property var g: modelData ? modelData
                                  : ({ key: "", base: false, enabled: false,
                                       fixtures: 0, colours: 0, motions: 0, dimmer: false })
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: setupRoot.trackApp ? 8 : 3
                    // TRACK_APP_SETUP_R550: the first tap only asks (SURE?), the second within 4 s switches
                    property bool armed: false
                    Timer { id: groupArm; interval: 4000; onTriggered: groupTile.armed = false }
                    color: armed ? "#3C2E12" : (g.base ? "#2A3F55" : (g.enabled ? (setupRoot.trackApp ? "#2A2A33" : "#333333") : (setupRoot.trackApp ? "#202027" : "#1F1F1F")))
                    border.width: armed || g.base ? 2 : (setupRoot.trackApp ? 0 : 1)
                    border.color: armed ? "#E3B44F" : (g.base ? "#4FA3E3" : (g.enabled ? (setupRoot.trackApp ? "#5E5E68" : "#666666") : (setupRoot.trackApp ? "#2A2A33" : "#333333")))

                    Column
                    {
                        anchors.centerIn: parent
                        spacing: 1

                        Text
                        {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(implicitWidth, groupTile.width - 10)   // TRACK_APP_FIX_R568: inside the tile
                            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 9; horizontalAlignment: Text.AlignHCenter
                            text: groupTile.armed ? (groupTile.g.enabled ? qsTr("SURE? - TAP AGAIN TO SWITCH OFF") : qsTr("SURE? - TAP AGAIN TO SWITCH ON"))
                                  : groupTile.g.key
                                  + (groupTile.g.base ? "  · BASE" : (groupTile.g.enabled ? "" : "  · OFF"))
                            color: groupTile.g.enabled ? setupRoot.cText : (setupRoot.trackApp ? "#5E5E68" : "#666666")
                            font.bold: true
                            font.pixelSize: 12
                        }
                        Text
                        {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: groupTile.g.fixtures + " fx · "
                                  + groupTile.g.colours + " col · "
                                  + groupTile.g.motions + " mot · "
                                  + (groupTile.g.dimmer ? qsTr("dimmer") : qsTr("NO DIMMER"))
                            color: groupTile.g.dimmer ? setupRoot.cDim : "#E36B6B"
                            font.pixelSize: 10
                        }
                    }

                    // tap: ON <-> OFF. Press and hold: BASE (or back to the
                    // automatic base) - one tap made the Minis the base by
                    // accident (runde 234). The base group is always lit; the
                    // others are effects added on top as the evening rises.
                    MouseArea
                    {
                        anchors.fill: parent
                        onClicked:
                        {
                            if (!trackEngine || !groupTile.g.key)
                                return
                            if (setupRoot.trackApp && groupTile.armed === false)
                            {
                                groupTile.armed = true
                                setupRoot.sureAsk()
                                groupArm.restart()
                                return
                            }
                            if (setupRoot.trackApp && setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                            groupTile.armed = false
                            trackEngine.cycleGroup(groupTile.g.key)
                        }
                        onPressAndHold: if (trackEngine && groupTile.g.key) trackEngine.toggleBase(groupTile.g.key)
                    }
                }
            }
        }
        Sect { title: qsTr("COLOUR") }
        // runde 189: by default the ENERGY fader picks the hold - gliding
        // 64 -> 8 bars since runde 291. A bars tile fixes it (the override
        // Tobias asked for); tap the lit tile again (or ENERGY) to give it
        // back to the fader.
        SetRow
        {
            name: qsTr("COLOUR HOLDS FOR")
            help: qsTr("ENERGY: the fader picks it, from 64 bars when it is low to 8 when it is high. A number of bars stays until you tap it again.")
            TrackTile
            {
                width: 90; height: 40
                label: qsTr("ENERGY")
                active: trackEngine ? trackEngine.holdAuto : false
                activeColor: "#4FA3E3"
                onTapped: if (trackEngine) trackEngine.holdAuto = true
            }
            Repeater
            {
                // 8 added 2026-09-15 on Tobias' ask: "lav en ny knap saa vi
                // kan skifte sceneskift til hvert 8 bar ogsaa". setHoldBars()
                // already bounds to 4..128, so the value itself needed nothing.
                model: [ 8, 16, 32, 64 ]
                TrackTile
                {
                    width: 74; height: 40
                    label: modelData + qsTr(" bars")
                    active: trackEngine ? (trackEngine.holdAuto === false && trackEngine.holdBars === modelData) : false
                    activeColor: "#4FA3E3"
                    onTapped: {
                        if (!trackEngine)
                            return
                        if (active)
                            trackEngine.holdAuto = true
                        else
                            trackEngine.holdBars = modelData
                    }
                }
            }
        }
        SetRow
        {
            name: qsTr("ACCENT COLOUR")
            help: qsTr("In a drop one group of lamps gets a second colour.")
            OnOff
            {
                objectName: "accentTile"
                active: trackEngine ? trackEngine.accent : false
                onTapped: if (trackEngine) trackEngine.accent = !trackEngine.accent
            }
        }

        Sect { title: qsTr("BREAKS AND CLOSING") }
        // ------------------------------------------------- R536_UI_ROW
        // Tobias 11-02 ("tilfoej en knap i advanced (default off), jeg kan slaa det til og fra paa"; mockup approved
        // the same day): BREAK STABS - quiet breaks from 80 %: a random strobe head blinks on each sharp sound,
        // in the room colour. One tap on, one tap off; kept for the next time.
        SetRow
        {
            objectName: "breakStabsRow"
            name: qsTr("BREAK STABS")
            helpName: "breakStabsSub"
            help: qsTr("From 75 % ENERGY: one strobe lamp blinks on each sudden jump in a break, and on the big hits in a drop.")
            OnOff
            {
                objectName: "breakStabsTile"
                active: trackEngine ? trackEngine.breakStabs === true : false
                onTapped: if (trackEngine) trackEngine.breakStabs = !trackEngine.breakStabs
            }
        }
        // the closing sequence (runde 211): the last five minutes to
        // closing bring the room to dark and the hazer off. Off until
        // switched on since R458_CLOSING_OFF - LAST TRACK is the DJ's end
        SetRow
        {
            name: qsTr("CLOSING SEQUENCE")
            help: qsTr("The last 5 minutes before closing time take the light down to dark by themselves. Only while ENERGY BY CLOCK is on.")
            OnOff
            {
                objectName: "closingTile"
                active: trackEngine ? trackEngine.closingSequence : false
                onTapped: if (trackEngine) trackEngine.closingSequence = !trackEngine.closingSequence
            }
        }

        Sect { title: qsTr("NOW") }
        SetRow { name: qsTr("RUNNING"); helpName: "runningText"; help: trackEngine ? trackEngine.report : "" }
    }

    // ================================================= ALL PROGRAMMES (SHOW ALL before TRACK_APP_SETTINGS_R699)
    Item
    {
        id: progPage
        visible: setupRoot.fullList
        anchors.fill: pageArea
        readonly property real roleW: width >= 1400 ? 110 : 90
        PageHead
        {
            title: qsTr("ALL PROGRAMMES")
            sub: qsTr("What does each look do? One tap per row.")
            // SAVED_LOOKS_SETUP (not in the TRACK app: YOUR LOOKS has them, TRACK_APP_LIST_R557)
            TrackTile
            {
                objectName: "savedLooksSetup"
                visible: setupRoot.host && setupRoot.host.savedUiAvailable === true && !setupRoot.trackApp ? true : false
                width: 150; height: 40
                label: qsTr("SAVED LOOKS")
                onTapped: if (setupRoot.host) setupRoot.host.savedFavoritesOpen = true
            }
            Rectangle
            {
                width: 260; height: 40
                color: (setupRoot.trackApp ? "#0E0E11" : "#1B1B1B")
                radius: setupRoot.trackApp ? 8 : 3
                TextInput
                {
                    id: filterInput
                    anchors.fill: parent
                    anchors.margins: 10
                    anchors.rightMargin: 44
                    verticalAlignment: TextInput.AlignVCenter
                    color: setupRoot.cText
                    font.pixelSize: 14
                    clip: true
                    onTextChanged: setupRoot.filter = text.toLowerCase()
                }
                Text
                {
                    anchors.fill: parent
                    anchors.margins: 10
                    verticalAlignment: Text.AlignVCenter
                    visible: filterInput.text.length === 0
                    text: qsTr("search a name, a group, a colour…")
                    color: (setupRoot.trackApp ? "#5E5E68" : "#666666")
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
                // EDIT fills the search in; without this only a keyboard could empty it
                TrackTile
                {
                    objectName: "searchClear"
                    visible: filterInput.text.length > 0
                    anchors.right: parent.right; width: 40; height: 40
                    label: "✕"
                    onTapped: filterInput.text = ""
                }
            }
            Text { height: 40; leftPadding: 8; verticalAlignment: Text.AlignVCenter; text: qsTr("HIDDEN TOO"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
            OnOff
            {
                objectName: "hiddenTile"
                active: trackEngine ? trackEngine.showAll : false
                onTapped: if (trackEngine) trackEngine.showAll = !trackEngine.showAll
            }
        }

        // ------------------------------------------------- role legend: over the list's own columns
        Row
        {
            id: roleHead
            y: 48; anchors.right: parent.right; anchors.rightMargin: 4; spacing: 4
            Repeater
            {
                model: trackEngine ? trackEngine.roleCount : 0
                Column
                {
                    width: progPage.roleW; spacing: 4
                    Rectangle { width: parent.width; height: 3; color: setupRoot.roleColor(index) }
                    Text
                    {
                        width: parent.width; wrapMode: Text.WordWrap
                        text: trackEngine ? trackEngine.roleHint(index) : ""
                        color: setupRoot.cDim; font.pixelSize: 10
                    }
                }
            }
            Column
            {
                width: 100; spacing: 4
                Rectangle { width: parent.width; height: 3; color: "#E3B44F" }
                Text { width: parent.width; wrapMode: Text.WordWrap; text: qsTr("energy: 1 any, 2 groove, 3 drop only"); color: setupRoot.cDim; font.pixelSize: 10 }
            }
            Text { topPadding: 7; width: 180; wrapMode: Text.WordWrap; text: qsTr("your thumbs  ·  BAN: never again (two taps)  ·  –: no role"); color: setupRoot.cDim; font.pixelSize: 10 }
        }

        // ------------------------------------------------- function rows
        ListView
        {
            id: funcList
            objectName: "funcList"
            y: 48 + roleHead.height + 6; width: parent.width; height: parent.height - y
            clip: true
            spacing: 3
            boundsBehavior: Flickable.StopAtBounds

            model:
            {
                var all = setupRoot.allRows
                if (setupRoot.filter === "")
                    return all

                var out = []
                for (var i = 0; i < all.length; i++)
                {
                    var row = all[i]
                    if (row.name.toLowerCase().indexOf(setupRoot.filter) >= 0
                        || row.path.toLowerCase().indexOf(setupRoot.filter) >= 0
                        || row.group.toLowerCase().indexOf(setupRoot.filter) >= 0
                        || row.colour.indexOf(setupRoot.filter) >= 0)
                        out.push(row)
                }
                return out
            }

            delegate: Rectangle
            {
                id: funcRow
                width: funcList.width
                height: 48
                color: (modelData && modelData.hidden) ? (setupRoot.trackApp ? "#17171C" : "#181818") : (setupRoot.trackApp ? "#202027" : "#1F1F1F")
                radius: setupRoot.trackApp ? 8 : 3

                // a model reset can re-evaluate these while the row is gone
                property int rowRole: modelData ? modelData.role : -1
                property int rowStars: modelData ? modelData.stars : 0
                property var rowId: modelData ? modelData.id : 0
                property var md: modelData ? modelData
                                           : ({ hidden: false, role: -1, stars: 0, id: 0,
                                                colour: 0, name: "", group: "", path: "",
                                                banned: false, rateUp: 0, rateDown: 0,
                                                generated: false })

                RowLayout
                {
                    anchors.fill: parent
                    anchors.margins: 4
                    spacing: 4

                    Rectangle
                    {
                        Layout.preferredWidth: 10
                        Layout.fillHeight: true
                        radius: 2
                        color: setupRoot.swatch(md.colour)
                        visible: true
                    }

                    ColumnLayout
                    {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 0

                        Text
                        {
                            Layout.fillWidth: true
                            text: md.name
                            color: md.hidden ? "#888888" : setupRoot.cText
                            font.pixelSize: 14
                            elide: Text.ElideRight
                        }
                        Text
                        {
                            Layout.fillWidth: true
                            text: md.group
                                  + (md.path.length > 0 ? "   ·   " + md.path : "")
                            color: "#6A6A6A"
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }

                    Repeater
                    {
                        model: trackEngine ? trackEngine.roleCount : 0

                        // fixed width: a finger-sized target whatever the name column does
                        TrackTile
                        {
                            Layout.preferredWidth: progPage.roleW
                            Layout.minimumWidth: Layout.preferredWidth
                            Layout.maximumWidth: Layout.preferredWidth
                            Layout.fillHeight: true
                            label: setupRoot.roleShort(index)
                            active: funcRow.rowRole === index
                            activeColor: setupRoot.roleColor(index)
                            onTapped: if (trackEngine) trackEngine.assignRole(funcRow.rowId, index)
                        }
                    }

                    // energy stars: when a motion may run. Guessed from its
                    // tempo and name; tap to overrule.
                    Row
                    {
                        Layout.preferredWidth: 100
                        Layout.minimumWidth: 100
                        Layout.maximumWidth: 100
                        Layout.fillHeight: true
                        spacing: 2
                        opacity: funcRow.rowRole === 1 ? 1 : 0      // TRACK_APP_SETTINGS_R699: the place stays, so the columns stand straight
                        enabled: funcRow.rowRole === 1

                        Repeater
                        {
                            model: 3

                            TrackTile
                            {
                                width: 32
                                height: parent.height
                                label: "★"
                                active: index < funcRow.rowStars
                                activeColor: "#E3B44F"
                                onTapped: if (trackEngine) trackEngine.setStars(funcRow.rowId, index + 1)
                            }
                        }
                    }

                    // What the thumbs have said about this one. Blank until
                    // there is anything, so 700 rows do not all shout "0 / 0".
                    Text
                    {
                        Layout.preferredWidth: 54
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        Layout.fillHeight: true
                        text: (md.rateUp > 0 ? "+" + md.rateUp : "")
                              + (md.rateDown > 0 ? " -" + md.rateDown : "")
                        color: md.rateUp >= md.rateDown ? "#7ED07E" : "#E36B6B"
                        font.pixelSize: 12
                    }

                    // Never again. Two taps, like RE-GUESS: it is not a thing
                    // to hit by accident on the way past, and unlike a role it
                    // survives every re-guess there is.
                    TrackTile
                    {
                        id: banTile
                        property bool armed: false
                        property bool isBanned: md.banned === true
                        Layout.preferredWidth: 66
                        Layout.fillHeight: true
                        // not on the engine's own scenes: it would leave the
                        // group without a colour, and setBanned() refuses
                        // anyway - a button that does nothing is worse than
                        // no button
                        enabled: funcRow.rowRole >= 0 && md.generated !== true
                        label: armed ? qsTr("SURE?") : (isBanned ? qsTr("BANNED") : qsTr("BAN"))
                        active: armed || isBanned
                        activeColor: armed ? "#E3B44F" : "#B03030"
                        opacity: !enabled ? 0 : (isBanned ? 1.0 : 0.55)
                        onTapped:
                        {
                            if (trackEngine === null) return
                            // un-banning is harmless, so it needs no arming
                            if (isBanned) { trackEngine.setBanned(funcRow.rowId, false); return }
                            if (armed === false) { armed = true; setupRoot.sureAsk(); banArm.restart(); return }
                            if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                            armed = false
                            trackEngine.setBanned(funcRow.rowId, true)
                        }
                        Timer { id: banArm; interval: 4000; onTriggered: banTile.armed = false }
                    }

                    TrackTile
                    {
                        Layout.preferredWidth: 52
                        Layout.minimumWidth: 52
                        Layout.maximumWidth: 52
                        Layout.fillHeight: true
                        label: "–"
                        active: funcRow.rowRole < 0
                        onTapped: if (trackEngine) trackEngine.assignRole(funcRow.rowId, -1)
                    }
                }
            }
        }
    }

    // ================================================= YOUR LOOKS
    Item
    {
        visible: setupRoot.listMine
        anchors.fill: pageArea
        PageHead
        {
            title: qsTr("YOUR LOOKS"); sub: qsTr("What you saved, and what you changed by hand.")
            // R462_FULLSCREEN (Tobias 10-15): the window in and out of full screen -
            // kiosk (-k) has no menu, so this is the way out without Alt+F4. SETUP closes with the top bar's CLOSE.
            // TRACK_APP_SETTINGS_R699 (Tobias 12-23): a plain button, on the page SETUP opens on - two taps from the show
            TrackTile
            {
                objectName: "fullscreenTile"
                width: 190; height: 40
                readonly property bool on: Window.window ? Window.window.visibility === Window.FullScreen : false
                label: on ? qsTr("EXIT FULLSCREEN") : qsTr("FULLSCREEN")
                onTapped: if (typeof qlcplus !== "undefined" && qlcplus) qlcplus.toggleFullscreen()
            }
        }

        // ------------------------------------------------- TRACK_APP_LIST_R557: SAVED LOOKS + YOUR CHANGES
        // Tobias 11-04 (mockup approved): SETUP opens on what is his - the saved looks (newest first,
        // NEXT queues one for its section, REMOVE two taps) and the programmes he changed (a role, energy stars,
        // a ban, a thumb - newest first; EDIT opens it in ALL PROGRAMMES, RESET two taps gives it back)
        Flickable
        {
            id: handList
            objectName: "handList"
            y: 48; width: parent.width; height: parent.height - y
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            contentHeight: handCol.height
            readonly property var looks: trackEngine && setupRoot.listMine && trackEngine.savedLooks ? trackEngine.savedLooks : []   // TRACK_APP_FIX_R701: only on this page

            Column
            {
                id: handCol
                width: handList.width
                spacing: 6

                Sect { title: qsTr("SAVED LOOKS"); note: qsTr("newest first · NEXT plays it at its next section") }
                Text
                {
                    visible: handList.looks.length === 0
                    leftPadding: 12
                    text: qsTr("No saved looks yet - thumbs up on the Track page keeps the look that plays")
                    color: "#6E6E78"; font.pixelSize: 13
                }
                Repeater
                {
                    model: handList.looks
                    Rectangle
                    {
                        id: lookRow
                        objectName: "handLook:" + index
                        width: handCol.width
                        height: 48
                        readonly property bool wide: width >= 1400       // TRACK_APP_SETTINGS_R699: the columns at 1280 / 1366
                        radius: 10
                        color: "#202027"
                        property bool armed: false
                        Timer { id: lookArm; interval: 4000; onTriggered: lookRow.armed = false }
                        Text
                        {
                            x: 16; width: lookRow.wide ? 300 : 230; anchors.verticalCenter: parent.verticalCenter
                            text: modelData.name || ""; color: "#E6E6EA"; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight
                        }
                        Rectangle
                        {
                            x: lookRow.wide ? 330 : 256; anchors.verticalCenter: parent.verticalCenter
                            width: 64; height: 22; radius: 8
                            readonly property string sec: (modelData.section || "").toUpperCase()
                            color: sec === "DROP" ? "#402126" : (sec === "BREAK" ? "#183148" : "#303039")
                            Text { anchors.centerIn: parent; text: parent.sec; color: parent.sec === "DROP" ? "#FF9299" : (parent.sec === "BREAK" ? "#7EC5FF" : "#C0C0CE"); font.bold: true; font.pixelSize: 11 }
                        }
                        Text
                        {
                            x: lookRow.wide ? 412 : 334; width: parent.width - x - 284; anchors.verticalCenter: parent.verticalCenter
                            text: (modelData.title || "") + (modelData.groups && modelData.groups.length ? "  ·  " + modelData.groups.join(" · ") : "")
                            color: "#A0A0AA"; font.pixelSize: 12; elide: Text.ElideRight
                        }
                        TrackTile
                        {
                            objectName: "handLookNext:" + index
                            x: parent.width - 264; anchors.verticalCenter: parent.verticalCenter
                            width: 140; height: 40
                            enabled: modelData.canQueue === true
                            active: modelData.queued === true
                            activeColor: "#6ECD82"
                            label: active ? qsTr("QUEUED") : (enabled ? qsTr("NEXT ") + (modelData.section || "").toUpperCase() : (modelData.reason || qsTr("NO NEXT")))
                            onTapped: if (trackEngine && enabled) trackEngine.queueSavedLook(modelData.id)
                        }
                        TrackTile
                        {
                            objectName: "handLookRemove:" + index
                            x: parent.width - 100; anchors.verticalCenter: parent.verticalCenter
                            width: 92; height: 40
                            label: lookRow.armed ? qsTr("SURE?") : qsTr("REMOVE")
                            active: lookRow.armed
                            activeColor: "#E3B44F"
                            onTapped:
                            {
                                if (lookRow.armed === false) { lookRow.armed = true; setupRoot.sureAsk(); lookArm.restart(); return }
                                if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                                lookRow.armed = false
                                if (trackEngine) trackEngine.removeSavedLook(modelData.id)
                            }
                        }
                    }
                }

                Sect { title: qsTr("YOUR CHANGES"); note: qsTr("a role, energy stars, a ban or a thumb you gave - newest first · RESET gives it back to the engine (2 taps)") }
                Text
                {
                    visible: setupRoot.handRows.length === 0
                    leftPadding: 12
                    text: qsTr("Nothing changed by hand yet - ALL PROGRAMMES lists every one")
                    color: "#6E6E78"; font.pixelSize: 13
                }
                Repeater
                {
                    model: setupRoot.handRows
                    Rectangle
                    {
                        id: handRow
                        objectName: "handRow:" + index
                        width: handCol.width
                        height: 48
                        readonly property bool wide: width >= 1400       // TRACK_APP_SETTINGS_R699: the columns at 1280 / 1366
                        radius: 10
                        color: "#202027"
                        property bool armed: false
                        Timer { id: handArm; interval: 4000; onTriggered: handRow.armed = false }
                        readonly property var md: modelData || ({})
                        Text
                        {
                            x: 16; width: handRow.wide ? 330 : 230; anchors.verticalCenter: parent.verticalCenter
                            text: handRow.md.name || ""; color: "#E6E6EA"; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight
                        }
                        Text
                        {
                            x: handRow.wide ? 360 : 256; width: handRow.wide ? 200 : 130; anchors.verticalCenter: parent.verticalCenter
                            text: handRow.md.group || ""; color: "#8A8A94"; font.pixelSize: 12; elide: Text.ElideRight
                        }
                        Row
                        {
                            x: handRow.wide ? 572 : 396; width: parent.width - x - (handRow.wide ? 330 : 290); clip: true; anchors.verticalCenter: parent.verticalCenter
                            spacing: 8
                            // what of it is his
                            Rectangle
                            {
                                visible: handRow.md.role !== handRow.md.guess
                                width: roleChip.implicitWidth + 18; height: 22; radius: 11; color: "#22374D"
                                Text { id: roleChip; anchors.centerIn: parent; color: "#CFE6FF"; font.bold: true; font.pixelSize: 11
                                       text: setupRoot.roleShort(handRow.md.role) + " · " + qsTr("was") + " " + setupRoot.roleShort(handRow.md.guess) }
                            }
                            Rectangle
                            {
                                visible: handRow.md.stars !== handRow.md.starsGuess
                                width: starChip.implicitWidth + 18; height: 22; radius: 11; color: "#4A3C15"
                                Text { id: starChip; anchors.centerIn: parent; color: "#F5D58A"; font.bold: true; font.pixelSize: 11
                                       text: "★".repeat(Math.max(1, handRow.md.stars || 1)) + " " + qsTr("you") + " · " + qsTr("was") + " " + "★".repeat(Math.max(1, handRow.md.starsGuess || 1)) }
                            }
                            Rectangle
                            {
                                visible: handRow.md.banned === true
                                width: banChip.implicitWidth + 18; height: 22; radius: 11; color: "#4A1A1A"
                                Text { id: banChip; anchors.centerIn: parent; text: qsTr("BANNED"); color: "#FFB4B4"; font.bold: true; font.pixelSize: 11 }
                            }
                            Rectangle
                            {
                                visible: (handRow.md.rateUp || 0) > 0 || (handRow.md.rateDown || 0) > 0
                                width: rateChip.implicitWidth + 18; height: 22; radius: 11; color: "#173A22"
                                Text { id: rateChip; anchors.centerIn: parent; color: "#A8F0B8"; font.bold: true; font.pixelSize: 11
                                       text: ((handRow.md.rateUp || 0) > 0 ? "+" + handRow.md.rateUp : "") + ((handRow.md.rateUp || 0) > 0 && (handRow.md.rateDown || 0) > 0 ? "  " : "")
                                             + ((handRow.md.rateDown || 0) > 0 ? "−" + handRow.md.rateDown : "") }
                            }
                        }
                        Text
                        {
                            x: parent.width - 324; width: 100; anchors.verticalCenter: parent.verticalCenter
                            text: handRow.md.when || ""; color: "#8A8A94"; font.pixelSize: 12; horizontalAlignment: Text.AlignRight
                        }
                        TrackTile
                        {
                            objectName: "handEdit:" + index
                            x: parent.width - 212; anchors.verticalCenter: parent.verticalCenter
                            width: 92; height: 40
                            label: qsTr("EDIT")
                            onTapped: setupRoot.editProgramme(handRow.md.name || "")
                        }
                        TrackTile
                        {
                            objectName: "handReset:" + index
                            x: parent.width - 100; anchors.verticalCenter: parent.verticalCenter
                            width: 92; height: 40
                            label: handRow.armed ? qsTr("SURE?") : qsTr("RESET")
                            active: handRow.armed
                            activeColor: "#E3B44F"
                            onTapped:
                            {
                                if (handRow.armed === false) { handRow.armed = true; setupRoot.sureAsk(); handArm.restart(); return }
                                if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                                handRow.armed = false
                                if (trackEngine) trackEngine.handReset(handRow.md.id)
                            }
                        }
                    }
                }
                Text
                {
                    leftPadding: 4
                    text: setupRoot.handRows.length + " " + qsTr("changes") + "  ·  " + handList.looks.length + " " + qsTr("saved looks")
                          + "  ·  " + qsTr("ALL PROGRAMMES has every one, with roles, stars, BAN and the search")
                    color: "#6E6E78"; font.pixelSize: 12
                }
            }
        }
    }

    // ================================================= CLOCK & HAZE
    SetPage
    {
        page: "clock"
        title: qsTr("CLOCK & HAZE")
        sub: qsTr("What AUTO plays at each time of the night.")

        // ------------------------------------------------- R484_EH_ROW_LEGEND
        // Tobias 10-20: "energi skal saette by hand i advanced saadan at den saetter tidspunkterne,
        // men vi kan 'override' ved manuelt at aendre i tidspunkt. Men laeringen skal skrives i
        // raekken." - what the row is: gold edge = his hand's, white edge = his own (a tap);
        // LEARN, then a tap on a point, gives it back to the learning
        Sect { title: qsTr("ENERGY") }
        // the clock creeps the ENERGY slider up through the night; a
        // hand on the slider turns it off, this turns it back on
        SetRow
        {
            name: qsTr("ENERGY BY CLOCK")
            help: qsTr("ENERGY follows the times below through the night. A hand on the ENERGY fader switches it off.")
            OnOff
            {
                objectName: "roomAutoTile"
                active: trackEngine ? trackEngine.roomAuto : false
                onTapped: if (trackEngine) trackEngine.roomAuto = !trackEngine.roomAuto
            }
        }
        // R484_EH_VIEW (Tobias 10-20: "samme valg som haze ... (efterlign haze)"): HAZE & FAN BY
        // CLOCK's three views - which nights the row learns from (kept; the last 2 weekends first)
        SetRow
        {
            objectName: "clockLegend"
            name: qsTr("LEARNS FROM")
            helpName: "clockLegendSub"
            readonly property int view: trackEngine ? trackEngine.clockView : 0
            readonly property var nights: trackEngine ? trackEngine.clockHandNights : []
            help: qsTr("Learned from your hand: ") + (view === 0 ? qsTr("Fri + Sat, the last 2 weekends") : view === 1 ? qsTr("every Fri + Sat") : qsTr("the other nights"))
                  + " - " + (nights.length > 0 ? qsTr("%1 nights (%2)").arg(nights.length).arg(nights.join(", ")) : qsTr("no nights yet"))
            Repeater
            {
                model: [qsTr("LAST 2 WEEKENDS"), qsTr("ALL FRI + SAT"), qsTr("OTHER NIGHTS")]
                TrackTile
                {
                    objectName: "clockView:" + index
                    width: 136; height: 40
                    label: modelData
                    active: trackEngine ? trackEngine.clockView === index : false
                    activeColor: "#4FA3E3"
                    onTapped: if (trackEngine) trackEngine.clockView = index
                }
            }
        }
        // ------------------------------------------------- ENERGY by clock
        // Runde 211 (Tobias, 2026-09-24): a point every fifteen minutes from
        // 20:00 to 02:45 - two rows of fourteen, the evening and the night.
        // A tap steps up ten percent, past a hundred it comes round to nought.
        Rectangle
        {
            width: parent.width; height: clockGrid.height + 60; radius: 10; color: "#202027"
        GridLayout
        {
            id: clockGrid
            x: 8; y: 8; width: parent.width - 16
            columns: pageArea.width >= 1200 ? 14 : 7       // TRACK_APP_SETTINGS_R699: room for a finger at 1280 too
            columnSpacing: 4
            rowSpacing: 4

            Repeater
            {
                model: trackEngine && setupRoot.page === "clock" ? trackEngine.clockCurve : []      // TRACK_APP_SETTINGS_R699: built when the page is opened
                TrackTile
                {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 60
                    Layout.preferredHeight: 44
                    property int at: 20 * 60 + 15 * index
                    label: ("0" + (Math.floor(at / 60) % 24)).slice(-2) + ":" + ("0" + (at % 60)).slice(-2)
                           + "\n" + modelData + "%"
                    active: trackEngine ? trackEngine.roomAuto : false
                    activeColor: setupRoot.cPoint
                    // R484_EH_ROW_MARK: a tap is his point (white edge); after LEARN a tap gives it back
                    objectName: "clockPoint:" + index
                    readonly property int source: trackEngine && trackEngine.clockSource.length > index ? trackEngine.clockSource[index] : 0
                    onTapped:
                    {
                        if (!trackEngine)
                            return
                        if (clockLearnTile.armed)
                        {
                            clockLearnTile.armed = false
                            trackEngine.learnClockPoint(index)
                        }
                        else
                            trackEngine.cycleClockPoint(index)
                    }
                    Rectangle
                    {
                        objectName: "clockMark:" + index
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.leftMargin: 2
                        anchors.topMargin: 4
                        anchors.bottomMargin: 4
                        width: 5
                        visible: parent.source > 0
                        color: parent.source === 2 ? "#FFFFFF" : "#E3B44F"
                    }
                }
            }
        }
            LearnBar
            {
                id: clockLearnTile
                x: 8; y: clockGrid.height + 14; width: parent.width - 16
                tileName: "clockLearn"
                can: trackEngine ? trackEngine.clockSource.indexOf(2) >= 0 : false
                own: qsTr("set by you (a tap adds 10 %)")
            }
        }
        // ------------------------------------------------- R470_CLOCK_HAND
        // R484_EH_ROW_MERGED (Tobias 10-20: "laeringen skal skrives i raekken"): YOUR HAND is
        // written into ENERGY BY CLOCK's row now - its legend says how many nights; the gold
        // row and USE YOURS are gone

        Sect { title: qsTr("HAZE"); visible: atmosHand.visible || hazeRow.visible }
        SetRow
        {
            id: hazeRow
            objectName: "hazeLimitRow"
            visible: trackEngine && trackEngine.hazeAvailable ? true : false
            name: qsTr("HAZE LIMIT")
            help: qsTr("Release the fader to return here. Hold above it for extra haze. 5 % steps, saved.")
            TrackTile {
                objectName: "hazeLimitMinus"
                width: 48; height: 40
                label: "−"; enabled: trackEngine && trackEngine.hazeLimit > 0
                onTapped: if (trackEngine) trackEngine.hazeLimit = Math.max(0, trackEngine.hazeLimit - 5)
            }
            Text {
                objectName: "hazeLimitValue"
                text: (trackEngine ? trackEngine.hazeLimit : 70) + "%"
                color: "#EEEEEE"; font.pixelSize: 20; font.bold: true
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; width: 70; height: 40
            }
            TrackTile {
                objectName: "hazeLimitPlus"
                width: 48; height: 40
                label: "+"; enabled: trackEngine && trackEngine.hazeLimit < 100
                onTapped: if (trackEngine) trackEngine.hazeLimit = Math.min(100, trackEngine.hazeLimit + 5)
            }
        }
        // ------------------------------------------------- R473_ATMOS
        // HAZE & FAN BY CLOCK (R484_HZ_SETUP_ROW, Tobias 10-20: "Det samme princip skal gaelde for
        // haze"): was HAZE & FAN BY HAND (R473) - the row AUTO plays. His hand is learned into it
        // (gold edge); a tap on H or F is his (white edge), LEARN + a tap gives it back
        Column
        {
            id: atmosHand
            objectName: "atmosHand"
            width: parent.width
            visible: trackEngine && (trackEngine.atmosKnown === true || trackEngine.hazeAvailable === true) ? true : false
            spacing: 6
            SetRow
            {
                name: qsTr("HAZE & FAN BY CLOCK")
                helpName: "atmosSub"
                readonly property int view: trackEngine ? trackEngine.atmosView : 0
                readonly property var nights: trackEngine ? trackEngine.atmosNights : []
                help: qsTr("Learned from your hand: ") + (view === 0 ? qsTr("Fri + Sat, the last 2 weekends") : view === 1 ? qsTr("every Fri + Sat") : qsTr("the other nights"))
                      + " - " + (nights.length > 0 ? qsTr("%1 nights (%2)").arg(nights.length).arg(nights.join(", ")) : qsTr("no nights yet"))
                Repeater
                {
                    model: [qsTr("LAST 2 WEEKENDS"), qsTr("ALL FRI + SAT"), qsTr("OTHER NIGHTS")]
                    TrackTile
                    {
                        objectName: "atmosView:" + index
                        width: 136; height: 40
                        label: modelData
                        active: trackEngine ? trackEngine.atmosView === index : false
                        activeColor: "#4FA3E3"
                        onTapped: if (trackEngine) trackEngine.atmosView = index
                    }
                }
            }
            Rectangle
            {
            width: parent.width; height: atmosGrid.height + 60; radius: 10; color: "#202027"
            GridLayout
            {
                id: atmosGrid
                x: 8; y: 8; width: parent.width - 16
                columns: clockGrid.columns; columnSpacing: 4; rowSpacing: 4
                Repeater
                {
                    model: trackEngine && setupRoot.page === "clock" ? trackEngine.atmosCurve : []
                    TrackTile
                    {
                        id: atmosPoint
                        objectName: "atmosHand:" + index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 60
                        Layout.preferredHeight: 44
                        property int at: 20 * 60 + 15 * index
                        readonly property int h: modelData !== undefined ? modelData.h : -1
                        readonly property int f: modelData !== undefined ? modelData.f : -1
                        readonly property int src: modelData !== undefined ? modelData.src : 0
                        readonly property bool has: h >= 0 || f >= 0
                        label: ("0" + (Math.floor(at / 60) % 24)).slice(-2) + ":" + ("0" + (at % 60)).slice(-2)
                               + "\n" + (has ? "H" + (h >= 0 ? h : "-") + " F" + (f >= 0 ? f : "-") : "-")
                        active: has
                        activeColor: setupRoot.cPoint
                        opacity: has ? 1.0 : 0.45
                        function tap(which)
                        {
                            if (!trackEngine)
                                return
                            if (atmosLearnTile.armed)
                            {
                                atmosLearnTile.armed = false
                                trackEngine.learnAtmosPoint(index)
                            }
                            else
                                trackEngine.cycleAtmosPoint(index, which)
                        }
                        // the same marks as ENERGY BY CLOCK (R484_EH): gold = learned, white = his
                        Rectangle
                        {
                            objectName: "atmosMark:" + index
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.leftMargin: 2
                            anchors.topMargin: 4
                            anchors.bottomMargin: 4
                            width: 5
                            visible: atmosPoint.src > 0
                            color: atmosPoint.src === 2 ? "#FFFFFF" : "#E3B44F"
                        }
                        // the left half is H, the right half F
                        MouseArea { objectName: "atmosH:" + index; x: 0; width: parent.width / 2; height: parent.height; onClicked: atmosPoint.tap(0) }
                        MouseArea { objectName: "atmosF:" + index; x: parent.width / 2; width: parent.width / 2; height: parent.height; onClicked: atmosPoint.tap(1) }
                    }
                }
            }
            LearnBar
            {
                id: atmosLearnTile
                x: 8; y: atmosGrid.height + 14; width: parent.width - 16
                tileName: "atmosLearn"
                can: trackEngine && trackEngine.atmosCurve ? trackEngine.atmosCurve.some(function(p) { return p.src === 2 }) : false
                own: qsTr("set by you (tap H, the haze, or F, the fan)")
            }
            }
        }
    }

    // ================================================= SYSTEM
    SetPage
    {
        page: "system"
        title: qsTr("SYSTEM")
        sub: qsTr("The night's files and the show file.")

        Sect { title: qsTr("SEND AND SAVE") }
        // R440_SEND: everything from tonight in one zip, for Claude
        SetRow
        {
            name: qsTr("SEND TO CLAUDE")
            help: qsTr("One zip with everything from tonight. Nothing leaves the PC by itself.")
            TrackTile
            {
                objectName: "sendOpen"
                width: 170; height: 40
                label: qsTr("OPEN")
                active: true
                activeColor: setupRoot.cGo
                onTapped: setupRoot.openSend()
            }
        }
        // every Track setting to / from Documents/QLC+/track-settings.json
        // two taps each (runde 209): IMPORT replaces every role, star
        // and ban with the file's, and EXPORT overwrites the only backup
        SetRow
        {
            name: qsTr("EXPORT SETTINGS")
            help: setupRoot.ioMessage !== "" && !setupRoot.ioImport ? setupRoot.ioMessage
                  : qsTr("Every setting, role, star and ban to Documents\\QLC+\\track-settings.json. Writes over the last one.")
            SureTile
            {
                objectName: "exportTile"
                text: qsTr("EXPORT")
                onConfirmed: if (trackEngine) { setupRoot.ioImport = false; setupRoot.ioMessage = trackEngine.exportSettings() }
            }
        }

        // ------------------------------------------------- TRACK_APP_SHOW_R558: SHOW
        // Tobias 11-05 ("PSMAIN (showet) skal jo ogsaa hentes/aabnes ... naar man opdatere ... evt. ogsaa saa man kan
        // aendre stien i advanced"): the show TRACK opens (show.txt - a shortcut needs no file) and the rig's
        // PSMAIN.qxw, which comes with UPDATE TRACK. CHANGE picks another, OPEN NOW starts TRACK on it (two taps,
        // SHOW OFF), FOLLOW THE RIG on/off, TAKE THE RIG'S when his PSMAIN was saved since (two taps)
        Sect { title: qsTr("SHOW FILE"); visible: showRow.visible }
        SetRow
        {
            id: showRow
            objectName: "showRow"
            readonly property var sh: setupRoot.trackApp && trackAppCtl && trackAppCtl.show ? trackAppCtl.show : null
            readonly property bool showOn: trackManager ? trackManager.autoRun === true : false
            visible: sh !== null
            property bool armOpen: false
            property bool armTake: false
            Timer { id: showArm; interval: 4000; onTriggered: { showRow.armOpen = false; showRow.armTake = false } }
            name: qsTr("SHOW")
            helpName: "showText"
            help:
            {
                var s = showRow.sh
                if (!s) return ""
                if (!s.available) return qsTr("the file the shortcut names · the show is chosen here only in an installed TRACK")
                var t = (s.fileName !== "" ? s.fileName + "  ·  " + s.folder : qsTr("no show yet"))
                var st = ""
                switch (s.state) {
                case 1: st = qsTr("the rig's newest (%1)").arg(s.rigDate); break
                case 2: st = qsTr("the rig's new PSMAIN (%1) is here - comes with UPDATE TRACK").arg(s.rigDate); break
                case 3: st = qsTr("saved since the rig's - yours stays (the rig's of %1: TAKE THE RIG'S)").arg(s.rigDate); break
                case 4: st = qsTr("your own show - the rig's PSMAIN is not followed"); break
                case 7: st = qsTr("FOLLOW THE RIG is off - the rig has another PSMAIN (%1)").arg(s.rigDate); break
                default: st = s.note; break
                }
                if (st !== "") t += "  ·  " + st
                if (s.restartNeeded) t += "  ·  " + qsTr("%1 is open - OPEN NOW switches").arg(s.opened.split(/[\\/]/).pop())
                return t
            }
            TrackTile
            {
                objectName: "showOpen"
                visible: showRow.sh && showRow.sh.available && showRow.sh.restartNeeded
                width: 190; height: 40
                readonly property int st: showRow.sh ? trackAppCtl.updateStep : 0
                enabled: st !== 1
                label: st === 3 ? qsTr("SHOW OFF FIRST")
                       : st === 2 ? qsTr("DID NOT START - SEE THE LOG")   // TRACK_APP_FIX_R570
                       : showRow.armOpen ? qsTr("SURE? - TAP AGAIN") : qsTr("OPEN NOW")
                active: true
                activeColor: showRow.armOpen ? "#F0C870" : "#E3B44F"
                onTapped:
                {
                    if (showRow.showOn) { trackAppCtl.restartTrack(true); return }
                    if (showRow.armOpen === false) { showRow.armOpen = true; showRow.armTake = false; setupRoot.sureAsk(); showArm.restart(); return }
                    if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                    showRow.armOpen = false
                    trackAppCtl.restartTrack(false)
                }
            }
            TrackTile
            {
                objectName: "showChange"
                visible: showRow.sh && showRow.sh.available
                width: 130; height: 40
                label: qsTr("CHANGE")
                onTapped: showDialog.open()
            }
            FileDialog
            {
                id: showDialog
                objectName: "showDialog"
                title: qsTr("The show TRACK opens")
                nameFilters: [ qsTr("QLC+ shows (*.qxw)") ]
                currentFolder: showRow.sh ? showRow.sh.folderUrl : ""
                onAccepted: if (showRow.sh) showRow.sh.setPath(selectedFile.toString())
            }
        }
        SetRow
        {
            visible: showRow.sh && showRow.sh.available ? true : false
            name: qsTr("FOLLOW THE RIG")
            help: qsTr("The rig's newest PSMAIN comes with UPDATE TRACK.")
            OnOff
            {
                objectName: "showFollow"
                active: showRow.sh ? showRow.sh.follow === true : false
                onTapped: if (showRow.sh) showRow.sh.setFollow(!showRow.sh.follow)
            }
        }
        SetRow
        {
            visible: showRow.sh && showRow.sh.available && showRow.sh.state === 3 ? true : false
            name: qsTr("TAKE THE RIG'S")
            help: qsTr("The rig's PSMAIN is written over yours at the next UPDATE. Yours is kept beside it.")
            TrackTile
            {
                objectName: "showTake"
                width: 190; height: 40
                label: showRow.armTake ? qsTr("SURE? - TAP AGAIN") : qsTr("TAKE THE RIG'S")
                active: showRow.armTake
                activeColor: "#E3B44F"
                onTapped:
                {
                    if (!showRow.sh) return
                    if (showRow.armTake === false) { showRow.armTake = true; showRow.armOpen = false; setupRoot.sureAsk(); showArm.restart(); return }
                    if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                    showRow.armTake = false
                    showRow.sh.takeRig()
                }
            }
        }

        // TRACK_APP_SETUP_R550: not in the TRACK app - FULL AUTO is always on there
        Sect { title: qsTr("ENGINE"); visible: !setupRoot.trackApp }
        // the engine makes everything from the DMX channels; the user's
        // scenes step aside (animation lasers and laser positions excepted)
        SetRow
        {
            visible: !setupRoot.trackApp
            name: qsTr("FULL AUTO")
            help: qsTr("The engine makes every look from the lamps' own channels. Your scenes step aside.")
            OnOff
            {
                id: fullAutoTile
                property bool armed: false
                label: armed ? qsTr("SURE?") : (active ? qsTr("ON") : qsTr("OFF"))
                active: trackEngine ? trackEngine.fullAuto : false
                activeColor: armed ? "#E3B44F" : "#6ECD82"
                onTapped:
                {
                    if (!trackEngine) return
                    // runde 296 (Tobias: "skal også have en bekræftelse inden den
                    // slår fra", B20 U5): ON is one tap, OFF asks SURE?
                    if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705: nor is the answer's own bounce ON again
                    setupRoot.sureAsk()
                    if (trackEngine.fullAuto && armed === false) { armed = true; fullAutoArm.restart(); return }
                    armed = false
                    trackEngine.fullAuto = !trackEngine.fullAuto
                }
                Timer { id: fullAutoArm; interval: 4000; onTriggered: fullAutoTile.armed = false }
            }
        }
        // every enabled group in red, green, blue, white - two seconds
        // each, no track needed. Tap again to stop. What it shows is in
        // the report line, so a dark group can be named, not guessed.
        SetRow
        {
            visible: !setupRoot.trackApp
            name: qsTr("SELF TEST")
            help: trackEngine && trackEngine.testing ? trackEngine.report : qsTr("Every group that is on, in red, green, blue and white - 2 seconds each.")
            TrackTile
            {
                width: 170; height: 40
                label: (trackEngine && trackEngine.testing) ? qsTr("STOP TEST") : qsTr("SELF TEST")
                active: trackEngine ? trackEngine.testing : false
                activeColor: "#4FA3E3"
                onTapped: if (trackEngine) trackEngine.selfTest()
            }
        }

        Sect { title: qsTr("CAREFUL"); note: qsTr("these write over what you have made - two taps each") }
        SetRow
        {
            name: qsTr("IMPORT SETTINGS")
            help: setupRoot.ioMessage !== "" && setupRoot.ioImport ? setupRoot.ioMessage
                  : qsTr("Every setting, role, star and ban is replaced by the ones in track-settings.json.")
            SureTile
            {
                objectName: "importTile"
                text: qsTr("IMPORT")
                onConfirmed: if (trackEngine) { setupRoot.ioImport = true; setupRoot.ioMessage = trackEngine.importSettings() }
            }
        }
        // the forcing variant: it re-guesses roles the operator set by
        // hand, and nothing here can put them back. So: two taps.
        SetRow
        {
            name: qsTr("RE-GUESS ROLES")
            help: qsTr("The engine guesses every programme's role again. The roles you gave by hand are gone.")
            SureTile
            {
                objectName: "appReguess"
                text: qsTr("RE-GUESS")
                onConfirmed: if (trackEngine) trackEngine.autoAssign(true)
            }
        }
    }

    // ================================================= MUSIC & CDJ
    SetPage
    {
        page: "music"
        title: qsTr("MUSIC & CDJ")
        sub: qsTr("How TRACK reads the music.")

        // ------------------------------------------------- R526_ANALYSIS_ROW
        // Tobias 11-01 ("slaa punkt 3 til og fra inde i selve programmet ... saa vi kan teste det naeste gang
        // paa riggen"; mockup approved the same day): AI SECTIONS / CLASSIC picks whose sections the track
        // gets, AI DETAILS switches the fine events (R527_AI_ROWDOC: the pre-drop starts the blink early, the
        // dips in a drop reach the pause hit; the outro is not used). A switch reads
        // the playing track again at once; flags set by hand always win.
        Sect { title: qsTr("TRACK ANALYSIS") }
        SetRow
        {
            objectName: "analysisRow"
            name: qsTr("SECTIONS")
            helpName: "analysisSub"
            help: (trackManager && trackManager.aiSections === false ? qsTr("Our own analysis") : qsTr("Sections learnt from Time-line Live"))
                  + "  ·  " + qsTr("your own flags always win")
            TrackTile
            {
                objectName: "analysisAi"
                width: 130; height: 40
                label: qsTr("AI SECTIONS")
                active: trackManager ? trackManager.aiSections === true : false
                activeColor: "#4FA3E3"
                onTapped: if (trackManager) trackManager.aiSections = true
            }
            TrackTile
            {
                objectName: "analysisClassic"
                width: 130; height: 40
                label: qsTr("CLASSIC")
                active: trackManager ? trackManager.aiSections === false : false
                activeColor: "#4FA3E3"
                onTapped: if (trackManager) trackManager.aiSections = false
            }
        }
        SetRow
        {
            name: qsTr("AI DETAILS")
            help: qsTr("The blink before a drop starts earlier, and the pause hit takes the drop's dips too.")   /* R527_AI_SUB */
            OnOff
            {
                objectName: "analysisDetails"
                active: trackManager ? trackManager.aiDetails === true : false
                onTapped: if (trackManager) trackManager.aiDetails = !trackManager.aiDetails
            }
        }

        // ------------------------------------------------- TRACK_APP_READER_R557: CDJ READER
        // Tobias 11-04 ("Kan vi ogsaa checke og opdatere blt-hjaelperen ligesom vi checker for track? ... under
        // settings"; previews too, "en knap til at rulle tilbage til den sidst installerede"): the Beat Link Trigger
        // jar TRACK's CDJ reader runs on - CHECK NOW, UPDATE (two taps, SHOW OFF), ROLL BACK (two taps, SHOW OFF)
        Sect { title: qsTr("PLAYERS"); visible: readerRow.visible }
        // TRACK_APP_READERNOW_R705: what the reader is doing right now. CDJ READER below said its version and "up to date" while it was
        // down or found no players, and nothing in SETTINGS told which of the two it was, or what to do about it
        SetRow
        {
            id: playersRow
            objectName: "playersRow"
            visible: readerRow.visible
            readonly property bool linked: !!trackManager && trackManager.connected === true
            readonly property int players: setupRoot.trackApp && trackAppCtl && trackAppCtl.cdjCount !== undefined ? trackAppCtl.cdjCount : 0
            readonly property bool blt: setupRoot.trackApp && !!trackAppCtl && trackAppCtl.bltFeeds === true
            name: qsTr("RIGHT NOW")
            helpName: "playersText"
            help: blt ? qsTr("Beat Link Trigger is open and has the CDJs. TRACK's own reader waits, and takes over when it is closed.")
                : !linked ? qsTr("TRACK's CDJ reader is not running. TRACK starts it again by itself - give it half a minute. If it stays like this: SYSTEM > SEND TO CLAUDE.")
                : players <= 0 ? qsTr("The reader runs, but it finds no CDJs. Are the players on, and is the network cable from the DJ booth in the PC?")
                : (players === 1 ? qsTr("1 player on the network") : qsTr("%1 players on the network").arg(players))
                  + (trackAppCtl.deckText ? "  ·  " + trackAppCtl.deckText : "")
            Text
            {
                objectName: "playersState"
                anchors.verticalCenter: parent.verticalCenter
                rightPadding: 8
                text: playersRow.blt ? qsTr("BEAT LINK TRIGGER") : !playersRow.linked ? qsTr("NOT RUNNING") : playersRow.players <= 0 ? qsTr("NO CDJs") : qsTr("OK")
                color: playersRow.blt ? "#E3B44F" : (!playersRow.linked || playersRow.players <= 0) ? "#F07A7A" : "#6ECD82"
                font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7
            }
        }
        SetRow
        {
            id: readerRow
            objectName: "readerRow"
            readonly property var rd: setupRoot.trackApp && trackAppCtl && trackAppCtl.reader ? trackAppCtl.reader : null
            readonly property bool showOn: trackManager ? trackManager.autoRun === true : false
            visible: rd !== null
            property bool armUpdate: false
            property bool armBack: false
            Timer { id: readerArm; interval: 4000; onTriggered: { readerRow.armUpdate = false; readerRow.armBack = false } }
            name: qsTr("CDJ READER")
            // TRACK_APP_GLITCH_R614: his hidden joke mode - a long-press on this label (only he knows) toggles it.
            // Nothing on screen; while on, the SETUP button shows a small amber dot
            MouseArea
            {
                parent: readerRow.nameItem
                anchors.fill: parent
                pressAndHoldInterval: 1600
                preventStealing: true            // the page may scroll under a slow finger
                onPressAndHold: if (trackEngine && typeof trackEngine.setGlitch === "function") trackEngine.setGlitch(!trackEngine.glitch)
            }
            helpName: "readerText"
            help:
            {
                var r = readerRow.rd
                if (!r) return ""
                if (!r.available) return qsTr("beat-link from Beat Link Trigger %1 · updates only in an installed TRACK").arg(r.version || "?")
                var s = qsTr("beat-link from Beat Link Trigger %1").arg(r.version || "?") + (r.bundled ? " " + qsTr("(TRACK's own)") : "")
                if (r.step === 1 || r.step === 2 || r.step === 3 || r.step === 4 || r.step === 5 || r.step === 6)
                    return s + "  ·  " + r.note
                if (r.candidate !== "" && r.candidateReady)
                    s += "  ·  " + qsTr("%1%2 is out (%3) - downloaded and checked").arg(r.candidate).arg(r.candidatePreview ? " " + qsTr("PREVIEW") : "").arg(r.candidateDate)
                else if (r.checkedAt !== "")
                    s += "  ·  " + qsTr("newest %1%2 - up to date · checked %3").arg(r.latestStable)
                             .arg(r.latestPreview !== "" ? " (" + qsTr("preview") + " " + r.latestPreview + ")" : "").arg(r.checkedAt)
                if (r.note !== "") s += "  ·  " + r.note
                return s + "  ·  " + qsTr("reads only, never sends to the CDJs")
            }
            TrackTile
            {
                objectName: "readerCheck"
                visible: readerRow.rd && readerRow.rd.available
                width: 130; height: 40
                enabled: readerRow.rd && readerRow.rd.step !== 1 && readerRow.rd.step !== 4 && readerRow.rd.step !== 5
                label: qsTr("CHECK NOW")
                onTapped: if (readerRow.rd) readerRow.rd.checkNow()
            }
            TrackTile
            {
                objectName: "readerUpdate"
                visible: readerRow.rd && readerRow.rd.available && readerRow.rd.candidateReady
                width: 210; height: 40
                enabled: readerRow.rd && readerRow.rd.step !== 1
                label: readerRow.armUpdate ? qsTr("SURE? - TAP AGAIN")
                       : qsTr("UPDATE TO %1").arg(readerRow.rd ? readerRow.rd.candidate : "")
                active: true
                activeColor: readerRow.armUpdate ? "#F0C870" : "#E3B44F"
                onTapped:
                {
                    if (!readerRow.rd) return
                    if (readerRow.showOn) { readerRow.rd.update(true); return }
                    if (readerRow.armUpdate === false) { readerRow.armUpdate = true; readerRow.armBack = false; setupRoot.sureAsk(); readerArm.restart(); return }
                    if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                    readerRow.armUpdate = false
                    readerRow.rd.update(false)
                }
            }
        }

        Sect { title: qsTr("CAREFUL"); note: qsTr("two taps"); visible: rollRow.visible }
        SetRow
        {
            id: rollRow
            visible: readerRow.rd && readerRow.rd.available && readerRow.rd.previous !== "" ? true : false
            name: qsTr("ROLL BACK")
            help: qsTr("The CDJ reader goes back to the version before. SHOW OFF first.")
            TrackTile
            {
                objectName: "readerBack"
                visible: readerRow.rd && readerRow.rd.available && readerRow.rd.previous !== ""
                width: 210; height: 40
                enabled: readerRow.rd && readerRow.rd.step !== 1
                label: readerRow.armBack ? qsTr("SURE? - TAP AGAIN") : qsTr("ROLL BACK TO %1").arg(readerRow.rd ? readerRow.rd.previous : "")
                active: readerRow.armBack
                activeColor: "#E3B44F"
                onTapped:
                {
                    if (!readerRow.rd) return
                    if (readerRow.showOn) { readerRow.rd.rollback(true); return }
                    if (readerRow.armBack === false) { readerRow.armBack = true; readerRow.armUpdate = false; setupRoot.sureAsk(); readerArm.restart(); return }
                    if (setupRoot.sureSoon()) return      // TRACK_APP_SHOWTAP_R705
                    readerRow.armBack = false
                    readerRow.rd.rollback(false)
                }
            }
        }
    }

    // R410_LAB: the lab over the whole Track page (its root, handed over as
    // host), the page's own top bar included - CLOSE is on the lab
    Loader
    {
        id: labLoader
        objectName: "labLoader"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1000
        active: trackEngine ? trackEngine.labActive : false
        visible: active
        source: "qrc:/LaserLab.qml"
    }

    // R436_STROBE_LAB: the same, for STROBE LAB
    Loader
    {
        id: slabLoader
        objectName: "slabLoader"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1000
        active: trackEngine ? trackEngine.slabActive : false
        visible: active
        source: "qrc:/StrobeLab.qml"
    }

    // R440_COLOUR_LAB: the same, for COLOUR LAB
    Loader
    {
        id: clabLoader
        objectName: "clabLoader"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1000
        active: trackEngine ? trackEngine.clabActive : false
        visible: active
        source: "qrc:/ColourLab.qml"
    }

    // R467_MIC_CHECK: the same, for MIC CHECK
    Loader
    {
        id: micLoader
        objectName: "micLoader"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1000
        active: trackEngine ? trackEngine.micActive : false
        visible: active
        source: "qrc:/MicCheck.qml"
    }

    // R470_SYNC: SYNC over the whole page, as MIC CHECK
    Loader
    {
        id: syncLoader
        objectName: "syncLoader"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1000
        active: trackEngine ? trackEngine.syncActive : false
        visible: active
        source: "qrc:/SyncCheck.qml"
    }

    // R440_SEND: SEND TO CLAUDE - over the whole page, from SYSTEM
    property bool sendOpen: false
    property var sendList: []
    property var sendOn: ({})
    function openSend()
    {
        if (!trackEngine) return
        trackEngine.sendReset()
        var items = trackEngine.sendItems()
        var on = {}
        for (var i = 0; i < items.length; i++)
            on[items[i].id] = items[i].on === true
        sendList = items
        sendOn = on
        sendOpen = true
    }
    Rectangle
    {
        id: sendVeil
        objectName: "sendDialog"
        parent: setupRoot.host ? setupRoot.host : setupRoot
        anchors.fill: parent
        z: 1100
        visible: setupRoot.sendOpen
        color: "#B0000000"
        MouseArea { anchors.fill: parent }
        Rectangle
        {
            id: sendBox
            readonly property real ks: Math.min(1.0, Math.min(parent.width / 1180, parent.height / 900))
            width: 1100 * ks; height: 860 * ks
            anchors.centerIn: parent
            radius: 14 * ks; color: "#141418"; border.width: 3; border.color: "#4FA3E3"
            readonly property bool busy: trackEngine ? trackEngine.sendState === 1 : false
            readonly property bool done: trackEngine ? trackEngine.sendState >= 2 : false
            Rectangle
            {
                x: 40 * sendBox.ks; y: 36 * sendBox.ks; width: 260 * sendBox.ks; height: 50 * sendBox.ks; radius: 8 * sendBox.ks; color: "#4FA3E3"
                Text { anchors.centerIn: parent; text: qsTr("SEND TO CLAUDE"); color: "#0A1622"; font.bold: true; font.pixelSize: 18 * sendBox.ks }
            }
            Text
            {
                x: 320 * sendBox.ks; y: 44 * sendBox.ks; width: sendBox.width - 360 * sendBox.ks; elide: Text.ElideRight
                text: qsTr("one zip with everything from tonight"); color: "#E9E9EE"; font.bold: true; font.pixelSize: 24 * sendBox.ks
            }
            Text
            {
                x: 40 * sendBox.ks; y: 104 * sendBox.ks; width: sendBox.width - 80 * sendBox.ks; elide: Text.ElideRight
                text: qsTr("Nothing leaves the PC - the zip lands in Documents\\QLC+, and you move it from there.")
                color: "#8C8C96"; font.pixelSize: 15 * sendBox.ks
            }
            Column
            {
                x: 40 * sendBox.ks; y: 146 * sendBox.ks; spacing: 6 * sendBox.ks
                Repeater
                {
                    model: setupRoot.sendList
                    Rectangle
                    {
                        objectName: "sendItem:" + modelData.id
                        readonly property bool can: modelData.available === true
                        readonly property bool on: can && setupRoot.sendOn[modelData.id] === true
                        width: sendBox.width - 80 * sendBox.ks; height: 60 * sendBox.ks; radius: 8 * sendBox.ks
                        color: on ? "#22222A" : "#1A1A1E"
                        Rectangle
                        {
                            x: 18 * sendBox.ks; anchors.verticalCenter: parent.verticalCenter
                            width: 32 * sendBox.ks; height: width; radius: 4 * sendBox.ks
                            color: parent.on ? "#4FA3E3" : "transparent"; border.width: 2; border.color: parent.on ? "#4FA3E3" : "#5E5E68"
                            Text { anchors.centerIn: parent; visible: parent.parent.on; text: "✓"; color: "#0A1622"; font.bold: true; font.pixelSize: 18 * sendBox.ks }
                        }
                        Text
                        {
                            x: 70 * sendBox.ks; y: 8 * sendBox.ks; width: parent.width - 90 * sendBox.ks; elide: Text.ElideRight
                            text: modelData.title; color: parent.can ? (parent.on ? "#E9E9EE" : "#B8B8C4") : "#5E5E68"; font.bold: true; font.pixelSize: 17 * sendBox.ks
                        }
                        Text
                        {
                            x: 70 * sendBox.ks; y: 34 * sendBox.ks; width: parent.width - 90 * sendBox.ks; elide: Text.ElideRight
                            text: modelData.detail; color: "#8C8C96"; font.pixelSize: 13 * sendBox.ks
                        }
                        MouseArea
                        {
                            anchors.fill: parent
                            enabled: parent.can && !sendBox.busy
                            onClicked:
                            {
                                var on = Object.assign({}, setupRoot.sendOn)
                                on[modelData.id] = !(on[modelData.id] === true)
                                setupRoot.sendOn = on
                            }
                        }
                    }
                }
            }
            Text
            {
                objectName: "sendResult"
                x: 40 * sendBox.ks; y: sendBox.height - 160 * sendBox.ks; width: sendBox.width - 80 * sendBox.ks
                wrapMode: Text.WordWrap
                text: trackEngine && trackEngine.sendResult !== "" ? trackEngine.sendResult
                      : qsTr("Saved as Documents\\QLC+\\to-claude-<date-time>.zip")
                color: trackEngine && trackEngine.sendState === 3 ? "#E3B44F" : "#E9E9EE"
                font.bold: true; font.pixelSize: 16 * sendBox.ks
            }
            Text
            {
                x: 40 * sendBox.ks; y: sendBox.height - 124 * sendBox.ks; width: sendBox.width - 80 * sendBox.ks; elide: Text.ElideRight
                text: qsTr("Then: put it in qlcplus-pr on the Mac (USB stick / AirDrop / OneDrive) and tell me.")
                color: "#8C8C96"; font.pixelSize: 14 * sendBox.ks
            }
            TrackTile
            {
                objectName: "sendCancel"
                x: 40 * sendBox.ks; y: sendBox.height - 92 * sendBox.ks; width: 340 * sendBox.ks; height: 64 * sendBox.ks
                label: sendBox.done ? qsTr("CLOSE") : qsTr("CANCEL")
                enabled: !sendBox.busy
                onTapped: setupRoot.sendOpen = false
            }
            TrackTile
            {
                objectName: "sendMake"
                x: 400 * sendBox.ks; y: sendBox.height - 92 * sendBox.ks; width: sendBox.width - 440 * sendBox.ks; height: 64 * sendBox.ks
                label: sendBox.busy ? qsTr("PACKING ...") : (sendBox.done ? qsTr("MAKE ANOTHER") : qsTr("MAKE THE ZIP"))
                active: !sendBox.busy
                activeColor: "#4FA3E3"
                onTapped:
                {
                    if (!trackEngine || sendBox.busy) return
                    var ids = []
                    for (var k in setupRoot.sendOn)
                        if (setupRoot.sendOn[k] === true) ids.push(k)
                    if (ids.length > 0) trackEngine.sendMake(ids)
                }
            }
        }
    }

    // =====================================================================
    // TRACK_APP_ROOMLIGHT_R637, a page here since TRACK_APP_UI_R700 (Tobias 12-23: "Du maa ogsaa gerne rykke ROOM LIGHT ind i
    // settings"; it was a tile in the top bar and a card over the page): the scenes as the Casambi app has them (the last list
    // the network gave, so it opens at once), the active one lit with when it was set, LEVEL for the scene as a whole. A tap
    // before TRACK is connected goes the moment it is; a scene the network no longer has is not sent
    // =====================================================================
    Item
    {
        id: roomLight
        objectName: "roomLight"
        visible: setupRoot.page === "roomlight" && setupRoot.casRoom.available === true
        anchors.fill: pageArea
        readonly property var r: setupRoot.casRoom
        readonly property var scenes: r.scenes !== undefined ? r.scenes : []
        readonly property string st: r.state !== undefined ? r.state : ""
        readonly property bool busy: st === "lasttrack"
        // the connection: asked for when the page is shown, let go when it is left or SETTINGS closes - once each (a page
        // that is made hidden says so too, with nothing to let go)
        property bool asked: false
        function ask(on)
        {
            if (asked === on || !trackEngine || trackEngine.casambiRoomOpen === undefined) return
            asked = on
            if (on) trackEngine.casambiRoomOpen(); else trackEngine.casambiRoomClose()
        }
        onVisibleChanged: ask(visible)
        Component.onDestruction: ask(false)

        PageHead
        {
            title: qsTr("ROOM LIGHT")
            sub: qsTr("The restaurant's Casambi scenes (network %1), as in the Casambi app.").arg(roomLight.r.network !== undefined ? roomLight.r.network : "PS")
        }
        Rectangle
        {
            id: roomLightRow
            y: 48; width: parent.width; height: 50; radius: 10; color: "#202027"
            Text { x: 16; anchors.verticalCenter: parent.verticalCenter; text: qsTr("CONNECTION"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
            Rectangle
            {
                x: 214; anchors.verticalCenter: parent.verticalCenter; width: 10; height: 10; radius: 5
                color: roomLight.st === "connected" ? "#30C050" : roomLight.st === "connecting" ? "#E3B44F"
                     : (roomLight.st === "error" || roomLight.st === "unset") ? "#E0555A" : "#6E6E78"
            }
            Text
            {
                objectName: "roomLightStatus"
                x: 234; width: parent.width - x - 16; anchors.verticalCenter: parent.verticalCenter
                wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                text: roomLight.r.text !== undefined ? roomLight.r.text : ""
                color: roomLight.st === "error" ? "#F0A0A0" : "#C8C8D0"; font.pixelSize: 13
            }
        }
        Sect { id: roomLightSect; y: roomLightRow.y + roomLightRow.height + 6; title: qsTr("SCENES"); note: qsTr("one tap, and the room goes there") }
        Flickable
        {
            id: roomFlick
            objectName: "roomLightScenes"
            y: roomLightSect.y + roomLightSect.height; width: parent.width
            height: Math.min(Math.max(roomGrid.height, 40), parent.height - y - roomLevelRow.height - 6)
            clip: true
            contentHeight: roomGrid.height
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            Grid
            {
                id: roomGrid
                columns: 3
                spacing: 8
                Repeater
                {
                    model: roomLight.scenes.length
                    Rectangle
                    {
                        id: sceneTile
                        objectName: "roomScene:" + index
                        readonly property var s: roomLight.scenes[index] !== undefined ? roomLight.scenes[index] : ({})
                        width: (roomFlick.width - 2 * roomGrid.spacing) / 3; height: 96; radius: 10
                        color: s.current === true ? "#E8D8A8" : (s.pending === true ? "#3C2E12" : (sceneIn.pressed ? "#33333C" : "#202027"))
                        opacity: roomLight.busy ? 0.4 : 1
                        Column
                        {
                            anchors.centerIn: parent; width: parent.width - 20; spacing: 5
                            Text
                            {
                                width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                                text: String(sceneTile.s.name !== undefined ? sceneTile.s.name : "").toUpperCase()
                                color: sceneTile.s.current === true ? "#2A1D05" : setupRoot.cText
                                font.bold: true; font.pixelSize: 17; font.letterSpacing: 1.3
                            }
                            Text
                            {
                                width: parent.width; horizontalAlignment: Text.AlignHCenter
                                text: sceneTile.s.current === true ? qsTr("set %1").arg(sceneTile.s.setAt)
                                    : sceneTile.s.pending === true ? qsTr("goes when connected ...") : ""
                                visible: text !== ""
                                color: sceneTile.s.current === true ? "#5A4A20" : "#E3B44F"
                                font.pixelSize: 13
                            }
                        }
                        MouseArea
                        {
                            id: sceneIn
                            anchors.fill: parent
                            enabled: !roomLight.busy
                            onClicked: if (trackEngine && sceneTile.s.id !== undefined) trackEngine.casambiScene(sceneTile.s.id, sceneTile.s.name)
                        }
                    }
                }
            }
            Text
            {
                visible: roomLight.scenes.length === 0
                x: 16; y: 10; width: roomFlick.width - 32; wrapMode: Text.Wrap
                text: qsTr("No scenes yet - they show here once TRACK has been connected to the network once.")
                color: setupRoot.cDim; font.pixelSize: 13
            }
        }
        SetRow
        {
            id: roomLevelRow
            y: roomFlick.y + roomFlick.height + 6
            name: qsTr("LEVEL")
            help: qsTr("Dims the chosen scene as a whole; 100 % is as saved in the app. While LAST TRACK runs, it has the lights and this waits.")
            Rectangle
            {
                id: roomLevel
                objectName: "roomLightLevel"
                readonly property real level: roomLight.r.level !== undefined ? roomLight.r.level : 1
                width: Math.round(roomLight.width * 0.46); height: 44; radius: 8; color: "#0A0A0D"
                opacity: roomLight.busy ? 0.4 : 1
                Rectangle { visible: roomLevel.level > 0; x: 3; y: 3; width: (parent.width - 6) * roomLevel.level; height: parent.height - 6; radius: 6; color: "#E8D8A8" }
                Text
                {
                    readonly property real fillEnd: 3 + (parent.width - 6) * roomLevel.level
                    readonly property bool onFill: fillEnd + 10 > parent.width - width - 12       // never half on the fill
                    x: onFill ? fillEnd - width - 12 : parent.width - width - 12; anchors.verticalCenter: parent.verticalCenter
                    text: Math.round(roomLevel.level * 100) + "%"; color: onFill ? "#2A1D05" : "#ECECF0"; font.bold: true; font.pixelSize: 15
                }
                MouseArea
                {
                    objectName: "roomLightLevelDrag"
                    anchors.fill: parent
                    enabled: !roomLight.busy
                    preventStealing: true
                    function give(mx) { if (trackEngine) trackEngine.setCasambiRoomLevel(Math.max(0, Math.min(1, (mx - 3) / (width - 6)))) }
                    onPressed: (mouse) => give(mouse.x)
                    onPositionChanged: (mouse) => give(mouse.x)
                }
            }
        }
    }

    // =====================================================================
    // TRACK_APP_CASAMBIPAGE_R632 (Tobias 11-21, mockup approved "Super - byg nu siden"): SETUP > CASAMBI - LAST TRACK
    // LIGHTS on / off, the connection (a test that TRACK can see the lamps), every lamp with a hand on it, ALL 100 %,
    // BACK, and what LAST TRACK did the last time. The page holds its own connection only while it is open
    // =====================================================================
    Rectangle
    {
        id: casPanel
        objectName: "casambiPanel"
        // TRACK_APP_FIX_R703: asked on its own - opening the page changes casambiPage, and visible ran into itself (a binding loop)
        readonly property bool here: !!trackEngine && trackEngine.casambiPage !== undefined
        visible: setupRoot.trackApp && setupRoot.casambiOpen && here
        anchors.fill: pageArea
        radius: setupRoot.radius
        z: 40
        color: setupRoot.color
        MouseArea { anchors.fill: parent }          // nothing under it takes a finger
        readonly property var page: visible && trackEngine ? trackEngine.casambiPage : ({})
        readonly property var lamps: page.lamps !== undefined ? page.lamps : []
        readonly property string cs: page.state !== undefined ? page.state : "idle"
        readonly property bool connected: page.connected === true
        readonly property bool on: !!trackEngine && trackEngine.casambiOn === true
        readonly property real labW: 188
        readonly property real btnW: 132
        // TRACK_APP_CASDELAY_R639: SHOW DELAY and the delay test
        property bool pickMode: false
        property bool testOpen: false
        readonly property var t: visible && trackEngine && trackEngine.casambiTest !== undefined ? trackEngine.casambiTest : ({})
        readonly property int delayMs: trackEngine && trackEngine.casambiShowDelay !== undefined ? trackEngine.casambiShowDelay : 0
        function startTest(mode) { pickMode = false; testOpen = true; if (trackEngine) trackEngine.casambiTestStart(mode) }
        function closeTest() { if (trackEngine && t.running) trackEngine.casambiTestStop(); testOpen = false }
        onVisibleChanged: { if (!visible) { pickMode = false; closeTest() }   // + TRACK_APP_CASDELAY_R639
                             ask(visible) }
        Component.onDestruction: ask(false)
        // TRACK_APP_UI_R700: once each - SETTINGS opening said close() here with nothing open, and that ended the minute
        // ROOM LIGHT's connection stays after its page (a second tap is quick)
        property bool asked: false
        function ask(on)
        {
            if (asked === on || !trackEngine) return
            asked = on
            if (on) trackEngine.casambiPageOpen(); else trackEngine.casambiPageClose()
        }

        PageHead
        {
            title: qsTr("CASAMBI")
            sub: qsTr("The restaurant's room light over Bluetooth (network %1). TRACK only uses it for LAST TRACK - and here. The page holds the connection only while it is open, and lets go when LAST TRACK starts.")
                  .arg(casPanel.page.network !== undefined ? casPanel.page.network : "PS")
        }
        // TRACK_APP_SETTINGS_R699: the five rows stand on the same cards as every other page's
        Repeater { model: 5; Rectangle { y: 48 + index * 54; width: casPanel.width; height: 50; radius: 10; color: "#202027" } }

        // LAST TRACK LIGHTS
        Text { objectName: "casambiOnLabel"; x: 16; y: 64; width: casPanel.labW; text: qsTr("LAST TRACK LIGHTS"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
        Text
        {
            x: 16 + casPanel.labW + 10; y: 53; height: 40; width: parent.width - x - 140; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: qsTr("ON: over the last track every lamp goes slowly up from where it stands to 100 %. OFF: TRACK leaves Casambi alone.")
            color: "#A0A0AA"; font.pixelSize: 13
        }
        OnOff
        {
            objectName: "casambiOn"
            visible: !casPanel.on
            x: parent.width - 8 - width; y: 53
            active: false
            onTapped: if (trackEngine) trackEngine.casambiOn = true
        }
        OnOff
        {
            objectName: "casambiOff"
            visible: casPanel.on
            x: parent.width - 8 - width; y: 53
            active: true
            onTapped: if (trackEngine) trackEngine.casambiOn = false
        }

        // CONNECTION
        Text { x: 16; y: 118; width: casPanel.labW; text: qsTr("CONNECTION"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
        Rectangle
        {
            objectName: "casambiDot"
            x: 16 + casPanel.labW + 10; y: 122; width: 10; height: 10; radius: 5
            color: casPanel.cs === "connected" ? "#30C050"
                 : casPanel.cs === "connecting" ? "#E3B44F"
                 : (casPanel.cs === "error" || casPanel.cs === "unset") ? "#E0555A" : "#6E6E78"
        }
        Text
        {
            objectName: "casambiStatus"
            x: 16 + casPanel.labW + 28; y: 107; height: 40; width: parent.width - x - 2 * casPanel.btnW - 40; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: casPanel.page.text !== undefined ? casPanel.page.text : ""
            color: casPanel.cs === "error" || casPanel.cs === "unset" ? "#F0A0A0" : "#C8C8D0"; font.pixelSize: 13
        }
        TrackTile
        {
            objectName: "casambiScan"
            x: parent.width - 8 - casPanel.btnW - 8 - casPanel.btnW; y: 107; width: casPanel.btnW; height: 40
            label: qsTr("SCAN AGAIN")
            enabled: casPanel.cs !== "unset" && casPanel.cs !== "lasttrack" && casPanel.cs !== "connecting"
            opacity: enabled ? 1 : 0.4
            onTapped: if (trackEngine) trackEngine.casambiScan()
        }
        TrackTile
        {
            objectName: "casambiDisconnect"
            x: parent.width - 8 - casPanel.btnW; y: 107; width: casPanel.btnW; height: 40
            label: qsTr("DISCONNECT")
            enabled: casPanel.page.running === true
            opacity: enabled ? 1 : 0.4
            onTapped: if (trackEngine) trackEngine.casambiDisconnect()
        }


        // TRACK_APP_CASDELAY_R639: SHOW DELAY - only a show programme's Casambi command leaves this early
        Text { x: 16; y: 226; width: casPanel.labW; text: qsTr("SHOW DELAY"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
        Row
        {
            id: delayRow
            x: 16 + casPanel.labW + 10; y: 215
            spacing: 8
            TrackTile { objectName: "casambiDelayM250"; width: 64; height: 40; label: "-250"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.max(0, casPanel.delayMs - 250) }   // TRACK_APP_CASDELAY2S_R641
            TrackTile { objectName: "casambiDelayM50"; width: 64; height: 40; label: "-50"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.max(0, casPanel.delayMs - 50) }
            TrackTile { objectName: "casambiDelayM10"; width: 64; height: 40; label: "-10"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.max(0, casPanel.delayMs - 10) }
            Rectangle
            {
                width: 110; height: 40; radius: 8; color: "#0A0A0D"
                Text { objectName: "casambiDelayValue"; anchors.centerIn: parent; text: casPanel.delayMs + " ms"; color: "#E8D8A8"; font.bold: true; font.pixelSize: 16 }
            }
            TrackTile { objectName: "casambiDelayP10"; width: 64; height: 40; label: "+10"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.min(3000, casPanel.delayMs + 10) }
            TrackTile { objectName: "casambiDelayP50"; width: 64; height: 40; label: "+50"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.min(3000, casPanel.delayMs + 50) }
            TrackTile { objectName: "casambiDelayP250"; width: 64; height: 40; label: "+250"; onTapped: if (trackEngine) trackEngine.casambiShowDelay = Math.min(3000, casPanel.delayMs + 250) }
        }
        Text
        {
            x: delayRow.x + delayRow.width + 18; y: 215; height: 40; width: parent.width - x - 16; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: qsTr("Show programmes send this much early. Nothing manual waits.")
            color: "#A0A0AA"; font.pixelSize: 13
        }
        // DELAY TEST: the lamps it uses, and three ways to find the number
        Text { x: 16; y: 280; width: casPanel.labW; text: qsTr("DELAY TEST"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
        Text
        {
            objectName: "casambiTestInfo"
            x: 16 + casPanel.labW + 10; y: 269; height: 40; width: testRow.x - x - 16; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: casPanel.pickMode ? qsTr("Tap the lamps to use (gold edge = picked), then DONE")
                : (casPanel.t.picked > 0 ? qsTr("%1 lamp(s) picked · TAP TEST finds the number to use").arg(casPanel.t.picked)
                                         : qsTr("No lamps picked yet - PICK LAMPS, then tap one or more"))
            color: casPanel.pickMode ? "#E3B44F" : "#A0A0AA"; font.pixelSize: 13
        }
        Row
        {
            id: testRow
            anchors.right: parent.right; anchors.rightMargin: 8; y: 269
            spacing: 10
            TrackTile
            {
                objectName: "casambiPickMode"; width: 120; height: 40
                label: casPanel.pickMode ? qsTr("DONE") : qsTr("PICK LAMPS")
                active: casPanel.pickMode; activeColor: "#E3B44F"
                enabled: casPanel.connected && !casPanel.t.running; opacity: enabled ? 1 : 0.4
                onTapped: casPanel.pickMode = !casPanel.pickMode
            }
            TrackTile
            {
                objectName: "casambiTapTest"; width: 110; height: 40; label: qsTr("TAP TEST")
                enabled: casPanel.connected && casPanel.t.picked > 0 && !casPanel.t.running; opacity: enabled ? 1 : 0.4
                onTapped: casPanel.startTest("tap")
            }
            TrackTile
            {
                objectName: "casambiMeasure"; width: 110; height: 40; label: qsTr("MEASURE")
                enabled: casPanel.connected && casPanel.t.picked > 0 && !casPanel.t.running; opacity: enabled ? 1 : 0.4
                onTapped: casPanel.startTest("measure")
            }
            TrackTile
            {
                objectName: "casambiPreview"; width: 110; height: 40; label: qsTr("PREVIEW")
                enabled: casPanel.connected && casPanel.t.picked > 0 && !casPanel.t.running; opacity: enabled ? 1 : 0.4
                onTapped: casPanel.startTest("preview")
            }
        }

        // LAMPS
        Text { x: 16; y: 172; width: casPanel.labW; text: qsTr("LAMPS"); color: setupRoot.cText; font.bold: true; font.pixelSize: 13; font.letterSpacing: 0.7 }
        Text
        {
            x: 16 + casPanel.labW + 10; y: 161; height: 40; width: parent.width - x - 2 * casPanel.btnW - 40; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: qsTr("Drag a lamp to set it now - it changes in the room. BACK puts every lamp where it stood when the page connected.")
            color: "#A0A0AA"; font.pixelSize: 13
        }
        TrackTile
        {
            objectName: "casambiAll"
            x: parent.width - 8 - casPanel.btnW - 8 - casPanel.btnW; y: 161; width: casPanel.btnW; height: 40
            label: qsTr("ALL 100 %")
            enabled: casPanel.connected
            opacity: enabled ? 1 : 0.4
            onTapped: if (trackEngine) trackEngine.casambiAll()
        }
        TrackTile
        {
            objectName: "casambiBack"
            x: parent.width - 8 - casPanel.btnW; y: 161; width: casPanel.btnW; height: 40
            label: qsTr("BACK")
            enabled: casPanel.connected
            opacity: enabled ? 1 : 0.4
            onTapped: if (trackEngine) trackEngine.casambiBack()
        }

        Flickable
        {
            id: casFlick
            objectName: "casambiLamps"
            x: 0; y: 322; width: parent.width; height: parent.height - y - 32   // TRACK_APP_CASDELAY_R639: two rows more above
            clip: true
            contentHeight: casGrid.height
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            Grid
            {
                id: casGrid
                columns: 4
                spacing: 10
                readonly property real cellW: (casFlick.width - 3 * spacing) / 4
                Repeater
                {
                    model: casPanel.lamps.length    // a number: a lamp's word does not rebuild the tile under a finger
                    Rectangle
                    {
                        id: lampTile
                        objectName: "casambiLamp:" + index
                        readonly property var lamp: casPanel.lamps[index] !== undefined ? casPanel.lamps[index] : ({})
                        readonly property bool dead: lamp.online === false || lamp.failed === true
                        readonly property real level: lamp.level !== undefined ? lamp.level : -1
                        property real hand: -1
                        property real sent: -1
                        readonly property real shown: hand >= 0 ? hand : level
                        width: casGrid.cellW; height: 86; radius: 10
                        color: "#202027"
                        opacity: dead ? 0.45 : 1
                        border.width: lamp.picked === true ? 2 : 0            // TRACK_APP_CASDELAY_R639: picked for the test
                        border.color: "#E3B44F"
                        Text
                        {
                            x: 12; y: 10; width: parent.width - 24 - (deadTag.visible ? deadTag.width + 6 : 0); elide: Text.ElideRight
                            textFormat: Text.StyledText
                            text: "<b>" + String(lampTile.lamp.name !== undefined ? lampTile.lamp.name : "").replace(/&/g, "&amp;").replace(/</g, "&lt;")
                                  + "</b><font color='#7A7A84'>&nbsp;&nbsp;" + String(lampTile.lamp.model !== undefined ? lampTile.lamp.model : "").toLowerCase().replace(/</g, "&lt;") + "</font>"
                            color: setupRoot.cText; font.pixelSize: 13
                        }
                        Text
                        {
                            id: deadTag
                            visible: lampTile.dead
                            anchors.right: parent.right; anchors.rightMargin: 10; y: 10
                            text: lampTile.lamp.failed === true && lampTile.lamp.online !== false ? qsTr("DID NOT TAKE IT") : qsTr("NOT ANSWERING")
                            color: "#E0555A"; font.bold: true; font.pixelSize: 10; font.letterSpacing: 1
                        }
                        Rectangle
                        {
                            id: lampFader
                            x: 12; y: parent.height - 8 - height; width: parent.width - 24; height: 40; radius: 8
                            color: lampTile.dead ? "#141416" : "#0A0A0D"
                            clip: true
                            Rectangle
                            {
                                visible: lampTile.shown > 0 && !lampTile.dead
                                x: 3; y: 3; height: parent.height - 6
                                width: (parent.width - 6) * Math.max(0, Math.min(1, lampTile.shown))
                                radius: 6
                                color: "#E8D8A8"
                            }
                            Text
                            {
                                // TRACK_APP_CASLABEL_R636: never half on the fill
                                readonly property real fillEnd: 3 + (parent.width - 6) * Math.max(0, Math.min(1, lampTile.shown))
                                readonly property real rightX: parent.width - width - 10
                                readonly property bool onFill: !lampTile.dead && lampTile.shown > 0 && fillEnd + 10 > rightX
                                x: onFill ? Math.max(8, fillEnd - width - 10) : rightX
                                anchors.verticalCenter: parent.verticalCenter
                                text: lampTile.dead && lampTile.lamp.online === false ? "-"
                                    : lampTile.shown < 0 ? qsTr("level not known")
                                    : Math.round(lampTile.shown * 100) + "%" + (lampTile.shown <= 0 ? qsTr(" \u00B7 off") : "")
                                color: onFill ? "#2A1D05" : (lampTile.shown < 0 ? "#A0A0AA" : "#ECECF0")
                                font.bold: lampTile.shown >= 0; font.pixelSize: 14
                            }
                            MouseArea
                            {
                                anchors.fill: parent
                                enabled: casPanel.connected && lampTile.lamp.online !== false
                                preventStealing: true
                                function at(mx) { return Math.max(0, Math.min(1, (mx - 3) / (width - 6))) }
                                function give(v)
                                {
                                    v = Math.round(v * 100) / 100
                                    lampTile.hand = v
                                    if (Math.abs(v - lampTile.sent) >= 0.01 && trackEngine && lampTile.lamp.id !== undefined)
                                    {
                                        lampTile.sent = v
                                        trackEngine.casambiSet(lampTile.lamp.id, v)
                                    }
                                }
                                onPressed: (mouse) => give(at(mouse.x))
                                onPositionChanged: (mouse) => give(at(mouse.x))
                                onReleased: { lampTile.hand = -1; lampTile.sent = -1 }
                                onCanceled: { lampTile.hand = -1; lampTile.sent = -1 }
                            }
                        }
                        // TRACK_APP_CASDELAY_R639: PICK LAMPS - a tap on a lamp picks it for the test (no level change)
                        MouseArea
                        {
                            objectName: "casambiPick:" + index
                            anchors.fill: parent
                            visible: casPanel.pickMode
                            onClicked: if (trackEngine && lampTile.lamp.id !== undefined) trackEngine.casambiPick(lampTile.lamp.id)
                        }
                    }
                }
            }
        }
        Text
        {
            objectName: "casambiEmpty"
            visible: casPanel.lamps.length === 0
            x: 16; y: 334; width: parent.width - 32; wrapMode: Text.Wrap
            text: casPanel.cs === "connecting" ? qsTr("The lamps show here once TRACK is connected.")
                : casPanel.cs === "connected" ? qsTr("Connected, but the network told of no lamps.")
                : qsTr("No lamps to show - see CONNECTION above.")
            color: "#6E6E78"; font.pixelSize: 13
        }

        // TRACK_APP_CASDELAY_R639: the running test (or its result), over the lamps
        Rectangle
        {
            id: testPanel
            objectName: "casambiTestPanel"
            visible: casPanel.testOpen
            x: 0; y: 322; width: parent.width; height: parent.height - y - 32
            radius: 12
            color: "#17171B"
            border.width: 2; border.color: "#E3B44F"
            MouseArea { anchors.fill: parent }
            readonly property string mode: casPanel.t.mode !== undefined ? casPanel.t.mode : ""
            Text
            {
                objectName: "casambiTestText"
                x: 20; y: 16; width: parent.width - 40 - testButtons.width
                wrapMode: Text.Wrap
                text: casPanel.t.text !== undefined ? casPanel.t.text : ""
                color: setupRoot.cText; font.pixelSize: 15; font.bold: true
            }
            Row
            {
                id: testButtons
                anchors.right: parent.right; anchors.rightMargin: 16; y: 12
                spacing: 10
                TrackTile
                {
                    objectName: "casambiTestUse"; width: 150; height: 40
                    visible: !casPanel.t.running && casPanel.t.result >= 0
                    label: qsTr("USE %1 ms").arg(casPanel.t.result)
                    active: true; activeColor: "#E3B44F"
                    onTapped: if (trackEngine) trackEngine.casambiTestUse()
                }
                TrackTile
                {
                    objectName: "casambiTestStop"; width: 110; height: 40
                    label: casPanel.t.running ? qsTr("STOP") : qsTr("CLOSE")
                    onTapped: casPanel.closeTest()
                }
            }
            // TAP TEST: a big place to tap - pressed, not released, counts
            Rectangle
            {
                objectName: "casambiTapArea"
                visible: testPanel.mode === "tap"
                x: 20; y: 70; width: parent.width - 40; height: parent.height - y - 20
                radius: 12
                color: tapArea.pressed ? "#3A3424" : "#22222A"
                Text { anchors.centerIn: parent; text: qsTr("TAP HERE when the lamp goes UP"); color: "#E8D8A8"; font.bold: true; font.pixelSize: 24; font.letterSpacing: 2 }
                MouseArea { id: tapArea; anchors.fill: parent; onPressed: if (trackEngine) trackEngine.casambiTap() }
            }
            // PREVIEW: the beat on the screen; the lamps should come up with it
            Rectangle
            {
                objectName: "casambiPreviewDot"
                visible: testPanel.mode === "preview"
                width: 140; height: 140; radius: 70
                anchors.centerIn: parent; anchors.verticalCenterOffset: 30
                color: casPanel.t.dot === true ? "#E8D8A8" : "#26262C"
            }
            Text
            {
                visible: testPanel.mode === "preview"
                anchors.horizontalCenter: parent.horizontalCenter; y: parent.height - 40
                text: qsTr("SHOW DELAY %1 ms - lamp late: more; lamp early: less").arg(casPanel.delayMs)
                color: "#A0A0AA"; font.pixelSize: 13
            }
            // MEASURE: per lamp
            Column
            {
                visible: (casPanel.t.lamps || []).length > 0 && testPanel.mode !== "tap" && testPanel.mode !== "preview"
                x: 20; y: 80; width: parent.width - 40
                spacing: 6
                Repeater
                {
                    model: casPanel.t.lamps || []
                    Text
                    {
                        width: parent.width; elide: Text.ElideRight
                        text: modelData.name + "   " + (modelData.median >= 0 ? qsTr("%1 ms  (%2-%3, %4 timed)").arg(modelData.median).arg(modelData.min).arg(modelData.max).arg(modelData.n)
                                                                               : qsTr("no answer"))
                              + (modelData.timeouts > 0 ? qsTr("  ·  %1 without answer").arg(modelData.timeouts) : "")
                        color: "#C8C8D0"; font.pixelSize: 14
                    }
                }
            }
        }

        Text
        {
            objectName: "casambiLastRun"
            x: 2; y: parent.height - 22; width: parent.width - 4; elide: Text.ElideRight
            text: qsTr("LAST RUN: ") + (casPanel.page.lastRun ? casPanel.page.lastRun : qsTr("none yet"))
                  + qsTr("  \u00B7  Names come from the Casambi app.")
            color: "#8A8A94"; font.pixelSize: 12
        }
    }

    // ------------------------------------------------- TRACK_APP_UI_R560: ROOM
    // Tobias 11-05: "byg ogsaa rummet i miniformat" - "kun et tab paa telefonen og saa i settings paa rigget". The room
    // map (rig_room.json) seen from above with the DJ at the bottom: every lamp lit as QLC+ sends it now
    // (trackEngine.roomNow(), read 4 times a second while it is open). Only reads - nothing here sends anything.
    Rectangle
    {
        id: roomPanel
        objectName: "roomPanel"
        visible: setupRoot.trackApp && setupRoot.roomOpen
        anchors.fill: pageArea
        radius: setupRoot.radius
        z: 40
        color: setupRoot.color
        property var lamps: []
        function swatch(c)
        {
            switch (c)
            {
            case "white": return "#F2F2F5"
            case "red": return "#E0555A"
            case "blue": return "#3E6FE8"
            case "cyan": return "#3CC8D8"
            case "green": return "#30C050"
            case "magenta": return "#D040C0"
            case "yellow": return "#E0D030"
            case "orange": return "#E08030"
            case "purple": return "#8A4BE0"       // TRACK_APP_FIX_R567
            case "pink": return "#E0609A"
            case "uv": return "#7030C0"
            case "amber": return "#E0A040"
            }
            return "#F2F2F5"
        }
        readonly property color roomColour: swatch(trackEngine ? trackEngine.currentColour : "")
        Timer
        {
            interval: 250; repeat: true; triggeredOnStart: true
            running: roomPanel.visible && !!trackEngine && (trackEngine.roomMap !== undefined || trackEngine.roomNow !== undefined)
            onTriggered: roomPanel.lamps = trackEngine.roomMap !== undefined ? trackEngine.roomMap() : trackEngine.roomNow()   // TRACK_APP_ROOM_R563
        }
        PageHead
        {
            title: qsTr("ROOM")
            sub: qsTr("Seen from above, as the drawing - the DJ at the bottom, each lamp with its DMX address, lit as QLC+ lights it now.")
        }
        // TRACK_APP_ROOM_R563 (Tobias 11-06: "lav det efter tegningen vi har, og tilfoej gerne DMX adresser paa dem,
        // saa vi hurtigt kan slaa dem op"): the room as his drawing (its proportions, the wine shelf, the pillars,
        // the DJ booth), every lamp where it hangs with its DMX address; the list on the right finds one - a tap
        // on a row (or a lamp) rings it on the map
        Item
        {
            id: roomMap
            objectName: "roomMap"
            x: 0; y: 48; width: parent.width; height: parent.height - 76
            property int pick: -1                         // the DMX address ringed (-1 none)
            readonly property var shape: roomPanel.visible && !!trackEngine && trackEngine.roomShape !== undefined ? trackEngine.roomShape() : ({})
            readonly property real aspect: shape.aspect !== undefined ? shape.aspect : 0.625
            readonly property real listW: Math.min(560, width * 0.36)
            readonly property real roomH: height - 24
            readonly property real roomW: Math.min(roomH * aspect, width - listW - 60)
            readonly property real ox: Math.max(10, (width - listW - 30 - roomW) / 2)
            readonly property real oy: 12
            function px(v) { return ox + v * roomW }
            function py(v) { return oy + (1 - v) * roomH }
            function kindName(k)
            {
                switch (k)
                {
                case "wash": return qsTr("WASH")
                case "strobe": return qsTr("STROBE")
                case "eyes": return qsTr("MINI 4 EYES")
                case "bar": return qsTr("LASER BAR")
                case "laser": return qsTr("ANIMATION LASER")
                case "haze": return qsTr("HAZE")
                }
                return k.toUpperCase()
            }
            // TRACK_APP_ROOM_R566: a lamp's size; its address goes right (left by the right wall) - or the other
            // side, or below, where another lamp sits in the way
            function lampW(L)
            {
                var k = L.k
                if (k === "strobe")
                    return L.r === "v" ? 26 : 44         // a strobe is long: across, or upright (82, 111)
                return k === "bar" ? 14 : (k === "wash" ? 28 : (k === "ball" ? 20 : (k === "laser" ? 18 : (k === "haze" ? 16 : 14))))
            }
            function lampH(L)
            {
                if (L.k === "strobe")
                    return L.r === "v" ? 44 : 26
                return L.k === "bar" ? Math.max(48, Math.min(roomH * 0.085, 96)) : lampW(L)
            }
            function belowX(lamp, tw)
            {
                // under the lamp, kept inside the walls
                return Math.max(ox + 3, Math.min(px(lamp.x) - tw / 2, ox + roomW - 3 - tw))
            }
            function labelSide(lamp, tw, th)
            {
                var X = px(lamp.x), Y = py(lamp.y), w = lampW(lamp), h = lampH(lamp)
                var tries = lamp.x > 0.80 ? [1, 2, 0] : [0, 1, 2]
                var all = roomPanel.lamps
                for (var t = 0; t < tries.length; t++)
                {
                    var s = tries[t]
                    var x0 = s === 0 ? X + w / 2 + 5 : (s === 1 ? X - w / 2 - 5 - tw : belowX(lamp, tw))
                    var y0 = s === 2 ? Y + h / 2 + 2 : Y - th / 2
                    if (x0 < ox + 2 || x0 + tw > ox + roomW - 2)
                        continue
                    var clash = false
                    for (var i = 0; i < all.length && !clash; i++)
                    {
                        var o = all[i]
                        if (o.dmx === lamp.dmx && o.x === lamp.x && o.y === lamp.y)
                            continue
                        var ow = lampW(o), oh = lampH(o), lx = px(o.x) - ow / 2, ly = py(o.y) - oh / 2
                        if (x0 < lx + ow && x0 + tw > lx && y0 < ly + oh && y0 + th > ly)
                            clash = true
                    }
                    if (!clash)
                        return s
                }
                return tries[0]
            }
            // the walls
            Rectangle
            {
                objectName: "roomWalls"
                x: roomMap.ox; y: roomMap.oy; width: roomMap.roomW; height: roomMap.roomH
                radius: 6; color: "#16171B"
                border.width: 2; border.color: "#4A4A54"
            }
            // the wine shelf and the pillars
            Rectangle
            {
                readonly property var b: roomMap.shape.shelf !== undefined ? roomMap.shape.shelf : [0, 0, 0, 0]
                x: roomMap.px(b[0]); y: roomMap.py(b[3]); width: (b[1] - b[0]) * roomMap.roomW; height: (b[3] - b[2]) * roomMap.roomH
                color: "#24262B"; border.width: 1; border.color: "#3A3C44"
                Text
                {
                    anchors.centerIn: parent; rotation: -90
                    text: qsTr("WINE SHELF"); color: "#5E606A"; font.bold: true; font.pixelSize: 12; font.letterSpacing: 2
                }
            }
            Repeater
            {
                model: roomMap.shape.pillars !== undefined ? roomMap.shape.pillars : []
                Rectangle
                {
                    readonly property var b: modelData
                    x: roomMap.px(b[0]); y: roomMap.py(b[3]); width: (b[1] - b[0]) * roomMap.roomW; height: (b[3] - b[2]) * roomMap.roomH
                    color: "#0A0A0C"; border.width: 1; border.color: "#33343A"
                }
            }
            // the DJ booth, against the front wall
            Item
            {
                // a dome on the front wall, as the drawing's arc
                readonly property var b: roomMap.shape.dj !== undefined ? roomMap.shape.dj : [0.236, 0.771, 0, 0.067]
                x: roomMap.px(b[0]); width: (b[1] - b[0]) * roomMap.roomW
                height: Math.max(24, (b[3] - b[2]) * roomMap.roomH)
                y: roomMap.py(0) - height
                clip: true
                Rectangle
                {
                    width: parent.width; height: 2 * parent.height
                    radius: Math.min(width, height) / 2
                    color: "#3A2F16"; border.width: 2; border.color: "#C9A24A"
                }
                Text
                {
                    anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 4
                    text: "DJ"; color: "#E3B44F"; font.bold: true; font.pixelSize: 13; font.letterSpacing: 2
                }
            }
            // the lamps, each with its DMX address
            Repeater
            {
                model: roomPanel.lamps.length                    // TRACK_APP_FIX_R567: a count - the items stay
                Item
                {
                    readonly property var lamp: roomPanel.lamps[index] || ({})
                    readonly property string k: lamp.k
                    readonly property real l: lamp.l
                    readonly property int dmx: lamp.dmx !== undefined ? lamp.dmx : 0
                    readonly property bool picked: dmx > 0 && roomMap.pick === dmx
                    readonly property color c: lamp.c !== "" ? lamp.c : roomPanel.roomColour
                    readonly property real w: roomMap.lampW(lamp)   // TRACK_APP_ROOM_R566
                    readonly property real h: roomMap.lampH(lamp)
                    readonly property var eyes: lamp.e !== undefined ? lamp.e : []
                    objectName: "roomLamp:" + dmx
                    x: roomMap.px(lamp.x) - w / 2
                    y: roomMap.py(lamp.y) - h / 2
                    width: w; height: h
                    z: picked ? 3 : 1
                    Rectangle
                    {
                        anchors.fill: parent
                        radius: parent.k === "strobe" || parent.k === "haze" ? 4 : (parent.k === "bar" ? 3 : (parent.k === "laser" ? 2 : width / 2))
                        rotation: parent.k === "laser" ? 45 : 0
                        color: parent.eyes.length > 0 ? "#1A1A20" : (parent.k === "ball" ? "transparent" : (parent.k === "haze" ? "#2A2C33" : (parent.l > 0.02 ? parent.c : "#2C2C35")))
                        opacity: parent.eyes.length > 0 || parent.k === "ball" || parent.l <= 0.02 ? 1.0 : 0.25 + 0.75 * parent.l
                        border.width: parent.eyes.length > 0 ? 1 : (parent.k === "ball" ? 2 : (parent.k === "haze" ? 1 : 0))
                        border.color: parent.eyes.length > 0 ? "#4A4A54" : "#8A8A94"
                    }
                    Column
                    {
                        // TRACK_APP_ROOM_R566: the bar's eight eyes ("Laser Color 1" at the top), each as it lights
                        id: eyeCol
                        objectName: "roomEyes:" + parent.dmx
                        visible: parent.eyes.length > 0
                        readonly property real lit: parent.l
                        x: 3; y: 3; width: parent.width - 6
                        spacing: 2
                        Repeater
                        {
                            model: eyeCol.visible ? eyeCol.parent.eyes.length : 0    // TRACK_APP_FIX_R567
                            Rectangle
                            {
                                readonly property string eye: eyeCol.parent.eyes[index] !== undefined ? eyeCol.parent.eyes[index] : ""
                                readonly property bool on: eye !== "" && eyeCol.lit > 0.02
                                width: eyeCol.width
                                height: Math.max(2, (eyeCol.parent.height - 6 - 2 * 7) / 8)
                                radius: 1.5
                                color: on ? (eye === "*" ? roomPanel.roomColour : swatch(eye)) : "#2C2C35"
                                opacity: on ? 0.35 + 0.65 * eyeCol.lit : 1.0
                            }
                        }
                    }
                    Rectangle
                    {
                        // found: a white ring
                        visible: parent.picked
                        anchors.centerIn: parent
                        width: Math.max(parent.w, parent.h) + 16; height: width; radius: width / 2
                        color: "transparent"; border.width: 3; border.color: "#FFFFFF"
                    }
                    Text
                    {
                        visible: parent.dmx > 0
                        readonly property int side: roomMap.labelSide(lamp, implicitWidth, implicitHeight)   // TRACK_APP_ROOM_R566
                        x: side === 1 ? -implicitWidth - 5 : (side === 0 ? parent.width + 5 : roomMap.belowX(lamp, implicitWidth) - parent.x)
                        y: side === 2 ? parent.height + 2 : (parent.height - implicitHeight) / 2
                        // TRACK_APP_ROOMNAMES_R705: on a small screen (1280x720: the room is 310 px wide) "376 · BAR 5" lay over the
                        // strobe beside it and "357 · BAR 4" over the wine shelf - the address alone there; the list has the name
                        text: parent.dmx + (lamp.t !== undefined && lamp.t !== "" && (roomMap.roomW > 400 || parent.picked) ? " · " + lamp.t : "")
                        color: parent.picked ? "#FFFFFF" : (parent.l > 0.02 ? "#C8C8D0" : "#7A7A84")
                        font.bold: parent.picked || parent.l > 0.02; font.pixelSize: 12
                    }
                    MouseArea
                    {
                        anchors.fill: parent; anchors.margins: -8
                        onClicked: roomMap.pick = (roomMap.pick === parent.dmx ? -1 : parent.dmx)
                    }
                }
            }
            // the list: every address, what it is, how lit now - a tap finds it on the map
            Rectangle
            {
                id: roomList
                objectName: "roomList"
                x: roomMap.width - roomMap.listW; y: 0; width: roomMap.listW; height: roomMap.height
                radius: 12; color: "#121216"
                readonly property var rows:
                {
                    var r = []
                    for (var i = 0; i < roomPanel.lamps.length; i++)
                        if (roomPanel.lamps[i].dmx > 0)
                            r.push(roomPanel.lamps[i])
                    r.sort(function(a, b) { return a.dmx - b.dmx })
                    return r
                }
                Text
                {
                    x: 16; y: 10
                    text: qsTr("DMX") + "      " + qsTr("LAMP") ; color: "#8A8A94"; font.bold: true; font.pixelSize: 12; font.letterSpacing: 1.4
                }
                Text
                {
                    anchors.right: parent.right; anchors.rightMargin: 16; y: 10
                    text: qsTr("NOW"); color: "#8A8A94"; font.bold: true; font.pixelSize: 12; font.letterSpacing: 1.4
                }
                Flickable
                {
                    x: 8; y: 34; width: parent.width - 16; height: parent.height - 42
                    contentHeight: listCol.implicitHeight; clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    Column
                    {
                        id: listCol
                        width: parent.width
                        spacing: 2
                        Repeater
                        {
                            model: roomList.rows.length                    // TRACK_APP_FIX_R567: a count - the rows stay
                            Rectangle
                            {
                                readonly property var rowData: roomList.rows[index] || ({})
                                objectName: "roomRow:" + rowData.dmx
                                readonly property bool picked: roomMap.pick === rowData.dmx
                                width: listCol.width; height: Math.max(26, Math.min(34, (roomList.height - 50) / Math.max(1, roomList.rows.length) - 2))
                                radius: 6
                                color: picked ? "#2E3A52" : (index % 2 ? "#17171C" : "transparent")
                                Text
                                {
                                    x: 8; anchors.verticalCenter: parent.verticalCenter; width: 56
                                    text: rowData.dmx; color: "#E6E6EA"; font.bold: true; font.pixelSize: 14
                                }
                                Text
                                {
                                    x: 66; anchors.verticalCenter: parent.verticalCenter
                                    text: roomMap.kindName(rowData.k) + (rowData.t !== "" && rowData.k !== "haze" ? "  ·  " + rowData.t : "")
                                          + (rowData.on === false ? "  ·  " + qsTr("not in the show") : "")
                                    color: rowData.on === false ? "#C07A5A" : "#A8A8B2"; font.bold: true; font.pixelSize: 12; font.letterSpacing: 0.6
                                }
                                Rectangle
                                {
                                    // how lit now (the lamp's colour)
                                    anchors.right: parent.right; anchors.rightMargin: 8; anchors.verticalCenter: parent.verticalCenter
                                    width: 64; height: 8; radius: 4; color: "#24242C"
                                    visible: rowData.k !== "haze"
                                    Rectangle
                                    {
                                        width: parent.width * Math.max(0, Math.min(1, rowData.l)); height: parent.height; radius: 4
                                        color: rowData.c !== "" ? rowData.c : roomPanel.roomColour
                                    }
                                }
                                MouseArea
                                {
                                    anchors.fill: parent
                                    onClicked: roomMap.pick = (roomMap.pick === rowData.dmx ? -1 : rowData.dmx)
                                }
                            }
                        }
                    }
                }
            }
        }
        Text
        {
            x: 2; y: parent.height - 22; width: parent.width - 4; elide: Text.ElideRight
            text: qsTr("dark = off  ·  bright = full  ·  tap an address or a lamp to find it  ·  AL1 = 203 down left by the DJ, AL2 = 219 up right at the back")   // TRACK_APP_ROOM_R564
            color: "#6E6E78"; font.pixelSize: 12
        }
    }
}
