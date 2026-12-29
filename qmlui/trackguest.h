/*
  Q Light Controller Plus
  trackguest.h

  TRACK_APP_GAMES_R733: the guests of a game, and what they can not reach. The phone's own page (/track) has no login: a closed network, his own choice.
  A guest's phone comes on that network to play, so it gets a door of its own:

    - /play?<key> is a page with the game and nothing else, /play/ws?<key> its web socket. That socket knows four words (trackphoneguest.cpp: sit, move,
      act, leave), and none of them goes near remoteCommand(): there is nothing else to ask for
    - the key is eight letters by dice, new for every game, and dead when that game is over
    - a phone that has come in at /play gets nothing else from this server: not /track, not QLC+'s own pages, not their web socket (webaccess:
      trackguestdoor.h asks at() before anything else). For two hours after it was last heard, or until the app starts again
    - his own phones are not guests: a phone that has had /track open since the app started stays his, also when it opens a game

  Licensed under the Apache License, Version 2.0 (the "License"), as the rest of QLC+: http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKGUEST_H
#define TRACKGUEST_H

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QStringList>
#include <QVariantMap>
#include <QHash>
#include <QSet>

#include "trackqr.h"

class TrackGuests
{
public:
    enum { StaysMs = 2 * 3600 * 1000 };
    static TrackGuests &self()
    {
        static TrackGuests one;
        return one;
    }

    /* ---- a game ---- */
    void open()
    {
        static const char letters[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
        m_key.clear();
        for (int i = 0; i < 8; i++)
            m_key += QLatin1Char(letters[QRandomGenerator::system()->bounded(int(sizeof(letters)) - 1)]);
        m_card.clear();
    }
    void close()
    {
        m_key.clear();
        m_card.clear();
    }
    bool knows(const QString &key) const { return m_key.isEmpty() == false && key == m_key; }
    QString key() const { return m_key; }
    /** what the desk and his phone show: { key, url, size, bits: the code's rows, 0 and 1 } */
    QVariantMap card()
    {
        if (m_card.isEmpty() && m_key.isEmpty() == false)
        {
            const QString url = QStringLiteral("http://%1:%2/play?%3").arg(address()).arg(port()).arg(m_key);
            const TrackQr code(url.toLatin1().toStdString());
            m_card.insert(QStringLiteral("key"), m_key);
            m_card.insert(QStringLiteral("url"), url);
            m_card.insert(QStringLiteral("size"), code.size());
            m_card.insert(QStringLiteral("bits"), QString::fromStdString(code.bits()));
        }
        return m_card;
    }

    /* ---- the door. Asked for every request, before anything else is looked at: "" go on as ever, "page" the game's page, "ws" its web socket, "no" ---- */
    QString at(const QString &path, const QString &query, const QString &from)
    {
        const QString who = plain(from);
        const bool page = path == QLatin1String("/play") || path == QLatin1String("/play/"), socket = path == QLatin1String("/play/ws");
        if (page || socket)
        {
            const bool good = knows(query.left(8));
            if (m_own.contains(who) == false)                // (an old key too: somebody else's picture of the code)
                m_guests.insert(who, now());
            return page ? QStringLiteral("page") : good ? QStringLiteral("ws") : QStringLiteral("no");       // (an old key's page says that the game is over)
        }
        const auto it = m_guests.constFind(who);
        if (it != m_guests.constEnd())
        {
            if (now() - it.value() < StaysMs)
                return QStringLiteral("no");
            m_guests.erase(it);
        }
        if (path == QLatin1String("/track") || path == QLatin1String("/track/") || path == QLatin1String("/qlcplusWS"))
            m_own.insert(who);
        return QString();
    }

private:
    TrackGuests() { m_clock.start(); }
    qint64 now() const { return m_clock.elapsed(); }
    static QString plain(const QString &from) { return from.startsWith(QLatin1String("::ffff:"), Qt::CaseInsensitive) ? from.mid(7) : from; }
    static int port()
    {
        const QStringList all = QCoreApplication::arguments();
        for (const QString &word : { QStringLiteral("-wp"), QStringLiteral("--wp"), QStringLiteral("--web-port") })
        {
            const int i = int(all.indexOf(word));
            const int n = i >= 0 ? all.value(i + 1).toInt() : 0;
            if (n > 0)
                return n;
        }
        return 9999;                                         // webaccessbase.cpp's own
    }
    /** this computer's address on the network the phones are on: where one of his is, else the likeliest */
    QString address() const
    {
        QString best = QStringLiteral("127.0.0.1");
        int most = -1;
        const QList<QNetworkInterface> all = QNetworkInterface::allInterfaces();
        for (const QNetworkInterface &card : all)
        {
            const QNetworkInterface::InterfaceFlags f = card.flags();
            if (f.testFlag(QNetworkInterface::IsUp) == false || f.testFlag(QNetworkInterface::IsRunning) == false || f.testFlag(QNetworkInterface::IsLoopBack))
                continue;
            const QString name = card.humanReadableName().toLower();
            bool made = f.testFlag(QNetworkInterface::IsPointToPoint);
            for (const char *word : { "virtual", "vethernet", "vmware", "vbox", "hyper-v", "docker", "vpn", "tailscale", "zerotier", "bluetooth" })
                made = made || name.contains(QLatin1String(word));
            const QList<QNetworkAddressEntry> entries = card.addressEntries();
            for (const QNetworkAddressEntry &entry : entries)
            {
                const QHostAddress ip = entry.ip();
                if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.isLinkLocal() || ip.isLoopback())
                    continue;
                int good = made ? 0 : 10;
                for (const QString &own : m_own)
                    if (ip.toString() != own && QHostAddress(own).isLoopback() == false && QHostAddress(own).isInSubnet(ip, entry.prefixLength()))
                        good = 100;
                if (good < 100 && ip.isInSubnet(QHostAddress(QStringLiteral("192.168.0.0")), 16))
                    good += 2;
                if (good > most)
                {
                    most = good;
                    best = ip.toString();
                }
            }
        }
        return best;
    }

    QElapsedTimer m_clock;
    QString m_key;
    QVariantMap m_card;
    QHash<QString, qint64> m_guests;     // an address that has come in with a key -> last heard
    QSet<QString> m_own;                 // ... that has had /track open
};

#endif // TRACKGUEST_H
