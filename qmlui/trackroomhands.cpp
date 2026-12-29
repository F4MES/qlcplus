/*
  Q Light Controller Plus
  trackroomhands.cpp

  TRACK_APP_HANDS_R714, see trackroomhands.h. The shapes and their measures are the approved mockup's (r24/src9/ui.js, marks()), whose room
  was 520 pixels high.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QTouchEvent>
#include <QVarLengthArray>

#include <cmath>

#include "trackroomhands.h"

namespace
{
const double Pi = 3.14159265358979323846;
const double Wide = 0.625;                   // the room's width in its own lengths
const QRgb Dark = qRgb(0x07, 0x07, 0x0A);
const QRgb White = qRgb(255, 255, 255);
const double PillarX = 0.350, PillarY = 0.3165;      // TRACK_APP_PILLAR_R717: the one just under the wine shelf (trackaim.h's first), while nobody plays on it

double number(const QVariantMap &m, const char *name, double other = 0.0) { return m.value(QLatin1String(name), other).toDouble(); }
QString word(const QVariantMap &m, const char *name) { return m.value(QLatin1String(name)).toString(); }

QRgb between(QRgb a, QRgb b, double t)
{
    const auto m = [t](int x, int y) { return qRound(x + (y - x) * t); };
    return qRgb(m(qRed(a), qRed(b)), m(qGreen(a), qGreen(b)), m(qBlue(a), qBlue(b)));
}

/** how hot: dark red, orange, nearly white (the mockup's HEAT) */
QRgb heatInk(double t)
{
    static const QRgb steps[6] = { qRgb(0x3A, 0x06, 0x02), qRgb(0x8A, 0x14, 0x06), qRgb(0xE0, 0x30, 0x10), qRgb(0xFF, 0x7A, 0x1A), qRgb(0xFF, 0xC0, 0x4A), qRgb(0xFF, 0xEC, 0xC0) };
    const double x = qBound(0.0, t, 1.0) * 5.0;
    const int i = qMin(4, int(x));
    return between(steps[i], steps[i + 1], x - i);
}
}

TrackRoomHands::TrackRoomHands(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setClip(true);
}

void TrackRoomHands::said()
{
    emit changed();
    update();
}

void TrackRoomHands::setHands(const QVariantMap &hands)
{
    if (hands == m_hands)
        return;
    m_hands = hands;
    said();
}

void TrackRoomHands::setStrings(const QVariantList &strings)
{
    if (strings == m_stringsSaid)
        return;
    m_stringsSaid = strings;
    m_strings.resize(0);
    for (const QVariant &v : strings)
    {
        const QVariantMap m = v.toMap();
        String s;
        s.y = number(m, "y");
        s.x0 = number(m, "x0");
        s.x1 = number(m, "x1");
        m_strings.append(s);
    }
    said();
}

void TrackRoomHands::setRing(const QVariantList &ring)
{
    if (ring == m_ringSaid)
        return;
    m_ringSaid = ring;
    m_ring.resize(0);
    for (const QVariant &v : ring)
    {
        const QVariantMap m = v.toMap();
        m_ring.append(QPointF(number(m, "x"), number(m, "y")));
    }
    said();
}

void TrackRoomHands::setFingers(const QVariantList &fingers)
{
    if (fingers == m_fingersSaid)
        return;
    m_fingersSaid = fingers;
    m_fingers.resize(0);
    for (qsizetype i = 0; i + 1 < fingers.count(); i += 2)
        m_fingers.append(QPointF(fingers.at(i).toDouble(), fingers.at(i + 1).toDouble()));
    said();
}

void TrackRoomHands::setKey(const QString &key) { if (key != m_key) { m_key = key; said(); } }
void TrackRoomHands::setMeets(qreal meets) { if (meets != m_meets) { m_meets = meets; said(); } }
void TrackRoomHands::setInk(const QColor &ink) { if (ink != m_ink) { m_ink = ink; said(); } }
void TrackRoomHands::setOther(const QColor &other) { if (other != m_other) { m_other = other; said(); } }

void TrackRoomHands::burst(const QString &what, qreal x, qreal y, int ms, double now)
{
    Burst b;
    b.what = what;
    b.at = QPointF(x, y);
    b.from = now;
    b.ms = qBound(60, ms, 8000);
    if (m_bursts.count() > 11)
        m_bursts.removeFirst();
    m_bursts.append(b);
    m_now = now;
    update();
}

bool TrackRoomHands::step(double now, double beatMs)
{
    m_now = now;
    m_beat = qMax(1.0, beatMs);
    bool moves = false;
    for (qsizetype i = m_bursts.count() - 1; i >= 0; i--)
        if (now - m_bursts.at(i).from >= m_bursts.at(i).ms)
            m_bursts.removeAt(i);
    moves = m_bursts.isEmpty() == false;
    // a string that shakes, shakes by itself
    const QVariantMap harp = m_hands.value(QStringLiteral("HARP")).toMap();
    if (harp.isEmpty() == false)
    {
        const QVariantList swings = harp.value(QStringLiteral("swing")).toList();
        for (const QVariant &v : swings)
            moves = moves || v.toDouble() > 0.02;
    }
    // (what the engine moves is drawn as it is told: setHands())
    if (moves || m_moved)
        update();
    m_moved = moves;
    return moves;
}

void TrackRoomHands::geometryChange(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChange(now, before);
    update();
}

QPointF TrackRoomHands::at(const QPointF &place) const
{
    return QPointF(place.x() * width(), (1.0 - place.y()) * height());
}

QPointF TrackRoomHands::at(const QVariantMap &m, const char *x, const char *y) const
{
    return at(QPointF(number(m, x), number(m, y)));
}

TrackRoomPainter::Ink TrackRoomHands::tint(QRgb c, double alpha)
{
    const double a = qBound(0.0, alpha, 1.0);
    return TrackRoomPainter::Ink{ uchar(qRound(qRed(c) * a)), uchar(qRound(qGreen(c) * a)), uchar(qRound(qBlue(c) * a)), uchar(qRound(255.0 * a)) };
}

/** what is full has a dark edge, so that it is seen over any light */
void TrackRoomHands::stroke(const QPointF &a, const QPointF &b, double wide, double alpha, QRgb colour)
{
    if (alpha > 0.7)
        m_painter.line(a.x(), a.y(), b.x(), b.y(), wide + 3.0, tint(Dark, 0.6 * alpha));
    m_painter.line(a.x(), a.y(), b.x(), b.y(), wide, tint(colour, alpha));
}

void TrackRoomHands::circle(const QPointF &p, double r, double wide, double alpha, QRgb colour)
{
    if (r < wide / 2.0 + 0.5)
        return;
    if (alpha > 0.7)
        loop(p, r, wide + 3.0, tint(Dark, 0.6 * alpha));
    loop(p, r, wide, tint(colour, alpha));
}

/** TrackRoomPainter::ring() has 32 corners: enough round a finger, not for the record or a wave through the room */
void TrackRoomHands::loop(const QPointF &p, double r, double wide, const TrackRoomPainter::Ink &ink)
{
    const quint32 sides = r < 40.0 ? 32 : r < 160.0 ? 64 : 128, first = quint32(m_painter.points.count());
    const double half = 0.5 * m_painter.m_px, radii[4] = { r - wide / 2.0 - half, r - wide / 2.0 + half, r + wide / 2.0 - half, r + wide / 2.0 + half };
    for (quint32 i = 0; i < sides; i++)
    {
        const double c = std::cos(i * 2.0 * Pi / sides), s = std::sin(i * 2.0 * Pi / sides);
        for (int k = 0; k < 4; k++)
        {
            const bool in = k == 1 || k == 2;
            m_painter.points.append(TrackRoomPainter::Point{ float(p.x() + radii[k] * c), float(p.y() + radii[k] * s), in ? ink.r : uchar(0), in ? ink.g : uchar(0),
                                                             in ? ink.b : uchar(0), in ? ink.a : uchar(0) });
        }
    }
    for (quint32 i = 0; i < sides; i++)
        for (quint32 k = 0; k < 3; k++)
        {
            const quint32 a = first + 4 * i + k, b = first + 4 * ((i + 1) % sides) + k;
            m_painter.corners << a << a + 1 << b + 1 << a << b + 1 << b;
        }
}

void TrackRoomHands::spot(const QPointF &p, double r, double alpha, QRgb colour)
{
    m_painter.disc(p.x(), p.y(), r, r, 0.0, tint(colour, alpha), r > 14.0 ? 48 : r > 6.0 ? 32 : 16);
}

/* ---- one word each ---- */

void TrackRoomHands::two(const QVariantMap &m)
{
    const QString state = word(m, "state");
    const QPointF a = at(m, "x1", "y1"), c = at(m, "x2", "y2");
    if (state == QLatin1String("burst"))
        return;                              // (its ring runs out: burst())
    if (state == QLatin1String("wait"))
        return circle((a + c) / 2.0, 14.0 * m_k, 3.5 * m_k, 1.0);
    const bool his = state == QLatin1String("hand");
    stroke(a, c, 3.0 * m_k, 0.9);
    const QVariantList heads = m.value(QStringLiteral("heads")).toList();
    for (qsizetype i = 0; i + 1 < heads.count(); i += 2)
        spot(at(QPointF(heads.at(i).toDouble(), heads.at(i + 1).toDouble())), 5.0 * m_k, 1.0);
    circle(a, 20.0 * m_k, 3.0 * m_k, his ? 1.0 : 0.5);
    circle(c, 20.0 * m_k, 3.0 * m_k, his ? 1.0 : 0.5);
}

void TrackRoomHands::swing(const QVariantMap &m)
{
    const QPointF top = at(QPointF(0.5, 0.5)), bob = at(m, "x", "y");
    stroke(top, bob, 3.0 * m_k, 0.8);
    circle(top, 4.0 * m_k, 2.0 * m_k, 0.5);
    spot(bob, 17.0 * m_k, 0.25);
    circle(bob, 17.0 * m_k, 3.0 * m_k, 1.0);
}

void TrackRoomHands::roulette(const QVariantMap &m)
{
    for (const QPointF &p : std::as_const(m_ring))
        circle(at(p), 5.0 * m_k, 1.6 * m_k, 0.35);
    const QString state = word(m, "state");
    // (the last beat before it stops: only the light says where)
    if (state == QLatin1String("hand") || (state == QLatin1String("run") && number(m, "left") >= 1.0))
        circle(at(m, "x", "y"), 13.0 * m_k, 3.5 * m_k, 1.0);
    if (m.contains(QStringLiteral("gx")) && state == QLatin1String("run"))
        circle(at(m, "gx", "gy"), 18.0 * m_k, 2.0 * m_k, 0.8);
    if (state == QLatin1String("win"))
        circle(at(m, "gx", "gy"), 24.0 * m_k, 3.5 * m_k, 1.0);
    else if (state == QLatin1String("stay"))
        circle(m.contains(QStringLiteral("gx")) ? at(m, "gx", "gy") : at(m, "x", "y"), 24.0 * m_k, 3.5 * m_k, 0.8);
}

void TrackRoomHands::fire(const QVariantMap &m)
{
    const QPointF p = at(m, "x", "y");
    const double heat = qBound(0.0, number(m, "heat"), 1.0), r = 26.0 * m_k, wide = 5.0 * m_k;
    const bool full = number(m, "full") > 0.5;
    const QRgb ink = heatInk(0.25 + 0.75 * heat);
    circle(p, r, wide, 0.25);
    const int steps = qMax(1, int(std::ceil(heat * 48.0)));
    for (int i = 0; heat > 0.0 && i < steps; i++)
    {
        // it closes from the top, with the clock
        const double a = -Pi / 2.0 + 2.0 * Pi * heat * i / steps, c = -Pi / 2.0 + 2.0 * Pi * heat * (i + 1.15) / steps;
        m_painter.line(p.x() + r * std::cos(a), p.y() + r * std::sin(a), p.x() + r * std::cos(c), p.y() + r * std::sin(c), wide, tint(full ? White : ink, 1.0));
    }
    spot(p, 13.0 * m_k, 1.0, full ? White : ink);
    circle(p, 13.0 * m_k, 2.0 * m_k, 1.0);
}

void TrackRoomHands::bounce(const QVariantMap &m)
{
    const QVariantList balls = m.value(QStringLiteral("balls")).toList();
    for (const QVariant &v : balls)
    {
        const QVariantMap b = v.toMap();
        const QPointF p = at(b, "x", "y");
        const int which = int(number(b, "colour"));
        const QRgb rim = which == 1 ? m_other.rgb() : which == 2 ? qRgb(0xFF, 0xD0, 0x90) : m_ink.rgb();
        const QVariantList way = b.value(QStringLiteral("way")).toList();
        if (word(b, "state") == QLatin1String("hand"))
        {
            // the sling: its two ends stand beside where he took hold, across the way it will go
            const QPointF from = at(b, "x0", "y0");
            const QPointF d = from - p;
            const double l = std::hypot(d.x(), d.y());
            if (l > 0.03 * height())
            {
                const QPointF side = QPointF(-d.y(), d.x()) / l * 0.05 * height();
                stroke(from + side, p, 4.0 * m_k, 0.95);
                stroke(from - side, p, 4.0 * m_k, 0.95);
                // where it will go, dotted
                double rest = 0.0;
                for (qsizetype i = 0; i + 3 < way.count(); i += 2)
                {
                    const QPointF a = at(QPointF(way.at(i).toDouble(), way.at(i + 1).toDouble())), c = at(QPointF(way.at(i + 2).toDouble(), way.at(i + 3).toDouble()));
                    const double part = std::hypot(c.x() - a.x(), c.y() - a.y()), every = 11.0 * m_k;
                    double t = rest;
                    for (; t < part; t += every)
                        spot(a + (c - a) * (t / part), 1.7 * m_k, 0.6);
                    rest = t - part;
                }
            }
            spot(p, 15.0 * m_k, 1.0);
            circle(p, 15.0 * m_k, 3.0 * m_k, 1.0, rim);
            continue;
        }
        const qsizetype count = way.count() / 2;
        for (qsizetype i = 0; i + 1 < count; i++)
        {
            const double back = double(count - 1 - i);       // 6 .. 1: how long ago
            spot(at(QPointF(way.at(2 * i).toDouble(), way.at(2 * i + 1).toDouble())), 13.0 * m_k * (1.0 - 0.08 * back), 0.32 * (1.0 - back / 7.0));
        }
        spot(p, 13.0 * m_k, 1.0);
        circle(p, 13.0 * m_k, 3.0 * m_k, 1.0, rim);
    }
}

void TrackRoomHands::spin(const QVariantMap &m)
{
    const QPointF c = at(QPointF(0.5, 0.5));
    const double r = 0.27 * height(), th = number(m, "angle");
    // (the angle is the room's, whose back wall is up here)
    const QPointF d(std::cos(th), -std::sin(th));
    circle(c, r, 2.0 * m_k, 0.55);
    circle(c, 5.0 * m_k, 2.0 * m_k, 0.7);
    stroke(c + d * 0.05 * height(), c + d * r, 5.0 * m_k, 1.0);
    stroke(c - d * 0.05 * height(), c - d * r, 3.0 * m_k, 0.5);
}

/** TRACK_APP_PILLAR_R717: the pillar beats, and what runs out from it runs as far as his finger */
void TrackRoomHands::pillar(const QVariantMap &m)
{
    const QPointF p = at(m, "x", "y");
    const double beat = qBound(0.0, number(m, "beat"), 1.0), falls = (1.0 - beat) * (1.0 - beat), core = 15.0 * m_k, reach = qBound(0.0, number(m, "r"), 1.5) * height();
    if (word(m, "state") == QLatin1String("burst"))
        return circle(p, core, 3.0 * m_k, 0.6);              // (half a beat of dark, and its ring runs out: burst())
    spot(p, core * (0.45 + 0.55 * falls), 0.25 + 0.6 * falls);
    circle(p, core, 3.0 * m_k, 1.0);
    if (reach <= core)
        return;
    circle(p, reach, 2.0 * m_k, 0.9);
    const double runs = core + (reach - core) * beat;
    if (beat > 0.02 && beat < 0.98)
        circle(p, runs, 3.5 * m_k, 0.65 * (1.0 - 0.6 * beat));
}

/** TRACK_APP_SNAKE_R727: its body along the way it went, thinner to the tail. A head that is on its way there unseen is only a ring */
void TrackRoomHands::snake(const QVariantMap &m)
{
    const QVariantList way = m.value(QStringLiteral("way")).toList(), lit = m.value(QStringLiteral("lit")).toList();
    const qsizetype count = way.count() / 2;
    const auto place = [this, &way](qsizetype i) { return at(QPointF(way.at(2 * i).toDouble(), way.at(2 * i + 1).toDouble())); };
    for (qsizetype i = count - 1; i > 0; i--)
        stroke(place(i), place(i - 1), (4.5 - 0.22 * double(i)) * m_k, 0.8 - 0.045 * double(i));
    for (qsizetype i = count - 1; i >= 0; i -= 2)            // (each second place is a head's)
    {
        const double k = double(i) / 2.0, r = (i == 0 ? 13.0 : 9.0 - 0.8 * k) * m_k;
        if (i / 2 < lit.count() && lit.at(i / 2).toInt() > 0)
            spot(place(i), r, 1.0 - 0.07 * k);
        else
            circle(place(i), r, 1.6 * m_k, 0.5);
    }
    if (count > 0 && word(m, "state") == QLatin1String("coil"))
        circle(place(0), 20.0 * m_k, 2.5 * m_k, 0.9);
}

/** TRACK_APP_THUNDER_R733: a jagged line down on a place, another one for every seed */
void TrackRoomHands::bolt(const QPointF &p, double seed, double size, double alpha)
{
    QPointF before = p + QPointF(0.45, -1.0) * size;
    for (int i = 1; i <= 4; i++)
    {
        const double side = std::sin(seed * 12.9 + 78.2 * i), t = i / 4.0;
        const QPointF next = i == 4 ? p : p + QPointF(0.45 * (1.0 - t) + 0.26 * side, t - 1.0) * size;
        stroke(before, next, (2.0 + 0.6 * i) * m_k, alpha);
        before = next;
    }
}

/** TRACK_APP_THUNDER_R733: where it strikes, the thunder that rolls out from there, and what gathers under his finger */
void TrackRoomHands::thunder(const QVariantMap &m)
{
    const QVariantList all = m.value(QStringLiteral("strikes")).toList();
    for (qsizetype i = 0; i + 4 < all.count(); i += 5)
    {
        const QPointF p = at(QPointF(all.at(i).toDouble(), all.at(i + 1).toDouble()));
        const double light = qBound(0.0, all.at(i + 2).toDouble(), 1.0), rolls = qMax(0.0, all.at(i + 3).toDouble());
        if (light > 0.03)
            bolt(p, all.at(i + 4).toDouble(), 0.16 * height(), light);
        if (rolls > 0.01 && rolls < 1.1)
            circle(p, rolls * height(), 3.0 * m_k, 0.55 * (1.0 - rolls / 1.1));
    }
    const QString state = word(m, "state");
    if (state == QLatin1String("storm"))
        return;
    const double full = qBound(0.0, number(m, "full"), 1.0);
    const QPointF p = at(m, "x", "y");
    circle(p, (34.0 - 18.0 * full) * m_k, (2.0 + 2.0 * full) * m_k, 0.5 + 0.5 * full);
    if (state == QLatin1String("wait"))
        circle(p, 24.0 * m_k, 2.5 * m_k, 0.9);
}

/** HARP and LASER lie on the same 48 */
void TrackRoomHands::beams(const QVariantMap &harp, const QVariantMap &laser)
{
    const QVariantList lit = harp.value(QStringLiteral("lit")).toList(), swings = harp.value(QStringLiteral("swing")).toList(), live = laser.value(QStringLiteral("lit")).toList();
    const double faint = harp.isEmpty() && laser.isEmpty() == false ? 0.14 : 0.26, thin = qMax(1.0, 0.8 * m_k);
    for (qsizetype i = 0; i < m_strings.count(); i++)
    {
        const String &s = m_strings.at(i);
        const QPointF a = at(QPointF(s.x0, s.y)), c = at(QPointF(s.x1, s.y));
        const int on = i < lit.count() ? lit.at(i).toInt() : 0;
        const double shakes = i < swings.count() ? qBound(0.0, swings.at(i).toDouble(), 1.0) : 0.0, by = 5.0 * m_k * shakes;
        const bool his = i < live.count() && live.at(i).toInt() > 0;
        if (by < 0.3)
        {
            // (the light itself is the room drawing's; this says at once that the finger has it)
            m_painter.line(a.x(), a.y(), c.x(), c.y(), thin * (on || his ? 1.5 : 1.0), tint(White, on ? 0.45 : his ? 0.5 : faint));
            continue;
        }
        const double swing = 2.0 * by * std::sin(m_now / m_beat * 46.0 + double(i % 8));
        QPointF before = a;
        for (int k = 1; k <= 12; k++)
        {
            const double t = k / 12.0;
            const QPointF p(a.x() + (c.x() - a.x()) * t, a.y() + 2.0 * t * (1.0 - t) * swing);
            m_painter.line(before.x(), before.y(), p.x(), p.y(), thin * 1.6, tint(White, on ? 0.9 : 0.4));
            before = p;
        }
    }
    for (const QPointF &p : std::as_const(m_fingers))
        circle(at(p), 20.0 * m_k, 2.5 * m_k, 0.9);
}

/** a chosen key while nothing of it runs: how it is taken hold of, faint */
void TrackRoomHands::rest()
{
    const QPointF c = at(QPointF(0.5, 0.5));
    if (m_key == QLatin1String("SWING"))
    {
        circle(c, 4.0 * m_k, 2.0 * m_k, 0.5);
        circle(c, 17.0 * m_k, 3.0 * m_k, 0.45);
    }
    else if (m_key == QLatin1String("BOUNCE"))
        circle(c, 13.0 * m_k, 2.5 * m_k, 0.45);
    else if (m_key == QLatin1String("SPIN"))
    {
        const double r = 0.27 * height();
        circle(c, r, 2.0 * m_k, 0.32);
        circle(c, 5.0 * m_k, 2.0 * m_k, 0.6);
        stroke(c + QPointF(0.0, 0.05 * height()), c + QPointF(0.0, r), 5.0 * m_k, 0.4);
    }
    else if (m_key == QLatin1String("PILLAR"))              // TRACK_APP_PILLAR_R717
    {
        const QPointF p = at(QPointF(PillarX, PillarY));
        circle(p, 15.0 * m_k, 2.5 * m_k, 0.5);
        circle(p, 0.16 * height(), 2.0 * m_k, 0.3);
    }
    else if (m_key == QLatin1String("SNAKE"))               // TRACK_APP_SNAKE_R727
    {
        QPointF before;
        for (int i = 0; i <= 12; i++)
        {
            const QPointF p = c + QPointF((i - 6) * 0.03, 0.045 * std::sin(i * Pi / 4.0)) * height();
            if (i > 0)
                stroke(before, p, (1.5 + 0.2 * i) * m_k, 0.2 + 0.03 * i);
            before = p;
        }
        circle(before, 11.0 * m_k, 2.5 * m_k, 0.6);
    }
    else if (m_key == QLatin1String("THUNDER"))             // TRACK_APP_THUNDER_R733
        bolt(c, 3.0, 0.16 * height(), 0.5);
    else if (m_key == QLatin1String("ROULETTE"))
    {
        for (const QPointF &p : std::as_const(m_ring))
            circle(at(p), 5.0 * m_k, 1.6 * m_k, 0.5);
    }
    else if (m_key == QLatin1String("FIRE"))
    {
        const double w = 0.09 * height(), h = 0.022 * height(), in = 0.065 * height();
        stroke(c - QPointF(w, 0.0), c + QPointF(w, 0.0), 2.5 * m_k, 0.45);
        for (double s : { -1.0, 1.0 })
            for (double u : { -1.0, 1.0 })
                stroke(c + QPointF(s * in, u * h), c + QPointF(s * w, 0.0), 2.5 * m_k, 0.45);
    }
    else if (m_key == QLatin1String("LASER"))
    {
        const double h = 0.024 * height(), w = 0.022 * height();
        const QPointF a = at(QPointF(0.56, 0.20)), b = at(QPointF(0.56, 0.68));
        stroke(a, b, 3.0 * m_k, 0.6);
        for (double u : { -1.0, 1.0 })
        {
            stroke(a + QPointF(u * w, -h), a, 3.0 * m_k, 0.6);
            stroke(b + QPointF(u * w, h), b, 3.0 * m_k, 0.6);
        }
    }
    else if (m_key == QLatin1String("TWO FINGERS"))
        for (double u : { -1.0, 1.0 })
            circle(c + QPointF(u * 0.12 * height(), u * 0.07 * height()), 15.0 * m_k, 2.5 * m_k, 0.4);
}

void TrackRoomHands::out(const Burst &b)
{
    const double t = (m_now - b.from) / b.ms;
    if (t < 0.0 || t >= 1.0)
        return;
    const QPointF p = at(b.at);
    // a pinch and a fire go through the whole room, a ball on a wall is a small one
    if (b.what == QLatin1String("TWO FINGERS") || b.what == QLatin1String("FIRE") || b.what == QLatin1String("PILLAR") || b.what == QLatin1String("SNAKE") || b.what == QLatin1String("THUNDER") || b.what == QLatin1String("MIDNIGHT"))
        circle(p, t * 0.99 * height(), (5.0 * (1.0 - t) + 0.4) * m_k, 1.0 - t);
    else if (b.what == QLatin1String("ROULETTE"))
        circle(p, (24.0 + 108.0 * t) * m_k, (4.0 * (1.0 - t) + 0.4) * m_k, 1.0 - t);
    else
        circle(p, (10.0 + 56.0 * t) * m_k, (4.0 * (1.0 - t) + 0.4) * m_k, 1.0 - t);
}

void TrackRoomHands::paint()
{
    m_painter.points.resize(0);
    m_painter.corners.resize(0);
    m_painter.m_px = 1.0 / qMax(0.5, window()->effectiveDevicePixelRatio());
    m_k = qBound(0.85, height() / 640.0, 1.5);

    const auto of = [this](const char *what) { return m_hands.value(QLatin1String(what)).toMap(); };
    const QVariantMap harp = of("HARP"), laser = of("LASER");
    if (harp.isEmpty() == false || laser.isEmpty() == false || m_key == QLatin1String("HARP") || m_key == QLatin1String("LASER"))
        beams(harp, laser);
    if (m_key.isEmpty() == false && m_hands.contains(m_key) == false)
        rest();
    if (m_hands.contains(QStringLiteral("ROULETTE")))
        roulette(of("ROULETTE"));
    if (m_hands.contains(QStringLiteral("SPIN")))
        spin(of("SPIN"));
    if (m_hands.contains(QStringLiteral("SWING")))
        swing(of("SWING"));
    if (m_hands.contains(QStringLiteral("PILLAR")))          // TRACK_APP_PILLAR_R717
        pillar(of("PILLAR"));
    if (m_hands.contains(QStringLiteral("SNAKE")))           // TRACK_APP_SNAKE_R727
        snake(of("SNAKE"));
    if (m_hands.contains(QStringLiteral("THUNDER")))         // TRACK_APP_THUNDER_R733
        thunder(of("THUNDER"));
    if (m_hands.contains(QStringLiteral("BOUNCE")))
        bounce(of("BOUNCE"));
    if (m_hands.contains(QStringLiteral("FIRE")))
        fire(of("FIRE"));
    if (m_hands.contains(QStringLiteral("TWO FINGERS")))
        two(of("TWO FINGERS"));
    for (const Burst &b : std::as_const(m_bursts))
        out(b);
    if (m_meets >= 0.0)
    {
        const double y = (1.0 - qBound(0.0, double(m_meets), 1.0)) * height();
        stroke(QPointF(0.0, y), QPointF(width(), y), 3.0 * m_k, 1.0);
    }
}

QSGNode *TrackRoomHands::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    if (width() < 8.0 || height() < 8.0 || window() == nullptr)
    {
        delete old;
        return nullptr;
    }
    QElapsedTimer took;
    took.start();
    paint();
    if (m_painter.corners.isEmpty())         // nothing of page 3 on it
    {
        delete old;
        return nullptr;
    }
    QSGNode *node = trackRoomNode(old, m_painter);
    m_pictures++;
    m_us = double(took.nsecsElapsed()) / 1000.0;
    return node;
}

/* =====================================================================
 *  TrackTouchWay
 * ===================================================================== */

TrackTouchWay::TrackTouchWay(QQuickItem *parent)
    : QQuickItem(parent)
{
}

void TrackTouchWay::listen(QQuickWindow *window)
{
    if (m_window == window)
        return;
    if (m_window.isNull() == false)
        m_window->removeEventFilter(this);
    m_window = window;
    if (m_window.isNull() == false && m_ways.isEmpty() == false)
        m_window->installEventFilter(this);
}

void TrackTouchWay::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange)
        listen(data.window);
    QQuickItem::itemChange(change, data);
}

// (only while a finger is down does anything pass through here)
void TrackTouchWay::follow(int finger)
{
    if (m_ways.isEmpty() && m_window.isNull() == false)
        m_window->installEventFilter(this);
    m_ways.insert(finger, QVector<QPointF>());
}

void TrackTouchWay::leave(int finger)
{
    if (m_ways.remove(finger) > 0 && m_ways.isEmpty() && m_window.isNull() == false)
        m_window->removeEventFilter(this);
}

void TrackTouchWay::leaveAll()
{
    if (m_ways.isEmpty() == false && m_window.isNull() == false)
        m_window->removeEventFilter(this);
    m_ways.clear();
}

QVariantList TrackTouchWay::take(int finger)
{
    QVariantList out;
    const auto way = m_ways.find(finger);
    if (way == m_ways.end())
        return out;
    // (a page that was busy for long: spread over the whole way, and the last one always)
    const qsizetype count = way->count(), every = 1 + count / 200;
    for (qsizetype i = (count - 1) % every; i < count; i += every)
    {
        const QPointF p = mapFromScene(way->at(i));
        out << p.x() << p.y();
    }
    way->clear();
    return out;
}

bool TrackTouchWay::eventFilter(QObject *who, QEvent *event)
{
    if (who == m_window && (event->type() == QEvent::TouchUpdate || event->type() == QEvent::TouchBegin))
        for (const QEventPoint &p : static_cast<const QTouchEvent *>(event)->points())
            if (p.state() == QEventPoint::Updated)
            {
                const auto way = m_ways.find(p.id());
                if (way != m_ways.end())
                    way->append(p.position());
            }
    return QQuickItem::eventFilter(who, event);
}
