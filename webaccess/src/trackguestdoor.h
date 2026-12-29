/*
  Q Light Controller Plus
  trackguestdoor.h

  TRACK_APP_GAMES_R733: the web server's side of a guest's phone (qmlui/trackguest.h says who is one, and what for). Asked first of all, for every
  request and every line of a web socket:

    - /play is the game's page, /play/ws its web socket. A socket that came in there is marked, is on no list of ours (it is told nothing but the
      answers to its own lines), and all it says goes to TrackManager::guestLine() - never to remoteCommand(), never to QLC+'s own commands
    - whatever else a guest's phone asks for: 403

  Without TRACK (no "trackRemote") all of it is as if it were not here.

  Licensed under the Apache License, Version 2.0 (the "License"), as the rest of QLC+: http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKGUESTDOOR_H
#define TRACKGUESTDOOR_H

#include <QCoreApplication>
#include <QVariant>
#include <QObject>
#include <QString>
#include <QFile>
#include <QUrl>

#include "qhttprequest.h"
#include "qhttpresponse.h"
#include "qhttpconnection.h"

#define TRACK_GUEST_KEY "trackGuest"

inline QObject *trackGuestObject()
{
    return QCoreApplication::instance() != nullptr ? QCoreApplication::instance()->property("trackRemote").value<QObject *>() : nullptr;
}

inline void trackGuestAnswer(QHttpResponse *resp, int code, const QByteArray &body)
{
    resp->setHeader("Content-Type", "text/html; charset=utf-8");
    resp->setHeader("Content-Length", QString::number(body.size()));
    resp->setHeader("Cache-Control", "no-store");
    resp->writeHead(code);
    resp->end(body);
}

/** True: it is answered, nothing else looks at it */
inline bool trackGuestRequest(QHttpRequest *req, QHttpResponse *resp)
{
    QObject *track = trackGuestObject();
    if (track == nullptr || req == nullptr || resp == nullptr)
        return false;
    const QUrl url = req->url();
    QString what;
    if (QMetaObject::invokeMethod(track, "guestAt", Qt::DirectConnection, Q_RETURN_ARG(QString, what), Q_ARG(QString, url.path()), Q_ARG(QString, url.query()),
                                  Q_ARG(QString, req->remoteAddress())) == false || what.isEmpty())
        return false;
    if (what == QLatin1String("page"))
    {
        QFile page(QStringLiteral(":/track_game.html"));
        if (page.open(QIODevice::ReadOnly))
            trackGuestAnswer(resp, 200, page.readAll());
        else
            trackGuestAnswer(resp, 404, QByteArray("Not found"));
        return true;
    }
    QHttpConnection *conn = what == QLatin1String("ws") && req->header(QStringLiteral("upgrade")).compare(QLatin1String("websocket"), Qt::CaseInsensitive) == 0
                          ? resp->enableWebSocket() : nullptr;
    if (conn != nullptr)
        conn->setProperty(TRACK_GUEST_KEY, url.query().left(8));
    else
        trackGuestAnswer(resp, 403, QByteArray("<!DOCTYPE html><meta name=viewport content=\"width=device-width\"><body style=\"background:#0a0a0d;color:#fff;font:600 20px system-ui;"
                                               "text-align:center;padding-top:30vh\">This phone is a guest in the game."));
    return true;
}

/** True: it was a guest's socket. Its key may be dead by now: then it hears that the game is over, and no more */
inline bool trackGuestLine(QHttpConnection *conn, const QString &line)
{
    const QVariant key = conn != nullptr ? conn->property(TRACK_GUEST_KEY) : QVariant();
    if (key.isValid() == false)
        return false;
    QString reply;
    QObject *track = trackGuestObject();
    if (track != nullptr)
        QMetaObject::invokeMethod(track, "guestLine", Qt::DirectConnection, Q_RETURN_ARG(QString, reply), Q_ARG(QString, key.toString()), Q_ARG(QString, line));
    if (reply.isEmpty() == false)
        conn->webSocketWrite(reply);
    return true;
}

#endif // TRACKGUESTDOOR_H
