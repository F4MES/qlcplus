/*
  Q Light Controller Plus
  trackdeck.h

  TRACK_APP_MIXVIEW_R704 (Tobias 12-24: "nice, build it all"): one song of a mix, for the Track page's two lanes -
  what TrackManager is for the song the light follows, a TrackDeck is for each of the two songs that are heard
  together. TrackManager fills it (mixUpdate), the page and TrackWave read it. Nothing here is read by the engine.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKDECK_H
#define TRACKDECK_H

#include <QSharedPointer>
#include <QElapsedTimer>
#include <QVariantList>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include "trackwavedata.h"

/** One song on one player, as TrackManager knows it: the one the light follows, or the other one that plays. It
 *  outlives a change of lanes and of the deck the light follows - so the waveform keeps its pointer and the clock
 *  goes on. GUI thread only. */
class TrackSong
{
public:
    typedef QSharedPointer<TrackSong> Ptr;

    QString m_title;
    int m_player = -1;
    int m_beats = 0;
    int m_downbeat = 0;
    QVariantList m_flags;                    // {beat, type, energy, own}, in order
    QJsonArray m_flagsPlain, m_flagsAi;      // as the reader sent them: a switch in SETUP picks again
    TrackWaveData::Ptr m_wave;               // only ever one with the CDJ's own frames
    TrackWaveClock m_clock;
    bool m_playing = false;
    double m_rate = 1.0;                     // the deck's speed against the song's own, calmed
    double m_rateAt = -1.0;
    double m_playedAt = -1.0e9;              // when it was last said to play, and where
    int m_beatSaid = -1;

    bool is(const QString &title, int player, int beats) const
    {
        return m_player == player && m_beats == beats && m_title == title;
    }
    /** frames, a grid and a place: it can be drawn */
    bool ready() const { return m_wave.isNull() == false && m_wave->m_grid.count() > 1 && m_clock.known(); }

    /** a place from the reader ("pos" or "mixpos") - for the deck the light does NOT follow */
    void place(const QJsonObject &obj, double now);
    /** the deck's speed, from the tempo in the same message */
    void setSpeed(double bpm, int beat, double now);
    /** in any order; the ones there stay when these say the same */
    void setFlags(const QVariantList &flags);
};

class TrackDeck : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackDeck)

    Q_PROPERTY(QString title READ title NOTIFY deckChanged)
    /** the name alone: no artist, no "(Original Mix)" - "Hey Hey", "Famax" */
    Q_PROPERTY(QString shortTitle READ shortTitle NOTIFY deckChanged)
    Q_PROPERTY(int player READ player NOTIFY deckChanged)
    Q_PROPERTY(int beatCount READ beatCount NOTIFY deckChanged)
    Q_PROPERTY(int downbeat READ downbeat NOTIFY deckChanged)
    /** as TrackManager's markers - { beat, type, energy, own } - but always in order */
    Q_PROPERTY(QVariantList markers READ markers NOTIFY deckChanged)
    // two of their own: a pause or a touch of the pitch must not hand the page its flags again
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    /** the deck's speed against the song's own: 1 = no pitch. Never 0, never outside 0.5 - 2 (a braking platter) */
    Q_PROPERTY(qreal rate READ rate NOTIFY rateChanged)

    Q_PROPERTY(bool waveReady READ waveReady NOTIFY waveChanged)
    Q_PROPERTY(qreal waveLengthMs READ waveLengthMs NOTIFY waveChanged)
    Q_PROPERTY(QVariant waveData READ waveData NOTIFY waveChanged)   // for TrackWave: nothing the page can read

public:
    /** time: the clock TrackManager stamps the places with */
    TrackDeck(const QElapsedTimer *time, QObject *parent);

    QString title() const { return m_title; }
    QString shortTitle() const { return m_short; }
    int player() const { return m_player; }
    int beatCount() const { return m_beats; }
    int downbeat() const { return m_downbeat; }
    QVariantList markers() const { return m_markers; }
    bool playing() const { return m_playing; }
    qreal rate() const { return m_rate; }
    bool waveReady() const { return m_wave.isNull() == false; }
    qreal waveLengthMs() const { return m_wave.isNull() ? 0.0 : m_wave->lengthMs(); }
    QVariant waveData() const { return QVariant::fromValue(m_wave); }

    /** the song's ms at a beat (1 = the first, fractions between two) and back, by the CDJ's grid */
    Q_INVOKABLE qreal waveMs(qreal beat) const { return m_wave.isNull() ? 0.0 : m_wave->beatMs(beat); }
    Q_INVOKABLE qreal waveBeat(qreal ms) const { return m_wave.isNull() ? 0.0 : m_wave->beatAt(ms); }
    /** where the song is NOW, in ms: smooth between the beats - for a page that asks every frame */
    Q_INVOKABLE qreal wavePosMs();
    /** the beat it is in now, 1 = the first (0: no song) */
    Q_INVOKABLE int beatNow();
    /** the bar a beat is in, as the page's barOf() counts them */
    Q_INVOKABLE int barOf(int beat) const;

    /** "Dennis Ferrer - Hey Hey (Riva Starr Remix)" -> "Hey Hey" */
    static QString shortName(const QString &title);

    /* ---- TrackManager's side ---- */
    /** this lane shows that song (null: none). The same song again: what is new in it */
    void show(const TrackSong::Ptr &song);
    TrackSong::Ptr song() const { return m_song; }

signals:
    void waveChanged();
    void deckChanged();
    void playingChanged();
    void rateChanged();

private:
    const QElapsedTimer *m_time;
    TrackSong::Ptr m_song;
    // what the page was told last
    QString m_title, m_short;
    int m_player = 0, m_beats = 0, m_downbeat = 0;
    QVariantList m_markers;
    bool m_playing = false;
    qreal m_rate = 1.0;
    TrackWaveData::Ptr m_wave;
};

#endif // TRACKDECK_H
