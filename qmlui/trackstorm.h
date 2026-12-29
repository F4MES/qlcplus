/*
  Q Light Controller Plus - TRACK
  trackstorm.h

  TRACK_APP_THUNDER_R733, the engine's side (Tobias 12-29: "vi skal bruge det som drop-effekt i motoren ogsaa for at variere drops lidt", "Hvid kun hvis hvid
  er valgt som rummets farve", "det skal kun komme med motoren paa de allerstoerste drops og foerst fra 90% energi"; all the moving heads "paa
  soejlen lige paa droppet").

  WHEN: from 90 % ENERGY, never under it. A known drop that lands on its flag, out of a build, and one of the very biggest: dropSizeAt() 0.88 and up, one
  drop in seven or eight of 321 in 91 of his songs. Two in three of those, never two drops running (his next song's first one counts too).
  Not where another of the big things has the drop (the room sucked in, the bloom's collapse), nor his hand: DROP HIT, a saved look,
  picked lamps, SOLO, a position, a play or ON TOP in CONTROL, HOLD.
  HOW: trackthunder.h, over the engine's own drop, which is there again after 16 to 32 beats, where the music turns the most.
  LIVE TUNING: drama.storm (how many of the biggest), drama.storm.from.

  A part of trackengine.cpp.
*/

#ifndef TRACKSTORM_H
#define TRACKSTORM_H

#define TRACK_STORM_FROM    0.90         // his floor
#define TRACK_STORM_SIZE    0.88         // dropSizeAt()
#define TRACK_STORM_SHARE   67           // of a hundred
#define TRACK_STORM_AHEAD   32           // drawn so many beats before the drop
#define TRACK_STORM_READY   6            // the heads leave for the pillar this long before it, at the earliest

int TrackEngine::r733Till(int at, int secEnd) const
{
    // the phrase line from 16 to 32 beats in where the song changes the most; the section's end when that comes first
    const int last = secEnd > at ? qMin(32, secEnd - at) : 32, n = int(qMin(m_audLevel.count(), m_audKick.count()));
    auto mean = [this, n](const QVector<quint8> &v, int from) {
        qreal sum = 0.0;
        int count = 0;
        for (int b = from; b < from + 4; b++)
            if (b >= 1 && b <= n)
            {
                sum += v.at(b - 1) / 255.0;
                count++;
            }
        return count > 0 ? sum / count : 0.0;
    };
    int best = last;
    qreal most = 0.30;                   // (nothing turns that much: all 32)
    for (int k = 16; k < last && last >= 24; k += 8)
    {
        qreal turns = qAbs(mean(m_audLevel, at + k) - mean(m_audLevel, at + k - 4)) + qAbs(mean(m_audKick, at + k) - mean(m_audKick, at + k - 4));
        if (m_audHigh.count() >= n && m_audMid.count() >= n)
            turns += 0.5 * qAbs(mean(m_audHigh, at + k) - mean(m_audHigh, at + k - 4)) + 0.5 * qAbs(mean(m_audMid, at + k) - mean(m_audMid, at + k - 4));
        if (turns > most)
        {
            most = turns;
            best = k;
        }
    }
    return at + best;
}

void TrackEngine::r733End(const QString &why)
{
    if (m_r733.at < 0)
        return;
    crumb(QStringLiteral("r733 the storm on %1 is over: %2").arg(m_r733.at).arg(why));
    if (m_r733.on)
    {
        logSignal(QStringLiteral("sig:storm-end:%1:%2").arg(m_r733.at).arg(why));
        m_control->storm(-1, -1, false);
    }
    m_r733.at = m_r733.till = -1;
    m_r733.on = m_r733.his = m_r733.landed = false;
}

void TrackEngine::r733Storm(int beat, bool isBuild, bool isDrop, const QString &nextState, int beatsToNext, int secEnd, qreal fader, bool hold, bool quiet, bool next)
{
    R733Storm &d = m_r733;
    if (m_control == nullptr)
        return;
    if (d.track != m_trackTitle)
    {
        r733End(QStringLiteral("track"));
        d.track = m_trackTitle;
        d.decided = -1;
    }
    static const QByteArray forced = qgetenv("QLC_TRACK_STORM");         // (the simulator's: "all" known drops out of a build, or "none")
    const qreal least = qMax(TRACK_STORM_FROM, qreal(LIVE("drama.storm.from")));
    const int at = m_nextDropBeat;
    auto his = [this](int drop) {
        return dropFormHis(drop) || m_forceOn || m_dropTouched || m_hitKind > 0 || m_hitAmokOwed || m_r606Tier > 0 || m_r493DiscoPhase != 0
            || m_positionMode.isEmpty() == false || m_control->runs() || m_control->onTop();
    };
    if (d.at >= 0)
    {
        QString why;
        if (beat >= d.till)
            why = QStringLiteral("phrase");
        else if (beat < d.at ? (at != d.at || isBuild == false) : isDrop == false)
            why = QStringLiteral("flag");
        else if (quiet || next || m_mixing || m_lastStage != 0 || m_fullAuto == false || m_startScene || m_blackout)
            why = QStringLiteral("calm");
        else if (his(d.at))
            why = QStringLiteral("his");
        else if (fader < least - 0.03)
            why = QStringLiteral("energy");
        else if (d.on == false && beat >= d.at - TRACK_STORM_READY
                 && (hold || beat >= d.at || djLoopOn() || fader < least - 0.004 || m_r507SuckFor >= 0 || m_r497CollapseFor == d.at || m_r497BloomMode != 0))
            why = QStringLiteral("other");       // (it is not begun late, nor under HOLD)
        if (why.isEmpty() == false)
        {
            if (why != QStringLiteral("phrase") && beat < d.at)
                d.was = false;           // it was never seen
            r733End(why);
            return;
        }
        if (d.on == false && beat >= d.at - TRACK_STORM_READY)
        {
            d.on = true;
            logSignal(QStringLiteral("sig:storm:%1").arg(d.at));
        }
        if (beat == d.at)
        {
            d.till = r733Till(d.at, secEnd);
            logSignal(QStringLiteral("sig:storm-till:%1").arg(d.till));
        }
        if (d.on)
            m_control->storm(d.at, d.till, m_r730d.at == d.at && m_r730d.pillar);
        return;
    }
    // the draw, once a drop
    if (isDrop || isBuild == false || at <= beat || at - beat > TRACK_STORM_AHEAD || d.decided == at
        || (nextState == QStringLiteral("drop") && beat + beatsToNext != at))
        return;
    const bool late = at - beat <= TRACK_STORM_READY;
    if (late == false && (fader < least - 0.004 || quiet || next || his(at) || r497BloomFree(m_r712Group) == false))
        return;                          // (not now: asked again on the next beat, until it is too late)
    d.decided = at;
    const bool was = d.was;
    d.was = false;
    if (late)
        return;
    if (m_audLevel.isEmpty() || r505DropLandAt(m_audKick, int(m_audLevel.count()), at) != at || (forced != "all" && dropSizeAt(at) < TRACK_STORM_SIZE))
        return;
    const int die = int(r728Dice(at, 5, m_castCursor, int(m_audKick.count()), 0x510e527fu) % 100u);
    if (forced.isEmpty() ? (was || die >= TRACK_STORM_SHARE * LIVE("drama.storm")) : forced != "all")
        return;
    if (r733BallRuns(beat) && m_r733Ball.drop == at)
        return;                          // TRACK_APP_BALL_R733: a long build that goes round the disco ball already: the drop is the ball's
    m_r730d.ball = m_r730d.ball && m_r730d.at != at;         // (and where three were to stand on the ball: all seven on the pillar)
    d.at = at;
    d.till = at + 32;
    d.on = false;
    d.was = true;
    if (m_r730d.at == at && m_r730d.gathers == false)
        m_r730d.pillar = m_r712Heads->pillarAims();          // the seven heads alone before it: then where the lightning strikes, too
    crumb(QStringLiteral("r733 a storm on %1: drawn at %2").arg(at).arg(beat));
}

/* =====================================================================
 * TRACK_APP_HITSTORM_R734 (Tobias 12-29: "tilfoej ogsaa som opgave at thunder skal tilfoejes som en drop effekt"): THUNDER, DROP HIT's fourth.
 * Armed, the next drop is the storm, whatever ENERGY says and however small the drop is: for as long as his hit's amok is at the full (hitAmok(),
 * 8 to 12 bars), at 100 %, wilder than the engine's own (TrackThunder's m_wild); then the drop glides back as after the other three. It lands where
 * they land. CALM, NEXT, UNDO, a saved look, SOLO, BLACKOUT, AUTO off or a play in CONTROL after the landing: the room is his again, the amok goes
 * on under it. Where one of them has the room as the drop lands (not CALM), it is STROBE's burst instead: hitStep(). A position he holds keeps the heads.
 *   sig:storm-hit:<beat>, sig:storm-end:<beat>:<why>
 * ===================================================================== */

void TrackEngine::r734Off(const QString &why)
{
    if (m_r733.his == false)
        return;
    r733End(why);
    if (m_control != nullptr)
        m_control->stormOff();
}

bool TrackEngine::r734Storm(int beat, int beatInBar, bool isDrop, const QString &nextState, int beatsToNext, bool quiet, bool next)
{
    // true: the storm is his hit's now, the engine draws none
    R733Storm &d = m_r733;
    const bool armed = m_hitKind == 4;
    if (m_control == nullptr || (armed == false && d.his == false))
        return false;
    const bool taken = m_fullAuto == false || m_startScene || m_lastStage >= 2 || m_blackout || m_r707On || savedActive() || m_control->stormMay() == false;
    const bool waits = m_dropLand > 0 && m_lookState != QStringLiteral("drop");          // (a drop that waits for its kick: tick() has it as a build)
    if (d.track != m_trackTitle)
    {
        r733End(QStringLiteral("track"));
        d.track = m_trackTitle;
        d.decided = -1;
    }
    if (d.his && d.landed)
    {
        const int left = m_hitAmokFrom < 0 ? 0 : m_hitAmokFull - m_hitAmokPlayed;        // (as played: a DJ's loop counts)
        QString why;
        if (isDrop == false)
            why = QStringLiteral("flag");
        else if (left <= 0)
            why = QStringLiteral("amok");
        else if (taken || next || (quiet && d.quiet == false))
            why = QStringLiteral("his");
        if (why.isEmpty() == false)
        {
            r733End(why);
            return true;
        }
        d.quiet = quiet;
        d.till = beat + (nextState != QStringLiteral("drop") && beatsToNext > 0 ? qMin(left, beatsToNext) : left);
        m_control->storm(d.at, d.till, false, 1);
        return true;
    }
    if (armed && m_hitAmokFrom == beat && m_hitAmokPlayed == 0)
    {
        // the drop: ready since the last beats, or armed only now, or the kick came on another bar than the curves said
        if (taken)
        {
            r733End(QStringLiteral("his"));
            return true;
        }
        const bool stands = d.at == beat && m_r730d.at == beat && m_r730d.pillar;
        d.at = d.decided = beat;
        d.till = beat + m_hitAmokFull;
        d.on = d.his = d.landed = d.was = true;
        d.quiet = quiet;
        m_control->storm(d.at, d.till, stands, 2);
        logSignal(QStringLiteral("sig:storm-hit:%1").arg(beat));
        return true;
    }
    if (isDrop && waits == false)
    {
        const bool was = d.his;          // armed inside a drop: for the next one
        if (was)
            r733End(QStringLiteral("flag"));
        return was;
    }
    int at = -1;
    if (waits)
        at = d.at > beat ? d.at : beat + 4 - beatInBar;
    else if (nextState == QStringLiteral("drop") && beatsToNext > 0 && beatsToNext <= TRACK_STORM_AHEAD)
        at = r505DropLandAt(m_audKick, int(m_audLevel.count()), beat + beatsToNext);
    if (d.at >= 0 && (at != d.at || taken))
        r733End(at != d.at ? QStringLiteral("moved") : QStringLiteral("his"));
    if (at < 0 || taken)
        return true;
    if (d.at < 0)
    {
        m_r730d.ball = m_r730d.ball && m_r730d.at != at;         // as in the engine's own: all seven on the pillar
        if (m_r730d.at == at && m_r730d.gathers == false)
            m_r730d.pillar = m_r712Heads->pillarAims();
        crumb(QStringLiteral("r734 his storm on %1: from %2").arg(at).arg(beat));
    }
    d.at = at;
    d.till = at + 4 * ENGINE_HIT_AMOK_BARS;
    d.his = true;
    if (at - beat <= TRACK_STORM_READY)
    {
        d.on = true;
        m_control->storm(d.at, d.till, m_r730d.at == d.at && m_r730d.pillar, 1);
    }
    return true;
}

#endif // TRACKSTORM_H
