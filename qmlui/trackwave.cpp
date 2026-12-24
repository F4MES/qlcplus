/*
  Q Light Controller Plus
  trackwave.cpp

  TRACK_APP_LIVEDECK_R702: see trackwave.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QCoreApplication>
#include <QSGTransformNode>
#include <QSGImageNode>
#include <QQuickWindow>
#include <QSGTexture>
#include <QThreadPool>
#include <QMatrix4x4>
#include <QVarLengthArray>
#include <QThread>

#include "trackwave.h"

/* What the pictures may take, per item: the roll holds the whole song (a six-minute one is 19 MB at 1920 x 1080),
 * the zoomed-in one the minutes round where it stands. With a 4K screen both hold what is nearest */
#define TRACKWAVE_ROLL_BYTES  (32 * 1024 * 1024)
#define TRACKWAVE_OPEN_BYTES  (18 * 1024 * 1024)
#define TRACKWAVE_LANE_BYTES  (12 * 1024 * 1024)    // a lane of the mix: there are two, over the roll that waits under them
#define TRACKWAVE_IN_FLIGHT   2              // tiles on the worker at a time: a jump in the song is next in line soon
#define TRACKWAVE_REST_MS     140            // a window being resized rests this long before the song is painted again

/*********************************************************************
 * The worker: one thread, below the light's
 *********************************************************************/

namespace {

class Worker : public QObject
{
public:
    Worker()
        : QObject(QCoreApplication::instance())
    {
        m_pool.setMaxThreadCount(1);
#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
        m_pool.setThreadPriority(QThread::LowPriority);
#endif
    }

    ~Worker() override
    {
        m_pool.clear();
        m_pool.waitForDone();
    }

    static Worker *instance()                // the GUI thread's; gone with the application
    {
        static QPointer<Worker> one;
        if (one.isNull())
            one = new Worker;
        return one;
    }

    QThreadPool m_pool;
};

/** The tiles that are seen (and one to each side), under one matrix: that is all that moves */
class WaveNode : public QSGTransformNode
{
public:
    quint64 m_set = 0;
    bool m_smooth = false;
    int m_from = 0;                          // the tile that stands at 0: hours into a song a float is no longer exact
    QHash<int, QSGImageNode *> m_tiles;      // each owns its texture, the node owns them

    void drop(int tile)
    {
        QSGImageNode *node = m_tiles.take(tile);
        removeChildNode(node);
        delete node;
    }
};

/* the prototype's own colours (WAVE in wave2/b/index.html): the low end a dark body with every kick a light sail on
 * it, voices and chords, hats and air. Rolling it is held back, opened it wakes up */
const QRgb s_colors[TrackWaveData::ViewCount][TrackWaveData::BandCount] = {
    { qRgb(0x1C, 0x42, 0x4A), qRgb(0x26, 0x77, 0x80), qRgb(0x4F, 0x6E, 0x6B), qRgb(0xA2, 0x9D, 0x91) },
    { qRgb(0x1C, 0x42, 0x4A), qRgb(0x2B, 0x8A, 0x94), qRgb(0x4F, 0x6E, 0x6B), qRgb(0xBC, 0xB6, 0xA8) },
    { qRgb(0x1B, 0x3F, 0x47), qRgb(0x2F, 0x97, 0xA1), qRgb(0x5D, 0x7F, 0x80), qRgb(0xEC, 0xE6, 0xD8) } };
/* TRACK_APP_MIXVIEW_R704: the other drawing's (ONE in wave2/mix/index.html), rolling and opened: the kicks the lightest
 * thing on the line, voice and chords behind them, the hats under it. (The first is not used: it has no dark body) */
const QRgb s_oneColors[2][TrackWaveData::BandCount] = {
    { qRgb(0xD2, 0xCC, 0xBD), qRgb(0xD2, 0xCC, 0xBD), qRgb(0x1A, 0x7F, 0x7D), qRgb(0x58, 0xB0, 0xA4) },
    { qRgb(0xF3, 0xEE, 0xDF), qRgb(0xF3, 0xEE, 0xDF), qRgb(0x1C, 0x8E, 0x8C), qRgb(0x6F, 0xD6, 0xC8) } };
const qreal s_midScale[TrackWaveData::ViewCount] = { 0.0, 0.52, 0.60 };
const qreal s_highScale[TrackWaveData::ViewCount] = { 0.36, 0.36, 0.43 };

/** what lies under a line from y0 to y1 (one pixel along), between a and a + len above the middle */
inline double under(double y0, double y1, double a, double len)
{
    const auto sum = [len](double u) {
        return u <= 0.0 ? 0.0 : (u < len ? 0.5 * u * u : len * (u - 0.5 * len));
    };
    const double d = y1 - y0;
    if (std::fabs(d) < 1e-6)
        return qMin(len, qMax(0.0, y0 - a));
    return (sum(y1 - a) - sum(y0 - a)) / d;
}

struct Ink
{
    explicit Ink(QRgb c)
        : r(uint(qRed(c))), g(uint(qGreen(c))), b(uint(qBlue(c))) {}

    void solid(uchar *p) const { p[0] = uchar(r); p[1] = uchar(g); p[2] = uchar(b); p[3] = 255; }

    void over(uchar *p, double cover) const
    {
        const uint a = uint(qMin(255.0, cover * 255.0 + 0.5)), n = 255 - a;
        p[0] = uchar((r * a + p[0] * n + 127) / 255);
        p[1] = uchar((g * a + p[1] * n + 127) / 255);
        p[2] = uchar((b * a + p[2] * n + 127) / 255);
        p[3] = uchar((255 * a + p[3] * n + 127) / 255);
    }

    uint r, g, b;
};

/** a band's height at every pixel, as the prototype's reader(): between two frames the line, over several the highest */
void readBand(const QVector<float> &band, double from, double step, int count, double gain, double add, QVector<double> &y)
{
    const int n = int(band.count());
    const float *a = band.constData();
    for (int x = 0; x < count; x++)
    {
        const double p = from + x * step;
        double v = 0.0;
        if (step <= 1.0)
        {
            const int i = int(std::floor(p));
            if (i >= 0 && i + 1 < n)
                v = a[i] + (a[i + 1] - a[i]) * (p - i);
        }
        else
        {
            const int e = qMin(n - 1, int(std::ceil(p + step / 2.0)));
            for (int i = qMax(0, int(std::floor(p - step / 2.0))); i <= e; i++)
                v = qMax(v, double(a[i]));
        }
        y[x] = gain * v + add;
    }
}

/** Where a shape stands: the row at its foot, the way to the next one, how many there are */
struct Ground
{
    Ground(QImage &image, int row, bool up)
        : foot(image.bits() + row * qptrdiff(image.bytesPerLine()))
        , step(up ? -qptrdiff(image.bytesPerLine()) : qptrdiff(image.bytesPerLine()))
        , rows(up ? row + 1 : image.height() - row) {}

    uchar *foot;
    qptrdiff step;
    int rows;
};

/** one pixel's column of a shape: from first above the line's zero, under a line that goes from y0 to y1 over it */
inline void fillColumn(const Ink &ink, const Ground &ground, int x, double first, double y0, double y1)
{
    const double lo = qMin(y0, y1), hi = qMax(y0, y1);
    uchar *p = ground.foot + x * 4;
    for (int j = 0; j < ground.rows; j++, p += ground.step)
    {
        const double a = first + j;
        if (a >= hi)
            break;
        if (a + 1.0 <= lo)
            ink.solid(p);
        else
            ink.over(p, under(y0, y1, a, 1.0));
    }
}

/** the area between the line and its mirror round the middle, in one colour, the edge by exact cover */
void fillShape(QImage &image, const QVector<double> &y, QRgb color)
{
    const int w = image.width(), h = image.height();
    const Ink ink(color);
    const bool odd = h & 1;
    const int half = h / 2;                  // whole rows on either side
    const double first = odd ? 0.5 : 0.0;    // where the first of them begins
    const Ground up(image, half - 1, true), down(image, half + (odd ? 1 : 0), false);
    uchar *middle = image.bits() + half * qptrdiff(image.bytesPerLine());
    for (int x = 0; x < w; x++)
    {
        const double y0 = y.at(x), y1 = y.at(x + 1);
        if (qMax(y0, y1) <= 0.0)
            continue;
        if (odd)
            ink.over(middle + x * 4, 2.0 * under(y0, y1, 0.0, 0.5));
        fillColumn(ink, up, x, first, y0, y1);
        fillColumn(ink, down, x, first, y0, y1);
    }
}

/** ... and only one side of it, in a lane of the mix */
void fillHalf(int width, const Ground &ground, const QVector<double> &y, QRgb color)
{
    const Ink ink(color);
    for (int x = 0; x < width; x++)
        fillColumn(ink, ground, x, 0.0, y.at(x), y.at(x + 1));
}

/* ---- TRACK_APP_MIXVIEW_R704: the other drawing, the prototype's hold() and line() ---- */

/** several frames a pixel: every frame a bar of its own, a pixel is covered by as many of them as reach it - the kicks
 *  keep their height and their steep side, and nothing flickers from one tile to the next */
void fillBars(int width, const Ground &ground, const QVector<float> &band, double from, double step, double high, QRgb color)
{
    const Ink ink(color);
    const int n = int(band.count());
    const double most = qMin(high, double(ground.rows));
    if (most <= 0.0)
        return;
    QVector<double> cover(int(most) + 2, 0.0);
    for (int x = 0; x < width; x++)
    {
        const double a = from + x * step, b = a + step;
        if (b <= 0.0 || a >= n)
            continue;
        const int i0 = qMax(0, int(std::floor(a))), i1 = qMin(n, qMax(i0 + 1, int(std::ceil(b))));
        const double each = 1.0 / (i1 - i0);
        int top = 0;
        for (int i = i0; i < i1; i++)
        {
            const double y = qMin(most, band.at(i) * high);
            const int row = int(y);
            cover[row] += (y - row) * each;
            if (row > 0)
                cover[row - 1] += (1.0 - (y - row)) * each;
            top = qMax(top, row);
        }
        double sum = 0.0;
        uchar *p = ground.foot + x * 4 + top * ground.step;
        for (int row = top; row >= 0; row--, p -= ground.step)
        {
            sum += cover.at(row);
            cover[row] = 0.0;
            if (row < ground.rows && sum >= 0.004)
                ink.over(p, qMin(1.0, sum));
        }
    }
}

/** a frame a pixel or less: a line with a corner at every frame; further in (round) the curve those corners draw */
void fillLine(int width, const Ground &ground, const QVector<float> &band, double from, double step, double high, QRgb color)
{
    struct Part { double share, y0, y1; };
    const Ink ink(color);
    const int n = int(band.count());
    if (n < 2 || high <= 0.0)
        return;
    const float *v = band.constData();
    const bool round = step < 1.0 / 1.2;
    const double fine = round ? 8.0 : 1.0;   // straight pieces a frame
    const auto at = [v, n, round, high](double p) {
        const int c = int(std::floor(p + 0.5));
        if (round == false || c < 1 || c > n - 2)
        {
            const int i = qMin(n - 2, int(p));
            return high * (v[i] + (double(v[i + 1]) - v[i]) * (p - i));
        }
        const double u = p + 0.5 - c;        // from the middle of the line before the corner to the middle of the next
        return high * (0.5 * (1.0 - u) * (1.0 - u) * (double(v[c - 1]) + v[c]) + 2.0 * u * (1.0 - u) * v[c]
                       + 0.5 * u * u * (double(v[c]) + v[c + 1]));
    };
    QVarLengthArray<Part, 24> parts;
    for (int x = 0; x < width; x++)
    {
        const double a = qMax(0.0, from + x * step), b = qMin(n - 1.0, from + (x + 1) * step);
        if (b <= a)
            continue;
        parts.clear();
        double lo = b - a < step * (1.0 - 1e-6) ? 0.0 : high * 2.0, hi = 0.0, y = at(a);
        for (double p = a; p < b; )
        {
            const double next = qMin(b, (std::floor(p * fine + 1e-7) + 1.0) / fine), to = at(next);
            parts.append({ (next - p) / step, y, to });
            lo = qMin(lo, qMin(y, to));
            hi = qMax(hi, qMax(y, to));
            p = next;
            y = to;
        }
        uchar *p = ground.foot + x * 4;
        for (int j = 0; j < ground.rows && j < hi; j++, p += ground.step)
        {
            if (j + 1.0 <= lo)
            {
                ink.solid(p);
                continue;
            }
            double cover = 0.0;
            for (const Part &part : parts)
                cover += part.share * under(part.y0, part.y1, j, 1.0);
            ink.over(p, qMin(1.0, cover));
        }
    }
}

/** the whole of it, or in a lane of the mix what stands on the line: PAINT.one */
void paintOne(QImage &image, const TrackWaveData &data, const TrackWaveLook &look, double from, double step)
{
    const int h = image.height(), hair = TrackWaveData::roundInt(3.0 * look.ratio);
    const bool whole = look.half == TrackWaveLook::Whole;
    const int zero = whole ? TrackWaveData::roundInt(h * 0.745) : h;     // the ground line, rows from the top
    const auto fill = [&](const Ground &ground, TrackWaveData::OneBand band, double high, QRgb color) {
        if (step > 1.0 / 0.55)
            fillBars(image.width(), ground, data.one(band), from, step, high, color);
        else
            fillLine(image.width(), ground, data.one(band), from, step, high, color);
    };
    if (zero > 0)
    {
        const Ground stands = look.half == TrackWaveLook::Down ? Ground(image, 0, false) : Ground(image, zero - 1, true);
        fill(stands, TrackWaveData::LowMid, zero - hair, look.color[TrackWaveData::Mid]);
        fill(stands, TrackWaveData::Low, zero - hair, look.color[TrackWaveData::Kick]);
    }
    const int hang = zero + qMax(2, hair);
    if (whole && hang < h)
        fill(Ground(image, hang, false), TrackWaveData::Hats, h - hang, look.color[TrackWaveData::High]);
}

}   // namespace

QImage TrackWave::paintTile(const TrackWaveData &data, const TrackWaveLook &look, int tile)
{
    const int w = qMin(int(TileWidth), look.width - tile * TileWidth), h = look.height;
    if (tile < 0 || w <= 0 || h <= 0 || look.scale <= 0.0)
        return QImage();
    QImage image(w, h, QImage::Format_RGBA8888_Premultiplied);
    if (image.isNull())
        return image;
    image.fill(0);

    const double from = tile * double(TileWidth) / look.scale * data.rate(), step = data.rate() / look.scale;
    if (look.drawing == 2)
    {
        paintOne(image, data, look, from, step);
        return image;
    }
    const bool overview = look.view == TrackWaveData::Overview, whole = look.half == TrackWaveLook::Whole;
    const double middle = whole ? h / 2.0 : h, high = overview ? middle : middle - 2.0 * look.ratio;
    const double gain[TrackWaveData::BandCount] = { high, high, high * look.midScale, high * look.highScale };
    const double add = (overview ? 0.5 : 0.6) * look.ratio;         // hats and air never thinner than a hair
    QVector<double> y(w + 1);
    for (int b = 0; b < TrackWaveData::BandCount; b++)
    {
        const QVector<float> &band = data.band(look.view, TrackWaveData::Band(b));
        if (band.isEmpty())
            continue;
        readBand(band, from, step, w + 1, gain[b], b == TrackWaveData::High ? add : 0.0, y);
        if (whole)
            fillShape(image, y, look.color[b]);
        else
            fillHalf(w, look.half == TrackWaveLook::Up ? Ground(image, h - 1, true) : Ground(image, 0, false), y, look.color[b]);
    }
    return image;
}

/*********************************************************************
 * The item
 *********************************************************************/

int TrackWave::Set::count() const
{
    return look.width > 0 ? (look.width + TileWidth - 1) / TileWidth : 0;
}

TrackWave::TrackWave(QQuickItem *parent)
    : QQuickItem(parent)
    , m_wanted(new std::atomic<quint64>(0))
{
    setFlag(ItemHasContents, true);
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, &TrackWave::plan);
}

TrackWave::~TrackWave()
{
    m_wanted->store(0);
}

void TrackWave::setManager(QObject *manager)
{
    if (manager == m_manager)
        return;
    if (m_manager)
        disconnect(m_manager, nullptr, this, nullptr);
    m_manager = manager;
    if (m_manager && m_manager->metaObject()->indexOfSignal("waveChanged()") >= 0)
        connect(m_manager, SIGNAL(waveChanged()), this, SLOT(slotData()));
    emit managerChanged();
    slotData();
}

void TrackWave::slotData()
{
    TrackWaveData::Ptr data;
    if (m_manager)
        data = m_manager->property("waveData").value<TrackWaveData::Ptr>();
    m_data = data;
    emit readyChanged();
    plan();
}

QString TrackWave::view() const
{
    return m_view == TrackWaveData::Overview ? QStringLiteral("overview")
         : (m_view == TrackWaveData::Open ? QStringLiteral("open") : QStringLiteral("roll"));
}

void TrackWave::setView(const QString &view)
{
    const TrackWaveData::View v = view == QLatin1String("overview") ? TrackWaveData::Overview
                                : (view == QLatin1String("open") ? TrackWaveData::Open : TrackWaveData::Roll);
    if (v == m_view)
        return;
    m_view = v;
    emit viewChanged();
    emit lookChanged();
    lookMoved();
}

void TrackWave::setLeftMs(qreal ms)
{
    if (ms == m_leftMs || std::isfinite(ms) == false)
        return;
    m_leftMs = ms;
    emit leftMsChanged();
    if (m_view == TrackWaveData::Overview)
        return;
    if (isVisible())
        update();                            // the matrix, nothing else
    const Set &set = m_next.data.isNull() ? m_show : m_next;
    if (set.data.isNull() == false)
    {
        int from, to;
        visibleTiles(set, from, to);
        if (from + to != m_lastCentre)       // another tile came into sight: which are wanted now
            plan();
    }
}

void TrackWave::setPxPerMs(qreal px)
{
    if (px == m_pxPerMs || std::isfinite(px) == false || px <= 0.0)
        return;
    m_pxPerMs = px;
    emit pxPerMsChanged();
    lookMoved();
}

void TrackWave::setShownPxPerMs(qreal px)
{
    if (px == m_shownPxPerMs || std::isfinite(px) == false || px < 0.0)
        return;
    m_shownPxPerMs = px;
    emit shownPxPerMsChanged();
    if (isVisible())
        update();
    plan();                                  // more or fewer tiles in sight
}

void TrackWave::setPaintHeight(qreal height)
{
    if (height == m_paintHeight || std::isfinite(height) == false)
        return;
    m_paintHeight = height;
    emit paintHeightChanged();
    lookMoved();
}

QColor TrackWave::color(int band) const
{
    if (m_color[band].isValid())
        return m_color[band];
    return QColor(one() ? s_oneColors[m_view == TrackWaveData::Open ? 1 : 0][band] : s_colors[m_view][band]);
}

void TrackWave::setColor(int band, const QColor &c)
{
    if (c == m_color[band])
        return;
    m_color[band] = c;
    emit lookChanged();
    lookMoved();
}

qreal TrackWave::midScale() const { return m_midScale >= 0.0 ? m_midScale : s_midScale[m_view]; }
qreal TrackWave::highScale() const { return m_highScale >= 0.0 ? m_highScale : s_highScale[m_view]; }

void TrackWave::setMidScale(qreal scale)
{
    if (scale == m_midScale)
        return;
    m_midScale = scale;
    emit lookChanged();
    lookMoved();
}

void TrackWave::setHighScale(qreal scale)
{
    if (scale == m_highScale)
        return;
    m_highScale = scale;
    emit lookChanged();
    lookMoved();
}

void TrackWave::setDrawing(int drawing)
{
    drawing = drawing == 2 ? 2 : 1;
    if (drawing == m_drawing)
        return;
    m_drawing = drawing;
    emit drawingChanged();
    emit lookChanged();                      // its colours are its own
    lookTurned();
}

QString TrackWave::half() const
{
    return m_half == TrackWaveLook::Up ? QStringLiteral("up")
         : (m_half == TrackWaveLook::Down ? QStringLiteral("down") : QString());
}

void TrackWave::setHalf(const QString &half)
{
    const TrackWaveLook::Half h = half == QLatin1String("up") ? TrackWaveLook::Up
                                : (half == QLatin1String("down") ? TrackWaveLook::Down : TrackWaveLook::Whole);
    if (h == m_half)
        return;
    m_half = h;
    emit halfChanged();
    lookTurned();
}

bool TrackWave::ready() const
{
    return m_data.isNull() == false && m_show.data == m_data;
}

qint64 TrackWave::heldBytes() const
{
    qint64 sum = 0;
    for (const Set *set : { &m_show, &m_next })
        for (auto it = set->tiles.constBegin(); it != set->tiles.constEnd(); ++it)
            sum += qint64(it.value().bytesPerLine()) * it.value().height();
    return sum;
}

qreal TrackWave::ratio() const
{
    return window() != nullptr ? qMax(0.5, qreal(window()->effectiveDevicePixelRatio())) : 1.0;
}

bool TrackWave::seen() const
{
    return window() != nullptr && (isVisible() || (parentItem() != nullptr && parentItem()->isVisible()));
}

TrackWaveLook TrackWave::wantedLook(const TrackWaveData &data) const
{
    TrackWaveLook look;
    look.view = m_view;
    look.ratio = ratio();
    const qreal length = data.lengthMs();
    look.height = qMax(0, qMin(4096, int(std::lround((m_paintHeight > 0.0 ? m_paintHeight : height()) * look.ratio))));
    if (m_view == TrackWaveData::Overview)
    {
        look.width = qMax(0, int(std::lround(width() * look.ratio)));
        look.scale = length > 0.0 ? look.width / length : 0.0;
    }
    else
    {
        look.scale = m_pxPerMs * look.ratio;
        look.width = int(qMin(4.0e6, std::ceil(length * look.scale)));
    }
    for (int b = 0; b < TrackWaveData::BandCount; b++)
        look.color[b] = color(b).rgb();
    if (m_view != TrackWaveData::Overview)
    {
        look.drawing = m_drawing;
        look.half = m_half;
    }
    if (look.drawing == 1)
    {
        look.midScale = midScale();
        look.highScale = highScale();
    }
    return look;
}

void TrackWave::visibleTiles(const Set &set, int &from, int &to) const
{
    const int last = set.count() - 1;
    if (set.look.view == TrackWaveData::Overview)
    {
        from = 0;
        to = last;
        return;
    }
    const qreal shown = m_shownPxPerMs > 0.0 ? m_shownPxPerMs : m_pxPerMs, tileMs = TileWidth / set.look.scale;
    const auto tile = [tileMs, last](qreal ms) {
        return int(qMax(-1.0, qMin(last + 1.0, std::floor(ms / tileMs))));
    };
    from = qMax(0, qMin(last, tile(m_leftMs)));
    to = qMax(0, qMin(last, tile(m_leftMs + width() / shown)));
}

void TrackWave::lookMoved()
{
    if (m_complete == false)
        return;
    if (m_show.data.isNull())
        plan();
    else
        m_settle.start(TRACKWAVE_REST_MS);   // the picture there is is stretched meanwhile
}

void TrackWave::lookTurned()
{
    if (m_settle.isActive() == false)        // else it is painted when the size has come to rest
        plan();
}

void TrackWave::plan()
{
    if (m_complete == false)
        return;
    if (m_data.isNull())
    {
        const bool had = m_show.data.isNull() == false;
        m_show.clear();
        m_next.clear();
        m_flying.clear();
        m_flyingSet = 0;
        m_wanted->store(0);
        if (had)
        {
            emit readyChanged();
            update();
        }
        return;
    }
    if (m_data->m_wait && m_show.data != m_data)
        return;                              // the frames are on their way: the song before stays till then
    if (seen() == false || width() <= 0.0 || height() <= 0.0)
        return;                              // SETTINGS, HELP, another page: when the card is back

    if (m_settle.isActive() == false || m_show.data != m_data)
    {
        const TrackWaveLook look = wantedLook(*m_data);
        if (look.width <= 0 || look.height <= 0)
            return;
        if (m_show.data == m_data && m_show.look == look)
            m_next.clear();
        else if (m_next.data != m_data || m_next.look != look)
        {
            static quint64 ids = 0;
            m_next.clear();
            m_next.id = ++ids;
            m_next.data = m_data;
            m_next.look = look;
        }
    }

    Set &set = m_next.data.isNull() ? m_show : m_next;
    if (set.data.isNull())
        return;
    if (m_flyingSet != set.id)
    {
        m_flying.clear();
        m_flyingSet = set.id;
        m_wanted->store(set.id);
    }
    int from, to;
    visibleTiles(set, from, to);
    m_lastCentre = from + to;

    // what is seen first, then what comes, then what was; within what the pictures may take
    QVector<int> order;
    const int count = set.count();
    for (int i = 0; i < count; i++)
        order.append(i);
    const auto away = [from, to](int i) { return i > to ? i - to : (i < from ? 2 * (from - i) : 0); };
    std::stable_sort(order.begin(), order.end(), [&away](int a, int b) { return away(a) < away(b); });
    const qint64 bytes = set.look.half != TrackWaveLook::Whole ? TRACKWAVE_LANE_BYTES
                       : (m_view == TrackWaveData::Open ? TRACKWAVE_OPEN_BYTES : TRACKWAVE_ROLL_BYTES);
    const int room = qMax(to - from + 2, int(bytes / (qint64(TileWidth) * 4 * set.look.height)));
    for (int k = room + 2; k < count; k++)
        set.tiles.remove(order.at(k));
    for (int k = 0; k < qMin(count, room) && m_flying.count() < TRACKWAVE_IN_FLIGHT; k++)
    {
        const int tile = order.at(k);
        if (set.tiles.contains(tile) || m_flying.contains(tile))
            continue;
        m_flying.insert(tile);
        Worker *worker = Worker::instance();
        const quint64 id = set.id;
        const TrackWaveData::Ptr data = set.data;
        const TrackWaveLook look = set.look;
        const QPointer<TrackWave> guard(this);
        const QSharedPointer<std::atomic<quint64>> wanted = m_wanted;
        worker->m_pool.start([worker, guard, wanted, id, data, look, tile]() {
            if (wanted->load() != id)
                return;                      // another song, another size since
            if (look.drawing == 2)
                data->prepareOne();
            else
                data->prepare();             // the first tile's: once for the song
            const QImage image = paintTile(*data, look, tile);
            QMetaObject::invokeMethod(worker, [guard, id, tile, image]() {
                if (guard)
                    guard->painted(id, tile, image);
            }, Qt::QueuedConnection);
        });
    }
}

void TrackWave::painted(quint64 id, int tile, const QImage &image)
{
    m_painted++;
    if (id == m_flyingSet)
        m_flying.remove(tile);
    int from, to;
    if (id != 0 && id == m_next.id)
    {
        m_next.tiles.insert(tile, image);
        visibleTiles(m_next, from, to);
        bool all = true;
        for (int i = from; i <= to && all; i++)
            all = m_next.tiles.contains(i);
        if (all)
        {
            std::swap(m_show, m_next);
            m_next.clear();
            emit readyChanged();
            update();
        }
    }
    else if (id != 0 && id == m_show.id)
    {
        m_show.tiles.insert(tile, image);
        visibleTiles(m_show, from, to);
        if (tile >= from - 1 && tile <= to + 1 && isVisible())
            update();
    }
    plan();
}

void TrackWave::componentComplete()
{
    QQuickItem::componentComplete();
    m_complete = true;
    plan();
}

void TrackWave::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickItem::itemChange(change, value);
    if (change == ItemParentHasChanged)
    {
        // hidden itself (the zoomed-in one while it rolls), it still paints ahead when the card is seen again
        disconnect(m_parentSeen);
        if (value.item != nullptr)
            m_parentSeen = connect(value.item, &QQuickItem::visibleChanged, this, &TrackWave::plan);
        plan();
    }
    else if (change == ItemVisibleHasChanged && value.boolValue)
    {
        plan();
        update();
    }
    else if (change == ItemDevicePixelRatioHasChanged)
        lookMoved();
    else if (change == ItemSceneChange && value.window != nullptr)
        plan();
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void TrackWave::geometryChange(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChange(now, before);
#else
void TrackWave::geometryChanged(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChanged(now, before);
#endif
    if (now.size() == before.size())
        return;
    if (isVisible())
        update();
    lookMoved();
}

QSGNode *TrackWave::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    WaveNode *node = static_cast<WaveNode *>(old);
    if (m_show.data.isNull() || width() <= 0.0 || height() <= 0.0 || window() == nullptr)
    {
        delete node;
        return nullptr;
    }
    if (node == nullptr)
        node = new WaveNode;
    if (node->m_set != m_show.id)            // another song, another size: other pictures
    {
        const QList<int> gone = node->m_tiles.keys();
        for (int tile : gone)
            node->drop(tile);
        node->m_set = m_show.id;
    }

    const TrackWaveLook &look = m_show.look;
    const qreal screen = ratio();
    const bool overview = look.view == TrackWaveData::Overview;
    // how many of its pixels a picture's pixel takes: 1 at rest
    qreal wide = overview ? width() * screen / look.width
                          : (m_shownPxPerMs > 0.0 ? m_shownPxPerMs : m_pxPerMs) * screen / look.scale;
    qreal tall = height() * screen / look.height;
    double left = overview ? 0.0 : m_leftMs * look.scale * wide;
    const bool rest = std::fabs(wide - 1.0) * look.width < 0.5 && std::fabs(tall - 1.0) * look.height <= 0.75;
    if (rest)
    {
        wide = tall = 1.0;
        left = std::floor(left + 0.5);       // whole screen pixels: nothing is resampled, nothing shimmers
    }

    int from, to;
    visibleTiles(m_show, from, to);
    from--;
    to++;
    const int base = qMax(0, from) / 64 * 64;
    if (base != node->m_from)
    {
        node->m_from = base;
        for (auto it = node->m_tiles.constBegin(); it != node->m_tiles.constEnd(); ++it)
            it.value()->setRect(QRectF(qreal(it.key() - base) * TileWidth, 0.0,
                                       it.value()->rect().width(), it.value()->rect().height()));
    }
    const QList<int> there = node->m_tiles.keys();
    for (int tile : there)
        if (tile < from - 1 || tile > to + 1)
            node->drop(tile);
    for (int tile = from; tile <= to; tile++)
    {
        if (node->m_tiles.contains(tile))
            continue;
        const auto it = m_show.tiles.constFind(tile);
        if (it == m_show.tiles.constEnd() || it.value().isNull())
            continue;
        QSGTexture *texture = window()->createTextureFromImage(it.value(), QQuickWindow::TextureHasAlphaChannel);
        if (texture == nullptr)
            continue;
        QSGImageNode *image = window()->createImageNode();
        image->setTexture(texture);
        image->setOwnsTexture(true);
        image->setFiltering(node->m_smooth ? QSGTexture::Linear : QSGTexture::Nearest);
        image->setRect(QRectF(qreal(tile - base) * TileWidth, 0.0, it.value().width(), it.value().height()));
        node->appendChildNode(image);
        node->m_tiles.insert(tile, image);
    }
    if (node->m_smooth == rest)
    {
        node->m_smooth = rest == false;
        for (QSGImageNode *image : std::as_const(node->m_tiles))
            image->setFiltering(node->m_smooth ? QSGTexture::Linear : QSGTexture::Nearest);
    }

    QMatrix4x4 matrix;
    matrix.translate(float((base * double(TileWidth) * wide - left) / screen), 0.0f);
    matrix.scale(float(wide / screen), float(tall / screen));
    if (matrix != node->matrix())
        node->setMatrix(matrix);
    return node;
}
