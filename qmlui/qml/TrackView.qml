/*
  Q Light Controller Plus
  TrackView.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_LAYOUT_V2 - the layout branch (proposal 8, Tobias 10-07: "byg det og
// tilfoej ogsaa multitouch"). The generator keeps writing this file into a tree
// whose TrackView.qml carries this marker; the classic page stays on the main
// branch. (TRACK_TOUCH_LAYOUT_R137: the generator's legacy normaliser keys on
// this marker, so the old migration patches run on the classic text, not here.)

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.qlcplus.classes 1.0
import "."

Rectangle
{
    id: trackViewRoot
    // TRACK_APP_UI_R548 (track-app branch, Tobias 11-04: "fjern de knapper vi alligevel ikke kan bruge
    // mere", mockup approved): the TRACK app reads the CDJs itself - no Beat Link Trigger on its page,
    // and its update is its own (trackAppCtl, qmlui/trackapp.cpp). Without --track-app: as before
    readonly property bool trackApp: typeof trackAppCtl !== "undefined" && !!trackAppCtl && trackAppCtl.active === true
    // TRACK_APP_UI_R560: the palette's colours no group on stage can show (their tiles toned down) and the
    // clock's ENERGY now / in 15 min - read once a second, both only read
    property var darkColours: []
    property int clockNow: -1
    property int clockSoon: -1
    Timer
    {
        interval: 1000; repeat: true; triggeredOnStart: true
        running: trackViewRoot.trackApp && !!trackEngine && trackEngine.coloursDark !== undefined
        onTriggered:
        {
            trackViewRoot.darkColours = trackEngine.coloursDark()
            trackViewRoot.clockNow = trackEngine.clockTargetAt(0)
            trackViewRoot.clockSoon = trackEngine.clockTargetAt(15)
        }
    }
    readonly property int cdjCount: trackApp ? trackAppCtl.cdjCount : 0
    // TRACK_APP_NOCDJS_R577: "no CDJs" as before (the R575 bltFeeds exception is gone)
    // TRACK_APP_BARS_R552: the POSITION row's page - "heads" (as before) or "bars"
    property string posPage: "heads"
    // TRACK_APP_UI_R561: the animation lasers in his hand (the LASER page) - ON, a side or a size
    readonly property bool aniHand: trackApp && !!trackEngine && trackEngine.aniHand === true
    property bool aniListOpen: false
    readonly property bool barsHand: trackApp && !!trackEngine && (trackEngine.barsOn || trackEngine.barsAim !== "")
    // TRACK_APP_SETUP_R550 (Tobias 11-04: "FULL AUTO (skal altid vaere paa, saa unoedvendig)"): kept on
    Timer
    {
        interval: 2000; repeat: true; triggeredOnStart: true
        running: trackViewRoot.trackApp && !!trackEngine
        onTriggered: if (trackEngine && trackEngine.fullAuto === false) trackEngine.fullAuto = true
    }
    // SAVED_LOOKS_UI: approved 21/10, including touch scroll and outside-to-close.
    readonly property bool savedUiAvailable: true
    readonly property bool savedUndoAvailable: !!trackEngine && trackEngine.canUndoLook
    property bool savedSaveFeedback: false
    property bool savedFavoritesOpen: false
    property bool savedRecentOpen: false
    // TRACK_APP_LIVEFREE_R576: the LIVE card's left edge (the popups' closers stop there) and its tiles' presses
    function liveLeftNow() { return liveCard ? Math.max(0, liveCard.mapToItem(trackViewRoot, 0, 0).x - trackViewRoot.g / 2) : width }
    function liveTouched() { aniListOpen = false; savedRecentOpen = false; bltGuideOpen = false }
    function hookLive(item)
    {
        if (!item || !item.children)
            return
        for (var i = 0; i < item.children.length; i++)
        {
            var c = item.children[i]
            if (c.holdEnabled !== undefined && c.pressedAt !== undefined)
                c.pressedAt.connect(trackViewRoot.liveTouched)
            else
                hookLive(c)
        }
    }
    // TRACK_APP_FIX_R575 (review): an open LASER list / RECENT SAVED ate the next press on BLACKOUT or FLASH and
    // stayed open all night - they close by themselves after 12 s, the list when its page goes
    Timer { interval: 12000; running: trackViewRoot.aniListOpen; onTriggered: trackViewRoot.aniListOpen = false }
    Timer { interval: 12000; running: trackViewRoot.savedRecentOpen; onTriggered: trackViewRoot.savedShut(600) }
    function savedShut(ms) { if (recentPopup.visible) tapVeil.over(recentPopup, ms); savedRecentOpen = false }      // TRACK_APP_MIXVIEW_R704: as planShut()
    onPosPageChanged: aniListOpen = false
    // TRACK_APP_FIX_R701: only while they are on the screen - the engine says savedLooksChanged at every section change
    // that moves a look's next section, and both lists (every saved look, twice) were built again behind the page
    readonly property var savedRows: trackEngine && savedFavoritesOpen && setupOpen ? trackEngine.savedLooks : []
    readonly property var savedRecentRows: trackEngine && savedRecentOpen ? trackEngine.recentSavedLooks : []
    readonly property bool savedRecentEmpty: savedRecentRows.length === 0
    onSavedFavoritesOpenChanged: if (savedFavoritesOpen) savedRecentOpen = false
    onSetupOpenChanged: { savedRecentOpen = false; if (!setupOpen) savedFavoritesOpen = false }
    onHelpOpenChanged: if (helpOpen) savedRecentOpen = false
    anchors.fill: parent
    color: "#0A0A0D"                    // R403_TONES: page, card, tile - parted by tone alone

    // ---------------------------------------------------------------------
    // TRACK_APP_TIDY_R707 (Tobias 12-24: "byg 1 ryddet op layoutet", the mockup approved as drawn). ONE GRID, drawn for
    // the lys-PC - 3072x1920 at 150 % leaves the page 2048 x 1160 - and scaled from there: ks for heights and type, kw for
    // the column widths. Seven rows, the same seven in all three cards: a row is never under 48 px, its gap is g, and what
    // is two rows high is 2 * rowH + g. Every size of the deck and the top bar is here, none is worked out in a card.
    // ---------------------------------------------------------------------
    readonly property real ks: Math.max(0.6, Math.min(width / 2048, height / 1160))
    readonly property real kw: Math.max(0.6, width / 2048)
    property real touchH: Math.max(UISettings.iconSizeMedium * 1.4, 50)     // the lists and warnings over the page (not the grid)
    // the page, from the top: topM, topH, gapB, the track, gapB, deckH, and gapB + footH for the bottom line
    readonly property real mx: Math.round(20 * kw)            // page side margin
    readonly property real topM: Math.round(14 * ks)
    readonly property real gapB: Math.max(8, Math.round(12 * ks))   // between the page's blocks
    readonly property real topH: Math.max(52, Math.round(84 * ks))  // the top bar: one line ...
    readonly property real topT: Math.max(48, Math.round(58 * ks))  // ... and one height for all its tiles
    readonly property real railH: Math.max(56, Math.round(68 * ks)) // the strip under the wave (not R707's: as approved)
    readonly property real deckH: 2 * cardPad + 7 * rowH + 6 * g
    readonly property real footH: Math.max(36, Math.round(42 * ks))
    // the deck: three cards, seven rows
    readonly property real cardPad: Math.max(11, Math.round(18 * ks))      // inside a card, all four sides
    readonly property real rowH: Math.max(48, Math.round(60 * ks))
    readonly property real g: Math.max(6, Math.round(11.5 * ks - 0.7))     // between the rows (and LIVE's two columns)
    readonly property real cg: Math.max(5, Math.round(9.5 * ks - 0.5))     // between what stands side by side in RIG and LOOK
    readonly property real tileR: Math.round(Math.max(7, 10 * ks))         // every tile's corner
    readonly property real gripW: Math.max(14, Math.round(18 * ks))        // a fader's grip
    readonly property real rigW: Math.round(614 * kw)
    readonly property real liveW: Math.round(392 * kw)                     // LOOK has what is left
    // RIG's columns: the pad, the name (what is left) with its mark, the switch, the fader
    readonly property real padW: Math.max(46, Math.round(60 * kw))
    readonly property real markW: Math.max(26, Math.round(42 * kw))
    readonly property real swW: Math.max(44, Math.round(62 * kw))
    readonly property real trimW: Math.round(178 * kw)
    // LOOK's: the label, AUTO, the tiles (what is left). LIVE's: two halves; STUTTER has three choices, DROP HIT four, 2 px apart
    readonly property real labW: Math.round(97 * kw)
    readonly property real autoW: Math.round(118 * kw)
    readonly property real segW: Math.max(48, Math.round(72 * kw))
    readonly property bool narrow: width < 1500                            // FADE and CHASE without their icons
    // R481_CLOCK (Tobias 10-19, mockup B): the time, big, in the middle of the top bar
    property string clockHM: Qt.formatTime(new Date(), "hh:mm")
    property string clockS: Qt.formatTime(new Date(), "ss")
    Timer
    {
        interval: 1000; running: true; repeat: true
        onTriggered: { var d = new Date(); trackViewRoot.clockHM = Qt.formatTime(d, "hh:mm"); trackViewRoot.clockS = Qt.formatTime(d, "ss") }
    }
    function fs(px) { return Math.max(10, Math.round(px * ks)) }
    // the type of the tidied page: nothing under 11 px, and what is read from a step away gives least on a low screen.
    // whole pixels - a font has no halves
    function ts(px)
    {
        if (ks < 0.75) switch (px) { case 34: return 24; case 20: return 15; case 17: return 13; case 16: case 15: return 12 }
        return Math.max(11, Math.round(px * ks))
    }
    readonly property real tileAir: ks < 0.75 ? 0.02 : 0.06       // the air between a tile's letters

    // THE COLOUR RULE, one for the whole page (TRACK_APP_TIDY_R707):
    //   quiet green   the engine has it (cAuto, cAutoInk, the dot cGreen)
    //   gold          he has it, and the same tile gives it back (cGold, cGoldInk; soft: gold words on a dark tile)
    //   a toned tile  the engine plays or guesses it: toned(colour)
    //   a full tile   he chose it: the colour itself, inkOn(colour)
    // Flat: no gradient, no glow, no shadow, no line round anything
    readonly property color cCard:    "#141418"
    readonly property color cBtn:     "#202027"
    readonly property color cText:    "#E9E9EE"
    readonly property color cMute:    "#8C8C96"
    readonly property color cDim:     "#5E5E68"
    // TRACK_APP_UI_R700: the air between a tile's letters. Under about 1600 px the type stands at its smallest (10 px)
    // while the tiles still shrink: MAGENTA, NEXT LOOK and ALL AUTO ran into their edges
    readonly property real air: ks < 0.75 ? 0.02 : 0.08
    readonly property color cGreen:   "#6ECD82"
    readonly property color cGold:    "#E3B44F"
    readonly property color cInk:     "#D6D6DC"      // a tile's words at rest
    readonly property color cWell:    "#0A0A0D"      // a fader's track
    readonly property color cAuto:    "#18261C"
    readonly property color cAutoInk: "#7FD894"
    readonly property color cGoldInk: "#1A1205"
    readonly property color cSoft:    "#A9A9B3"      // the second line of a dark tile
    readonly property color cPick:    "#3D3D47"      // chosen, and nobody's: 1x, the rate and the kind that stand
    readonly property color cChip:    "#2A2418"      // a warning in the top bar: LAST TRACK, UPDATE, STOP TEST, OLD SHOW FILE
    readonly property color cUnlit:   "#33333B"      // a lamp's fader while the lamp is dark
    function blend(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    function toned(c) { return blend(cBtn, c, 0.34) }              // a tile the engine plays
    function guessed(c) { return blend(cBtn, c, 0.42) }            // a lamp's mark: the engine's plan for the next section
    function light(c) { return blend(c, Qt.color("#FFFFFF"), 0.38) }        // a colour as words on a dark tile; a fader's grip
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    function inkOn(c) { return lum(c) > 0.5 ? "#101010" : "#FFFFFF" }
    readonly property color cBlue:    "#4FA3E3"

    property int beatCount: trackManager ? trackManager.beatCount : 0
    readonly property bool testOn: !!trackManager && trackManager.testTrack === true   // R450_TEST_TRACK
    property int currentBeat: trackManager ? trackManager.currentBeat : 0
    property string liveState: trackManager ? trackManager.currentState : "normal"
    property var states: [ "normal", "break", "build", "drop" ]

    property var divValues: [ 0, 4000, 2000, 1000, 500, 250, 125 ]
    property var divLabels: [ "-", "4/1", "2/1", "1/1", "1/2", "1/4", "1/8" ]

    property bool setupOpen: false
    property bool helpOpen: false        // runde 393: the guide over the page
    // R436_SHOW_CHECK: the show file lacks what this build counts on
    readonly property bool oldShow: trackEngine && trackEngine.showMissing ? trackEngine.showMissing.length > 0 : false
    property bool oldShowOpen: false     // the chip asked for the dialog again
    property bool oldShowMore: false
    // R402_MOTION (runde 402): the page's motion - presses, fades, the beat, the
    // faders' glide. The Qt check turns it off to read every end state at once
    property bool animate: true
    // the beat in the bar, 0..3, from the track's own downbeat (as barOf)
    readonly property int beatInBar: currentBeat > 0
        ? (((currentBeat - 1 - (trackManager ? (trackManager.downbeat || 0) : 0)) % 4) + 4) % 4 : -1

    // TRACK_APP_TIDY_R707: what runs by hand, in the order of LOOK's rows. Each part's AUTO tile and ALL AUTO read this one
    // list (ALL AUTO also gives HAZE / FAN back when the show has a hazer, Tobias 20-10). COLOUR is his from the first tile he
    // taps, also with two and more taking turns: the tiles in full colour are his
    // TRACK_APP_SOLO_R707 (Tobias 12-25, drawn and approved): SOLO, beside ALL AUTO - one lamp type alone on the stage until the
    // section that plays is over. The engine says which types the rig has (soloTypes), which can be tapped now (soloReady),
    // which one runs (solo) and what comes after it (soloUntil). An engine without it: no row, ALL AUTO has the whole of it.
    // As one string: the engine says its list again now and then, and the same list must not build the tiles anew
    readonly property string soloHas: trackEngine && trackEngine.soloTypes ? trackEngine.soloTypes.join("|") : ""
    // TRACK_APP_SOLO_R712 (Tobias 12-25: more than one lamp type at a time): every tile is its own on and off, soloOn has those
    // that are on ("|" between them, as soloHas). An engine that knows one at a time: that one
    readonly property string soloNow: !trackEngine ? "" : trackEngine.soloOn && trackEngine.soloOn.length > 0 ? trackEngine.soloOn.join("|") : trackEngine.solo ? trackEngine.solo : ""
    readonly property string soloCan: trackEngine && trackEngine.soloReady ? "|" + trackEngine.soloReady.join("|") + "|" : ""
    property int soloAt: -4
    property string soloLast: ""
    function soloTap(type)
    {
        // a bounce would end what the tap began (or begin what it ended). Another tile is another tap
        if (!trackEngine || (type === soloLast && bounced(soloAt))) return
        trackEngine.soloTap(type)
        soloLast = type
        soloAt = tapTaken()
    }
    readonly property bool energyHand: !!trackEngine && !trackEngine.roomAuto
    readonly property bool sectionHand: !!trackManager && trackManager.overrideState !== ""
    readonly property bool beamsHand: !!trackEngine && trackEngine.beams === true     // TRACK_APP_BEAMS_R740
    readonly property bool headsHand: !!trackEngine && trackEngine.positionMode !== ""
    readonly property bool colourHand: !!trackEngine && (trackEngine.colourMode !== 0 || trackEngine.colourOverride !== "" || trackEngine.colourOverrides.length > 0)
    readonly property bool hazeHand: !!trackEngine && trackEngine.hazeAvailable === true && trackEngine.hazeAuto !== true
    // TRACK_APP_ANSWERS_R709 (Tobias 12-25: ALL AUTO gives SPEED and the lamps he has picked back too): his lamps on the stage, in
    // the next section (as RIG's button says it) or waiting in PLAN
    readonly property bool speedHand: !!trackEngine && (trackEngine.speed || 0) !== 0
    readonly property bool lampsHand: !!trackEngine && !!trackEngine.lampsBack && (nowHis !== "" || nextHis !== "" || (trackEngine.planHisAhead || 0) > 0)
    readonly property var byHand:
    {
        var l = []
        if (soloNow !== "") l.push(qsTr("SOLO"))    // TRACK_APP_SOLO_R707
        l = l.concat(controlCard.byHand)            // TRACK_APP_CONTROL_R711: AGAIN, BALL, WAIT FOR
        if (energyHand)  l.push(qsTr("ENERGY"))
        if (sectionHand) l.push(qsTr("SECTION"))
        if (headsHand)   l.push(trackApp ? qsTr("HEADS") : qsTr("POSITION"))
        if (beamsHand)   l.push(qsTr("BEAMS"))      // TRACK_APP_BEAMS_R740
        if (trackEngine && trackEngine.pumpOff) l.push(qsTr("PUMP"))     // TRACK_APP_PUMPOFF_R744
        if (barsHand)    l.push(qsTr("BARS"))       // TRACK_APP_ALLAUTO_R556
        if (aniHand)     l.push(qsTr("LASER"))      // TRACK_APP_FIX_R570
        if (colourHand)  l.push(qsTr("COLOUR"))
        if (speedHand)   l.push(qsTr("SPEED"))      // TRACK_APP_ANSWERS_R709
        if (hazeHand)    l.push(qsTr("HAZE"))
        if (lampsHand)   l.push(qsTr("LAMPS"))      // TRACK_APP_ANSWERS_R709
        return l
    }
    // ... as ALL AUTO says it: one or two by name, more by number - all by name where it has the whole row (no SOLO beside it)
    readonly property string byHandWords: soloHas === "" && byHand.length > 0 ? byHand.join(" \u00B7 ") + " " + qsTr("BY HAND")
                                          : byHand.length > 2 ? qsTr("%1 BY HAND").arg(byHand.length)
                                          : byHand.length === 2 ? byHand.join(" \u00B7 ") : byHand.length === 1 ? byHand[0] + " " + qsTr("BY HAND") : ""
    readonly property bool allAutoOn: !!trackEngine && !!trackManager && byHand.length === 0
    function allAuto()
    {
        if (!trackEngine || !trackManager) return
        controlCard.giveBack()                           // TRACK_APP_CONTROL_R711
        if (soloNow !== "") trackEngine.soloTap("")      // TRACK_APP_SOLO_R707
        trackEngine.roomAuto = true
        if (trackEngine.hazeAvailable) trackEngine.hazeAuto = true
        trackManager.overrideState = ""
        trackEngine.positionMode = ""
        trackEngine.beams = false              // TRACK_APP_BEAMS_R740
        trackEngine.pumpOff = false            // TRACK_APP_PUMPOFF_R744
        trackEngine.colourOverride = ""        // AUTO colour - and FADE / CHASE off with it
        if (trackEngine.speed !== 0) trackEngine.speed = 0              // TRACK_APP_ANSWERS_R709
        if (trackEngine.lampsBack)
        {
            planHeld = true                                             // (PLAN is read once, when all of them are given back)
            trackEngine.lampsBack()
            planHeld = false
            planRefresh()
        }
        if (trackViewRoot.trackApp && trackViewRoot.barsHand) trackEngine.barsAuto()   // TRACK_APP_ALLAUTO_R556
        if (trackViewRoot.trackApp && trackViewRoot.aniHand) trackEngine.aniAuto()     // TRACK_APP_FIX_R570
    }
    function barOf(beat)
    {
        var db = trackManager ? (trackManager.downbeat || 0) : 0
        return Math.max(1, Math.floor((beat - 1 - db) / 4) + 1)
    }
    // R443_PLAN_LANE (N5 A): the plan of every section on the track - PLAN in the
    // card's strip turns it on (OFF until he does; the engine remembers it)
    readonly property bool planShown: !!trackEngine && trackEngine.planLane === true && beatCount > 0
    property var planModel: []
    property bool planCardOpen: false
    property int planCardBeat: -1                    // R484_PL_PAGE: the section the card is for (its flag)
    property bool bltGuideOpen: false                // R452_EMPTY: the (i) guide over the empty track
    property var planCardRows: []
    // TRACK_APP_PICKBACK_R705 (Tobias 12-24: "det ikke muligt at resette sine valg tilbage til motoren, hvis man allerede
    // har valgt nogle"): ENGINE PICKS - on the RIG card for the next section (or the one running on his set), on the
    // PLAN's card for its section and for all of them. nextHis: what is his of the next section: "his" (tapped),
    // "mem" (as last time), "saved" (a saved look) - "" the engine's
    readonly property string nextHis: trackEngine && trackEngine.dropMode > 0 && trackEngine.planBy !== "engine" ? (trackEngine.planBy || "") : ""
    readonly property string nowHis: trackEngine ? (trackEngine.sectionHis || "") : ""
    function planIsHis(mode) { return mode === "his" || mode === "mem" || mode === "saved" || mode === "onhis" }
    // TRACK_APP_SHOWTAP_R705: a screen that bounces sends one tap twice (80 - 350 ms apart). What comes within 400 ms of the
    // tap that last did something on the same button is that tap once more. Counted in tenths of a second the page was awake
    // for, not on the clock: held up for a moment it takes the second tap late, and by the clock that was a new one (it
    // stopped the show). A button keeps what tapTaken() gave it and asks bounced() at the next tap
    property int tapTenths: 0
    Timer { id: tapTick; property int left: 0; interval: 100; repeat: true; onTriggered: { trackViewRoot.tapTenths++; if (--left <= 0) stop() } }
    function tapTaken() { tapTick.left = 4; tapTick.restart(); return tapTenths }
    function bounced(at) { return tapTenths - at < 4 }
    property int enginePicksAt: -4
    function enginePicks()
    {
        // TRACK_APP_HANDBACK_R709: all that the tile names, in one tap: the section that plays and the next one. (It gave the
        // next one back first, and the light he was looking at stayed on his pick until he tapped again.) A bounce is not a tap
        if (!trackEngine || bounced(enginePicksAt)) return
        var next = nextHis !== "", plays = nowHis !== ""
        if (plays) trackEngine.sectionEngineDecides()
        if (next) trackEngine.planEngineDecides()
        enginePicksAt = tapTaken()
    }
    // how many sections of the track are his, beside the one the card is for
    readonly property int planHisOthers: { var n = 0; for (var i = 0; i < planModel.length; i++) if (planIsHis(planModel[i].mode) && planModel[i].beat !== planCardBeat) n++; return n }
    property bool planHeld: false                    // the lane is read once, when all of them are given back
    function enginePicksAll()
    {
        if (!trackEngine) return
        var l = []
        for (var i = 0; i < planModel.length; i++) if (planIsHis(planModel[i].mode)) l.push(planModel[i])
        planHeld = true
        for (var j = 0; j < l.length; j++)
        {
            if (l[j].mode === "onhis") trackEngine.sectionEngineDecides()
            else if (l[j].ahead === true) trackEngine.planEngineDecidesAt(l[j].beat, l[j].type)
            else trackEngine.planEngineDecides()
        }
        planHeld = false
        planRefresh()
    }
    function planRefresh()
    {
        if (planHeld) return
        if (!planShown || !trackEngine || !trackManager) { planModel = []; planCardOpen = false; return }
        var mk = waveDeck.flags                 // TRACK_APP_LIVEDECK_R702: in the track's order
        var secs = []
        for (var i = 0; i < mk.length; i++)
            secs.push({ beat: mk[i].beat, end: i + 1 < mk.length ? mk[i + 1].beat : beatCount + 1, type: mk[i].type })
        var model = trackEngine.planLaneOf(secs, trackManager.currentBeat), nx = null
        for (var j = 0; j < model.length; j++)      // R484_PL_REFRESH: the card's own section, next or later
            if (model[j].beat === planCardBeat) nx = model[j]
        if (planCardOpen && (nx === null || !planEditable(nx)))
            planShut(600)               // TRACK_APP_MIXVIEW_R704: before the model: the card is still where he sees it
        planModel = model
        if (planCardOpen)
            planCardRows = planRowsOf(nx)
    }
    // TRACK_APP_MIXVIEW_R704: the card shuts by itself, or he taps its CLOSE. His next tap is meant for the card still - on a
    // low page it hung over ENERGY and SECTION: for ms nothing under it takes a finger
    function planShut(ms) { if (planCardOpen && planCard.visible) tapVeil.over(planCard, ms); planCardOpen = false }
    // a mix waits while he picks in the card - for 12 s without a touch on it
    function planTouched() { if (planAway.running) planAway.restart() }
    Timer { id: planAway; objectName: "planAway"; interval: 12000; running: trackViewRoot.planCardOpen && waveDeck.mixAsked && !waveDeck.mixUp; onTriggered: trackViewRoot.planShut(600) }
    function hitName(kind) { return kind === 1 ? qsTr("FLASH") : (kind === 2 ? qsTr("STROBE") : (kind === 3 ? qsTr("DARK \u2192 BANG") : (kind === 4 ? qsTr("THUNDER") : ""))) }
    // the next section is the RIG's plan; R484_PL_EDITABLE (Tobias 10-19: "goer det muligt at man
    // kan aendre planen gennem hele tracket fremad"): a later one ("ahead") is his to pick too -
    // the engine plays it when it comes. A section that has begun is not
    function planEditable(sec) { return sec !== null && (sec.ahead === true || (sec.next && (sec.mode === "next" || sec.mode === "his" || sec.mode === "mem" || sec.mode === "saved"))) }
    function planCardSec()
    {
        for (var j = 0; j < planModel.length; j++)
            if (planModel[j].beat === planCardBeat) return planModel[j]
        return null
    }
    function planRowsOf(sec) { return sec.ahead === true ? trackEngine.planRowsAt(sec.beat, sec.type) : trackEngine.planRows() }
    function planOpenCard(sec)
    {
        if (!trackEngine || !planEditable(sec)) return
        planCardBeat = sec.beat
        planCardRows = planRowsOf(sec)
        planCardOpen = true
    }
    // a tap on a section: its card - on the open one's section, CLOSE
    function planTap(sec) { if (planCardOpen && planCardBeat === sec.beat) planCardOpen = false; else planOpenCard(sec) }
    function planToggle(key)
    {
        var sec = planCardSec()
        if (!trackEngine || sec === null) return
        if (sec.ahead === true) trackEngine.togglePlanAt(sec.beat, sec.type, key)
        else trackEngine.toggleDropGroup(key)
    }
    function planDecides()
    {
        var sec = planCardSec()
        if (!trackEngine || sec === null) return
        if (sec.ahead === true) trackEngine.planEngineDecidesAt(sec.beat, sec.type)
        else trackEngine.planEngineDecides()
    }
    function kindColour(kind)
    {
        if (kind === "bars")   return "#E64646"
        if (kind === "strobe") return "#EBEBF0"
        if (kind === "ani")    return "#3CC85A"
        if (kind === "mini")   return "#C878E6"
        if (kind === "head")   return "#E0921A"
        return "#4F8CE3"
    }
    onPlanShownChanged: planRefresh()
    Timer { interval: 1000; repeat: true; running: trackViewRoot.planShown; onTriggered: trackViewRoot.planRefresh() }
    Connections
    {
        target: trackEngine
        enabled: trackViewRoot.planShown
        function onDropSetChanged() { trackViewRoot.planRefresh() }
        function onPlanLaneChanged() { trackViewRoot.planRefresh() }
    }
    Connections
    {
        target: trackManager                // TRACK_APP_LIVEDECK_R702: a flag set, moved or gone - its lamps at once, not at the next second
        enabled: trackViewRoot.planShown
        function onMarkersChanged() { trackViewRoot.planRefresh() }
    }

    function markerColor(type)
    {
        if (type === "drop")  return "#E23B3B"
        if (type === "build") return "#E0921A"
        if (type === "break") return "#2F7FD0"
        if (type === "intro") return "#5FB37A"
        if (type === "outro") return "#8C6BB1"
        if (type === "drive") return "#C2566E"   // between a groove's grey and a drop's red
        return "#9AA0A6"
    }

    // ... and as words on the dark page (the wave card's own pairs)
    function markerInk(type)
    {
        if (type === "drop")  return "#FF9C96"
        if (type === "build") return "#FFC56B"
        if (type === "break") return "#86C0FF"
        if (type === "intro") return "#9BE0B2"
        if (type === "outro") return "#D0B4F0"
        if (type === "drive") return "#F3A0B2"
        return "#DADDE1"
    }
    // how long: bars, rounded up as the flag on the wave has them; the last bar in beats
    function howLong(beats)
    {
        var d = Math.max(1, beats), n = d <= 4 ? d : Math.ceil(d / 4)
        return n + " " + (d <= 4 ? (n === 1 ? qsTr("beat") : qsTr("beats")) : (n === 1 ? qsTr("bar") : qsTr("bars")))
    }
    // TRACK_APP_CONTROL_R711: ... to the section WAIT FOR waits for ("" = no flag of it ahead)
    function controlAhead(kind)
    {
        var mk = trackManager ? trackManager.markers : [], cur = Math.max(1, currentBeat), at = -1
        for (var i = 0; i < mk.length; i++)
            if (mk[i].beat > cur && mk[i].type === kind && (at < 0 || mk[i].beat < at)) at = mk[i].beat
        var n = at < 0 ? nextMarker() : null
        return at > 0 ? howLong(at - currentBeat) : n !== null && kind !== "" ? howLong(n.beat - currentBeat) : ""
    }
    // whose the marks on the lamps are while nobody has picked: the one place for these words. (The mockup said "engine's
    // guess": since R706 the lamps shown are the ones that come)
    readonly property string guessWords: qsTr("engine's pick")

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
        return "#4A4A4A"
    }

    function fmtTime(ms)
    {
        if (ms <= 0) return "--:--"
        var t = Math.floor(ms / 1000)
        var m = Math.floor(t / 60)
        var s = t % 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }

    // TRACK_APP_LIVEDECK_R702: the next CHANGE of section - a flag of the kind that plays already is not one. The top
    // bar's "Next:" and the big flag that rides in on the wave say the same
    function nextMarker()
    {
        if (!trackManager) return null
        var mk = trackManager.markers
        var cur = Math.max(1, currentBeat)
        var here = null, best = null
        for (var i = 0; i < mk.length; i++)
            if (mk[i].beat <= cur && (here === null || mk[i].beat > here.beat))
                here = mk[i]
        for (var j = 0; j < mk.length; j++)
            if (mk[j].beat > cur && mk[j].type !== (here === null ? "normal" : here.type) && (best === null || mk[j].beat < best.beat))
                best = mk[j]
        return best
    }

    // =====================================================================
    //  BUILDING BLOCKS
    // =====================================================================

    // MULTITOUCH, the way QLC+ does it in VCButtonItem.qml: a MouseArea for the
    // mouse and, over it, a MultiPointTouchArea (mouseEnabled: false). A finger
    // is then this control's own touch point - not the one synthesised mouse the
    // whole window shares - so FLASH can be held while the other hand pulls
    // ENERGY, or two faders move at once.
    // Runde 390: NOT maximumTouchPoints: 1 as in VCButtonItem - with one allowed,
    // a second finger (or a palm) on the same control makes Qt drop the first:
    // no release, no cancel, and a held FLASH stayed on after both let go. The
    // area takes every finger but follows only the first (its pointId).
    component TouchInput: Item
    {
        id: ti
        anchors.fill: parent
        property bool down: mouseIn.pressed || touchIn.held
        property bool holdEnabled: false
        property int holdMs: 800
        signal pressedAt(real x, real y)
        signal movedTo(real x, real y)
        signal releasedAt(real x, real y, bool inside)
        signal canceled()
        signal held()

        // TRACK_APP_TIDY_R707: a tile shrinks 2 - 4 % under the finger, away from one at its very edge: that much more, and 2 px
        // at least, is still on it (as in the mockup)
        readonly property real slackX: Math.max(2, width * 0.02)
        readonly property real slackY: Math.max(2, height * 0.02)
        function inside(x, y) { return x >= -slackX && y >= -slackY && x <= width + slackX && y <= height + slackY }

        MouseArea
        {
            id: mouseIn
            anchors.fill: parent
            // a Flickable under this must not steal the press: a stolen grab
            // fires onCanceled and would leave a held FLASH or BLACKOUT on
            preventStealing: true
            onPressed: (m) => { if (touchIn.held) { m.accepted = false; return } ti.pressedAt(m.x, m.y); if (ti.holdEnabled) holdTimer.restart() }
            onPositionChanged: (m) => { if (pressed) ti.movedTo(m.x, m.y) }
            onReleased: (m) => { holdTimer.stop(); ti.releasedAt(m.x, m.y, ti.inside(m.x, m.y)) }
            onCanceled: { holdTimer.stop(); ti.canceled() }
        }
        MultiPointTouchArea
        {
            id: touchIn
            anchors.fill: parent
            mouseEnabled: false
            maximumTouchPoints: 10
            property int pid: -1                // the finger this control follows
            readonly property bool held: pid >= 0
            function mine(pts) { for (var i = 0; i < pts.length; i++) if (pts[i].pointId === pid) return pts[i]; return null }
            onPressed: (pts) =>
            {
                if (pid >= 0 || mouseIn.pressed) return     // already held: a second finger is ignored
                pid = pts[0].pointId
                ti.pressedAt(pts[0].x, pts[0].y)
                if (ti.holdEnabled) holdTimer.restart()
            }
            onUpdated: (pts) => { var p = mine(pts); if (p) ti.movedTo(p.x, p.y) }
            onReleased: (pts) =>
            {
                var p = mine(pts)
                if (!p) return
                pid = -1
                holdTimer.stop()
                ti.releasedAt(p.x, p.y, ti.inside(p.x, p.y))
            }
            onCanceled: (pts) => { if (pid < 0) return; pid = -1; holdTimer.stop(); ti.canceled() }
            // disabled or hidden under the finger (SETUP / HELP): forget it, let go (runde 395)
            function drop() { if (pid < 0) return; pid = -1; holdTimer.stop(); ti.canceled() }
            onEnabledChanged: if (!enabled) drop()
            onVisibleChanged: if (!visible) drop()
        }
        Timer { id: holdTimer; interval: ti.holdMs; onTriggered: ti.held() }
    }

    // Small vector icons: no font symbols that change between Windows and macOS.
    component ControlIcon: Canvas {
        property string kind: ""
        property color ink: "#DDDDDD"
        property real pen: 1.8                   // the line's width, in the 24 of its own drawing
        width: 22; height: 22
        onKindChanged: requestPaint()
        onInkChanged: requestPaint()
        onPenChanged: requestPaint()
        onPaint: {
            var c = getContext("2d"); c.reset(); c.scale(width / 24, height / 24)
            c.strokeStyle = ink; c.fillStyle = ink; c.lineWidth = pen
            c.lineCap = "round"; c.lineJoin = "round"
            function line(x,y,x2,y2) { c.beginPath(); c.moveTo(x,y); c.lineTo(x2,y2); c.stroke() }
            function circle(x,y,r) { c.beginPath(); c.arc(x,y,r,0,Math.PI*2); c.stroke() }
            if (kind === "calm") {
                c.beginPath(); c.moveTo(5,19); c.bezierCurveTo(1,9,15,10,19,3); c.bezierCurveTo(22,16,13,21,5,19); c.stroke(); line(4,21,15,11)
            } else if (kind === "hold") { c.fillRect(6,4,4,16); c.fillRect(14,4,4,16) }
            else if (kind === "freeze") { line(12,3,12,21); line(4.2,7.5,19.8,16.5); line(4.2,16.5,19.8,7.5) }      // TRACK_APP_FREEZE_R727
            else if (kind === "savedLooks") {
                c.beginPath(); c.moveTo(6,3); c.lineTo(18,3); c.lineTo(18,22)
                c.lineTo(12,17); c.lineTo(6,22); c.closePath(); c.stroke()
            }
            else if (kind === "nextLook") { c.beginPath(); c.moveTo(4,4); c.lineTo(16,12); c.lineTo(4,20); c.closePath(); c.fill(); line(19,4,19,20) }
            else if (kind === "blackout") { circle(12,12,9); line(6,18,18,6) }
            // an arrow curving back to where it started (Tobias, 2026-09-22): SAVED LOOKS' BACK
            else if (kind === "revert") {
                c.beginPath(); c.arc(12, 12.5, 7, Math.PI * 0.78, Math.PI * 2.25); c.stroke()
                c.beginPath(); c.moveTo(5.2, 8.4); c.lineTo(5.0, 14.2); c.lineTo(10.6, 12.4)
                c.closePath(); c.fill()
            }
            // TRACK_APP_TIDY_R707: the way back on a gold tile, and the marks on a lamp he picks
            else if (kind === "back") {
                c.beginPath(); c.arc(12, 12.5, 7, Math.PI * 0.79, Math.PI * 1.15, true); c.stroke()
                c.beginPath(); c.moveTo(5, 4.5); c.lineTo(5, 9.7); c.lineTo(10.2, 9.7); c.stroke()
            }
            else if (kind === "tick") { c.beginPath(); c.moveTo(4.5, 12.5); c.lineTo(9.5, 18); c.lineTo(19.5, 6.5); c.stroke() }
            else if (kind === "cross") { line(6.5,6.5,17.5,17.5); line(17.5,6.5,6.5,17.5) }
            else if (kind === "setupSwitch") {
                circle(12,12,6); circle(12,12,2)
                for(var j=0;j<8;j++){var b=j*Math.PI/4;line(12+6*Math.cos(b),12+6*Math.sin(b),12+9*Math.cos(b),12+9*Math.sin(b))}
            } else if (kind === "showSwitch" || kind === "stop") { c.fillRect(5,5,14,14) }
            else if (kind === "deck") { circle(12,12,9.5); circle(12,12,5); c.beginPath(); c.arc(12,12,1.6,0,Math.PI*2); c.fill() }   // R452_EMPTY
            else if (kind === "moon") { c.beginPath(); c.arc(12,12,9,0,Math.PI*2); c.fill(); c.globalCompositeOperation = "destination-out"; c.beginPath(); c.arc(17,8,8,0,Math.PI*2); c.fill(); c.globalCompositeOperation = "source-over" }   // R458_LAST_BTN
            else if (kind === "play") { c.beginPath(); c.moveTo(7,4); c.lineTo(20,12); c.lineTo(7,20); c.closePath(); c.fill() }   // R450_TEST_TRACK
            else if (kind === "laser") { c.strokeRect(3,18,18,4); line(5,15,2,4); line(10,15,8,2); line(15,15,16,2); line(20,15,23,4) }
            else if (kind === "strobe") { c.strokeRect(3,2,18,20); circle(8,7,2); circle(16,7,2); circle(8,17,2); circle(16,17,2) }
            else if (kind === "eyes") { circle(12,6,5); circle(6,17,5); circle(18,17,5); circle(12,6,1.5); circle(6,17,1.5); circle(18,17,1.5) }
            else if (kind === "fadeColour") {
                circle(9,12,6.5); circle(15,12,6.5)
                c.globalAlpha = 0.45; c.beginPath(); c.arc(15,12,6.5,0,Math.PI*2); c.fill(); c.globalAlpha = 1.0
            }
            else if (kind === "chaseColour") {
                c.beginPath(); c.arc(5,9,3,0,Math.PI*2); c.fill(); circle(12,9,3); circle(19,9,3)
                line(3,18,21,18); line(17,15,21,18); line(17,21,21,18)
            }
            else if (kind === "animation") {
                circle(12,12,2)
                for(var k=0;k<4;k++){c.save();c.translate(12,12);c.rotate(k*Math.PI/2);c.beginPath();c.moveTo(0,-3);c.bezierCurveTo(-7,-13,6,-13,3,-3);c.stroke();c.restore()}
            }
            else if (kind === "bolt") { c.beginPath(); c.moveTo(14,2); c.lineTo(5,13.5); c.lineTo(11,13.5); c.lineTo(9,22); c.lineTo(19,9.5); c.lineTo(13,9.5); c.lineTo(15.5,2); c.closePath(); c.fill() }   // R445_DROP_HIT
            else if (kind === "plan") { c.fillRect(3,5,17,3); c.fillRect(3,11,11,3); c.fillRect(3,17,14,3) }   // R443_PLAN_LANE
            else if (kind === "help") { circle(12,12,9.5); c.font = "bold 15px sans-serif"; c.textAlign = "center"; c.textBaseline = "middle"; c.fillText("?", 12, 13) }
            else if (kind === "warn") { c.beginPath(); c.moveTo(12,3); c.lineTo(22,21); c.lineTo(2,21); c.closePath(); c.stroke(); line(12,10,12,15); line(12,18,12,18.5) }
            else { circle(12,9,6.5); c.beginPath(); c.moveTo(4,9); c.lineTo(4,19); c.lineTo(20,19); c.lineTo(20,9); c.stroke(); line(3,22,21,22) }      // "head": the moving heads
        }
    }

    // TRACK_APP_MIDIMARK_R705 (Tobias 12-24: the MIDI marks "hidden until there actually is a MIDI controller, and then
    // improve them so they are not so much in the way"): a control his controller has carries a short line in its top left
    // corner - inside the control, in its own ink, over nothing. No controller, no line. The manager knows (midiHere)
    component MidiMark: Rectangle
    {
        id: mk
        property string of: parent ? parent.objectName : ""
        property color ink: "#9DBAD6"
        readonly property bool on: !trackViewRoot.midiLearnOn && trackViewRoot.midiOf[of] !== undefined
        objectName: on ? "midiMark:" + of : ""
        x: Math.round(10 * trackViewRoot.ks)
        y: Math.round(7 * trackViewRoot.ks)
        width: Math.max(8, Math.round(14 * trackViewRoot.ks))
        height: Math.max(2, Math.round(3 * trackViewRoot.ks))
        radius: height / 2
        antialiasing: true
        color: ink
        visible: opacity > 0
        opacity: on ? 0.75 : 0
        Behavior on opacity { enabled: trackViewRoot.animate; NumberAnimation { duration: 250 } }
    }

    // ... and where the controller's own fader stands while the screen's is somewhere else: the grip's outline at the
    // edges only, under the grip - the name and the percent stand clear of it. Pale; clear while that fader is moved
    component MidiGhost: Item
    {
        id: gh
        property string of: ""
        property real level: 0                    // what the control stands at (0..1)
        property real fillTo: 0                   // ... and how far its fill reaches
        property color inkOnFill: "#0A1622"
        readonly property var row: trackViewRoot.midiOf[of]
        readonly property real at: row !== undefined && row.at !== undefined ? row.at : -1
        readonly property bool shown: !trackViewRoot.midiLearnOn && at >= 0 && row.held !== true && Math.abs(at - level * 100) > 2
        property bool moving: false
        readonly property real part: Math.max(6, Math.round(10 * trackViewRoot.ks))
        objectName: shown ? "midiGhost:" + of : ""
        x: Math.round(Math.max(1, Math.min(parent.width - width - 1, 3 + (parent.width - 6) * at / 100 - width / 2)))
        width: Math.max(14, Math.round(18 * trackViewRoot.ks)); height: parent.height
        visible: opacity > 0
        opacity: !shown ? 0 : moving ? 1 : 0.6
        Behavior on opacity { enabled: trackViewRoot.animate; NumberAnimation { duration: 200 } }
        onAtChanged: if (shown) { moving = true; ghRest.restart() }
        Timer { id: ghRest; interval: 1200; onTriggered: gh.moving = false }
        Repeater
        {
            model: 2
            Item
            {
                y: index === 0 ? 2 : gh.height - 2 - gh.part
                width: gh.width; height: gh.part
                clip: true
                Rectangle
                {
                    y: index === 0 ? 0 : gh.part - height
                    width: gh.width; height: gh.height - 4; radius: 5
                    color: "transparent"
                    border.width: 2
                    border.color: gh.x + gh.width / 2 < 3 + (gh.parent.width - 6) * gh.fillTo ? gh.inkOnFill : "#9DBAD6"
                }
            }
        }
    }

    // THE BUTTON of the strip, the top bar and the lists. active = a full fill in its tone (R402_ONE_ON). The deck's tiles
    // are AutoTile, ChoiceTile and LampName, under it
    component Btn: Rectangle
    {
        id: btn
        property string text: ""
        property string icon: ""
        property bool active: false
        property color tone: trackViewRoot.cGreen
        property real fontPx: trackViewRoot.fs(14)
        property color idleInk: "#D6D6DC"     // TRACK_APP_MIXVIEW_R704: its text when it is not on
        property alias input: btnInput
        property bool touchInputEnabled: true
        property real iconPx: Math.round(18 * trackViewRoot.ks)
        signal tapped()
        radius: Math.round(10 * trackViewRoot.ks)
        color: btnInput.down ? Qt.lighter(base, 1.35) : base
        // R402_PRESS: the tile gives under the finger; R402_FADE: colours fade over
        scale: btnInput.down ? 0.965 : 1.0
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: btnInput.down ? 60 : 150 } }
        readonly property color ink: active ? trackViewRoot.inkOn(tone) : idleInk
        readonly property color base: active ? tone : trackViewRoot.cBtn
        opacity: enabled ? 1.0 : 0.3
        Row
        {
            anchors.centerIn: parent
            spacing: Math.round(9 * trackViewRoot.ks)
            ControlIcon
            {
                visible: btn.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: btn.iconPx; height: width
                kind: btn.icon
                ink: btn.active ? btn.ink : label.color
            }
            Text
            {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                text: btn.text
                color: btn.ink
                Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 150 } }
                font.bold: true
                font.pixelSize: btn.fontPx
                font.letterSpacing: btn.fontPx * trackViewRoot.air
            }
        }
        MidiMark { ink: btn.active ? btn.ink : "#9DBAD6" }      // TRACK_APP_MIDIMARK_R705
        TouchInput
        {
            id: btnInput
            enabled: btn.touchInputEnabled
            onReleasedAt: (x, y, inside) => { if (inside) btn.tapped() }
        }
    }

    // ---------------------------------------------------------------------
    // TRACK_APP_TIDY_R707: THE DECK'S TILES. Each says by itself, with the colour rule, whose the thing is.
    //
    // A tile's words: in the middle, never outside the tile. What is too long gets smaller, down to 9 px, and only then "..."
    // room = the width they may have
    component TileText: Text
    {
        property real room: 100
        property real px: trackViewRoot.ts(14)
        property real air: trackViewRoot.tileAir
        width: Math.min(Math.ceil(implicitWidth), Math.max(0, room))
        fontSizeMode: implicitWidth > room ? Text.HorizontalFit : Text.FixedSize
        minimumPixelSize: 9
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        color: trackViewRoot.cInk
        font.bold: true
        font.pixelSize: px
        font.letterSpacing: px * air
    }

    // AUTO. active = the engine has it: quiet green, a dot, AUTO. Else he has it: gold and whole - BY HAND, and under it the
    // way back - and a tap gives it back. Steady, it never glows. soft: he has it, but the tile stays dark with gold words
    // (ENERGY, HAZE and THIS DROP: YOURS - they are not to shout). all: ALL AUTO, the way back first and what is by hand under it
    component AutoTile: Rectangle
    {
        id: au
        property bool active: true
        property bool soft: false
        property bool all: false
        property string engineWord: qsTr("AUTO")      // the engine has it
        property string handWord: qsTr("BY HAND")     // he has it (all: what is by hand)
        property string backWord: qsTr("AUTO")        // what a tap brings back
        property bool arrow: true                     // the arrow before backWord (LATER has none)
        property bool touchInputEnabled: true
        property alias input: auInput
        readonly property bool on: controlCard.shows(objectName, active)        // TRACK_APP_CONTROL_R711: it blinks with what still plays while it waits
        readonly property bool dark: !on && (soft || all)
        readonly property string text: on ? engineWord : all ? backWord : handWord      // the first line
        readonly property color ink: on ? trackViewRoot.cAutoInk : all ? trackViewRoot.cText : dark ? trackViewRoot.cGold : trackViewRoot.cGoldInk
        readonly property color ink2: all ? trackViewRoot.cGold : dark ? trackViewRoot.cSoft : trackViewRoot.cGoldInk
        readonly property real room: width - Math.round(14 * trackViewRoot.ks)
        readonly property color base: on ? trackViewRoot.cAuto : dark ? trackViewRoot.cBtn : trackViewRoot.cGold
        signal tapped()
        radius: trackViewRoot.tileR
        color: auInput.down ? Qt.lighter(base, 1.3) : base
        scale: auInput.down ? 0.97 : 1.0
        opacity: enabled ? 1.0 : 0.32
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        Behavior on color { enabled: trackViewRoot.animate && !controlCard.waits; ColorAnimation { duration: auInput.down ? 60 : 150 } }
        Column
        {
            anchors.centerIn: parent
            spacing: 1
            Row
            {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.round(8 * trackViewRoot.ks)
                Rectangle
                {
                    visible: au.on
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(6, Math.round(9 * trackViewRoot.ks)); height: width; radius: width / 2
                    color: trackViewRoot.cGreen
                }
                ControlIcon
                {
                    visible: au.all && !au.on
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(13, Math.round(18 * trackViewRoot.ks)); height: width
                    kind: "back"; pen: 2.6; ink: trackViewRoot.cGreen
                }
                TileText
                {
                    anchors.verticalCenter: parent.verticalCenter
                    room: au.room - (au.on || au.all ? Math.round(26 * trackViewRoot.ks) : 0)
                    text: au.text; color: au.ink
                }
            }
            Row
            {
                visible: !au.on && !trackViewRoot.midiLearnOn        // LEARN's tag has the upper half
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.round(5 * trackViewRoot.ks)
                ControlIcon
                {
                    visible: au.arrow && !au.all
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(12, Math.round(17 * trackViewRoot.ks)); height: width
                    kind: "back"; pen: 2.6; ink: au.ink2
                }
                TileText
                {
                    anchors.verticalCenter: parent.verticalCenter
                    room: au.room - (au.arrow && !au.all ? Math.round(24 * trackViewRoot.ks) : 0)
                    text: au.all ? au.handWord : au.backWord; color: au.ink2
                    px: trackViewRoot.ts(12); air: 0.03
                }
            }
        }
        MidiMark { ink: au.on || au.dark ? "#9DBAD6" : trackViewRoot.cGoldInk }
        TouchInput { id: auInput; enabled: au.touchInputEnabled; onReleasedAt: (x, y, inside) => { if (inside) au.tapped() } }
    }

    // A CHOICE. At rest a dark tile (bar: its colour as a bar along the foot, its words in light). engine = the engine plays
    // it now: the tile toned in its colour, white words, the bar from side to side. active = he chose it: the whole tile in
    // its colour. dimmed: no lamp can show it
    component ChoiceTile: Rectangle
    {
        id: ch
        property string text: ""
        property string second: ""                          // a little line under it ("until DROP")
        property string icon: ""
        property color tone: trackViewRoot.cGold
        property color ink: trackViewRoot.inkOn(tone)       // on the full colour
        property color restInk: bar ? trackViewRoot.light(tone) : trackViewRoot.cInk
        property bool bar: false
        property bool active: false
        property bool engine: false
        property bool dimmed: false
        property real px: trackViewRoot.ts(14)
        property real air: trackViewRoot.tileAir
        property bool touchInputEnabled: true
        property alias input: chInput
        readonly property bool on: controlCard.shows(objectName, active)        // TRACK_APP_CONTROL_R711: as AutoTile
        readonly property bool plays: engine && !on
        readonly property color inkNow: on ? ink : plays ? "#FFFFFF" : restInk
        readonly property color base: on ? tone : plays ? trackViewRoot.toned(tone) : trackViewRoot.cBtn
        signal tapped()
        radius: trackViewRoot.tileR
        color: chInput.down ? Qt.lighter(base, 1.3) : base
        scale: chInput.down ? 0.97 : 1.0
        opacity: enabled ? 1.0 : 0.32
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        Behavior on color { enabled: trackViewRoot.animate && !controlCard.waits; ColorAnimation { duration: chInput.down ? 60 : 150 } }
        Rectangle
        {
            objectName: ch.objectName !== "" ? ch.objectName + ":bar" : ""
            visible: ch.bar && !ch.on
            x: ch.plays ? Math.round(8 * trackViewRoot.ks) : Math.round(0.14 * ch.width)
            width: ch.width - 2 * x
            anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(7 * trackViewRoot.ks)
            height: Math.max(3, Math.round(5 * trackViewRoot.ks)); radius: height / 2
            color: ch.tone
        }
        Row
        {
            anchors.centerIn: parent
            spacing: Math.round(9 * trackViewRoot.ks)
            ControlIcon
            {
                id: chIcon
                visible: ch.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(14, Math.round(20 * trackViewRoot.ks)); height: width
                kind: ch.icon; ink: ch.inkNow
            }
            Column
            {
                anchors.verticalCenter: parent.verticalCenter
                readonly property real room: ch.width - Math.max(4, Math.round(8 * trackViewRoot.ks)) - (chIcon.visible ? chIcon.width + parent.spacing : 0)
                TileText { anchors.horizontalCenter: parent.horizontalCenter; room: parent.room; text: ch.text; color: ch.inkNow; px: ch.px; air: ch.air }
                TileText
                {
                    visible: ch.second !== "" && !trackViewRoot.midiLearnOn         // LEARN's tag has the upper half
                    anchors.horizontalCenter: parent.horizontalCenter
                    room: parent.room; text: ch.second; color: ch.inkNow; opacity: 0.72
                    px: trackViewRoot.ts(12); air: 0.02; font.weight: Font.DemiBold
                }
            }
        }
        Rectangle { visible: ch.dimmed && !ch.on; anchors.fill: parent; radius: parent.radius; color: trackViewRoot.cWell; opacity: 0.62 }
        MidiMark { ink: ch.on ? ch.ink : "#9DBAD6" }
        TouchInput { id: chInput; enabled: ch.touchInputEnabled; onReleasedAt: (x, y, inside) => { if (inside) ch.tapped() } }
    }

    // TRACK_APP_COLOURS_R727 (Tobias 12-27: "rummets farver ... ligesom det er paa forsiden ... som virker paa samme maade"): COLOUR's AUTO and a colour's
    // tile. LOOK has them, and CONTROL over LIVE (TrackControlAhead.qml): one and the same, so what is changed here is changed on both
    component ColourAuto: AutoTile
    {
        objectName: "autoColour"
        active: !trackViewRoot.colourHand
        onTapped: trackEngine.colourOverride = ""
    }
    component ColourTile: ChoiceTile
    {
        id: chip
        property string key: ""
        property int cells: 7                               // so many share LOOK's row
        property bool carried: false                        // the finger has carried the colour out of its tile: no tap any more
        property bool gone: false                           // ... or was taken away from it
        objectName: "colour:" + key
        // the engine's colour now - while none is his
        property bool leading: !!trackEngine && trackEngine.currentColour === key && controlCard.leads(trackEngine.colourOverrides.length === 0)      // TRACK_APP_CONTROL_R711
        text: key.toUpperCase()
        tone: trackViewRoot.swatch(key)
        active: trackEngine ? trackEngine.colourOverrides.indexOf(key) >= 0 : false
        // the engine's is toned; his are full, all of them (they take turns)
        bar: true; engine: leading
        dimmed: trackViewRoot.trackApp && trackViewRoot.darkColours.indexOf(key) >= 0        // TRACK_APP_UI_R560
        px: trackViewRoot.ks < 0.75 ? 11 : trackViewRoot.ts(cells > 7 ? 12 : 14); air: cells > 7 ? -0.02 : 0.02
        onTapped: if (!carried && !gone) trackEngine.toggleColourOverride(key)
        // runde 313: a colour the engine cannot use blinks - the press
        // arrived, it was refused
        Rectangle
        {
            anchors.fill: parent
            radius: chip.radius
            color: "#FFFFFF"
            opacity: 0.0
            SequentialAnimation on opacity
            {
                id: rejectBlink
                running: false
                loops: 3
                NumberAnimation { to: 0.8; duration: 90 }
                NumberAnimation { to: 0.0; duration: 140 }
            }
        }
        Connections
        {
            target: trackEngine
            function onColourRejected(colour) { if (colour === chip.key) rejectBlink.restart() }
        }
    }

    // A LAMP'S NAME: a button, in or out of the next section. At its left end the next section's mark. Nobody picked: toned
    // where the engine plans the lamp (next), empty where not. his = he has picked: a tick on the full colour or a cross, on
    // every lamp. flat = no section ahead: nothing to pick, the tile sinks. lit = on stage now
    component LampName: Rectangle
    {
        id: ln
        property string name: ""
        property string note: ""                // the little line under it: "base", "off tonight", "base \u00B7 <b>you added it</b>"
        property bool lit: false
        property bool next: false
        property bool his: false
        property bool flat: false
        property color tone: trackViewRoot.cMute          // the next section's colour
        property bool touchInputEnabled: true
        property alias input: lnInput
        readonly property bool marked: next && !flat
        readonly property color base: flat ? "#19191E" : trackViewRoot.cBtn
        signal tapped()
        radius: trackViewRoot.tileR
        color: lnInput.down ? Qt.lighter(base, 1.3) : base
        scale: lnInput.down ? 0.98 : 1.0
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        Rectangle
        {
            objectName: ln.objectName !== "" ? ln.objectName + ":mark" : ""
            width: trackViewRoot.markW; height: parent.height
            topLeftRadius: ln.radius; bottomLeftRadius: ln.radius
            color: !ln.marked ? "#19191E" : ln.his ? ln.tone : trackViewRoot.guessed(ln.tone)
            Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 150 } }
            ControlIcon
            {
                visible: ln.his && !ln.flat
                anchors.centerIn: parent
                width: Math.max(15, Math.round(20 * trackViewRoot.ks)); height: width
                kind: ln.next ? "tick" : "cross"; pen: 3
                ink: ln.next ? trackViewRoot.inkOn(ln.tone) : "#7E7E88"
            }
        }
        Column
        {
            x: trackViewRoot.markW + Math.round(12 * trackViewRoot.ks)
            width: parent.width - x - Math.round(6 * trackViewRoot.ks)
            anchors.verticalCenter: parent.verticalCenter
            TileText
            {
                room: parent.width; horizontalAlignment: Text.AlignLeft
                text: ln.name; px: trackViewRoot.ts(15); air: -0.005
                color: ln.lit ? "#F0F0F4" : trackViewRoot.cSoft
            }
            TileText
            {
                visible: ln.note !== ""
                room: parent.width; horizontalAlignment: Text.AlignLeft
                textFormat: Text.StyledText; font.bold: false
                text: ln.note.replace("<b>", "<font color='#E3B44F'><b>").replace("</b>", "</b></font>")
                px: trackViewRoot.ts(12); air: 0
                color: trackViewRoot.cMute
            }
        }
        TouchInput { id: lnInput; enabled: ln.touchInputEnabled; onReleasedAt: (x, y, inside) => { if (inside) ln.tapped() } }
    }

    // one of the choices of STUTTER's (three) and DROP HIT's (four) bar: pale while it stands, the bar's own colour (tone) while
    // that runs. It is chosen as the finger lands, as the chips always were
    component BarChoice: Rectangle
    {
        id: bc
        property bool last: false             // the bar's corners are round, nothing in it
        property string text: ""
        property bool picked: false
        property bool lit: false              // it runs, or is armed
        property color tone: trackViewRoot.cGold
        readonly property color ink: !picked ? "#9A9AA4" : lit ? trackViewRoot.inkOn(tone) : "#FFFFFF"
        readonly property color base: !picked ? "#1A1A20" : lit ? tone : trackViewRoot.cPick
        signal chosen()
        width: trackViewRoot.segW; height: trackViewRoot.rowH
        topRightRadius: last ? trackViewRoot.tileR : 0; bottomRightRadius: topRightRadius
        color: bcIn.down ? Qt.lighter(base, 1.3) : base
        Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }     // R402_FADE
        scale: bcIn.down ? 0.97 : 1.0
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        TileText { anchors.centerIn: parent; room: bc.width - 4; text: bc.text; color: bc.ink; px: trackViewRoot.ts(13); air: -0.01 }
        MidiMark { ink: bc.picked ? bc.ink : "#9DBAD6" }               // TRACK_APP_MIDIMARK_R705
        // over half the gap to its neighbours
        Item { x: -1; width: parent.width + 2; height: parent.height; TouchInput { id: bcIn; onPressedAt: (x, y) => bc.chosen() } }
    }

    // FLASH WHITE and FLASH COLOUR: dark at rest - a big light tile glares in a dark booth - with a bar in the colour it gives,
    // and all of it in that colour while it flashes
    component FlashTile: Rectangle
    {
        id: fl
        property color hue: "#F2F2F5"
        property bool on: false
        property bool held: false
        property string second: ""
        readonly property color ink: on ? trackViewRoot.inkOn(hue) : "#FFFFFF"
        radius: trackViewRoot.tileR
        color: on ? hue : held ? "#383842" : "#2B2B33"
        scale: held ? 0.975 : 1.0                                                                // R402_PRESS
        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        // TRACK_APP_PUMPOFF_R744: one line - the tile is a row high now
        TileText { anchors.centerIn: parent; anchors.verticalCenterOffset: -Math.round(5 * trackViewRoot.ks); room: fl.width - 10; text: qsTr("FLASH") + " " + fl.second; px: trackViewRoot.ts(15); color: fl.ink }
        Rectangle
        {
            visible: !fl.on
            x: Math.round(0.12 * fl.width); width: fl.width - 2 * x
            anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(10 * trackViewRoot.ks)
            height: Math.max(5, Math.round(9 * trackViewRoot.ks)); radius: height / 2
            color: fl.hue
        }
        MidiMark { ink: fl.on ? fl.ink : "#9DBAD6" }                   // TRACK_APP_MIDIMARK_R705
    }

    // WHAT MAKES A BAR LOOK LIKE A SLIDER (runde 140): the ridged GRIP, the
    // quarter TICKS and the empty REST above the level - one fader type for
    // ENERGY, MASTER DIMMER, the group trims and HAZE / FAN SPEED.
    component SliderGrip: Item {
        property color ink: "#EEEEEE"
        property bool pressed: false
        width: trackViewRoot.gripW
        Rectangle {
            anchors.fill: parent
            anchors.topMargin: 2
            anchors.bottomMargin: 2
            radius: 5
            color: parent.pressed ? "#FFFFFF" : parent.ink
            Column {
                anchors.centerIn: parent
                spacing: 3
                Repeater {
                    model: 3
                    Rectangle { width: Math.round(trackViewRoot.gripW * 0.52); height: 2; radius: 1; color: "#1A1A1A"; opacity: 0.75 }
                }
            }
        }
    }

    component SliderTicks: Item {
        property real level: 0
        Repeater {
            model: [ 0.25, 0.5, 0.75 ]
            Item {
                x: 3 + (parent.width - 6) * modelData - 1
                width: 2
                height: parent.height
                Rectangle { y: 0; width: 2; height: 7; color: parent.parent.level > modelData ? Qt.rgba(0,0,0,0.38) : "#34343C" }
                Rectangle { y: parent.height - 7; width: 2; height: 7; color: parent.parent.level > modelData ? Qt.rgba(0,0,0,0.38) : "#34343C" }
            }
        }
    }

    // THE ONE FADER. level 0..1, the value never under the grip: near the top
    // it moves in front of it, onto the fill.
    component Fader: Rectangle
    {
        id: fd
        property real level: 0
        property color fill: trackViewRoot.cBlue
        property color gripInk: "#EEEEEE"
        property string name: ""
        property color nameInk: "#101012"
        property string valueText: Math.round(level * 100) + "%"
        property color valueInk: "#ECECF0"          // on the empty track
        property color valueOnFill: "#0A1622"       // on the fill, near the top
        property bool big: false                    // TRACK_APP_TIDY_R707: ENERGY - its number to be read from a step away
        property alias input: fdInput
        property alias inputName: fdInput.objectName
        property alias valueItem: fdValue           // TRACK_APP_HANDBACK_R709: where the number stands
        signal setLevel(real v)
        signal pressed()
        property real midiLevel: level              // TRACK_APP_MIDIMARK_R705: the value his controller is held against
        onMidiLevelChanged: trackViewRoot.midiMoved(objectName)
        // R484_HZ_REST_PROP (Tobias 10-20: "haze +70 procent ikke vaere en knap ... faderen bliver 'elastisk' ... ryger tilbage til 70 naar man slipper faderen"):
        // an elastic slider that rests at most here (HAZE: 0.7) - a thin line marks it.
        // -1 = none: every other fader as before
        property real rest: -1
        // R402_GLIDE: what the fader SHOWS glides to its level when something
        // other than the finger moves it (ENERGY's AUTO clock, a VC fader) -
        // under the finger it follows at once. The value is never animated
        property real shown: level
        // set in the press itself: the press's own level comes before 'down' turns true
        property bool dragging: false
        Behavior on shown { enabled: trackViewRoot.animate && !fd.dragging && !fdInput.down; NumberAnimation { duration: 320; easing.type: Easing.OutCubic } }
        radius: trackViewRoot.tileR
        color: trackViewRoot.cWell
        border.width: 0                 // R403_NO_LINES
        clip: true
        function at(x) { return Math.max(0, Math.min(1, (x - 3) / (width - 6))) }

        // R484_HZ_REST_ZONE: where an elastic slider rests - one thin line, under the fill, no text
        // and no box (Tobias 10-20: "ikke vaere en knap")
        Rectangle
        {
            id: fdRest
            objectName: fd.objectName + "Rest"
            visible: fd.rest >= 0 && fd.rest < 1
            x: 3 + (parent.width - 6) * Math.max(0, fd.rest) - 1
            y: 3
            width: 2
            height: parent.height - 6
            color: "#3E3E46"
        }
        Rectangle
        {
            visible: fd.shown > 0
            x: 3; y: 3
            height: parent.height - 6
            width: (parent.width - 6) * fd.shown
            radius: Math.max(3, fd.radius - 3)
            color: fd.fill
        }
        SliderTicks { anchors.fill: parent; level: fd.shown }
        Text
        {
            id: fdName
            visible: fd.name !== ""
            // runde 391 (the lys-PC at 0 %: "\u2261AZE"): the grip never covers the
            // name - on the fill left of the grip when it fits there, else just
            // right of the grip on the empty track
            readonly property real start: Math.round(16 * trackViewRoot.ks)
            readonly property real gap: Math.round(12 * trackViewRoot.ks)
            readonly property bool onFill: fdGrip.x >= start + implicitWidth + Math.round(8 * trackViewRoot.ks)
            x: onFill ? start : fdGrip.x + fdGrip.width + gap
            anchors.verticalCenter: parent.verticalCenter
            text: fd.name
            color: onFill ? fd.nameInk : "#B8B8C0"
            font.bold: true
            font.pixelSize: trackViewRoot.ts(13)
            font.letterSpacing: trackViewRoot.ts(13) * 0.1
        }
        // TRACK_APP_MIDIMARK_R705: under the grip, both. The line in the corner steps to the right of the grip (or of the
        // ghost) that stands there, as the name does
        MidiGhost { id: fdGhost; of: fd.objectName; level: fd.midiLevel; fillTo: fd.shown; inkOnFill: fd.valueOnFill }
        MidiMark
        {
            id: fdMark
            readonly property real gap: Math.round(6 * trackViewRoot.ks)
            function clear(x0, x1, w1, there) { return there && x0 < x1 + w1 + gap && x0 + width + gap > x1 ? x1 + w1 + gap : x0 }
            x: clear(clear(clear(Math.round(10 * trackViewRoot.ks), fdGrip.x, fdGrip.width, true), fdGhost.x, fdGhost.width, fdGhost.shown), fdGrip.x, fdGrip.width, true)
            ink: x + width < 3 + (fd.width - 6) * fd.shown ? fd.valueOnFill : "#9DBAD6"
        }
        SliderGrip
        {
            id: fdGrip
            x: Math.max(1, Math.min(parent.width - width - 1, 3 + (parent.width - 6) * fd.shown - width / 2))
            height: parent.height
            ink: fd.gripInk
            pressed: fdInput.down
        }
        Text
        {
            id: fdValue
            // at the right end of the empty track - and in front of the grip, on
            // the fill, as soon as the grip would touch it there (runde 391: a
            // fixed 80 % let the grip cover "75%" on the narrow trims)
            readonly property real rightX: parent.width - width - Math.round((fd.big ? 26 : 18) * trackViewRoot.ks)
            readonly property bool onFill: fdGrip.x + fdGrip.width + Math.round(10 * trackViewRoot.ks) > rightX
            anchors.verticalCenter: parent.verticalCenter
            x: onFill ? fdGrip.x - width - Math.round(12 * trackViewRoot.ks) : rightX
            text: fd.valueText
            color: onFill ? fd.valueOnFill : fd.valueInk
            font.bold: true
            font.pixelSize: fd.big ? Math.round(1.25 * trackViewRoot.ts(20)) : trackViewRoot.ts(17)
        }
        TouchInput
        {
            id: fdInput
            onPressedAt: (x, y) => { fd.dragging = true; fd.pressed(); fd.setLevel(fd.at(x)) }
            onMovedTo: (x, y) => fd.setLevel(fd.at(x))
            onReleasedAt: (x, y, inside) => fd.dragging = false
            onCanceled: fd.dragging = false
        }
        // R402_BUBBLE: the value over the finger while it drags - the finger
        // covers the fader's own number. On the page, not in the fader (it clips)
        Rectangle
        {
            id: fdBubble
            objectName: "faderBubble"
            parent: trackViewRoot
            z: 300
            visible: fdInput.down
            property point p: Qt.point(0, 0)
            function place() { p = fd.mapToItem(trackViewRoot, fdGrip.x + fdGrip.width / 2, 0) }
            onVisibleChanged: if (visible) place()
            Connections { target: fdGrip; function onXChanged() { if (fdBubble.visible) fdBubble.place() } }
            width: fdBubbleText.implicitWidth + Math.round(28 * trackViewRoot.ks)
            height: Math.round(44 * trackViewRoot.ks)
            x: p.x - width / 2
            y: p.y - height - Math.round(10 * trackViewRoot.ks)
            radius: Math.round(10 * trackViewRoot.ks)
            color: "#F2F2F5"
            Text
            {
                id: fdBubbleText
                anchors.centerIn: parent
                text: fd.valueText
                color: "#101012"
                font.bold: true
                font.pixelSize: trackViewRoot.fs(20)
            }
        }
    }

    // a card is its tone alone: its three titles are gone (TRACK_APP_TIDY_R707), the seven rows start at cardPad
    component Card: Rectangle
    {
        color: trackViewRoot.cCard
        radius: Math.round(14 * trackViewRoot.ks)
        border.width: 0                 // R403_NO_LINES
    }

    component RowLabel: Text
    {
        color: trackViewRoot.cMute
        // TRACK_APP_LABELS_R555: centred in the label column in the TRACK app (the letter spacing trails the
        // last letter - the same on the left keeps the word in the middle)
        horizontalAlignment: trackViewRoot.trackApp ? Text.AlignHCenter : Text.AlignLeft
        leftPadding: trackViewRoot.trackApp ? font.letterSpacing : 0
        font.bold: true
        font.pixelSize: trackViewRoot.ts(13)
        font.letterSpacing: trackViewRoot.ts(13) * 0.07
        lineHeight: 1.15
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
    }

    // =====================================================================
    //  THE PAGE
    // =====================================================================
    ColumnLayout
    {
        anchors.fill: parent
        anchors.leftMargin: trackViewRoot.mx
        anchors.rightMargin: trackViewRoot.mx
        anchors.topMargin: trackViewRoot.topM
        spacing: trackViewRoot.gapB

        // ============ 1 · THE TOP BAR: what plays, what comes, the time, the show switch. One line, one height (topT) ============
        Item
        {
            id: topBar
            Layout.fillWidth: true
            Layout.preferredHeight: trackViewRoot.topH

            // R481_CLOCK_ITEM: centred - left of LAST TRACK / STOP TEST / OLD SHOW FILE while one
            // shows (they sit where the middle is); the title ends at it
            Row
            {
                id: bigClock
                objectName: "bigClock"
                readonly property real edge: lastBtn.visible ? lastBtn.x : (testStop.visible ? testStop.x
                                             : (oldShowChip.visible ? oldShowChip.x : statusRight.x))
                x: Math.round(Math.min((parent.width - width) / 2, edge - width - 24 * trackViewRoot.ks))
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(4 * trackViewRoot.ks)
                Text
                {
                    id: bigClockHM
                    objectName: "bigClockHM"
                    text: clockMarked.running ? qsTr("MARK") : trackViewRoot.clockHM
                    color: clockMarked.running ? trackViewRoot.cGold : "#FFFFFF"
                    font.bold: true
                    font.pixelSize: trackViewRoot.ts(70)
                    font.letterSpacing: trackViewRoot.ks < 0.9 ? 0 : -0.02 * trackViewRoot.ts(70)
                }
                Text
                {
                    anchors.baseline: bigClockHM.baseline
                    visible: !trackViewRoot.trackApp   // TRACK_APP_TOP_R553: no seconds - the clock (HH:MM) centres alone
                    text: ":" + trackViewRoot.clockS
                    color: trackViewRoot.cDim
                    font.bold: true
                    font.pixelSize: trackViewRoot.ts(30)
                }
            }
            // TRACK_APP_WIRELOG_R726 (Tobias 12-27): a finger held on the clock sets a mark in the night's log
            Timer { id: clockMarked; interval: 1200 }
            MouseArea
            {
                objectName: "clockMark"
                x: bigClock.x; y: 0; width: bigClock.width; height: parent.height
                pressAndHoldInterval: 700
                onPressAndHold: { if (!trackEngine || trackEngine.markMoment === undefined) return; trackEngine.markMoment(); clockMarked.restart() }
            }

            Rectangle
            {
                id: sectionPill
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(140 * trackViewRoot.ks)
                height: trackViewRoot.topT
                radius: trackViewRoot.tileR
                color: trackViewRoot.markerColor(trackViewRoot.liveState)
                Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 150 } }     // R402_FADE
                // (pinned by hand: LOOK's SECTION AUTO stands gold - the white ring is gone, TRACK_APP_TIDY_R707)
                Text
                {
                    anchors.centerIn: parent
                    text: trackViewRoot.liveState.toUpperCase()
                    color: "#141005"
                    font.bold: true
                    font.pixelSize: trackViewRoot.ts(19)
                    font.letterSpacing: trackViewRoot.ts(19) * 0.08
                }
            }

            Column
            {
                anchors.left: sectionPill.right
                anchors.leftMargin: Math.round(22 * trackViewRoot.ks)
                anchors.right: bigClock.left   // R481_CLOCK_TITLE: the clock sits left of LAST TRACK & co. (R458_LAST_BTN)
                anchors.rightMargin: Math.round(24 * trackViewRoot.ks)
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1
                Row
                {
                    width: parent.width
                    spacing: Math.round(12 * trackViewRoot.ks)
                    Text
                    {
                        width: Math.min(implicitWidth, parent.width - (testChip.visible ? testChip.width + parent.spacing : 0))
                        elide: Text.ElideRight
                        text: trackManager && trackManager.title !== "" ? trackManager.title : qsTr("No track loaded")
                        color: trackViewRoot.cText
                        font.pixelSize: trackViewRoot.ts(23)
                    }
                    // R450_TEST_TRACK: the made-up track says so
                    Rectangle
                    {
                        id: testChip
                        objectName: "testChip"
                        visible: trackViewRoot.testOn
                        anchors.verticalCenter: parent.verticalCenter
                        width: testChipText.implicitWidth + Math.round(20 * trackViewRoot.ks)
                        height: Math.round(28 * trackViewRoot.ks)
                        radius: Math.round(5 * trackViewRoot.ks)
                        color: trackViewRoot.cGold
                        Text
                        {
                            id: testChipText
                            anchors.centerIn: parent
                            text: qsTr("TEST") + " \u00B7 " + (trackManager ? Math.round(trackManager.testBpm) : 0) + " BPM"
                            color: "#1A1408"
                            font.bold: true
                            font.pixelSize: trackViewRoot.fs(14)
                        }
                    }
                }
                Text
                {
                    width: parent.width
                    elide: Text.ElideRight
                    property var nm: trackViewRoot.nextMarker()
                    text:
                    {
                        if (nm === null) return qsTr("No further points")
                        return qsTr("Next") + ": " + nm.type.toUpperCase()
                               + " " + qsTr("in") + " " + trackViewRoot.howLong(nm.beat - trackViewRoot.currentBeat)
                    }
                    color: nm === null ? trackViewRoot.cMute : trackViewRoot.markerInk(nm.type)
                    font.weight: Font.DemiBold
                    font.pixelSize: trackViewRoot.ts(15)
                }
            }

            // R458_LAST_BTN (Tobias 10-15, mockup A/B/C approved): from ten minutes
            // before closing (03:00, New Year's night 05:00 - the closing's clock). A
            // tap asks SURE?, the second makes this track the last - or undoes it
            Rectangle
            {
                id: lastBtn
                objectName: "lastTrack"
                readonly property int stage: trackEngine ? trackEngine.lastTrack : 0
                property bool sure: false
                property int tapAt: -4
                readonly property bool filled: sure || stage > 0
                visible: !!trackEngine && trackEngine.lastTrackShown === true && !trackViewRoot.testOn
                anchors.right: testStop.visible ? testStop.left : (oldShowChip.visible ? oldShowChip.left : statusRight.left)
                anchors.rightMargin: Math.round(12 * trackViewRoot.ks)
                anchors.verticalCenter: parent.verticalCenter
                // while it asks it is no narrower than it was: the second tap falls where the first one did
                property real least: 0
                onSureChanged: if (!sure) least = 0
                width: Math.max(least, lastCol.width + 2 * Math.round(16 * trackViewRoot.ks))
                height: trackViewRoot.topT
                radius: trackViewRoot.tileR
                color: filled ? trackViewRoot.cGold : lastIn.down ? Qt.lighter(trackViewRoot.cChip, 1.4) : trackViewRoot.cChip
                onStageChanged: sure = false
                Timer { id: lastSureOff; interval: 4000; onTriggered: lastBtn.sure = false }
                // R481_LAST_BLINK (Tobias 10-19: "giv last track knappen noget blink ... saa man ligger
                // maerke til den"): shown and not armed, the gold fill breathes - flat, no glow
                Rectangle
                {
                    id: lastBreath
                    objectName: "lastBreath"
                    anchors.fill: parent
                    radius: parent.radius
                    color: trackViewRoot.cGold
                    opacity: 0
                    readonly property bool on: lastBtn.visible && lastBtn.stage === 0 && !lastBtn.sure && trackViewRoot.animate
                    onOnChanged: if (!on) opacity = 0
                    SequentialAnimation on opacity
                    {
                        running: lastBreath.on
                        loops: Animation.Infinite
                        NumberAnimation { from: 0; to: 0.45; duration: 800; easing.type: Easing.InOutSine }
                        NumberAnimation { from: 0.45; to: 0; duration: 800; easing.type: Easing.InOutSine }
                    }
                }
                function clock(s) { return Math.floor(s / 60) + ":" + ("0" + (s % 60)).slice(-2) }
                readonly property string sub:
                {
                    if (!trackEngine) return ""
                    if (sure) return stage > 0 ? qsTr("tap again to undo it") : qsTr("tap again: it ends the night")
                    var left = trackEngine.lastTrackLeft
                    if (stage === 1 || stage === 2) return left >= 0 ? qsTr("ends with the track") + " \u00B7 " + clock(left) : qsTr("ends with the track")
                    if (stage === 3) return qsTr("white light") + " \u00B7 " + qsTr("dark in") + " " + clock(left)
                    if (stage === 4) return qsTr("dark") + " \u00B7 " + qsTr("tap to undo")
                    var m = trackEngine.lastTrackCloseMin
                    return qsTr("closing") + " " + trackEngine.lastTrackCloseAt + (m > 0 ? " \u00B7 " + m + " " + qsTr("min") : "")
                }
                readonly property color ink: filled ? "#1A1408" : trackViewRoot.cGold
                Column
                {
                    id: lastCol
                    anchors.centerIn: parent
                    Text { text: lastBtn.sure ? qsTr("SURE?") : qsTr("LAST TRACK"); color: lastBtn.ink; font.bold: true; font.pixelSize: trackViewRoot.ts(15) }
                    Text { objectName: "lastTrackSub"; text: lastBtn.sub; color: lastBtn.filled ? "#3C2D0A" : "#D9C38E"; font.pixelSize: trackViewRoot.ts(13) }   // TRACK_APP_UI_R700: readable
                }
                TouchInput
                {
                    id: lastIn
                    onReleasedAt: (x, y, inside) =>
                    {
                        // TRACK_APP_SHOWTAP_R705: a double tap is not SURE? answered (it ended the night), nor asks again after the answer
                        if (!inside || !trackEngine || trackViewRoot.bounced(lastBtn.tapAt)) return
                        if (!lastBtn.sure) { lastBtn.least = lastBtn.width; lastBtn.sure = true; lastSureOff.restart() }
                        else { lastBtn.sure = false; lastSureOff.stop(); trackEngine.toggleLastTrack() }
                        lastBtn.tapAt = trackViewRoot.tapTaken()
                    }
                }
            }

            // R450_TEST_TRACK (mockup 4): STOP TEST while the made-up track plays
            Rectangle
            {
                id: testStop
                objectName: "testStop"
                visible: trackViewRoot.testOn
                anchors.right: oldShowChip.visible ? oldShowChip.left : statusRight.left
                anchors.rightMargin: Math.round(12 * trackViewRoot.ks)
                anchors.verticalCenter: parent.verticalCenter
                width: testStopRow.implicitWidth + 2 * Math.round(16 * trackViewRoot.ks)
                height: trackViewRoot.topT
                radius: trackViewRoot.tileR
                color: testStopIn.down ? Qt.lighter(trackViewRoot.cChip, 1.4) : trackViewRoot.cChip
                Row
                {
                    id: testStopRow
                    anchors.centerIn: parent
                    spacing: Math.round(12 * trackViewRoot.ks)
                    ControlIcon { anchors.verticalCenter: parent.verticalCenter; width: Math.round(18 * trackViewRoot.ks); height: width; kind: "stop"; ink: trackViewRoot.cGold }
                    Text
                    {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("STOP TEST")
                        color: trackViewRoot.cGold
                        font.bold: true
                        font.pixelSize: trackViewRoot.ts(15)
                    }
                }
                TouchInput { id: testStopIn; onReleasedAt: (x, y, inside) => { if (inside && trackManager) trackManager.stopTestTrack() } }
            }

            // R436_SHOW_CHECK (mock 7b): after CONTINUE ANYWAY, until the show file
            // is replaced - a tap shows what is missing again
            Rectangle
            {
                id: oldShowChip
                objectName: "oldShowChip"
                visible: trackViewRoot.oldShow && trackEngine && trackEngine.showAcked
                anchors.right: statusRight.left
                anchors.rightMargin: Math.round(12 * trackViewRoot.ks)
                anchors.verticalCenter: parent.verticalCenter
                width: chipText.width + 2 * Math.round(16 * trackViewRoot.ks)
                height: trackViewRoot.topT
                radius: trackViewRoot.tileR
                color: oldIn.down ? Qt.lighter(trackViewRoot.cChip, 1.4) : trackViewRoot.cChip
                // TRACK_APP_UI_R700: two lines, as LAST TRACK and UPDATE TRACK - on one it took the track's title away
                Column
                {
                    id: chipText
                    anchors.centerIn: parent
                    Text { text: qsTr("OLD SHOW FILE"); color: trackViewRoot.cGold; font.bold: true; font.pixelSize: trackViewRoot.ts(15) }
                    Text { text: qsTr("made before r%1").arg(trackEngine ? trackEngine.showWants : 0); color: "#D9C38E"; font.pixelSize: trackViewRoot.ts(13) }
                }
                TouchInput { id: oldIn; onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.oldShowOpen = true } }
            }

            Row
            {
                id: statusRight
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(12 * trackViewRoot.ks)

                // R474_UPDATE (Tobias 10-16, mockup approved): a newer rig build - nothing at all
                // until there is one; SURE? (5 s); only with SHOW OFF (the manager says so)
                Rectangle
                {
                    id: updChip
                    objectName: "updateChip"
                    // TRACK_APP_LOADTEST_R605: also when a fetched build cannot start on this PC - it says so, red, and does nothing
                    readonly property string blocked: trackViewRoot.trackApp && trackAppCtl.updateBlocked !== undefined ? trackAppCtl.updateBlocked : ""
                    readonly property bool onlyBlocked: blocked !== "" && !(trackViewRoot.trackApp && trackAppCtl.updateAvailable === true)
                    visible: trackViewRoot.trackApp ? (trackAppCtl.updateAvailable === true || blocked !== "")   // TRACK_APP_UPD_R571: during the show too
                                                    : (trackManager ? trackManager.updateAvailable === true : false)
                    readonly property int st: trackViewRoot.trackApp ? trackAppCtl.updateStep
                                            : (trackManager && trackManager.updateStep !== undefined ? trackManager.updateStep : 0)
                    readonly property bool showOn: trackManager ? trackManager.autoRun === true : false
                    readonly property string latest: trackViewRoot.trackApp ? trackAppCtl.updateLatest
                                                   : (trackManager && trackManager.updateLatest ? trackManager.updateLatest : "")
                    function go() { if (trackViewRoot.trackApp) trackAppCtl.startUpdate(updChip.showOn); else trackManager.startUpdate() }
                    property bool arm: false
                    Timer { id: updArm; interval: 5000; onTriggered: updChip.arm = false }
                    onShowOnChanged: if (showOn) arm = false
                    anchors.verticalCenter: parent.verticalCenter
                    // as wide as its words, and never so wide that it takes the track's title (R475_DESK_UPD)
                    readonly property real most: Math.round(300 * trackViewRoot.ks)
                    width: Math.min(most, Math.max(updWord.implicitWidth, updSub.implicitWidth) + 2 * Math.round(16 * trackViewRoot.ks))
                    property double armAt: 0
                    height: trackViewRoot.topT
                    radius: trackViewRoot.tileR
                    color: arm ? trackViewRoot.cGold : onlyBlocked ? "#3A1616" : trackViewRoot.cChip      // TRACK_APP_LOADTEST_R605: blocked = red
                    Column
                    {
                        id: updCol
                        x: Math.round(16 * trackViewRoot.ks)
                        anchors.verticalCenter: parent.verticalCenter
                        width: updChip.width - 2 * x   // R475_CHIPTEXT_DESK
                        Text
                        {
                            id: updWord
                            objectName: "updateChipText"
                            width: parent.width; elide: Text.ElideRight
                            text: updChip.onlyBlocked ? qsTr("UPDATE BLOCKED")                         // TRACK_APP_LOADTEST_R605
                                : updChip.st === 1 ? qsTr("UPDATE STARTED") : updChip.arm ? qsTr("SURE? - TAP AGAIN")
                                : trackViewRoot.trackApp ? qsTr("UPDATE TRACK") : qsTr("UPDATE QLC+")
                            color: updChip.onlyBlocked ? "#FF8A8A" : updChip.arm ? "#1A1408" : trackViewRoot.cGold
                            font.bold: true
                            font.pixelSize: trackViewRoot.ts(15)
                        }
                        Text
                        {
                            id: updSub
                            objectName: "updateChipSub"
                            width: parent.width; elide: Text.ElideRight   // R475_CHIPSUB_DESK: SURE? over a tap's "SHOW OFF first"
                            text: updChip.onlyBlocked ? qsTr("%1 won't start on this PC").arg(updChip.blocked.split("|")[0])   // TRACK_APP_LOADTEST_R605
                                : updChip.st === 1 ? (trackViewRoot.trackApp ? qsTr("TRACK restarts by itself") : qsTr("QLC+ restarts by itself"))
                                : updChip.showOn ? qsTr("SHOW OFF first")
                                : updChip.arm ? (trackViewRoot.trackApp ? qsTr("light out about 10 s") : qsTr("light out about 1 min"))
                                : updChip.st === 2 ? (trackViewRoot.trackApp ? qsTr("did not install - see the log") : qsTr("update-qlc.cmd not found"))
                                : updChip.st === 3 ? qsTr("SHOW OFF first")
                                : trackViewRoot.trackApp && trackAppCtl.updateWhat !== ""
                                  ? trackAppCtl.updateWhat      // TRACK_APP_SHOW_R558
                                  : qsTr("build %1 is ready").arg(updChip.latest)
                            color: updChip.arm ? "#3C2D0A" : "#D9C38E"
                            font.pixelSize: trackViewRoot.ts(13)
                        }
                    }
                    TouchInput
                    {
                        onReleasedAt: (x, y, inside) => {
                            if (!inside || !trackManager || updChip.st === 1 || updChip.onlyBlocked)   // TRACK_APP_LOADTEST_R605
                                return
                            if (updChip.showOn) { updChip.go(); return }   // "SHOW OFF first"
                            if (!updChip.arm) { updChip.arm = true; updChip.armAt = Date.now(); updArm.restart(); return }
                            if (Date.now() - updChip.armAt < 400) return   // R475_CHIPTAP_DESK: a double tap is not SURE? answered
                            updChip.arm = false; updArm.stop()
                            updChip.go()
                        }
                    }
                }

                // R402_BEAT_DOTS (Tobias 10-08: "kun fire beat prikker ved uret"): the beat
                // in the bar - the one playing lit, the downbeat white - and a small
                // pop on each beat (R402_BEAT_PULSE)
                Row
                {
                    objectName: "beatDots"
                    visible: !trackViewRoot.trackApp          // TRACK_APP_TOP_R549: on the time's line instead
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Math.round(8 * trackViewRoot.ks)
                    Repeater
                    {
                        model: 4
                        Rectangle
                        {
                            id: beatDot
                            objectName: "beatDot" + index
                            readonly property bool on: trackManager && trackManager.playing && trackViewRoot.beatInBar === index
                            width: Math.round(12 * trackViewRoot.ks); height: width; radius: width / 2
                            anchors.verticalCenter: parent.verticalCenter
                            color: on ? (index === 0 ? "#FFFFFF" : trackViewRoot.cGreen) : Qt.rgba(1, 1, 1, 0.14)
                            onOnChanged: if (on && trackViewRoot.animate) beatPop.restart()
                            ScaleAnimator { id: beatPop; target: beatDot; from: 1.45; to: 1.0; duration: 180; easing.type: Easing.OutQuad }
                        }
                    }
                }

                Column
                {
                    anchors.verticalCenter: parent.verticalCenter
                    rightPadding: Math.round(8 * trackViewRoot.ks)      // a little more air before the show switch
                    spacing: 1
                    // TRACK_APP_TOP_R549 (Tobias 11-04: "ryk ogsaa de 4 beat-prikker op over paused og bpm, saa
                    // den ikke fylder saa meget i breden"): in the TRACK app the dots are on the time's line
                    Row
                    {
                        anchors.right: parent.right; anchors.rightMargin: parent.rightPadding
                        spacing: Math.round(14 * trackViewRoot.ks)
                        Row
                        {
                            objectName: "appBeatDots"
                            visible: trackViewRoot.trackApp
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Math.round(8 * trackViewRoot.ks)
                            Repeater
                            {
                                model: 4
                                Rectangle
                                {
                                    id: appBeatDot
                                    objectName: "appBeatDot" + index
                                    readonly property bool on: trackManager && trackManager.playing && trackViewRoot.beatInBar === index
                                    width: Math.round(11 * trackViewRoot.ks); height: width; radius: width / 2
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: on ? (index === 0 ? "#FFFFFF" : trackViewRoot.cGreen) : Qt.rgba(1, 1, 1, 0.14)
                                    onOnChanged: if (on && trackViewRoot.animate) appBeatPop.restart()
                                    ScaleAnimator { id: appBeatPop; target: appBeatDot; from: 1.45; to: 1.0; duration: 180; easing.type: Easing.OutQuad }
                                }
                            }
                        }
                        Text
                        {
                            anchors.verticalCenter: parent.verticalCenter
                            text: trackViewRoot.fmtTime(trackManager ? trackManager.positionMs : 0)
                                  + " / " + trackViewRoot.fmtTime(trackManager ? trackManager.durationMs : 0)
                            color: trackViewRoot.cText
                            font.pixelSize: trackViewRoot.ts(21)
                        }
                    }
                    Text
                    {
                        anchors.right: parent.right; anchors.rightMargin: parent.rightPadding
                        visible: !appWarn.visible && !appDeckWarn.visible && !appDark.visible   // TRACK_APP_WARN_R556 / TRACK_APP_UI_R560: a warning takes its place
                        // runde 308: the tempo the engine times on, and from where.
                        // Anything but LINK is amber
                        text: (trackManager && trackManager.playing ? qsTr("PLAYING") : qsTr("PAUSED"))
                              + " · " + (trackManager && trackManager.engineTempo !== undefined ? trackManager.engineTempo.toFixed(1) : "0") + " BPM"
                              + (trackManager && trackManager.tempoSource ? " · " + trackManager.tempoSource : "")
                              + " · " + (trackViewRoot.trackApp ? (trackViewRoot.cdjCount > 0 ? (trackAppCtl.deckText !== "" ? trackAppCtl.deckText : qsTr("CDJs ok")) : qsTr("no CDJs"))
                                           : (trackManager && trackManager.connected ? qsTr("BLT ok") : qsTr("no BLT")))
                              + (trackViewRoot.testOn ? " · " + qsTr("TEST") : "")   // R450_TEST_TRACK
                        color: trackManager && trackManager.playing
                               ? (trackManager.tempoSource === "LINK" ? "#59C36A" : "#E3B44F")
                               : trackViewRoot.cMute
                        font.pixelSize: trackViewRoot.ts(13)
                    }
                    // TRACK_APP_DARK_R703: BLACKOUT is on and its tile lies under SETTINGS or HELP: said here, first of the
                    // three. A tap lets it go, as on the tile
                    Rectangle
                    {
                        id: appDark
                        objectName: "appDark"
                        visible: !!trackEngine && trackEngine.blackout === true && (trackViewRoot.setupOpen || trackViewRoot.helpOpen)
                        anchors.right: parent.right; anchors.rightMargin: parent.rightPadding
                        width: appDarkText.implicitWidth + Math.round(22 * trackViewRoot.ks)
                        height: Math.max(17, Math.round(22 * trackViewRoot.ks))
                        radius: height / 2
                        color: appDarkIn.down ? "#B03030" : "#E03030"
                        Text
                        {
                            id: appDarkText
                            anchors.centerIn: parent
                            text: qsTr("BLACKOUT IS ON  ·  TAP TO LET GO")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pixelSize: trackViewRoot.ts(12)
                            font.letterSpacing: trackViewRoot.ts(12) * 0.08
                        }
                        TouchInput
                        {
                            id: appDarkIn
                            anchors.margins: -Math.max(Math.round(14 * trackViewRoot.ks), Math.ceil((44 - appDark.height) / 2))      // a finger's height, not the pill's
                            onReleasedAt: (x, y, inside) => { if (inside && trackEngine) trackEngine.blackout = false }
                        }
                    }
                    // TRACK_APP_WARN_R556: what is wrong with the CDJs, in red - only with SHOW ON, after 5 s
                    Rectangle
                    {
                        id: appWarn
                        objectName: "appWarn"
                        readonly property string why: !trackViewRoot.trackApp || !trackManager || trackManager.autoRun !== true ? ""
                            : (trackManager.connected !== true ? qsTr("CDJ READER DOWN")
                               : (trackViewRoot.cdjCount <= 0 ? qsTr("NO CDJs")
                                  : (trackManager.linkStale === true ? qsTr("CDJ LINK LOST") : "")))
                        property string shown: ""
                        // TRACK_APP_FIX_R590 (#51): one failure turning into another (READER DOWN -> NO CDJs -> LINK LOST
                        // while the reader restarts) only changes the words - the red pill went out for 5 s at each step
                        onWhyChanged: {
                            if (why === "") { shown = ""; appWarnLate.stop() }
                            else if (shown !== "") shown = why
                            else appWarnLate.restart()
                        }
                        Component.onCompleted: if (why !== "") appWarnLate.restart()
                        Timer { id: appWarnLate; interval: 5000; onTriggered: appWarn.shown = appWarn.why }
                        visible: shown !== "" && !appDark.visible
                        anchors.right: parent.right; anchors.rightMargin: parent.rightPadding
                        width: appWarnText.implicitWidth + Math.round(22 * trackViewRoot.ks)
                        height: Math.max(17, Math.round(22 * trackViewRoot.ks))
                        radius: height / 2
                        color: "#E03030"
                        SequentialAnimation on opacity
                        {
                            running: appWarn.visible && trackViewRoot.animate
                            loops: Animation.Infinite
                            NumberAnimation { to: 0.55; duration: 700 }
                            NumberAnimation { to: 1.0; duration: 700 }
                        }
                        Text
                        {
                            id: appWarnText
                            anchors.centerIn: parent
                            text: appWarn.shown
                            color: "#FFFFFF"
                            font.bold: true
                            font.pixelSize: trackViewRoot.ts(12)
                            font.letterSpacing: trackViewRoot.ts(12) * 0.08
                        }
                    }
                    // TRACK_APP_UI_R560: amber - another deck the room hears has played for 8 s while the followed one
                    // stands still (TrackApp::deckCheck); with SHOW ON, under the red one
                    Rectangle
                    {
                        id: appDeckWarn
                        objectName: "appDeckWarn"
                        readonly property string shown: trackViewRoot.trackApp && trackManager && trackManager.autoRun === true
                                                         && !appWarn.visible && !appDark.visible ? trackAppCtl.deckWarn : ""
                        visible: shown !== ""
                        anchors.right: parent.right; anchors.rightMargin: parent.rightPadding
                        width: appDeckWarnText.implicitWidth + Math.round(22 * trackViewRoot.ks)
                        height: Math.max(17, Math.round(22 * trackViewRoot.ks))
                        radius: height / 2
                        color: "#D6962A"
                        Text
                        {
                            id: appDeckWarnText
                            anchors.centerIn: parent
                            text: appDeckWarn.shown
                            color: "#140C02"
                            font.bold: true
                            font.pixelSize: trackViewRoot.ts(12)
                            font.letterSpacing: trackViewRoot.ts(12) * 0.08
                        }
                    }
                }

                // R379_SHOW_SWITCH: one tap on, SURE? off - its off face reads START SHOW
                Rectangle
                {
                    id: showSwitch
                    objectName: "showSwitch"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(204 * trackViewRoot.ks)
                    height: trackViewRoot.topT
                    radius: trackViewRoot.tileR
                    property bool checked: trackManager ? trackManager.autoRun : false
                    // runde 296: SHOW OFF asks SURE? and waits 4 s for the second tap
                    property bool armOff: false
                    property int tapAt: -4
                    // TRACK_APP_FIX_R591 (#67): the show switched from somewhere else (the phone, MIDI) while SURE? was up
                    // left it armed - one tap then stopped a running show
                    onCheckedChanged: armOff = false
                    property string text: checked ? (armOff ? qsTr("SURE?") : qsTr("SHOW ON")) : qsTr("START SHOW")
                    Timer { id: showOffArm; interval: 4000; onTriggered: showSwitch.armOff = false }
                    color: armOff ? "#E3B44F" : (checked ? "#3FBF3F" : (trackViewRoot.trackApp ? "#122814" : "#4A1E1E"))   // TRACK_APP_UI_R560: ready, not red
                    Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 150 } }     // R402_FADE
                    scale: showIn.down ? 0.965 : 1.0                                                         // R402_PRESS
                    Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                    function tap()
                    {
                        // TRACK_APP_SHOWTAP_R705: as UPDATE - a double tap is not SURE? answered (it stopped the show). And the answer's
                        // own bounce is not START SHOW, which takes one tap (the show went off and straight on again)
                        if (trackViewRoot.bounced(tapAt)) return
                        if (!checked) trackManager.autoRun = true
                        else if (!armOff) { armOff = true; showOffArm.restart() }
                        else { armOff = false; trackManager.autoRun = false }
                        tapAt = trackViewRoot.tapTaken()
                    }
                    Text
                    {
                        anchors.centerIn: parent
                        text: showSwitch.text
                        color: showSwitch.armOff ? "#1A1408" : showSwitch.checked ? "#0A2A0A" : (trackViewRoot.trackApp ? "#8CE696" : "#FFC8C8")
                        font.bold: true
                        font.pixelSize: trackViewRoot.ts(18)
                        font.letterSpacing: trackViewRoot.ts(18) * trackViewRoot.tileAir
                    }
                    TouchInput { id: showIn; onReleasedAt: (x, y, inside) => { if (inside) showSwitch.tap() } }
                }

                // runde 393: the guide - between the show switch and SETUP
                Btn
                {
                    objectName: "helpSwitch"
                    // the guide explains the deck: no deck (the classic slot page), no HELP
                    visible: trackManager ? trackManager.roleMode : false
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(72, Math.round(116 * trackViewRoot.ks))
                    height: trackViewRoot.topT
                    radius: trackViewRoot.tileR
                    fontPx: trackViewRoot.ts(14); iconPx: Math.max(16, Math.round(20 * trackViewRoot.ks))
                    icon: "help"
                    text: trackViewRoot.helpOpen ? qsTr("CLOSE") : qsTr("HELP")
                    active: trackViewRoot.helpOpen
                    tone: trackViewRoot.cGold
                    onTapped: { trackViewRoot.helpOpen = !trackViewRoot.helpOpen; trackViewRoot.setupOpen = false }
                }
                Btn
                {
                    objectName: "setupSwitch"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(78, Math.round(128 * trackViewRoot.ks))
                    height: trackViewRoot.topT
                    radius: trackViewRoot.tileR
                    fontPx: trackViewRoot.ts(14); iconPx: Math.max(16, Math.round(20 * trackViewRoot.ks))
                    icon: "setupSwitch"
                    text: trackViewRoot.setupOpen ? qsTr("CLOSE") : qsTr("SETUP")
                    onTapped: { trackViewRoot.setupOpen = !trackViewRoot.setupOpen; trackViewRoot.helpOpen = false }
                    // TRACK_APP_GLITCH_R614: armed mark - a small amber dot on SETUP, enough for him, nothing a guest sees
                    Rectangle
                    {
                        visible: !!trackEngine && trackEngine.glitch === true
                        width: Math.round(8 * trackViewRoot.ks); height: width; radius: width / 2
                        color: "#E0A43B"
                        anchors.top: parent.top; anchors.right: parent.right
                        anchors.topMargin: Math.round(6 * trackViewRoot.ks); anchors.rightMargin: Math.round(6 * trackViewRoot.ks)
                    }
                }
            }
        }

        // ============ 2 · THE TRACK ============
        Rectangle
        {
            id: waveCard
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 160
            color: "#111115"
            radius: Math.round(14 * trackViewRoot.ks)
            border.width: 0                 // R403_NO_LINES
            clip: true

            // TRACK_APP_LIVEDECK_R702 (Tobias 12-23: "kan bedst lide live deck, saa byg det hele med den"): the whole
            // song on top, standing still, the wave that rolls in under it, the flags and all that is done to them.
            // It took the place of the canvas with one column a beat, the MARKERS mode and the + TYPE row
            TrackWaveCard
            {
                id: waveDeck
                objectName: "liveDeck"
                anchors.fill: parent
                z: 2                        // over the rail: its kinds come in between PLAN and SAVED
                page: trackViewRoot
                manager: trackManager
                engine: trackEngine
                stripH: rail.bh
                stripY: rail.y + (rail.height - rail.bh) / 2
                stripFrom: rail.x + railLeft.x + planToggle.width
                stripTo: rail.x + verdictTools.x + verdictTools.width - thumbRow.width
                covered: trackViewRoot.setupOpen || trackViewRoot.helpOpen || hazeWarn.visible || oldShowDialog.visible
                low: controlCard.shown; lowW: trackViewRoot.rigW; lowX: Math.round(trackViewRoot.rigW / 4)          // TRACK_APP_CONTROL2_R713
                onTouched: { verdictTools.blaming = 0; trackViewRoot.planCardOpen = false }
                onMixUpChanged: if (mixUp) trackViewRoot.planShut(600)       // TRACK_APP_MIXVIEW_R704: it waited for the card; never both
            }
            // where the empty page's box stands
            // (TRACK_APP_CONTROL2_R713: with CONTROL up it is the part over RIG)
            Item { id: waveSpot; x: Math.round(12 * trackViewRoot.ks); y: controlCard.shown ? waveDeck.liveY + trackViewRoot.gapB : 0
                   width: (controlCard.shown ? trackViewRoot.rigW : parent.width) - 2 * x; height: parent.height - trackViewRoot.railH - y }
            TrackControlAhead
            {
                id: waveAhead
                anchors.fill: parent
                z: 3                        // over the wave, beside the rail
                page: trackViewRoot; deck: waveDeck; on: controlCard.shown
                rigW: trackViewRoot.rigW; liveW: trackViewRoot.liveW; railH: trackViewRoot.railH
                engine: trackEngine; host: controlCard                  // TRACK_APP_COLOURS_R727
                autoTile: Component { ColourAuto { } }
                colourTile: Component { ColourTile { } }
            }

            // R452_EMPTY (Tobias 10-14, mockup C/D/E: "Waiting for track data ... paenere
            // ... en lille guide ... start Beat-link-trigger ... system-tray ... genstarte
            // det hvis det ikke virker"): what is missing, and (i) for how
            Item
            {
                id: emptyBox
                objectName: "emptyTrack"
                anchors.centerIn: waveSpot
                visible: trackViewRoot.beatCount === 0 || emptyBox.gone   // R518_BLT_GONE_SHOW
                onVisibleChanged: if (!visible) trackViewRoot.bltGuideOpen = false   // R544_GUIDE_FORGET
                readonly property bool linked: !!trackManager && trackManager.connected === true
                // R518_BLT_GONE (Tobias 10-31, approved: "den skal bare tage over hvis den ser at BLT
                // forsvinder"): BLT gone mid-track - QLC+ looked to the end, no BLT and nothing connected.
                // The same box over the waveform, on a panel, with START BLT; gone when BLT runs again
                readonly property bool gone: !trackViewRoot.trackApp && trackViewRoot.beatCount > 0 && known && !running
                z: gone ? 20 : 0                 // over the waveform, the cursor and the corner hold
                // R465_BLT_PAGE (Tobias 10-15): BLT connects only when it has something to send -
                // running and quiet is the usual state before the first track (QLC+ looks for
                // the program every 5 s, and BLT says hello every 4 s)
                readonly property bool running: linked || (!!trackManager && trackManager.bltRunning === true)
                // R468_BLT_LOOK: "not running" only when QLC+ looked to the end - until then
                // what the page said before r465: not connected
                readonly property bool known: !!trackManager && trackManager.bltKnown === true
                // R468_START_BLT: 0 not asked, 1 starting, 2 it did not come up
                readonly property int bltStart: trackManager && trackManager.bltStartState !== undefined ? trackManager.bltStartState : 0
                // TRACK_APP_READERNOW_R705: TRACK's own reader comes up in some ten seconds. Away for half a minute it does not
                // "start": the page said so all night. The words are SETTINGS > MUSIC & CDJ's
                readonly property bool readerAway: trackViewRoot.trackApp && !linked
                property bool readerLate: false
                onReaderAwayChanged: readerLate = false
                Timer { interval: 30000; running: emptyBox.readerAway; onTriggered: emptyBox.readerLate = true }
                readonly property int reader: !readerAway ? 0 : !readerLate ? 1 : trackAppCtl.bltFeeds === true ? 2 : 3     // 1 starting, 2 BLT has the CDJs, 3 not running
                width: emptyRow.implicitWidth
                height: emptyRow.implicitHeight
                // R518_BLT_GONE_PANEL: the box reads over a playing track
                Rectangle
                {
                    objectName: "bltGonePanel"
                    visible: emptyBox.gone
                    anchors.fill: parent
                    anchors.margins: -Math.round(22 * trackViewRoot.ks)
                    radius: Math.round(10 * trackViewRoot.ks)
                    color: trackViewRoot.cCard
                    opacity: 0.95                // R518_BLT_GONE_FLAT: no line around it (R403: no lines)
                }
                Row
                {
                    id: emptyRow
                    spacing: Math.round(18 * trackViewRoot.ks)
                    // R465_BLT_PAGE: Beat Link Trigger's own logo (dim while it does not run)
                    Image { objectName: "bltLogo"; anchors.verticalCenter: parent.verticalCenter; visible: !trackViewRoot.trackApp
                            width: Math.round(60 * trackViewRoot.ks); height: width
                            source: "blt_logo.png"; smooth: true; mipmap: true; fillMode: Image.PreserveAspectFit
                            opacity: emptyBox.running ? 1.0 : 0.45 }
                    Column
                    {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Math.round(8 * trackViewRoot.ks)
                        Row
                        {
                            spacing: Math.round(12 * trackViewRoot.ks)
                            Text
                            {
                                objectName: "emptyTitle"
                                anchors.verticalCenter: parent.verticalCenter
                                text: trackViewRoot.trackApp ? (trackViewRoot.cdjCount > 0 ? qsTr("Waiting for track data")
                                                                : emptyBox.linked ? qsTr("Looking for the CDJs")
                                                                : emptyBox.reader === 2 ? qsTr("Beat Link Trigger has the CDJs")          // TRACK_APP_READERNOW_R705
                                                                : emptyBox.reader === 3 ? qsTr("TRACK's CDJ reader is not running") : qsTr("Starting TRACK's CDJ reader"))
                                    : emptyBox.gone ? qsTr("Beat Link Trigger stopped")   // R518_BLT_GONE_TITLE
                                    : emptyBox.running ? qsTr("Waiting for track data")
                                    : emptyBox.known ? qsTr("Beat Link Trigger is not running") : qsTr("Beat Link Trigger is not connected")
                                color: trackViewRoot.cText
                                font.bold: true
                                font.pixelSize: trackViewRoot.fs(20)
                            }
                            Rectangle
                            {
                                id: bltInfo
                                objectName: "bltInfo"
                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.round(26 * trackViewRoot.ks); height: width; radius: width / 2
                                color: trackViewRoot.bltGuideOpen ? trackViewRoot.cGold : "transparent"
                                border.width: 2
                                border.color: trackViewRoot.bltGuideOpen ? trackViewRoot.cGold : trackViewRoot.cMute
                                Text
                                {
                                    anchors.centerIn: parent
                                    text: "i"
                                    font.bold: true
                                    font.pixelSize: trackViewRoot.fs(15)
                                    color: trackViewRoot.bltGuideOpen ? "#1A1408" : trackViewRoot.cMute
                                }
                                Item
                                {
                                    // TRACK_APP_FIX_R701: 44 px for the finger (it draws 17-26)
                                    anchors.centerIn: parent; width: Math.max(44, parent.width); height: width
                                    TouchInput
                                    {
                                        onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.bltGuideOpen = !trackViewRoot.bltGuideOpen }
                                    }
                                }
                            }
                        }
                        Row
                        {
                            spacing: Math.round(8 * trackViewRoot.ks)
                            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Math.round(10 * trackViewRoot.ks); height: width; radius: width / 2
                                        color: (trackViewRoot.trackApp ? trackViewRoot.cdjCount > 0 : emptyBox.running) ? trackViewRoot.cGreen
                                             : emptyBox.reader === 3 && trackViewRoot.cdjCount === 0 ? "#F07A7A" : trackViewRoot.cGold }
                            Text
                            {
                                objectName: "emptySub"
                                anchors.verticalCenter: parent.verticalCenter
                                text: trackViewRoot.trackApp ? (trackViewRoot.cdjCount > 0
                                        ? (trackViewRoot.cdjCount === 1 ? qsTr("1 player found - play a track on a CDJ")
                                                                        : qsTr("%1 players found - play a track on a CDJ").arg(trackViewRoot.cdjCount))
                                        : emptyBox.linked ? qsTr("TRACK reads the CDJs by itself - is the network cable from the DJ booth in?")
                                        : emptyBox.reader === 2 ? qsTr("TRACK's own reader waits, and takes over when it is closed")           // TRACK_APP_READERNOW_R705
                                        : emptyBox.reader === 3 ? qsTr("TRACK starts it again by itself. If it stays like this: SETUP > SYSTEM > SEND TO CLAUDE")
                                                          : qsTr("It takes a few seconds"))
                                    : emptyBox.linked ? qsTr("Beat Link Trigger is connected - play a track on a CDJ")
                                    : emptyBox.running ? qsTr("Beat Link Trigger is running - play a track on a CDJ")
                                    : emptyBox.bltStart === 1 ? qsTr("Starting Beat Link Trigger - it takes about half a minute")
                                    : emptyBox.bltStart === 2 ? qsTr("It did not start - use its logo on the taskbar, then play a track on a CDJ")
                                    : emptyBox.gone ? qsTr("It stopped during the track - start it again here")   // R518_BLT_GONE_SUB
                                    : emptyBox.known ? qsTr("Start it here or from its logo on the taskbar - then play a track on a CDJ")
                                                       : qsTr("Start it from its logo on the taskbar - then play a track on a CDJ")   // R472_BLT_SUB
                                color: trackViewRoot.cMute
                                font.pixelSize: trackViewRoot.fs(13)
                            }
                        }
                        // R468_START_BLT: BLT from the taskbar's own shortcut, without leaving the page
                        Btn
                        {
                            objectName: "startBlt"
                            visible: !trackViewRoot.trackApp && !emptyBox.running && emptyBox.known      // R468_BLT_LOOK: never a second BLT
                            width: Math.round(200 * trackViewRoot.ks); height: Math.round(48 * trackViewRoot.ks)
                            text: emptyBox.bltStart === 1 ? qsTr("STARTING ...") : qsTr("START BLT")
                            tone: trackViewRoot.cGold
                            active: emptyBox.bltStart !== 1
                            onTapped: if (trackManager && emptyBox.bltStart !== 1) trackManager.startBlt()
                        }
                    }
                }
            }

            // R451_TEST_HOLD (Tobias 10-14: "meget mindre og rykkes helt ned i venstre
            // hjoerne ... saa det ikke er hvemsomhelst der kan trykke paa den" - mockup
            // approved): small and dim in the corner, held 1.5 s to start (it fills
            // with gold); a short tap only shows how. R450's test track behind it.
            Rectangle
            {
                id: testHold
                objectName: "testTrack"
                z: 10                            // over the empty rail at the card's foot
                visible: trackViewRoot.beatCount === 0 && !!trackManager
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.leftMargin: Math.round(12 * trackViewRoot.ks)
                anchors.bottomMargin: Math.round(12 * trackViewRoot.ks)
                width: Math.round(88 * trackViewRoot.ks)
                height: Math.round(30 * trackViewRoot.ks)
                radius: Math.round(5 * trackViewRoot.ks)
                color: trackViewRoot.cBtn
                property real progress: 0
                property bool hint: false
                Rectangle
                {
                    objectName: "testTrackFill"
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: parent.width * testHold.progress
                    radius: parent.radius
                    color: trackViewRoot.cGold
                }
                Row
                {
                    anchors.centerIn: parent
                    spacing: Math.round(6 * trackViewRoot.ks)
                    readonly property color ink: testHold.progress > 0.5 ? "#1A1408" : trackViewRoot.cDim
                    ControlIcon { anchors.verticalCenter: parent.verticalCenter; width: Math.round(12 * trackViewRoot.ks); height: width; kind: "play"; ink: parent.ink }
                    Text
                    {
                        anchors.verticalCenter: parent.verticalCenter
                        text: testHoldIn.down ? qsTr("HOLD") : qsTr("TEST")
                        color: parent.ink
                        font.bold: true
                        font.pixelSize: trackViewRoot.fs(12)
                        font.letterSpacing: trackViewRoot.fs(12) * 0.08
                    }
                }
                NumberAnimation { id: testFill; target: testHold; property: "progress"; from: 0; to: 1; duration: 1500 }
                Timer { id: testHintOff; interval: 3000; onTriggered: testHold.hint = false }
                TouchInput
                {
                    id: testHoldIn
                    holdEnabled: true
                    holdMs: 1500
                    onPressedAt: { testHold.hint = true; testHintOff.stop(); testFill.restart() }
                    onHeld: { testFill.stop(); testHold.progress = 0; testHold.hint = false; if (trackManager) trackManager.startTestTrack() }
                    onReleasedAt: (x, y, inside) => { testFill.stop(); testHold.progress = 0; testHintOff.restart() }
                    onCanceled: { testFill.stop(); testHold.progress = 0; testHintOff.restart() }
                }
            }
            Rectangle
            {
                objectName: "testTrackHint"
                z: 10
                visible: testHold.visible && testHold.hint
                anchors.left: testHold.left
                anchors.bottom: testHold.top
                anchors.bottomMargin: Math.round(6 * trackViewRoot.ks)
                width: testHintText.implicitWidth + Math.round(18 * trackViewRoot.ks)
                height: Math.round(26 * trackViewRoot.ks)
                radius: Math.round(4 * trackViewRoot.ks)
                color: "#2A2418"
                Text
                {
                    id: testHintText
                    anchors.centerIn: parent
                    text: qsTr("hold 1.5 s to play a test track - nothing is learned, a real track takes over")
                    color: trackViewRoot.cGold
                    font.pixelSize: trackViewRoot.fs(12)
                }
            }

            // ---- the rail: PLAN, UNDO of the flags, a warning, the verdict
            Rectangle
            {
                id: rail
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 1
                height: trackViewRoot.railH
                color: "#111115"
                radius: waveCard.radius
                // a press that misses a tile must not reach anything underneath
                MouseArea { anchors.fill: parent }

                readonly property real bh: Math.max(48, Math.round(52 * trackViewRoot.ks))
                readonly property bool tools: trackManager && trackManager.beatCount > 0 && trackManager.roleMode
                // TRACK_APP_MIXVIEW_R704: a double tap. The seven kinds stand over WAVE and MIX, the thumbs' list and the
                // place where a flag is pulled out over all of the strip: the second tap found what stood there before, turned
                // MIX off or voted. Half a second after they are gone it does nothing
                readonly property bool kindsLive: !kindsLock.running && live && waveDeck.mode === "roll" && waveDeck.camE === 0
                readonly property bool live: !stripLock.running
                readonly property bool kindsOver: waveDeck.rowOpen
                readonly property bool stripOver: waveDeck.stripTaken || verdictTools.blaming !== 0
                onKindsOverChanged: if (!kindsOver) kindsLock.restart()
                onStripOverChanged: if (!stripOver) stripLock.restart()
                Timer { id: kindsLock; interval: 500 }
                Timer { id: stripLock; interval: 500 }

                Row
                {
                    id: railLeft
                    anchors.left: parent.left
                    anchors.leftMargin: Math.round(10 * trackViewRoot.ks)
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Math.round(8 * trackViewRoot.ks)
                    visible: rail.tools && verdictTools.blaming === 0 && !waveDeck.stripTaken

                    // R443_PLAN_LANE: the plan on the track, on / off - no legend beside
                    // it (Tobias: "dobbeltkonfekt da RIGGEN viser det")
                    Btn
                    {
                        id: planToggle
                        objectName: "planToggle"
                        visible: !!trackEngine
                        width: Math.round(172 * trackViewRoot.ks)
                        height: rail.bh
                        icon: "plan"
                        active: trackEngine ? trackEngine.planLane === true : false
                        text: active ? qsTr("PLAN  ON") : qsTr("PLAN  OFF")
                        tone: trackViewRoot.cGold
                        enabled: !waveDeck.mixShows       // TRACK_APP_MIXVIEW_R704: two songs show, the PLAN waits
                        touchInputEnabled: rail.live
                        onTapped: if (trackEngine) trackEngine.planLane = !active
                    }

                    // TRACK_APP_MIXVIEW_R704 (Tobias 12-24, "nice, byg det hele og byg ogsaa en toggle til at slaa mixing
                    // fra og til"): which of the two drawings the big wave has, and whether a mix shows both songs. Neither
                    // is gold when on: gold = something lies over the wave
                    Btn
                    {
                        id: waveToggle
                        objectName: "waveToggle"
                        visible: !!trackManager && trackManager.waveStyle !== undefined && waveDeck.rowE < 1
                        opacity: 1 - waveDeck.rowE        // the seven kinds stand here
                        enabled: !waveDeck.rowOpen
                        touchInputEnabled: rail.kindsLive
                        width: Math.max(80, Math.round(127 * trackViewRoot.ks))
                        height: rail.bh
                        text: qsTr("WAVE") + "  " + (waveDeck.drawing)
                        onTapped: trackManager.waveStyle = waveDeck.drawing === 1 ? 2 : 1
                    }
                    Btn
                    {
                        id: mixToggle
                        objectName: "mixToggle"
                        readonly property bool on: !!trackManager && trackManager.mixShown === true
                        visible: waveToggle.visible
                        opacity: waveToggle.opacity
                        enabled: waveToggle.enabled
                        touchInputEnabled: rail.kindsLive
                        width: waveToggle.width
                        height: rail.bh
                        text: on ? qsTr("MIX  ON") : qsTr("MIX  OFF")
                        idleInk: on ? "#D6D6DC" : trackViewRoot.cMute
                        onTapped: trackManager.mixShown = !on
                    }

                    // R452_HIT_LIVE: DROP HIT moved to LIVE, beside FLASH WHITE (Tobias 10-14)

                    // TRACK_APP_LIVEDECK_R702: one step back for each thing he did to a flag - it says what it takes
                    // back. Nothing done: no button. Away while the seven kinds stand in the strip
                    Rectangle
                    {
                        id: undoFlag
                        objectName: "undoFlag"
                        visible: !!trackManager && trackManager.canUndoMarkers === true && waveDeck.mode === "roll" && waveDeck.camE === 0
                        readonly property real room: verdictTools.x + verdictTools.width - thumbRow.width - railLeft.x - planToggle.width
                                                     - 2 * (waveToggle.width + railLeft.spacing) - 3 * railLeft.spacing - undoIcon.width - undoWord.implicitWidth - Math.round(60 * trackViewRoot.ks)
                        width: undoRow.width + Math.round(40 * trackViewRoot.ks)
                        height: rail.bh
                        radius: Math.round(10 * trackViewRoot.ks)
                        color: undoIn.down ? Qt.lighter(trackViewRoot.cBtn, 1.35) : trackViewRoot.cBtn
                        Row
                        {
                            id: undoRow
                            anchors.centerIn: parent
                            spacing: Math.round(10 * trackViewRoot.ks)
                            ControlIcon { id: undoIcon; anchors.verticalCenter: parent.verticalCenter; width: Math.round(18 * trackViewRoot.ks); height: width; kind: "revert"; ink: "#D6D6DC" }
                            Text { id: undoWord; anchors.verticalCenter: parent.verticalCenter; text: qsTr("UNDO"); color: "#D6D6DC"; font.bold: true; font.pixelSize: trackViewRoot.fs(14); font.letterSpacing: trackViewRoot.fs(14) * trackViewRoot.air }
                            Text
                            {
                                objectName: "undoFlagText"
                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.max(0, Math.min(implicitWidth, undoFlag.room)); elide: Text.ElideRight
                                text: trackManager && trackManager.flagUndoText !== undefined ? trackManager.flagUndoText : ""
                                color: trackViewRoot.cMute; font.bold: true; font.pixelSize: trackViewRoot.fs(14)
                            }
                        }
                        TouchInput { id: undoIn; enabled: rail.live; onReleasedAt: (x, y, inside) => { if (inside) waveDeck.undo() } }
                    }
                }

                // a warning that stands all night sits here, where it covers nothing
                Row
                {
                    // R445_DROP_HIT: right of PLAN / UNDO (it lay over them,
                    // centred), centred only when the rail has no buttons
                    readonly property real leftEdge: railLeft.visible ? railLeft.x + railLeft.width + Math.round(16 * trackViewRoot.ks) : 0
                    readonly property real room: railLeft.visible ? (controlCard.shown ? trackViewRoot.rigW : verdictTools.x) - Math.round(16 * trackViewRoot.ks) - leftEdge
                                                                  : rail.width - Math.round(760 * trackViewRoot.ks)
                    x: railLeft.visible ? leftEdge : (rail.width - width) / 2
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 10
                    visible: trackManager && trackManager.roleMode && !trackViewRoot.setupOpen
                             && !waveDeck.rowOpen && !waveDeck.stripTaken && verdictTools.blaming === 0 && warnText.text.length > 0
                    width: Math.max(0, Math.min(implicitWidth, room))
                    ControlIcon { anchors.verticalCenter: parent.verticalCenter; width: 18; height: 18; kind: trackEngine && trackEngine.lastTrack > 0 ? "moon" : "warn"; ink: "#E3B44F" }   // R458_LAST_BTN
                    Text
                    {
                        id: warnText
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, Math.min(implicitWidth, parent.room - 28))
                        elide: Text.ElideRight
                        color: "#E3B44F"
                        font.pixelSize: trackViewRoot.fs(13)
                        text:
                        {
                            var parts = []
                            var lt = trackEngine ? trackEngine.lastTrack : 0     // R458_LAST_BTN
                            if (lt === 1 || lt === 2)
                                parts.push(qsTr("LAST TRACK: warm white grows over the track (lasers out, strobes steady at the outro), full at its end or when the fader goes down, 5 min, then dark - tap LAST TRACK again to undo"))   // R479_LAST_WHITE_HINT
                            else if (lt >= 3)
                                parts.push(qsTr("LAST TRACK: the white light goes dark by itself after 5 min - SHOW OFF ends it now"))
                            if (trackManager && trackManager.linkStale)
                                parts.push(trackViewRoot.trackApp ? qsTr("CDJ link stale - holding the last look")
                                                                  : qsTr("BLT link stale - holding the last look"))
                            if (trackEngine)
                                for (var i = 0; i < trackEngine.warnings.length; i++)
                                    parts.push(trackEngine.warnings[i])
                            return parts.join("   ·   ")
                        }
                    }
                }

                // ---- the verdict: two thumbs in a corner that never moves. A
                //      long press aims the thumb at one group on stage.
                Item
                {
                    id: verdictTools
                    anchors.right: parent.right
                    anchors.rightMargin: Math.round(10 * trackViewRoot.ks)
                    anchors.verticalCenter: parent.verticalCenter
                    visible: trackManager && trackEngine && trackManager.beatCount > 0 && !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
                    property int blaming: 0
                    onBlamingChanged: if (blaming !== 0 && waveDeck.rowOpen) waveDeck.leave()      // the list wants the whole strip
                    property var stageRows: []
                    width: blaming === 0 ? thumbRow.width : blameRow.width
                    height: rail.bh

                    Row
                    {
                        id: thumbRow
                        spacing: Math.round(8 * trackViewRoot.ks)
                        visible: verdictTools.blaming === 0
                        Btn
                        {
                            id: recentSavedButton
                            objectName: "recentSavedMenu"
                            width: Math.round(110 * trackViewRoot.ks); height: rail.bh
                            text: "SAVED"; icon: "savedLooks"; fontPx: trackViewRoot.fs(12)
                            active: trackViewRoot.savedRecentOpen; tone: trackViewRoot.cBlue
                            touchInputEnabled: rail.live
                            onTapped: trackViewRoot.savedRecentOpen = !trackViewRoot.savedRecentOpen
                        }
                        Repeater
                        {
                            model: [ 1, -1 ]
                            Rectangle
                            {
                                id: thumb
                                objectName: "rating:" + modelData
                                width: Math.round(72 * trackViewRoot.ks)
                                height: rail.bh
                                radius: Math.round(10 * trackViewRoot.ks)
                                property bool lit: false
                                color: lit ? (modelData > 0 ? "#3E7E4E" : "#8E3A3A") : (modelData > 0 ? "#18241B" : "#271818")
                                Text
                                {
                                    anchors.centerIn: parent
                                    visible: modelData > 0 && trackViewRoot.savedSaveFeedback
                                    text: qsTr("SAVED")
                                    font.pixelSize: trackViewRoot.fs(12); font.bold: true
                                    color: "#B4E6C0"
                                }
                                Canvas
                                {
                                    anchors.centerIn: parent
                                    visible: !(modelData > 0 && trackViewRoot.savedSaveFeedback)
                                    width: 26; height: 26
                                    rotation: modelData > 0 ? 0 : 180
                                    onPaint:
                                    {
                                        var c = getContext("2d"); c.reset()
                                        c.fillStyle = modelData > 0 ? "#9FD8AF" : "#E8A0A0"
                                        c.fillRect(3, 12, 8, 12)
                                        c.beginPath(); c.moveTo(12, 24); c.lineTo(12, 13); c.lineTo(16, 3)
                                        c.quadraticCurveTo(19, 1, 19, 5); c.lineTo(17, 11); c.lineTo(23, 11)
                                        c.quadraticCurveTo(25, 11, 24, 14); c.lineTo(22, 22)
                                        c.quadraticCurveTo(21, 24, 19, 24); c.closePath(); c.fill()
                                    }
                                }
                                TouchInput
                                {
                                    property bool wasHeld: false
                                    holdEnabled: true
                                    enabled: rail.live
                                    // the instant the finger lands is the moment judged
                                    onPressedAt: (x, y) => { wasHeld = false; if (trackEngine) trackEngine.markVerdictPoint() }
                                    onHeld:
                                    {
                                        if (trackEngine === null) return
                                        var rows = trackEngine.onStage()
                                        if (rows.length === 0) return       // nothing to aim at: a plain vote on release
                                        wasHeld = true
                                        verdictTools.stageRows = rows
                                        verdictTools.blaming = modelData
                                        blameTimeout.restart()
                                    }
                                    onReleasedAt: (x, y, inside) =>
                                    {
                                        if (wasHeld) { wasHeld = false; return }
                                        if (!inside) return
                                        // R511_UI_SAVED_STALE: savedFeedback keeps the LAST save's "SAVED" - a thumb up
                                        // that saved nothing (rate() returns early between tracks) said SAVED again.
                                        // SAVED only when the newest saved look really is newer after this tap
                                        var newestAt = function() { var r = trackEngine ? trackEngine.savedLooks : []; return r.length > 0 ? (Number(r[0].savedAt) || 0) : 0 }
                                        var savedBefore = modelData > 0 ? newestAt() : 0
                                        if (trackEngine) trackEngine.rate(modelData)
                                        if (modelData > 0) trackViewRoot.savedSaveFeedback = !!trackEngine && trackEngine.savedFeedback === "SAVED" && newestAt() > savedBefore
                                        thumb.lit = true
                                        thumbFlash.restart()
                                    }
                                }
                                Timer { id: thumbFlash; interval: modelData > 0 ? 1500 : 220; onTriggered: { thumb.lit = false; if (modelData > 0) trackViewRoot.savedSaveFeedback = false } }
                            }
                        }
                    }

                    // the list a long press opens: one tile per group on stage
                    Row
                    {
                        id: blameRow
                        parent: controlCard.shown ? blameOver : verdictTools        // TRACK_APP_CONTROL2_R713
                        anchors.right: parent.right
                        spacing: Math.round(6 * trackViewRoot.ks)
                        visible: verdictTools.blaming !== 0
                        property int cells: Math.max(1, verdictTools.stageRows.length)
                        // TRACK_APP_FIX_R701: 150 grows with the type (ANIMATION LASER ran out of its tile at 2560)
                        property real cellW: Math.max(64, Math.min(Math.max(150, Math.round(150 * trackViewRoot.ks)), (rail.width - 90 - cells * spacing) / cells))
                        Repeater
                        {
                            model: verdictTools.stageRows
                            Btn
                            {
                                width: blameRow.cellW
                                height: rail.bh
                                fontPx: trackViewRoot.fs(12)
                                text: modelData ? modelData.group : ""
                                active: true
                                tone: verdictTools.blaming > 0 ? "#4FA36B" : "#B05050"
                                onTapped:
                                {
                                    if (trackEngine) trackEngine.rateGroup(verdictTools.blaming, modelData.group)
                                    verdictTools.blaming = 0
                                    blameTimeout.stop()
                                }
                            }
                        }
                        Btn
                        {
                            width: rail.bh; height: rail.bh
                            text: "×"
                            fontPx: trackViewRoot.fs(18)
                            onTapped: { verdictTools.blaming = 0; blameTimeout.stop() }
                        }
                    }
                    // a list left open in the dark is a trap for the next finger
                    Timer { id: blameTimeout; interval: 6000; onTriggered: verdictTools.blaming = 0 }
                }
            }
        }

        // ============ 3 · THE DECK: rig · look · live - seven rows, one grid ============
        Item
        {
            id: deck
            Layout.fillWidth: true
            Layout.preferredHeight: trackViewRoot.deckH
            visible: trackManager && trackEngine && trackManager.roleMode
            // the seven rows, the same in all three cards: where row i (0 .. 6) starts, and how high n rows are with their gaps
            function rowY(i) { return trackViewRoot.cardPad + i * (trackViewRoot.rowH + trackViewRoot.g) }
            function rowsH(n) { return n * trackViewRoot.rowH + (n - 1) * trackViewRoot.g }

            // >>> R707 RIG CARD ------------------------------------------------------------------------------------------
            // ---- RIG: MASTER, the next section and whose its lamps are, and the lamps ----
            Card
            {
                id: rigCard
                x: 0; y: 0
                width: trackViewRoot.rigW
                height: parent.height
                // SETUP covers this card: nothing under it may take a finger
                enabled: !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
                opacity: trackViewRoot.setupOpen ? 0 : 1

                readonly property real inX: trackViewRoot.cardPad
                readonly property real inW: width - 2 * inX
                // once here, not per row: groups() rebuilds the table, trims()
                // and cast() are not cheap either (runde 142, 204)
                property var allTrims: trackEngine ? trackEngine.trims : ({})
                property var litNow: trackEngine ? trackEngine.cast : []
                // R472_RIG_ROWS: the rows by count - a group switched on or off (the list changes)
                // does not rebuild them, so a held pad and a drag in progress live on
                readonly property var groupRows: trackEngine ? trackEngine.groups : []
                // MASTER DIMMER has row 0, the next section row 1, five groups rows 2 to 6 - a bigger rig shares those five rows'
                // height, closer together
                readonly property int rows: castRep.count
                readonly property real rowGap: rows > 5 ? Math.max(3, Math.round(trackViewRoot.g / 2)) : trackViewRoot.g
                readonly property real rowH: rows > 5 ? (deck.rowsH(5) - (rows - 1) * rowGap) / rows : trackViewRoot.rowH

                // R469_RIG_COLOUR: on stage = the fader in the room's colour (no "on stage" words)
                readonly property string roomColour: trackEngine ? trackEngine.currentColour : ""
                readonly property color stageFill: roomColour !== "" ? trackViewRoot.swatch(roomColour) : "#3D86C4"
                readonly property color stageInk: trackViewRoot.lum(stageFill) > 0.5 ? "#0E1014" : "#FFFFFF"
                readonly property color stageGrip: roomColour === "white" ? trackViewRoot.cMute : trackViewRoot.blend(stageFill, Qt.color("#FFFFFF"), 0.62)

                // ---- the next section (R432_RIG_NEXT) ----
                // ahead: the engine has a plan for it, and a tap on a name changes that
                readonly property string planName: trackEngine && trackEngine.planSection ? trackEngine.planSection.toUpperCase() : ""
                readonly property bool ahead: !!trackEngine && trackEngine.dropMode > 0 && planName !== ""
                readonly property var plan: ahead ? trackEngine.dropSet : []
                // whose the choice is: the next section's, or the one that runs on his set (TRACK_APP_PICKBACK_R705)
                readonly property bool pickBack: trackViewRoot.nextHis !== "" || trackViewRoot.nowHis !== ""
                // TRACK_APP_HANDBACK_R709: the next section is his (with no lamp left in it the engine has it) - and the one that plays too
                readonly property bool nextPick: trackViewRoot.nextHis !== "" && !nonePicked
                readonly property bool bothPick: nextPick && trackViewRoot.nowHis !== ""
                // R471_PICK_FAILSAFE: he took every lamp out - the engine chooses
                readonly property bool nonePicked:
                {
                    if (trackViewRoot.nextHis === "") return false
                    for (var i = 0; i < groupRows.length; i++)
                        if (groupRows[i].enabled && plan.indexOf(groupRows[i].key) >= 0) return false
                    return true
                }
                // its flag: the nearest ahead, the engine's boundary - no other kind's (a change the engine puts elsewhere: no
                // distance then). No plan yet, or none while SECTION is pressed: the flag the top bar names
                function planFlag(beat)
                {
                    var mk = trackManager.markers, cur = Math.max(1, beat), best = null
                    for (var i = 0; i < mk.length; i++)
                        if (mk[i].beat > cur && (best === null || mk[i].beat < best.beat)) best = mk[i]
                    return best !== null && best.type === trackEngine.planSection ? best : null
                }
                readonly property var nextFlag: !trackManager || trackViewRoot.beatCount < 1 ? null : ahead ? planFlag(trackViewRoot.currentBeat) : trackViewRoot.nextMarker()
                readonly property int planAt: nextFlag !== null ? nextFlag.beat : -1
                readonly property string nextKind: ahead ? trackEngine.planSection : nextFlag !== null ? nextFlag.type : ""
                readonly property string howFar: planAt > 0 ? qsTr("in %1").arg(trackViewRoot.howLong(planAt - trackViewRoot.currentBeat)) : ""
                readonly property bool noFlags: !trackManager || trackViewRoot.beatCount < 1 || trackManager.markers.length === 0
                readonly property string whose: !ahead ? ""
                    : trackViewRoot.nextHis === "" ? trackViewRoot.guessWords
                    : trackViewRoot.nextHis === "mem" ? qsTr("as last time")
                    : trackViewRoot.nextHis === "saved" ? qsTr("saved look") : qsTr("your lamps, once")
                Column
                {
                    visible: rigCard.rows > 0                 // no rig loaded: MASTER alone
                    x: rigCard.inX + 2
                    width: pickBackBtn.x - x - trackViewRoot.cg
                    y: deck.rowY(1) + (trackViewRoot.rowH - height) / 2
                    spacing: -Math.round(4 * trackViewRoot.ks)
                    TileText
                    {
                        objectName: "rigPlanTitle"
                        room: parent.width; horizontalAlignment: Text.AlignLeft
                        text: rigCard.nextKind !== "" ? qsTr("NEXT %1").arg(rigCard.nextKind.toUpperCase())
                              : rigCard.noFlags ? qsTr("NEXT SECTION") : qsTr("NO NEXT SECTION")
                        color: rigCard.nextKind !== "" ? trackViewRoot.markerInk(rigCard.nextKind) : trackViewRoot.cMute
                        font.bold: true
                        px: trackViewRoot.ts(20); air: 0.04
                    }
                    TileText
                    {
                        objectName: "rigPlanHint"
                        room: parent.width; horizontalAlignment: Text.AlignLeft
                        text: rigCard.nonePicked ? (rigCard.howFar !== "" ? rigCard.howFar + " \u00B7 " + qsTr("the engine picks") : qsTr("none picked - the engine picks"))
                              : rigCard.nextKind !== "" ? (rigCard.howFar !== "" && rigCard.whose !== "" ? rigCard.howFar + " \u00B7 " + rigCard.whose : rigCard.howFar + rigCard.whose)
                              : trackViewRoot.beatCount < 1 ? qsTr("lamps show when a track plays")
                              : rigCard.noFlags ? qsTr("not known yet") : qsTr("the last one plays")
                        color: trackViewRoot.cSoft
                        font.bold: false
                        px: trackViewRoot.ts(14); air: 0
                    }
                }
                // ENGINE PICKS over the switches and the faders. Green: it does. Gold: the next section is his; dark with gold
                // words: the one that plays is; gold with THIS + NEXT: both are, and one tap gives both back (TRACK_APP_HANDBACK_R709).
                // All taken out: the engine does, and a tap brings its lamps back
                AutoTile
                {
                    id: pickBackBtn
                    objectName: "enginePicks"
                    visible: rigCard.rows > 0 && (rigCard.pickBack || rigCard.nextKind !== "")
                    x: rigCard.inX + rigCard.inW - width; y: deck.rowY(1)
                    width: trackViewRoot.swW + trackViewRoot.trimW + trackViewRoot.cg; height: trackViewRoot.rowH
                    active: !rigCard.pickBack || (rigCard.nonePicked && trackViewRoot.nowHis === "")
                    soft: !rigCard.nextPick
                    engineWord: qsTr("ENGINE PICKS"); backWord: qsTr("ENGINE PICKS")
                    handWord: rigCard.bothPick ? qsTr("THIS + NEXT: YOURS")
                              : !rigCard.nextPick ? qsTr("THIS %1: YOURS").arg(trackViewRoot.nowHis.toUpperCase())
                              : trackViewRoot.nextHis === "mem" ? qsTr("AS LAST TIME") : trackViewRoot.nextHis === "saved" ? qsTr("SAVED LOOK") : qsTr("YOU PICKED")
                    onTapped: if (rigCard.pickBack) trackViewRoot.enginePicks()
                }

                // "you added it", "you took it out": against the engine's own lamps for this section, as they stood before his
                // first tap. Where the page never saw them (last time's, one he planned further ahead, the page opened after
                // his tap) it says nothing
                property var own: null                        // { kind, at, set }
                function ownRead()
                {
                    var by = trackEngine && trackManager && trackEngine.dropMode > 0 ? trackEngine.planBy : ""
                    if (by !== "engine" && own === null) return
                    var f = by === "" ? null : planFlag(trackManager.currentBeat), at = f !== null ? f.beat : -1      // both read here: the page's own may be a signal behind
                    if (by === "engine") own = { kind: trackEngine.planSection, at: at, set: trackEngine.dropSet.slice() }
                    else if (by === "" || by === "mem" || own.kind !== trackEngine.planSection) own = null
                    else ownAt(at)
                }
                // its flag moved: up to 8 beats is he who drags it, and his pick goes along, as in the engine. More is a jump, to
                // another section: its lamps come with the engine's next word
                function ownAt(at)
                {
                    if (own === null || at < 1 || at === own.at) return
                    if (own.at < 1 || Math.abs(at - own.at) <= 8) own = { kind: own.kind, at: at, set: own.set }
                    else if (trackEngine.planBy !== "engine") own = null
                }
                onPlanAtChanged: ownAt(planAt)
                Component.onCompleted: ownRead()
                Connections { target: trackEngine; function onDropSetChanged() { rigCard.ownRead() } }

                // runde 389 (Tobias 10-07: "rykke Master-dimmeren oeverst i RIG i hele
                // laengden"): the ceiling of the whole rig, over the groups it scales
                Fader
                {
                    objectName: "master"
                    inputName: "masterDrag"
                    x: rigCard.inX; y: deck.rowY(0); width: rigCard.inW; height: trackViewRoot.rowH
                    name: qsTr("MASTER DIMMER")
                    nameInk: "#041524"
                    level: trackEngine ? trackEngine.master : 1
                    fill: "#3F8CCB"
                    gripInk: "#CFE6FB"
                    valueOnFill: "#041524"
                    // a tap sets MASTER where the finger lands, a drag follows it (r254)
                    onSetLevel: (v) => { if (trackEngine) trackEngine.master = v }
                }
                Repeater
                {
                    id: castRep
                    model: rigCard.groupRows.length

                    // ---- a lamp: its icon (hold = flash), its name (in or out of the next section), on / off, how bright ----
                    Item
                    {
                        id: grp
                        // the same fallback as before: a groups rebuild re-evaluates
                        // every binding with modelData gone
                        property var md: rigCard.groupRows[index] ? rigCard.groupRows[index] : ({ key: "", enabled: true, switchOnly: false, base: false })
                        property bool off: !md.enabled
                        property bool lit: !off && rigCard.litNow.indexOf(md.key) >= 0
                        property bool switchOnly: md.switchOnly === true
                        // TRACK_APP_LASERSWITCH_R712: the animation laser has two keys where the others have the switch and the fader
                        readonly property bool ani: md.ani === true
                        property real trim: rigCard.allTrims[md.key] !== undefined ? rigCard.allTrims[md.key] : 1.0
                        // R431_DROP_PICK: in the next section   // R431B_DROP_OFF
                        property bool inDrop: !off && rigCard.plan.indexOf(md.key) >= 0
                        // his first tap has been: the lamps he changed say so
                        readonly property string changed: off || trackViewRoot.nextHis !== "his" || rigCard.nonePicked || rigCard.own === null
                            || (rigCard.own.set.indexOf(md.key) >= 0) === inDrop ? "" : "<b>" + (inDrop ? qsTr("you added it") : qsTr("you took it out")) + "</b>"
                        x: rigCard.inX
                        y: deck.rowY(2) + index * (rigCard.rowH + rigCard.rowGap)
                        width: rigCard.inW
                        height: rigCard.rowH
                        readonly property real reach: rigCard.rowGap / 2       // a finger's target: half the gap over and under the row

                        // R469_GROUP_FLASH (Tobias 10-16: "ikonet ... som en knap ... med et lille flash i siden"):
                        // the group's own icon is its flash pad - hold = that group full white
                        Rectangle
                        {
                            id: grpFlash
                            objectName: "groupFlash:" + grp.md.key
                            width: trackViewRoot.padW; height: parent.height
                            radius: trackViewRoot.tileR
                            opacity: grp.off ? 0.5 : 1
                            property bool held: trackEngine && trackEngine.flashGroups ? trackEngine.flashGroups.indexOf(grp.md.key) >= 0 : false
                            color: held ? "#F2F2F6" : trackViewRoot.cBtn
                            ControlIcon
                            {
                                anchors.centerIn: parent
                                width: Math.max(24, Math.round(30 * trackViewRoot.ks)); height: width
                                pen: 1.9
                                ink: grpFlash.held ? "#101010" : grp.lit ? "#E6E6EC" : trackViewRoot.cMute
                                kind: grp.md.switchOnly ? "animation" : grp.md.strobes ? "strobe" : grp.md.lasers ? "laser"
                                      : grp.md.key.toLowerCase().indexOf("eyes") >= 0 ? "eyes" : "head"
                            }
                            ControlIcon
                            {
                                anchors.right: parent.right; anchors.bottom: parent.bottom
                                anchors.rightMargin: Math.round(3 * trackViewRoot.ks); anchors.bottomMargin: Math.round(3 * trackViewRoot.ks)
                                width: Math.max(11, Math.round(15 * trackViewRoot.ks)); height: width
                                kind: "bolt"
                                ink: grpFlash.held ? "#101010" : trackViewRoot.cMute
                            }
                            TouchInput
                            {
                                id: padIn
                                anchors.topMargin: -grp.reach; anchors.bottomMargin: -grp.reach
                                enabled: !grp.off
                                onPressedAt: (x, y) => { if (trackEngine) trackEngine.flashGroup(grp.md.key, true) }
                                onReleasedAt: (x, y, inside) => { if (trackEngine) trackEngine.flashGroup(grp.md.key, false) }
                                onCanceled: { if (trackEngine) trackEngine.flashGroup(grp.md.key, false) }
                                // the page gone with the finger still down: no release ever comes
                                Component.onDestruction: if (down && trackEngine) trackEngine.flashGroup(grp.md.key, false)
                            }
                            // "still held" every second - a hold nobody says that for lets go in 3 s
                            Timer
                            {
                                interval: 1000; repeat: true
                                running: padIn.down && grpFlash.held
                                onTriggered: if (trackEngine) trackEngine.flashGroup(grp.md.key, true)
                            }
                        }
                        // R431_RIG_NAMES (Tobias 10-11: B3): a tap on the name = in or out of the next section - only while there
                        // is one. Its mark is the tile's own (TRACK_APP_TIDY_R707)
                        LampName
                        {
                            objectName: "groupName:" + grp.md.key
                            x: trackViewRoot.padW + trackViewRoot.cg
                            width: grpSwitchCell.x - trackViewRoot.cg - x
                            height: parent.height
                            opacity: grp.off ? 0.5 : 1
                            name: grp.md.key
                            note: grp.ani ? (grp.off ? qsTr("off") : grp.changed !== "" ? grp.changed : grp.md.engine ? "" : qsTr("control only"))
                                  : grp.off ? qsTr("off tonight") : grp.md.base ? qsTr("base") + (grp.changed !== "" ? " \u00B7 " + grp.changed : "") : grp.changed
                            lit: grp.lit
                            next: grp.inDrop
                            his: trackViewRoot.nextHis !== "" && !rigCard.nonePicked && !grp.off
                            flat: !rigCard.ahead
                            tone: trackViewRoot.markerColor(rigCard.nextKind)
                            touchInputEnabled: rigCard.ahead && !grp.off
                            Component.onCompleted: { input.anchors.topMargin = Qt.binding(() => -grp.reach); input.anchors.bottomMargin = Qt.binding(() => -grp.reach) }
                            onTapped: if (trackEngine) trackEngine.toggleDropGroup(grp.md.key)
                        }
                        Item
                        {
                            id: grpSwitchCell
                            visible: !grp.ani
                            x: grp.width - trackViewRoot.trimW - trackViewRoot.cg - width
                            width: trackViewRoot.swW
                            height: parent.height

                            // R431_BASE_SWITCH (Tobias 10-11: "muligt at slukke for basen
                            // med toggle"): the base has the toggle the others have
                            // A TOGGLE (runde 139): in or out of tonight's show
                            Rectangle
                            {
                                objectName: "groupSwitch:" + grp.md.key
                                anchors.centerIn: parent
                                width: Math.max(38, Math.round(50 * trackViewRoot.ks))
                                height: Math.max(22, Math.round(28 * trackViewRoot.ks))
                                radius: height / 2
                                color: grp.off ? "#2C2C33" : "#24402B"
                                Behavior on color { ColorAnimation { duration: 120 } }
                                Rectangle
                                {
                                    width: parent.height - 6; height: width; radius: width / 2
                                    y: 3
                                    x: grp.off ? 3 : parent.width - width - 3
                                    color: grp.off ? "#8E8E98" : trackViewRoot.cGreen
                                    Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
                                }
                            }
                            // a finger target bigger than the pill it draws (runde 390, 392): from the end of the name to the
                            // fader's edge, the row's height and half the gap
                            TouchInput
                            {
                                anchors.leftMargin: -trackViewRoot.cg; anchors.rightMargin: -trackViewRoot.cg
                                anchors.topMargin: -grp.reach; anchors.bottomMargin: -grp.reach
                                onReleasedAt: (x, y, inside) => { if (inside && trackEngine) trackEngine.setGroupEnabled(grp.md.key, grp.off) }
                            }
                        }

                        // the trim - or, for a group whose dimmer is a switch, the
                        // switch itself: a fader with two positions is a lie
                        // (a low row's fader takes the gap over and under it too: its own area ends where it is cut)
                        TouchInput
                        {
                            anchors.fill: grpTrimCell
                            anchors.topMargin: -grp.reach; anchors.bottomMargin: -grp.reach
                            enabled: rigCard.rows > 5 && grpTrimCell.visible && !grp.off
                            onPressedAt: (x, y) => grpTrimCell.setLevel(grpTrimCell.at(x))
                            onMovedTo: (x, y) => grpTrimCell.setLevel(grpTrimCell.at(x))
                        }
                        Fader
                        {
                            id: grpTrimCell
                            // a switch-only group: the names belong to its ON/OFF box
                            objectName: grp.switchOnly ? "" : "groupTrim:" + grp.md.key
                            inputName: grp.switchOnly ? "" : "groupTrim:" + grp.md.key + "Drag"
                            visible: !grp.switchOnly
                            x: grp.width - width
                            width: trackViewRoot.trimW
                            height: grp.height
                            level: grp.off ? 0 : grp.trim
                            midiLevel: grp.trim       // TRACK_APP_MIDIMARK_R705
                            valueText: Math.round(grp.trim * 100) + "%"
                            fill: grp.lit ? rigCard.stageFill : trackViewRoot.cUnlit      // R469_RIG_COLOUR
                            gripInk: grp.lit ? rigCard.stageGrip : "#B0B0B8"
                            valueOnFill: grp.lit ? rigCard.stageInk : "#F2F6FA"
                            enabled: !grp.off
                            opacity: grp.off ? 0.45 : 1
                            onSetLevel: (v) =>
                            {
                                if (v > 0.97) v = 1
                                if (v < 0.03) v = 0
                                // whole percent (runde 221)
                                v = Math.round(v * 100) / 100
                                if (trackEngine) trackEngine.setGroupTrim(grp.md.key, v)
                            }
                        }
                        // ON / OFF in the faders' column: a full fader or an empty one, and no grip
                        Rectangle
                        {
                            objectName: grp.switchOnly && !grp.ani ? "groupTrim:" + grp.md.key : ""
                            visible: grp.switchOnly && !grp.ani
                            x: grp.width - width
                            width: trackViewRoot.trimW
                            height: grp.height
                            radius: trackViewRoot.tileR
                            color: trackViewRoot.cWell      // R403_NO_LINES
                            opacity: grp.off ? 0.45 : 1
                            Rectangle
                            {
                                visible: !grp.off
                                anchors.fill: parent; anchors.margins: 3
                                radius: Math.max(3, parent.radius - 3)
                                color: grp.lit ? rigCard.stageFill : trackViewRoot.cUnlit   // R469_RIG_COLOUR
                            }
                            Text
                            {
                                anchors.right: parent.right; anchors.rightMargin: Math.round(18 * trackViewRoot.ks)
                                anchors.verticalCenter: parent.verticalCenter
                                text: grp.off ? qsTr("OFF") : qsTr("ON")
                                color: grp.lit ? rigCard.stageInk : "#F2F6FA"
                                font.bold: true
                                font.pixelSize: trackViewRoot.ts(17)
                            }
                            // R431_BASE_SWITCH: the base too
                            TouchInput
                            {
                                anchors.topMargin: -grp.reach; anchors.bottomMargin: -grp.reach
                                enabled: grp.switchOnly
                                onReleasedAt: (x, y, inside) => { if (inside && trackEngine) trackEngine.setGroupEnabled(grp.md.key, grp.off) }
                            }
                        }
                        // TRACK_APP_LASERSWITCH_R712 (Tobias 12-25: "en motor off og en control off"): ENGINE = the engine may choose
                        // it, CONTROL = he may play it by hand. Green = on; both are off when the program is opened
                        Repeater
                        {
                            model: grp.ani ? [ "laserEngine", "laserControl" ] : []
                            Rectangle
                            {
                                id: laserKey
                                objectName: modelData
                                readonly property bool on: index === 0 ? grp.md.engine === true : grp.md.control === true
                                readonly property color base: on ? "#24402B" : trackViewRoot.cBtn
                                x: grpSwitchCell.x + index * (width + trackViewRoot.cg)
                                width: Math.floor((grp.width - grpSwitchCell.x - trackViewRoot.cg) / 2)
                                height: grp.height
                                radius: trackViewRoot.tileR
                                color: laserKeyIn.down ? Qt.lighter(base, 1.3) : base
                                scale: laserKeyIn.down ? 0.97 : 1.0
                                Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }
                                Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                                TileText
                                {
                                    anchors.centerIn: parent
                                    room: laserKey.width - 6
                                    text: index === 0 ? qsTr("ENGINE") : qsTr("CONTROL")
                                    color: laserKey.on ? trackViewRoot.cGreen : "#8E8E98"
                                    px: trackViewRoot.ts(14)
                                }
                                MidiMark { ink: laserKey.on ? trackViewRoot.cGreen : "#9DBAD6" }
                                // the row's height and half the gaps, as the switches
                                TouchInput
                                {
                                    id: laserKeyIn
                                    anchors.leftMargin: -trackViewRoot.cg / 2; anchors.rightMargin: -trackViewRoot.cg / 2
                                    anchors.topMargin: -grp.reach; anchors.bottomMargin: -grp.reach
                                    onReleasedAt: (x, y, inside) =>
                                    {
                                        if (!inside || !trackEngine) return
                                        if (index === 0) trackEngine.setAniEngine(!trackEngine.aniEngineOn)
                                        else trackEngine.setAniControl(!trackEngine.aniControlOn)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // <<< R707 RIG CARD ------------------------------------------------------------------------------------------

            // >>> R707 LOOK CARD -----------------------------------------------------------------------------------------
            // ---- LOOK: ALL AUTO and ENERGY on top, then how the room looks; the haze machine last (runde 389) ----
            Card
            {
                id: lookCard
                x: trackViewRoot.rigW + trackViewRoot.gapB
                y: 0
                width: parent.width - trackViewRoot.rigW - trackViewRoot.liveW - 2 * trackViewRoot.gapB
                height: parent.height
                enabled: !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
                opacity: trackViewRoot.setupOpen ? 0 : 1
                visible: !controlCard.shown             // TRACK_APP_CONTROL_R711

                readonly property real inX: trackViewRoot.cardPad
                readonly property real inW: width - 2 * inX
                readonly property real labW: trackViewRoot.labW
                readonly property real autoW: trackViewRoot.autoW
                readonly property real cg: trackViewRoot.cg                          // between the columns, and the tiles of a row
                readonly property real autoX: inX + labW + cg
                readonly property real cX: autoX + autoW + cg                        // the content column
                readonly property real cW: width - inX - cX
                function cell(n) { return (cW - (n - 1) * cg) / n }                  // one of n tiles side by side
                function cellX(i, n) { return cX + i * (cell(n) + cg) }

                // ALL AUTO (runde 396, Tobias 10-07: "til hurtigt at toggle alle auto knapperne paa hvis de ikke er det").
                // TRACK_APP_TIDY_R707: always there, over the labels and the AUTO column - the whole row where there is no SOLO;
                // it says what is by hand
                AutoTile
                {
                    objectName: "allAuto"
                    visible: !controlCard.waits         // TRACK_APP_CONTROL_R711: WAIT FOR has the row
                    x: lookCard.inX; y: deck.rowY(0); height: trackViewRoot.rowH
                    width: trackViewRoot.soloHas !== "" ? lookCard.labW + lookCard.cg + lookCard.autoW : lookCard.inW
                    all: true
                    active: trackViewRoot.allAutoOn
                    engineWord: qsTr("ALL AUTO"); backWord: qsTr("ALL AUTO"); handWord: trackViewRoot.byHandWords
                    onTapped: trackViewRoot.allAuto()
                }

                // TRACK_APP_SOLO_R707: the rest of row 0. The tile that runs is gold and says until when; a tap on it ends it, a tap
                // on another one adds that (TRACK_APP_SOLO_R712). No track, SHOW OFF or the lamps switched off on RIG: dimmed
                Item
                {
                    id: soloRow
                    objectName: "soloRow"
                    readonly property var types: trackViewRoot.soloHas === "" ? [] : trackViewRoot.soloHas.split("|")
                    readonly property real tileW: types.length < 1 ? 0 : (width - lookCard.cell(7) - types.length * lookCard.cg) / types.length
                    readonly property string until: trackEngine && trackEngine.soloUntil ? trackEngine.soloUntil : ""
                    visible: types.length > 0 && !controlCard.waits
                    x: lookCard.cX; y: deck.rowY(0); width: lookCard.cW; height: trackViewRoot.rowH
                    RowLabel
                    {
                        objectName: "soloLabel"
                        width: lookCard.cell(7) - Math.round(12 * trackViewRoot.ks); height: parent.height
                        horizontalAlignment: Text.AlignRight
                        text: "SOLO"
                        color: trackViewRoot.soloNow !== "" ? trackViewRoot.cGold : trackViewRoot.cMute
                    }
                    Repeater
                    {
                        model: soloRow.types
                        ChoiceTile
                        {
                            objectName: "solo:" + modelData
                            x: lookCard.cell(7) + lookCard.cg + index * (soloRow.tileW + lookCard.cg)
                            width: soloRow.tileW; height: trackViewRoot.rowH
                            text: modelData.toUpperCase()
                            tone: trackViewRoot.cGold; ink: trackViewRoot.cGoldInk
                            active: ("|" + trackViewRoot.soloNow + "|").indexOf("|" + modelData + "|") >= 0
                            // (a SECTION he holds by hand has no next one: SOLO goes on for as long as he holds it)
                            second: !active ? "" : soloRow.until !== "" ? qsTr("until %1").arg(soloRow.until.toUpperCase())
                                    : trackViewRoot.sectionHand ? qsTr("while %1").arg(trackManager.overrideState.toUpperCase()) : qsTr("until the end")
                            enabled: active || trackViewRoot.soloCan.indexOf("|" + modelData + "|") >= 0
                            onTapped: trackViewRoot.soloTap(modelData)
                        }
                    }
                }

                // row 1: ENERGY - by the hand. AUTO gives it back to the clock. On top
                // (runde 389, Tobias 10-07: "saa alle Auto-knapperne er over hinanden")
                RowLabel { x: lookCard.inX; y: deck.rowY(1); width: lookCard.labW; height: trackViewRoot.rowH; text: "ENERGY"; color: trackViewRoot.cGold }
                AutoTile
                {
                    objectName: "energyAuto"; soft: true
                    x: lookCard.autoX; y: deck.rowY(1); width: lookCard.autoW; height: trackViewRoot.rowH
                    active: trackEngine ? trackEngine.roomAuto : false
                    onTapped: if (trackEngine) trackEngine.roomAuto = true
                }
                Fader
                {
                    id: energyFader
                    objectName: "energy"
                    inputName: "energyDrag"
                    property real trim: trackManager ? Math.min(1, trackManager.energyTrim / 100) : 0.5
                    x: lookCard.cX; y: deck.rowY(1); width: lookCard.cW; height: trackViewRoot.rowH; big: true       // one row, as the others (Tobias 12-25)
                    level: trim
                    valueText: (trackManager ? Math.round(Math.min(100, trackManager.energyTrim)) : 50) + "%"
                    // TRACK_APP_TIDY_R707: toned while the clock has it, full while it is his
                    fill: controlCard.energyShows(trackViewRoot.energyHand) ? trackViewRoot.cGold : "#9A7026"
                    gripInk: trackViewRoot.energyHand ? "#FFF0C4" : "#EFCF80"
                    valueInk: "#F2D58E"
                    valueOnFill: trackViewRoot.energyHand ? "#1D1402" : "#FFF3D6"
                    // a hand on the bar takes over from the clock - also when it
                    // lands where the clock already put it
                    onPressed: if (trackEngine && trackEngine.roomAuto) trackEngine.roomAuto = false
                    onSetLevel: (v) => { if (trackManager) trackManager.energyTrim = Math.round(v * 100) }
                    // TRACK_APP_UI_R560: the clock's ENERGY - a thin line where AUTO would put it (R631), while it is his (R707).
                    // Not through the grip, when that stands there
                    // TRACK_APP_HANDBACK_R709: where the number stands there it is only its two ends, over and under it: both can be read
                    Item
                    {
                        objectName: "energyClockMark"
                        readonly property real at: 3 + (parent.width - 6) * Math.min(100, trackViewRoot.clockNow) / 100
                        readonly property Item number: energyFader.valueItem
                        readonly property real air: Math.max(4, Math.round(6 * trackViewRoot.ks))
                        readonly property bool parted: x + width + air > number.x && x - air < number.x + number.width
                        readonly property real tip: Math.max(6, Math.floor((height - number.font.pixelSize) / 2) - 3)     // the digits are 0.72 of the type's size
                        visible: trackViewRoot.trackApp && trackViewRoot.clockNow >= 0 && trackViewRoot.energyHand && trackViewRoot.beatCount > 0
                                 && Math.abs(at - 3 - (parent.width - 6) * energyFader.shown) > trackViewRoot.gripW / 2 + 1
                        x: Math.max(1, Math.min(parent.width - 3, at - 1)); width: 2; height: parent.height
                        Rectangle { width: 2; height: parent.parted ? parent.tip : parent.height; color: "#FFFFFF"; opacity: 0.6 }
                        Rectangle { visible: parent.parted; y: parent.height - height; width: 2; height: parent.tip; color: "#FFFFFF"; opacity: 0.6 }
                    }
                }

                // row 2: SECTION
                RowLabel { x: lookCard.inX; y: deck.rowY(2); width: lookCard.labW; height: trackViewRoot.rowH; text: "SECTION" }
                // AUTO, not FOLLOW, and on the LEFT (runde 140): one idea of "let the engine decide"
                AutoTile
                {
                    objectName: "followMusic"
                    enabled: !controlCard.waits; opacity: enabled ? 1 : 0.22        // TRACK_APP_CONTROL_R711: this one does not wait
                    x: lookCard.autoX; y: deck.rowY(2); width: lookCard.autoW; height: trackViewRoot.rowH
                    active: trackManager ? trackManager.overrideState === "" : true
                    onTapped: trackManager.overrideState = ""
                }
                Repeater
                {
                    model: trackViewRoot.states
                    ChoiceTile
                    {
                        objectName: "section:" + modelData
                        enabled: !controlCard.waits; opacity: enabled ? 1 : 0.22    // TRACK_APP_CONTROL_R711
                        x: lookCard.cellX(index, 4)
                        y: deck.rowY(2); width: lookCard.cell(4); height: trackViewRoot.rowH
                        text: modelData.toUpperCase()
                        tone: trackViewRoot.markerColor(modelData)
                        // pinned by hand: the full colour; playing now: toned; at rest: its colour as a bar
                        bar: true; restInk: trackViewRoot.markerInk(modelData); ink: modelData === "normal" ? "#101010" : "#FFFFFF"
                        active: trackManager ? trackManager.overrideState === modelData : false
                        engine: trackManager ? trackManager.overrideState === "" && trackViewRoot.beatCount > 0 && trackViewRoot.liveState === modelData : false
                        onTapped: trackManager.overrideState = (trackManager.overrideState === modelData) ? "" : modelData
                    }
                }

                // row 3: POSITION (runde 378) - AUTO and three held positions
                Item
                {
                    objectName: "positionsPanel"
                    anchors.fill: parent
                    visible: trackManager && trackEngine && trackManager.roleMode
                    RowLabel { x: lookCard.inX; y: deck.rowY(3); width: lookCard.labW; height: trackViewRoot.rowH; text: "POSITION"
                               visible: !trackViewRoot.trackApp }   // TRACK_APP_BARS_R552: HEADS / BARS there
                    // TRACK_APP_BARS_R552 / TRACK_APP_UI_R561: the row has three pages - HEADS (the moving heads), BARS (the laser
                    // bars) and LASER (the animation lasers). One tile: the page that shows, and a dot for each; a tap goes to the
                    // next. TRACK_APP_TIDY_R707: white = the page shown, gold = in his hand
                    Rectangle
                    {
                        objectName: "posPage"
                        visible: trackViewRoot.trackApp
                        x: lookCard.inX; y: deck.rowY(3); width: lookCard.labW; height: trackViewRoot.rowH
                        radius: trackViewRoot.tileR
                        color: posPageInput.down ? Qt.lighter(trackViewRoot.cBtn, 1.3) : trackViewRoot.cBtn
                        scale: posPageInput.down ? 0.97 : 1.0
                        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                        Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: posPageInput.down ? 60 : 150 } }
                        Column
                        {
                            anchors.centerIn: parent
                            spacing: Math.round(5 * trackViewRoot.ks)
                            TileText
                            {
                                objectName: "posPage:shown"
                                anchors.horizontalCenter: parent.horizontalCenter
                                room: lookCard.labW - Math.max(4, Math.round(8 * trackViewRoot.ks))
                                text: trackViewRoot.posPage === "bars" ? qsTr("BARS") : (trackViewRoot.posPage === "laser" ? qsTr("LASER") : qsTr("HEADS"))
                            }
                            Row
                            {
                                visible: !trackViewRoot.midiLearnOn          // LEARN's tag has the upper half
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: Math.round(6 * trackViewRoot.ks)
                                Repeater
                                {
                                    model: [ "heads", "bars", "laser" ]
                                    Rectangle
                                    {
                                        id: posDot
                                        objectName: "posDot:" + modelData
                                        readonly property bool hand: modelData === "heads" ? trackViewRoot.headsHand || trackViewRoot.beamsHand : modelData === "bars" ? trackViewRoot.barsHand : trackViewRoot.aniHand
                                        // TRACK_APP_DOTPULSE_R602 (Tobias 11-14: "Kan prikken pulsere eller blinke, hvis siden IKKE er
                                        // paa auto? ... saa man kan se at den er live naar man ikke er paa siden"): a page in his hand
                                        // that is not the one shown pulses; the one shown is steady
                                        readonly property bool pulsing: hand && trackViewRoot.posPage !== modelData
                                        property real pulse: 1.0
                                        width: Math.max(6, Math.round(8 * trackViewRoot.ks)); height: width; radius: width / 2
                                        color: hand ? trackViewRoot.cGold : (trackViewRoot.posPage === modelData ? "#F0F0F4" : "#4A4A54")
                                        opacity: pulsing ? pulse : 1.0
                                        SequentialAnimation on pulse
                                        {
                                            // TRACK_APP_FIX_R701: the dot by its name - "parent" was not there yet the first time (undefined to
                                            // bool, three times in the log at every start)
                                            running: posDot.pulsing && trackViewRoot.animate
                                            loops: Animation.Infinite
                                            NumberAnimation { to: 0.25; duration: 1200; easing.type: Easing.InOutSine }
                                            NumberAnimation { to: 1.0; duration: 1200; easing.type: Easing.InOutSine }
                                        }
                                    }
                                }
                            }
                        }
                        MidiMark { }                      // TRACK_APP_MIDIMARK_R705
                        TouchInput
                        {
                            id: posPageInput
                            onReleasedAt: (x, y, inside) => {
                                if (inside)
                                    trackViewRoot.posPage = trackViewRoot.posPage === "heads" ? "bars"
                                                            : (trackViewRoot.posPage === "bars" ? "laser" : "heads")
                            }
                        }
                    }
                    AutoTile
                    {
                        objectName: "positionAuto"
                        visible: !trackViewRoot.trackApp || trackViewRoot.posPage === "heads"   // TRACK_APP_BARS_R552
                        x: lookCard.autoX; y: deck.rowY(3); width: lookCard.autoW; height: trackViewRoot.rowH
                        active: trackEngine ? trackEngine.positionMode === "" : true
                        onTapped: trackEngine.positionMode = ""
                    }
                    Repeater
                    {
                        model: [ { key: "start", label: qsTr("START POSITION") },
                                 { key: "column", label: qsTr("CENTER COLUMN") },
                                 { key: "down", label: qsTr("STRAIGHT DOWN") } ]
                        ChoiceTile
                        {
                            objectName: "position:" + modelData.key
                            visible: !trackViewRoot.trackApp || trackViewRoot.posPage === "heads"   // TRACK_APP_BARS_R552
                            x: lookCard.cellX(index, 4)
                            y: deck.rowY(3); width: lookCard.cell(4); height: trackViewRoot.rowH
                            text: modelData.label
                            tone: trackViewRoot.cGold
                            active: trackEngine ? trackEngine.positionMode === modelData.key : false
                            // tapped again: AUTO
                            onTapped: trackEngine.positionMode = (trackEngine.positionMode === modelData.key) ? "" : modelData.key
                        }
                    }
                    ChoiceTile
                    {
                        // TRACK_APP_BEAMS_R740 (Tobias 12-30): every head on its narrowest beam, whatever runs, with AUTO as with a position of his
                        objectName: "headBeams"
                        visible: !trackViewRoot.trackApp || trackViewRoot.posPage === "heads"
                        x: lookCard.cellX(3, 4)
                        y: deck.rowY(3); width: lookCard.cell(4); height: trackViewRoot.rowH
                        text: qsTr("BEAMS")
                        tone: trackViewRoot.cGold
                        active: trackViewRoot.beamsHand
                        onTapped: trackEngine.beams = !trackEngine.beams
                    }
                }

                // TRACK_APP_BARS_R552 (Tobias 11-04, mockup B): the POSITION row's BARS page - the laser bars by
                // hand. AUTO = the engine; ON = lit, still; HOME / HOME UNDER / DOWN = where they point (held
                // until AUTO); CHASE = chases over all the bars up to 40 % ENERGY, the engine's moves above
                Item
                {
                    objectName: "barsPanel"
                    anchors.fill: parent
                    visible: trackViewRoot.trackApp && trackViewRoot.posPage === "bars"
                             && !!trackManager && !!trackEngine && trackManager.roleMode
                    AutoTile
                    {
                        objectName: "barsAuto"
                        x: lookCard.autoX; y: deck.rowY(3); width: lookCard.autoW; height: trackViewRoot.rowH
                        active: !trackViewRoot.barsHand
                        onTapped: trackEngine.barsAuto()
                    }
                    Repeater
                    {
                        model: [ { key: "on", label: qsTr("ON") },
                                 { key: "home", label: qsTr("HOME") },
                                 { key: "under", label: qsTr("HOME UNDER") },
                                 { key: "down", label: qsTr("DOWN") },
                                 { key: "chase", label: qsTr("CHASE") } ]
                        ChoiceTile
                        {
                            objectName: "bars:" + modelData.key
                            x: lookCard.cellX(index, 5)
                            y: deck.rowY(3); width: lookCard.cell(5); height: trackViewRoot.rowH
                            text: modelData.label
                            tone: trackViewRoot.cGold
                            active: !trackEngine ? false
                                    : (modelData.key === "on" ? trackEngine.barsOn
                                       : (modelData.key === "chase" ? trackEngine.barsChase
                                          : trackEngine.barsAim === modelData.key))
                            onTapped:
                            {
                                if (modelData.key === "on")
                                    trackEngine.barsOn = !trackEngine.barsOn
                                else if (modelData.key === "chase")
                                    trackEngine.barsChase = !trackEngine.barsChase
                                else          // tapped again: AUTO for the aim
                                    trackEngine.barsAim = (trackEngine.barsAim === modelData.key) ? "" : modelData.key
                            }
                        }
                    }
                }

                // TRACK_APP_UI_R561 (Tobias 11-06, "Lav 3", "skal vaere manuelt at man kan taende laseren paa et
                // program ..." and "trykke og vaelge fra en liste ... Hvis der er manuelt valgt et, og der ikke er sat
                // on skal looket ramme den naeste sektion"): the POSITION row's LASER page - the animation lasers by
                // hand. AUTO = the engine; ON = on stage in every look (his pick: under 70 % ENERGY and with the bars
                // too) until AUTO; the name = the list of the rig's laser programmes (with ON: plays now, for this
                // section; without: lights the lasers in the next section); ENGINE'S = the engine's programme again.
                Item
                {
                    objectName: "aniPanel"
                    anchors.fill: parent
                    visible: trackViewRoot.trackApp && trackViewRoot.posPage === "laser"
                             && !!trackManager && !!trackEngine && trackManager.roleMode
                    readonly property real cw: lookCard.cell(5)
                    readonly property bool may: !trackEngine || trackEngine.aniHandOn !== false      // TRACK_APP_LASERSWITCH_R712: one of RIG's two switches is on
                    AutoTile
                    {
                        objectName: "aniAuto"
                        x: lookCard.autoX; y: deck.rowY(3); width: lookCard.autoW; height: trackViewRoot.rowH
                        active: !trackViewRoot.aniHand
                        onTapped: trackEngine.aniAuto()
                    }
                    ChoiceTile
                    {
                        objectName: "ani:on"
                        x: lookCard.cX; y: deck.rowY(3); width: parent.cw; height: trackViewRoot.rowH
                        text: qsTr("ON"); tone: trackViewRoot.cGold
                        enabled: parent.may
                        active: !!trackEngine && trackEngine.aniOn
                        onTapped: trackEngine.aniOn = !trackEngine.aniOn
                    }
                    Rectangle
                    {
                        // the programme: his pick (gold) or the engine's, and whose it is - a tap opens the list
                        id: aniName
                        objectName: "ani:name"
                        readonly property bool mine: controlCard.shows(objectName, !!trackEngine && trackEngine.aniPicked)
                        readonly property bool waits: mine && trackEngine.aniQueued       // for the next section
                        readonly property color base: mine ? trackViewRoot.cGold : trackViewRoot.cBtn
                        x: lookCard.cellX(1, 5); y: deck.rowY(3)
                        width: 3 * parent.cw + 2 * lookCard.cg; height: trackViewRoot.rowH
                        enabled: parent.may; opacity: enabled ? 1 : 0.45
                        radius: trackViewRoot.tileR
                        color: aniNameInput.down ? Qt.lighter(base, 1.3) : base
                        scale: aniNameInput.down ? 0.97 : 1.0
                        Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                        Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: aniNameInput.down ? 60 : 150 } }
                        Column
                        {
                            anchors.centerIn: parent
                            TileText
                            {
                                objectName: "aniNameText"
                                anchors.horizontalCenter: parent.horizontalCenter
                                room: aniName.width - Math.round(20 * trackViewRoot.ks)
                                text: !trackEngine || trackEngine.aniProgram === "" ? qsTr("NOT ON STAGE") : trackEngine.aniProgram.toUpperCase()
                                color: aniName.mine ? trackViewRoot.cGoldInk : trackViewRoot.cInk
                            }
                            TileText
                            {
                                objectName: "aniSubText"
                                anchors.horizontalCenter: parent.horizontalCenter
                                room: aniName.width - Math.round(20 * trackViewRoot.ks)
                                text: !trackEngine ? ""
                                      : !aniName.enabled ? qsTr("switched off \u00B7 RIG")
                                      : aniName.waits ? qsTr("your pick \u00B7 next %1").arg(trackEngine.aniSection !== "" ? trackEngine.aniSection : qsTr("section"))
                                      : aniName.mine ? qsTr("your pick \u00B7 now") : trackEngine.aniEngineOn === false ? qsTr("tap for the list")
                                      : qsTr("engine's pick \u00B7 tap for the list")
                                color: aniName.mine ? "#3A2A08" : trackViewRoot.cMute
                                px: trackViewRoot.ts(12); air: 0; font.weight: Font.DemiBold
                            }
                        }
                        TouchInput { id: aniNameInput; onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.aniListOpen = true } }
                    }
                    ChoiceTile
                    {
                        // TRACK_APP_UI_R562: NEXT - the next look on the list (AUTO gives the lasers back)
                        objectName: "ani:next"
                        x: lookCard.cellX(4, 5); y: deck.rowY(3); width: parent.cw; height: trackViewRoot.rowH
                        text: qsTr("NEXT")
                        enabled: parent.may
                        onTapped: trackEngine.aniStep(1)
                    }
                }

                // rows 4-5, one block (TRACK_APP_TIDY_R707): COLOUR, and under it FADE / CHASE and SPEED. Its AUTO is two rows high:
                // his from the first tile, or FADE / CHASE, on. It gives back both
                RowLabel { x: lookCard.inX; y: deck.rowY(4); width: lookCard.labW; height: deck.rowsH(2); text: "COLOUR" }
                ColourAuto { x: lookCard.autoX; y: deck.rowY(4); width: lookCard.autoW; height: deck.rowsH(2) }        // TRACK_APP_COLOURS_R727
                Repeater
                {
                    id: palRep
                    model: trackEngine ? trackEngine.palette : []
                    ColourTile
                    {
                        key: modelData || ""
                        cells: Math.max(1, palRep.count)
                        x: lookCard.cellX(index, cells)
                        y: deck.rowY(4); width: lookCard.cell(cells); height: trackViewRoot.rowH
                    }
                }

                // FADE / CHASE (runde 370) and SPEED, on the colours' grid
                ChoiceTile
                {
                    objectName: "colourModeFade"
                    x: lookCard.cX; y: deck.rowY(5); width: lookCard.cell(7); height: trackViewRoot.rowH
                    text: qsTr("FADE"); icon: trackViewRoot.narrow ? "" : "fadeColour"
                    active: trackEngine ? trackEngine.colourMode === 1 : false
                    onTapped: trackEngine.setColourMode(trackEngine.colourMode === 1 ? 0 : 1)
                    // runde 374: how far the fade is, in the colour it goes to
                    Rectangle
                    {
                        objectName: "colourFadeBar"
                        readonly property real pad: Math.round(8 * trackViewRoot.ks)
                        visible: !!trackEngine && trackEngine.colourStyle === 1 && width >= height
                        x: pad; width: (parent.width - 2 * pad) * (trackEngine ? trackEngine.colourFadeT : 0)
                        anchors.bottom: parent.bottom; anchors.bottomMargin: Math.round(7 * trackViewRoot.ks)
                        height: Math.max(3, Math.round(5 * trackViewRoot.ks)); radius: height / 2
                        color: trackViewRoot.swatch(trackEngine ? trackEngine.colourFadeTo : "")
                    }
                }
                ChoiceTile
                {
                    objectName: "colourModeChase"
                    x: lookCard.cellX(1, 7); y: deck.rowY(5); width: lookCard.cell(7); height: trackViewRoot.rowH
                    text: qsTr("CHASE"); icon: trackViewRoot.narrow ? "" : "chaseColour"
                    active: trackEngine ? trackEngine.colourMode === 2 : false
                    onTapped: trackEngine.setColourMode(trackEngine.colourMode === 2 ? 0 : 2)
                }
                RowLabel
                {
                    // TRACK_APP_SPEED_R563 (Tobias 11-06: "aendre navnet tilbage til bare at vaere speed" - it is everything
                    // that steps: chases, the engine's figures, FADE / CHASE, the heads' sweeps; with 1/4 in the TRACK app)
                    x: lookCard.cellX(trackViewRoot.trackApp ? 2 : 3, 7)
                    y: deck.rowY(5); width: lookCard.cell(7) - 4; height: trackViewRoot.rowH
                    horizontalAlignment: Text.AlignRight
                    text: "SPEED"
                }
                // how fast the engine runs everything that steps
                Repeater
                {
                    model: trackViewRoot.trackApp ? [ { t: "¼×", v: -2, n: "speedQuarter", c: "#4FA3E3" }, { t: "½×", v: -1, n: "speed0", c: "#4FA3E3" },
                                                      { t: "1×", v: 0, n: "speed1", c: "#4FA3E3" }, { t: "2×", v: 1, n: "speed2", c: "#4FA3E3" } ]   // TRACK_APP_UI_R700: one blue - the one chosen
                                                  : [ { t: "½×", v: -1, n: "speed0", c: "#7A9ABA" }, { t: "1×", v: 0, n: "speed1", c: "#4FA3E3" },
                                                      { t: "2×", v: 1, n: "speed2", c: "#E3B44F" } ]
                    ChoiceTile
                    {
                        objectName: modelData.n
                        x: lookCard.cellX((trackViewRoot.trackApp ? 3 : 4) + index, 7)
                        y: deck.rowY(5); width: lookCard.cell(7); height: trackViewRoot.rowH
                        text: modelData.t
                        tone: modelData.v === 0 ? trackViewRoot.cPick : modelData.c; ink: modelData.v === 0 ? "#FFFFFF" : "#06182B"
                        active: trackEngine ? trackEngine.speed === modelData.v : modelData.v === 0
                        onTapped: trackEngine.speed = modelData.v
                    }
                }

                // row 6: the haze machine, a group of its own (runde 389)
                Item
                {
                    anchors.fill: parent
                    visible: trackEngine ? trackEngine.hazeAvailable : false
                    enabled: !controlCard.waits; opacity: enabled ? 1 : 0.22        // TRACK_APP_CONTROL_R711
                    // R467_HAZE_NAG: haze at 0 for 10 min after 22:00 - the label says so in
                    // gold and LATER quiets it for 30 min; the engine never touches the haze
                    readonly property int hazeNag: trackEngine ? trackEngine.hazeNag : 0
                    RowLabel
                    {
                        objectName: "hazeLabel"
                        x: lookCard.inX; y: deck.rowY(6); width: lookCard.labW; height: trackViewRoot.rowH
                        readonly property bool nag: parent.hazeNag > 0
                        text: nag ? qsTr("HAZE AT 0") + "\n" + qsTr("%1 MIN").arg(parent.hazeNag) : "HAZE"
                        color: nag ? trackViewRoot.cGold : trackViewRoot.cMute
                        // the two lines whole, whatever the column's width
                        wrapMode: Text.NoWrap
                        fontSizeMode: nag ? Text.HorizontalFit : Text.FixedSize; minimumPixelSize: 9
                        font.letterSpacing: nag ? 0 : trackViewRoot.ts(13) * 0.07
                        lineHeight: nag ? 0.85 : 1.15
                    }
                    // R484_HZ_AUTO_TILE (Tobias 10-20: "der skal oprettes en 'AUTO' knap til haze"): AUTO =
                    // haze AND fan play HAZE & FAN BY CLOCK (SETUP > ADVANCED); a hand on either takes
                    // them back, as ENERGY. LATER has this place while the nag shows
                    AutoTile
                    {
                        objectName: "hazeAuto"; soft: true
                        visible: parent.hazeNag <= 0
                        x: lookCard.autoX; y: deck.rowY(6); width: lookCard.autoW; height: trackViewRoot.rowH
                        active: trackEngine ? trackEngine.hazeAuto === true : false
                        onTapped: if (trackEngine) trackEngine.hazeAuto = true
                    }
                    AutoTile
                    {
                        objectName: "hazeLater"
                        visible: parent.hazeNag > 0
                        x: lookCard.autoX; y: deck.rowY(6); width: lookCard.autoW; height: trackViewRoot.rowH
                        active: false; arrow: false; handWord: qsTr("LATER"); backWord: qsTr("30 MIN")
                        onTapped: if (trackEngine) trackEngine.hazeLater()
                    }
                    Fader
                    {
                        objectName: "haze"
                        inputName: "hazeDrag"
                        x: lookCard.cX; y: deck.rowY(6)
                        width: lookCard.cell(2); height: trackViewRoot.rowH
                        name: qsTr("HAZE")
                        // TRACK_APP_TIDY_R707: toned while the clock has it
                        nameInk: trackViewRoot.hazeHand ? "#101012" : "#F0F0F4"
                        valueOnFill: nameInk
                        level: trackEngine ? trackEngine.haze : 0
                        fill: trackViewRoot.hazeHand ? "#85858B" : "#4C4C54"
                        gripInk: "#C8C8C8"
                        onSetLevel: (v) => { if (v < 0.03) v = 0; if (trackEngine) trackEngine.haze = v }
                        // R484_HZ_SPRING (Tobias 10-20: "faderen bliver 'elastisk' at man midlertidigt kan
                        // holde den paa en hvilken som helst vaerdi over 70% men at den automatisk ryger
                        // tilbage til 70 naar man slipper faderen"): let go (or taken away) over 70 - 70.
                        // A hand on it ends AUTO, as on ENERGY (the engine does it too)
                        id: hazeFader
                        rest: trackEngine ? trackEngine.hazeLimit / 100 : 0.7
                        onPressed: if (trackEngine && trackEngine.hazeAuto === true) trackEngine.hazeAuto = false
                        function springBack() { if (trackEngine && trackEngine.haze > hazeFader.rest + 0.001) trackEngine.haze = hazeFader.rest }
                        Component.onDestruction: if (input.down) springBack()   // R544_HZGONE_V2: torn down under the finger
                        Connections
                        {
                            target: hazeFader.input
                            function onReleasedAt(x, y, inside) { hazeFader.springBack() }
                            function onCanceled() { hazeFader.springBack() }
                        }
                    }
                    Fader
                    {
                        objectName: "fan"
                        inputName: "fanDrag"
                        x: lookCard.cellX(1, 2); y: deck.rowY(6)
                        width: lookCard.cell(2); height: trackViewRoot.rowH
                        name: qsTr("FAN")
                        nameInk: trackViewRoot.hazeHand ? "#0C141B" : "#EEF4F8"
                        valueOnFill: nameInk
                        level: trackEngine ? trackEngine.fan : 0
                        fill: trackViewRoot.hazeHand ? "#64859A" : "#3A4E5B"
                        gripInk: "#A8C4D8"
                        onSetLevel: (v) => { if (v < 0.03) v = 0; if (trackEngine) trackEngine.fan = v }
                        onPressed: if (trackEngine && trackEngine.hazeAuto === true) trackEngine.hazeAuto = false   // R484_HZ_FAN_HAND: a hand ends AUTO
                    }
                }
            }

            // <<< R707 LOOK CARD -----------------------------------------------------------------------------------------

            // >>> R707 LIVE CARD -----------------------------------------------------------------------------------------
            // ---- LIVE: one press, right now - the urgent ones lowest ----
            Card
            {
                id: liveCard
                Component.onCompleted: Qt.callLater(trackViewRoot.hookLive, liveCard)   // TRACK_APP_LIVEFREE_R576
                x: parent.width - trackViewRoot.liveW
                y: 0
                width: trackViewRoot.liveW
                height: parent.height
                // under SETUP or HELP since runde 393: nothing here may take a finger
                enabled: !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
                opacity: trackViewRoot.setupOpen ? 0 : 1
                readonly property real inX: trackViewRoot.cardPad
                readonly property real inW: width - 2 * inX
                // rows 0-1: UNDO, NEXT LOOK, HOLD, FREEZE, CALM; row 2 PUMP, row 3 STUTTER, row 4 DROP HIT, each the whole width; BLACKOUT (the
                // whole width) and the two FLASHes have a row each (TRACK_APP_PUMPOFF_R744; one and a half until then)
                readonly property real lowH: trackViewRoot.rowH
                readonly property real lowY: deck.rowY(5)
                readonly property real halfW: (inW - trackViewRoot.g) / 2
                // TRACK_APP_FREEZE_R727: HOLD, FREEZE and CALM share a row; their icons where there is room beside the longest word
                readonly property real thirdW: (inW - 2 * trackViewRoot.g) / 3
                readonly property bool thirdIcons: thirdW >= 90
                readonly property real nameW: inW - 3 * (trackViewRoot.segW + 2)      // STUTTER, before its three choices ...
                function choiceX(i) { return inX + nameW + 2 + i * (trackViewRoot.segW + 2) }      // ... 2 px apart
                // TRACK_APP_HITSTORM_R734: DROP HIT has four: THUNDER, the longest word, a little more than its share, the name a little less
                readonly property real hitNameW: Math.round(Math.min(nameW, Math.max(0.29 * inW, 72)))
                readonly property real hitSegW: (inW - hitNameW - 8) / 4.24
                readonly property real pumpNameW: Math.round(Math.min(nameW, Math.max(0.29 * inW, 72)))       // TRACK_APP_PUMPOFF_R744
                readonly property real pumpSegW: (inW - pumpNameW - 6) / 3.2
                function pumpX(i) { return inX + pumpNameW + 2 + i * (pumpSegW + 2) }
                function hitX(i) { return inX + hitNameW + 2 + i * (hitSegW + 2) }

                ChoiceTile
                {
                    objectName: "undoLook"
                    x: liveCard.inX; y: deck.rowY(0); width: liveCard.halfW; height: trackViewRoot.rowH
                    icon: "back"
                    text: qsTr("UNDO")
                    enabled: trackViewRoot.savedUndoAvailable
                    onTapped: if (trackEngine) trackEngine.undoLook()
                }
                ChoiceTile
                {
                    objectName: "nextLook"
                    x: liveCard.inX + liveCard.halfW + trackViewRoot.g; y: deck.rowY(0)
                    width: liveCard.halfW; height: trackViewRoot.rowH
                    icon: "nextLook"
                    text: trackViewRoot.trackApp ? qsTr("NEXT LOOK") : qsTr("NEXT")   // TRACK_APP_UI_R560
                    onTapped: if (trackEngine) trackEngine.next()
                }
                ChoiceTile
                {
                    objectName: "hold"
                    x: liveCard.inX; y: deck.rowY(1); width: liveCard.thirdW; height: trackViewRoot.rowH   // TRACK_APP_LIVEB_R625
                    icon: liveCard.thirdIcons ? "hold" : ""
                    text: qsTr("HOLD")
                    tone: trackViewRoot.cGold
                    active: trackEngine ? trackEngine.hold : false
                    onTapped: trackEngine.hold = !trackEngine.hold
                }
                // TRACK_APP_FREEZE_R727 (Tobias 12-27, idea E): his finger on it, and all light and every movement stand still - also
                // when the DJ stops the music for a moment; off it, and the light is back on the next beat. Never latched
                ChoiceTile
                {
                    id: freezeTile
                    objectName: "freeze"
                    x: liveCard.inX + liveCard.thirdW + trackViewRoot.g; y: deck.rowY(1); width: liveCard.thirdW; height: trackViewRoot.rowH
                    icon: liveCard.thirdIcons ? "freeze" : ""
                    text: qsTr("FREEZE")
                    tone: "#BFE3F2"; ink: "#06182B"
                    active: trackEngine ? trackEngine.freezing === true : false
                    enabled: trackEngine ? trackEngine.freezeReady === true : false
                    property bool armed: false          // this finger is the one holding it
                    function hand(down) { if (armed !== down && trackEngine) { armed = down; trackEngine.freezeHand(0, down) } }
                    Connections
                    {
                        target: freezeTile.input
                        function onPressedAt(x, y) { freezeTile.hand(true) }
                        function onReleasedAt(x, y, inside) { freezeTile.hand(false) }
                        function onCanceled() { freezeTile.hand(false) }
                    }
                    Component.onDestruction: freezeTile.hand(false)      // as FLASH (r199)
                }
                ChoiceTile
                {
                    objectName: "calm"
                    x: liveCard.inX + 2 * (liveCard.thirdW + trackViewRoot.g); y: deck.rowY(1)   // TRACK_APP_LIVEB_R625: beside HOLD
                    width: liveCard.thirdW; height: trackViewRoot.rowH
                    icon: liveCard.thirdIcons ? "calm" : ""
                    text: (trackEngine && trackEngine.calmBarsLeft > 0) ? qsTr("CALM") + " " + trackEngine.calmBarsLeft : qsTr("CALM")
                    tone: trackViewRoot.cBlue; ink: "#06182B"
                    active: trackEngine ? trackEngine.calmBarsLeft > 0 : false
                    onTapped: trackEngine.calm(trackEngine.calmBarsLeft > 0 ? 0 : 16)
                }

                // BLACKOUT: held = dark while held; slid off = latched; a tap on a
                // latched one lets it go (runde 296: a grab taken away lets go)
                Rectangle
                {
                    id: blackoutTile
                    objectName: "blackout"
                    property bool armed: false          // this press is the one holding it
                    property bool on: trackEngine ? trackEngine.blackout : false
                    // TRACK_APP_CONTROL_R712: a finger holds it, or it stands: CONTROL's landings let go of one that stands
                    function put(on, held)
                    {
                        if (!trackEngine) return
                        if (trackEngine.controlBlackout !== undefined) trackEngine.controlBlackout(on, held)
                        else trackEngine.blackout = on
                    }
                    x: liveCard.inX; y: liveCard.lowY; width: liveCard.inW; height: liveCard.lowH   // TRACK_APP_LIVEB_R625: the whole width
                    radius: trackViewRoot.tileR
                    readonly property color ink: on ? "#FFFFFF" : "#E6E6EA"
                    color: on ? "#C03434" : (boIn.down ? "#1A1A1F" : "#08080A")
                    Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }     // R402_FADE
                    scale: boIn.down ? 0.975 : 1.0                                                           // R402_PRESS
                    Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                    Row
                    {
                        anchors.centerIn: parent
                        spacing: Math.round(9 * trackViewRoot.ks)
                        ControlIcon { anchors.verticalCenter: parent.verticalCenter; width: Math.max(14, Math.round(20 * trackViewRoot.ks)); height: width
                                      kind: "blackout"; ink: blackoutTile.ink }
                        TileText { anchors.verticalCenter: parent.verticalCenter; room: blackoutTile.width / 2; text: qsTr("BLACKOUT"); px: trackViewRoot.ts(16); color: blackoutTile.ink }
                    }
                    MidiMark { ink: blackoutTile.on ? "#FFFFFF" : "#9DBAD6" }      // TRACK_APP_MIDIMARK_R705
                    TouchInput
                    {
                        id: boIn
                        onPressedAt: (x, y) =>
                        {
                            if (!trackEngine) return
                            if (trackEngine.blackout) { blackoutTile.put(false, false); blackoutTile.armed = false }
                            else { blackoutTile.put(true, true); blackoutTile.armed = true }
                        }
                        onReleasedAt: (x, y, inside) =>
                        {
                            if (!trackEngine || !blackoutTile.armed) return
                            blackoutTile.armed = false
                            // released ON the button: a momentary hold, let go; off it: latched
                            if (inside) blackoutTile.put(false, false)
                            else blackoutTile.put(true, false)
                        }
                        onCanceled:
                        {
                            if (blackoutTile.armed) blackoutTile.put(false, false)
                            blackoutTile.armed = false
                        }
                        // R544_BOGONE_V2: the page torn down with the finger still down - no release comes (as r199's FLASH)
                        Component.onDestruction: if (blackoutTile.armed) blackoutTile.put(false, false)
                    }
                }

                // TRACK_APP_PUMPOFF_R744 (Tobias 12-31: "sluk pumpen", "samme UI-koncept som STUTTER"): held = the chosen lamp types stand at
                // their level and do not pump; a quick tap locks it, the next one lets it go. HEADS, LASERS, STROBES: which - one, two or all
                Rectangle
                {
                    id: pumpTile
                    objectName: "pump"
                    property bool armed: false          // this press is the one holding it
                    property double pressedAt: 0
                    readonly property int tapMs: 250    // shorter than this = a tap, it locks
                    property bool on: trackEngine ? trackEngine.pumpOff : false
                    readonly property int who: trackEngine ? trackEngine.pumpWho : 7
                    x: liveCard.inX; y: deck.rowY(2); width: liveCard.pumpNameW; height: trackViewRoot.rowH
                    topLeftRadius: trackViewRoot.tileR; bottomLeftRadius: trackViewRoot.tileR
                    readonly property color base: on ? trackViewRoot.cGold : trackViewRoot.cBtn
                    color: puIn.down && !on ? Qt.lighter(base, 1.3) : base
                    Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }     // R402_FADE
                    scale: puIn.down ? 0.97 : 1.0
                    Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                    TileText { anchors.centerIn: parent; room: parent.width - 6; text: pumpTile.on ? qsTr("PUMP OFF") : qsTr("PUMP"); color: pumpTile.on ? "#101010" : trackViewRoot.cInk }
                    MidiMark { ink: pumpTile.on ? "#101010" : "#9DBAD6" }       // TRACK_APP_MIDIMARK_R705
                    TouchInput
                    {
                        id: puIn
                        onPressedAt: (x, y) =>
                        {
                            if (!trackEngine) return
                            if (trackEngine.pumpOff) { trackEngine.pumpOff = false; pumpTile.armed = false }
                            else { trackEngine.pumpOff = true; pumpTile.armed = true; pumpTile.pressedAt = Date.now() }
                        }
                        onReleasedAt: (x, y, inside) =>
                        {
                            if (!trackEngine || !pumpTile.armed) return
                            pumpTile.armed = false
                            // released ON the button after a hold: momentary, let go; off it: latched.
                            if (inside && Date.now() - pumpTile.pressedAt >= pumpTile.tapMs) trackEngine.pumpOff = false
                        }
                        onCanceled:
                        {
                            if (pumpTile.armed && trackEngine) trackEngine.pumpOff = false
                            pumpTile.armed = false
                        }
                        Component.onDestruction: if (pumpTile.armed && trackEngine) trackEngine.pumpOff = false
                    }
                }
                Repeater
                {
                    model: [ { b: 1, t: qsTr("HEADS") }, { b: 2, t: qsTr("LASERS") }, { b: 4, t: qsTr("STROBES") } ]
                    BarChoice
                    {
                        objectName: "pumpWho:" + modelData.b
                        x: liveCard.pumpX(index); y: deck.rowY(2); last: index === 2
                        width: liveCard.pumpSegW * (last ? 1.2 : 1)
                        text: modelData.t
                        picked: (pumpTile.who & modelData.b) !== 0
                        lit: pumpTile.on
                        onChosen: if (trackEngine) trackEngine.pumpWho = pumpTile.who ^ modelData.b
                    }
                }

                // R420_STUTTER_TILE (Tobias 10-10, mockup A: "der skal vaere mulighed
                // for at holde knappen nede ligesom blackout, hvor man slider fingeren
                // vaek og den saa holder sig selv nede"): held = dark on every 1/4,
                // 1/8 or 1/16; slid off = latched; a tap on a latched one lets it go.
                // R427_STUTTER_TAP (Tobias 10-11): a quick tap (< 250 ms) locks it too.
                // The choices beside it are the rate (it stays, also while it runs). TRACK_APP_TIDY_R707: one bar over the card's
                // whole width - only STUTTER itself is held, off it is off it, also on a rate
                Rectangle
                {
                    id: stutterTile
                    objectName: "stutter"
                    property bool armed: false          // this press is the one holding it
                    property double pressedAt: 0        // R427_STUTTER_TAP: when that finger landed
                    readonly property int tapMs: 250    // shorter than this = a tap, it locks
                    property bool on: trackEngine ? trackEngine.stutter : false
                    readonly property int rate: trackEngine ? trackEngine.stutterRate : 3
                    x: liveCard.inX; y: deck.rowY(3); width: liveCard.nameW; height: trackViewRoot.rowH
                    topLeftRadius: trackViewRoot.tileR; bottomLeftRadius: trackViewRoot.tileR
                    readonly property color base: on ? trackViewRoot.cGold : trackViewRoot.cBtn
                    color: stIn.down && !on ? Qt.lighter(base, 1.3) : base
                    Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }     // R402_FADE
                    scale: stIn.down ? 0.97 : 1.0
                    Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                    TileText { anchors.centerIn: parent; room: parent.width - 6; text: qsTr("STUTTER"); color: stutterTile.on ? "#101010" : trackViewRoot.cInk }
                    MidiMark { ink: stutterTile.on ? "#101010" : "#9DBAD6" }       // TRACK_APP_MIDIMARK_R705
                    TouchInput
                    {
                        id: stIn
                        onPressedAt: (x, y) =>
                        {
                            if (!trackEngine) return
                            if (trackEngine.stutter) { trackEngine.stutter = false; stutterTile.armed = false }
                            else { trackEngine.stutter = true; stutterTile.armed = true; stutterTile.pressedAt = Date.now() }
                        }
                        onReleasedAt: (x, y, inside) =>
                        {
                            if (!trackEngine || !stutterTile.armed) return
                            stutterTile.armed = false
                            // released ON the button after a hold: momentary, let go; off it: latched.
                            // R427_STUTTER_TAP: a quick tap on it locks it (10/10: two taps of
                            // 83-98 ms did nothing) - the next tap lets it go
                            if (inside && Date.now() - stutterTile.pressedAt >= stutterTile.tapMs) trackEngine.stutter = false
                        }
                        onCanceled:
                        {
                            if (stutterTile.armed && trackEngine) trackEngine.stutter = false
                            stutterTile.armed = false
                        }
                        Component.onDestruction: if (stutterTile.armed && trackEngine) trackEngine.stutter = false   // R544_ST_GONE
                    }
                }
                Repeater
                {
                    model: [ { r: 1, t: "1/4" }, { r: 2, t: "1/8" }, { r: 3, t: "1/16" } ]
                    BarChoice
                    {
                        objectName: "stutterRate:" + modelData.r
                        x: liveCard.choiceX(index); y: deck.rowY(3); last: index === 2
                        text: modelData.t
                        picked: stutterTile.rate === modelData.r
                        lit: stutterTile.on
                        onChosen: if (trackEngine) trackEngine.stutterRate = modelData.r
                    }
                }

                // R452_HIT_LIVE (Tobias 10-14, mockup A/B: "Drop hit skal ligge ved siden af
                // FLASH WHITE, ligesom Stutter med samme stil for valg af flash, dark etc."):
                // a tap on the tile arms the kind that stands (the last one) or takes it back; a
                // choice arms that kind. Lands once on the next drop and disarms (R445).
                Rectangle
                {
                    id: hitTile
                    objectName: "dropHit"
                    readonly property bool armed: trackEngine ? trackEngine.hitKind > 0 : false
                    readonly property int kind: trackEngine ? (trackEngine.hitKind > 0 ? trackEngine.hitKind : trackEngine.hitLast) : 1
                    readonly property string text: armed ? qsTr("HIT ARMED") : qsTr("DROP HIT")
                    readonly property color tone: "#E23B3B"
                    x: liveCard.inX; y: deck.rowY(4); width: liveCard.hitNameW; height: trackViewRoot.rowH    // TRACK_APP_TIDY_R707: under STUTTER
                    topLeftRadius: trackViewRoot.tileR; bottomLeftRadius: trackViewRoot.tileR
                    readonly property color base: armed ? tone : trackViewRoot.cBtn
                    color: hitIn.down ? Qt.lighter(base, 1.3) : base
                    Behavior on color { enabled: trackViewRoot.animate; ColorAnimation { duration: 120 } }     // R402_FADE
                    scale: hitIn.down ? 0.97 : 1.0
                    Behavior on scale { enabled: trackViewRoot.animate; NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
                    TileText { anchors.centerIn: parent; room: parent.width - 6; text: hitTile.text; color: hitTile.armed ? "#FFFFFF" : trackViewRoot.cInk }
                    MidiMark { ink: hitTile.armed ? "#FFFFFF" : "#9DBAD6" }        // TRACK_APP_MIDIMARK_R705
                    TouchInput
                    {
                        id: hitIn
                        onReleasedAt: (x, y, inside) => { if (inside && trackEngine) trackEngine.hitKind = hitTile.armed ? 0 : trackEngine.hitLast }
                    }
                }
                Repeater
                {
                    model: [ { k: 1, t: qsTr("FLASH") }, { k: 2, t: qsTr("STROBE") }, { k: 3, t: qsTr("DARK") }, { k: 4, t: qsTr("THUNDER") } ]
                    BarChoice
                    {
                        objectName: "hitKind:" + modelData.k
                        x: liveCard.hitX(index); y: deck.rowY(4); last: index === 3
                        width: liveCard.hitSegW * (last ? 1.24 : 1)
                        text: modelData.t
                        picked: hitTile.kind === modelData.k
                        lit: hitTile.armed; tone: hitTile.tone
                        onChosen: if (trackEngine) trackEngine.hitKind = modelData.k
                    }
                }

                // FLASH WHITE: on while held
                FlashTile
                {
                    id: flashTile
                    objectName: "flash"
                    // TRACK_APP_LIVEB_R625: the bottom row, FLASH COLOUR beside it (the whole width outside the TRACK app)
                    x: liveCard.inX; y: liveCard.lowY + liveCard.lowH + trackViewRoot.g
                    width: trackViewRoot.trackApp ? liveCard.halfW : liveCard.inW; height: liveCard.lowH
                    on: trackEngine ? (trackEngine.flashing && trackEngine.flashingColour !== true) : false   // TRACK_APP_FLASHCOLOUR_R610
                    held: flashIn.down
                    second: qsTr("WHITE")
                    TouchInput
                    {
                        id: flashIn
                        onPressedAt: (x, y) => { if (trackEngine) trackEngine.setFlash(true) }
                        onReleasedAt: (x, y, inside) => { if (trackEngine) trackEngine.setFlash(false) }
                        onCanceled: { if (trackEngine) trackEngine.setFlash(false) }
                        // the page destroyed with the finger still down: no release
                        // ever comes, and FLASH stood at full all night (r199)
                        Component.onDestruction: if (down && trackEngine) trackEngine.setFlash(false)
                    }
                }
                // TRACK_APP_FLASHCOLOUR_R610 (Tobias 11-14, forslag 5, mockup approved: "Ja byg 5 og 9"): FLASH COLOUR - the
                // same flash in the look's partner colour (else the room's), while held
                FlashTile
                {
                    objectName: "flashColour"
                    visible: trackViewRoot.trackApp
                    x: liveCard.inX + liveCard.halfW + trackViewRoot.g; y: flashTile.y; width: liveCard.halfW; height: liveCard.lowH
                    on: trackEngine ? trackEngine.flashingColour === true : false
                    held: flashColourIn.down
                    hue: trackViewRoot.swatch(trackEngine && trackEngine.flashHue ? trackEngine.flashHue : "blue")
                    second: qsTr("COLOUR")
                    TouchInput
                    {
                        id: flashColourIn
                        onPressedAt: (x, y) => { if (trackEngine) trackEngine.setFlashColour(true) }
                        onReleasedAt: (x, y, inside) => { if (trackEngine) trackEngine.setFlashColour(false) }
                        onCanceled: { if (trackEngine) trackEngine.setFlashColour(false) }
                        Component.onDestruction: if (down && trackEngine) trackEngine.setFlashColour(false)
                    }
                }
            }
            // <<< R707 LIVE CARD -----------------------------------------------------------------------------------------
        }

        // ============ 4 · THE BOTTOM LINE: what is on stage, the next track, VIRTUAL CONSOLE and the build ============
        // It has the gap over it too (gapB + footH: 44 px at 1280x720), and its words stand in the middle of both
        Item
        {
            id: foot
            Layout.fillWidth: true
            Layout.topMargin: -trackViewRoot.gapB
            Layout.preferredHeight: trackViewRoot.footH + trackViewRoot.gapB
            readonly property real gap: Math.round(14 * trackViewRoot.ks)
            Text
            {
                id: stageLabel
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("ON STAGE"); color: trackViewRoot.cMute; font.bold: true; font.pixelSize: trackViewRoot.ts(12); font.letterSpacing: trackViewRoot.ts(12) * 0.09
            }
            Text
            {
                objectName: "stageText"
                anchors.left: stageLabel.right; anchors.leftMargin: foot.gap
                width: Math.max(0, (controlCard.has ? controlCard.doorX : trackViewRoot.helpOpen ? Math.min(footRight.x, (foot.width - helpClose.width) / 2) : footRight.x) - foot.gap - x)     // TRACK_APP_CONTROL_R711: up to CONTROL's button
                anchors.verticalCenter: stageLabel.verticalCenter
                elide: Text.ElideRight
                textFormat: Text.StyledText
                font.pixelSize: trackViewRoot.ts(13)
                color: trackViewRoot.cMute
                // TRACK_APP_TIDY_R707: shorter - the colour, then what each lamp does. The section, its bars, HOLD, CALM and the
                // rest stand on the page already. One part alone (a message from the engine, a lab): all of it
                text:
                {
                    if (!trackEngine) return ""
                    var parts = trackEngine.report.split("  |  ")
                    var cast = parts[0].trim(), colour = parts.length > 1 ? parts[1].trim() : ""
                    var one = function(s) { return "<font color='#CFCFD6'>" + s + "</font>" }
                    if (cast.length > 1 && cast[0] === "(" && cast[cast.length - 1] === ")") return one(cast.slice(1, -1))
                    if (colour === "" || colour[0] === "(") return one(cast)
                    return one(colour) + " · " + cast.split(" + ").join(" · ")
                }
            }
            Row
            {
                id: footRight
                anchors.right: parent.right
                height: parent.height
                spacing: foot.gap
                // TRACK_APP_UI_R561: the TRACK app shows it from the moment a deck is loaded - its deck, and
                // ANALYSING until the lights have its sections (NEXT goes to QLC+ only then)
                readonly property bool appNext: trackViewRoot.trackApp && trackAppCtl.nextDeck > 0 && trackAppCtl.nextState !== ""
                // (not under HELP: its way out lies there)
                readonly property bool shows: !trackViewRoot.helpOpen
                                              && (appNext || (!!trackManager && trackManager.nextTitle !== undefined && trackManager.nextTitle !== ""))
                Text { id: nextLabelText; visible: footRight.shows; text: qsTr("NEXT TRACK"); color: trackViewRoot.cMute; font.bold: true; font.pixelSize: trackViewRoot.ts(12); font.letterSpacing: trackViewRoot.ts(12) * 0.09
                       anchors.verticalCenter: parent.verticalCenter }
                Row
                {
                    id: nextRow
                    visible: footRight.shows
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Math.round(9 * trackViewRoot.ks)
                    Text
                    {
                        id: nextDeckLabel
                        objectName: "nextDeckText"
                        visible: footRight.appNext
                        anchors.verticalCenter: parent.verticalCenter
                        text: trackViewRoot.trackApp ? qsTr("DECK %1").arg(trackAppCtl.nextDeck) : ""   // TRACK_APP_FIX_R565
                        color: "#CFCFD6"; font.pixelSize: trackViewRoot.ts(13)
                    }
                    Rectangle
                    {
                        id: nextStateBox
                        objectName: "nextStateChip"
                        visible: footRight.appNext
                        anchors.verticalCenter: parent.verticalCenter
                        readonly property string st: trackViewRoot.trackApp ? trackAppCtl.nextState : ""
                        // TRACK_APP_NOGRID_R609: no beat grid / waveform from the CDJ yet - red, as a failure
                        readonly property bool waiting: st === "nogrid" || st === "nowave"
                        readonly property color ink: st === "ready" ? "#8CE696" : ((st === "failed" || waiting) ? "#F07A7A" : "#E8B85A")
                        width: nextStateText.implicitWidth + 2 * Math.round(9 * trackViewRoot.ks)
                        height: Math.max(17, Math.round(20 * trackViewRoot.ks)); radius: height / 2
                        color: st === "ready" ? "#16301A" : ((st === "failed" || waiting) ? "#3A1616" : "#33270F")
                        Text
                        {
                            id: nextStateText
                            objectName: "nextStateText"
                            anchors.centerIn: parent
                            text: parent.st === "ready" ? qsTr("READY") : (parent.st === "failed" ? qsTr("NOT ANALYSED - TRYING AGAIN")
                                  : parent.st === "nogrid" ? qsTr("NO BEAT GRID YET - CAN'T READ IT")      // TRACK_APP_NOGRID_R609
                                  : parent.st === "nowave" ? qsTr("NO WAVEFORM YET - CAN'T READ IT")
                                  : qsTr("ANALYSING…"))
                            color: parent.ink; font.bold: true; font.pixelSize: trackViewRoot.ts(12)
                        }
                    }
                    Text
                    {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.StyledText
                        font.pixelSize: trackViewRoot.ts(13)
                        color: trackViewRoot.cMute
                        objectName: "nextTitleText"
                        id: nextTitleText
                        // TRACK_APP_CONTROL_R711: beside CONTROL's button a low page has room for the title alone: then without its first drop, not half of it
                        readonly property string nextTail: " · " + qsTr("first drop bar") + " " + (trackManager ? trackManager.nextFirstDrop : 0)
                        TextMetrics { id: nextWhole; font.pixelSize: trackViewRoot.ts(13); text: (trackManager ? trackManager.nextTitle : "") + nextTitleText.nextTail }
                        // the whole title, as long as ON STAGE keeps a third of the line (TRACK_APP_FIX_R566)
                        readonly property real room: (controlCard.has ? foot.width - controlCard.doorX - controlCard.doorW - foot.gap : foot.width * 0.67) - nextLabelText.width - x - 3 * foot.gap
                                                     - (vcTab.visible ? vcTab.width : 0) - (buildFoot.visible ? buildFoot.width : 0)
                        width: Math.max(40, Math.min(implicitWidth, room))
                        elide: Text.ElideRight
                        // TRACK_APP_UI_R561: before NEXT has gone to QLC+, the title the deck has
                        text: !trackManager ? ""
                              : ((trackManager.nextTitle !== "" && !(footRight.appNext && trackAppCtl.nextState !== "ready")) || !trackViewRoot.trackApp   // TRACK_APP_FIX_R570
                                 ? "<font color='#CFCFD6'>" + trackManager.nextTitle + "</font>"
                                   + (trackManager.nextFirstDrop > 0 && (!controlCard.has || nextWhole.advanceWidth < room) ? nextTail : "")
                                 : "<font color='#9A9AA4'>" + trackAppCtl.nextTrack + "</font>")
                    }
                }
                // TRACK_APP_TOP_R549 / R551: MainView's kiosk strip is hidden on this page in the TRACK app; the Virtual Console
                // keeps it, with its TRACK tab. TRACK_APP_TIDY_R707: from over the clock to the bottom right corner
                Rectangle
                {
                    id: vcTab
                    objectName: "appTabVC"
                    visible: trackViewRoot.trackApp
                    anchors.verticalCenter: parent.verticalCenter
                    width: vcLabel.implicitWidth + 2 * Math.round(14 * trackViewRoot.ks)
                    height: Math.max(22, Math.round(26 * trackViewRoot.ks))
                    radius: Math.round(6 * trackViewRoot.ks)
                    color: vcIn.down ? Qt.lighter(trackViewRoot.cBtn, 1.35) : trackViewRoot.cBtn
                    Text
                    {
                        id: vcLabel
                        anchors.centerIn: parent
                        text: qsTr("VIRTUAL CONSOLE")
                        color: trackViewRoot.cMute; font.bold: true; font.pixelSize: trackViewRoot.ts(12); font.letterSpacing: trackViewRoot.ts(12) * 0.05
                    }
                    // the finger's target is the whole height of the line, 44 px at least
                    Item
                    {
                        x: -6; width: parent.width + 12
                        height: Math.max(44, trackViewRoot.footH + trackViewRoot.gapB); y: (parent.height - height) / 2
                        TouchInput
                        {
                            id: vcIn
                            onReleasedAt: (x, y, inside) => {
                                if (inside && typeof mainView !== "undefined" && typeof vcEntry !== "undefined")
                                    mainView.switchToContext(vcEntry.ctxName, vcEntry.ctxRes)
                            }
                        }
                    }
                }
                // TRACK_APP_BUILDNOTE_R601 (mockup approved 11-14): which TRACK this is - always, dim, at the end of the line
                Text
                {
                    id: buildFoot
                    objectName: "buildFoot"
                    visible: trackViewRoot.trackApp
                    anchors.verticalCenter: parent.verticalCenter
                    text: !visible ? "" : "TRACK " + trackAppCtl.build
                                          + (trackAppCtl.buildRound !== undefined && trackAppCtl.buildRound !== "" ? " \u00B7 " + trackAppCtl.buildRound : "")
                    color: trackViewRoot.cDim
                    font.pixelSize: trackViewRoot.ts(11)
                }
            }
        }
    }


    // TRACK_APP_CONTROL_R711 (Tobias 12-25: "Lav det HELE, det ser for fedt ud"): CONTROL, the light by hand. The other side of the
    // LOOK card, its button in the bottom line under it, and WAIT FOR's line over LOOK's first row
    TrackControlCard
    {
        id: controlCard
        page: trackViewRoot; engine: trackEngine; manager: trackManager; look: lookCard
        popup: oldShowDialog.visible || hazeWarn.visible
        visible: deck.visible
        x: trackViewRoot.mx + lookCard.x; width: lookCard.width
        // TRACK_APP_CONTROL2_R713: open it stands up over the waveform, to under its row of names
        rise: Math.max(0, waveCard.height - waveDeck.liveY)
        y: trackViewRoot.height - height; height: cardH + trackViewRoot.gapB + trackViewRoot.footH
    }

    // TRACK_APP_CONTROL2_R713: the thumbs' list, at its own place, while CONTROL stands up over the strip
    Item
    {
        id: blameOver
        objectName: "blameOver"
        visible: controlCard.shown && verdictTools.blaming !== 0
        x: trackViewRoot.mx; width: controlCard.x - x + controlCard.width + trackViewRoot.gapB + trackViewRoot.liveW - Math.round(10 * trackViewRoot.ks)
        height: rail.bh; y: controlCard.y + controlCard.lowY - trackViewRoot.gapB - 1 - Math.round((trackViewRoot.railH + height) / 2)
        Rectangle
        {
            anchors.right: parent.right; anchors.rightMargin: -Math.round(10 * trackViewRoot.ks)
            width: blameRow.width + 2 * Math.round(10 * trackViewRoot.ks); height: trackViewRoot.railH; anchors.verticalCenter: parent.verticalCenter
            radius: Math.round(14 * trackViewRoot.ks); color: "#111115"
            MouseArea { anchors.fill: parent }
        }
    }

    // TRACK_APP_UI_R561: LASER's list - the rig's laser programmes, his lab looks first; a tap picks one (with ON:
    // now, for this section; without: the next section) and closes it; a press anywhere else closes it
    Item
    {
        id: aniListCloser
        objectName: "aniListCloser"
        anchors.fill: parent
        z: 59
        visible: aniList.visible
        property real liveLeft: width                      // TRACK_APP_LIVEFREE_R576: LIVE stays free
        onVisibleChanged: if (visible) liveLeft = trackViewRoot.liveLeftNow()
        Rectangle { x: 0; y: 0; width: aniListCloser.liveLeft; height: parent.height; color: "#000000"; opacity: 0.45 }
        Item
        {
            x: 0; y: 0; width: aniListCloser.liveLeft; height: parent.height
            TouchInput { anchors.fill: parent; onPressedAt: (x, y) => trackViewRoot.aniListOpen = false }
        }
    }
    Rectangle
    {
        id: aniList
        objectName: "aniList"
        visible: trackViewRoot.aniListOpen && trackViewRoot.trackApp && !!trackEngine
        z: 60
        readonly property real pad: Math.round(18 * trackViewRoot.ks)
        readonly property var items: visible ? trackEngine.aniMenu() : []
        readonly property int cols: 4
        readonly property real cellW: (width - 2 * pad - (cols - 1) * Math.round(10 * trackViewRoot.ks)) / cols
        readonly property real cellH: Math.max(46, Math.round(52 * trackViewRoot.ks))
        width: Math.min(trackViewRoot.width - 2 * pad, Math.round(980 * trackViewRoot.ks))
        height: Math.min(trackViewRoot.height - 2 * pad, listHead.height + aniFlow.implicitHeight + 3 * pad)
        anchors.centerIn: parent
        radius: Math.round(14 * trackViewRoot.ks)
        color: "#1C1C22"
        Column
        {
            id: listHead
            x: aniList.pad; y: aniList.pad; width: aniList.width - 2 * aniList.pad
            spacing: Math.round(4 * trackViewRoot.ks)
            Text { text: qsTr("LASER LOOKS"); color: trackViewRoot.cGold; font.bold: true; font.pixelSize: trackViewRoot.fs(14); font.letterSpacing: trackViewRoot.fs(14) * 0.12 }
            Text
            {
                objectName: "aniListHint"
                text: trackEngine && trackEngine.aniOn ? qsTr("ON - your pick plays now, for the rest of this section")
                                                       : qsTr("Your pick lights the animation lasers in the NEXT section - with ON it plays now")
                color: "#8A8A94"; font.pixelSize: trackViewRoot.fs(12)
            }
        }
        Flickable
        {
            x: aniList.pad; y: listHead.y + listHead.height + aniList.pad
            width: aniList.width - 2 * aniList.pad; height: aniList.height - y - aniList.pad
            contentHeight: aniFlow.implicitHeight; clip: true
            boundsBehavior: Flickable.StopAtBounds
            Flow
            {
                id: aniFlow
                width: parent.width
                spacing: Math.round(10 * trackViewRoot.ks)
                // TRACK_APP_TIDY_R707: the engine's choice first - green while it is. It gives back the look alone: ON stays as it is
                ChoiceTile
                {
                    objectName: "aniItem:engine"
                    width: aniList.cellW; height: aniList.cellH
                    text: qsTr("ENGINE'S CHOICE"); px: trackViewRoot.ts(12)
                    tone: trackViewRoot.cAuto; ink: trackViewRoot.cAutoInk
                    active: !!trackEngine && !trackEngine.aniPicked
                    onTapped: { trackEngine.aniPick(-1); trackViewRoot.aniListOpen = false }
                }
                Repeater
                {
                    model: aniList.items
                    ChoiceTile
                    {
                        objectName: "aniItem:" + index
                        width: aniList.cellW; height: aniList.cellH
                        text: (modelData.lab ? "LAB \u00B7 " : "") + String(modelData.name).toUpperCase(); px: trackViewRoot.ts(12)
                        // his pick full; what the engine plays now toned
                        active: modelData.now === true && !!trackEngine && trackEngine.aniPicked
                        engine: modelData.now === true
                        onTapped: { trackEngine.aniPick(index); trackViewRoot.aniListOpen = false }
                    }
                }
            }
        }
    }

    // R452_EMPTY: the (i) guide - a press anywhere else closes it (and is taken)
    Item
    {
        id: bltGuideCloser
        objectName: "bltGuideCloser"
        anchors.fill: parent
        z: 49
        visible: bltGuide.visible
        property real liveLeft: width                      // TRACK_APP_LIVEFREE_R576: LIVE stays free
        onVisibleChanged: if (visible) liveLeft = trackViewRoot.liveLeftNow()
        Item
        {
            x: 0; y: 0; width: bltGuideCloser.liveLeft; height: parent.height
            TouchInput { onPressedAt: (x, y) => trackViewRoot.bltGuideOpen = false }
        }
    }
    Rectangle
    {
        id: bltGuide
        objectName: "bltGuide"
        // R544_GUIDE_BOX: with the box it explains (the empty page, or BLT gone) - a stale flag brought it back later
        visible: trackViewRoot.bltGuideOpen && emptyBox.visible && !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
        z: 50
        readonly property real pad: Math.round(18 * trackViewRoot.ks)
        width: Math.min(trackViewRoot.width - 2 * pad, Math.round(470 * trackViewRoot.ks))
        height: guideCol.implicitHeight + 2 * pad
        // under the (i), read again when the page moves (as the PLAN card)
        readonly property real moved: trackViewRoot.width + trackViewRoot.height + waveCard.x + waveCard.y + waveCard.width + waveCard.height + emptyRow.width
        x:
        {
            var dep = moved
            var p = bltInfo.mapToItem(trackViewRoot, bltInfo.width, 0)
            return Math.max(pad, Math.min(trackViewRoot.width - width - pad, p.x - width + Math.round(120 * trackViewRoot.ks)))
        }
        y:
        {
            var dep = moved
            var p = emptyRow.mapToItem(trackViewRoot, 0, emptyRow.height)     // TRACK_APP_UI_R700: under both lines - it hid "2 players found"
            return Math.max(pad, Math.min(trackViewRoot.height - height - pad, p.y + Math.round(10 * trackViewRoot.ks)))
        }
        radius: Math.round(10 * trackViewRoot.ks)
        color: "#1A1A20"
        TouchInput { onReleasedAt: (x, y, inside) => trackViewRoot.bltGuideOpen = false }
        Column
        {
            id: guideCol
            x: bltGuide.pad; y: bltGuide.pad
            width: bltGuide.width - 2 * bltGuide.pad
            spacing: Math.round(12 * trackViewRoot.ks)
            Text
            {
                text: qsTr("HOW TO GET THE TRACKS IN")
                color: trackViewRoot.cGold
                font.bold: true
                font.pixelSize: trackViewRoot.fs(13)
                font.letterSpacing: trackViewRoot.fs(13) * 0.08
            }
            Repeater
            {
                model: trackViewRoot.trackApp ? [
                    qsTr("<b>TRACK reads the CDJs by itself.</b> No other program is needed."),
                    qsTr("<b>Load and play a track on a CDJ.</b> It shows up here within a second or two."),
                    qsTr("<b>Still no CDJs?</b> Check the network cable from this PC to the DJ booth."),
                    qsTr("<b>Beat Link Trigger open?</b> Close it - TRACK takes over within 15 seconds.") ] : [
                    qsTr("<b>Beat Link Trigger has to run.</b> Start it from its logo on the taskbar at the bottom of the screen."),
                    qsTr("<b>Load and play a track on a CDJ.</b> It shows up here within a second or two."),
                    qsTr("<b>Still nothing?</b> Close Beat Link Trigger and start it again from the taskbar."),
                    qsTr("<b>No taskbar?</b> QLC+ is in full screen: <b>SETUP</b> - <b>FULLSCREEN</b> takes it out (and back in).") ]
                Row
                {
                    spacing: Math.round(10 * trackViewRoot.ks)
                    Rectangle
                    {
                        width: Math.round(22 * trackViewRoot.ks); height: width; radius: width / 2
                        color: "#2C2C34"
                        Text { anchors.centerIn: parent; text: String(index + 1); color: trackViewRoot.cText; font.bold: true; font.pixelSize: trackViewRoot.fs(12) }
                    }
                    Text
                    {
                        width: guideCol.width - Math.round(32 * trackViewRoot.ks)
                        wrapMode: Text.WordWrap
                        textFormat: Text.StyledText
                        text: modelData
                        color: trackViewRoot.cMute
                        font.pixelSize: trackViewRoot.fs(13)
                    }
                }
            }
            // R465_BLT_PAGE: where to look - its logo on the taskbar (a shortcut, not the tray)
            Row
            {
                visible: !trackViewRoot.trackApp
                spacing: Math.round(10 * trackViewRoot.ks)
                Rectangle
                {
                    id: trayBox
                    width: Math.round(170 * trackViewRoot.ks); height: Math.round(34 * trackViewRoot.ks)
                    radius: Math.round(4 * trackViewRoot.ks)
                    color: "#0C0C0F"
                    Row
                    {
                        anchors.centerIn: parent
                        spacing: Math.round(10 * trackViewRoot.ks)
                        Repeater
                        {
                            model: 4
                            Item
                            {
                                width: Math.round(24 * trackViewRoot.ks); height: Math.round(28 * trackViewRoot.ks)
                                Rectangle { visible: index !== 2; anchors.centerIn: parent; width: Math.round(16 * trackViewRoot.ks); height: width
                                            radius: Math.round(3 * trackViewRoot.ks); color: "#2C2C34" }
                                Image { visible: index === 2; anchors.centerIn: parent; width: Math.round(22 * trackViewRoot.ks); height: width
                                        source: "blt_logo.png"; smooth: true; mipmap: true }
                                Rectangle { visible: index === 2; anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
                                            width: Math.round(14 * trackViewRoot.ks); height: Math.max(2, Math.round(2 * trackViewRoot.ks)); color: trackViewRoot.cGold }
                            }
                        }
                    }
                }
                Text
                {
                    anchors.verticalCenter: parent.verticalCenter
                    width: guideCol.width - trayBox.width - Math.round(10 * trackViewRoot.ks)
                    wrapMode: Text.WordWrap
                    text: qsTr("the taskbar, bottom of the screen - this logo")
                    color: trackViewRoot.cDim
                    font.pixelSize: trackViewRoot.fs(12)
                }
            }
        }
    }

    // TRACK_APP_HAZECLOSE_R626: the closing warning - the hazer went off at closing and no LAST TRACK ran. Over
    // the track card, blinking; the top bar (the clock, SHOW ON) stays. CONTINUE = the hazer back where it was;
    // STOP SHOW (two taps) = SHOW OFF; nothing for 30 min = SHOW OFF by itself (the engine)
    Rectangle
    {
        id: hazeWarn
        objectName: "hazeWarn"
        visible: !!trackEngine && trackEngine.hazeCloseWarn === true
        z: 910             // TRACK_APP_FIX_R701: was 70, under SETTINGS (100), HELP (99) and SAVED LOOKS (900) - the show went off unannounced
        readonly property real moved: trackViewRoot.width + trackViewRoot.height + waveCard.x + waveCard.y + waveCard.width + waveCard.height
        readonly property point at: { var dep = moved; return waveCard.mapToItem(trackViewRoot, 0, 0) }
        x: at.x; y: at.y
        width: waveCard.width; height: waveCard.height
        radius: waveCard.radius
        color: "#2A0909"
        border.width: Math.max(3, Math.round(4 * trackViewRoot.ks))
        border.color: "#F05050"
        property bool blink: false
        property bool armStop: false
        property int tapAt: -4
        Timer { interval: 600; repeat: true; running: hazeWarn.visible; onTriggered: hazeWarn.blink = !hazeWarn.blink
                onRunningChanged: if (!running) { hazeWarn.blink = false; hazeWarn.armStop = false } }
        Timer { id: hazeWarnArm; interval: 4000; onTriggered: hazeWarn.armStop = false }
        Rectangle { anchors.fill: parent; radius: parent.radius; color: "#C42A2A"; opacity: hazeWarn.blink ? 0.6 : 0.0
                    Behavior on opacity { NumberAnimation { duration: 200 } } }
        MouseArea { anchors.fill: parent }           // nothing under it takes a finger
        Column
        {
            anchors.centerIn: parent
            spacing: Math.round(10 * trackViewRoot.ks)
            Text
            {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("HAZER OFF  ·  CLOSING TIME")
                color: "#FFFFFF"; font.bold: true
                font.pixelSize: trackViewRoot.fs(34); font.letterSpacing: trackViewRoot.fs(34) * 0.12
            }
            Text
            {
                anchors.horizontalCenter: parent.horizontalCenter
                text: trackEngine ? qsTr("LAST TRACK was not pressed. The show switches off by itself in %1 min.")
                                    .arg(trackEngine.hazeCloseLeftMin) : ""
                color: "#FFE0E0"; font.bold: true; font.pixelSize: trackViewRoot.fs(16)
            }
            Row
            {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.round(16 * trackViewRoot.ks)
                Rectangle
                {
                    objectName: "hazeWarnContinue"
                    width: Math.max(260, Math.round(280 * trackViewRoot.ks)); height: Math.max(trackViewRoot.touchH, Math.round(58 * trackViewRoot.ks))
                    radius: Math.round(10 * trackViewRoot.ks)
                    color: contIn.down ? "#34343C" : "#1C1C21"
                    border.width: 2; border.color: "#F2F2F5"
                    Text
                    {
                        anchors.centerIn: parent
                        text: trackEngine && trackEngine.hazeCloseFrom > 0
                              ? qsTr("CONTINUE  ·  HAZE %1 %").arg(trackEngine.hazeCloseFrom) : qsTr("CONTINUE")
                        color: "#FFFFFF"; font.bold: true
                        font.pixelSize: trackViewRoot.fs(16); font.letterSpacing: trackViewRoot.fs(16) * 0.1
                    }
                    TouchInput { id: contIn; onReleasedAt: (x, y, inside) => { if (inside && trackEngine) trackEngine.hazeCloseContinue() } }
                }
                Rectangle
                {
                    objectName: "hazeWarnStop"
                    width: Math.max(260, Math.round(280 * trackViewRoot.ks)); height: Math.max(trackViewRoot.touchH, Math.round(58 * trackViewRoot.ks))
                    radius: Math.round(10 * trackViewRoot.ks)
                    color: stopIn.down ? "#B03030" : "#E23B3B"
                    border.width: hazeWarn.armStop ? 3 : 0; border.color: "#FFFFFF"
                    Text
                    {
                        anchors.centerIn: parent
                        text: hazeWarn.armStop ? qsTr("SURE? STOP SHOW") : qsTr("STOP SHOW")
                        color: "#FFFFFF"; font.bold: true
                        font.pixelSize: trackViewRoot.fs(16); font.letterSpacing: trackViewRoot.fs(16) * 0.1
                    }
                    TouchInput
                    {
                        id: stopIn
                        onReleasedAt: (x, y, inside) => {
                            if (inside === false || trackManager === null || trackViewRoot.bounced(hazeWarn.tapAt))      // TRACK_APP_SHOWTAP_R705
                                return
                            if (hazeWarn.armStop === false) { hazeWarn.armStop = true; hazeWarnArm.restart() }
                            else { hazeWarn.armStop = false; trackManager.autoRun = false }
                            hazeWarn.tapAt = trackViewRoot.tapTaken()
                        }
                    }
                }
            }
        }
    }

    // R443_PLAN_LANE: the next section's card - tap a name = in / out (the
    // RIG's plan), ENGINE PICKS, FORGET FOR THIS TRACK. On the page, not in
    // the track card: on a small screen it reaches down over RIG and LOOK.
    Rectangle
    {
        id: planCard
        objectName: "planCard"
        visible: trackViewRoot.planShown && trackViewRoot.planCardOpen && !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
        z: 50
        readonly property var nx: trackViewRoot.planCardSec()   // R484_PL_CARD: the next section or a later one
        readonly property real pad: Math.round(16 * trackViewRoot.ks)
        width: Math.min(trackViewRoot.width - 2 * trackViewRoot.mx, Math.round(772 * trackViewRoot.ks))
        // where the next section starts, under the lane (read again when the page moves)
        readonly property real moved: trackViewRoot.width + trackViewRoot.height + waveCard.x + waveCard.y + waveCard.height + waveDeck.ovK + waveDeck.laneY + waveDeck.laneH
        x:
        {
            var dep = moved
            if (!nx) return trackViewRoot.mx
            var p = waveDeck.mapToItem(trackViewRoot, waveDeck.planSpot(nx.beat).x, 0)
            return Math.max(trackViewRoot.mx, Math.min(trackViewRoot.width - width - trackViewRoot.mx, p.x))
        }
        y:
        {
            var dep = moved
            var p = waveDeck.mapToItem(trackViewRoot, 0, waveDeck.laneY + waveDeck.laneH)      // under the whole song's lane
            return Math.max(pad, Math.min(trackViewRoot.height - height - pad, p.y + Math.round(6 * trackViewRoot.ks)))
        }
        height: cardCol.implicitHeight + 2 * pad
        radius: Math.round(10 * trackViewRoot.ks)
        // TRACK_APP_TIDY_R707: no frame - its tone alone lifts it off the page. His lamps in the section's own colour, the
        // engine's toned, as the marks in RIG
        color: "#1C1C22"
        readonly property bool his: nx !== null && trackViewRoot.planIsHis(nx.mode)      // TRACK_APP_PICKBACK_R705
        readonly property color tone: trackViewRoot.markerColor(nx !== null ? nx.type : "")
        // a press on the card reaches nothing under it (the page's one touch pattern)
        TouchInput { onPressedAt: (x, y) => trackViewRoot.planTouched() }
        Column
        {
            id: cardCol
            x: planCard.pad; y: planCard.pad
            width: planCard.width - 2 * planCard.pad
            spacing: Math.round(4 * trackViewRoot.ks)
            Text
            {
                objectName: "planCardTitle"
                width: parent.width
                elide: Text.ElideRight
                bottomPadding: Math.round(6 * trackViewRoot.ks)
                color: trackViewRoot.cMute
                font.bold: true
                font.pixelSize: trackViewRoot.fs(13)
                font.letterSpacing: trackViewRoot.fs(13) * 0.08
                text:
                {
                    var nx = planCard.nx
                    if (!nx) return ""
                    var who = nx.mode === "saved" ? (qsTr("SAVED LOOK") + " · " + (nx.savedName || "")) : nx.mode === "his" ? qsTr("YOU PICKED") : (nx.mode === "mem" ? qsTr("AS LAST TIME") : (nx.mode === "guess" ? qsTr("ENGINE'S GUESS") : trackViewRoot.guessWords.toUpperCase()))      // RIG's words
                    // R484_PL_TITLE: a later section names its bar
                    var what = nx.next ? qsTr("NEXT %1").arg(nx.type.toUpperCase()) : qsTr("%1 AT BAR %2").arg(nx.type.toUpperCase()).arg(trackViewRoot.barOf(nx.beat))
                    return what + "  \u00B7  " + who + "  \u00B7  " + qsTr("tap a name: in or out")
                }
            }
            Repeater
            {
                model: trackViewRoot.planCardRows
                Rectangle
                {
                    objectName: "planRow:" + modelData.key
                    width: cardCol.width
                    // a finger's height (TRACK_APP_TIDY_R707) - seven lamps and more a little less: the card stays off BLACKOUT
                    height: Math.max(trackViewRoot.planCardRows.length > 6 ? 40 : 44, Math.round(40 * trackViewRoot.ks))
                    radius: Math.round(6 * trackViewRoot.ks)
                    color: modelData["in"] ? "#2A2A33" : "#17171B"
                    Rectangle
                    {
                        visible: modelData["in"] === true
                        width: Math.round(6 * trackViewRoot.ks); height: parent.height
                        topLeftRadius: parent.radius; bottomLeftRadius: parent.radius
                        color: planCard.his ? planCard.tone : trackViewRoot.guessed(planCard.tone)
                    }
                    Text
                    {
                        x: Math.round(18 * trackViewRoot.ks)
                        width: parent.width * 0.36
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideRight
                        text: modelData.key
                        color: modelData["in"] ? "#E9E9EE" : trackViewRoot.cMute
                        font.bold: true
                        font.pixelSize: trackViewRoot.fs(15)
                    }
                    Text
                    {
                        x: parent.width * 0.38
                        width: parent.width * 0.50
                        anchors.verticalCenter: parent.verticalCenter
                        elide: Text.ElideRight
                        text: modelData.note
                        color: trackViewRoot.cMute
                        font.pixelSize: trackViewRoot.fs(12)
                    }
                    Text
                    {
                        anchors.right: parent.right
                        anchors.rightMargin: Math.round(16 * trackViewRoot.ks)
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData["in"] ? qsTr("IN") : qsTr("OUT")
                        color: modelData["in"] ? (planCard.his ? trackViewRoot.markerInk(planCard.nx.type) : "#C8C8D0") : trackViewRoot.cMute
                        font.bold: true
                        font.pixelSize: trackViewRoot.fs(13)
                    }
                    TouchInput
                    {
                        onPressedAt: (x, y) => trackViewRoot.planTouched()
                        onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.planToggle(modelData.key) }   // R484_PL_ROW_TAP
                    }
                }
            }
            Item { width: 1; height: Math.round(4 * trackViewRoot.ks) }
            Row
            {
                spacing: Math.round(10 * trackViewRoot.ks)
                // TRACK_APP_PICKBACK_R705: ENGINE PICKS - this section, and all of them. Each has its place whether it
                // shows or not: the others do not move
                Item
                {
                    width: Math.round(170 * trackViewRoot.ks); height: Math.max(44, Math.round(44 * trackViewRoot.ks))
                    Btn
                    {
                        objectName: "planEngine"
                        anchors.fill: parent
                        fontPx: trackViewRoot.fs(12)
                        text: qsTr("ENGINE PICKS"); icon: "back"; active: true; tone: trackViewRoot.cGold
                        visible: planCard.his
                        onTapped: { trackViewRoot.planTouched(); trackViewRoot.planDecides() }   // R484_PL_ENGINE_BTN: the next section's or the later one's
                    }
                }
                Item
                {
                    width: Math.round(208 * trackViewRoot.ks); height: Math.max(44, Math.round(44 * trackViewRoot.ks))
                    Btn
                    {
                        objectName: "planEngineAll"
                        anchors.fill: parent
                        fontPx: trackViewRoot.fs(12)
                        text: qsTr("ENGINE PICKS ALL"); icon: "back"; active: true; tone: trackViewRoot.cGold
                        visible: trackViewRoot.planHisOthers > 0
                        onTapped: { trackViewRoot.planTouched(); trackViewRoot.enginePicksAll() }
                    }
                }
                Btn
                {
                    objectName: "planForget"
                    width: Math.round(232 * trackViewRoot.ks); height: Math.max(44, Math.round(44 * trackViewRoot.ks))
                    fontPx: trackViewRoot.fs(12)
                    text: qsTr("FORGET FOR THIS TRACK")
                    onTapped: { trackViewRoot.planTouched(); if (trackEngine) trackEngine.planForgetTrack() }
                }
                Btn
                {
                    objectName: "planClose"
                    width: Math.round(100 * trackViewRoot.ks); height: Math.max(44, Math.round(44 * trackViewRoot.ks))
                    fontPx: trackViewRoot.fs(12)
                    text: qsTr("CLOSE")
                    onTapped: trackViewRoot.planShut(500)
                }
            }
        }
    }

    // TRACK_APP_MIXVIEW_R704: where a card or a list just shut: a tap that was meant for it does nothing (planShut, savedShut)
    Item
    {
        id: tapVeil
        objectName: "tapVeil"
        z: 905                          // over the page, under the closing warning (910)
        visible: veilRun.running && !planCard.visible && !recentPopup.visible       // open again: it takes the finger
        function over(item, ms) { x = item.x; y = item.y; width = item.width; height = item.height; veilRun.interval = ms; veilRun.restart() }
        TouchInput { }
        Timer { id: veilRun }
    }

    // =====================================================================
    //  SETUP: the whole page under the top bar - LIVE and the footer too
    //  (runde 393, Tobias 10-07: "setup og guide maa gerne daekke LIVE, de maa
    //  gerne begge to fylde hele siden"; v2 only - runde 253 kept LIVE free).
    //  The top bar stays: SHOW and the CLOSE on SETUP / HELP live there.
    // =====================================================================
    Loader
    {
        id: setupLoader
        z: 100
        onLoaded: if (item) item.host = trackViewRoot
        x: trackViewRoot.mx
        y: trackViewRoot.topM + trackViewRoot.topH + trackViewRoot.gapB
        width: trackViewRoot.width - 2 * trackViewRoot.mx
        height: trackViewRoot.height - y - Math.round(6 * trackViewRoot.ks)
        visible: trackViewRoot.setupOpen && trackManager && trackManager.roleMode && !trackViewRoot.savedFavoritesOpen
        active: visible
        source: "qrc:/TrackSetup.qml"
        // R402_OVERLAY_IN: a fade and a small zoom on the way in (out at once - a
        // closed page must never take a finger)
        onVisibleChanged: if (visible && trackViewRoot.animate) setupIn.restart()
        ParallelAnimation
        {
            id: setupIn
            OpacityAnimator { target: setupLoader; from: 0; to: 1; duration: 200; easing.type: Easing.OutQuad }
            ScaleAnimator { target: setupLoader; from: 0.97; to: 1; duration: 200; easing.type: Easing.OutCubic }
        }
    }

    Rectangle
    {
        anchors.fill: setupLoader
        visible: setupLoader.visible && setupLoader.status === Loader.Error
        color: "#3A1A1A"
        radius: 4
        z: 101
        Text
        {
            anchors.fill: parent
            anchors.margins: 12
            wrapMode: Text.Wrap
            color: "#FFB0B0"
            font.pixelSize: 13
            text:
            {
                if (setupLoader.status !== Loader.Error)
                    return ""
                var c = Qt.createComponent("qrc:/TrackSetup.qml")
                return "TrackSetup.qml failed to load:\n\n" + (c.status === Component.Error ? c.errorString() : "(no detail)")
            }
        }
    }


    // =====================================================================
    //  R436_SHOW_CHECK (forslag 7, mock 7a - Tobias: "men med mulighed for
    //  stadig at gaa videre"): the show file is older than this build. What is
    //  missing, how to fix it, and CONTINUE ANYWAY - the show runs as it is.
    // =====================================================================
    Rectangle
    {
        id: oldShowDialog
        objectName: "oldShowDialog"
        z: 300
        anchors.fill: parent
        visible: trackViewRoot.oldShow && trackEngine && (!trackEngine.showAcked || trackViewRoot.oldShowOpen)
        color: Qt.rgba(0, 0, 0, 0.62)
        TouchInput { }                   // nothing under it takes a finger
        Rectangle
        {
            id: oldCard
            readonly property real p: Math.round(40 * trackViewRoot.ks)
            width: Math.min(parent.width - 2 * trackViewRoot.mx, Math.round(1100 * trackViewRoot.ks))
            height: oldCol.implicitHeight + 2 * p + Math.round(110 * trackViewRoot.ks)
            anchors.centerIn: parent
            radius: Math.round(14 * trackViewRoot.ks)
            color: trackViewRoot.cCard
            border.width: 3
            border.color: trackViewRoot.cGold
            Column
            {
                id: oldCol
                x: oldCard.p; y: oldCard.p
                width: oldCard.width - 2 * oldCard.p
                spacing: Math.round(16 * trackViewRoot.ks)
                Row
                {
                    spacing: Math.round(24 * trackViewRoot.ks)
                    Rectangle
                    {
                        width: Math.round(210 * trackViewRoot.ks); height: Math.round(48 * trackViewRoot.ks)
                        radius: Math.round(8 * trackViewRoot.ks); color: trackViewRoot.cGold
                        Text { anchors.centerIn: parent; text: qsTr("SHOW FILE"); color: "#1A1205"; font.bold: true; font.pixelSize: trackViewRoot.fs(20) }
                    }
                    Text
                    {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("The show file is older than this build")
                        color: trackViewRoot.cText; font.bold: true; font.pixelSize: trackViewRoot.fs(26)
                    }
                }
                Text
                {
                    width: parent.width; wrapMode: Text.WordWrap
                    text: qsTr("It was made before r%1. This build expects r%1 or newer.").arg(trackEngine ? trackEngine.showWants : 0)
                    color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(18)
                }
                Text { text: qsTr("MISSING"); color: trackViewRoot.cMute; font.bold: true; font.pixelSize: trackViewRoot.fs(14) }
                Repeater
                {
                    model: trackEngine && trackEngine.showMissing ? trackEngine.showMissing : []
                    Row
                    {
                        spacing: Math.round(16 * trackViewRoot.ks)
                        readonly property var md: modelData ? modelData : ({ group: "", text: "", family: "", have: 0, want: 0 })
                        Rectangle { width: Math.round(6 * trackViewRoot.ks); height: Math.round(44 * trackViewRoot.ks); color: trackViewRoot.cGold }
                        Column
                        {
                            spacing: Math.round(4 * trackViewRoot.ks)
                            Text { text: parent.parent.md.group !== "" ? parent.parent.md.group : parent.parent.md.family; color: trackViewRoot.cText; font.bold: true; font.pixelSize: trackViewRoot.fs(18) }
                            Text
                            {
                                width: oldCol.width - Math.round(30 * trackViewRoot.ks); wrapMode: Text.WordWrap
                                text: parent.parent.md.text
                                      + (trackViewRoot.oldShowMore ? "\n" + qsTr("%1 of %2 \"%3 …\" programmes in this file").arg(parent.parent.md.have).arg(parent.parent.md.want).arg(parent.parent.md.family) : "")
                                color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(15)
                            }
                        }
                    }
                }
                Text
                {
                    width: parent.width; wrapMode: Text.WordWrap
                    text: qsTr("Everything else works. The show can run as it is.")
                    color: trackViewRoot.cText; font.pixelSize: trackViewRoot.fs(17)
                }
                Text
                {
                    width: parent.width; wrapMode: Text.WordWrap
                    text: qsTr("Fix: copy the new PSMAIN.qxw from qlcplus-pr to this PC and open it again.")
                    color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(16)
                }
            }
            Btn
            {
                objectName: "oldShowMore"
                x: oldCard.p; y: oldCard.height - oldCard.p - height
                width: (oldCard.width - 2 * oldCard.p) * 0.45; height: Math.max(44, Math.round(70 * trackViewRoot.ks))
                text: trackViewRoot.oldShowMore ? qsTr("SHOW LESS") : qsTr("SHOW ME WHAT IS MISSING")
                fontPx: trackViewRoot.fs(17)
                onTapped: trackViewRoot.oldShowMore = !trackViewRoot.oldShowMore
            }
            Btn
            {
                objectName: "oldShowContinue"
                x: oldCard.width - oldCard.p - width; y: oldCard.height - oldCard.p - height
                width: (oldCard.width - 2 * oldCard.p) * 0.52; height: Math.max(44, Math.round(70 * trackViewRoot.ks))
                text: qsTr("CONTINUE ANYWAY"); active: true; tone: trackViewRoot.cGold
                fontPx: trackViewRoot.fs(21)
                onTapped: { trackViewRoot.oldShowOpen = false; if (trackEngine) trackEngine.showContinue() }
            }
        }
    }

    // =====================================================================
    //  HELP (runde 393, Tobias 10-07: "en HELP der laver et overlay med guide
    //  til programmet"): each explanation lies on what it explains. Like SETUP
    //  it fills the page under the top bar. A tap anywhere closes it.
    // =====================================================================
    // TRACK_APP_HELPDJ_R627: a label on the page - a dark plate, a gold edge, a bold name and one short line
    component HelpTag: Rectangle
    {
        id: htag
        property string head: ""
        property string body: ""
        property string arrow: ""            // a glyph before the text: \u25C0 \u25B6 \u25B2 \u25BC
        property real px: trackViewRoot.fs(13)
        property real headSpacing: 0.12      // the name's letter spacing (LIVE's narrow tiles: less)
        property int lines: 2                // the most lines its words may take
        property color tone: "transparent"   // TRACK_APP_TIDY_R707: green or gold - the colour rule is told in its own colours
        readonly property bool full: tone.a > 0
        color: full ? tone : Qt.rgba(0.05, 0.05, 0.065, 0.94)
        radius: Math.round(8 * trackViewRoot.ks)
        border.width: full ? 0 : 2
        border.color: "#E3B44F"
        clip: true
        Item
        {
            anchors.fill: parent
            anchors.leftMargin: Math.round((htag.lines > 2 ? 5 : 10) * trackViewRoot.ks); anchors.rightMargin: anchors.leftMargin
            Text
            {
                id: htagArrow
                visible: htag.arrow !== ""
                anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
                text: htag.arrow
                color: "#E3B44F"; font.bold: true; font.pixelSize: Math.round(htag.px * 1.4)
            }
            Column
            {
                anchors.left: htagArrow.visible ? htagArrow.right : parent.left
                anchors.leftMargin: htagArrow.visible ? Math.round(8 * trackViewRoot.ks) : 0
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Math.round(2 * trackViewRoot.ks)
                Text
                {
                    visible: htag.head !== ""
                    width: parent.width
                    wrapMode: Text.WordWrap       // FLASH COLOUR on a narrow tile: two lines, never "..."
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    text: htag.head
                    color: htag.full ? "#101012" : "#E3B44F"; font.bold: true
                    font.pixelSize: htag.px; font.letterSpacing: htag.px * htag.headSpacing
                }
                Text
                {
                    visible: htag.body !== ""
                    width: parent.width
                    wrapMode: Text.WordWrap
                    maximumLineCount: htag.lines
                    lineHeight: htag.lines > 2 ? 0.88 : 1.0        // three lines in a row's height at 1280x720
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    text: htag.body
                    color: htag.full ? "#101012" : "#F2F2F5"; font.bold: true; font.pixelSize: htag.px
                }
            }
        }
    }
    // TRACK_APP_TIDY_R707: a label that lies on the tile it explains - told by the grid, as the tile itself: its card, where
    // in it, the row (0 .. 6) and how many rows high. ay / ah for LIVE's low rows, which are one and a half
    component HelpOn: HelpTag
    {
        property Item card: null
        property real at: 0
        property real wide: 100
        property int row: 0
        property int rows: 1
        property real ay: deck.rowY(row)
        property real ah: deck.rowsH(rows)
        readonly property real m: Math.max(2, Math.round(3 * trackViewRoot.ks))
        x: (card ? card.x : 0) + at + m; width: wide - 2 * m
        y: helpOverlay.deckY + ay + m; height: ah - 2 * m
        px: trackViewRoot.ts(12); headSpacing: 0.04
    }

    Item
    {
        id: helpOverlay
        objectName: "helpOverlay"
        z: 99
        visible: trackViewRoot.helpOpen && trackManager && trackManager.roleMode
        // R402_OVERLAY_IN: as SETUP
        onVisibleChanged: if (visible && trackViewRoot.animate) helpIn.restart()
        ParallelAnimation
        {
            id: helpIn
            OpacityAnimator { target: helpOverlay; from: 0; to: 1; duration: 200; easing.type: Easing.OutQuad }
            ScaleAnimator { target: helpOverlay; from: 0.97; to: 1; duration: 200; easing.type: Easing.OutCubic }
        }
        x: setupLoader.x
        y: setupLoader.y
        width: setupLoader.width
        height: setupLoader.height
        // the page column under it: track, gap, deck, gap, footer
        readonly property real waveH: trackViewRoot.height - y - 2 * trackViewRoot.gapB - trackViewRoot.deckH - trackViewRoot.footH
        readonly property real deckY: waveH + trackViewRoot.gapB
        readonly property real pad: Math.round(22 * trackViewRoot.ks)

        // TRACK_APP_HELPDJ_R627: the page shows through - each label sits on what it explains
        Rectangle { anchors.fill: parent; color: Qt.rgba(0.02, 0.02, 0.03, 0.74); radius: Math.round(14 * trackViewRoot.ks) }
        // a tap anywhere on the guide closes it
        TouchInput { onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.helpOpen = false } }
        readonly property real tagH: Math.max(30, Math.round(trackViewRoot.rowH * 0.62))
        readonly property real tagPx: trackViewRoot.fs(13)

        // ---- the track: what it does, how a flag is put right, and the one thing a DJ does up there: LAST TRACK
        Column
        {
            anchors.horizontalCenter: parent.horizontalCenter
            // TRACK_APP_MIXVIEW_R704: clear of the WAVE / MIX line under it (a low page)
            y: Math.min(Math.max(helpOverlay.pad, (helpOverlay.waveH - height) / 2),
                        rail.y + (rail.height - helpOverlay.tagH) / 2 - height - Math.round(8 * trackViewRoot.ks))
            spacing: Math.round(10 * trackViewRoot.ks)
            HelpTag
            {
                objectName: "helpDj:track"
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(helpOverlay.width - 2 * helpOverlay.pad, Math.round(620 * trackViewRoot.ks))
                height: helpOverlay.tagH * 1.25
                head: qsTr("THE TRACK")
                body: qsTr("The lights read the music by themselves - nothing to do here.")
                px: helpOverlay.tagPx
            }
            HelpTag
            {
                // TRACK_APP_LIVEDECK_R702: what a finger does on the wave
                objectName: "helpDj:flags"
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(helpOverlay.width - 2 * helpOverlay.pad, Math.round(620 * trackViewRoot.ks))
                height: helpOverlay.tagH * 1.25
                head: qsTr("A SECTION IS WRONG?")
                body: waveDeck.mixShows ? qsTr("Two songs show: tap MIX to get the flags back.")      // TRACK_APP_MIXVIEW_R704
                                        : qsTr("Tap its flag and pick the right one. Hold the wave for a new flag.")
                px: helpOverlay.tagPx
            }
            HelpTag
            {
                objectName: "helpDj:last"
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(helpOverlay.width - 2 * helpOverlay.pad, Math.round(620 * trackViewRoot.ks))
                height: helpOverlay.tagH * 1.25
                arrow: "\u25B2"
                head: qsTr("LAST SONG OF THE NIGHT")
                // TRACK_APP_FIX_R701: ten minutes before the engine's closing time (New Year's night is an hour later), read as HELP opens
                body: qsTr("Tap LAST TRACK twice - up top, it shows from %1.").arg(from)
                readonly property string from:
                {
                    var at = (trackViewRoot.helpOpen && trackEngine && trackEngine.lastTrackCloseAt ? trackEngine.lastTrackCloseAt : "03:00").split(":")
                    var m = (Number(at[0]) * 60 + Number(at[1]) + 24 * 60 - 10) % (24 * 60)
                    return ("0" + Math.floor(m / 60)).slice(-2) + ":" + ("0" + (m % 60)).slice(-2)
                }
                px: helpOverlay.tagPx
            }
        }

        // TRACK_APP_MIXVIEW_R704: the wave's two buttons, beside them (what stands there else is a warning or UNDO)
        HelpTag
        {
            objectName: "helpDj:wave"
            visible: rail.tools === true
            x: rail.x + railLeft.x + mixToggle.x + mixToggle.width + Math.round(14 * trackViewRoot.ks)
            y: rail.y + (rail.height - height) / 2
            width: Math.min(helpOverlay.width - x - helpOverlay.pad, Math.round(760 * trackViewRoot.ks))
            height: helpOverlay.tagH
            arrow: "\u25C0"; px: helpOverlay.tagPx
            body: qsTr("WAVE - two ways to draw the track.  MIX - both songs show while you mix")
        }

        // >>> R707 HELP RIG --------------------------------------------------------------------------------------------
        Repeater
        {
            // the lamps' rows are told by the first four: the name, the switch, the fader, the icon
            readonly property real nameX: rigCard.inX + trackViewRoot.padW + trackViewRoot.cg
            readonly property real swX: rigCard.inX + rigCard.inW - trackViewRoot.trimW - trackViewRoot.cg - trackViewRoot.swW
            readonly property real trimX: rigCard.inX + rigCard.inW - trackViewRoot.trimW
            // TRACK_APP_LASERSWITCH_R712: the animation laser's row (0: there is none)
            readonly property int laserRow: { for (var i = 0; i < rigCard.groupRows.length && i < 5; i++) if (rigCard.groupRows[i].ani === true) return 2 + i; return 0 }
            model: [
                { k: "master", r: 0, x: rigCard.inX, w: rigCard.inW,       a: "", n: qsTr("MASTER DIMMER"), t: qsTr("all the light at once") },
                { k: "next",   r: 1, x: rigCard.inX, w: swX - rigCard.inX - trackViewRoot.cg, a: "", n: qsTr("THE NEXT SECTION"), t: qsTr("and its lamps, below") },
                { k: "picks",  r: 1, x: swX, w: rigCard.inX + rigCard.inW - swX, a: "", n: "", t: qsTr("green: the engine picks - gold: you did, tap to give it back") },
                { k: "name",   r: 2, x: nameX, w: swX - trackViewRoot.cg - nameX, a: "", n: "", t: qsTr("tap: in or out of the next section") },
                { k: "switch", r: laserRow === 3 ? 2 : 3, x: trimX, w: trackViewRoot.trimW,     a: "\u25C0", n: "", t: qsTr("on or off, all night") },
                { k: "fader",  r: laserRow === 4 ? 5 : 4, x: trimX, w: trackViewRoot.trimW,     a: "", n: "", t: qsTr("how bright") },
                { k: "flash",  r: 5, x: nameX, w: swX - trackViewRoot.cg - nameX, a: "\u25C0", n: "", t: qsTr("hold: flash it") }
            ].concat(laserRow > 0 ? [ { k: "laser", r: laserRow, x: swX, w: rigCard.inX + rigCard.inW - swX, a: "", n: "", t: qsTr("ENGINE: it picks the laser itself  \u00B7  CONTROL: you play it. Off at start") } ] : [])
            HelpOn
            {
                objectName: "helpDj:rig:" + modelData.k
                visible: modelData.k === "master" || rigCard.rows > 0        // no rig loaded: MASTER stands alone
                card: rigCard; at: modelData.x; wide: modelData.w; row: modelData.r
                arrow: modelData.a; head: modelData.n; body: modelData.t; lines: modelData.k === "picks" || modelData.k === "laser" ? 3 : 2
                tone: modelData.k === "picks" ? trackViewRoot.cGold : "transparent"
            }
        }
        // <<< R707 HELP RIG --------------------------------------------------------------------------------------------

        // >>> R707 HELP LOOK -------------------------------------------------------------------------------------------
        Repeater
        {
            model: [
                { k: "all",     r: 0, n: 1, x: lookCard.inX, w: soloRow.types.length > 0 ? lookCard.labW + lookCard.cg + lookCard.autoW : lookCard.inW, h: qsTr("ALL AUTO"), t: qsTr("gives it all back, SPEED and your lamps too") },
                { k: "solo",    r: 0, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("SOLO"), t: qsTr("only these lamps until the next section, one type or more  \u00B7  tap again: off") },
                { k: "energy",  r: 1, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("ENERGY"), t: qsTr("how wild the show is: up for the peak, down to calm the room") },
                { k: "green",   r: 2, n: 1, x: lookCard.autoX, w: lookCard.autoW, h: "", t: qsTr("green: the lights have it") },
                { k: "section", r: 2, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("SECTION"), t: qsTr("force one right now  \u00B7  BREAK: the strobe lamps rest") },
                { k: "page",    r: 3, n: 1, x: lookCard.cX, w: lookCard.cW, h: trackViewRoot.posPage === "bars" ? qsTr("BARS") : trackViewRoot.posPage === "laser" ? qsTr("LASER") : qsTr("HEADS"),
                  // TRACK_APP_FIX_R701: the page that shows
                  t: trackViewRoot.posPage === "bars" ? qsTr("the laser bars on, aimed or in a chase, by hand  \u00B7  tap BARS for LASER and HEADS")
                     : trackViewRoot.posPage === "laser" ? qsTr("the animation laser on, and the look it plays  \u00B7  tap LASER for HEADS and BARS")
                     : qsTr("hold the moving heads still  \u00B7  tap HEADS for BARS and LASER") },
                { k: "gold",    r: 4, n: 2, x: lookCard.autoX, w: lookCard.autoW, h: "", t: qsTr("gold: you have it - tap to give it back") },
                { k: "colour",  r: 4, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("COLOUR"), t: controlCard.two ? qsTr("tap a few to make your own mix  \u00B7  in CONTROL: drag one into the room") : qsTr("tap a few to make your own mix") },
                { k: "speed",   r: 5, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("FADE / CHASE  \u00B7  SPEED"), t: qsTr("how the colours change, and how fast everything moves  \u00B7  2\u00D7: the chases twice as fast too") },
                { k: "haze",    r: 6, n: 1, x: lookCard.cX, w: lookCard.cW, h: qsTr("HAZE  \u00B7  FAN"), t: qsTr("the haze machine and its fan") }
            ]
            HelpOn
            {
                objectName: "helpDj:look:" + modelData.k
                card: lookCard; at: modelData.x; wide: modelData.w; row: modelData.r; rows: modelData.n; lines: 5
                visible: modelData.k === "haze" ? !!trackEngine && trackEngine.hazeAvailable          // no hazer: the row is empty
                         : modelData.k !== "solo" || soloRow.types.length > 0
                tone: modelData.k === "all" || modelData.k === "green" ? trackViewRoot.cGreen : modelData.k === "gold" ? trackViewRoot.cGold : "transparent"
                head: modelData.h; body: modelData.t
            }
        }
        // TRACK_APP_CONTROL_R711: the button in the bottom line
        HelpTag
        {
            objectName: "helpDj:control"
            visible: controlCard.has
            x: controlCard.doorX; width: controlCard.doorW
            y: helpOverlay.deckY + trackViewRoot.deckH + Math.round(0.4 * trackViewRoot.gapB); height: helpOverlay.height - y
            head: qsTr("CONTROL"); body: controlCard.three ? qsTr("play the light by hand: LAMPS, PLACES, HANDS") : controlCard.two ? qsTr("play the light by hand: LAMPS, PLACES") : qsTr("play the light with your fingers")
            px: trackViewRoot.ts(12); headSpacing: 0.04
        }
        // TRACK_APP_HANDS_R714: opened from CONTROL's third page: what its keys do, in the card's place
        TrackControlHelp
        {
            objectName: "helpHands"
            host: controlCard
            visible: controlCard.up && controlCard.threeUp
            x: controlCard.doorX; y: helpOverlay.deckY; width: controlCard.width; height: trackViewRoot.deckH
        }
        // <<< R707 HELP LOOK -------------------------------------------------------------------------------------------

        // >>> R707 HELP LIVE -------------------------------------------------------------------------------------------
        Repeater
        {
            // c: 0 left half, 1 right half, 2 the whole width, 3 4 5 the thirds; y: the card's own rows, one each
            model: [
                { k: "undo",   c: 0, y: 0, n: qsTr("UNDO"),         t: qsTr("last look back") },
                { k: "next",   c: 1, y: 0, n: qsTr("NEXT LOOK"),    t: qsTr("a new look") },
                { k: "hold",   c: 3, y: 1, n: qsTr("HOLD"),         t: qsTr("keep the look"), s: qsTr("keep it") },
                { k: "freeze", c: 4, y: 1, n: qsTr("FREEZE"),       t: qsTr("hold: all stands still"), s: qsTr("all still") },
                { k: "calm",   c: 5, y: 1, n: qsTr("CALM"),         t: qsTr("for 16 bars"), s: qsTr("16 bars") },
                { k: "pump",   c: 2, y: 2, n: qsTr("PUMP"),         t: qsTr("hold or tap: these lamps stop pumping") },
                { k: "stut",   c: 2, y: 3, n: qsTr("STUTTER"),      t: qsTr("hold: the light chops") },
                { k: "hit",    c: 2, y: 4, n: qsTr("DROP HIT"),     t: qsTr("tap: flash, strobe, dark or thunder on the next drop") },
                { k: "bo",     c: 2, y: 5, n: qsTr("BLACKOUT"),     t: qsTr("hold: dark  \u00B7  slide off: stays dark") },
                { k: "fw",     c: 0, y: 6, n: qsTr("FLASH WHITE"),  t: qsTr("while held") },
                { k: "fc",     c: 1, y: 6, n: qsTr("FLASH COLOUR"), t: qsTr("while held") }
            ]
            HelpOn
            {
                objectName: "helpDj:live:" + modelData.k
                card: liveCard; row: modelData.y
                at: liveCard.inX + (modelData.c === 1 ? liveCard.halfW + trackViewRoot.g : modelData.c > 3 ? (modelData.c - 3) * (liveCard.thirdW + trackViewRoot.g) : 0)
                wide: modelData.c > 2 ? liveCard.thirdW : modelData.c === 2 || (modelData.k === "fw" && !trackViewRoot.trackApp) ? liveCard.inW : liveCard.halfW
                ay: deck.rowY(modelData.y)
                ah: trackViewRoot.rowH
                visible: modelData.k !== "fc" || trackViewRoot.trackApp
                head: modelData.n; body: modelData.s && !liveCard.thirdIcons ? modelData.s : modelData.t       // (one line beside each other on a small screen)
            }
        }
        // <<< R707 HELP LIVE -------------------------------------------------------------------------------------------

        // ---- how to close it
        Rectangle
        {
            id: helpClose
            // over the bottom line, which goes on behind it - beside CONTROL's line, when that is there
            x: Math.round(Math.max((parent.width - width) / 2, controlCard.has ? controlCard.doorX + controlCard.doorW + trackViewRoot.gapB : 0))
            y: helpOverlay.deckY + trackViewRoot.deckH + Math.round((helpOverlay.height - helpOverlay.deckY - trackViewRoot.deckH - height) / 2)
            width: closeWords.implicitWidth + 2 * Math.round(22 * trackViewRoot.ks); height: closeWords.implicitHeight + Math.round(8 * trackViewRoot.ks)
            radius: trackViewRoot.tileR; color: trackViewRoot.cWell
            Text
            {
                id: closeWords
                anchors.centerIn: parent
                text: qsTr("Tap anywhere to close")
                color: trackViewRoot.cGold; font.bold: true; font.pixelSize: trackViewRoot.ts(13); font.letterSpacing: trackViewRoot.ts(13) * 0.12
            }
        }
    }

    // the classic slot setup, for a show without roles
    Rectangle
    {
        anchors.fill: setupLoader
        z: 100
        visible: trackViewRoot.setupOpen && trackManager && !trackManager.roleMode
        color: trackViewRoot.cCard
        radius: 8
        Flickable
        {
            anchors.fill: parent
            anchors.margins: 8
            contentHeight: setupCol.height
            clip: true

            Column
            {
                id: setupCol
                width: parent.width
                spacing: 5

                Row
                {
                    spacing: 8
                    Item { width: 130; height: 26 }
                    Repeater
                    {
                        model: trackViewRoot.states
                        Text { width: 190; text: modelData.toUpperCase(); color: trackViewRoot.markerColor(modelData); font.bold: true; font.pixelSize: 14 }
                    }
                    Text { width: 150; text: qsTr("Folder"); color: trackViewRoot.cMute; font.pixelSize: 14 }
                    Text { width: 40; text: qsTr("spd"); color: trackViewRoot.cMute; font.pixelSize: 14 }
                }

                Repeater
                {
                    model: trackManager ? trackManager.slotCount : 0
                    Row
                    {
                        property int slotIndex: index
                        spacing: 8
                        Text
                        {
                            width: 130; height: 34
                            verticalAlignment: Text.AlignVCenter
                            text: trackManager ? trackManager.slotName(slotIndex) : ""
                            color: trackViewRoot.cText
                            font.pixelSize: 15
                        }
                        Repeater
                        {
                            model: trackViewRoot.states
                            Row
                            {
                                property string stateName: modelData
                                width: 190
                                spacing: 4
                                CheckBox
                                {
                                    id: rndBox
                                    width: 32; height: 34
                                    checked: trackManager ? trackManager.lookRandom(stateName, parent.parent.slotIndex) : false
                                    onToggled: trackManager.setLookRandom(stateName, parent.parent.slotIndex, checked)
                                }
                                ComboBox
                                {
                                    width: 150; height: 34
                                    enabled: !rndBox.checked
                                    model: trackManager ? trackManager.slotFunctions(parent.parent.slotIndex) : []
                                    textRole: "name"
                                    Component.onCompleted:
                                    {
                                        if (!trackManager) return
                                        var fid = trackManager.lookFunction(parent.stateName, parent.parent.slotIndex)
                                        for (var i = 0; i < model.length; i++)
                                            if (model[i].id === fid) { currentIndex = i; return }
                                        currentIndex = -1
                                    }
                                    onActivated:
                                    {
                                        var e = model[currentIndex]
                                        if (e !== undefined)
                                            trackManager.setLookFunction(parent.stateName, parent.parent.slotIndex, e.id)
                                    }
                                }
                            }
                        }
                        ComboBox
                        {
                            width: 150; height: 34
                            model: trackManager ? trackManager.folderList() : []
                            textRole: "name"
                            Component.onCompleted:
                            {
                                if (!trackManager) return
                                var f = trackManager.slotFolder(parent.slotIndex)
                                for (var i = 0; i < model.length; i++)
                                    if (model[i].path === f) { currentIndex = i; return }
                                currentIndex = 0
                            }
                            onActivated:
                            {
                                var e = model[currentIndex]
                                if (e !== undefined)
                                    trackManager.setSlotFolder(parent.slotIndex, e.path)
                            }
                        }
                        CheckBox
                        {
                            width: 40; height: 34
                            checked: trackManager ? trackManager.slotFollowsSpeed(parent.slotIndex) : false
                            onToggled: trackManager.setSlotFollowsSpeed(parent.slotIndex, checked)
                        }
                    }
                }

                Row
                {
                    spacing: 8
                    Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("BPM range") + ":"; color: trackViewRoot.cMute; font.pixelSize: 14 }
                    SpinBox { height: 34; from: 40; to: 300; value: trackManager ? trackManager.bpmLow : 80; onValueModified: trackManager.bpmLow = value }
                    SpinBox { height: 34; from: 40; to: 300; value: trackManager ? trackManager.bpmHigh : 140; onValueModified: trackManager.bpmHigh = value }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: "    " + qsTr("Quantize") + ":"; color: trackViewRoot.cMute; font.pixelSize: 14 }
                    ComboBox
                    {
                        width: 90; height: 34
                        model: [ 1, 2, 4, 8, 16, 32 ]
                        currentIndex:
                        {
                            var q = trackManager ? trackManager.quantize : 1
                            var opts = [ 1, 2, 4, 8, 16, 32 ]
                            var idx = opts.indexOf(q)
                            return idx < 0 ? 0 : idx
                        }
                        onActivated: trackManager.quantize = model[currentIndex]
                    }
                }

                Text
                {
                    text: qsTr("Running") + ": " + (trackManager ? trackManager.runningLook : "")
                    color: trackViewRoot.cMute
                    font.pixelSize: 14
                }
            }
        }
    }

    // ================================================= R486_MI_PAGE: MIDI LEARN
    // Tobias 10-20/21 ("midi mapping til faders og knapper", mockups 2-5 approved 10-21):
    // LEARN dims the page, outlines every control a controller can drive (their
    // objectNames are the manager's targets) and covers the top bar with the banner -
    // a tap picks a control, nothing on the page acts. The manager does the rest
    // (track_runtime/midimap.inc.cpp). TRACK_APP_MIDIMARK_R705: outside LEARN the marks are
    // the controls' own (MidiMark / MidiGhost); the layer here is LEARN's alone.
    readonly property bool midiLearnOn: trackManager ? trackManager.midiLearn === true : false
    // the learned controls, by name: { t, tag, here, at, held ... } - outside LEARN only those whose controller is here now
    property var midiOf: ({})
    property string midiSaid: ""
    function midiRead()
    {
        var o = ({}), said = ""
        if (trackManager && (midiLearnOn || trackManager.midiHere === true))
        {
            var maps = trackManager.midiMappings || []
            for (var i = 0; i < maps.length; i++)
            {
                // a copy: an entry of the manager's list itself goes on changing under the page, without a word
                var m = { t: maps[i].t, tag: maps[i].tag, fader: maps[i].fader === true, here: maps[i].here === true,
                          held: maps[i].held === true, at: maps[i].at !== undefined ? maps[i].at : -1 }
                if (!midiLearnOn && !m.here) continue
                o[m.t] = m
                // (where a fader stands matters to a ghost and to LEARN - not while it has its control and moves it)
                said += m.t + "|" + m.tag + "|" + m.here + "|" + m.held + "|" + (midiLearnOn || (m.fader && !m.held) ? m.at : "") + ";"
            }
        }
        if (said === midiSaid) return
        midiSaid = said
        midiOf = o
    }
    // the screen's own hand (or AUTO) moved a fader the controller had: it has let go - asked for once it has settled
    function midiMoved(name) { var m = midiOf[name]; if (m !== undefined && m.held === true) midiReadLater.restart() }
    Timer { id: midiReadLater; interval: 250; onTriggered: trackViewRoot.midiRead() }
    onMidiLearnOnChanged: { midiRead(); midiScanLater.restart() }
    Component.onCompleted: midiRead()

    // LEARN: where the learnable controls are - [ { t, x, y, w, h, fader } ]
    property var midiRects: []
    property string midiPlaced: ""
    function midiScan()
    {
        var out = [], placed = ""
        if (trackManager && midiLearnOn)
        {
            var targets = trackManager.midiTargets()
            var want = ({})
            for (var i = 0; i < targets.length; i++) want[targets[i].t] = targets[i]
            var walk = function(it)
            {
                if (!it || it === midiLayer || it === setupLoader || !it.visible) return
                var n = it.objectName
                if (n !== "" && want[n] !== undefined && it.width > 0 && it.height > 0)
                {
                    var p = it.mapToItem(midiLayer, 0, 0)
                    out.push({ t: n, x: p.x, y: p.y, w: it.width, h: it.height, r: it.radius || Math.round(6 * trackViewRoot.ks), fader: want[n].kind === 0 })
                    placed += n + "|" + p.x + "|" + p.y + "|" + it.width + "|" + it.height + ";"
                }
                var c = it.children
                for (var k = 0; k < c.length; k++) walk(c[k])
            }
            walk(trackViewRoot)
        }
        if (placed === midiPlaced) return
        midiPlaced = placed
        midiRects = out
    }
    function midiPick(x, y)
    {
        if (controlCard.learnTap(midiLayer, x, y)) return      // TRACK_APP_CONTROL_R711
        // the smallest outline under the finger
        var best = null
        for (var i = 0; i < midiRects.length; i++)
        {
            var r = midiRects[i]
            if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h && (!best || r.w * r.h < best.w * best.h))
                best = r
        }
        if (best) trackManager.midiSelect(best.t)
        else trackManager.midiCancel()
    }
    Timer { id: midiScanLater; interval: 60; onTriggered: trackViewRoot.midiScan() }
    // the outlines follow the page: its size, the manager's list, and every 3 s while shown
    Timer { interval: 3000; repeat: true; running: trackViewRoot.midiLearnOn; onTriggered: trackViewRoot.midiScan() }
    Connections
    {
        target: trackManager
        ignoreUnknownSignals: true
        function onMidiChanged() { trackViewRoot.midiRead() }
        // TRACK_APP_MIDIPAGES_R661: a learned page button - HEADS > BARS > LASER, as a tap on it
        function onMidiPage()
        {
            if (trackViewRoot.trackApp)
                trackViewRoot.posPage = trackViewRoot.posPage === "heads" ? "bars"
                                        : (trackViewRoot.posPage === "bars" ? "laser" : "heads")
        }
    }
    Connections
    {
        target: trackViewRoot
        // R486_MI_LEAVE: SETUP or HELP opening ends LEARN
        function onSetupOpenChanged() { if (trackViewRoot.setupOpen && trackViewRoot.midiLearnOn) trackManager.midiLearnStop(); midiScanLater.restart() }
        function onHelpOpenChanged() { if (trackViewRoot.helpOpen && trackViewRoot.midiLearnOn) trackManager.midiLearnStop(); midiScanLater.restart() }
        function onPosPageChanged() { midiScanLater.restart() }        // TRACK_APP_FIX_R701: HEADS' marks stood on BARS' tiles for up to 3 s
        function onWidthChanged() { midiScanLater.restart() }
        function onHeightChanged() { midiScanLater.restart() }
    }
    Connections { target: controlCard; function onShownChanged() { midiScanLater.restart() } function onWaitsChanged() { midiScanLater.restart() } function onTwoUpChanged() { midiScanLater.restart() } function onThreeUpChanged() { midiScanLater.restart() } }      // TRACK_APP_CONTROL_R711
    Item
    {
        id: midiLayer
        objectName: "midiLayer"
        anchors.fill: parent
        z: 950
        readonly property bool learning: trackViewRoot.midiLearnOn
        readonly property var banner: trackManager && trackManager.midiBanner ? trackManager.midiBanner : ({})
        readonly property string sel: trackManager && trackManager.midiLearnTarget ? trackManager.midiLearnTarget : ""
        readonly property var selRect:
        {
            for (var i = 0; i < trackViewRoot.midiRects.length; i++)
                if (trackViewRoot.midiRects[i].t === sel) return trackViewRoot.midiRects[i]
            return null
        }
        readonly property real dim: !learning ? 0 : (selRect ? 0.6 : 0.35)
        readonly property real bannerH: trackViewRoot.topM + trackViewRoot.topH
        visible: learning

        // LEARN: nothing under it takes a finger or a mouse - a tap picks a control
        TouchInput
        {
            objectName: "midiCatch"
            enabled: midiLayer.learning
            onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.midiPick(x, y) }
        }
        // the dim, with a hole for the picked control
        Rectangle { visible: midiLayer.dim > 0 && !midiLayer.selRect; anchors.fill: parent; color: "#000000"; opacity: midiLayer.dim }
        Repeater
        {
            model: midiLayer.dim > 0 && midiLayer.selRect ? 4 : 0
            Rectangle
            {
                // whole pixels: on parts of one two of the four overlap in a dark line across the page
                readonly property var r: midiLayer.selRect
                readonly property rect s: r === null ? Qt.rect(0, 0, 0, 0) : Qt.rect(Math.round(r.x), Math.round(r.y), Math.round(r.x + r.w) - Math.round(r.x), Math.round(r.y + r.h) - Math.round(r.y))
                color: "#000000"; opacity: midiLayer.dim
                x: index === 1 ? s.x + s.width + 3 : 0
                y: index === 0 ? 0 : index === 3 ? s.y + s.height + 3 : s.y - 3
                width: index === 0 || index === 3 ? parent.width : index === 1 ? Math.max(0, parent.width - s.x - s.width - 3) : Math.max(0, s.x - 3)
                height: index === 0 ? Math.max(0, s.y - 3) : index === 3 ? Math.max(0, parent.height - s.y - s.height - 3) : s.height + 6
            }
        }
        // the waveform's card learns nothing: darker than the controls under it
        Rectangle
        {
            visible: midiLayer.learning && trackViewRoot.midiRects.length > 0
            y: midiLayer.bannerH; width: controlCard.shown ? controlCard.x : parent.width; height: Math.max(0, midiLayer.deckY - y)
            color: "#000000"; opacity: 0.45
        }
        // (TRACK_APP_CONTROL2_R713: CONTROL stands up through it, and all of that can be learned)
        Rectangle
        {
            visible: midiLayer.learning && trackViewRoot.midiRects.length > 0 && controlCard.shown
            x: controlCard.x + controlCard.width; y: midiLayer.bannerH; width: parent.width - x; height: Math.max(0, controlCard.y - y - trackViewRoot.gapB / 2)      // (TRACK_APP_COLOURS_R727: the colours under it can be learned)
            color: "#000000"; opacity: 0.45
        }
        Rectangle
        {
            visible: midiLayer.learning && trackViewRoot.midiRects.length > 0 && controlCard.shown
            x: controlCard.x; y: midiLayer.bannerH; width: controlCard.width; height: Math.max(0, controlCard.y - y - trackViewRoot.gapB / 2)
            color: "#000000"; opacity: 0.45
        }
        readonly property real deckY: trackViewRoot.midiRects.length > 0 ? deck.mapToItem(midiLayer, 0, 0).y - trackViewRoot.gapB / 2 : 0

        // TRACK_APP_MIDIMARK_R705: a thin line round what can be learned; learned = a full blue line and its knob or pad
        // on a tag INSIDE the control, where its mark sits outside LEARN (it stood on the neighbour above). Its controller
        // not here: the tag is hollow. A knob that moves lights the control it has
        Repeater
        {
            model: midiLayer.learning ? trackViewRoot.midiRects : []
            Item
            {
                id: lm
                objectName: "midiLearnMark:" + modelData.t
                readonly property var row: trackViewRoot.midiOf[modelData.t]
                readonly property bool mapped: row !== undefined
                readonly property bool picked: modelData.t === midiLayer.sel
                readonly property bool learned: midiLayer.banner.kind === 2 && midiLayer.banner.t === modelData.t
                readonly property bool back: midiLayer.sel !== "" && !picked          // another one is waiting
                readonly property bool brief: tagFull.advanceWidth + trackViewRoot.fs(8) + 2 * Math.round(5 * trackViewRoot.ks) > modelData.w     // DROP HIT's kinds, STUTTER's rates, eight colours
                TextMetrics { id: tagFull; font: tagT.font; text: lm.mapped ? lm.row.tag : "" }
                readonly property int at: row !== undefined && row.at !== undefined ? row.at : -1
                property bool heard: false
                property bool made: false
                Component.onCompleted: made = true
                onAtChanged: if (made && mapped && at >= 0) { heard = true; lmHeard.restart() }
                Timer { id: lmHeard; interval: 700; onTriggered: lm.heard = false }
                readonly property color c: picked ? "#E3B44F" : learned ? "#6ECD82" : back ? "#2B5678" : heard && mapped ? "#FFFFFF" : "#4FA3E3"
                x: modelData.x; y: modelData.y; width: modelData.w; height: modelData.h
                Rectangle
                {
                    anchors.fill: parent; anchors.margins: lm.picked ? -3 : 0
                    radius: modelData.r + (lm.picked ? 3 : 0); color: "transparent"
                    border.width: lm.picked || lm.learned ? 3 : lm.mapped ? 2 : 1
                    border.color: lm.mapped || lm.picked || lm.learned || lm.back ? lm.c : "#8CC4F0"
                    opacity: lm.mapped || lm.picked || lm.learned ? 1 : 0.6
                }
                Rectangle
                {
                    objectName: "midiTag:" + modelData.t
                    readonly property bool hollow: lm.row !== undefined && lm.row.here !== true
                    visible: lm.mapped
                    x: Math.round(5 * trackViewRoot.ks)
                    y: modelData.h < 44 ? 1 : Math.round(4 * trackViewRoot.ks)      // six lamps: the rows are lower
                    width: tagT.implicitWidth + trackViewRoot.fs(8); height: Math.round(tagT.font.pixelSize * 1.35)
                    radius: 3
                    color: hollow ? "#0C1620" : lm.c
                    border.width: hollow ? 1 : 0; border.color: lm.c
                    Text
                    {
                        id: tagT
                        anchors.centerIn: parent
                        text: !lm.mapped ? "" : lm.brief ? lm.row.tag.replace("NOTE ", "N").replace(" ", "") : lm.row.tag
                        color: parent.hollow ? Qt.lighter(lm.c, 1.2) : lm.back ? "#9DBAD6" : "#0A1622"
                        font.bold: true; font.pixelSize: trackViewRoot.fs(12)
                    }
                }
            }
        }
        // the banner over the top bar (SHOW / LAST TRACK cannot be hit while learning)
        Rectangle
        {
            objectName: "midiBanner"
            visible: midiLayer.learning
            x: 0; y: 0; width: parent.width; height: midiLayer.bannerH
            readonly property int kind: midiLayer.banner.kind !== undefined ? midiLayer.banner.kind : 0
            color: kind === 2 ? "#16331F" : (kind === 1 || kind === 3) ? "#33280F" : "#14324F"
            TouchInput { }                       // the top bar under it takes nothing
            Rectangle
            {
                id: midiChip
                x: trackViewRoot.fs(14); anchors.verticalCenter: parent.verticalCenter
                width: midiChipT.implicitWidth + trackViewRoot.fs(22); height: trackViewRoot.fs(32); radius: 4
                color: parent.kind === 2 ? "#6ECD82" : (parent.kind === 1 || parent.kind === 3) ? "#E3B44F" : "#4FA3E3"
                Text { id: midiChipT; anchors.centerIn: parent; text: parent.parent.kind === 2 ? qsTr("LEARNED") : qsTr("MIDI LEARN"); color: "#0A1622"; font.bold: true; font.pixelSize: trackViewRoot.fs(14); font.letterSpacing: 1.5 }
            }
            Column
            {
                anchors.left: midiChip.right; anchors.leftMargin: trackViewRoot.fs(18); anchors.verticalCenter: parent.verticalCenter
                width: midiBtns.x - x - trackViewRoot.fs(16)
                spacing: trackViewRoot.fs(3)
                Text { objectName: "midiBannerText"; width: parent.width; elide: Text.ElideRight; text: midiLayer.banner.text || ""; color: "#FFFFFF"; font.bold: true; font.pixelSize: trackViewRoot.fs(18) }
                Text { width: parent.width; elide: Text.ElideRight; visible: text !== ""; text: midiLayer.banner.sub || ""; color: "#A9C3DA"; font.pixelSize: trackViewRoot.fs(13) }
            }
            Row
            {
                id: midiBtns
                anchors.right: parent.right; anchors.rightMargin: trackViewRoot.fs(14); anchors.verticalCenter: parent.verticalCenter
                spacing: trackViewRoot.fs(10)
                Repeater
                {
                    model: midiLayer.sel !== "" ? [ { t: qsTr("CANCEL"), n: "midiCancel", primary: false } ]
                         : (trackManager && trackManager.midiCanUndo ? [ { t: qsTr("UNDO"), n: "midiUndo", primary: false }, { t: qsTr("DONE"), n: "midiDone", primary: true } ]
                                                                    : [ { t: qsTr("DONE"), n: "midiDone", primary: true } ])
                    Rectangle
                    {
                        objectName: modelData.n
                        width: Math.max(trackViewRoot.fs(120), bT.implicitWidth + trackViewRoot.fs(36)); height: Math.max(44, trackViewRoot.fs(48)); radius: 6
                        color: modelData.primary ? "#FFFFFF" : "transparent"
                        border.width: modelData.primary ? 0 : 1.5; border.color: "#A9C3DA"
                        Text { id: bT; anchors.centerIn: parent; text: modelData.t; color: modelData.primary ? "#0A1622" : "#FFFFFF"; font.bold: true; font.pixelSize: trackViewRoot.fs(14); font.letterSpacing: 1.5 }
                        TouchInput
                        {
                            onReleasedAt: (x, y, inside) =>
                            {
                                if (!inside || !trackManager) return
                                if (modelData.n === "midiCancel") trackManager.midiCancel()
                                else if (modelData.n === "midiUndo") trackManager.midiUndo()
                                else trackManager.midiLearnStop()
                            }
                        }
                    }
                }
            }
        }
    }

    // SAVED_LOOKS: approved UI.
    Rectangle
    {
        id: savedPanel
        objectName: "savedLooksPanel"
        visible: trackViewRoot.savedFavoritesOpen && trackViewRoot.setupOpen
        z: 900
        x: trackViewRoot.mx; y: trackViewRoot.topH + trackViewRoot.g
        width: parent.width - 2 * x; height: parent.height - y
        color: trackViewRoot.cCard; radius: Math.round(12 * trackViewRoot.ks)
        MouseArea { anchors.fill: parent }
        readonly property real pad: trackViewRoot.cardPad + 6
        Text
        {
            x: savedPanel.pad; y: savedPanel.pad
            text: "SETUP / SAVED LOOKS"; color: trackViewRoot.cMute
            font.pixelSize: trackViewRoot.fs(12); font.bold: true; font.letterSpacing: 1
        }
        Text
        {
            x: savedPanel.pad; y: savedPanel.pad + 36 * trackViewRoot.ks
            text: "Your saved looks"; color: trackViewRoot.cText
            font.pixelSize: trackViewRoot.fs(30); font.bold: true
        }
        Text
        {
            x: savedPanel.pad; y: savedPanel.pad + 86 * trackViewRoot.ks
            width: savedPanel.width - 2 * savedPanel.pad
            text: "Tap thumbs up while a look plays to save it here."
            color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(15)
        }
        Btn
        {
            x: parent.width - savedPanel.pad - width; y: savedPanel.pad + 32 * trackViewRoot.ks
            width: 136 * trackViewRoot.kw; height: trackViewRoot.rowH
            text: "BACK"; icon: "revert"
            onTapped: trackViewRoot.savedFavoritesOpen = false
        }
        Text {
            x: savedPanel.pad; y: savedPanel.pad + 150 * trackViewRoot.ks
            visible: trackViewRoot.savedRows.length === 0
            text: "No saved looks yet. Tap thumbs up while a look plays."
            color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(15)
        }
        Flickable
        {
            objectName: "savedLooksScroll"
            x: savedPanel.pad; y: savedPanel.pad + 145 * trackViewRoot.ks
            width: savedPanel.width - 2 * savedPanel.pad
            height: Math.max(60, savedPanel.height - y - savedPanel.pad - 48 * trackViewRoot.ks)
            contentWidth: width; contentHeight: savedColumn.height; clip: true
            boundsBehavior: Flickable.StopAtBounds; flickableDirection: Flickable.VerticalFlick
            Column {
                id: savedColumn
                width: parent.width; spacing: trackViewRoot.g
            Repeater
            {
                model: trackViewRoot.savedRows
                Rectangle
                {
                    width: parent.width; height: 126 * trackViewRoot.ks
                    color: trackViewRoot.cBtn; radius: Math.round(10 * trackViewRoot.ks)
                    Rectangle { x: 20 * trackViewRoot.ks; y: 24 * trackViewRoot.ks; width: 8 * trackViewRoot.ks; height: parent.height - 48 * trackViewRoot.ks; radius: 3; color: trackViewRoot.markerColor(modelData.section) }   // TRACK_APP_FIX_R701: its section's colour - it was blue on every look, a red one too
                    Text { x: 48 * trackViewRoot.ks; y: 19 * trackViewRoot.ks; width: parent.width - x - 310 * trackViewRoot.kw; elide: Text.ElideRight; text: modelData.name; color: trackViewRoot.cText; font.bold: true; font.pixelSize: trackViewRoot.fs(19) }
                    Rectangle
                    {
                        objectName: "savedSection:" + modelData.section.toUpperCase()
                        x: 48 * trackViewRoot.ks; y: 49 * trackViewRoot.ks
                        width: 104 * trackViewRoot.ks; height: 25 * trackViewRoot.ks
                        radius: 4; color: modelData.section.toUpperCase() === "DROP" ? "#402126" : (modelData.section.toUpperCase() === "BREAK" ? "#183148" : "#303039")
                        Text { anchors.centerIn: parent; text: modelData.section.toUpperCase(); color: modelData.section.toUpperCase() === "DROP" ? "#FF9299" : (modelData.section.toUpperCase() === "BREAK" ? "#7EC5FF" : "#C0C0CE"); font.bold: true; font.pixelSize: trackViewRoot.fs(12) }
                    }
                    Text { x: 166 * trackViewRoot.ks; y: 53 * trackViewRoot.ks; width: parent.width - x - 310 * trackViewRoot.kw; elide: Text.ElideRight; text: modelData.title; color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(13) }
                    Text { x: 48 * trackViewRoot.ks; y: 82 * trackViewRoot.ks; width: parent.width - x - 310 * trackViewRoot.kw; elide: Text.ElideRight; text: modelData.groups ? modelData.groups.join(" · ") : ""; color: "#C0C0C8"; font.pixelSize: trackViewRoot.fs(13) }
                    Btn
                    {
                        x: parent.width - width - 22 * trackViewRoot.ks; anchors.verticalCenter: parent.verticalCenter
                        width: 270 * trackViewRoot.kw; height: trackViewRoot.rowH
                        active: modelData.queued === true
                        enabled: modelData.canQueue === true
                        text: active ? "QUEUED · " + modelData.section.toUpperCase()
                                     : (enabled ? "USE NEXT " + modelData.section.toUpperCase() : modelData.reason || ("NO NEXT " + modelData.section.toUpperCase()))
                        icon: active ? "tick" : "play"; tone: trackViewRoot.cGreen
                        touchInputEnabled: false
                        TapHandler {
                            gesturePolicy: TapHandler.DragThreshold
                            onTapped: if (trackEngine) trackEngine.queueSavedLook(modelData.id)
                        }
                    }
                }
            }
        }
        }
        Text
        {
            x: savedPanel.pad; anchors.bottom: parent.bottom; anchors.bottomMargin: savedPanel.pad
            text: "Starts at the next matching section, then returns to AUTO. ENERGY stays where it is."
            color: trackViewRoot.cMute; font.pixelSize: trackViewRoot.fs(14)
        }
    }

    // SAVED_LOOKS: approved UI.
    MouseArea
    {
        id: recentSavedDismiss
        objectName: "recentSavedDismiss"
        x: 0; y: 0; height: parent.height; z: 700
        width: liveLeft                                    // TRACK_APP_LIVEFREE_R576: LIVE stays free
        property real liveLeft: parent.width
        onVisibleChanged: if (visible) liveLeft = trackViewRoot.liveLeftNow()
        visible: trackViewRoot.savedRecentOpen && !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
        onClicked: trackViewRoot.savedRecentOpen = false
    }
    Rectangle
    {
        id: recentPopup
        objectName: "recentSavedPopup"
        z: 701
        visible: trackViewRoot.savedRecentOpen && !trackViewRoot.setupOpen && !trackViewRoot.helpOpen
        width: Math.min(parent.width - 2 * trackViewRoot.mx, Math.max(340, 540 * trackViewRoot.kw))
        readonly property real pad: Math.max(12, 16 * trackViewRoot.ks)
        readonly property real itemH: Math.max(trackViewRoot.touchH, 70 * trackViewRoot.ks)
        readonly property real titleH: Math.max(32, 36 * trackViewRoot.ks)
        readonly property real footH: Math.max(44, 48 * trackViewRoot.ks)
        height: 2 * pad + titleH + (trackViewRoot.savedRecentEmpty ? 70 : Math.min(3, trackViewRoot.savedRecentRows.length) * itemH + Math.max(0,Math.min(3,trackViewRoot.savedRecentRows.length)-1) * trackViewRoot.g) + trackViewRoot.g + footH
        property point origin: Qt.point(0, 0)
        function align() { if (visible) origin = recentSavedButton.mapToItem(trackViewRoot, 0, recentSavedButton.height) }
        onVisibleChanged: if (visible) Qt.callLater(align)
        Connections {
            target: trackViewRoot
            function onWidthChanged() { Qt.callLater(recentPopup.align) }
            function onHeightChanged() { Qt.callLater(recentPopup.align) }
        }
        Connections { target: rail; function onYChanged() { Qt.callLater(recentPopup.align) } }
        x: Math.max(trackViewRoot.mx, Math.min(parent.width - width - trackViewRoot.mx, origin.x))
        y: Math.min(parent.height - height - trackViewRoot.mx, origin.y + trackViewRoot.g)
        color: "#17171D"; radius: Math.round(10 * trackViewRoot.ks)
        focus: visible
        Keys.onEscapePressed: trackViewRoot.savedRecentOpen = false
        MouseArea { anchors.fill: parent }
        Text
        {
            x: recentPopup.pad; y: recentPopup.pad + 5
            text: "RECENT SAVED LOOKS"; color: trackViewRoot.cText
            font.pixelSize: trackViewRoot.fs(14); font.bold: true
        }
        // TRACK_APP_FIX_R595: the x is 38 x 32 px at every scale - the whole corner of the title row closes too
        Item
        {
            x: parent.width - width; y: 0
            width: Math.max(72, Math.round(72 * trackViewRoot.ks))
            height: recentPopup.pad + recentPopup.titleH
            TouchInput { onReleasedAt: (x, y, inside) => { if (inside) trackViewRoot.savedShut(500) } }
        }
        Btn
        {
            objectName: "recentSavedClose"
            x: parent.width - width - recentPopup.pad; y: recentPopup.pad - 3
            width: 38; height: 32; text: "×"; fontPx: 20
            onTapped: trackViewRoot.savedShut(500)
        }
        Text
        {
            visible: trackViewRoot.savedRecentEmpty
            x: recentPopup.pad; y: recentPopup.pad + recentPopup.titleH + 12
            width: parent.width - 2 * recentPopup.pad
            text: "No saved looks yet. Tap thumbs up while a look plays."; color: trackViewRoot.cMute   // R499_SAVED_EMPTY_TEXT
            font.pixelSize: trackViewRoot.fs(14)
        }
        Flickable
        {
            objectName: "recentSavedScroll"
            visible: !trackViewRoot.savedRecentEmpty
            x: recentPopup.pad; y: recentPopup.pad + recentPopup.titleH
            width: parent.width - 2 * recentPopup.pad
            height: parent.height - y - recentPopup.pad - recentPopup.footH - trackViewRoot.g
            contentWidth: width; contentHeight: recentColumn.height; clip: true
            boundsBehavior: Flickable.StopAtBounds; flickableDirection: Flickable.VerticalFlick
            Column {
                id: recentColumn
                width: parent.width; spacing: trackViewRoot.g
            Repeater
            {
                model: trackViewRoot.savedRecentRows
                Rectangle
                {
                    width: parent.width; height: recentPopup.itemH
                    color: trackViewRoot.cBtn; radius: 6
                    Text
                    {
                        x: 10; y: 8; width: parent.width - 22 - recentUse.width; elide: Text.ElideRight   // R503_UI_RECENT_FIT
                        text: modelData.name; color: trackViewRoot.cText
                        font.pixelSize: trackViewRoot.fs(14); font.bold: true
                    }
                    Rectangle
                    {
                        x: 10; y: parent.height - height - 7
                        width: 76 * trackViewRoot.ks; height: Math.max(18, 23 * trackViewRoot.ks)
                        color: modelData.section.toUpperCase() === "DROP" ? "#402126" : (modelData.section.toUpperCase() === "BREAK" ? "#183148" : "#303039")
                        radius: 3
                        Text { anchors.centerIn: parent; text: modelData.section.toUpperCase(); color: modelData.section.toUpperCase() === "DROP" ? "#FF9299" : (modelData.section.toUpperCase() === "BREAK" ? "#7EC5FF" : "#C0C0CE"); font.pixelSize: trackViewRoot.fs(11); font.bold: true }
                    }
                    Btn
                    {
                        objectName: "recentUse:" + index
                        x: parent.width - width - 6; y: 6
                        id: recentUse
                        // R503_UI_RECENT_BTN: 118 at 2048 as approved, grown with the popup (kw) - the text grows too
                        width: Math.max(118, Math.round(118 * trackViewRoot.kw)); height: parent.height - 12
                        enabled: modelData.canQueue === true
                        active: modelData.queued === true
                        // R503_UI_RECENT_SHORT: the engine's long reasons ran out of this small button - said short here
                        readonly property var shortWhy: ({ "GROUP UNAVAILABLE": "GROUP OFF", "COLOUR UNAVAILABLE": "NO COLOUR",
                                                           "PROGRAM CHANGED": "PROGRAM GONE", "FULL AUTO FIRST": "FULL AUTO" })
                        readonly property string why: modelData.reason || ("NO NEXT " + modelData.section.toUpperCase())
                        text: active ? "QUEUED" : (enabled ? "NEXT " + modelData.section.toUpperCase()
                                                           : (shortWhy[why] || why.replace("NO NEXT ", "NO ")))
                        fontPx: trackViewRoot.fs(11); tone: trackViewRoot.cGreen
                        touchInputEnabled: false
                        TapHandler {
                            gesturePolicy: TapHandler.DragThreshold
                            onTapped: if (trackEngine) trackEngine.queueSavedLook(modelData.id)
                        }
                    }
                }
            }
        }
        }
        Btn
        {
            objectName: "recentAllSaved"
            x: recentPopup.pad; y: parent.height - height - recentPopup.pad
            width: parent.width - 2 * recentPopup.pad; height: recentPopup.footH
            text: "ALL SAVED LOOKS"; icon: "savedLooks"; fontPx: trackViewRoot.fs(13)
            onTapped: { trackViewRoot.savedRecentOpen = false; trackViewRoot.setupOpen = true; trackViewRoot.savedFavoritesOpen = true }
        }
    }

    // TRACK_APP_BUILDNOTE_R601 (mockup approved 11-14): once, after the first start of a new build - TRACK UPDATED
    // (12 s) or UPDATE DID NOT START (30 s) over the waveform; it fades away and takes no taps (nothing under it is covered
    // for the finger)
    Rectangle
    {
        id: updNote
        objectName: "updNote"
        readonly property int kind: trackViewRoot.trackApp && trackAppCtl.updateNoteKind !== undefined ? trackAppCtl.updateNoteKind : 0
        property int shownKind: 0
        function play() { if (kind === 0) return; shownKind = kind; updNoteRun.restart() }
        onKindChanged: play()
        Component.onCompleted: play()
        visible: opacity > 0.01
        opacity: 0
        z: 50
        anchors.horizontalCenter: parent.horizontalCenter
        y: trackViewRoot.topH + Math.round(64 * trackViewRoot.ks)
        width: noteRow.implicitWidth + Math.round(40 * trackViewRoot.ks)
        height: Math.round(54 * trackViewRoot.ks)
        radius: height / 2
        color: shownKind === 2 ? "#2A1212" : "#10241A"
        border.width: 2
        border.color: shownKind === 2 ? "#E03030" : trackViewRoot.cGreen
        SequentialAnimation
        {
            id: updNoteRun
            PauseAnimation { duration: 1500 }                 // the page settles first
            NumberAnimation { target: updNote; property: "opacity"; to: 1.0; duration: 300 }
            PauseAnimation { duration: updNote.shownKind === 2 ? 30000 : 12000 }
            NumberAnimation { target: updNote; property: "opacity"; to: 0.0; duration: 2000 }
        }
        Row
        {
            id: noteRow
            anchors.centerIn: parent
            spacing: Math.round(14 * trackViewRoot.ks)
            Rectangle
            {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(26 * trackViewRoot.ks); height: width; radius: width / 2
                color: updNote.shownKind === 2 ? "#E03030" : trackViewRoot.cGreen
                Text { anchors.centerIn: parent; text: updNote.shownKind === 2 ? "!" : "\u2713"; color: "#0E0E12"; font.bold: true; font.pixelSize: trackViewRoot.fs(16) }
            }
            Text
            {
                anchors.verticalCenter: parent.verticalCenter
                text: updNote.shownKind === 2 ? qsTr("UPDATE DID NOT START") : qsTr("TRACK UPDATED")
                color: updNote.shownKind === 2 ? "#FF6A6A" : trackViewRoot.cGreen
                font.bold: true
                font.pixelSize: trackViewRoot.fs(17)
                font.letterSpacing: trackViewRoot.fs(17) * 0.08
            }
            Text
            {
                objectName: "updNoteText"
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.StyledText
                text: trackViewRoot.trackApp && trackAppCtl.updateNote !== undefined ? trackAppCtl.updateNote : ""
                color: trackViewRoot.cText
                font.pixelSize: trackViewRoot.fs(14)
            }
        }
    }
}
