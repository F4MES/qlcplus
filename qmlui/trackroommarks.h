/*
  Q Light Controller Plus
  trackroommarks.h

  TRACK_APP_CONTROL2_R713: what his fingers leave on CONTROL's surface, drawn over the room (trackroom.h) as the room itself is
  drawn: one list of triangles for the scene graph, no Canvas, no shader. The colours that are poured, the line he draws, the
  line that runs with a bead where the first head is, and the finger. The page (TrackControlRoom.qml) says what there is;
  nothing here knows of the engine, and nothing is timed here: it is drawn when something is set, and only then.

  All places are the room's: x 0 left .. 1 right, y 0 the DJ .. 1 the back wall. All sizes are pixels.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKROOMMARKS_H
#define TRACKROOMMARKS_H

#include <QColor>
#include <QPointF>
#include <QQuickItem>
#include <QVariant>
#include <QVector>

#include "trackroom.h"

class TrackRoomMarks : public QQuickItem
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackRoomMarks)

    /** the room's colour: the finger's, and the running line's */
    Q_PROPERTY(QColor ink MEMBER m_ink WRITE setInk NOTIFY changed)
    /** how thick his line is */
    Q_PROPERTY(qreal pen MEMBER m_pen WRITE setPen NOTIFY changed)
    /** the line that runs: x0, y0, x1, y1 ... (empty: none), closed or to and fro, and how far along it the bead is (0 .. 1) */
    Q_PROPERTY(QVariantList figure READ figure WRITE setFigure NOTIFY changed)
    Q_PROPERTY(bool closed MEMBER m_closed WRITE setClosed NOTIFY changed)
    Q_PROPERTY(qreal along MEMBER m_along WRITE setAlong NOTIFY changed)
    /** ... it is on its way out: faint (the page blinks it) */
    Q_PROPERTY(bool faint MEMBER m_faint WRITE setFaint NOTIFY changed)
    /** the colours that run out: [{ x, y, r: how far (in depths of the room), c: colour, a: 0 .. 1, t: when it began, in beats or ms }].
     *  Two that began close to each other (near, in t's measure) share the room: the line between them is halfway */
    Q_PROPERTY(QVariantList pours READ pours WRITE setPours NOTIFY changed)
    Q_PROPERTY(qreal together MEMBER m_together WRITE setTogether NOTIFY changed)
    /** the finger: hand 0 none, 1 the light is with it: a ring as big as the pool of light on the floor (reach, its radius), 2 it stands
     *  still: round that a dial closes (still 0 .. 1: until the place is kept) */
    Q_PROPERTY(int hand MEMBER m_hand WRITE setHand NOTIFY changed)
    Q_PROPERTY(QPointF finger MEMBER m_finger WRITE setFinger NOTIFY changed)
    Q_PROPERTY(qreal reach MEMBER m_reach WRITE setReach NOTIFY changed)
    Q_PROPERTY(qreal dial MEMBER m_dial WRITE setDial NOTIFY changed)            // the dial's radius
    Q_PROPERTY(qreal still MEMBER m_still WRITE setStill NOTIFY changed)
    Q_PROPERTY(bool resting MEMBER m_resting WRITE setResting NOTIFY changed)    // the finger has left, the light still stands there

    /** for the tests: pictures made, the microseconds of the last one, points of the line he draws */
    Q_PROPERTY(int pictures READ pictures)
    Q_PROPERTY(qreal pictureUs READ pictureUs)
    Q_PROPERTY(int drawn READ drawn)

public:
    explicit TrackRoomMarks(QQuickItem *parent = nullptr);

    /** the line he draws now, a place at a time */
    Q_INVOKABLE void strokeAdd(qreal x, qreal y);
    Q_INVOKABLE void strokeClear();

    QVariantList figure() const { return m_figureSaid; }
    QVariantList pours() const { return m_poursSaid; }
    int pictures() const { return m_pictures; }
    qreal pictureUs() const { return m_us; }
    int drawn() const { return int(m_stroke.count()); }

    void setInk(const QColor &ink);
    void setPen(qreal pen);
    void setFigure(const QVariantList &figure);
    void setClosed(bool closed);
    void setAlong(qreal along);
    void setFaint(bool faint);
    void setPours(const QVariantList &pours);
    void setTogether(qreal together);
    void setHand(int hand);
    void setFinger(const QPointF &finger);
    void setReach(qreal reach);
    void setDial(qreal dial);
    void setStill(qreal still);
    void setResting(bool resting);

signals:
    void changed();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &now, const QRectF &before) override;

private:
    struct Pour
    {
        double x = 0.0, y = 0.0, r = 0.0, a = 1.0, t = 0.0;
        QRgb c = 0;
    };

    void said();                             // something is another: a new picture
    void paint();
    QPointF at(const QPointF &place) const;
    void run(const QVector<QPointF> &line, bool closed, double wide, QRgb colour);
    void pool(int which);

    QColor m_ink = QColor(0x30, 0xC0, 0xD0);
    qreal m_pen = 4.5;
    QVariantList m_figureSaid, m_poursSaid;
    QVector<QPointF> m_figure, m_stroke;     // places
    QVector<Pour> m_pours;
    bool m_closed = false, m_faint = false, m_resting = false;
    qreal m_along = 0.0, m_together = 0.0, m_reach = 20.0, m_dial = 40.0, m_still = 0.0;
    int m_hand = 0;
    QPointF m_finger;

    TrackRoomPainter m_painter;
    int m_pictures = 0;
    qreal m_us = 0.0;
};

#endif
