/*
  Q Light Controller Plus
  trackcontrol6.cpp

  TRACK_APP_CONTROLSTART_R719 (Tobias 12-26, at the rig, ENERGY 0, the start scene up, a deck playing: "Kan ikke faa lov til at
  aktivere noget paa nogen af siderne"): CONTROL over the start scene too, and why it is locked when it is.

  The room without his hand is the start scene there, as it is the engine's picture in the show: the same filters turn it down, the
  same scenes are flashed over it. The start scene itself never hears of it. What is different, and lives here:
  - the clock. The engine returns from the beat before it has written anything down, and must: a CHASE between two tiles at double
    speed reads the engine's beat. So CONTROL counts for itself there, until the engine's first beat after it.
  - the way home. People eat under this light: a head that has been turned swings back in the dark, and its light comes up again
    when it stands. Also when the deck stops or another track comes in the middle of it.
  - the bars. Nobody has aimed them (SHOW ON, ENERGY 0): from his first touch CONTROL holds them at home, dark until they are there.
  - a landing is the start scene back as it stands: no strobe lamp, no laser. Only a bang of his own lights the whole room.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

#include "trackcontrol.h"
#include "trackengine.h"
#include "inputoutputmap.h"
#include "scene.h"
#include "doc.h"
#include "trackwire.h"                   // TRACK_APP_WIRELOG_R726

#define START_CROSS     2.5              // beats: ENERGY is up from 0, and the engine's first beat has not come yet
#define START_MOST_MS   3500             // a head's longest way home: all of its pan
#define START_STOPS_MS  250              // ... and until it stands still
#define START_COMES_MS  600              // its light comes up again in
#define START_WORD_MS   1500             // no beat for so long: no track plays (SHOW ON, ENERGY 0, another track: the next beat opens it)

/* =====================================================================
 *  Is it open, and why not
 * ===================================================================== */

bool TrackControl::starts() const { return e->m_startScene; }

bool TrackControl::unlocked() const
{
    return e->m_doc != nullptr && e->m_fullAuto && e->m_lastStage == 0
        && e->m_labActive == false && e->m_slabActive == false && e->m_clabActive == false
        && e->m_testTimer.isActive() == false && e->m_docTimer.isActive() == false;
}

bool TrackControl::tracked() const
{
    if (starts())
        return e->m_showOnNow && m_ownMs > 0.0 && m_state.isEmpty() == false;
    return e->m_lastState.isEmpty() == false
        || (m_crossMs >= 0 && m_state.isEmpty() == false && qreal(e->m_clock.elapsed() - m_crossMs) < START_CROSS * beatMs());
}

QString TrackControl::why() const
{
    if (ready())
        return QString();
    if (e->m_fullAuto == false || e->m_showOnNow == false)
        return QStringLiteral("SHOW IS OFF");
    if (e->m_lastStage != 0)
        return QStringLiteral("LAST TRACK");
    if (tracked() == false)
        return e->m_clock.elapsed() - m_trackedMs < START_WORD_MS ? QString() : QStringLiteral("NO TRACK PLAYING");
    if (e->m_labActive || e->m_slabActive || e->m_clabActive || e->m_testTimer.isActive())
        return QStringLiteral("SETUP IS TESTING LIGHT");
    return QStringLiteral("SHOW IS LOADING");
}

/* =====================================================================
 *  The clock
 * ===================================================================== */

qreal TrackControl::beatMs() const { return m_ownMs > 0.0 && (starts() || m_crossMs >= 0) ? m_ownMs : e->m_beatMs; }

qreal TrackControl::energy2() const { return starts() ? 0.0 : e->m_faderNow; }

void TrackControl::startBeat(const QString &state, int beat, int secStart, const QString &nextState, int beatsToNext, qreal bpm)
{
    const qint64 now = e->m_clock.elapsed();
    // a second call on the beat that has been counted (a flag that was moved, a resend): it is the same beat. (A loop of one beat is not)
    if (beat == m_beat && m_state.isEmpty() == false && m_ownMs > 0.0
        && (e->m_r706Deck.again == false || qreal(now - m_startMs) < 0.5 * m_ownMs))
        return;
    if (bpm > 0.0)
        m_ownMs = 60000.0 / bpm;
    else if (m_ownMs <= 0.0)
        m_ownMs = e->m_beatMs > 0.0 ? e->m_beatMs : 480.0;
    const int inBar = (beat - qMin(secStart, beat)) % 4;
    top(state, beat, secStart, nextState, beatsToNext);
    lands(inBar);
    m_startMs = now;
    drawn(inBar);
}

void TrackControl::startComes()
{
    // (what he played in the show is over a moment later, all of it: stop())
    m_startHome.clear();
    m_crossMs = -1;
    m_ownMs = 0.0;
}

void TrackControl::startGoes()
{
    // ENERGY is up: what he plays goes on over the show, on this clock until the engine's first beat (and so do the keys)
    m_startHome.clear();
    m_crossMs = m_goesHome == false && m_ownMs > 0.0 && m_state.isEmpty() == false ? e->m_clock.elapsed() : -1;
}

/* =====================================================================
 *  The way home
 * ===================================================================== */

bool TrackControl::homeFirst(const QString &why)
{
    // stop(): the deck stands, another track. (ENERGY 0, SHOW OFF, a lab: at once, as ever)
    m_goesHome = starts() && m_awake && unlocked()
              && (why == QLatin1String("idle") || why == QLatin1String("track") || why == QLatin1String("show"));
    return m_goesHome;
}

bool TrackControl::homing() const { return m_goesHome && starts() && unlocked(); }

void TrackControl::homeDark(Turn &t, qint64 way) const
{
    t.homeTill = t.homeMs + (way > 0 ? qMin(qint64(START_MOST_MS), way + START_STOPS_MS) : 0);
    t.homeLit = way > 0 ? t.homeTill + START_COMES_MS : 0;
}

qreal TrackControl::homeLight(const Turn &t, qint64 now) const
{
    return t.homeMs >= 0 || now < t.homeTill ? 0.0
         : t.homeLit <= t.homeTill ? 1.0 : qBound(0.0, qreal(now - t.homeTill) / qreal(t.homeLit - t.homeTill), 1.0);
}

void TrackControl::lineHome()
{
    // DRAW turns the heads by the engine's own layer, not by Turn::on: the same way back for them
    if (starts() == false || e->m_doc == nullptr)
        return;
    const qint64 now = e->m_clock.elapsed();
    for (Turn &t : m_turns)
        if (t.on == false && standsAt(t, &t.panNow, &t.tiltNow))
        {
            t.homeMs = now;
            t.homeTill = now + 1600;
            t.homeLit = 0;
        }
}

void TrackControl::ballHome(qint64 now)
{
    for (Turn &t : m_turns)
        if (starts() && t.on == false && t.homeMs < 0 && now >= t.homeTill && m_ball.heads.contains(t.fixture))
        {
            t.homeTill = now;
            t.homeLit = now + START_COMES_MS;
        }
}

qreal TrackControl::zoomStart(const Zoom &z) const
{
    // the start scene holds aim and zoom in its own functions (TrackEngine::startLook())
    qreal out = -1.0;
    for (QMap<QString, quint32>::const_iterator it = e->m_active.constBegin(); it != e->m_active.constEnd(); ++it)
    {
        const Scene *scene = it.key().startsWith(QLatin1String("idle:")) ? qobject_cast<const Scene *>(e->m_doc->function(it.value())) : nullptr;
        const QList<SceneValue> values = scene != nullptr ? scene->values() : QList<SceneValue>();
        for (const SceneValue &sv : values)
            if (sv.fxi == z.fixture && sv.channel == z.channel)
                out = z.turned ? 255 - int(sv.value) : int(sv.value);
    }
    return out;
}

/* =====================================================================
 *  The bars' mirrors
 * ===================================================================== */

bool TrackControl::startStood(const QString &group)
{
    if (starts() == false || m_startHome.contains(group) == false)
        return false;
    const int under = underHome(group);
    return under != NoHome && under <= 0;        // nobody has moved them since
}

void TrackControl::startStands()
{
    // (the motors go on after it: safe() counts from when they were sent there, whoever is awake)
    if (starts())
        m_startHome.unite(m_barsMine);
}

QString TrackEngine::controlWhy() const { return m_control->why(); }

/* =====================================================================
 *  TRACK_APP_WIRELOG_R726: what went out on the wire, for the morning after (trackwire.h)
 * ===================================================================== */

struct TrackWireLog
{
    TrackWire wire;
    QFile file;
    QString track, of;
    int fixtures = -1;
    bool heard = false;
    qint64 beatMs = 0;                   // the engine's last beat: no beat for a while, and the frames are nobody's
};

void TrackEngine::r726Said(qreal sent, qreal got)
{
    if (m_r726 != nullptr && m_logEnabled && m_testTrack == false)
        m_r726->wire.said(sent, got, m_beatMs);
}

void TrackEngine::r726Beat(const QString &state, int beat, bool one)
{
    if (m_logEnabled == false || m_testTrack || m_doc == nullptr)
        return;
    if (m_r726 == nullptr)
        m_r726 = new TrackWireLog;
    TrackWireLog *w = m_r726;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (w->heard == false)
    {
        // queued: the frame is a copy that comes over from the universe's own thread; nothing there waits for the log
        w->heard = true;
        connect(m_doc->inputOutputMap(), &InputOutputMap::universeWritten, this, [this](quint32 universe, const QByteArray &data) {
            const qint64 at = QDateTime::currentMSecsSinceEpoch();
            if (universe == 0 && m_r726 != nullptr && at - m_r726->beatMs < 4000)
                m_r726->wire.frame(data, qreal(at));
        }, Qt::QueuedConnection);
    }
    const bool goes = now - w->beatMs < 4000;
    w->beatMs = now;
    if (w->fixtures != int(m_doc->fixtures().count()) || w->track != m_trackTitle)
    {
        w->fixtures = int(m_doc->fixtures().count());
        w->track = m_trackTitle;
        w->wire.build(m_doc, roomMap());
    }
    const QString late = w->wire.beat(qreal(now));
    if (late.isEmpty() == false && goes)
        logSignal(late);
    if (one == false)
        return;
    const QString row = w->wire.bar(qreal(now)), of = w->of;
    w->of = QStringLiteral("%1,%2,%3").arg(beat).arg(state).arg(qRound(100.0 * m_faderReal));       // (the bar that begins now)
    if (goes == false || of.isEmpty())
        return;                          // (the first bar after a pause: there was none before it)
    const QString path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QDir::separator() + QStringLiteral("QLC+")
                       + QDir::separator() + QStringLiteral("wire-") + nightKey() + QStringLiteral(".csv");
    if (w->file.fileName() != path)
    {
        w->file.close();
        w->file.setFileName(path);
    }
    if (w->file.isOpen() == false && w->file.open(QIODevice::Append | QIODevice::Text) == false)
        return;
    QTextStream out(&w->file);
    if (w->file.size() == 0)
        out << TrackWire::head() << '\n';
    out << QDateTime::fromMSecsSinceEpoch(now).toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz")) << ',' << of << ',' << row << ',' << QString(m_trackTitle).replace(',', ' ').remove('"').simplified() << '\n';
    out.flush();
    w->file.flush();
}

void TrackEngine::r726End()
{
    delete m_r726;
    m_r726 = nullptr;
}

/** He held a finger on the clock: here something happened (good or bad) that he wants to find again */
void TrackEngine::markMoment() { logSignal(QStringLiteral("sig:mark:%1").arg(m_control->running())); }
