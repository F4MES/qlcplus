/*
  Q Light Controller Plus
  trackwire.h

  TRACK_APP_WIRELOG_R726 (Tobias 12-27, "Byg det hele ja"): what the lamps did, and where a late beat was late. The night's log says what
  the engine chose; this says what went out on the wire: one short row a bar in Documents/QLC+/wire-<night>.csv (2 MB a night). It only
  reads: nothing in the light hears of it.

  A row is the bar that has just ended. For each kind of lamp, the mean of its lamps:
    on     how much of the bar it was lit, %          level  how bright while it was, %
    hits   how often it came on out of the dark       turn   heads: degrees they were sent, pan and tilt    fast  ... the fastest, degrees a second
    zoom   heads: 0 the narrowest .. 100              eyes   laser bars: beams lit while the bar was        steps ... how often other eyes were lit
    tip    laser bars: degrees their mirrors went
  and the bar's worst beat, ms: net (it left the bridge so much later than the beat before it said), way (from the bridge to us), app (from
  there until the engine was through with it), out (from there to the first frame on the wire; long where the light
  simply stands). -1: nobody knows.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKWIRE_H
#define TRACKWIRE_H

#include <QByteArray>
#include <QHash>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <algorithm>
#include <cmath>

#include "doc.h"
#include "fixture.h"
#include "qlcchannel.h"

#define WIRE_COMES      0.30             // a lamp is on from this level ...
#define WIRE_GOES       0.08             // ... until it is under this
#define WIRE_PAN        540.0            // a head's degrees
#define WIRE_TILT       270.0
#define WIRE_MIRROR     (90.0 / 116.0)   // a laser bar's: from level to straight down
#define WIRE_LATE       250.0            // ms: a beat that is so late has a line of its own in the night's log

class TrackWire
{
public:
    enum Kind { Heads = 0, Strobes, Bars, Laser, Minis, Kinds };

    bool empty() const { return m_lamps.isEmpty(); }

    /** The lamps the show has, from roomMap() */
    void build(Doc *doc, const QVariantList &map)
    {
        static const char *const names[Kinds] = { "wash", "strobe", "bar", "laser", "eyes" };
        QHash<int, Fixture *> byDmx;
        const QList<Fixture *> fixtures = doc->fixtures();
        for (Fixture *f : fixtures)
            if (f != nullptr && f->universe() == 0)
                byDmx.insert(int(f->address()) + 1, f);
        m_lamps.clear();
        for (const QVariant &v : map)
        {
            const QVariantMap m = v.toMap();
            const QString k = m.value(QStringLiteral("k")).toString();
            Fixture *f = byDmx.value(m.value(QStringLiteral("dmx")).toInt(), nullptr);
            for (int kind = 0; kind < Kinds && f != nullptr; kind++)
                if (k == QLatin1String(names[kind]))
                {
                    Lamp l;
                    l.kind = kind;
                    l.dmx = int(f->address());
                    channels(f, &l);
                    m_lamps.append(l);
                }
        }
        clear(m_ms);
    }

    /** A frame on the wire, `ms` on any clock that goes on */
    void frame(const QByteArray &data, double ms)
    {
        run(ms);
        if (m_waits)
        {
            m_waits = false;
            m_out = std::max(m_out, ms - m_through);
            m_beatOut = ms - m_through;
        }
        const double seconds = std::max(0.01, (ms - m_frame) / 1000.0);
        m_frame = ms;
        const auto at = [&data](const Lamp &l, int ch) {
            const int a = l.dmx + ch;
            return ch < 0 || a >= data.size() ? 0 : int(static_cast<unsigned char>(data.at(a)));
        };
        for (Lamp &l : m_lamps)
        {
            double level = l.dim < 0 ? 1.0 : at(l, l.dim) / 255.0;
            unsigned eyes = 0;
            if (l.kind == Bars)
            {
                for (int e = 0; e < 8; e++)
                    if (at(l, l.eyes[e]) > 0)
                        eyes |= 1u << e;
                if (eyes == 0 && at(l, l.hue) > 0)
                    eyes = 255u;
                level = eyes == 0 ? 0.0 : level;
            }
            else if (l.kind != Laser && l.red >= 0)
                level *= std::max(at(l, l.white), std::max(at(l, l.red), std::max(at(l, l.green), at(l, l.blue)))) / 255.0;
            const bool was = l.lit;
            l.lit = was ? level > WIRE_GOES : level > WIRE_COMES;
            if (l.lit && was == false)
                l.hits++;
            if (l.lit && was && l.kind == Bars && eyes != l.now)
                l.steps++;
            l.level = level;
            l.now = eyes;
            const double pan = (at(l, l.pan) * 256.0 + at(l, l.panFine)) / 65536.0 * WIRE_PAN;
            const double tilt = (at(l, l.tilt) * 256.0 + at(l, l.tiltFine)) / 65536.0 * (l.kind == Bars ? 256.0 * WIRE_MIRROR : WIRE_TILT);
            if (l.aimed)
            {
                const double way = std::hypot(l.kind == Bars ? 0.0 : pan - l.wasPan, tilt - l.wasTilt);
                l.turn += way;
                if (l.lit)
                    l.fast = std::max(l.fast, way / seconds);
            }
            l.aimed = l.tilt >= 0;
            l.wasPan = pan;
            l.wasTilt = tilt;
            l.open = at(l, l.zoom) / 255.0;
        }
    }

    /** The bridge has said a new beat: when it sent it, and when it was here (one clock, ms; sent 0: it did not say) */
    void said(double sent, double got, double beatMs)
    {
        if (sent > 0.0 && m_sent > 0.0 && sent - m_sent < 4000.0 && beatMs > 0.0)
            m_beatNet = std::max(0.0, sent - m_sent - beatMs);
        m_sent = sent;
        m_got = got;
        m_beatWay = sent > 0.0 ? std::max(0.0, got - sent) : -1.0;
    }
    /** The engine is through with a beat. What is returned: the beat before it was late somewhere (a line for the night's log), or nothing */
    QString beat(double now)
    {
        const double app = m_got > 0.0 && now - m_got < 10000.0 ? now - m_got : -1.0;
        QString line;
        if (std::max(m_lastNet, std::max(m_lastWay, m_lastApp)) >= WIRE_LATE)          // (not `out`: nothing goes out while nothing changes)
            line = QStringLiteral("sig:late:net%1:way%2:app%3:out%4").arg(qRound(m_lastNet)).arg(qRound(m_lastWay)).arg(qRound(m_lastApp)).arg(qRound(m_beatOut));
        m_net = std::max(m_net, m_beatNet);
        m_way = std::max(m_way, m_beatWay);
        m_app = std::max(m_app, app);
        m_lastNet = m_beatNet;
        m_lastWay = m_beatWay;
        m_lastApp = app;
        m_got = m_beatNet = m_beatWay = m_beatOut = -1.0;
        m_through = now;
        m_waits = true;
        return line;
    }

    static QString head()
    {
        return QStringLiteral("time,beat,state,energy,head_on,head_level,head_hits,head_turn,head_fast,head_zoom,strobe_on,strobe_level,strobe_hits,"
                              "bar_on,bar_eyes,bar_hits,bar_steps,bar_tip,laser_on,laser_hits,mini_on,mini_level,mini_hits,net,way,app,out,track");
    }
    /** The bar that ends now, and the next begins */
    QString bar(double ms)
    {
        run(ms);
        QStringList out;
        const double time = std::max(1.0, ms - m_since);
        for (int kind = 0; kind < Kinds; kind++)
        {
            double on = 0.0, level = 0.0, hits = 0.0, turn = 0.0, fast = 0.0, zoom = 0.0, eyes = 0.0, steps = 0.0;
            int count = 0;
            for (const Lamp &l : std::as_const(m_lamps))
            {
                if (l.kind != kind)
                    continue;
                count++;
                on += l.on;
                level += l.light;
                zoom += l.wide;
                eyes += l.many;
                hits += l.hits;
                turn += l.turn;
                steps += l.steps;
                fast = std::max(fast, l.fast);
            }
            const double n = std::max(1, count), lit = std::max(1.0, on);
            out << num(100.0 * on / time / n);
            if (kind == Bars)
                out << num(eyes / lit, 1);
            else if (kind != Laser)
                out << num(100.0 * level / lit);
            out << num(hits / n, 1);
            if (kind == Heads)
                out << num(turn / n) << num(fast) << num(100.0 * zoom / lit);
            if (kind == Bars)
                out << num(steps / n, 1) << num(turn / n);
        }
        out << num(m_net) << num(m_way) << num(m_app) << num(m_out);
        clear(ms);
        return out.join(QLatin1Char(','));
    }

private:
    struct Lamp
    {
        int kind = 0, dmx = 0;
        int dim = -1, red = -1, green = -1, blue = -1, white = -1, hue = -1, zoom = -1, pan = -1, panFine = -1, tilt = -1, tiltFine = -1;
        int eyes[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
        // now
        bool lit = false, aimed = false;
        double level = 0.0, wasPan = 0.0, wasTilt = 0.0, open = 0.0;
        unsigned now = 0;
        // this bar
        double on = 0.0, light = 0.0, wide = 0.0, many = 0.0, turn = 0.0, fast = 0.0;
        int hits = 0, steps = 0;
    };
    QVector<Lamp> m_lamps;
    double m_ms = 0.0, m_since = 0.0, m_frame = 0.0, m_through = 0.0, m_sent = 0.0, m_got = -1.0;
    double m_net = -1.0, m_way = -1.0, m_app = -1.0, m_out = -1.0;                       // the bar's worst
    double m_beatNet = -1.0, m_beatWay = -1.0, m_beatOut = -1.0, m_lastNet = -1.0, m_lastWay = -1.0, m_lastApp = -1.0;
    bool m_waits = false;

    static QString num(double v, int digits = 0) { return QString::number(v, 'f', digits); }

    /** the time since the last frame belongs to what stood on the wire then */
    void run(double ms)
    {
        const double d = std::max(0.0, ms - m_ms);
        m_ms = ms;
        for (Lamp &l : m_lamps)
            if (l.lit)
            {
                l.on += d;
                l.light += d * l.level;
                l.wide += d * l.open;
                l.many += d * bits(l.now);
            }
    }
    static int bits(unsigned v) { int n = 0; for (; v != 0; v &= v - 1) n++; return n; }

    void clear(double ms)
    {
        for (Lamp &l : m_lamps)
        {
            l.on = l.light = l.wide = l.many = l.turn = l.fast = 0.0;
            l.hits = l.steps = 0;
        }
        m_ms = m_since = ms;
        m_net = m_way = m_app = m_out = -1.0;
    }

    static void channels(Fixture *fixture, Lamp *l)
    {
        int eyes = 0;
        for (quint32 i = 0; i < fixture->channels(); i++)
        {
            const QLCChannel *ch = fixture->channel(i);
            if (ch == nullptr)
                continue;
            const int at = int(i);
            const auto first = [at](int *where) { if (*where < 0) *where = at; };
            const bool fine = ch->controlByte() == QLCChannel::LSB;
            switch (ch->preset())
            {
            case QLCChannel::IntensityMasterDimmer: first(&l->dim); break;
            case QLCChannel::IntensityRed: first(&l->red); break;
            case QLCChannel::IntensityGreen: first(&l->green); break;
            case QLCChannel::IntensityBlue: first(&l->blue); break;
            case QLCChannel::IntensityWhite: first(&l->white); break;
            case QLCChannel::BeamZoomSmallBig: first(&l->zoom); break;
            default: break;
            }
            if (ch->group() == QLCChannel::Pan)
                first(fine ? &l->panFine : &l->pan);
            else if (ch->group() == QLCChannel::Tilt)
                first(fine ? &l->tiltFine : &l->tilt);
            else if (l->kind == Bars && eyes < 8 && ch->name().startsWith(QStringLiteral("Laser Color "), Qt::CaseInsensitive))
                l->eyes[eyes++] = at;
            else if (ch->group() == QLCChannel::Colour)
                first(&l->hue);
        }
    }
};

#endif
