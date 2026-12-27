/*
  Q Light Controller Plus
  trackfreeze.h

  TRACK_APP_FREEZE_R727 (Tobias 12-27, idea E: "Hold fingeren nede, og alt lys og al bevægelse står stille. Slip, og det kører
  videre på næste slag. God, når DJ'en stopper musikken et øjeblik"): the frame that stands while his finger is on FREEZE.

  Not a second engine: the engine and CONTROL go on underneath, and write to the wire as ever. Over them, last of all, lies one
  fader with no channels of its own. QLC+ tells who listens what the wire holds just before a fader writes (preWriteData), in the
  universe's own thread and inside its frame: there frame() writes what stands. So nothing slips past it, and nothing of it is
  left when it is gone. The strobes' ceiling, a grand master and the hazer are after it or beside it, as for everybody.

  What stands (stands(), from the frames of the last beat):
    a lamp that is lit      its colour now, as bright as it was at its brightest in that beat (a pump at its foot, a strobe between)
    a lamp that is dark     the brightest frame it had in that beat (a chase's dark step); dark all that beat: dark
    its own strobe          open; its own programmes off, the animation laser's turning at its slowest (it has no "stop here")
    a motor                 where it is, not where it was sent: the wire of the last seconds through a motor's speed, and its braking
  A bar whose mirror was on its way through the people stands dark.

  And away again (leaves()): the light is the engine's at once. A head glides from where it stood onto its way, no faster than its
  motors, low while it is far off (swing(), as CONTROL gives a head back); so does a mirror.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKFREEZE_H
#define TRACKFREEZE_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>
#include <QString>
#include <QVector>
#include <algorithm>
#include <cmath>

#include "fixture.h"
#include "mastertimer.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "trackaim.h"
#include "universe.h"

#define FREEZE_KEEPS_MS     3000         // the frames that are kept: a head's longest way is about that
#define FREEZE_LIT          0.02         // a lamp under this is dark
#define FREEZE_OWN          0.20         // its colour now is its own from this much of the brightest it had; under it, it is on its way out
#define FREEZE_PAN          (142.0 * 256.0)      // the motors, 16 bit steps a second (HEADS_PAN ...
#define FREEZE_TILT         (150.0 * 256.0)      // ... HEADS_TILT) ...
#define FREEZE_MIRROR       (120.0 * 256.0)      // ... and the laser bars' mirrors
#define FREEZE_EASE_MS      70.0         // a motor eases into its place (as ROOM draws it)
#define FREEZE_BRAKE        0.085        // seconds of its speed that it runs on when it is told to stop
#define FREEZE_GLIDE_MS     160.0        // the shortest way back onto the engine's
#define FREEZE_BACK_PAN     (180.0 / TRACK_AIM_PAN * 65536.0)        // ... at the most, steps a second: as CONTROL turns a lit head (CONTROL_PAN_SPEED ...
#define FREEZE_BACK_TILT    (110.0 / TRACK_AIM_TILT * 65536.0)       // ... CONTROL_TILT_SPEED), not all the motor has: a groove is calm
#define FREEZE_BACK_MIRROR  (90.0 * 256.0)
#define FREEZE_UNDER        24           // a bar's mirror may stand so far under home from 60 % ENERGY, not at all below (CONTROL_UNDER)

class TrackFreeze
{
public:
    /** What a channel is to a lamp that stands still */
    enum What { Dimmer = 0, Ink, Eye, Hue, Shutter, Effect, Slow, Still, Pan, PanFine, Tilt, TiltFine };
    struct Channel
    {
        int at = 0;                      // its place on the wire
        int what = Still;
        bool zeroed = false;             // QLC+ takes it to nought before every frame (HTP): what is read is always what the others gave
        int open = 0;                    // Shutter: open
        int value = 0;                   // ... frozen
        int mine = -1, under = -1;       // the last value written here; and what the others have on it
        bool light() const { return what < Still; }
    };
    struct Motor
    {
        int fine = -1, coarse = -1;      // places in Lamp::channels
        double speed = 0.0;
        double at = 0.0, off = 0.0;      // where it stands (16 bit); how far that was from the engine's when his finger was off
    };
    struct Lamp
    {
        QString group;
        int dmx = 0;
        bool laser = false;              // the animation laser: its dimmer is a switch, its picture is one piece
        bool bar = false, head = false;
        int home = -1;                   // a bar: its mirror's home, 8 bit
        QVector<Channel> channels;
        Motor pan, tilt;
        bool known = false;              // there is a frame to stand on (else the first one without his FLASH)
        double level = 1.0;              // MASTER, its fader, BLACKOUT and OFF against what they were
        bool through = false;            // his FLASH is on it: his newest hand
        double glide = 0.0;              // leaving: how long, ms
    };
    /** A frame that was on the wire, and what stood over the lamps then */
    struct Shot
    {
        qint64 ms = 0;
        QByteArray data;
        bool black = false;              // BLACKOUT
        QHash<QString, double> fader;    // group -> MASTER x its fader
        QSet<QString> off, held;         // groups that were OFF; that FLASH held
    };

    /* ---- the engine's thread ---- */

    static Lamp lampOf(Fixture *fixture, const QString &group, bool laser, bool bar)
    {
        Lamp lamp;
        lamp.group = group;
        lamp.dmx = int(fixture->address()) + 1;
        lamp.laser = laser;
        lamp.bar = bar;
        for (quint32 i = 0; i < fixture->channels(); i++)
        {
            const QLCChannel *qch = fixture->channel(i);
            Channel c;
            c.at = int(fixture->address() + i);
            c.what = qch == nullptr ? int(Still) : whatOf(qch, lamp);
            c.open = c.what == Shutter ? openOf(qch) : 0;
            c.zeroed = qch != nullptr && (qch->group() == QLCChannel::Intensity ? fixture->forcedLTPChannels().contains(int(i)) == false
                                                                                : fixture->forcedHTPChannels().contains(int(i)));
            const int place = int(lamp.channels.count());
            const auto first = [place](int *where) { if (*where < 0) *where = place; };
            if (c.what == Pan)
                first(&lamp.pan.coarse);
            else if (c.what == PanFine)
                first(&lamp.pan.fine);
            else if (c.what == Tilt)
                first(&lamp.tilt.coarse);
            else if (c.what == TiltFine)
                first(&lamp.tilt.fine);
            lamp.channels.append(c);
        }
        lamp.head = laser == false && bar == false && lamp.pan.coarse >= 0 && lamp.tilt.coarse >= 0;
        lamp.pan.speed = FREEZE_PAN;
        lamp.tilt.speed = bar ? FREEZE_MIRROR : FREEZE_TILT;
        return lamp;
    }

    /** What this lamp stands on. `shots`: the last seconds, the last one is now; `beat`: how far back a light counts, ms;
     *  `most`: MASTER x its fader now; `slider`: ENERGY */
    static void stands(Lamp &lamp, const QList<Shot> &shots, double beat, double most, double slider)
    {
        if (shots.isEmpty())
            return;
        const Shot &now = shots.last();
        motor(lamp, lamp.pan, shots);
        const double moved = motor(lamp, lamp.tilt, shots);
        int best = -1;
        double bright = 0.0;
        for (int i = int(shots.count()) - 1; i >= 0; i--)
        {
            // (the frame before the beat began still stood when it did)
            if (i + 1 < shots.count() && shots.at(i + 1).ms <= now.ms - qint64(beat))
                break;
            const Shot &s = shots.at(i);
            // another BLACKOUT, OFF since then, his FLASH: that light is not the look's
            if (s.held.contains(lamp.group) || s.black != now.black || s.off.contains(lamp.group) != now.off.contains(lamp.group))
                continue;
            const double was = s.fader.value(lamp.group, 1.0);
            double v = lightOf(lamp, s.data);
            if (lamp.laser == false)
                v = was < 0.005 ? std::min(v, most) : std::min(v * most / was, most);
            if (best < 0 || v > bright * 1.02 + 0.002)
            {
                best = i;
                bright = v;
            }
        }
        lamp.known = best >= 0;
        if (best < 0)
            return;                      // FLASH, all that beat: the first frame without it
        keep(lamp, now.data, shots.at(best).data, bright);
        if (lamp.bar && lamp.home >= 0 && moved > 2.0 * 256.0 && lamp.tilt.at / 256.0 - lamp.home > (slider < 0.60 ? 0.5 : FREEZE_UNDER + 0.5))
            for (Channel &c : lamp.channels)
                if (c.what == Dimmer)
                    c.value = 0;         // it was on its way through the people: it does not stand there lit
    }

    /** STUTTER, pressed while it stands: the light that stands is chopped */
    struct Stutter { bool on = false; qint64 beatAt = 0; double part = 0.0, stab = 0.0; };

    QMutex lock;                         // between the engine's thread and the universe's: everything below
    QVector<Lamp> lamps;
    Stutter stutter;
    bool on = false;                     // it writes
    bool leaving = false;                // ... his finger is off: only what has a way to go
    QElapsedTimer clock;                 // the engine's own

    /** His finger is off and the beat is here */
    void leaves()
    {
        QMutexLocker locker(&lock);
        if (on && leaving == false)
        {
            leaving = true;
            m_goes = -1.0;
        }
    }

    /* ---- the universe's thread: the frame, when everybody else has written ---- */
    void frame(Universe *universe, const QByteArray &wire)
    {
        QMutexLocker locker(&lock);
        if (on == false)
            return;
        const bool begins = leaving && m_goes < 0.0;
        m_goes = leaving ? (begins ? 0.0 : m_goes + double(MasterTimer::tick())) : -1.0;
        const bool dark = stutter.on && leaving == false && stutter.part > 1.0
                       && std::fmod(double(clock.elapsed() - stutter.beatAt), stutter.part) >= stutter.part - stutter.stab;
        bool more = false;
        for (Lamp &lamp : lamps)
        {
            for (Channel &c : lamp.channels)
            {
                const int v = c.at < wire.size() ? int(uchar(wire.at(c.at))) : 0;
                if (c.zeroed || c.mine < 0 || v != c.mine)
                    c.under = v;         // (one nobody writes any more keeps what stands there: that is mine)
            }
            if (leaving)
                more = leave(universe, lamp, begins) || more;
            else
                stand(universe, lamp, dark);
        }
        if (leaving && more == false)
            on = false;
    }

    /** A head that is far from where the engine has it gives little light (CONTROL's own: swingLight()) */
    static double swing(double degrees)
    {
        return degrees <= 12.0 ? 1.0 : degrees <= 45.0 ? 1.0 - 0.7 * (degrees - 12.0) / 33.0 : std::max(0.12, 0.30 - 0.18 * (degrees - 45.0) / 45.0);
    }

private:
    double m_goes = -1.0;                // ms since it began to leave

    static int whatOf(const QLCChannel *qch, const Lamp &lamp)
    {
        const bool fine = qch->controlByte() == QLCChannel::LSB;
        if (lamp.laser)
        {
            // its picture is one piece, taken whole from one frame; what turns, flows, breathes and draws by itself is slowed
            static const char *const moving[] = { "Color Flow", "Dynamic Effects Speed", "Automatic Scaling", "Pattern Rotates", "Wave", "Gradual Drawing" };
            for (const char *name : moving)
                if (qch->name().startsWith(QLatin1String(name), Qt::CaseInsensitive))
                    return Slow;
            return qch->preset() == QLCChannel::IntensityMasterDimmer ? Dimmer : Hue;
        }
        if (qch->group() == QLCChannel::Pan)
            return fine ? PanFine : Pan;
        if (qch->group() == QLCChannel::Tilt)
            return fine ? TiltFine : Tilt;
        if (qch->preset() == QLCChannel::IntensityMasterDimmer)
            return Dimmer;
        if (qch->group() == QLCChannel::Shutter || qch->preset() == QLCChannel::ShutterStrobeSlowFast || qch->preset() == QLCChannel::ShutterStrobeFastSlow)
            return Shutter;
        if (lamp.bar && qch->name().startsWith(QLatin1String("Laser Color "), Qt::CaseInsensitive))
            return Eye;
        if (qch->group() == QLCChannel::Intensity)
            return qch->preset() == QLCChannel::IntensityDimmer ? Hue : Ink;
        if (qch->group() == QLCChannel::Effect)
            return Effect;
        return qch->group() == QLCChannel::Colour || qch->preset() == QLCChannel::ColorRGBMixer ? Hue : Still;
    }

    static int openOf(const QLCChannel *qch)
    {
        const QList<QLCCapability *> caps = qch->capabilities();
        for (const QLCCapability *cap : caps)
            if (cap != nullptr && cap->preset() == QLCCapability::ShutterOpen)
                return int(cap->min());
        return 0;
    }

    /** The animation laser's own movements (its manual's table, by the channel's place): the slowest that is still the same picture */
    static int slowed(int place, int v)
    {
        switch (place)
        {
        case 2: return v < 10 ? v : 0;                                   // the colours flow: they stand
        case 6: return 2;                                                // a programme of its own (channel 6): its slowest
        case 8: return v < 16 ? v : v >= 216 ? 216 : 16 + (v - 16) / 40 * 40;       // it grows and shrinks: the band's slowest
        case 9: return v < 128 ? v : v < 192 ? 128 : 192;                // it turns: its slowest, the same way
        case 14: return v < 32 ? std::min(v, 2) : v / 32 * 32;           // the wave: the same height, its slowest
        case 15: return v < 128 ? v : 0;                                 // it draws itself, over and over: drawn
        default: return v;
        }
    }

    static int byteAt(const QByteArray &data, int at) { return at < data.size() ? int(uchar(data.at(at))) : 0; }

    /** How bright a lamp is on this frame, 0..1 (its own strobe open) */
    static double lightOf(const Lamp &lamp, const QByteArray &data)
    {
        int dim = -1, ink = -1, code = -1;
        for (const Channel &c : lamp.channels)
        {
            const int v = byteAt(data, c.at);
            if (c.what == Dimmer)
                dim = std::max(dim, v);
            else if (c.what == Ink)
                ink = std::max(ink, v);
            else if (lamp.bar && (c.what == Eye || c.what == Hue))
                code = std::max(code, v);
        }
        const double d = dim < 0 ? 1.0 : dim / 255.0;
        return lamp.bar ? (code > 0 ? d : 0.0) : lamp.laser ? (dim >= 10 ? 1.0 : 0.0) : ink < 0 ? (dim < 0 ? 0.0 : d) : d * ink / 255.0;
    }

    /** The lamp's channels as they stand: what is on it now, or the frame it was brightest on, at `bright` */
    static void keep(Lamp &lamp, const QByteArray &now, const QByteArray &best, double bright)
    {
        const double lit = lightOf(lamp, now);
        const bool own = lit >= FREEZE_LIT && (lamp.laser || lamp.bar || lit >= FREEZE_OWN * bright);
        const QByteArray &from = own ? now : best;
        int dimmers = 0, ink = 0;
        for (Channel &c : lamp.channels)
        {
            c.value = byteAt(c.light() ? from : now, c.at);
            dimmers += c.what == Dimmer ? 1 : 0;
            ink = std::max(ink, c.what == Ink ? c.value : 0);
        }
        // the colour of the frame, the light of the brightest: the dimmer carries it as far as it can, the colour the rest
        const double wants = bright * 255.0, colour = ink > 0 ? ink / 255.0 : 1.0;
        const double dim = dimmers > 0 ? std::min(255.0, wants / colour) : 255.0;
        const double more = ink > 0 && dim * colour > 0.0 ? wants / (dim * colour) : 1.0;
        for (int i = 0; i < lamp.channels.count(); i++)
        {
            Channel &c = lamp.channels[i];
            if (c.what == Dimmer && lamp.laser == false)
                c.value = bright < FREEZE_LIT / 2.0 ? 0 : int(std::lround(dim));
            else if (c.what == Ink)
                c.value = std::min(255, int(std::lround(c.value * more)));
            else if (c.what == Shutter)
                c.value = c.open;
            else if (c.what == Effect && lamp.laser == false && bright >= FREEZE_LIT)
                c.value = 0;
            else if (c.what == Slow)
                c.value = slowed(i, c.value);
        }
    }

    static double wireOf(const Lamp &lamp, const Motor &m, const QByteArray &data)
    {
        return byteAt(data, lamp.channels.at(m.coarse).at) * 256.0 + (m.fine < 0 ? 0 : byteAt(data, lamp.channels.at(m.fine).at));
    }

    /** Where a motor is, after all it has been told in the last seconds; what is returned: how far it was told to go in the last 300 ms */
    static double motor(const Lamp &lamp, Motor &m, const QList<Shot> &shots)
    {
        if (m.coarse < 0)
            return 0.0;
        double at = wireOf(lamp, m, shots.first().data), way = 0.0, least = 65536.0, most = 0.0;
        for (int i = 0; i < shots.count(); i++)
        {
            const double to = wireOf(lamp, m, shots.at(i).data);
            if (i + 1 == shots.count() || shots.at(i + 1).ms >= shots.last().ms - 300)
            {
                least = std::min(least, to);
                most = std::max(most, to);
            }
            const qint64 until = i + 1 < shots.count() ? shots.at(i + 1).ms : shots.last().ms + 10;
            for (qint64 t = shots.at(i).ms; t < until; t += 10)
            {
                const double by = m.speed * 0.010;
                way = std::max(-by, std::min(by, (to - at) * (1.0 - std::exp(-10.0 / FREEZE_EASE_MS))));
                at += way;
            }
        }
        const double goes = wireOf(lamp, m, shots.last().data) - at, brakes = std::fabs(way) * 100.0 * FREEZE_BRAKE + 128.0;
        m.at = std::max(0.0, std::min(65535.0, at + std::max(-brakes, std::min(brakes, goes))));
        return most - least;
    }

    static void put(Universe *universe, Channel &c, int v)
    {
        c.mine = std::max(0, std::min(255, v));
        universe->write(c.at, uchar(c.mine), true);
    }
    static void put(Universe *universe, Lamp &lamp, const Motor &m, double at)
    {
        const int v = int(std::max(0.0, std::min(65535.0, at)));
        put(universe, lamp.channels[m.coarse], m.fine < 0 ? int(std::lround(v / 256.0)) : v / 256);
        if (m.fine >= 0)
            put(universe, lamp.channels[m.fine], v % 256);
    }
    /** The others have this channel again (one that nobody writes any more is put back once) */
    static void free(Universe *universe, Channel &c)
    {
        if (c.mine >= 0 && c.zeroed == false && c.under >= 0 && c.under != c.mine)
            universe->write(c.at, uchar(c.under), true);
        c.mine = -1;
    }

    void stand(Universe *universe, Lamp &lamp, bool dark)
    {
        if (lamp.pan.coarse >= 0 && lamp.laser == false)
            put(universe, lamp, lamp.pan, lamp.pan.at);
        if (lamp.tilt.coarse >= 0 && lamp.laser == false)
            put(universe, lamp, lamp.tilt, lamp.tilt.at);
        if (lamp.known == false && lamp.through == false)
        {
            // his FLASH was on it when his finger came, all the beat before too: now it is off, and what is under it stands
            QByteArray data(UNIVERSE_SIZE, char(0));
            for (const Channel &c : std::as_const(lamp.channels))
                if (c.at < data.size())
                    data[c.at] = char(std::max(0, c.under));
            keep(lamp, data, data, lightOf(lamp, data));
            lamp.known = true;
        }
        // a lamp without a dimmer is turned down on its colours
        bool dimmed = false;
        for (const Channel &c : std::as_const(lamp.channels))
            dimmed = dimmed || c.what == Dimmer;
        const double level = dark ? 0.0 : lamp.level;
        for (Channel &c : lamp.channels)
        {
            if (c.what > Still)
                continue;
            if (lamp.through)
            {
                if (c.light())
                    free(universe, c);   // his FLASH
                continue;
            }
            const bool carries = c.what == Dimmer || (dimmed == false && c.what == Ink);
            put(universe, c, carries ? int(std::lround(c.value * level)) : c.value);
        }
    }

    /** True: this lamp still has a way to go */
    bool leave(Universe *universe, Lamp &lamp, bool begins)
    {
        const auto theirs = [&lamp](const Motor &m) {
            return lamp.channels.at(m.coarse).under * 256.0 + (m.fine < 0 ? 0 : lamp.channels.at(m.fine).under);
        };
        const bool turns = lamp.laser == false && lamp.pan.coarse >= 0, tilts = lamp.laser == false && lamp.tilt.coarse >= 0;
        if (begins)
        {
            for (Channel &c : lamp.channels)
                if (c.what <= Still)
                    free(universe, c);
            lamp.pan.off = turns ? lamp.pan.at - theirs(lamp.pan) : 0.0;
            lamp.tilt.off = tilts ? lamp.tilt.at - theirs(lamp.tilt) : 0.0;
            // half as long again as the way takes: it starts and lands softly, and is fastest in the middle
            const double way = std::max(std::fabs(lamp.pan.off) / FREEZE_BACK_PAN, std::fabs(lamp.tilt.off) / (lamp.bar ? FREEZE_BACK_MIRROR : FREEZE_BACK_TILT));
            lamp.glide = std::fabs(lamp.pan.off) + std::fabs(lamp.tilt.off) < 64.0 ? 0.0 : std::max(FREEZE_GLIDE_MS, 1500.0 * way);
        }
        if (turns == false && tilts == false)
            return false;
        if (m_goes >= lamp.glide)
        {
            for (Channel &c : lamp.channels)
                free(universe, c);
            return false;
        }
        const double u = m_goes / lamp.glide, left = 1.0 - u * u * (3.0 - 2.0 * u);
        const double panTo = turns ? theirs(lamp.pan) : 0.0, tiltTo = tilts ? theirs(lamp.tilt) : 0.0;
        const double pan = panTo + left * lamp.pan.off, tilt = tiltTo + left * lamp.tilt.off;
        if (turns)
            put(universe, lamp, lamp.pan, pan);
        if (tilts)
            put(universe, lamp, lamp.tilt, tilt);
        const double light = lamp.head ? swing(away(lamp.dmx, pan, tilt, panTo, tiltTo)) : 1.0;
        for (Channel &c : lamp.channels)
            if (c.what == Dimmer)
            {
                if (light < 0.999)
                    put(universe, c, int(std::lround(c.under * light)));
                else
                    free(universe, c);
            }
        return true;
    }

    /** Degrees between where a head stands and where it goes: the light's own way - and at least what its motors have to sweep to
     *  get there (the same place can be had with the head turned right round) */
    static double away(int dmx, double pan, double tilt, double pan2, double tilt2)
    {
        const double turn = std::fabs(pan - pan2) / 65536.0 * TRACK_AIM_PAN, lean = std::fabs(tilt - tilt2) / 65536.0 * TRACK_AIM_TILT;
        const TrackAimHead *h = trackAimHead(dmx);
        if (h == nullptr)
            return std::max(turn, lean);
        double b = 0.0, o = 0.0, b2 = 0.0, o2 = 0.0;
        trackAimLook(*h, pan, tilt, &b, &o);
        trackAimLook(*h, pan2, tilt2, &b2, &o2);
        const double off = std::max(std::fabs(o), std::fabs(o2));
        return std::max(lean, std::min(turn, 180.0) * std::sin(trackAimRad(std::min(90.0, off))));
    }
};

#endif
