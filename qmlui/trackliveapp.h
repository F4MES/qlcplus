/*
  Q Light Controller Plus - TRACK
  trackliveapp.h

  TRACK_APP_LIVE_R732: LIVE TUNING (SETTINGS > SYSTEM). One small file is read from GitHub, every 75 seconds with SHOW ON and every five minutes without; the
  numbers in it that tracklive.h has a row for take hold on the next bar line. Nothing starts again.

      { "n": 7, "at": "2026-12-31 23:41", "set": { "bars.speed": [0.7, 7], "bars.kick": [0.5, 3, 735] } }

  n: the change's number, one up each time; a value has the number it was set with, and may have the release it is built into: R735 and what comes after
  it do not take it once more. BACK TO NORMAL drops every value up to the newest, for good; what comes after it counts again. A name that is not there: that
  number is as built. No network, half a file, an unknown name, a value out of its bounds: what was there stays. An older file than the one it has: not
  read (GitHub's other door is up to five minutes behind). No file at all, twice running: nothing is tuned.
  The switch is on in an installed TRACK until he turns it off, and stays as he left it; the numbers hold over the nights, a crash and an UPDATE, network or
  not. Off: nothing is asked for.

  curl.exe asks, as the update does, but from a thread of its own: Windows takes its time to start a program, and neither the page nor the light waits.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef TRACKLIVEAPP_H
#define TRACKLIVEAPP_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>

class QProcess;

/** One question at a time, on its own thread */
class TrackLiveFetch : public QObject
{
    Q_OBJECT

public slots:
    void ask(const QString &program, const QStringList &arguments);
    void stop();

signals:
    /** status: HTTP's, 0 no answer */
    void answered(int status, const QByteArray &etag, const QByteArray &body);

private:
    void done(int status, const QByteArray &etag, const QByteArray &body);
    QProcess *m_proc = nullptr;
};

class TrackLiveApp : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool on READ on NOTIFY changed)
    /** how many numbers are not as built */
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int number READ number NOTIFY changed)
    Q_PROPERTY(QString note READ note NOTIFY changed)

public:
    /** root: the installed TRACK's folder ("" - off as it comes, and nothing is kept over a restart). round: "R731", the release this build is */
    TrackLiveApp(const QString &root, const QString &logDir, const QString &curl, const QString &round, QObject *parent = nullptr);
    ~TrackLiveApp();

    /** The switch as he left it, and the last file: before the light begins */
    void start();

    bool on() const { return m_on; }
    int count() const;
    int number() const { return m_number; }
    QString note() const;

    Q_INVOKABLE void setOn(bool on);
    Q_INVOKABLE void backToNormal();

signals:
    void changed();
    void ask(const QString &program, const QStringList &arguments);

private:
    void check();
    void answered(int status, const QByteArray &etag, const QByteArray &body);
    /** false: not a file of ours, nothing was changed */
    bool read(const QByteArray &body, bool kept);
    void asBuilt();
    QString file(const char *name) const;
    QByteArray load(const char *name) const;
    void save(const char *name, const QByteArray &what) const;
    void log(const QString &what) const;

    QString m_root, m_logDir, m_curl;
    QThread m_thread;
    TrackLiveFetch *m_fetch;
    QTimer m_timer, m_watch;
    bool m_on = false, m_asks = false, m_told = false;
    int m_number = 0, m_dropped = 0, m_round = 0, m_none = 0;
    qint64 m_asked = 0;                  // when the last question went out
    qint64 m_limited = 0;                // GitHub has had enough of us until then: its other door
    bool m_other = false;                // the question that is out goes there
    QByteArray m_etag, m_said;
    QString m_at, m_silent;              // the last change came, and no answer since
};

#endif
