/*
  Q Light Controller Plus - TRACK
  trackslowmo.h

  TRACK_APP_SLOWMO_R742 (Tobias 12-30): a key in CONTROL, held: "slukker alt andet lys, og de 3 strobe-lamper (80% lys-styrke hvid kanal) skiftes
  (tilfaeldigt) til at lave nogle hurtige strob ... kun vaere taendte i ultra kort tid" - the room stands still between the flashes.

  Every lamp that gives light is dark, in a layer over everything else, and the lamps that have a white channel and a strobe of its own flash one at a time:
  one to three flashes, then another one, never the same again. Every flash lies on a sixteenth of the track's own beat grid, and is there for two DMX frames.
  Sent from the MasterTimer's own thread, so no hitch of the page is seen in it. The hazer and its fan are nobody's business here.
  LIVE TUNING: slowmo.light, slowmo.flash (ms), slowmo.steps (flashes a beat).
*/

#ifndef TRACKSLOWMO_H
#define TRACKSLOWMO_H

#include <QElapsedTimer>
#include <QList>
#include <QSharedPointer>
#include <atomic>
#include <cmath>

#include "dmxsource.h"
#include "doc.h"
#include "fadechannel.h"
#include "fixture.h"
#include "genericfader.h"
#include "mastertimer.h"
#include "qlcchannel.h"
#include "tracklive.h"
#include "universe.h"

class TrackSlowMo final : public DMXSource
{
public:
    TrackSlowMo(Doc *doc, const QElapsedTimer *clock) : m_doc(doc), m_clock(clock) { m_doc->masterTimer()->registerDMXSource(this); }
    ~TrackSlowMo() override
    {
        m_doc->masterTimer()->unregisterDMXSource(this);
        for (QSharedPointer<GenericFader> &f : m_faders)
            if (f.isNull() == false)
                f->requestDelete();
    }
    TrackSlowMo(const TrackSlowMo &) = delete;
    TrackSlowMo &operator=(const TrackSlowMo &) = delete;

    /** The page's thread: whose finger (1 the desk's, 2 the phone's) is on the key */
    void hold(int hand, bool down) { if (down) m_hands |= hand; else m_hands &= ~hand; }
    bool on() const { return m_hands != 0; }
    /** ... a beat has come */
    void beat(qint64 at, double ms) { m_beatMs = ms > 100.0 ? ms : 500.0; m_beatAt = at; m_beats++; }
    void level(double master) { m_master = master; }

    void writeDMX(MasterTimer *timer, QList<Universe *> universes) override
    {
        Q_UNUSED(timer)
        if (m_hands == 0)
        {
            if (m_lit)
                for (QSharedPointer<GenericFader> &f : m_faders)
                    if (f.isNull() == false)
                        f->removeAll();
            m_lit = false;
            return;
        }
        if (m_lit == false)
        {
            read();                      // the show's lamps as they are now
            m_lit = true;
            m_step = -1;
            m_left = 0;
        }
        while (m_faders.count() < universes.count())
            m_faders.append(QSharedPointer<GenericFader>());
        // which step of the beat, and how far into it. (A beat that is late goes on counting: the next one's first step is that one, and flashes once)
        const double ms = m_beatMs, steps = std::floor(LIVE("slowmo.steps") + 0.5), one = ms / steps;
        const double at = std::max(0.0, double(m_clock->elapsed() - m_beatAt)) / one;
        const qint64 step = qint64(m_beats) * qint64(steps) + qint64(std::floor(at));
        if (step > m_step || step < m_step - 8)
        {
            m_step = step;
            m_since = 0.0;
            if (m_whites > 0)
            {
                m_dice = m_dice * 1664525u + 1013904223u;
                const quint32 r = m_dice >> 8;
                if (m_left <= 0)
                {
                    m_lamp = m_whites < 2 ? 0 : (m_lamp + 1 + int(r % quint32(m_whites - 1))) % m_whites;
                    m_left = 1 + int((r >> 8) % 3u);
                }
                m_left--;
            }
        }
        const bool lit = m_since < std::min(LIVE("slowmo.flash"), 0.6 * one) - 1.0;
        m_since += double(MasterTimer::tick());
        const uchar white = uchar(std::lround(255.0 * std::min(1.0, std::max(0.0, LIVE("slowmo.light") * m_master))));
        for (const Channel &c : std::as_const(m_channels))
        {
            if (c.universe >= universes.count())
                continue;
            Universe *uni = universes.at(c.universe);
            QSharedPointer<GenericFader> &f = m_faders[c.universe];
            if (f.isNull() || uni->faders().contains(f) == false)
            {
                f = uni->requestFader(Universe::SimpleDesk);
                f->setBlendMode(Universe::ReplaceBlend);
                f->setName(QStringLiteral("TRACK slow mo"));
            }
            const quint32 value = c.lamp < 0 ? 0u : c.white ? (lit && c.lamp == m_lamp ? white : 0u) : 255u;
            f->updateChannel(m_doc, uni, c.fixture, c.channel, [value](FadeChannel &fc) {
                fc.setStart(value);
                fc.setCurrent(value);
                fc.setTarget(value);
                fc.setElapsed(0);
                fc.setReady(false);
                fc.setFadeTime(0);
            });
        }
    }

private:
    struct Channel
    {
        quint32 fixture, channel;
        int universe;
        int lamp;                        // which of the white ones (its master or its white), -1: dark
        bool white;
    };

    void read()
    {
        m_channels.clear();
        m_whites = 0;
        const QList<Fixture *> all = m_doc->fixtures();
        for (const Fixture *fxi : all)
        {
            if (fxi == nullptr)
                continue;
            // a lamp has a colour or a way to turn; a hazer has neither
            bool gives = false;
            int white = -1, strobes = 0;
            for (quint32 c = 0; c < fxi->channels(); c++)
            {
                const QLCChannel *ch = fxi->channel(c);
                if (ch == nullptr)
                    continue;
                gives = gives || ch->group() == QLCChannel::Colour || ch->group() == QLCChannel::Pan
                        || (ch->group() == QLCChannel::Intensity && ch->colour() != QLCChannel::NoColour);
                strobes += ch->group() == QLCChannel::Shutter ? 1 : 0;
                if (ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::White)
                    white = int(c);
            }
            if (gives == false)
                continue;
            const bool flashes = white >= 0 && strobes >= 2 && fxi->type() != QLCFixtureDef::MovingHead;      // (a strobe of the white's own: his three Strobe 8+8)
            const int lamp = flashes ? m_whites++ : -1;
            for (quint32 c = 0; c < fxi->channels(); c++)
            {
                const QLCChannel *ch = fxi->channel(c);
                if (ch == nullptr)
                    continue;
                const bool light = ch->group() == QLCChannel::Intensity;
                if (light == false && (flashes == false || (ch->group() != QLCChannel::Shutter && ch->group() != QLCChannel::Effect)))
                    continue;            // (their own strobes and programmes stand still meanwhile)
                const bool master = flashes && ch->preset() == QLCChannel::IntensityMasterDimmer;
                m_channels.append(Channel{ fxi->id(), c, int(fxi->universe()), int(c) == white || master ? lamp : -1, int(c) == white && flashes });
            }
        }
    }

    Doc *m_doc;
    const QElapsedTimer *m_clock;
    std::atomic<int> m_hands{ 0 };
    std::atomic<qint64> m_beatAt{ 0 };
    std::atomic<double> m_beatMs{ 500.0 }, m_master{ 1.0 };
    std::atomic<int> m_beats{ 0 };
    // the MasterTimer's
    QList<QSharedPointer<GenericFader> > m_faders;
    QList<Channel> m_channels;
    int m_whites = 0, m_lamp = 0, m_left = 0;
    bool m_lit = false;
    qint64 m_step = -1;
    double m_since = 0.0;
    quint32 m_dice = 0x5bd1e995u;
};

#endif // TRACKSLOWMO_H
