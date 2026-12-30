/*
  Q Light Controller Plus - TRACK
  trackflowengine.h: the end of trackengine.cpp (TRACK_APP_FLOW_R736). trackflow.h says what one sees; here is when.

  r736Beat() decides once a beat, before the rows' turns (r734Beat): m_r736.on is a fast kick-chase, for whichever row has the light. The laser bars
  (r728Plan) and the strobe lamps (r734Plan) ask it, and draw none of their own.
    sig:flow:<drop|hole|next|off>@<beat>-<until>
*/

#ifndef TRACKFLOWENGINE_H
#define TRACKFLOWENGINE_H

bool TrackEngine::r736Hole(int beat, int *kicks) const
{
    // the kick is back on this beat: it was there, it was gone for two beats or more, and it stays
    const auto sum = [this](int from, int to) {
        int n = 0;
        for (int b = qMax(1, from); b < to; b++)
            n += r501KickAt(b, false) == 1 ? 1 : 0;
        return n;
    };
    *kicks = sum(beat, beat + 16);
    return beat > 8 && *kicks >= 12 && r501KickAt(beat, false) == 1 && r501KickAt(beat - 1, false) == 0 && r501KickAt(beat - 2, false) == 0 && sum(beat - 34, beat - 2) >= 8;
}

void TrackEngine::r736Beat(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, qreal fader, bool hold,
                           bool quiet, bool next)
{
    R736Flow &f = m_r736;
    if (beat == f.beat && f.track == m_trackTitle && next == false)
        return;                          // (a section's first beat comes here twice)
    const int kind = isBreak ? 0 : isBuild ? 2 : isDrop && dropBar >= 0 ? 3 : 1;
    const bool other = f.track != m_trackTitle, jumped = other || (f.beat >= 0 && beat != f.beat && beat != f.beat + 1);
    const bool line = kind != f.kind || secStart != f.sec, was = f.on;
    f.track = m_trackTitle;
    f.beat = beat;
    f.kind = kind;
    f.sec = secStart;
    f.over = -1;
    const bool stays = hold || m_mixing || djLoopOn() || (m_loopPasses > 0 && beat <= m_loopFrom);
    if (f.on && stays && jumped == false && line == false && beat + 4 > f.until)
        f.until = beat - beatInBar + 8;  // HOLD, a loop: what is, stays, and rings out after it
    int kicks = 0;
    const bool back = r736Hole(beat, &kicks);
    const bool gone = beatInBar == 0 && m_kickGone >= 4 && kicks < 8;           // (nothing to run on)
    if (f.on && (gone || line || (jumped && (beat < f.from || beat >= f.until)) || beat >= f.until || next || quiet || fader < TRACK_FLOW_FROM - 0.05))
    {
        f.on = false;
        f.over = beat;
    }
    const bool may = f.on == false && (kind == 1 || kind == 3) && stays == false && quiet == false && m_fullAuto && fader >= TRACK_FLOW_FROM && savedActive() == false
                  && m_startScene == false && m_lastStage == 0;
    const bool lands = kind == 3 && line && dropBar < 2 && jumped == false;
    const bool hole = back && lands == false && jumped == false && beat - secStart >= (kind == 3 ? 4 : 8);
    double chance = 0.0;
    if (may && kicks >= 12 && (lands || next || hole))
    {
        const bool own = m_formNow == DF_KICK;
        // the drop forms that are made of something else
        const bool made = m_formNow == DF_STORM || m_formNow == DF_RISE || m_formNow == DF_INVRISE || m_formNow == DF_INVERTED || m_formNow == DF_LASER || m_formNow == DF_HALFTIME;
        // ... and a track's second drop is a bigger one like its first
        const bool again = lands && m_r730h.on && TrackBars::runs(m_r730h.bars[0] % 1000) && m_r730h.bars[0] % 1000 != TrackBars::Step;
        if (lands)
            chance = own || again ? qMin(1.0, 4.0 * LIVE("flow.kick")) : made ? 0.0 : TrackFlow::onDrop(fader) * LIVE("flow.kick");
        else if (next)
            chance = kind == 3 && made == false ? 0.35 : 0.0;                   // NEXT is his: it may be one, as it might before
        else if (made == false && secEnd - beat >= 16 && beat - f.last >= 16)
            chance = TrackFlow::onHole(fader, kind == 3) * LIVE("flow.hole");
        chance *= qMin(1.0, qMax(LIVE("bars.kick"), LIVE("strobe.run")));
    }
    // (TRACK_APP_LIFT_R739: thrown a beat or two before it, where the heads were to know)
    const quint32 thrown = m_r741.toldFor == beat && other == false && next == false ? m_r741.told : (r728Dice(beat, 41, m_motionCursor, int(m_audKick.count()), 0x6ed9eba1u) >> 5) % 1000u;
    if (chance > 0.0 && double(thrown) < 1000.0 * chance)
    {
        f.on = true;
        f.from = beat;
        f.drop = lands;
        const int bar = beat - beatInBar, least = bar + TrackFlow::least(fader);
        f.until = bar + 64;
        for (int c : std::as_const(m_r733Cuts))
            if (c >= least && c < f.until)
                f.until = c;
        if (secEnd > beat && secEnd - f.until < 8)
            f.until = qMax(secEnd, beat + 4);
        r733Stop();                      // it comes at once
    }
    if (f.on)
        f.last = beat;
    if (m_testTrack == false && (f.on != was || f.from == beat))
        logSignal(QStringLiteral("sig:flow:%1@%2-%3").arg(f.on == false ? QStringLiteral("off") : lands ? QStringLiteral("drop") : hole ? QStringLiteral("hole") : QStringLiteral("next"))
                      .arg(beat).arg(f.on ? f.until : beat));
}

bool TrackEngine::r736Thin() const
{
    // TRACK_APP_LIGHT_R737 (Tobias 12-30): whenever the laser bars rest, whatever the strobe lamps do
    return m_r734.bars.isEmpty() == false && m_r734.barsLit == false;
}

int TrackEngine::r736Heads(int turn) const
{
    // the bar on which the heads' own programme follows a turn of the music: with the look where the next one is near
    return LIVE("flow.apart") > 0.5 && m_r733Cuts.contains(turn) && r733Next(turn) - turn >= 2 * TRACK_FLOW_HEADS ? turn + TRACK_FLOW_HEADS : turn;
}

bool TrackEngine::r736HeadsTurn(int beat) const
{
    const int turn = r733Last(beat);
    return m_r733On && m_r733Cuts.contains(turn) && beat == r736Heads(turn);
}

bool TrackEngine::r736ColourTurn(int beat) const
{
    const int turn = r733Last(beat);
    return m_r733On && m_r733Cuts.contains(turn) && beat == (LIVE("flow.apart") > 0.5 ? turn + TRACK_FLOW_COLOUR : turn);
}

#endif // TRACKFLOWENGINE_H
