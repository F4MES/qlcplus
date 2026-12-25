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

  His hand's order: BLACKOUT > DARK TO THE 1 > pads, TOUCH, THROW > HOLD, SOLO, a saved look, the engine. MASTER, the
  group faders and a group that is OFF hold over all of it; FLASH and the FLASH pads are full, as always.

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
#include <QString>
#include <QTimer>
#include <QHash>
#include <QList>
#include <QSet>

class TrackEngine;
class Scene;

class TrackControl
{
public:
    explicit TrackControl(TrackEngine *engine);
    ~TrackControl();

    enum Kind { Bars = 0, Strobes, Heads, Laser, Minis, Kinds };

    /* ---- his hand (TrackEngine's control...() call these) ---- */
    void pad(const QString &type, bool down, bool button = false);      // button: a controller's, not a finger on the page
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

    /* ---- the engine's side: few and small places ---- */
    void top(const QString &state, int beat, int secStart, const QString &nextState, int beatsToNext);   // tick(), before it draws
    void drawn(int beatInBar);                           // tick(), the beat drawn: what lands on a beat lands here
    void stop(const QString &why);                       // the show, the track, LAST TRACK, ENERGY 0: all of it, at once
    void refresh();                                      // reapplyLevels(): BLACKOUT, MASTER, a fader, a group OFF - now, not next frame
    void mirrors(const QString &group, quint32 aim);     // the bars' mirrors are about to move (to this aim, where there is one)
    bool over() const { return m_over; }                 // CONTROL has the room: the engine's own flashed masks step aside
    bool holds(const QString &group) const { return m_holds.contains(group); }     // ... this group's lamps: no dark mask on top
    qreal rest(const QString &group) const { return m_rest.value(group, 1.0); }    // ... and how far the engine's flashed look is down
    void turning(QSet<quint32> *heads) const;            // the heads his finger turns (and the ball's): the engine's easing keeps off them

private:
    struct Lamp
    {
        quint32 fixture = 0xFFFFFFFFu;
        QString group;
        int kind = Heads;
        int dmx = 0;
        int place = 0;                   // its place in the walk
        qreal x = 0.5, y = 0.5;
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
    };
    enum Finger { FingerDark = Kinds, FingerWind };
    struct Hit { int kind; int place; qreal at; bool longOne; QString colour; };
    struct Held { qreal since; qint64 heardMs; };
    struct Played                        // what AGAIN has heard
    {
        qreal at = 0.0;                  // on the bar grid (grid())
        int what = 0;                    // 0 a hit, 1 the surface, 2 a throw
        int kind = 0, place = 0;
        qreal x = 0.0, y = 0.0, dx = 0.0, dy = 0.0;
        bool fast = false;
        qreal in = 0.0;                  // its place in the loop
    };
    struct Wave { qreal x, y, dx, dy, len, at, beats; bool loop; };
    struct Mirrors { bool lost = true; qint64 lowMs = -1000000; };   // the bars': nobody knows where they stand; last seen too low
    enum { NoHome = -1000 };

    /* the clock: played beats, and the bar grid the DJ's loops and jumps cannot tear */
    qreal within(qint64 now) const;
    qreal played(qint64 now) const { return qreal(m_beats) + within(now); }
    qreal grid(qint64 now) const { return 4.0 * m_bar + m_inBar + within(now); }
    bool quiet() const;                  // no kick is expected: a break, an intro, an outro
    bool stalled(qint64 now) const;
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
    void hit(int kind, qreal at, bool loop, int place = -2);
    void wave(qreal x, qreal y, qreal dx, qreal dy, bool fast, bool loop);
    void heard(const Played &p);
    void listen();
    void loopRun(qreal from, qreal to);
    void giveBeat();                     // the engine has the room again on the next beat (a break: the next 1)
    void giveOne(qreal least);           // ... on the next 1
    bool busy() const;
    bool resting() const;
    void land(bool outwards);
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
        qreal homeOff = 0.0;             // ... so many degrees
    };
    void turns(qint64 now);
    void turnsOff(bool soft);
    void turnTell();
    bool standsAt(const Turn &t, double *pan, double *tilt) const;
    Turn *turnOf(quint32 fixture);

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

    struct { bool on = false; bool held = false; bool drop = false; qreal at = 0.0; } m_dark;       // drop: tapped in the last half beat before one (the count)
    struct { bool on = false; bool out = false; qreal at = 0.0; } m_land;
    struct { bool on = false; bool held = false; bool drop = false; bool build = false; qreal at = 0.0, beats = 16.0, let = -1.0; } m_wind;
    struct { bool on = false; bool down = false; bool lit = true; qreal x = 0.5, y = 0.5, up = 0.0, wrote = -1.0; qint64 heardMs = 0; bool knob = false; } m_touch;
    struct { bool on = false; qreal x = 0.5, y = 0.5, till = 0.0; } m_ghost;
    struct { bool on = false; bool lit = false; bool leaving = false; qreal at = 0.0, home = -1.0; quint32 look = 0xFFFFFFFFu, darkId = 0xFFFFFFFFu; bool homing = false; QList<quint32> heads; QString group; qreal since = 0.0; } m_ball;
    QVector<Wave> m_waves;

    QVector<Turn> m_turns;
    qint64 m_turnMs = -1;

    QVector<Played> m_heard, m_cand, m_loop;
    int m_candL = 0, m_loopL = 0;        // beats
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
    qint64 m_movedMs = 0;
    QString m_told;
    qreal m_padLogged[Kinds] = { -100.0, -100.0, -100.0, -100.0, -100.0 };
};

#endif
