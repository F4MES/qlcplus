/*
  Q Light Controller Plus
  trackroomaim.cpp

  TRACK_APP_ROOMAIM_R710, see trackroomaim.h.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QSettings>
#include <QStringList>

#include <cmath>

#include "trackroomaim.h"

#include "trackmanager.h"
#include "trackroom.h"

#include "doc.h"
#include "fadechannel.h"
#include "fixture.h"
#include "genericfader.h"
#include "inputoutputmap.h"
#include "universe.h"

namespace
{
// "pan,tilt,x,y;pan,tilt,x,y" (an empty half: that place is not shown yet). TRACK_APP_TRUEROOM_R720: what stands under "track/roomaim/"
// was shown on the sketch's table and would bend the measured one; it is left there, and never read again
const char s_key[] = "track/roomaim720/%1";
}

TrackRoomAim::TrackRoomAim(Doc *doc, TrackManager *manager, TrackRoom *room)
    : QObject(room)
    , m_doc(doc)
    , m_manager(manager)
    , m_room(room)
{
    load();
    connect(room, &TrackRoom::lampsChanged, this, &TrackRoomAim::changed);
    if (manager != nullptr)
        connect(manager, SIGNAL(autoRunChanged()), this, SLOT(slotShow()));
}

TrackRoomAim::~TrackRoomAim()
{
    light(false);
}

void TrackRoomAim::slotShow()
{
    if (can() == false)
        take(0);                             // SHOW ON: the lamps are the show's again, at once
    emit changed();
}

bool TrackRoomAim::can() const
{
    return m_manager.isNull() == false && m_manager->property("autoRun").toBool() == false;
}

QVariantList TrackRoomAim::heads() const
{
    QVariantList out;
    for (const TrackRoomLamp &lamp : m_room->all())
    {
        if (lamp.kind != TrackRoomLamp::Wash || lamp.there == false || trackAimKnows(lamp.dmx) == false)
            continue;
        int n = 0;
        for (const Place &p : m_points.value(lamp.dmx))
            n += p.set ? 1 : 0;
        QVariantMap m;
        m.insert(QStringLiteral("dmx"), lamp.dmx);
        m.insert(QStringLiteral("points"), n);
        out.append(m);
    }
    return out;
}

/*********************************************************************
 * His places
 *********************************************************************/

void TrackRoomAim::load()
{
    QSettings settings;
    for (const TrackAimHead &h : trackAimRoom().heads)
    {
        QVector<Place> places(2);
        const QStringList halves = settings.value(QString::fromLatin1(s_key).arg(h.dmx)).toString().split(QLatin1Char(';'));
        for (int i = 0; i < 2; i++)
        {
            const QStringList v = halves.value(i).split(QLatin1Char(','));
            if (v.count() != 4)
                continue;
            bool ok[4];
            Place p;
            p.at.pan16 = v.at(0).toInt(&ok[0]);
            p.at.tilt16 = v.at(1).toInt(&ok[1]);
            p.at.x = v.at(2).toDouble(&ok[2]);
            p.at.y = v.at(3).toDouble(&ok[3]);
            p.set = ok[0] && ok[1] && ok[2] && ok[3] && p.at.pan16 >= 0 && p.at.pan16 < 65536 && p.at.tilt16 >= 0 && p.at.tilt16 < 65536
                    && p.at.x >= 0.0 && p.at.x <= 1.0 && p.at.y >= 0.0 && p.at.y <= 1.0;
            places[i] = p;
        }
        m_points.insert(h.dmx, places);
        if (places.at(0).set || places.at(1).set)
            apply(h.dmx);
    }
}

void TrackRoomAim::save(int dmx) const
{
    QStringList halves;
    bool any = false;
    for (const Place &p : m_points.value(dmx))
    {
        halves << (p.set ? QStringLiteral("%1,%2,%3,%4").arg(p.at.pan16).arg(p.at.tilt16).arg(p.at.x, 0, 'f', 4).arg(p.at.y, 0, 'f', 4) : QString());
        any = any || p.set;
    }
    QSettings settings;
    if (any)
        settings.setValue(QString::fromLatin1(s_key).arg(dmx), halves.join(QLatin1Char(';')));
    else
        settings.remove(QString::fromLatin1(s_key).arg(dmx));
}

bool TrackRoomAim::apply(int dmx)
{
    TrackAimPoint list[2];
    int n = 0;
    for (const Place &p : m_points.value(dmx))
        if (p.set && n < 2)
            list[n++] = p.at;
    return trackAimSetPoints(dmx, list, n);
}

void TrackRoomAim::take(int dmx)
{
    if (dmx != 0 && (can() == false || trackAimKnows(dmx) == false))
        return;
    if (dmx == m_head)
        dmx = 0;
    light(false);
    m_head = dmx;
    m_odd = false;
    if (dmx != 0)
        choose(0);
    emit changed();
}

void TrackRoomAim::choose(int step)
{
    if (m_head == 0)
        return;
    m_step = qBound(0, step, 2);
    m_odd = false;
    const Place p = m_points.value(m_head).value(m_step);
    if (m_step < 2 && p.set)                 // his own place: the head as it stood when he showed it
    {
        m_pan = p.at.pan16;
        m_tilt = p.at.tilt16;
        m_cross = QPointF(p.at.x, p.at.y);
        light(true);
    }
    else
    {
        m_cross = start(m_head, m_step == 2 ? 0 : m_step);
        send(m_cross.x(), m_cross.y());
    }
    emit changed();
}

void TrackRoomAim::move(qreal x, qreal y)
{
    if (m_head == 0)
        return;
    m_cross = QPointF(qBound(0.0, x, 1.0), qBound(0.0, y, 1.0));
    if (m_step == 2)
        send(m_cross.x(), m_cross.y());      // TRY: the head comes to the finger; else it stands still and the cross goes to its light
    emit changed();
}

void TrackRoomAim::drop()
{
    if (m_head == 0 || m_step == 2)
        return;
    QVector<Place> &places = m_points[m_head];
    if (places.count() < 2)
        places.resize(2);
    const Place before = places.at(m_step);
    Place p;
    p.set = true;
    p.at = TrackAimPoint{ m_pan, m_tilt, m_cross.x(), m_cross.y() };
    places[m_step] = p;
    m_odd = apply(m_head) == false;
    if (m_odd)
    {
        places[m_step] = before;
        apply(m_head);
    }
    else
        save(m_head);
    m_room->relook();
    emit changed();
}

void TrackRoomAim::reset()
{
    if (m_head == 0)
        return;
    m_points[m_head] = QVector<Place>(2);
    apply(m_head);
    save(m_head);
    m_room->relook();
    choose(0);
}

QPointF TrackRoomAim::start(int dmx, int step) const
{
    // two floor places a good way out and well apart, seen from the lamp: the first towards the middle of the room
    const TrackAimHead *h = trackAimHead(dmx);
    if (h == nullptr)
        return QPointF(0.5, 0.5);
    const auto best = [&](const QPointF *other) {
        QPointF at(0.5, 0.45);
        double most = -1e9;
        for (int i = 2; i <= 17; i++)
            for (int k = 4; k <= 27; k++)
            {
                const double x = i / 20.0, y = k / 30.0, way = trackAimAway(dmx, x, y) * TRACK_AIM_WIDE;          // metres
                if (way < 1.3 || way > 3.6 || trackAimSees(dmx, x, y) == false || (x > 0.21 && x < 0.44 && y > 0.33 && y < 0.82))
                    continue;                // (on the wine shelf a light is hard to see)
                double good = -qAbs(way - 2.3);
                if (other == nullptr)
                    good -= 0.4 * std::hypot((x - 0.5) * TRACK_AIM_WIDE, (y - 0.45) * TRACK_AIM_LONG);
                else
                    good += 0.6 * std::hypot((x - other->x()) * TRACK_AIM_WIDE, (y - other->y()) * TRACK_AIM_LONG);
                if (good > most)
                {
                    most = good;
                    at = QPointF(x, y);
                }
            }
        return at;
    };
    const QPointF first = best(nullptr);
    return step == 0 ? first : best(&first);
}

/*********************************************************************
 * The light
 *********************************************************************/

void TrackRoomAim::send(double x, double y)
{
    int pan = m_pan, tilt = m_tilt;
    if (trackAimAt(m_head, x, y, &pan, &tilt, m_fader.isNull() ? -1 : m_pan, m_fader.isNull() ? -1 : m_tilt))
    {
        m_pan = pan;
        m_tilt = tilt;
    }
    light(true);
}

void TrackRoomAim::set(quint32 fixture, int channel, int value)
{
    if (channel < 0 || m_fader.isNull())
        return;
    const QList<Universe *> all = m_doc->inputOutputMap()->universes();
    if (all.isEmpty())
        return;
    m_fader->updateChannel(m_doc, all.at(0), fixture, quint32(channel), [value](FadeChannel &fc) {
        // as a flashed scene: over everything that plays, whatever the channel is
        fc.addFlag(FadeChannel::Flashing);
        fc.addFlag(FadeChannel::ForceLTP);
        fc.setStart(quint32(value));
        fc.setTarget(quint32(value));
        fc.setCurrent(quint32(value));
        fc.setFadeTime(0);
    });
}

void TrackRoomAim::light(bool on)
{
    if (m_doc.isNull())
        return;
    const QList<Universe *> all = m_doc->inputOutputMap()->universes();
    if (all.isEmpty() || all.at(0) == nullptr)
        return;
    if (on == false)
    {
        if (m_fader.isNull() == false)
            m_fader->requestDelete();        // the universe lets it go on its next frame, in its own thread
        m_fader.clear();
        return;
    }
    if (m_fader.isNull())
    {
        m_fader = all.at(0)->requestFader(Universe::Flashing);
        m_fader->setName(QStringLiteral("TRACK ROOM: aim"));
    }
    QHash<int, quint32> byDmx;
    const QList<Fixture *> fixtures = m_doc->fixtures();
    for (Fixture *f : fixtures)
        if (f != nullptr && f->universe() == 0)
            byDmx.insert(int(f->address()) + 1, f->id());
    for (const TrackRoomLamp &lamp : m_room->all())
    {
        if (lamp.there == false || lamp.kind == TrackRoomLamp::Haze || byDmx.contains(lamp.dmx) == false)
            continue;
        const quint32 id = byDmx.value(lamp.dmx);
        const bool one = lamp.dmx == m_head;
        set(id, lamp.dim, one ? 255 : 0);
        if (one == false)
            continue;
        const bool white = lamp.white >= 0;
        set(id, lamp.white, 255);
        set(id, lamp.red, white ? 0 : 255);
        set(id, lamp.green, white ? 0 : 255);
        set(id, lamp.blue, white ? 0 : 255);
        set(id, lamp.hue, 0);
        for (int s : lamp.shutter)
            set(id, s, 0);
        set(id, lamp.zoom, 0);
        set(id, lamp.pan, m_pan / 256);
        set(id, lamp.panFine, m_pan % 256);
        set(id, lamp.tilt, m_tilt / 256);
        set(id, lamp.tiltFine, m_tilt % 256);
    }
}
