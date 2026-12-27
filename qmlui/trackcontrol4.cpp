/*
  Q Light Controller Plus
  trackcontrol4.cpp

  TRACK_APP_NEXT_R714 (Tobias 12-25, the mockup of page 3: "Alt er godkendt"): NEXT, the strip beside the room on CONTROL's third
  page. Why it is the smaller one, what it promises and how it keeps it stands at the top of tracknext.h. BOUNCE and SPIN are
  plays in hand A's frame: trackhands2.h.

    r714See()       TrackEngine, every beat: the lamps it could choose among here, and how many of them play (it only writes down)
    r714Choose()    ... the look on the strip: with dice of its own, nothing of the engine's is thrown or changed
    pullTakes()     tick(), just before it asks for NEXT: has he pulled one through that is to be there on this beat?
    r714Colour(), r714Cast(), r714Partner()    ... and this NEXT draws what the strip has shown
    pullUnder()     compose(): the two looks in the room while he pulls, under everything else of his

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
#include "doc.h"

/* ---- what the rig may want turned ---- */
#define NEXT_FLARE        0.95       // a lamp flares as the line passes it (0: it does not) ...
#define NEXT_FLARE_FALL   1.7        // ... and falls so fast (a beat: down to e^-this)
#define NEXT_EYE_BEATS    0.50       // a laser beam is lit so long as the line passes it
#define NEXT_LOW          0.45       // the plain programmes of the new look's lamps: their level at the bottom of ENERGY ...
#define NEXT_TOP          0.85       // ... full from this ENERGY
#define NEXT_SEEN         6          // looks of a section that are not offered again while there is another
#define NEXT_HAND_MS      3000       // "still held" (CONTROL_HAND_MS) ...
#define NEXT_PHONE_MS     1000       // ... and a phone's

/* =====================================================================
 *  The engine's side: what it could choose here, the look on the strip, and the beat that draws it
 * ===================================================================== */

void TrackEngine::r714See(const QStringList &priority, int effects, bool open)
{
    m_r714Pool = priority;
    m_r714Places = qMax(0, effects);
    m_r714Open = open;
}

QStringList TrackEngine::r714Now() const
{
    // the lamp groups that play, in the rig's order. (Strobe lamps that a break only calls in for its own hits, R536 / R619 / R651,
    // are not its look)
    QStringList now;
    for (const QString &key : std::as_const(m_groupOrder))
        if (m_cast.contains(key) && (m_r536Live && key == m_r536Key && m_lastState == QLatin1String("break")) == false)
            now << key;
    return now;
}

void TrackEngine::r714Whole(R714Look *look) const
{
    // all of its lamps: what is not the pool's to choose stays as it is on this beat (the heads, a break's washes, his own set)
    const QStringList now = r714Now();
    look->cast.clear();
    for (const QString &key : std::as_const(m_groupOrder))
        if (look->pool.contains(key) ? look->picks.contains(key) : now.contains(key))
            look->cast << key;
}

bool TrackEngine::r714Choose(quint32 seed, const QList<QStringList> &seen, R714Look *look) const
{
    // dice of its own: the same track, section and number of pulls give the same look
    QRandomGenerator dice(seed);
    *look = R714Look();
    auto usable = [this](const QString &c) { return c.isEmpty() == false && m_palette.contains(c) && r711Banned(c) == false; };
    const bool drop = m_lastState == QLatin1String("drop");
    if (m_overrideSet.count() >= 2)
    {
        // his own tiles: NEXT turns to the next of them (tick()); a FADE or CHASE between them goes on
        int at = m_overrideIdx;
        if (m_layerStyle == 0)
        {
            const int n = int(m_overrideSet.count());
            at = (at + 1) % n;
            if (m_overrideSet.at(at) == QLatin1String("white"))
                at = (at + 1) % n;
        }
        look->hue = m_overrideSet.value(at, m_colour);
        look->other = setPartnerOf(at);
    }
    else if (m_override.isEmpty() == false)
        look->hue = m_override;                              // his one colour stays
    else
    {
        QStringList pool;
        for (const QString &c : std::as_const(m_palette))
            if (c != m_colour && c != QLatin1String("white") && usable(c))
                pool << c;
        for (const QStringList &s : seen)
            if (pool.count() > 1)
                pool.removeAll(s.value(0));
        for (const QString &c : std::as_const(m_nextRejColours))
            if (pool.count() > 1)
                pool.removeAll(c);
        if (pool.count() > 1)
            pool.removeAll(m_leftColour);
        look->hue = pool.isEmpty() ? m_colour : drawColour(pool, m_keyBias, &dice);
        // a second colour where the look has one now (a quiet room is one colour more often), and where a drop has its accent. In a
        // mix the second colour is the next track's: nothing to promise there
        if (m_mixing == false && (m_partnerPick.isEmpty() == false || (drop && m_accent)))
        {
            QStringList fits;
            const QStringList pairs = r711Pairs(look->hue);
            for (const QString &c : pairs)
                if (c != look->hue && c != QLatin1String("white") && usable(c))
                    fits << c;
            if (fits.count() > 1)
                fits.removeAll(m_colour);                    // (all of it new, where it can be)
            look->other = fits.isEmpty() ? QString() : fits.at(int(dice.bounded(int(fits.count()))));
        }
    }
    // the lamps. His own set in this section stays his
    const QStringList was = r714Now();
    // ... and so do lasers he has put on by hand (BARS ON, LASER ON, a picture he has picked): the other laser type stays out
    const bool hisBars = m_r552On, hisLaser = m_r561On || (r561Picked() && m_r561Queued == false && was.contains(r561AniKey()));
    QStringList pool, now;
    for (const QString &key : std::as_const(m_r714Pool))
        if ((m_groups[key].lasers == false && m_groups[key].patternDevice == false) || (hisBars == false && hisLaser == false))
            pool << key;
    for (const QString &key : std::as_const(pool))
        if (was.contains(key))
            now << key;
    look->lamps = m_forceOn == false && pool.isEmpty() == false;
    look->picks = now;
    if (look->lamps)
    {
        TrackNextAsk ask;
        for (const QString &key : std::as_const(pool))
        {
            const TrackGroup &g = m_groups[key];
            ask.pool.push_back(key.toStdString());
            ask.kinds.push_back(g.patternDevice ? TrackNextAsk::Laser : g.lasers ? TrackNextAsk::Bars : g.strobes ? TrackNextAsk::Strobes
                                : smallWash(key) ? TrackNextAsk::Minis : TrackNextAsk::Other);
        }
        ask.places = hisBars || hisLaser ? int(now.count()) : m_r714Places;
        ask.drop = drop;
        for (const QString &key : std::as_const(now))
            ask.now.push_back(key.toStdString());
        for (const QStringList &s : seen)
        {
            std::vector<std::string> one;
            for (int i = 1; i < s.count(); i++)
                one.push_back(s.at(i).toStdString());
            ask.seen.push_back(one);
        }
        look->picks.clear();
        const std::vector<std::string> picks = trackNextLamps(ask, [&dice]() { return dice.generateDouble(); });
        for (const std::string &key : picks)
            look->picks << QString::fromStdString(key);
    }
    look->pool = look->lamps ? pool : QStringList();
    r714Whole(look);
    return look->cast.isEmpty() == false && (look->hue != m_colour || look->other != m_partnerPick || look->cast != was);
}

void TrackEngine::r714Take()
{
    // as his NEXT LOOK (advanceLook()), but for all that is learned from it: UNDO LOOK knows the old one, a saved look ends, the
    // heads leave the ball - and this very beat draws it
    savedBeforeNext();
    if (savedActive())
        savedStop();
    m_savedRestore.clear();
    m_r608Watch = false;                                     // (the look his NEXT button gave is gone: no verdict on that one either)
    if (m_r493DiscoPhase == 1 || m_r493DiscoPhase == 2)
        r493DiscoHome(m_lastBeat, QStringLiteral("next"));
    m_r714Owed = m_r714Strip;
    m_r714Owes = true;
    m_forceNext = true;
    emit liveChanged();
}

QString TrackEngine::r714Colour(const QString &drawn) const
{
    return m_palette.contains(m_r714Owed.hue) && r711Banned(m_r714Owed.hue) == false ? m_r714Owed.hue : drawn;
}

void TrackEngine::r714Cast(const QStringList &priority, int *effects, bool isBreak, int beat)
{
    // the lamps on the strip are the first in line to the end of the section, in as many places as they take (as TURNOVER_R709,
    // whose line this is: until the song turns inside it)
    if (m_r714Owed.lamps == false)
        return;
    QStringList picks;
    for (const QString &key : std::as_const(m_r714Owed.picks))
        if (priority.contains(key))
            picks << key;
    if (picks.isEmpty() && m_r714Owed.picks.isEmpty() == false)
        return;                                              // (none of them can play on this beat any more: the engine's own)
    // TRACK_APP_LANDDROP_R726: the strip was drawn in the build. On the drop its lamps are the first in line, and the drop keeps all of its places
    const int places = m_r714Drop ? qMax(int(picks.count()), *effects) : int(picks.count());
    if (isBreak)
    {
        m_breakExtra = places;
        m_r706Step = 0;
    }
    else if (places != *effects)
        (m_r706On ? m_r706Step : m_effects) += places - *effects;
    *effects = places;
    m_r709Picks = picks;
    m_r709Since = beat;
    m_aloneArmed = false;                                    // (nor the laser bars alone in a break)
}

void TrackEngine::r714Partner(QString *accent)
{
    // the second colour, and a drop's accent: the one on the strip
    if (m_override.isEmpty() == false || m_mixing)
        return;
    m_partnerPick = m_r714Owed.other;
    m_partnerSolo = m_partnerPick.isEmpty();
    if (accent->isEmpty() == false && m_partnerPick.isEmpty() == false)
        *accent = m_accentPick = m_partnerPick;
    else if (accent->isEmpty() == false)
        m_partnerPick = *accent, m_partnerSolo = false;      // (a drop has one, and none was promised: the engine's)
}

/* =====================================================================
 *  CONTROL's side: the strip
 * ===================================================================== */

bool TrackControl::pullOpen() const
{
    // is there anything to pull: the engine plays a look of its own, and nothing of his stands in its place
    return ready() && starts() == false && stalled(e_now()) == false && e->m_r714Open && e->m_blackout == false && e->m_flash == false
        && e->m_r707On == false && e->m_r707Type.isEmpty() && m_flip.on == false && m_dark.on == false;
}

qreal TrackControl::pullGrid() const { return grid(e_now()); }

void TrackControl::pullPlan()
{
    // the look on the strip stays as long as it can be had and is another one than what plays; else a new one is chosen
    TrackEngine::R714Look &look = e->m_r714Strip;
    if (pullOpen() == false)
    {
        if (m_pull.on == false)
            m_pullHas = false;
        return;
    }
    if (m_pullSection != m_section || m_pullTitle != e->m_trackTitle)
    {
        m_pullSection = m_section;
        m_pullTitle = e->m_trackTitle;
        m_pullSeen.clear();
        m_pullHas = false;
    }
    const bool his = e->m_override.isEmpty() == false;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5%6").arg(his ? e->m_overrideSet.join(QLatin1Char('+')) : QString())
                        .arg(his ? e->m_overrideIdx : -1).arg(e->m_forceOn).arg(e->m_partnerPick.isEmpty())
                        .arg(e->m_r552On).arg(e->m_r561On);
    if (m_pullHas && key == m_pullKey)
    {
        bool holds = his || (look.hue != e->m_colour && e->m_palette.contains(look.hue) && TrackEngine::r711Banned(look.hue) == false);
        for (const QString &p : std::as_const(look.picks))
            holds = holds && (look.lamps == false || e->m_r714Pool.contains(p));
        // (how many there are place for may change under his thumb: a build that fills up. What he has in his hand stays)
        e->r714Whole(&look);
        if (holds && (m_pull.on || ((look.lamps == false || e->m_r714Places == m_pullPlaces)
                                    && (look.hue != e->m_colour || look.cast != e->r714Now()))))
            return;
    }
    m_pullKey = key;
    m_pullHas = e->r714Choose(qHash(e->m_trackTitle) ^ (quint32(qMax(0, m_section)) * 2654435761u) ^ (quint32(m_pullSeen.count()) * 40503u),
                              m_pullSeen, &look);
    m_pullPlaces = e->m_r714Places;
}

void TrackControl::pullStrip(int phase, qreal y)
{
    if (std::isfinite(y) == false)
        return;
    const qint64 now = e_now();
    if (phase == 0)
    {
        if (m_pull.on && m_pull.down && m_pullHand != m_hand)
            return;                                          // (another hand has it)
        if (m_pull.on == false)
            pullPlan();
        if (m_pullHas == false || pullOpen() == false)
            return;
        const bool anew = m_pull.on == false || m_pull.way != TrackNextPull::Hand;
        wake();
        if (anew)
            m_pullPassed.clear();
        m_pullNow = m_pull.on && m_pull.way == TrackNextPull::Through && m_pullDrop;         // TRACK_APP_LANDDROP_R726: taken hold of on its way to the drop: the 1 then
        m_pull.press(y, pullGrid());
        m_pullHand = m_hand;
        m_pullMs = now;
        frame();
        if (anew)
            log(QStringLiteral("next"));
        tell(true);
        tell(false);
        return;
    }
    if (m_pull.on == false || m_pull.down == false || m_pull.knob || m_pullHand != m_hand)
        return;
    if (phase == 1)
    {
        m_pullMs = now;
        m_pull.move(y, pullGrid());
        frame();
        return;
    }
    if (phase == 2)
        m_pull.move(y, pullGrid());
    m_pull.lift(pullGrid(), phase == 3);
    pullToDrop();
    log(m_pull.way == TrackNextPull::Through ? m_pullDrop ? QStringLiteral("next-through:drop") : QStringLiteral("next-through") : QStringLiteral("next-away"));
    frame();
    tell(true);
    tell(false);
}

void TrackControl::pullToDrop()
{
    // TRACK_APP_LANDDROP_R726: through, and a drop is two bars ahead at most: it is the drop's look. (On the 1 before it would have stood
    // for a bar: the drop has a look of its own)
    m_pullDrop = false;
    const qreal left = dropIn(e_now());
    if (m_pull.on == false || m_pull.way != TrackNextPull::Through || left < NEXT_LEAST || (m_pullNow && m_pull.end < pullGrid() + left - 0.5))
        return;
    m_pull.end = pullGrid() + left;
    m_pullDrop = true;
}

void TrackControl::pullFader(qreal v)
{
    // a controller's: the fader is the line
    if (m_pull.on && m_pull.knob == false && m_pull.down)
        return;                                              // (a finger has it)
    if (m_pull.on == false)
        pullPlan();
    const bool can = m_pullHas && pullOpen();
    if (can == false && m_pull.on == false)
        return;
    const int way = m_pull.way;
    if (m_pull.fader(v, pullGrid()))
    {
        wake();
        m_pullPassed.clear();
        log(QStringLiteral("next"));
    }
    if (m_pull.on == false)
        return;
    if (m_pull.way != way && m_pull.way != TrackNextPull::Hand)
    {
        m_pullNow = false;
        pullToDrop();
        log(m_pull.way == TrackNextPull::Through ? m_pullDrop ? QStringLiteral("next-through:drop") : QStringLiteral("next-through") : QStringLiteral("next-away"));
    }
    frame();
    tell(false);
}

void TrackControl::pullLetGo()
{
    // every finger of this hand is off (letGoHand())
    if (m_pull.on && m_pull.down && m_pull.knob == false && m_pullHand == m_hand)
        pullStrip(3, m_pull.y);
}

void TrackControl::pullOff()
{
    m_pull.clear();
    m_pullPassed.clear();
    m_pullTook = m_pullCheck = m_pullDrop = m_pullNow = false;
}

void TrackControl::pullTakes(bool one)
{
    // tick(), just before it reads whether NEXT is asked for. The promise is only this beat's
    e->m_r714Owes = e->m_r714Drop = false;
    if (m_pull.on == false || m_pull.way != TrackNextPull::Through)
        return;
    // on the 1 it was to be through by. (A DJ's loop inside the bar may never bring one: then a beat late, wherever that is)
    const qreal here = 4.0 * m_bar + m_inBar;
    const bool drop = m_pullDrop && isDrop3();               // TRACK_APP_LANDDROP_R726
    if (drop == false && (one ? 4.0 * (m_bar + 1) < m_pull.end - 0.5 : here + 1.0 < m_pull.end + 1.5))
        return;
    if (pullOpen() == false)
    {
        pullOff();
        return;
    }
    QStringList seen(e->m_colour);
    const QStringList now = e->r714Now();
    for (const QString &key : now)
        if (e->m_r714Pool.contains(key))
            seen << key;
    m_pullSeen << seen;
    while (m_pullSeen.count() > NEXT_SEEN)
        m_pullSeen.removeFirst();
    e->r714Take();
    e->m_r714Drop = drop;
    m_pullTook = true;
}

void TrackControl::pullTop(bool turned)
{
    // a new section has a look of its own: what is on its way is over. A finger that is there keeps the line, and gets what fits here
    // (TRACK_APP_LANDDROP_R726: but the one that was on its way to this drop: pullTakes() takes it on this very beat)
    if (m_pull.on && turned && m_pull.down == false && (m_pullDrop && m_pull.way == TrackNextPull::Through && isDrop3()) == false)
        pullOff();
}

void TrackControl::pullBeat()
{
    // the beat is drawn. It is through: the whole room once (a break: the heads)
    if (m_pullTook == false)
        return;
    pullOff();
    m_pullHas = false;
    m_pullCheck = true;
    landBack();
}

void TrackControl::pullCast()
{
    // tick(), a moment later: this beat's lamps are written down (m_cast). Does what stands there keep what the strip promised, and
    // what comes on the strip now?
    if (m_pullCheck)
    {
        m_pullCheck = false;
        const TrackEngine::R714Look owed = e->m_r714Owed;
        const QStringList cast = e->r714Now();
        QStringList off;
        if (e->m_colour != owed.hue)
            off << QStringLiteral("colour");
        if (e->m_partnerPick != owed.other && e->m_mixing == false)
            off << QStringLiteral("other");
        // (TRACK_APP_LANDDROP_R726: a drop may have more lamps than the build it was drawn in)
        if (cast != owed.cast && (e->m_r714Drop == false || std::any_of(owed.cast.begin(), owed.cast.end(), [&cast](const QString &k) { return cast.contains(k) == false; })))
            off << QStringLiteral("lamps");
        log(QStringLiteral("next-taken:%1+%2:%3%4").arg(e->m_colour, e->m_partnerPick, QString(cast.join(QLatin1Char('+'))).remove(QLatin1Char(' ')),
                                                        off.isEmpty() ? QString() : QStringLiteral(":not-as-shown:") + off.join(QLatin1Char('+'))));
    }
    if (m_pull.on == false && m_shown == false && m_phone == false)
        return;
    pullPlan();
    if (m_pull.on && (m_pullHas == false || pullOpen() == false))
        pullOff();                                           // (nothing to pull any more: BLACKOUT, SOLO, CALM ...)
    tell(false);
}

void TrackControl::pullFrame(qint64 now)
{
    if (m_pull.on == false)
        return;
    if (pullOpen() == false)
    {
        pullOff();
        tell(false);
        return;
    }
    if (m_pull.down && m_pull.knob == false && now - m_pullMs > (m_pullHand == HandPhone ? NEXT_PHONE_MS : NEXT_HAND_MS))
        m_pull.lift(pullGrid(), true);                       // the finger, or the phone, is gone
    // (through is over when the beat that takes it is drawn: pullBeat(). Away: now)
    if (m_pull.tick(pullGrid()) && m_pull.way == TrackNextPull::Away)
    {
        pullOff();
        tell(false);
    }
}

QVariantMap TrackControl::pullLook() const
{
    QVariantMap out;
    if (m_pullHas == false || pullOpen() == false)
        return out;
    auto types = [this](const QStringList &groups) {
        QStringList names;
        for (const QString &key : groups)
        {
            const QString type = e->smallWash(key) ? QStringLiteral("minis") : e->r707TypeOf(key);
            if (type.isEmpty() == false && names.contains(type) == false)
                names << type;
        }
        return names;
    };
    const TrackEngine::R714Look &l = e->m_r714Strip;
    out.insert(QStringLiteral("hue"), l.hue);
    out.insert(QStringLiteral("other"), l.other == l.hue ? QString() : l.other);
    out.insert(QStringLiteral("types"), types(l.cast));
    out.insert(QStringLiteral("nowHue"), e->m_colour);
    out.insert(QStringLiteral("nowOther"), e->m_partnerPick == e->m_colour ? QString() : e->m_partnerPick);
    out.insert(QStringLiteral("nowTypes"), types(e->r714Now()));
    return out;
}

QVariantMap TrackControl::pullAt() const
{
    QVariantMap out;
    if (m_pull.on == false)
        return out;
    out.insert(QStringLiteral("y"), m_pull.y);
    out.insert(QStringLiteral("from"), m_pull.from);
    out.insert(QStringLiteral("state"), m_pull.way == TrackNextPull::Hand ? QStringLiteral("hand")
                                      : m_pull.way == TrackNextPull::Through ? QStringLiteral("go") : QStringLiteral("back"));
    out.insert(QStringLiteral("left"), m_pull.way == TrackNextPull::Hand ? 0.0 : qMax(0.0, m_pull.end - pullGrid()));
    if (m_pullDrop && m_pull.way == TrackNextPull::Through)
        out.insert(QStringLiteral("drop"), qMax(1, int(std::ceil(m_pull.end - pullGrid() - 0.001))));        // TRACK_APP_LANDDROP_R726
    return out;
}

QString TrackControl::pullTold() const
{
    const TrackEngine::R714Look &l = e->m_r714Strip;
    const bool open = m_pullHas && pullOpen();
    return QStringLiteral("|%1%2|%3").arg(m_pull.on ? 1 + m_pull.way : 0).arg(open ? 1 : 0)
           .arg(open && (m_shown || m_phone || m_pull.on) ? l.hue + QLatin1Char('+') + l.other + QLatin1Char(':') + l.cast.join(QLatin1Char('+'))
                                               + QLatin1Char('<') + e->m_colour + QLatin1Char('+') + e->m_partnerPick : QString());
}

/* =====================================================================
 *  The light: every lamp plays the look of the side it hangs on, and flares as the line passes it
 * ===================================================================== */

void TrackControl::pullUnder(qreal at)
{
    if (m_pull.on == false || stalled(e_now()))
        return;
    const TrackEngine::R714Look &look = e->m_r714Strip;
    const double b = pullGrid();
    const int scene = m_state == QLatin1String("drop") ? NextDrop : m_state == QLatin1String("build") ? NextBuild
                    : m_state == QLatin1String("break") ? NextBreak : quiet() ? NextSoft : NextGroove;
    const double far2 = double(qMax(1, m_beat - m_section + m_toNext)), rise = qBound(0.0, double(m_beat - m_section) / far2, 1.0);
    const double level = NEXT_LOW + (1.0 - NEXT_LOW) * qBound(0.0, double(e->m_faderReal) / NEXT_TOP, 1.0);
    const bool chopped = e->m_autoDark;                      // the music's own dark, and STUTTER's: for the plain programmes too
    auto passed = [this, at](int id, bool his) {             // beats since the line passed it
        const auto it = m_pullPassed.find(id);
        if (it == m_pullPassed.end())
        {
            m_pullPassed.insert(id, qMakePair(his, qreal(-100.0)));
            return qreal(100.0);
        }
        if (it.value().first != his)
            it.value() = qMakePair(his, at);
        return at - it.value().second;
    };
    for (int i = 0; i < m_lamps.count(); i++)
    {
        Lamp &p = m_lamps[i];
        if (p.kind == Laser)
        {
            p.m = p.l = 0.0;                                 // it crosses the whole room: out until one look has it
            continue;
        }
        const qreal y = p.kind == Minis ? 0.04 : p.y;
        const bool his = m_pull.isNew(y);
        const QString wants = p.kind == Strobes && look.other.isEmpty() == false ? look.other : look.hue;
        const QString colour = e->colourForGroup(p.group, wants);
        const qreal since = passed(i, his);
        if (his)
        {
            if (look.cast.contains(p.group) == false)
                p.m = p.l = 0.0;
            else if (e->m_cast.contains(p.group) && p.kind != Bars)
                p.tint = colour;                             // both have it: the engine's own programme goes on, in the new colour
            else
            {
                // (the bars too when both have them: their programmes carry the colour in the beams)
                const int kind = p.kind == Bars ? TrackNextAsk::Bars : p.kind == Strobes ? TrackNextAsk::Strobes
                               : p.kind == Minis ? TrackNextAsk::Minis : TrackNextAsk::Other;
                int eyes = 0xFF;
                const double v = trackNextPlay(kind, scene, p.place, countOf(p.kind), b, rise, &eyes);
                p.m = 0.0;
                p.l = chopped ? 0.0 : v * level;
                p.colour = colour;
                p.eyes = eyes;
            }
        }
        if (lampOn(p) == false || chopped)
            continue;
        if (p.kind == Bars)
        {
            // the line goes over it beam by beam
            int eyes = 0;
            for (int eye = 0; eye < 8; eye++)
            {
                const qreal v = p.y + (eye - 3.5) / 8.0 * 0.085;         // (eyeY(), trackcontrol.cpp)
                if (passed(1000 + 8 * i + eye, m_pull.isNew(v)) < NEXT_EYE_BEATS)
                    eyes |= 1 << eye;
            }
            if (eyes != 0)
            {
                p.m = 0.0;
                p.l = level;
                p.eyes = eyes;
                p.colour = his ? colour : m_hues.value(p.group);
                p.white = false;             // TRACK_APP_WHITE_R718
            }
            continue;
        }
        const qreal flare = p.kind == Minis ? 0.0 : NEXT_FLARE * level * std::exp(-NEXT_FLARE_FALL * since);
        if (flare > 0.03 && flare > p.l)
        {
            p.l = flare;
            p.white = false;
            p.colour = his ? colour : p.kind == Strobes ? m_others.value(p.group) : m_hues.value(p.group);
        }
    }
}

/* =====================================================================
 *  TrackEngine's side of it: what the page, the phone and a controller call
 * ===================================================================== */

QVariantMap TrackEngine::controlNextLook() const { return m_control->pullLook(); }
QVariantMap TrackEngine::controlNextAt() const { return m_control->pullAt(); }
void TrackEngine::controlNextPull(int phase, qreal y) { m_control->pullStrip(phase, y); }
void TrackEngine::controlNextFader(qreal v) { m_control->pullFader(v); }
