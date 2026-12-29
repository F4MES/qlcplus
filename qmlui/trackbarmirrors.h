// trackbarmirrors.h: TRACK_APP_BARWAYS_R731: the last step of trackbarways.h, from "where the beams are" to the tilt channels of the laser bars.
// It is written where QLC+'s own figures are, on the MasterTimer's thread, fifty times a second, and not by a timer of the page's: Windows gives such a timer
// 16 or 31 ms by turns, and a window that is being drawn holds it up. That is the stutter Tobias sees, and the Virtual Console's movements never had it.
// Relative, over whatever aim the bars have: home, and nothing of it on the wire when they rest there. Coarse and fine go out as one value.
#ifndef TRACKBARMIRRORS_H
#define TRACKBARMIRRORS_H

#include <QList>
#include <QMutex>
#include <QSharedPointer>

#include "dmxsource.h"
#include "doc.h"
#include "fadechannel.h"
#include "fixture.h"
#include "function.h"
#include "genericfader.h"
#include "mastertimer.h"
#include "qlcchannel.h"
#include "universe.h"
#include "trackbarways.h"

class TrackBarMirrors final : public DMXSource
{
public:
    explicit TrackBarMirrors(Doc *doc) : m_doc(doc) { m_doc->masterTimer()->registerDMXSource(this); }
    ~TrackBarMirrors() override
    {
        m_doc->masterTimer()->unregisterDMXSource(this);
        if (m_fader.isNull() == false)
            m_fader->requestDelete();
    }

    /** The bars from the DJ to the back. The same ones again: nothing happens to them - but they may have got another address, universe or mode */
    bool build(const QList<quint32> &fixtures)
    {
        QList<quint32> stand;
        for (quint32 id : fixtures)
        {
            const Fixture *fxi = m_doc->fixture(id);
            stand << (fxi != nullptr ? fxi->universe() * 512u + fxi->address() : 0xFFFFFFFFu)
                  << (fxi != nullptr ? fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) : 0u);
        }
        if (fixtures == m_ids && stand == m_stand)
            return m_motion.bars > 0;
        QMutexLocker locker(&m_lock);
        if (m_fader.isNull() == false)
            m_fader->requestDelete();            // (it remembers the addresses it had)
        m_fader.clear();
        m_ids = fixtures;
        m_stand = stand;
        m_motion = TrackBarMotion();
        m_universe = -1;
        bool good = fixtures.isEmpty() == false && fixtures.count() <= int(TrackBarMotion::Most);
        for (int i = 0; good && i < fixtures.count(); i++)
        {
            const Fixture *fxi = m_doc->fixture(fixtures.at(i));
            good = fxi != nullptr && fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB) != QLCChannel::invalid()
                && (m_universe < 0 || m_universe == int(fxi->universe()));
            if (good == false)
                break;
            m_universe = int(fxi->universe());
            m_tilt[i] = fxi->channelNumber(QLCChannel::Tilt, QLCChannel::MSB);
            m_fine[i] = fxi->channelNumber(QLCChannel::Tilt, QLCChannel::LSB);
        }
        m_motion.bars = good ? int(fixtures.count()) : 0;
        return good;
    }
    /** aim: the scene that holds them. What is written here is relative: with nobody under it, it would add up, frame by frame, to the end of the mirror */
    void tell(const TrackBarMotion::Want &want, quint32 aim)
    {
        QMutexLocker locker(&m_lock);
        m_aim = aim;
        m_motion.tell(want);
    }
    bool away() const
    {
        QMutexLocker locker(&m_lock);
        return m_motion.away();
    }
    double highest() const
    {
        QMutexLocker locker(&m_lock);
        double most = 0.0;
        for (int i = 0; i < m_motion.bars; i++)
            most = m_motion.now[i] > most ? m_motion.now[i] : most;
        return most;
    }

    void writeDMX(MasterTimer *timer, QList<Universe *> universes) override
    {
        Q_UNUSED(timer)
        QMutexLocker locker(&m_lock);
        if (m_motion.bars <= 0 || m_universe < 0 || m_universe >= universes.count())
            return;
        Universe *uni = universes.at(m_universe);
        const Function *aim = m_doc->function(m_aim);
        if (aim == nullptr || aim->isRunning() == false)
        {
            // the aim was let go (SHOW OFF, a deck that stops, another aim): they stay where they were left, and the next aim has them
            if (m_fader.isNull() == false && m_fader->channelsCount() > 0)
                m_fader->removeAll();
            if (m_alone < 10)
                m_alone++;                       // (a scene that is started over is away for a frame or two)
            else
                m_motion.stand();
            return;
        }
        m_alone = 0;
        if (m_motion.rests())
        {
            if (m_fader.isNull() == false && m_fader->channelsCount() > 0)
                m_fader->removeAll();
            return;
        }
        m_motion.step(double(MasterTimer::tick()) / 1000.0);
        if (m_fader.isNull() || uni->faders().contains(m_fader) == false)
        {
            m_fader = uni->requestFader(Universe::Override);         // (where a relative figure lies: over the aim's own scene)
            m_fader->setName(QStringLiteral("TRACK bars"));
            m_fader->setHandleSecondary(true);
        }
        for (int i = 0; i < m_motion.bars; i++)
        {
            const bool fine = m_fine[i] != QLCChannel::invalid();
            const double tilt = 127.0 - m_motion.now[i];             // up is less
            const quint32 value = quint32(qBound(0.0, fine ? tilt * 256.0 + 0.5 : tilt + 0.5, fine ? 65535.0 : 255.0));
            if (fine)
                m_fader->updateChannel(m_doc, uni, m_ids.at(i), m_tilt[i], [](FadeChannel &) {});
            m_fader->updateChannel(m_doc, uni, m_ids.at(i), fine ? m_fine[i] : m_tilt[i], [value](FadeChannel &fc) {
                fc.addFlag(FadeChannel::Relative);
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
    Doc *m_doc;
    QList<quint32> m_ids, m_stand;
    quint32 m_aim = 0xFFFFFFFFu;
    int m_alone = 0;                     // frames without an aim under it
    int m_universe = -1;
    quint32 m_tilt[TrackBarMotion::Most] = {}, m_fine[TrackBarMotion::Most] = {};
    mutable QMutex m_lock;               // between the engine's words and the timer's ticks
    TrackBarMotion m_motion;
    QSharedPointer<GenericFader> m_fader;
};

#endif
