/*
  Q Light Controller Plus
  trackgold.h

  TRACK_APP_NEWYEAR_R730 (Tobias 12-28, idea Q: gold and warm white, with the disco ball, for the first tracks after midnight, on
  New Year's night only): the room in gold.

  Not another look: the engine draws the night as ever - its programmes, its pump, its colours - and nothing of it knows of this.
  Over all of it, last, lies one fader with no channels of its own, as FREEZE's (trackfreeze.h): in the universe's own thread, just
  before the frame goes out, frame() reads what colour every lamp is given and writes gold for the room's colour, warm white for
  everything else, exactly as bright. So no pump, no chase and no dark is another than it was, and when it goes the engine's own
  colours are there.

    heads, strobe lamps, Minis   red, green, blue. White is made of the three, and never a white lamp: that one goes to nought
    the laser bars               have a wheel: his own yellow for the room's colour, their white for the other
    the animation laser          its white (nobody has told us its yellow)

  What it leaves alone: a colour that is gold already (MIDNIGHT, its bells, the house light), what he lights in a colour of his own
  (WHITE, FLASH WHITE, page 3's own mixes). His tile, LAST TRACK, the start scene, a saved look, SHOW OFF: it steps aside whole.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKGOLD_H
#define TRACKGOLD_H

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QMutex>
#include <QSet>
#include <QSharedPointer>
#include <QString>
#include <QVector>
#include <algorithm>
#include <cmath>

#include "genericfader.h"
#include "mastertimer.h"
#include "universe.h"

/* the gold is MIDNIGHT's own (trackcontrol5.cpp): the bang, the bells and the tracks after them are one colour. The white is about 3000 K, on
 * the colour of a lamp's filament and not beside it (with a red, a green and a blue diode's own light): the paler one of the same family */
#define GOLD_R              255.0
#define GOLD_G              138.0
#define GOLD_B              28.0
#define GOLD_PALE_R         255.0
#define GOLD_PALE_G         185.0
#define GOLD_PALE_B         70.0
#define GOLD_STROBE_WHITE   0.70         // ENGINE_STROBE_WHITE: a white on a strobe lamp is never brighter
#define GOLD_BAR_WHITE      220          // the laser bars' white, when the show does not say
#define GOLD_TONE_MS        120.0        // from gold to white on a lamp, at the quickest: a colour that is a frame late is not seen
#define GOLD_COMES_MS       2000.0       // how it comes at midnight, and goes ...
#define GOLD_BACK_MS        600.0        // ... after he gives the colours back ...
#define GOLD_RESTS_MS       400.0        // ... when it steps aside ...
#define GOLD_TILE_MS        60.0         // ... and for his tile: at once
#define GOLD_TRACKS         3            // so many tracks ...
#define GOLD_MOST_MS        720000       // ... or, at a new track, twelve minutes; ...
#define GOLD_LAST_MS        900000       // ... a track that goes on and on: at its first new section after fifteen
#define GOLD_UP_LATE        1200         // s: a program that came up later than this after midnight (a crash) does not begin it again

/** New Year's own hours, by the clock on the wall */
inline bool trackGoldHour(const QDateTime &now)          // the first hour of the year: the gold may begin
{
    return now.date().month() == 1 && now.date().day() == 1 && now.time().hour() < 1;
}
inline bool trackBangHour(const QDateTime &now)          // MIDNIGHT's bang now is the new year's
{
    return trackGoldHour(now) || (now.date().month() == 12 && now.date().day() == 31 && now.time() >= QTime(23, 50));
}
inline bool trackBellNight(const QDateTime &now)         // the bells: that night, and the two before it, to try them
{
    const QDate night = now.addSecs(-12 * 3600).date();
    return night.month() == 12 && night.day() >= 29;
}

struct TrackGold
{
    struct Ink
    {
        double r = 0.0, g = 0.0, b = 0.0;                // of length 1
        static Ink of(double r, double g, double b)
        {
            const double l = std::sqrt(r * r + g * g + b * b);
            Ink ink;
            if (l > 0.0)
            {
                ink.r = r / l;
                ink.g = g / l;
                ink.b = b / l;
            }
            return ink;
        }
        double from(const Ink &o) const { return std::sqrt((r - o.r) * (r - o.r) + (g - o.g) * (g - o.g) + (b - o.b) * (b - o.b)); }
    };
    struct Channel
    {
        int at = -1;                                     // its place on the wire (-1: the lamp has none)
        bool zeroed = false;                             // QLC+ takes it to nought before every frame: what is read is always the others'
        int mine = -1, under = 0;                        // the last value written here; and what the others have on it
    };
    struct Lamp
    {
        quint32 fixture = 0xFFFFFFFFu;
        QString group;
        int dmx = 0;
        bool strobe = false, laser = false;
        Channel red, green, blue, white;
        QVector<Channel> codes;                          // a laser: its wheel, and its eyes' own
        QVector<Channel> flows;                          // the animation laser: colours that run by themselves
        int gold = 0, pale = 0;                          // ... what it calls them
        QSet<int> room;                                  // ... and the room's colour
        /* his own light on it */
        bool his = false;
        Ink hisInk;
        QSet<int> hisCodes;
        double tone = -1.0;                              // 1 gold .. 0 white
    };

    QMutex lock;
    bool on = false;
    double goal = 0.0, ms = GOLD_COMES_MS;               // all of it or nothing, and how long the way there is
    double part = 0.0;                                   // ... where it is
    QVector<Lamp> lamps;
    QVector<Ink> rooms;                                  // the room's colour (and the one it had a moment ago, the next track's in a mix)
    bool white = false;                                  // ... it is white

    static bool inkOf(const QString &name, Ink *ink)
    {
        // (as TrackEngine::ensureColourScenes() makes them)
        static const struct { const char *name; int r, g, b; } table[] = {
            { "red", 255, 0, 0 }, { "green", 0, 255, 0 }, { "blue", 0, 0, 255 }, { "cyan", 0, 192, 192 }, { "magenta", 192, 0, 192 },
            { "yellow", 255, 255, 0 }, { "white", 255, 255, 255 }, { "orange", 255, 90, 0 }, { "pink", 255, 60, 120 }, { "purple", 140, 0, 255 },
            { "amber", 255, 160, 0 }, { "uv", 90, 0, 255 } };
        for (const auto &c : table)
            if (name == QLatin1String(c.name))
            {
                *ink = Ink::of(c.r, c.g, c.b);
                return true;
            }
        return false;
    }

    /** The universe's thread, inside its frame: over what all the others have written */
    void frame(Universe *universe, const QByteArray &wire)
    {
        QMutexLocker locker(&lock);
        if (on == false)
            return;
        const double tick = double(MasterTimer::tick()), step = tick / std::max(1.0, ms);
        part = std::max(0.0, std::min(1.0, part + std::max(-step, std::min(step, goal - part))));
        const double much = part * part * (3.0 - 2.0 * part);
        for (Lamp &lamp : lamps)
        {
            if (lamp.codes.isEmpty() == false)
                wheel(universe, wire, lamp, much >= 0.5);
            else
                mix(universe, wire, lamp, much, tick);
        }
    }

private:
    static int read(const QByteArray &wire, Channel &c)
    {
        if (c.at < 0 || c.at >= wire.size())
            return 0;
        const int v = int(uchar(wire.at(c.at)));
        if (c.zeroed || c.mine < 0 || v != c.mine)
            c.under = v;                                 // (one nobody writes any more keeps what stands there: that is mine)
        return c.under;
    }
    static void put(Universe *universe, Channel &c, int v)
    {
        if (c.at < 0)
            return;
        c.mine = std::max(0, std::min(255, v));
        universe->write(c.at, uchar(c.mine), true);
    }
    /** The others have this channel again */
    static void free(Universe *universe, Channel &c)
    {
        if (c.mine >= 0 && c.zeroed == false && c.under != c.mine)
            universe->write(c.at, uchar(c.under), true);
        c.mine = -1;
    }

    void mix(Universe *universe, const QByteArray &wire, Lamp &lamp, double much, double tick)
    {
        const int r = read(wire, lamp.red), g = read(wire, lamp.green), b = read(wire, lamp.blue), w = read(wire, lamp.white);
        const int top = std::max(std::max(r, g), std::max(b, w));
        const Ink ink = Ink::of(r + w, g + w, b + w);
        // gold already, or his own
        const bool warm = w == 0 && r >= g && r > 0 && g >= 0.45 * r && g <= 0.80 * r && b >= 0.05 * r && b <= 0.45 * r;
        if (top == 0 || much <= 0.0 || warm || (lamp.his && ink.from(lamp.hisInk) < 0.12))
        {
            free(universe, lamp.red);
            free(universe, lamp.green);
            free(universe, lamp.blue);
            free(universe, lamp.white);
            return;
        }
        // the room's colour or another one: the one it is nearer to
        double room = 9.0, other = 9.0;
        for (const Ink &i : std::as_const(rooms))
            room = std::min(room, ink.from(i));
        if (white == false)
            other = ink.from(Ink::of(1.0, 1.0, 1.0));
        for (const Ink &i : std::as_const(others))
            other = std::min(other, ink.from(i));
        const double x = std::max(0.0, std::min(1.0, (other / std::max(1e-6, other + room) - 0.35) / 0.30)), to = x * x * (3.0 - 2.0 * x);
        lamp.tone = lamp.tone < 0.0 ? to : lamp.tone + std::max(-tick / GOLD_TONE_MS, std::min(tick / GOLD_TONE_MS, to - lamp.tone));
        const double t = lamp.tone, light = top / 255.0, pale = lamp.strobe ? std::min(light, GOLD_STROBE_WHITE) : light;
        const auto out = [&](double gold, double white_, int under) {
            const double full = t * gold * light + (1.0 - t) * white_ * pale;
            return int(std::lround(under + (full - under) * much));
        };
        put(universe, lamp.red, out(GOLD_R, GOLD_PALE_R, r));
        put(universe, lamp.green, out(GOLD_G, GOLD_PALE_G, g));
        put(universe, lamp.blue, out(GOLD_B, GOLD_PALE_B, b));
        put(universe, lamp.white, int(std::lround(w * (1.0 - much))));
    }

    static void wheel(Universe *universe, const QByteArray &wire, Lamp &lamp, bool gold)
    {
        for (Channel &c : lamp.codes)
        {
            const int v = read(wire, c);
            if (gold == false || (v == 0 && lamp.laser == false) || (lamp.his && lamp.hisCodes.contains(v)))
                free(universe, c);                       // (an eye that is dark stays dark)
            else
                put(universe, c, lamp.room.contains(v) ? lamp.gold : lamp.pale);
        }
        for (Channel &c : lamp.flows)
        {
            read(wire, c);
            if (gold)
                put(universe, c, 0);
            else
                free(universe, c);
        }
    }

public:
    QVector<Ink> others;                                 // the look's second colour
};

/** The engine's side of it (trackcontrol5.cpp) */
struct TrackGoldHand
{
    enum State { Waits = 0, Runs, Over };
    QSharedPointer<TrackGold> layer;
    QSharedPointer<GenericFader> fader;
    int state = Waits;
    bool bang = false;                   // MIDNIGHT has gone off: the new year is his, whatever the clock says
    qint64 startMs = 0, trackMs = 0;     // it began; this track did
    int tracks = 0, section = -1;
    QString title, sectionState;
    bool onBeat = false, tile = false, saved = false;    // a beat is being drawn; what of his stood on the last one
    QString why;                         // it steps aside ("": it is on)
    QString rig, told;                   // the lamps it knows; the colours it was told of
    QString room, was;                   // the room's colour, and the one before it ...
    qint64 wasMs = -100000;              // ... until then
    int balls = 0;                       // breaks that could have had the disco ball
};

#endif
