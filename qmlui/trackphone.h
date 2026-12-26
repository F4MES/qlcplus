/*
  Q Light Controller Plus
  trackphone.h

  TRACK_APP_CONTROL_PHONE_R713 (Tobias 12-25: "Skal bestemt have control på telefonen også"): the door CONTROL on the
  phone comes through. The page (track_remote.html) plays the same calls as the desk's card; what lies between them is
  Wi-Fi, and this is where that is dealt with:
    - a line says when the finger did it, on this app's own clock (the page works the difference out from the answers).
      A hit, a touch or a throw older than 150 ms is not played any more; letting go always counts, however late
    - every finger that holds has a number (the number of the line it began with) and is named ten times a second.
      600 ms without its name and it lets go; a line about a finger that is gone does nothing, so it never starts again
    - several phones: each holds by itself, a pad is let go when the last one leaves it
  The answer is short: the clock, what moves, what has just begun, and the state only when it is another one than the
  phone has. Lines and answers: r23/phone/WIRE.md (and the page's own end, "Ctl" in track_remote.html).

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKPHONE_H
#define TRACKPHONE_H

#include <QElapsedTimer>
#include <QStringList>
#include <QVariant>
#include <QPointer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QHash>
#include <QList>

class TrackEngine;

class TrackPhone : public QObject
{
    Q_OBJECT

public:
    explicit TrackPhone(TrackEngine *engine, QObject *parent = nullptr);

    /** "c|<phone>|<number>|<when>|<version>|<what>|<args>" from the web socket; the answer goes back to that phone only */
    QString line(const QString &text);

private slots:
    void changed();
    void hit(const QString &type, bool loop, int ms);
    void wave(qreal x, qreal y, qreal x2, qreal y2, int ms, bool loop);
    void poured(const QString &colour, qreal x, qreal y, qreal reach, int ms);
    void spotsFull();
    void burst(const QString &what, qreal x, qreal y, int ms);
    void watch();

private:
    struct Hold
    {
        quint32 press = 0;               // the line it began with
        qint64 heard = 0, said = 0;      // when the phone last named it; when the engine was last told
        bool began = true;               // the engine knows of it (a touch that came too late begins with the next place)
        qreal x = 0.0, y = 0.0;
        // TRACK_APP_CONTROL_PHONE3_R714: page 3's (trackphone3.cpp)
        qreal x2 = 0.0, y2 = 0.0;        // TWO FINGERS: the second one's place
        qint64 behind = 0;               // its newest place came too late to be played: since then it waits for a fresher one
        int finger = -1;                 // the engine's number for it
        qint64 placed = 0, told = 0;     // TRACK_APP_PUSH_R716: when it was at its newest place, and at the newest one the engine knows
        QString play;                    // the key it went down under
    };
    struct Phone
    {
        qint64 heard = 0;
        quint32 seen = 0;                // the events it has had
        QHash<QString, Hold> holds;
    };
    struct Event { quint32 number; qint64 at; QString text; };

    void carryOut(Phone &phone, quint32 number, int late, const QString &what, const QStringList &a);
    void press(const QString &key, bool down, bool quiet, int late);
    void surface(Phone &phone, const QString &key, quint32 number, int late, const QStringList &a);
    void stands(const QString &key, bool on, bool held);
    void letGo(const QString &key, const Hold &hold);
    void again(const QString &key, const Hold &hold);
    bool heldByOthers(const Phone *phone, const QString &key) const;
    void onlyMine(const Phone &phone, const QString &key);
    bool isPad(const QString &key) const;
    bool isPlace(const QString &key) const;
    void happened(QChar kind, const QString &rest);
    QString state();
    QString answer(Phone &phone, quint32 number, uint version);
    // TRACK_APP_CONTROL_PHONE3_R714: page 3, TWO FINGERS and the strip NEXT (trackphone3.cpp)
    bool carryHands(Phone &phone, quint32 number, int late, const QString &what, const QStringList &a);
    Hold &holdHand(Phone &phone, const QString &key, quint32 number, bool began);
    void sayHand(const QString &key, const Hold &hold, int phase, int late);
    void moveHand(const QString &key, Hold &hold, const QVariantList &points, int late);
    void pairOrPull(Phone &phone, const QString &key, int phase, int late);
    void behindHand(const QString &key, Hold &hold, qint64 now);
    void liftHand(Phone &phone, const QString &key, const QStringList &a, int late);         // TRACK_APP_PUSH_R716
    bool letGoHand(const QString &key, const Hold &hold);
    bool againHand(const QString &key, const Hold &hold);
    int freeFinger() const;
    void looks(const QString &what);
    void night(int phase, int late);     // TRACK_APP_MIDNIGHT_R717
    void white(int phase, int late);     // TRACK_APP_WHITE_R718
    QString stateHands() const;
    QString movingHands() const;
    QString placesHands() const;

    QPointer<TrackEngine> m_engine;
    QElapsedTimer m_clock;               // the clock the phones reckon with
    QTimer m_watch;
    qint64 m_watched = 0;
    QHash<QString, Phone> m_phones;
    QList<Event> m_events;
    quint32 m_happened = 0;
    QString m_state;
    uint m_version = 0;
    qint64 m_stateMs = -1000;
    bool m_changed = true;
};

#endif
