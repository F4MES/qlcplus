/*
  Q Light Controller Plus
  trackwavedata.h

  TRACK_APP_LIVEDECK_R702 (Tobias 12-23: "I like live deck best, so build it all with that one"): the song behind
  the Track page's live deck - the CDJ's own waveform, made ready for drawing - and the clock that says where the
  song is now, between two beats. Nothing here knows of the light, the page or the network: TrackManager fills it,
  TrackWave (trackwave.cpp) draws it.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKWAVEDATA_H
#define TRACKWAVEDATA_H

#include <QSharedPointer>
#include <QMetaType>
#include <QByteArray>
#include <QString>
#include <QVector>
#include <QMutex>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>

#define TRACKWAVE_FRAMES_MS 0.15             // the CDJ's detail waveform: 150 frames a second

/** One song. Filled on the GUI thread, then only read - except what prepare() makes, once, on whichever thread
 *  asks first (a lock and a flag). prepare() is the prototype's own arithmetic (wave2/b/index.html, prep()):
 *  its pictures are the ones Tobias chose. */
class TrackWaveData
{
public:
    typedef QSharedPointer<TrackWaveData> Ptr;

    /* ---- as it came ---- */
    QString m_title;
    int m_player = -1;
    int m_beats = 0;
    qreal m_bpm = 0.0;
    qreal m_durationMs = 0.0;                // what BLT says, for a song without frames
    QVector<quint16> m_raw;                  // a frame: height << 9 | low << 6 | mid << 3 | high (0-31, 0-7 each)
    QVector<quint32> m_grid;                 // ms of every beat
    QVector<quint8> m_level, m_low, m_high, m_kick;   // one value a beat, 0-255: a song without frames
    bool m_wait = false;                     // the frames may still come: do not draw the coarse one yet

    /* ---- what is drawn, one value a frame, 0..1 ---- */
    enum Band { Bass = 0, Kick, Mid, High, BandCount };
    enum View { Overview = 0, Roll, Open, ViewCount };
    const QVector<float> &band(View view, Band band) const { return m_set[view][band]; }

    /* TRACK_APP_MIXVIEW_R704: the other drawing (WAVE 2, prepareOne()): the low end, the low end with the voice and
     * the chords, the hats */
    enum OneBand { Low = 0, LowMid, Hats, OneCount };
    const QVector<float> &one(OneBand band) const { return m_one[band]; }

    /** ... and how many of them a ms: the CDJ's own, half of it (a quarter ...) for a song past half an hour */
    double rate() const { return m_rate; }

    bool coarse() const { return m_raw.isEmpty(); }

    qreal lengthMs() const
    {
        if (m_raw.isEmpty() == false)
            return m_raw.count() / TRACKWAVE_FRAMES_MS;
        const qreal beats = m_beats > 0 ? beatMs(m_beats + 1) : 0.0;
        return m_durationMs > 0.8 * beats ? m_durationMs : beats;     // never shorter than its own beats
    }

    /** ms of a beat (1 = the first), fractions between two beats; before the first and past the last at the tempo there */
    qreal beatMs(qreal beat) const
    {
        const int n = m_grid.count();
        if (n < 2)
            return (beat - 1.0) * plainMs();
        const qreal b = beat - 1.0;
        const int i = qMax(0, qMin(n - 2, int(std::floor(b))));
        return m_grid.at(i) + (b - i) * (qreal(m_grid.at(i + 1)) - qreal(m_grid.at(i)));
    }

    qreal beatAt(qreal ms) const
    {
        const int n = m_grid.count();
        if (n < 2)
            return 1.0 + ms / plainMs();
        int a = 0, z = n - 1;
        if (ms <= m_grid.at(0))
            return 1.0 + (ms - m_grid.at(0)) / step(0);
        if (ms >= m_grid.at(z))
            return n + (ms - m_grid.at(z)) / step(z - 1);
        while (z - a > 1)
        {
            const int q = (a + z) / 2;
            if (m_grid.at(q) <= ms)
                a = q;
            else
                z = q;
        }
        return a + 1 + (ms - m_grid.at(a)) / step(a);
    }

    /** how long a beat is here - over the eight round it, the grid's own ms are whole numbers */
    qreal beatLength(int beat) const
    {
        const int n = m_grid.count();
        if (n < 2)
            return plainMs();
        const int a = qMax(0, qMin(n - 2, beat - 5)), z = qMax(a + 1, qMin(n - 1, beat + 3));
        const qreal len = (qreal(m_grid.at(z)) - qreal(m_grid.at(a))) / (z - a);
        return len > 100.0 ? len : plainMs();
    }

    bool prepared() const { return m_ready; }

    void prepare()
    {
        QMutexLocker lock(&m_lock);
        if (m_ready)
            return;
        if (m_raw.isEmpty())
            prepareCoarse();
        else
            prepareRaw();
        m_ready = true;
    }

    /** TRACK_APP_MIXVIEW_R704: ... and the other drawing's bands, the first time somebody wants that one. A lock of its
     *  own: a finger on the wave (suggest()) never waits for them */
    void prepareOne()
    {
        prepare();
        QMutexLocker lock(&m_oneLock);
        if (m_oneReady)
            return;
        if (m_raw.isEmpty())
            oneCoarse();
        else
            oneRaw();
        m_oneReady = true;
    }

    /** the kind the music suggests at a beat - for a flag just put there (the prototype's suggest()) */
    QString suggest(int beat)
    {
        prepare();
        const auto kicks = [this](int p, int q) {
            qreal c = 0.0;
            int n = 0;
            for (int i = qMax(1, p); i < q && i <= m_beats && i < m_kicks.count(); i++, n++)
                c += m_kicks.at(i);
            return n > 0 ? c / n : 0.0;
        };
        const auto loudness = [this](int p, int q) {
            p = qMax(1, qMin(m_beats, p));
            q = qMax(1, qMin(m_beats, q));
            return mean(m_height, roundInt(beatMs(p) * m_rate), roundInt(beatMs(q) * m_rate));
        };
        if (beat <= 4)
            return QStringLiteral("intro");
        const qreal l = loudness(beat, beat + 16), m = loudness(beat - 8, beat);
        if (m_beats - beat <= 48 && l < loudness(beat - 16, beat) * 0.9)
            return QStringLiteral("outro");
        if (kicks(beat, beat + 16) > 0.55)
        {
            if (kicks(beat - 8, beat) < 0.4 || l > m * 1.35)
                return QStringLiteral("drop");
            return l < m * 0.85 ? QStringLiteral("normal") : QStringLiteral("drive");
        }
        return loudness(beat + 16, beat + 32) > l * 1.2
               || loudness(beat + 8, beat + 16) > loudness(beat, beat + 8) * 1.3 ? QStringLiteral("build")
                                                                                 : QStringLiteral("break");
    }

    /** the frames and the grid as the reader sends them (base64, little endian); false: not a waveform */
    bool setPacked(const QByteArray &frames64, const QByteArray &grid64)
    {
        const QByteArray frames = QByteArray::fromBase64(frames64), grid = QByteArray::fromBase64(grid64);
        const int n = int(frames.size() / 2), g = int(grid.size() / 4);
        if (n < 150 || n > 150 * 60 * 90 || (frames.size() & 1) || (grid.size() & 3) || g < 2 || g > 40000)
            return false;
        const uchar *f = reinterpret_cast<const uchar *>(frames.constData());
        const uchar *t = reinterpret_cast<const uchar *>(grid.constData());
        QVector<quint32> beats(g);
        for (int i = 0; i < g; i++, t += 4)
        {
            beats[i] = quint32(t[0]) | quint32(t[1]) << 8 | quint32(t[2]) << 16 | quint32(t[3]) << 24;
            if (beats.at(i) > 6u * 3600u * 1000u || (i > 0 && beats.at(i) <= beats.at(i - 1)))
                return false;                // the times of the beats only ever rise
        }
        m_raw.resize(n);
        for (int i = 0; i < n; i++, f += 2)
            m_raw[i] = quint16(f[0] | f[1] << 8);
        m_grid = beats;
        return true;
    }

    static int roundInt(qreal v) { return int(std::floor(v + 0.5)); }

private:
    qreal plainMs() const { return m_bpm > 20.0 ? 60000.0 / m_bpm : 500.0; }
    qreal step(int i) const { return qMax(1.0, qreal(m_grid.at(i + 1)) - qreal(m_grid.at(i))); }

    /* ---- the prototype's own tools ---- */
    static QVector<float> slide(const QVector<float> &a, int r)        // the highest within r frames to either side
    {
        const int n = a.count();
        QVector<float> o(n);
        const float *in = a.constData();
        float *out = o.data();
        for (int i = 0; i < n; i++)
        {
            const int e = qMin(n - 1, i + r);
            float m = in[i];
            for (int j = qMax(0, i - r); j <= e; j++)
                m = qMax(m, in[j]);
            out[i] = m;
        }
        return o;
    }

    static QVector<float> box(const QVector<float> &a, int r)          // the mean within r frames to either side
    {
        const int n = a.count();
        QVector<float> o(n);
        double s = 0.0;
        int c = 0;
        for (int i = 0; i < qMin(n, r); i++, c++)
            s += a.at(i);
        for (int i = 0; i < n; i++)
        {
            if (i + r < n) { s += a.at(i + r); c++; }
            if (i - r - 1 >= 0) { s -= a.at(i - r - 1); c--; }
            o[i] = float(qMax(0.0, s / c));
        }
        return o;
    }

    static QVector<float> fall(const QVector<float> &a, double q)      // up at once, down by q a frame
    {
        QVector<float> o(a.count());
        double e = 0.0;
        for (int i = 0; i < a.count(); i++)
        {
            e = qMax(double(a.at(i)), e * q);
            o[i] = float(e);
        }
        return o;
    }

    static double mean(const QVector<float> &a, int i, int j)
    {
        double s = 0.0;
        int c = 0;
        for (i = qMax(0, i); i < j && i < a.count(); i++, c++)
            s += a.at(i);
        return c > 0 ? s / c : 0.0;
    }

    static double peak(const QVector<float> &a, int i, int j)
    {
        double m = 0.0;
        for (i = qMax(0, i); i < j && i < a.count(); i++)
            m = qMax(m, double(a.at(i)));
        return m;
    }

    // the whole song: loudness (half the mean, half the peaks) rather than peaks alone, or every loud part is
    // one flat slab
    static QVector<float> loud(const QVector<float> &a)
    {
        const QVector<float> p = box(slide(a, 16), 14), m = box(a, 40);
        QVector<float> o(a.count());
        for (int i = 0; i < o.count(); i++)
            o[i] = float(0.42 * p.at(i) + 0.95 * m.at(i));
        QVector<float> s = o;
        const int at = qMin(int(s.count()) - 1, int(s.count() * 0.985));
        std::nth_element(s.begin(), s.begin() + at, s.end());
        const double q = 1.0 / qMax(0.35, double(s.at(at)));
        for (int i = 0; i < o.count(); i++)
            o[i] = float(qMin(1.0, o.at(i) * q));
        return o;
    }

    void prepareRaw()
    {
        const int n = m_raw.count(), beats = qMax(0, qMin(m_beats, int(m_grid.count())));
        QVector<float> low(n), mid(n), high(n);
        m_height.resize(n);
        // the CDJ's colour is the share of the strongest band: height x share = a band of its own. A blue
        // waveform has no bands (0 0 0 all through): its height is all there is, drawn as the body and the kicks in it
        bool blue = true;
        for (int i = 0; i < n && blue; i++)
            blue = (m_raw.at(i) & 511) == 0;
        for (int i = 0; i < n; i++)
        {
            const quint16 v = m_raw.at(i);
            const float h = float((v >> 9 & 31) / 31.0);
            m_height[i] = h;
            const int r = v >> 6 & 7, g = v >> 3 & 7, b = v & 7;
            low[i] = blue ? h : float(h * r / 7.0);
            mid[i] = blue ? h * 0.55f : float(h * g / 7.0);
            high[i] = blue ? h * 0.35f : float(h * b / 7.0);
        }

        // kicks: on the beat where the low end strikes (more than the rest of the beat, or more than just
        // before), and any other hard low strike
        QVector<quint8> kick(beats + 5, 0);
        QVector<double> hit(beats + 5, 0.0);
        for (int b = 1; b <= beats; b++)
        {
            const int i0 = roundInt(beatMs(b) * TRACKWAVE_FRAMES_MS), i1 = roundInt(beatMs(b + 1) * TRACKWAVE_FRAMES_MS);
            const double a = hit[b] = peak(low, i0 - 3, i0 + 11);
            if (a > 0.5 && (a - mean(low, i0 + 30, i1 - 8) > 0.14 || a - mean(low, i0 - 10, i0 - 2) > 0.25))
                kick[b] = 1;
        }
        // a kick under a held bass note has no edge of its own: it counts when the low end is there and the
        // kicks go on on both sides
        const QVector<quint8> sure = kick;
        for (int b = 2; b < beats; b++)
            if (sure.at(b) == 0 && hit.at(b) > 0.6 && (sure.at(b - 1) || (b > 2 && sure.at(b - 2)))
                && (sure.at(b + 1) || sure.at(b + 2)))
                kick[b] = 1;
        QVector<int> on;
        for (int b = 1; b <= beats; b++)
            if (kick.at(b))
            {
                const int i0 = roundInt(beatMs(b) * TRACKWAVE_FRAMES_MS);
                int i = qMax(0, i0 - 3);
                while (i < i0 + 11 && i < n && low.at(i) < hit.at(b) * 0.5)
                    i++;
                on.append(i);
            }
        for (int i = 8; i < n - 4; i++)
        {
            if (low.at(i) <= 0.45f)
                continue;
            const double p = peak(low, i, i + 4);
            if (p <= 0.62 || p - mean(low, i - 8, i - 1) <= 0.36)
                continue;
            bool taken = false;
            for (int k = 0; k < on.count() && taken == false; k++)
                taken = std::abs(on.at(k) - i) < 20;
            if (taken == false)
                on.append(i);
        }
        std::sort(on.begin(), on.end());
        m_kicks = kick;

        const QVector<float> body = fall(low, 0.93);
        QVector<float> sail(n, 0.0f);
        for (int q = 0; q < on.count(); q++)
        {
            const int s = on.at(q), e = qMin(qMin(n, q + 1 < on.count() ? on.at(q + 1) : n), s + 38);
            for (int i = s; i < e; i++)
                sail[i] = float(qMin(double(body.at(i)), i - s < 5 ? 1.0 : qMax(0.0, 1.0 - (i - s - 5) / 32.0)));
        }

        m_set[Roll][Bass] = m_set[Open][Bass] = box(body, 1);
        m_set[Roll][Kick] = m_set[Open][Kick] = box(sail, 1);
        m_set[Roll][Mid] = box(slide(mid, 4), 4);
        m_set[Roll][High] = box(slide(high, 2), 2);
        m_set[Open][Mid] = box(slide(mid, 3), 3);
        m_set[Open][High] = box(slide(high, 1), 1);

        const QVector<float> l = loud(body), k = box(slide(sail, 40), 12);
        QVector<float> kk(n);
        for (int i = 0; i < n; i++)
            kk[i] = k.at(i) > 0.42f ? l.at(i) : qMin(l.at(i), k.at(i) * 0.6f);
        m_set[Overview][Bass] = l;
        m_set[Overview][Kick] = kk;
        m_set[Overview][High] = loud(high);

        // a set recorded as one long file: no more than half an hour's worth of frames is kept, the highest of each
        // two (four ...) - an hour and a half of them is 32 MB
        int by = 1;
        while (n / by > KeepFrames)
            by *= 2;
        if (by == 1)
            return;
        for (int b = 0; b < BandCount; b++)
        {
            m_set[Roll][b] = thin(m_set[Roll][b], by);
            m_set[Open][b] = b < Mid ? m_set[Roll][b] : thin(m_set[Open][b], by);
            m_set[Overview][b] = thin(m_set[Overview][b], by);
        }
        m_height = thin(m_height, by);
        m_rate = TRACKWAVE_FRAMES_MS / by;
    }

    static QVector<float> thin(const QVector<float> &a, int by)
    {
        QVector<float> o((a.count() + by - 1) / by, 0.0f);
        for (int i = 0; i < a.count(); i++)
            o[i / by] = qMax(o.at(i / by), a.at(i));
        return o;
    }

    // no frames (an older reader, the test track): the same shapes from the one value a beat - a sail where the
    // kick curve says there is one, the body and the voice as lines from beat to beat. Coarse, and never empty
    void prepareCoarse()
    {
        const int beats = qMax(qMax(int(m_level.count()), int(m_low.count())), qMax(m_beats, 1));
        const double length = qMax(lengthMs(), 1000.0);
        m_rate = qMin(TRACKWAVE_FRAMES_MS, KeepFrames / length);         // however long it is, all of it is drawn
        const double part = m_rate / TRACKWAVE_FRAMES_MS;
        const int n = qMax(1, int(std::ceil(length * m_rate)));
        const auto at = [](const QVector<quint8> &a, int b, double none) {
            return a.isEmpty() ? none : a.at(qMax(0, qMin(int(a.count()) - 1, b))) / 255.0;
        };
        QVector<float> body(n), sail(n, 0.0f), mid(n), high(n);
        m_height.resize(n);
        m_kicks = QVector<quint8>(beats + 5, 0);
        for (int b = 0; b < beats; b++)
        {
            const double lv = at(m_level, b, 0.3), lo = m_low.isEmpty() ? lv : at(m_low, b, lv), ki = at(m_kick, b, 0.0);
            m_kicks[b + 1] = ki > 0.35 ? 1 : 0;
            const int s = roundInt(beatMs(b + 1) * m_rate);
            if (m_kicks.at(b + 1))
                for (int i = qMax(0, s); i < qMin(n, s + qMax(1, roundInt(38 * part))); i++)
                    sail[i] = float(qMax(lo, ki) * ((i - s) / part < 5 ? 1.0 : qMax(0.0, 1.0 - ((i - s) / part - 5) / 32.0)));
        }
        double tail = 0.0;
        const double fade = std::pow(0.955, 1.0 / part);
        for (int i = 0; i < n; i++)
        {
            const double beat = beatAt(i / m_rate) - 1.0;       // 0 = the first beat's own start
            const int b = int(std::floor(beat - 0.5));                       // a beat's value stands at its middle
            const double f = beat - 0.5 - b;
            const auto line = [&at, b, f](const QVector<quint8> &a, double none) {
                return at(a, b, none) * (1.0 - f) + at(a, b + 1, none) * f;
            };
            const double lv = line(m_level, 0.3), lo = m_low.isEmpty() ? lv : line(m_low, lv);
            const double hi = line(m_high, lv * 0.5), ki = line(m_kick, 0.0);
            m_height[i] = float(lv);
            tail = qMax(double(sail.at(i)), tail * fade);       // a kick's dark side, as the frames show it
            body[i] = float(qMax(tail, lo * (1.0 - 0.6 * ki)));
            mid[i] = float(qMax(0.0, lv - 0.9 * lo) * 0.9 + 0.1 * lv);   // the voice is what the low end is not
            high[i] = float(hi * 0.55);
        }
        m_set[Roll][Bass] = m_set[Open][Bass] = box(body, 1);
        m_set[Roll][Kick] = m_set[Open][Kick] = box(sail, 1);
        m_set[Roll][Mid] = m_set[Open][Mid] = mid;
        m_set[Roll][High] = m_set[Open][High] = high;
        const QVector<float> l = loud(body), k = box(slide(sail, 40), 12);
        QVector<float> kk(n);
        for (int i = 0; i < n; i++)
            kk[i] = k.at(i) > 0.42f ? l.at(i) : qMin(l.at(i), k.at(i) * 0.6f);
        m_set[Overview][Bass] = l;
        m_set[Overview][Kick] = kk;
        m_set[Overview][High] = loud(high);
    }

    /* ---- the other drawing: the prototype's own arithmetic too (wave2/mix/index.html, one()) ---- */
    // up at once, down by q a frame; then only what falls is evened out - the attack stays as steep as it is
    static QVector<float> attack(const QVector<float> &a, double q)
    {
        const int n = a.count();
        QVector<float> o(n);
        double e = 0.0;
        for (int i = 0; i < n; i++)
        {
            e = qMax(double(a.at(i)), e * q);
            if (e < 0.004)
                e = 0.0;
            o[i] = float(e);
        }
        float *v = o.data();
        for (int k = 0; k < 2; k++)
            for (int i = 1; i < n - 1; i++)
                if (v[i + 1] <= v[i])
                    v[i] = float((double(v[i - 1]) + 2.0 * v[i] + v[i + 1]) / 4.0);
        return o;
    }

    // the loudest of the song reaches the top
    void oneGain()
    {
        const QVector<float> &all = m_one[LowMid];
        QVector<float> s = all;
        const int at = qMin(int(s.count()) - 1, int(s.count() * 0.9985));
        std::nth_element(s.begin(), s.begin() + at, s.end());
        const double gain = 0.98 / qMax(0.3, double(s.at(at)));
        for (int b = Low; b <= LowMid; b++)
            for (float &v : m_one[b])
                v = float(qMin(1.0, v * gain));
    }

    void oneRaw()
    {
        const int n = m_raw.count(), by = qMax(1, roundInt(TRACKWAVE_FRAMES_MS / m_rate));
        QVector<float> low(n), both(n), hats(n);
        bool blue = true;                    // no bands in it (see prepareRaw()): the kicks found in its height
        for (int i = 0; i < n && blue; i++)
            blue = (m_raw.at(i) & 511) == 0;
        const QVector<float> &sail = m_set[Roll][Kick];
        for (int i = 0; i < n; i++)
        {
            const quint16 v = m_raw.at(i);
            const double h = (v >> 9 & 31) / 31.0;
            const int r = v >> 6 & 7, g = v >> 3 & 7, b = v & 7, sum = qMax(1, r + g + b);
            low[i] = blue ? float(qMin(h, double(sail.at(qMin(int(sail.count()) - 1, i / by))))) : float(h * r / sum);
            both[i] = blue ? float(h) : float(h * (r + g) / sum);
            hats[i] = float(std::tanh(blue ? 0.5 * h : 2.1 * h * b / sum) / 0.97);
        }
        m_one[Low] = attack(low, 0.9);
        m_one[LowMid] = attack(both, 0.9);
        m_one[Hats] = attack(hats, 0.82);
        oneGain();
        if (by > 1)
            for (QVector<float> &band : m_one)
                band = thin(band, by);
    }

    // no frames: from the one value a beat the strokes a beat has on average in the real ones - the kick's sail, the
    // voice behind it with the beat and between two, the hats on every quarter of it
    void oneCoarse()
    {
        const int n = m_height.count(), beats = qMax(qMax(int(m_level.count()), int(m_low.count())), qMax(m_beats, 1));
        const double slower = TRACKWAVE_FRAMES_MS / m_rate;              // a frame here is that many of the CDJ's
        const auto at = [](const QVector<quint8> &a, int b, double none) {
            return a.isEmpty() ? none : a.at(qMax(0, qMin(int(a.count()) - 1, b))) / 255.0;
        };
        QVector<float> low(n, 0.0f), voice(n, 0.0f), hats(n, 0.0f);
        for (int b = 0; b < beats; b++)
        {
            const double start = beatMs(b + 1) * m_rate, length = qMax(1.0, beatMs(b + 2) * m_rate - start);
            const double lv = at(m_level, b, 0.3), lo = m_low.isEmpty() ? lv : at(m_low, b, lv);
            const double ki = at(m_kick, b, 0.0), hi = at(m_high, b, lv * 0.5);
            const auto stroke = [n, start, length, slower](QVector<float> &a, double place, double v) {
                const int s = roundInt(start + place * length);
                for (int i = qMax(0, s); i < qMin(n, s + qMax(1, roundInt(3.0 / slower))); i++)
                    a[i] = qMax(a.at(i), float(v));
            };
            if (ki > 0.35)
                for (int i = qMax(0, roundInt(start)); i < qMin(n, roundInt(start + length)); i++)
                {
                    const double u = (i - start) / length;
                    low[i] = float(qMax(lo, ki) * qMax(0.16 - 0.1 * u, qMin(1.0 - 0.3 * u, 1.0 - (u - 0.15) * 2.4)));
                }
            else
            {
                stroke(low, 0.0, 0.45 * lo);
                stroke(low, 0.5, 0.3 * lo);
            }
            const double v = qMax(0.0, lv - 0.9 * lo) * 0.9 + 0.1 * lv;  // what the low end is not
            stroke(voice, 0.0, v);
            stroke(voice, 0.5, ki > 0.35 ? qMax(v, 0.4 * lv) : 0.75 * v);
            stroke(voice, 0.75, 0.6 * v);
            for (int k = 0; k < 4; k++)
                stroke(hats, k * 0.25, hi * (k == 0 ? 0.8 : (k == 2 ? 0.7 : 0.45)));
        }
        m_one[Low] = attack(low, std::pow(0.92, slower));
        m_one[LowMid] = attack(voice, std::pow(0.95, slower));
        m_one[Hats] = attack(hats, std::pow(0.92, slower));
        for (int i = 0; i < n; i++)
            m_one[LowMid][i] = qMax(m_one[LowMid].at(i), m_one[Low].at(i));
        oneGain();
    }

    static constexpr int KeepFrames = 150 * 60 * 30;

    QMutex m_lock;
    std::atomic<bool> m_ready { false };
    double m_rate = TRACKWAVE_FRAMES_MS;
    QVector<float> m_set[ViewCount][BandCount];
    QMutex m_oneLock;
    bool m_oneReady = false;
    QVector<float> m_one[OneCount];
    QVector<float> m_height;
    QVector<quint8> m_kicks;                 // by beat, 1 = the first
};
Q_DECLARE_METATYPE(TrackWaveData::Ptr)

/** Where the song is, smooth between the beats (TrackManager::wavePosMs).
 *
 *  The reader says a place now and then: at every beat, and with a newer one five times a second in between. What it
 *  says is right when it is sent and only ever LATE when it is heard (the queue, the socket, a busy GUI thread) - so
 *  the song runs on its own at the deck's tempo, and the places said tell how far that is off: the best of the last
 *  four seconds count, a late one is no news. A slight difference is walked off within half a second (a change of
 *  speed nobody sees), a big one is a jump and is taken at once. All times are ms on a clock that only rises. */
class TrackWaveClock
{
public:
    void reset()
    {
        *this = TrackWaveClock();
    }

    bool known() const { return m_known; }
    bool running() const { return m_known && m_run; }

    /** the deck's tempo against the song's own: 1 = no pitch */
    void setRate(double now, double rate)
    {
        if (rate < 0.02 || rate > 4.0)
            return;
        walk(now);
        m_rate = rate;
    }

    /** the reader says: the song is at ms now. beat = how long a beat is there; sure = the place itself was read
     *  (false: only the number of the beat, which can come up to a fifth of a second late from a deck's status) */
    void place(double now, double ms, bool playing, double beat, bool sure)
    {
        walk(now);
        m_heard = now;
        if (m_known == false || (m_run == false && playing == false))
        {
            // standing still: exactly there - but a hair's difference is the reader's rounding, not a move
            if (m_known == false || std::fabs(ms - here()) > 3.0)
                jump(ms);
            m_run = playing;
            m_known = true;
            return;
        }
        if (playing == false)
        {
            m_run = false;                   // it stopped: it stands where it is, or where the reader says
            if (sure && std::fabs(ms - here()) > 15.0)
                jump(ms);
            m_goal = m_off;
            m_count = 0;
            return;
        }
        if (m_run == false)
        {
            m_run = true;                    // it starts from where it stood
            m_count = 0;
            if (std::fabs(ms - here()) > 0.75 * beat)
                jump(ms);
            else if (ms > here())
                m_goal = m_off = ms - m_free;
            note(now, ms - m_free);
            return;
        }
        const double off = ms - m_free, diff = off - m_goal;
        if (diff > 60.0 || diff < -0.75 * beat)
        {
            // ahead of what we thought: no message is early. Or most of a beat back: a loop, a cue
            jump(ms);
            note(now, off);
            return;
        }
        // 25 ms and more behind can be a late message. Three in a row over more than half a second are the deck
        // set back (a hand on the platter): what was said before that is no longer true
        if (diff < -25.0)
        {
            if (m_behind == 0)
                m_behindMs = now;
            m_behind++;
            if (m_behind >= 3 && now - m_behindMs > (sure ? 500.0 : 1200.0))
            {
                m_count = 0;
                m_behind = 0;
            }
        }
        else
            m_behind = 0;
        note(now, off);
    }

    /** the reader is still there, without a place worth using */
    void alive(double now) { walk(now); m_heard = now; }

    /** the same place, counted on another grid */
    void move(double now, double ms)
    {
        walk(now);
        jump(ms);
    }

    void stop(double now)
    {
        walk(now);
        m_run = false;
        m_goal = m_off;
        m_count = 0;
    }

    double at(double now)
    {
        if (m_known == false)
            return 0.0;
        walk(now);
        return qMax(0.0, here());
    }

private:
    struct Said { double at, off; };
    enum { Keep = 32 };

    double here() const { return m_free + m_off; }

    void walk(double now)
    {
        // nothing heard for a while: the link or the deck is gone - it stands still rather than run on alone
        const double dt = qMin(now, m_heard + 2500.0) - m_t;
        m_t = qMax(m_t, now);
        if (dt <= 0.0 || m_known == false || m_run == false)
            return;
        const double step = dt * m_rate;
        double left = m_goal - m_off;
        const double part = left * (1.0 - std::exp(-dt / (std::fabs(left) > 30.0 ? 160.0 : 450.0)));
        m_free += step;
        m_off += qMax(part, -0.9 * step);          // slower, never backwards
    }

    void jump(double ms)
    {
        m_goal = m_off = ms - m_free;
        m_count = 0;
        m_behind = 0;
    }

    void note(double now, double off)
    {
        // the ring: what was said within four seconds
        int n = 0;
        for (int i = 0; i < m_count; i++)
            if (now - m_said[i].at < 4000.0)
                m_said[n++] = m_said[i];
        if (n == Keep)
        {
            std::copy(m_said + 1, m_said + Keep, m_said);
            n--;
        }
        m_said[n].at = now;
        m_said[n].off = off;
        m_count = n + 1;
        // the best quarter of them (two at least): late ones do not count, one odd one does not decide
        double s[Keep];
        for (int i = 0; i < m_count; i++)
            s[i] = m_said[i].off;
        std::sort(s, s + m_count, [](double a, double b) { return a > b; });
        const int use = qMin(m_count, qMax(2, (m_count + 2) / 4));
        double sum = 0.0;
        for (int i = 0; i < use; i++)
            sum += s[i];
        m_goal = sum / use;
    }

    bool m_known = false, m_run = false;
    double m_free = 0.0;                     // the song's ms on its own, at m_t
    double m_off = 0.0, m_goal = 0.0;        // ... what is added to it now, and what should be
    double m_t = 0.0, m_heard = 0.0, m_rate = 1.0;
    Said m_said[Keep] = {};
    int m_count = 0, m_behind = 0;
    double m_behindMs = 0.0;
};

#endif // TRACKWAVEDATA_H
