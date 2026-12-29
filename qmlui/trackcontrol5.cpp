/*
  Q Light Controller Plus
  trackcontrol5.cpp

  TRACK_APP_MIDNIGHT_R717 (Tobias 12-26: "sæt midnight og on top på listen"): MIDNIGHT, a tap on ten. The room IS the count: ten
  lights, everything else dark, one goes out every second, from the back wall in to the DJ; the last half second is black, and
  at nought it goes off in gold, out from the DJ, and sinks for eight seconds. It goes by the clock on the wall and by nothing
  else: the DJ cuts the music, another track is loaded, there is no track at all - the count goes on (countStays()). Only his
  own hand ends it: the key again, its chip, SHOW OFF, LAST TRACK, ENERGY 0.
  TRACK_APP_NEWYEAR_R730 (Tobias 12-28): on New Year's night the town hall rings after it, twelve strokes. From the bang on the key is
  a bell: it shows how many he has rung, and each tap is one gold swell of the whole room, up in a third of a second and down over
  the next ones, so that they melt into each other. Nobody rings for ten seconds, he plays something else, another track begins:
  the room is the engine's - and the first tracks of the year are gold (trackgold.h, at the end of this file).
  Held instead of tapped it waits for the next drop and counts the last four beats into it (CountArmed, CountDrop).

    countCompose   compose(), over everything else of his but his pads and throws: the ten, the bang, the gold that sinks
    countAims      turns(): the heads look straight down while they are lights in the count, and are up when it goes off
    countStays     stop(): "track", "idle", no show of a track: the rest of CONTROL is over, the count is not

  TRACK_APP_ONTOP_R717: ON TOP, a switch. Off, the rest of the room steps back while he plays, as ever. On, it plays on at full
  as the engine has it, and only the lamps he plays are his. compose() works out his light as it always did and notes what the
  room is without him (topRooms()); topMine() then gives every lamp that is not his back to the room. What IS darkness stays
  dark: DARK TO THE 1, WIND UP, the breath before a bang, MIDNIGHT.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

#include "trackcontrol.h"
#include "trackengine.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "trackgold.h"                   // TRACK_APP_NEWYEAR_R730
#if __has_include("trackaim.h")
#include "trackaim.h"
#define CONTROL_AIMS5 1
#else
#define CONTROL_AIMS5 0
#endif

/* ---- MIDNIGHT: what can be turned ---- */
#define MIDNIGHT_HOLD       600          // ms: held so long it is TO THE DROP, not the ten seconds
#define MIDNIGHT_TWICE      500          // ms: touched again so soon, it is the same tap
#define MIDNIGHT_AIR        200          // ms: a phone says "still held" 0.6 s after the touch by its own clock: ours may have it a little earlier
#define MIDNIGHT_FRAME      120          // ms: two frames further apart than this: the program stood still, not his finger
#define MIDNIGHT_LEAD       35           // ms: from here to the lamps (our frame, the timer's tick): the light is drawn so much ahead, and falls ON the second
#define MIDNIGHT_RISE       0.45         // seconds the ten come up in
#define MIDNIGHT_STANDS     0.42         // the light of one of the ten ...
#define MIDNIGHT_LAST       0.72         // ... of the last three ...
#define MIDNIGHT_FLASH      7.0          // ... and how quick the flash it goes out with falls (1 / s)
#define MIDNIGHT_FLASH_LONG 0.40         // seconds of it
#define MIDNIGHT_BLACK      9.5          // black from here to the bang
#define MIDNIGHT_BANG_RUNS  0.25         // seconds the bang takes from the DJ to the back wall
#define MIDNIGHT_GOLD       8.0          // seconds the gold sparkles and sinks
#define MIDNIGHT_GLOW       0.30         // the heads after it, when no deck plays
#define MIDNIGHT_BARS       1.6          // seconds the bars are lit in the bang
#define MIDNIGHT_SPARK      0.16         // seconds from one sparkling strobe lamp to the next ...
#define MIDNIGHT_SPARK_FALL 9.0          // ... and how quick each falls
#define MIDNIGHT_UP         84.0         // the heads at the bang, degrees off straight down: over the heads of the guests
#define MIDNIGHT_POOL       150.0        // the heads' zoom while they count (0 sharp .. 255 wide)
#define MIDNIGHT_GOLD_HUE   "#~ff8a1c"   // red, green, blue as they go out on the DMX (a lamp's green and blue look much stronger than a screen's): gold ...
#define MIDNIGHT_PALE_HUE   "#~ffb450"   // ... and the paler gold of a flash. White stays off: on the strobe lamps it is far too bright

/* ---- the town hall's bells (TRACK_APP_NEWYEAR_R730) ---- */
#define BELL_MOST           12
#define BELL_RISE           0.35         // seconds a swell comes up in ...
#define BELL_FALL           2.2          // ... and falls with (to a third in 2.4 s): the next stroke comes in the middle of it
#define BELL_RUNS           0.20         // seconds it takes from the DJ to the back wall
#define BELL_PEAK           0.95
#define BELL_FLOOR          0.10         // the heads between two strokes: never quite dark
#define BELL_WAITS          10000        // ms without a stroke: they are over ...
#define BELL_AFTER          6000         // ... after the twelfth: it has rung out
#define BELL_KEY            120000       // ms from the bang on that the key is a bell ...
#define BELL_KEY_MORE       20000        // ... and at least so long after a stroke: never the count again while the town hall rings

/* ---- ON TOP ---- */
#define WHITE_HOLD          400          // TRACK_APP_WHITE_R718: ms: held so long, WHITE is off again when he lets go
#define WHITE_PAGE_MS       3000         // "still held" (CONTROL_HAND_MS): nobody has said so for this long, the finger is gone ...
#define WHITE_PHONE_MS      1000         // ... and a phone's (its own door has noticed after 600 ms)
#define ONTOP_BEATS         0.5          // from one to the other
#define ONTOP_KEEPS         1.05         // beats a lamp that a play of page 3 has lit stays his: out between two hits, never the engine's light under them
#define ONTOP_WARM          "#ffb86e"    // CONTROL_WARM: when the look has no second colour

/* =====================================================================
 *  MIDNIGHT: his finger
 * ===================================================================== */

bool TrackControl::countReady() const
{
    // the show is on. A deck, a track, a beat: none of them is asked for
    return e->m_showOnNow && unlocked();
}

void TrackControl::countTell()
{
    gameWatch();                             // TRACK_APP_GAMES_R733: while only its code is up there may be no frame either
    // five times a second (closingTick()): with no deck no beat says that the key can be played, or not any more
    if (tracked() || e->m_showOnNow == false || e->m_fullAuto == false)
        m_trackedMs = e->m_clock.elapsed();      // TRACK_APP_CONTROLSTART_R719
    if (e->m_docTimer.isActive())
        return;                                  // TRACK_APP_CONTROLSTART_R719: an edit that settles in a moment: the keys do not blink for it
    if (countReady() != m_countTold || bells() != m_bells.told || why() != m_whyTold)       // (R719: nor why the others can not)
        tell(false);
}

bool TrackControl::countStays(const QString &why) const
{
    // the deck stands, another track, no track: what of CONTROL needs a beat is over, the count needs none
    return counts() && countReady() && (why == QLatin1String("track") || why == QLatin1String("idle") || why == QLatin1String("show"));
}

void TrackControl::midnight(int phase)
{
    const qint64 now = e->m_clock.elapsed();
    if (phase == 0 && bells())
    {
        countBell(m_hand);                       // TRACK_APP_NEWYEAR_R730: (a bell is a tap: how long he holds it is nothing)
        return;
    }
    if (phase == 0)
    {
        fingers().insert(FingerMidnight, now);
        if (counts() && now - m_late - m_count.start < MIDNIGHT_TWICE)
            return;                              // (a finger that trembles at midnight, or two of them: it is the one tap)
        if (m_count.state != CountOff)
            countOff(QStringLiteral("tap"));     // the same key again: over, and the room is back at once
        else
            countBegin(m_hand, m_late, true);
        return;
    }
    if (phase == 1)
    {
        if (fingers().contains(FingerMidnight))
            fingers().insert(FingerMidnight, now);
        // a phone's lift may be stuck behind it in the air: only its own "still held", so long after the touch, says that it is a hold
        if (m_count.state == CountRuns && m_count.down && m_count.hand == HandPhone && m_hand == HandPhone && now - m_late - m_count.start >= MIDNIGHT_HOLD - MIDNIGHT_AIR)
            countArm();
        return;
    }
    fingers().remove(FingerMidnight);
    if (m_count.state != CountRuns || m_count.down == false || m_count.hand != m_hand)
        return;
    // (3, taken away by the system: the tap has been made, and nothing but his own hand ends the count)
    if (m_hand == HandPhone && now - m_late - m_count.start >= MIDNIGHT_HOLD)
        countArm();                          // (the page's: countFrame() has armed it already, or it was a tap)
    else
    {
        m_count.down = false;
        countTakes();
        frame();
        tell(false);
    }
}

void TrackControl::midnightTap()
{
    if (bells())
    {
        countBell(HandButton);                   // TRACK_APP_NEWYEAR_R730
        return;
    }
    if (counts() && e->m_clock.elapsed() - m_count.start < MIDNIGHT_TWICE)
        return;                                  // (a button that bounces)
    if (m_count.state != CountOff)
        countOff(QStringLiteral("tap"));
    else
        countBegin(HandButton, 0, false);
}

void TrackControl::midnightIn()
{
    // the count to the drop on a button of its own
    if (m_count.state == CountArmed || m_count.state == CountDrop)
        countOff(QStringLiteral("tap"));
    else if (counts() == false && ready() && stalled(e->m_clock.elapsed()) == false && countToDrop() > 0)
        countArm();
}

void TrackControl::countBegin(int hand, int late, bool held)
{
    if (countReady() == false)
        return;
    wake();
    if (m_awake == false)
        return;
    m_count.state = CountRuns;
    m_count.start = e->m_clock.elapsed() - late;             // second ten is his finger on the glass, not the message that told us
    m_count.down = held;
    m_count.seen0 = -1;
    m_count.held = 0;
    m_count.hand = hand;
    m_count.late = late;
    m_count.dark = -1;
    countLamps();
    if (held == false)
        countTakes();
    frame();
    log(QStringLiteral("midnight"));
    tell(true);
    tell(false);
}

/* ---- TRACK_APP_NEWYEAR_R730: the town hall's bells ---- */

bool TrackControl::bells() const
{
    // from the bang until nobody rings any more. (TO THE DROP is another thing: its key is its own)
    return m_bells.till > e->m_clock.elapsed() && countReady()
        && (m_count.state == CountOff || m_count.state == CountBang || m_count.state == CountGlow || m_count.state == CountBells);
}

bool TrackControl::bellOver(qint64 now) const
{
    return now - m_bells.at >= (m_bells.n >= BELL_MOST ? BELL_AFTER : BELL_WAITS);
}

void TrackControl::countBell(int hand)
{
    const qint64 now = e->m_clock.elapsed();
    if (m_bells.at >= 0 && now - m_bells.at < MIDNIGHT_TWICE)
        return;                                  // (a finger that trembles, two of them, a line that comes twice)
    if (m_count.state != CountBells)
    {
        // the first of them: out of the bang's gold, or over the room the engine has again
        const bool engines = m_count.state == CountOff;
        wake();
        if (m_awake == false)
            return;
        if (engines || m_count.group.count() != m_lamps.count())
            countLamps();
        countTakes();
        m_bells.late = engines;
        m_bells.since = now;
        m_bells.was = -1;
        m_bells.from = m_bells.wasFrom = 0.0;
        m_bells.quiet = ready() == false || stalled(now);
        m_bells.beats = 0;
        m_bells.title = e->m_trackTitle;
        m_count.state = CountBells;
        m_count.down = false;
        m_count.hand = hand;
        m_count.dark = -1;
    }
    else
    {
        // up from where the last one is by now
        const qreal here = bellAt(now, 0.0);
        m_bells.was = m_bells.at;
        m_bells.wasFrom = m_bells.from;
        m_bells.from = here;
    }
    m_bells.at = now;
    m_bells.glowMs = -1;
    m_bells.n = qMin(BELL_MOST, m_bells.n + 1);          // (he has counted one too many: it rings all the same)
    m_bells.till = m_bells.n >= BELL_MOST ? now + BELL_KEY_MORE : qMax(m_bells.till, now + BELL_KEY_MORE);
    frame();
    log(QStringLiteral("midnight-bell:%1").arg(m_bells.n));
    tell(true);
    tell(false);
}

qreal TrackControl::bellAt(qint64 now, qreal away) const
{
    // one stroke is a swell from the light that is there: quick up, slowly down
    const auto swell = [](qreal from, qreal x) {
        const qreal u = qBound(0.0, x / BELL_RISE, 1.0);
        return x < BELL_RISE ? from + (BELL_PEAK - from) * u * u * (3.0 - 2.0 * u) : BELL_PEAK * std::exp(-(x - BELL_RISE) / BELL_FALL);
    };
    if (m_bells.at < 0)
        return 0.0;
    const qreal x = qreal(now - m_bells.at) / 1000.0 - BELL_RUNS * away;
    if (x >= 0.0)
        return swell(m_bells.from, x);
    // (it has not reached this lamp yet: there the one before it still falls)
    return m_bells.was < 0 ? 0.0 : swell(m_bells.wasFrom, qMax(0.0, x + qreal(m_bells.at - m_bells.was) / 1000.0));
}

void TrackControl::countArm()
{
    // held: TO THE DROP. Is no drop known ahead, holding it means nothing more than the tap did, and the ten seconds go on: a
    // finger that is a little slow at midnight must not lose them
    m_count.down = false;
    const bool ran = m_count.state == CountRuns;
    if (ready() == false || stalled(e->m_clock.elapsed()) || countToDrop() <= 0)
    {
        if (ran)
            countTakes();
        frame();
        tell(false);
        return;
    }
    m_count.state = CountArmed;
    m_count.left = countToDrop();
    if (m_count.group.count() != m_lamps.count())
        countLamps();
    log(QStringLiteral("midnight-to-the-drop:%1").arg(m_count.left));
    frame();                                     // the room is back at once: nothing has landed
    tell(true);
    tell(false);
}

void TrackControl::countOff(const QString &why)
{
    if (m_count.state == CountOff)
        return;
    const bool lit = counts();
    if (why == QLatin1String("chip"))
        m_bells.till = -1;                       // TRACK_APP_NEWYEAR_R730: he has put it away: the key is MIDNIGHT again
    m_count.state = CountOff;
    m_count.down = false;
    m_count.left = 0;
    if (lit && m_barsMine.isEmpty() == false && bars3() == false && m_roof.on == false && m_lift.on == false)
        m_count.dark = e->m_clock.elapsed() + 700;           // (the bars' mirrors go back to the engine: in the dark, mirrors2())
    log(QStringLiteral("midnight-end:") + why);
    frame();
    tell(true);
    tell(false);
}

void TrackControl::countTakes()
{
    // the room is the count's: what he had running is over, at once and unseen. (FLIP and a poured colour are the engine's look)
    m_hits.clear();
    m_held.clear();
    m_waves.clear();
    m_heard.clear();
    m_cand.clear();
    m_loop.clear();
    m_loopKinds.clear();
    m_restKinds.clear();
    m_candL = m_loopL = 0;
    m_dark.on = m_dark.held = m_land.on = m_wind.on = m_wind.held = m_touch.on = m_touch.down = m_ghost.on = false;
    m_backBeat = m_backOne = m_backAt = -1.0;
    if (m_ball.on)
        ballOff(true);
    m_crowd = Stand();
    m_roof = Stand();
    m_spot.on = false;
    m_lift.on = m_lift.down = m_lift.drop = false;
    m_section2 = false;
    lineEnd();
    pullOff();
    stop3();
    m_lift.sides.clear();                        // (countAims() picks the pans anew, from where the heads stand)
}

/* =====================================================================
 *  ... the ten, and the clock
 * ===================================================================== */

void TrackControl::countLamps()
{
    // ten lights by their place, from the back wall to the DJ: about as many lamps in each. The Minis are small: they are in the
    // DJ's, beside others. The animation laser rests: its colours are its pictures', and it is never lit together with the bars
    countGold();
    const int n = int(m_lamps.count());
    m_count.group = QVector<int>(n, -1);
    m_count.away = QVector<qreal>(n, 0.0);
    m_count.empty = QVector<bool>(10, true);
    m_count.seen.clear();
    QVector<QPair<qreal, int> > all;
    qreal most = 0.01;
    for (int i = 0; i < n; i++)
    {
        const Lamp &p = m_lamps.at(i);
        if (p.kind == Laser || lampOn(p) == false || (p.kind == Bars && m_gold.value(p.dmx, 0) == 0))
            continue;
        const qreal d = p.kind == Bars ? p.y : reach(p.rowX, p.kind == Minis ? 0.04 : p.rowY, 0.5, 0.0);        // (a bar's beams go right across)
        m_count.away[i] = d;
        most = qMax(most, d);
        if (p.kind == Minis)
            m_count.group[i] = 9;
        else
            all.append(qMakePair(d, i));
    }
    std::stable_sort(all.begin(), all.end(), [](const QPair<qreal, int> &a, const QPair<qreal, int> &b) { return a.first < b.first; });
    for (int k = 0; k < all.count(); k++)
        m_count.group[all.at(k).second] = 9 - qMin(9, k * 10 / qMax(1, int(all.count())));
    for (int i = 0; i < n; i++)
    {
        m_count.away[i] /= most;
        if (m_count.group.at(i) >= 0)
            m_count.empty[m_count.group.at(i)] = false;
    }
}

void TrackControl::countGold()
{
    // what a laser bar calls yellow. The engine never paints a room yellow, so its own table does not know the colour: his show
    // does ("Laseryellow"). A show without it: red, or the bars stay out - never the room's blue in the middle of the gold
    if (m_goldKey == m_lampKey)
        return;
    m_goldKey = m_lampKey;
    m_gold.clear();
    QList<QPair<const Lamp *, QSet<quint32> > > bars;
    for (const Lamp &p : std::as_const(m_lamps))
    {
        const Fixture *fxi = p.kind == Bars ? e->m_doc->fixture(p.fixture) : nullptr;
        QSet<quint32> colours;
        for (quint32 ch = 0; fxi != nullptr && ch < fxi->channels(); ch++)
        {
            const QLCChannel *qch = fxi->channel(ch);
            if (qch != nullptr && (qch->preset() == QLCChannel::ColorRGBMixer || qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive)))
                colours.insert(ch);
        }
        if (colours.isEmpty() == false)
            bars.append(qMakePair(&p, colours));
    }
    const QList<Function *> all = bars.isEmpty() ? QList<Function *>() : e->m_doc->functions();
    for (const Function *f : all)
    {
        const Scene *scene = f != nullptr && f->name().contains(QLatin1String("yellow"), Qt::CaseInsensitive) ? qobject_cast<const Scene *>(f) : nullptr;
        const QList<SceneValue> values = scene != nullptr ? scene->values() : QList<SceneValue>();
        for (const SceneValue &sv : values)
            for (const QPair<const Lamp *, QSet<quint32> > &b : std::as_const(bars))
                if (sv.value > 0 && sv.fxi == b.first->fixture && b.second.contains(sv.channel) && m_gold.contains(b.first->dmx) == false)
                    m_gold.insert(b.first->dmx, int(sv.value));
    }
    for (const QPair<const Lamp *, QSet<quint32> > &b : std::as_const(bars))
        if (m_gold.contains(b.first->dmx) == false && e->colourFunction(b.first->group, QStringLiteral("red")) != Function::invalidId())
            m_gold.insert(b.first->dmx, barCode(*b.first, QStringLiteral("red")));
}

int TrackControl::countToDrop() const
{
    // beats from the beat that plays to the next drop: the section's own reckoning when it is the next one, else the flag ahead
    if (m_next == QLatin1String("drop") && m_toNext > 0)
        return m_toNext;
    return e->m_nextDropBeat > m_beat && m_beat >= 0 ? e->m_nextDropBeat - m_beat : 0;
}

void TrackControl::countTop(bool turned)
{
    // before the beat is drawn: is the drop here, or did something else come?
    if (m_count.state != CountArmed && m_count.state != CountDrop)
        return;
    const bool drop = m_state == QLatin1String("drop");
    if (turned && (drop || e->sectionHis().isEmpty() == false))
    {
        // the drop: the engine lands it. (By his own hand on a section: the count was for another one)
        const bool came = drop && m_count.state == CountDrop;
        m_count.state = CountOff;
        m_logs << (came ? QStringLiteral("midnight-drop") : QStringLiteral("midnight-end:section"));
        return;
    }
    m_count.left = countToDrop();
    if (m_count.left <= 0)
    {
        m_count.state = CountOff;                // no drop is coming any more
        m_logs << QStringLiteral("midnight-end:no-drop");
    }
    else if (m_count.state == CountDrop && m_count.left > 4)
        m_count.state = CountArmed;              // the DJ's loop, a jump back: it waits again
}

void TrackControl::countBeat(int beatInBar)
{
    // the beat is drawn
    if (m_count.state == CountArmed && m_count.left <= 4)
    {
        wake();
        if (m_awake)
        {
            m_count.state = CountDrop;
            if (m_count.group.count() != m_lamps.count())
                countLamps();
        }
    }
    if (m_count.state == CountArmed || m_count.state == CountDrop)
        tell(true);
    // a deck plays: the engine has the room again on the 1 after the gold, or after the glow that waited for it
    // (TRACK_APP_NEWYEAR_R730: so it has after the bells, and at once when another track begins under them, or the music comes back)
    if (m_count.state == CountBells)
    {
        m_bells.beats++;
        const bool other = e->m_trackTitle != m_bells.title || (m_bells.quiet && m_bells.beats > 4);
        if (beatInBar == 0 && ready() && (other || bellOver(e->m_clock.elapsed())))
            countOff(other ? QStringLiteral("track") : QStringLiteral("1"));
        return;
    }
    const bool over = m_count.state == CountGlow || (m_count.state == CountBang && e->m_clock.elapsed() - m_count.start >= qint64(1000.0 * (10.0 + MIDNIGHT_GOLD)));
    if (over && beatInBar == 0 && ready())
        countOff(QStringLiteral("1"));
}

void TrackControl::countFrame(qint64 now)
{
    if (counts() == false)
        return;
    if (m_count.group.count() != m_lamps.count())
        countLamps();                            // (another rig)
    if (m_count.down && m_count.hand != HandPhone)
    {
        // (the lift of a tap waits behind a program that stood still, and this frame may come before it: such a gap is no hold)
        m_count.held += m_count.seen0 < 0 ? 0 : int(qMin(qint64(MIDNIGHT_FRAME), now - m_count.seen0));
        m_count.seen0 = now;
        if (now - m_count.start >= MIDNIGHT_HOLD && m_count.held >= MIDNIGHT_HOLD - MIDNIGHT_FRAME)
            countArm();
    }
    if (m_count.down && holding(FingerMidnight) == false)
    {
        m_count.down = false;                    // the phone is gone: the tap stands
        countTakes();
    }
    const qreal t = qreal(now - m_count.start + MIDNIGHT_LEAD) / 1000.0;
    if (m_count.state == CountRuns && t >= 10.0)
    {
        m_count.state = CountBang;
        emit e->controlBurst(QStringLiteral("MIDNIGHT"), 0.5, 0.0, 700);
        log(QStringLiteral("midnight-bang"));
        // TRACK_APP_NEWYEAR_R730
        m_bells.n = 0;
        m_bells.at = m_bells.was = m_bells.glowMs = -1;
        m_bells.till = trackBellNight(QDateTime::currentDateTime()) ? now + BELL_KEY : -1;
        e->r730Bang();
        tell(false);
    }
    if (m_count.state == CountBang && t >= 10.0 + MIDNIGHT_GOLD)
    {
        if (e->m_blackout)
            countOff(QStringLiteral("black"));   // it was lit over the black, and it is black again
        else if (ready() == false || stalled(now))
        {
            m_count.state = CountGlow;           // no deck plays: the room stands in a warm glow
            log(QStringLiteral("midnight-glow"));
            tell(false);
        }
    }
    if (m_count.state == CountBells)
    {
        // TRACK_APP_NEWYEAR_R730: he plays something else; or nobody has rung for a while, and no deck has a 1 to go on
        if (resting() || stood() || m_line.on || (m_hands.isNull() == false && runs3()))
            countOff(QStringLiteral("played"));
        else if (bellOver(now) && e->m_blackout)
            countOff(QStringLiteral("black"));
        else if (bellOver(now) && (ready() == false || stalled(now)))
        {
            m_count.state = CountGlow;
            m_bells.glowMs = now;
            log(QStringLiteral("midnight-glow"));
            tell(false);
        }
    }
    if (m_count.state == CountGlow && (e->m_blackout || resting() || stood() || m_line.on || (m_hands.isNull() == false && runs3())))
        countOff(QStringLiteral("played"));      // he plays something else
}

QVariantMap TrackControl::count() const
{
    QVariantMap m;
    const qint64 now = e->m_clock.elapsed();
    if (bells())
    {
        // TRACK_APP_NEWYEAR_R730: how many he has rung
        m.insert(QStringLiteral("state"), QStringLiteral("bell"));
        m.insert(QStringLiteral("left"), m_bells.n);
        m.insert(QStringLiteral("frac"), m_count.state == CountBells ? bellAt(now, 0.0) : 0.0);
        return m;
    }
    if (m_count.state == CountOff)
        return m;
    static const char *const states[] = { "", "count", "bang", "glow", "armed", "drop", "bell" };
    const qreal t = qMax(0.0, qreal(now - m_count.start) / 1000.0);
    int left = 0;
    qreal frac = 0.0;
    if (m_count.state == CountRuns)
    {
        left = qBound(1, 10 - int(t), 10);
        frac = qBound(0.0, t - (10 - left), 1.0);
    }
    else if (m_count.state == CountBang)
        frac = qBound(0.0, (t - 10.0) / MIDNIGHT_GOLD, 1.0);
    else if (m_count.state == CountArmed)
    {
        left = m_count.left;
        frac = within(now);
    }
    else if (m_count.state == CountDrop)
    {
        left = qBound(1, m_count.left, 4);
        frac = within(now);
    }
    m.insert(QStringLiteral("state"), QLatin1String(states[m_count.state]));
    m.insert(QStringLiteral("left"), left);
    m.insert(QStringLiteral("frac"), frac);
    return m;
}

/* =====================================================================
 *  ... its light
 * ===================================================================== */

bool TrackControl::countBars() const
{
    // the bars' mirrors at home while they are lights in the count, and until the bang's light on them is out
    return (m_count.state == CountRuns && m_count.down == false) || m_count.state == CountBells          // (TRACK_APP_NEWYEAR_R730)
        || (m_count.state == CountBang && e->m_clock.elapsed() - m_count.start < qint64(1000.0 * (10.0 + MIDNIGHT_BARS + 0.2)));
}

void TrackControl::countAims(QSet<int> *chosen)
{
#if CONTROL_AIMS5
    if (counts() == false || m_count.down)
        return;
    const qreal t = qreal(e->m_clock.elapsed() - m_count.start + MIDNIGHT_LEAD) / 1000.0;
    for (int i = 0; i < m_turns.count(); i++)
    {
        Turn &turn = m_turns[i];
        const TrackAimHead *h = trackAimHead(turn.dmx);
        int group = -1;
        for (int k = 0; k < m_lamps.count() && k < m_count.group.count(); k++)
            if (m_lamps.at(k).fixture == turn.fixture && lampOn(m_lamps.at(k)) && full(m_lamps.at(k).group) == false)
                group = m_count.group.at(k);
        if (h == nullptr || group < 0 || e->r493DiscoHolds(turn.fixture) || ((m_ball.on || m_ball.homing) && m_ball.heads.contains(turn.fixture)))
            continue;
        // straight down as a light in the count, its pan already where it goes up: away from the nearest wall, out over the room.
        // As soon as its own second is over it goes up in the dark, and opens
        if (m_lift.sides.contains(turn.fixture) == false)
        {
            const double tx = h->x < 0.4 ? 0.97 : h->x > 0.6 ? 0.03 : h->y > 0.4 ? 0.10 : 0.86, ty = h->x < 0.4 || h->x > 0.6 ? 0.86 : 0.99;
            const double b = trackAimDeg(std::atan2((ty - h->y) * TRACK_AIM_ASPECT, tx - h->x)) - h->turn - h->dTurn;
            double pan = 0.0, tilt = 0.0;
            if (turn.on && turn.panNow >= 0.0)
                pan = turn.panNow;
            else if (standsAt(turn, &pan, &tilt) == false)
                pan = 32768.0;
            const double stood = pan / 65536.0 * TRACK_AIM_PAN;
            double best = 1e9, take = b;
            int side = 1;
            for (int s = 1; s >= -1; s -= 2)
                for (int k = -2; k <= 3; k++)
                {
                    const double p = b + (s < 0 ? 180.0 : 0.0) + 360.0 * k;
                    if (p < TRACK_AIM_STOP || p > TRACK_AIM_PAN - TRACK_AIM_STOP || std::fabs(p - stood) >= best)
                        continue;
                    best = std::fabs(p - stood);
                    take = p;
                    side = s;
                }
            m_lift.sides.insert(turn.fixture, QPointF(take, side));
        }
        const QPointF way = m_lift.sides.value(turn.fixture);
        const qreal gone = group >= 9 ? MIDNIGHT_BLACK : group + 1 + MIDNIGHT_FLASH_LONG;
        const qreal sinks = qBound(0.0, (t - 13.0) / 5.0, 1.0);          // the gold sinks: so do they, slowly
        const bool up = t >= gone;
        const double q = up ? 1.0 - 0.72 * sinks * sinks * (3.0 - 2.0 * sinks) : 0.0;
        const double off = way.y() * q * MIDNIGHT_UP + h->lean + h->dLean;
        Aim a;
        a.pan = int(qBound(0.0, way.x() / TRACK_AIM_PAN * 65536.0, 65535.0));
        a.tilt = int(qBound(0.0, (off * 256.0 / trackAimRange(*h) + 128.0) * 256.0, 65535.0));
        a.quick = 30.0;
        a.zoom = up ? 255.0 : MIDNIGHT_POOL;
        turn.open = 0.70;
        m_aims.insert(i, a);
        m_atFinger.remove(turn.fixture);
        chosen->insert(i);
    }
#else
    Q_UNUSED(chosen);
#endif
}

void TrackControl::countPut(Lamp &p, qreal v, bool pale, bool hit)
{
    // gold. The strobe lamps and the Minis stay at their colours' own level, but for a hit (the second a light goes out on, the bang, a
    // spark): that is the whole of their red and green, never their white. A laser bar's colours are fixed: yellow (countGold())
    p.m = p.l = 0.0;
    p.eyes = 0xFF;
    p.white = false;                             // TRACK_APP_WHITE_R718
    p.mild = false;
    p.kept = false;
    if (v <= 0.004)
        return;
    if (p.kind == Bars)
    {
        const int code = m_gold.value(p.dmx, 0);
        if (code == 0)
            return;
        p.colour = QStringLiteral("#~") + QStringLiteral("%1").arg(code, 2, 16, QLatin1Char('0')).repeated(8);
    }
    else
        p.colour = pale ? QStringLiteral(MIDNIGHT_PALE_HUE) : QStringLiteral(MIDNIGHT_GOLD_HUE);
    p.l = qMin(1.0, v) * (p.kind == Heads || (hit && p.kind != Bars) ? 1.0 : e->colourLevel(p.group));
}

void TrackControl::countCompose(qint64 now)
{
    if (counted() == false)
        return;
    const int n = qMin(int(m_lamps.count()), int(m_count.group.count()));
    auto there = [this](const Lamp &p) {
        const Turn *t = turnOf(p.fixture);
        return t == nullptr || t->on == false ? 1.0 : t->there;
    };
    if (m_count.state == CountDrop)
    {
        // the last four beats: the back wall, the sides, the DJ, black. The lamps stay where the engine has them
        const int beat = 4 - qBound(1, m_count.left, 4);
        const qreal in = within(now), sec = in * beatMs() / 1000.0;
        QHash<QString, bool> under;
        for (int i = 0; i < m_lamps.count(); i++)
        {
            Lamp &p = m_lamps[i];
            const int ten = i < n ? m_count.group.at(i) : -1, group = ten < 0 ? 9 : ten < 4 ? 0 : ten < 7 ? 1 : 2;
            qreal v = group > beat && group < 9 ? MIDNIGHT_STANDS : 0.0;
            if (group == beat)
                v = std::exp(-MIDNIGHT_FLASH * sec) * (sec < MIDNIGHT_FLASH_LONG ? 1.0 : 0.0);
            if (p.kind == Bars && v > 0.0)
            {
                if (under.contains(p.group) == false)
                    under.insert(p.group, underHome(p.group) > 0);
                if (under.value(p.group))
                    v = 0.0;                     // never under home
            }
            countPut(p, v, group == beat && sec < 0.12, group == beat);
        }
        return;
    }
    const qreal t = qreal(now - m_count.start + MIDNIGHT_LEAD) / 1000.0;
    if (m_count.state == CountRuns)
    {
        const int second = qBound(0, int(t), 9);
        const qreal f = t - second, rise = qBound(0.0, t / MIDNIGHT_RISE, 1.0);
        // the last three are stronger, and beat; so does the rest in a second that has no lamp of its own to put out
        const bool last = second >= 7, beats = last || (second > 0 && m_count.empty.value(second - 1, false));
        const qreal stands = rise * rise * (3.0 - 2.0 * rise) * (last ? MIDNIGHT_LAST : MIDNIGHT_STANDS) + (beats ? 0.28 * std::exp(-5.0 * f) : 0.0);
        QHash<QString, bool> dark;
        for (int i = 0; i < m_lamps.count(); i++)
        {
            Lamp &p = m_lamps[i];
            const int group = i < n ? m_count.group.at(i) : -1;
            qreal v = 0.0;
            bool pale = false, hit = false;
            if (group >= 0 && t < MIDNIGHT_BLACK)
            {
                if (group >= second)
                    v = stands;
                else if (group == second - 1 && f < MIDNIGHT_FLASH_LONG)
                {
                    v = std::exp(-MIDNIGHT_FLASH * f);       // its second: it flashes once and is gone
                    pale = f < 0.12;
                    hit = true;
                }
            }
            if (p.kind == Heads)
                v *= m_count.down ? 1.0 : there(p);
            if (p.kind == Bars && v > 0.0)
            {
                // never under home (the mirrors are the count's, and on their way there, from the moment it is a tap)
                if (dark.contains(p.group) == false)
                    dark.insert(p.group, underHome(p.group) > 0 || safe(p.group, now) == false);
                if (dark.value(p.group))
                    v = 0.0;
            }
            // what cannot be lit in the first second (mirrors nobody has aimed yet, a head on its way home from the ball) stays out: a
            // light that comes while they go out one by one would be a wrong count
            if ((m_ball.on || m_ball.homing) && m_ball.heads.contains(p.fixture))
                v = 0.0;
            if (v > 0.0 && t <= 1.0)
                m_count.seen.insert(i);
            else if (m_count.seen.contains(i) == false)
                v = 0.0;
            countPut(p, v, pale, hit);
        }
        return;
    }
    if (m_count.state == CountBells)
    {
        // TRACK_APP_NEWYEAR_R730: the whole room in one swell, out from the DJ. The first one comes out of what there is: the bang's
        // gold that sinks, or the engine's light
        const qreal in = qreal(now - m_bells.since) / 1000.0, leaves = m_bells.late ? 0.0 : qBound(0.0, 1.0 - in / 1.5, 1.0);
        const qreal left = leaves * qMax(0.0, 1.0 - (t - 10.0) / MIDNIGHT_GOLD) * 0.62, floor = e->m_blackout && bellOver(now) ? 0.0 : BELL_FLOOR;
        for (int i = 0; i < m_lamps.count(); i++)
        {
            Lamp &p = m_lamps[i];
            const qreal rest = m_bells.late && p.kind != Laser && p.kind != Bars ? p.m * qBound(0.0, 1.0 - in / BELL_RISE, 1.0) : 0.0;
            qreal v = i < n && m_count.group.at(i) >= 0 ? bellAt(now + MIDNIGHT_LEAD, m_count.away.at(i)) : 0.0;
            if (p.kind == Heads)
                v = qMax(v, qMax(left, floor * qBound(0.0, in / BELL_RISE, 1.0))) * (m_bells.late ? there(p) : 1.0);
            else if (p.kind == Minis)
                v = qMax(v, 0.6 * left);
            countPut(p, v);
            p.m = rest;
        }
        return;
    }
    // the bang, out from the DJ; then gold that sparkles and sinks. No deck: the heads glow on
    const bool glows = m_count.state == CountGlow;
    const int strobes = countOf(Strobes), step = int((t - 10.4) / MIDNIGHT_SPARK), turn = qMax(1, 2 * strobes - 2);
    const qreal sinks = qBound(0.0, (t - 10.0) / MIDNIGHT_GOLD, 1.0), least = e->m_blackout ? 0.0 : MIDNIGHT_GLOW;
    for (int i = 0; i < m_lamps.count(); i++)
    {
        Lamp &p = m_lamps[i];
        const qreal x = t - 10.0 - MIDNIGHT_BANG_RUNS * (i < n ? m_count.away.at(i) : 0.0);
        if (i >= n || m_count.group.at(i) < 0 || x < 0.0)
        {
            countPut(p, 0.0);
            continue;
        }
        qreal v = 0.0;
        bool pale = x < 0.35;
        if (p.kind == Heads)
            v = glows ? (m_bells.glowMs < 0 ? least : least * qBound(BELL_FLOOR / MIDNIGHT_GLOW, qreal(now - m_bells.glowMs) / 3000.0, 1.0))        // (R730: up from the bells')
              : qMax(std::exp(-1.6 * x), 0.62) * (1.0 - sinks) + least * sinks;
        else if (glows == false && p.kind == Bars)
            v = x < MIDNIGHT_BARS - MIDNIGHT_BANG_RUNS ? std::exp(-2.2 * x) : 0.0;
        else if (glows == false && p.kind == Minis)
            v = qMax(std::exp(-2.0 * x), 0.40 * (1.0 - sinks));
        else if (glows == false && p.kind == Strobes)
        {
            v = std::exp(-4.0 * x);
            // one lamp after the other, to and fro, and the one before it still falling: one or two at a time
            for (int back = 0; back < 2 && step - back >= 0 && t < 10.0 + MIDNIGHT_GOLD - 0.3; back++)
            {
                const int k = (step - back) % turn, place = k < strobes ? k : turn - k;
                if (place == p.place)
                {
                    const qreal y = t - 10.4 - (step - back) * MIDNIGHT_SPARK;
                    v = qMax(v, (0.85 - 0.60 * sinks) * std::exp(-MIDNIGHT_SPARK_FALL * y));
                    pale = true;
                }
            }
        }
        countPut(p, v, pale, p.kind == Strobes || (p.kind == Minis && x < 0.35));
    }
}

/* =====================================================================
 *  ON TOP
 * ===================================================================== */

void TrackControl::setOnTop(bool on)
{
    if (on == m_onTop)
        return;
    m_onTop = on;
    if (m_awake == false)
        m_topNow = on ? 1.0 : 0.0;               // nothing runs: from his next touch
    m_topMs = e->m_clock.elapsed();
    log(on ? QStringLiteral("on-top") : QStringLiteral("on-top-off"));
    tell(false);
}

bool TrackControl::topPad(const Lamp &p) const
{
    // a lamp type (or a place) whose pad he plays: his the whole time, also between his hits
    if (m_topPads.contains(p.kind))
        return true;
    for (int place = PlaceBack; place < PlaceEnd; place++)
        if (m_topPads.contains(place) && hangsAt(p, place))
            return true;
    return false;
}

QString TrackControl::topColour(const Lamp &p) const
{
    // the room is lit in the look's colour: his light is seen in the look's other one, or in a warm white where it has none
    const QString own = m_hues.value(p.group), other = m_others.value(p.group);
    if (other.isEmpty() == false && other != own)
        return other;
    if (p.kind != Bars)
        return QStringLiteral(ONTOP_WARM);
    return e->colourFunction(p.group, QStringLiteral("white")) != Function::invalidId() ? QStringLiteral("white") : own;
}

void TrackControl::topRooms()
{
    // compose(), with the engine's picture, his poured colours, NEXT and a landing on it, before anything of his: the room without his hand
    const qint64 now = e->m_clock.elapsed();
    const qreal way = m_topMs < 0 || beatMs() <= 0.0 ? 1.0 : qreal(now - m_topMs) / (ONTOP_BEATS * beatMs());
    m_topMs = now;
    m_topNow = m_onTop ? qMin(1.0, m_topNow + way) : qMax(0.0, m_topNow - way);
    if (m_held.isEmpty() && m_backBeat < 0.0 && m_backOne < 0.0)
        m_topPads.clear();
    for (Lamp &p : m_lamps)
    {
        p.his = false;
        p.roomM = p.m;
        p.roomL = p.l;
        p.roomColour = p.colour;
        p.roomWhite = p.white;                   // TRACK_APP_WHITE_R718
        p.roomMild = p.mild;
    }
}

void TrackControl::topMine(bool dark)
{
    // compose(), at the end. `dark`: darkness itself (DARK TO THE 1, WIND UP, the breath before a bang): nothing plays on under it
    if (m_topNow <= 0.0 || dark)
    {
        for (Lamp &p : m_lamps)
            p.his = false;
        return;
    }
    const QSet<int> &loops = m_loopL > 0 ? m_loopKinds : m_restKinds;
    const qint64 now = e->m_clock.elapsed();
    const qreal at = played(now);
    const bool plays = m_hands.isNull() == false && plays3();
    bool bars = false, laser = false, down = false;
    const bool laserOver = laserOver3(&down);    // TRACK_APP_LASERTOP_R728: a bar is his while a beam of his is lit on it, no longer
    for (int i = 0; i < m_lamps.count(); i++)
    {
        Lamp &p = m_lamps[i];
        const Turn *t = p.kind == Heads ? turnOf(p.fixture) : nullptr;
        const bool seen = plays && i < m_topSeen.count() && at - m_topSeen.at(i) <= ONTOP_KEEPS && at >= m_topSeen.at(i);
        const bool over = laserOver && p.kind == Bars;
        bars = bars || (over && (down || seen));                     // (the engine's animation laser: never both types, and not between two strokes)
        // (p.his: set where his light was drawn - a throw's crest, his finger, a play)
        p.his = p.his || topPad(p) || looped(loops, p) || (t != nullptr && t->on) || (p.kind == Bars && (m_roof.on || m_lift.on || (over == false && (m_barsMine.contains(p.group) || barsTaken3())) || (over && p.l > 0.0 && safe(p.group, now))))
             || (p.kind == Heads && (m_crowd.on || m_lift.on || m_line.on || (m_spot.on && m_spot.heads.contains(p.fixture))
                                     || ((m_ball.on || m_ball.homing) && m_ball.heads.contains(p.fixture))))
             || (seen && over == false);
        if (lampOn(p) == false || (p.kind == Heads && e->r493DiscoHolds(p.fixture) && topPad(p) == false))
            p.his = false;
        bars = bars || (p.his && p.kind == Bars);
        laser = laser || (p.his && p.kind == Laser);
    }
    for (Lamp &p : m_lamps)
    {
        if (p.his)
        {
            // his own light in the look's own colour would drown in the look
            if (m_topNow >= 0.5 && p.kind != Laser && p.white == false && p.colour == m_hues.value(p.group))        // (R718: white is seen as it is)
            {
                p.colour = topColour(p);
                if (p.colour.startsWith(QLatin1Char('#')) && p.kind != Heads)
                    p.l *= e->colourLevel(p.group);
            }
            p.mild = p.mild || m_topNow >= 1.0;
            continue;
        }
        // never both laser types: his bars rest the engine's animation laser, and his animation laser the engine's bars
        const bool rests = (p.kind == Laser && bars) || (p.kind == Bars && laser);
        const qreal m = rests ? 0.0 : p.roomM, l = rests ? 0.0 : p.roomL;
        p.m += (m - p.m) * m_topNow;
        if (p.roomL > 0.0 && m_topNow >= 0.5)
        {
            p.colour = p.roomColour;
            p.white = p.roomWhite;
            p.eyes = 0xFF;
        }
        p.l += (l - p.l) * m_topNow;
        if (m_topNow >= 0.5)
            p.kept = false;
        p.mild = m_topNow >= 1.0 ? true : p.mild;
    }
}

void TrackControl::topTurned()
{
    // the engine's own flashed pictures (the rush, the suck, a pause's hit, the bloom) step off his lamps, and off no others
    const qint64 now = e->m_clock.elapsed();
    e->r497BloomFrame(now);
    e->r498RushFrame(now);
    e->r507SuckApply();
    e->r509PauseFrame(now);
    e->r493DiscoLevel();
    e->r728EyesBack();                       // TRACK_APP_LASERTOP_R728
}

bool TrackControl::shares(const QString &group) const
{
    return m_topNow >= 1.0 && m_awake
        && std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [this, &group](const Lamp &p) { return p.group == group && p.hisNow == false && lampOn(p); });
}

bool TrackControl::over(quint32 fixture) const
{
    if (m_over)
        return true;
    return m_topNow > 0.0 && m_awake
        && std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [fixture](const Lamp &p) { return p.fixture == fixture && p.hisNow; });
}

/* =====================================================================
 *  WHITE (TRACK_APP_WHITE_R718, Tobias 12-26: "maaske skal vi ogsaa have en hvid i control paa hver side ... ovenpaa resten af lyset"):
 *  what he plays is white, the rest of the room keeps its colours. Each lamp type's own white, the one his white tile gives, at COLOUR
 *  LAB's level for it; the group fader and MASTER as on every colour. Who plays, how it moves and what the engine draws: untouched.
 *  A tap: on, the next one off. Held from 0.4 s: only as long as he holds. AGAIN's hits come round as he played them
 * ===================================================================== */

void TrackControl::setWhite(bool on, bool atOnce)
{
    m_whiteKey.down = false;
    m_whiteGone.stop();
    if (on == m_white)
        return;
    m_white = on;
    log(on ? QStringLiteral("white") : QStringLiteral("white-off"));
    if (m_awake && atOnce)
        frame();                                 // whatever runs
    tell(false);
}

void TrackControl::whiteKey(int phase, int hand, int late)
{
    const qint64 now = e->m_clock.elapsed();
    if (phase == 0)
    {
        if (m_white)
        {
            setWhite(false);                     // it is on already: off at the touch
            return;
        }
        setWhite(true);
        m_whiteKey.down = true;
        m_whiteKey.hand = hand;
        m_whiteKey.start = now - late;
    }
    else if (m_whiteKey.down == false || m_whiteKey.hand != hand)
        return;                                  // (turned off meanwhile, or another hand's)
    if (phase <= 1)
    {
        if (hand != HandButton)                  // (a controller says it once)
            m_whiteGone.start(hand == HandPhone ? WHITE_PHONE_MS : WHITE_PAGE_MS);
        return;
    }
    m_whiteKey.down = false;
    m_whiteGone.stop();
    if (phase >= 3 || now - late - m_whiteKey.start >= WHITE_HOLD)
        setWhite(false);
}

const TrackControl::White &TrackControl::whiteOf(const Lamp &lamp) const
{
    // the group's own white scene (colourFunction() gives another look where there is none), and COLOUR LAB's level where the scene does
    // not carry it itself (as TrackEngine::colourLevel(), which only knows the colour that is on)
    const auto it = m_whites.constFind(lamp.group);
    if (it != m_whites.constEnd())
        return it.value();
    White w;
    const QString name = QStringLiteral("white");
    const quint32 id = e->colourFunction(lamp.group, name);
    if (id != Function::invalidId() && e->m_funcs.value(id).colour == name)
    {
        w.colour = name;
        qreal level = 1.0;
        const qreal peak = e->m_r541BakedIds.contains(id) || e->r541Saved(lamp.group, name, &level) == false ? 0.0 : e->r541Peak(id, lamp.group);
        if (peak > 0.0)
            w.level = qBound(0.0, level * 255.0 / peak, 1.0);
    }
    else if (lamp.kind != Bars && lamp.kind != Laser)
        w.colour = QStringLiteral("#ffffff");    // a lamp that mixes
    return m_whites.insert(lamp.group, w).value();
}

void TrackControl::whites()
{
    for (Lamp &p : m_lamps)
    {
        if (p.white == false || p.kind == Laser || p.colour.startsWith(QLatin1String("#~")))
            continue;                            // (the animation laser: whiteLaser(). A bar's beams one by one: paint3())
        const White &w = whiteOf(p);
        if (w.colour.isEmpty())
            p.white = false;                     // it has no white: its own colour
        else
            p.colour = w.colour;
    }
}

void TrackControl::whiteLaser(Lamp &lamp, bool wait)
{
    // the colour channel of the group's own white over whatever picture is on it, and nothing else of that scene (it aims too)
    if (lamp.kind != Laser)
        return;
    quint32 want = Function::invalidId();
    // (what is flashed last lies on top: a picture that comes while he holds LASER would take the white. So it goes on again after it,
    // still in the two frames of dark before the picture is lit)
    if (lamp.white && lamp.l > 0.0 && wait == false)
    {
        const QString key = QStringLiteral("white|%1").arg(lamp.dmx);
        want = m_litIds.value(key, Function::invalidId());
        if (want == Function::invalidId() || m_litFresh.contains(want) == false || e->m_doc->function(want) == nullptr)
        {
            // (his "Flad vifte (hvid default)" is white by name and says nothing of the colour channel: the one that does, "AniWhite")
            const Fixture *fxi = e->m_doc->fixture(lamp.fixture);
            QList<SceneValue> values;
            const QList<TrackFuncInfo *> list = fxi != nullptr ? e->candidates(ENGINE_ROLE_COLOR, lamp.group) : QList<TrackFuncInfo *>();
            for (const TrackFuncInfo *info : list)
            {
                const Scene *source = values.isEmpty() && info->colour == QLatin1String("white") ? qobject_cast<const Scene *>(e->m_doc->function(info->id)) : nullptr;
                const QList<SceneValue> all = source != nullptr ? source->values() : QList<SceneValue>();
                for (const SceneValue &sv : all)
                {
                    const QLCChannel *qch = sv.fxi == lamp.fixture ? fxi->channel(sv.channel) : nullptr;
                    if (qch != nullptr && qch->group() == QLCChannel::Colour)
                        values.append(sv);
                }
            }
            want = values.isEmpty() ? Function::invalidId() : sceneOf(want, key, QStringLiteral("TRACK R718: control %1").arg(key), values);
        }
    }
    if (want == lamp.pale)
        return;
    Function *next = e->m_doc->function(want), *old = e->m_doc->function(lamp.pale);
    if (next != nullptr)
        next->flash(e->m_doc->masterTimer(), true, true);
    if (old != nullptr)
        old->unFlash(e->m_doc->masterTimer());
    lamp.pale = want;
}

void TrackControl::whiteBall()
{
    // BALL's look is one scene for all its heads, and it is on: only its colour channels change (as mixScene()'s do)
    const bool on = m_white;
    if (on == m_ballWhite)
        return;
    m_ballWhite = on;
    Scene *look = qobject_cast<Scene *>(e->m_doc->function(m_ball.look));
    Lamp head;
    head.group = m_ball.group;
    const White &w = whiteOf(head);
    const Scene *source = w.colour == QLatin1String("white") ? qobject_cast<const Scene *>(e->m_doc->function(e->colourFunction(m_ball.group, w.colour))) : nullptr;
    if (look == nullptr || source == nullptr)
        return;
    for (const SceneValue &sv : std::as_const(m_ballOwn))
        look->setValue(on ? SceneValue(sv.fxi, sv.channel, uchar(qRound(source->value(sv.fxi, sv.channel) * w.level))) : sv, false, false);
}

int TrackControl::orangeCode(const Lamp &lamp)
{
    // FIRE's middle heat. His bars have no orange, and barCode() then falls back on the room's colour: blue in a fire. Their yellow, as MIDNIGHT's
    const QString orange = QStringLiteral("orange");
    const quint32 id = e->colourFunction(lamp.group, orange);
    if (id != Function::invalidId() && e->m_funcs.value(id).colour == orange)
        return barCode(lamp, orange);
    countGold();
    const int code = m_gold.value(lamp.dmx, 0);
    return code != 0 ? code : barCode(lamp, orange);
}

/* =====================================================================
 *  TrackEngine's side of it
 * ===================================================================== */

bool TrackEngine::controlWhite() const { return m_control->white(); }
void TrackEngine::setControlWhite(bool on) { m_control->setWhite(on); }
void TrackEngine::controlWhiteKey(int phase) { m_control->whiteKey(phase, m_control->hand(), m_control->late()); }
QVariantMap TrackEngine::controlCount() const { return m_control->count(); }
bool TrackEngine::controlMidnightReady() const { return m_control->countReady(); }
void TrackEngine::controlMidnight(int phase) { m_control->midnight(phase); }
bool TrackEngine::controlOnTop() const { return m_control->onTop(); }
void TrackEngine::setControlOnTop(bool on) { m_control->setOnTop(on); }

/* =====================================================================
 *  TRACK_APP_NEWYEAR_R730: the first tracks of the year are gold
 *
 *  Tobias 12-28: gold and warm white with the disco ball for the first tracks after midnight on New Year's night, and never
 *  otherwise. It begins on the first 1 of a track after 00:00 - with MIDNIGHT's bang under the count, so that the room is gold
 *  when the engine has it back; without it too, in two seconds - and is over where the music changes: with the fourth
 *  track, or the first new one after twelve minutes, or a new section after fifteen. trackgold.h says how the light becomes gold.
 * ===================================================================== */

QHash<int, int> TrackControl::golds()
{
    if (lamps())
        countGold();
    return m_gold;
}

void TrackControl::goldHis(TrackGold *gold) const
{
    // (what he plays in the room's own colours is gold as the room is)
    for (TrackGold::Lamp &g : gold->lamps)
    {
        const Lamp *lamp = nullptr;
        for (const Lamp &p : m_lamps)
            if (p.fixture == g.fixture && m_awake)
                lamp = &p;
        const bool ball = m_ballWhite && m_ball.on && m_ball.heads.contains(g.fixture);
        g.his = false;
        if (ball || (lamp != nullptr && lamp->levelOn && (lamp->white || lamp->litWhite)))
        {
            g.his = true;
            g.hisInk = TrackGold::Ink::of(1.0, 1.0, 1.0);
            g.hisCodes = QSet<int>() << g.pale;
        }
        else if (lamp != nullptr && lamp->levelOn && lamp->colour.startsWith(QLatin1String("#~")))
        {
            bool ok = false;
            const QString hex = lamp->colour.mid(2);
            QVector<int> bytes;
            for (int i = 0; i + 1 < hex.length(); i += 2)
                bytes << hex.mid(i, 2).toInt(&ok, 16);
            g.his = true;
            g.hisCodes = QSet<int>(bytes.constBegin(), bytes.constEnd());
            if (g.codes.isEmpty() && bytes.count() >= 3)
                g.hisInk = TrackGold::Ink::of(bytes.at(0), bytes.at(1), bytes.at(2));
        }
    }
}

bool TrackEngine::r730Runs() const { return m_r730 != nullptr && m_r730->state == TrackGoldHand::Runs && m_r730->why.isEmpty(); }

bool TrackEngine::r730Ball()
{
    // the first break that can have it has it; after that some of them, never by a count
    m_r730->balls++;
    return m_r730->balls == 1 || QRandomGenerator::global()->bounded(100) < 55;
}

void TrackEngine::r730Bang()
{
    if (trackBangHour(QDateTime::currentDateTime()) == false)
        return;
    if (m_r730 == nullptr)
        m_r730 = new TrackGoldHand;
    m_r730->bang = true;
}

void TrackEngine::r730Beat(int beatInBar, int secStart, const QString &state)
{
    TrackGoldHand *h = m_r730;
    if (m_doc == nullptr || (h != nullptr && h->state == TrackGoldHand::Over))
        return;
    const qint64 now = m_clock.elapsed();
    if (h == nullptr || h->state == TrackGoldHand::Waits)
    {
        if (beatInBar != 0)
            return;
        const QDateTime wall = QDateTime::currentDateTime();
        if ((h == nullptr || h->bang == false) && trackGoldHour(wall) == false)
            return;
        // (a crash long after midnight: the gold has been, or its time has)
        const qint64 since = QTime(0, 0).secsTo(wall.time());
        if ((h == nullptr || h->bang == false) && since > GOLD_UP_LATE && now / 1000 < since - GOLD_UP_LATE)
            return;
        const QList<Universe *> all = m_doc->inputOutputMap() != nullptr ? m_doc->inputOutputMap()->universes() : QList<Universe *>();
        if (all.isEmpty() || all.at(0) == nullptr)
            return;
        if (h == nullptr)
            h = m_r730 = new TrackGoldHand;
        h->state = TrackGoldHand::Runs;
        h->startMs = h->trackMs = now;
        h->tracks = 1;
        h->title = m_trackTitle;
        h->section = secStart;
        h->sectionState = state;
        h->layer.reset(new TrackGold);
        h->layer->ms = m_control->counting() ? GOLD_TILE_MS : GOLD_COMES_MS;
        logSignal(QStringLiteral("sig:gold:on"));
        h->onBeat = true;
        r730Watch();
        h->onBeat = false;
        return;
    }
    const bool track = m_trackTitle != h->title, section = track || secStart != h->section || state != h->sectionState;
    if (track && now - h->trackMs > 60000)
    {
        h->tracks++;                     // (a deck that was only tried is no track)
        h->trackMs = now;
    }
    h->title = m_trackTitle;
    h->section = secStart;
    h->sectionState = state;
    const qint64 ran = now - h->startMs;
    if ((track && (h->tracks > GOLD_TRACKS || ran >= GOLD_MOST_MS)) || (section && ran >= GOLD_LAST_MS))
    {
        h->state = TrackGoldHand::Over;
        logSignal(QStringLiteral("sig:gold:off:%1:%2").arg(track ? QStringLiteral("track") : QStringLiteral("section")).arg(ran / 1000));
        QMutexLocker locker(&h->layer->lock);
        h->layer->ms = GOLD_COMES_MS;
        h->layer->goal = 0.0;
        return;
    }
    h->onBeat = true;
    r730Watch();
    h->onBeat = false;
}

void TrackEngine::r730Watch()
{
    // five times a second, and on every beat while it runs
    TrackGoldHand *h = m_r730;
    if (h == nullptr || h->layer.isNull() || m_doc == nullptr || m_docTimer.isActive())
        return;
    const QList<Universe *> all = m_doc->inputOutputMap() != nullptr ? m_doc->inputOutputMap()->universes() : QList<Universe *>();
    Universe *universe = all.isEmpty() ? nullptr : all.at(0);
    if (universe == nullptr)
        return;
    if (h->state == TrackGoldHand::Over)
    {
        QMutexLocker locker(&h->layer->lock);
        const bool gone = h->layer->part <= 0.0 && h->layer->goal <= 0.0;
        locker.unlock();
        if (gone)
        {
            if (h->fader.isNull() == false)
                h->fader->requestDelete();
            h->fader.clear();
            h->layer.clear();
        }
        return;
    }
    // his tile (a colour the engine remembers from last time is not his hand tonight) and everything that has the light instead of the show
    // (both are drawn on a beat, and until then the engine's own colour is under the gold: it goes when theirs comes)
    if (h->onBeat)
    {
        h->tile = (m_override.isEmpty() == false || m_overrideSet.isEmpty() == false) && m_colMemRecalled == false;
        h->saved = savedActive();
    }
    const QString why = h->tile ? QStringLiteral("tile") : h->saved ? QStringLiteral("saved") : m_lastStage != 0 ? QStringLiteral("last-track")
                      : m_startScene ? QStringLiteral("start-scene") : m_showOnNow == false || m_fullAuto == false ? QStringLiteral("show")
                      : m_labActive || m_slabActive || m_clabActive || m_testTimer.isActive() ? QStringLiteral("lab")
                      : LIVE("gold.on") < 0.5 ? QStringLiteral("live") : QString();      // (TRACK_APP_LIVE_R732)
    // the lamps, as the show has them
    QString rig;
    for (const QString &key : std::as_const(m_groupOrder))
    {
        const QList<quint32> &fixtures = m_groups[key].fixtures;
        rig += key + QLatin1Char(':');
        for (quint32 id : fixtures)
            rig += QString::number(id) + QLatin1Char(',');
    }
    const bool fresh = rig != h->rig;
    if (fresh)
    {
        h->rig = rig;
        h->told.clear();
        const QHash<int, int> golds = m_control->golds();
        QVector<TrackGold::Lamp> lamps;
        for (const QString &key : std::as_const(m_groupOrder))
        {
            const TrackGroup g = m_groups.value(key);
            for (quint32 id : g.fixtures)
            {
                Fixture *f = m_doc->fixture(id);
                if (f == nullptr || f->universe() != 0)
                    continue;
                TrackGold::Lamp lamp;
                lamp.fixture = id;
                lamp.group = key;
                lamp.dmx = int(f->address()) + 1;
                lamp.strobe = g.strobes;
                lamp.laser = g.patternDevice;
                for (quint32 i = 0; i < f->channels(); i++)
                {
                    const QLCChannel *qch = f->channel(i);
                    if (qch == nullptr)
                        continue;
                    TrackGold::Channel c;
                    c.at = int(f->address() + i);
                    c.zeroed = qch->group() == QLCChannel::Intensity ? f->forcedLTPChannels().contains(int(i)) == false : f->forcedHTPChannels().contains(int(i));
                    if (g.patternDevice)
                    {
                        if (qch->name().startsWith(QLatin1String("Color Select"), Qt::CaseInsensitive))
                            lamp.codes.append(c);
                        else if (qch->name().startsWith(QLatin1String("Color Flow"), Qt::CaseInsensitive))
                            lamp.flows.append(c);
                    }
                    else if (g.lasers)
                    {
                        if (qch->preset() == QLCChannel::ColorRGBMixer || qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive))
                            lamp.codes.append(c);
                    }
                    else if (qch->group() == QLCChannel::Intensity)
                    {
                        if (qch->colour() == QLCChannel::White || qch->name().compare(QLatin1String("White"), Qt::CaseInsensitive) == 0)
                            lamp.white = lamp.white.at < 0 ? c : lamp.white;
                        else if (qch->colour() == QLCChannel::Red)
                            lamp.red = lamp.red.at < 0 ? c : lamp.red;
                        else if (qch->colour() == QLCChannel::Green)
                            lamp.green = lamp.green.at < 0 ? c : lamp.green;
                        else if (qch->colour() == QLCChannel::Blue)
                            lamp.blue = lamp.blue.at < 0 ? c : lamp.blue;
                    }
                }
                if (lamp.codes.isEmpty() && (lamp.red.at < 0 || lamp.green.at < 0 || lamp.blue.at < 0))
                    continue;            // (the hazer; a lamp without colours)
                if (g.lasers && g.patternDevice == false)
                {
                    lamp.pale = GOLD_BAR_WHITE;
                    const QMap<quint32, QMap<QString, uchar> > chans = g.colourValue.value(id);
                    for (const QMap<QString, uchar> &c : chans)
                        if (c.value(QStringLiteral("white"), 0) > 0)
                            lamp.pale = c.value(QStringLiteral("white"));
                    lamp.gold = golds.value(lamp.dmx, lamp.pale);
                }
                lamps.append(lamp);
            }
        }
        QMutexLocker locker(&h->layer->lock);
        h->layer->lamps = std::move(lamps);      // (moved: a copy still held here could be read while the universe's thread takes its own)
    }
    // the colours: the room's (and for a moment the one it had: a lamp is a frame late), the next track's when it comes in, the look's second
    const qint64 now = m_clock.elapsed();
    if (m_colour != h->room)
    {
        h->was = h->room;
        h->wasMs = now;
        h->room = m_colour;
    }
    QStringList rooms;
    rooms << m_colour;
    if (now - h->wasMs < 800)
        rooms << h->was;
    if (m_mixing)
        rooms << m_nextColour;
    const QString told = rooms.join(QLatin1Char(',')) + QLatin1Char('|') + m_partnerPick;
    if (told != h->told)
    {
        h->told = told;
        QHash<QString, QSet<int> > codes;        // "<group>|<fixture>" -> how its wheel says the room's colour
        for (const TrackGold::Lamp &lamp : std::as_const(h->layer->lamps))
            if (lamp.codes.isEmpty() == false && lamp.laser == false)
                for (const QString &room : std::as_const(rooms))
                {
                    const QString own = colourForGroup(lamp.group, room);
                    const QMap<quint32, QMap<QString, uchar> > chans = m_groups.value(lamp.group).colourValue.value(lamp.fixture);
                    for (const QMap<QString, uchar> &c : chans)
                        if (c.value(own, 0) > 0)
                            codes[QString::number(lamp.fixture)].insert(int(c.value(own)));
                }
        QMutexLocker locker(&h->layer->lock);
        TrackGold::Ink ink;
        h->layer->rooms.clear();
        h->layer->others.clear();
        for (const QString &room : std::as_const(rooms))
            if (TrackGold::inkOf(room, &ink))
                h->layer->rooms.append(ink);
        if (rooms.contains(m_partnerPick) == false && TrackGold::inkOf(m_partnerPick, &ink))
            h->layer->others.append(ink);
        h->layer->white = rooms.contains(QStringLiteral("white"));
        for (TrackGold::Lamp &lamp : h->layer->lamps)
            lamp.room = codes.value(QString::number(lamp.fixture));
    }
    r730His();
    if (why != h->why)
    {
        logSignal(why.isEmpty() ? QStringLiteral("sig:gold:back") : QStringLiteral("sig:gold:rests:") + why);
        h->why = why;
        QMutexLocker locker(&h->layer->lock);
        h->layer->ms = why.isEmpty() ? GOLD_BACK_MS : h->tile && m_control->pours().isEmpty() ? GOLD_TILE_MS : GOLD_RESTS_MS;
    }
    {
        QMutexLocker locker(&h->layer->lock);
        h->layer->goal = why.isEmpty() ? 1.0 : 0.0;
        h->layer->on = true;
    }
    if (h->fader.isNull() || universe->faders().contains(h->fader) == false)
    {
        // over all the others, as FREEZE's: QLC+ asks it last. (A show that is loaded anew has new universes)
        h->fader = universe->requestFader(Universe::SimpleDesk);
        h->fader->setName(QStringLiteral("TRACK gold"));
        const QSharedPointer<TrackGold> layer = h->layer;
        connect(h->fader.data(), &GenericFader::preWriteData, h->fader.data(), [layer, universe](quint32, const QByteArray &wire) {
            layer->frame(universe, wire);
        }, Qt::DirectConnection);
        h->fader->setMonitoring(true);
    }
}

void TrackEngine::r730His()
{
    TrackGoldHand *h = m_r730;
    if (h == nullptr || h->layer.isNull() || m_control == nullptr)
        return;
    QMutexLocker locker(&h->layer->lock);
    m_control->goldHis(h->layer.data());
    if (m_flash && m_r610On == false)
        for (TrackGold::Lamp &lamp : h->layer->lamps)
            if (lamp.strobe)
            {
                lamp.his = true;
                lamp.hisInk = TrackGold::Ink::of(1.0, 1.0, 1.0);
            }
}

void TrackEngine::r730End()
{
    TrackGoldHand *h = m_r730;
    if (h == nullptr)
        return;
    if (h->layer.isNull() == false)
    {
        QMutexLocker locker(&h->layer->lock);
        h->layer->on = false;
    }
    if (h->fader.isNull() == false)
        h->fader->requestDelete();
    delete h;
    m_r730 = nullptr;
}
