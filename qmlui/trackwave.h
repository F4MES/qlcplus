/*
  Q Light Controller Plus
  trackwave.h

  TRACK_APP_LIVEDECK_R702: the waveform on the Track page's live deck. The song is painted once, on a thread of its
  own, into pictures (tiles) that the scene graph then only moves: no Canvas, no shader, no paint while it rolls.
  The page (TrackWaveCard.qml) draws everything else - flags, bar lines, the playhead, the past's veil.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKWAVE_H
#define TRACKWAVE_H

#include <QQuickItem>
#include <QPointer>
#include <QImage>
#include <QColor>
#include <QTimer>
#include <QHash>
#include <QSet>

#include "trackwavedata.h"

/** What a tile looks like - everything painting one needs, so it can be done anywhere */
struct TrackWaveLook
{
    enum Half { Whole = 0, Up, Down };       // TRACK_APP_MIXVIEW_R704: a lane of the mix, standing or hanging

    TrackWaveData::View view = TrackWaveData::Roll;
    double scale = 0.06;                     // screen pixels a ms
    int height = 0;                          // screen pixels
    int width = 0;                           // of the whole song, screen pixels
    qreal ratio = 1.0;                       // screen pixels an item pixel
    QRgb color[TrackWaveData::BandCount] = { 0, 0, 0, 0 };
    double midScale = 0.0, highScale = 0.0;
    int drawing = 1;                         // WAVE 1 or 2
    Half half = Whole;

    bool operator==(const TrackWaveLook &o) const
    {
        return view == o.view && scale == o.scale && height == o.height && width == o.width && ratio == o.ratio
            && std::equal(color, color + TrackWaveData::BandCount, o.color)
            && midScale == o.midScale && highScale == o.highScale && drawing == o.drawing && half == o.half;
    }
    bool operator!=(const TrackWaveLook &o) const { return !(*this == o); }
};

class TrackWave : public QQuickItem
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackWave)

    /** trackManager: its property waveData (a TrackWaveData::Ptr) and the signal waveChanged */
    Q_PROPERTY(QObject *manager READ manager WRITE setManager NOTIFY managerChanged)
    /** "overview": the whole song in the item's width; "roll"; "open": the zoomed-in one */
    Q_PROPERTY(QString view READ view WRITE setView NOTIFY viewChanged)
    /** the song's ms at the item's left edge */
    Q_PROPERTY(qreal leftMs READ leftMs WRITE setLeftMs NOTIFY leftMsChanged)
    /** the zoom the tiles are painted for, item pixels a ms */
    Q_PROPERTY(qreal pxPerMs READ pxPerMs WRITE setPxPerMs NOTIFY pxPerMsChanged)
    /** the zoom it is shown at (0: pxPerMs), and the height the tiles are painted for (0: the item's) */
    Q_PROPERTY(qreal shownPxPerMs READ shownPxPerMs WRITE setShownPxPerMs NOTIFY shownPxPerMsChanged)
    Q_PROPERTY(qreal paintHeight READ paintHeight WRITE setPaintHeight NOTIFY paintHeightChanged)
    Q_PROPERTY(QColor bassColor READ bassColor WRITE setBassColor NOTIFY lookChanged)
    Q_PROPERTY(QColor kickColor READ kickColor WRITE setKickColor NOTIFY lookChanged)
    Q_PROPERTY(QColor midColor READ midColor WRITE setMidColor NOTIFY lookChanged)
    Q_PROPERTY(QColor highColor READ highColor WRITE setHighColor NOTIFY lookChanged)
    Q_PROPERTY(qreal midScale READ midScale WRITE setMidScale NOTIFY lookChanged)
    Q_PROPERTY(qreal highScale READ highScale WRITE setHighScale NOTIFY lookChanged)
    /** TRACK_APP_MIXVIEW_R704: 1 = the mirrored wave, 2 = the one wave: the kicks stand on a ground line, voice and
     *  chords behind them, the hats hang under it. "roll" and "open" only; its colours are the drawing's own */
    Q_PROPERTY(int drawing READ drawing WRITE setDrawing NOTIFY drawingChanged)
    /** "": the whole picture. A lane of the mix: "up" = what is above the middle (drawing 2: above the ground), its foot
     *  at the item's bottom edge; "down" = the same upside down, hanging from the top edge */
    Q_PROPERTY(QString half READ half WRITE setHalf NOTIFY halfChanged)
    /** what it shows is the song that plays (false: the one before still, or nothing yet) */
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    /** ... drawn from the one value a beat, not from the CDJ's own frames */
    Q_PROPERTY(bool coarse READ coarse NOTIFY readyChanged)

public:
    explicit TrackWave(QQuickItem *parent = nullptr);
    ~TrackWave() override;

    QObject *manager() const { return m_manager; }
    void setManager(QObject *manager);
    QString view() const;
    void setView(const QString &view);
    qreal leftMs() const { return m_leftMs; }
    void setLeftMs(qreal ms);
    qreal pxPerMs() const { return m_pxPerMs; }
    void setPxPerMs(qreal px);
    qreal shownPxPerMs() const { return m_shownPxPerMs; }
    void setShownPxPerMs(qreal px);
    qreal paintHeight() const { return m_paintHeight; }
    void setPaintHeight(qreal height);
    QColor bassColor() const { return color(TrackWaveData::Bass); }
    void setBassColor(const QColor &c) { setColor(TrackWaveData::Bass, c); }
    QColor kickColor() const { return color(TrackWaveData::Kick); }
    void setKickColor(const QColor &c) { setColor(TrackWaveData::Kick, c); }
    QColor midColor() const { return color(TrackWaveData::Mid); }
    void setMidColor(const QColor &c) { setColor(TrackWaveData::Mid, c); }
    QColor highColor() const { return color(TrackWaveData::High); }
    void setHighColor(const QColor &c) { setColor(TrackWaveData::High, c); }
    qreal midScale() const;
    void setMidScale(qreal scale);
    qreal highScale() const;
    void setHighScale(qreal scale);
    int drawing() const { return m_drawing; }
    void setDrawing(int drawing);
    QString half() const;
    void setHalf(const QString &half);
    bool ready() const;
    bool coarse() const { return m_show.data.isNull() == false && m_show.data->coarse(); }

    /** one tile, a picture with a clear ground; any thread */
    static QImage paintTile(const TrackWaveData &data, const TrackWaveLook &look, int tile);

    static constexpr int TileWidth = 1024;   // no enum: C++20 (GCC 16's own choice) warns where one meets a qreal

    /** for the tests: bytes held as pictures, tiles painted since the start, tiles still to come */
    qint64 heldBytes() const;
    int paintedTiles() const { return m_painted; }
    bool settled() const { return m_flying.isEmpty() && m_next.data.isNull() && m_settle.isActive() == false; }

signals:
    void managerChanged();
    void viewChanged();
    void leftMsChanged();
    void pxPerMsChanged();
    void shownPxPerMsChanged();
    void paintHeightChanged();
    void lookChanged();
    void drawingChanged();
    void halfChanged();
    void readyChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void componentComplete() override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void geometryChange(const QRectF &now, const QRectF &before) override;
#else
    void geometryChanged(const QRectF &now, const QRectF &before) override;
#endif

private slots:
    void slotData();
    void plan();                             // which tiles are wanted now, the seen ones first

private:
    /** a song painted for one look, tile by tile */
    struct Set
    {
        quint64 id = 0;
        TrackWaveData::Ptr data;
        TrackWaveLook look;
        QHash<int, QImage> tiles;

        int count() const;
        void clear() { id = 0; data.clear(); tiles.clear(); }
    };

    QColor color(int band) const;
    void setColor(int band, const QColor &c);
    qreal ratio() const;
    TrackWaveLook wantedLook(const TrackWaveData &data) const;
    void visibleTiles(const Set &set, int &from, int &to) const;
    bool seen() const;                       // it, or (hidden itself) the card it is on
    void lookMoved();                        // another zoom, height, colour: paint again
    void lookTurned();                       // another drawing: at once, the one before stays till it is there
    bool one() const { return m_drawing == 2 && m_view != TrackWaveData::Overview; }
    void painted(quint64 set, int tile, const QImage &image);
    void trim(Set &set);

    QPointer<QObject> m_manager;
    TrackWaveData::View m_view = TrackWaveData::Roll;
    qreal m_leftMs = 0.0, m_pxPerMs = 0.06, m_shownPxPerMs = 0.0, m_paintHeight = 0.0;
    QColor m_color[TrackWaveData::BandCount];    // invalid: the view's own
    qreal m_midScale = -1.0, m_highScale = -1.0;
    int m_drawing = 1;
    TrackWaveLook::Half m_half = TrackWaveLook::Whole;

    TrackWaveData::Ptr m_data;               // the song that plays
    Set m_show;                              // on the screen
    Set m_next;                              // on its way: takes over when what is seen of it is painted
    QSet<int> m_flying;                      // tiles of the set being painted, on the worker now
    quint64 m_flyingSet = 0;
    QSharedPointer<std::atomic<quint64>> m_wanted;   // the same for the worker: what is no longer wanted is not painted
    int m_lastCentre = -1;
    bool m_complete = false;
    int m_painted = 0;
    QMetaObject::Connection m_parentSeen;
    QTimer m_settle;                         // a window being resized: one paint, when it rests
};

#endif // TRACKWAVE_H
