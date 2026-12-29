/*
  Q Light Controller Plus
  trackphone3.cpp

  TRACK_APP_CONTROL_PHONE3_R714: CONTROL's page 3 (HANDS), TWO FINGERS and the strip NEXT on the phone - their part of the door
  (trackphone.h; the calls: r25/CONTRACT.md; the lines: r25/phone/WIRE3.md).

  A finger has a number of the engine's from here (ten a phone, no two alike whichever phone they come from), is held as everything
  else of a phone is held, and is cancelled when nobody has named it for 600 ms. LASER, HARP and FIRE hear every place he has been;
  the others the newest. A place that comes too late is not played: only the newest of them, once nothing fresher has come.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QVariantList>
#include <QVariantMap>
#include <QMetaType>
#include <QSet>

#include "trackphone.h"
#include "trackengine.h"

#define TRACK_PHONE_NEXT 1               // the engine has the strip NEXT (patch_15b.py writes 0 when it has not)

namespace
{
constexpr int HandLate = 150;            // a finger older than this begins nothing, and its places are not drawn one after the other any more
constexpr int WishLate = 1000;           // ... HARP's strings and FIRE's rubbing are heard this long; a key, a word
constexpr int LiftWay = 250;             // TRACK_APP_PUSH_R716: so much of his way before the lift comes with the lift
constexpr int Fresher = 50;              // so long a late place waits for a fresher one
constexpr int MostPoints = 200;          // of one finger in one line (controlFingerPath)
const int PhoneHand = 2;                 // TrackEngine::controlBy: whose hand

qreal at(const QString &s)               // thousandths
{
    bool ok = false;
    const int v = s.toInt(&ok);
    return ok ? qBound(0, v, 1000) / 1000.0 : 0.0;
}

QVariantList placesOf(const QString &list)                       // "x,y;x,y;..."
{
    QVariantList out;
    const QStringList all = list.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (int i = qMax(0, int(all.count()) - MostPoints); i < all.count(); i++)
    {
        const int comma = int(all.at(i).indexOf(QLatin1Char(',')));
        if (comma > 0)
            out << at(all.at(i).left(comma)) << at(all.at(i).mid(comma + 1));
    }
    return out;
}

QString quoted(const QString &s)         // (the engine's own words: no signs in them)
{
    QString out = s;
    out.remove(QLatin1Char('"')).remove(QLatin1Char('\\'));
    return QLatin1Char('"') + out + QLatin1Char('"');
}

QString quoted(const QStringList &list)
{
    QStringList out;
    for (const QString &s : list)
        out << quoted(s);
    return QLatin1Char('[') + out.join(QLatin1Char(',')) + QLatin1Char(']');
}

bool heardWhole(const QString &play)     // the engine wants every place of it
{
    return play == QLatin1String("LASER") || play == QLatin1String("HARP") || play == QLatin1String("FIRE");
}
} // namespace

void TrackPhone::burst(const QString &what, qreal x, qreal y, int ms)
{
    happened(QLatin1Char('b'), QStringLiteral("%1:%2:%3:%4").arg(what).arg(qRound(x * 1000)).arg(qRound(y * 1000)).arg(ms));
}

/*********************************************************************
 * His fingers
 *********************************************************************/

int TrackPhone::freeFinger() const
{
    QSet<int> taken;
    for (const Phone &phone : m_phones)
        for (const Hold &hold : phone.holds)
            taken.insert(hold.finger);
    int n = 0;
    while (taken.contains(n))
        n++;
    return n;
}

TrackPhone::Hold &TrackPhone::holdHand(Phone &phone, const QString &key, quint32 number, bool began)
{
    Hold h;
    h.press = number;
    h.heard = h.said = m_clock.elapsed();
    h.began = began;
    phone.holds.insert(key, h);
    if (m_watch.isActive() == false)
    {
        m_watched = h.heard;
        m_watch.start();
    }
    return phone.holds[key];
}

/** The page says "say" as long as CONTROL is up on it, and "off" when it goes: the engine has all ready for whoever looks */
void TrackPhone::looks(const QString &what)
{
    if (what == QLatin1String("say"))
        m_engine->controlPhone(true);
    else if (what == QLatin1String("off"))
    {
        const qint64 now = m_clock.elapsed();
        int others = 0;
        for (const Phone &phone : std::as_const(m_phones))
            others += now - phone.heard < 2000 ? 1 : 0;
        if (others <= 1)                                         // (this one has just been heard)
            m_engine->controlPhone(false);
    }
}

/** What the engine is told about a hold of page 3, in one place. phase: 0 down, 1 still there or moved, 2 up, 3 cancelled */
void TrackPhone::sayHand(const QString &key, const Hold &hold, int phase, int late)
{
    m_engine->controlBy(PhoneHand, qBound(0, late, WishLate));
    if (hold.finger >= 0)
        m_engine->controlFinger(hold.play, hold.finger, phase, hold.x, hold.y);
    else if (key == QLatin1String("two"))
        m_engine->controlTwo(phase, hold.x, hold.y, hold.x2, hold.y2);
#if TRACK_PHONE_NEXT
    else if (key == QLatin1String("next"))
        m_engine->controlNextPull(phase, hold.y);
#endif
    m_engine->controlBy(0, 0);
}

/** He has moved: "x,y;x,y;..." since the last word */
void TrackPhone::moveHand(const QString &key, Hold &hold, const QVariantList &points, int late)
{
    const qint64 now = m_clock.elapsed();
    hold.heard = now;
    if (points.count() < 2)
        return;
    const bool whole = heardWhole(hold.play), harp = whole && hold.play != QLatin1String("LASER");
    if (hold.began == false)
    {
        if (late > HandLate)
        {
            hold.x = points.at(points.count() - 2).toDouble();   // (a finger out of a hole in the net begins with the first fresh place, or behindHand())
            hold.y = points.last().toDouble();
            hold.placed = now - late;
            return;
        }
        hold.x = points.at(0).toDouble();
        hold.y = points.at(1).toDouble();
        hold.began = true;
        hold.told = now - late;
        sayHand(key, hold, 0, late);
    }
    hold.placed = now - late;
    hold.x = points.at(points.count() - 2).toDouble();
    hold.y = points.last().toDouble();
    if (late > (harp ? WishLate : HandLate))
    {
        hold.behind = now;                                       // the newest there is, but old: watch() plays it when nothing fresher comes
        return;
    }
    hold.behind = 0;
    hold.said = now;
    hold.told = hold.placed;
    if (whole == false)
    {
        sayHand(key, hold, 1, late);
        return;
    }
    m_engine->controlBy(PhoneHand, qBound(0, late, HandLate));
    m_engine->controlFingerPath(hold.play, hold.finger, points);
    m_engine->controlBy(0, 0);
}

bool TrackPhone::letGoHand(const QString &key, const Hold &hold)
{
    if (hold.finger < 0 && key != QLatin1String("two") && key != QLatin1String("next"))
        return false;
    sayHand(key, hold, 3, 0);
    return true;
}

bool TrackPhone::againHand(const QString &key, const Hold &hold)
{
    if (hold.finger < 0 && key != QLatin1String("two") && key != QLatin1String("next"))
        return false;
    // (its newest place may be one that came too late: it is as old as it is)
    sayHand(key, hold, 1, hold.behind > 0 && hold.placed > 0 ? int(qBound(qint64(0), m_clock.elapsed() - hold.placed, qint64(WishLate))) : 0);
    return true;
}

void TrackPhone::behindHand(const QString &key, Hold &hold, qint64 now)
{
    if (hold.behind == 0 || now - hold.behind < Fresher)
        return;
    if (hold.began == false)
    {
        // it came down in a hole of the net and stands still: once a word about it has come a while after that one it is there, now
        if (hold.heard - hold.behind < Fresher)
            return;
        hold.behind = 0;
        hold.began = true;
        hold.said = now;
        hold.told = hold.placed;
        sayHand(key, hold, 0, 0);
        return;
    }
    hold.behind = 0;
    hold.said = now;
    hold.told = hold.placed;
    sayHand(key, hold, 1, hold.placed > 0 ? int(qMin(now - hold.placed, qint64(WishLate))) : HandLate);
}

/** TRACK_APP_PUSH_R716: he lets go, and the line has the last of his way with it: "hand|2|<slot>|x,y;x,y|<press>|<ms before the lift>,...|ROULETTE". What the engine has not heard
 *  of it is told now, each place with its own time: a push is as quick as his finger was, also when the page or the app stood still in the middle
 *  of it. ROULETTE is all in the letting go: a push nobody heard the beginning of counts whole, up to a second late */
void TrackPhone::liftHand(Phone &phone, const QString &key, const QStringList &a, int late)
{
    const auto it = phone.holds.constFind(key);
    const bool there = it != phone.holds.constEnd(), push = a.value(5) == QLatin1String("ROULETTE") && late <= WishLate;
    if (there ? it.value().press != a.value(3).toUInt() : push == false)
        return;                                                  // (another finger has that number by now, or it was let go of for him)
    Hold h;
    if (there)
        h = phone.holds.take(key);
    else
    {
        h.began = false;
        h.finger = freeFinger();
        h.play = a.value(5);
    }
    if (h.began == false && push == false && late > HandLate)
        return;
    const QVariantList places = placesOf(a.value(2));
    const QStringList ages = a.value(4).split(QLatin1Char(','));
    const qint64 up = m_clock.elapsed() - late;
    const int old = qMin(late, WishLate - LiftWay);              // (the engine hears of a second at most, and how long before the lift is what counts)
    for (int i = 0; 2 * i + 1 < places.count(); i++)
    {
        const int age = qBound(0, ages.value(i).toInt(), LiftWay);
        if (h.began && old == late && up - age <= h.told)
            continue;                                            // it knows
        h.x = places.at(2 * i).toDouble();
        h.y = places.at(2 * i + 1).toDouble();
        sayHand(key, h, h.began ? 1 : 0, old + age);
        h.began = true;
    }
    if (h.began)
        sayHand(key, h, 2, old);
}

/*********************************************************************
 * The phone's lines. True: it was one of these
 *********************************************************************/

bool TrackPhone::carryHands(Phone &phone, quint32 number, int late, const QString &what, const QStringList &a)
{
    const int phase = a.value(0).toInt();
    const auto mine = [&phone](const QString &key, const QString &press) {
        const auto it = phone.holds.constFind(key);
        return it != phone.holds.constEnd() && it.value().press == press.toUInt();
    };

    if (what == QLatin1String("game") || what == QLatin1String("gamego"))         // TRACK_APP_GAMES_R733: "game|PONG" its code is up, "game|" over, "gamego" it begins
    {
        if (late <= WishLate && what == QLatin1String("game"))
            m_engine->controlGameOpen(a.value(0));
        else if (late <= WishLate)
            m_engine->controlGameGo();
        return true;
    }
    if (what == QLatin1String("geo"))                            // (the answer is placesHands(): line())
        return true;
    if (what == QLatin1String("key"))                            // "key|SWING|" chosen, "key||SWING" none chosen and SWING ends, "key|-|SWING" SWING ends
    {
        if (late > WishLate)
            return true;
        m_engine->controlBy(PhoneHand, 0);
        if (a.value(0) != QLatin1String("-"))
            m_engine->controlChoose(a.value(0));
        if (a.value(1).isEmpty() == false)
            m_engine->controlEnd(a.value(1));
        m_engine->controlBy(0, 0);
        return true;
    }
    if (what == QLatin1String("hand"))
    {
        // "hand|0|<slot>|SWING|x,y", "hand|1|<slot>:<press>:x,y;x,y/<slot>:...", "hand|2|<slot>|x,y;x,y|<press>" (... "|<ages>|<play>": liftHand()), "hand|3|<slot>|<press>"
        if (phase == 1)
        {
            const QStringList fingers = a.value(1).split(QLatin1Char('/'), Qt::SkipEmptyParts);
            for (const QString &f : fingers)
            {
                const QString key = QLatin1Char('h') + f.section(QLatin1Char(':'), 0, 0);
                if (mine(key, f.section(QLatin1Char(':'), 1, 1)))
                    moveHand(key, phone.holds[key], placesOf(f.section(QLatin1Char(':'), 2)), late);
            }
            return true;
        }
        const QString key = QLatin1Char('h') + QString::number(qBound(0, a.value(1).toInt(), 9));
        if (phase == 0)
        {
            const QVariantList p = placesOf(a.value(3));
            if (p.count() < 2)
                return true;
            if (phone.holds.contains(key))
                letGo(key, phone.holds.take(key));
            const int finger = freeFinger();
            Hold &h = holdHand(phone, key, number, late <= HandLate);
            h.finger = finger;
            h.play = a.value(2);
            h.placed = h.told = m_clock.elapsed() - late;
            h.x = p.at(0).toDouble();
            h.y = p.at(1).toDouble();
            if (h.began)
                sayHand(key, h, 0, late);
            else
                h.behind = h.heard;
            return true;
        }
        if (phase == 2 && a.count() > 5)                         // TRACK_APP_PUSH_R716
        {
            liftHand(phone, key, a, late);
            return true;
        }
        if (mine(key, a.value(phase == 2 ? 3 : 2)) == false)
            return true;
        if (phase == 2)
            moveHand(key, phone.holds[key], placesOf(a.value(2)), late);
        const Hold h = phone.holds.take(key);
        if (h.began)
            sayHand(key, h, phase == 2 ? 2 : 3, late);
        return true;
    }
    if (what == QLatin1String("two"))                            // "two|0|x|y|x|y", "two|1|x|y|x|y|<press>", "two|2|...", "two|3|<press>"
    {
        if (phase == 0)
        {
            // it takes over from the first finger's light, whichever page that was on. One pair at a time: the one that came last
            for (Phone &other : m_phones)
            {
                for (const QString &one : { QStringLiteral("touch"), QStringLiteral("point"), what })
                {
                    if (other.holds.contains(one) == false)
                        continue;
                    const Hold gone = other.holds.take(one);
                    if (late > HandLate)                         // (the pair does not begin yet: nobody takes that light over)
                        letGo(one, gone);
                }
            }
            holdHand(phone, what, number, late <= HandLate);
        }
        else if (mine(what, a.value(phase == 3 ? 1 : 5)) == false)
            return true;
        Hold &h = phone.holds[what];
        h.heard = m_clock.elapsed();
        if (phase != 3)
        {
            h.x = at(a.value(1));
            h.y = at(a.value(2));
            h.x2 = at(a.value(3));
            h.y2 = at(a.value(4));
        }
        pairOrPull(phone, what, phase, late);
        return true;
    }
    if (what == QLatin1String("next"))                           // "next|0|y", "next|1|y|<press>", "next|2|y|<press>", "next|3|<press>"
    {
        if (phase == 0)
        {
            onlyMine(phone, what);                               // TRACK_APP_TWOPHONES_R716
            holdHand(phone, what, number, late <= HandLate);
        }
        else if (mine(what, a.value(phase == 3 ? 1 : 2)) == false)
            return true;
        Hold &h = phone.holds[what];
        h.heard = m_clock.elapsed();
        if (phase != 3)
            h.y = at(a.value(1));
        pairOrPull(phone, what, phase, late);
        return true;
    }
    return false;
}

/** TWO FINGERS and NEXT: one hold with one place, the newest */
void TrackPhone::pairOrPull(Phone &phone, const QString &key, int phase, int late)
{
    Hold &h = phone.holds[key];
    if (phase >= 2)
    {
        const Hold gone = phone.holds.take(key);
        if (gone.began)
            sayHand(key, gone, phase == 2 ? 2 : 3, late);
        return;
    }
    if (late > HandLate)
    {
        if (h.began || h.behind == 0)
            h.behind = h.heard;
        return;
    }
    h.behind = 0;
    h.said = h.heard;
    sayHand(key, h, h.began ? phase : 0, late);
    h.began = true;
}

/*********************************************************************
 * What the page draws
 *********************************************************************/

/** ... of the state: the keys, the chosen one, and the look that waits on the strip (0: nothing to pull; not there: no strip) */
QString TrackPhone::stateHands() const
{
    TrackEngine *e = m_engine;
    QString s = QStringLiteral(",\"hk\":") + quoted(e->controlKeys()) + QStringLiteral(",\"hn\":") + quoted(e->controlKeysOn()) + QStringLiteral(",\"kc\":") + quoted(e->controlKey());
#if TRACK_PHONE_NEXT
    const QVariantMap look = e->controlNextLook();
    const auto word = [&look](const char *name) { return quoted(look.value(QLatin1String(name)).toString()); };
    const auto list = [&look](const char *name) { return quoted(look.value(QLatin1String(name)).toStringList()); };
    s += look.isEmpty() ? QStringLiteral(",\"nl\":0")
                        : QStringLiteral(",\"nl\":[") + word("hue") + QLatin1Char(',') + word("other") + QLatin1Char(',') + list("types") + QLatin1Char(',') + word("nowHue") + QLatin1Char(',')
                              + word("nowOther") + QLatin1Char(',') + list("nowTypes") + QLatin1Char(']');
#endif
    // TRACK_APP_GAMES_R733: "gs" what can be played, "gm" what is open or runs: its name, does it run, the guests' key and code
    s += QStringLiteral(",\"gs\":") + quoted(e->controlGames());
    const QVariantMap game = e->controlGame();
    if (game.isEmpty() == false)
    {
        const QVariantMap guest = e->controlGuest();
        s += QStringLiteral(",\"gm\":[") + quoted(game.value(QStringLiteral("name")).toString()) + (game.value(QStringLiteral("state")).toString() == QLatin1String("open") ? QStringLiteral(",0,") : QStringLiteral(",1,"))
           + quoted(guest.value(QStringLiteral("key")).toString()) + QLatin1Char(',') + QString::number(guest.value(QStringLiteral("size")).toInt()) + QLatin1Char(',')
           + quoted(guest.value(QStringLiteral("bits")).toString()) + QLatin1Char(']');
    }
    return s;
}

/** ... of what moves: a letter for each play and its numbers, in thousandths; nothing runs = nothing */
QString TrackPhone::movingHands() const
{
    QStringList out;
    const QVariantMap all = m_engine->controlHands();
    for (auto it = all.constBegin(); it != all.constEnd(); ++it)
    {
        const QVariantMap m = it.value().toMap();
        QStringList v;
        const auto n = [&v](const QVariantMap &from, const char *name) { v << QString::number(qRound(from.value(QLatin1String(name)).toDouble() * 1000)); };
        const auto b = [&v, &m](const char *name) { v << (m.value(QLatin1String(name)).toDouble() > 0.5 ? QStringLiteral("1") : QStringLiteral("0")); };
        const auto many = [&v](const QVariant &list) { const QVariantList l = list.toList(); for (const QVariant &x : l) v << QString::number(qRound(x.toDouble() * 1000)); };
        const auto digits = [&m](const char *name, double times) {
            QString s;
            const QVariantList l = m.value(QLatin1String(name)).toList();
            for (const QVariant &x : l)
                s += QLatin1Char(char('0' + qBound(0, qRound(x.toDouble() * times), 9)));
            return s;
        };
        const QString state = m.value(QStringLiteral("state")).toString(), name = it.key();
        QString sign;
        if (name == QLatin1String("TWO FINGERS"))
        {
            sign = QStringLiteral("T");
            v << state;
            n(m, "x1"); n(m, "y1"); n(m, "x2"); n(m, "y2");
            many(m.value(QStringLiteral("heads")));
        }
        else if (name == QLatin1String("SWING"))
        {
            sign = QStringLiteral("S");
            n(m, "x"); n(m, "y"); b("held");
        }
        else if (name == QLatin1String("ROULETTE"))
        {
            sign = QStringLiteral("R");
            v << state;
            n(m, "x"); n(m, "y"); b("told"); n(m, "left");
            if (m.contains(QStringLiteral("gx")))
            {
                n(m, "gx"); n(m, "gy");
            }
        }
        else if (name == QLatin1String("FIRE"))
        {
            sign = QStringLiteral("F");
            n(m, "x"); n(m, "y"); n(m, "heat"); b("full"); b("down");
        }
        else if (name == QLatin1String("HARP"))
        {
            sign = QStringLiteral("H");
            v << digits("lit", 1.0) << digits("swing", 9.0);
        }
        else if (name == QLatin1String("LASER"))
        {
            sign = QStringLiteral("L");
            v << digits("lit", 1.0);
        }
        else if (name == QLatin1String("SPIN"))
        {
            sign = QStringLiteral("P");
            v << state;
            n(m, "angle"); n(m, "rate"); n(m, "left");
        }
        else if (name == QLatin1String("PILLAR"))                // TRACK_APP_PILLAR_R717
        {
            sign = QStringLiteral("C");
            v << state;
            n(m, "x"); n(m, "y"); n(m, "r"); n(m, "beat");
        }
        else if (name == QLatin1String("SNAKE"))                 // TRACK_APP_SNAKE_R727
        {
            sign = QStringLiteral("K");
            v << state << digits("lit", 1.0);
            many(m.value(QStringLiteral("way")));
        }
        else if (name == QLatin1String("THUNDER"))               // TRACK_APP_THUNDER_R733
        {
            sign = QStringLiteral("W");
            v << state;
            n(m, "x"); n(m, "y"); n(m, "full");
            many(m.value(QStringLiteral("strikes")));
        }
        else if (name == QLatin1String("BOUNCE"))
        {
            sign = QStringLiteral("B");
            QStringList balls;
            const QVariantList rows = m.value(QStringLiteral("balls")).toList();
            for (const QVariant &row : rows)
            {
                const QVariantMap ball = row.toMap();
                const bool hand = ball.value(QStringLiteral("state")).toString() == QLatin1String("hand");
                v.clear();
                v << (hand ? QStringLiteral("h") : QStringLiteral("f")) << QString::number(ball.value(QStringLiteral("n")).toInt()) << QString::number(ball.value(QStringLiteral("colour")).toInt());
                n(ball, "x"); n(ball, "y");
                if (hand)
                {
                    n(ball, "x0"); n(ball, "y0"); n(ball, "pull");
                    v << QString::number(ball.value(QStringLiteral("soft")).toInt());
                }
                many(ball.value(QStringLiteral("way")));
                balls << v.join(QLatin1Char(' '));
            }
            v = QStringList(balls.join(QLatin1Char('~')));
        }
        if (sign.isEmpty() == false)
            out << sign + QLatin1Char(':') + v.join(QLatin1Char(' '));
    }
#if TRACK_PHONE_NEXT
    const QVariantMap line = m_engine->controlNextAt();
    if (line.isEmpty() == false)
        out << QStringLiteral("N:%1 %2 %3 %4").arg(qRound(line.value(QStringLiteral("y")).toDouble() * 1000)).arg(line.value(QStringLiteral("from")).toInt())
                   .arg(line.value(QStringLiteral("state")).toString()).arg(qRound(line.value(QStringLiteral("left")).toDouble() * 1000));
#endif
    return out.join(QLatin1Char(';'));
}

/** "geo": where the 48 beams go and which lamps ROULETTE runs round; asked for once, when page 3 comes up */
QString TrackPhone::placesHands() const
{
    const auto n = [](const QVariantMap &m, const char *name) { return QString::number(qRound(m.value(QLatin1String(name)).toDouble() * 10000)); };
    QStringList strings, ring;
    const QVariantList beams = m_engine->controlStrings(), lamps = m_engine->controlRing();
    for (const QVariant &v : beams)
        strings << QLatin1Char('[') + n(v.toMap(), "y") + QLatin1Char(',') + n(v.toMap(), "x0") + QLatin1Char(',') + n(v.toMap(), "x1") + QLatin1Char(']');
    for (const QVariant &v : lamps)
        ring << QLatin1Char('[') + n(v.toMap(), "x") + QLatin1Char(',') + n(v.toMap(), "y") + QLatin1Char(']');
    return QStringLiteral("TRACKCG|{\"st\":[") + strings.join(QLatin1Char(',')) + QStringLiteral("],\"ri\":[") + ring.join(QLatin1Char(',')) + QStringLiteral("]}");
}
