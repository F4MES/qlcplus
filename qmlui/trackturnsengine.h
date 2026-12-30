/*
  Q Light Controller Plus - TRACK
  trackturnsengine.h: the end of trackengine.cpp (TRACK_APP_TURNS_R733). trackturns.h says what one sees; here is when.

  Both from 60 % ENERGY, in grooves and drops that have their kick, some of the time (a die of their own), and never beside anything else that is big: the
  kick wave, a drop's own form on the heads, the hop, the ball, the pillar, a storm, the last bar before a big drop, a saved look without them.
    kicks   begins with a kick-chase on the bars that has its kicks, and ends with it: about two in five of them at 60 %, three in five at the top
    duel    begins on a section's line (a drop: after its two landing bars) or where the music turns in it, and lasts to the next turn: 16 to 48 beats. The
            bars have to be on stage and have no kick-chase, and no more than one other big lamp type. About one such place in five at 60 %, one in three at the top
  HOLD, a loop and a mix keep what runs and begin nothing; NEXT, CALM, his hand end it. A part of the song that comes back has what it had (R698).
  They go through the lamps the kick wave has (r730WaveOn(): every lamp lit on its own part, one kick one pump).
*/

#ifndef TRACKTURNSENGINE_H
#define TRACKTURNSENGINE_H

bool TrackEngine::r733Turn(int beat, int secStart, int secEnd) const
{
#ifdef TRACKSMOOTH_H
    if (m_r733On)                        // (TRACK_APP_SMOOTH_R733: where every other look turns)
        return r733Cut(beat);
#endif
    return (beat - secStart) % 4 == 0 && r657TurnPeak(beat, secStart, secEnd);
}

bool TrackEngine::r733Roof(const QSet<QString> &castSet) const
{
    // the net needs both its halves: the bars on stage, lit from end to end, and no break the heads have alone
    if (m_r730d.alone || m_r730d.at >= 0)
        return false;
    for (auto it = m_r728.constBegin(); it != m_r728.constEnd(); ++it)
        if (it->figure >= TrackBars::Roof && it->figure <= TrackBars::Roll && it->figure != TrackBars::Gap && it->prog == false && castSet.contains(it.key()) && m_groupOff.contains(it.key()) == false && it.key() != m_r730hRest && r734Rests(it.key()) == false)
            return true;
    return false;
}

void TrackEngine::r733TurnsEnd(const QString &why)
{
    if (m_r733Turns.mode != TrackTurns::None && m_testTrack == false)
        logSignal(QStringLiteral("sig:turns:end:%1").arg(why));
    m_r733Turns.mode = TrackTurns::None;
}

void TrackEngine::r733TurnsPlan(const QSet<QString> &castSet, int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild,
                                int dropBar, const QString &nextState, qreal fader, bool quiet, bool hold, bool stays, bool next)
{
    R733Turns &t = m_r733Turns;
    if (t.track != m_trackTitle)
    {
        r733TurnsEnd(QStringLiteral("track"));
        t = R733Turns();
        t.track = m_trackTitle;
    }
    // TRACK_APP_DUET_R734: `bars`: the row whose kick they run with - the strobe lamps while they have a kick-chase and the bars are dark
    const bool lamps = r734Runs();
    const QString heads = m_r712Group, bars = lamps ? m_r734.strobes : dropFormBars();
    const QByteArray show = trackShowName(m_r729.id);
    bool may = m_fullAuto && quiet == false && fader >= TRACK_TURNS_FROM - (t.mode != TrackTurns::None ? 0.03 : 1e-9) && isBreak == false && isBuild == false
            && m_startScene == false && m_lastStage == 0 && m_floorRound == false && m_labActive == false && m_slabActive == false && m_clabActive == false
            && m_testTimer.isActive() == false && m_r712Room.isEmpty() && heads.isEmpty() == false && bars.isEmpty() == false
            && castSet.contains(heads) && castSet.contains(bars) && m_groupOff.contains(heads) == false && r712Drives(heads)
            && r734Rests(bars) == false && m_r730hRest != bars && m_r730hRest != heads                   // (TRACK_APP_DRAMA_R732: one of them rests: it is dark)
            && m_r730Wave.on == false && r730WaveOn(heads) == false && m_r507WaveFor < 0 && m_r507WaveOn == false
            && dropFormOwns(heads) == false && dropFormNative(heads) == false && (m_r621Live && isDrop) == false
            && show != "hop" && show != "blink" && m_r729.id != TrackShow::Ball && trackShowLands(m_r729.id) == false && m_r729.still == false && m_r730d.at < 0
            && m_r493DiscoPhase == 0 && m_r493RoofOn == false && m_barsAloneNow == false && m_hitKind == 0 && m_hitAmokFrom < 0
            && m_r497BloomMode == 0 && m_r498RushState == 0 && m_r497CurtainOn == false;
#ifdef TRACKSTORM_H
    may = may && m_r733.on == false && (m_r733.at < 0 || beat < m_r733.at || beat > m_r733.till);        // (TRACK_APP_THUNDER_R733)
#endif
    const auto plan = m_r728.constFind(bars);
    const bool pictured = plan != m_r728.constEnd() && plan->figure > 0;
    const bool chase = lamps || (pictured && plan->prog == false && TrackBars::runs(plan->figure) && plan->figure != TrackBars::Step);
    const double steps = lamps ? TRACK_DUET_PACE : chase ? TrackBarKick::pace(plan->figure, m_faderNow) : 0.0;           // beats from one of the row to the next
    const auto join = [&]() {
        R730Wave &w = m_r730Wave;
        QVector<qreal> lag;
        if (r730WaveLags(heads, &lag) == false)
            return false;
        if (t.mode == TrackTurns::Kicks)
        {
            // beside which bar each head hangs: it has the kick when that bar has it
            const TrackGroup &g = m_groups.value(heads), &row = m_groups.value(bars);
            QVector<double> at;
            for (int s = 0; lamps && s < int(m_r734.depth.count()); s++)         // (a depth in the room at a time)
                if (m_r734.depth.contains(s))
                    at << m_r734.metres.value(int(m_r734.depth.indexOf(s)));
            for (quint32 fid : lamps ? QList<quint32>() : row.fixtures)
            {
                const Fixture *fxi = m_doc->fixture(fid);
                for (int r = 0; r < r563UnplacedCount && fxi != nullptr; r++)
                    if (fxi->universe() == 0 && r563Unplaced[r].dmx == int(fxi->address()) + 1)
                        at << r563Unplaced[r].y * TRACK_AIM_LONG;
            }
            if ((lamps == false && at.count() != row.fixtures.count()) || at.count() < 2)
                return false;
            for (int i = 0; i < lag.count(); i++)
            {
                qreal x = -1.0, y = -1.0;
                if (hangsOf(g.fixtures.at(i), &x, &y) == false && roomOf(g.fixtures.at(i), &x, &y) == false)
                    return false;
                // (TRACK_APP_DUET_R734: not on its first beat: a figure of the heads that begins with it goes to its place while they are dark, not in the swell)
                lag[i] = m_curBeat <= t.from ? 0.0 : steps * TrackTurns::beside(y * TRACK_AIM_LONG, at.constData(), int(at.count()));
            }
            w.lag.insert(heads, lag);
            return true;
        }
        lag.fill(0.0);
        w.lag.insert(heads, lag);
        w.lag.insert(bars, QVector<qreal>(m_groups.value(bars).parts.count(), 0.0));
        m_r724Man = 1;                   // a row that pumps stands still (R728)
        return true;
    };
    if (savedActive())
    {
        // his look: as it was saved
        const int his = m_savedPlaying.value(QStringLiteral("turns")).toInt();
        const bool on = may && ((his == TrackTurns::Kicks && chase) || (his == TrackTurns::Duel && chase == false && pictured));
        if (on == false)
            r733TurnsEnd(QStringLiteral("look"));
        else if (t.mode != his)
        {
            t.mode = his;
            t.from = beat - beatInBar;
        }
        t.until = beat + 1;
        if (on && join() == false)
            t.mode = TrackTurns::None;
        return;
    }
    const int back = m_r698At == beat ? m_r698Look.wave : -1;
    const bool keep = (hold || stays) && next == false;
    int kicks = 0;                       // of the next sixteen beats
    for (int b = beat; b < beat + 16; b++)
        kicks += r501KickAt(b, false) == 1 ? 1 : 0;
    // ---- the bars' kick-chase: each one is thrown for once, as it begins
    const int part = chase == false ? -1 : m_r736.on ? m_r736.from * 16 + 7 : lamps ? m_r734.line * 16 + 5 : plan->form ? m_formFrom * 2 + 1 : plan->part * 2;
    const bool begins = chase && part != t.part && keep == false;
    if (keep == false || chase == false)
        t.part = part;
    if (chase == false)
        t.wants = false;
    if (begins)
    {
        // (TRACK_APP_DUET_R734: "skal det foelge hinanden meget bedre": all of them; it was 0.40 to 0.65)
        const double less = 0.40 + 0.25 * qBound(0.0, (fader - TRACK_TURNS_FROM) / (1.0 - TRACK_TURNS_FROM), 1.0);
        const double chance = (less + (1.0 - less) * LIVE("duet.together")) * LIVE("turns.kicks");
        t.wants = (back >= 2 ? back == 2 : double((r728Dice(beat, secEnd, m_motionCursor, int(m_audKick.count()), 0xa54ff53au) >> 5) % 1000u) < 1000.0 * chance);
        if (t.wants == false && t.mode == TrackTurns::Kicks)
            r733TurnsEnd(QStringLiteral("part"));
    }
    {
        if (m_r729.id == TrackShow::Columns && m_r741.pumps)   // TRACK_APP_LIFT_R739: seven columns that pump together
        {
            t.wants = false;
            if (t.mode == TrackTurns::Kicks && keep == false)
                r733TurnsEnd(QStringLiteral("columns"));
        }
        // (TRACK_APP_DUET_R734: as soon as the heads are free for it - they may be in the last bar of something else as it begins)
        if (may && t.wants && keep == false && kicks >= 12 && t.mode != TrackTurns::Kicks && r735With())
        {
            t.mode = TrackTurns::Kicks;
            t.from = beat;
            t.until = secEnd;
            if (m_testTrack == false)
                logSignal(QStringLiteral("sig:turns:kicks@%1:%2").arg(beat).arg(steps));
        }
    }
    // ---- heads against bars
    const bool turn = r733Turn(beat, secStart, secEnd);
    const bool line = beatInBar == 0 && (isDrop ? dropBar == 2 : beat == secStart);
    if (t.mode == TrackTurns::Duel && keep == false && (next || beat >= t.until || beat < t.from || t.sec != secStart))
        r733TurnsEnd(next ? QStringLiteral("next") : QStringLiteral("played"));
    if (may && t.mode == TrackTurns::None && keep == false && next == false && chase == false && pictured && (line || (turn && beatInBar == 0 && (isDrop == false || dropBar > 2)))
        && r728Free(bars, fader))
    {
        int until = secEnd > beat ? secEnd - (nextState == QStringLiteral("drop") || nextState == QStringLiteral("build") ? 4 : 0) : beat;
        for (int b = beat + 4; b < until; b += 4)
            if (r733Turn(b, secStart, secEnd))
                until = b;
        const int length = until - beat;
        int types = 0;
        foreach (const QString &key, castSet)
            types += key == heads || key == bars || key == m_r730hRest || r734Rests(key) || smallWash(key) || m_groups.value(key).parts.count() < 1 ? 0 : 1;
        const double chance = (isDrop ? 0.24 + 0.14 * qBound(0.0, (fader - TRACK_TURNS_FROM) / 0.35, 1.0) : 0.20 + 0.10 * qBound(0.0, (fader - TRACK_TURNS_FROM) / 0.35, 1.0))
                            * LIVE("turns.duel");
        static const bool forced = qEnvironmentVariableIsSet("QLC_TRACK_DUEL");      // (the simulator's: wherever it can)
        const bool on = length >= TRACK_TURNS_SHORT && length <= TRACK_TURNS_LONG && kicks >= 14 && types <= 1 && (t.last < 0 || beat < t.last || beat - t.last > 64 || forced)
                     && (forced || (back >= 2 ? back == 3 : double((r728Dice(beat, secEnd, m_motionCursor, int(m_audKick.count()), 0x510e527fu) >> 5) % 1000u) < 1000.0 * chance));
        if (on)
        {
            t.mode = TrackTurns::Duel;
            t.from = beat;
            t.until = until;
            t.sec = secStart;
            t.last = until;
            if (m_testTrack == false)
                logSignal(QStringLiteral("sig:turns:duel@%1-%2").arg(beat).arg(until));
        }
    }
    if (t.mode == TrackTurns::None)
        return;
    if (may == false || (t.mode == TrackTurns::Kicks) != chase || (t.mode == TrackTurns::Duel && (pictured == false || r728Free(bars, fader) == false)) || join() == false)
        r733TurnsEnd(QStringLiteral("room"));
}

qreal TrackEngine::r733TurnsAt(const QString &group, qreal pump) const
{
    // what this lamp shows of its group's pump (r730WaveAt())
    const R733Turns &t = m_r733Turns;
    if (t.mode == TrackTurns::None || m_flash || heldFull(group) || m_flashHeld.contains(group) || m_padFlash.contains(group) || hitBurstNow(m_curBeat))
        return pump;
    if (t.mode == TrackTurns::Kicks)
        return group == m_r712Group && m_curBeat > t.from ? qMax(TRACK_TURNS_LOW, pump) : pump;
    const TrackGroup &g = m_groups.value(group);
    return TrackTurns::duel(group == m_r712Group, g.lasers && g.patternDevice == false && r730WaveOn(group), double(m_curBeat - t.from), pump);
}

#endif // TRACKTURNSENGINE_H
