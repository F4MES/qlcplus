/*
  Q Light Controller Plus
  trackroom.cpp

  TRACK_APP_ROOMLIGHT_R710, see trackroom.h.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <QVarLengthArray>

#include <algorithm>
#include <cmath>

#include "trackroom.h"
#include "trackbeam.h"                   // TRACK_APP_BEAM_R712

#include "trackaim.h"
#include "trackengine.h"
#include "trackmanager.h"
#include "trackroomaim.h"
#include "trackbeam.h"                   // (r23/engine/new: how wide a head's beam really is)

#include "doc.h"
#include "fixture.h"
#include "inputoutputmap.h"
#include "qlcchannel.h"
#include "universe.h"

namespace
{
const double Pi = 3.14159265358979323846;

/* the mockup's colours (r16/src/page.js COL), and the page's own for the ones it did not have */
struct InkName { const char *name; QRgb colour; };
const InkName s_inks[] = {
    { "red", qRgb(0xE0, 0x30, 0x30) },     { "green", qRgb(0x30, 0xC0, 0x50) },  { "blue", qRgb(0x30, 0x60, 0xE0) },
    { "magenta", qRgb(0xD0, 0x40, 0xC0) }, { "cyan", qRgb(0x30, 0xC0, 0xD0) },   { "white", qRgb(0xE8, 0xE8, 0xE8) },
    { "yellow", qRgb(0xE0, 0xD0, 0x30) },  { "orange", qRgb(0xE0, 0x80, 0x30) }, { "purple", qRgb(0x8A, 0x4B, 0xE0) },
    { "pink", qRgb(0xE0, 0x60, 0x9A) },    { "uv", qRgb(0x70, 0x30, 0xC0) },     { "amber", qRgb(0xE0, 0xA0, 0x40) } };
const int s_inkCount = 12;

/* the colour wheels of the two lasers, as his own scenes use them: value on the wire, colour */
struct Wheel { int value; int ink; };
const Wheel s_barWheel[] = { { 22, 0 }, { 58, 1 }, { 85, 2 }, { 137, 3 }, { 176, 4 }, { 220, 5 }, { 106, 6 } };       // (106, his yellow: TRACK_APP_MIDNIGHT_R717)
const Wheel s_aniWheel[] = { { 15, 0 }, { 60, 1 }, { 20, 2 }, { 30, 3 }, { 40, 4 } };

template <int N> int wheelInk(const Wheel (&wheel)[N], int value, int most)
{
    int best = most + 1, ink = -1;
    for (const Wheel &w : wheel)
    {
        const int d = qAbs(w.value - value);
        if (d < best)
        {
            best = d;
            ink = w.ink;
        }
    }
    return ink;
}

/* How fast a Shark turns and zooms, for the picture: the wire says where it is SENT, the light is where it has come to.
 * all of its pan in 1.8 s, all of its tilt in 1.2 s, the zoom from end to end in half a second: never slower than the engine
 * reckons (R493_DISCO_TRAVEL_MS: a head sent to the ball in the dark is there after 1.6 s, and then it lights) */
const double PanASecond = 65536.0 / 1.8, TiltASecond = 65536.0 / 1.2, ZoomASecond = 2.0;

/* The mirror ball: a beam lies on it while its middle is within half the beam's own width of the ball, and is off it Ball
 * degrees further out. A sharp beam gives it all it has, a wide one mostly shines past it */
const double BallSoft = 5.0;
double beamHalf(double zoom) { return trackBeamAngle(255.0 * zoom) / 2.0; }          // TRACK_APP_BEAM_R712 (was 8 to 56 degrees, without a source)

/* A laser bar's mirrors: 126 is level, 242 straight down (his LaserUPP / LaserDOWN), and how high the bars hang over
 * the floor, in widths of the room */
const double BarLevel = 126.0, BarDown = 242.0, BarHangs = 0.25;

float unit(double v) { return float(qBound(0.0, v, 1.0)); }

double towards(double at, double to, double most)
{
    return qAbs(to - at) <= most ? to : (to > at ? at + most : at - most);
}
}

QRgb trackRoomInk(int ink) { return s_inks[ink >= 0 && ink < s_inkCount ? ink : 5].colour; }

int trackRoomInkOf(const QString &name)
{
    for (int i = 0; i < s_inkCount; i++)
        if (name == QLatin1String(s_inks[i].name))
            return i;
    return 5;
}

QRgb trackRoomColour(double red, double green, double blue)
{
    // between the eight corners red, green, blue, magenta, cyan, yellow, white (and black) of the page's palette
    const double top = qMax(red, qMax(green, blue));
    if (top <= 0.0)
        return trackRoomInk(5);
    const double c[3] = { red / top, green / top, blue / top };
    static const int corner[8] = { -1, 0, 1, 6, 2, 3, 4, 5 };        // bit 0 red, 1 green, 2 blue
    double out[3] = { 0.0, 0.0, 0.0 }, all = 0.0;
    for (int i = 1; i < 8; i++)
    {
        double share = 1.0;
        for (int k = 0; k < 3; k++)
            share *= (i >> k) & 1 ? c[k] : 1.0 - c[k];
        if (share <= 0.0)
            continue;
        const QRgb q = trackRoomInk(corner[i]);
        out[0] += share * qRed(q);
        out[1] += share * qGreen(q);
        out[2] += share * qBlue(q);
        all += share;
    }
    return all <= 0.0 ? trackRoomInk(5) : qRgb(qRound(out[0] / all), qRound(out[1] / all), qRound(out[2] / all));
}

double trackRoomPool(double zoom)
{
    return 13.0 + 80.0 * qBound(0.0, zoom, 1.0);
}

double trackRoomDense(double zoom)
{
    return 0.90 - 0.44 * qMin(1.0, qMax(0.0, zoom) * 2.0);
}

double trackRoomGlow(TrackRoomLamp::Kind kind)
{
    return kind == TrackRoomLamp::Laser ? 14.0 : (kind == TrackRoomLamp::Bar ? 30.0 : 45.0);
}

double trackRoomSeen(double level)
{
    return level <= 0.0 ? 0.0 : std::pow(qMin(level, 1.0), 0.6);
}

bool trackRoomStrobe(int speed, qint64 ms)
{
    if (speed <= 0)
        return true;
    const double hz = 1.5 + 10.5 * qMin(speed, 255) / 255.0;         // as the eye follows it, not the lamp's own 25 a second
    return std::fmod(double(ms) * hz / 1000.0, 1.0) < 0.45;
}

bool trackRoomFade(TrackRoomLight &shown, const TrackRoomLight &now, double ms, double glow)
{
    const float was = shown.level;
    float left = was * float(std::exp(-ms / glow));
    if (left < 0.004f)
        left = 0.0f;
    const bool up = now.level >= left;
    shown.level = up ? now.level : left;
    bool other = qAbs(shown.level - was) > 0.0015f || (shown.level == 0.0f && was > 0.0f);
    if (now.level > 0.0f || up)                                      // a lamp that goes out keeps the colour it had
    {
        if (now.level > 0.0f && (shown.colour != now.colour || std::equal(now.eye, now.eye + 8, shown.eye) == false))
        {
            shown.colour = now.colour;
            std::copy(now.eye, now.eye + 8, shown.eye);
            other = true;
        }
    }
    return other;
}

/*********************************************************************
 * TrackRoom: which lamps, and what they give
 *********************************************************************/

TrackRoom::TrackRoom(Doc *doc, TrackManager *manager, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_manager(manager)
{
    m_clock.start();
    m_slow.setInterval(83);
    connect(&m_slow, &QTimer::timeout, this, &TrackRoom::slotSlow);
    m_aim = new TrackRoomAim(doc, manager, this);
    if (doc != nullptr)
    {
        connect(doc, SIGNAL(fixtureAdded(quint32)), this, SLOT(slotStale()));
        connect(doc, SIGNAL(fixtureRemoved(quint32)), this, SLOT(slotStale()));
        connect(doc, SIGNAL(fixtureChanged(quint32)), this, SLOT(slotStale()));
        connect(doc, SIGNAL(loaded()), this, SLOT(slotStale()));
        // TrackManager answers the phone's lines: it finds this object here (it knows nothing of the drawing)
        if (QCoreApplication::instance() != nullptr)
            QCoreApplication::instance()->setProperty("trackRoomCtl", QVariant::fromValue<QObject *>(this));
    }
}

TrackRoom::~TrackRoom()
{
    if (QCoreApplication::instance() != nullptr
        && QCoreApplication::instance()->property("trackRoomCtl").value<QObject *>() == this)
        QCoreApplication::instance()->setProperty("trackRoomCtl", QVariant());
}

void TrackRoom::slotStale()
{
    m_stale = true;
    if (m_connected)
        QTimer::singleShot(0, this, [this]() { if (m_stale && m_connected) { build(); readNow(); } });
}

void TrackRoom::channelsOf(Fixture *fixture, TrackRoomLamp &lamp)
{
    int shutters = 0, eyes = 0;
    for (quint32 i = 0; i < fixture->channels(); i++)
    {
        const QLCChannel *ch = fixture->channel(i);
        if (ch == nullptr)
            continue;
        const int at = int(i);
        const auto first = [at](int &where) { if (where < 0) where = at; };
        const bool fine = ch->controlByte() == QLCChannel::LSB;
        switch (ch->preset())
        {
        case QLCChannel::IntensityMasterDimmer: first(lamp.dim); break;
        case QLCChannel::IntensityRed: first(lamp.red); break;
        case QLCChannel::IntensityGreen: first(lamp.green); break;
        case QLCChannel::IntensityBlue: first(lamp.blue); break;
        case QLCChannel::IntensityWhite: first(lamp.white); break;
        case QLCChannel::BeamZoomSmallBig: first(lamp.zoom); break;
        default: break;
        }
        if (ch->group() == QLCChannel::Pan)
            first(fine ? lamp.panFine : lamp.pan);
        else if (ch->group() == QLCChannel::Tilt)
            first(fine ? lamp.tiltFine : lamp.tilt);
        else if (ch->group() == QLCChannel::Shutter && shutters < 3)
            lamp.shutter[shutters++] = at;
        else if (lamp.kind == TrackRoomLamp::Bar && eyes < 8 && ch->name().startsWith(QStringLiteral("Laser Color "), Qt::CaseInsensitive))
            lamp.eyes[eyes++] = at;
        else if (ch->group() == QLCChannel::Colour)
            first(lamp.hue);
    }
}

void TrackRoom::build()
{
    m_stale = false;
    TrackEngine *engine = m_manager.isNull() ? nullptr : m_manager->findChild<TrackEngine *>();
    if (engine == nullptr || m_doc.isNull())
        return;

    TrackRoomShape shape;
    const QVariantMap walls = engine->roomShape();
    shape.aspect = walls.value(QStringLiteral("aspect"), shape.aspect).toDouble();
    const auto box = [](const QVariant &v, double *to) {
        const QVariantList l = v.toList();
        for (int i = 0; i < 4 && l.count() == 4; i++)
            to[i] = l.at(i).toDouble();
    };
    box(walls.value(QStringLiteral("shelf")), shape.shelf);
    box(walls.value(QStringLiteral("dj")), shape.dj);
    const QVariantList pillars = walls.value(QStringLiteral("pillars")).toList();
    for (const QVariant &p : pillars)
    {
        std::array<double, 4> b = { { 0, 0, 0, 0 } };
        box(p, b.data());
        shape.pillars.append(b);
    }

    QHash<int, Fixture *> byDmx;
    const QList<Fixture *> fixtures = m_doc->fixtures();
    for (Fixture *f : fixtures)
        if (f != nullptr && f->universe() == 0)
            byDmx.insert(int(f->address()) + 1, f);

    static const char *const kinds[TrackRoomLamp::KindCount] = { "wash", "strobe", "bar", "laser", "eyes", "haze" };
    QVector<TrackRoomLamp> lamps;
    const QVariantList map = engine->roomMap();
    for (const QVariant &v : map)
    {
        const QVariantMap m = v.toMap();
        const QString k = m.value(QStringLiteral("k")).toString();
        if (k == QLatin1String("ball"))
        {
            shape.ballX = m.value(QStringLiteral("x")).toDouble();
            shape.ballY = m.value(QStringLiteral("y")).toDouble();
            continue;
        }
        TrackRoomLamp lamp;
        int kind = 0;
        while (kind < TrackRoomLamp::KindCount && k != QLatin1String(kinds[kind]))
            kind++;
        if (kind == TrackRoomLamp::KindCount)
            continue;
        lamp.kind = TrackRoomLamp::Kind(kind);
        lamp.dmx = m.value(QStringLiteral("dmx")).toInt();
        lamp.label = m.value(QStringLiteral("t")).toString();
        lamp.x = m.value(QStringLiteral("x")).toDouble();
        lamp.y = m.value(QStringLiteral("y")).toDouble();
        lamp.upright = m.value(QStringLiteral("r")).toString() == QLatin1String("v");
        Fixture *f = byDmx.value(lamp.dmx, nullptr);
        lamp.there = f != nullptr;
        if (f != nullptr)
            channelsOf(f, lamp);
        lamps.append(lamp);
    }
    std::stable_sort(lamps.begin(), lamps.end(), [](const TrackRoomLamp &a, const TrackRoomLamp &b) { return a.dmx < b.dmx; });
    setLamps(lamps, shape);
}

void TrackRoom::setLamps(const QVector<TrackRoomLamp> &lamps, const TrackRoomShape &shape)
{
    m_stale = false;
    m_lamps = lamps;
    m_shape = shape;
    m_shots.clear();
    m_shots.resize(Kept);
    m_number++;
    m_shots[int(m_number % Kept)] = Shot{ m_number, QVector<TrackRoomLight>(m_lamps.count()) };
    for (TrackRoomLamp &lamp : m_lamps)
    {
        lamp.landX = lamp.x;
        lamp.landY = lamp.y;
    }
    emit lampsChanged();
    emit numberChanged();
}

void TrackRoom::relook()
{
    if (m_shots.isEmpty())
        return;
    for (TrackRoomLamp &lamp : m_lamps)
        land(lamp);
    m_number++;                              // the same light, seen anew
    m_shots[int(m_number % Kept)] = Shot{ m_number, QVector<TrackRoomLight>(m_lamps.count()) };
    for (int i = 0; i < m_lamps.count(); i++)
        m_shots[int(m_number % Kept)].lights[i] = m_lamps.at(i).light;
    emit numberChanged();
}

QVariantList TrackRoom::lamps() const
{
    static const char *const names[] = { "WASH", "STROBE", "LASER BAR", "ANIMATION LASER", "MINI 4 EYES", "HAZE" };
    static const char *const kinds[] = { "wash", "strobe", "bar", "laser", "eyes", "haze" };
    QVariantList out;
    for (const TrackRoomLamp &lamp : m_lamps)
    {
        QVariantMap m;
        m.insert(QStringLiteral("dmx"), lamp.dmx);
        m.insert(QStringLiteral("k"), QString::fromLatin1(kinds[lamp.kind]));
        m.insert(QStringLiteral("kind"), QString::fromLatin1(names[lamp.kind]));
        m.insert(QStringLiteral("t"), lamp.label);
        m.insert(QStringLiteral("on"), lamp.there);
        m.insert(QStringLiteral("x"), lamp.x);
        m.insert(QStringLiteral("y"), lamp.y);
        m.insert(QStringLiteral("r"), lamp.kind == TrackRoomLamp::Strobe ? QString(lamp.upright ? QLatin1Char('v') : QLatin1Char('h')) : QString());
        out.append(m);
    }
    return out;
}

QVariantMap TrackRoom::shape() const
{
    QVariantMap m;
    m.insert(QStringLiteral("aspect"), m_shape.aspect);
    m.insert(QStringLiteral("ball"), QVariantList() << m_shape.ballX << m_shape.ballY);
    const auto box = [](const double *b) { return QVariantList() << b[0] << b[1] << b[2] << b[3]; };
    m.insert(QStringLiteral("shelf"), box(m_shape.shelf));
    m.insert(QStringLiteral("dj"), box(m_shape.dj));
    QVariantList pillars;
    for (const std::array<double, 4> &p : m_shape.pillars)
        pillars.append(QVariant(box(p.data())));
    m.insert(QStringLiteral("pillars"), pillars);
    return m;
}

/*********************************************************************
 * The wire
 *********************************************************************/

void TrackRoom::watch(bool on)
{
    m_watchers = qMax(0, m_watchers + (on ? 1 : -1));
    if (on)
        listen(true);
    // the last one gone: slotSlow() lets go (a phone may still ask)
}

void TrackRoom::listen(bool on)
{
    if (on == m_connected || (on && m_doc.isNull()))
        return;
    m_connected = on;
    InputOutputMap *map = m_doc.isNull() ? nullptr : m_doc->inputOutputMap();
    if (map == nullptr)
        return;
    if (on)
    {
        if (m_stale || m_lamps.isEmpty())
            build();
        // queued: the frame is a copy that comes over from the universe's own thread; nothing there waits for the page
        connect(map, SIGNAL(universeWritten(quint32,QByteArray)), this, SLOT(slotFrame(quint32,QByteArray)), Qt::QueuedConnection);
        m_advanced = -1;
        readNow();
        m_slow.start();
    }
    else
    {
        disconnect(map, SIGNAL(universeWritten(quint32,QByteArray)), this, SLOT(slotFrame(quint32,QByteArray)));
        m_slow.stop();
    }
}

void TrackRoom::readNow()
{
    // the frame that stands: universeWritten only comes when something changes
    if (m_doc.isNull())
        return;
    QByteArray now;
    bool dark = false;
    const QList<Universe *> all = m_doc->inputOutputMap()->claimUniverses();
    if (all.isEmpty() == false && all.at(0) != nullptr)
    {
        now = QByteArray(all.at(0)->postGMValues()->constData(), all.at(0)->postGMValues()->size());
        dark = all.at(0)->kill();            // BLACKOUT is laid over the frame after this
    }
    m_doc->inputOutputMap()->releaseUniverses(false);
    if (now.isEmpty() == false)
        frame(now, dark);
    for (TrackRoomLamp &lamp : m_lamps)      // the page opens on where they are, not on them turning there
    {
        lamp.panAt = lamp.panTo;
        lamp.tiltAt = lamp.tiltTo;
        lamp.zoomAt = lamp.zoomTo;
        land(lamp);
    }
}

void TrackRoom::slotFrame(quint32 universe, const QByteArray &data)
{
    if (universe != 0 || m_connected == false || m_lamps.isEmpty() || m_doc.isNull())
        return;
    frame(data, false);                      // (BLACKOUT is in it already)
}

void TrackRoom::frame(const QByteArray &data, bool dark)
{
    if (dark || m_doc->inputOutputMap()->blackout())                 // only pan and tilt go out
    {
        QByteArray only(data.size(), char(0));
        for (const TrackRoomLamp &lamp : std::as_const(m_lamps))
            for (int ch : { lamp.pan, lamp.panFine, lamp.tilt, lamp.tiltFine })
                if (ch >= 0 && lamp.dmx - 1 + ch < data.size())
                    only[lamp.dmx - 1 + ch] = data.at(lamp.dmx - 1 + ch);
        take(reinterpret_cast<const uchar *>(only.constData()), int(only.size()));
        return;
    }
    take(reinterpret_cast<const uchar *>(data.constData()), int(data.size()));
}

void TrackRoom::take(const uchar *dmx, int count)
{
    if (m_shots.isEmpty())                   // no lamps have been looked up yet
        return;
    const int room = m_manager.isNull() ? 5 : -1;                    // the room's colour, looked up when a lamp needs it
    int roomInk = room;
    const auto roomColour = [&]() {
        if (roomInk < 0)
        {
            TrackEngine *engine = m_manager->findChild<TrackEngine *>();
            roomInk = engine != nullptr ? trackRoomInkOf(engine->property("currentColour").toString()) : 5;
        }
        return roomInk;
    };
    m_number++;
    Shot &shot = m_shots[int(m_number % Kept)];
    shot.number = m_number;
    shot.lights.resize(m_lamps.count());

    for (int i = 0; i < m_lamps.count(); i++)
    {
        TrackRoomLamp &lamp = m_lamps[i];
        TrackRoomLight light;
        light.colour = lamp.light.colour;
        const auto at = [&](int ch) {
            const int a = lamp.dmx - 1 + ch;
            return ch < 0 || a < 0 || a >= count ? 0 : int(dmx[a]);
        };
        if (lamp.there == false || lamp.kind == TrackRoomLamp::Haze)
        {
            shot.lights[i] = light;
            continue;
        }
        const double dim = lamp.dim < 0 ? 1.0 : at(lamp.dim) / 255.0;
        lamp.strobes = 0;
        for (int s : lamp.shutter)           // 0 is open on all of them; the Sharks from 251 on as well
        {
            const int v = at(s);
            if (v >= 10 && (lamp.kind != TrackRoomLamp::Wash || v <= 250))
                lamp.strobes = qMax(lamp.strobes, v);
        }
        if (lamp.kind == TrackRoomLamp::Bar)
        {
            bool any = false;
            for (int e = 0; e < 8; e++)
                any = any || at(lamp.eyes[e]) > 0;
            // the colour of an eye falls with the light on the wire (magenta 137 goes out as 81, 51, 36 ... under a pump): what
            // counts is its share of the dimmer. Neither that nor a colour of its own: the colour it had
            const auto ink = [&](int v, int had) {
                const int own = wheelInk(s_barWheel, v, 1), share = dim > 0.02 ? wheelInk(s_barWheel, qRound(v / dim), 9) : -1;
                if (own >= 0 && (share < 0 || own == had || dim > 0.99))
                    return own;
                if (share >= 0)
                    return own == had && own >= 0 ? own : share;
                return had >= 0 ? had : (wheelInk(s_barWheel, v, 14) >= 0 ? wheelInk(s_barWheel, v, 14) : roomColour());
            };
            const int whole = at(lamp.hue);
            bool lit = false;
            for (int e = 0; e < 8; e++)      // each eye its own colour; none said: the bar's one colour on all of them
            {
                const int v = any ? at(lamp.eyes[e]) : whole;
                light.eye[e] = dim > 0.0 && v > 0 ? static_cast<signed char>(ink(v, lamp.had[e])) : static_cast<signed char>(-1);
                if (light.eye[e] >= 0)
                {
                    lamp.had[e] = light.eye[e];
                    if (lit == false)
                        light.colour = trackRoomInk(light.eye[e]);
                    lit = true;
                }
            }
            light.level = lit ? unit(dim) : 0.0f;
            const double tilt = at(lamp.tilt) + at(lamp.tiltFine) / 256.0;
            const double down = (tilt - BarLevel) / (BarDown - BarLevel) * Pi / 2.0;
            lamp.height = float(qBound(-1.0, -down / (Pi / 2.0), 1.0));
            // over the level it meets the wall high up; under it the floor, so far out
            lamp.reach = down <= 0.02 ? 1.0f : unit(BarHangs / std::tan(qMin(down, Pi / 2.0 - 0.001)) / 0.96);
        }
        else if (lamp.kind == TrackRoomLamp::Laser)
        {
            light.level = unit(dim);
            const int v = at(lamp.hue);
            const int known = v <= 0 ? -1 : wheelInk(s_aniWheel, v, 6);
            if (light.level > 0.0f)
                light.colour = trackRoomInk(known >= 0 ? known : (v <= 0 ? 5 : roomColour()));
        }
        else
        {
            const double w = at(lamp.white) / 255.0;
            const double r = qMin(1.0, at(lamp.red) / 255.0 + w), g = qMin(1.0, at(lamp.green) / 255.0 + w),
                         b = qMin(1.0, at(lamp.blue) / 255.0 + w);
            const double top = qMax(r, qMax(g, b));
            light.level = unit(dim * top);
            if (light.level > 0.0f)
                light.colour = trackRoomColour(r, g, b);
        }
        if (lamp.kind == TrackRoomLamp::Wash && lamp.pan >= 0 && lamp.tilt >= 0)
        {
            lamp.panTo = at(lamp.pan) * 256.0 + at(lamp.panFine);
            lamp.tiltTo = at(lamp.tilt) * 256.0 + at(lamp.tiltFine);
            lamp.zoomTo = at(lamp.zoom) / 255.0;
            if (lamp.aimed == false)
            {
                lamp.aimed = true;
                lamp.panAt = lamp.panTo;
                lamp.tiltAt = lamp.tiltTo;
                lamp.zoomAt = lamp.zoomTo;
                land(lamp);
            }
        }
        lamp.light = light;
        shot.lights[i] = light;
    }
    emit numberChanged();
}

void TrackRoom::peak(quint32 since, QVector<TrackRoomLight> &out) const
{
    out.resize(m_lamps.count());
    const Shot &last = m_shots.value(int(m_number % Kept));
    for (int i = 0; i < out.count(); i++)
        out[i] = i < last.lights.count() ? last.lights.at(i) : TrackRoomLight();
    for (quint32 n = m_number; n > 0 && n > since + 1 && m_number - (n - 1) < quint32(Kept); n--)
    {
        const Shot &shot = m_shots.at(int((n - 1) % Kept));
        if (shot.number != n - 1 || shot.lights.count() != out.count())
            break;
        for (int i = 0; i < out.count(); i++)
            if (shot.lights.at(i).level > out.at(i).level)
                out[i] = shot.lights.at(i);
    }
}

/*********************************************************************
 * The motors, and the clock of what turns
 *********************************************************************/

void TrackRoom::land(TrackRoomLamp &lamp)
{
    lamp.ball = 0.0f;
    if (lamp.kind != TrackRoomLamp::Wash || lamp.aimed == false)
        return;
    const double off = trackAimKnows(lamp.dmx) ? trackAimOffBall(lamp.dmx, qRound(lamp.panAt), qRound(lamp.tiltAt)) : 180.0;
    lamp.ball = unit((beamHalf(lamp.zoomAt) + BallSoft - off) / BallSoft);
    double x = lamp.x, y = lamp.y;
    bool wall = false;
    if (trackAimLands(lamp.dmx, qRound(lamp.panAt), qRound(lamp.tiltAt), &x, &y, &wall) == false)
    {
        x = lamp.x;
        y = lamp.y;
        wall = false;
    }
    const double stops = lamp.zoomAt < 0.5 && m_shape.ballX >= 0.0 ? qBound(0.0, (8.0 - off) / 3.0, 1.0) : 0.0;
    if (stops > 0.0)                         // aimed at the ball: the beam ends there, it does not go on to the wall behind
    {
        x += (m_shape.ballX - x) * stops;
        y += (m_shape.ballY - y) * stops;
        wall = wall && stops < 0.5;
    }
    lamp.landX = qBound(0.0, x, 1.0);
    lamp.landY = qBound(0.0, y, 1.0);
    lamp.wall = wall;
}

bool TrackRoom::advance()
{
    const qint64 now = m_clock.elapsed();
    const double s = m_advanced < 0 ? 0.0 : qMin(0.25, (now - m_advanced) / 1000.0);
    m_advanced = now;
    const double bpm = m_manager.isNull() ? 120.0 : m_manager->property("engineTempo").toDouble();
    m_phase = std::fmod(m_phase + s * (bpm > 20.0 ? bpm : 120.0) / 60.0, 11520.0);
    bool on = false;
    for (TrackRoomLamp &lamp : m_lamps)
    {
        if (lamp.aimed == false || (lamp.panAt == lamp.panTo && lamp.tiltAt == lamp.tiltTo && lamp.zoomAt == lamp.zoomTo))
            continue;
        // a motor eases into its place: the last stretch a tenth of a second
        const double ease = 1.0 - std::exp(-s * 1000.0 / 70.0);
        const auto step = [&](double at, double to, double most, double least) {
            const double next = at + (to - at) * ease;
            const double by = qAbs(next - at) > most ? towards(at, to, most) : next;
            return qAbs(to - by) <= least ? to : by;
        };
        lamp.panAt = step(lamp.panAt, lamp.panTo, PanASecond * s, 8.0);
        lamp.tiltAt = step(lamp.tiltAt, lamp.tiltTo, TiltASecond * s, 8.0);
        lamp.zoomAt = step(lamp.zoomAt, lamp.zoomTo, ZoomASecond * s, 0.002);
        land(lamp);
        on = true;
    }
    return on;
}

float TrackRoom::ballLight(const QVector<TrackRoomLight> &lights, QRgb *colour) const
{
    float most = 0.0f;
    for (int i = 0; i < m_lamps.count() && i < lights.count(); i++)
    {
        const TrackRoomLamp &lamp = m_lamps.at(i);
        const float l = lights.at(i).level * lamp.ball * float(1.0 - 0.75 * qMin(1.0, lamp.zoomAt * 2.0));
        if (l > most)
        {
            most = l;
            if (colour != nullptr)
                *colour = lights.at(i).colour;
        }
    }
    return most;
}

void TrackRoom::slotSlow()
{
    if (m_watchers == 0 && m_clock.elapsed() - m_asked > 1500)
    {
        listen(false);
        return;
    }
    if (m_watchers == 0 || (m_levelsAt == m_number && m_levelsRest))
        return;                              // the phone draws its own list
    m_levelsRest = m_levelsAt == m_number;   // the brightest since the last time; nothing new after that: what stands now
    QVector<TrackRoomLight> lights;
    peak(m_levelsAt, lights);
    m_levelsAt = m_number;
    QVariantList out;
    out.reserve(lights.count());
    for (const TrackRoomLight &l : std::as_const(lights))
        out.append(QVariant(QVariantList() << trackRoomSeen(l.level) << QColor::fromRgb(l.colour).name()));
    if (out == m_levels)
        return;
    m_levels = out;
    emit levelsChanged();
}

/*********************************************************************
 * The phone
 *********************************************************************/

QString TrackRoom::remoteLine(const QString &what)
{
    m_asked = m_clock.elapsed();
    listen(true);
    if (m_lamps.isEmpty())
        return QString();
    if (what == QLatin1String("map"))
        return map();
    return light(what.toUInt());
}

QString TrackRoom::map() const
{
    static const char kinds[] = { 'w', 's', 'b', 'l', 'e', 'h' };
    const auto box = [](const double *b) { QJsonArray a; for (int i = 0; i < 4; i++) a.append(b[i]); return a; };
    QJsonObject o;
    o.insert(QStringLiteral("asp"), m_shape.aspect);
    o.insert(QStringLiteral("shelf"), box(m_shape.shelf));
    o.insert(QStringLiteral("dj"), box(m_shape.dj));
    QJsonArray pillars, lamps, inks;
    for (const std::array<double, 4> &p : m_shape.pillars)
        pillars.append(box(p.data()));
    o.insert(QStringLiteral("pil"), pillars);
    o.insert(QStringLiteral("ball"), QJsonArray() << m_shape.ballX << m_shape.ballY);
    for (const TrackRoomLamp &lamp : m_lamps)
        lamps.append(QJsonArray() << lamp.dmx << QString(QLatin1Char(kinds[lamp.kind])) << qRound(lamp.x * 1000) / 1000.0
                                  << qRound(lamp.y * 1000) / 1000.0 << (lamp.upright ? 1 : 0) << lamp.label << (lamp.there ? 1 : 0));
    o.insert(QStringLiteral("lamps"), lamps);
    for (int i = 0; i < s_inkCount; i++)
        inks.append(QColor::fromRgb(trackRoomInk(i)).name());
    o.insert(QStringLiteral("inks"), inks);
    return QStringLiteral("TRACKROOMMAP|") + QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString TrackRoom::light(quint32 since)
{
    // "TRACKROOM|<number>|<beats>|<lamp>;<lamp>;..." in the order of the map's lamps. A dark lamp is empty; a level is 0 .. 99, a
    // colour rrggbb, a place 0 .. 999. A head: level,colour,x,y,zoom[,on the ball 0 .. 99] - and dark ,,x,y,zoom : the light
    // comes up where it is. A bar: level,its eight eyes (a .. l a colour, - dark),reach 0 .. 99. The rest: level,colour
    advance();
    if (since > m_number || m_number - since > quint32(Kept))
        since = m_number > 0 ? m_number - 1 : 0;
    QVector<TrackRoomLight> lights;
    peak(since, lights);
    const qint64 ms = m_clock.elapsed();
    QString s;
    s.reserve(640);
    s += QStringLiteral("TRACKROOM|") + QString::number(m_number) + QLatin1Char('|') + QString::number(m_phase, 'f', 2) + QLatin1Char('|');
    for (int i = 0; i < m_lamps.count(); i++)
    {
        const TrackRoomLamp &lamp = m_lamps.at(i);
        const TrackRoomLight &light = lights.at(i);
        const int level = trackRoomStrobe(lamp.strobes, ms) ? qMin(99, int(std::ceil(light.level * 99.0f))) : 0;
        if (i > 0)
            s += QLatin1Char(';');
        const QString colour = QStringLiteral("%1").arg(light.colour & 0xFFFFFF, 6, 16, QLatin1Char('0'));
        if (lamp.kind == TrackRoomLamp::Wash)
        {
            if (level > 0)
                s += QString::number(level) + QLatin1Char(',') + colour;
            else
                s += QLatin1Char(',');
            s += QLatin1Char(',') + QString::number(qRound(lamp.landX * 999.0)) + QLatin1Char(',')
               + QString::number(qRound(lamp.landY * 999.0)) + QLatin1Char(',') + QString::number(qRound(lamp.zoomAt * 99.0));
            if (lamp.ball > 0.0f)
                s += QLatin1Char(',') + QString::number(qRound(lamp.ball * 99.0f));
        }
        else if (level > 0 && lamp.kind == TrackRoomLamp::Bar)
        {
            s += QString::number(level) + QLatin1Char(',');
            for (signed char e : light.eye)
                s += e < 0 ? QLatin1Char('-') : QLatin1Char(char('a' + e));
            s += QLatin1Char(',') + QString::number(qRound(lamp.reach * 99.0f));
        }
        else if (level > 0)
            s += QString::number(level) + QLatin1Char(',') + colour;
    }
    return s;
}

/*********************************************************************
 * The drawing: the mockup's room.js (r16/src), in triangles
 *********************************************************************/

TrackRoomPainter::Ink TrackRoomPainter::solid(QRgb c)
{
    return Ink{ uchar(qRed(c)), uchar(qGreen(c)), uchar(qBlue(c)), 255 };
}

TrackRoomPainter::Ink TrackRoomPainter::ray(QRgb c, double alpha)
{
    // the canvas' "lighter": the colour is added to what is there. The scene graph lays (r, g, b, a) over what is there as
    // r + there x (1 - a): with a = 0 that is the same sum
    const double a = qBound(0.0, alpha, 1.0);
    return Ink{ uchar(qRound(qRed(c) * a)), uchar(qRound(qGreen(c) * a)), uchar(qRound(qBlue(c) * a)), 0 };
}

void TrackRoomPainter::shape(const QPointF *line, int count, const Ink &ink)
{
    if (count < 3)
        return;
    double area = 0.0;
    for (int i = 0; i < count; i++)
    {
        const QPointF &p = line[i], &q = line[(i + 1) % count];
        area += p.x() * q.y() - q.x() * p.y();
    }
    const double side = area > 0.0 ? 1.0 : -1.0;
    const quint32 first = quint32(points.count());
    const double half = 0.5 * m_px;
    QPointF before = line[0] - line[count - 1];
    for (int back = count - 1; back > 0 && before.x() * before.x() + before.y() * before.y() < 1e-12; back--)
        before = line[0] - line[back - 1];
    double bl = std::hypot(before.x(), before.y());
    double nx = bl > 0.0 ? side * before.y() / bl : 0.0, ny = bl > 0.0 ? -side * before.x() / bl : 0.0;
    for (int i = 0; i < count; i++)
    {
        const QPointF &p = line[i];
        const QPointF d = line[(i + 1) % count] - p;
        const double l = std::hypot(d.x(), d.y());
        const double mx = l > 1e-6 ? side * d.y() / l : nx, my = l > 1e-6 ? -side * d.x() / l : ny;
        // the corner's own way out: half a pixel along both its sides
        double ox = nx + mx, oy = ny + my;
        const double q = ox * ox + oy * oy;
        const double by = q > 0.2 ? 2.0 * half / q : half;
        ox *= by;
        oy *= by;
        points.append(Point{ float(p.x() - ox), float(p.y() - oy), ink.r, ink.g, ink.b, ink.a });
        points.append(Point{ float(p.x() + ox), float(p.y() + oy), 0, 0, 0, 0 });
        nx = mx;
        ny = my;
    }
    for (int i = 2; i < count; i++)
        corners << first << first + quint32(2 * (i - 1)) << first + quint32(2 * i);
    for (int i = 0; i < count; i++)
    {
        const quint32 a = first + quint32(2 * i), b = first + quint32(2 * ((i + 1) % count));
        corners << a << a + 1 << b + 1 << a << b + 1 << b;
    }
}

void TrackRoomPainter::box(double x, double y, double w, double h, const Ink &ink)
{
    const QPointF line[4] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } };
    shape(line, 4, ink);
}

void TrackRoomPainter::round(double x, double y, double w, double h, double r, const Ink &ink)
{
    r = qMin(r, qMin(w, h) / 2.0);
    if (r < 0.75 * m_px)
        return box(x, y, w, h, ink);
    const int steps = r > 12.0 ? 8 : 5;
    QVarLengthArray<QPointF, 40> line;
    const double cx[4] = { x + w - r, x + r, x + r, x + w - r }, cy[4] = { y + h - r, y + h - r, y + r, y + r };
    for (int k = 0; k < 4; k++)
        for (int i = 0; i <= steps; i++)
        {
            const double a = (k + double(i) / steps) * Pi / 2.0;
            line.append(QPointF(cx[k] + r * std::cos(a), cy[k] + r * std::sin(a)));
        }
    shape(line.constData(), int(line.size()), ink);
}

void TrackRoomPainter::disc(double x, double y, double rx, double ry, double turn, const Ink &ink, int sides)
{
    static const QVector<QPointF> circle = []() {
        QVector<QPointF> c;
        for (int i = 0; i < 96; i++)
            c.append(QPointF(std::cos(i * Pi / 48.0), std::sin(i * Pi / 48.0)));
        return c;
    }();
    const double c = std::cos(turn), s = std::sin(turn);
    const int step = 96 / sides;
    QVarLengthArray<QPointF, 96> line;
    for (int i = 0; i < 96; i += step)
    {
        const double u = circle.at(i).x() * rx, v = circle.at(i).y() * ry;
        line.append(QPointF(x + u * c - v * s, y + u * s + v * c));
    }
    shape(line.constData(), int(line.size()), ink);
}

void TrackRoomPainter::ring(double x, double y, double r, double wide, const Ink &ink)
{
    const int sides = 32;
    const double half = 0.5 * m_px, radii[4] = { r - wide / 2.0 - half, r - wide / 2.0 + half, r + wide / 2.0 - half, r + wide / 2.0 + half };
    const quint32 first = quint32(points.count());
    for (int i = 0; i < sides; i++)
    {
        const double c = std::cos(i * 2.0 * Pi / sides), s = std::sin(i * 2.0 * Pi / sides);
        for (int k = 0; k < 4; k++)
        {
            const bool in = k == 1 || k == 2;
            points.append(Point{ float(x + radii[k] * c), float(y + radii[k] * s), in ? ink.r : uchar(0), in ? ink.g : uchar(0),
                                 in ? ink.b : uchar(0), in ? ink.a : uchar(0) });
        }
    }
    for (int i = 0; i < sides; i++)
        for (int k = 0; k < 3; k++)
        {
            const quint32 a = first + quint32(4 * i + k), b = first + quint32(4 * ((i + 1) % sides) + k);
            corners << a << a + 1 << b + 1 << a << b + 1 << b;
        }
}

void TrackRoomPainter::line(double x0, double y0, double x1, double y1, double wide, const Ink &ink)
{
    const double dx = x1 - x0, dy = y1 - y0, l = std::hypot(dx, dy);
    if (l <= 0.0)
        return;
    const double nx = -dy / l * wide / 2.0, ny = dx / l * wide / 2.0;
    const QPointF line[4] = { { x0 + nx, y0 + ny }, { x1 + nx, y1 + ny }, { x1 - nx, y1 - ny }, { x0 - nx, y0 - ny } };
    shape(line, 4, ink);
}

namespace
{
QRgb mixed(QRgb a, QRgb b, double t)
{
    const auto m = [t](int x, int y) { return qRound(x + (y - x) * t); };
    return qRgb(m(qRed(a), qRed(b)), m(qGreen(a), qGreen(b)), m(qBlue(a), qBlue(b)));
}

/* the lamp itself: grey while it is dark, its own colour and paler the more it gives */
QRgb body(float level, QRgb colour)
{
    const QRgb off = qRgb(0x3B, 0x3D, 0x47);
    return level < 0.02f ? off : mixed(off, mixed(colour, qRgb(255, 255, 255), 0.45), qBound(0.0, 0.35 + level * 0.65, 1.0));
}

struct Dot { double turn, away, size; };
const QVector<Dot> &dots()
{
    static const QVector<Dot> all = []() {
        QVector<Dot> d;
        qint64 z = 7;
        const auto rnd = [&z]() { z = (z * 16807) % 2147483647; return double(z) / 2147483647.0; };
        for (int i = 0; i < 210; i++)
        {
            Dot q;
            q.turn = rnd() * Pi * 2.0;
            q.away = 0.06 + std::pow(rnd(), 0.7) * 0.98;
            q.size = 0.6 + rnd() * 0.8;
            d.append(q);
        }
        return d;
    }();
    return all;
}
}

void TrackRoomPainter::paint(const QVector<TrackRoomLamp> &lamps, const TrackRoomShape &walls, const TrackRoomPicture &now)
{
    points.resize(0);                        // the memory stays
    corners.resize(0);
    const double W = now.width, H = now.height, k = H / 900.0;
    if (W < 8.0 || H < 8.0)
        return;
    m_px = 1.0 / qMax(0.5, now.ratio);
    const auto PX = [W](double x) { return x * W; };
    const auto PY = [H](double y) { return (1.0 - y) * H; };
    QVarLengthArray<TrackRoomLight, 32> seen;
    for (int i = 0; i < lamps.count(); i++)
    {
        seen.append(i < now.lights.count() ? now.lights.at(i) : TrackRoomLight());
        if (now.wire)
            seen.last().level = float(trackRoomSeen(seen.last().level));
    }
    const double sparkle = now.wire ? trackRoomSeen(now.dots) : double(now.dots);
    const auto lit = [&seen](int i) -> const TrackRoomLight & { return seen[i]; };
    // TRACK_APP_CONTROL2_R713: a finger is on the drawing: the lamps are only just there, and the light stands back behind what he does
    if (now.quiet)
        for (TrackRoomLight &l : seen)
            l.level *= 0.7f;
    const auto lamp = [&now](QRgb c) {
        const Ink i = solid(c);
        return now.quiet ? Ink{ uchar(i.r * 0.3), uchar(i.g * 0.3), uchar(i.b * 0.3), uchar(77) } : i;
    };
    const double barH = 0.085 * H;
    // TRACK_APP_BARENDS_R722: a wall bar's first eye hangs towards the DJ, the two on the wine shelf hang turned
    const auto off = [](const TrackRoomLamp &l, int e) { return l.x < 0.5 ? 3.5 - e : e - 3.5; };
    const auto eyeY = [&](const TrackRoomLamp &l, int e) { return PY(l.y + off(l, e) / 8.0 * 0.085); };

    // the floor, the wine shelf, the pillars
    box(-m_px, -m_px, W + 2 * m_px, H + 2 * m_px, solid(qRgb(0x0D, 0x0E, 0x12)));
    box(PX(walls.shelf[0]), PY(walls.shelf[3]), (walls.shelf[1] - walls.shelf[0]) * W, (walls.shelf[3] - walls.shelf[2]) * H,
        solid(qRgb(0x1B, 0x1D, 0x23)));
    for (const std::array<double, 4> &p : walls.pillars)
        box(PX(p[0]), PY(p[3]), (p[1] - p[0]) * W, (p[3] - p[2]) * H, solid(qRgb(0x05, 0x05, 0x07)));

    // the moving heads: a beam to where they look, and the pool of light there
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        const TrackRoomLight &v = lit(i);
        if (l.kind != TrackRoomLamp::Wash || v.level < 0.012f)
            continue;
        const double x0 = PX(l.x), y0 = PY(l.y), x1 = PX(l.landX), y1 = PY(l.landY), dx = x1 - x0, dy = y1 - y0;
        const double len = std::hypot(dx, dy) > 0.0 ? std::hypot(dx, dy) : 1.0;
        // TRACK_APP_CONTROL2_R713: with a finger or a line of his on the drawing the pools are as big as on the floor, and grow with the way there
        const double way = trackAimKnows(l.dmx) ? trackAimAway(l.dmx, l.landX, l.landY) : std::hypot(l.landX - l.x, (l.landY - l.y) / walls.aspect);
        const double own = trackRoomPool(l.zoomAt) * k, real = qMin(110.0 * k, trackBeamWidth(way, trackAimHigh(l.dmx), l.zoomAt * 255.0) / TRACK_BEAM_ROOM * W / 2.0);
        const double r = own + (real - own) * now.real, r0 = qMin(7.0 * k, r);
        const Ink ink = ray(v.colour, v.level * trackRoomDense(l.zoomAt));
        if (len <= r - r0 + 0.01)            // it looks down: the pool lies round the lamp
        {
            disc(x1, y1, r, r, 0.0, ink, 48);
            continue;
        }
        // round the pool as far as the beam's two sides touch it, and round the lamp
        QVarLengthArray<QPointF, 64> line;
        const double th = std::atan2(dy, dx), open = Pi / 2.0 + std::asin(qBound(-1.0, (r - r0) / len, 1.0));
        const int steps = r > 24.0 ? 36 : 16;
        for (int s = 0; s <= steps; s++)
        {
            const double a = th + open - 2.0 * open * s / steps;
            line.append(QPointF(x1 + r * std::cos(a), y1 + r * std::sin(a)));
        }
        const double rest = Pi - open;
        for (int s = 0; s <= 4; s++)
        {
            const double a = th - open - 2.0 * rest * s / 4.0;
            line.append(QPointF(x0 + r0 * std::cos(a), y0 + r0 * std::sin(a)));
        }
        shape(line.constData(), int(line.size()), ink);
    }
    // the strobe lamps: a flat square of light round the lamp
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        const TrackRoomLight &v = lit(i);
        if (l.kind != TrackRoomLamp::Strobe || v.level < 0.012f)
            continue;
        const double w = (l.upright ? 108.0 : 168.0) * k, h = (l.upright ? 168.0 : 108.0) * k;
        round(PX(l.x) - w / 2.0, PY(l.y) - h / 2.0, w, h, 28.0 * k, ray(v.colour, v.level * 0.7));
    }
    // the laser bars: eight eyes, a beam each. The wall's shoot left, the two on the shelf at the right wall
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        const TrackRoomLight &v = lit(i);
        if (l.kind != TrackRoomLamp::Bar || v.level < 0.012f)
            continue;
        const bool shelf = l.x < 0.5, beside = l.y > walls.shelf[2] && l.y < walls.shelf[3]
                                                 && l.height > -0.03f;       // (TRACK_APP_SHELF_R733: over 3 degrees down it goes under the shelf)
        const double x0 = PX(l.x), wall = PX(shelf ? 0.97 : (beside ? walls.shelf[1] : 0.005));
        const double x1 = l.reach >= 1.0f ? wall : x0 + (wall > x0 ? 1.0 : -1.0) * qMin(qAbs(wall - x0), double(l.reach) * W);
        const double part = qAbs(wall - x0) > 0.0 ? qAbs(x1 - x0) / qAbs(wall - x0) : 1.0;
        const double wide = qMax(1.3, 2.6 * k);
        for (int e = 0; e < 8; e++)
        {
            if (v.eye[e] < 0)
                continue;
            const double y = eyeY(l, e), y1 = y - off(l, e) * 3.4 * k * part;
            const Ink ink = ray(trackRoomInk(v.eye[e]), v.level * 0.95);
            line(x0, y, x1, y1, wide, ink);
            if (part < 0.985)                // on the floor: where it ends there is a spot
                disc(x1, y1, wide * 1.3, wide * 1.3, 0.0, ink, 12);
        }
    }
    // the animation lasers in their corners: an open fan that turns
    int fan = 0;
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        if (l.kind != TrackRoomLamp::Laser)
            continue;
        const TrackRoomLight &v = lit(i);
        const int which = fan++;
        if (v.level < 0.02f)
            continue;
        const double mid = l.x > 0.5 ? Pi * 1.25 : Pi * 0.27, open = 0.30 + 0.16 * std::sin(now.phase * Pi / 8.0);
        const Ink ink = ray(v.colour, v.level * 0.85);
        for (int e = 0; e < 9; e++)
        {
            const double a = mid + (e - 4) / 4.0 * open + 0.12 * std::sin(now.phase * Pi / 4.0 + which);
            line(PX(l.x), PY(l.y), PX(l.x) + std::cos(a) * H * 1.3, PY(l.y) - std::sin(a) * H * 1.3, qMax(1.2, 2.2 * k), ink);
        }
    }
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        const TrackRoomLight &v = lit(i);
        if (l.kind == TrackRoomLamp::Eyes && v.level >= 0.012f)
            disc(PX(l.x), PY(l.y) - 10.0 * k, 30.0 * k, 30.0 * k, 0.0, ray(v.colour, v.level * 0.6), 32);
    }
    // the ball's dots, over floor and walls
    const bool ball = walls.ballX >= 0.0, shines = ball && sparkle > 0.012;
    if (shines)
    {
        const Ink own = ray(now.dotsColour, sparkle * 0.85), white = ray(qRgb(255, 255, 255), sparkle * 0.85);
        const QVector<Dot> &all = dots();
        for (int i = 0; i < all.count(); i++)
        {
            const Dot &d = all.at(i);
            const double a = d.turn + now.phase * Pi / 20.0;
            const double x = PX(walls.ballX + std::cos(a) * d.away / walls.aspect * 0.8), y = PY(walls.ballY + std::sin(a) * d.away);
            if (x < -9.0 * k || x > W + 9.0 * k || y < -9.0 * k || y > H + 9.0 * k)
                continue;
            disc(x, y, 6.5 * k * d.size, 4.6 * k * d.size, -a, i % 3 ? own : white, 12);
        }
    }

    // the lamps themselves, on top
    for (int i = 0; i < lamps.count(); i++)
    {
        const TrackRoomLamp &l = lamps.at(i);
        const TrackRoomLight &v = lit(i);
        const Ink ink = lamp(body(v.level, v.colour));
        switch (l.kind)
        {
        case TrackRoomLamp::Strobe:
        {
            const double w = (l.upright ? 20.0 : 46.0) * k, h = (l.upright ? 46.0 : 20.0) * k;
            round(PX(l.x) - w / 2.0, PY(l.y) - h / 2.0, w, h, 4.0 * k, ink);
            break;
        }
        case TrackRoomLamp::Wash: disc(PX(l.x), PY(l.y), 13.0 * k, 13.0 * k, 0.0, ink, 32); break;
        case TrackRoomLamp::Bar:
        {
            const double w = 13.0 * k, x = PX(l.x) - w / 2.0;
            round(x, PY(l.y) - barH / 2.0, w, barH, 3.0, lamp(qRgb(0x24, 0x26, 0x2E)));
            const double in = qMin(2.0, w * 0.18);
            for (int e = 0; e < 8; e++)
                box(x + in, eyeY(l, e) - barH / 8.0 * 0.36, w - 2.0 * in, barH / 8.0 * 0.72,
                    lamp(v.eye[e] < 0 ? body(0.0f, v.colour) : body(v.level, trackRoomInk(v.eye[e]))));
            break;
        }
        case TrackRoomLamp::Laser:
        {
            const double x = qBound(9.0 * k, PX(l.x), W - 9.0 * k), y = qBound(9.0 * k, PY(l.y), H - 9.0 * k), r = 12.73 * k;
            const QPointF line[4] = { { x, y - r }, { x + r, y }, { x, y + r }, { x - r, y } };
            shape(line, 4, ink);
            break;
        }
        case TrackRoomLamp::Eyes: disc(PX(l.x), PY(l.y), 7.0 * k, 7.0 * k, 0.0, ink, 24); break;
        case TrackRoomLamp::Haze: round(PX(l.x) - 6.0 * k, PY(l.y) - 6.0 * k, 12.0 * k, 12.0 * k, 3.0 * k, lamp(qRgb(0x2A, 0x2C, 0x35))); break;
        case TrackRoomLamp::KindCount: break;
        }
    }
    if (ball)
    {
        if (shines)
            disc(PX(walls.ballX), PY(walls.ballY), 10.0 * k, 10.0 * k, 0.0,
                 solid(mixed(qRgb(0x7A, 0x7A, 0x86), qRgb(255, 255, 255), qMin(1.0, sparkle * 2.0))), 32);
        ring(PX(walls.ballX), PY(walls.ballY), 10.0 * k, 2.0, lamp(shines ? qRgb(255, 255, 255) : qRgb(0x7A, 0x7A, 0x86)));
    }
    // the booth
    const double q = 0.030 * H;
    round(PX(walls.dj[0]), H - q, (walls.dj[1] - walls.dj[0]) * W, q + 20.0, q * 0.6, solid(qRgb(0x3A, 0x2F, 0x16)));
}

/*********************************************************************
 * The room on the desk
 *********************************************************************/

TrackRoomView::TrackRoomView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setClip(true);                           // a pool on a wall ends at the wall
    m_tick.setInterval(16);
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, &TrackRoomView::slotTick);
}

TrackRoomView::~TrackRoomView()
{
    if (m_looking && m_room.isNull() == false)
        m_room->watch(false);
}

void TrackRoomView::setRoom(QObject *room)
{
    TrackRoom *r = qobject_cast<TrackRoom *>(room);
    if (r == m_room)
        return;
    if (m_looking)
    {
        if (m_room.isNull() == false)
            m_room->watch(false);
        m_looking = false;
    }
    m_room = r;
    emit roomChanged();
    look();
}

void TrackRoomView::setQuiet(bool quiet)
{
    if (quiet == m_now.quiet)
        return;
    m_now.quiet = quiet;
    emit quietChanged();
    update();
}

void TrackRoomView::setReal(bool real)
{
    if (real == m_real)
        return;
    m_real = real;                           // (slotTick() goes there within a third of a second)
    emit realChanged();
}

void TrackRoomView::setEvery(int every)
{
    if (every == m_every || every < 1)
        return;
    m_every = every;
    m_late = 0.0;
    m_tick.setInterval(m_every);
    emit everyChanged();
}

void TrackRoomView::look()
{
    const bool on = m_room.isNull() == false && isVisible() && window() != nullptr;
    if (on == m_looking)
        return;
    m_looking = on;
    if (m_room.isNull() == false)
        m_room->watch(on);
    if (on)
    {
        m_seen = 0;
        m_now.lights.clear();
        m_clock.start();
        m_tick.start();
        slotTick();
        update();
    }
    else
        m_tick.stop();
}

void TrackRoomView::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged || change == ItemSceneChange)
        look();
}

void TrackRoomView::geometryChange(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChange(now, before);
    update();
}

void TrackRoomView::slotTick()
{
    if (m_room.isNull() || m_looking == false)
        return;
    const double gone = double(m_clock.restart()), ms = qMin(250.0, gone);
    if (m_every > 16)                        // TRACK_APP_CONTROL2_R713: the finger and the beat come first
    {
        m_late += (qBound(0.0, gone - m_tick.interval(), 200.0) - m_late) * 0.12;
        const bool rare = m_tick.interval() > m_every;
        if (rare ? m_late < 6.0 : m_late > 22.0)
        {
            m_tick.setInterval(rare ? m_every : 3 * m_every);
            m_late = rare ? 0.0 : 14.0;
        }
    }
    bool other = m_room->advance();
    const float goal = m_real ? 1.0f : 0.0f;
    if (m_now.real != goal)
    {
        m_now.real += (goal - m_now.real) * float(1.0 - std::exp(-ms / 80.0));
        if (qAbs(goal - m_now.real) < 0.01f)
            m_now.real = goal;
        other = true;
    }
    QVector<TrackRoomLight> lights;
    m_room->peak(m_seen, lights);
    m_seen = m_room->number();
    if (m_now.lights.count() != lights.count())
    {
        m_now.lights = QVector<TrackRoomLight>(lights.count());
        other = true;
    }
    const QVector<TrackRoomLamp> &lamps = m_room->all();
    const qint64 at = qint64(QDeadlineTimer::current(Qt::PreciseTimer).deadline());
    bool turns = false;
    for (int i = 0; i < lights.count(); i++)
    {
        if (trackRoomStrobe(lamps.at(i).strobes, at) == false)
            lights[i].level = 0.0f;
        other = trackRoomFade(m_now.lights[i], lights.at(i), ms, trackRoomGlow(lamps.at(i).kind)) || other;
        turns = turns || (lamps.at(i).kind == TrackRoomLamp::Laser && m_now.lights.at(i).level >= 0.02f);
    }
    QRgb colour = m_now.dotsColour;
    m_now.dots = m_room->ballLight(m_now.lights, &colour);
    m_now.dotsColour = colour;
    if (other || turns || m_now.dots > 0.012f)                       // the fans and the dots turn while they are lit
        update();
}

QSGNode *trackRoomNode(QSGNode *old, const TrackRoomPainter &painter)
{
    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(old);
    const int points = int(painter.points.count()), corners = int(painter.corners.count());
    if (node == nullptr)
    {
        node = new QSGGeometryNode;
        QSGGeometry *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), points, corners, QSGGeometry::UnsignedIntType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        geometry->setVertexDataPattern(QSGGeometry::StreamPattern);
        geometry->setIndexDataPattern(QSGGeometry::StreamPattern);
        node->setGeometry(geometry);
        QSGVertexColorMaterial *material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending, true);
        node->setMaterial(material);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }
    else
        node->geometry()->allocate(points, corners);
    static_assert(sizeof(TrackRoomPainter::Point) == sizeof(QSGGeometry::ColoredPoint2D), "a corner is a place and four bytes of colour");
    memcpy(node->geometry()->vertexData(), painter.points.constData(), size_t(points) * sizeof(TrackRoomPainter::Point));
    memcpy(node->geometry()->indexDataAsUInt(), painter.corners.constData(), size_t(corners) * sizeof(quint32));
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}

QSGNode *TrackRoomView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(old);
    if (m_room.isNull() || width() < 8.0 || height() < 8.0 || window() == nullptr)
    {
        delete node;
        return nullptr;
    }
    QElapsedTimer took;
    took.start();
    m_now.width = width();
    m_now.height = height();
    m_now.ratio = window()->effectiveDevicePixelRatio();
    m_now.phase = m_room->phase();
    m_painter.paint(m_room->all(), m_room->walls(), m_now);

    node = static_cast<QSGGeometryNode *>(trackRoomNode(node, m_painter));
    m_pictures++;
    m_us = double(took.nsecsElapsed()) / 1000.0;
    return node;
}
