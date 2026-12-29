/*
  Q Light Controller Plus - TRACK
  trackliveapp.cpp

  See trackliveapp.h (TRACK_APP_LIVE_R732).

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

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QStringList>

#include "trackbridge.h"
#include "tracklive.h"
#include "trackliveapp.h"

namespace
{
const int kEveryMs = 75 * 1000;          // GitHub answers sixty questions an hour from one address without a login, and the whole bar has one
const int kQuietMs = 5 * 60 * 1000;      // with SHOW OFF, and at its other door (which is five minutes behind as it is)
const int kLimitedMs = 15 * 60 * 1000;
const int kMostBytes = 65536;
const double kNone = std::numeric_limits<double>::quiet_NaN();
}

/*********************************************************************
 * The question
 *********************************************************************/

void TrackLiveFetch::ask(const QString &program, const QStringList &arguments)
{
    stop();
    QProcess *p = new QProcess(this);
    m_proc = p;
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus how) {
        if (p != m_proc)
            return;
        QByteArray rest = p->readAllStandardOutput(), etag;
        int status = 0;
        // the headers, a proxy's own before them
        while (how == QProcess::NormalExit && code == 0 && rest.startsWith("HTTP/"))
        {
            qsizetype end = rest.indexOf("\r\n\r\n"), skip = 4;
            if (end < 0)
            {
                end = rest.indexOf("\n\n");
                skip = 2;
            }
            if (end < 0)
                break;
            const QList<QByteArray> lines = rest.left(end).split('\n');
            status = lines.first().simplified().split(' ').value(1).toInt();
            etag.clear();
            for (const QByteArray &line : lines)
                if (line.toLower().startsWith("etag:"))
                    etag = line.mid(5).trimmed();
            rest = rest.mid(end + skip);
        }
        done(status, etag, rest);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (p == m_proc && e == QProcess::FailedToStart)
            done(0, QByteArray(), QByteArray());
    });
    // (curl ends by itself after 20 s; should it not)
    QTimer::singleShot(30000, p, [p]() { p->kill(); });
    p->setStandardInputFile(QProcess::nullDevice());
    p->start(program, arguments);
}

void TrackLiveFetch::done(int status, const QByteArray &etag, const QByteArray &body)
{
    m_proc->deleteLater();
    m_proc = nullptr;
    emit answered(status, etag, body);
}

void TrackLiveFetch::stop()
{
    if (m_proc == nullptr)
        return;
    QProcess *p = m_proc;
    m_proc = nullptr;
    p->disconnect(this);
    p->kill();
    p->waitForFinished(2000);
    delete p;
}

/*********************************************************************
 * The switch
 *********************************************************************/

TrackLiveApp::TrackLiveApp(const QString &root, const QString &logDir, const QString &curl, const QString &round, QObject *parent)
    : QObject(parent)
    , m_root(root)
    , m_logDir(logDir)
    , m_curl(curl)
    , m_fetch(new TrackLiveFetch)
{
    m_fetch->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_fetch, &QObject::deleteLater);
    connect(this, &TrackLiveApp::ask, m_fetch, &TrackLiveFetch::ask);
    connect(m_fetch, &TrackLiveFetch::answered, this, &TrackLiveApp::answered);
    m_round = round.mid(1).toInt();
    m_timer.setInterval(2000);           // (is it time to ask?)
    connect(&m_timer, &QTimer::timeout, this, &TrackLiveApp::check);
    // "from the next bar" goes when the bar has been
    m_watch.setInterval(500);
    connect(&m_watch, &QTimer::timeout, this, [this]() {
        if (TrackLive::numbers().fresh.load())
            return;
        m_watch.stop();
        emit changed();
    });
}

TrackLiveApp::~TrackLiveApp()
{
    if (m_thread.isRunning())
    {
        QMetaObject::invokeMethod(m_fetch, "stop", Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait(5000);
    }
    else
        delete m_fetch;
}

QString TrackLiveApp::file(const char *name) const { return QDir(m_root).filePath(QString::fromLatin1(name)); }

QByteArray TrackLiveApp::load(const char *name) const
{
    QFile f(file(name));
    return m_root.isEmpty() == false && f.open(QIODevice::ReadOnly) ? f.read(kMostBytes + 1) : QByteArray();
}

void TrackLiveApp::save(const char *name, const QByteArray &what) const
{
    if (m_root.isEmpty())
        return;
    if (what.isEmpty())
    {
        QFile::remove(file(name));
        return;
    }
    // (not QSaveFile: it waits for the disk, and this is the page's thread. Half a file would only be a file that is not read)
    const QString fresh = file(name) + QStringLiteral(".new");
    QFile f(fresh);
    if (f.open(QIODevice::WriteOnly) == false || f.write(what) != what.size())
        return;
    f.close();
    QFile::remove(file(name));
    QFile::rename(fresh, file(name));
}

void TrackLiveApp::log(const QString &what) const { TrackBridge::writeLog(m_logDir, QStringLiteral("live tuning: ") + what); }

void TrackLiveApp::start()
{
    m_dropped = load("live-dropped.txt").trimmed().toInt();
    if (m_root.isEmpty() == false && load("live-on.txt").trimmed() != "off")
        setOn(true);
}

void TrackLiveApp::setOn(bool on)
{
    if (on == m_on)
        return;
    m_on = on;
    m_silent.clear();
    m_etag.clear();
    m_limited = 0;
    m_told = false;
    log(on ? QStringLiteral("ON") : QStringLiteral("OFF - every number as built"));
    save("live-on.txt", on ? "on" : "off");
    if (on)
    {
        m_number = m_none = 0;
        m_asked = 0;
        m_said.clear();
        const QByteArray kept = load("live-last.json");      // (a crash, an UPDATE, a switch turned off and on: what it had, before anybody answers)
        if (kept.isEmpty() == false)
            read(kept, true);
        if (m_thread.isRunning() == false)
            m_thread.start(QThread::LowPriority);
        m_timer.start();
        QTimer::singleShot(0, this, &TrackLiveApp::check);
    }
    else
    {
        m_timer.stop();
        asBuilt();
    }
    emit changed();
}

void TrackLiveApp::backToNormal()
{
    if (m_on == false || m_number <= 0)
        return;
    m_dropped = m_number;
    save("live-dropped.txt", QByteArray::number(m_dropped));
    log(QStringLiteral("BACK TO NORMAL - what came up to change %1 is dropped").arg(m_dropped));
    asBuilt();
    emit changed();
}

void TrackLiveApp::asBuilt()
{
    TrackLive::Numbers &n = TrackLive::numbers();
    for (std::atomic<double> &want : n.want)
        want.store(kNone);
    n.fresh.store(true);
    m_watch.start();
}

int TrackLiveApp::count() const
{
    int set = 0;
    for (const std::atomic<double> &want : TrackLive::numbers().want)
        set += std::isnan(want.load()) ? 0 : 1;
    return set;
}

QString TrackLiveApp::note() const
{
    if (m_on == false)
        return tr("The light is changed from outside while the show runs. Off: nothing is fetched, everything is as built.");
    const QString dot = QStringLiteral("  \u00B7  ");
    const int set = count();
    QString s = set > 0 ? (set == 1 ? tr("The light is tuned: 1 number") : tr("The light is tuned: %1 numbers").arg(set)) + dot + tr("change %1").arg(m_number)
                              + (m_at.isEmpty() ? QString() : dot + m_at)
              : m_told || m_number > 0 ? tr("Nothing is tuned, everything is as built") : tr("Nothing is tuned") + dot + tr("asking");
    if (TrackLive::numbers().fresh.load())
        s += dot + tr("comes on the next bar");
    if (m_silent.isEmpty() == false)
        s += dot + tr("no answer since %1").arg(m_silent);
    return s;
}

/*********************************************************************
 * The file
 *********************************************************************/

void TrackLiveApp::check()
{
    if (m_on == false)
        return;
    if (m_asks)
        return;                          // the last one is still out
    const qint64 now = QDateTime::currentMSecsSinceEpoch(), since = now - m_asked;
    const bool other = now < m_limited;
    bool ok = false;
    const int test = qEnvironmentVariableIntValue("QLC_TRACK_LIVE_EVERY_MS", &ok);       // (tests)
    const int every = ok && test > 0 ? test : other || TrackLive::numbers().show.load() == false ? kQuietMs : kEveryMs;
    if (since >= 0 && since < every)
        return;
    m_asked = now;
    m_asks = true;
    m_other = other;
    QString url = qEnvironmentVariable("QLC_TRACK_LIVE_URL");          // (tests)
    if (url.isEmpty())
        url = m_other ? QStringLiteral("https://raw.githubusercontent.com/F4MES/qlcplus/track-live/live.json")
                      : QStringLiteral("https://api.github.com/repos/F4MES/qlcplus/contents/live.json?ref=track-live");
    QStringList a;
    a << QStringLiteral("-sSi") << QStringLiteral("--max-time") << QStringLiteral("20") << QStringLiteral("--max-filesize") << QString::number(kMostBytes)
      << QStringLiteral("-A") << QStringLiteral("track-app-live") << QStringLiteral("-H") << QStringLiteral("Accept: application/vnd.github.raw+json");
    if (m_etag.isEmpty() == false && m_other == false)
        a << QStringLiteral("-H") << QStringLiteral("If-None-Match: ") + QString::fromLatin1(m_etag);
    emit ask(m_curl, a << url);
}

void TrackLiveApp::answered(int status, const QByteArray &etag, const QByteArray &body)
{
    m_asks = false;
    if (m_on == false)
        return;
    const bool there = status == 200 || status == 304 || status == 404;
    if (status == 403 || status == 429)
    {
        // (the other door does not count in the sixty: it is asked once in five minutes meanwhile)
        if (m_other == false)
            log(QStringLiteral("GitHub has answered enough for now (%1) - its other door for 15 minutes").arg(status));
        m_limited = QDateTime::currentMSecsSinceEpoch() + kLimitedMs;
    }
    else if (there == false && m_silent.isEmpty())
    {
        m_silent = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
        log(QStringLiteral("no answer (%1) - what is on stays").arg(status));
    }
    if (there)
    {
        if (m_silent.isEmpty() == false)
            log(QStringLiteral("answers again"));
        m_silent.clear();
        m_told = true;
    }
    m_none = status == 404 ? m_none + 1 : 0;
    if (m_none == 2 && (m_number > 0 || m_dropped > 0))
    {
        log(QStringLiteral("there is no file any more - everything as built"));
        m_number = m_dropped = 0;        // (a new one begins at 1)
        m_said.clear();
        m_etag.clear();
        for (const char *name : { "live-last.json", "live-dropped.txt" })
            save(name, QByteArray());
        asBuilt();
    }
    if (status == 200 && read(body, false) && m_other == false)
        m_etag = etag;                   // (a file that could not be read is asked for whole again)
    emit changed();
}

bool TrackLiveApp::read(const QByteArray &body, bool kept)
{
    // everything is looked at before anything is changed
    const auto no = [&](const QString &why) {
        if (body != m_said)              // (once)
            log(why + QStringLiteral(" - what is on stays"));
        m_said = body;
        return false;
    };
    if (body.size() > kMostBytes)
        return no(QStringLiteral("a file that is too big"));
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &error);
    const QJsonObject o = doc.object(), set = o.value(QStringLiteral("set")).toObject();
    const double n = o.value(QStringLiteral("n")).toDouble(0.0);
    if (error.error != QJsonParseError::NoError || o.value(QStringLiteral("set")).isObject() == false || n < 1.0 || n > 1000000.0)
        return no(QStringLiteral("not a file of ours (%1)").arg(error.errorString()));
    const int number = int(n);
    if (number < m_number || (number == m_number && body == m_said))
        return true;                     // an older copy, or the same one
    m_said = body;
    TrackLive::Numbers &live = TrackLive::numbers();
    QStringList said;
    for (auto it = set.constBegin(); it != set.constEnd(); ++it)
        if (TrackLive::find(it.key().toUtf8().constData()) < 0)
            said << QStringLiteral("%1 is not known here").arg(it.key().left(40));
    bool turns = false;
    for (int i = 0; i < TrackLive::Count; i++)
    {
        const QString name = QString::fromLatin1(trackLiveRows[i].name);
        const double was = live.want[i].load();
        double v = kNone;
        const QJsonValue given = set.value(name);
        if (given.isUndefined() == false)
        {
            const QJsonArray pair = given.toArray();
            const QJsonValue value = given.isArray() ? pair.at(0) : given;
            const double from = given.isArray() ? pair.at(1).toDouble(n) : n;
            const double built = given.isArray() ? pair.at(2).toDouble(0.0) : 0.0;
            if (from <= double(m_dropped) || (built > 0.0 && double(m_round) >= built))
                v = kNone;               // dropped by BACK TO NORMAL, or in the code by now
            else if (value.isDouble() && TrackLive::fits(i, value.toDouble()))
                v = value.toDouble();
            else
            {
                said << QStringLiteral("%1 may not be that").arg(name);
                v = was;
            }
        }
        if (std::isnan(v) && std::isnan(was))
            continue;
        if (std::isnan(v) == false && std::isnan(was) == false && std::fabs(v - was) < 1e-12)
            continue;
        said << QStringLiteral("%1 %2").arg(name, std::isnan(v) ? QStringLiteral("as built") : QString::number(v));
        live.want[i].store(v);
        turns = true;
    }
    m_number = number;
    live.number.store(number);
    if (kept == false)
        save("live-last.json", body);
    const QDateTime came = kept ? QFileInfo(file("live-last.json")).lastModified() : QDateTime::currentDateTime();
    m_at = QLocale::c().toString(came, QStringLiteral("d MMM HH:mm"));
    if (turns)
    {
        live.fresh.store(true);
        m_watch.start();
    }
    log(QStringLiteral("change %1%2: %3").arg(number).arg(kept ? QStringLiteral(" (kept)") : QString(), said.isEmpty() ? QStringLiteral("nothing new") : said.join(QStringLiteral(", "))));
    return true;
}
