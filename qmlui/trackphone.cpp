/*
  Q Light Controller Plus
  trackphone.cpp

  TRACK_APP_CONTROL_PHONE_R713: CONTROL on the phone - its door (see trackphone.h)

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QVariantList>
#include <QVariantMap>
#include <QDebug>
#include <cmath>

#include "trackphone.h"
#include "trackengine.h"

#define TRACK_PHONE_NIGHT 1              // the engine has MIDNIGHT and ON TOP (patch_17b.py writes 0 where it has not)
#define TRACK_PHONE_TOP 1
#define TRACK_PHONE_WHITE 1              // ... and WHITE (R718)

namespace
{
constexpr int HitLate = 150;             // a hit, a touch, a throw older than this is not played any more
constexpr int StandLate = 1000;          // ... what stands (his line, a colour, CROWD, a place that is kept) may come later
constexpr int Silence = 600;             // nobody has named the finger for so long: it is gone
constexpr int Repeat = 400;              // "still held" to the engine
constexpr int Kept = 2500;               // an event is of no use to a phone after this
constexpr int MostPhones = 12;

const int PhoneHand = 2;                 // TrackEngine::controlBy: whose hand

qreal part(const QStringList &a, int i)  // thousandths
{
    bool ok = false;
    const int v = a.value(i).toInt(&ok);
    return ok ? qBound(0, v, 1000) / 1000.0 : 0.0;
}

int thousandth(qreal v)
{
    return qRound(qBound(0.0, v, 1.0) * 1000.0);
}

// JSON by hand: short, always in the same order (the texts are the engine's own words)
QString word(const QString &s)
{
    QString out = QStringLiteral("\"");
    for (const QChar &c : s)
        if (c != QLatin1Char('"') && c != QLatin1Char('\\') && c.unicode() >= 0x20)
            out += c;
    return out + QLatin1Char('"');
}

QString words(const QStringList &list)
{
    QStringList out;
    for (const QString &s : list)
        out << word(s);
    return QLatin1Char('[') + out.join(QLatin1Char(',')) + QLatin1Char(']');
}
} // namespace

TrackPhone::TrackPhone(TrackEngine *engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    m_clock.start();
    m_watch.setTimerType(Qt::PreciseTimer);
    m_watch.setInterval(50);
    connect(&m_watch, &QTimer::timeout, this, &TrackPhone::watch);
    connect(engine, &TrackEngine::controlChanged, this, &TrackPhone::changed);
    connect(engine, &TrackEngine::controlHit, this, &TrackPhone::hit);
    connect(engine, &TrackEngine::controlWave, this, &TrackPhone::wave);
    connect(engine, &TrackEngine::controlPoured, this, &TrackPhone::poured);
    connect(engine, &TrackEngine::controlSpotsFull, this, &TrackPhone::spotsFull);
    connect(engine, &TrackEngine::controlBurst, this, &TrackPhone::burst);           // TRACK_APP_CONTROL_PHONE3_R714
}

void TrackPhone::changed()
{
    m_changed = true;
}

/*********************************************************************
 * What has just begun, for the pages to draw
 *********************************************************************/

void TrackPhone::happened(QChar kind, const QString &rest)
{
    const qint64 now = m_clock.elapsed();
    while (m_events.isEmpty() == false && (now - m_events.first().at > Kept || m_events.count() > 40))
        m_events.removeFirst();
    if (m_phones.isEmpty())
        return;
    m_happened++;
    m_events.append(Event{ m_happened, now, QString(kind) + QLatin1Char(':') + QString::number(m_happened) + QLatin1Char(':')
                                            + QString::number(now) + QLatin1Char(':') + rest });
}

void TrackPhone::hit(const QString &type, bool loop, int ms)
{
    Q_UNUSED(loop)
    happened(QLatin1Char('h'), type + QLatin1Char(':') + QString::number(ms));
}

void TrackPhone::wave(qreal x, qreal y, qreal x2, qreal y2, int ms, bool loop)
{
    Q_UNUSED(loop)
    // (the far end may lie outside the walls: not cut)
    happened(QLatin1Char('w'), QStringLiteral("%1:%2:%3:%4:%5").arg(qRound(x * 1000)).arg(qRound(y * 1000)).arg(qRound(x2 * 1000)).arg(qRound(y2 * 1000)).arg(ms));
}

void TrackPhone::poured(const QString &colour, qreal x, qreal y, qreal reach, int ms)
{
    happened(QLatin1Char('p'), QStringLiteral("%1:%2:%3:%4:%5").arg(colour).arg(thousandth(x)).arg(thousandth(y)).arg(qRound(reach * 1000)).arg(ms));
}

void TrackPhone::spotsFull()
{
    happened(QLatin1Char('f'), QString());
}

/*********************************************************************
 * The engine's calls
 *********************************************************************/

bool TrackPhone::isPlace(const QString &key) const
{
    return key == QLatin1String("back") || key == QLatin1String("dj") || key == QLatin1String("left") || key == QLatin1String("right");
}

bool TrackPhone::isPad(const QString &key) const
{
    return key == QLatin1String("bars") || key == QLatin1String("strobes") || key == QLatin1String("heads") || key == QLatin1String("laser") || isPlace(key);
}

void TrackPhone::press(const QString &key, bool down, bool quiet, int late)
{
    m_engine->controlBy(PhoneHand, qBound(0, late, HitLate));
    if (isPlace(key))
        m_engine->controlPlace(key, down, quiet);
    else
        m_engine->controlPad(key, down, quiet);
    m_engine->controlBy(0, 0);
}

void TrackPhone::stands(const QString &key, bool on, bool held)
{
    m_engine->controlBy(PhoneHand, 0);
    if (key == QLatin1String("crowd"))
        m_engine->controlCrowd(on, held);
    else if (key == QLatin1String("roof"))
        m_engine->controlRoof(on, held);
    else if (key == QLatin1String("black"))
        m_engine->controlBlackout(on, held);
    else
        m_engine->controlFlip(on, held);
    m_engine->controlBy(0, 0);
}

bool TrackPhone::heldByOthers(const Phone *phone, const QString &key) const
{
    for (auto it = m_phones.constBegin(); it != m_phones.constEnd(); ++it)
        if (&it.value() != phone && it.value().holds.contains(key))
            return true;
    return false;
}

/** TRACK_APP_TWOPHONES_R716: one hand at a time has it, the one that came last. The other phone's finger is only not listened to any more: this one takes over from where it was */
void TrackPhone::onlyMine(const Phone &phone, const QString &key)
{
    for (Phone &other : m_phones)
        if (&other != &phone)
            other.holds.remove(key);
}

/** TRACK_APP_MIDNIGHT_R717: his finger on MIDNIGHT: 0 down, 1 still there, 2 up. The engine counts from when it was, not from when the line came */
void TrackPhone::night(int phase, int late)
{
#if TRACK_PHONE_NIGHT
    m_engine->controlBy(PhoneHand, qBound(0, late, StandLate));
    m_engine->controlMidnight(phase);
    m_engine->controlBy(0, 0);
#else
    Q_UNUSED(phase)
    Q_UNUSED(late)
#endif
}

/** TRACK_APP_WHITE_R718: his finger on WHITE: 0 down, 1 still there, 2 up, 3 gone without a word. Tap or hold is reckoned from when it was, not from when the line came */
void TrackPhone::white(int phase, int late)
{
#if TRACK_PHONE_WHITE
    m_engine->controlBy(PhoneHand, qBound(0, late, StandLate));
    m_engine->controlWhiteKey(phase);
    m_engine->controlBy(0, 0);
#else
    Q_UNUSED(phase)
    Q_UNUSED(late)
#endif
}

/** the finger is gone - lifted, or nobody has named it. (The hold itself is out of its phone's list already.) */
void TrackPhone::letGo(const QString &key, const Hold &hold)
{
    if (hold.began == false)
        return;
    if (letGoHand(key, hold))                    // TRACK_APP_CONTROL_PHONE3_R714
        return;
    if (isPad(key))
    {
        if (heldByOthers(nullptr, key) == false)
            press(key, false, false, 0);
        return;
    }
    if (key == QLatin1String("crowd") || key == QLatin1String("roof") || key == QLatin1String("flip") || key == QLatin1String("black"))
    {
        stands(key, false, false);
        return;
    }
    if (key == QLatin1String("mid"))             // TRACK_APP_MIDNIGHT_R717: a phone gone quiet has made its tap all the same: he let go when it was last heard
    {
        night(2, int(qBound(qint64(0), m_clock.elapsed() - hold.heard, qint64(StandLate))));
        return;
    }
    if (key == QLatin1String("white"))           // TRACK_APP_WHITE_R718: ... on WHITE it is off: nobody knows whether he still holds
    {
        white(3, 0);
        return;
    }
    if (key == QLatin1String("slow"))            // TRACK_APP_SLOWMO_R742
    {
        m_engine->controlSlow(2, false);
        return;
    }
    m_engine->controlBy(PhoneHand, 0);
    if (key == QLatin1String("touch"))
        m_engine->controlTouch(3, hold.x, hold.y);
    else if (key == QLatin1String("point"))
        m_engine->controlPoint(3, hold.x, hold.y);
    else if (key == QLatin1String("lift"))
        m_engine->controlLift(hold.x, false);
    else if (key == QLatin1String("dark"))
        m_engine->controlDark(false);
    else if (key == QLatin1String("wind"))
        m_engine->controlWind(false);
    m_engine->controlBy(0, 0);
}

/** "still held", in the engine's own words */
void TrackPhone::again(const QString &key, const Hold &hold)
{
    if (hold.began == false)
        return;
    if (againHand(key, hold))                    // TRACK_APP_CONTROL_PHONE3_R714
        return;
    if (isPad(key))
    {
        press(key, true, true, 0);           // (quiet: were the engine to have forgotten the finger, this is no hit)
        return;
    }
    if (key == QLatin1String("crowd") || key == QLatin1String("roof") || key == QLatin1String("flip") || key == QLatin1String("black"))
    {
        stands(key, true, true);
        return;
    }
    if (key == QLatin1String("slow"))            // TRACK_APP_SLOWMO_R742
    {
        m_engine->controlSlow(2, true);
        return;
    }
    if (key == QLatin1String("mid"))             // TRACK_APP_MIDNIGHT_R717: only the phone's own word makes a hold of it ("mid|1")
        return;
    if (key == QLatin1String("white"))           // TRACK_APP_WHITE_R718
    {
        white(1, 0);
        return;
    }
    m_engine->controlBy(PhoneHand, 0);
    if (key == QLatin1String("touch"))
        m_engine->controlTouch(1, hold.x, hold.y);
    else if (key == QLatin1String("point"))
        m_engine->controlPoint(1, hold.x, hold.y);
    else if (key == QLatin1String("lift"))
        m_engine->controlLift(hold.x, true);
    else if (key == QLatin1String("dark"))
        m_engine->controlDark(true);
    else if (key == QLatin1String("wind"))
        m_engine->controlWind(true);
    m_engine->controlBy(0, 0);
}

void TrackPhone::watch()
{
    const qint64 now = m_clock.elapsed();
    // the app itself stood still for a moment (a track is loaded): what the phones said meanwhile is not read yet
    const bool late = now - m_watched > 250;
    m_watched = now;
    if (m_engine.isNull())
        return;
    bool any = false;
    for (auto it = m_phones.begin(); it != m_phones.end(); ++it)
    {
        const QStringList keys = it.value().holds.keys();
        for (const QString &key : keys)
        {
            Hold &hold = it.value().holds[key];
            if (late == false && now - hold.heard > Silence)
            {
                const Hold gone = it.value().holds.take(key);
                letGo(key, gone);
                m_engine->noteRemote(QStringLiteral("control-gone"), key);
                continue;
            }
            any = true;
            behindHand(key, hold, now);          // TRACK_APP_CONTROL_PHONE3_R714
            if (now - hold.said < Repeat)
                continue;
            hold.said = now;
            again(key, hold);
        }
    }
    if (any == false)
        m_watch.stop();
}

/*********************************************************************
 * The phone's lines
 *********************************************************************/

QString TrackPhone::line(const QString &text)
{
    const QStringList a = text.split(QLatin1Char('|'));
    bool ok = false;
    const quint32 number = a.value(2).toUInt(&ok);
    const QString who = a.value(1);
    if (m_engine.isNull() || ok == false || a.count() < 6 || who.isEmpty() || who.size() > 12 || text.size() > 8000)
        return QStringLiteral("TRACKERR|not a line of CONTROL");
    const qint64 now = m_clock.elapsed();
    if (m_phones.contains(who) == false)
    {
        // a page that was closed, or loaded again, holds nothing
        for (auto it = m_phones.begin(); it != m_phones.end();)
        {
            if (it.value().holds.isEmpty() && (now - it.value().heard > 60000 || m_phones.count() >= MostPhones))
                it = m_phones.erase(it);
            else
                ++it;
        }
        if (m_phones.count() >= MostPhones)
            return QStringLiteral("TRACKERR|too many phones");
    }
    Phone &phone = m_phones[who];
    phone.heard = now;
    const qint64 when = a.value(3).toLongLong(&ok);
    const int late = ok ? int(qBound(qint64(0), now - when, qint64(1000000))) : 0;
    looks(a.value(5));                           // TRACK_APP_CONTROL_PHONE3_R714
    carryOut(phone, number, late, a.value(5), a.mid(6));
    if (a.value(5) == QLatin1String("geo"))
        return placesHands();                    // TRACK_APP_CONTROL_PHONE3_R714
    return answer(phone, number, a.value(4).toUInt());
}

void TrackPhone::carryOut(Phone &phone, quint32 number, int late, const QString &what, const QStringList &a)
{
    const qint64 now = m_clock.elapsed();
    const bool on = a.value(0) == QLatin1String("1");
    const auto hold = [&](const QString &key, bool began, qreal x = 0.0, qreal y = 0.0) {
        Hold h;
        h.press = number;
        h.heard = h.said = now;
        h.began = began;
        h.x = x;
        h.y = y;
        phone.holds.insert(key, h);
        if (m_watch.isActive() == false)
        {
            m_watched = now;
            m_watch.start();
        }
    };
    // is this line about the finger that holds now? (a line out of a connection that was dropped may still arrive)
    const auto mine = [&](const QString &key, int i) {
        const auto it = phone.holds.constFind(key);
        return it != phone.holds.constEnd() && it.value().press == a.value(i).toUInt();
    };

    if (what == QLatin1String("say"))                            // "say|bars:17,touch:21"
    {
        const QStringList held = a.value(0).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &h : held)
        {
            const auto it = phone.holds.find(h.section(QLatin1Char(':'), 0, 0));
            if (it != phone.holds.end() && it.value().press == h.section(QLatin1Char(':'), 1, 1).toUInt())
                it.value().heard = now;
        }
    }
    else if (what == QLatin1String("off"))                       // hidden, another tab: everything of this phone
    {
        const QHash<QString, Hold> all = phone.holds;
        phone.holds.clear();
        for (auto it = all.constBegin(); it != all.constEnd(); ++it)
            letGo(it.key(), it.value());
    }
    else if (what == QLatin1String("pad") && isPad(a.value(0)))  // "pad|bars|1", "pad|bars|0|<press>"
    {
        const QString key = a.value(0);
        if (a.value(1) == QLatin1String("1"))
        {
            // another phone is on it: the engine takes a second "down" for "still held", and this is a hit
            if (phone.holds.contains(key) || heldByOthers(&phone, key))
                press(key, false, false, 0);
            press(key, true, late > HitLate, late);
            hold(key, true);
        }
        else if (mine(key, 2))
            letGo(key, phone.holds.take(key));
    }
    else if (what == QLatin1String("touch") || what == QLatin1String("point") || what == QLatin1String("throw") || what == QLatin1String("draw"))
        surface(phone, what, number, late, a);
    else if (what == QLatin1String("lift"))                      // "lift|0|p", "lift|1|p|<press>", "lift|2|p|<press>"
    {
        const int phase = a.value(0).toInt();
        const qreal p = part(a, 1);
        if (phase == 0 ? late > StandLate : mine(what, 2) == false)
            return;
        if (phase == 0)
        {
            onlyMine(phone, what);                               // TRACK_APP_TWOPHONES_R716
            hold(what, true, p);
        }
        Hold &h = phone.holds[what];
        h.x = p;
        h.heard = h.said = now;
        if (phase == 2)
            letGo(what, phone.holds.take(what));
        else
        {
            m_engine->controlBy(PhoneHand, 0);
            m_engine->controlLift(p, true);
            m_engine->controlBy(0, 0);
        }
    }
    else if (what == QLatin1String("crowd") || what == QLatin1String("roof") || what == QLatin1String("flip") || what == QLatin1String("black"))
    {
        const QString how = a.value(1);                          // "crowd|1|held", "crowd|1|stay|<press>", "crowd|0|off|<press>", "crowd|0"
        if (how == QLatin1String("held"))
        {
            if (on == false || late > StandLate)
                return;
            stands(what, true, true);
            hold(what, true);
        }
        else if (how.isEmpty())
        {
            phone.holds.remove(what);
            if (on == false)
                stands(what, false, false);
        }
        else if (mine(what, 2))
        {
            phone.holds.remove(what);
            stands(what, on, false);
        }
    }
    else if (what == QLatin1String("slow"))      // TRACK_APP_SLOWMO_R742: held, on this phone or that one
    {
        if (on == false)
        {
            if (mine(what, 1))
                letGo(what, phone.holds.take(what));
            return;
        }
        if (late > HitLate)
            return;
        hold(what, true);
        m_engine->controlSlow(2, true);
    }
    else if (what == QLatin1String("dark"))
    {
        if (on == false)
        {
            if (mine(what, 1))
                letGo(what, phone.holds.take(what));
            return;
        }
        if (late > StandLate)
            return;
        // (a second "down" on a room that is dark would bring the light back)
        const bool begins = m_engine->controlDarkBeats() == 0;
        hold(what, begins);
        if (begins)
        {
            m_engine->controlBy(PhoneHand, 0);
            m_engine->controlDark(true);
            m_engine->controlBy(0, 0);
        }
    }
    else if (what == QLatin1String("undark"))
    {
        phone.holds.remove(QStringLiteral("dark"));
        if (m_engine->controlDarkBeats() == 0)
            return;
        m_engine->controlBy(PhoneHand, 0);
        m_engine->controlDark(true);
        m_engine->controlDark(false);
        m_engine->controlBy(0, 0);
    }
    else if (what == QLatin1String("wind"))
    {
        if (on == false)
        {
            if (mine(what, 1))
                letGo(what, phone.holds.take(what));
            return;
        }
        if (late > StandLate)
            return;
        hold(what, true);
        m_engine->controlBy(PhoneHand, 0);
        m_engine->controlWind(true);
        m_engine->controlBy(0, 0);
    }
#if TRACK_PHONE_NIGHT
    else if (what == QLatin1String("mid"))                       // TRACK_APP_MIDNIGHT_R717: "mid|0", "mid|1|<press>" (0.6 s after the touch, then every second), "mid|2|<press>". What runs is ended with "end|MIDNIGHT"
    {
        const int phase = a.value(0).toInt();
        if (phase > 0)
        {
            if (mine(what, 1) == false)
                return;
            if (phase == 1)
                phone.holds[what].heard = now;
            else
                phone.holds.remove(what);
            night(phase == 1 ? 1 : 2, late);
            return;
        }
        // (a tap is "begin", never "the other way": two phones, or a line that comes twice, do not take the count away again)
        if (late > StandLate || m_engine->controlMidnightReady() == false || m_engine->controlCount().isEmpty() == false)
            return;
        hold(what, true);
        night(0, late);
    }
#endif
#if TRACK_PHONE_NIGHT
    else if (what == QLatin1String("bell"))                      // TRACK_APP_NEWYEAR_R730: a tap in time with the town hall, while the engine says that the key is one
    {
        if (late <= StandLate && m_engine->controlCount().value(QStringLiteral("state")).toString() == QLatin1String("bell"))
            night(0, late);
    }
#endif
#if TRACK_PHONE_WHITE
    else if (what == QLatin1String("white"))                     // TRACK_APP_WHITE_R718: "white|0" (on), "white|2|<press>" (lifted), "white|3|<press>" (taken away). It is on: "whiteoff"
    {
        const int phase = a.value(0).toInt();
        if (phase > 0)
        {
            if (mine(what, 1) == false)
                return;
            phone.holds.remove(what);
            white(phase == 2 ? 2 : 3, late);
            return;
        }
        // (a touch here is "on", never "the other way": two phones, or a line that comes twice, do not turn it off again)
        if (late > StandLate || m_engine->controlWhite())
            return;
        hold(what, true);
        white(0, late);
    }
    else if (what == QLatin1String("whiteoff"))
    {
        if (late <= StandLate)
            m_engine->setControlWhite(false);
    }
#endif
    else if (carryHands(phone, number, late, what, a))
        return;                                                  // TRACK_APP_CONTROL_PHONE3_R714: page 3's
    else if (late > StandLate && what != QLatin1String("move") && what != QLatin1String("drop"))
        return;                                                  // a wish out of a hole in the net: he has given it up long ago
    else if (what == QLatin1String("again"))
    {
        if (m_engine->controlAgainOn() != on)
            m_engine->controlAgain();
    }
#if TRACK_PHONE_TOP
    else if (what == QLatin1String("top"))                       // TRACK_APP_ONTOP_R717: "top|1", "top|0": what it shall be
    {
        if (m_engine->controlOnTop() != on)
            m_engine->setControlOnTop(on);
    }
#endif
    else if (what == QLatin1String("ball"))
    {
        if ((m_engine->controlBallState() > 0) != on)
            m_engine->controlBall();
    }
    else if (what == QLatin1String("wait"))
    {
        if (m_engine->controlWaiting() == on)
            return;
        if (on == false && m_engine->controlWaitCount() > 0)
            m_engine->controlWaitClear();
        else
            m_engine->controlWait();
    }
    else if (what == QLatin1String("waitone"))
    {
        if (m_engine->controlWaiting() && m_engine->controlWaitOnOne() != on)
            m_engine->controlWaitNow();
    }
    else if (what == QLatin1String("waitclear"))
        m_engine->controlWaitClear();
    else if (what == QLatin1String("end"))                       // a chip, or a key tapped while it blinks
        m_engine->controlEnd(a.value(0));
    else if (what == QLatin1String("pourback"))
        m_engine->controlPourBack();
    else if (what == QLatin1String("undraw"))
        m_engine->controlDrawStop();
    else if (what == QLatin1String("keep"))
        m_engine->controlSpotKeep(part(a, 0), part(a, 1));
    else if (what == QLatin1String("move"))
        m_engine->controlSpotMove(a.value(0).toInt(), part(a, 1), part(a, 2));
    else if (what == QLatin1String("drop"))
        m_engine->controlSpotDrop(a.value(0).toInt());
    else if (what == QLatin1String("go"))
        m_engine->controlSpotGo(a.value(0).toInt(), a.value(1) == QLatin1String("1"));
    else if (what == QLatin1String("pour"))
        m_engine->controlPour(a.value(0), part(a, 1), part(a, 2));
}

/** "touch|0..3|x|y|<press>" (page 1) and "point|..." (page 2), and how they may end: "throw|x|y|dx|dy|fast|<press>", "draw|ms|x,y;x,y;...|<press>" */
void TrackPhone::surface(Phone &phone, const QString &what, quint32 number, int late, const QStringList &a)
{
    const qint64 now = m_clock.elapsed();
    const bool thrown = what == QLatin1String("throw"), drawn = what == QLatin1String("draw");
    const QString key = thrown ? QStringLiteral("touch") : drawn ? QStringLiteral("point") : what;
    const auto light = [&](int phase, qreal x, qreal y) {
        m_engine->controlBy(PhoneHand, qBound(0, late, HitLate));
        if (key == QLatin1String("touch"))
            m_engine->controlTouch(phase, x, y);
        else
            m_engine->controlPoint(phase, x, y);
        m_engine->controlBy(0, 0);
    };
    const int phase = thrown || drawn ? 2 : a.value(0).toInt();
    if (phase == 0)
    {
        for (Phone &other : m_phones)                            // one finger at a time has the light: the one that came last
            if (&other != &phone)
                other.holds.remove(key);
        Hold h;
        h.press = number;
        h.heard = h.said = now;
        h.x = part(a, 1);
        h.y = part(a, 2);
        h.began = late <= HitLate;
        phone.holds.insert(key, h);
        if (m_watch.isActive() == false)
        {
            m_watched = now;
            m_watch.start();
        }
        if (h.began)
            light(0, h.x, h.y);
        return;
    }
    const auto it = phone.holds.find(key);
    if (it == phone.holds.end() || it.value().press != a.value(thrown ? 5 : drawn ? 2 : 3).toUInt())
        return;
    if (phase == 1)
    {
        Hold &h = it.value();
        h.heard = now;
        if (late > HitLate)                                      // a newer place is on its way
            return;
        h.x = part(a, 1);
        h.y = part(a, 2);
        h.said = now;
        light(h.began ? 1 : 0, h.x, h.y);
        h.began = true;
        return;
    }
    const Hold h = phone.holds.take(key);
    if (thrown && h.began && late <= HitLate)
    {
        m_engine->controlBy(PhoneHand, late);
        m_engine->controlThrow(part(a, 0), part(a, 1), a.value(2).toInt() / 1000.0, a.value(3).toInt() / 1000.0, a.value(4) == QLatin1String("1"));
        m_engine->controlBy(0, 0);
    }
    else if (drawn && late <= StandLate)
    {
        QVariantList points;
        const QStringList list = a.value(1).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (int i = 0; i < list.count() && i < 400; i++)
            points << part(list.at(i).split(QLatin1Char(',')), 0) << part(list.at(i).split(QLatin1Char(',')), 1);
        m_engine->controlBy(PhoneHand, 0);
        if (h.began == false && points.count() >= 2)
            m_engine->controlPoint(0, points.at(0).toDouble(), points.at(1).toDouble());
        m_engine->controlDraw(points, qBound(1, a.value(0).toInt(), 60000));
        m_engine->controlBy(0, 0);
    }
    else if (h.began)
    {
        if (thrown || drawn || phase == 3)
            light(3, h.x, h.y);
        else
            light(2, part(a, 1), part(a, 2));
    }
}

/*********************************************************************
 * The answer
 *********************************************************************/

QString TrackPhone::state()
{
    TrackEngine *e = m_engine;
    const auto n = [](qreal v) { return QString::number(thousandth(v)); };
    const auto b = [](bool v) { return v ? QStringLiteral("1") : QStringLiteral("0"); };
    QString s = QStringLiteral("{\"r\":") + b(e->controlReady());
    s += QStringLiteral(",\"o\":") + words(e->controlOn()) + QStringLiteral(",\"po\":") + words(e->controlPlacesOn());
    s += QStringLiteral(",\"bo\":") + b(e->blackout()) + QStringLiteral(",\"dk\":") + QString::number(e->controlDarkBeats())
       + (e->controlDarkDrop() ? QStringLiteral(",\"dd\":1") : QString());                         // TRACK_APP_LANDDROP_R726
    s += QStringLiteral(",\"ag\":[") + QString::number(e->controlAgainBars()) + QLatin1Char(',') + b(e->controlAgainOn()) + QStringLiteral("],\"mk\":[");
    QStringList marks;
    const QVariantList heard = e->controlAgainMarks();
    for (const QVariant &v : heard)
    {
        const QVariantMap m = v.toMap();
        QString one = QLatin1Char('[') + QString::number(m.value(QStringLiteral("t")).toDouble(), 'f', 3) + QLatin1Char(',') + word(m.value(QStringLiteral("k")).toString());
        if (m.contains(QStringLiteral("w")))
            one += QLatin1Char(',') + QString::number(m.value(QStringLiteral("w")).toDouble(), 'f', 3);
        marks << one + QLatin1Char(']');
    }
    s += marks.join(QLatin1Char(',')) + QStringLiteral("],\"wi\":[") + b(e->controlWindOn()) + QLatin1Char(',') + QString::number(e->controlWindBeats()) + QLatin1Char(',') + word(e->controlWindTo());
    s += QStringLiteral("],\"ba\":") + QString::number(e->controlBallState());
    s += QStringLiteral(",\"wa\":[") + b(e->controlWaiting()) + QLatin1Char(',') + word(e->controlWaitFor()) + QLatin1Char(',') + QString::number(e->controlWaitCount()) + QLatin1Char(',') + b(e->controlWaitOnOne());
    s += QStringLiteral("],\"cr\":") + QString::number(e->controlCrowdState()) + QStringLiteral(",\"ro\":") + QString::number(e->controlRoofState());
    s += QStringLiteral(",\"rh\":") + b(e->controlRoofHas()) + QStringLiteral(",\"fl\":") + QString::number(e->controlFlipState()) + QStringLiteral(",\"fd\":") + b(e->controlFlipped());
    s += QStringLiteral(",\"li\":") + QString::number(e->controlLiftState()) + QStringLiteral(",\"tap\":") + QString::number(e->controlTapMs()) + QStringLiteral(",\"sp\":[");
    QStringList spots;
    const QVariantList kept = e->controlSpots();
    for (const QVariant &v : kept)
    {
        const QVariantMap m = v.toMap();
        spots << QStringLiteral("[%1,%2,%3,%4]").arg(m.value(QStringLiteral("n")).toInt()).arg(m.value(QStringLiteral("x")).toDouble(), 0, 'f', 3)
                     .arg(m.value(QStringLiteral("y")).toDouble(), 0, 'f', 3).arg(m.value(QStringLiteral("state")).toInt());
    }
    s += spots.join(QLatin1Char(',')) + QStringLiteral("],\"go\":[");
    QStringList going;                       // what goes on by itself, for the chips
    const QVariantList list = e->controlGoing();
    for (const QVariant &v : list)
        going << QLatin1Char('[') + word(v.toMap().value(QStringLiteral("what")).toString()) + QLatin1Char(',') + QString::number(v.toMap().value(QStringLiteral("state")).toInt())
               + (v.toMap().contains(QStringLiteral("drop")) ? QLatin1Char(',') + QString::number(v.toMap().value(QStringLiteral("drop")).toInt()) : QString()) + QLatin1Char(']');       // TRACK_APP_LANDDROP_R726
    s += going.join(QLatin1Char(',')) + QLatin1Char(']');
    const QVariantMap figure = e->controlFigure();
    if (figure.isEmpty() == false)
    {
        QStringList points;
        const QVariantList at = figure.value(QStringLiteral("points")).toList();
        for (const QVariant &v : at)
            points << n(v.toDouble());
        s += QStringLiteral(",\"fg\":[") + b(figure.value(QStringLiteral("closed")).toBool()) + QLatin1Char(',') + QString::number(figure.value(QStringLiteral("beats")).toInt())
           + QLatin1Char(',') + QString::number(figure.value(QStringLiteral("state")).toInt()) + QStringLiteral(",[") + points.join(QLatin1Char(',')) + QStringLiteral("]]");
    }
    s += QStringLiteral(",\"hu\":") + word(e->controlHue()) + QStringLiteral(",\"pa\":") + word(e->controlPartner()) + QStringLiteral(",\"co\":") + words(e->colourOverrides());
    if (e->controlWhy().isEmpty() == false)
        s += QStringLiteral(",\"y\":") + word(e->controlWhy());          // TRACK_APP_CONTROLSTART_R719: why its keys are dimmed
    if (e->startScene())
        s += QStringLiteral(",\"ss\":1");                               // ... and FLIP and WAIT FOR, which need the engine's looks, there
    s += stateHands();                           // TRACK_APP_CONTROL_PHONE3_R714
#if TRACK_PHONE_NIGHT
    s += QStringLiteral(",\"mn\":") + b(e->controlMidnightReady());      // TRACK_APP_MIDNIGHT_R717. (Not there: no key)
#endif
#if TRACK_PHONE_TOP
    s += QStringLiteral(",\"tp\":") + b(e->controlOnTop());              // TRACK_APP_ONTOP_R717
#endif
#if TRACK_PHONE_WHITE
    s += QStringLiteral(",\"wh\":") + b(e->controlWhite());              // TRACK_APP_WHITE_R718. (Not there: no key)
#endif
    s += QStringLiteral(",\"sl\":") + b(e->controlSlowOn());             // TRACK_APP_SLOWMO_R742
    return s + QLatin1Char('}');
}

QString TrackPhone::answer(Phone &phone, quint32 number, uint version)
{
    TrackEngine *e = m_engine;
    const qint64 now = m_clock.elapsed();
    if (m_changed || now - m_stateMs > 200)
    {
        m_changed = false;
        m_stateMs = now;
        const QString s = state();
        if (s != m_state)
        {
            m_state = s;
            m_version++;
        }
    }
    const QLatin1Char bar('|'), comma(',');
    const auto n = [](qreal v) { return QString::number(thousandth(v)); };
    QString out = QStringLiteral("TRACKC|") + QString::number(number) + bar + QString::number(now) + bar + QString::number(m_version) + bar;
    out += QString::number(e->controlBar(), 'f', 3) + comma + QString::number(e->controlBeatMs()) + comma + e->controlNext() + comma + QString::number(e->controlNextBeats()) + bar;
    out += (e->controlAgainBars() > 0 ? n(e->controlAgainPos()) : QString()) + comma + (e->controlWindOn() ? n(e->controlWindPos()) : QString()) + comma
         + (e->controlLiftState() > 0 ? n(e->controlLiftAt()) : QString()) + comma + (e->controlFigure().isEmpty() ? QString() : n(e->controlFigurePos()));
    const QVariantMap spot = e->controlSpot();
    if (spot.isEmpty() == false)
        out += comma + n(spot.value(QStringLiteral("x")).toDouble()) + comma + n(spot.value(QStringLiteral("y")).toDouble()) + comma
             + (spot.value(QStringLiteral("down")).toBool() ? QLatin1Char('1') : QLatin1Char('0')) + comma + QString::number(spot.value(QStringLiteral("page"), 1).toInt())
             + comma + n(spot.value(QStringLiteral("pool")).toDouble());
    QString hands = movingHands();               // TRACK_APP_CONTROL_PHONE3_R714: the tenth
#if TRACK_PHONE_NIGHT
    const QVariantMap count = e->controlCount();                 // TRACK_APP_MIDNIGHT_R717: "M:<state> <left> <thousandths of the one that runs>"
    if (count.isEmpty() == false)
        hands = QStringLiteral("M:%1 %2 %3").arg(count.value(QStringLiteral("state")).toString()).arg(count.value(QStringLiteral("left")).toInt()).arg(thousandth(count.value(QStringLiteral("frac")).toDouble()))
              + (hands.isEmpty() ? QString() : QLatin1Char(';') + hands);
#endif
    if (hands.isEmpty() == false)
        out += (spot.isEmpty() ? QStringLiteral(",,,,,") : QString()) + comma + hands;
    out += bar;
    bool first = true;
    for (const Event &event : std::as_const(m_events))
    {
        if (event.number <= phone.seen || now - event.at > Kept)
            continue;
        if (first == false)
            out += QLatin1Char(';');
        first = false;
        out += event.text;
        phone.seen = event.number;
    }
    if (version != m_version)
        out += bar + m_state;
    return out;
}
