/*
  Q Light Controller Plus
  trackcontrol5.cpp

  TRACK_APP_MIDNIGHT_R717 (Tobias 12-26: "sæt midnight og on top på listen"): MIDNIGHT, a tap on ten. The room IS the count: ten
  lights, everything else dark, one goes out every second, from the back wall in to the DJ; the last half second is black, and
  at nought it goes off in gold, out from the DJ, and sinks for eight seconds. It goes by the clock on the wall and by nothing
  else: the DJ cuts the music, another track is loaded, there is no track at all - the count goes on (countStays()). Only his
  own hand ends it: the key again, its chip, SHOW OFF, LAST TRACK, ENERGY 0.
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

#include <algorithm>
#include <cmath>

#include "trackcontrol.h"
#include "trackengine.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"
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

/* ---- ON TOP ---- */
#define ONTOP_BEATS         0.5          // from one to the other
#define ONTOP_KEEPS         1.05         // beats a lamp that a play of page 3 has lit stays his: out between two hits, never the engine's light under them
#define ONTOP_WARM          "#ffb86e"    // CONTROL_WARM: when the look has no second colour

/* =====================================================================
 *  MIDNIGHT: his finger
 * ===================================================================== */

bool TrackControl::countReady() const
{
    // the show is on. A deck, a track, a beat: none of them is asked for
    return e->m_doc != nullptr && e->m_fullAuto && e->m_showOnNow && e->m_startScene == false && e->m_lastStage == 0
        && e->m_labActive == false && e->m_slabActive == false && e->m_clabActive == false
        && e->m_testTimer.isActive() == false && e->m_docTimer.isActive() == false;
}

void TrackControl::countTell()
{
    // five times a second (closingTick()): with no deck no beat says that the key can be played, or not any more
    if (countReady() != m_countTold)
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
        const qreal d = p.kind == Bars ? p.y : reach(p.x, p.kind == Minis ? 0.04 : p.y, 0.5, 0.0);        // (a bar's beams go right across)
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
    if (m_count.state == CountGlow && (e->m_blackout || resting() || stood() || m_line.on || (m_hands.isNull() == false && runs3())))
        countOff(QStringLiteral("played"));      // he plays something else
}

QVariantMap TrackControl::count() const
{
    QVariantMap m;
    if (m_count.state == CountOff)
        return m;
    static const char *const states[] = { "", "count", "bang", "glow", "armed", "drop" };
    const qint64 now = e->m_clock.elapsed();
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
    return (m_count.state == CountRuns && m_count.down == false)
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
        const qreal in = within(now), sec = in * e->m_beatMs / 1000.0;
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
            v = glows ? least : qMax(std::exp(-1.6 * x), 0.62) * (1.0 - sinks) + least * sinks;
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
    const qreal way = m_topMs < 0 || e->m_beatMs <= 0.0 ? 1.0 : qreal(now - m_topMs) / (ONTOP_BEATS * e->m_beatMs);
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
    const qreal at = played(e->m_clock.elapsed());
    const bool plays = m_hands.isNull() == false && plays3();
    bool bars = false, laser = false;
    for (int i = 0; i < m_lamps.count(); i++)
    {
        Lamp &p = m_lamps[i];
        const Turn *t = p.kind == Heads ? turnOf(p.fixture) : nullptr;
        // (p.his: set where his light was drawn - a throw's crest, his finger, a play)
        p.his = p.his || topPad(p) || looped(loops, p) || (t != nullptr && t->on) || (p.kind == Bars && (m_roof.on || m_lift.on || m_barsMine.contains(p.group) || barsTaken3()))
             || (p.kind == Heads && (m_crowd.on || m_lift.on || m_line.on || (m_spot.on && m_spot.heads.contains(p.fixture))
                                     || ((m_ball.on || m_ball.homing) && m_ball.heads.contains(p.fixture))))
             || (plays && i < m_topSeen.count() && at - m_topSeen.at(i) <= ONTOP_KEEPS && at >= m_topSeen.at(i));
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
            if (m_topNow >= 0.5 && p.kind != Laser && p.colour == m_hues.value(p.group))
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
}

bool TrackControl::over(quint32 fixture) const
{
    if (m_over)
        return true;
    return m_topNow > 0.0 && m_awake
        && std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [fixture](const Lamp &p) { return p.fixture == fixture && p.hisNow; });
}

/* =====================================================================
 *  TrackEngine's side of it
 * ===================================================================== */

QVariantMap TrackEngine::controlCount() const { return m_control->count(); }
bool TrackEngine::controlMidnightReady() const { return m_control->countReady(); }
void TrackEngine::controlMidnight(int phase) { m_control->midnight(phase); }
bool TrackEngine::controlOnTop() const { return m_control->onTop(); }
void TrackEngine::setControlOnTop(bool on) { m_control->setOnTop(on); }
