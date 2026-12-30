// trackballengine.h: TRACK_APP_BALL_R733, WHEN the moving heads use the disco ball (trackballrun.h says where, how much, and what Tobias asked for).
// Included at the end of trackengine.cpp.
//
//   the build   from 65 % ENERGY ("Taenker mere fra 65% energi"): of the builds the heads' own programmes have (march, climb: r729Plan()) about four in ten
//               go round the ball instead, never the obvious next one after one that did. The heads have a level of their own through it, climbing, in the
//               room's one colour, without the pump and without a stab: the steps are the beat. The strobe lamps and the Minis are thinner under it.
//               The black beat before the drop is the others': the heads stand at 1 % in it
//   the spot    one in four of the last bars where every lamp but the heads dies before a big drop (r730dDrop()): the three on the ball
//   the glint   breaks and grooves from 20 %: on a hit that stands alone, on the kick that comes back, on a section's 1 that is no drop. Never in a break with
//               stabs, at most two in 16 beats
//
// His hand, HOLD, SOLO, picked lamps, a saved look, CONTROL, the start scene, LAST TRACK, MIDNIGHT, the gold and the disco moment go first.
#ifndef TRACKBALLENGINE_H
#define TRACKBALLENGINE_H


#include <cmath>
// the thunder's drop (trackstorm.h, THUNDER's part of this round) is the thunder's: include that one before this one
#ifdef TRACKSTORM_H
#define TRACK_BALL_STORMS(drop) (m_r733.at >= 0 && (m_r733.at == (drop) || m_r733.on))
#else
#define TRACK_BALL_STORMS(drop) false
#endif

bool TrackEngine::r733BallKnown() const
{
    if (m_r712Heads == nullptr || m_r712Group.isEmpty() || m_groups.value(m_r712Group).fixtures.count() != TRACK_FIG_HEADS)
        return false;
    return trackAimHead(132) != nullptr && trackAimHead(23) != nullptr && trackAimHead(59) != nullptr && r711Over() == false;
}

bool TrackEngine::r733BallRuns(int beat) const
{
    return m_r729.id == TrackShow::Orbit && m_r729.landed < 0 && beat < m_r733Ball.drop && m_r729.drop == m_r733Ball.drop && r712Drives(m_r712Group);
}

bool TrackEngine::r733BallBuild(int drop, int left, int before, qreal fader, bool next, bool mayBe) const
{
    if (fader < LIVE("ball.from") - 1e-9 || left < 8 || r733BallKnown() == false || m_r507SuckFor >= 0 || m_r507SuckDrawn || m_r497CollapseFor == drop
        || r730Runs() || TRACK_BALL_STORMS(drop))
        return false;
    if (mayBe == false)
        return true;
    const double chance = (before == TrackShow::Orbit ? 10.0 : 42.0) * LIVE("ball.build") * r743Taste("build", "ball");         // TRACK_APP_TASTE_R743
    return double((r728Dice(drop, 5, next ? m_motionCursor : 0, int(m_audKick.count()), 0xa54ff53au) >> 5) % 100u) < chance;
}

bool TrackEngine::r733BallSpot(int drop) const
{
    static const QByteArray forced = qgetenv("QLC_TRACK_DRAMA");         // (the simulator's)
    if (r733BallKnown() == false || TRACK_BALL_STORMS(drop))
        return false;
    return forced.contains("ball") || double((r728Dice(drop, 6, 0, int(m_audKick.count()), 0x510e527fu) >> 5) % 100u) < 25.0 * LIVE("ball.spot");
}

void TrackEngine::r733BallStart(int drop, int left, qreal fader)
{
    if (m_r729.id != TrackShow::Orbit)
        return;
    R733Ball &b = m_r733Ball;
    const qreal beatMs = m_beatMs > 0.0 ? m_beatMs : 500.0;
    b.drop = drop;
    b.orbit = TrackOrbit();
    b.orbit.bars = qBound(1, (left + 2) / 4, 8);
    int fast = fader >= TRACK_ORBIT_EIGHTH - 1e-9 ? 4 : fader >= TRACK_ORBIT_QUARTER - 1e-9 ? 3 : 2;
    fast = qBound(2, fast + (m_speed > 0 ? 1 : m_speed < 0 ? -1 : 0), 4);
    fast = qBound(2, fast - int(qRound(std::log2(LIVE("ball.fast")))), 4);
    b.orbit.glow = LIVE("ball.glow");
    while (fast > 2 && 2.0 / (1 << fast) * beatMs < TRACK_ORBIT_LEAST)
        fast--;
    b.orbit.fast = fast;
    // the song's own roll: from which of the last four bars on it plays sixteenths, where it did not before
    int tight = 0;
    while (tight < 5 && r497RollMeasure(drop - 4 * (tight + 1)) >= 16)
        tight++;
    b.orbit.tight = tight <= 4 ? tight : 0;
    const quint32 dice = r728Dice(drop, 7, 0, int(m_audKick.count()), 0x9b05688cu) >> 5;
    m_r498RushBuildFor = m_r509BarsCountFor = drop;          // the build's last bar is theirs: no rush through the heads in it, no countdown on the bars
    b.orbit.way = (dice & 1u) != 0u ? 1 : -1;
    b.orbit.first = int((dice >> 1) % 3u);
    logSignal(QStringLiteral("sig:ball-build:%1:%2bars:1/%3:roll%4:%5").arg(drop).arg(b.orbit.bars).arg(1 << (fast - 1)).arg(b.orbit.tight)
              .arg(b.orbit.way > 0 ? QStringLiteral("right") : QStringLiteral("left")));
}

double TrackEngine::r733BallLevel(const QString &key, int beat, qreal fader) const
{
    if (key != m_r712Group || m_r729.id != TrackShow::Orbit || r729On() == false)
        return -1.0;
    if (m_r729.landed == beat)
        return 1.0;                      // the drop's 1: the whole room glitters
    if (r733BallRuns(beat) == false)
        return -1.0;
    const double gone = qBound(0.0, 1.0 - (m_r733Ball.drop - beat - 1) / (4.0 * m_r733Ball.orbit.bars), 1.0);
    if (m_r733Ball.breath && beat < m_r733Ball.drop - 1)
        return 0.10;                     // the song is silent for a beat: a ghost of it runs on
    return qMin(1.0, LIVE("ball.light") * (0.75 + 0.25 * gone) * (0.85 + 0.15 * qBound(0.0, (fader - TRACK_ORBIT_FROM) / 0.35, 1.0)));
}

qreal TrackEngine::r733BallUnder(const QString &key) const
{
    if (m_r729.id != TrackShow::Orbit || key == m_r712Group || r733BallRuns(m_r729.beat) == false)
        return 1.0;
    const TrackGroup &g = m_groups.value(key);
    return g.strobes || smallWash(key) ? 0.60 : 1.0;         // (the laser bars go all their way or not at all)
}

int TrackEngine::r733Accent(int beat, int secStart, int secEnd, const QString &nextState) const
{
    // a section's 1, no drop and no build: something new comes
    const auto score = [&](int b) { return qMax(0, onsetLow(b, 0)) + qMax(0, onsetMid(b, 0)) + qMax(0, onsetHigh(b, 0)); };
    if (beat == secEnd)                  // (and it has to come with a sound: not where the song goes quiet)
        return nextState == QStringLiteral("drop") || nextState == QStringLiteral("build") || nextState.isEmpty()
            || (r501KickAt(beat, true) != 1 && score(beat) < 14) || silentish(beat) ? 0 : 3;
    if (beat > secEnd || beat - 4 < secStart || beat + 4 > int(m_onsetHigh.count()))
        return 0;
    // the first kick after a bar without one (or nearly)
    const bool kick = r501KickAt(beat, true) == 1;
    if (kick && r501KickAt(beat - 1, false) == 0 && r501KickAt(beat - 2, false) == 0 && r501KickAt(beat - 3, false) == 0)
        return 2;
    // a clap, a stab, a shot on the beat that nothing within a bar comes near
    const int s = score(beat);
    if (s < 14)
        return 0;
    for (int b = beat - 4; b <= beat + 4; b++)
        if (b != beat && score(b) > 0.7 * s)
            return 0;
    return s >= 24 ? 3 : 1;
}

void TrackEngine::r733BallBeat(int beat, int secStart, int secEnd, const QString &nextState, bool isDrop, bool isBuild, bool isBreak, qreal fader, bool quiet,
                               bool hold, bool stays)
{
    R733Ball &g = m_r733Ball;
    if (g.track != m_trackTitle || beat < g.looked - 8)
    {
        g.track = m_trackTitle;
        g.hit = g.before = -1;
        g.looked = 0;
    }
    if (m_r712Heads == nullptr)
        return;
    const QByteArray show = trackShowName(m_r729.id);
    const bool busy = trackShowLands(m_r729.id) || m_r729.id == TrackShow::Ball || show == "hop" || show == "blink" || show == "net"
                   || m_r733Turns.mode != TrackTurns::None;          // (TRACK_APP_TURNS_R733: all seven are busy there)
    const bool may = isDrop == false && isBuild == false && fader >= 0.20 - 1e-9 && quiet == false && hold == false && stays == false && busy == false
                  && m_r536Active == false && m_r730d.at < 0 && savedActive() == false && m_r707On == false && m_blackout == false && djLoopOn() == false
                  && r730Runs() == false && r733BallKnown() && r712Drives(m_r712Group) && r497BloomFree(m_r712Group) && LIVE("ball.glint") > 0.0 && TRACK_BALL_STORMS(beat) == false;
    const qreal beatMs = m_beatMs > 0.0 ? m_beatMs : 500.0, late = qreal(m_clock.elapsed() - m_beatStartMs);
    const qreal into = late < 0.0 || late > 0.5 * beatMs ? 0.0 : late;       // (the beat's own start is set after this)
    if (may == false)
    {
        // (one that has hit falls to its end; and on a section's 1 the section may be anything by now)
        if (g.hit > beat || (g.hit == beat && isDrop))
        {
            m_r712Heads->glintOff();
            g.hit = g.before;
        }
        return;
    }
    if (g.hit > beat)
    {
        m_r712Heads->glint(g.lamps, (g.hit - beat) * beatMs - into, 60.0, beatMs);         // on the deck's own time
        return;
    }
    const int ahead = qBound(3, int(std::ceil(1500.0 / beatMs)) + 1, 6);
    for (int b = qMax(g.looked + 1, beat + 3); b <= beat + ahead; b++)
    {
        g.looked = b;
        if ((g.hit >= 0 && b - g.hit < 6) || (g.before >= 0 && b - g.before < 16))
            continue;
        const int hit = r733Accent(b, secStart, secEnd, nextState);
        if (hit == 0)
            continue;
        const quint32 dice = r728Dice(b, 8, m_motionCursor, int(m_audKick.count()), 0x1f83d9abu) >> 5;
        const double chance = (isBreak ? 75.0 : fader < 0.60 ? 60.0 : 45.0) * LIVE("ball.glint");
        if (double(dice % 100u) >= chance)
            continue;
        // one lamp, two, or all three: the more the bigger the hit is
        static const int row[3] = { 1 << 0, 1 << 3, 1 << 4 };
        const int r = int((dice / 100u) % 100u) + 15 * (hit - 1), n = r < 50 ? 1 : r < 85 ? 2 : 3, from = int((dice / 10000u) % 3u);
        int lamps = 0;
        for (int k = 0; k < n; k++)
            lamps |= row[(from + k) % 3];
        if (m_r712Heads->glint(lamps, (b - beat) * beatMs - into, 60.0, beatMs) == false)
            continue;
        g.before = g.hit;
        g.hit = b;
        g.lamps = lamps;
        logSignal(QStringLiteral("sig:ball-glint:%1:%2lamps:%3").arg(b).arg(n).arg(hit == 1 ? QStringLiteral("hit") : hit == 2 ? QStringLiteral("kick-back")
                  : b == secEnd ? QStringLiteral("section") : QStringLiteral("big")));
        return;
    }
}

#endif
