/*
  Q Light Controller Plus
  trackphoneguest.cpp

  TRACK_APP_GAMES_R733: a guest's four words (trackguest.h). The web server asks guestAt() about every request and gives guestLine() what comes in on a
  game's own web socket. Nothing in here calls remoteCommand(), and a line that is not one of the four does nothing.

    "<phone>|s"        he is there (and sits down at a free end)          "<phone>|m|<0 .. 1000>"   where his finger is
    "<phone>|a|<ms>"   he throws, or hits: his own time, 0 = too early    "<phone>|q"               he leaves
  The answer is the game as a page draws it, JSON; {"state":"over"} when that key is dead.

  Licensed under the Apache License, Version 2.0 (the "License"), as the rest of QLC+: http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include "trackmanager.h"
#include "trackengine.h"
#include "trackguest.h"

QString TrackManager::guestAt(const QString &path, const QString &query, const QString &from)
{
    return TrackGuests::self().at(path, query, from);
}

QString TrackManager::guestLine(const QString &key, const QString &line)
{
    const QString over = QStringLiteral("{\"state\":\"over\"}");
    if (m_engine == nullptr || TrackGuests::self().knows(key) == false || line.size() > 48)
        return over;
    const QStringList a = line.split(QLatin1Char('|'));
    const QString phone = a.value(0), what = a.value(1);
    if (phone.size() < 4 || phone.size() > 16)
        return over;
    for (const QChar c : phone)
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z')) == false && (c >= QLatin1Char('0') && c <= QLatin1Char('9')) == false)
            return over;
    if (what == QLatin1String("q"))
    {
        m_engine->controlGameLeave(phone);
        return over;
    }
    const int seat = m_engine->controlGameSit(phone);
    bool ok = false;
    const int n = a.value(2).toInt(&ok);
    if (what == QLatin1String("m") && ok)
        m_engine->controlGameDo(phone, qBound(0, n, 1000) / 1000.0, 0);
    else if (what == QLatin1String("a") && ok)
        m_engine->controlGameDo(phone, qBound(0, n, 60000), 1);
    else if (what == QLatin1String("s"))
        m_engine->controlGameDo(phone, -1.0, 0);
    else
        return over;
    const QVariantMap m = m_engine->controlGame();
    if (m.isEmpty())
        return over;
    QJsonObject o;
    for (auto it = m.constBegin(); it != m.constEnd(); ++it)
        if (it.value().typeId() == QMetaType::QString)
            o.insert(it.key(), it.value().toString());
        else if (it.value().canConvert<double>())
            o.insert(it.key(), qRound(it.value().toDouble() * 10000.0) / 10000.0);
    o.insert(QStringLiteral("seat"), seat);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}
