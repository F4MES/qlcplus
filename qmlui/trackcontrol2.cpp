/*
  Q Light Controller Plus
  trackcontrol2.cpp

  TRACK_APP_CONTROL2_R713 (Tobias 12-25, the mockup of page 2: "Alt godkendt"): CONTROL's second page. PLACES, CROWD, SPOTS,
  DRAW, LIFT, POUR, FLIP, ROOF - eight more ways to play the light by hand. It is the same layer as page 1 (trackcontrol.h),
  the same class, the same frame and the same way of lending the light and giving it back; only what is new stands here.

    PLACES   a pad that is a place in the room instead of a lamp type: Hit and Held as page 1's, with the lamps that hang there
    stands   CROWD, SPOTS, LIFT, ROOF: over the engine's room and under his fingers (compose() calls stands())
    aims     every head may have an aim of its own now, not only the two or three at his finger (turns() asks aims2())
    DRAW     his line (trackline.h) is run by the layer that runs the engine's own figures (trackheads.h): as smooth, as safe
    POUR     a colour runs over the lamps: the engine's own picture in his colour, lamp by lamp, and then it is his tile
    FLIP     the lamps that rest and those that play change places: SOLO's way of lending the engine another cast (R707)

  His hand's order: DARK TO THE 1 > a throw > pads, places, a finger > LIFT > CROWD > a SPOT > ROOF > his line > BLACKOUT >
  HOLD, SOLO, a saved look, the engine. MASTER, the faders, OFF and the closing hold over all of it, FLASH is full as always.

  Under BLACKOUT (r23/BLACKOUT.md) the room is empty and what he plays here is lit in it by its own light: a SPOT without the
  heads round it, his line, a roof, a colour that runs out over the lamps once. What ends there ends in black, no landing.
  FLIP turns the engine's own lamps: it has nothing to show there and does not begin.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QSettings>
#include <algorithm>
#include <cmath>

#include "trackcontrol.h"
#include "trackengine.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "mastertimer.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "universe.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"
#if __has_include("trackaim.h")
#include "trackaim.h"
#include "trackbeam.h"                   // TRACK_APP_BEAM_R712: how wide the beam is, and what his hand makes of it
#define CONTROL_AIMS 1
#else
#define CONTROL_AIMS 0
#endif
#if __has_include("trackheads.h")
#include "trackheads.h"                  // TRACK_APP_ROOMFIGURES_R712: the layer that runs figures runs his line too
#define CONTROL_LINES 1
#else
#define CONTROL_LINES 0
#endif

/* ---- what can be turned ---- */
#define CONTROL_TAP         0.9          // CROWD, ROOF, FLIP: a press shorter than this many beats stays, a longer one goes with the finger
#define CONTROL_AMBER       "#ff6e0a"    // light on people is warm. Red, green, blue as they go out on the DMX (a lamp's green and
#define CONTROL_WARM        "#ffb86e"    // ... blue look much stronger than the same numbers on a screen): CROWD, and a SPOT
#define CONTROL_CROWD_LOW   0.44         // CROWD breathes between this and full ...
#define CONTROL_CROWD_BEATS 8.0          // ... over so many beats
#define CONTROL_SPOT_REST   0.10         // the other heads round a SPOT
#define CONTROL_SPOTS       6            // kept over nights
#define CONTROL_SPOT_HEADS  3
#define CONTROL_LIFT_MS     800.0        // LIFT from the floor to the top: as fast as the motors
#define CONTROL_LIFT_TOP    87.0         // ... degrees off straight down at the top: over the heads, a hair under level
#define CONTROL_LIFT_FALL   1.7          // beats it falls in, to land on the 1 ...
#define CONTROL_LIFT_SPEED  100.0        // ... and longer when that is faster than the heads can follow (110 degrees a second)
#define CONTROL_LIFT_JOIN   0.50         // the bars join from here: they are level at home and only go up from there ...
#define CONTROL_LIFT_BARS   24.0         // ... so many units (the engine's own limit for them, ENGINE_AIM_REACH; 18 degrees)
#define CONTROL_ROOF_HEADS  0.20         // the heads under the roof
#define CONTROL_ROOF_FIRST  8            // ROOF: beats before the first wave of the second colour (then the engine's own pace)
#define CONTROL_LINE_BREAK  0.85         // the heads on his line, in a break
#define CONTROL_LINE_LOW    0.45         // ... and in a beat: from full down to this
#define CONTROL_BARS_SPEED  60.0         // the bars' mirrors, units a second
#define CONTROL_OPEN        0.70         // heads on their way home after something that stood: at least this much light (after a finger: little)
#define CONTROL_POUR_LEAST  1.2          // POUR: beats to the 1 at least
#define CONTROL_POUR_SHARE  4.6          // two colours that began no further apart than this share the room
#define CONTROL_POUR_KEEP   2            // beats until the engine wears the colour itself
#define CONTROL_FAR2_MS     2000         // the bars from too low (CONTROL_FAR_MS)
#define CONTROL_BARS_HOMES  0.5          // TRACK_APP_HANDS_R714: so many beats before the 1 that ends ROOF or LIFT the engine has the mirrors back, in the dark ...
#define CONTROL_BARS_BREATH 0.4          // ... and ROOF's bars go out in so many beats before that
#define CONTROL_INTENSITY   0            // Function::Intensity
#define CONTROL_FINGER_MS   3000         // "still held" (CONTROL_HAND_MS) ...
#define CONTROL_PHONE2_MS   1000         // ... and a phone's (CONTROL_PHONE_MS)

namespace
{
const char *const placeNames[] = { "back", "dj", "left", "right" };
const qreal placeLine = 0.37;            // from the DJ to here: DJ's lamps; behind it the back's

bool isDrop(const QString &state) { return state == QLatin1String("drop"); }

int toAndFro(int n, int count)
{
    if (count <= 1)
        return 0;
    const int turn = 2 * count - 2, p = ((n % turn) + turn) % turn;
    return p < count ? p : turn - p;
}
}

/* =====================================================================
 *  Whose hand it is: the page, a controller's button, a phone. Each holds by itself
 * ===================================================================== */

QHash<int, qint64> &TrackControl::fingers() { return m_hand == HandPhone ? m_phones : m_fingers; }
qint64 TrackControl::fingerMost() const { return m_hand == HandPhone ? CONTROL_PHONE2_MS : CONTROL_FINGER_MS; }

bool TrackControl::phoneHolds(int key) const
{
    return m_phones.contains(key) && e->m_clock.elapsed() - m_phones.value(key) <= CONTROL_PHONE2_MS;
}

QSet<int> &TrackControl::buttons(int key)
{
    // a deck that stands still lets go of page 1's buttons; CROWD, a SPOT, ROOF, LIFT go on there (the DJ has taken the music
    // away: that is their moment)
    return key >= FingerCrowd ? m_buttons2 : m_buttons;
}

qreal TrackControl::lateBeats() const { return beatMs() > 0.0 ? qreal(m_late) / beatMs() : 0.0; }

qint64 TrackControl::touchMost() const
{
    return m_touch.knob ? 1000 : m_touch.hand == HandPhone ? CONTROL_PHONE2_MS : CONTROL_FINGER_MS;
}

void TrackControl::touchGone(int phase)
{
    // the finger on the surface is gone, whoever's it was
    const int hand = m_hand;
    const bool two = m_pointing;
    m_hand = m_touch.hand;
    m_pointing = m_touch.two;
    touch(phase, m_touch.x, m_touch.y);
    m_hand = hand;
    m_pointing = two;
}

void TrackControl::point(int phase, qreal x, qreal y)
{
    // page 2's surface: the light under his finger until it is a line or a place. Only heads, and AGAIN does not hear it
    if (std::isfinite(x) == false || std::isfinite(y) == false)
        return;
    m_pointing = true;
    touch(phase, x, y);
    m_pointing = false;
}

void TrackControl::letGoHand()
{
    // every finger of this hand is off: the page is hidden, the phone is gone
    const QList<int> keys = fingers().keys();
    for (int key : keys)
    {
        if (key < int(Kinds) || (key >= PlaceBack && key < PlaceEnd))
            pad(nameOf(key), false);
        else if (key == FingerDark)
            dark(false);
        else if (key == FingerWind)
            wind(false);
        else if (key == FingerLift)
            lift(m_lift.p, false);
        else if (key == FingerMidnight)
            midnight(3);                     // TRACK_APP_MIDNIGHT_R717
        else if (key == FingerCrowd || key == FingerRoof || key == FingerFlip)
        {
            if (standOf(key).held)
                stand(key, false, false);
            else
                lifted(key, false);
        }
    }
    fingers().clear();
    pullLetGo();                             // TRACK_APP_NEXT_R714
    if (m_touch.on && m_touch.down && m_touch.knob == false && m_touch.hand == m_hand)
        touchGone(3);
    letGo3();                                    // TRACK_APP_HANDS_R714
    // BLACKOUT too, where this hand held it down. One that stands by a tap stays
    e->m_r712BoDown.remove(m_hand);
    if (e->r712BoHeld() && e->m_r712BoHands.contains(m_hand))
        e->setBlackout(false);
}

/* =====================================================================
 *  PLACES: BACK, DJ, LEFT, RIGHT. The lamps that hang there hit together, whatever type
 * ===================================================================== */

int TrackControl::placeOf(const QString &name)
{
    for (int k = 0; k < PlaceEnd - PlaceBack; k++)
        if (name == QLatin1String(placeNames[k]))
            return PlaceBack + k;
    return -1;
}

QString TrackControl::nameOf(int kind)
{
    static const char *const kinds[] = { "bars", "strobes", "heads", "laser", "minis" };
    if (kind >= PlaceBack && kind < PlaceEnd)
        return QLatin1String(placeNames[kind - PlaceBack]);
    return kind >= 0 && kind < int(Kinds) ? QString(QLatin1String(kinds[kind])) : QString();
}

bool TrackControl::hangsAt(const Lamp &lamp, int place) const
{
    // a bar's beams cross the whole room, so the bars are the back's and the DJ's and never a side's; the animation lasers
    // stand in the corners and are the sides'. The Minis stand at the DJ, one on each side
    const bool side = place == PlaceLeft || place == PlaceRight;
    if (lamp.kind == Bars)
        return side == false && (2 * lamp.place < countOf(Bars)) == (place == PlaceDj);
    if (side)
        return (lamp.rowX < 0.5) == (place == PlaceLeft);
    if (lamp.kind == Laser)
        return false;
    return lamp.kind == Minis ? place == PlaceDj : (lamp.rowY < placeLine) == (place == PlaceDj);
}

QStringList TrackControl::placesThere(bool tonight) const
{
    QStringList out;
    if (e->m_doc == nullptr)
        return out;
    TrackControl *self = const_cast<TrackControl *>(this);       // (the lamps' list is made when somebody first asks)
    if (self->lamps() == false)
        return out;
    for (int place = PlaceBack; place < PlaceEnd; place++)
        if (std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [this, place, tonight](const Lamp &p) {
                return hangsAt(p, place) && (tonight == false || lampOn(p)); }))
            out << nameOf(place);
    return out;
}

int TrackControl::strobeTurn(int place, int step) const
{
    // the strobe lamps take turns, one a hit, to and fro among those that hang there (never half of them lit)
    QList<int> there;
    for (const Lamp &p : m_lamps)
        if (p.kind == Strobes && lampOn(p) && hangsAt(p, place))
            there << p.place;
    std::sort(there.begin(), there.end());
    return there.isEmpty() ? -1 : there.at(toAndFro(step, int(there.count())));
}

void TrackControl::strike(int kind, qreal at, bool loop, int strobe, bool pale)
{
    if (placesThere(true).contains(nameOf(kind)) == false)
        return;
    Hit h;
    h.kind = kind;
    h.place = strobe == -2 ? strobeTurn(kind, m_placeStep[kind - PlaceBack]++) : strobe;
    h.at = at;
    h.longOne = quiet();
    h.white = loop == false ? -1 : pale ? 1 : 0;         // TRACK_APP_WHITE_R718
    m_hits.append(h);
    while (m_hits.count() > 80)
        m_hits.removeFirst();
    if (kind == PlaceLeft || kind == PlaceRight)
        m_pictureUsed = at;
    if (loop == false)
    {
        m_placeAt[kind - PlaceBack] = at;
        Played p;
        p.at = grid(e->m_clock.elapsed()) - (played(e->m_clock.elapsed()) - at) - lateBeats();
        p.kind = kind;
        p.place = h.place;
        heard(p);
        listen();
        giveBeat();
    }
    emit e->controlHit(nameOf(kind), loop, int((h.longOne ? 2.88 : 0.85) * beatMs()));
}

bool TrackControl::struck(const Hit &h, const Lamp &p) const
{
    return hangsAt(p, h.kind) && (p.kind != Strobes || p.place == h.place);
}

bool TrackControl::looped(const QSet<int> &his, const Lamp &p) const
{
    // what goes round in AGAIN is his: a lamp type, or the lamps of a place
    if (his.contains(p.kind))
        return true;
    for (int place = PlaceBack; place < PlaceEnd; place++)
        if (his.contains(place) && hangsAt(p, place))
            return true;
    return false;
}

bool TrackControl::placePlayed(int place, qreal at) const
{
    // its heads look down on their own side: while it is held, while he plays on it (one tap alone does not turn a head that
    // would be on its way home again a beat later), and as long as it goes round in AGAIN
    if (m_loopL > 0 && m_loopKinds.contains(place))
        return true;
    if (m_held.contains(place) && at - m_held.value(place).since >= 0.5)
        return true;
    return m_tapGap > 0.0 && resting() && at - m_placeAt[place - PlaceBack] <= 4.0;
}

/* =====================================================================
 *  CROWD, ROOF, FLIP: a tap stays until the next one, a hold goes with the finger
 * ===================================================================== */

TrackControl::Stand &TrackControl::standOf(int what) { return what == FingerCrowd ? m_crowd : what == FingerRoof ? m_roof : m_flip; }
const TrackControl::Stand &TrackControl::standOf(int what) const { return what == FingerCrowd ? m_crowd : what == FingerRoof ? m_roof : m_flip; }

static QString standName(int what)
{
    return what == TrackControl::FingerCrowd ? QStringLiteral("crowd") : what == TrackControl::FingerRoof ? QStringLiteral("roof") : QStringLiteral("flip");
}

int TrackControl::standState(int what) const
{
    const Stand &s = standOf(what);
    return s.on == false ? 0 : s.off >= 0.0 ? 2 : 1;
}

void TrackControl::stand(int what, bool on, bool held)
{
    // the state he wants, never "the other one": the same call twice does nothing
    const qint64 now = e->m_clock.elapsed();
    const qreal at = played(now);
    const bool button = m_hand == HandButton;
    Stand &s = standOf(what);
    if (on == false)
    {
        if (lifted(what, button) == false || s.on == false || s.off >= 0.0)
            return;                              // (another hand still holds it)
        s.held = false;
        s.off = at;
        if (stalled(now))
            standEnd(what, false);               // no 1 will come
        log(standName(what) + QStringLiteral("-off"));
        frame();
        tell(false);
        return;
    }
    if (held)
    {
        if (pressed(what, button) == false)
            return;                              // "still held" - or what he holds has ended by itself: not before he lifts
    }
    else
        lifted(what, button);                    // it stays: the finger is gone
    if (s.on)
    {
        s.off = -1.0;                            // (tapped again while it was on its way out: it goes on)
        s.held = held || holding(what);
        tell(false);
        return;
    }
    if (ready() == false || (what == FingerRoof && roofHas() == false) || (what == FingerFlip && (e->m_blackout || starts())))
        return;                                  // (FLIP turns the engine's lamps: under BLACKOUT there is nothing to see of it)
    wake();
    s.on = true;
    s.held = held;
    s.at = at;
    s.ms = now;
    s.off = -1.0;
    s.fell = s.now = false;
    if (what != FingerFlip)
    {
        touched3();                              // TRACK_APP_HANDS_R714: what he touched last has the heads
        m_land.on = false;
    }
    frame();
    log(standName(what));
    tell(false);
}

void TrackControl::standButton(int what, bool down)
{
    // a controller's button (the page and the phone do this themselves): a press ends what stands; else it is on, and a short
    // one stays
    if (down)
    {
        const bool ends = standState(what) == 1;
        m_ends.insert(what, ends);
        m_downMs.insert(what, e->m_clock.elapsed());
        if (ends)
            stand(what, false, false);
        else
            stand(what, true, true);
        return;
    }
    if (m_ends.value(what))
    {
        lifted(what, true);
        return;
    }
    if (qreal(e->m_clock.elapsed() - m_downMs.value(what)) < CONTROL_TAP * beatMs())
        stand(what, true, false);
    else
        stand(what, false, false);
}

void TrackControl::landBack()
{
    // what stood is over: the whole room once, in a break only the heads. Under BLACKOUT there is no room to come back: black,
    // on the same beat (the way out of it is DARK TO THE 1 and WIND UP: lands())
    if (e->m_blackout)
        return;
    if (m_topNow >= 1.0)
    {
        m_backBeat = m_backOne = m_backAt = -1.0;            // TRACK_APP_ONTOP_R717: the room was never away
        return;
    }
    land(false);
    m_land.soft = quiet();
}

void TrackControl::standEnd(int what, bool landing)
{
    Stand &s = standOf(what);
    s.on = s.held = s.now = s.fell = false;
    s.off = -1.0;
    if (landing)
        landBack();
}

bool TrackControl::flipNow(bool section)
{
    // the engine asks once a beat, before it chooses the beat's lamps (r707Top)
    Stand &s = m_flip;
    if (s.on == false)
        return s.now = false;
    if (s.held && holding(FingerFlip) == false)
    {
        s.held = false;                          // the finger or the phone is gone (no frame of ours may be running)
        s.off = s.off < 0.0 ? played(e->m_clock.elapsed()) : s.off;
    }
    if (section && s.held == false)
    {
        standEnd(FingerFlip, false);             // a tapped one is this section's
        return false;
    }
    if (section)
        return s.now = false;                    // a section's first beat is its own; under his finger it goes on from the next
    if (s.off >= 0.0)
    {
        standEnd(FingerFlip, false);
        return false;
    }
    s.now = s.held && s.fell ? s.now == false : true;
    s.fell = true;
    return s.now;
}

QSet<QString> TrackControl::flipped(const QSet<QString> &own) const
{
    // the lamp types that rest, those that are on tonight. Where everything plays, one laser type alone is the other side of
    // it. Never both laser types, and the Minis with the others
    QSet<QString> has;
    for (const QString &group : own)
        has.insert(e->r707TypeOf(group));
    // those he may play by hand (the animation laser has a switch of its own for that)
    auto may = [this](const QString &group) {
        return std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [this, &group](const Lamp &p) { return p.group == group && lampOn(p); }); };
    QStringList types;
    const QStringList tonight = e->r707Types(true);
    for (const QString &type : tonight)
        if (std::any_of(e->m_groupOrder.constBegin(), e->m_groupOrder.constEnd(), [this, &type, &may](const QString &g) { return e->r707TypeOf(g) == type && may(g); }))
            types << type;
    const QString bars = QStringLiteral("bars"), laser = QStringLiteral("laser");
    QStringList rest;
    for (const QString &type : types)
        if (has.contains(type) == false)
            rest << type;
    if (rest.isEmpty())
        rest = types.contains(bars) ? QStringList(bars) : types.contains(laser) ? QStringList(laser) : QStringList();
    else if (rest.contains(bars) && rest.contains(laser))
        rest.removeAll(has.contains(QStringLiteral("strobes")) || has.count() <= 1 ? laser : bars);
    if (rest.isEmpty())
        return own;                              // there is nothing else
    QSet<QString> out;
    for (const QString &group : std::as_const(e->m_groupOrder))
    {
        const QString type = e->r707TypeOf(group);
        if (may(group) && (type.isEmpty() ? e->smallWash(group) && own.contains(group) == false : rest.contains(type)))
            out.insert(group);
    }
    return out;
}

/* =====================================================================
 *  SPOTS: places he has kept - a table, the bar, the DJ
 * ===================================================================== */

#define CONTROL_SPOTS_KEY QStringLiteral("trackengine/control-spots")

QVector<TrackControl::Spot> &TrackControl::spotList() const
{
    if (m_spotsRead == false)
    {
        m_spotsRead = true;
        const QStringList rows = QSettings().value(CONTROL_SPOTS_KEY).toStringList();
        for (const QString &row : rows)
        {
            const QStringList v = row.split(QLatin1Char(' '));
            Spot s;
            bool ok[3] = { false, false, false };
            s.n = v.value(0).toInt(&ok[0]);
            s.x = v.value(1).toDouble(&ok[1]);
            s.y = v.value(2).toDouble(&ok[2]);
            const bool twice = std::any_of(m_spots.constBegin(), m_spots.constEnd(), [&s](const Spot &o) { return o.n == s.n; });
            if (ok[0] && ok[1] && ok[2] && s.n >= 1 && s.n <= CONTROL_SPOTS && twice == false && std::isfinite(s.x) && std::isfinite(s.y))
            {
                s.x = qBound(0.0, s.x, 1.0);
                s.y = qBound(0.0, s.y, 1.0);
                m_spots.append(s);
            }
        }
    }
    return m_spots;
}

void TrackControl::spotsKeep() const
{
    QStringList rows;
    for (const Spot &s : std::as_const(m_spots))
        rows << QStringLiteral("%1 %2 %3").arg(s.n).arg(s.x, 0, 'f', 4).arg(s.y, 0, 'f', 4);
    QSettings().setValue(CONTROL_SPOTS_KEY, rows);
}

QVariantList TrackControl::spots() const
{
    QVariantList out;
    for (const Spot &s : std::as_const(spotList()))
    {
        QVariantMap m;
        m.insert(QStringLiteral("n"), s.n);
        m.insert(QStringLiteral("x"), s.x);
        m.insert(QStringLiteral("y"), s.y);
        m.insert(QStringLiteral("state"), m_spot.on == false || m_spot.n != s.n ? 0 : m_spot.off >= 0.0 ? 2 : 1);
        out << m;
    }
    return out;
}

int TrackControl::spotKeep(qreal x, qreal y)
{
    if (std::isfinite(x) == false || std::isfinite(y) == false)
        return 0;
    QVector<Spot> &list = spotList();
    if (list.count() >= CONTROL_SPOTS)
    {
        emit e->controlSpotsFull();
        return 0;
    }
    Spot s;
    s.n = 1;
    for (int k = 0; k < list.count(); k++)
        if (std::any_of(list.constBegin(), list.constEnd(), [&s](const Spot &o) { return o.n == s.n; }))
            s.n++;
    s.x = qBound(0.0, x, 1.0);
    s.y = qBound(0.0, y, 1.0);
    list.append(s);
    spotsKeep();
    log(QStringLiteral("spot-keep:%1").arg(s.n));
    tell(false);
    return s.n;
}

void TrackControl::spotMove(int n, qreal x, qreal y)
{
    if (std::isfinite(x) == false || std::isfinite(y) == false)
        return;
    x = qBound(0.0, x, 1.0);
    y = qBound(0.0, y, 1.0);
    for (Spot &s : spotList())
    {
        if (s.n != n || (qAbs(s.x - x) < 0.0002 && qAbs(s.y - y) < 0.0002))
            continue;
        s.x = x;
        s.y = y;
        spotsKeep();
        if (m_spot.on && m_spot.n == n)
        {
            m_spot.x = x;
            m_spot.y = y;
            frame();
        }
        tell(false);
    }
}

void TrackControl::spotDrop(int n)
{
    QVector<Spot> &list = spotList();
    for (int i = int(list.count()) - 1; i >= 0; i--)
        if (list.at(i).n == n)
        {
            spotGo(n, false);
            list.removeAt(i);
            spotsKeep();
            log(QStringLiteral("spot-drop:%1").arg(n));
            tell(false);
        }
}

void TrackControl::spotGo(int n, bool on)
{
    const qint64 now = e->m_clock.elapsed();
    if (on == false)
    {
        if (m_spot.on == false || m_spot.n != n || m_spot.off >= 0.0)
            return;
        m_spot.off = played(now);
        if (stalled(now))
            m_spot.on = false;
        log(QStringLiteral("spot-off"));
        frame();
        tell(false);
        return;
    }
    if (m_spot.on && m_spot.n == n)
    {
        m_spot.off = -1.0;
        tell(false);
        return;
    }
    for (const Spot &s : std::as_const(spotList()))
    {
        if (s.n != n || ready() == false)
            continue;
        wake();
        touched3();                              // TRACK_APP_HANDS_R714
        m_spot.on = true;
        m_spot.n = n;
        m_spot.x = s.x;
        m_spot.y = s.y;
        m_spot.at = played(now);
        m_spot.ms = now;
        m_spot.off = -1.0;
        m_spot.heads.clear();                    // (the nearest three, chosen when the heads are turned)
        m_land.on = false;
        frame();
        log(QStringLiteral("spot:%1").arg(n));
        tell(false);
        return;
    }
}

/* =====================================================================
 *  DRAW: his line, run by the seven heads
 * ===================================================================== */

bool TrackControl::draw(const QVariantList &points, int ms)
{
    const qint64 now = e->m_clock.elapsed();
    bool made = false;
#if CONTROL_LINES && CONTROL_AIMS
    TrackHeads *heads = e->m_r712Heads;
    if (ready() && stalled(now) == false && heads != nullptr && heads->knows() && points.count() >= 4 && beatMs() > 0.0)
    {
        wake();
        const int count = qMin(400, int(points.count()) / 2);
        QVector<double> xy(2 * count);
        for (int i = 0; i < count; i++)
        {
            // (a stroke with more places than that: every second, third ... of them, and always the last)
            const int from = count < 2 ? 0 : int(qint64(i) * (points.count() / 2 - 1) / (count - 1));
            xy[2 * i] = points.at(2 * from).toDouble();
            xy[2 * i + 1] = points.at(2 * from + 1).toDouble();
        }
        int rig[TRACK_FIG_HEADS];
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
        {
            rig[i] = 0;
            for (const Lamp &p : std::as_const(m_lamps))
                if (p.kind == Heads && p.dmx == trackFigRow(i))
                    rig[i] = p.dmx;
        }
        TrackLine l;
        if (trackLineMake(&l, xy.constData(), count, qreal(qBound(0, ms, 60000)) / beatMs(), beatMs(), rig))
        {
            made = true;
            m_line.on = true;
            m_line.off = -1.0;
            m_line.at = played(now);
            m_line.beats = l.beats;
            m_line.from = l.from;
            m_line.closed = l.closed;
            m_way.reset(new TrackLine(l));
            QVariantList way;
            for (int i = 0; i < TRACK_LINE_POINTS; i++)
            {
                double x = 0.0, y = 0.0;
                trackLineMap(l, i, &x, &y);
                way << x << y;
            }
            m_line.points = way;
            m_line.version++;
            heads->line(l, l.from, 1.0 / (l.beats * beatMs()));
            // the line has the light from here: nothing waits for the 1
            m_touch.on = m_touch.down = false;
            m_backBeat = m_backOne = m_backAt = -1.0;
            frame();
            log(QStringLiteral("draw:%1:%2").arg(l.closed ? QStringLiteral("ring") : QStringLiteral("line")).arg(l.beats));
            tell(true);
            tell(false);
        }
    }
#else
    Q_UNUSED(points);
    Q_UNUSED(ms);
    Q_UNUSED(now);
#endif
    if (made == false && m_touch.on && m_touch.down && m_touch.two && m_touch.hand == m_hand)
        touchGone(2);
    return made;
}

void TrackControl::drawStop()
{
    if (m_line.on == false || m_line.off >= 0.0)
        return;
    m_line.off = played(e->m_clock.elapsed());
    if (stalled(e->m_clock.elapsed()))
        lineEnd();
    log(QStringLiteral("draw-off"));
    tell(false);
}

void TrackControl::lineEnd()
{
    if (m_line.on == false)
        return;
    m_line.on = false;
    m_line.off = -1.0;
    lineHome();                                  // TRACK_APP_CONTROLSTART_R719
#if CONTROL_LINES
    if (e->m_r712Heads != nullptr)
        e->m_r712Heads->lineOff();               // the heads glide back to the engine's own picture
#endif
}

qreal TrackControl::lineRound() const { return m_line.from + (played(e->m_clock.elapsed()) - m_line.at) / qMax(1, m_line.beats); }

QVariantMap TrackControl::figure() const
{
    QVariantMap m;
    if (m_line.on)
    {
        m.insert(QStringLiteral("points"), m_line.points);
        m.insert(QStringLiteral("closed"), m_line.closed);
        m.insert(QStringLiteral("beats"), m_line.beats);
        m.insert(QStringLiteral("state"), m_line.off >= 0.0 ? 2 : 1);
    }
    return m;
}

qreal TrackControl::figurePos() const
{
#if CONTROL_LINES
    if (m_line.on && m_way.isNull() == false)
    {
        const qreal on = trackLineOn(*m_way, lineRound(), -1);
        return m_line.closed ? on - std::floor(on) : qBound(0.0, on, 1.0);
    }
#endif
    return 0.0;
}

qreal TrackControl::lineLight(qreal in) const
{
    // his line is seen all the time, and pumps with the kick where there is one; in the music's own dark it is dark
    if (e->m_autoDark)
        return 0.0;
    return quiet() ? CONTROL_LINE_BREAK : CONTROL_LINE_LOW + (1.0 - CONTROL_LINE_LOW) * std::exp(-2.2 * in);
}

/* =====================================================================
 *  LIFT: the height of the finger is the height of the beams
 * ===================================================================== */

void TrackControl::lift(qreal height, bool down)
{
    const qint64 now = e->m_clock.elapsed();
    const bool button = m_hand == HandButton;
    if (std::isfinite(height) == false)
        return;
    height = qBound(0.0, height, 1.0);
    if (down == false)
    {
        if (lifted(FingerLift, button) == false || m_lift.on == false || m_lift.down == false)
            return;
        liftFall();
        return;
    }
    const bool fresh = pressed(FingerLift, button);
    if (m_lift.on && (m_lift.down || fresh))
    {
        const bool was = m_lift.down;
        m_lift.p = height;
        m_lift.down = true;
        frame();
        if (was == false)
            tell(false);
        return;
    }
    if (fresh == false || ready() == false)
        return;                                  // it fell by itself, on the drop: not again before he lifts his finger
    wake();
    touched3();                                  // TRACK_APP_HANDS_R714
    m_lift.on = m_lift.down = true;
    m_lift.p = height;
    m_lift.q = 0.0;
    m_lift.ms = now;
    m_lift.drop = false;
    m_lift.sides.clear();
    m_land.on = false;
    frame();
    log(QStringLiteral("lift"));
    tell(true);
    tell(false);
}

void TrackControl::liftFall()
{
    const qint64 now = e->m_clock.elapsed();
    m_lift.down = false;
    m_lift.from = m_lift.q;
    m_lift.end = m_beats + 4 - m_inBar;          // the next 1, with time to fall
    while (m_lift.end - played(now) < 1.5)
        m_lift.end += 4.0;
    if (stalled(now))
        m_lift.on = false;
    frame();
    tell(true);
    tell(false);
}

void TrackControl::liftKnob(qreal v)
{
    // a knob is a finger that lets go at the bottom. (It says so once: a button's hand.) When the beams have fallen by
    // themselves, on the drop, it has to be down there once before it lifts again
    const int hand = m_hand;
    const bool up = v > 0.004;
    m_hand = HandButton;
    if (up == false)
        lift(m_lift.p, false);
    else if (m_lift.on || m_knobUp == false)
        lift(v, true);
    m_knobUp = up;
    m_hand = hand;
}

/* =====================================================================
 *  POUR: a colour runs out from where he let it go and has reached every lamp on the 1. The engine's picture goes on in it
 * ===================================================================== */

void TrackControl::pour(const QString &colour, qreal x, qreal y)
{
    const qint64 now = e->m_clock.elapsed();
    if (TrackEngine::r711Banned(colour) || e->m_palette.contains(colour) == false)
    {
        emit e->colourRejected(colour);
        return;
    }
    if (e->m_overrideSet.isEmpty())
    {
        m_ownHue = e->m_colour;                  // what the room wears by itself: pourBack() gives it back
        m_ownFrom = m_section;
    }
    if (ready() == false || stalled(now) || starts() || std::isfinite(x) == false || std::isfinite(y) == false)       // (R719: the start scene wears it as from a tile)
    {
        tiles(QStringList(colour));              // no beat to run on: the colour is there at once
        return;
    }
    wake();
    pourRun(colour, x, y);
}

void TrackControl::pourBack()
{
    // a tap on the gold colour: the room has its own colours again, and they run out from the DJ to the 1. The engine wears
    // them from now; the lamps they have not reached yet keep his colour on top (inkRun takes it off them one by one)
    const qint64 now = e->m_clock.elapsed();
    if (e->m_overrideSet.isEmpty())
        return;
    // (AUTO leaves the room in his colour until the engine picks its next one, which can be the rest of the section: a tap that
    // shows nothing. So the engine wears what it wore before he poured; not known, or of another section and his: another of its own)
    QString own = m_ownFrom == m_section || e->m_overrideSet.contains(m_ownHue) == false ? m_ownHue : QString();
    if (e->m_palette.contains(own) == false || TrackEngine::r711Banned(own) || own == QLatin1String("white"))
    {
        own.clear();
        for (const QString &c : std::as_const(e->m_palette))
            if (own.isEmpty() && c != QLatin1String("white") && TrackEngine::r711Banned(c) == false && e->m_overrideSet.contains(c) == false)
                own = c;
    }
    if (starts() && e->m_palette.contains(QStringLiteral("red")))
        own = QStringLiteral("red");             // TRACK_APP_CONTROLSTART_R719: the start scene's own (setStartScene())
    if (own.isEmpty() == false)
        e->m_colour = own;
    if (ready() == false || stalled(now) || starts())
    {
        m_pours.clear();
        inkClear();
        tiles(QStringList());
        return;
    }
    wake();
    for (const Lamp &p : std::as_const(m_lamps))
    {
        if (p.kind == Laser)
            continue;
        Ink &ink = m_ink[p.fixture];
        if (ink.colour.isEmpty())
            ink.colour = hue(p.group);
        ink.id = 0;
        ink.start = -1000.0;                     // (whatever comes takes it)
        ink.at = qMin(ink.at, played(now) - 4.0);
    }
    m_pours.clear();
    m_inkTwo = false;
    m_inkDrop = -1.0;
    tiles(QStringList());
    pourRun(QString(), 0.5, 0.02);
}

void TrackControl::pourTile(const QString &colour, bool on)
{
    // TRACK_APP_COLOURS_R727: AUTO and the tiles stand beside the room now, and a colour is up to seven beats on its way. AUTO tapped meanwhile
    // was undone when it was through, and so was a tile: the newest hand wins. AUTO stops it, a tile put on stays on with it
    if (m_tiling || starts() || std::none_of(m_pours.constBegin(), m_pours.constEnd(), [](const Pour &p) { return p.done < 0.0 && p.colour.isEmpty() == false; }))
        return;
    m_beside.removeAll(colour);
    if (colour.isEmpty() == false)
    {
        if (on)
            m_beside << colour;
        return;
    }
    m_beside.clear();
    m_pours.clear();
    inkClear();
    log(QStringLiteral("pour-end:auto"));
    tell(true);
    tell(false);
}

void TrackControl::pourRun(const QString &colour, qreal x, qreal y)
{
    const qint64 now = e->m_clock.elapsed();
    if (std::none_of(m_pours.constBegin(), m_pours.constEnd(), [](const Pour &p) { return p.done < 0.0; }))
        m_beside.clear();
    // (one that takes his colours back stops where it is when he pours another)
    for (int i = int(m_pours.count()) - 1; i >= 0; i--)
        if (m_pours.at(i).colour.isEmpty())
            m_pours.removeAt(i);
    Pour p;
    p.id = ++m_pourId;
    p.colour = colour;
    p.x = qBound(0.0, x, 1.0);
    p.y = qBound(0.0, y, 1.0);
    p.at = played(now);
    p.end = m_beats + 4 - m_inBar;
    while (p.end - p.at < CONTROL_POUR_LEAST)
        p.end += 4.0;
    for (const Lamp &lamp : std::as_const(m_lamps))
        p.reach = qMax(p.reach, reach(lamp.x, lamp.y, p.x, p.y));
    m_pours.append(p);
    while (m_pours.count() > 6)
        m_pours.removeFirst();
    frame();
    log(colour.isEmpty() ? QStringLiteral("pour-back") : QStringLiteral("pour:") + colour);
    emit e->controlPoured(colour, p.x, p.y, p.reach, int((p.end - p.at) * beatMs()));
    tell(true);
    tell(false);
}

void TrackControl::tiles(const QStringList &colours)
{
    // the colours he has poured, as if he had tapped the tiles - but nothing is learned from it
    m_tiling = true;
    const bool was = m_landing;
    m_landing = true;                            // (WAIT FOR does not catch it)
    if (colours.count() < 2)
        e->setColourOverride(colours.value(0));
    else
    {
        e->setColourOverride(QString());
        for (const QString &c : colours)
            e->toggleColourOverride(c);
    }
    m_landing = was;
    m_tiling = false;
}

QStringList TrackControl::inkColours() const
{
    QStringList out;
    for (const Lamp &p : m_lamps)
    {
        const auto it = m_ink.constFind(p.fixture);
        if (it != m_ink.constEnd() && it.value().colour.isEmpty() == false && out.contains(it.value().colour) == false)
            out << it.value().colour;
    }
    return out;
}

void TrackControl::inkClear()
{
    m_ink.clear();
    m_inkSet.clear();
    m_inkTwo = false;
    m_inkDrop = -1.0;
}

QVariantList TrackControl::pours() const
{
    QVariantList out;
    const qreal at = played(e->m_clock.elapsed());
    for (const Pour &p : m_pours)
    {
        QVariantMap m;
        m.insert(QStringLiteral("id"), p.id);
        m.insert(QStringLiteral("colour"), p.colour);
        m.insert(QStringLiteral("x"), p.x);
        m.insert(QStringLiteral("y"), p.y);
        m.insert(QStringLiteral("reach"), p.reach);
        m.insert(QStringLiteral("at"), qBound(0.0, (at - p.at) / (p.end - p.at), 1.0));
        out << m;
    }
    return out;
}

void TrackControl::inkRun(qreal at)
{
    // which lamps a colour has reached. Two that began close together: each lamp is the nearest's; else the newer one's
    for (const Pour &p : std::as_const(m_pours))
    {
        if (p.done >= 0.0)
            continue;
        const qreal r = qBound(0.0, (at - p.at) / (p.end - p.at), 1.0) * p.reach * 1.02;
        for (const Lamp &lamp : std::as_const(m_lamps))
        {
            const qreal d = reach(lamp.x, lamp.y, p.x, p.y);
            if (d > r)
                continue;
            const auto it = m_ink.constFind(lamp.fixture);
            if (it != m_ink.constEnd() && (it.value().colour.isEmpty() == false || it.value().id == p.id)
                && (it.value().id == p.id || (qAbs(it.value().start - p.at) < CONTROL_POUR_SHARE ? it.value().away <= d : it.value().id > p.id)))
                continue;
            Ink ink;
            ink.colour = p.colour;
            ink.id = p.id;
            ink.at = at;
            ink.start = p.at;
            ink.away = d;
            m_ink.insert(lamp.fixture, ink);
        }
    }
}

/* =====================================================================
 *  The engine's side: the section, the beat, the frame
 * ===================================================================== */

void TrackControl::top2(bool turned)
{
    // just before a beat is drawn (its number is m_beats + 1)
    if (m_owed.isEmpty() == false && ready() && starts() == false)
    {
        const QStringList owed = m_owed;         // poured, and the track changed before it was through
        m_owed.clear();
        inkClear();
        tiles(owed);
    }
    bool through = false;
    for (Pour &p : m_pours)
        if (p.done < 0.0 && m_beats + 1 >= p.end - 0.01)
        {
            inkRun(p.end);
            p.done = m_beats + 1;
            if (p.colour.isEmpty())
            {
                m_inkDrop = m_beats + 1 + CONTROL_POUR_KEEP;     // his colours are off all of them: the last crest rings out
                m_logs << QStringLiteral("pour-land:auto");
            }
            else
                through = true;
        }
    if (through)
    {
        QStringList all = inkColours();
        QString last;
        for (const Pour &p : std::as_const(m_pours))
            if (p.done >= 0.0 && all.contains(p.colour))
                last = p.colour;
        if (last.isEmpty())
            last = all.value(all.count() - 1);   // (the one that is through now got no lamp: another was nearer everywhere)
        all.removeAll(last);
        bool beside = false;                     // TRACK_APP_COLOURS_R727: a tile of his besides: the engine mixes them, no lamp keeps one
        for (const QString &c : std::as_const(m_beside))
            if (c != last && all.contains(c) == false)
            {
                all.append(c);
                beside = true;
            }
        all.append(last);                        // the newest leads
        tiles(all);
        m_inkSet = e->m_overrideSet;
        m_inkTwo = beside == false && all.count() > 1 && m_inkSet.count() > 1;
        m_inkDrop = m_inkTwo ? -1.0 : m_beats + 1 + CONTROL_POUR_KEEP;
        m_logs << QStringLiteral("pour-land:") + all.join(QLatin1Char('+'));
    }
    const bool runs = std::any_of(m_pours.constBegin(), m_pours.constEnd(), [](const Pour &p) { return p.done < 0.0; });
    if (m_inkTwo && runs == false && e->m_overrideSet != m_inkSet)
        inkClear();                              // AUTO or a tapped tile: the whole room again
    if (turned == false)
        return;
    // a new section: what stands by a tap is over, a finger that is still there keeps what it holds. Not under BLACKOUT: there is
    // no look to go back to, what he plays there goes on (what waits for the 1 is over on it as always). FLIP is the engine's
    // lamps, unseen there: it ends with its section (flipNow)
    const bool goesOn = empty();
    for (int what : { int(FingerCrowd), int(FingerRoof) })
        if (standOf(what).on && ((standOf(what).held == false && goesOn == false && fresh(standOf(what).at) == false) || standOf(what).off >= 0.0))      // (R725)
        {
            m_section2 = true;                   // (it lands when the beat is drawn)
            standEnd(what, false);
            m_logs << standName(what) + QStringLiteral("-end:section");
        }
    if (m_line.on && ((goesOn == false && fresh(m_line.at) == false) || m_line.off >= 0.0))
    {
        lineEnd();
        m_logs << QStringLiteral("draw-end:section");
    }
    if (m_spot.on && ((goesOn == false && fresh(m_spot.at) == false) || m_spot.off >= 0.0))
    {
        // (Tobias 12-25: "indtil man selv de-aktivere dem, eller sektionen skifter": a SPOT too. Its dot stays: one tap and it is
        // there again)
        m_section2 = true;
        m_spot.on = false;
        m_logs << QStringLiteral("spot-end:section");
    }
    if (m_lift.on && (m_lift.down == false || (isDrop(m_state) && goesOn == false)))
    {
        m_logs << (isDrop(m_state) && m_lift.down ? QStringLiteral("lift-end:drop") : QStringLiteral("lift-end:1"));
        m_section2 = true;
        m_lift.drop = isDrop(m_state);
        m_lift.on = m_lift.down = false;
    }
}

void TrackControl::beat2(int beatInBar)
{
    // the beat is drawn: what lands on it lands here
    const qreal at = m_beats;
    const bool one = beatInBar == 0;
    auto over = [&](qreal since, qreal least) { return since >= 0.0 && ((one && at - since >= least) || at - since > 8.0); };
    if (m_section2)
    {
        m_section2 = false;
        landBack();
        m_land.soft = m_land.soft && m_lift.drop == false;
    }
    m_lift.drop = false;
    for (int what : { int(FingerCrowd), int(FingerRoof) })
        if (standOf(what).on && over(standOf(what).off, 0.2))
            standEnd(what, true);
    if (m_spot.on && over(m_spot.off, 0.25))
    {
        m_spot.on = false;
        landBack();
    }
    if (m_lift.on && m_lift.down == false && ((one && at >= m_lift.end - 0.5) || at > m_lift.end + 4.0))
    {
        m_lift.on = false;
        landBack();
        log(QStringLiteral("lift-end:1"));
    }
    if (m_line.on && over(m_line.off, 0.25))
        lineEnd();
#if CONTROL_LINES
    if (m_line.on && e->m_r712Heads != nullptr && beatMs() > 0.0)
        e->m_r712Heads->linePhase(lineRound(), 1.0 / (m_line.beats * beatMs()));
#endif
    for (int i = int(m_pours.count()) - 1; i >= 0; i--)
        if (m_pours.at(i).done >= 0.0 && at - m_pours.at(i).done > 1.2)
            m_pours.removeAt(i);
    if (m_inkDrop >= 0.0 && at >= m_inkDrop && std::none_of(m_pours.constBegin(), m_pours.constEnd(), [](const Pour &p) { return p.done < 0.0; }))
        inkClear();                              // the engine wears it itself now
    if (m_inkTwo && m_awake == false && ready() && starts() == false)
        wake();                                  // another track: his two colours go on
}

void TrackControl::frame2(qint64 now)
{
    const qreal dt = m_frame2Ms < 0 ? 0.01 : qBound(0.0, qreal(now - m_frame2Ms) / 1000.0, 0.1);
    m_frame2Ms = now;
    const qreal at = played(now);
    // a finger or a phone that is gone
    for (int what : { int(FingerCrowd), int(FingerRoof), int(FingerFlip) })
        if (standOf(what).on && standOf(what).held && holding(what) == false)
            stand(what, false, false);
    if (m_lift.on && m_lift.down && holding(FingerLift) == false)
        lift(m_lift.p, false);
    if (stalled(now))
    {
        // the deck stands still: his light on people stays (the DJ has taken the music away: that is its moment), what waited
        // for the 1 is over now
        for (int what : { int(FingerCrowd), int(FingerRoof) })
            if (standOf(what).on && standOf(what).off >= 0.0)
                standEnd(what, false);
        if (m_spot.on && m_spot.off >= 0.0)
            m_spot.on = false;
        if (m_line.on && m_line.off >= 0.0)
            lineEnd();
        if (m_lift.on && m_lift.down == false)
            m_lift.on = false;
#if CONTROL_LINES
        if (m_line.on && e->m_r712Heads != nullptr)
            e->m_r712Heads->linePhase(lineRound(), 0.0);
#endif
    }
    if (m_lift.on)
    {
        if (m_lift.down)
            m_lift.q += qBound(-1000.0 * dt / CONTROL_LIFT_MS, m_lift.p - m_lift.q, 1000.0 * dt / CONTROL_LIFT_MS);
        else
        {
            // falling: gently off, then evenly, and on the floor on the 1 - the heads too, so never faster than they are
            const qreal soft = 0.26, most = 1.0 / (1.0 - soft / 2.0);
            const qreal beats = qMax(CONTROL_LIFT_FALL, 1000.0 * m_lift.from * CONTROL_LIFT_TOP * most / CONTROL_LIFT_SPEED
                                                            / (beatMs() > 0.0 ? beatMs() : 500.0));
            const qreal u = qBound(0.0, 1.0 - (m_lift.end - at) / beats, 1.0);
            m_lift.q = qMin(m_lift.q, m_lift.from * (1.0 - (u < soft ? u * u / (2.0 * soft) : u - soft / 2.0) * most));
        }
    }
    inkRun(at);
    mirrors2(now, dt);
    // two poured colours alone need no hundred frames a second
    m_onlyInk = true;
    const bool more = playing();
    m_onlyInk = false;
    const int every = more ? 10 : 40;
    if (m_timer.interval() != every)
        m_timer.setInterval(every);
}

bool TrackControl::stood() const { return m_crowd.on || m_roof.on || m_lift.on || m_spot.on; }

bool TrackControl::plays2() const
{
    if (m_crowd.on || m_roof.on || m_lift.on || m_spot.on || m_line.on || m_section2)
        return true;
    // (TRACK_APP_CONTROLSTART_R719: over the start scene CONTROL has them as long as it is awake for something else: until they are at home)
    const bool over2 = starts();
    if (std::any_of(m_mirrors2.constBegin(), m_mirrors2.constEnd(), [over2](const Mirror &m) { return m.on && (over2 == false || qAbs(m.now - m.home) > 1.0); }) || barsBack())
        return true;
    if (std::any_of(m_pours.constBegin(), m_pours.constEnd(), [](const Pour &p) { return p.done < 0.0; }))
        return true;
    return m_ink.isEmpty() == false && (m_onlyInk == false || m_inkTwo == false) && starts() == false;       // (R719: they rest there: under())
}

bool TrackControl::runs2() const { return m_crowd.on || m_roof.on || m_lift.on || m_spot.on || m_line.on || m_flip.on || runs3(); }

QString TrackControl::running() const
{
    return m_count.state != CountOff ? QStringLiteral("MIDNIGHT")            // TRACK_APP_MIDNIGHT_R717
         : m_loopL > 0 ? QStringLiteral("AGAIN") : m_ball.on ? QStringLiteral("BALL") : m_crowd.on ? QStringLiteral("CROWD")
         : m_roof.on ? QStringLiteral("ROOF") : m_spot.on ? QStringLiteral("SPOT") : m_line.on ? QStringLiteral("DRAW")
         : m_lift.on ? QStringLiteral("LIFT") : m_flip.on ? QStringLiteral("FLIP") : running3();
}

/* ---- r23/GIVEBACK.md (Tobias 12-25: "man skal kunne trykke på en knap igen for at give looket tilbage til rummets look") ---- */

QVariantList TrackControl::going() const
{
    // everything of his that goes on by itself, in running()'s order: 1 it runs, 2 it waits for the beat it is given back on
    QVariantList out;
    auto add = [&out](const QString &what, bool on, bool leaves) {
        if (on == false)
            return;
        QVariantMap m;
        m.insert(QStringLiteral("what"), what);
        m.insert(QStringLiteral("state"), leaves ? 2 : 1);
        out << m;
    };
    add(QStringLiteral("MIDNIGHT"), m_count.state != CountOff, m_count.state == CountArmed);     // TRACK_APP_MIDNIGHT_R717: armed, it blinks
    add(QStringLiteral("AGAIN"), m_loopL > 0 || m_restKinds.isEmpty() == false, m_loopL <= 0);
    add(QStringLiteral("BALL"), m_ball.on, m_ball.leaving);
    add(QStringLiteral("CROWD"), m_crowd.on, m_crowd.off >= 0.0);
    add(QStringLiteral("ROOF"), m_roof.on, m_roof.off >= 0.0);
    add(QStringLiteral("SPOT"), m_spot.on, m_spot.off >= 0.0);
    add(QStringLiteral("DRAW"), m_line.on, m_line.off >= 0.0);
    add(QStringLiteral("LIFT"), m_lift.on, m_lift.down == false);
    add(QStringLiteral("FLIP"), m_flip.on, m_flip.off >= 0.0);
    going3(&out);                                // TRACK_APP_HANDS_R714
    return out;
}

void TrackControl::end(const QString &what)
{
    // a tap on what runs: the room has its look back on the next 1 (FLIP on the next beat). One more while it waits: at once
    const QVariantList all = going();
    for (const QVariant &v : all)
    {
        const QVariantMap m = v.toMap();
        const QString name = m.value(QStringLiteral("what")).toString();
        if ((what != QLatin1String("ALL") && what != name) || end3(name))
            continue;                            // (end3(): it was one of page 3's, TRACK_APP_HANDS_R714)
        const bool atOnce = m.value(QStringLiteral("state")).toInt() == 2;
        const int stands = name == QLatin1String("CROWD") ? int(FingerCrowd) : name == QLatin1String("ROOF") ? int(FingerRoof)
                         : name == QLatin1String("FLIP") ? int(FingerFlip) : -1;
        if (stands >= 0)
        {
            Stand &s = standOf(stands);
            s.held = false;                      // (also from under another hand: the same finger does not start it again)
            s.off = played(e->m_clock.elapsed());
            log(standName(stands) + QStringLiteral("-off"));
            if (atOnce || stalled(e->m_clock.elapsed()))
                standEnd(stands, false);
        }
        else if (name == QLatin1String("AGAIN"))
        {
            if (atOnce)
                m_restKinds.clear();
            else
                again();
        }
        else if (name == QLatin1String("MIDNIGHT"))
            countOff(QStringLiteral("chip"));    // TRACK_APP_MIDNIGHT_R717
        else if (name == QLatin1String("BALL"))
            ball();                              // (it knows both)
        else if (name == QLatin1String("SPOT"))
        {
            if (atOnce)
                m_spot.on = false;
            else
                spotGo(m_spot.n, false);
        }
        else if (name == QLatin1String("DRAW"))
        {
            if (atOnce)
                lineEnd();
            else
                drawStop();
        }
        else if (name == QLatin1String("LIFT"))
        {
            if (atOnce)
                m_lift.on = false;
            else
                liftFall();
        }
    }
    frame();
    tell(false);
}

void TrackControl::giveBack2()
{
    // ALL AUTO: over on the 1 (FLIP on the next beat), as if he had tapped each of them off. The dots stay
    for (int what : { int(FingerCrowd), int(FingerRoof), int(FingerFlip) })
        if (standOf(what).on && standOf(what).off < 0.0)
        {
            standOf(what).held = false;
            standOf(what).off = played(e->m_clock.elapsed());
        }
    if (m_spot.on)
        spotGo(m_spot.n, false);
    drawStop();
    m_pours.clear();
    if (m_ink.isEmpty() == false && m_inkTwo == false)
        inkClear();                              // (two that stand go when the tiles do)
    tell(false);
}

void TrackControl::stop2(const QString &why)
{
    // SHOW OFF, LAST TRACK, ENERGY 0, another track: all of it, at once. A colour that is still running is his choice all the
    // same: it is there when the next track begins
    if (why == QLatin1String("track"))
        for (const Pour &p : std::as_const(m_pours))
            if (p.done < 0.0)
                m_owed = QStringList(p.colour);
    m_crowd = Stand();
    m_roof = Stand();
    m_flip = Stand();
    m_buttons2.clear();
    m_spot.on = false;
    m_lift.on = m_lift.down = m_lift.drop = false;
    m_section2 = false;
    lineEnd();
    m_pours.clear();
    if (m_inkTwo == false)
        inkClear();
    m_frame2Ms = -1;
}

void TrackControl::off2()
{
    // letGo(): the DMX is the engine's own again
    MasterTimer *timer = e->m_doc != nullptr ? e->m_doc->masterTimer() : nullptr;
    for (Mirror &m : m_mirrors2)
    {
        Function *f = m.on && timer != nullptr ? e->m_doc->function(m.scene) : nullptr;
        if (f != nullptr)
            f->unFlash(timer);
        m.on = false;
    }
    startStands();                               // TRACK_APP_CONTROLSTART_R719
    m_barsMine.clear();
    m_barsBack.clear();
    for (Lamp &p : m_lamps)
        p.tint.clear();
}

QString TrackControl::told2() const
{
    QString now = QStringLiteral("|%1%2%3%4|%5|%6|%7|%8|").arg(standState(FingerCrowd)).arg(standState(FingerRoof)).arg(standState(FingerFlip))
          .arg(m_flip.now ? 1 : 0).arg(liftState()).arg(m_line.on ? m_line.version : 0).arg(m_line.off >= 0.0 ? 1 : 0).arg(m_pours.count());
    for (const Spot &s : std::as_const(m_spots))
        now += QStringLiteral("%1:%2:%3,").arg(s.n).arg(s.x, 0, 'f', 4).arg(s.y, 0, 'f', 4);
    now += QStringLiteral("|%1|%2|%3%4").arg(m_spot.on ? m_spot.n : 0).arg(m_spot.off >= 0.0 ? 1 : 0).arg(m_ball.leaving ? 1 : 0)
           .arg(m_restKinds.isEmpty() ? 0 : 1);
    return now;
}

/* =====================================================================
 *  The light
 * ===================================================================== */

void TrackControl::under(qreal at, qreal in)
{
    // over the engine's picture, under everything of his that stands or falls: the colour that runs out, and his line
    const qint64 now = e->m_clock.elapsed();
    for (Lamp &p : m_lamps)
    {
        p.mild = false;
        p.tint.clear();
        if (p.kind == Bars && now < m_barsBack.value(p.group, 0))
            p.m = 0.0;                           // on their way down to where his own BARS aim has them: dark
        const auto it = m_ink.constFind(p.fixture);
        if (it == m_ink.constEnd() || p.kind == Laser || starts())
            continue;                            // (the animation laser's colour is its picture's: it turns with the tiles, on the 1)
        p.tint = it.value().colour;              // (none: his colour has been taken off it, pourBack())
        // the crest: a lamp of the section swells as the colour gets to it, so that he sees it run. Under BLACKOUT every lamp
        // does: the colour runs out over the empty room once as a wave of light, and it is black again
        const qreal since = at - it.value().at;
        if ((e->m_blackout || e->m_cast.contains(p.group)) && e->m_autoDark == false && soloed(p) == false && since < 4.0)
        {
            const qreal v = 0.95 * std::exp(-1.1 * qMax(0.0, since));
            if (v > 0.05 && v > p.l)
            {
                p.l = v;
                if (p.tint.isEmpty() == false)
                    p.colour = p.tint;
                p.mild = true;
            }
        }
    }
    if (m_line.on)
    {
        const qreal v = lineLight(in);
        for (Lamp &p : m_lamps)
            if (p.kind == Heads && e->r493DiscoHolds(p.fixture) == false)
            {
                p.m = 0.0;
                p.l = v;
                p.colour = m_hues.value(p.group);
                p.white = m_white;               // TRACK_APP_WHITE_R718
                p.mild = true;
            }
    }
}

void TrackControl::stands(qreal at, qreal in, bool thrown)
{
    // what stands: over the engine's room, under his fingers and his hits
    m_stood.resize(m_lamps.count());
    m_stoodColour.resize(m_lamps.count());
    m_stoodWhite.resize(m_lamps.count());
    std::fill(m_stood.begin(), m_stood.end(), 0.0);
    if (m_dark.on || thrown)
        return;
    const qint64 now = e->m_clock.elapsed();
    const bool chopped = e->m_stutter && e->m_autoDark;      // STUTTER is his hand too
    const bool finger = m_touch.on || m_ghost.on;
    const qreal beatMs = this->beatMs() > 0.0 ? this->beatMs() : 500.0;
    auto put = [](Lamp &p, qreal v, const QString &colour, bool pale) {
        if (v > p.l)
        {
            p.l = v;
            p.colour = colour;
            p.eyes = 0xFF;
            p.white = pale;                      // TRACK_APP_WHITE_R718: his light. The glow of the other heads is the room's
        }
    };
    if (stood())
        for (Lamp &p : m_lamps)
            p.m = p.l = 0.0;
    else if (m_line.on && resting() && finger == false && m_wind.on == false && (m_ball.on && m_ball.lit) == false)
        for (Lamp &p : m_lamps)                  // under a pad the rest is out, but his line runs on
            if (p.kind == Heads && e->r493DiscoHolds(p.fixture) == false)
                put(p, lineLight(in), m_hues.value(p.group), m_white);
    auto there = [this](const Lamp &p) {
        if (m_atFinger.contains(p.fixture))
            return 0.0;                          // the finger's: its light is drawn there
        const Turn *t = turnOf(p.fixture);
        return t == nullptr || t->on == false ? (m_turns.isEmpty() ? 1.0 : 0.0) : t->there;
    };
    if (m_spot.on && m_lift.on == false && m_crowd.on == false)
    {
        const qreal up = qBound(0.0, 1.4 * qreal(now - m_spot.ms) / beatMs, 1.0);
        for (Lamp &p : m_lamps)
        {
            if (p.kind != Heads || e->r493DiscoHolds(p.fixture))
                continue;
            if (m_spot.heads.contains(p.fixture))
            {
                p.m = p.l = 0.0;
                put(p, up * there(p), QStringLiteral(CONTROL_WARM), m_white);
            }
            else if (chopped == false)
                put(p, qMin(qreal(CONTROL_SPOT_REST), glow()), m_hues.value(p.group), false);
        }
    }
    if (m_crowd.on && m_lift.on == false && chopped == false)
    {
        // breathing on a clock of its own: the DJ may have taken the music away altogether
        const qreal b = qreal(now - m_crowd.ms) / beatMs, up = qBound(0.0, 1.1 * b, 1.0);
        const qreal v = up * (1.0 + CONTROL_CROWD_LOW + (1.0 - CONTROL_CROWD_LOW) * std::sin(6.283185307 * b / CONTROL_CROWD_BEATS - 0.5)) / 2.0;
        for (Lamp &p : m_lamps)
            if (p.kind == Heads && e->r493DiscoHolds(p.fixture) == false)
                put(p, v * there(p), QStringLiteral(CONTROL_AMBER), m_white);
    }
    if (m_lift.on && chopped == false)
    {
        const qreal v = quiet() || stalled(now) ? 1.0 : 0.8 + 0.2 * std::exp(-3.0 * in);
        const qreal breath = m_lift.down ? qBound(0.0, (barsLeft(at) - CONTROL_BARS_HOMES) / CONTROL_BARS_BREATH - 0.1, 1.0) : 1.0;     // TRACK_APP_FIX_R716
        const qreal bars = breath * qBound(0.0, (m_lift.q - CONTROL_LIFT_JOIN) / 0.12, 1.0);
        for (Lamp &p : m_lamps)
        {
            if (p.kind == Heads && e->r493DiscoHolds(p.fixture) == false)
                put(p, v * there(p), m_hues.value(p.group), m_white);
            else if (p.kind == Bars && p.home >= 0 && bars > 0.0)
                put(p, v * bars, m_hues.value(p.group), m_white);
        }
    }
    if (m_roof.on && chopped == false)
    {
        // the engine's own roof (r493RoofBeat): whole bars, steady; one bar at a time changes colour, a slow wave out from the
        // DJ and back
        // (TRACK_APP_HANDS_R714: given back it takes a breath before the 1, and the mirrors go home to the engine in it: mirrors2())
        const qreal breath = qBound(0.0, (barsLeft(at) - CONTROL_BARS_HOMES) / CONTROL_BARS_BREATH - 0.1, 1.0);
        const qreal b = qreal(now - m_roof.ms) / beatMs, v = breath * qBound(0.0, 0.70 + 0.30 * energy2(), 1.0);
        const int period = energy2() >= 0.85 ? 16 : energy2() >= 0.70 ? 24 : 32, n = countOf(Bars);
        const qreal run = b - CONTROL_ROOF_FIRST;
        const int wave = run < 0.0 ? -1 : int(run / period);
        const int done = run < 0.0 ? 0 : int(run - wave * period) + 1;
        for (Lamp &p : m_lamps)
        {
            if (p.kind == Bars && p.home >= 0)
            {
                const bool out = wave % 2 == 0;  // the first wave runs out from the DJ and paints the second colour
                const bool reached = wave >= 0 && (out ? p.place : n - 1 - p.place) < done;
                const bool second = wave < 0 ? false : reached ? out : out == false;
                put(p, v, second ? m_others.value(p.group) : m_hues.value(p.group), m_white);
            }
            else if (p.kind == Heads && m_crowd.on == false && m_lift.on == false && m_spot.on == false
                     && e->r493DiscoHolds(p.fixture) == false && soloed(p) == false)
                put(p, CONTROL_ROOF_HEADS, m_hues.value(p.group), false);
        }
    }
    for (int i = 0; i < m_lamps.count(); i++)
        if (stood())
        {
            m_stood[i] = m_lamps.at(i).l;
            m_stoodColour[i] = m_lamps.at(i).colour;
            m_stoodWhite[i] = m_lamps.at(i).white;
        }
    Q_UNUSED(at);
}

void TrackControl::standsAgain()
{
    // his finger's light has just been drawn, everything else put out: what stood goes on beside it
    if (m_touch.on == false && m_ghost.on == false)
        return;
    for (int i = 0; i < m_lamps.count() && i < m_stood.count(); i++)
        if (m_stood.at(i) > m_lamps.at(i).l && atHand(m_lamps.at(i)) == false)           // (TRACK_APP_FOLLOW_R728: not one that his finger has)
        {
            m_lamps[i].l = m_stood.at(i);
            m_lamps[i].colour = m_stoodColour.at(i);
            m_lamps[i].white = m_stoodWhite.at(i);       // TRACK_APP_WHITE_R718
            m_lamps[i].eyes = 0xFF;
        }
}

void TrackControl::inks()
{
    // last: a lamp that has been poured on shows that colour, whatever lights it. Only light on people is warm
    for (Lamp &p : m_lamps)
        if (p.tint.isEmpty() == false && p.white == false && p.colour.startsWith(QLatin1Char('#')) == false)
            p.colour = p.tint;
}

qreal TrackControl::colourOut(const Lamp &p) const
{
    return p.colour.startsWith(QLatin1Char('#')) ? 1.0 : p.white ? whiteOf(p).level : e->colourLevel(p.group);       // (TRACK_APP_WHITE_R718)
}

/* ---- the scenes ---- */

quint32 TrackControl::warmScene(const Lamp &lamp, const QString &colour)
{
    // light on people, mixed from red, green and blue: no wheel, no white, the shutter open (as litScene())
    const QString key = QStringLiteral("%1|%2").arg(lamp.dmx).arg(colour);
    const quint32 had = m_litIds.value(key, Function::invalidId());
    if (had != Function::invalidId() && m_litFresh.contains(had) && e->m_doc->function(had) != nullptr)
        return had;
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    const uint rgb = colour.mid(1).toUInt(nullptr, 16);
    if (fxi == nullptr)
        return Function::invalidId();
    const quint32 dimmer = e->dimmerChannel(fxi);
    QList<SceneValue> values;
    int mixed = 0;
    for (quint32 ch = 0; ch < fxi->channels(); ch++)
    {
        const QLCChannel *qch = fxi->channel(ch);
        if (qch == nullptr || ch == dimmer)
            continue;
        const QLCChannel::Preset preset = qch->preset();
        if (preset == QLCChannel::IntensityRed || preset == QLCChannel::IntensityGreen || preset == QLCChannel::IntensityBlue)
        {
            values.append(SceneValue(lamp.fixture, ch, uchar((rgb >> (preset == QLCChannel::IntensityRed ? 16 : preset == QLCChannel::IntensityGreen ? 8 : 0)) & 255)));
            mixed++;
        }
        else if (qch->group() == QLCChannel::Intensity || qch->group() == QLCChannel::Effect || qch->group() == QLCChannel::Colour
                 || preset == QLCChannel::ShutterStrobeSlowFast || preset == QLCChannel::ShutterStrobeFastSlow)
            values.append(SceneValue(lamp.fixture, ch, 0));
        else if (qch->group() == QLCChannel::Shutter)
        {
            const QList<QLCCapability *> caps = qch->capabilities();
            for (const QLCCapability *cap : caps)
                if (cap != nullptr && cap->preset() == QLCCapability::ShutterOpen)
                {
                    values.append(SceneValue(lamp.fixture, ch, cap->min()));
                    break;
                }
        }
    }
    return mixed < 3 ? Function::invalidId() : sceneOf(had, key, QStringLiteral("TRACK R713: control warm %1").arg(key), values);
}

quint32 TrackControl::sceneOf(quint32 had, const QString &key, const QString &name, const QList<SceneValue> &values)
{
    Function *old = e->m_doc->function(had);
    if (old != nullptr && old->flashing())
        return had;                              // it is on: never emptied under the light
    Scene *scene = e->r497BloomScene(had, name);
    if (scene == nullptr)
        return Function::invalidId();
    for (const SceneValue &sv : values)
        scene->setValue(sv);
    scene->setBlendMode(Universe::ReplaceBlend);
    m_litIds.insert(key, scene->id());
    m_litFresh.insert(scene->id());
    return scene->id();
}

quint32 TrackControl::tintScene(const Lamp &lamp, const QString &colour)
{
    // only the lamp's colour: what the engine does with its dimmer, its strobe, its aim and its zoom goes on under it. The
    // values of the group's own scene for that colour, every other colour channel at nought
    const quint32 from = e->colourFunction(lamp.group, e->colourForGroup(lamp.group, colour));
    const Scene *source = qobject_cast<const Scene *>(e->m_doc->function(from));
    Fixture *fxi = e->m_doc->fixture(lamp.fixture);
    if (source == nullptr || fxi == nullptr)
        return Function::invalidId();
    const QString key = QStringLiteral("tint|%1|%2").arg(lamp.dmx).arg(from);
    const quint32 had = m_litIds.value(key, Function::invalidId());
    if (had != Function::invalidId() && m_litFresh.contains(had) && e->m_doc->function(had) != nullptr)
        return had;
    QHash<quint32, uchar> set;
    const QList<SceneValue> all = source->values();
    for (const SceneValue &sv : all)
        if (sv.fxi == lamp.fixture)
            set.insert(sv.channel, sv.value);
    const quint32 dimmer = e->dimmerChannel(fxi);
    QList<SceneValue> values;
    int lit = 0;
    for (quint32 ch = 0; ch < fxi->channels(); ch++)
    {
        const QLCChannel *qch = fxi->channel(ch);
        if (qch == nullptr || ch == dimmer)
            continue;
        const bool ours = lamp.kind == Bars
                        ? qch->preset() == QLCChannel::ColorRGBMixer || qch->name().startsWith(QLatin1String("Laser Color"), Qt::CaseInsensitive)
                        : qch->group() == QLCChannel::Colour || (qch->group() == QLCChannel::Intensity && qch->colour() != QLCChannel::NoColour);
        if (ours == false)
            continue;
        const uchar v = set.value(ch, 0);
        values.append(SceneValue(lamp.fixture, ch, v));
        lit += v > 0 ? 1 : 0;
    }
    return lit == 0 ? Function::invalidId() : sceneOf(had, key, QStringLiteral("TRACK R713: control tint %1 %2").arg(lamp.dmx).arg(from), values);
}

quint32 TrackControl::tinted(const Lamp &p)
{
    // (under BLACKOUT a lamp he does not light is black, on every channel)
    return p.tint.isEmpty() || p.kind == Laser || e->m_blackout || full(p.group) ? Function::invalidId() : tintScene(p, p.tint);
}

bool TrackControl::tintOn(Lamp &p)
{
    // show(), a lamp CONTROL does not light now: it wears his colour all the same, on the engine's own level
    const quint32 want = tinted(p);
    if (want == Function::invalidId())
        return false;
    MasterTimer *timer = e->m_doc->masterTimer();
    if (p.levelOn)
    {
        Function *level = e->m_doc->function(p.level);
        if (level != nullptr)
        {
            level->requestAttributeOverride(CONTROL_INTENSITY, 0.0);
            level->unFlash(timer);
        }
        p.levelOn = false;
        p.levelNow = -1.0;
    }
    if (want != p.lit)
    {
        Function *next = e->m_doc->function(want), *old = e->m_doc->function(p.lit);
        if (next != nullptr)
            next->flash(timer, true, true);
        if (old != nullptr)
            old->unFlash(timer);
        p.lit = want;
    }
    return true;
}

/* =====================================================================
 *  Aims: which head goes where, when it is not at his finger. The zoom, and the bars' mirrors
 * ===================================================================== */

quint32 TrackControl::downScene() const
{
    // STRAIGHT DOWN as his page has it: the engine's Center (headHoldFunction)
    if (m_downRead == false)
    {
        m_downRead = true;
        m_down = Function::invalidId();
        QString group;
        for (const Lamp &p : m_lamps)
            if (p.kind == Heads)
                group = p.group;
        const QString name = QStringLiteral("TRACK Pos: ") + group + QStringLiteral(" Center");
        const QList<Function *> all = e->m_doc->functions();
        for (const Function *f : all)
            if (f != nullptr && f->name() == name)
                m_down = f->id();
    }
    return m_down;
}

void TrackControl::aims2(qint64 now, QSet<int> *chosen)
{
#if CONTROL_AIMS
    // his finger's heads are chosen; the others go where what stands sends them
    const qreal at = played(now);
    m_aims.clear();
    m_atFinger.clear();
    for (int i : std::as_const(*chosen))
    {
        m_turns[i].open = 0.0;
        m_atFinger.insert(m_turns.at(i).fixture);
    }
    auto usable = [this](const Turn &t) {
        if (e->r493DiscoHolds(t.fixture) || ((m_ball.on || m_ball.homing) && m_ball.heads.contains(t.fixture)))
            return false;
        for (const Lamp &lamp : std::as_const(m_lamps))
            if (lamp.fixture == t.fixture && (lampOn(lamp) == false || full(lamp.group)))
                return false;
        return true;
    };
    if (m_spot.on && m_spot.heads.isEmpty())
    {
        // the nearest three that see the place, chosen once
        QList<QPair<double, quint32> > close;
        for (const Turn &t : std::as_const(m_turns))
            if (usable(t))
                close << qMakePair(trackAimAway(t.dmx, m_spot.x, m_spot.y) + (trackAimSees(t.dmx, m_spot.x, m_spot.y) ? 0.0 : 10.0), t.fixture);
        std::sort(close.begin(), close.end());
        while (close.count() > 1 && close.last().first >= 10.0 && close.first().first < 10.0)
            close.removeLast();              // TRACK_APP_SHELF_R733: nobody shines at it through the wine shelf or a pillar
        for (int k = 0; k < close.count() && k < CONTROL_SPOT_HEADS; k++)
            m_spot.heads << close.at(k).second;
        if (m_turns.isEmpty())
            for (const Lamp &p : std::as_const(m_lamps))
                if (p.kind == Heads && m_spot.heads.count() < CONTROL_SPOT_HEADS)
                    m_spot.heads << p.fixture;
    }
    const Scene *center = qobject_cast<const Scene *>(m_crowd.on || m_lift.on || m_loopL > 0 || resting() ? e->m_doc->function(downScene()) : nullptr);
    for (int i = 0; i < m_turns.count(); i++)
    {
        Turn &t = m_turns[i];
        if (chosen->contains(i) || usable(t) == false)
            continue;
        Aim a;
        const double panNow = t.on && t.panNow >= 0.0 ? t.panNow : -1.0;
        if (m_lift.on)
        {
            // towards the back wall and out over the room, each its own way: the pan stays, the tilt is his finger
            const TrackAimHead *h = trackAimHead(t.dmx);
            if (h == nullptr)
                continue;
            if (m_lift.sides.contains(t.fixture) == false)
            {
                const double tx = h->x < 0.4 ? 0.97 : h->x > 0.6 ? 0.03 : h->y > 0.4 ? 0.10 : 0.86, ty = h->x < 0.4 || h->x > 0.6 ? 0.86 : 0.99;
                const double b = trackAimDeg(std::atan2((ty - h->y) * TRACK_AIM_ASPECT, tx - h->x)) - h->turn - h->dTurn;
                double pan = 0.0, tilt = 0.0;
                if (panNow >= 0.0)
                    pan = panNow;
                else if (standsAt(t, &pan, &tilt) == false)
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
                m_lift.sides.insert(t.fixture, QPointF(take, side));
            }
            const QPointF way = m_lift.sides.value(t.fixture);
            const double off = way.y() * m_lift.q * CONTROL_LIFT_TOP + h->lean + h->dLean;
            a.pan = int(qBound(0.0, way.x() / TRACK_AIM_PAN * 65536.0, 65535.0));
            a.tilt = int(qBound(0.0, (off * 256.0 / trackAimRange(*h) + 128.0) * 256.0, 65535.0));
            a.quick = 30.0;
            a.zoom = 255.0 * (1.0 - m_lift.q);   // wide on the floor, sharp over the heads
            t.open = CONTROL_OPEN;
        }
        else if (m_crowd.on)
        {
            down2(t, center, &a);
            t.open = CONTROL_OPEN;
        }
        else if (m_spot.on && m_spot.heads.contains(t.fixture))
        {
            a.spot = true;
            t.open = CONTROL_OPEN;
        }
        else
        {
            bool his = false;
            for (const Lamp &p : std::as_const(m_lamps))
                for (int place = PlaceBack; place < PlaceEnd && p.fixture == t.fixture; place++)
                    his = his || (hangsAt(p, place) && placePlayed(place, at));
            if (his == false)
                continue;
            down2(t, center, &a);
            t.open = 0.0;
        }
        m_aims.insert(i, a);
        chosen->insert(i);
    }
#else
    Q_UNUSED(now);
    Q_UNUSED(chosen);
#endif
}

void TrackControl::down2(const Turn &t, const Scene *center, Aim *a) const
{
    // straight down: the tilt of his own position; the pan stays where it is (down there it means nothing)
    a->pan = -1;
    a->tilt = 128 * 256;
    if (center == nullptr)
        return;
    const QList<SceneValue> values = center->values();
    int coarse = -1, fine = 0;
    for (const SceneValue &sv : values)
    {
        if (sv.fxi != t.fixture)
            continue;
        if (sv.channel == t.tilt)
            coarse = sv.value;
        else if (sv.channel == t.tiltFine)
            fine = sv.value;
    }
    if (coarse >= 0)
        a->tilt = coarse * 256 + fine;
}

bool TrackControl::aimNow(int i, const Turn &t, double x, double y, int *pan16, int *tilt16) const
{
#if CONTROL_AIMS
    const auto it = m_aims.constFind(i);
    if (it == m_aims.constEnd())
        return trackAimAt(t.dmx, x, y, pan16, tilt16, int(t.panNow), int(t.tiltNow));
    if (it.value().spot)
        return trackAimAt(t.dmx, m_spot.x, m_spot.y, pan16, tilt16, int(t.panNow), int(t.tiltNow));
    *pan16 = it.value().pan < 0 ? int(t.panNow) : it.value().pan;
    *tilt16 = it.value().tilt;
    return true;
#else
    Q_UNUSED(i); Q_UNUSED(t); Q_UNUSED(x); Q_UNUSED(y); Q_UNUSED(pan16); Q_UNUSED(tilt16);
    return false;
#endif
}

double TrackControl::aimQuick(int i) const
{
    const auto it = m_aims.constFind(i);
    return it == m_aims.constEnd() ? 7.0 : it.value().quick;
}

bool TrackControl::zoom2(const Zoom &z, int turn, Beam *b) const
{
    // zoomWanted() asks: the beam of what stands on page 2 (r23/ZOOM.md). A head that has an aim of its own first (LIFT, CROWD, a
    // SPOT, a place that is played), then those that hang as they are
#if CONTROL_AIMS
    if (turn >= 0)
    {
        const auto it = m_aims.constFind(turn);
        if (it == m_aims.constEnd())
            return false;                        // at his finger
        b->zoom = it.value().spot ? trackBeamFor(trackAimAway(z.dmx, m_spot.x, m_spot.y), trackAimHigh(z.dmx), TRACK_BEAM_TABLE) : it.value().zoom;
        return true;
    }
    if (m_crowd.on || (m_roof.on && m_line.on == false))
    {
        b->zoom = 255.0;                         // open and soft
        return true;
    }
#if CONTROL_LINES
    if (m_line.on && m_way.isNull() == false)
        for (int i = 0; i < TRACK_FIG_HEADS; i++)
            if (trackFigRow(i) == z.dmx)
            {
                const TrackFigPlace p = trackLineGoes(*m_way, lineRound(), i);       // (TRACK_APP_SHELF_R733)
                b->zoom = trackBeamFor(trackAimAwayRoom(z.dmx, p.x, p.y / TRACK_AIM_ASPECT), trackAimHigh(z.dmx), TRACK_BEAM_LINE);
                return true;
            }
#endif
#else
    Q_UNUSED(z);
    Q_UNUSED(turn);
    Q_UNUSED(b);
#endif
    return false;
}

void TrackControl::prepare2()
{
    // prepare(): the scenes are there before his first touch, as the zoom's (zoomsMade)
    if (m_mirrors2.isEmpty())
        for (const Lamp &p : std::as_const(m_lamps))
        {
            if (p.kind != Bars || p.home < 0 || p.tilt == QLCChannel::invalid())
                continue;
            Mirror m;
            m.fixture = p.fixture;
            m.group = p.group;
            m.dmx = p.dmx;
            m.tilt = p.tilt;
            m.home = p.home * 256;
            const Fixture *fxi = e->m_doc->fixture(p.fixture);
            for (quint32 ch = 0; fxi != nullptr && ch < fxi->channels(); ch++)
            {
                const QLCChannel *qch = fxi->channel(ch);
                if (qch != nullptr && qch->group() == QLCChannel::Tilt && qch->controlByte() == QLCChannel::LSB)
                    m.fine = ch;
            }
            const Scene *up = qobject_cast<const Scene *>(e->m_doc->function(e->findHomePosition(p.group)));
            const QList<SceneValue> values = up != nullptr ? up->values() : QList<SceneValue>();
            for (const SceneValue &sv : values)
                if (sv.fxi == p.fixture && sv.channel == m.fine)
                    m.home += sv.value;
            m.scene = holder(m.scene, QStringLiteral("TRACK R713: control mirror %1").arg(m.dmx), m.fixture, m.tilt);
            m_mirrors2.append(m);
        }
    for (const Lamp &p : std::as_const(m_lamps))
        if (p.kind == Heads)
        {
            warmScene(p, QStringLiteral(CONTROL_AMBER));
            warmScene(p, QStringLiteral(CONTROL_WARM));
        }
}

quint32 TrackControl::holder(quint32 id, const QString &name, quint32 fixture, quint32 channel) const
{
    Scene *scene = made(id, name);
    if (scene == nullptr)
        return Function::invalidId();
    if (scene->values().isEmpty())
        scene->setValue(SceneValue(fixture, channel, 0), true, false);       // (so that it is found again without a search)
    return scene->id();
}

bool TrackControl::roofHas() const
{
    TrackControl *self = const_cast<TrackControl *>(this);
    return e->m_doc != nullptr && self->lamps()
        && std::any_of(m_lamps.constBegin(), m_lamps.constEnd(), [](const Lamp &p) { return p.kind == Bars && p.home >= 0; });
}

bool TrackControl::barsBack() const
{
    const qint64 now = e->m_clock.elapsed();
    return std::any_of(m_barsBack.constBegin(), m_barsBack.constEnd(), [now](qint64 till) { return now < till; });
}

qreal TrackControl::barsLeft(qreal at) const
{
    // TRACK_APP_HANDS_R714: beats to the 1 that gives the bars back to the engine: the last of ROOF and LIFT has been let go of, and
    // nothing of page 3 holds them. No such 1: far off
    const qreal none = 1000.0;
    // TRACK_APP_FIX_R716: LIFT under his finger too, when a drop comes: it is over on its first beat (top2())
    const bool drops = m_lift.on && m_lift.down && isDrop(m_next) && m_toNext > 0 && empty() == false && stalled(e->m_clock.elapsed()) == false;
    if (bars3() || (m_roof.on && m_roof.off < 0.0 && (drops == false || m_roof.held)) || (m_lift.on && m_lift.down && drops == false)
        || (m_roof.on == false && m_lift.on == false))
        return none;
    if (drops)
        return m_beats + m_toNext - at;
    qreal end = m_lift.on ? qreal(m_lift.end) : 0.0;
    if (m_roof.on)
    {
        qreal one = m_beats + 4 - m_inBar;       // (beat2(): the next 1 that is 0.2 beats after his finger)
        if (one - m_roof.off < 0.2)
            one += 4.0;
        end = qMax(end, one);
    }
    return end - at;
}

void TrackControl::mirrors2(qint64 now, qreal dt)
{
    // ROOF and LIFT hold the bars at home and lift them from there, never under it. Where they come from too low mirrors()
    // knows it, and safe() keeps CONTROL's light off them until the motors have had the time
    // TRACK_APP_HANDS_R714: LASER and HARP hold them too (bars3()). And the engine has them back in the last bit before the 1 that
    // ends ROOF or LIFT, in the dark: on the 1 its own aim would have pulled them over with the whole room lit
    const bool runs = m_roof.on || m_lift.on;
    const bool homes = runs && barsLeft(played(now)) <= CONTROL_BARS_HOMES
                    && (m_barsMine.isEmpty() || std::none_of(m_lamps.constBegin(), m_lamps.constEnd(), [](const Lamp &p) { return p.kind == Bars && p.levelOn; }));
    const bool want = (runs && homes == false) || bars3() || countBars()        // TRACK_APP_MIDNIGHT_R717: and the count, at home
                   || starts();                  // TRACK_APP_CONTROLSTART_R719: nobody else aims them there: home, dark, and until he has let go
    if (want)
        for (const Mirror &m : std::as_const(m_mirrors2))
            if (m_barsMine.contains(m.group) == false)
            {
                if (startStood(m.group) == false)                    // (R719: CONTROL itself has left them there, a moment ago)
                    mirrors(m.group, e->findHomePosition(m.group));  // (from too low, or from a place nobody knows: noted)
                m_barsMine.insert(m.group);
                m_barsBack.remove(m.group);
            }
    qreal up = 0.0;                              // LIFT, of the bars' way
    if (m_lift.on)
        up = m_roof.on ? m_lift.q : qBound(0.0, (m_lift.q - CONTROL_LIFT_JOIN) / (1.0 - CONTROL_LIFT_JOIN), 1.0);
    for (Mirror &m : m_mirrors2)
    {
        if (want == false)
        {
            if (m.on)
            {
                Function *f = e->m_doc->function(m.scene);
                if (f != nullptr)
                    f->unFlash(e->m_doc->masterTimer());
                m.on = false;
            }
            continue;
        }
        if (m.on == false)
        {
            const int c = dmxNow(m.fixture, m.tilt), f = m.fine != QLCChannel::invalid() ? dmxNow(m.fixture, m.fine) : 0;
            Scene *scene = made(m.scene, QStringLiteral("TRACK R713: control mirror %1").arg(m.dmx));
            if (scene == nullptr || c < 0)
                continue;
            m.scene = scene->id();
            m.now = 256.0 * c + qMax(0, f);
            // (from far off at once: he has the bars dark until they are there)
            if (qAbs(m.now - m.home) > 40.0 * 256.0)
                m.now = m.home;
            scene->setBlendMode(Universe::ReplaceBlend);
            scene->setValue(SceneValue(m.fixture, m.tilt, uchar(int(m.now) >> 8)), false, false);
            if (m.fine != QLCChannel::invalid())
                scene->setValue(SceneValue(m.fixture, m.fine, uchar(int(m.now) & 255)), false, false);
            scene->flash(e->m_doc->masterTimer(), true, true);
            m.on = true;
        }
        const qreal goal = qMax(0.0, m.home - 256.0 * qMax(CONTROL_LIFT_BARS * up, rise3(m.dmx))), was = m.now;
        m.now += qBound(-256.0 * CONTROL_BARS_SPEED * dt, goal - m.now, 256.0 * CONTROL_BARS_SPEED * dt);
        Scene *scene = qobject_cast<Scene *>(e->m_doc->function(m.scene));
        if (scene != nullptr && m.now != was)
        {
            scene->setValue(SceneValue(m.fixture, m.tilt, uchar(int(m.now) >> 8)), false, false);
            if (m.fine != QLCChannel::invalid())
                scene->setValue(SceneValue(m.fixture, m.fine, uchar(int(m.now) & 255)), false, false);
        }
    }
    if (want == false && m_barsMine.isEmpty() == false)
    {
        // the engine's own aim again. Is that too low (his BARS DOWN, HOME UNDER), they go there in the dark
        const QSet<QString> mine = m_barsMine;
        m_barsMine.clear();
        for (const QString &group : mine)
        {
            const quint32 theirs = e->m_active.value(QStringLiteral("pos:") + group, Function::invalidId());
            if (theirs != Function::invalidId() && tooLow(underHome(group, theirs)))
                m_barsBack.insert(group, now + CONTROL_FAR2_MS);
            else if (m_count.dark > now)
                m_barsBack.insert(group, m_count.dark);          // TRACK_APP_MIDNIGHT_R717: he tapped the count away: they go over in the dark
            mirrors(group, theirs);
        }
    }
}

bool TrackControl::barsSafe(const QString &group, qint64 now, bool *safe) const
{
    // safe(): CONTROL itself has these mirrors, at home or over it. Lit, but for the time they came up in
    if (m_barsMine.contains(group) == false)
        return false;
    *safe = now - m_mirrors.value(group).lowMs >= CONTROL_FAR2_MS;
    return true;
}

void TrackControl::rig2()
{
    // another rig, or the show's lamps in other groups
    m_mirrors2.clear();
    m_barsMine.clear();
    m_startHome.clear();
    m_barsBack.clear();
    m_aims.clear();
    m_downRead = false;
    m_spot.heads.clear();
}

/* =====================================================================
 *  MIDI, and TrackEngine's side
 * ===================================================================== */

bool TrackControl::midi2(const QString &what, bool down)
{
    const int hand = m_hand;
    m_hand = HandButton;
    bool his = true;
    if (what.startsWith(QLatin1String("place-")))
        pad(what.mid(6), down, true);
    else if (what == QLatin1String("crowd"))
        standButton(FingerCrowd, down);
    else if (what == QLatin1String("roof"))
        standButton(FingerRoof, down);
    else if (what == QLatin1String("flip"))
        standButton(FingerFlip, down);
    else if (what.startsWith(QLatin1String("spot-")))
    {
        const int n = what.mid(5).toInt();
        if (down)
            spotGo(n, (m_spot.on && m_spot.n == n && m_spot.off < 0.0) == false);
    }
    else if (what == QLatin1String("draw-end"))
    {
        if (down)
            drawStop();
    }
    else if (what.startsWith(QLatin1String("pour-")))
    {
        if (down && e->m_overrideSet == QStringList(what.mid(5)))
            pourBack();                          // (the gold one: the room's own colours again)
        else if (down)
            pour(what.mid(5), 0.5, 0.02);
    }
    else
        his = false;
    m_hand = hand;
    return his;
}

QList<QStringList> TrackControl::midiTargets2() const
{
    // { what, the page's word, kind }: 0 a fader, 1 a button, 2 held
    QList<QStringList> out;
    auto add = [&out](const QString &what, const QString &name, int kind) { out << (QStringList() << what << name << QString::number(kind)); };
    const QStringList there = placesThere(false);
    for (const QString &place : there)
        add(QStringLiteral("place-") + place, place.toUpper(), 2);
    add(QStringLiteral("crowd"), QStringLiteral("CROWD"), 2);
    add(QStringLiteral("roof"), QStringLiteral("ROOF"), 2);
    add(QStringLiteral("flip"), QStringLiteral("FLIP"), 2);
    for (int n = 1; n <= CONTROL_SPOTS; n++)
        add(QStringLiteral("spot-%1").arg(n), QStringLiteral("SPOT %1").arg(n), 1);
    add(QStringLiteral("draw-end"), QStringLiteral("END DRAW"), 1);
    add(QStringLiteral("lift"), QStringLiteral("LIFT"), 0);
    for (const QString &colour : std::as_const(e->m_palette))
        if (TrackEngine::r711Banned(colour) == false)
            add(QStringLiteral("pour-") + colour, QStringLiteral("POUR ") + colour.toUpper(), 1);
    return out;
}

void TrackEngine::controlBy(int hand, int late) { m_control->by(hand, late); }
void TrackEngine::controlLetGo() { m_control->letGoHand(); }
void TrackEngine::controlPad(const QString &type, bool down, bool quiet) { m_control->pad(type, down, false, quiet); }
void TrackEngine::controlPlace(const QString &place, bool down, bool quiet) { m_control->pad(place, down, false, quiet); }
QStringList TrackEngine::controlPlaces() const { return m_control->placesThere(false); }
QStringList TrackEngine::controlPlacesOn() const { return m_control->placesThere(true); }
int TrackEngine::controlTapMs() const { return int(CONTROL_TAP * (m_control->beatMs() > 0.0 ? m_control->beatMs() : 500.0)); }
void TrackEngine::controlPoint(int phase, qreal x, qreal y) { m_control->point(phase, x, y); }
QVariantList TrackEngine::controlSpots() const { return m_control->spots(); }
int TrackEngine::controlSpotKeep(qreal x, qreal y) { return m_control->spotKeep(x, y); }
void TrackEngine::controlSpotMove(int n, qreal x, qreal y) { m_control->spotMove(n, x, y); }
void TrackEngine::controlSpotDrop(int n) { m_control->spotDrop(n); }
void TrackEngine::controlSpotGo(int n, bool on) { m_control->spotGo(n, on); }
bool TrackEngine::controlDraw(const QVariantList &points, int ms) { return m_control->draw(points, ms); }
void TrackEngine::controlDrawStop() { m_control->drawStop(); }
QVariantMap TrackEngine::controlFigure() const { return m_control->figure(); }
qreal TrackEngine::controlFigurePos() const { return m_control->figurePos(); }
void TrackEngine::controlLift(qreal height, bool down) { m_control->lift(height, down); }
void TrackEngine::controlLiftKnob(qreal v) { m_control->liftKnob(v); }
qreal TrackEngine::controlLiftAt() const { return m_control->liftAt(); }
int TrackEngine::controlLiftState() const { return m_control->liftState(); }
void TrackEngine::controlPour(const QString &colour, qreal x, qreal y) { m_control->pour(colour, x, y); }
QVariantList TrackEngine::controlPours() const { return m_control->pours(); }
void TrackEngine::controlPourBack() { m_control->pourBack(); }
void TrackEngine::controlEnd(const QString &what) { m_control->end(what); }
QVariantList TrackEngine::controlGoing() const { return m_control->going(); }
void TrackEngine::controlCrowd(bool on, bool held) { m_control->stand(TrackControl::FingerCrowd, on, held); }
void TrackEngine::controlRoof(bool on, bool held) { m_control->stand(TrackControl::FingerRoof, on, held); }
void TrackEngine::controlFlip(bool on, bool held) { m_control->stand(TrackControl::FingerFlip, on, held); }
int TrackEngine::controlCrowdState() const { return m_control->standState(TrackControl::FingerCrowd); }
int TrackEngine::controlRoofState() const { return m_control->standState(TrackControl::FingerRoof); }
int TrackEngine::controlFlipState() const { return m_control->standState(TrackControl::FingerFlip); }
bool TrackEngine::controlFlipped() const { return m_control->flippedNow(); }
bool TrackEngine::controlRoofHas() const { return m_control->roofHas(); }
QString TrackEngine::controlRunning() const { return m_control->running(); }
qreal TrackEngine::controlBar() const { return m_control->barNow(); }
int TrackEngine::controlBeatMs() const { return int(m_control->beatMs()); }
QString TrackEngine::controlNext() const { return m_control->waitFor(); }
int TrackEngine::controlNextBeats() const { return m_control->nextBeats(); }
QString TrackEngine::controlHue() const { return m_control->roomHue(false); }
QString TrackEngine::controlPartner() const { return m_control->roomHue(true); }
bool TrackEngine::r713Inked() const { return m_control != nullptr && m_control->inked(); }
bool TrackEngine::r713Pours() const { return m_control != nullptr && m_control->tiling(); }

QString TrackControl::roomHue(bool second) const
{
    // the room's two colours, by the heads (the base)
    for (const Lamp &p : m_lamps)
        if (p.kind == Heads)
            return second ? partner(p.group) : hue(p.group);
    return e->m_colour;
}
