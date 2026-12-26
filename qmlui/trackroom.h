/*
  Q Light Controller Plus
  trackroom.h

  TRACK_APP_ROOMLIGHT_R710: the room as Tobias approved it in the mockup of 25-12 (beams, cones, pools of light, the
  ball's dots), lit by what QLC+ sends on DMX now.

   - TrackRoom reads the light: which lamps there are and where they hang comes from the engine (roomMap(), roomShape()),
     what they give from the frames QLC+ sends (InputOutputMap::universeWritten: the very bytes on the wire, BLACKOUT
     and MASTER with them). It listens only while somebody looks: the desk's ROOM page, or a phone that shows ROOM.
   - TrackRoomView draws it on the desk: one list of triangles for the scene graph, no Canvas, no shader. Nothing is
     drawn, read or timed while the page is closed.
   - remoteMap() / remoteLight(): the same light for the phone, some 200 bytes a time, only when the phone asks.

  Only reads: nothing here changes what the engine sends.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKROOM_H
#define TRACKROOM_H

#include <QByteArray>
#include <QColor>
#include <QElapsedTimer>
#include <QList>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <QTimer>
#include <QVariant>
#include <QVector>

#include <array>

class Doc;
class Fixture;
class TrackEngine;
class TrackManager;

/** What one lamp gives in one frame */
struct TrackRoomLight
{
    float level = 0.0f;                      // 0 dark .. 1 full
    QRgb colour = qRgb(0xE8, 0xE8, 0xE8);
    signed char eye[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };   // a laser bar's eyes: a colour of trackRoomInk(), -1 dark
};

/** One lamp: where it hangs, where its channels are, where it looks */
struct TrackRoomLamp
{
    enum Kind { Wash = 0, Strobe, Bar, Laser, Eyes, Haze, KindCount };

    int dmx = 0;                             // its address, 1 .. 512
    Kind kind = Haze;
    QString label;                           // "BAR 3", "AL1", ""
    bool there = false;                      // the show has it
    qreal x = 0.0, y = 0.0;                  // 0 left .. 1 right seen from the DJ, 0 the DJ .. 1 the back wall
    bool upright = false;                    // a strobe lamp that hangs along the room

    // its channels, counted from its first (-1: it has none)
    int dim = -1, red = -1, green = -1, blue = -1, white = -1, hue = -1, zoom = -1;
    int pan = -1, panFine = -1, tilt = -1, tiltFine = -1;
    int shutter[3] = { -1, -1, -1 };
    int eyes[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };

    // now
    TrackRoomLight light;
    signed char had[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };         // a laser bar's eyes: the colours they last had
    int strobes = 0;                         // its own strobe: 0 open, else 1 slow .. 255 fast
    bool aimed = false;                      // a head: the wire has said where it looks
    double panTo = 0.0, tiltTo = 0.0, zoomTo = 0.0;      // where it is sent (0 .. 65535, zoom 0 .. 1)
    double panAt = 0.0, tiltAt = 0.0, zoomAt = 0.0;      // where it has come to
    double landX = 0.0, landY = 0.0;         // where its light lands, as x and y
    bool wall = false;                       // ... on a wall
    float ball = 0.0f;                       // how much of its light goes to the mirror ball
    float reach = 1.0f;                      // a laser bar: how far its beams go before the floor (1: to the wall)
    float height = 0.0f;                     // ... and how its mirrors stand, -1 floor .. 0 level .. 1 up
};

/** The room's walls and things, from roomShape() */
struct TrackRoomShape
{
    qreal aspect = 560.0 / 896.0;            // width / depth
    double shelf[4] = { 0, 0, 0, 0 };        // x0, x1, y0, y1
    QVector<std::array<double, 4>> pillars;
    double dj[4] = { 0.236, 0.771, 0.0, 0.067 };
    double ballX = -1.0, ballY = -1.0;       // no ball: -1
};

/** the page's own colours, as the mockup has them (0 .. 11) */
QRgb trackRoomInk(int ink);
int trackRoomInkOf(const QString &name);
/** any red / green / blue of a lamp in the page's colours: pure red is the page's red, half way to green its orange */
QRgb trackRoomColour(double red, double green, double blue);

class TrackRoom : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackRoom)

    /** [{dmx, k, name, on, x, y, r}], sorted by address: the page's list and its labels; k as in roomMap() */
    Q_PROPERTY(QVariantList lamps READ lamps NOTIFY lampsChanged)
    /** as roomShape(), with ball: [x, y] */
    Q_PROPERTY(QVariantMap shape READ shape NOTIFY lampsChanged)
    /** SETUP > ROOM > AIM (TrackRoomAim) */
    Q_PROPERTY(QObject *aim READ aim CONSTANT)
    /** the bars of the list, in the order of lamps: [how bright 0 .. 1, "#rrggbb"] each, at most 12 a second, only while watched */
    Q_PROPERTY(QVariantList levels READ levels NOTIFY levelsChanged)

public:
    TrackRoom(Doc *doc, TrackManager *manager, QObject *parent = nullptr);
    ~TrackRoom() override;

    QVariantList lamps() const;
    QVariantMap shape() const;
    QVariantList levels() const { return m_levels; }
    QObject *aim() const { return m_aim; }

    const QVector<TrackRoomLamp> &all() const { return m_lamps; }
    const TrackRoomShape &walls() const { return m_shape; }

    /** the desk's page is open (true) or closed; counted */
    void watch(bool on);
    bool watched() const { return m_connected; }

    /** the lamps' motors and the room's own clock, up to now; true while something still travels */
    bool advance();
    /** the clock the laser fans and the ball's dots turn on, in beats */
    double phase() const { return m_phase; }
    /** how much light is on the ball, and its colour (from the levels of `lights`, as peak() gives them) */
    float ballLight(const QVector<TrackRoomLight> &lights, QRgb *colour) const;

    /** the newest frame's number */
    quint32 number() const { return m_number; }
    /** each lamp's brightest since frame `since`: a flash of one frame is never lost between two pictures */
    void peak(quint32 since, QVector<TrackRoomLight> &out) const;

    /** for the phone: "TRACKROOMMAP|{...}" and "TRACKROOM|..." ("" while there is no room) */
    Q_INVOKABLE QString remoteLine(const QString &what);

    /** what the wire says, straight in: frame()'s way, and the tests' */
    void take(const uchar *dmx, int count);
    /** the aim has been corrected: where every head's light lands, once more */
    void relook();
    /** for the tests: these lamps instead of the show's */
    void setLamps(const QVector<TrackRoomLamp> &lamps, const TrackRoomShape &shape);

signals:
    void lampsChanged();
    void levelsChanged();
    void numberChanged();

private slots:
    void slotFrame(quint32 universe, const QByteArray &data);
    void slotStale();
    void slotSlow();

private:
    void listen(bool on);
    void build();
    void readNow();
    void frame(const QByteArray &data, bool dark);
    static void channelsOf(Fixture *fixture, TrackRoomLamp &lamp);
    void land(TrackRoomLamp &lamp);
    QString map() const;
    QString light(quint32 since);

    QPointer<Doc> m_doc;
    QPointer<TrackManager> m_manager;
    QVector<TrackRoomLamp> m_lamps;
    TrackRoomShape m_shape;

    int m_watchers = 0;
    bool m_connected = false;
    bool m_stale = true;                     // the show has changed: the lamps are looked up again
    QTimer m_slow;                           // 12 a second while anybody looks: the list, the phone that went away
    QElapsedTimer m_clock;                   // since the start
    qint64 m_asked = -100000;                // when a phone last asked
    qint64 m_advanced = -1;
    double m_phase = 0.0;

    static constexpr int Kept = 24;          // frames kept for peak(): half a second at QLC+'s 50 a second
    struct Shot { quint32 number = 0; QVector<TrackRoomLight> lights; };
    QVector<Shot> m_shots;                   // a ring, m_number % Kept
    quint32 m_number = 0;

    QObject *m_aim = nullptr;
    QVariantList m_levels;
    quint32 m_levelsAt = 0;
    bool m_levelsRest = false;
};

/** the light as one picture has it: everything the painter needs */
struct TrackRoomPicture
{
    double width = 0.0, height = 0.0, ratio = 1.0;
    double phase = 0.0;
    bool wire = true;                        // the levels are the wire's (false: as they are to be seen already)
    bool quiet = false;                      // TRACK_APP_CONTROL2_R713: a finger is on it: the lamps step back, the light a little
    float real = 0.0f;                       // ... and the heads' pools go from the drawing's own size (0) to the size they have on the floor (1)
    float dots = 0.0f;                       // the ball's dots, 0 .. 1
    QRgb dotsColour = qRgb(0xE8, 0xE8, 0xE8);
    QVector<TrackRoomLight> lights;          // as the lamps
};

/** triangles for the scene graph (QSGGeometry's ColoredPoint2D: colour times alpha; alpha 0 = the light adds up) */
class TrackRoomPainter
{
public:
    struct Point { float x, y; uchar r, g, b, a; };
    QVector<Point> points;
    QVector<quint32> corners;

    void paint(const QVector<TrackRoomLamp> &lamps, const TrackRoomShape &shape, const TrackRoomPicture &now);

private:
    friend class TrackRoomMarks;             // TRACK_APP_CONTROL2_R713: what his fingers leave on it is drawn the same way
    friend class TrackRoomHands;             // TRACK_APP_HANDS_R714: ... and page 3's
    struct Ink { uchar r, g, b, a; };
    static Ink solid(QRgb c);
    static Ink ray(QRgb c, double alpha);    // light on light
    /** a closed outline that bulges nowhere inwards; its edge fades over one screen pixel */
    void shape(const QPointF *line, int count, const Ink &ink);
    void box(double x, double y, double w, double h, const Ink &ink);
    void round(double x, double y, double w, double h, double r, const Ink &ink);
    void disc(double x, double y, double rx, double ry, double turn, const Ink &ink, int sides);
    void ring(double x, double y, double r, double wide, const Ink &ink);
    void line(double x0, double y0, double x1, double y1, double wide, const Ink &ink);

    double m_px = 1.0;                       // one screen pixel in item pixels
};

/** the painter's triangles as one node of the scene graph (old: the one before, or none) */
QSGNode *trackRoomNode(QSGNode *old, const TrackRoomPainter &painter);

/** The room on the desk. room: trackRoom. Draws itself while it is visible, and only when something has changed */
class TrackRoomView : public QQuickItem
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackRoomView)
    Q_PROPERTY(QObject *room READ room WRITE setRoom NOTIFY roomChanged)
    /** TRACK_APP_CONTROL2_R713, the room on CONTROL's surfaces. quiet: a finger is on it. every: the ms between two pictures (16 = as fast as
     *  the screen). Over 16 it also gives way: while the page has no time (its ticks come late, again and again) there are three times
     *  fewer pictures - the finger and the beat go first. pace: the ms between two pictures now. real: the heads' pools as big as they are on
     *  the floor (trackbeam.h), so that the light and the ring round his finger are one size */
    Q_PROPERTY(bool quiet READ quiet WRITE setQuiet NOTIFY quietChanged)
    Q_PROPERTY(bool real READ real WRITE setReal NOTIFY realChanged)
    Q_PROPERTY(int every READ every WRITE setEvery NOTIFY everyChanged)
    Q_PROPERTY(int pace READ pace)

public:
    explicit TrackRoomView(QQuickItem *parent = nullptr);
    ~TrackRoomView() override;

    QObject *room() const { return m_room; }
    void setRoom(QObject *room);
    bool quiet() const { return m_now.quiet; }
    void setQuiet(bool quiet);
    bool real() const { return m_real; }
    void setReal(bool real);
    int every() const { return m_every; }
    void setEvery(int every);
    int pace() const { return m_tick.interval(); }

    /** for the tests: pictures made, and the microseconds the last one took (its triangles, in the page's thread) */
    Q_PROPERTY(int pictures READ pictures)
    Q_PROPERTY(qreal pictureUs READ pictureUs)
    int pictures() const { return m_pictures; }
    qreal pictureUs() const { return m_us; }
    const TrackRoomPicture &now() const { return m_now; }

signals:
    void roomChanged();
    void quietChanged();
    void realChanged();
    void everyChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void geometryChange(const QRectF &now, const QRectF &before) override;

private slots:
    void slotTick();

private:
    void look();                             // seen or not: the timer and the room's ear

    QPointer<TrackRoom> m_room;
    bool m_looking = false;
    bool m_real = false;
    int m_every = 16;
    double m_late = 0.0;                     // how much too late the ticks come, on average (ms)
    QTimer m_tick;
    QElapsedTimer m_clock;
    quint32 m_seen = 0;
    TrackRoomPicture m_now;
    TrackRoomPainter m_painter;
    int m_pictures = 0;
    qreal m_us = 0.0;
};

/** a head's pool of light and its thickness, by its zoom (0 sharp .. 1 wide): radius in the mockup's own measure (the room is 900 high) */
double trackRoomPool(double zoom);
/** how bright the eye sees a level of the wire: 10 % of the dimmer is a quarter of the light, not a tenth */
double trackRoomSeen(double level);
/** how long a lamp glows on after it is let go (ms to a third) */
double trackRoomGlow(TrackRoomLamp::Kind kind);
double trackRoomDense(double zoom);
/** one lamp's light a moment later: up at once, down as a lamp goes out. true: it is another light than before */
bool trackRoomFade(TrackRoomLight &shown, const TrackRoomLight &now, double ms, double glow);
/** a lamp that strobes by itself: is it lit at this moment? */
bool trackRoomStrobe(int speed, qint64 ms);

#endif
