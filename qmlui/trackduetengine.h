/*
  Q Light Controller Plus - TRACK
  trackduetengine.h: the end of trackengine.cpp (TRACK_APP_DUET_R734). trackduet.h says what one sees; here is when.

  A drop: its first 4 bars (8 in the very biggest and in a track's second one, 2 under 45 % ENERGY, up to 16 at the stop) have everything. From there the laser bars and
  the strobe lamps take turns beside the heads: the other type is dark, not gone, so all it was drawn for goes on. They change over where the music turns
  (r733Cut()), through the room. Who has the light is drawn every time, never turn about: by how
  hard the drop is and what the night has had, the same one three times running at the most. From 95 % the first bar after a change has both, at the stop four bars, and the strobe lamps have more of the turns.
  A groove: where the engine has both on stage, one of them. A build: both in its last 4 or 8 bars. A break: trackbreathengine.h (R738).
  The strobe lamps' light while they are on is one of trackduet.h's figures, another one at every turn; the heads run with a kick-chase, whichever of the two has
  it (trackturnsengine.h), and beside a walk they hop on the same kick or swell nearest to the lamp.
  Not under his own lamps, SOLO, a saved look, HOLD (what is, stays), DROP HIT, the thunder, the animation laser on stage, LAST TRACK. One of the two switched off:
  the other one has every turn.
    sig:duet:<land|bars|strobes|both>@<beat>, sig:duet:figure:<name>:<colours>@<beat>
*/

#ifndef TRACKDUETENGINE_H
#define TRACKDUETENGINE_H

#include "trackensemble.h"          // TRACK_APP_ENSEMBLE_R735

bool TrackEngine::r734Open(int beat, qreal fader) const
{
    // nothing of his, and nothing bigger, has the room
    return m_fullAuto && fader >= ENGINE_STROBE_ON - 1e-9 && LIVE("duet.apart") >= 0.5 && m_startScene == false && m_lastStage == 0 && savedActive() == false
        && m_r707On == false && m_forceOn == false && r705PickNow(beat) == false && m_hitKind == 0 && m_hitAmokFrom < 0 && m_hitReturning == false
        && hitBurstNow(beat) == false && m_labActive == false && m_slabActive == false && m_clabActive == false && m_testTimer.isActive() == false
        && r552Engaged() == false && m_r493RoofOn == false && m_barsAloneNow == false && m_floorRound == false && m_r733.on == false
        && (m_r733.at < 0 || beat < m_r733.at || beat > m_r733.till);
}

bool TrackEngine::r738Low() const
{
    return m_r735.open && TrackEnsemble::early(m_faderNow, m_r735.tune.low) && m_faderNow >= LIVE("strobe.walkfrom") - 1e-9 && m_r734.open && (m_r734.kind == 1 || m_r734.kind == 3);
}

void TrackEngine::r740Burst(int beat, int dropBar, qreal fader, bool stays)
{
    // TRACK_APP_STROBES_R739 (Tobias 12-30: the double blink and all six "mere"): in a drop's first four bars, one beat at a time and on real kicks, beside the
    // landing's own (which is as it was): one lamp's sixteenths, and all six once more on the third bar's 1
    R734Duet &d = m_r734;
    const int in = dropBar * 4 + d.inBar, count = int(m_audKick.count());
    if (in < 2 || in > 15 || stays || d.kick == false || (d.both == false && d.duty != 2) || landBurstNow() || miniLandNow() || dropFormCalm() || m_formNow == DF_HALFTIME)
        return;
    const auto dice = [&](int salt) { return r728Dice(beat - d.inBar, salt, 0, count, 0x923f82a4u) >> 5; };
    if (in == 8 && double(dice(41) % 1000u) < 1000.0 * LIVE("strobe.again") * TrackDuet::again(fader, m_dropSize) * LIVE("strobe.land"))
        d.burst = 2;
    else if (d.inBar == (in < 4 ? 2 : 1) + int(dice(42) % 2u) && double(dice(43) % 1000u) < 1000.0 * LIVE("strobe.blink") * TrackDuet::blinks(fader) * LIVE("strobe.lamps"))
        d.burst = 1;
    else
        return;
    d.burstAt = beat;
    if (m_testTrack == false)
        logSignal(QStringLiteral("sig:duet:%1@%2").arg(d.burst == 2 ? QStringLiteral("all") : QStringLiteral("blink")).arg(beat));
}

bool TrackEngine::r740Build(int secStart, qreal fader) const
{
    return m_r734.open && LIVE("strobe.build") >= 0.5 && m_formWild == false
        && double((r728Dice(secStart, 44, 0, int(m_audKick.count()), 0xab1c5ed5u) >> 5) % 1000u) < 1000.0 * LIVE("strobe.rush") * TrackDuet::rushes(fader);
}

bool TrackEngine::r740Climbs(const QString &group) const
{
    // (ROOM, 12-30: a build's one lamp and the run had 3 to 5 % light)
    const R734Duet &d = m_r734;
    return d.climb > 0.0 && group == d.strobes && d.open && d.kind == 2 && d.lit && (d.takes == false || d.rush) && m_startScene == false && m_lastStage == 0
        && r536Owns(group) == false && dropFormOwns(group) == false && m_formWild == false && m_r498RushState == 0;
}

int TrackEngine::r740Place(int index) const
{
    const QVector<int> &depth = m_r734.depth;
    return depth.isEmpty() || depth.first() <= depth.last() ? index : int(depth.count()) - 1 - index;
}

int TrackEngine::r740Lamp() const
{
    const R734Duet &d = m_r734;
    const int n = int(d.depth.count());
    if ((d.oneWay && d.figure == TrackDuet::Walk) == false)
        return TrackDuet::pingpong(d.run, n);
    const int step = TrackDuet::oneWay(d.run, d.first, n);
    return step < 0 ? -1 : r740Place(step);
}

int TrackEngine::r734Pin(int beat, int secEnd) const
{
    // a drop's form that is made for one of them
    if (m_formNow != DF_STORM && dropFormRises() == false && m_formUntil > 0 && beat >= m_formUntil && r733Cut(beat) && secEnd - beat > 16)
        return 0;                        // (it plays out on this very beat: dropFormBeat())
    // from 95 % the strobe lamps have some of every drop: the bars' forms give way where the music turns
    if (m_faderNow >= 0.945 && m_formNow != DF_STORM && m_formNow != DF_HALFTIME && dropFormRises() == false && m_r734.kind == 3 && m_r734.lands == false
        && ((beat - m_r734.from >= 16 && r733Cut(beat)) || m_r734.changed))
        return 0;
    switch (m_formNow)
    {
        case DF_KICK: case DF_RISE: case DF_INVERTED: case DF_INVRISE: case DF_LASER: return 1;
        case DF_STORM: case DF_HALFTIME: return 2;
        default: return 0;
    }
}

void TrackEngine::r734Turn(int duty, int beat, bool land)
{
    R734Duet &d = m_r734;
    d.row = duty == d.duty ? d.row + 1 : 1;
    d.duty = duty;
    d.from = beat;
    d.fresh = true;
    if (m_testTrack == false)
        logSignal(QStringLiteral("sig:duet:%1@%2").arg(land ? QStringLiteral("land%1").arg(d.land - beat) : duty == 2 ? QStringLiteral("strobes") : QStringLiteral("bars")).arg(beat));
}

void TrackEngine::r734Beat(int beat, int beatInBar, int secStart, int secEnd, bool isDrop, bool isBreak, bool isBuild, int dropBar, int beatsToNext,
                           const QString &nextState, qreal fader, bool hold, bool quiet, bool next)
{
    // before the lamps are chosen: whose turn it is
    R734Duet &d = m_r734;
    const int count = int(m_audKick.count());
    if (d.track != m_trackTitle)
    {
        const double strobes = d.done[1], bars = d.done[0];
        const int figure = d.figure;
        d = R734Duet();
        d.track = m_trackTitle;
        d.done[0] = bars;
        d.done[1] = strobes;
        d.last = figure;
    }
    // the kicks, whoever asks for them
    if (beat != d.beat)
    {
        const int kick = r501KickAt(beat, false);
        d.kick = kick != 0;
        if (kick != 0)
        {
            d.wasMs = beat == d.beat + 1 || d.beat < 0 ? d.kickMs : -1;
            d.kickMs = m_clock.elapsed();
            d.run++;
        }
    }
    const bool jumped = d.beat >= 0 && beat != d.beat + 1 && beat != d.beat;
    d.beat = beat;
    d.inBar = beatInBar;                 // TRACK_APP_STROBES_R739
    d.toDrop = isBuild && nextState == QStringLiteral("drop") ? beatsToNext : 0;
    d.burst = 0;
    d.climb = isBuild && nextState == QStringLiteral("drop") && beatsToNext > 0 && secEnd > secStart ? TrackDuet::climbs(double(beat + 1 - secStart) / double(secEnd - secStart)) : 0.0;
    d.fresh = false;
    d.both = true;
    d.open = quiet == false && r734Open(beat, fader);
    const int kind = isBreak ? 0 : isBuild ? 2 : isDrop && dropBar >= 0 ? 3 : 1;
    const bool stays = hold || m_mixing || djLoopOn() || (m_loopPasses > 0 && beat <= m_loopFrom);
    if (d.open == false || kind == 0)
    {
        d.kind = d.open ? kind : -1;     // (his DROP HIT, his lamps: when they are over it begins anew, without a landing)
        d.sec = secStart;
        d.next = -1;
        return;
    }
    const double asks = qBound(0.0, TrackDuet::share(fader) * LIVE("duet.strobes") * (0.45 + 0.55 * TrackFlow::line(fader, 0.35, 0.45)), 1.0);      // (TRACK_APP_STROBES_R738: few of them at 35 %)
    const double target = kind == 3 ? TrackTaste::between(asks, r743Taste("lead", "strobes"), r743Taste("lead", "bars")) : asks;      // TRACK_APP_TASTE_R743
    const int pin = d.pin = kind == 3 ? r734Pin(beat, secEnd) : 0;
    int kicks = 0;                       // of the next sixteen beats: without them the strobe lamps have nothing to play
    for (int b = beat; b < beat + 16; b++)
        kicks += r501KickAt(b, false) != 0 ? 1 : 0;
    // Tobias 12-30: "ikke 50/50, men mere tilfaeldigt": no turn about. Every time it is DRAWN who has the light: how hard the drop is, how far the night is
    // from the share the ENERGY asks for, and never the same one more than three times running (and at a turn it may be the same one again: another figure)
    const auto draws = [&](int salt) {
        if (m_r736.on && fader < LIVE("strobe.runfrom") - 0.005)
            return 1;                    // TRACK_APP_STROBES_R738: a fast kick-chase here is the bars'
        if (target < 0.03 || target > 0.97)
            return target < 0.5 ? 1 : 2;
        if (kicks < 8)
            return 1;
        if (d.row >= 3)
            return d.duty == 2 ? 1 : 2;
        const double all = d.done[0] + d.done[1], has = all > 0.0 ? d.done[1] / all : target;
        const double hard = m_dropStyle == 1 || m_dropStyle == 5 ? 0.17 : -0.09;
        const double sway = all > 64.0 ? qBound(-0.35, 1.8 * (target - has), 0.35) : 0.0;
        const double part = qBound(0.12, target + (kind == 3 ? hard : 0.0) + sway, 0.88);
        return double((r728Dice(beat, salt, int(d.done[1]) & 63, count, 0x428a2f98u) >> 5) % 1000u) < part * 1000.0 ? 2 : 1;
    };
    // TRACK_APP_FLOW_R736: a fast kick-chase keeps its row to its end, and there they change
    const bool turn = m_r736.on == false && beatInBar == 0 && (m_r736.over == beat ? true : m_r733On ? r733Cut(beat) : beat - secStart >= 32 && (beat - secStart) % 32 == 0);
    if (kind == 3)
    {
        const bool comes = d.kind != 3 || (d.sec != secStart && dropBar == 0) || (jumped && beat < d.from && stays == false);
        if (comes)
        {
            const bool goesOn = d.kind == 3 && jumped == false;                 // (a flag inside a drop)
            const bool calm = m_formNow == DF_INVERTED || m_formNow == DF_INVRISE || m_formNow == DF_LASER;
            const int length = secEnd > beat ? secEnd - beat : 64;
            int land = calm || dropBar >= 2 ? 0 : TrackDuet::landing(fader, dropSizeAt(secStart), m_r730h.on || r730hSecond(secStart, fader), length, LIVE("duet.landing"));
            if (goesOn)
                land = qMin(4, land);
            if (land > 0)
                land -= beatInBar;       // (it could not begin on the 1)
            if (land > 0 && m_r733On && r733Next(beat) < beat + land)
                land = r733Next(beat) - beat;                                   // the music turns before that
            d.land = beat + land;
            int duty = draws(12);
            if (pin > 0)
                duty = pin;
            d.lands = land > 0;
            d.changed = false;
            r734Turn(duty, beat, land > 0);
        }
        else if (d.lands && beat >= d.land && hold == false)
        {
            d.lands = false;             // from here one of them (the one drawn as it landed)
            d.row--;
            r734Turn(d.duty, beat, false);
        }
        else if (d.lands == false && stays == false && pin == 0 && turn && beat - d.from >= 8 && (secEnd <= beat || secEnd - beat >= 8 || nextState == QStringLiteral("drop")))
        {
            const int duty = draws(14);
            d.changed = duty != d.duty;  // (the same one again: another figure)
            r734Turn(duty, beat, false);
        }
        else if (m_r736.on == false && d.lands == false && d.duty == 2 && pin == 0 && beatInBar == 0 && stays == false && m_kickGone >= 4 && kicks < 8 && target < 0.97)
        {
            d.changed = false;           // the kick has gone: the bars have the light until it is back
            r734Turn(1, beat, false);
        }
        else if (pin > 0 && pin != d.duty && d.lands == false && beatInBar == 0 && stays == false)
            r734Turn(pin, beat, false);
        if (next && comes == false && d.lands == false)
        {
            d.changed = false;           // NEXT: another look at once
            r734Turn(d.duty == 2 ? 1 : 2, beat, false);
        }
        d.both = d.lands || (d.changed && beat - d.from < TrackDuet::overlap(fader));
        d.next = d.lands ? d.land : -1;
        r740Burst(beat, dropBar, fader, stays);
    }
    else
    {
        d.lands = false;
        d.next = -1;
        const bool comes = d.kind != kind && (kind != 2 || d.duty == 0 || d.kind == 0);
        if (d.duty == 0 || (stays == false && (comes || (kind == 1 && d.sec != secStart) || (kind == 1 && turn && beat - d.from >= 16) || next)))
        {
            d.changed = false;
            r734Turn(draws(15), beat, false);
        }
        if (kind == 2)
        {
            if (m_r728T.mode == 4 || m_r730BarsFor > beat)
                d.duty = 1;              // the roof that sinks is the bars'
            const int gathers = int((r728Dice(secStart, 13, 0, count, 0x71374491u) >> 5) % 2u) * 16 + 16;
            d.both = nextState == QStringLiteral("drop") && beatsToNext > 0 && beatsToNext <= gathers;
        }
        else
            d.both = false;
    }
    d.kind = kind;
    d.sec = secStart;
}

void TrackEngine::r734Cast(QSet<QString> &castSet, const QStringList &eligible, const QString &state, bool hold)
{
    // both of them are on stage in a drop, and one of them is dark
    R734Duet &d = m_r734;
    d.rests.clear();
    d.live = false;
    d.bars = dropFormBars();
    d.strobes = dropFormStrobes();
    // TRACK_APP_STROBES_R738: they breathe in more breaks than those the engine has them in: about six in ten of the others
    if (d.open && d.kind == 0 && state == QStringLiteral("break") && hold == false && LIVE("strobe.breath") > 0.0 && m_faderNow >= TRACK_BREATH_FROM - 1e-9
        && m_r536Active == false && m_r694Own == false         // (a stab break: as it was, to the frame)
        && eligible.contains(d.strobes) && m_groupOff.contains(d.strobes) == false && tasteOut(state, d.strobes) == false
        && double((r728Dice(d.sec, 84, int(m_audLevel.count()), int(m_audKick.count()), 0x80deb1feu) >> 5) % 1000u) < 600.0 * LIVE("strobe.breath"))
        castSet.insert(d.strobes);
    if (d.open == false || d.kind == 0)
        return;
    foreach (const QString &key, castSet)
        if (m_groups.value(key).patternDevice)
            return;                      // the animation laser has the lasers' place: as it was
    const bool early = m_r735.open && TrackEnsemble::early(m_faderNow, m_r735.tune.low) && r738Low() == false;        // TRACK_APP_ENSEMBLE_R735: no strobe lamps yet
    const auto may = [&](const QString &key) {
        return key.isEmpty() == false && eligible.contains(key) && m_groupOff.contains(key) == false && tasteOut(state, key) == false && (early == false || key != d.strobes); };
    // TRACK_APP_ENSEMBLE_R735: a full groove has one of them beside the heads too; under 45 % ENERGY the bars
    const bool groove = d.kind == 1 && m_r735.pair && castSet.contains(d.bars) == false && castSet.contains(d.strobes) == false;      // (one that is there stays)
    if ((d.kind == 3 || groove) && hold == false)
    {
        if (may(d.bars))
            castSet.insert(d.bars);
        if (may(d.strobes) && (groove == false || m_faderNow >= LIVE("strobe.walkfrom") - 1e-9 || may(d.bars) == false) && (d.pin != 1 || (m_formNow != DF_INVERTED && m_formNow != DF_INVRISE && m_formNow != DF_LASER)))
            castSet.insert(d.strobes);
    }
    d.live = early == false && castSet.contains(d.bars) && castSet.contains(d.strobes);
    if (d.live && d.both == false)
        d.rests = d.duty == 2 ? d.bars : d.strobes;
    if (d.kind == 3 && d.countBeat != d.beat && castSet.contains(d.bars) + castSet.contains(d.strobes) > 0 && d.both == false)
    {
        d.countBeat = d.beat;
        for (double &done : d.done)
            done *= 1.0 - 1.0 / 1024.0;
        d.done[d.live ? d.duty - 1 : castSet.contains(d.strobes) ? 1 : 0] += 1.0;
    }
}

bool TrackEngine::r734Runs() const
{
    // the strobe lamps have a kick-chase, and the bars are dark or not there
    return m_r734.figure == TrackDuet::Run && m_r734.takes && m_r734.lit && m_r734.barsLit == false;
}

bool TrackEngine::r734Chased() const
{
    if (LIVE("duet.together") <= 0.0)
        return false;
    const auto plan = m_r728.constFind(m_r734.bars);
    return r734Runs() || (m_r734.open && m_r734.barsLit && plan != m_r728.constEnd() && plan->figure > 0 && plan->prog == false && TrackBars::runs(plan->figure)
                          && plan->figure != TrackBars::Step && m_faderNow >= TRACK_TURNS_FROM);
}

bool TrackEngine::r734Row(const QString &key)
{
    R734Duet &d = m_r734;
    const TrackGroup &g = m_groups.value(key);
    const int n = int(g.parts.count());
    if (d.rowFor != key || d.depth.count() != n)
    {
        // where they hang: how many depths there are, and who is on which
        QVector<QPair<qreal, int> > row;
        for (int i = 0; i < n; i++)
        {
            qreal x = -1.0, y = -1.0;
            if (roomOf(g.fixtures.at(i), &x, &y) == false)
                return false;
            row << qMakePair(y, i);
        }
        std::sort(row.begin(), row.end());
        d.rowFor = key;
        d.depth.fill(0, n);
        d.order.fill(0, n);
        d.metres.fill(0.0, n);
        int step = 0;
        for (int k = 0; k < n; k++)
        {
            if (k > 0 && row.at(k).first - row.at(k - 1).first > 0.03)
                step++;
            d.depth[row.at(k).second] = step;
            d.order[row.at(k).second] = k;
            d.metres[row.at(k).second] = row.at(k).first * TRACK_AIM_LONG;
        }
    }
    return true;
}

void TrackEngine::r734Plan(const QSet<QString> &castSet, const QSet<QString> &darkGroups, int beat, int secStart, qreal fader, bool hold, bool next)
{
    // which figure the strobe lamps have. A new one with every turn of theirs, never the same twice running
    typedef TrackDuet T;
    R734Duet &d = m_r734;
    const QString key = d.strobes;
    const TrackGroup &g = m_groups.value(key);
    const int n = int(g.parts.count());
    d.takes = d.swells = d.rush = d.steps = false;
    d.lit = castSet.contains(key) && darkGroups.contains(key) == false;
    d.barsLit = castSet.contains(d.bars) && darkGroups.contains(d.bars) == false;
    const bool rush = d.kind == 2 && d.lit && d.toDrop > 0 && d.toDrop <= 8 && hold == false && m_r730d.dark == false && r740Build(secStart, fader);
    if (d.open == false || d.kind < 1 || (d.kind == 2 && rush == false) || key.isEmpty() || castSet.contains(key) == false || n < 4 || int(g.fixtures.count()) != n || g.hasDimmer == false
        || (dropFormOwns(key) && m_formNow != DF_HALFTIME && (d.pin == 2 || d.lands)) || r536Owns(key) || m_r730Snake.live || r707Away(key) || m_r498RushState != 0)
        return;
    if (r734Row(key) == false)
        return;
    if (rush)
    {
        // TRACK_APP_STROBES_R739: four lamps a beat, away from the DJ, and then the dark. The row is its own from two bars before: a lamp that is only then
        // switched on comes up too slowly for a sixteenth. Up to the run it is the build's one lamp, to and fro
        d.takes = d.rush = true;
        d.two = false;
        return;
    }
    const bool lands = d.kind == 3 && d.lands && beat - d.from < (fader >= 0.56 && m_dropSize >= 0.40 ? 8 : 4);
    const bool steps = lands && beat > d.from && fader < 0.75 - 1e-9 && landBurstNow() == false;       // (a lamp a kick there: the walk's own way through the room)
    d.steps = steps;
    if (steps == false && d.burst == 0 && d.kind == 3 && d.lands && beat - d.from < (fader >= 0.56 && m_dropSize >= 0.40 ? 8 : 4) && (beat == d.from || r501KickAt(beat, false) != 0 || landBurstNow()))      // (TRACK_APP_STROBES_R738: no lamp stands through a beat without a kick)
        return;                          // the landing's own bar or two (tick(): impactBars), its burst on the 1 (runde 359, R480): not ours to touch
    const int line = d.kind * 100000 + (d.kind == 3 ? d.from : m_r733On ? r733Last(beat) : secStart + (beat - secStart) / 32 * 32);
    int kicks = 0;
    for (int b = beat; b < beat + 16; b++)
        kicks += r501KickAt(b, false) != 0 ? 1 : 0;
    // TRACK_APP_FLOW_R736: the run is there when there is a fast kick-chase, and only then
    // TRACK_APP_STROBES_R740 (Tobias 12-30: "Den skal helst kun goere det paa drop start"): the run is the drop's first four bars, and two bars where a kick
    // comes back inside a section; then the walk and the others have the lamps. It ends on a bar line. The laser bars' own kick-chase goes on as it was
    const int runAge = beat - m_r736.from, runFor = qRound((m_r736.drop ? 16.0 : 8.0) * LIVE("strobe.runlength"));
    const bool runs = m_r736.on && (runAge < runFor || (d.figure == T::Run && runAge < runFor + 4 && (beat - secStart) % 4 != 0)) && (d.figure == T::Run || beat - m_r736.from < (m_r736.drop ? 10 : 2)) && fader >= LIVE("strobe.runfrom") - 0.005 && kicks >= 4 && LIVE("strobe.run") > 0.0
                   && m_formNow != DF_HALFTIME;
    d.runs = m_r736.on && runAge < runFor + 4;                    // (with the bars' own beside it: r734Join())
    const bool walks = r738Low() || (d.kind == 3 && m_formNow == DF_HALFTIME) || steps;           // TRACK_APP_STROBES_R738: the walk and nothing else
    if (runs && d.figure == T::Run)
        d.line = line;
    if ((d.line != line && hold == false && (d.lit || d.figure == T::None)) || next || d.figure == T::None || (hold == false && runs != (d.figure == T::Run)))
    {
        d.line = line;
        if (d.figure != T::None)
            d.last = d.figure;
        QList<QPair<int, int> > deck;
        const auto put = [&](int figure, double weight) { if (weight >= 1.0 && figure != d.last) deck << qMakePair(figure, int(weight)); };
        if (runs)
            deck << qMakePair(int(T::Run), 1);
        else
            deck << qMakePair(int(T::Walk), qMax(1, int((d.last == T::Walk ? 24.0 : 60.0) * LIVE("strobe.one"))));        // (a lamp a kick, to and fro: the one for the middle of a section; it may come twice)
        if (runs == false && walks == false)
            put(T::Pairs, LIVE("strobe.pairs") * (d.kind == 3 ? (fader < 0.60 ? 30.0 : 12.0) : fader < 0.55 - 1e-9 ? 40.0 : 26.0));
        // TRACK_APP_STROBES_R738 (Tobias 12-30: "Den bloede boelge: mere"): the lamps' own, whether the heads have one or not
        if (d.kind == 1 && walks == false && fader >= 0.55 - 1e-9 && fader < 0.995)
            put(T::Wave, LIVE("strobe.wave") * (m_r735.isFull ? 0.5 : 1.0) * T::waves(fader));      // (R739: "op til 95 %")
        if (d.kind == 3 && runs == false && walks == false)
        {
            put(T::Half, LIVE("strobe.half") * (fader >= 0.845 && kicks >= 14 ? 9.0 : 0.0));
            put(T::Pump, LIVE("strobe.pumps") * (fader >= 0.695 && kicks >= 14 && d.both == false ? 14.0 : 0.0));
        }
        for (auto &one : deck)
            one.second = r743Weighs("strobe", T::name(one.first), one.second);         // TRACK_APP_TASTE_R743
        const quint32 dice = r728Dice(line, d.run & 7, m_motionCursor, int(m_audKick.count()), 0xbb67ae85u) >> 4;
        int all = 0;
        for (const auto &one : std::as_const(deck))
            all += one.second;
        int r = all > 0 ? int(dice % quint32(all)) : 0;
        d.figure = T::Walk;
        for (const auto &one : std::as_const(deck))
        {
            d.figure = one.first;
            r -= one.second;
            if (r < 0)
                break;
        }
        const int die = int((dice >> 9) % 100u);
        d.colours = d.figure == T::Run ? (die < 40 ? T::Soft : die < 65 ? T::EveryKick : T::One) : d.figure == T::Pump || d.figure == T::Wave ? T::One : die < 30 ? T::EveryKick : T::One;
        d.turned = ((dice >> 17) & 1u) != 0;
        d.swellDraw = ((dice >> 19) % 100u) < 60;
        const bool was = d.oneWay && d.last == T::Walk;
        d.oneWay = double((r728Dice(line, 45, d.run & 7, int(m_audKick.count()), 0xd807aa98u) >> 5) % 1000u) < 1000.0 * LIVE("strobe.oneway");      // once a look
        if (was == false || d.oneWay == false || d.figure != T::Walk)
            d.first = -1;                // (one way again: it goes on through the room)
        if (m_testTrack == false)
            logSignal(QStringLiteral("sig:duet:figure:%1:%2@%3").arg(d.figure == T::Walk && d.oneWay ? QStringLiteral("oneway") : QString::fromLatin1(TrackDuet::name(d.figure))).arg(d.colours).arg(beat));
    }
    d.steps = d.kind == 3 && d.lands && d.figure == T::Walk && fader < 0.75 - 1e-9;          // (seen as well there: r735Level())
    d.takes = true;
    d.two = false;                       // (r734Colour() says)
}

void TrackEngine::r734Join()
{
    // after the kick wave: where it goes through the strobe lamps too they are its
    R734Duet &d = m_r734;
    if (r730WaveOn(d.strobes))
        d.takes = false;
    if (d.takes == false)
        return;
    // both of them lit, and the bars have a kick-chase: it is one run, past the lamps as fast as down the row. Else the run is not for two
    const int n = int(d.depth.count());
    if (d.rush)
    {
        d.shown = TrackDuet::Run;
        m_r730Wave.lag.insert(d.strobes, QVector<qreal>(n, 0.0));
        return;
    }
    d.shown = d.figure;
    d.comes.resize(n);
    for (int i = 0; i < n; i++)
        d.comes[i] = d.figure == TrackDuet::Wave ? TrackKickWave::lag(d.metres.at(i)) : TRACK_DUET_PACE * d.depth.at(i);
    if (d.barsLit && d.figure != TrackDuet::Breath)
    {
        const TrackGroup &row = m_groups.value(d.bars);
        QVector<double> at;
        for (quint32 fid : row.fixtures)
        {
            const Fixture *fxi = m_doc->fixture(fid);
            for (int r = 0; r < r563UnplacedCount && fxi != nullptr; r++)
                if (fxi->universe() == 0 && r563Unplaced[r].dmx == int(fxi->address()) + 1)
                    at << r563Unplaced[r].y * TRACK_AIM_LONG;
        }
        const bool one = r734Chased() && d.runs && m_faderNow >= LIVE("strobe.runfrom") - 0.005 && at.count() == row.fixtures.count() && at.count() >= 2;
        d.shown = one ? int(TrackDuet::Run) : d.figure == TrackDuet::Run ? int(TrackDuet::Walk) : d.figure;
        for (int i = 0; one && i < n; i++)
            d.comes[i] = TrackBarKick::pace(m_r728.value(d.bars).figure, m_faderNow) * TrackTurns::beside(d.metres.at(i), at.constData(), int(at.count()));
    }
    // TRACK_APP_STROBES_R739: the walk one way begins by the DJ, on a bar's 1 (or with the kick after the landing's own), and anew when something else has had the lamps
    if (d.shown == TrackDuet::Walk && d.oneWay && d.lit)
    {
        if (d.walked != d.beat && d.walked != d.beat - 1)
            d.first = -1;
        if (d.first < 0 && (d.inBar == 0 || d.lands))
            d.first = d.kick ? d.run : d.run + 1;
        d.walked = d.beat;
    }
    {
        m_r730Wave.lag.insert(d.strobes, QVector<qreal>(d.depth.count(), 0.0));      // every lamp on its own part, one kick one hit (r730WaveOn())
    }
}

void TrackEngine::r734Beside()
{
    // after the heads' own: beside a walk the heads swell nearest to the lamp
    R734Duet &d = m_r734;
    d.swells = d.takes && d.rush == false && d.lit && d.swellDraw && LIVE("duet.together") > 0.0 && (d.figure == TrackDuet::Walk || d.figure == TrackDuet::Pairs) && m_r733Turns.mode == TrackTurns::None
          && m_r730Wave.on == false && m_r712Group.isEmpty() == false && m_r729.id != TrackShow::Blink && m_r729.id != TrackShow::Hop && m_r729.id != TrackShow::Ball
          && r730WaveOn(m_r712Group) == false && m_faderNow >= 0.50;
}

double TrackEngine::r734Lamp(int index, qreal pump) const
{
    const R734Duet &d = m_r734;
    const int n = int(d.depth.count());
    if (index < 0 || index >= n)
        return pump;
    if (d.rush && d.toDrop > 3)
        return TrackDuet::pingpong(d.beat, n) == index ? qMin(1.0, qMax(double(pump) * d.keeps, d.climb)) : 0.0;
    if (d.rush)
        return m_beatMs <= 0.0 ? 0.0 : TrackDuet::rush(double(m_clock.elapsed() - m_beatStartMs) / m_beatMs + 3 - d.toDrop, r740Place(index), n);
    if (d.figure == TrackDuet::Breath)
        return r738Lamp(index);          // TRACK_APP_STROBES_R738
    if (r740BurstNow())
    {
        // the music's sixteenths, and the lamp alone blinks twice whatever they are
        const double at = m_beatMs <= 0.0 ? 1.0 : double(m_clock.elapsed() - m_beatStartMs) / m_beatMs * 2.0;
        const double twice = d.burst == 1 && at >= 0.0 && at < 2.0 && at - std::floor(at) < 0.20 ? 1.0 : 0.0;
        return d.burst == 2 ? pump : qMax(0, r740Lamp()) == index ? qMax(pump, twice) : 0.0;
    }
    if (m_landSixteenths && blink16Now())            // the landing's sixteenths: one lamp of the row has them
        return TrackDuet::pingpong(d.run, n) == index ? pump : 0.0;
    if (landBurstNow())
        return d.shown == TrackDuet::Pump || TrackDuet::pingpong(d.run, n) == index ? pump : 0.0;
    if (m_beatMs <= 0.0 || d.kickMs < 0)
        return 0.0;
    const double t = double(m_clock.elapsed() - d.kickMs) / m_beatMs, gap = d.wasMs < 0 ? 99.0 : double(d.kickMs - d.wasMs) / m_beatMs;
    if (d.shown == TrackDuet::Walk && d.oneWay)
        return r740Lamp() == index ? TrackDuet::fall(t, 0.22, 0.17) : 0.0;
    const double light = TrackDuet::lamp(d.shown, index, n, d.comes.value(index), d.order.at(index), d.run, t, gap);
    if (d.shown == TrackDuet::Pump)
        return r730Pump(d.strobes, light);           // TRACK_APP_PUMPOFF_R744: all six on the kick are a pump: LIVE's PUMP (and LIVE TUNING's pump.lamps) have it
    return d.two && d.colours == TrackDuet::Soft && d.shown == TrackDuet::Run ? qMax(TRACK_DUET_SOFT, light) : light;
}

double TrackEngine::r734Head(int index) const
{
    const R734Duet &d = m_r734;
    const TrackGroup &g = m_groups.value(m_r712Group);
    const int n = int(d.depth.count());
    qreal x = -1.0, y = -1.0;
    if (d.swells == false || index < 0 || index >= int(g.fixtures.count()) || (hangsOf(g.fixtures.at(index), &x, &y) == false && roomOf(g.fixtures.at(index), &x, &y) == false))
        return 1.0;
    double most = TRACK_DUET_NEAR;
    for (int i = 0; i < n; i++)
        if (d.figure == TrackDuet::Walk ? r740Lamp() == i : d.order.at(i) / 2 == d.run % qMax(1, (n + 1) / 2))
            most = qMax(most, TrackDuet::beside(y * TRACK_AIM_LONG - d.metres.at(i)));
    return most;
}

quint32 TrackEngine::r734Colour(const QString &key, const QString &colour, quint32 splitScene)
{
    // two colours that are the look's own two: one a kick, or the run over the weak light in the other one
    R734Duet &d = m_r734;
    d.two = false;
    if (key != d.strobes || d.takes == false || d.rush || d.colours == TrackDuet::One || splitScene != Function::invalidId() || m_doc == nullptr || m_override.isEmpty() == false
        || m_overrideSet.isEmpty() == false || layerGroup(key) || autoFadeGroup(key) || m_mixGlide || m_mixing)
        return splitScene;
    const QString white = QStringLiteral("white");
    QString other = colour != m_colour ? m_colour : m_r730Other.isEmpty() == false ? m_r730Other : r730LikedPartner(m_colour, key);
    if (other.isEmpty() || other == colour || other == white || colour == white || engineBannedColour(other) || colourForGroup(key, other) != other
        || engineColoursPair(colour, other) == false)
        return splitScene;
    const QString a = d.turned ? other : colour, b = d.turned ? colour : other;
    const TrackGroup &g = m_groups.value(key);
    const int n = int(g.fixtures.count());
    const QString id = a + QLatin1Char('>') + b, name = QStringLiteral("TRACK R734: %1 two colours").arg(key);
    Scene *scene = qobject_cast<Scene *>(m_doc->function(d.scene));
    if (scene == nullptr || scene->name() != name || d.wears != id || d.now.count() != n)
    {
        QVector<QList<SceneValue> > codes[2];
        for (int c = 0; c < 2; c++)
        {
            const Scene *src = qobject_cast<Scene *>(m_doc->function(colourFunction(key, c == 0 ? a : b)));
            codes[c].resize(n);
            for (int i = 0; i < n && src != nullptr; i++)
            {
                const Fixture *fxi = m_doc->fixture(g.fixtures.at(i));
                const quint32 dim = fxi != nullptr ? dimmerChannel(m_doc->fixture(g.fixtures.at(i))) : QLCChannel::invalid();
                foreach (const SceneValue &sv, src->values())
                    if (sv.fxi == g.fixtures.at(i) && sv.channel != dim)
                        codes[c][i] << sv;
                if (codes[c].at(i).isEmpty())
                    return splitScene;
            }
            if (src == nullptr)
                return splitScene;
        }
        if (scene == nullptr || scene->name() != name)
        {
            scene = nullptr;
            foreach (Function *func, m_doc->functions())
                if (func != nullptr && func->type() == Function::SceneType && func->name() == name)
                    scene = qobject_cast<Scene *>(func);         // (one a night before left in the show)
            if (scene == nullptr)
            {
                scene = new Scene(m_doc);
                scene->setName(name);
                scene->setVisible(false);
                if (m_doc->addFunction(scene) == false)
                {
                    delete scene;
                    return splitScene;
                }
            }
        }
        d.codes[0] = codes[0];
        d.codes[1] = codes[1];
        d.scene = scene->id();
        d.wears = id;
        d.now.fill(-1, n);
    }
    d.two = true;
    r734Eyes();
    return d.scene;
}

void TrackEngine::r734Eyes()
{
    // on every frame: which of the two each lamp has. It changes where the lamp is as good as dark
    R734Duet &d = m_r734;
    if (d.two == false || d.takes == false || m_doc == nullptr || m_beatMs <= 0.0)
        return;
    Scene *scene = qobject_cast<Scene *>(m_doc->function(d.scene));
    const int n = int(d.now.count());
    if (scene == nullptr || n != int(d.depth.count()))
        return;
    const double t = d.kickMs < 0 ? 99.0 : double(m_clock.elapsed() - d.kickMs) / m_beatMs;
    for (int i = 0; i < n; i++)
    {
        const double at = d.shown == TrackDuet::Run ? t - d.comes.value(i) : t;
        int has = 0;
        if (d.colours == TrackDuet::Soft)
            has = at >= -0.03 && at < 0.40 ? 0 : 1;              // the run is on it; else the light that stands
        else
            has = (at >= -0.03 ? d.run : d.run - 1) & 1;
        if (d.now.at(i) == has)
            continue;
        d.now[i] = has;
        foreach (const SceneValue &sv, d.codes[has].at(i))
            scene->setValue(sv, false, false);
    }
}

#endif // TRACKDUETENGINE_H
