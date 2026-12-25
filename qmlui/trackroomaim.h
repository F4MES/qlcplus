/*
  Q Light Controller Plus
  trackroomaim.h

  TRACK_APP_ROOMAIM_R710: SETUP > ROOM > AIM, the safety net under trackaim.h. Where a moving head's light lands is worked out
  from his own scenes; where that is off he shows it once: the head lights alone and sharp, he drags the cross on the map to
  where its light really lands, one or two places a head. Kept in the app's settings; RESET gives the worked-out aim back.
  Only with SHOW OFF, and gone at once with SHOW ON or when the page is left.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKROOMAIM_H
#define TRACKROOMAIM_H

#include <QHash>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QSharedPointer>
#include <QTimer>
#include <QVariant>
#include <QVector>

#include "trackaim.h"

class Doc;
class GenericFader;
class TrackManager;
class TrackRoom;

class TrackRoomAim : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackRoomAim)

    /** SHOW is off: a head may light alone */
    Q_PROPERTY(bool can READ can NOTIFY changed)
    /** the heads this room knows, by address: [{dmx, points: 0 .. 2}] */
    Q_PROPERTY(QVariantList heads READ heads NOTIFY changed)
    /** the head that lights (0 none) */
    Q_PROPERTY(int head READ head NOTIFY changed)
    /** what the hand does on the map: 0 and 1 the first and the second place, 2 = TRY (the head goes to the finger) */
    Q_PROPERTY(int step READ step NOTIFY changed)
    Q_PROPERTY(QPointF cross READ cross NOTIFY changed)
    /** the place under `step` is his (it was dragged and kept) */
    Q_PROPERTY(bool kept READ kept NOTIFY changed)
    /** the two places contradict each other: the last one was not taken */
    Q_PROPERTY(bool odd READ odd NOTIFY changed)

public:
    TrackRoomAim(Doc *doc, TrackManager *manager, TrackRoom *room);
    ~TrackRoomAim() override;

    bool can() const;
    QVariantList heads() const;
    int head() const { return m_head; }
    int step() const { return m_step; }
    QPointF cross() const { return m_cross; }
    bool kept() const { return m_step < 2 && m_points.value(m_head).value(m_step).set; }
    bool odd() const { return m_odd; }

    /** this head alone, on its first place (0: everything as it was) */
    Q_INVOKABLE void take(int dmx);
    Q_INVOKABLE void choose(int step);
    /** the cross under his finger, and where he lets it go: that place is kept */
    Q_INVOKABLE void move(qreal x, qreal y);
    Q_INVOKABLE void drop();
    /** the worked-out aim again */
    Q_INVOKABLE void reset();

signals:
    void changed();

private slots:
    void slotShow();

private:
    struct Place { bool set = false; TrackAimPoint at = { 0, 0, 0.0, 0.0 }; };

    bool apply(int dmx);                     // his places into trackaim.h; false: they contradict each other
    void save(int dmx) const;
    void load();
    QPointF start(int dmx, int step) const;  // a place the head reaches well, clear of the pillars
    void send(double x, double y);           // the head there, by the aim as it is worked out now
    void light(bool on);                     // the head sharp and white, every other lamp dark
    void set(quint32 fixture, int channel, int value);

    QPointer<Doc> m_doc;
    QPointer<TrackManager> m_manager;
    TrackRoom *m_room;
    QHash<int, QVector<Place>> m_points;     // by address, two each
    int m_head = 0;
    int m_step = 0;
    int m_pan = 0, m_tilt = 0;               // where the head is sent, 0 .. 65535
    QPointF m_cross;
    bool m_odd = false;
    QSharedPointer<GenericFader> m_fader;
};

#endif
