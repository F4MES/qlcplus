/*
  Q Light Controller Plus
  trackroommarks.cpp

  TRACK_APP_CONTROL2_R713, see trackroommarks.h.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QVarLengthArray>

#include <cmath>

#include "trackroommarks.h"

namespace
{
const double Pi = 3.14159265358979323846;
const QRgb Dark = qRgb(0x07, 0x07, 0x0A);    // the edge round everything of his: seen on light and on a dark floor

QRgb between(QRgb a, QRgb b, double t)
{
    const auto m = [t](int x, int y) { return qRound(x + (y - x) * t); };
    return qRgb(m(qRed(a), qRed(b)), m(qGreen(a), qGreen(b)), m(qBlue(a), qBlue(b)));
}
}

TrackRoomMarks::TrackRoomMarks(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setClip(true);                           // what is poured ends at the walls
}

void TrackRoomMarks::said()
{
    emit changed();
    update();
}

void TrackRoomMarks::setInk(const QColor &ink) { if (ink != m_ink) { m_ink = ink; said(); } }
void TrackRoomMarks::setPen(qreal pen) { if (pen != m_pen) { m_pen = pen; said(); } }
void TrackRoomMarks::setClosed(bool closed) { if (closed != m_closed) { m_closed = closed; said(); } }
void TrackRoomMarks::setAlong(qreal along) { if (along != m_along) { m_along = along; said(); } }
void TrackRoomMarks::setFaint(bool faint) { if (faint != m_faint) { m_faint = faint; said(); } }
void TrackRoomMarks::setTogether(qreal together) { if (together != m_together) { m_together = together; said(); } }
void TrackRoomMarks::setHand(int hand) { if (hand != m_hand) { m_hand = hand; said(); } }
void TrackRoomMarks::setFinger(const QPointF &finger) { if (finger != m_finger) { m_finger = finger; said(); } }
void TrackRoomMarks::setReach(qreal reach) { if (reach != m_reach) { m_reach = reach; said(); } }
void TrackRoomMarks::setDial(qreal dial) { if (dial != m_dial) { m_dial = dial; said(); } }
void TrackRoomMarks::setStill(qreal still) { if (still != m_still) { m_still = still; said(); } }
void TrackRoomMarks::setResting(bool resting) { if (resting != m_resting) { m_resting = resting; said(); } }

void TrackRoomMarks::setFigure(const QVariantList &figure)
{
    if (figure == m_figureSaid)
        return;
    m_figureSaid = figure;
    m_figure.resize(0);
    for (qsizetype i = 0; i + 1 < figure.count(); i += 2)
        m_figure.append(QPointF(figure.at(i).toDouble(), figure.at(i + 1).toDouble()));
    said();
}

void TrackRoomMarks::setPours(const QVariantList &pours)
{
    if (pours.isEmpty() && m_poursSaid.isEmpty())
        return;
    m_poursSaid = pours;
    m_pours.resize(0);
    for (const QVariant &v : pours)
    {
        const QVariantMap m = v.toMap();
        Pour p;
        p.x = m.value(QStringLiteral("x")).toDouble();
        p.y = m.value(QStringLiteral("y")).toDouble();
        p.r = m.value(QStringLiteral("r")).toDouble();
        p.a = m.value(QStringLiteral("a"), 1.0).toDouble();
        p.t = m.value(QStringLiteral("t")).toDouble();
        p.c = m.value(QStringLiteral("c")).value<QColor>().rgb();
        m_pours.append(p);
    }
    said();
}

void TrackRoomMarks::strokeAdd(qreal x, qreal y)
{
    m_stroke.append(QPointF(x, y));
    update();
}

void TrackRoomMarks::strokeClear()
{
    if (m_stroke.isEmpty())
        return;
    m_stroke.resize(0);
    update();
}

void TrackRoomMarks::geometryChange(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChange(now, before);
    update();
}

QPointF TrackRoomMarks::at(const QPointF &place) const
{
    return QPointF(place.x() * width(), (1.0 - place.y()) * height());
}

/** a line with round ends and round corners, as one band: its pieces share their edges, so no seam shows. Only with a full colour
 *  (a sharp corner is two bands and a knot over them) */
void TrackRoomMarks::run(const QVector<QPointF> &line, bool closed, double wide, QRgb colour)
{
    const TrackRoomPainter::Ink ink = TrackRoomPainter::solid(colour);
    const double feather = 0.5 * m_painter.m_px;
    const auto knot = [&](const QPointF &p) { m_painter.disc(p.x(), p.y(), wide / 2.0, wide / 2.0, 0.0, ink, wide > 7.0 ? 24 : 12); };
    // the places in pixels, without those where the finger hardly moved
    QVector<QPointF> way;
    way.reserve(line.count() + 1);
    for (const QPointF &place : line)
    {
        const QPointF p = at(place);
        if (way.isEmpty() || std::hypot(p.x() - way.last().x(), p.y() - way.last().y()) > 0.8)
            way.append(p);
    }
    if (way.isEmpty())
        return;
    if (way.count() < 3)
        closed = false;
    if (way.count() < 2)
        return knot(way.first());
    const int count = int(way.count()), steps = closed ? count : count - 1;
    const auto along = [&](int i) {          // which way piece i goes
        const QPointF d = way.at((i + 1) % count) - way.at(i % count);
        const double l = std::hypot(d.x(), d.y());
        return l > 0.0 ? d / l : QPointF(1.0, 0.0);
    };
    if (closed == false)
        knot(way.first());
    quint32 before = 0;                      // the last cross-cut of the band
    bool band = false;
    const auto cross = [&](const QPointF &p, const QPointF &side, double by, bool join) {
        const quint32 first = quint32(m_painter.points.count());
        const double off[4] = { -wide / 2.0 - feather, -wide / 2.0 + feather, wide / 2.0 - feather, wide / 2.0 + feather };
        for (int k = 0; k < 4; k++)
        {
            const bool in = k == 1 || k == 2;
            m_painter.points.append(TrackRoomPainter::Point{ float(p.x() + side.x() * off[k] * by), float(p.y() + side.y() * off[k] * by),
                                                             in ? ink.r : uchar(0), in ? ink.g : uchar(0), in ? ink.b : uchar(0), in ? ink.a : uchar(0) });
        }
        if (join)
            for (quint32 k = 0; k < 3; k++)
                m_painter.corners << before + k << before + k + 1 << first + k + 1 << before + k << first + k + 1 << first + k;
        before = first;
    };
    for (int i = 0; i < steps; i++)
    {
        const QPointF d = along(i);
        if (band == false)
            cross(way.at(i), QPointF(-d.y(), d.x()), 1.0, false);
        band = true;
        const QPointF end = way.at((i + 1) % count);
        const bool last = closed == false && i + 1 == steps;
        const QPointF on = last ? d : along(i + 1);
        const double turn = d.x() * on.x() + d.y() * on.y();
        if (turn > 0.7)                      // it goes on: the cut lies halfway between the two
        {
            QPointF side(-(d.y() + on.y()), d.x() + on.x());
            const double l = std::hypot(side.x(), side.y());
            side /= l;
            cross(end, side, 2.0 / l, true);
        }
        else
        {
            cross(end, QPointF(-d.y(), d.x()), 1.0, true);
            knot(end);
            band = false;
        }
    }
    if (closed == false)
        knot(way.last());
}

/** what one colour has reached: a round piece of the floor, cut off halfway to each one that was poured with it */
void TrackRoomMarks::pool(int which)
{
    const Pour &pour = m_pours.at(which);
    const double r = pour.r * height();                             // (the room is drawn in its own proportions: round is round)
    const QPointF middle = at(QPointF(pour.x, pour.y));
    if (r < 1.0)
        return;
    QVarLengthArray<QPointF, 128> line, cut;
    for (int i = 0; i < 72; i++)
        line.append(middle + QPointF(r * std::cos(i * Pi / 36.0), r * std::sin(i * Pi / 36.0)));
    for (int k = 0; k < m_pours.count(); k++)
    {
        const Pour &other = m_pours.at(k);
        if (k == which || qAbs(other.t - pour.t) >= m_together)
            continue;
        const QPointF there = at(QPointF(other.x, other.y)), half = (middle + there) / 2.0, way = middle - there;
        if (way.x() * way.x() + way.y() * way.y() < 1.0)
        {
            if (k > which)                   // the same place: the last one has it
                return;
            continue;
        }
        // what is on his side of the line halfway stays (Sutherland and Hodgman)
        cut.clear();
        const auto side = [&](const QPointF &p) { return (p.x() - half.x()) * way.x() + (p.y() - half.y()) * way.y(); };
        for (int i = 0; i < line.size(); i++)
        {
            const QPointF a = line[i], b = line[(i + 1) % line.size()];
            const double sa = side(a), sb = side(b);
            if (sa >= 0.0)
                cut.append(a);
            if ((sa >= 0.0) != (sb >= 0.0))
                cut.append(a + (b - a) * (sa / (sa - sb)));
        }
        line = cut;
        if (line.size() < 3)
            return;
    }
    const double a = 0.62 * qBound(0.0, pour.a, 1.0);
    const QRgb c = between(pour.c, Dark, 0.10);
    const TrackRoomPainter::Ink ink{ uchar(qRound(qRed(c) * a)), uchar(qRound(qGreen(c) * a)), uchar(qRound(qBlue(c) * a)), uchar(qRound(255.0 * a)) };
    m_painter.shape(line.constData(), int(line.size()), ink);
}

void TrackRoomMarks::paint()
{
    m_painter.points.resize(0);
    m_painter.corners.resize(0);
    m_painter.m_px = 1.0 / qMax(0.5, window()->effectiveDevicePixelRatio());
    const QRgb white = qRgb(255, 255, 255), ink = m_ink.rgb();
    const double edge = qMax(2.0, m_pen * 0.5);                      // the dark round it, on each side

    for (int i = 0; i < m_pours.count(); i++)
        pool(i);
    if (m_figure.count() > 1)
    {
        run(m_figure, m_closed, m_pen + 2.0 * edge, Dark);
        run(m_figure, m_closed, m_pen, between(between(ink, white, 0.5), Dark, m_faint ? 0.7 : 0.0));
        const double x = qBound(0.0, double(m_along), 1.0) * (m_closed ? m_figure.count() : m_figure.count() - 1);
        const int n = int(m_figure.count()), i = qMin(int(x), n - 1), k = m_closed ? (i + 1) % n : qMin(i + 1, n - 1);
        const QPointF p = at(m_figure.at(i) + (m_figure.at(k) - m_figure.at(i)) * (x - i));
        m_painter.disc(p.x(), p.y(), m_pen * 1.9 + 2.0, m_pen * 1.9 + 2.0, 0.0, TrackRoomPainter::solid(Dark), 32);
        m_painter.disc(p.x(), p.y(), m_pen * 1.9, m_pen * 1.9, 0.0, TrackRoomPainter::solid(white), 32);
    }
    if (m_stroke.isEmpty() == false && m_hand != 2)                  // (while he stands still it is a place, not a line)
    {
        run(m_stroke, false, m_pen + 2.0 * edge, Dark);
        run(m_stroke, false, m_pen, white);
    }
    if (m_hand < 1)
        return;
    const QPointF p = at(m_finger);
    const auto ring = [&](double r, double wide, QRgb c) { m_painter.ring(p.x(), p.y(), r, wide, TrackRoomPainter::solid(c)); };
    if (m_hand == 2)
    {
        ring(m_dial, m_pen + 2.0 * edge, Dark);
        ring(m_dial, m_pen, m_still >= 1.0 ? white : qRgb(0x4A, 0x4A, 0x55));
        if (m_still > 0.0 && m_still < 1.0)                          // it begins at the top and goes round with the clock
        {
            QVector<QPointF> line;
            const int steps = qMax(1, int(std::ceil(m_still * 48.0)));
            for (int i = 0; i <= steps; i++)
            {
                const double a = -Pi / 2.0 + 2.0 * Pi * m_still * i / steps;
                line.append(QPointF((p.x() + m_dial * std::cos(a)) / width(), 1.0 - (p.y() + m_dial * std::sin(a)) / height()));
            }
            run(line, false, m_pen, white);
        }
    }
    const double thin = qMin(m_pen, m_reach * 0.35);                 // a small pool has a finer ring
    ring(m_reach, thin + 2.0 * edge, Dark);
    ring(m_reach, thin, m_resting ? qRgb(0xA8, 0xA8, 0xB0) : white);
}

QSGNode *TrackRoomMarks::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    if (width() < 8.0 || height() < 8.0 || window() == nullptr)
    {
        delete old;
        return nullptr;
    }
    QElapsedTimer took;
    took.start();
    paint();
    if (m_painter.corners.isEmpty())         // nothing of his on it: nothing to draw
    {
        delete old;
        return nullptr;
    }
    QSGNode *node = trackRoomNode(old, m_painter);
    m_pictures++;
    m_us = double(took.nsecsElapsed()) / 1000.0;
    return node;
}
