/*
  Q Light Controller Plus - TRACK
  trackpillarrunengine.h (part of trackengine.cpp)

  When the light goes round the pillar in a build (TRACK_APP_ROUND_R740): what it does is in trackpillarrun.h.

  Builds that go to a drop, their last 32 beats or 16. Tobias 12-30: "Disse builds skal foerst komme fra 65% energi", and not too often: all the pillar's
  builds, the climb too, from there, together about one build in seven, never one after the disco ball's or the other way round. Among themselves they are the
  round (45 of 100), the climb (30) and the soft round (25), never the same one twice running.
*/

#ifndef TRACKPILLARRUNENGINE_H
#define TRACKPILLARRUNENGINE_H

bool TrackEngine::r742Runs(int beat) const
{
    return trackShowRounds(m_r729.id) && m_r729.landed < 0 && beat < m_r729.drop && r729On();
}

bool TrackEngine::r742May(qreal fader) const { return fader >= LIVE("pillar.from") - 1e-9 && m_r729.prior != TrackShow::Orbit; }

int TrackEngine::r742Pick(int drop, bool next, int back) const
{
    // which of the pillar's builds; `back`: what this part of the song had (it has it again, but not twice running)
    const int last = m_r729.pillar;
    const bool may = m_r507SuckFor < 0 && m_r507SuckDrawn == false && m_r497CollapseFor != drop && r730Runs() == false
                  && m_r712Heads != nullptr && m_groups.value(m_r712Group).fixtures.count() == TRACK_FIG_HEADS && r711Over() == false;
    if (may == false)                    // (the heads leave one by one on the way to this drop: a pillar would go dark before it)
        return TrackShow::March;
    if (back > 0 && back != last)
        return back;
    // (with the last one out of the draw these weights give 45, 30 and 25 of 100 in the long run)
    struct { int id; double first, then; } of[3] = { { TrackShow::Round, 45.0 * LIVE("show.round"), 69.0 * LIVE("show.round") }, { TrackShow::Climb, 30.0 * LIVE("show.climb"), 17.0 * LIVE("show.climb") },
                                                           { TrackShow::RoundSoft, 25.0 * LIVE("show.roundsoft"), 14.0 * LIVE("show.roundsoft") } };
    for (auto &o : of) { const double w = r743Taste("build", trackShowName(o.id)); o.first *= w; o.then *= w; }      // TRACK_APP_TASTE_R743
    double all = 0.0;
    for (const auto &o : of)
        all += o.id == last ? 0.0 : last == 0 ? o.first : o.then;
    double at = all * (double((r728Dice(drop, 8, next ? m_motionCursor : 0, int(m_audKick.count()), 0x5be0cd19u) >> 5) % 1000u) + 0.5) / 1000.0;
    for (const auto &o : of)
    {
        const double w = o.id == last ? 0.0 : last == 0 ? o.first : o.then;
        if (w > 0.0 && at < w)
            return o.id;
        at -= w;
    }
    return all > 0.0 || last == TrackShow::Climb ? int(TrackShow::Climb) : int(TrackShow::March);
}

void TrackEngine::r742Start(int drop, int left)
{
    if (trackShowPillar(m_r729.id))
        m_r729.pillar = m_r729.id;
    if (trackShowRounds(m_r729.id) == false)
        return;
    const qreal beatMs = m_beatMs > 0.0 ? m_beatMs : 500.0;
    const quint32 dice = r728Dice(drop, 9, 0, int(m_audKick.count()), 0x1f83d9abu) >> 5;
    m_r742 = TrackPillarRun();
    m_r742.beats = qBound(8, left, 32);
    m_r742.speed = m_speed > 0 ? 1 : m_speed < 0 ? -1 : 0;
    while (m_r742.most > 1 && beatMs / m_r742.most < TRACK_ROUND_LEAST)
        m_r742.most /= 2;
    m_r742.way = (dice & 1u) != 0u ? 1 : -1;
    m_r742.first = int((dice >> 1) % 7u);
    m_r742.two = (dice >> 4) % 3u == 0u;
    m_r498RushBuildFor = drop;           // no rush through the heads in its last bar
    logSignal(QStringLiteral("sig:pillar-round:%1:%2beats:1/%3:%4").arg(drop).arg(m_r742.beats)
              .arg(int(trackRoundPace(m_r742, m_r729.id == TrackShow::RoundSoft, 1.0))).arg(m_r742.way > 0 ? QStringLiteral("right") : QStringLiteral("left")));
}

/** What the heads give then (under 0: the engine's): steady, no pump - the light that goes round is the beat */
double TrackEngine::r742Level(const QString &key, int beat, qreal fader) const
{
    if (key != m_r712Group || r742Runs(beat) == false)
        return -1.0;
    const double gone = qBound(0.0, 1.0 - (m_r729.drop - beat - 1) / double(m_r742.beats), 1.0);
    return (m_r729.id == TrackShow::RoundSoft ? 0.52 + 0.13 * gone : 0.70 + 0.30 * gone) * (0.85 + 0.15 * qBound(0.0, (fader - TRACK_ROUND_FROM) / (1.0 - TRACK_ROUND_FROM), 1.0));
}

/** The strobe lamps and the Minis are thinner under one beam at a time, less and less so on the way to the drop */
qreal TrackEngine::r742Under(const QString &key) const
{
    if (m_r729.id != TrackShow::Round || key == m_r712Group || r742Runs(m_r729.beat) == false)
        return 1.0;
    return m_groups.value(key).strobes || smallWash(key) ? qBound(0.70, 1.0 - 0.30 * (m_r729.drop - m_r729.beat) / double(m_r742.beats), 1.0) : 1.0;
}

#endif
