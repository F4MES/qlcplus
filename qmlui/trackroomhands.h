/*
  Q Light Controller Plus
  trackroomhands.h

  TRACK_APP_HANDS_R714: CONTROL's third page on the desk (r25/CONTRACT.md), its two pieces of C++.

  TrackRoomHands  his marks in the room: the bell and its rope, the ball in its sling, the record, the lamps the roulette runs
                  round, the fire's ring, the strings, the line between two fingers, and the rings that run out. White and thin,
                  over the light, drawn as the room itself is (trackroom.h): one list of triangles for the scene graph. The page
                  hands it what the engine says (controlHands) as it is; nothing here knows of the engine.
  TrackTouchWay   every place the glass has seen a finger. Qt Quick gives a page one place a picture and throws the ones between away;
                  under LASER a quick turn of his finger would be cut short. This one listens at the window and keeps them.

  All places are the room's: x 0 left .. 1 right, y 0 the DJ .. 1 the back wall.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKROOMHANDS_H
#define TRACKROOMHANDS_H

#include <QColor>
#include <QHash>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QVariant>
#include <QVector>

#include "trackroom.h"

class TrackRoomHands : public QQuickItem
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackRoomHands)

    /** controlHands as it is: one entry a word */
    Q_PROPERTY(QVariantMap hands READ hands WRITE setHands NOTIFY changed)
    /** controlStrings: the 48 beams, { y, x0, x1 }; and controlRing: the lamps ROULETTE runs round, { x, y } */
    Q_PROPERTY(QVariantList strings READ strings WRITE setStrings NOTIFY changed)
    Q_PROPERTY(QVariantList ring READ ring WRITE setRing NOTIFY changed)
    /** the key that is chosen: while nothing of it runs, how it is taken hold of ("": none is; "TWO FINGERS": two may come) */
    Q_PROPERTY(QString key READ key WRITE setKey NOTIFY changed)
    /** his fingers under LASER and HARP: x, y, x, y ... */
    Q_PROPERTY(QVariantList fingers READ fingers WRITE setFingers NOTIFY changed)
    /** NEXT LOOK: where the two looks meet, 0 .. 1 along the room (under 0: it is not pulled) */
    Q_PROPERTY(qreal meets READ meets WRITE setMeets NOTIFY changed)
    /** the room's two colours: a ball's rim */
    Q_PROPERTY(QColor ink READ ink WRITE setInk NOTIFY changed)
    Q_PROPERTY(QColor other READ other WRITE setOther NOTIFY changed)
    /** for the tests: pictures made, the microseconds of the last one, rings on their way out */
    Q_PROPERTY(int pictures READ pictures)
    Q_PROPERTY(qreal pictureUs READ pictureUs)
    Q_PROPERTY(int rings READ rings)

public:
    explicit TrackRoomHands(QQuickItem *parent = nullptr);

    /** controlBurst(): a ring runs out from there in so many ms */
    Q_INVOKABLE void burst(const QString &what, qreal x, qreal y, int ms, double now);
    /** the page's clock, ms. True while something here still moves by itself */
    Q_INVOKABLE bool step(double now, double beatMs);

    QVariantMap hands() const { return m_hands; }
    QVariantList strings() const { return m_stringsSaid; }
    QVariantList ring() const { return m_ringSaid; }
    QString key() const { return m_key; }
    QVariantList fingers() const { return m_fingersSaid; }
    qreal meets() const { return m_meets; }
    QColor ink() const { return m_ink; }
    QColor other() const { return m_other; }
    int pictures() const { return m_pictures; }
    qreal pictureUs() const { return m_us; }
    int rings() const { return int(m_bursts.count()); }

    void setHands(const QVariantMap &hands);
    void setStrings(const QVariantList &strings);
    void setRing(const QVariantList &ring);
    void setKey(const QString &key);
    void setFingers(const QVariantList &fingers);
    void setMeets(qreal meets);
    void setInk(const QColor &ink);
    void setOther(const QColor &other);

signals:
    void changed();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &now, const QRectF &before) override;

private:
    struct String { double y = 0.0, x0 = 0.0, x1 = 0.0; };
    struct Burst { QString what; QPointF at; double from = 0.0; int ms = 0; };

    void said();
    void paint();
    QPointF at(const QPointF &place) const;
    QPointF at(const QVariantMap &m, const char *x, const char *y) const;
    static TrackRoomPainter::Ink tint(QRgb c, double alpha);
    void stroke(const QPointF &a, const QPointF &b, double wide, double alpha, QRgb colour = 0xFFFFFFFFu);
    void circle(const QPointF &p, double r, double wide, double alpha, QRgb colour = 0xFFFFFFFFu);
    void loop(const QPointF &p, double r, double wide, const TrackRoomPainter::Ink &ink);
    void spot(const QPointF &p, double r, double alpha, QRgb colour = 0xFFFFFFFFu);
    void two(const QVariantMap &m);
    void swing(const QVariantMap &m);
    void roulette(const QVariantMap &m);
    void fire(const QVariantMap &m);
    void bounce(const QVariantMap &m);
    void spin(const QVariantMap &m);
    void pillar(const QVariantMap &m);       // TRACK_APP_PILLAR_R717
    void snake(const QVariantMap &m);        // TRACK_APP_SNAKE_R727
    void thunder(const QVariantMap &m);      // TRACK_APP_THUNDER_R733
    void bolt(const QPointF &p, double seed, double size, double alpha);
    void beams(const QVariantMap &harp, const QVariantMap &laser);
    void rest();
    void out(const Burst &b);

    QVariantMap m_hands;
    QVariantList m_stringsSaid, m_ringSaid, m_fingersSaid;
    QVector<String> m_strings;
    QVector<QPointF> m_ring, m_fingers;      // places
    QVector<Burst> m_bursts;
    QString m_key;
    qreal m_meets = -1.0;
    QColor m_ink = QColor(0x30, 0xC0, 0xD0), m_other = QColor(0xD0, 0x40, 0xC0);
    double m_now = 0.0, m_beat = 480.0;
    bool m_moved = false;                    // step() had something to move the last time
    double m_k = 1.0;                        // the mockup's own sizes times this

    TrackRoomPainter m_painter;
    int m_pictures = 0;
    qreal m_us = 0.0;
};

class TrackTouchWay : public QQuickItem
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackTouchWay)

public:
    explicit TrackTouchWay(QQuickItem *parent = nullptr);

    /** from now on every place of this finger is kept (the touch point's own number) */
    Q_INVOKABLE void follow(int finger);
    /** all of them since the last time, in this item's pixels: x, y, x, y ... (200 places at most, spread over the whole way) */
    Q_INVOKABLE QVariantList take(int finger);
    Q_INVOKABLE void leave(int finger);
    Q_INVOKABLE void leaveAll();

    bool eventFilter(QObject *who, QEvent *event) override;

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    void listen(QQuickWindow *window);
    QHash<int, QVector<QPointF> > m_ways;    // a finger -> its places in the window
    QPointer<QQuickWindow> m_window;
};

#endif
