/*
  Q Light Controller Plus - TRACK
  tracksmooth.h

  TRACK_APP_SMOOTH_R733 (Tobias 12-29: "at naar et look skifter midt i en sektion paa motoren, skifter den 'gennem rummet' ligesom i control, saa det er
  mere smooth. Kun de bratte skift ved sektionskifter", "og saa skal de skifte musikals, altsaa hvor der faktisk sker en aendring i musikken i en
  sektion, og ikke bare hvert 8/16 whatever bar", "og jeg mener ikke bare i simulatoren, ogsaa paa selve riggen").

  1. trackSmoothCuts(): where a section may change its look: the bar lines where the music turns. One list, for the lamps, the looks, the laser bars and
     the heads alike.
  2. TrackThrough: a new look comes from the DJ down through the room, lamp by lamp.
     The engine plays ONE look, and on the 1 of the turn it is the new one. For a bar or two from there this layer lies over it: a lamp the new look has not
     come to yet goes on with what it did in the bar before - that bar has been written down, frame by frame, and is played again, kick on kick -
     and then goes softly over in a beat. What has no half way (a laser bar's colour codes, a shutter) turns in the middle of that. Pan and tilt are never
     touched: trackheads.cpp has the heads' own way through the room. Every lamp is always between the two looks, never darker than the darker one.
     It lies over all playbacks (filter layers are sorted last; Override makes them write what they hold) and under CONTROL, FLASH and his faders'
     own layers. When nothing runs there is nothing in it.

  Threads: frame() is the universe's own, the rest the engine's.
*/

#ifndef TRACKSMOOTH_H
#define TRACKSMOOTH_H


#include <utility>
#include <cstdlib>
#include <QByteArray>
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QObject>
#include <QSet>
#include <QSharedPointer>
#include <QVector>
#include <algorithm>
#include <cmath>

#include "doc.h"
#include "fadechannel.h"
#include "genericfader.h"
#include "universe.h"

#define TRACK_SMOOTH_SOFT   1.0          // beats one lamp takes
#define TRACK_SMOOTH_LONG   68           // so many beats without a turn: one change at the strongest phrase line among them

/** The bar lines (beats) where a section [start, end) turns. `step[k]`: how big the music's step is at start + 4 k (< 0: not known); `line`: from which size
 *  it counts; `gap`: beats between two of them at least. In order */
inline QVector<int> trackSmoothCuts(const QVector<double> &step, int start, double line, int gap)
{
    const int n = int(step.count());     // bar lines; the section's own is 0, its end is n
    QVector<int> cuts;                   // in bars
    const auto clear = [&cuts](int k, int bars) {
        return std::all_of(cuts.constBegin(), cuts.constEnd(), [k, bars](int c) { return std::abs(c - k) >= bars; }); };
    const int bars = std::max(2, gap / 4);
    // the biggest turns first; one change in the music shows on its neighbours too
    QVector<int> order;
    for (int k = 2; k + 2 <= n; k++)
    {
        bool top = step.at(k) >= line;
        for (int j = std::max(0, k - 3); top && j <= std::min(n - 1, k + 3); j++)
            top = j == k || (j < k ? step.at(j) < step.at(k) : step.at(j) <= step.at(k));
        if (top)
            order << k;
    }
    std::stable_sort(order.begin(), order.end(), [&step](int a, int b) { return step.at(a) > step.at(b); });
    for (int k : std::as_const(order))
        if (clear(k, bars))
            cuts << k;
    // a long way with no turn at all: once, at its strongest phrase line
    std::sort(cuts.begin(), cuts.end());
    QVector<int> more;
    for (int i = 0; i <= int(cuts.count()); i++)
    {
        const int a = i == 0 ? 0 : cuts.at(i - 1), z = i == int(cuts.count()) ? n : cuts.at(i);
        if (4 * (z - a) < TRACK_SMOOTH_LONG)
            continue;
        const int air = std::max(4, std::min(bars, (z - a) / 3));
        int best = -1;
        double most = -1.0;
        for (int k = a + air; k <= z - air; k++)
        {
            if (k % 4 != 0)
                continue;
            const double w = std::max(0.0, step.at(k)) + (k % 8 == 0 ? 0.02 : 0.0) - 0.0002 * std::abs(2 * k - a - z);
            if (w > most)
            {
                most = w;
                best = k;
            }
        }
        if (best > 0)
            more << best;
    }
    cuts += more;
    std::sort(cuts.begin(), cuts.end());
    for (int &c : cuts)
        c = start + 4 * c;
    return cuts;
}

class TrackThrough
{
public:
    struct Lamp
    {
        quint32 fixture = 0;
        int address = 0;                 // in the universe
        double y = 0.5;                  // 0 at the DJ .. 1 the back wall
        bool strikes = false;            // a strobe lamp: it never stands lit through a beat without a kick (TRACK_APP_STROBES_R738)
        bool whole = false;              // it turns between two kicks (a laser bar: its colours have no half way)
        int group = 0;                   // its number in gain()
        QVector<quint32> level, hue, soft, hard;     // channels: its light (his faders are in it), its colours, what else has a half way, what has none
        double turn = 0.0;               // the beat the new look comes to it
        double takes = TRACK_SMOOTH_SOFT;        // ... and the beats it takes there
        bool below = false;              // its colour is what lies under
    };

    explicit TrackThrough(Doc *doc) : m_doc(doc), s(new State) {}
    ~TrackThrough()
    {
        stop();
        if (m_fader.isNull() == false)
            m_fader->requestDelete();
    }

    /** Once a beat: its layer is there (a project that is loaded anew has new universes) */
    void ensure(Universe *uni)
    {
        if (uni == nullptr || (m_fader.isNull() == false && uni->faders().contains(m_fader)))
            return;
        {
            QMutexLocker locker(&s->lock);
            s->on = false;
            s->lamps.clear();
            s->beats.clear();
        }
        m_fader = uni->requestFader(Universe::Auto);
        m_fader->setBlendMode(Universe::FilterBlend);
        m_fader->setName(QStringLiteral("TRACK through the room"));
        const QSharedPointer<State> state = s;
        Doc *doc = m_doc;
        GenericFader *fader = m_fader.data();
        QObject::connect(fader, &GenericFader::preWriteData, fader,
                         [state, doc, fader](quint32, const QByteArray &under) { frame(state.data(), doc, fader, under); }, Qt::DirectConnection);
        m_fader->setMonitoring(true);
    }

    /** A beat begins (before the engine draws it). `kick`: there is one on it */
    void beat(bool kick, double beatMs)
    {
        QMutexLocker locker(&s->lock);
        Beat b;
        b.kick = kick;
        s->beats.append(b);
        while (s->beats.count() > 9)
            s->beats.removeFirst();
        s->beatMs = beatMs > 100.0 ? beatMs : 500.0;
        s->clock.start();
        if (s->on)
        {
            s->at++;
            choose(s.data(), kick);
        }
    }

    /** How much of the light it had each group gets now (his faders) */
    void gain(const QVector<double> &g) { QMutexLocker locker(&s->lock); s->gain = g; }

    bool on() const { QMutexLocker locker(&s->lock); return s->on; }

    /** The look changes on this beat: these lamps go on as they were until it has come to them; it is through after `span` beats. False: there is no whole
     *  bar written down (it has only just begun) */
    bool start(QVector<Lamp> lamps, double span)
    {
        QMutexLocker locker(&s->lock);
        drop();
        const int n = int(s->beats.count());
        if (m_fader.isNull() || lamps.isEmpty() || n < 5)
            return false;
        for (int i = n - 5; i < n - 1; i++)
            if (s->beats.at(i).frames.count() < 3)
                return false;
        turns(&lamps, span);
        s->old = s->beats;
        s->old.removeLast();             // (the one that has just begun)
        s->lamps = lamps;
        s->at = 0;
        s->span = span;
        s->gain.clear();
        choose(s.data(), s->beats.last().kick);
        s->on = true;
        return true;
    }

    /** Only these of them after all. `colour`: the room's colour is another one too: a lamp's red, green and blue turn in the middle of its beat (half way
     *  between two colours is often a third one). `whole` (TRACK_APP_FLOW_R736): a chase that comes or goes. All of its row at once and evenly, over the
     *  whole span: the old one down as the new one comes up, on the same kicks */
    void only(const QSet<quint32> &fixtures, bool colour, const QSet<quint32> &whole = QSet<quint32>())
    {
        QMutexLocker locker(&s->lock);
        for (int i = int(s->lamps.count()) - 1; i >= 0; i--)
        {
            Lamp &l = s->lamps[i];
            if (fixtures.contains(l.fixture) == false)
            {
                s->lamps.removeAt(i);
                continue;
            }
            if (whole.contains(l.fixture))
            {
                l.turn = 0.0;
                l.takes = s->span;
            }
            l.below = colour;            // TRACK_APP_COLOURRUN_R733: its colour is trackrun.h's then (the old look's second one would be a third in the room)
            if (colour == false)
            {
                l.soft += l.hue;
                l.hue.clear();
            }
        }
        if (m_fader.isNull() == false)
            m_fader->removeAll();        // (the next frame writes those that are left)
    }

    /** ... and not this group any more */
    void without(int group)
    {
        QMutexLocker locker(&s->lock);
        const int n = int(s->lamps.count());
        for (int i = n - 1; i >= 0; i--)
            if (s->lamps.at(i).group == group)
                s->lamps.removeAt(i);
        if (int(s->lamps.count()) != n && m_fader.isNull() == false)
            m_fader->removeAll();
    }

    /** The beat it comes to the lamp at this address (0: it is not one of them) */
    double comes(int address) const
    {
        QMutexLocker locker(&s->lock);
        for (const Lamp &l : std::as_const(s->lamps))
            if (l.address == address)
                return l.turn;
        return 0.0;
    }

    /** When it comes to each lamp: from the DJ, the last one so that it is over in time */
    static void turns(QVector<Lamp> *lamps, double span)
    {
        double first = 1.0, last = 0.0;
        for (const Lamp &l : std::as_const(*lamps))
        {
            first = std::min(first, l.y);
            last = std::max(last, l.y);
        }
        for (Lamp &l : *lamps)
            l.turn = turnOf(l.y, first, last, span, l.whole);
    }
    static double turnOf(double y, double first, double last, double span, bool whole)
    {
        const double t = last - first < 0.01 ? 0.0 : (span - TRACK_SMOOTH_SOFT) * (y - first) / (last - first);
        return whole ? std::floor(t + 0.5) : t;
    }

    /** At once in the whole room: what lies under is what is seen */
    void stop()
    {
        QMutexLocker locker(&s->lock);
        drop();
    }

private:
    struct Shot { double u = 0.0; QByteArray data; };
    struct Beat { bool kick = false; QVector<Shot> frames; };
    enum { Again = 0, Stands, Pumps };
    struct State
    {
        QMutex lock;
        bool on = false;
        double beatMs = 500.0, span = 4.0;
        int at = 0;                      // beats since it began
        int from = 0, how = Again;       // which of the old beats plays now
        QElapsedTimer clock;
        QVector<Beat> beats, old;
        QVector<Lamp> lamps;
        QVector<double> gain;
    };
    Doc *m_doc;
    QSharedPointer<State> s;             // (the universe's thread may be in the middle of a frame when the engine goes)
    QSharedPointer<GenericFader> m_fader;

    void drop()
    {
        s->on = false;
        s->lamps.clear();
        s->old.clear();
        if (m_fader.isNull() == false)
            m_fader->removeAll();
    }

    /** The old beat that is like this one: the same place in the bar, and a kick where there is one. None: the light stands where there is no kick, and falls
     *  from it where there was none before */
    static void choose(State *s, bool kick)
    {
        const int n = int(s->old.count());
        if (n < 4)
            return;
        s->how = Again;
        for (int back = n - 4 + s->at % 4; back >= 0; back -= 4)
            if (s->old.at(back).kick == kick && s->old.at(back).frames.isEmpty() == false)
            {
                s->from = back;
                return;
            }
        for (int i = n - 1; i >= 0; i--)
            if (s->old.at(i).kick == kick && s->old.at(i).frames.isEmpty() == false)
            {
                s->from = i;
                return;
            }
        s->from = n - 4 + s->at % 4;
        s->how = kick ? Pumps : Stands;
    }

    static double value(const State *s, int where, double u, bool soft)
    {
        const QVector<Shot> &f = s->old.at(s->from).frames;
        const auto of = [&f, where](int i) { return where < f.at(i).data.size() ? double(uchar(f.at(i).data.at(where))) : 0.0; };
        if (soft && s->how != Again)
        {
            double sum = 0.0;
            for (int i = 0; i < int(f.count()); i++)
                sum += of(i);
            return sum / f.count() * (s->how == Stands ? 1.0 : 0.3 + 1.3 * std::exp(-3.0 * u));
        }
        int i = 0;
        while (i + 1 < int(f.count()) && f.at(i + 1).u <= u)
            i++;
        return of(i);
    }

    static void put(Doc *doc, GenericFader *fader, quint32 fixture, quint32 channel, uchar value)
    {
        fader->updateChannel(doc, nullptr, fixture, channel, [value](FadeChannel &fc) {
            fc.addFlag(FadeChannel::Override);               // what stands here is what goes out, brighter or darker than what lies under
            fc.setStart(value);
            fc.setCurrent(value);
            fc.setTarget(value);
            fc.setElapsed(0);
            fc.setReady(false);
            fc.setFadeTime(0);
        });
    }

    static void frame(State *s, Doc *doc, GenericFader *fader, const QByteArray &under)
    {
        QMutexLocker locker(&s->lock);
        if (s->beats.isEmpty())
            return;
        const double beats = double(s->clock.nsecsElapsed()) / 1e6 / s->beatMs, u = std::min(0.999, beats);
        if (s->on == false)
        {
            QVector<Shot> &f = s->beats.last().frames;
            if (beats < 1.5 && f.count() < 200)
                f.append(Shot{ u, QByteArray(under.constData(), int(under.size())) });
            return;
        }
        // (a deck that stands still: nobody says that the next beat has come. It is over then)
        const double t = s->at + (beats < 3.0 ? u : beats);
        if (t >= s->span)
        {
            s->on = false;               // it is through: what lies under is what is seen, from this frame on
            s->lamps.clear();
            s->old.clear();
            fader->removeAll();
            return;
        }
        // TRACK_APP_FLOW_R736: what goes out is written down here too: another change that comes before this one is through goes on from there
        QByteArray out(under.constData(), int(under.size()));
        const auto send = [&](const Lamp &l, quint32 ch, uchar v) {
            const int where = l.address + int(ch);
            if (where < int(out.size()))
                out[where] = char(v);
            put(doc, fader, l.fixture, ch, v);
        };
        for (const Lamp &l : std::as_const(s->lamps))
        {
            const double x = std::min(1.0, std::max(0.0, (t - l.turn) / l.takes)), go = l.takes > 1.5 ? x : x * x * (3.0 - 2.0 * x);
            const double gain = s->gain.value(l.group, 1.0);
            const auto over = [&](quint32 ch, double part) {
                const int where = l.address + int(ch);
                const double now = where < under.size() ? double(uchar(under.at(where))) : 0.0;
                const double was = go < 1.0 ? std::min(255.0, value(s, where, u, true) * part) : 0.0;
                send(l, ch, uchar(std::lround(was + (now - was) * go)));
            };
            for (quint32 ch : l.level)
                over(ch, l.strikes && s->how == Stands ? 0.0 : gain);
            for (quint32 ch : l.soft)
                over(ch, 1.0);
            const bool hued = l.below && std::any_of(l.hue.constBegin(), l.hue.constEnd(), [&](quint32 ch) {
                const int where = l.address + int(ch);
                return where < under.size() && under.at(where) != 0; });
            for (quint32 ch : l.hue)
            {
                const int where = l.address + int(ch);
                const uchar now = where < under.size() ? uchar(under.at(where)) : uchar(0);
                if (l.below == false)
                    over(ch, 1.0);
                else                     // (no colour under it: the one it had, until the middle of its beat)
                    send(l, ch, hued || go >= 0.5 ? now : uchar(std::lround(value(s, where, u, false))));
            }
            for (quint32 ch : l.hard)
            {
                const int where = l.address + int(ch);
                const uchar now = where < under.size() ? uchar(under.at(where)) : uchar(0);
                send(l, ch, go < 0.5 ? uchar(std::lround(value(s, where, u, false))) : now);
            }
        }
        if (beats < 1.5 && s->beats.last().frames.count() < 200)
            s->beats.last().frames.append(Shot{ u, out });
    }
};

#endif // TRACKSMOOTH_H
