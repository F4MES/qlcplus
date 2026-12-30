/*
  Q Light Controller Plus
  trackliftengine.h

  TRACK_APP_LIFT_R739: TrackEngine's part of a build that builds (tracklift.h) and of the heads under a kick-chase (trackcolumns.h).
  Included once, at the end of trackengine.cpp.
*/

#ifndef TRACKLIFTENGINE_H
#define TRACKLIFTENGINE_H

/* ---- A. The laser bars in a build ---- */
void TrackEngine::r741Lift(const QSet<QString> &castSet, int beat, int secStart, bool isBuild, qreal fader, bool quiet, bool hold)
{
    R741Lift &l = m_r741Lift;
    if (l.track != m_trackTitle)
    {
        l = R741Lift();
        l.track = m_trackTitle;
    }
    const QString bars = dropFormBars();
    const int left = isBuild ? m_buildLen : 0;
    const bool may = m_fullAuto && quiet == false && savedActive() == false && m_startScene == false && m_lastStage == 0 && bars.isEmpty() == false
                  && fader >= TRACK_LIFT_FROM - (l.on ? 0.03 : 0.0) && r728Free(bars, fader) && m_groupOff.contains(bars) == false && r711Holds(bars) == false
                  && m_r712Room.isEmpty() && m_labActive == false && m_slabActive == false && m_clabActive == false && LIVE("lift.builds") > 0.0
                  && (m_r730BarsFor == beat + left && left > 0) == false         // the roof that sinks is a build of its own
#ifdef TRACKSTORM_H
                  && m_r733.on == false
#endif
        ;
    if (l.on && (may == false || isBuild == false || beat < l.from || beat >= l.drop || l.key != bars || l.sec != secStart))
    {
        l.on = false;
        l.backMs = -1;
        if (beat < l.drop && beat >= l.from && r711Holds(bars) == false)         // before its time: they come back over a bar. The drop: at once
        {
            l.backMs = m_clock.elapsed();
            l.part = 0.0;
            const int n = qMax(1, int(m_groups.value(l.key).parts.count()));
            for (int i = 0; i < n; i++)
                l.part += TrackLift::bar(beat - l.from, l.drop - l.from, i, n, l.was) / n;
        }
        if (m_testTrack == false)
            logSignal(QStringLiteral("sig:lift:end@%1").arg(beat));
    }
    if (l.on == false && isBuild && l.sec != secStart && beat - secStart < 4)
    {
        // thrown for once, as the build begins
        const bool draws = double((r728Dice(secStart, 47, m_motionCursor, int(m_audKick.count()), 0x3c6ef372u) >> 5) % 1000u) < 1000.0 * LIVE("lift.builds");
        if (hold == false && left >= 4)
            l.sec = secStart;
        if (may && hold == false && draws && left >= TRACK_LIFT_LEAST - (beat - secStart) && left >= 13
            && TrackEnsemble::full(r735Music(beat, beat + left), false) == false)                            // the music is full all through: as it was
        {
            l.on = true;
            l.key = bars;
            l.from = secStart;
            l.drop = beat + left;
            l.was = m_r735.raw.value(bars, 0.0) > 0.03 || m_r735.level.value(bars, 0.0) > 0.03;
            l.backMs = -1;
            if (m_testTrack == false)
                logSignal(QStringLiteral("sig:lift:%1-%2:%3").arg(l.from).arg(l.drop).arg(l.was ? QStringLiteral("lit") : QStringLiteral("dark")));
        }
    }
    else if (l.on)
        l.drop = left > 0 ? beat + left : l.drop;            // (a flag he moved)
    // nobody else carries the first half: the heads are a little stronger, until the bars come
    bool carries = m_r729.id != 0;
    foreach (const QString &key, castSet)
        carries = carries || smallWash(key);
    l.gave = l.gives;
    const double want = l.on && carries == false && beat - l.from < TrackLift::comes(l.drop - l.from, 2, 6) ? TRACK_LIFT_GIVES : 1.0;
    l.gives += qBound(-0.10, want - l.gives, 0.10);
}

bool TrackEngine::r741Moves(const QString &key) const
{
    // a level that goes between two beats
    const R741Lift &l = m_r741Lift;
    return (key == l.key && (l.on || l.backMs >= 0)) || (key == m_r712Group && qAbs(l.gives - l.gave) > 1e-6);
}

qreal TrackEngine::r730WaveAt(const QString &group, int index, qreal pump)
{
    const qreal wave = r741WaveAt(group, index, pump);
    R741Lift &l = m_r741Lift;
    const bool row = group == l.key && (l.on || l.backMs >= 0), heads = group == m_r712Group && (l.gives > 1.0 || l.gave > 1.0);
    if ((row == false && heads == false) || m_flash || heldFull(group) || m_flashHeld.contains(group) || m_padFlash.contains(group) || m_startScene)
        return wave;
    const qreal beatMs = m_beatMs > 0.0 ? m_beatMs : 500.0;
    const qreal within = qBound(0.0, qreal(m_clock.elapsed() - m_beatStartMs) / beatMs, 0.999);
    if (heads)
        return wave * (l.gave + (l.gives - l.gave) * within);
    if (l.on == false)
    {
        const qreal u = qreal(m_clock.elapsed() - l.backMs) / (4.0 * beatMs);
        if (u >= 1.0)
            l.backMs = -1;
        return wave * (l.part + (1.0 - l.part) * TrackLift::soft(u));
    }
    const int n = int(m_groups.value(group).parts.count()), whole = l.drop - l.from;
    const double at = double(m_curBeat - l.from) + within;
    if (index >= 0 && index < n)
        return wave * TrackLift::bar(at, whole, index, n, l.was);
    double all = 0.0;                    // one level for the row
    for (int i = 0; i < n; i++)
        all += TrackLift::bar(at, whole, i, n, l.was) / n;
    return wave * all;
}

/* ---- B. The heads under a kick-chase of the bars or the strobe lamps: seven columns, or something calm ---- */
bool TrackEngine::r741Comes(int beat, int secStart, int secEnd, qreal fader, bool drop)
{
    // will a kick-chase begin on this beat? r736Beat()'s own die, a beat or two before it
    int kicks = 0;
    const bool back = r736Hole(beat, &kicks);
    if (kicks < 12 || fader < TRACK_FLOW_FROM)
        return false;
    double chance = 0.0;
    if (drop)
    {
        // the form the drop is to have, as far as it is known
        const int form = m_formPlanFor == beat && m_formPlanTitle == m_trackTitle ? m_formPlan : int(DF_CLASSIC);
        const bool made = form == DF_STORM || form == DF_RISE || form == DF_INVRISE || form == DF_INVERTED || form == DF_LASER || form == DF_HALFTIME;
        chance = form == DF_KICK ? qMin(1.0, 4.0 * LIVE("flow.kick")) : made ? 0.0 : TrackFlow::onDrop(fader) * LIVE("flow.kick");
    }
    else if (back && beat - secStart >= 8 && secEnd - beat >= 16 && beat - m_r736.last >= 16)
        chance = TrackFlow::onHole(fader, m_r736.kind == 3) * LIVE("flow.hole");
    chance *= qMin(1.0, qMax(LIVE("bars.kick"), LIVE("strobe.run")));
    if (m_r741.toldFor != beat)
    {
        m_r741.toldFor = beat;           // (the section's own turn of the dice comes with it: they are thrown now)
        m_r741.told = (r728Dice(beat, 41, m_motionCursor, int(m_audKick.count()), 0x6ed9eba1u) >> 5) % 1000u;
    }
    return double(m_r741.told) < 1000.0 * chance;
}

void TrackEngine::r741Dice(int part)
{
    const quint32 dice = r728Dice(part, 43, m_r741.turn, int(m_audKick.count()), 0x428a2f98u) >> 5;
    m_r741.part = part;
    m_r741.wants = double(dice % 1000u) < 500.0 * LIVE("show.columns");
    m_r741.pumps = (dice / 1000u) % 2u == 0u;
    m_r741.calm = false;
}

bool TrackEngine::r741Columns(int beat, int beatInBar, int secStart, int secEnd, int kind, int dropBar, qreal fader, bool next)
{
    typedef TrackShow S;
    R729Show &s = m_r729;
    R741Columns &c = m_r741;
    if (c.track != m_trackTitle)
    {
        c = R741Columns();
        c.track = m_trackTitle;
    }
    c.on = s.id == S::Columns;
    const bool may = m_r712Room.isEmpty() && LIVE("duet.together") > 0.0;
    const bool chase = may && (kind == 1 || kind == 3) && (m_r736.on || r734Chased());
    const auto stands = [&]() {
        s.kind = kind;
        s.sec = secStart;
        s.until = 1 << 29;               // (as long as the kick-chase)
        s.line = beat - beatInBar;
        return true;
    };
    const auto down = [&]() {
        if (s.id != S::Columns)
        {
            if (s.id != 0)
                s.last = s.id;
            r729Start(S::Columns, beat, beatInBar, beat, 1.0);
        }
        c.on = true;
        return stands();
    };
    if (chase == false)
    {
        const bool rush = m_r498RushState != 0 || r509PauseOn() || hitBurstNow(beat) || hitBurstNow(beat + 1);           // it lights them itself: no way down in that
        if (c.early > beat && c.on && next == false && rush == false)
            return down();               // on their way to one that is about to begin
        const bool ran = c.part >= 0 && (c.on || c.calm);
        c.part = c.early = -1;
        c.calm = false;
        if (c.on || ran)
        {
            // it is over: the next look
            c.on = false;
            if (kind == 1 || kind == 3)
            {
                r729Draw(beat, beatInBar, secStart, secEnd, kind, beat == secStart ? beat : beat - beatInBar, fader);
                return true;
            }
            r729End();
            s.kind = -1;
            return false;
        }
        // one that begins on a drop's 1, or with the kick that comes back: they go down in the dark before it
        if (may == false || next || rush || LIVE("show.columns") <= 0.0 || m_r730d.at >= 0 || m_r730d.alone || m_beatMs <= 0.0)
            return false;
        const int drop = kind == 2 && m_buildLen > 0 ? beat + m_buildLen : m_nextDropBeat;
        for (int n = m_beatMs < 650.0 ? 2 : 1; n > 0; n = 0)       // (0.6 s to get there: later is too late, they would be dark on the 1)
        {
            const bool lands = kind != 3 && drop == beat + n;
            if ((lands || (kind != 0 && kind != 2 && beat + n < secEnd)) && r741Comes(beat + n, secStart, secEnd, fader, lands))
            {
                r741Dice(beat + n);
                const bool wants = c.wants;
                c.part = -1;
                if (wants == false)
                    return false;
                c.early = beat + n;
                return down();
            }
        }
        return false;
    }
    if (next)
        c.turn++;
    if (next || c.part < 0 || (m_r736.on && m_r736.from != c.part && m_r736.from == beat))
        r741Dice(m_r736.on ? m_r736.from : beat);
    c.early = -1;
    if (c.wants)
    {
        if (c.on)
            return down();
        // it has begun: on the next bar line, and a landing has its first bar for itself
        if (beatInBar == 0 && (kind == 3 && dropBar == 0) == false && m_hitKind == 0 && m_r497BloomMode == 0 && m_r498RushState == 0)
            return down();
        if (s.id == S::Flower && beatInBar == 0)
            r729End();
        if (s.id != 0 || beat == secStart)
            return stands();
        return false;
    }
    // the calm ones: nothing that goes across the run. The propeller for the most part
    const bool slow = c.calm && s.id != 0 && s.id != S::Columns;
    if (slow && next == false)
        return stands();
    if (beatInBar != 0 && beat != secStart)
        return s.id != 0 && s.id != S::Columns ? stands() : false;
    const int r = int((r728Dice(c.part, 44, c.turn, int(m_audKick.count()), 0x71374491u) >> 5) % 10u);
    int id = r < 6 ? S::Prop : r < 8 ? S::Ring : S::Line;
    if (id != S::Prop && id == s.id)
        id = S::Prop;
    double k = id != S::Prop ? 2.0 : fader < 0.75 ? 1.0 : 0.5;
    while (id == S::Prop && k < 1.0 && m_r712Heads->showAsks(id, m_beatMs * k) > 1.2)
        k *= 2.0;
    if (s.id != 0)
        s.last = s.id;
    r730Place(id, secStart, secEnd, beat, -1);
    r729Start(id, beat, beatInBar, beat, k);
    c.on = false;
    c.calm = true;
    return stands();
}

#endif // TRACKLIFTENGINE_H
