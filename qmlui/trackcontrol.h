/*
  Q Light Controller Plus
  trackcontrol.h

  TRACK_APP_CONTROL_R711 (Tobias 12-25: "Lav det HELE det ser for fedt ud"): eight ways to play the light by hand on
  top of the automatic show - the pads, DARK TO THE 1, AGAIN, the surface (TOUCH and THROW), WIND UP, BALL, WAIT FOR.

  The engine goes on underneath as if nobody had touched it: nothing here changes what it chooses, draws or remembers.
  CONTROL is a layer over the finished picture, one hidden scene of each kind per lamp:
    rest   the engine's own picture x M (0..1): a FILTER scene on the lamp's dimmer, as WANDER's (r509WanderScenes)
    lamp   CONTROL's own colour on the lamp, flashed over everything (as the room rush, r498RushMasks)
    level  its dimmer, flashed "highest wins": the lamp shows the brighter of the two, and there is no step where one
           hands over to the other
  Every frame (10 ms, only while something of CONTROL runs) compose() works out M, the level and the colour of every lamp
  - it is the mockup's own light(), line for line - and show() puts on the DMX what has changed.

  His hand's order: DARK TO THE 1 > pads, TOUCH, THROW ... > BLACKOUT > HOLD, SOLO, a saved look, the engine. MASTER, the
  group faders, a group that is OFF and the closing hold over all of it; FLASH and the FLASH pads are full, as always.

  TRACK_APP_CONTROL_R712 (Tobias 12-25: "så man kan køre en eller flere effekt(er) alene i et tomt rum"): BLACKOUT takes the
  ENGINE's light, all of it, and what he plays here is lit over it - alone in an empty room. Nothing glows there and nothing
  of the room comes on a landing; what he lets go of is black again on the beat the room would have been back on. A new
  section does not end what goes on by itself there (there is no look to go back to; from the first one after BLACKOUT it
  does), and a drop's first beat is his too. DARK TO THE 1 and WIND UP are the way out on the beat: a BLACKOUT that stands lets go when they land, one that a finger or a pad
  holds down does not. DROP HIT's own dark lies over CONTROL as before.

  ... and the moving heads' zoom (r23/ZOOM.md, trackbeam.h). No key for it: under his finger one round pool, the same size
  wherever it is; wide open for a throw, in the dark before the 1 and on a landing; WIND UP closes it. It is the engine's
  own again with the aim.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKCONTROL_H
#define TRACKCONTROL_H

#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QVector>
#include <QPointF>
#include <QSharedPointer>
#include <QString>
#include <QTimer>
#include <QHash>
#include <QList>
#include <QSet>

#include "scenevalue.h"
#include "tracknext.h"                   // TRACK_APP_NEXT_R714
#include "trackfollow.h"                 // TRACK_APP_FOLLOW_R728

struct TrackLine;                        // trackline.h
struct TrackHandLight;                   // trackhands.h
class TrackHand;
class TrackGame;                         // trackgame.h
class TrackEngine;
class Scene;

class TrackControl
{
public:
    explicit TrackControl(TrackEngine *engine);
    ~TrackControl();

    enum Kind { Bars = 0, Strobes, Heads, Laser, Minis, Kinds };

    /* ---- his hand (TrackEngine's control...() call these) ---- */
    void pad(const QString &type, bool down, bool button = false, bool still = false);      // button: a controller's, not a finger on the page
                                                         // still: held from now, but no hit at once (R713: a phone's press that came too late)
    void dark(bool down, bool button = false);
    void again();
    void touch(int phase, qreal x, qreal y);
    void throwLight(qreal x, qreal y, qreal dx, qreal dy, bool fast);
    void midi(const QString &what, bool down);           // a controller's button (TrackEngine::controlMidiTargets)
    void throwWay(const QString &way);                   // ... "away", "back", "left", "right"
    void knob(bool vertical, qreal v);                   // MIDI: the surface on two knobs
    void wind(bool down, bool button = false);
    void ball();
    void setShown(bool on);
    void setPhone(bool on);                          // TRACK_APP_CONTROL_PHONE3_R714
    void giveBack();                                     // ALL AUTO

    /* ---- WAIT FOR: what he picks now falls when the next section begins ---- */
    void wait();
    void waitNow();
    void waitClear(bool tellIt = true);
    bool waiting() const { return m_wait.on; }
    bool waitOnOne() const { return m_wait.on && m_wait.one; }
    QString waitFor() const { return m_next; }
    QStringList waitKeys() const;
    /** the tiles' own calls ask first: true = it waits, nothing happens now. Never the engine's own calls (inside a beat) */
    bool caught(const QString &call, const QString &text = QString(), int number = 0);
    bool caughtEnergy(int percent, int live);
    /** ... and what the tiles show then: the waiting value */
    QStringList colours(const QStringList &live) const { return m_wait.on ? m_wait.colours : live; }
    int mode(int live) const { return m_wait.on ? m_wait.mode : live; }
    int speed(int live) const { return m_wait.on ? m_wait.speed : live; }
    QString heads(const QString &live) const { return m_wait.on ? m_wait.heads : live; }
    QString barsAim(const QString &live) const { return m_wait.on ? m_wait.barsAim : live; }
    bool barsOn(bool live) const { return m_wait.on ? m_wait.barsOn : live; }
    bool barsChase(bool live) const { return m_wait.on ? m_wait.barsChase : live; }
    bool laserOn(bool live) const { return m_wait.on ? m_wait.laserOn : live; }
    bool laserPicked(bool live) const { return m_wait.on ? m_wait.laser >= 0 : live; }
    int laserIndex(int live) const { return m_wait.on && m_wait.laser >= 0 ? m_wait.laser + 1 : live; }
    QString laserName(const QString &live) const { return m_wait.on && m_wait.laser >= 0 ? m_wait.laserName : live; }
    int energy(int live) const { return m_wait.on && m_wait.energy >= 0 ? m_wait.energy : live; }
    bool energyAuto(bool live) const { return m_wait.on && m_wait.energyAuto >= 0 ? m_wait.energyAuto == 1 : live; }
    /** TrackManager, before it asks the engine for a beat: does it fall on this one? ENERGY is the manager's to set */
    bool due(const QString &state, int beat, int secStart, int *percent, bool *automatic);
    void beatBegins() { m_inBeat = true; }
    void beatEnds() { m_inBeat = false; }

    /* ---- what the page reads ---- */
    bool ready() const;
    QStringList types(bool tonight) const;
    QStringList held() const;
    int darkBeats() const;
    bool darkDrop() const;                   // TRACK_APP_LANDDROP_R726
    int againBars() const;
    bool againOn() const { return m_loopL > 0; }
    QVariantList againMarks() const;
    qreal againPos() const;
    QVariantMap spot() const;
    bool windOn() const { return m_wind.on; }
    int windBeats() const;
    QString windTo() const;
    qreal windPos() const;
    int ballState() const { return m_ball.on == false ? 0 : m_ball.lit ? 2 : 1; }
    bool shown() const { return m_shown; }
    bool runs() const;

    /* ---- page 2 (TRACK_APP_CONTROL2_R713, all of it in trackcontrol2.cpp) ---- */
    enum PadPlace { PlaceBack = 16, PlaceDj, PlaceLeft, PlaceRight, PlaceEnd };             // a pad that is a place: beside the Kinds
    enum Finger2 { FingerCrowd = 32, FingerRoof, FingerFlip, FingerLift, FingerMidnight };
    enum Hand { HandPage = 0, HandButton, HandPhone };
    void by(int hand, int late) { m_hand = hand; m_late = qBound(0, late, 1000); }       // whose the next calls are, played so many ms ago
    void letGoHand();                                    // every finger of that hand is off
    void point(int phase, qreal x, qreal y);             // page 2's surface: only heads, and AGAIN does not hear it
    void stand(int what, bool on, bool held);            // FingerCrowd, FingerRoof, FingerFlip: the state he wants
    int standState(int what) const;                      // 0 off, 1 on, 2 on its way out
    bool flippedNow() const { return m_flip.on && m_flip.now; }
    int spotKeep(qreal x, qreal y);
    void spotMove(int n, qreal x, qreal y);
    void spotDrop(int n);
    void spotGo(int n, bool on);
    QVariantList spots() const;
    bool draw(const QVariantList &points, int ms);
    void drawStop();
    QVariantMap figure() const;
    qreal figurePos() const;
    void lift(qreal height, bool down);
    void liftKnob(qreal v);
    qreal liftAt() const { return m_lift.on ? m_lift.q : 0.0; }
    int liftState() const { return m_lift.on == false ? 0 : m_lift.down ? 1 : 2; }
    void pour(const QString &colour, qreal x, qreal y);
    void pourBack();                                     // a tap on the gold colour: the room's own again
    void pourTile(const QString &colour, bool on);       // TRACK_APP_COLOURS_R727: a tile (empty: AUTO) tapped while one runs out
    QVariantList pours() const;
    QVariantList going() const;                          // r23/GIVEBACK.md: what goes on by itself ...
    void end(const QString &what);                       // ... and a tap on it: back on the 1, once more: at once
    QStringList placesThere(bool tonight) const;
    bool roofHas() const;
    QString running() const;
    qreal barNow() const { return m_inBar + within(e_now()); }
    int nextBeats() const { return m_toNext; }
    QString roomHue(bool second) const;
    QList<QStringList> midiTargets2() const;
    bool flipNow(bool section);                          // r707Top(), once a beat: are the lamps changed over on this one?
    QSet<QString> flipped(const QSet<QString> &own) const;
    bool inked() const { return m_inkTwo; }              // two poured colours stand: which lamp has which is CONTROL's
    bool tiling() const { return m_tiling; }             // ... and it taps their tiles itself: nothing to learn from

    /* ---- page 3, HANDS, and TWO FINGERS (TRACK_APP_HANDS_R714, all of it in trackcontrol3.cpp) ---- */
    QStringList handKeys(bool tonight) const;
    QString handKey() const;                             // the chosen one
    void handChoose(const QString &key);
    void handTap(const QString &key);
    void handFinger(const QString &key, int finger, int phase, qreal x, qreal y);
    void handPath(const QString &key, int finger, const QVariantList &points);
    void handTwo(int phase, qreal x1, qreal y1, qreal x2, qreal y2);
    bool handKnob(const QString &what, qreal v);
    QVariantMap handMarks() const;
    QVariantList handStrings() const;
    QVariantList handRing() const;
    QList<QStringList> midiTargets3() const;

    /* ---- the GAMES for two phones (TRACK_APP_GAMES_R733: trackcontrolgames.h) ---- */
    QStringList games() const;                           // PONG, BOMB, DUEL: what can be played here
    void gameOpen(const QString &name);                  // the QR code is up, both ends are free; "": away with it, or the game is over on the 1
    void gameGo();                                       // it begins now, whoever is there
    bool gameRuns() const;
    QVariantMap gameMarks() const;                       // for the desk, his phone and the guests' page
    int gameSits(const QString &who);
    void gameDoes(const QString &who, qreal x, int act); // where his finger is (under 0: nowhere); act 0 nothing, 1 he throws or hits, `x` then his time
    void gameLeaves(const QString &who);
    void gameFinger(int id, int phase, qreal x, qreal y);        // the desk's room

    /* ---- page 3, NEXT: the strip beside the room (TRACK_APP_NEXT_R714: all of it in trackcontrol4.cpp; tracknext.h) ---- */
    void pullStrip(int phase, qreal y);                  // 0 down, 1 move, 2 up, 3 taken away; y along the room
    void pullFader(qreal v);                             // a controller's: a cross-fader
    QVariantMap pullLook() const;                        // the look on the strip (empty: nothing to pull)
    QVariantMap pullAt() const;                          // ... and where the line is
    void pullTakes(bool one);                            // tick(), before it reads NEXT: is one through on this beat?
    void pullCast();                                     // ... and when the beat's lamps are written down

    /* ---- MIDNIGHT, the ten seconds (TRACK_APP_MIDNIGHT_R717: all of it in trackcontrol5.cpp) ---- */
    void midnight(int phase);                            // his finger on the key: 0 down, 1 still held, 2 up, 3 taken away
    void midnightTap();                                  // a controller's button: a tap
    void midnightIn();                                   // ... and the other one: the count to the drop, on and off
    QVariantMap count() const;                           // what the key shows
    /* TRACK_APP_NEWYEAR_R730: the town hall's bells: from the bang on the same key is a bell (there too) */
    bool bells() const;                                  // ... now
    bool counting() const { return counts(); }           // the room is the count's, its bang's or the bells'
    QHash<int, int> golds();                             // a laser bar -> what it calls yellow
    void goldHis(struct TrackGold *gold) const;          // the lamps he lights in a colour of his own
    /* TRACK_APP_CONTROLSTART_R719 */
    void startBeat(const QString &state, int beat, int secStart, const QString &nextState, int beatsToNext, qreal bpm);      // tick(), over the start scene
    void startGoes();                                    // setStartScene(false)
    void startComes();                                   // setStartScene(true)
    bool awake() const { return m_awake; }
    qreal beatMs() const;                                // the engine's; over the start scene, where it has none, CONTROL's own
    QString why() const;                                 // why the keys are dimmed, "" when they are not

    bool countReady() const;                             // the show is on: it needs no deck and no track
    void countTell();
    /* ---- ON TOP (TRACK_APP_ONTOP_R717: there too) ---- */
    void setOnTop(bool on);
    bool onTop() const { return m_onTop; }
    /* ---- WHITE (TRACK_APP_WHITE_R718: there too) ---- */
    void setWhite(bool on, bool atOnce = true);          // atOnce false: from CONTROL's next frame (the engine is inside a beat)
    bool white() const { return m_white; }
    void whiteKey(int phase, int hand, int late);        // his finger: 0 down, 1 still held, 2 up, 3 taken away
    bool over(quint32 fixture) const;                    // over(), for this lamp

    /* ---- the engine's side: few and small places ---- */
    void top(const QString &state, int beat, int secStart, const QString &nextState, int beatsToNext);   // tick(), before it draws
    void drawn(int beatInBar);                           // tick(), the beat drawn: what lands on a beat lands here
    void stop(const QString &why);                       // the show, the track, LAST TRACK, ENERGY 0: all of it, at once
    void refresh();                                      // reapplyLevels(): BLACKOUT, MASTER, a fader, a group OFF - now, not next frame
    /* TRACK_APP_CONTROL_R712 */
    void blackout(bool on);                              // setBlackout(), just before the room goes, or is back
    void lands(int beatInBar);                           // tick(), before the beat is drawn: DARK or WIND UP lands on it, and BLACKOUT lets go
    int hand() const { return m_hand; }                  // whose the calls are: 0 the page, 1 a button, 2 a phone
    int late() const { return m_late; }                  // ... and how many ms ago (R718)
    qreal poolNow() const;                               // the light at his finger on the floor, across, in room widths: the ring round it
    void mirrors(const QString &group, quint32 aim);     // the bars' mirrors are about to move (to this aim, where there is one)
    bool over() const { return m_over; }                 // CONTROL has the room: the engine's own flashed masks step aside
    bool shares(const QString &group) const;             // TRACK_APP_LASERTOP_R728: ON TOP, and some of this group's lamps are the room's
    bool holds(const QString &group) const { return m_holds.contains(group); }     // ... this group's lamps: no dark mask on top
    qreal rest(const QString &group) const { return m_rest.value(group, 1.0); }    // ... and how far the engine's flashed look is down
    bool barsHeld() const { return m_barsMine.isEmpty() == false; }      // TRACK_APP_BARS_R728: CONTROL has the bars' mirrors
    void barsLow(const QString &group);                  // TRACK_APP_FIX_R716: ENERGY came down past 60 %, and these bars may not stand where they do
    void storm(int from, int till, bool stands, int hit = 0);    // TRACK_APP_THUNDER_R733: the engine draws one: from the drop's first beat to that one (-1: over)
                                                         // (hit: TRACK_APP_HITSTORM_R734: his DROP HIT's; 2: it may begin on the drop itself)
    bool stormMay() const;                               // ... CONTROL's lamps are free for it
    void stormOff();                                     // ... over, now
    void turning(QSet<quint32> *heads) const;            // the heads his finger turns (and the ball's): the engine's easing keeps off them

private:
    struct Lamp
    {
        quint32 fixture = 0xFFFFFFFFu;
        QString group;
        int kind = Heads;
        int dmx = 0;
        int place = 0;                   // its place in the walk
        qreal x = 0.5, y = 0.5;          // where it hangs on the map: a head where he measured it (TRACK_APP_TRUEROOM_R720) ...
        qreal rowX = 0.5, rowY = 0.5;    // ... and where the engine's own table has it: what goes in the room's order (never by a finger) keeps that
        bool shelf = false;              // a bar on the wine shelf: turned, and it only answers the right half of the room
        quint32 tilt = 0xFFFFFFFFu;      // a bar's mirror: its channel ...
        int home = -1;                   // ... and where it stands at home (-1: the show does not say)
        quint32 rest = 0xFFFFFFFFu, level = 0xFFFFFFFFu;      // the scenes
        quint32 lit = 0xFFFFFFFFu;       // the colour that is on (invalid: none)
        bool levelOn = false;
        quint32 before = 0xFFFFFFFFu;    // the animation laser: what stood on it before CONTROL's picture
        QVector<uchar> stood;
        qreal restNow = 1.0, levelNow = -1.0;
        /* this frame's */
        qreal m = 1.0, l = 0.0;
        QString colour;
        int eyes = 0xFF;                 // a bar's eyes, bit 0 nearest the back wall
        QString tint;                    // R713: poured on: the engine's picture on it wears this colour
        bool mild = false;               // ... his line, a poured crest: the room plays on round it
        bool kept = false;               // R714: a bar whose beams he plays: his, also where none is lit
        /* TRACK_APP_ONTOP_R717 */
        bool his = false;                // this frame: he plays this lamp. The others are the room's, that plays on
        bool hisNow = false;             // ... as show() has put it on the DMX
        qreal roomM = 1.0, roomL = 0.0;  // the room without his hand: the engine's share, a landing's light and its colour
        QString roomColour;
        bool roomMild = false;
        /* TRACK_APP_WHITE_R718 */
        bool white = false, roomWhite = false;           // this frame: the light on it is his, and it is white
        quint32 pale = 0xFFFFFFFFu;      // the animation laser: the white that lies over its picture
        bool litWhite = false;           // what lights it now is his white ...
        qint64 whiteMs = -1000;          // ... since then, over a light in colour
    };
    enum Finger { FingerDark = Kinds, FingerWind };
    struct Hit { int kind; int place; qreal at; bool longOne; QString colour; int white = -1; };          // white (R718): -1 as WHITE is now; AGAIN's: 1 or 0, as he played it
    struct Held { qreal since; qint64 heardMs; };
    struct Played                        // what AGAIN has heard
    {
        qreal at = 0.0;                  // on the bar grid (grid())
        int what = 0;                    // 0 a hit, 1 the surface, 2 a throw
        int kind = 0, place = 0;
        qreal x = 0.0, y = 0.0, dx = 0.0, dy = 0.0;
        bool fast = false;
        bool white = false;              // TRACK_APP_WHITE_R718: played while WHITE was on
        qreal in = 0.0;                  // its place in the loop
    };
    struct Wave { qreal x, y, dx, dy, len, at, beats; bool loop; bool white = false; };       // (white, R718: only read where it goes round)
    struct Mirrors { bool lost = true; qint64 lowMs = -1000000; };   // the bars': nobody knows where they stand; last seen too low
    enum { NoHome = -1000 };

    /* the clock: played beats, and the bar grid the DJ's loops and jumps cannot tear */
    qreal within(qint64 now) const;
    qreal played(qint64 now) const { return qreal(m_beats) + within(now); }
    qreal grid(qint64 now) const { return 4.0 * m_bar + m_inBar + within(now); }
    bool quiet() const;                  // no kick is expected: a break, an intro, an outro
    bool stalled(qint64 now) const;
    qint64 e_now() const;
    bool pressed(int key, bool button);  // a press, not "still held"
    bool lifted(int key, bool button);   // ... let go: nobody holds it any more
    bool holding(int key) const;

    /* the lamps */
    bool lamps();
    void prepare();
    Scene *made(quint32 id, const QString &name, bool *fresh = nullptr) const;
    quint32 litScene(const Lamp &lamp, const QString &colour, int eyes);
    quint32 laserPicture(const QString &group) const;
    QString hue(const QString &group) const;
    QString partner(const QString &group) const;
    bool safe(const QString &group, qint64 now);
    void homes();
    int underHome(const QString &group, quint32 aim = 0xFFFFFFFFu) const;
    bool tooLow(int under) const;
    void barsWait(qint64 now, qreal at);
    qreal glow() const;                  // how much the heads give while he plays
    bool lampOn(const Lamp &lamp) const;
    bool soloed(const Lamp &lamp) const;
    qreal reach(qreal x, qreal y, qreal a, qreal b) const;
    int walk(int kind);
    int countOf(int kind) const;
    bool onStage(int kind) const;

    /* playing */
    void hit(int kind, qreal at, bool loop, int place = -2, bool pale = false);              // pale: AGAIN's, played white (R718)
    void wave(qreal x, qreal y, qreal dx, qreal dy, bool fast, bool loop, bool pale = false);
    void heard(const Played &p);
    void listen();
    void loopRun(qreal from, qreal to);
    void giveBeat();                     // the engine has the room again on the next beat (a break: the next 1)
    void giveOne(qreal least);           // ... on the next 1
    bool busy() const;
    bool resting() const;
    void land(bool outwards, bool own = false);          // own: a bang of his own
    void waitLand();
    void waitTell();
    void ballOff(bool now);
    bool ballBuild();
    bool playing() const;                // something of it is on the lamps or about to be

    /* the heads turn to his finger */
    struct Turn
    {
        quint32 fixture = 0xFFFFFFFFu, scene = 0xFFFFFFFFu;
        int dmx = 0;
        quint32 pan = 0, panFine = 0xFFFFFFFFu, tilt = 0, tiltFine = 0xFFFFFFFFu, speed = 0xFFFFFFFFu;
        uchar fast = 0;                  // the speed channel's quickest
        bool on = false;
        double panNow = -1.0, tiltNow = -1.0;            // 0..65535, where CONTROL has it (it goes no faster than the motors)
        qreal there = 0.0;               // how much of its light it may have: 1 on the spot, little in the swing
        qint64 homeMs = -1;              // let go: on its way back to the engine's aim ...
        qint64 homeFrom = 0, homeTill = 0;               // ... from then until then
        qint64 homeLit = 0;              // ... and over the start scene its light is back by then (R719)
        qreal homeOff = 0.0;             // ... so many degrees
        qreal open = 0.0;                // ... with at least this much light (R713)
        /* TRACK_APP_FOLLOW_R728 */
        int hand = HandNot;              // his finger has it: lit there, or it follows in the dark
        qreal off = 180.0;               // degrees its beam is beside his finger
        qreal shine = 0.0;               // ... its light there, 0 .. 1: it comes up and goes, it never blinks
        qreal drawn = 0.0;               // ... as this frame has it, with the beat's pump
        bool ready = false;              // ... it has come to him: until then it is dark
        qint64 sinceMs = 0;              // since when CONTROL has it
        bool shy = false;                // it was dark, and goes home dark
    };
    /* TRACK_APP_CONTROL_R712: the heads' zoom, 0 sharp .. 255 wide */
    struct Zoom
    {
        quint32 fixture = 0, channel = 0, scene = 0xFFFFFFFFu;
        int dmx = 0;
        QString group;
        bool turned = false;             // (a channel that runs the other way: 255 is sharp)
        bool on = false, moves = false;
        qreal now = 0.0;
        qreal was = -1.0;                // what the engine had it at when BLACKOUT came (it has none under it), -1: nobody looked
        qreal from = 255.0, windAt = -1.0;               // WIND UP closes from here, and which one it was
        qint64 freeMs = -1;              // his hand has let go of it: since
    };
    enum BeamWay { BeamSlack = 0, BeamEven, BeamNow };   // with slack, so that it never flutters; evenly; at once (in the dark, on a landing)
    struct Beam { qreal zoom = -1.0; BeamWay way = BeamSlack; };                 // -1: as the engine has it
    Beam zoomWanted(const Zoom &z, qreal at) const;
    qreal zoomTheirs(const Zoom &z) const;
    void zoomsMade();
    void zooms(qint64 now);
    void zoomsOff();
    bool zoomsOn(qint64 now) const;      // CONTROL still has one of them
    void pool(qint64 now, qreal dt);
    int dmxNow(quint32 fixture, quint32 channel) const;
    bool full(const QString &group) const;               // FLASH, or his pad: full, nothing of ours on it
    bool empty() const;                                  // his own BLACKOUT is on: the room is empty but for what he plays
    bool darkLands(bool one, bool first, qreal at) const;
    int windLands(bool one, qreal at) const;             // 0 not on this beat, 1 on the 1, 2 on the drop

    enum { HandNot = 0, HandLit, HandFollows };          // TRACK_APP_FOLLOW_R728: Turn::hand
    void turns(qint64 now);
    void follows(qint64 now, bool down, QSet<int> *chosen);          // ... the heads that follow his finger in the dark
    bool followAim(int i, Turn &t, double x, double y, int *pan16, int *tilt16) const;
    void followShine(Turn &t, double x, double y, double dt) const;
    bool atHand(const Lamp &p) const;    // his finger has this head
    void turnsOff(bool soft);
    void turnTell();
    bool standsAt(const Turn &t, double *pan, double *tilt) const;
    Turn *turnOf(quint32 fixture);

    /* TRACK_APP_CONTROLSTART_R719: he plays over the start scene too (trackcontrol6.cpp) */
    bool starts() const;                 // it is up
    bool unlocked() const;               // the show is on, and nothing else has the light
    bool tracked() const;                // a deck plays: a beat of it has been drawn, or counted over the start scene
    qreal energy2() const;               // the slider, as the light asks for it: 0 there
    bool homeFirst(const QString &why);  // stop(): what he played is over, the heads go home in the dark first
    bool homing() const;                 // ... they are on their way
    void homeDark(Turn &t, qint64 way) const;
    qreal homeLight(const Turn &t, qint64 now) const;
    void lineHome();                     // DRAW's heads too
    void ballHome(qint64 now);           // ... and BALL's: their light comes up as the others' does
    qreal zoomStart(const Zoom &z) const;                // what the start scene has a head's zoom at
    bool startStood(const QString &group);               // the bars' mirrors stand at home, and CONTROL has put them there
    void startStands();                  // ... noted, as it lets go of them
    qreal m_ownMs = 0.0;                 // a beat, over the start scene (0: the engine's)
    qint64 m_crossMs = -1;               // the start scene has gone: until the engine's first beat the clock is still this one
    bool m_goesHome = false;
    QSet<QString> m_startHome;
    QString m_whyTold;
    qint64 m_trackedMs = -1000000;       // a track played then, or the show was off: the word that none does waits a moment

    /* page 2 (trackcontrol2.cpp) */
    struct Stand { bool on = false, held = false, now = false, fell = false; qreal at = 0.0, off = -1.0; qint64 ms = 0; };
    struct Spot { int n = 0; qreal x = 0.5, y = 0.5; };
    struct Pour { int id = 0; QString colour; qreal x = 0.5, y = 0.5, at = 0.0, end = 4.0, reach = 0.0, done = -1.0; };
    struct Ink { QString colour; int id = 0; qreal at = 0.0, start = 0.0, away = 0.0; };
    struct Aim { int pan = -1, tilt = 0; bool spot = false; double quick = 7.0, zoom = 255.0; };         // pan -1: it stays
    struct Mirror { quint32 fixture = 0, tilt = 0, fine = 0xFFFFFFFFu, scene = 0xFFFFFFFFu; int dmx = 0, home = 0; QString group; bool on = false; qreal now = 0.0; };
    static int placeOf(const QString &name);
    static QString nameOf(int kind);     // a lamp type or a place
    bool hangsAt(const Lamp &lamp, int place) const;
    int strobeTurn(int place, int step) const;
    void strike(int kind, qreal at, bool loop, int strobe, bool pale);
    bool struck(const Hit &h, const Lamp &p) const;
    bool looped(const QSet<int> &his, const Lamp &p) const;
    bool placePlayed(int place, qreal at) const;
    QHash<int, qint64> &fingers();
    qint64 fingerMost() const;
    bool phoneHolds(int key) const;
    QSet<int> &buttons(int key);
    qreal lateBeats() const;
    qint64 touchMost() const;
    void touchGone(int phase);
    Stand &standOf(int what);
    const Stand &standOf(int what) const;
    void standButton(int what, bool down);
    void standEnd(int what, bool landing);
    void landBack();
    QVector<Spot> &spotList() const;
    void spotsKeep() const;
    void lineEnd();
    void liftFall();
    void pourRun(const QString &colour, qreal x, qreal y);
    qreal lineRound() const;
    qreal lineLight(qreal in) const;
    void tiles(const QStringList &colours);
    QStringList inkColours() const;
    void inkClear();
    void inkRun(qreal at);
    void top2(bool turned);              // before the beat
    void beat2(int beatInBar);           // ... and when it is drawn
    void frame2(qint64 now);
    void giveBack2();
    void stop2(const QString &why);
    void off2();
    void rig2();
    void prepare2();
    quint32 holder(quint32 id, const QString &name, quint32 fixture, quint32 channel) const;
    bool stood() const;                  // the room is out round what stands
    bool plays2() const;
    bool runs2() const;
    QString told2() const;
    void under(qreal at, qreal in);      // compose(): over the engine's picture ...
    void stands(qreal at, qreal in, bool thrown);        // ... under his fingers ...
    void standsAgain();
    void inks();                         // ... and last
    qreal colourOut(const Lamp &p) const;
    quint32 warmScene(const Lamp &lamp, const QString &colour);
    quint32 tintScene(const Lamp &lamp, const QString &colour);
    quint32 sceneOf(quint32 had, const QString &key, const QString &name, const QList<SceneValue> &values);
    quint32 tinted(const Lamp &p);
    bool tintOn(Lamp &p);
    quint32 downScene() const;
    void down2(const Turn &t, const Scene *center, Aim *a) const;
    void aims2(qint64 now, QSet<int> *chosen);
    bool aimNow(int i, const Turn &t, double x, double y, int *pan16, int *tilt16) const;
    double aimQuick(int i) const;
    bool zoom2(const Zoom &z, int turn, Beam *b) const;  // zoomWanted(): what stands on page 2 has a say (turn -1: a head without an aim of ours)
    void mirrors2(qint64 now, qreal dt);
    bool barsBack() const;
    bool barsSafe(const QString &group, qint64 now, bool *safe) const;
    bool midi2(const QString &what, bool down);

    /* page 3 (trackcontrol3.cpp) */
    struct Hands;                        // the plays, the room as they see it, and their scenes
    Hands *hands();                      // (made when it is first asked for)
    bool handBegins(TrackHand *play);
    void handMoves(const QString &key, int id, int phase, qreal x, qreal y);
    void clock3(qint64 now);
    void said3();
    void letGo3();
    void touched3();                     // another light has the heads now
    bool hand3(const QString &what, bool down);
    void going3(QVariantList *out) const;
    bool end3(const QString &name);
    QString running3() const;
    bool runs3() const;
    bool plays3() const;
    void giveBack3();
    /* TRACK_APP_THUNDER_R733 (trackcontrolstorm.h) */
    void stormMade();
    void stormStage();                   // what the song does now
    void stormBeat();
    bool stormBars() const;              // the bars stand at home for it
    bool stormy() const;                 // THUNDER or the engine's STORM is on
    void thunderTapped(const QString &key);
    void hopTapped(const QString &key);          // TRACK_APP_HOP_R733
    struct Storm { int from = -1, till = -1; bool stands = false; int hit = 0; };
    Storm m_storm;                       // the engine's: from which beat of the track to which (-1: none)
    void stop3(bool own = true);         // own false: but for what has a clock of its own (R730)
    TrackGame *game() const;             // the one that is open or runs
    bool gameReady() const;
    bool gameStays(const QString &why) const;
    void gameHues(TrackGame *p) const;
    void gameWatch();
    QString gameHue(int side) const;
    QString m_game;                      // its name ("": none)
    qint64 m_gameMs = -1, m_gameFull = -1;       // open since; both ends have somebody since
    QHash<int, qreal> m_gameDown;        // a finger on the desk -> where it came down
    void rig3();
    void prepare3();
    QString told3() const;
    void top3(bool turned);
    void beat3();
    void frame3(qint64 now);
    bool isDrop3() const;
    void compose3();
    void paint3(Lamp &p, const TrackHandLight &light);
    bool mixOf(const Lamp &lamp, const QString &colour, qreal *rgb) const;
    int barCode(const Lamp &lamp, const QString &colour);
    quint32 mixMade(const Lamp &lamp);
    quint32 mixScene(const Lamp &lamp, const QString &colour);
    bool sees3(const Lamp &lamp, const TrackHandLight &light) const;
    void aims3(QSet<int> *chosen);
    qreal barsLeft(qreal at) const;      // beats to the 1 that gives the bars back from ROOF and LIFT
    bool bars3() const;                  // CONTROL holds the bars' mirrors for them ...
    qreal rise3(int dmx) const;          // ... so many units over home

    /* NEXT (trackcontrol4.cpp) */
    bool pullOpen() const;
    qreal pullGrid() const;
    void pullPlan();
    void pullLetGo();
    void pullOff();
    void pullTop(bool turned);
    void pullBeat();
    void pullFrame(qint64 now);
    void pullUnder(qreal at);
    QString pullTold() const;

    /* MIDNIGHT (trackcontrol5.cpp) */
    enum CountState { CountOff = 0, CountRuns, CountBang, CountGlow, CountArmed, CountDrop, CountBells };
    bool counts() const { return m_count.state == CountRuns || m_count.state == CountBang || m_count.state == CountGlow || m_count.state == CountBells; }      // by the clock on the wall
    bool counted() const { return counts() || m_count.state == CountDrop; }                 // the room is the count's
    bool countStays(const QString &why) const;           // stop(): the deck or the track is gone, and the count goes on
    void countBegin(int hand, int late, bool held);
    void countArm();
    void countBell(int hand);                            // TRACK_APP_NEWYEAR_R730: a tap of his in time with the town hall
    qreal bellAt(qint64 now, qreal away) const;          // ... the swell, so far from the DJ
    bool bellOver(qint64 now) const;                     // ... nobody rings any more
    void countOff(const QString &why);
    void countTakes();                                   // everything else he had running is over
    void countLamps();
    void countGold();
    int countToDrop() const;                             // beats to the drop (0: none is known)
    void countTop(bool turned);
    void countBeat(int beatInBar);
    void countFrame(qint64 now);
    void countAims(QSet<int> *chosen);
    bool countBars() const;                              // it holds the bars' mirrors, at home
    void countCompose(qint64 now);
    void countPut(Lamp &p, qreal v, bool pale = false, bool hit = false);
    /* ON TOP (there too) */
    void topRooms();                                     // compose(): the room as it is before his fingers
    void topMine(bool dark);                             // ... and at the end: which lamps are his, and the others the room's again
    bool topPad(const Lamp &p) const;
    bool hushed3() const;                                // (trackcontrol3.cpp) the breath before a bang: everything is black
    bool barsTaken3() const;                             // ... LASER or HARP has the bars, till the 1 that gives them back
    bool laserOver3(bool *down) const;                   // ... TRACK_APP_LASERTOP_R728: LASER lies over the engine's bars (ON TOP). down: a finger is on it
    QString topColour(const Lamp &p) const;              // his own colour in a room that is lit: the look's second, or warm white
    void topTurned();                                    // other lamps are his: the engine's own flashed pictures look again
    /* WHITE (there too) */
    struct White { QString colour; qreal level = 1.0; }; // what a lamp type calls white ("": it has none), and COLOUR LAB's level for it
    const White &whiteOf(const Lamp &lamp) const;
    void whites();                                       // compose(), last: his lamps get the colour
    void whiteLaser(Lamp &lamp, bool wait = false);      // the animation laser: white over its picture, or off again (wait: the picture has just come)
    void whiteBall();                                    // BALL's heads
    int orangeCode(const Lamp &lamp);                    // FIRE's middle heat on a laser bar: its orange, else its yellow

    /* the frame */
    void frame();
    void compose(qint64 now);
    void show(qint64 now);
    void lampOff(Lamp &lamp);
    void pictureKeep(Lamp &lamp);
    void pictureOff();
    void letGo();
    void wake();
    void tell(bool moved);
    void log(const QString &what);

    TrackEngine *e;
    QTimer m_timer;
    QVector<Lamp> m_lamps;
    QString m_lampKey;                   // the rig these were made for
    QHash<QString, quint32> m_litIds;    // "<dmx>|<colour scene>|<eyes>" -> scene
    QSet<quint32> m_litFresh;            // ... filled since CONTROL woke
    bool m_awake = false;
    bool m_over = false;
    QSet<QString> m_holds;
    QHash<QString, qreal> m_rest;

    qint64 m_startMs = -1000000;         // this beat's clock (the engine's, once the beat is drawn)
    int m_beats = 0;                     // beats drawn
    int m_bar = 0, m_inBar = 0;          // the bar grid
    int m_secBar = 0;                    // ... where the section began on it
    QString m_state, m_next;
    int m_beat = -1, m_section = -1, m_toNext = 0;
    qreal m_ran = 0.0;                   // AGAIN has been run up to here (grid)

    qint64 m_hueMs = -1000;
    QHash<QString, QString> m_hues, m_others;            // group -> the room's colour on it, the look's second one

    QVector<Hit> m_hits;
    QHash<int, Held> m_held;
    QHash<int, qint64> m_fingers;        // what is held down on the page, and when it last said so (a Kind, or a Finger)
    QSet<int> m_buttons;                 // ... and what a controller's button holds: it says it once
    QStringList m_logs;                  // what fell on the beat that is about to be drawn
    int m_step[Kinds] = { 0, 0, 0, 0, 0 };

    /* giving back */
    qreal m_backBeat = -1.0, m_backOne = -1.0, m_backLeast = 0.25, m_backAt = -1.0;
    qreal m_tapAt = -100.0, m_tapGap = 0.0, m_backWait = 0.0;        // his last tap, the longest pause in this run of them
    QSet<int> m_restKinds;               // AGAIN has been tapped off: these lamp types are the engine's again on the next 1 ...
    qreal m_restAt = -100.0;             // ... after this
    qreal m_shutAt = -1.0;               // the bars' mirrors are too low since (played beats): a hit waits
    QHash<QString, Mirrors> m_mirrors;

    bool isDropNext() const;                 // TRACK_APP_LANDDROP_R726: the next section is a drop (and this is not one)
    qreal dropIn(qint64 now) const;          // ... beats to it when it is two bars ahead at most, else -1
    struct { bool on = false; bool held = false; bool drop = false; qreal at = 0.0; qreal to = -1.0; } m_dark;       // drop: tapped in the last half beat before one (the count)
    struct { bool on = false; bool out = false; qreal at = 0.0; bool soft = false; bool his = false; } m_land;       // soft: only the heads (R713)
    struct { bool on = false; bool held = false; bool drop = false; bool build = false; qreal at = 0.0, beats = 16.0, let = -1.0; } m_wind;
    struct { bool on = false; bool down = false; bool lit = true; qreal x = 0.5, y = 0.5, up = 0.0, wrote = -1.0; qint64 heardMs = 0; bool knob = false; bool two = false; int hand = 0; qreal late = 0.0; } m_touch;       // two: page 2's (point())
    struct { bool on = false; qreal x = 0.5, y = 0.5, till = 0.0; bool white = false; } m_ghost;
    struct { bool on = false; bool lit = false; bool leaving = false; qreal at = 0.0, home = -1.0; quint32 look = 0xFFFFFFFFu, darkId = 0xFFFFFFFFu; bool homing = false; QList<quint32> heads; QString group; qreal since = 0.0; } m_ball;
    QVector<Wave> m_waves;

    QVector<Turn> m_turns;
    qint64 m_turnMs = -1;
    /* TRACK_APP_CONTROL_R712 */
    QVector<Zoom> m_zooms;
    bool m_zoomsRead = false;
    qint64 m_zoomMs = -1, m_litMs = -1000000;            // the last frame of theirs; when CONTROL last lit anything
    int m_wasSection = -1;               // the section Zoom::was belongs to
    qreal m_poolX = -1.0, m_poolY = 0.0, m_poolSpeed = 0.0, m_poolRun = 0.0, m_poolOpen = 0.0;      // the pool under his finger: how fast it runs, how far it has opened
    qint64 m_poolMs = -1;

    QVector<Played> m_heard, m_cand, m_loop;
    int m_candL = 0, m_loopL = 0;        // beats
    qreal m_loopSince = -100.0;          // TRACK_APP_NEWPLAY_R725: played() when he tapped AGAIN
    bool fresh(qreal since) const;       // ... he started it within the last bar: it is the new section's
    qreal m_candAt = 0.0, m_loopFrom = 0.0;
    QSet<int> m_loopKinds;

    /* the animation laser's own picture, on the DMX in the dark before it is lit */
    qint64 m_pictureMs = -1;
    quint32 m_picture = 0xFFFFFFFFu;
    qreal m_pictureUsed = 0.0;

    struct
    {
        bool on = false, one = false;
        int due = -1;                    // the beat it falls on
        int section = -1;                // opened in this one
        QString state;
        QStringList colours;
        int mode = 0, speed = 0;
        QString heads, barsAim, laserName;
        bool barsOn = false, barsChase = false, laserOn = false;
        int laser = -1;                  // the place in the laser's list (-1: the engine's)
        int energy = -1, energyAuto = -1;                // -1: as it is
        bool fell = false;               // ENERGY has fallen already, just before the beat was asked for
    } m_wait;
    bool m_inBeat = false, m_landing = false;

    bool m_shown = false;
    bool m_phone = false;                            // TRACK_APP_CONTROL_PHONE3_R714: a phone or an iPad has CONTROL up
    QString m_phoneKey;                              // ... and for these lamps all is made
    qint64 m_movedMs = 0;
    QString m_told;
    qreal m_padLogged[Kinds + 4] = { -100.0, -100.0, -100.0, -100.0, -100.0, -100.0, -100.0, -100.0, -100.0 };

    /* TRACK_APP_NEXT_R714 */
    TrackNextPull m_pull;
    bool m_pullDrop = false, m_pullNow = false;              // TRACK_APP_LANDDROP_R726: on its way to the drop; taken hold of again on it
    void pullToDrop();
    int m_pullHand = 0, m_pullSection = -1, m_pullPlaces = 0;
    qint64 m_pullMs = 0;                 // the finger last said it is there
    bool m_pullHas = false, m_pullTook = false, m_pullCheck = false;     // there is a look on the strip; it is this beat's; is it as shown?
    QString m_pullTitle, m_pullKey;      // the track, and whose colours and lamps it was chosen under
    QList<QStringList> m_pullSeen;       // this section's looks he has had: colour, lamps ...
    QHash<int, QPair<bool, qreal> > m_pullPassed;        // a lamp (1000 + 8 x lamp + eye: a beam) -> its side of the line, and since when

    /* TRACK_APP_CONTROL2_R713 */
    int m_hand = HandPage, m_late = 0;
    bool m_pointing = false;
    QHash<int, qint64> m_phones;         // what is held down on a phone, and when it last said so
    int m_placeStep[4] = { 0, 0, 0, 0 };
    qreal m_placeAt[4] = { -100.0, -100.0, -100.0, -100.0 };
    Stand m_crowd, m_roof, m_flip;
    QSet<int> m_buttons2;                // what a controller's button holds of page 2 (m_buttons: page 1's)
    bool m_knobUp = false;               // LIFT's knob is off the bottom
    QHash<int, bool> m_ends;             // a controller's press that ended what stood
    QHash<int, qint64> m_downMs;
    mutable QVector<Spot> m_spots;
    mutable bool m_spotsRead = false;
    struct { bool on = false; int n = 0; qreal x = 0.5, y = 0.5, at = 0.0, off = -1.0; qint64 ms = 0; QList<quint32> heads; } m_spot;
    struct { bool on = false, closed = false; int beats = 8, version = 0; qreal at = 0.0, off = -1.0, from = 0.0; QVariantList points; } m_line;
    struct { bool on = false, down = false, drop = false; qreal p = 0.0, q = 0.0, from = 0.0, end = 0.0; qint64 ms = 0; QHash<quint32, QPointF> sides; } m_lift;       // sides: a head's pan (degrees) and which side its tilt leans to
    QSharedPointer<TrackLine> m_way;     // ... and the line itself (trackline.h)
    QVector<Pour> m_pours;
    int m_pourId = 0;
    QString m_ownHue;                    // the room's own colour before he poured, and the section it was that in
    int m_ownFrom = -1;
    QHash<quint32, Ink> m_ink;           // a lamp -> the colour that has reached it
    QStringList m_inkSet, m_owed;        // the tiles as it left them; a colour the next track begins with
    QStringList m_beside;                // TRACK_APP_COLOURS_R727: tiles he put on while a colour was running out: they stay with it
    bool m_inkTwo = false, m_tiling = false, m_section2 = false, m_onlyInk = false;
    qreal m_inkDrop = -1.0;
    qint64 m_frame2Ms = -1;
    QVector<qreal> m_stood;
    QVector<QString> m_stoodColour;
    QVector<bool> m_stoodWhite;          // TRACK_APP_WHITE_R718
    QHash<int, Aim> m_aims;              // m_turns' index -> where, when it is not at his finger
    QSet<quint32> m_atFinger;            // the heads that are
    TrackFollowFinger m_follow;          // TRACK_APP_FOLLOW_R728: his finger's way
    QVector<Mirror> m_mirrors2;
    QSet<QString> m_barsMine;            // bars whose mirrors CONTROL holds
    QHash<QString, qint64> m_barsBack;   // ... and those that go down to his own aim in the dark, until then
    mutable quint32 m_down = 0xFFFFFFFFu;
    mutable bool m_downRead = false;

    QSharedPointer<Hands> m_hands;       // TRACK_APP_HANDS_R714: nothing of page 3 exists before CONTROL is opened

    /* TRACK_APP_MIDNIGHT_R717 */
    struct
    {
        int state = CountOff;
        qint64 start = 0;                // his finger came down: second ten
        bool down = false;               // ... and nobody knows yet whether it is a tap or a hold
        qint64 seen0 = -1;               // the page's finger: how long the frames have seen it down (a program that stood still has not)
        int held = 0;
        int hand = 0, late = 0;
        QVector<int> group;              // a lamp (m_lamps' order) -> which of the ten it is in, 0 the back wall's .. 9 the DJ's (-1: none)
        QVector<bool> empty;             // a second in which no lamp goes out (few lamps are on): those that are left beat
        QSet<int> seen;                  // the lamps that were lit in its first second: only they are in it
        QVector<qreal> away;             // a lamp -> how long the bang takes to it, 0 .. 1
        int left = 0;                    // CountDrop, CountArmed: beats to the drop
        qint64 dark = -1;                // the bars are kept dark until then: their mirrors go back to the engine
    } m_count;
    /* TRACK_APP_NEWYEAR_R730 */
    struct
    {
        int n = 0;                       // the strokes so far, 0 .. 12
        qint64 at = -1, was = -1;        // the last one, and the one before it
        qreal from = 0.0, wasFrom = 0.0; // ... and the light they rose from
        qint64 till = -1;                // so long the key is a bell
        bool late = false;               // these came after the room was the engine's again: its light goes as theirs comes
        qint64 since = -1;               // ... since then
        bool quiet = false;              // no deck played when they began ...
        int beats = 0;                   // ... beats since
        QString title;
        qint64 glowMs = -1;              // the glow after them has come up since
        bool told = false;
    } m_bells;
    QHash<int, int> m_gold;              // a laser bar -> what it calls yellow, and the rig that was read for
    QString m_goldKey;
    bool m_countTold = false;            // countReady(), as the page has heard it
    /* TRACK_APP_ONTOP_R717 */
    bool m_onTop = false;
    qreal m_topNow = 0.0;                // 0 the rest of the room steps back .. 1 it plays on: half a beat from one to the other
    qint64 m_topMs = -1;
    QSet<int> m_topPads;                 // the lamp types and places he has played since he began
    QVector<qreal> m_topSeen;            // a lamp a play of page 3 has lit: when last (played beats)
    /* TRACK_APP_WHITE_R718 */
    bool m_white = false;
    struct { bool down = false; int hand = 0; qint64 start = 0; } m_whiteKey;             // the finger that turned it on, while nobody knows yet whether it is a tap
    QTimer m_whiteGone;                  // "still held": nobody has said so for so long, the finger is gone (CONTROL's own frames only run while it has light on)
    mutable QHash<QString, White> m_whites;              // group -> its white, as m_hues
    bool m_ballWhite = false;
    QList<SceneValue> m_ballOwn;         // BALL's heads: the colour channels, as the room has them
};

#endif
