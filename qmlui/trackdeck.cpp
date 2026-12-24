/*
  Q Light Controller Plus
  trackdeck.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QRegularExpression>
#include <algorithm>
#include <cmath>

#include "trackdeck.h"

/*********************************************************************
 * TRACK_APP_MIXVIEW_R704: one song on one player
 *********************************************************************/

void TrackSong::place(const QJsonObject &obj, double now)
{
    if (m_wave.isNull())
        return;
    const int beat = qMax(1, obj.value(QStringLiteral("beat")).toInt());
    m_playing = obj.value(QStringLiteral("playing")).toBool(true);
    const double bpm = obj.value(QStringLiteral("bpm")).toDouble(), length = m_wave->beatLength(beat);
    if (bpm > 20.0 && bpm < 400.0)
        m_clock.setRate(now, bpm * length / 60000.0);
    setSpeed(bpm, beat, now);
    if (obj.contains(QStringLiteral("ms")))
        m_clock.place(now, obj.value(QStringLiteral("ms")).toDouble(), m_playing, length, true);
    else if (m_playing)
        m_clock.alive(now);
    else
        m_clock.stop(now);
}

void TrackSong::setSpeed(double bpm, int beat, double now)
{
    if (m_wave.isNull() || bpm <= 20.0 || bpm >= 400.0)
        return;
    // the grid's ms are whole numbers: a beat's length over thirty-two of them is true to a 1/15000
    const int last = int(m_wave->m_grid.count()), a = qMax(1, qMin(last - 1, beat - 16)), z = qMin(last, a + 32);
    const double rate = z > a ? bpm * (m_wave->beatMs(z) - m_wave->beatMs(a)) / (z - a) / 60000.0 : 0.0;
    if (rate < 0.5 || rate > 2.0)
        return;                              // a platter braking or let go: the page keeps the speed before it
    const double dt = now - m_rateAt;
    m_rate = m_rateAt < 0.0 || dt > 5000.0 ? rate : m_rate + (rate - m_rate) * (1.0 - std::exp(-qMax(0.0, dt) / 400.0));
    m_rateAt = now;
}

void TrackSong::setFlags(const QVariantList &flags)
{
    QVariantList list = flags;
    std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("beat")).toInt() < b.toMap().value(QStringLiteral("beat")).toInt();
    });
    // the same flags with another decimal of energy are the same flags: the page keeps the ones it has drawn
    bool same = list.count() == m_flags.count();
    for (int i = 0; i < list.count() && same; i++)
    {
        const QVariantMap a = list.at(i).toMap(), b = m_flags.at(i).toMap();
        for (const QString &key : { QStringLiteral("beat"), QStringLiteral("type"), QStringLiteral("own") })
            same = same && a.value(key) == b.value(key);
    }
    if (same == false)
        m_flags = list;
}

/*********************************************************************
 * TRACK_APP_MIXVIEW_R704: a lane
 *********************************************************************/

TrackDeck::TrackDeck(const QElapsedTimer *time, QObject *parent)
    : QObject(parent)
    , m_time(time)
{
}

void TrackDeck::show(const TrackSong::Ptr &song)
{
    m_song = song;
    static const TrackSong none;
    const TrackSong &s = song.isNull() ? none : *song;
    const int player = song.isNull() ? 0 : s.m_player;

    // everything first, then the signals: a binding that asks for one thing must not find the old song in another
    const bool deck = m_title != s.m_title || m_player != player || m_beats != s.m_beats
                   || m_downbeat != s.m_downbeat || m_markers != s.m_flags;
    const bool wave = m_wave != s.m_wave;
    const bool run = m_playing != s.m_playing;
    const bool speed = std::fabs(m_rate - s.m_rate) > 0.0002;
    if (deck)
    {
        if (m_title != s.m_title)
            m_short = shortName(s.m_title);
        m_title = s.m_title;
        m_player = player;
        m_beats = s.m_beats;
        m_downbeat = s.m_downbeat;
        m_markers = s.m_flags;
    }
    if (wave)
        m_wave = s.m_wave;
    if (run)
        m_playing = s.m_playing;
    if (speed)
        m_rate = s.m_rate;

    if (speed)
        emit rateChanged();
    if (deck)
        emit deckChanged();
    if (wave)
        emit waveChanged();
    if (run)
        emit playingChanged();
}

qreal TrackDeck::wavePosMs()
{
    if (m_song.isNull() || m_wave.isNull() || m_song->m_clock.known() == false)
        return 0.0;
    return qMin(m_song->m_clock.at(m_time->nsecsElapsed() / 1.0e6), double(m_wave->lengthMs()));
}

int TrackDeck::beatNow()
{
    if (m_song.isNull() || m_wave.isNull() || m_song->m_clock.known() == false)
        return 0;
    // a hair over: the clock may stand a ms or two before the beat it is said to be on
    return qBound(1, int(std::floor(m_wave->beatAt(wavePosMs()) + 0.02)), qMax(1, m_beats));
}

int TrackDeck::barOf(int beat) const
{
    return qMax(1, int(std::floor((beat - 1 - m_downbeat) / 4.0)) + 1);
}

QString TrackDeck::shortName(const QString &title)
{
    // rekordbox: "Artist - Title (Mix)", and a line break now and then
    QString s = title.simplified();
    static const QRegularExpression bracket(QStringLiteral("\\s*(\\([^()]*\\)|\\[[^\\[\\]]*\\])"));
    static const QRegularExpression version(QStringLiteral(
        "\\b(mix|edit|remix|version|rework|bootleg|remaster(ed)?|dub|instrumental)\\W*$"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression plain(QStringLiteral(
        "^(original|extended|radio|club|dub|instrumental|vip|main|short|long|intro|clean|dirty|full)( (mix|edit|version|cut))+$"),
        QRegularExpression::CaseInsensitiveOption);
    QStringList parts = s.split(QStringLiteral(" - "), Qt::SkipEmptyParts);
    // " - Extended Mix" at the end says the same as "(Extended Mix)" - but "Artist - Final Edit" is a name
    while (parts.count() > 2 && version.match(QString(parts.last()).remove(bracket)).hasMatch())
        parts.removeLast();
    if (parts.count() == 2 && plain.match(parts.last()).hasMatch())
        return shortName(parts.first());     // no artist at all: "Song - Extended Mix"
    if (parts.count() > 1)
        parts.removeFirst();                 // the artist
    if (parts.isEmpty() == false)
        s = parts.join(QStringLiteral(" - ")).trimmed();
    // every bracket and every guest, as long as a name is left
    static const QRegularExpression guest(QStringLiteral("\\s+(feat|ft|featuring)\\b\\.?\\s.*$"), QRegularExpression::CaseInsensitiveOption);
    for (int i = 0; i < 6; i++)
    {
        const QString cut = QString(s).remove(bracket).simplified();
        if (cut.isEmpty() || cut == s)
            break;
        s = cut;
    }
    const QString alone = QString(s).remove(guest).trimmed();
    return alone.isEmpty() ? s : alone;
}
