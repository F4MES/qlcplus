/*
  Q Light Controller Plus - TRACK
  trackblinder.h

  TRACK_APP_BLINDER_R745 (Tobias 12-31): a key in CONTROL: "knap paa de 3 blinders med hvid. Naar man trykker, lyser den meget hurtigt op, og saa naar man
  slipper fader den langsomt ud. Rummets farve med mulighed for vaelge hvid": full from the first DMX frame, there while it is held, and slowly out after it.

  Over the show, which goes on: their master is the brighter of the two, so the fade ends in what the show has them do; their colour, and their own strobe
  standing still, are the key's until then. Sent from the MasterTimer's own thread. LIVE TUNING: blinder.white, blinder.colour, blinder.fade (seconds).
*/

#ifndef TRACKBLINDER_H
#define TRACKBLINDER_H

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QMutex>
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
#include "scenevalue.h"
#include "tracklive.h"
#include "universe.h"

class TrackBlinder final : public DMXSource
{
public:
    TrackBlinder(Doc *doc, const QElapsedTimer *clock) : m_doc(doc), m_clock(clock) { m_doc->masterTimer()->registerDMXSource(this); }
    ~TrackBlinder() override
    {
        m_doc->masterTimer()->unregisterDMXSource(this);
        for (const QList<QSharedPointer<GenericFader> > &l : { m_tops, m_wears })
            for (const QSharedPointer<GenericFader> &f : l)
                if (f.isNull() == false)
                    f->requestDelete();
    }
    TrackBlinder(const TrackBlinder &) = delete;
    TrackBlinder &operator=(const TrackBlinder &) = delete;

    /** Has it a white channel and a strobe of the white's own: his three Strobe 8+8 */
    static int whiteOf(const Fixture *fxi)
    {
        int white = -1, strobes = 0;
        for (quint32 c = 0; fxi != nullptr && c < fxi->channels(); c++)
        {
            const QLCChannel *ch = fxi->channel(c);
            if (ch == nullptr)
                continue;
            strobes += ch->group() == QLCChannel::Shutter ? 1 : 0;
            if (ch->group() == QLCChannel::Intensity && ch->colour() == QLCChannel::White)
                white = int(c);
        }
        return strobes >= 2 && fxi->type() != QLCFixtureDef::MovingHead ? white : -1;
    }

    /** The page's thread. A finger comes: in this colour (a scene's values), or white */
    void press(int hand, const QList<SceneValue> &wears, bool white)
    {
        QMutexLocker lock(&m_mutex);
        if (m_hands == 0)
            read(wears, white);
        m_hands |= hand;
    }
    void leave(int hand)
    {
        QMutexLocker lock(&m_mutex);
        if ((m_hands & hand) == 0)
            return;
        m_hands &= ~hand;
        if (m_hands == 0)
            m_leftAt = m_clock->elapsed();
    }
    bool held() const { return m_hands != 0; }
    bool lit() const { return m_hands != 0 || m_lit; }

    void writeDMX(MasterTimer *timer, QList<Universe *> universes) override
    {
        Q_UNUSED(timer)
        QMutexLocker lock(&m_mutex);
        double k = 1.0;
        if (m_hands == 0)
        {
            if (m_lit == false)
                return;
            const double left = 1.0 - double(m_clock->elapsed() - m_leftAt) / (1000.0 * LIVE("blinder.fade"));
            k = left <= 0.0 ? 0.0 : left * left;                 // (the eye sees the last of it longest)
            if (k * m_most < 1.0 / 255.0)
            {
                for (const QList<QSharedPointer<GenericFader> > &l : { m_tops, m_wears })
                    for (const QSharedPointer<GenericFader> &f : l)
                        if (f.isNull() == false)
                            f->removeAll();
                m_lit = false;
                return;
            }
        }
        m_lit = true;
        while (m_tops.count() < universes.count())
        {
            m_tops.append(QSharedPointer<GenericFader>());
            m_wears.append(QSharedPointer<GenericFader>());
        }
        for (const Channel &c : std::as_const(m_channels))
        {
            if (c.universe >= universes.count())
                continue;
            Universe *uni = universes.at(c.universe);
            QSharedPointer<GenericFader> &f = c.master ? m_tops[c.universe] : m_wears[c.universe];
            if (f.isNull() || uni->faders().contains(f) == false)
            {
                f = uni->requestFader(Universe::SimpleDesk);
                f->setBlendMode(c.master ? Universe::NormalBlend : Universe::ReplaceBlend);     // (a master is HTP: the brighter one)
                f->setName(QStringLiteral("TRACK blinder"));
            }
            const quint32 value = c.master ? quint32(std::lround(255.0 * m_most * k)) : c.value;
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
        quint32 value;
        bool master;
    };

    void read(const QList<SceneValue> &wears, bool white)
    {
        m_channels.clear();
        m_most = white ? LIVE("blinder.white") : LIVE("blinder.colour");
        for (const Fixture *fxi : m_doc->fixtures())
        {
            const int own = whiteOf(fxi);
            if (own < 0)
                continue;
            for (quint32 c = 0; c < fxi->channels(); c++)
            {
                const QLCChannel *ch = fxi->channel(c);
                if (ch == nullptr || (ch->group() != QLCChannel::Intensity && ch->group() != QLCChannel::Shutter && ch->group() != QLCChannel::Effect))
                    continue;
                const bool master = ch->preset() == QLCChannel::IntensityMasterDimmer;
                quint32 value = white && int(c) == own ? 255u : 0u;
                if (white == false && ch->group() == QLCChannel::Intensity)
                    for (const SceneValue &sv : wears)
                        if (sv.fxi == fxi->id() && sv.channel == c)
                            value = sv.value;
                m_channels.append(Channel{ fxi->id(), c, int(fxi->universe()), value, master });
            }
        }
    }

    Doc *m_doc;
    const QElapsedTimer *m_clock;
    QMutex m_mutex;
    std::atomic<int> m_hands{ 0 };
    std::atomic<bool> m_lit{ false };
    qint64 m_leftAt = 0;
    double m_most = 1.0;
    QList<Channel> m_channels;
    QList<QSharedPointer<GenericFader> > m_tops, m_wears;        // their masters, and the rest of them
};

#endif // TRACKBLINDER_H
