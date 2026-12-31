/*
  Q Light Controller Plus
  trackmanager.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QJsonDocument>
#include <QFile>                    // R474_UPDATE_INC: update-qlc's state.json
#include <QCoreApplication>         // R459_RM_APPINC
static QObject *trackAppObject();          // TRACK_APP_PHONE_R549 (with the update, below)
#include <QProcess>                 // R465_BLT_LIVE_INC
#include <QDesktopServices>         // R468_START_BLT_INC
#include <QStandardPaths>           // R468_START_BLT_INC2: bltShortcut()'s Windows branch
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QUrl>
#include <QJsonObject>
#include <QJsonArray>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QQuickView>
#include <QStringList>
#include <QSettings>
#include <QRandomGenerator>
#include <QDebug>

#include "trackmanager.h"
#include "trackphone.h"           // TRACK_APP_CONTROL_PHONE_R713
#include "trackengine.h"
#include "inputoutputmap.h"          // R486_MI_INC: MIDI LEARN hears the inputs
#include "inputpatch.h"
#include "ioplugincache.h"           // TRACK_APP_MIDI_R571
#include <functional>
#include <QElapsedTimer>             // TRACK_APP_STOODSTILL_R725
#include <QTimer>
#include <QPointerEvent>
#include <QPointer>
void r599InstallDevFilter(std::function<void()> hit);   // TRACK_APP_MIDIHEAL_R599 (the end of this file)
#include <string>
#include <vector>
#include <QSysInfo>
// TRACK_APP_OWNMIDI_R623: TRACK's own MIDI input (the code is at the end of this file)
namespace r623 {
struct Port
{
    std::wstring name;
    int state = 0;                       // 0 not open, 1 open, 2 Windows refused it
    unsigned err = 0;
    unsigned long long msgs = 0;
    bool present = false;
    bool virt = false;                   // a loopback / network port: no controller
};
struct Msg
{
    int port = 0;
    unsigned char status = 0;
    unsigned char d1 = 0;
    unsigned char d2 = 0;
};
bool isVirtual(const std::wstring &name);
bool available();
void start(std::function<void()> wake);
void stop();
std::vector<Port> ports();
std::vector<Msg> take();
unsigned serial();
void reopen();
void askUsb();
std::wstring usb();
std::wstring service();
void fakeList(const std::vector<std::wstring> &names);
void fakeMsg(int port, int status, int d1, int d2);
}
#include "qlcioplugin.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include <QQmlContext>
#include <QDateTime>
#include "functionparent.h"
#include "mastertimer.h"
#include "function.h"
#include "doc.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "scene.h"
#include <QRegularExpression>
#include <algorithm>
#include <cmath>                   // R450_TT_CMATH

#define TRACK_INTENSITY_ATTR 0

static int tmSnapBar(int beat);

/** TRACK_APP_STOODSTILL_R725: on 12-26 from 23:09 to 00:00 nine beats came 1 to 2 s late and the ones after them at once: this thread, that
 *  draws the page and steps the light, had been busy with something, and nothing said with what. A clock that looks every 200 ms: later than
 *  0.6 s = a line in the log, with where and how long before it he last touched the page */
class TrackStoodStill : public QObject
{
public:
    TrackStoodStill(QObject *parent, const std::function<void(const QString &)> &say) : QObject(parent), m_say(say)
    {
        m_since.start();
        m_touch.start();
        m_timer.setInterval(200);
        connect(&m_timer, &QTimer::timeout, this, [this]() {
            const qint64 ms = m_since.restart();
            if (ms > 600)
                m_say(QStringLiteral("sig:stood-still:%1:touch:%2:%3:%4").arg(ms).arg(m_at.x()).arg(m_at.y()).arg(m_touched ? m_touch.elapsed() - ms : -1));
        });
        m_timer.start();
        if (QCoreApplication::instance() != nullptr)
            QCoreApplication::instance()->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::TouchBegin || event->type() == QEvent::MouseButtonPress)
        {
            const QPointerEvent *p = static_cast<const QPointerEvent *>(event);
            if (p->pointCount() > 0)
                m_at = p->points().first().globalPosition().toPoint();
            m_touch.restart();
            m_touched = true;
        }
        return false;
    }

private:
    std::function<void(const QString &)> m_say;
    QElapsedTimer m_since, m_touch;
    QTimer m_timer;
    QPoint m_at;
    bool m_touched = false;
};

TrackManager::TrackManager(QQuickView *view, Doc *doc, QObject *parent)
    : QObject(parent)
    , m_view(view)
    , m_doc(doc)
    , m_server(nullptr)
    , m_port(TRACK_DEFAULT_PORT)
    , m_bpm(0)
    , m_beatCount(0)
    , m_currentBeat(0)
    , m_playing(false)
    , m_trackTimeMs(0)
    , m_durationMs(0)
    , m_analysedState(QStringLiteral("normal"))
    , m_autoRun(false)
    , m_quantize(1)
    , m_bpmLow(TRACK_DEFAULT_BPM_LOW)
    , m_bpmHigh(TRACK_DEFAULT_BPM_HIGH)
    , m_energyTrim(100)
    , m_liveBpm(0)
{
    m_slotNames << tr("Laser Bars") << tr("Position") << tr("Animation")
                << tr("Strobes") << tr("Moving Heads") << tr("Colors");

    for (int i = 0; i < TRACK_SLOT_COUNT; i++)
    {
        m_slotFolders << QString();
        // chases follow the section tempo by default, movement does not
        m_slotSpeed << (i != 1 && i != 5);
    }

    QSettings settings;
    QVariant var;

    var = settings.value(SETTINGS_TRACK_PORT);        // R201_RESTORE_BOUNDS
    if (var.isValid() && var.toInt() > 0 && var.toInt() <= 65535) m_port = var.toInt();
    var = settings.value(SETTINGS_TRACK_BPMLOW);
    if (var.isValid() && var.toInt() > 0 && var.toInt() <= 300) m_bpmLow = var.toInt();
    var = settings.value(SETTINGS_TRACK_BPMHIGH);
    if (var.isValid() && var.toInt() > 0 && var.toInt() <= 300) m_bpmHigh = var.toInt();
    // R380_ENERGY_ZERO: ENERGY starts at 0 % every time - not last night's,
    // not the crash's - the start scene until the slider comes up
    m_energyTrim = 0;
    var = settings.value(SETTINGS_TRACK_QUANTIZE);
    if (var.isValid()) m_quantize = qBound(1, var.toInt(), 32);

    m_roleMode = true;
    m_colorCursor = 0;
    m_lastColorBar = -1;
    m_lastEngineBeat = -1;
    m_lastSecStart = -1;                  // R168_SECTION_INIT
    m_lastSecEnd = -1;
    m_movePick = Function::invalidId();
    for (int i = 0; i < TRACK_ROLE_COUNT; i++)
        m_roleFunctions.append(QList<quint32>());

    loadSettingsMaps();
    loadRoles();

    m_lastPosMs = 0;
    m_linkStale = false;
    m_markersManual = false;
    m_waveTime.start();                   // TRACK_APP_LIVEDECK_R702
    m_waveWait.setSingleShot(true);
    connect(&m_waveWait, &QTimer::timeout, this, [this]() {
        if (m_wave.isNull() || m_wave->m_wait == false)
            return;
        m_waveSent = false;              // an older reader: the next song does not wait
        m_wave->m_wait = false;
        emit waveChanged();
    });
    // TRACK_APP_MIXVIEW_R704: the two lanes, and what can change who is in them
    m_mixTop = new TrackDeck(&m_waveTime, this);
    m_mixBottom = new TrackDeck(&m_waveTime, this);
    m_mixShown = settings.value(QStringLiteral("trackengine/mix-view"), true).toBool();
    m_waveStyle = settings.value(QStringLiteral("trackengine/wave-style"), 1).toInt() == 2 ? 2 : 1;
    m_mixTimer.setSingleShot(true);
    connect(&m_mixTimer, &QTimer::timeout, this, &TrackManager::mixUpdate);
    connect(this, &TrackManager::mixChanged, this, &TrackManager::mixUpdate);
    connect(this, &TrackManager::linkChanged, this, &TrackManager::mixUpdate);
    connect(this, &TrackManager::testTrackChanged, this, &TrackManager::mixUpdate);
    connect(this, &TrackManager::markersChanged, this, [this]() {
        if (m_songLight.isNull())
            return;                      // (a flag he moves on the song the light follows moves in its lane)
        m_songLight->setFlags(m_markers);
        mixShow(m_songLight);
    });
    connect(this, &TrackManager::aiChanged, this, [this]() {
        for (auto it = m_songs.constBegin(); it != m_songs.constEnd(); ++it)
            if (it.value() != m_songLight)
            {
                mixFlags(it.value());
                mixShow(it.value());
            }
    });
    m_mixing = false;
    m_dropKick = settings.value(SETTINGS_TRACK_DROPKICK, 0.55).toDouble();
    m_breakKick = settings.value(SETTINGS_TRACK_BREAKKICK, 0.30).toDouble();
    m_dropKick = qBound(0.30, m_dropKick, 0.90);      // R201_KICK_BOUNDS
    m_breakKick = qBound(0.05, m_breakKick, qMin(0.50, m_dropKick - 0.10));   // R202_KICK_GAP
    m_lastPosMs = 0;
    m_linkStale = false;
    m_engine = new TrackEngine(m_doc, this);
    new TrackStoodStill(this, [this](const QString &line) { if (m_engine != nullptr) m_engine->stoodStill(line); });      // TRACK_APP_STOODSTILL_R725
    // TRACK_APP_KEEP_R596: after a crash ENERGY is where it stood (R380's 0 is for a clean start)
    if (m_engine->r596KeptEnergy() > 0)
        m_energyTrim = m_engine->r596KeptEnergy();
    // TRACK_APP_NUDGESAVE_R703: every tap on a flag's arrow was a message, a save of the reader's whole cache and a
    // line of training data. The light and the page take each tap at once; the reader hears of a row of taps once
    m_nudgeSave.setSingleShot(true);
    m_nudgeSave.setInterval(1000);
    connect(&m_nudgeSave, &QTimer::timeout, this, [this]() { sendMarkers(true); });
    if (QCoreApplication::instance() != nullptr)
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() { nudgeDone(); });
    m_phantomTimer.setSingleShot(true);  // TRACK_APP_LOOP_R571
    m_phantomTimer.setInterval(70);
    connect(&m_phantomTimer, &QTimer::timeout, this, [this]() {
        if (m_phantomObj.isEmpty())
            return;
        const QJsonObject o = m_phantomObj;
        m_phantomObj = QJsonObject();
        m_phantomPass = true;            // nothing said it never was: it plays, late
        handlePosition(o);
        m_phantomPass = false;
    });
    // R459_RM_REG: QLC's web server finds the phone remote's door here (it
    // does not link to the Track code)
    if (QCoreApplication::instance() != nullptr)
        QCoreApplication::instance()->setProperty("trackRemote", QVariant::fromValue<QObject *>(this));
    midiInit();                          // R486_MI_INIT: MIDI LEARN listens (track_runtime/midimap.inc.cpp)
    // R474_UPDATE_START: a newer rig build? Every 30 min, the first look 20 s after the start
    QTimer::singleShot(20000, this, &TrackManager::updateCheck);
    m_updateTimer.setInterval(30 * 60 * 1000);
    connect(&m_updateTimer, &QTimer::timeout, this, &TrackManager::updateCheck);
    m_updateTimer.start();
    // R475_UPDATE_START: an update running is watched by its files; a SHOW ON left by a crash is not the show
    m_updatePoll.setInterval(1000);
    connect(&m_updatePoll, &QTimer::timeout, this, &TrackManager::updatePoll);
    updateShowFlag();
    // R465_BLT_LIVE_START: is Beat Link Trigger running - now, and every 5 s
    connect(&m_bltProbeTimer, &QTimer::timeout, this, &TrackManager::probeBlt);
    m_bltProbeTimer.start(5000);
    QTimer::singleShot(0, this, &TrackManager::probeBlt);
    // R464_ZERO_AFTER: LAST TRACK over with ENERGY at 0 - the start scene, as a hand at 0
    connect(m_engine, &TrackEngine::lastTrackChanged, this, [this]() {
        const int st = m_engine != nullptr ? m_engine->lastTrack() : 0;
        if (st == 0 && m_lastStageSeen > 0 && m_autoRun && m_engine != nullptr && m_energyTrim == 0
            && m_engine->startScene() == false)
        {
            m_engine->setStartScene(true, true);
            m_startAuto = m_engine->startScene();
        }
        m_lastStageSeen = st;
    }, Qt::QueuedConnection);
    // ROOM (by clock, or a tap) is the ENERGY trim: one dial, not two
    connect(m_engine, &TrackEngine::roomChanged, this, &TrackManager::setEnergyTrim);
    connect(m_engine, &TrackEngine::controlEnergyShown, this, &TrackManager::energyChanged);     // TRACK_APP_CONTROL_R711
    // R184_START_SCENE_INIT: tonight's state, and the clock's ENERGY at once -
    // it used to arrive on the first beat, so SHOW ON before the music
    // started saw last night's slider
    m_showRanNight = QSettings().value(SETTINGS_TRACK_SHOWRAN).toString();   // R185_SHOWRAN_NIGHT
    // R185_START_AUTO_TRACK: however the start scene comes down - its tile,
    // release(), SHOW OFF - it is no longer the one SHOW ON put up
    connect(m_engine, &TrackEngine::liveChanged, this, [this]() {
        if (m_startAuto && m_engine->startScene() == false && m_engine->hitZero() == false)
            m_startAuto = false;   // R513_LIVE_HIT_ZERO_AUTO: DROP HIT has the room from ENERGY 0
    });
    // TRACK_APP_PAD_R561: count BLACKOUT being let go (the screen, the phone, a pad) - a MIDI pad whose release
    // got lost forgets its hold by it (midiButton). Only counts: the MIDI list is never touched from here
    connect(m_engine, &TrackEngine::liveChanged, this, [this]() {
        const bool b = m_engine->blackout();
        if (m_r561BoWas && b == false)
            m_r561BoOff++;
        m_r561BoWas = b;
    });
    m_engine->announceRoom();
    if (m_view != nullptr)
        m_view->rootContext()->setContextProperty("trackEngine", m_engine);

    m_server = new QTcpServer(this);
    connect(m_server, SIGNAL(newConnection()), this, SLOT(slotNewConnection()));
    restartServer();

    m_energyTimer.setInterval(200);
    connect(&m_energyTimer, SIGNAL(timeout()), this, SLOT(slotEnergyTick()));
    m_energyTimer.start();
}

TrackManager::~TrackManager()
{
    // R463_RM_FREE: the web server's door to the phone remote goes with us
    if (QCoreApplication::instance() != nullptr
        && QCoreApplication::instance()->property("trackRemote").value<QObject *>() == this)
        QCoreApplication::instance()->setProperty("trackRemote", QVariant());
    nudgeDone();                         // TRACK_APP_NUDGESAVE_R703
    stopLook();
    r623::stop();                        // TRACK_APP_OWNMIDI_R623: Windows' MIDI threads say nothing more to us
    if (m_server != nullptr)
        m_server->close();
}

QStringList TrackManager::stateNames()
{
    // intro and outro come from rekordbox' phrase analysis; the
    // engine runs them as quiet breaks at the ends of a track
    return QStringList() << QStringLiteral("normal")
                         << QStringLiteral("break")
                         << QStringLiteral("build")
                         << QStringLiteral("drop")
                         << QStringLiteral("intro")
                         << QStringLiteral("outro")
                         // a high groove / a drop with no build (BLT analysis 7): R169_DRIVE_STATE
                         << QStringLiteral("drive");
}

int TrackManager::slotCount() const { return TRACK_SLOT_COUNT; }

/*********************************************************************
 * Server
 *********************************************************************/

void TrackManager::restartServer()
{
    if (m_server == nullptr)
        return;
    if (m_server->isListening())
        m_server->close();

    if (m_server->listen(QHostAddress::Any, quint16(m_port)))
    {
        qDebug() << "[TrackManager] listening on port" << m_port;
        m_r588PortSaid = false;
    }
    else
    {
        // TRACK_APP_FIX_R588 (#80): the port was busy (the instance before this one still closing, another program
        // for a moment) and nothing tried again - the CDJ reader could never connect until a restart. Every 3 s
        if (m_r588PortSaid == false)
            qWarning() << "[TrackManager] cannot listen on" << m_port << m_server->errorString() << "- trying again";
        m_r588PortSaid = true;
        const int port = m_port;
        QTimer::singleShot(3000, this, [this, port]() {
            if (m_server != nullptr && m_server->isListening() == false && port == m_port)
                restartServer();
        });
    }
}

void TrackManager::r588MidiLetGo()
{
    // TRACK_APP_FIX_R588: the controller is gone (unplugged, a hub asleep, patched anew) - a pad it held (FLASH,
    // BLACKOUT, STUTTER) never sends its release, and the room stood in white or in the dark until someone found
    // the button on the screen. What it held is let go, as on a release
    for (int i = 0; i < m_midiMaps.count(); i++)
        if (m_midiMaps.at(i).armed)
            midiRelease(m_midiMaps[i]);
}

int TrackManager::listenPort() const { return m_port; }

void TrackManager::setListenPort(int port)
{
    if (port == m_port || port <= 0 || port > 65535)
        return;
    m_port = port;
    QSettings().setValue(SETTINGS_TRACK_PORT, m_port);
    restartServer();
    emit listenPortChanged();
}

bool TrackManager::connected() const { return m_clients.isEmpty() == false; }

void TrackManager::slotNewConnection()
{
    while (m_server->hasPendingConnections())
    {
        QTcpSocket *sock = m_server->nextPendingConnection();
        if (sock == nullptr)
            continue;
        // TRACK_APP_FIX_R590 (#56): a reader that comes back is asked for its cache list - the CACHE view (the phone,
        // SETUP) stayed "empty" or showed the old list until someone pressed REFRESH
        if (m_clients.isEmpty())
            QTimer::singleShot(800, this, [this]() { if (m_clients.isEmpty() == false) requestCache(); });
        m_clients.append(sock);
        m_buffers.insert(sock, QByteArray());
        // TRACK_APP_FIX_R595: the link's own rows in the night log. "The light froze mid-track" could not be told
        // from the log: a reader that dropped, positions that stopped and the 30 s watchdog left no line at all
        if (m_engine != nullptr)
            m_engine->noteLink(QStringLiteral("connect:%1").arg(m_clients.count()));
        connect(sock, SIGNAL(readyRead()), this, SLOT(slotReadyRead()));
        connect(sock, SIGNAL(disconnected()), this, SLOT(slotDisconnected()));
        forgetLinkState();                       // LINK_FORGET_FJ3: BLT starts afresh
        for (auto it = m_r588Markers.constBegin(); it != m_r588Markers.constEnd(); ++it)
            sock->write(it.value());             // TRACK_APP_FIX_R588 (#40): his corrections it never heard
        m_r588Markers.clear();
        emit connectedChanged();
    }
}

void TrackManager::forgetLinkState()
{
    // LINK_FORGET_FJ3_FN: what BLT had told us about the other decks
    const bool had = m_mixing || m_nextTitle.isEmpty() == false || m_nextMarkers.isEmpty() == false;
    m_mixReader = false;                     // TRACK_APP_MIXVIEW_R704
    m_mixing = false;
    m_nextTitle.clear();
    m_nextMarkers.clear();
    if (m_engine != nullptr)
    {
        m_engine->setMixing(false);
        m_engine->setNextKey(QString());
    }
    if (had)
        emit mixChanged();
}

void TrackManager::slotDisconnected()
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(sender());
    if (sock == nullptr)
        return;
    m_clients.removeAll(sock);
    m_buffers.remove(sock);
    sock->deleteLater();
    if (m_engine != nullptr)
        m_engine->noteLink(QStringLiteral("disconnect:%1").arg(m_clients.count()));   // TRACK_APP_FIX_R595

    // only the last client leaving is a broken link
    if (m_playing && m_clients.isEmpty() && m_linkStale == false && m_testTrack == false)   // R452_TT_STALE2
    {
        m_linkStale = true;
        emit linkChanged();
        if (m_engine != nullptr && m_autoRun && m_roleMode)   // R246_DISCONNECT_IDLE
        {
            m_lastEngineBeat = -1;
            m_engine->linkIdle();        // R463_LINK_IDLE_DISCONNECT
        }
    }
    // R187_MIX_ON_DISCONNECT: BLT forgets it was mixing when it reconnects
    // and only ever announces a mix starting - a mix that ended while it
    // was away held colour and calm for the whole next track
    if (m_clients.isEmpty())
    {
        forgetLinkState();                       // LINK_FORGET_FJ3_LAST
        m_cacheList.clear();                     // the editor's rows were BLT's
        m_cacheSerial++;                         // TRACK_APP_FIX_R590 (#62): the phone's copy goes with it
        emit cacheChanged();
    }
    emit connectedChanged();
}

void TrackManager::slotReadyRead()
{
    QTcpSocket *sock = qobject_cast<QTcpSocket *>(sender());
    if (sock == nullptr)
        return;
    m_r588Quiet = false;                 // TRACK_APP_FIX_R588 (#27): the reader speaks

    // out of the hash while we parse: handling a line may add or drop
    // a client, and that would move the buffers under us
    QByteArray buf = m_buffers.take(sock);
    buf.append(sock->readAll());
    if (buf.size() > 8 * 1024 * 1024)          // a client with no newlines
        buf.clear();

    // walk it once and cut it once: a packet of many lines otherwise
    // moves the rest of the buffer per line
    int start = 0, idx;
    QList<QByteArray> lines;             // R303_POS_BURST: cut first, then handle
    // TRACK_APP_MIXVIEW_R704: what the reader says of the OTHER deck is for the page alone. It is taken out here and
    // handled when everything else of this read is - so the light has its beat first, and the burst below sees the
    // very lines it saw before there were any
    QList<QByteArray> extras;
    int extrasOld = 0;                   // how many of them have a line behind them that was not one
    while ((idx = buf.indexOf('\n', start)) >= 0)
    {
        QByteArray line = buf.mid(start, idx - start).trimmed();
        start = idx + 1;
        if (line.isEmpty())
            continue;
        if (line.contains("\"evt\":\"mixpos\"") || line.contains("\"evt\":\"mixwave\""))
        {
            extras.append(line);
            continue;
        }
        extrasOld = int(extras.count());
        lines.append(line);
    }
    if (extras.isEmpty() == false)
        m_readMs = waveNow();            // when they came: the light's lines run first and take their time
    // a playing pos with a later, higher playing pos right behind it: skip it
    auto playingBeat = [](const QByteArray &l) -> int {
        if (l.contains("\"pos\"") == false)
            return -1;
        const QJsonObject o = QJsonDocument::fromJson(l).object();
        if (o.value(QStringLiteral("evt")).toString() != QStringLiteral("pos")
            || o.value(QStringLiteral("playing")).toBool(true) == false)
            return -1;
        return o.value(QStringLiteral("beat")).toInt();
    };
    for (int i = 0; i < lines.count(); i++)
    {
        if (i + 1 < lines.count())
        {
            const int here = playingBeat(lines.at(i));
            const int after = here > 0 ? playingBeat(lines.at(i + 1)) : -1;
            if (here > 0 && after > here                        // R305_POS_BURST_LANDING
                && ((here - 1 - m_downbeat) % 4 + 4) % 4 != 0
                && stateAtBeat(here) == stateAtBeat(after))
                continue;
        }
        handleLine(lines.at(i));
    }
    for (int i = 0; i < extras.count(); i++)
    {
        m_readOld = i < extrasOld;
        handleLine(extras.at(i));
    }
    m_readOld = false;
    if (start > 0)
        buf.remove(0, start);
    if (m_clients.contains(sock))
        m_buffers.insert(sock, buf);
}

/*********************************************************************
 * Protocol
 *********************************************************************/

void TrackManager::handleLine(const QByteArray &line)
{
    QJsonParseError err;
    QJsonDocument json = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || json.isObject() == false)
    {
        qWarning() << "[TrackManager] bad line from BLT:" << err.errorString()   // R207_BAD_LINE
                   << line.size() << "bytes";
        return;
    }

    QJsonObject obj = json.object();
    QString evt = obj.value(QStringLiteral("evt")).toString();

    // R450_TT_BLT: the test track plays - BLT's positions are not its; a real
    // track from BLT stops the test and plays
    if (m_testTrack && evt == QStringLiteral("pos"))
        return;
    if (m_testTrack && evt == QStringLiteral("track"))
        stopTestTrack();
    if (evt == QStringLiteral("track"))
        handleTrack(obj);
    else if (evt == QStringLiteral("pos"))
    {
        wavePlace(obj);                  // TRACK_APP_LIVEDECK_R702: before the engine's own filters, which it never sees
        handlePosition(obj);
        mixLightPlace(obj);              // TRACK_APP_MIXVIEW_R704
    }
    else if (evt == QStringLiteral("wave"))
        waveFrames(obj);
    else if (evt == QStringLiteral("mixwave"))
        mixWave(obj);                    // TRACK_APP_MIXVIEW_R704
    else if (evt == QStringLiteral("mixpos"))
        mixPlace(obj, m_readMs);
    else
        handleExtra(evt, obj);
}

void TrackManager::handleTrack(const QJsonObject &obj)
{
    // R526_AI_STORE: the track as BLT sent it (not the call below with the learnt set in place), so a
    // switch in SETUP > ADVANCED can read it again
    if (obj.contains(QStringLiteral("markersAi")) || obj.contains(QStringLiteral("analysisAi")) == false)
        m_aiTrackObj = obj;
    // R525_AI_PICK (Tobias 11-01, "Synes vi skal lave alle punkter"): BLT sends the sections learnt
    // from Time-line Live (markersAi - 84 % the same as Time-line on 61 tracks it never saw, ours 73 %)
    // beside its own. They are the track's flags unless trackengine/ai-sections says CLASSIC; hand-made
    // flags always win. The learnt set is final (no second pass): the call runs again with it in place.
    if (obj.value(QStringLiteral("manual")).toBool(false) == false
        && obj.value(QStringLiteral("markersAi")).toArray().count() >= 2
        && QSettings().value(QStringLiteral("trackengine/ai-sections"), true).toBool())
    {
        QJsonObject ai = obj;
        ai.insert(QStringLiteral("markers"), obj.value(QStringLiteral("markersAi")));
        ai.insert(QStringLiteral("analysis"), qMax(10, obj.value(QStringLiteral("analysisAi")).toInt(15)));
        ai.remove(QStringLiteral("markersAi"));
        ai.insert(QStringLiteral("aiPicked"), true);   // R528_AI_PICKED: the learnt set is the flags
        handleTrack(ai);
        return;
    }
    // R187_SAME_TRACK: the track that is playing, sent again - BLT resends
    // after every reconnect and when its shared functions are saved, and
    // (the same song from the OTHER deck is a new play, R188_TRACK_PLAYER -
    // R188_RESENT_COMMENT). That
    // reset the beat to 0 and restarted the engine mid-song: colour, cast
    // and moves thrown away, a drop landed a second time. Flags and
    // curves are still taken; the song's place and the engine are kept.
    // TRACK_APP_NUDGESAVE_R703: taps the reader has not heard of: they go to it before the title changes - and on the
    // same song (a deck that stands still, sent again) they stay on the page: the flags in this message are older
    const bool nudged = m_nudgeSave.isActive() && obj.value(QStringLiteral("title")).toString() == m_title
        && obj.value(QStringLiteral("beats")).toInt() == m_beatCount;
    nudgeDone();
    const bool resent = (m_playing || obj.value(QStringLiteral("reread")).toBool(false))   // R544_AI_RESEND
        && m_title.isEmpty() == false
        && obj.value(QStringLiteral("title")).toString() == m_title
        && obj.value(QStringLiteral("beats")).toInt() > 0
        && obj.value(QStringLiteral("beats")).toInt() == m_beatCount
        && (obj.value(QStringLiteral("player")).toInt(-1) < 0          // R188_TRACK_PLAYER_SAME
            || obj.value(QStringLiteral("player")).toInt(-1) == m_trackPlayer);
    m_trackPlayer = obj.value(QStringLiteral("player")).toInt(-1);
    m_title = obj.value(QStringLiteral("title")).toString();
    m_key = obj.value(QStringLiteral("key")).toString();      // "Am", "8A", "1m" - or nothing
    m_bpm = obj.value(QStringLiteral("bpm")).toDouble();
    m_beatCount = obj.value(QStringLiteral("beats")).toInt();
    // DOWNBEAT_R104_READ: where the track's first bar starts (0 = beat 1)
    m_downbeat = qBound(0, obj.value(QStringLiteral("downbeat")).toInt(0), 3);
    m_durationMs = obj.value(QStringLiteral("duration")).toInt();

    m_waveform.clear();
    QJsonArray wf = obj.value(QStringLiteral("waveform")).toArray();
    for (int i = 0; i < wf.count(); i++)
        m_waveform.append(wf.at(i).toInt());

    if (m_beatCount <= 0)
        m_beatCount = m_waveform.count();

    // the analysis curves, if BLT sends them (older BLT code does not)
    m_low.clear(); m_high.clear(); m_kick.clear();
    QJsonArray lowArr = obj.value(QStringLiteral("low")).toArray();
    for (int i = 0; i < lowArr.count(); i++) m_low.append(lowArr.at(i).toInt());
    QJsonArray highArr = obj.value(QStringLiteral("high")).toArray();
    for (int i = 0; i < highArr.count(); i++) m_high.append(highArr.at(i).toInt());
    QJsonArray kickArr = obj.value(QStringLiteral("kick")).toArray();
    for (int i = 0; i < kickArr.count(); i++) m_kick.append(kickArr.at(i).toInt());
    m_kickRaw.clear(); m_highRaw.clear();          // R323_RAW_PARSE
    QJsonArray kickRawArr = obj.value(QStringLiteral("kickRaw")).toArray();
    for (int i = 0; i < kickRawArr.count(); i++) m_kickRaw.append(kickRawArr.at(i).toInt());
    QJsonArray highRawArr = obj.value(QStringLiteral("highRaw")).toArray();
    for (int i = 0; i < highRawArr.count(); i++) m_highRaw.append(highRawArr.at(i).toInt());
    if (m_engine != nullptr)            // R356_TRACK_AUDIO: the silence, read ahead
        m_engine->setTrackAudio(m_waveform, m_kickRaw, m_highRaw);
    if (m_engine != nullptr)            // TRACK_APP_LEVELSTABS_R694: the sudden differences in level
        m_engine->setTrackJumps(obj.value(QStringLiteral("levelJump")).toArray().toVariantList());
    if (m_engine != nullptr)            // R357_FILLS: rekordbox' fill-ins
        m_engine->setTrackFills(obj.value(QStringLiteral("fills")).toArray().toVariantList());
    if (m_engine != nullptr)            // R358_RHYTHM: the mids and the highs' quarter-beat onsets
        m_engine->setTrackRhythm(obj.value(QStringLiteral("midRaw")).toArray().toVariantList(),
                                 obj.value(QStringLiteral("onsetHigh")).toArray().toVariantList());
    if (m_engine != nullptr)            // R359_PUMP: the fall between the kicks
        m_engine->setTrackPump(obj.value(QStringLiteral("pumpRaw")).toArray().toVariantList(),
                               obj.value(QStringLiteral("kickTail")).toArray().toVariantList(),
                               obj.value(QStringLiteral("kickBody")).toArray().toVariantList());
    if (m_engine != nullptr)            // R526_AI_EVENTS: the fine events - only with AI DETAILS on
        m_engine->setTrackEvents(aiDetails() ? obj.value(QStringLiteral("events")).toArray().toVariantList()
                                             : QVariantList());
    if (m_engine != nullptr)            // R528_AI_CONF: the learnt sections' certainty - only on the learnt set
        m_engine->setTrackConfidence(obj.value(QStringLiteral("aiPicked")).toBool(false)
                                     ? obj.value(QStringLiteral("aiConf")).toArray().toVariantList()
                                     : QVariantList());
    if (m_engine != nullptr)            // R461_ONSETS: the bass's and the mids' quarter-beat onsets
        m_engine->setTrackOnsets(obj.value(QStringLiteral("onsetLow")).toArray().toVariantList(),
                                 obj.value(QStringLiteral("onsetMid")).toArray().toVariantList());
    if (m_engine != nullptr)            // R493_A1_PARSE: genre tag, swing, the mids' stabs (r493 BLT)
        m_engine->setTrackGroove(obj.value(QStringLiteral("genre")).toString(),
                                 obj.value(QStringLiteral("swing")).toDouble(-1.0),
                                 obj.value(QStringLiteral("swing16")).toDouble(-1.0),
                                 obj.value(QStringLiteral("swing8")).toDouble(-1.0),
                                 obj.value(QStringLiteral("stabMid")).toArray().toVariantList());
    if (m_engine != nullptr)            // R521_ROLL32_PARSE: the off-32nds (r521 BLT)
        m_engine->setTrackOn32(obj.value(QStringLiteral("onset32")).toArray().toVariantList());
    if (m_engine != nullptr)            // R317_PUNCH: how hard, not how full
        m_engine->setTrackPunch(m_title,                // R318_PUNCH_TITLE: one entry per track
                                obj.value(QStringLiteral("kickRef")).toDouble(-1.0),
                                obj.value(QStringLiteral("lowRef")).toDouble(-1.0));

    const bool keepLocal = (resent || nudged) && m_markersManual;   // R213_KEEP_HAND_FLAGS, TRACK_APP_NUDGESAVE_R703
    // R529_AI_SET: the page's stripes - the learnt set's certainty, none when his flags stay (a resend)
    m_aiConf = (obj.value(QStringLiteral("aiPicked")).toBool(false) && keepLocal == false)
             ? obj.value(QStringLiteral("aiConf")).toArray().toVariantList() : QVariantList();
    if (keepLocal == false)
        m_markers.clear();
    QJsonArray mk = keepLocal ? QJsonArray() : obj.value(QStringLiteral("markers")).toArray();
    for (int i = 0; i < mk.count(); i++)
    {
        QJsonObject mo = mk.at(i).toObject();
        QVariantMap marker;
        marker.insert(QStringLiteral("beat"), mo.value(QStringLiteral("beat")).toInt());
        marker.insert(QStringLiteral("type"), mo.value(QStringLiteral("type")).toString());
        marker.insert(QStringLiteral("energy"),
                      mo.value(QStringLiteral("energy")).toDouble(-1.0));
        if (mo.value(QStringLiteral("own")).toBool(false))
            marker.insert(QStringLiteral("own"), true);   // TRACK_APP_LIVEDECK_R702: he set this one himself
        m_markers.append(marker);
    }

    // hand-made flags are the truth; a fresh analysis gets the second pass,
    // run once the flags are in, and what it changed goes back to BLT's
    // cache (as automatic)
    if (keepLocal)
    {
        fillMarkerEnergies(false);              // FJ2_KEEP_MEASURE: before they go back
        if (nudged == false)                    // (R703: those taps went a moment ago)
            sendMarkers(true);                  // R213_KEEP_HAND_SEND: BLT missed them
    }
    else
        m_markersManual = obj.value(QStringLiteral("manual")).toBool(false);
    // ANALYSIS10_NO_SECOND_PASS: BLT's analysis 10 is measured on the kick already
    if (m_markersManual == false && keepLocal == false
        && obj.value(QStringLiteral("analysis")).toInt(0) < 10 && refineMarkers())
    {
        // measure the new flags BEFORE the correction goes back to the
        // cache, or BLT stores a -1 and hands it straight back next time
        fillMarkerEnergies(false);
        sendMarkers(false);
    }
    // flags from the cache or from rekordbox without an energy get one
    // now, before the engine or the page reads them
    fillMarkerEnergies(false);

    if (resent == false)                 // R187_SAME_TRACK_KEEP
    {
        m_currentBeat = 0;
        m_trackTimeMs = 0;
        m_movePick = Function::invalidId();    // a new track picks afresh
        m_undo.clear();
        m_nudgeBeat = -1;
        m_waveClock.reset();             // TRACK_APP_LIVEDECK_R702: where it is comes with its first position
        m_waveBeat = -1;
        m_lastEngineBeat = -1;
        m_lastSecStart = -1;
        m_lastSecEnd = -1;
        m_loopTop = -1;                   // R235_DJ_LOOP_RESET
        m_jumpFrom = m_jumpTo = -100;
        m_phantomTimer.stop();            // TRACK_APP_LOOP_R571: the old track's held beat
        m_phantomObj = QJsonObject();
        m_lastJumpMs = 0;
        m_syncRealBeat = m_syncAhead = m_syncEarlyFor = -1;   // R472_SYNC_TRACK: the old track's beats
        m_syncLateSection = false;
        m_syncEarly.stop();
        m_syncLate.stop();
    }
    if (m_nextTitle == m_title)
    {
        m_nextTitle.clear();
        m_nextMarkers.clear();
        if (m_engine != nullptr) m_engine->setNextKey(QString());   // R202_NEXT_KEY
        emit mixChanged(); // the preview now belongs to the playing deck
    }
    if (resent == false && m_overrideState.isEmpty() == false)   // R296_OVERRIDE_NEW_TRACK
    {
        m_overrideState.clear();
        emit stateChanged();
    }
    if (m_engine != nullptr && resent == false)   // R187_SAME_TRACK_ENGINE
        m_engine->trackLoaded(m_title, m_key);

    qDebug() << "[TrackManager] track:" << m_title << m_beatCount << "beats,"
             << m_markers.count() << "markers";

    waveTrack();                         // TRACK_APP_LIVEDECK_R702
    mixTrack();                          // TRACK_APP_MIXVIEW_R704
    emit trackChanged();
    emit markersChanged();
    emit positionChanged();
    updateState();
}

void TrackManager::handlePosition(const QJsonObject &obj)
{
    int beat = obj.value(QStringLiteral("beat")).toInt();
    bool playing = obj.value(QStringLiteral("playing")).toBool(true);
    int timeMs = obj.value(QStringLiteral("time")).toInt();

    // the link is alive, even when it repeats itself
    // (the stamp keeps its old spelling: an earlier patch looks for it)
    m_lastPosMs = QDateTime::currentMSecsSinceEpoch();
    const qint64 now = m_lastPosMs;
    if (m_linkStale)
    {
        m_linkStale = false;
        emit linkChanged();
        if (m_engine != nullptr)
            m_engine->noteLink(QStringLiteral("back:pos"));   // TRACK_APP_FIX_R595
    }
    // R358_BRAKE: the deck's effective tempo from every status BLT sends,
    // before the repeats are dropped below - a brake happens between beats
    if (m_engine != nullptr && playing)
        m_engine->setDeckTempo(obj.value(QStringLiteral("bpm")).toDouble());
    // LAST_TRACK_FRESH_MIXER: must run before air/faders, even on a repeated beat
    if (m_engine != nullptr) {
        bool mixerTimeOk = false;
        const qint64 mixerTime = obj.value(QStringLiteral("mixerTime")).toVariant().toLongLong(&mixerTimeOk);
        m_engine->setDeckMixerTime(mixerTimeOk ? mixerTime : -1);
    }
    // R479_LAST_WHITE_AIR: the deck's on-air (only from a BLT that has seen a DJM), before
    // the repeats are dropped below - a fader pulled down repeats the beat it stood on
    if (m_engine != nullptr)
        m_engine->setDeckAir(obj.contains(QStringLiteral("air"))
                             ? (obj.value(QStringLiteral("air")).toBool(true) ? 1 : 0) : -1);
    // R484_LF_FADERS: how many players the DJM has on air - 0 is every fader down, LAST
    // TRACK's fallback (only from a BLT that has seen a DJM; a READ, nothing goes back)
    if (m_engine != nullptr)
        m_engine->setDeckFaders(obj.contains(QStringLiteral("faders"))
                                ? obj.value(QStringLiteral("faders")).toInt(1) : -1);
    // R187_LAGGING_BEAT_GUARD: BLT sends the beat twice - from the beat packet
    // and from the player's status, five times a second - and the status
    // lags: N, then N-1 a few ms later, then N again. Each of those ran a
    // full engine beat and the jump-back path: 862 times on 20 Sep, 16 of
    // them on a section boundary, where a drop landed twice in two styles.
    // A one-beat step back within 150 ms of a step forward is that echo; a
    // real jump back is repeated by every later status and gets through.
    // R472_SYNC_ECHO: ... or the beat before one the light ran early, BLT not having said it yet
    // (the window began at the early run: a status 150 ms after it got through as a jump back)
    if (playing && m_playing && beat == m_currentBeat - 1
        && (now - m_beatChangedMs < 150
            || (m_syncAhead > 0 && m_currentBeat == m_syncAhead && m_syncRealBeat != m_syncAhead)))
        return;
    // TRACK_APP_WIRELOG_R726: when the bridge sent this beat, and when it was here
    if (m_engine != nullptr && playing && beat != m_currentBeat)
        m_engine->r726Said(obj.value(QStringLiteral("at")).toDouble(), qreal(now));
    // TRACK_APP_FIX_R593 (#53): the deck's time is not part of the test. No reader sends it today, so 0 == 0 made
    // every status repeat a duplicate - and that is what keeps the loop's held phantom beat (R571, R586) from being
    // overtaken by the echo of the beat before it. A reader that sends the time would have broken both silently
    // TRACK_APP_DECKBEAT_R706: how long a beat is now, and does the deck say that it loops (but not where)
    const qreal r706Bpm = (m_posBpm > 20.0 && now - m_posBpmMs < 3000) ? m_posBpm : engineBpm();
    const qreal r706Len = r706Bpm > 20.0 ? 60000.0 / r706Bpm : 0.0;
    const bool r706Loops = playing && obj.value(QStringLiteral("looping")).toBool(false)
                        && obj.value(QStringLiteral("loop")).toArray().count() != 2;
    if (beat == m_currentBeat && playing == m_playing)
    {
        if (timeMs > 0)
            m_trackTimeMs = timeMs;
        syncSawBeat(beat);               // R470_SYNC_SEEN: a beat run early - BLT says it now
        if (m_engine != nullptr && playing)
            m_engine->r706Stands(beat, now, r706Len, r706Loops);
        return;
    }
    // TRACK_APP_CDJLOOP_R582 (Tobias 11-09, forslag 5): the deck says its loop itself (CDJ-3000, a helper that
    // reads it). From the loop's FIRST pass: the section it wraps is held (m_loopTop), and a beat past its end
    // is the loop's phantom - dropped, not played (the drop flag right after a looped build bar no longer lands
    // for a beat) and not held 70 ms. A deck that can say it and plays no loop: the R571 guess stands aside
    {
        m_cdjLoopOk = obj.value(QStringLiteral("loopOk")).toBool(false);
        m_cdjLooping = obj.value(QStringLiteral("looping")).toBool(false);   // TRACK_APP_NXS2LOOP_R586
        const QJsonArray lp = obj.value(QStringLiteral("loop")).toArray();
        if (m_cdjLoopOk && lp.count() == 2 && lp.at(0).toInt() > 0 && lp.at(1).toInt() >= lp.at(0).toInt())
        {
            m_cdjLoopFrom = lp.at(0).toInt();
            m_cdjLoopTo = lp.at(1).toInt();
        }
        else
        {
            m_cdjLoopFrom = -1;
            m_cdjLoopTo = -1;
        }
        if (m_cdjLoopTo > 0 && playing)
        {
            if (beat > m_cdjLoopTo && beat <= m_cdjLoopTo + 1)
                return;                  // the phantom past the loop's end - the deck jumps back
            if (beat >= m_cdjLoopFrom && beat <= m_cdjLoopTo)
                m_loopTop = qMax(m_loopTop, m_cdjLoopTo);
        }
    }
    // TRACK_APP_DECKBEAT_R706: a DJ loop of one beat, as a CDJ-2000NXS2 says it: the beat after it on the wrap, the loop's
    // own a status later. The music plays the loop's beat again, so does the light - and a roll on the last beat before a
    // drop does not land the drop
    if (m_engine != nullptr && m_phantomPass == false && playing && m_playing)
    {
        const int r706Again = m_engine->r706Wrap(beat, m_currentBeat, now, r706Len, r706Loops);
        if (r706Again >= 0)
        {
            m_phantomTimer.stop();
            m_phantomObj = QJsonObject();
            if (r706Again == 1)
            {
                m_beatChangedMs = now;
                m_lastEngineBeat = -1;
                runEngineSynced();
            }
            return;
        }
    }
    // TRACK_APP_LOOP_R571: a held beat past the loop's top - the jump (or a stop) drops it, anything
    // forward plays it first
    if (m_phantomPass == false && m_phantomObj.isEmpty() == false)
    {
        const int held = m_phantomObj.value(QStringLiteral("beat")).toInt();
        m_phantomTimer.stop();
        if (playing && beat >= held)
        {
            const QJsonObject o = m_phantomObj;
            m_phantomObj = QJsonObject();
            m_phantomPass = true;
            handlePosition(o);
            m_phantomPass = false;
            if (beat == held)
                return;                  // said again: played just now
        }
        else
            m_phantomObj = QJsonObject();   // the loop jumped (or the deck stopped): it never was
    }
    if (m_phantomPass == false && playing && m_playing && m_jumpFrom > 0 && (beat == m_jumpFrom + 1 || beat == m_jumpFrom)
        && m_cdjLoopOk == false          // TRACK_APP_CDJLOOP_R582: the deck says its loops - no guessed hold
        && (m_engine == nullptr || m_engine->r706NotLooping(r706Loops) == false)   // TRACK_APP_DECKBEAT_R706: let go - on time
        && beat == m_currentBeat + 1 && m_lastJumpMs > 0 && now - m_lastJumpMs < 24000)   // (the top: the first pass's
                                                                                             // phantom was the top)
    {
        m_phantomObj = obj;              // TRACK_APP_LOOP_R571: one past the loop's top - wait for its jump
        m_phantomTimer.start();
        return;
    }
    // TRACK_APP_NXS2LOOP_R586: the deck says it loops but not where (CDJ-2000NXS2) - a beat that would start the
    // next section while it loops is held as the loop's phantom from the FIRST pass: the jump back drops it, and if
    // the DJ let the loop go there it plays 70 ms late (as R571's hold after the first pass)
    if (m_phantomPass == false && playing && m_playing && m_cdjLooping && m_cdjLoopTo <= 0
        && beat == m_currentBeat + 1 && stateAtBeat(beat) != stateAtBeat(m_currentBeat))
    {
        m_phantomObj = obj;
        m_phantomTimer.start();
        return;
    }

    // R472_SYNC_UNSAID: a jump while a beat ran early that BLT never said (a DJ loop's end) -
    // the jump is from the beat BLT said, as the loop's checks read it
    if (beat != m_currentBeat && m_syncAhead > 0 && m_currentBeat == m_syncAhead
        && m_syncRealBeat > 0 && m_syncRealBeat != m_syncAhead)
    {
        // R475_SYNC_STAND: BLT still on the beat it said - a stop, a braking deck, not a jump:
        // the early beat stands (the light ticked that beat back, then the early one twice)
        if (beat == m_syncRealBeat)
            beat = m_currentBeat;
        else
            m_currentBeat = m_syncRealBeat;
    }
    // R235_DJ_LOOP_SEEN: the same short step back twice is a loop
    if (playing && m_playing && beat > 0 && beat < m_currentBeat && m_currentBeat - beat <= 32)
    {
        const bool again = qAbs(beat - m_jumpTo) <= 1 && qAbs(m_currentBeat - m_jumpFrom) <= 1;
        m_lastJumpMs = now;              // TRACK_APP_LOOP_R571
        m_loopAgain = again;             // TRACK_APP_LIVEDECK_R702: for the page only
        m_jumpTo = beat;
        m_jumpFrom = m_currentBeat;
        // R358_LOOP_FIRST: the first step back holds the section as well,
        // when it lands in a section of the kind it left, 16 beats at most.
        // Only the second jump did (R235): on 10-02 a 16-beat loop over an
        // inner flag of a drop (Timbaland 273) re-landed the drop with a new
        // colour on its first pass. A cue back into a build is another kind.
        const bool firstLoop = m_currentBeat - beat <= 16 && stateAtBeat(beat) == stateAtBeat(m_currentBeat);
        // TRACK_APP_FIX_R591 (#78): on a confirmed repeat the top is where it jumped from NOW - the first pass may
        // have played the deck's phantom beat past the loop, and the maximum kept that beat as the top for good: the
        // section after the loop then started a beat late (and a loop the DJ halves kept its old, longer top)
        m_loopTop = (again && m_cdjLoopTo <= 0) ? m_currentBeat
                  : ((again || firstLoop || m_cdjLoopTo > 0) ? qMax(m_loopTop, m_currentBeat) : -1);   // TRACK_APP_CDJLOOP_R582: the deck's loop
    }
    else if (m_loopTop > 0 && (beat > m_loopTop || beat < m_currentBeat || playing == false)
             && (m_cdjLoopTo <= 0 || beat < m_cdjLoopFrom || beat > m_cdjLoopTo || playing == false))   // TRACK_APP_CDJLOOP_R582
        m_loopTop = -1;                   // played past it, jumped away, or stopped
    // TRACK_APP_DECKBEAT_R706: said between two beats - a BEAT JUMP, a cue, a loop's own status. The music kept its beat
    // (12-05: in 87 of 96), so nothing plays here: the light goes on from there on the next beat
    const bool r706Cue = beat > 1 && stateAtBeat(beat) != stateAtBeat(beat - 1)
                      && (stateAtBeat(beat) != stateAtBeat(m_currentBeat) || qAbs(m_currentBeat - beat) > 32);
    const bool r706Quiet = m_engine != nullptr && playing && m_playing && m_phantomPass == false
                        && m_engine->r706Between(beat, m_currentBeat, now, r706Len, r706Loops, r706Cue);
    if (beat != m_currentBeat || (beat == m_syncAhead && m_syncRealBeat != m_syncAhead))   // R472_SYNC_SAID: BLT says the early one
        m_beatChangedMs = now;
    // R301_POS_BPM_READ: the deck's effective tempo (pitch included), if BLT sent it
    const qreal posBpm = obj.value(QStringLiteral("bpm")).toDouble();
    if (posBpm > 20.0 && posBpm < 400.0)
    {
        m_posBpm = posBpm;
        m_posBpmMs = now;
    }
    m_currentBeat = beat;
    // STOP_GRACE_R105_MARK: a stop starts the grace, a play ends it
    if (playing == false && m_playing)
        m_stopSinceMs = now;
    else if (playing)
        m_stopSinceMs = 0;
    m_playing = playing;
    m_trackTimeMs = timeMs;

    emit positionChanged();
    if (r706Quiet)                       // TRACK_APP_DECKBEAT_R706: the page is there at once, the light on the beat
    {
        m_syncRealBeat = beat;
        m_syncAhead = -1;
        m_syncEarly.stop();
        return;
    }
    if (m_engine != nullptr && playing && m_engine->r706Beat(beat, now))
        m_lastEngineBeat = -1;           // the music plays the light's last beat again
    m_syncInPos = true;                  // R472_SYNC_LOOK_POS: a section it turns waits for the beat
    updateState();
    m_syncInPos = false;
    runEngineSynced();                   // R470_SYNC_RUN: by SYNC's offset
}

/*********************************************************************
 * Sections
 *********************************************************************/

QString TrackManager::stateAtBeat(int beat) const
{
    QString state = QStringLiteral("normal");
    int bestBeat = -1;

    for (int i = 0; i < m_markers.count(); i++)
    {
        QVariantMap marker = m_markers.at(i).toMap();
        int mb = marker.value(QStringLiteral("beat")).toInt();
        if (mb <= beat && mb > bestBeat)
        {
            bestBeat = mb;
            state = marker.value(QStringLiteral("type")).toString();
        }
    }

    return state.isEmpty() ? QStringLiteral("normal") : state;
}

void TrackManager::updateState()
{
    if (m_engine) m_engine->savedTrackContext(m_title, m_markers, m_currentBeat); // SAVED_LOOKS_CONTEXT
    int beat = m_currentBeat;
    if (m_quantize > 1 && beat > m_downbeat)      // DOWNBEAT_R104_QUANT: the track's own grid
        beat = ((beat - 1 - m_downbeat) / m_quantize) * m_quantize + 1 + m_downbeat;

    QString state = stateAtBeat(beat);
    if (state == m_analysedState)
        return;

    m_analysedState = state;
    // R429_SECTION_ONCE (Tobias 10-11, after Soltauw: "automatisk gaar tilbage til
    // 'auto' naeste gang den rammer en aendring"): a SECTION press holds until
    // the analysis moves to its next section - then the page follows the
    // music again. Pressed what the music now became (DROP early, the drop
    // flag comes): let go without a second landing.
    // R479_PRESS_KEEP_HOLD (night review 10-17): a press in the last beats before a
    // flag is for the section that flag starts - an analysis change within two bars
    // of the press keeps it (once: the music's next section lets go, R429). Five
    // presses were let go 0.03-2.1 s after they were made. Pressed what the music
    // became: let go below, as before.
    if (m_overrideState.isEmpty() == false && m_overrideState != state && m_pressBeat >= 0
        && m_currentBeat >= m_pressBeat && m_currentBeat - m_pressBeat <= 8)
    {
        m_pressBeat = -1;                        // one change only: the next one lets go
        if (m_engine != nullptr)
            m_engine->noteSectionKeep(m_overrideState, state);
        emit stateChanged();
        return;                                  // his press stays on stage
    }
    const QString held = m_overrideState;
    if (held.isEmpty() == false)
    {
        if (m_engine != nullptr)
            m_engine->noteSectionRelease(held, state);
        m_overrideState.clear();
    }
    emit stateChanged();
    if (held.isEmpty() == false && held == state)
        return;                                  // already on stage

    if (m_autoRun && m_overrideState.isEmpty() && m_loopTop <= 0)   // R235_DJ_LOOP_LOOK
        applyLook();
}

QString TrackManager::currentState() const
{
    return m_overrideState.isEmpty() ? m_analysedState : m_overrideState;
}

QString TrackManager::overrideState() const { return m_overrideState; }

void TrackManager::setOverrideState(QString state)
{
    if (state == m_overrideState)
        return;
    if (state.isEmpty() == false && stateNames().contains(state) == false)
        return;

    m_overrideState = state;
    m_pressBeat = state.isEmpty() ? -1 : m_currentBeat;   // R479_PRESS_KEEP_BEAT: when he pressed
    if (m_engine != nullptr)                    // R335_SECTION_SIG: the press on the tracklog
        m_engine->noteSectionOverride(state, m_analysedState);
    emit stateChanged();

    if (m_autoRun)
        applyLook();
}

QString TrackManager::runningLook() const
{
    QStringList names;
    foreach (quint32 fid, m_runningFunctions)
    {
        Function *func = m_doc->function(fid);
        if (func != nullptr)
            names.append(func->name());
    }
    return names.isEmpty() ? tr("(nothing)") : names.join(" + ");
}

/*********************************************************************
 * Looks
 *********************************************************************/

QString TrackManager::mapKey(QString state, int slot) const
{
    return QString("%1/%2").arg(state).arg(slot);
}

quint32 TrackManager::resolveSlot(QString state, int slot) const
{
    if (lookRandom(state, slot))
    {
        QVariantList list = slotFunctions(slot);
        if (list.isEmpty())
            return Function::invalidId();
        int idx = int(QRandomGenerator::global()->bounded(list.count()));
        return list.at(idx).toMap().value(QStringLiteral("id")).toUInt();
    }

    return m_lookFunctions.value(mapKey(state, slot), Function::invalidId());
}

void TrackManager::applyLook()
{
    if (m_roleMode)
    {
        // The engine owns the output in role mode. Force a fresh decision
        // rather than waiting for the next beat.
        m_lastEngineBeat = -1;
        // R472_SYNC_LOOK_DEFER: the light later by SYNC - the section's first beat goes with
        // its beat, on the timer (it ran on BLT's time, ahead of every other beat)
        if (m_syncInPos && m_engine != nullptr && m_engine->syncOffset() > 0 && m_playing && m_linkStale == false)
        {
            m_syncLateSection = true;
            return;
        }
        runEngine(true);
        return;
    }

    stopLook();

    QString state = currentState();
    int division = stateDivision(state);

    for (int slot = 0; slot < TRACK_SLOT_COUNT; slot++)
    {
        quint32 fid = resolveSlot(state, slot);
        if (fid == Function::invalidId())
            continue;

        Function *func = m_doc->function(fid);
        if (func == nullptr)
            continue;

        // Passing the division as an overrideDuration with tempo type Beats
        // keeps Ableton Link as the single timing source: we only change how
        // many beats a step lasts, never the clock itself.
        if (division > 0 && slotFollowsSpeed(slot))
        {
            func->start(m_doc->masterTimer(), FunctionParent::track(), 0,
                        Function::defaultSpeed(), Function::defaultSpeed(),
                        uint(division), Function::Beats);
        }
        else
        {
            func->start(m_doc->masterTimer(), FunctionParent::track());
        }

        if (m_runningFunctions.contains(fid))
            continue;                        // one override per function, not per slot
        m_runningFunctions.append(fid);
        m_runningAttrIds.insert(fid,
            func->requestAttributeOverride(TRACK_INTENSITY_ATTR, appliedEnergy()));
    }

    qDebug() << "[TrackManager] look for" << state << "division" << division
             << ":" << runningLook();
    emit stateChanged();
}

void TrackManager::stopLook()
{
    stopAllRoles();

    foreach (quint32 fid, m_runningFunctions)
    {
        Function *func = m_doc->function(fid);
        if (func == nullptr)
            continue;

        int attr = m_runningAttrIds.value(fid, -1);
        if (attr >= 0)
            func->releaseAttributeOverride(attr);
        func->stop(FunctionParent::master());
    }

    m_runningFunctions.clear();
    m_runningAttrIds.clear();
}

void TrackManager::reroll()
{
    if (m_autoRun == false)
        return;
    // R187_REROLL_STALE: with the link quiet runEngine() holds the last
    // look - and after the START SCENE tile (the only caller) took the
    // picture down there is none: the room sat black for up to 30 s
    if (m_linkStale && m_roleMode && m_engine != nullptr)
    {
        m_lastEngineBeat = -1;           // R188_REROLL_BEAT: the link's return runs at once
        m_engine->linkIdle();            // R463_LINK_IDLE_REROLL
        return;
    }
    applyLook();
}

/*********************************************************************
 * Slots and folders
 *********************************************************************/

QString TrackManager::slotName(int slot) const
{
    if (slot < 0 || slot >= m_slotNames.count())
        return QString();
    return m_slotNames.at(slot);
}

QString TrackManager::slotFolder(int slot) const
{
    if (slot < 0 || slot >= m_slotFolders.count())
        return QString();
    return m_slotFolders.at(slot);
}

void TrackManager::setSlotFolder(int slot, QString folder)
{
    if (slot < 0 || slot >= m_slotFolders.count())
        return;
    m_slotFolders[slot] = folder;
    QSettings().setValue(SETTINGS_TRACK_SLOTDIRS, m_slotFolders.join('|'));
    emit looksChanged();
}

bool TrackManager::slotFollowsSpeed(int slot) const
{
    if (slot < 0 || slot >= m_slotSpeed.count())
        return false;
    return m_slotSpeed.at(slot);
}

void TrackManager::setSlotFollowsSpeed(int slot, bool follow)
{
    if (slot < 0 || slot >= m_slotSpeed.count())
        return;

    m_slotSpeed[slot] = follow;

    QStringList flags;
    for (int i = 0; i < m_slotSpeed.count(); i++)
        flags.append(m_slotSpeed.at(i) ? "1" : "0");
    QSettings().setValue(SETTINGS_TRACK_SLOTSPEED, flags.join(','));

    emit looksChanged();
}

QVariantList TrackManager::folderList() const
{
    QVariantList list;
    QStringList seen;

    QVariantMap all;
    all.insert(QStringLiteral("name"), tr("(all functions)"));
    all.insert(QStringLiteral("path"), QString());
    list.append(all);

    if (m_doc == nullptr)
        return list;

    foreach (Function *func, m_doc->functions())
    {
        if (func == nullptr || func->isVisible() == false
            || func->path(true).startsWith(QStringLiteral("AUTO Programs/Steps"))
            || func->path(true).startsWith(QStringLiteral("Light Rider/System")))   // R300_LR_SYSTEM
            continue;

        QString path = func->path(true);
        if (path.isEmpty() || seen.contains(path))
            continue;

        seen.append(path);
        QVariantMap entry;
        entry.insert(QStringLiteral("name"), path);
        entry.insert(QStringLiteral("path"), path);
        list.append(entry);
    }

    return list;
}

QVariantList TrackManager::slotFunctions(int slot) const
{
    QVariantList list;
    if (m_doc == nullptr)
        return list;

    QString folder = slotFolder(slot);

    foreach (Function *func, m_doc->functions())
    {
        if (func == nullptr || func->isVisible() == false
            || func->path(true).startsWith(QStringLiteral("AUTO Programs/Steps"))
            || func->path(true).startsWith(QStringLiteral("Light Rider/System")))   // R300_LR_SYSTEM
            continue;

        Function::Type t = func->type();
        if (t != Function::SceneType && t != Function::ChaserType &&
            t != Function::EFXType && t != Function::RGBMatrixType &&
            t != Function::CollectionType && t != Function::SequenceType)
            continue;

        if (folder.isEmpty() == false && func->path(true) != folder)
            continue;

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), QVariant::fromValue(func->id()));
        entry.insert(QStringLiteral("name"), func->name());
        list.append(entry);
    }

    return list;
}

void TrackManager::setLookFunction(QString state, int slot, quint32 fid)
{
    if (stateNames().contains(state) == false)
        return;

    m_lookFunctions.insert(mapKey(state, slot), fid);
    saveLooks();
    emit looksChanged();

    if (state == currentState() && m_autoRun)
        applyLook();
}

quint32 TrackManager::lookFunction(QString state, int slot) const
{
    return m_lookFunctions.value(mapKey(state, slot), Function::invalidId());
}

void TrackManager::setLookRandom(QString state, int slot, bool random)
{
    if (stateNames().contains(state) == false)
        return;
    m_lookRandom.insert(mapKey(state, slot), random);
    saveLooks();
    emit looksChanged();
}

bool TrackManager::lookRandom(QString state, int slot) const
{
    return m_lookRandom.value(mapKey(state, slot), false);
}

void TrackManager::setStateIntensity(QString state, int percent)
{
    if (stateNames().contains(state) == false || percent < 0 || percent > 100)
        return;
    // RETIRED (runde 150): kept so the invokable signature does not
    // change under any QML that still names it. It does nothing.
}

int TrackManager::stateIntensity(QString state) const
{
    // RETIRED (runde 150). The slider this trimmed was removed from the
    // Track page; a stored value from before that could still darken the
    // room with nothing on screen to say so. Full, for every section.
    Q_UNUSED(state)
    return 100;
}

void TrackManager::setStateDivision(QString state, int milliBeats)
{
    if (stateNames().contains(state) == false)
        return;
    if (milliBeats < 0 || milliBeats > 16000)
        return;

    // RETIRED (runde 150), with the LEVEL setter above.
}

int TrackManager::stateDivision(QString state) const
{
    // RETIRED (runde 150), with LEVEL. 0 = the programme's own tempo,
    // snapped to the beat grid by the engine - a halftime chase stays
    // halftime, a fast one stays fast. Nothing can force a step length
    // on everything any more; the old comment here said it could.
    Q_UNUSED(state)
    return 0;
}

/*********************************************************************
 * Persistence
 *********************************************************************/

void TrackManager::loadSettingsMaps()
{
    QSettings settings;

    QString dirs = settings.value(SETTINGS_TRACK_SLOTDIRS).toString();
    if (dirs.isEmpty() == false)
    {
        QStringList parts = dirs.split('|');
        for (int i = 0; i < parts.count() && i < m_slotFolders.count(); i++)
            m_slotFolders[i] = parts.at(i);
    }

    QString speed = settings.value(SETTINGS_TRACK_SLOTSPEED).toString();
    if (speed.isEmpty() == false)
    {
        QStringList parts = speed.split(',');
        for (int i = 0; i < parts.count() && i < m_slotSpeed.count(); i++)
            m_slotSpeed[i] = (parts.at(i) == "1");
    }

    foreach (QString pair, settings.value(SETTINGS_TRACK_LOOKS).toString()
                                   .split(',', Qt::SkipEmptyParts))
    {
        QStringList parts = pair.split(':');
        if (parts.count() == 2)
            m_lookFunctions.insert(parts.at(0), parts.at(1).toUInt());
    }

    foreach (QString key, settings.value(SETTINGS_TRACK_RANDOM).toString()
                                  .split(',', Qt::SkipEmptyParts))
        m_lookRandom.insert(key, true);

    // LEVEL and STEP per section are retired (runde 150): not read back,
    // and the two keys are dropped below on the next save.
}

void TrackManager::saveLooks()
{
    QSettings settings;

    QStringList looks;
    QMapIterator<QString, quint32> it(m_lookFunctions);
    while (it.hasNext()) { it.next();
        looks.append(QString("%1:%2").arg(it.key()).arg(it.value())); }
    settings.setValue(SETTINGS_TRACK_LOOKS, looks.join(','));

    QStringList rnd;
    QMapIterator<QString, bool> rit(m_lookRandom);
    while (rit.hasNext()) { rit.next();
        if (rit.value()) rnd.append(rit.key()); }
    settings.setValue(SETTINGS_TRACK_RANDOM, rnd.join(','));

    // ... and the old keys go, so a build from before runde 150 cannot
    // pick them up again either
    settings.remove(SETTINGS_TRACK_INTENSITY);
    settings.remove(SETTINGS_TRACK_DIVISION);
}

/*********************************************************************
 * Energy
 *********************************************************************/

void TrackManager::slotEnergyTick()
{
    {   // R313_TEMPO_TICK: a deck that went quiet leaves the line at once
        const QString shown = tempoSource() + QLatin1Char('|') + QString::number(engineBpm(), 'f', 1);
        if (shown != m_tempoShown)
        {
            m_tempoShown = shown;
            emit tempoChanged();
        }
    }
    // watchdog: a playing track that stops sending positions for four
    // seconds is a broken link, not a pause
    // no client at all is a broken link right away
    // TRACK_APP_FIX_R588 (#27): ... and stays one after the half minute below has called the track over - the
    // warning went out at 30 s with the link still dead; it goes when the reader says anything again
    bool stale = (m_playing || m_r588Quiet) && ((m_lastPosMs > 0
              && QDateTime::currentMSecsSinceEpoch() - m_lastPosMs > 4000)
             || (m_clients.isEmpty() && m_testTrack == false));   // R452_TT_STALE1: the test track needs no BLT
    if (stale != m_linkStale)
    {
        m_linkStale = stale;
        emit linkChanged();
        if (m_engine != nullptr)         // TRACK_APP_FIX_R595
            m_engine->noteLink(stale == false ? QStringLiteral("back")
                               : m_clients.isEmpty() ? QStringLiteral("stale:noclient")
                               : QStringLiteral("stale:nopos:%1").arg(QDateTime::currentMSecsSinceEpoch() - m_lastPosMs));
        if (stale && m_engine != nullptr && m_autoRun && m_roleMode)   // R244_STALE_IDLE
        {
            m_lastEngineBeat = -1;
            m_engine->linkIdle();        // R463_LINK_IDLE_STALE
        }
    }
    // half a minute without a word from BLT is not a hiccup: the track is
    // over as far as we know - fall back to the idle look instead of a
    // chase running on forever
    if (stale && m_playing && QDateTime::currentMSecsSinceEpoch() - m_lastPosMs > 30000)
    {
        m_playing = false;
        m_r588Quiet = true;              // TRACK_APP_FIX_R588 (#27)
        if (m_engine != nullptr)
            m_engine->noteLink(QStringLiteral("lost-track:30s"));   // TRACK_APP_FIX_R595
        m_lastEngineBeat = -1;           // R187_WATCHDOG_BEAT: a resume on the same beat runs
        emit positionChanged();
        if (m_engine != nullptr && m_autoRun && m_roleMode)
            m_engine->linkIdle(); // LAST_TRACK_LINK_UNKNOWN: never HOUSE from missing data
    }
    // STOP_GRACE_R105_IDLE: a stop that lasted its second goes idle now
    if (m_playing == false && m_stopSinceMs > 0
        && QDateTime::currentMSecsSinceEpoch() - m_stopSinceMs >= 4000)   // R412_STOP_GRACE_IDLE
    {
        m_stopSinceMs = 0;
        runEngine(false);
    }
    if (m_engine != nullptr && m_engine->r626TakeShowOff() && m_autoRun)   // TRACK_APP_HAZECLOSE_R626
        setAutoRun(false);
    if (m_engine != nullptr)
        m_engine->closingTick(m_autoRun);         // R211_CLOSING_TICK R213_SHOW_ON

    int bpm = 0;
    if (m_doc != nullptr && m_doc->masterTimer() != nullptr)
        bpm = m_doc->masterTimer()->bpmNumber();

    if (bpm == m_liveBpm)
        return;

    m_liveBpm = bpm;
    emit energyChanged();
    applyEnergy();
}

qreal TrackManager::energy() const
{
    // the slider is the energy, 0..100. BPM barely moves in a set and only
    // shifted the scale; the section's loudness still shapes it downstream
    return qBound(0.0, qreal(m_energyTrim) / 100.0, 1.0);
}

qreal TrackManager::appliedEnergy() const
{
    qreal e = energy() * (qreal(stateIntensity(currentState())) / 100.0);

    // The analysis knows how loud THIS section is relative to the rest of
    // the track. Fold that in gently: BPM sets the ceiling, the section
    // decides how much of it we use.
    qreal se = sectionEnergy(m_currentBeat);
    if (se >= 0.0)
        e *= 0.80 + 0.20 * se;    // ENERGY_APPLIED_V2

    return qBound(0.0, e, 1.0);
}

void TrackManager::applyEnergy()
{
    foreach (quint32 fid, m_runningFunctions)
    {
        Function *func = m_doc->function(fid);
        int attr = m_runningAttrIds.value(fid, -1);
        if (func != nullptr && attr >= 0)
            func->adjustAttribute(appliedEnergy(), attr);
    }
}

int TrackManager::liveBpm() const { return m_liveBpm; }

qreal TrackManager::engineBpm() const      // R301_ENGINE_BPM_FN
{
    MasterTimer *mt = m_doc != nullptr ? m_doc->masterTimer() : nullptr;
    if (mt != nullptr && mt->linkEnabled() && mt->linkPeers() > 0 && mt->linkBpm() > 20.0)
        return mt->linkBpm();
    if (m_posBpm > 20.0 && QDateTime::currentMSecsSinceEpoch() - m_posBpmMs < 3000)
        return m_posBpm;
    if (m_bpm > 0)
        return m_bpm;
    return qreal(m_liveBpm);
}

QString TrackManager::tempoSource() const    // R308_TEMPO_SOURCE_FN: as engineBpm() decides
{
    MasterTimer *mt = m_doc != nullptr ? m_doc->masterTimer() : nullptr;
    if (mt != nullptr && mt->linkEnabled() && mt->linkPeers() > 0 && mt->linkBpm() > 20.0)
        return QStringLiteral("LINK");
    if (m_posBpm > 20.0 && QDateTime::currentMSecsSinceEpoch() - m_posBpmMs < 3000)
        return QStringLiteral("DECK");
    if (m_bpm > 0)
        return QStringLiteral("TRACK");
    return QStringLiteral("CLOCK");
}
int TrackManager::energyTrim() const { return m_engine != nullptr ? m_engine->controlEnergy(m_energyTrim) : m_energyTrim; }  // TRACK_APP_CONTROL_R711

void TrackManager::setEnergyTrim(int percent)
{
    // TRACK_APP_CONTROL_R711: while WAIT FOR is open a hand on ENERGY waits for the next section (the clock is no hand)
    if (percent >= 0 && percent <= 200 && m_engine != nullptr && sender() != m_engine
        && m_engine->controlCaughtEnergy(percent, m_energyTrim))
        return;
    if (percent == m_energyTrim || percent < 0 || percent > 200)
        return;
    // R482_LOG_ENERGY_HAND: a hand (the desk's slider or the phone), not the clock - announceRoom()
    // sets roomPercent before it moves the trim. One sig:energy line once the drag has settled
    if (m_engine != nullptr && (m_engine->roomAuto() == false || percent != m_engine->roomPercent()))   // R485_A5_ENERGY_HAND
        m_engine->noteEnergyHand(m_energyTrim, percent);
    m_energyTrim = percent;
    // a hand on the slider takes ROOM off the clock - except when the
    // clock itself is what moved it (announceRoom sets roomPercent first)
    if (m_engine != nullptr && m_engine->roomAuto() && percent != m_engine->roomPercent())
        m_engine->setRoomAuto(false);
    // TRACK_APP_FIX_R594: the slider's value went to the registry on every step of the fader, the phone, MIDI and
    // the clock - and nothing has read it since R380 (ENERGY starts at 0). It also stood in the tracklog's settings
    // snapshot, so every ENERGY move made the next sample write a whole new snapshot. The old key is taken out once
    static bool r594TrimGone = false;
    if (r594TrimGone == false)
    {
        r594TrimGone = true;
        QSettings().remove(SETTINGS_TRACK_TRIM);
    }
    if (m_engine != nullptr)
        m_engine->r596Energy(m_energyTrim);   // TRACK_APP_KEEP_R596: kept for a crash (one write a second at most)
    emit energyChanged();
    applyEnergy();
    // R190_LASER_NOW: no beat is coming (link lost, deck stopped) - the
    // laser bars are measured against the fader now, not in 30 s. With
    // beats arriving tick() does it on the next one (and a call from
    // inside tick, via the clock, is never this branch).
    // R336_LASER_HAND: ... and a hand on the slider reaches them at once,
    // beats or not; the clock does not (it sets roomPercent first)
    if (m_engine != nullptr && m_autoRun && m_roleMode
        && (m_linkStale || m_playing == false || m_engine->roomAuto() == false))   // R544_HAND_NOT_CLOCK
        m_engine->laserFaderCheck(energy());
    noteShowRunning();                   // R184_START_SCENE_ENERGY
    // R379_ZERO_ENERGY: the slider at 0 with the show on - the start scene
    // again (the DJ's tiles kept); above 0 noteShowRunning() takes it down
    if (m_autoRun && m_engine != nullptr && m_energyTrim == 0 && m_engine->startScene() == false
        && m_engine->lastTrack() == 0)   // R463_LAST_ZERO: not over the last track or its light
    {
        m_engine->setStartScene(true, true);
        m_startAuto = m_engine->startScene();
    }
}

int TrackManager::bpmLow() const { return m_bpmLow; }

void TrackManager::setBpmLow(int bpm)
{
    if (bpm == m_bpmLow || bpm <= 0 || bpm > 300)
        return;
    m_bpmLow = bpm;
    QSettings().setValue(SETTINGS_TRACK_BPMLOW, m_bpmLow);
    emit energyChanged();
    applyEnergy();
}

int TrackManager::bpmHigh() const { return m_bpmHigh; }

void TrackManager::setBpmHigh(int bpm)
{
    if (bpm == m_bpmHigh || bpm <= 0 || bpm > 300)
        return;
    m_bpmHigh = bpm;
    QSettings().setValue(SETTINGS_TRACK_BPMHIGH, m_bpmHigh);
    emit energyChanged();
    applyEnergy();
}

/*********************************************************************
 * Run control and data
 *********************************************************************/

void TrackManager::noteShowRunning()
{
    // R184_START_SCENE_NOTE
    if (m_autoRun == false || m_energyTrim <= 0 || m_engine == nullptr)
        return;
    const QString night = TrackEngine::nightKey();
    if (m_showRanNight != night)        // R185_SHOWRAN_WRITE
    {
        m_showRanNight = night;
        QSettings().setValue(SETTINGS_TRACK_SHOWRAN, night);
    }
    // only the one SHOW ON put up: a start scene called by hand stays
    // until its tile is tapped again
    if (m_startAuto)
    {
        m_startAuto = false;
        if (m_engine->startScene())
            m_engine->setStartScene(false);
        // R185_IDLE_AFTER: with the deck stopped no beat comes to build
        // anything - the room faded to black until play was pressed.
        // (From inside tick() the deck is playing, so this is not reached
        // there.)
        if ((m_playing == false || m_linkStale) && m_roleMode)   // R295_IDLE_STALE
        {
            if (m_playing == false)
                m_engine->idle();
            else
                m_engine->linkIdle();    // R463_LINK_IDLE_ROLES
        }
    }
}

bool TrackManager::autoRun() const { return m_autoRun; }

void TrackManager::setAutoRun(bool enable)
{
    if (enable == m_autoRun)
        return;
    m_autoRun = enable;
    updateShowFlag();                    // R475_UPDATE_SHOW: update-qlc.cmd never closes QLC+ with the show on
    if (m_engine != nullptr)
        m_engine->noteShow(m_autoRun);   // R482_LOG_SHOW: sig:show-on / sig:show-off in the tracklog
    if (m_engine != nullptr && m_autoRun)
        m_engine->r596ShowOn();          // TRACK_APP_KEEP_R596: the crashed run's haze and fan

    // SHOW ON: clear the Virtual Console once - every function it started
    // stops and its Level sliders let go - so nothing left over from
    // busking gets in the way. Nothing is locked; busking works during
    // the show, and restarting the show clears again. The Light Rider
    // box sends Art-Net straight to the node and is beyond QLC+.
    if (m_autoRun && m_engine != nullptr)
        m_engine->resetConsole();

    // the evening's opening picture is a hand-held look: switching the
    // show on ends it
    if (m_autoRun && m_engine != nullptr)
        m_engine->setStartScene(false);
    m_startAuto = false;

    // R184_START_SCENE_SHOW: ... unless it is the first SHOW ON of the night
    // and ENERGY is 0 - then the evening opens on it, until ENERGY moves.
    // The clock is asked first: it only speaks on a beat, and the music
    // may not have started yet. Decided BEFORE applyLook() (R185_BEFORE_LOOK):
    // after it, a playing track had the show's look started and replaced.
    if (m_autoRun && m_engine != nullptr && m_showRanNight != TrackEngine::nightKey()
        && QSettings().value(SETTINGS_ENGINE_NIGHT).toString() != TrackEngine::nightKey())
    {
        // R378_ROOM_OFF: ENERGY's clock stays off - only its AUTO tile turns it on (R201_NEW_NIGHT)
        const QStringList trimmed = m_engine->trims().keys();
        for (const QString &k : trimmed)
            m_engine->setGroupTrim(k, m_engine->startTrim(k));   // R437_STROBE_START: the strobes at 50 %
    }
    if (m_autoRun && m_engine != nullptr)
        m_engine->announceRoom();
    // R379_ZERO_START (Tobias 10-06: "naar energi slideren staar paa 0% skal
    // det bare vaere start scenen"): SHOW ON at ENERGY 0 opens on it - every
    // night, not only the first (R184) - until ENERGY moves
    if (m_autoRun && m_engine != nullptr && m_energyTrim == 0)
    {
        m_engine->setStartScene(true);
        m_startAuto = m_engine->startScene();
    }

    if (m_autoRun) reroll();              // R295_SHOW_ON_REROLL: a quiet link builds the idle look
    else stopLook();
    if (m_autoRun == false && m_engine != nullptr)      // R211_SHOW_OFF_ATMOS
    {
        m_engine->atmosNext(QStringLiteral("show-off"));   // R475_ATMOS_OFF: the log's "by"
        m_engine->setHaze(0.0);
        m_engine->atmosNext(QStringLiteral("show-off"));
        m_engine->setFan(0.0);
    }
    noteShowRunning();

    emit autoRunChanged();
}

int TrackManager::quantize() const { return m_quantize; }

void TrackManager::setQuantize(int beats)
{
    if (beats == m_quantize || beats < 1)
        return;
    m_quantize = beats;
    QSettings().setValue(SETTINGS_TRACK_QUANTIZE, m_quantize);
    emit quantizeChanged();
    updateState();                       // R172_QUANTISE_RESTATE: the state is on the new grid now
}

QString TrackManager::title() const { return m_title; }
int TrackManager::beatCount() const { return m_beatCount; }
QVariantList TrackManager::waveform() const { return m_waveform; }
QVariantList TrackManager::lowCurve() const { return m_low; }
QVariantList TrackManager::highCurve() const { return m_high; }
QVariantList TrackManager::kickCurve() const { return m_kick; }
QVariantList TrackManager::markers() const { return m_markers; }
int TrackManager::currentBeat() const { return m_currentBeat; }
bool TrackManager::playing() const { return m_playing; }

int TrackManager::positionMs() const
{
    if (m_trackTimeMs > 0)
        return m_trackTimeMs;
    qreal b = m_bpm > 0 ? m_bpm : qreal(m_liveBpm);
    if (b <= 0 || m_currentBeat <= 0)
        return 0;
    return int((m_currentBeat - 1) * 60000.0 / b);
}

int TrackManager::durationMs() const
{
    if (m_durationMs > 0)
        return m_durationMs;
    qreal b = m_bpm > 0 ? m_bpm : qreal(m_liveBpm);
    if (b <= 0 || m_beatCount <= 0)
        return 0;
    return int(m_beatCount * 60000.0 / b);
}

int TrackManager::moveMarker(int index, int beat, bool exact)
{
    if (index < 0 || index >= m_markers.count())
        return 0;

    // a dragged flag snaps to the bar line - TRACK_APP_LIVEDECK_R702: or stands on the very beat
    beat = qBound(1, exact ? beat : snapBar(beat), m_beatCount > 0 ? m_beatCount : beat);   // DOWNBEAT_R104_MOVE

    QVariantMap marker = m_markers.at(index).toMap();
    const int from = marker.value(QStringLiteral("beat")).toInt();
    if (from == beat || (exact && markerAt(beat) >= 0))
        return 0;

    m_nudgeBeat = -1;
    const QString kind = marker.value(QStringLiteral("type")).toString().toUpper();
    pushUndo(kind + QStringLiteral(" \u00B7 ") + flagPlace(from) + QStringLiteral(" \u2192 ") + flagPlace(beat).mid(4));
    marker.insert(QStringLiteral("beat"), beat);
    marker.insert(QStringLiteral("own"), true);
    // two flags on one bar make no sense: the one already there goes
    for (int i = m_markers.count() - 1; i >= 0 && exact == false; i--)
    {
        if (i == index || snapBar(m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt()) != beat)   // DOWNBEAT_R104_SAMEBAR_MOVE
            continue;
        m_markers.removeAt(i);
        if (i < index)
            index--;
    }
    m_markers.replace(index, marker);
    markerMoved();
    return beat;
}

void TrackManager::markerMoved(bool more)
{
    fillMarkerEnergies(true);            // the moved flag and its neighbours span other beats now

    emit markersChanged();
    m_markersManual = true;              // FJ_MOVE_MANUAL_FIRST: before updateState() reads it
    updateState();
    if (more && m_testTrack == false)
        m_nudgeSave.start();             // TRACK_APP_NUDGESAVE_R703: a second after the last tap
    else
        sendMarkers(true);               // let BLT remember the correction
}

void TrackManager::nudgeDone()
{
    if (m_nudgeSave.isActive() == false)
        return;
    sendMarkers(true);
    foreach (QTcpSocket *client, m_clients)
        if (client != nullptr)
            client->flush();             // the app may be closing: nothing writes it later
}

int TrackManager::nudgeMarker(int index, int beats)
{
    // TRACK_APP_LIVEDECK_R702: the arrows beside a chosen flag. Tap, tap, tap is one step of UNDO and one way
    // ("DROP - BAR 81 > 81.3"); any other edit in between ends it
    if (index < 0 || index >= m_markers.count() || beats == 0)
        return 0;
    QVariantMap marker = m_markers.at(index).toMap();
    const int from = marker.value(QStringLiteral("beat")).toInt();
    int beat = from + beats;
    while (markerAt(beat) >= 0)
        beat += beats > 0 ? 1 : -1;
    if (beat < 1 || beat > m_beatCount)
        return 0;
    const bool goesOn = m_nudgeBeat == from && m_undo.isEmpty() == false;
    if (goesOn == false)
    {
        m_nudgeHead = marker.value(QStringLiteral("type")).toString().toUpper() + QStringLiteral(" \u00B7 ") + flagPlace(from);
        pushUndo();
    }
    m_undo.last().insert(QStringLiteral("what"), m_nudgeHead + QStringLiteral(" \u2192 ") + flagPlace(beat).mid(4));
    m_nudgeBeat = beat;
    marker.insert(QStringLiteral("beat"), beat);
    marker.insert(QStringLiteral("own"), true);
    m_markers.replace(index, marker);
    markerMoved(true);
    return beat;
}

int TrackManager::markerAt(int beat) const
{
    for (int i = 0; i < m_markers.count(); i++)
        if (m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt() == beat)
            return i;
    return -1;
}

QString TrackManager::flagPlace(int beat) const
{
    // the page's barOf(): the bars count from the first downbeat
    const int from = beat - 1 - m_downbeat, in = ((from % 4) + 4) % 4;
    const int bar = qMax(1, (from - in) / 4 + 1);
    return QStringLiteral("BAR %1").arg(bar) + (in > 0 ? QStringLiteral(".%1").arg(in + 1) : QString());
}

/*********************************************************************
 * TRACK_APP_LIVEDECK_R702: the song for the page's live deck
 *
 * The CDJ's own waveform comes as a message of its own right after the track ("wave"), and where the song is comes
 * with every position. Nothing here is read by the engine: missing, late or broken, the light runs as it did.
 *********************************************************************/

void TrackManager::waveTrack()
{
    m_waveWait.stop();
    if (m_beatCount <= 0)
    {
        if (m_wave.isNull() == false)
        {
            m_wave.clear();
            emit waveChanged();
        }
        return;
    }
    // the same song read again (a reconnect, SAVED, a switch in SETUP): its frames are here already
    if (m_wave.isNull() == false && m_wave->coarse() == false && m_wave->m_title == m_title
        && m_wave->m_player == m_trackPlayer && m_wave->m_beats == m_beatCount)
        return;

    // TRACK_APP_MIXVIEW_R704: the light goes over to the other song of the mix. Its frames are here - the very same
    // ones, so nothing is painted again - and so is its place
    const TrackSong::Ptr song = m_testTrack ? TrackSong::Ptr() : m_songs.value(m_trackPlayer);
    if (song.isNull() == false && song != m_songLight && song->is(m_title, m_trackPlayer, m_beatCount)
        && song->m_wave.isNull() == false)
    {
        if (m_waveClock.known() == false && song->m_clock.known() && waveNow() - song->m_playedAt < 1500.0)
            m_waveClock = song->m_clock;
        m_wave = song->m_wave;
        emit waveChanged();
        return;
    }

    const bool same = m_wave.isNull() == false && m_wave->m_title == m_title && m_wave->m_player == m_trackPlayer
                   && m_wave->m_beats == m_beatCount;
    const auto bytes = [](const QVariantList &list) {
        QVector<quint8> out;
        out.reserve(list.count());
        for (const QVariant &v : list)
            out.append(quint8(qBound(0, v.toInt(), 255)));
        return out;
    };
    TrackWaveData::Ptr wave(new TrackWaveData);
    wave->m_title = m_title;
    wave->m_player = m_trackPlayer;
    wave->m_beats = m_beatCount;
    wave->m_bpm = m_bpm > 0.0 ? m_bpm : qreal(m_liveBpm);
    wave->m_durationMs = m_durationMs;
    wave->m_level = bytes(m_waveform);
    wave->m_low = bytes(m_low);
    wave->m_high = bytes(m_high);
    wave->m_kick = bytes(m_kick);
    if (same && wave->m_level == m_wave->m_level && wave->m_low == m_wave->m_low && wave->m_high == m_wave->m_high
        && wave->m_kick == m_wave->m_kick)
        return;                          // an older reader said it again
    // the frames are a moment behind the track: the page keeps the song before till then, and draws this one from
    // the beat curves only when none come
    wave->m_wait = m_testTrack == false && m_waveSent;
    if (wave->m_wait)
        m_waveWait.start(1500);
    m_wave = wave;
    emit waveChanged();
}

void TrackManager::waveFrames(const QJsonObject &obj)
{
    m_waveSent = true;
    // a late one for another song (or the same song from the other deck): dropped
    if (m_testTrack || m_beatCount <= 0 || obj.value(QStringLiteral("title")).toString() != m_title
        || obj.value(QStringLiteral("player")).toInt(-1) != m_trackPlayer
        || obj.value(QStringLiteral("beats")).toInt() != m_beatCount)
        return;
    if (obj.value(QStringLiteral("fps")).toInt(150) != 150)
        return;                          // frames of another length: not ours
    TrackWaveData::Ptr wave(new TrackWaveData);
    if (wave->setPacked(obj.value(QStringLiteral("frames")).toString().toLatin1(),
                        obj.value(QStringLiteral("grid")).toString().toLatin1()) == false)
    {
        qWarning() << "[TrackManager] the waveform for" << m_title << "cannot be read";
        return;
    }
    m_waveWait.stop();
    if (m_wave.isNull() == false && m_wave->m_title == m_title && m_wave->m_player == m_trackPlayer
        && m_wave->m_raw == wave->m_raw && m_wave->m_grid == wave->m_grid)
        return;                          // sent again: nothing new to paint
    wave->m_title = m_title;
    wave->m_player = m_trackPlayer;
    wave->m_beats = m_beatCount;
    wave->m_bpm = m_bpm;
    wave->m_durationMs = m_durationMs;
    // where the song is was counted on the beat curves' even grid till now: the same beat on the CDJ's own
    if (m_wave.isNull() == false && m_wave->coarse() && m_waveClock.known())
        m_waveClock.move(waveNow(), wave->beatMs(m_wave->beatAt(m_waveClock.at(waveNow()))));
    m_wave = wave;
    emit waveChanged();
    mixTrack();                          // TRACK_APP_MIXVIEW_R704
}

void TrackManager::wavePlace(const QJsonObject &obj)
{
    if (m_wave.isNull())
        return;
    const double now = waveNow();
    const int beat = obj.value(QStringLiteral("beat")).toInt();
    const bool playing = obj.value(QStringLiteral("playing")).toBool(true);
    // the deck's tempo with its pitch against the song's own here
    const double bpm = obj.value(QStringLiteral("bpm")).toDouble(), length = m_wave->beatLength(qMax(1, beat));
    if (bpm > 20.0 && bpm < 400.0)
        m_waveClock.setRate(now, bpm * length / 60000.0);

    if (obj.contains(QStringLiteral("ms")) && m_wave->coarse() == false)
    {
        // R702's reader says the place itself, read off as it is sent (on the CDJ's own grid)
        m_waveClock.place(now, obj.value(QStringLiteral("ms")).toDouble(), playing, length, true);
        m_waveBeat = beat;
        m_waveBeatMs = now;
        return;
    }
    // an older one: the number of the beat, new when it changes. The status behind a beat still says the one
    // before (R187_LAGGING_BEAT_GUARD): no news
    const bool echo = beat == m_waveBeat - 1 && now - m_waveBeatMs < 150.0;
    if (beat <= 0 || echo || (beat == m_waveBeat && playing == m_waveClock.running()))
    {
        if (playing)
            m_waveClock.alive(now);
        else
            m_waveClock.stop(now);
        return;
    }
    if (beat == m_waveBeat)
    {
        // it stopped, or plays on, inside the beat it is in
        if (playing == false)
            m_waveClock.stop(now);
        else
            m_waveClock.place(now, qMax(m_waveClock.at(now), double(m_wave->beatMs(beat))), true, length, false);
        return;
    }
    m_waveBeat = beat;
    m_waveBeatMs = now;
    m_waveClock.place(now, m_wave->beatMs(beat), playing, length, false);
}

bool TrackManager::waveReady() const { return m_wave.isNull() == false && m_wave->coarse() == false; }
qreal TrackManager::waveLengthMs() const { return m_wave.isNull() ? 0.0 : m_wave->lengthMs(); }
QVariant TrackManager::waveData() const { return QVariant::fromValue(m_wave); }
qreal TrackManager::waveMs(qreal beat) const { return m_wave.isNull() ? 0.0 : m_wave->beatMs(beat); }
qreal TrackManager::waveBeat(qreal ms) const { return m_wave.isNull() ? 0.0 : m_wave->beatAt(ms); }

qreal TrackManager::wavePosMs()
{
    return m_wave.isNull() ? 0.0 : qMin(m_waveClock.at(waveNow()), double(m_wave->lengthMs()));
}

QString TrackManager::waveSuggest(int beat) const
{
    return m_wave.isNull() ? QStringLiteral("normal") : m_wave->suggest(beat);
}

int TrackManager::loopFromBeat() const
{
    // the deck's own word (a CDJ-3000), else the loop heard: the same short step back twice (R235_DJ_LOOP_SEEN)
    if (m_cdjLoopTo > 0)
        return m_cdjLoopFrom;
    return m_loopTop > 0 && m_jumpTo > 0 && m_jumpFrom >= m_loopTop && m_loopAgain ? m_jumpTo : -1;
}

int TrackManager::loopToBeat() const
{
    if (m_cdjLoopTo > 0)
        return m_cdjLoopTo;
    return loopFromBeat() > 0 ? m_loopTop : -1;
}

/*********************************************************************
 * TRACK_APP_MIXVIEW_R704 (Tobias 12-24, the mix prototype: "nice, build it all"): the two songs of a mix
 *
 * The reader sends the OTHER deck's song ("mixwave") as soon as that deck plays, and its place at every beat ("mixpos").
 * Which songs there are is kept by player (m_songs); a lane only points at one of them. So when the light goes over to
 * the other deck nothing moves and nothing is painted: the page's wave and the lane are one and the same object.
 * Nothing here is read by the engine: missing, late or broken, the light runs as it did and the page shows one song.
 *********************************************************************/

#define TRACK_MIX_FOLD_MS    2000            // the page folds the mix away in this time
#define TRACK_MIX_BLINK_MS   20000.0         // the same two songs again so soon: the same mix, in the same lanes
#define TRACK_MIX_CUED_MS    20000.0         // a deck that stopped keeps its lane this long before a mix
#define TRACK_MIX_UNSEEN_MS  1000.0          // another song came in, its waveform has not: the old one stays this long
#define TRACK_MIX_QUIET_MS   6000.0          // no word of a song that plays: its CDJ is off. More than the 4 s after which the
                                             // reader ends a mix - it never does for a deck that is gone

void TrackManager::setWaveStyle(int style)
{
    style = style == 2 ? 2 : 1;
    if (style == m_waveStyle)
        return;
    m_waveStyle = style;
    QSettings().setValue(QStringLiteral("trackengine/wave-style"), m_waveStyle);
    emit waveStyleChanged();
}

void TrackManager::setMixShown(bool on)
{
    if (on == m_mixShown)
        return;
    m_mixShown = on;
    QSettings().setValue(QStringLiteral("trackengine/mix-view"), m_mixShown);
    const bool was = m_mixView;
    mixUpdate();
    if (was == m_mixView)
        emit mixViewChanged();               // else mixUpdate() has said it
}

void TrackManager::mixTrack()
{
    if (m_testTrack || m_beatCount <= 0 || m_trackPlayer < 1)
    {
        m_songLight.clear();
        mixUpdate();
        return;
    }
    TrackSong::Ptr song = m_songs.value(m_trackPlayer);
    if (song.isNull() || song->is(m_title, m_trackPlayer, m_beatCount) == false)
    {
        song.reset(new TrackSong);
        song->m_title = m_title;
        song->m_player = m_trackPlayer;
        song->m_beats = m_beatCount;
        m_songs.insert(m_trackPlayer, song);
    }
    // the light came from another deck: that one is the other now, unless a third one is shown already
    if (m_mixOther == m_trackPlayer)
        m_mixOther = -1;
    if (m_mixOther < 1 && m_songLight.isNull() == false && m_songLight->m_player != m_trackPlayer)
        m_mixOther = m_songLight->m_player;
    m_songLight = song;
    song->m_downbeat = m_downbeat;
    song->setFlags(m_markers);
    if (m_wave.isNull() == false && m_wave->coarse() == false)
    {
        song->m_wave = m_wave;
        if (m_waveClock.known())
            song->m_clock = m_waveClock;
    }
    mixUpdate();
}

void TrackManager::mixLightPlace(const QJsonObject &obj)
{
    const TrackSong::Ptr song = m_songLight;
    if (song.isNull() || song->m_wave.isNull() || song->m_wave != m_wave)
        return;
    const bool ready = song->ready();
    song->m_clock = m_waveClock;             // one clock for both: the lane stands where the big wave stands
    song->m_playing = obj.value(QStringLiteral("playing")).toBool(true);
    // a CDJ that is switched off: the reader goes on saying the last beat it heard of, without a place. No news
    const int beat = obj.value(QStringLiteral("beat")).toInt();
    const bool news = song->m_playing && (obj.contains(QStringLiteral("ms")) || beat != song->m_beatSaid);
    song->m_beatSaid = beat;
    if (news)
        song->m_playedAt = waveNow();
    song->setSpeed(obj.value(QStringLiteral("bpm")).toDouble(), qMax(1, obj.value(QStringLiteral("beat")).toInt()), waveNow());
    if ((ready == false && song->ready()) || (news && m_mixRuns && m_mixView == false))
        mixUpdate();
    else
        mixShow(song);
}

void TrackManager::mixWave(const QJsonObject &obj)
{
    const QString title = obj.value(QStringLiteral("title")).toString();
    const int player = obj.value(QStringLiteral("player")).toInt(-1), beats = obj.value(QStringLiteral("beats")).toInt();
    const bool frames = obj.contains(QStringLiteral("frames"));
    if (player < 1 || player > 6 || title.isEmpty() || (frames && beats <= 0))
        return;
    // the light has gone to that deck since it was sent, and to another song: too late
    if (m_songLight.isNull() == false && m_songLight->m_player == player && m_songLight->is(title, player, beats) == false)
        return;
    TrackSong::Ptr song = m_songs.value(player);
    const bool same = song.isNull() == false && song->is(title, player, beats);
    TrackWaveData::Ptr wave;
    if (frames)
    {
        if (obj.value(QStringLiteral("fps")).toInt(150) != 150)
            return;
        wave.reset(new TrackWaveData);
        if (wave->setPacked(obj.value(QStringLiteral("frames")).toString().toLatin1(),
                            obj.value(QStringLiteral("grid")).toString().toLatin1()) == false)
        {
            qWarning() << "[TrackManager] the other deck's waveform for" << title << "cannot be read";
            return;
        }
        if (same && song->m_wave.isNull() == false && song->m_wave->m_raw == wave->m_raw && song->m_wave->m_grid == wave->m_grid)
            wave = song->m_wave;             // sent again (a reconnect): the picture that is there stays
        else
        {
            wave->m_title = title;
            wave->m_player = player;
            wave->m_beats = beats;
            wave->m_bpm = obj.value(QStringLiteral("bpm")).toDouble();
        }
    }
    if (same == false)
    {
        // without frames: another song (or another deck) is the other one now, its waveform is to come - or never does
        if (frames == false)
            m_mixNoneMs = waveNow();
        song.reset(new TrackSong);
        song->m_title = title;
        song->m_player = player;
        song->m_beats = beats;
        m_songs.insert(player, song);
    }
    if (wave.isNull() == false)
        song->m_wave = wave;
    if (song == m_songLight)
    {
        // the light went over while it was on its way: the page's own wave has it now, not at the "wave" to come
        if (wave.isNull() == false && m_wave.isNull() == false && m_wave->coarse())
        {
            m_waveWait.stop();
            if (m_waveClock.known())
                m_waveClock.move(waveNow(), wave->beatMs(m_wave->beatAt(m_waveClock.at(waveNow()))));
            m_wave = wave;
            emit waveChanged();
        }
        mixTrack();
        return;
    }
    song->m_downbeat = qBound(0, obj.value(QStringLiteral("downbeat")).toInt(song->m_downbeat), 3);
    m_mixReader = true;
    const QJsonArray plain = obj.value(QStringLiteral("markers")).toArray(), ai = obj.value(QStringLiteral("markersAi")).toArray();
    if (plain.isEmpty() == false || ai.isEmpty() == false)
    {
        song->m_flagsPlain = plain;          // (none: the analysis is not done yet - they come later, on their own)
        song->m_flagsAi = ai;
        mixFlags(song);
    }
    m_mixOther = player;
    mixUpdate();
}

void TrackManager::mixFlags(const TrackSong::Ptr &song)
{
    if (song->m_flagsPlain.isEmpty() && song->m_flagsAi.isEmpty())
        return;                              // none yet - or a song that came with the light: what the page had stays
    // R525_AI_NEXT: the learnt set or the plain one, as handleTrack and "next" pick
    const QJsonArray mk = song->m_flagsAi.count() >= 2 && aiSections() ? song->m_flagsAi : song->m_flagsPlain;
    QVariantList flags;
    for (int i = 0; i < mk.count(); i++)
    {
        const QJsonObject mo = mk.at(i).toObject();
        QVariantMap marker;
        marker.insert(QStringLiteral("beat"), mo.value(QStringLiteral("beat")).toInt());
        marker.insert(QStringLiteral("type"), mo.value(QStringLiteral("type")).toString());
        marker.insert(QStringLiteral("energy"), mo.value(QStringLiteral("energy")).toDouble(-1.0));
        if (mo.value(QStringLiteral("own")).toBool(false))
            marker.insert(QStringLiteral("own"), true);
        flags.append(marker);
    }
    song->setFlags(flags);
}

void TrackManager::mixPlace(const QJsonObject &obj, double now)
{
    const int player = obj.value(QStringLiteral("player")).toInt(-1);
    const bool playing = obj.value(QStringLiteral("playing")).toBool(true);
    if (m_testTrack)
        return;
    if (m_songLight.isNull() == false && player == m_songLight->m_player)
    {
        // the deck the light follows. Only its stop while another deck is heard comes this way: runde 205 holds it back
        // from the engine for two seconds (the look stays), but the wave stands still when the song does
        if (playing == false && m_readOld == false)
        {
            wavePlace(obj);
            mixLightPlace(obj);
        }
        return;
    }
    const TrackSong::Ptr song = m_songs.value(player);
    if (song.isNull() || song->m_wave.isNull())
        return;
    const bool ready = song->ready() && m_mixReader, was = song->m_playing;
    m_mixReader = true;
    song->place(obj, now);
    if (playing)
        song->m_playedAt = now;
    if (m_mixOther != player || ready != song->ready() || was != playing || (playing && m_mixRuns && m_mixView == false))
    {
        m_mixOther = player;
        mixUpdate();
    }
    else
        mixShow(song);
}

void TrackManager::mixShow(const TrackSong::Ptr &song)
{
    if (song == m_mixTop->song())
        m_mixTop->show(song);
    else if (song == m_mixBottom->song())
        m_mixBottom->show(song);
}

void TrackManager::mixUpdate()
{
    const double now = waveNow();
    const TrackSong::Ptr light = m_testTrack ? TrackSong::Ptr() : m_songLight;
    TrackSong::Ptr other = light.isNull() ? TrackSong::Ptr() : m_songs.value(m_mixOther);
    if (other == light)
        other.clear();
    // only its name is here: the lane keeps what it has for a moment - its waveform is mostly right behind it
    const bool unseen = other.isNull() == false && other->m_wave.isNull();
    if (unseen)
        other.clear();
    TrackSong::Ptr top = m_mixTop->song(), bottom = m_mixBottom->song();
    const auto plays = [now](const TrackSong::Ptr &s) { return s->m_playing && now - s->m_playedAt < TRACK_MIX_QUIET_MS; };

    const bool runs = m_mixing && light.isNull() == false;
    const bool begins = runs && m_mixRuns == false;
    if (runs == false && m_mixRuns)
    {
        m_mixWasTop = top;
        m_mixWasBottom = bottom;
        m_mixOverMs = now;
        m_mixTimer.start(TRACK_MIX_FOLD_MS);
    }
    m_mixRuns = runs;
    if (now - m_mixOverMs > TRACK_MIX_BLINK_MS)
    {
        m_mixWasTop.clear();
        m_mixWasBottom.clear();
    }

    if (runs == false && now - m_mixOverMs < TRACK_MIX_FOLD_MS - 20.0)
    {
        // it is over: the page folds it away with the songs it had
        if (m_mixTimer.isActive() == false)  // (it came a little early: only what is left)
            m_mixTimer.start(int(TRACK_MIX_FOLD_MS - (now - m_mixOverMs)) + 10);
    }
    else if (runs == false || begins)
    {
        // before a mix: the song the light follows on top, the one that plays beside it under it - so the page has both
        // painted when it comes. A deck he only cues stops and starts: it keeps its lane for a while
        if (begins && other.isNull() == false && plays(other) == false)
            other.clear();                   // two are heard, and it is not this one
        if (other.isNull() == false && plays(other) == false)
        {
            const double left = TRACK_MIX_CUED_MS - (now - other->m_playedAt);
            if (left > 0.0)
                m_mixTimer.start(int(left) + 50);
            else
                other.clear();
        }
        top = light;
        bottom = other;
        if (other.isNull() == false && light == m_mixWasBottom && other == m_mixWasTop)
        {
            top = other;                     // the mix was away for a blink (the link, a fader): as it was
            bottom = light;
        }
    }
    else if (other.isNull() == false && (other == top || other == bottom || plays(other)))
    {
        // it runs: the song the light follows never moves. The other lane is the other song's - one that stands still
        // keeps a lane it has, and takes none
        if (light == bottom)
            top = other;
        else if (light == top)
            bottom = other;
        else if (other == bottom)
            top = light;                     // another song on the deck the light follows, or a third deck took it
        else if (other == top)
            bottom = light;
        else
        {
            top = light;
            bottom = other;
        }
    }
    m_mixTop->show(top);
    m_mixBottom->show(bottom);

    const bool here = top.isNull() == false && bottom.isNull() == false && top->ready() && bottom->ready()
                   && (light == top || light == bottom);
    // ... and both are heard of. A deck that stopped, or whose CDJ is off, does not hold the page in the mix
    double left = here ? TRACK_MIX_QUIET_MS - (now - qMin(top->m_playedAt, bottom->m_playedAt)) : 0.0;
    if (unseen)
        left = qMin(left, TRACK_MIX_UNSEEN_MS - (now - m_mixNoneMs));
    const bool view = runs && here && m_mixShown && m_mixReader && m_linkStale == false && left > 0.0;
    if (view)
        m_mixTimer.start(int(left) + 20);    // then it is looked at again
    int lane = m_mixLight;
    if (light.isNull() == false && (light == top || light == bottom))
        lane = light == bottom ? 1 : 0;
    else if (top.isNull() && bottom.isNull())
        lane = 0;
    if (view == m_mixView && lane == m_mixLight)
        return;
    m_mixView = view;
    m_mixLight = lane;
    emit mixViewChanged();
}

// R465_BLT_LIVE_CPP
bool TrackManager::bltRunning() const { return m_bltRunning; }
bool TrackManager::bltKnown() const { return m_bltKnown; }   // R468_BLT_LOOK_KNOWN

#if defined(Q_OS_WIN)
static bool r517BltSeenNative();        // R517_BLT_NATIVE_DECL: at the end of this file
#endif

void TrackManager::probeBlt()
{
    // R465_BLT_LIVE (Tobias 10-15): the program's list, read in a process of its own -
    // the GUI and the engine never wait for it. Never two at once; one that hangs is
    // stopped after 4 s (its finished() tidies up).
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
#if defined(Q_OS_WIN)
    {
        // R517_BLT_NATIVE_PROBE: no tasklist on Windows - the whole look at once, in this process
        const bool seen = r517BltSeenNative();
        m_bltLook = 0;
        m_bltChainMs = now;              // R472_BLT_FRESH_CHAIN: this look began now
        if (m_bltKnown == false)
        {
            m_bltKnown = true;
            if (seen == m_bltRunning)
                emit bltRunningChanged();   // known now, the same answer
        }
        if (seen != m_bltRunning)
        {
            m_bltRunning = seen;
            emit bltRunningChanged();
        }
        bltProbed(seen);                 // R468_START_BLT_HOOK
        return;
    }
#endif
    if (m_bltProbe != nullptr)
    {
        if (now - m_bltProbeMs > (m_bltLook >= 1 ? 25000 : 8000))   // R468_BLT_LOOK_WAIT (R472_BLT_WAIT: every /V look)
            m_bltProbe->kill();
        return;
    }
    QProcess *p = new QProcess(this);
    m_bltProbe = p;
    m_bltProbeMs = now;
    if (m_bltLook == 0)
        m_bltChainMs = now;              // R472_BLT_FRESH_CHAIN
    // R468_BLT_LOOK_LAST: three looks on Windows (names, java's windows, every window), one elsewhere
    // R472_BLT_CONST: a constant, not a capture (clang: -Wunused-lambda-capture is an error)
#if defined(Q_OS_WIN)
    static constexpr int BltLastLook = 2;   // R472_BLT_NAME
#else
    static constexpr int BltLastLook = 0;
#endif
    connect(p, &QProcess::finished, this, [this, p](int, QProcess::ExitStatus status) {
        const QString out = QString::fromLocal8Bit(p->readAllStandardOutput()).toLower();
        if (m_bltProbe == p)
            m_bltProbe = nullptr;
        p->deleteLater();
        if (status != QProcess::NormalExit)
        {
            m_bltLook = 0;               // stopped: the answer we had stands - from the top next time
            return;
        }
        // R468_BLT_LOOK_STEP: nothing in this look - the next one, at once
        const bool seen = out.contains(QLatin1String("beat link trigger"))
                       || out.contains(QLatin1String("beat-link-trigger"))
                       || out.contains(QLatin1String("beatlinktrigger"))
                       || out.contains(QLatin1String("no dj link devices found"));
        if (seen == false && m_bltLook < BltLastLook)   // R472_BLT_NAME_USE
        {
            m_bltLook++;
            QTimer::singleShot(0, this, &TrackManager::probeBlt);
            return;
        }
        m_bltLook = 0;
        if (m_bltKnown == false)
        {
            m_bltKnown = true;
            if (seen == m_bltRunning)
                emit bltRunningChanged();   // known now, the same answer
        }
        // the program (Beat Link Trigger.exe) or its window's title (a java launch)
        const bool on = seen;            // R468_BLT_LOOK_ON2: the step's own answer (R466_BLT_TITLE, R468_BLT_LOOK_NAME)
        if (on != m_bltRunning)
        {
            m_bltRunning = on;
            emit bltRunningChanged();
        }
        bltProbed(on);                   // R468_START_BLT_HOOK
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;                      // finished() follows the others
        if (m_bltProbe == p)
            m_bltProbe = nullptr;
        p->deleteLater();
        bltProbed(m_bltRunning);         // R468_START_BLT_NOLOOK: no tasklist - START BLT goes on
    });
#if defined(Q_OS_WIN)
    // R468_BLT_LOOK_ARGS: the names (fast), then java's windows, then every window
    QStringList args;
    if (m_bltLook >= 1)
        args << QStringLiteral("/V");
    args << QStringLiteral("/FO") << QStringLiteral("CSV") << QStringLiteral("/NH");
    if (m_bltLook == 1)
        args << QStringLiteral("/FI") << QStringLiteral("IMAGENAME eq java*");
    p->start(QStringLiteral("tasklist"), args);
#else
    p->start(QStringLiteral("ps"), QStringList() << QStringLiteral("-A") << QStringLiteral("-o") << QStringLiteral("args="));
#endif
}

// R468_START_BLT_CPP
int TrackManager::bltStartState() const { return m_bltStartState; }

void TrackManager::setBltStart(int state)
{
    if (state == m_bltStartState)
        return;
    m_bltStartState = state;
    emit bltStartChanged();
}

QString TrackManager::bltShortcut()
{
    // the taskbar's own shortcut first (Tobias starts it from there), then the Start
    // menu and the desktop, then the program where its installer puts it
#if defined(Q_OS_WIN)
    const QString appData = QString::fromLocal8Bit(qgetenv("APPDATA"));
    const QString progData = QString::fromLocal8Bit(qgetenv("ProgramData"));
    QStringList dirs;
    if (appData.isEmpty() == false)
        dirs << appData + QStringLiteral("/Microsoft/Internet Explorer/Quick Launch/User Pinned/TaskBar")
             << appData + QStringLiteral("/Microsoft/Windows/Start Menu/Programs");
    if (progData.isEmpty() == false)
        dirs << progData + QStringLiteral("/Microsoft/Windows/Start Menu/Programs");
    dirs << QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    for (const QString &d : dirs)
    {
        QDirIterator it(d, QStringList() << QStringLiteral("*.lnk"), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            const QString f = it.next();
            const QString n = QFileInfo(f).completeBaseName().toLower();
            if (n.contains(QLatin1String("beat link trigger")) || n.contains(QLatin1String("beat-link-trigger")))
                return f;
        }
    }
    for (const char *env : { "ProgramFiles", "ProgramW6432", "LOCALAPPDATA" })
    {
        const QString root = QString::fromLocal8Bit(qgetenv(env));
        if (root.isEmpty())
            continue;
        for (const QString &rel : { QStringLiteral("/Beat Link Trigger/Beat Link Trigger.exe"),
                                    QStringLiteral("/Programs/Beat Link Trigger/Beat Link Trigger.exe") })
            if (QFileInfo::exists(root + rel))
                return root + rel;
    }
#elif defined(Q_OS_MACOS)
    if (QFileInfo::exists(QStringLiteral("/Applications/Beat Link Trigger.app")))
        return QStringLiteral("/Applications/Beat Link Trigger.app");
#endif
    return QString();
}

void TrackManager::startBlt()
{
    if (m_bltRunning || m_bltStartState == 1)
        return;
    if (m_bltStartTimer.isSingleShot() == false)
    {
        m_bltStartTimer.setSingleShot(true);
        connect(&m_bltStartTimer, &QTimer::timeout, this, [this]() {
            if (m_bltRunning == false && m_bltStartState == 1)
            {
                m_bltLaunchPending = false;   // R472_BLT_TIMEOUT: nothing opens by itself later
                setBltStart(2);          // a minute and no BLT: the page says so
            }
        });
    }
    setBltStart(1);
    m_bltStartTimer.start(60000);
    // one more look first: BLT coming up by hand (the 5 s look had not seen it yet)
    // must not get a second BLT beside it - the launch waits for the answer
    m_bltLaunchAskedMs = QDateTime::currentMSecsSinceEpoch();   // R472_BLT_FRESH_ASK
    m_bltReprobed = false;
    m_bltLaunchPending = true;
    probeBlt();
}

void TrackManager::bltProbed(bool running)
{
    if (running)
    {
        m_bltLaunchPending = false;
        m_bltStartTimer.stop();
        setBltStart(0);
        return;
    }
    if (m_bltLaunchPending == false)
        return;
    // R472_BLT_FRESH_LOOK: a look that began before the tap knows nothing of a BLT started by hand
    // since (the taskbar logo, a moment before) - one more look, then the launch
    if (m_bltChainMs < m_bltLaunchAskedMs && m_bltReprobed == false)
    {
        m_bltReprobed = true;
        m_bltLook = 0;
        QTimer::singleShot(200, this, &TrackManager::probeBlt);
        return;
    }
    m_bltLaunchPending = false;
    const QString target = bltShortcut();
    // a shortcut opens as a double-click on it does (the program, its folder, its arguments)
    if (target.isEmpty() || QDesktopServices::openUrl(QUrl::fromLocalFile(target)) == false)
    {
        m_bltStartTimer.stop();
        setBltStart(2);
    }
    // else STARTING ...: the 5 s look sees it come up (bltProbed(true) above)
}

// R470_SYNC_CPP
void TrackManager::runEngineSynced()
{
    const int off = m_engine != nullptr ? m_engine->syncOffset() : 0;
    if (m_syncTimersOn == false)
    {
        m_syncTimersOn = true;
        m_syncLate.setSingleShot(true);
        m_syncEarly.setSingleShot(true);
        m_syncLate.setTimerType(Qt::PreciseTimer);
        m_syncEarly.setTimerType(Qt::PreciseTimer);
        connect(&m_syncLate, &QTimer::timeout, this, [this]() {   // R472_SYNC_LOOK_RUN
            const bool section = m_syncLateSection;
            m_syncLateSection = false;
            runEngine(section);
        });
        connect(&m_syncEarly, &QTimer::timeout, this, &TrackManager::syncEarlyBeat);
    }
    const bool newBeat = m_playing && m_currentBeat > 0 && m_currentBeat != m_syncRealBeat;
    if (newBeat)
        m_syncRealBeat = m_currentBeat;
    if (m_currentBeat != m_syncAhead)
        m_syncAhead = -1;                // another beat than the one run early (or a jump)
    if (off > 0 && m_playing && m_linkStale == false && m_currentBeat != m_lastEngineBeat)
    {
        // the light later: this beat waits (a packet of the same beat does not restart it)
        if (m_syncLate.isActive() == false)
            m_syncLate.start(off);
        return;
    }
    m_syncLate.stop();
    const bool section = m_syncLateSection;   // R472_SYNC_LOOK_NOW
    m_syncLateSection = false;
    runEngine(section);
    if (off < 0 && newBeat && m_linkStale == false)
        syncPlanEarly(m_currentBeat, off);
    else if (newBeat || off >= 0)
        m_syncEarly.stop();
}

void TrackManager::syncPlanEarly(int beat, int afterMs)
{
    // the beat after this one, a beat from now plus afterMs (negative: earlier)
    // R472_SYNC_DECK: BLT's next packet comes on the deck's own tempo (Link's can be another's)
    const qreal bpm = (m_posBpm > 20.0 && QDateTime::currentMSecsSinceEpoch() - m_posBpmMs < 3000)
                    ? m_posBpm : engineBpm();
    if (bpm <= 20.0)
        return;
    const int due = int(qRound(60000.0 / bpm)) + afterMs;
    m_syncEarlyFor = beat;
    if (due > 0)
        m_syncEarly.start(due);
}

void TrackManager::syncSawBeat(int beat)
{
    // BLT says the beat that ran early: the next early one is timed from this, its real time
    if (m_syncAhead <= 0 || beat != m_syncAhead || beat == m_syncRealBeat || m_playing == false)
        return;
    m_syncRealBeat = beat;
    m_beatChangedMs = QDateTime::currentMSecsSinceEpoch();   // R472_SYNC_SAW: the echo window from BLT's beat
    if (m_engine != nullptr)
        m_engine->r706Early(m_beatChangedMs);                // TRACK_APP_DECKBEAT_R706
    const int off = m_engine != nullptr ? m_engine->syncOffset() : 0;
    if (off < 0 && m_linkStale == false)
        syncPlanEarly(beat, off);
}

void TrackManager::syncEarlyBeat()
{
    // only when nothing happened in between: the same track, playing, no newer beat
    if (m_playing == false || m_linkStale || m_engine == nullptr || m_engine->syncOffset() >= 0
        || m_syncEarlyFor < 1 || m_currentBeat != m_syncEarlyFor || m_lastEngineBeat != m_syncEarlyFor
        || (m_beatCount > 0 && m_syncEarlyFor + 1 > m_beatCount))
        return;
    // R472_SYNC_EDGE: never early onto another section, nor past a DJ loop's top - BLT says
    // those (a drop landed while the DJ looped the build; the bars went home and came back lit)
    if (m_loopTop > 0 && m_syncEarlyFor >= m_loopTop)
        return;
    {
        auto grid = [this](int b) {
            return (m_quantize > 1 && b > m_downbeat) ? ((b - 1 - m_downbeat) / m_quantize) * m_quantize + 1 + m_downbeat : b;
        };
        int s0 = 0, e0 = 0, s1 = 0, e1 = 0;
        sectionBounds(grid(m_syncEarlyFor), s0, e0);
        sectionBounds(grid(m_syncEarlyFor + 1), s1, e1);
        if (s0 != s1 || e0 != e1 || stateAtBeat(grid(m_syncEarlyFor + 1)) != stateAtBeat(grid(m_syncEarlyFor)))
            return;
    }
    m_currentBeat = m_syncEarlyFor + 1;  // its real packet then finds it done
    m_syncAhead = m_currentBeat;
    // the status packets that still say the beat before are BLT's echo (R187)
    m_beatChangedMs = QDateTime::currentMSecsSinceEpoch();
    m_engine->r706Early(m_beatChangedMs);    // TRACK_APP_DECKBEAT_R706
    emit positionChanged();              // R472_SYNC_EARLY_POS: the page's beat with the light
    updateState();
    runEngine(false);
    // a beat BLT does not say (it can skip one): the next early one goes on from
    // here - two at most past the last beat it did say
    if (m_currentBeat - m_syncRealBeat < 2)
        syncPlanEarly(m_currentBeat, 0);
}

// R486_MI_CPP
/* =====================================================================
 *  MIDI LEARN (runde 486, R486_MI) - in track_runtime/midimap.inc.cpp,
 *  part of trackmanager.cpp (both trees; the page's LEARN layer and SETUP's
 *  MIDI fold-out are on the layout branch only).
 *
 *  Tobias, 2026-10-20/21: "Naeste ting vi skal lave er midi mapping til faders
 *  og knapper" - any controller via MIDI LEARN, input only (nothing is sent
 *  back). Mockups 1-6 approved 10-21 with: the haze burst (3 s, back to his
 *  haze limit, below the limit before the next), a VC overlap is a yellow
 *  warning only, BLACKOUT held while the pad is down, a quick STUTTER latches.
 *
 *  - the door: InputOutputMap::inputValueChanged hears every patched input
 *    universe. It is emitted on the universe's thread (the buffered values,
 *    Universe::processFaders -> flushInput) and on the MIDI plugin's (every
 *    change to or from 0) - never the GUI thread: a QUEUED connection, and
 *    everything below runs on the GUI thread as the desk and the phone do.
 *  - a mapping: universe + QLC channel (CC n = n, Note n = 128 + n, OMNI puts
 *    the MIDI channel in bits 12-15) -> a control, named by its objectName on
 *    the v2 page. One control per channel, one channel per control: learning
 *    again moves it (UNDO puts the list back). Saved in trackengine/midi-map.
 *  - the SAME calls as the desk and the phone (remote.inc.cpp): ENERGY ends
 *    ENERGY AUTO, HAZE / FAN end HAZE AUTO, the trims snap as the desk's, the
 *    sections toggle as the tiles. The engine's laser and drop rules sit behind
 *    those calls. Nothing that asks SURE? on the page can be learned.
 *  - a fader takes over only when it passes the value on the screen (a
 *    motorless controller) and lets go when anything else moves the value. A
 *    move of one MIDI step (a pot's jitter) is no hand.
 *  - HAZE above his haze limit is a burst: it follows the fader while it
 *    moves, 3 s without a move and it goes back to the limit; the fader then
 *    has to come down to the limit before it can push above again.
 *  - a button acts on the press (0 -> more than 0); BLACKOUT, STUTTER and
 *    FLASH WHITE are held while the pad is down, as a finger on the desk.
 *  - while LEARN is on nothing acts - but a held pad still lets go.
 * ===================================================================== */

#define TRACK_MIDI_KEY          "trackengine/midi-map"
#define TRACK_MIDI_BURST_MS     3000      // R486_MI_BURST: the haze above the limit, still for 3 s
#define TRACK_MIDI_TAP_MS       250       // STUTTER: a quicker press latches (R427 on the desk)
#define TRACK_MIDI_LEARN_IDLE_MS 60000    // LEARN on its own for a minute: off
#define TRACK_MIDI_JITTER       3         // 0..255: one MIDI step is 2 (3 at the top)

namespace
{
enum { MidiFader = 0, MidiButton = 1, MidiHold = 2 };

QString midiDot() { return QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" "); }
}

/* ---------------------------------------------------------------- setup */

void TrackManager::midiInit()
{
    if (m_midiInit || m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return;
    m_midiInit = true;
    midiLoad();
    connect(m_engine, &TrackEngine::settingsImported, this, [this]() {
        midiLoad();                      // MIDI_EDIT_IMPORT: definitions and runtime change together
        midiRefresh();
    });
    m_midiTimer.setInterval(100);
    connect(&m_midiTimer, &QTimer::timeout, this, &TrackManager::midiTick);
    m_midiPatchTimer.setInterval(5000);  // TRACK_APP_MIDI_R571: the controller, also plugged in later
    connect(&m_midiPatchTimer, &QTimer::timeout, this, &TrackManager::midiAutoPatch);
    // TRACK_APP_MIDIMARK_R705: ... and whether the learned controllers are here, however the change came
    connect(&m_midiPatchTimer, &QTimer::timeout, this, [this]() {
        if (r705Look())
            emit midiChanged();
    });
    m_midiPatchTimer.start();
    // R486_MI_QUEUED: the universe's thread and the MIDI plugin's emit this - the work
    // is done here, on the GUI thread, after the event loop has it
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputValueChanged,
            this, &TrackManager::midiInput, Qt::QueuedConnection);
}

void TrackManager::midiLoad()
{
    // MIDI_EDIT_RELOAD: imported definitions cannot retain a held pad or old pickup/undo.
    for (MidiMap &m : m_midiMaps)
        midiRelease(m);
    m_midiMaps.clear();
    m_midiUndo.clear();
    m_midiCanUndo = false;
    m_midiHazeMoveMs = 0;
    midiLearnStop();
    m_midiTimer.stop();
    const QByteArray raw = QSettings().value(QStringLiteral(TRACK_MIDI_KEY)).toString().toUtf8();
    const QJsonArray list = QJsonDocument::fromJson(raw).array();
    for (const QJsonValue &v : list)
    {
        const QJsonObject o = v.toObject();
        MidiMap m;
        m.universe = quint32(o.value(QStringLiteral("u")).toInt(-1));
        m.channel = quint32(o.value(QStringLiteral("ch")).toInt(-1));
        m.device = o.value(QStringLiteral("dev")).toString();
        m.target = o.value(QStringLiteral("t")).toString();
        m.kind = o.value(QStringLiteral("k")).toInt(-1);
        // R544_MIDI_LOAD_DUP: a plain look - midiFind() re-homes and saves, and a save here wrote the half read
        bool dup = false;
        for (const MidiMap &x : m_midiMaps)
            if (x.universe == m.universe && x.channel == m.channel)
                dup = true;
        if (o.value(QStringLiteral("u")).toInt(-1) < 0 || o.value(QStringLiteral("ch")).toInt(-1) < 0
            || m.target.isEmpty() || m.kind < MidiFader || m.kind > MidiHold || dup)
            continue;
        m_midiMaps.append(m);
    }
    r623Rehome();                        // TRACK_APP_OWNMIDI_R623: each map to where its controller is now
}

void TrackManager::midiSave()
{
    QJsonArray list;
    for (const MidiMap &m : m_midiMaps)
    {
        QJsonObject o;
        o.insert(QStringLiteral("u"), int(m.universe));
        o.insert(QStringLiteral("ch"), int(m.channel));
        o.insert(QStringLiteral("dev"), m.device);
        o.insert(QStringLiteral("t"), m.target);
        o.insert(QStringLiteral("k"), m.kind);
        list.append(o);
    }
    QSettings().setValue(QStringLiteral(TRACK_MIDI_KEY),
                         QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
}

/* -------------------------------------------------------- the controls */

QVariantList TrackManager::midiTargets() const
{
    // the learnable controls - their names are the page's objectNames. Not here on purpose:
    // SHOW, LAST TRACK, FULL AUTO, UPDATE and SETUP (they ask SURE? or are no live control)
    QVariantList list;
    auto add = [&list](const QString &t, const QString &name, int kind)
    {
        QVariantMap m;
        m.insert(QStringLiteral("t"), t);
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("kind"), kind);
        list.append(m);
    };
    add(QStringLiteral("master"), QStringLiteral("MASTER DIMMER"), MidiFader);
    if (m_engine != nullptr)
    {
        // a group with a fader (an ON/OFF-only group has no trim)
        const QVariantList groups = m_engine->groups();
        for (const QVariant &g : groups)
        {
            const QVariantMap gm = g.toMap();
            if (gm.value(QStringLiteral("ani")).toBool())        // TRACK_APP_LASERSWITCH_R712: its two keys on RIG
            {
                add(QStringLiteral("laserEngine"), QStringLiteral("LASER ENGINE"), MidiButton);
                add(QStringLiteral("laserControl"), QStringLiteral("LASER CONTROL"), MidiButton);
            }
            if (gm.value(QStringLiteral("switchOnly")).toBool())
                continue;
            const QString key = gm.value(QStringLiteral("key")).toString();
            add(QStringLiteral("groupTrim:") + key, key.toUpper(), MidiFader);
        }
    }
    add(QStringLiteral("energy"), QStringLiteral("ENERGY"), MidiFader);
    add(QStringLiteral("haze"), QStringLiteral("HAZE"), MidiFader);
    add(QStringLiteral("fan"), QStringLiteral("FAN SPEED"), MidiFader);
    add(QStringLiteral("nextLook"), QStringLiteral("NEXT LOOK"), MidiButton);
    add(QStringLiteral("hold"), QStringLiteral("HOLD"), MidiButton);
    add(QStringLiteral("freeze"), QStringLiteral("FREEZE"), MidiHold);         // TRACK_APP_FREEZE_R727
    add(QStringLiteral("calm"), QStringLiteral("CALM"), MidiButton);
    add(QStringLiteral("pump"), QStringLiteral("PUMP OFF"), MidiHold);         // TRACK_APP_PUMPOFF_R744
    add(QStringLiteral("stutter"), QStringLiteral("STUTTER"), MidiHold);
    add(QStringLiteral("blackout"), QStringLiteral("BLACKOUT"), MidiHold);
    add(QStringLiteral("flash"), QStringLiteral("FLASH WHITE"), MidiHold);
    add(QStringLiteral("flashColour"), QStringLiteral("FLASH COLOUR"), MidiHold);   // TRACK_APP_FLASHCOLOUR_R610
    add(QStringLiteral("dropHit"), QStringLiteral("DROP HIT"), MidiButton);
    add(QStringLiteral("hitKind:1"), QStringLiteral("DROP HIT FLASH"), MidiButton);      // TRACK_APP_TIDY_R707: as on the page
    add(QStringLiteral("hitKind:2"), QStringLiteral("DROP HIT STROBE"), MidiButton);
    add(QStringLiteral("hitKind:3"), QStringLiteral("DROP HIT DARK"), MidiButton);
    add(QStringLiteral("hitKind:4"), QStringLiteral("DROP HIT THUNDER"), MidiButton);    // TRACK_APP_HITSTORM_R734
    add(QStringLiteral("allAuto"), QStringLiteral("ALL AUTO"), MidiButton);
    if (m_engine != nullptr)                     // TRACK_APP_SOLO_R707: SOLO's tiles, the lamp types this rig has
        for (const QString &type : m_engine->soloTypes())
            add(QStringLiteral("solo:") + type, QStringLiteral("SOLO ") + type.toUpper(), MidiButton);
    if (m_engine != nullptr)                     // TRACK_APP_CONTROL_R711: they work whatever the page shows
        for (const QStringList &c : m_engine->controlMidiTargets())
            add(c.at(0), c.at(1), c.at(2).toInt());
    add(QStringLiteral("energyAuto"), QStringLiteral("ENERGY AUTO"), MidiButton);
    add(QStringLiteral("followMusic"), QStringLiteral("SECTION AUTO"), MidiButton);
    add(QStringLiteral("positionAuto"), QStringLiteral("POSITION AUTO"), MidiButton);
    // TRACK_APP_MIDIPAGES_R661: the heads' positions (their tiles' objectNames)
    add(QStringLiteral("position:start"), QStringLiteral("HEADS START POSITION"), MidiButton);
    add(QStringLiteral("position:column"), QStringLiteral("HEADS CENTER COLUMN"), MidiButton);
    add(QStringLiteral("position:down"), QStringLiteral("HEADS STRAIGHT DOWN"), MidiButton);
    add(QStringLiteral("headBeams"), QStringLiteral("HEADS BEAMS"), MidiButton);        // TRACK_APP_BEAMS_R740
    if (trackAppObject() != nullptr)             // TRACK_APP_MIDI_R556: the BARS page's tiles (their objectNames)
    {
        add(QStringLiteral("barsAuto"), QStringLiteral("BARS AUTO"), MidiButton);
        add(QStringLiteral("bars:on"), QStringLiteral("BARS ON"), MidiButton);
        add(QStringLiteral("bars:chase"), QStringLiteral("BARS CHASE"), MidiButton);
        add(QStringLiteral("bars:home"), QStringLiteral("BARS HOME"), MidiButton);
        add(QStringLiteral("bars:under"), QStringLiteral("BARS HOME UNDER"), MidiButton);
        add(QStringLiteral("bars:down"), QStringLiteral("BARS DOWN"), MidiButton);
        // TRACK_APP_MIDIPAGES_R661: the page button and the LASER page's tiles
        add(QStringLiteral("posPage"), QStringLiteral("HEADS / BARS / LASER PAGE"), MidiButton);
        add(QStringLiteral("aniAuto"), QStringLiteral("LASER AUTO"), MidiButton);
        add(QStringLiteral("ani:on"), QStringLiteral("LASER ON"), MidiButton);
        add(QStringLiteral("ani:next"), QStringLiteral("LASER NEXT"), MidiButton);
    }
    add(QStringLiteral("autoColour"), QStringLiteral("COLOUR AUTO"), MidiButton);
    add(QStringLiteral("hazeAuto"), QStringLiteral("HAZE AUTO"), MidiButton);
    const QStringList sections = QStringList() << QStringLiteral("normal") << QStringLiteral("break")
                                               << QStringLiteral("build") << QStringLiteral("drop");
    for (const QString &st : sections)
        add(QStringLiteral("section:") + st, st.toUpper(), MidiButton);
    if (m_engine != nullptr)
    {
        const QVariantList palette = m_engine->palette();
        for (const QVariant &c : palette)
            add(QStringLiteral("colour:") + c.toString(), c.toString().toUpper(), MidiButton);
    }
    return list;
}

int TrackManager::midiKind(const QString &target) const
{
    const QVariantList list = midiTargets();
    for (const QVariant &v : list)
    {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("t")).toString() == target)
            return m.value(QStringLiteral("kind")).toInt();
    }
    return -1;
}

QString TrackManager::midiName(const QString &target) const
{
    // R513_OLD_MIDI_NAME (r511 REMOTE P1): "Last heard" names the control on EVERY MIDI message, and
    // midiTargets() walks the whole show for it (groups(), ~3 ms) - a moving fader sends ~50 a second, on
    // the GUI thread. A target's name never changes: a group's, a colour's and a section's is its key in
    // capitals (exactly as midiTargets() makes it), the fixed controls' are looked up once and kept
    if (target.startsWith(QLatin1String("groupTrim:")))
        return target.mid(10).toUpper();
    if (target.startsWith(QLatin1String("colour:")))
        return target.mid(7).toUpper();
    if (target.startsWith(QLatin1String("section:")))
        return target.mid(8).toUpper();
    if (target.startsWith(QLatin1String("solo:")))       // TRACK_APP_SOLO_R707
        return QStringLiteral("SOLO ") + target.mid(5).toUpper();
    static QHash<QString, QString> known;
    const QHash<QString, QString>::const_iterator hit = known.constFind(target);
    if (hit != known.constEnd())
        return hit.value();
    QString name = target.section(QLatin1Char(':'), -1).toUpper();
    const QVariantList list = midiTargets();
    for (const QVariant &v : list)
    {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("t")).toString() == target)
        {
            name = m.value(QStringLiteral("name")).toString();
            break;
        }
    }
    known.insert(target, name);
    return name;
}

QString TrackManager::midiSource(quint32 universe, quint32 channel, bool shortForm) const
{
    const quint32 c = channel & 0x0FFF;
    QString what;
    QString tag;
    if (c <= 127)
    {
        what = QStringLiteral("CC %1").arg(c);
        tag = what;
    }
    else if (c <= 255)
    {
        what = QStringLiteral("Note %1").arg(c - 128);
        tag = QStringLiteral("NOTE %1").arg(c - 128);
    }
    else if (c <= 383)
    {
        what = QStringLiteral("Aftertouch %1").arg(c - 256);
        tag = QStringLiteral("AT %1").arg(c - 256);
    }
    else if (c <= 511)
    {
        what = QStringLiteral("Program %1").arg(c - 384);
        tag = QStringLiteral("PC %1").arg(c - 384);
    }
    else if (c == 512)
    {
        what = QStringLiteral("Channel pressure");
        tag = QStringLiteral("PRESS");
    }
    else if (c == 513)
    {
        what = QStringLiteral("Pitch wheel");
        tag = QStringLiteral("PITCH");
    }
    else
    {
        what = QStringLiteral("Input %1").arg(channel);
        tag = QStringLiteral("IN %1").arg(channel);
    }
    if (shortForm)
        return tag;
    InputPatch *ip = r623Own(universe) == false && m_doc != nullptr && m_doc->inputOutputMap() != nullptr
                   ? m_doc->inputOutputMap()->inputPatch(universe) : nullptr;   // TRACK_APP_OWNMIDI_R623
    QString text = what;
    if (ip == nullptr || ip->pluginName() == QLatin1String("MIDI"))
    {
        // OMNI: the MIDI channel rides in bits 12-15; else the device's own channel
        int midiCh = 1;
        if (channel >= 4096)
            midiCh = int(channel >> 12) + 1;
        else if (ip != nullptr)
        {
            const QVariant p = ip->getPluginParameters().value(QStringLiteral("midichannel"));
            if (p.isValid() && p.toInt() >= 0 && p.toInt() <= 15)
                midiCh = p.toInt() + 1;
        }
        text += midiDot() + QStringLiteral("ch %1").arg(midiCh);
    }
    else
        text = QStringLiteral("Input %1").arg(channel);
    if (r623Own(universe))               // TRACK_APP_OWNMIDI_R623: TRACK's own port - the controller's name, no universe
    {
        const QString name = r623Name(universe);
        return name.isEmpty() ? text : text + midiDot() + name;
    }
    return text + midiDot() + QStringLiteral("universe %1").arg(universe + 1);
}

static QString r594MidiBase(QString name)
{
    // TRACK_APP_FIX_R594: Windows names a controller on another USB port (or a second of its kind) "2- MIDI Mix" -
    // the same controller. The number in front, the case and the spaces round it are not part of who it is
    static const QRegularExpression front(QStringLiteral("^\\s*\\d+\\s*-\\s*"));
    // TRACK_APP_MIDIMARK_R705: a controller with more than one port has the number inside: "MIDIIN2 (2- Launchkey)"
    static const QRegularExpression inner(QStringLiteral("\\(\\s*\\d+\\s*-\\s*"));
    return name.remove(front).replace(inner, QStringLiteral("(")).trimmed().toLower();
}

int TrackManager::midiFind(quint32 universe, quint32 channel)
{
    if (r623Own(universe))
    {
        // TRACK_APP_OWNMIDI_R623: TRACK's own port. The map is its controller's by name - another controller can
        // stand at the place in Windows' list where this one was learned (r623Rehome moves a map with its controller)
        const int port = int(universe) - 1000;
        const QString base = port < m_r623Bases.count() ? m_r623Bases.at(port) : QString();
        for (int i = 0; i < m_midiMaps.count(); i++)
        {
            const MidiMap &m = m_midiMaps.at(i);
            if (m.universe == universe && m.channel == channel
                && (m.device.isEmpty() || r594MidiBase(m.device) == base))
                return i;
        }
        return -1;
    }
    for (int i = 0; i < m_midiMaps.count(); i++)
        if (m_midiMaps.at(i).universe == universe && m_midiMaps.at(i).channel == channel)
            return i;
    // the controller was patched on another universe since: the same device, the same channel
    InputPatch *ip = m_doc != nullptr && m_doc->inputOutputMap() != nullptr
                   ? m_doc->inputOutputMap()->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->inputName().isEmpty())
        return -1;
    for (int i = 0; i < m_midiMaps.count(); i++)
    {
        MidiMap &m = m_midiMaps[i];
        // TRACK_APP_FIX_R594: by the controller's own name - moved to another USB port it came back as "2- MIDI Mix"
        // on another universe, and his learned buttons and faders stayed with the old name and did nothing
        if (m.channel != channel || r594MidiBase(m.device) != r594MidiBase(ip->inputName()))
            continue;
        InputPatch *was = r623Own(m.universe) ? nullptr : m_doc->inputOutputMap()->inputPatch(m.universe);
        if (was != nullptr && was != ip && r594MidiBase(was->inputName()) == r594MidiBase(m.device))
            continue;                    // still there: a second one of the same kind
        m.universe = universe;
        midiSave();
        return i;
    }
    return -1;
}

qreal TrackManager::midiCurrent(const QString &target) const
{
    if (m_engine == nullptr)
        return -1.0;
    if (target == QLatin1String("energy"))
        return qBound(0.0, energyTrim() / 100.0, 1.0);
    if (target == QLatin1String("master"))
        return m_engine->master();
    if (target == QLatin1String("haze"))
        return m_engine->haze();
    if (target == QLatin1String("fan"))
        return m_engine->fan();
    if (target.startsWith(QLatin1String("groupTrim:")))
    {
        const QVariantMap trims = m_engine->trims();
        const QString key = target.mid(10);
        return trims.contains(key) ? trims.value(key).toDouble() : -1.0;
    }
    return -1.0;
}

/* ------------------------------------------------------------ the input */

void TrackManager::midiInput(quint32 universe, quint32 channel, uchar value, const QString &key)
{
    Q_UNUSED(key)
    if (m_engine == nullptr)
        return;
    if (m_r623Started && m_r623Qlc.contains(universe))
        return;                          // TRACK_APP_OWNMIDI_R623: its own input, handed on to the Virtual Console
    if (m_midiFromRaw == false && m_midiPatchWorks == false && trackAppObject() != nullptr
        && int(universe) == m_midiOwnU)  // TRACK_APP_MIDIFIX_R574: another port's patch says nothing about ours
    {
        m_midiPatchWorks = true;         // TRACK_APP_MIDI_R571D: QLC+'s patch delivers - the plugin's own stand down
        m_engine->noteMidi(QStringLiteral("patch-first:u%1:%2").arg(universe + 1).arg(channel));
    }
    const quint32 c = channel & 0x0FFF;
    if (c >= 529 && c <= 531)
        return;                          // a MIDI clock's beat / start / stop is no control
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // TRACK_APP_MIDI_R572: the same value on the same control within 3 ms is a copy, not a second press
    if (channel == m_midiLastCh && value == m_midiLastVal && m_midiLastMs >= 0 && now - m_midiLastMs <= 3)
        return;
    m_midiLastCh = channel;
    m_midiLastVal = value;
    m_midiLastMs = now;
    const int raw = int(value);
    const int idx = midiFind(universe, channel);
    // TRACK_APP_MIDIMARK_R705: what speaks is here - and where this control's fader stands is known from now on
    const bool firstWord = (r623Own(universe) == false && m_r705Heard.contains(universe) == false)
                        || (idx >= 0 && m_midiMaps.at(idx).heard == false);
    if (r623Own(universe) == false)
        m_r705Heard.insert(universe);
    if (idx >= 0)
        m_midiMaps[idx].heard = true;
    if (firstWord && r705Look())
        m_midiDirty = true;
    m_midiLast = QStringLiteral("Last heard: ") + midiSource(universe, channel, false)
               + QStringLiteral(" = %1 %").arg(qRound(raw * 100.0 / 255.0));
    if (idx >= 0)
        m_midiLast += QStringLiteral("  ") + QChar(0x2192) + QStringLiteral("  ") + midiName(m_midiMaps.at(idx).target);
    midiTouch();

    if (m_midiLearn)
    {
        // R486_MI_LEARN_QUIET: nothing acts while learning - a held pad still lets go, and
        // the controls remember where the controller is (a fader takes over after)
        if (idx >= 0)
        {
            MidiMap &m = m_midiMaps[idx];
            if (m.kind == MidiHold && raw == 0 && m.armed)
                midiButton(idx, raw, now);
            m.lastRaw = raw;
            if (m.kind == MidiFader)
            {
                m.taken = false;
                m.anchorRaw = raw;
            }
        }
        midiLearnHeard(universe, channel, raw);
        return;
    }
    if (idx < 0)
        return;                          // R486_MI_UNMAPPED: heard, shown, nothing more
    if (m_midiMaps.at(idx).kind == MidiFader)
        midiFader(idx, raw, now);
    else
        midiButton(idx, raw, now);
}

void TrackManager::midiFader(int idx, int raw, qint64 now)
{
    MidiMap &m = m_midiMaps[idx];
    const QString target = m.target;
    const qreal v = raw / 255.0;
    if (target == QLatin1String("control:next"))                 // TRACK_APP_NEXT_R714: a cross-fader for light
    {
        const bool moved = m.lastRaw >= 0 && raw != m.lastRaw;
        m.lastRaw = raw;
        if (moved)
            m_engine->controlNextFader(v);
        return;
    }
    if (target == QLatin1String("control:lift"))                 // TRACK_APP_CONTROL2_R713: the height of the beams; back to 0 lets go
    {
        const bool moved = m.lastRaw >= 0 && raw != m.lastRaw;
        m.lastRaw = raw;
        if (moved)
            m_engine->controlLiftKnob(v);
        return;
    }
    if (target.startsWith(QLatin1String("control:hand-")))       // TRACK_APP_HANDS_R714: page 3 on a fader: his finger too
    {
        const bool moved = m.lastRaw >= 0 && raw != m.lastRaw;
        m.lastRaw = raw;
        if (moved)
            m_engine->controlHandKnob(target.mid(8), v);
        return;
    }
    if (target.startsWith(QLatin1String("control:touch-")))      // TRACK_APP_CONTROL_R711: a knob is his finger, there is nothing to pick up
    {
        const bool moved = m.lastRaw >= 0 && raw != m.lastRaw;
        m.lastRaw = raw;
        if (moved)
            m_engine->controlKnob(target.endsWith(QLatin1Char('y')), v);
        return;
    }
    const qreal cur = midiCurrent(target);
    if (cur < 0)
    {
        m.lastRaw = raw;
        return;                          // a group no longer in the show
    }
    // R486_MI_LETGO: anything else moved it (the desk, the phone, AUTO, LAST TRACK) - it lets go
    if (m.taken && qAbs(cur - m.lastSet) > 0.011)
    {
        m.taken = false;
        m.anchorRaw = m.lastRaw;
        m_midiDirty = true;
    }
    if (m.taken == false)
    {
        // R486_MI_PICKUP: a motorless fader takes over when it passes the screen's value -
        // moved more than a step from where it rested, and across (or onto) the value
        const qreal p = m.lastRaw >= 0 ? m.lastRaw / 255.0 : -1.0;
        const bool moved = m.anchorRaw >= 0 && qAbs(raw - m.anchorRaw) > TRACK_MIDI_JITTER;
        const bool across = p >= 0 && (p - cur) * (v - cur) <= 0;
        // R487_B1_PICKUP_END: at an end (0 or 100 %) there is no passing the value - a fader that
        // was on it (within 2 %) and then moved takes over too
        bool take = moved && (across || qAbs(v - cur) <= 0.02 || (p >= 0 && qAbs(p - cur) <= 0.02));
        // R486_MI_BURST_REARM: over the haze limit only from below it - after a burst the
        // fader comes down to the limit first
        if (take && target == QLatin1String("haze") && v > m_engine->hazeRest() + 0.001
            && !(p >= 0 && (p < 0.03 ? 0.0 : p) <= m_engine->hazeRest() + 0.001))   // R487_B1_REARM_OFF: the bottom 3 % is off
            take = false;
        // R491_M_TRIM_SWITCH: an ON/OFF-only group has no trim (midiTargets) - a map from another
        // show or an import does not drive one the page cannot show (checked once, at the take)
        if (take && target.startsWith(QLatin1String("groupTrim:")) && midiKind(target) != MidiFader)
            take = false;
        if (m.anchorRaw < 0)
            m.anchorRaw = raw;
        // R511_REMOTE_FADER_ANCHOR (r511 bug round): "where it rested" follows the fader - a move of more
        // than a step is its new place. It stayed where the fader was first heard (or let go): a fader once
        // moved without taking over was "moved" all night, and when ENERGY AUTO's clock (or HAZE AUTO)
        // brought the value to it, ONE jitter step of the pot took it over - AUTO off by a pot's noise.
        // A hand, however slow, still moves more than a step from its last place every other message
        else if (moved)
            m.anchorRaw = raw;
        m.lastRaw = raw;
        if (take == false)
            return;
        m.taken = true;
        m.appliedRaw = -1;
        m_engine->noteMidi(QStringLiteral("take:") + target);
        m_midiDirty = true;
    }
    else if (m.appliedRaw >= 0 && (raw == m.appliedRaw   // R544_MIDI_ENDS: the same value again is no move, at the ends too
                                   || (qAbs(raw - m.appliedRaw) <= TRACK_MIDI_JITTER && raw != 0 && raw != 255)))
    {
        m.lastRaw = raw;
        return;                          // R486_MI_JITTER: one MIDI step is no hand (the ends always land)
    }
    m.lastRaw = raw;
    m.appliedRaw = raw;

    // the same calls as the desk's faders (and the phone's)
    if (target == QLatin1String("energy"))
    {
        if (m_engine->roomAuto())
            m_engine->setRoomAuto(false);    // a hand on ENERGY, as the desk's press
        setEnergyTrim(qRound(v * 100.0));
    }
    else if (target == QLatin1String("master"))
        m_engine->setMaster(v);
    else if (target == QLatin1String("fan"))
        m_engine->setFan(v < 0.03 ? 0.0 : v);
    else if (target == QLatin1String("haze"))
    {
        const qreal level = v < 0.03 ? 0.0 : v;
        // R486_MI_BURST (Tobias 10-21): over his haze limit it lives while the fader moves
        if (level > m_engine->hazeRest() + 0.001)
            m_midiHazeMoveMs = now;
        else
            m_midiHazeMoveMs = 0;
        m_engine->setHaze(level);
    }
    else if (target.startsWith(QLatin1String("groupTrim:")))
    {
        qreal t = v;
        if (t > 0.97)
            t = 1.0;
        else if (t < 0.03)
            t = 0.0;
        t = qRound(t * 100.0) / 100.0;       // whole percent, as the desk (runde 221)
        m_engine->setGroupTrim(target.mid(10), t);
    }
    // the list may have changed under a signal: find it again
    const int again = midiFind(m.universe, m.channel);
    if (again >= 0)
        m_midiMaps[again].lastSet = midiCurrent(target);
}

void TrackManager::midiButton(int idx, int raw, qint64 now)
{
    MidiMap &m = m_midiMaps[idx];
    // TRACK_APP_PAD_R561 (BACKLOG r491 point 4, Tobias 11-06 "Kun BLACKOUT-pad"): the pad armed BLACKOUT, its
    // release got lost, and BLACKOUT was let go elsewhere since - the pad's hold is forgotten: the next press
    // is a press again (it was ignored), and a late release no longer lets go a BLACKOUT locked on the screen
    if (m.kind == MidiHold && m.armed && m.target == QLatin1String("blackout") && m.boGen != m_r561BoOff)
    {
        m.armed = false;
        m.lastRaw = 0;
    }
    // R511_REMOTE_PC_PRESS (r511 bug round): a Program Change has no release - the MIDI plugin hands QLC+
    // 127 every time, never 0 - so a button learned on one acted on the first press and never again
    // ("was" stayed down): every one is a press
    const quint32 pc = m.channel & 0x0FFF;
    if (pc >= 384 && pc <= 511)
        m.lastRaw = 0;
    const bool was = m.lastRaw > 0;
    m.lastRaw = raw;
    const bool press = raw > 0 && was == false;
    const bool release = raw == 0 && was;
    const QString target = m.target;
    if (m.kind == MidiHold)
    {
        // R486_MI_HOLD: as a finger on the desk's tile (TouchInput's press / release)
        if (press)
        {
            if (target == QLatin1String("flash"))
            {
                // R544_MIDI_PC_FLASH: a Program Change has no release (R511) - a map learned before R511 (or
                // imported) toggles, as BLACKOUT and STUTTER do there
                if (pc >= 384 && pc <= 511 && m.armed)
                {
                    m.armed = false;
                    m_engine->setFlash(false);
                }
                else
                {
                    m.armed = true;
                    m_engine->setFlash(true);
                }
            }
            else if (target == QLatin1String("flashColour"))   // TRACK_APP_FLASHCOLOUR_R610: as FLASH WHITE
            {
                if (pc >= 384 && pc <= 511 && m.armed)
                {
                    m.armed = false;
                    m_engine->setFlashColour(false);
                }
                else
                {
                    m.armed = true;
                    m_engine->setFlashColour(true);
                }
            }
            else if (target == QLatin1String("freeze"))       // TRACK_APP_FREEZE_R727: as FLASH WHITE
            {
                m.armed = (pc >= 384 && pc <= 511 && m.armed) == false;
                m_engine->freezeHand(1, m.armed);
            }
            else if (target == QLatin1String("blackout"))
            {
                if (m_engine->blackout())
                {
                    m_engine->setBlackout(false);
                    m.armed = false;
                }
                else
                {
                    m_engine->setBlackout(true);
                    m_engine->r712BoHold(1, (pc >= 384 && pc <= 511) == false);     // TRACK_APP_CONTROL_R712 (a Program Change is a tap)
                    m.armed = true;
                    m.boGen = m_r561BoOff;       // TRACK_APP_PAD_R561
                }
            }
            else if (target == QLatin1String("stutter"))
            {
                if (m_engine->stutter())
                {
                    m_engine->setStutter(false);
                    m.armed = false;
                }
                else
                {
                    m_engine->setStutter(true);
                    m.armed = true;
                    m.pressMs = now;
                }
            }
            else if (target == QLatin1String("pump"))    // TRACK_APP_PUMPOFF_R744
            {
                m.armed = m_engine->pumpOff() == false;
                m.pressMs = now;
                m_engine->setPumpOff(m.armed);
            }
            else if (target.startsWith(QLatin1String("control:")))   // TRACK_APP_CONTROL_R711
            {
                m.armed = (pc >= 384 && pc <= 511) == false;         // (a Program Change has no release: a tap)
                m_engine->controlMidi(target.mid(8), true);
                if (m.armed == false)
                    m_engine->controlMidi(target.mid(8), false);
            }
            m_engine->noteMidi(target + QStringLiteral(":1"));
        }
        else if (release && m.armed)
        {
            m.armed = false;
            if (target == QLatin1String("flash"))
                m_engine->setFlash(false);
            else if (target == QLatin1String("flashColour"))
                m_engine->setFlashColour(false);  // TRACK_APP_FLASHCOLOUR_R610
            else if (target == QLatin1String("freeze"))
                m_engine->freezeHand(1, false);   // TRACK_APP_FREEZE_R727
            else if (target == QLatin1String("blackout"))
                m_engine->setBlackout(false);
            else if (target == QLatin1String("stutter") && now - m.pressMs >= TRACK_MIDI_TAP_MS)
                m_engine->setStutter(false);     // a quick press latches it (R427)
            else if (target == QLatin1String("pump") && now - m.pressMs >= TRACK_MIDI_TAP_MS)
                m_engine->setPumpOff(false);     // TRACK_APP_PUMPOFF_R744
            else if (target.startsWith(QLatin1String("control:")))
                m_engine->controlMidi(target.mid(8), false);         // TRACK_APP_CONTROL_R711
            m_engine->noteMidi(target + QStringLiteral(":0"));
        }
        m_midiDirty = true;
        return;
    }
    if (press == false)
        return;                          // R486_MI_RELEASE: a tap is the press
    midiTap(target);
    m_midiDirty = true;
}

void TrackManager::midiTap(const QString &target)
{
    TrackEngine *e = m_engine;
    // R486_MI_SAME_CALLS: the page's tiles, line for line
    if (target == QLatin1String("nextLook"))
        e->next();
    else if (target == QLatin1String("hold"))
        e->setHold(!e->hold());
    else if (target == QLatin1String("calm"))
        e->calm(e->calmBarsLeft() > 0 ? 0 : 16);
    else if (target == QLatin1String("dropHit"))
        e->setHitKind(e->hitKind() > 0 ? 0 : e->hitLast());
    else if (target.startsWith(QLatin1String("hitKind:")))
        e->setHitKind(qBound(1, target.mid(8).toInt(), 4));
    else if (target == QLatin1String("allAuto"))
        allAuto();
    else if (target.startsWith(QLatin1String("solo:")))      // TRACK_APP_SOLO_R707
        e->soloTap(target.mid(5));
    else if (target.startsWith(QLatin1String("control:")))   // TRACK_APP_CONTROL_R711
        e->controlMidi(target.mid(8), true);
    // TRACK_APP_LASERSWITCH_R712: a button that was put on the group's own switch, by the names RIG's row had: ENGINE
    else if (target == QLatin1String("laserEngine")
             || ((target.startsWith(QLatin1String("groupSwitch:")) || target.startsWith(QLatin1String("groupTrim:")))
                 && e->aniGroup(target.section(QLatin1Char(':'), 1))))
        e->setAniEngine(!e->aniEngineOn());
    else if (target == QLatin1String("laserControl"))
        e->setAniControl(!e->aniControlOn());
    else if (target == QLatin1String("energyAuto"))
        e->setRoomAuto(true);
    else if (target == QLatin1String("followMusic"))
        setOverrideState(QString());
    else if (target == QLatin1String("headBeams"))            // TRACK_APP_BEAMS_R740
        e->setBeams(!e->beams());
    else if (target.startsWith(QLatin1String("position:")))   // TRACK_APP_MIDIPAGES_R661: as the tile
        e->setPositionMode(e->positionMode() == target.mid(9) ? QString() : target.mid(9));
    else if (target == QLatin1String("posPage") && trackAppObject() != nullptr)
        emit midiPage();
    else if (target == QLatin1String("aniAuto") && trackAppObject() != nullptr)
        e->aniAuto();
    else if (target == QLatin1String("ani:on") && trackAppObject() != nullptr)
        e->setAniOn(!e->aniOn());
    else if (target == QLatin1String("ani:next") && trackAppObject() != nullptr)
        e->aniStep(1);
    else if (target == QLatin1String("positionAuto"))
        e->setPositionMode(QString());
    else if (target == QLatin1String("barsAuto") && trackAppObject() != nullptr)   // TRACK_APP_MIDI_R556
        e->barsAuto();
    else if (target == QLatin1String("bars:on") && trackAppObject() != nullptr)
        e->setBarsOn(!e->barsOn());
    else if (target == QLatin1String("bars:chase") && trackAppObject() != nullptr)
        e->setBarsChase(!e->barsChase());
    else if (target.startsWith(QLatin1String("bars:")) && trackAppObject() != nullptr)
        e->setBarsAim(e->barsAim() == target.mid(5) ? QString() : target.mid(5));
    else if (target == QLatin1String("autoColour"))
        e->setColourOverride(QString());
    else if (target == QLatin1String("hazeAuto"))
        e->setHazeAuto(true);
    else if (target.startsWith(QLatin1String("section:")))
    {
        const QString st = target.mid(8);
        setOverrideState(overrideState() == st ? QString() : st);
    }
    else if (target.startsWith(QLatin1String("colour:")))
        e->toggleColourOverride(target.mid(7));
    else
        return;
    e->noteMidi(target);
}

void TrackManager::allAuto()
{
    // R486_MI_ALL_AUTO: the page's allAuto() (runde 396 + HAZE AUTO, Tobias 20-10), for a pad
    if (m_engine != nullptr)
        m_engine->controlGiveBack();             // TRACK_APP_CONTROL_R711: AGAIN and BALL end; nothing waits any more, and nothing below is kept
    if (m_engine == nullptr)
        return;
    m_engine->setRoomAuto(true);
    if (m_engine->hazeAvailable())
        m_engine->setHazeAuto(true);
    setOverrideState(QString());
    m_engine->soloTap(QString());                // TRACK_APP_SOLO_R707
    m_engine->setPositionMode(QString());
    m_engine->setBeams(false);                   // TRACK_APP_BEAMS_R740
    m_engine->setPumpOff(false);                 // TRACK_APP_PUMPOFF_R744
    m_engine->setColourOverride(QString());
    m_engine->setSpeed(0);                       // TRACK_APP_ANSWERS_R709: SPEED and the lamps he has picked too
    m_engine->lampsBack();
    if (trackAppObject() != nullptr)             // TRACK_APP_ALLAUTO_R556: the laser bars too
    {
        m_engine->barsAuto();
        if (m_engine->aniHand())
            m_engine->aniAuto();                  // TRACK_APP_FIX_R570: and the animation lasers
    }
}

/* ---------------------------------------------------------------- LEARN */

void TrackManager::midiSetBanner(int kind, const QString &text, const QString &sub, const QString &target)
{
    m_midiBanner.clear();
    m_midiBanner.insert(QStringLiteral("kind"), kind);     // 0 pick a control, 1 waiting, 2 learned, 3 not that
    m_midiBanner.insert(QStringLiteral("text"), text);
    m_midiBanner.insert(QStringLiteral("sub"), sub);
    m_midiBanner.insert(QStringLiteral("t"), target);
}

void TrackManager::midiIdleBanner()
{
    if (r705NoController())
    {
        // TRACK_APP_MIDIMARK_R705: LEARN without a controller asked him to move one - it says what is missing instead,
        // and turns into the line below by itself when the controller comes (r705Banner)
        const QString none = QStringLiteral("No MIDI controller") + midiDot();
        const bool busy = m_midiListen.startsWith(QLatin1String("Could not open"));      // it is there: another program has it
        midiSetBanner(0, busy ? QStringLiteral("No MIDI controller to learn from")
                              : QStringLiteral("No MIDI controller to learn from - plug it in, it is found by itself"),
                      m_midiListen.startsWith(none) ? m_midiListen.mid(none.size()) : m_midiListen, QString());
        return;
    }
    midiSetBanner(0, QStringLiteral("Tap a control, then move a fader or press a button on your controller"),
                  m_midiListen.isEmpty()
                  ? QStringLiteral("No MIDI input patched in QLC+ - patch your controller under Inputs/Outputs")
                  : QStringLiteral("Nothing on the page or in the room reacts while learning"), QString());
}

void TrackManager::midiLearnStart()
{
    midiInit();
    midiRefresh();
    // TRACK_APP_MIDIHEAL_R599: LEARN is where he finds out the controller is deaf - one that has said nothing for
    // ten seconds is opened again first (at most every five seconds)
    if (trackAppObject() != nullptr && m_midiOwnU >= 0)
    {
        const qint64 r599Now = QDateTime::currentMSecsSinceEpoch();
        if ((m_midiLastMs < 0 || r599Now - m_midiLastMs > 10000)
            && (m_r599ReopenMs < 0 || r599Now - m_r599ReopenMs > 5000))
            r599Reopen(QStringLiteral("learn"));
    }
    m_midiLearn = true;
    m_midiTarget.clear();
    m_midiCanUndo = false;
    m_midiLearnMs = QDateTime::currentMSecsSinceEpoch();
    midiIdleBanner();
    if (m_engine != nullptr)
        m_engine->noteMidi(QStringLiteral("learn:1"));
    midiTouch();
    emit midiChanged();
}

void TrackManager::midiLearnStop()
{
    if (m_midiLearn == false)
        return;
    m_midiLearn = false;
    m_midiTarget.clear();
    m_midiCanUndo = false;
    m_midiBanner.clear();
    if (m_engine != nullptr)
        m_engine->noteMidi(QStringLiteral("learn:0"));
    emit midiChanged();
}

void TrackManager::midiSelect(const QString &target)
{
    if (m_midiLearn == false)
        return;
    const int kind = midiKind(target);
    if (kind < 0)
        return;
    m_midiTarget = target;
    m_midiLearnMs = QDateTime::currentMSecsSinceEpoch();
    r705WaitBanner(kind);
    emit midiChanged();
}

bool TrackManager::r705NoController() const
{
    return trackAppObject() != nullptr && m_r590MidiOk == false && m_midiListen.isEmpty() == false;
}

void TrackManager::r705WaitBanner(int kind)
{
    midiSetBanner(1, midiName(m_midiTarget) + QStringLiteral(" - waiting for MIDI") + QChar(0x2026),
                  r705NoController() ? m_midiListen     // TRACK_APP_MIDIMARK_R705: there is none to move
                  : kind == MidiFader ? QStringLiteral("Move a fader or a knob on your controller. A button cannot drive a fader.")
                                      : QStringLiteral("Press a button or a pad on your controller."), m_midiTarget);
}

void TrackManager::midiCancel()
{
    if (m_midiLearn == false)
        return;
    m_midiTarget.clear();
    m_midiLearnMs = QDateTime::currentMSecsSinceEpoch();
    midiIdleBanner();
    emit midiChanged();
}

void TrackManager::midiLearnHeard(quint32 universe, quint32 channel, int raw)
{
    if (m_midiTarget.isEmpty())
        return;                          // no control picked: only "last heard"
    const QString target = m_midiTarget;
    const int kind = midiKind(target);
    const quint32 c = channel & 0x0FFF;
    InputPatch *ip = r623Own(universe) ? nullptr : m_doc->inputOutputMap()->inputPatch(universe);   // TRACK_APP_OWNMIDI_R623
    // an endless encoder sends steps, not a place: not in this round
    if (ip != nullptr && ip->profile() != nullptr)
    {
        QLCInputChannel *ich = ip->profile()->channel(channel);
        if (ich != nullptr && ich->type() == QLCInputChannel::Encoder)
        {
            midiSetBanner(3, QStringLiteral("That was an endless encoder - not supported yet"),
                          QStringLiteral("Use a fader or a knob with ends, or a button."), target);
            emit midiChanged();
            return;
        }
    }
    if (kind == MidiFader)
    {
        if ((c >= 128 && c <= 255) || (c >= 384 && c <= 511))
        {
            midiSetBanner(3, QStringLiteral("That was a button - ") + midiName(target) + QStringLiteral(" needs a fader or a knob"),
                          QStringLiteral("Move a fader or a knob on your controller, or CANCEL."), target);
            emit midiChanged();
            return;
        }
        if (raw <= 4 || raw >= 251)
        {
            // a CC button sends only its ends - a fader soon sends something between
            midiSetBanner(3, QStringLiteral("Heard ") + midiSource(universe, channel, false)
                          + QStringLiteral(" at %1 %").arg(qRound(raw * 100.0 / 255.0)),
                          QStringLiteral("If it is a fader, move it towards the middle - a button cannot drive a fader."), target);
            emit midiChanged();
            return;
        }
    }
    else if (raw == 0)
        return;                          // a release is no press
    else if (kind == MidiHold && c >= 384 && c <= 511)
    {
        // R511_REMOTE_PC_HOLD (r511 bug round): held while the pad is down needs a release - a Program
        // Change never sends one: FLASH WHITE (or BLACKOUT) learned on it went on and stayed on
        midiSetBanner(3, QStringLiteral("That was a program change - ") + midiName(target) + QStringLiteral(" needs a pad that lets go"),
                      QStringLiteral("Press a pad or a button that sends a note or a CC, or CANCEL."), target);
        emit midiChanged();
        return;
    }

    m_midiUndo = m_midiMaps;
    QString was;                         // what this channel drove before
    QString had;                         // where this control was before
    for (int i = m_midiMaps.count() - 1; i >= 0; i--)
    {
        MidiMap &m = m_midiMaps[i];
        if (m.universe == universe && m.channel == channel)
        {
            if (m.target != target)
                was = m.target;
            midiRelease(m);              // MIDI_EDIT_REASSIGN: release before losing the old route
            m_midiMaps.removeAt(i);
        }
        else if (m.target == target)
        {
            had = midiSource(m.universe, m.channel, false);
            midiRelease(m);
            m_midiMaps.removeAt(i);
        }
    }
    MidiMap m;
    m.universe = universe;
    m.channel = channel;
    m.device = r623Own(universe) ? r623Name(universe) : (ip != nullptr ? ip->inputName() : QString());
    m.target = target;
    m.kind = kind;
    m.lastRaw = raw;
    m.anchorRaw = raw;
    m.heard = true;                      // TRACK_APP_MIDIMARK_R705
    m_midiMaps.append(m);
    midiSave();
    midiScanVc();
    r705Look();
    m_midiCanUndo = true;
    m_midiTarget.clear();
    m_midiLearnMs = QDateTime::currentMSecsSinceEpoch();

    QString sub;
    if (was.isEmpty() == false)
        sub = midiSource(universe, channel, true) + QStringLiteral(" was on ") + midiName(was)
            + QStringLiteral(" - ") + midiName(was) + QStringLiteral(" has no MIDI now. ");
    else if (had.isEmpty() == false)
        sub = midiName(target) + QStringLiteral(" was on ") + had + QStringLiteral(" - that one does nothing now. ");
    const int j = midiFind(universe, channel);
    if (j >= 0 && m_midiMaps.at(j).warn.isEmpty() == false)
        sub += QStringLiteral("Also on a Virtual Console widget (\"") + m_midiMaps.at(j).warn
             + QStringLiteral("\") - both will react. ");
    sub += QStringLiteral("Tap the next control, or DONE.");
    const QString kindText = kind == MidiFader ? QStringLiteral("fader") : kind == MidiHold ? QStringLiteral("held") : QStringLiteral("button");
    midiSetBanner(2, midiName(target) + QStringLiteral("  ") + QChar(0x2190) + QStringLiteral("  ")
                  + midiSource(universe, channel, false) + QStringLiteral("  (") + kindText + QStringLiteral(")"), sub, target);
    if (m_engine != nullptr)
        m_engine->noteMidi(QStringLiteral("learn:") + target + QStringLiteral(":%1:%2").arg(universe).arg(channel));
    emit midiChanged();
}

void TrackManager::midiUndo()
{
    if (m_midiCanUndo == false)
        return;
    // MIDI_EDIT_UNDO: restore mappings, never a historical pressed pad or taken fader.
    for (MidiMap &m : m_midiMaps)
        midiRelease(m);
    m_midiMaps.clear();
    for (const MidiMap &saved : m_midiUndo)
    {
        MidiMap m;
        m.universe = saved.universe;
        m.channel = saved.channel;
        m.device = saved.device;
        m.target = saved.target;
        m.kind = saved.kind;
        m_midiMaps.append(m);
    }
    midiScanVc();
    m_midiUndo.clear();
    m_midiCanUndo = false;
    midiSave();
    if (m_midiLearn)
        midiIdleBanner();
    emit midiChanged();
}

void TrackManager::midiRelease(MidiMap &m)
{
    // MIDI_EDIT_RELEASE: only effects this pad still holds; a quick STUTTER tap is latched.
    const bool held = m.armed;
    m.armed = false;
    if (held && m_engine != nullptr)
    {
        if (m.target == QLatin1String("flash"))
            m_engine->setFlash(false);
        else if (m.target == QLatin1String("flashColour"))
            m_engine->setFlashColour(false);      // TRACK_APP_FLASHCOLOUR_R610
        else if (m.target == QLatin1String("freeze"))
            m_engine->freezeHand(1, false);       // TRACK_APP_FREEZE_R727
        else if (m.target == QLatin1String("blackout"))
        {
            if (m.boGen == m_r561BoOff)          // TRACK_APP_FIX_R570: a stale hold lets nothing go
                m_engine->setBlackout(false);
        }
        else if (m.target == QLatin1String("stutter"))
            m_engine->setStutter(false);
        else if (m.target == QLatin1String("pump"))
            m_engine->setPumpOff(false);
        else if (m.target.startsWith(QLatin1String("control:")))
            m_engine->controlMidi(m.target.mid(8), false);           // TRACK_APP_CONTROL_R711
    }
    // R487_B1_BURST_CLEAR: a haze burst ends with its mapping - back to his limit first.
    // The same applies to reassignment, UNDO and import, preserving midiTick's ownership check.
    if (m.target == QLatin1String("haze") && m_midiHazeMoveMs > 0)
    {
        m_midiHazeMoveMs = 1;
        midiTick();
    }
}

void TrackManager::midiClear(const QString &target)
{
    for (int i = m_midiMaps.count() - 1; i >= 0; i--)
        if (m_midiMaps.at(i).target == target)
        {
            midiRelease(m_midiMaps[i]);
            m_midiMaps.removeAt(i);
        }
    m_midiCanUndo = false;
    m_midiUndo.clear();
    midiSave();
    emit midiChanged();
}

void TrackManager::midiClearAll()
{
    // the page asks SURE? first
    QStringList targets;
    for (const MidiMap &m : m_midiMaps)
        targets << m.target;
    for (const QString &t : targets)
        midiClear(t);
    if (m_engine != nullptr)
        m_engine->noteMidi(QStringLiteral("clear-all"));
}

void TrackManager::midiAutoPatch()
{
    // TRACK_APP_MIDI_R571B (Tobias 11-06, again: "MIDI virker stadig ikke!!"): TRACK owns the MIDI input in the
    // TRACK app (it has no Inputs/Outputs page). Every 5 s: the controller - an Akai MIDImix when one is there,
    // else the input the show's MIDI patch names, else the first - is patched by TRACK itself once, so the patch
    // is wired to the input map whatever happened when the show loaded (a device missing, busy or at another
    // number), and again when the devices change. A failure (another program holds the device) is tried again
    if (r623Active())
    {
        // TRACK_APP_OWNMIDI_R623 (Tobias 11-20): the TRACK app reads its controller itself - none of the patching,
        // rescanning and opening below. (Without winmm, or with QLC_TRACK_OLDMIDI=1: all of it as before)
        r623Tick();
        return;
    }
    if (trackAppObject() == nullptr || m_doc == nullptr || m_doc->inputOutputMap() == nullptr
        || m_doc->ioPluginCache() == nullptr)
        return;
    QLCIOPlugin *midi = m_doc->ioPluginCache()->plugin(QStringLiteral("MIDI"));
    if (midi == nullptr)
        return;
    // TRACK_APP_MIDIHEAL_R599 (Tobias 11-14: the MIDImix listed and "Listening on", nothing heard): QLC+'s QML
    // program never hears Windows' device changes (only the old UI hands its window to the hot-plug monitor), so
    // the MIDI plugin kept the devices and the handles it opened at the start for good. A controller that Windows
    // took away and gave back (a cable, a hub, power saving, plugged in again) stood "Open" on a dead handle. The
    // TRACK app listens for the change itself and opens the controller again where it has not spoken since
    if (m_r599Filter == false)
    {
        m_r599Filter = true;
        m_r599DevTimer.setSingleShot(true);
        connect(&m_r599DevTimer, &QTimer::timeout, this, &TrackManager::r599DevSettle);
        QPointer<TrackManager> self(this);
        r599InstallDevFilter([self]() {
            if (self.isNull() == false)
                QMetaObject::invokeMethod(self.data(), [self]() {
                    if (self.isNull() == false)
                        self->r599DevChanged();
                }, Qt::QueuedConnection);
        });
    }
    if (m_midiRawHooked == false)
    {
        // TRACK_APP_MIDI_R571D: the plugin's own values, for the line TRACK patched
        m_midiRawHooked = true;
        connect(midi, &QLCIOPlugin::valueChanged, this,
                [this, midi](quint32, quint32 input, quint32 channel, uchar value, const QString &key) {
            if (m_midiOwnU < 0 || m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
                return;
            InputPatch *ip = m_doc->inputOutputMap()->inputPatch(quint32(m_midiOwnU));
            if (ip == nullptr || ip->plugin() != midi || ip->input() != input)
                return;
            if (m_midiRawCount++ == 0)
            {
                if (m_engine != nullptr)
                    m_engine->noteMidi(QStringLiteral("raw-first:%1:%2").arg(m_midiOwnName).arg(channel));
                m_r599Reopens = 0;       // TRACK_APP_MIDIHEAL_R599: it speaks
                QTimer::singleShot(0, this, &TrackManager::midiRefresh);
            }
            if (m_midiPatchWorks)
                return;                  // the patch delivers: QLC+'s own path
            m_midiFromRaw = true;
            midiInput(quint32(m_midiOwnU), channel, value, key);
            m_midiFromRaw = false;
        }, Qt::QueuedConnection);
    }
    const QStringList ins = midi->inputs();
    // TRACK_APP_MIDIFIX_R615 (Tobias 11-15: MIDI virker fortsat ikke - the night's log showed only "LoopBe Internal
    // MIDI", never the MIDimix): log the whole list QLC+ sees each time it changes, so what Windows actually offers is
    // known from the zip
    if (m_engine != nullptr)
    {
        const QString seen = ins.join(QStringLiteral(" | "));
        if (seen != m_midiListSeen)
        {
            m_midiListSeen = seen;
            m_engine->noteMidi(QStringLiteral("list:") + (ins.isEmpty() ? QStringLiteral("(none)") : seen));
        }
    }
    // TRACK_APP_MIDIFIX_R575 (review): the plugin lists the devices it found at the start - a MIDImix that was not
    // there yet (cold boot, a hub waking, a cable in later) was never seen. With no controller listed (nothing but
    // virtual ports), the plugin looks again: every 30 s ten times, then every 5 min. Never while a controller is
    // listed - his working MIDImix is not touched. The devices it drops close themselves (MIDICLOSE_R575), and
    // QLC+ reconnects its patches on the plugin's configurationChanged
    {
        bool controller = false;
        foreach (const QString &n0, ins)
        {
            const QString l = n0.toLower();
            if (l.contains(QStringLiteral("loopbe")) == false && l.contains(QStringLiteral("loopmidi")) == false
                && l.contains(QStringLiteral("virtual")) == false && l.contains(QStringLiteral("microsoft")) == false
                && l.contains(QStringLiteral("rtpmidi")) == false && l.contains(QStringLiteral("network")) == false)
                controller = true;
        }
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if (controller == false && m_midiRescanMs < 0)
            m_midiRescanMs = nowMs;      // the start's own list is fresh: the first look again in 30 s
        else if (controller == false && nowMs - m_midiRescanMs >= (m_midiRescans < 10 ? 30000 : 300000))
        {
            m_midiRescanMs = nowMs;
            m_midiRescans++;
            if (m_engine != nullptr)
                m_engine->noteMidi(QStringLiteral("rescan:%1").arg(m_midiRescans));
            QMetaObject::invokeMethod(midi, "slotDeviceAdded", Qt::DirectConnection, Q_ARG(uint, 0), Q_ARG(uint, 0));
            if (m_midiOwnU >= 0)
                midiOwnReset();
            m_midiOwnU = -1;
            m_midiOwnName.clear();
            midiRefresh();
            return;                      // the next look (5 s) patches what it found
        }
    }
    InputOutputMap *io = m_doc->inputOutputMap();
    int midiU = -1, freeU = -1;
    for (quint32 u = 0; u < io->universesCount(); u++)
    {
        InputPatch *ip = io->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
        {
            if (freeU < 0)
                freeU = int(u);
        }
        else if (ip->plugin() == midi && midiU < 0)
            midiU = int(u);
    }
    if (ins.isEmpty())
    {
        if (m_midiOwnU >= 0 && m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("gone:%1").arg(m_midiOwnName));
        if (m_midiOwnU >= 0)
            midiOwnReset();              // TRACK_APP_MIDIFIX_R574
        m_midiOwnU = -1;                 // nothing to hear - the next device is patched when it comes
        return;
    }
    int pick = -1;
    for (int i = 0; i < ins.count() && pick < 0; i++)
    {
        const QString n = ins.at(i).toLower();
        if (n.contains(QStringLiteral("midimix")) || n.contains(QStringLiteral("midi mix")))
            pick = i;
    }
    // TRACK_APP_MIDI_R571C: else a real controller - a virtual port (LoopBe, loopMIDI ...) only when nothing else
    auto virtualPort = [](const QString &n) {
        const QString l = n.toLower();
        return l.contains(QStringLiteral("loopbe")) || l.contains(QStringLiteral("loopmidi")) || l.contains(QStringLiteral("virtual"))
            || l.contains(QStringLiteral("microsoft")) || l.contains(QStringLiteral("rtpmidi")) || l.contains(QStringLiteral("network"));
    };
    for (int i = 0; i < ins.count() && pick < 0; i++)
        if (virtualPort(ins.at(i)) == false)
            pick = i;
    if (pick < 0 && midiU >= 0 && io->inputPatch(quint32(midiU))->input() < quint32(ins.count()))
        pick = int(io->inputPatch(quint32(midiU))->input());
    // TRACK_APP_REVIEWFIX_R617: R571C - a virtual port only when nothing else (R615's unpatch-and-log every 5 s is
    // undone: it reversed that and changed nothing; the MIDimix is still picked first the moment Windows lists it)
    if (pick < 0)
        pick = 0;
    // ours already, and still that device on that number: nothing to do
    if (m_midiOwnU >= 0)
    {
        InputPatch *ip = io->inputPatch(quint32(m_midiOwnU));
        if (ip != nullptr && ip->plugin() == midi && int(ip->input()) == pick && m_midiOwnName == ins.at(pick))
        {
            midiOpenIfDeaf(midi, quint32(pick));   // TRACK_APP_MIDI_R571F
            return;
        }
    }
    // TRACK_APP_MIDI_R571E: the show's patch has the controller already - take it as it is (never close and
    // reopen an open device: Windows may refuse the reopen, and QLC+ has let go of the patch by then)
    if (midiU >= 0 && int(io->inputPatch(quint32(midiU))->input()) == pick)
    {
        if (m_midiOwnU != midiU || m_midiOwnName != ins.at(pick))
        {
            m_midiOwnU = midiU;
            m_midiOwnName = ins.at(pick);
            midiOwnReset();              // TRACK_APP_MIDIFIX_R574
            // TRACK_APP_MIDIFIX_R574: OMNI - a controller off MIDI channel 1 (or an old per-device setting) is heard;
            // channel 1 keeps its numbers
            midi->setParameter(quint32(midiU), quint32(pick), QLCIOPlugin::Input, QStringLiteral("midichannel"), 16);
            if (m_engine != nullptr)
                m_engine->noteMidi(QStringLiteral("kept:%1:u%2").arg(ins.at(pick)).arg(midiU + 1));
            midiRefresh();
        }
        midiOpenIfDeaf(midi, quint32(pick));   // TRACK_APP_MIDI_R571F
        return;
    }
    const int target = midiU >= 0 ? midiU : freeU;
    if (target < 0)
        return;
    InputPatch *was = io->inputPatch(quint32(target));
    const QString profile = was != nullptr ? was->profileName() : QString();
    const bool ok = io->setInputPatch(quint32(target), QStringLiteral("MIDI"), ins.at(pick), quint32(pick), profile);
    if (ok)
    {
        m_midiOwnU = target;
        m_midiOwnName = ins.at(pick);
        m_midiFailName.clear();
        midiOwnReset();                  // TRACK_APP_MIDIFIX_R574
        midi->setParameter(quint32(target), quint32(pick), QLCIOPlugin::Input, QStringLiteral("midichannel"), 16);   // OMNI
        if (m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("patched:%1:u%2").arg(ins.at(pick)).arg(target + 1));
    }
    else
    {
        if (m_midiOwnU >= 0)
            midiOwnReset();              // TRACK_APP_MIDIFIX_R574
        m_midiOwnU = -1;
        if (m_midiFailName != ins.at(pick) && m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("open-failed:%1").arg(ins.at(pick)));   // once per device
        m_midiFailName = ins.at(pick);
    }
    midiRefresh();
}

void TrackManager::r599DevChanged()
{
    // TRACK_APP_MIDIHEAL_R599: Windows says its devices changed (one message per device node, in bursts) - looked
    // at once the burst has settled
    if (trackAppObject() == nullptr)
        return;
    if (m_r599DevMs < 0)
        m_r599DevMs = QDateTime::currentMSecsSinceEpoch();
    m_r599DevTimer.start(2500);
}

void TrackManager::r599DevSettle()
{
    const qint64 since = m_r599DevMs;
    m_r599DevMs = -1;
    if (since < 0 || trackAppObject() == nullptr || m_doc == nullptr || m_doc->ioPluginCache() == nullptr)
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool own = r623Active();       // TRACK_APP_OWNMIDI_R623
    if (own)
    {
        m_r623UsbMs = now;
        r623::askUsb();                  // what is on USB now - for the page's line and the log
    }
    // a pad under his finger: not now (twenty seconds at most - a release that got lost holds nothing up)
    bool held = false;
    for (int i = 0; i < m_midiMaps.count(); i++)
        held = held || m_midiMaps.at(i).armed;
    if (held && m_r599Waits < 8)
    {
        m_r599Waits++;
        m_r599DevMs = since;
        m_r599DevTimer.start(2500);
        return;
    }
    m_r599Waits = 0;
    // heard since the change: its handle is alive, whatever else came or went
    if ((m_midiOwnU >= 0 || own) && m_midiLastMs >= since)
    {
        if (own)
            m_r599Reopens = 0;
        return;
    }
    // a PC whose devices change all the time (a loose plug elsewhere): 20 s, a minute, five minutes apart
    const qint64 gap = m_r599Reopens <= 0 ? 20000 : (m_r599Reopens == 1 ? 60000 : 300000);
    if (m_r599ReopenMs >= 0 && now - m_r599ReopenMs < gap)
        return;
    m_r599Reopens++;
    if (own)
    {
        // TRACK_APP_OWNMIDI_R623: its own ports are let go and opened again - a handle from before the change can be
        // dead with the device still in Windows' list (a port Windows refuses is asked for again every 2 s)
        m_r599ReopenMs = now;
        if (m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("own:reopen:devchange"));
        r623::reopen();
        return;
    }
    r599Reopen(QStringLiteral("devchange"));
}

void TrackManager::r599Reopen(const QString &why)
{
    // TRACK_APP_MIDIHEAL_R599: the MIDI plugin looks at Windows' devices again - it closes the handles it has
    // (MIDICLOSE_R575), QLC+ opens its patches again on the plugin's configurationChanged, and TRACK patches the
    // controller by name on its next look (half a second)
    if (m_doc == nullptr || m_doc->ioPluginCache() == nullptr)
        return;
    QLCIOPlugin *midi = m_doc->ioPluginCache()->plugin(QStringLiteral("MIDI"));
    if (midi == nullptr)
        return;
    m_r599ReopenMs = QDateTime::currentMSecsSinceEpoch();
    if (m_engine != nullptr)
        m_engine->noteMidi(QStringLiteral("reopen:") + why);
    QMetaObject::invokeMethod(midi, "slotDeviceAdded", Qt::DirectConnection, Q_ARG(uint, 0), Q_ARG(uint, 0));
    if (m_midiOwnU >= 0)
        midiOwnReset();
    m_midiOwnU = -1;
    m_midiOwnName.clear();
    midiRefresh();
    QTimer::singleShot(500, this, &TrackManager::midiAutoPatch);
}

void TrackManager::midiOpenIfDeaf(QLCIOPlugin *midi, quint32 line)
{
    // TRACK_APP_MIDI_R571F: nothing heard yet - is the device open at all? The plugin opens a closed one and
    // answers no for an open one (or one Windows refuses)
    if (midi == nullptr || m_midiOwnU < 0 || m_midiRawCount > 0 || m_midiPatchWorks)
        return;
    // TRACK_APP_MIDI_R572: the plugin's own status first. Open and silent: nothing to open (asking again only
    // leaves the plugin another connection). Not open: Windows refused it - another program has it (a browser
    // MIDI tester, the Akai editor, a DAW): WinMM gives a MIDI input to one program at a time
    const QString info = midi->inputInfo(line);
    const int state = info.contains(QStringLiteral("Not Open"), Qt::CaseInsensitive) ? 0
                    : info.contains(QStringLiteral("Open"), Qt::CaseInsensitive) ? 1 : -1;
    if (state != m_midiOpenState)
    {
        m_midiOpenState = state;
        if (m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("status:%1:%2").arg(state == 1 ? QStringLiteral("open")
                               : state == 0 ? QStringLiteral("not-open") : QStringLiteral("unknown"), m_midiOwnName));
        midiRefresh();
    }
    if (state == 1)
        return;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (m_midiOpenTries >= 12 && nowMs - m_midiOpenLastMs < 60000)
        return;
    m_midiOpenLastMs = nowMs;
    const bool opened = midi->openInput(line, quint32(m_midiOwnU));
    m_midiOpenTries++;
    if (opened)
    {
        m_midiOpenState = 1;
        midiRefresh();
    }
    if (m_engine != nullptr && (opened || m_midiOpenTries == 1 || m_midiOpenTries % 12 == 0))
        m_engine->noteMidi(opened ? QStringLiteral("opened:%1").arg(m_midiOwnName)
                                  : QStringLiteral("open-tries:%1:%2").arg(m_midiOwnName).arg(m_midiOpenTries));
}

void TrackManager::midiRefresh()
{
    midiInit();
    if (r623Active())
    {
        // TRACK_APP_OWNMIDI_R623: the page says what TRACK's own input sees (r623Sync)
        m_midiListen = m_r623Started ? m_r623Listen : QStringLiteral("Looking for a MIDI controller ...");
        m_r590MidiOk = m_r623Ok;
        midiScanVc();
        r705Look();                      // TRACK_APP_MIDIMARK_R705
        r705Banner();
        emit midiChanged();
        return;
    }
    // where QLC+ hears input: every universe with an input patched
    QStringList where;
    if (m_doc != nullptr && m_doc->inputOutputMap() != nullptr)
    {
        InputOutputMap *io = m_doc->inputOutputMap();
        for (quint32 u = 0; u < io->universesCount(); u++)
        {
            InputPatch *ip = io->inputPatch(u);
            if (ip == nullptr || ip->plugin() == nullptr)
                continue;
            if (trackAppObject() != nullptr && ip->input() >= quint32(ip->plugin()->inputs().count()))
                continue;                // TRACK_APP_MIDI_R571: a patch on a device that is not there hears nothing
            QString line = QStringLiteral("universe %1 - %2 input \"%3\"").arg(u + 1).arg(ip->pluginName(), ip->inputName());
            if (ip->pluginName() == QLatin1String("MIDI"))
            {
                const QVariant p = ip->getPluginParameters().value(QStringLiteral("midichannel"));
                if (p.isValid() && p.toInt() >= 0 && p.toInt() <= 15)
                    line += QStringLiteral(" (MIDI channel %1)").arg(p.toInt() + 1);
                else
                    line += QStringLiteral(" (all MIDI channels)");
            }
            where << line;
        }
    }
    m_midiListen = where.isEmpty() ? QString() : QStringLiteral("Listening on ") + where.join(QStringLiteral(", "));
    // TRACK_APP_FIX_R590 (#15): the dot's colour - an input is patched, and (the TRACK app) Windows opened it. The
    // page asked only whether the line had any text, and in the TRACK app it always has: "no MIDI device seen",
    // "Could not open ..." showed a green dot
    m_r590MidiOk = where.isEmpty() == false && (trackAppObject() == nullptr || m_midiOpenState != 0);
    // TRACK_APP_MIDI_R571C: in the TRACK app the panel says what TRACK sees
    if (trackAppObject() != nullptr && m_doc != nullptr && m_doc->ioPluginCache() != nullptr)
    {
        QLCIOPlugin *midi = m_doc->ioPluginCache()->plugin(QStringLiteral("MIDI"));
        const QStringList ins = midi != nullptr ? midi->inputs() : QStringList();
        const QString seen = midi == nullptr ? QStringLiteral("no MIDI plugin loaded")
                           : ins.isEmpty() ? QStringLiteral("no MIDI device seen - is the controller plugged in?")
                           : QStringLiteral("MIDI devices: ") + ins.join(QStringLiteral(", "));
        if (seen != m_midiSeenList && m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("seen:") + seen);
        m_midiSeenList = seen;
        // TRACK_APP_MIDIHEAL_R599: open, and not one value from it yet - said, so "listening" is not read as "working"
        if (m_midiListen.isEmpty() == false && m_midiOwnU >= 0 && m_midiOpenState != 0
            && m_midiRawCount == 0 && m_midiPatchWorks == false)
            m_midiListen += midiDot() + QStringLiteral("nothing heard from it yet");
        // TRACK_APP_MIDI_R572: patched, but Windows would not open it
        if (m_midiOpenState == 0 && m_midiOwnName.isEmpty() == false && m_midiListen.isEmpty() == false)
            m_midiListen = QStringLiteral("Could not open %1 (another program using it?)").arg(m_midiOwnName)
                         + midiDot() + m_midiListen;
        m_midiListen = m_midiListen.isEmpty()
                     ? (midi != nullptr && ins.isEmpty() == false ? QStringLiteral("Could not open %1 (another program using it?) - ").arg(ins.join(QStringLiteral(" / "))) + seen : seen)
                     : m_midiListen + midiDot() + seen;
    }
    midiScanVc();
    r705Look();                          // TRACK_APP_MIDIMARK_R705
    r705Banner();
    emit midiChanged();
}

/* TRACK_APP_MIDIMARK_R705 (Tobias 12-24: the MIDI marks "maybe hidden until there actually is a MIDI controller"): is
 * the controller this control was learned on here NOW - not "is it learned", not "is a line of text there". Asked of
 * what hears it: the port is in Windows' list and TRACK has it open (looked at every 2 s, on its own thread; pulled out
 * = not in the list, another program has it = not open), and it is the controller he learned by name ("2- MIDI Mix" on
 * another USB port is the same one). A loopback or a network input is a controller only once it has spoken */
bool TrackManager::r705MapHere(const MidiMap &m) const
{
    if (r623Active() && r623Own(m.universe))
    {
        const int k = int(m.universe) - 1000;
        if (k >= m_r623States.count() || k >= m_r623Heard.count() || m_r623States.at(k) != 1)
            return false;
        if (m.device.isEmpty() == false && r594MidiBase(m.device) != m_r623Bases.at(k))
            return false;                // another controller stands there now
        return m_r623Heard.at(k) || r623::isVirtual(m_r623Names.at(k).toStdWString()) == false;
    }
    if (m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return false;
    // QLC+'s own inputs: patched on its universe - or on another one since, by the same name (midiFind moves the map
    // there with the first message)
    InputOutputMap *io = m_doc->inputOutputMap();
    for (quint32 u = 0; u < io->universesCount(); u++)
    {
        InputPatch *ip = io->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr || ip->input() >= quint32(ip->plugin()->inputs().count()))
            continue;                    // nothing patched, or a patch on a device that is not there
        if (m.device.isEmpty() ? u != m.universe : r594MidiBase(ip->inputName()) != r594MidiBase(m.device))
            continue;
        const bool midi = ip->pluginName() == QLatin1String("MIDI");
        if (midi && trackAppObject() != nullptr && int(u) == m_midiOwnU && m_midiOpenState == 0)
            continue;                    // there, but another program has it
        const bool real = midi ? r623::isVirtual(ip->inputName().toStdWString()) == false
                               : ip->pluginName() == QLatin1String("HID");
        if (real || m_r705Heard.contains(u))
            return true;
    }
    return false;
}

bool TrackManager::r705Look()
{
    // true = another answer than the page was last given. A controller that left: where its faders stand is not known
    // any more (they can be moved while it is unplugged) - no ghost until it is heard again
    QByteArray now;
    for (MidiMap &m : m_midiMaps)
    {
        const bool here = r705MapHere(m);
        now.append(here ? '1' : '0');
        if (here == false)
            m.heard = false;
    }
    if (now == m_r705Here)
        return false;
    m_r705Here = now;
    return true;
}

bool TrackManager::midiHere() const
{
    for (const MidiMap &m : m_midiMaps)
        if (r705MapHere(m))
            return true;
    return false;
}

void TrackManager::r705Banner()
{
    // LEARN's line follows the controller: it says when there is none to move, and asks again when it is back
    if (m_midiLearn == false)
        return;
    const int kind = m_midiBanner.value(QStringLiteral("kind")).toInt();
    if (kind == 0 && m_midiTarget.isEmpty())
        midiIdleBanner();
    else if (kind == 1 && m_midiTarget.isEmpty() == false)
        r705WaitBanner(midiKind(m_midiTarget));
}

void TrackManager::midiScanVc()
{
    // R486_MI_VC (Tobias 10-21: a warning only): a Virtual Console widget on the same
    // channel reacts too - QLC+'s VC hears the same signal. Read through Qt's meta
    // system: the VC is App's, not ours
    QHash<quint64, QString> used;
    QObject *vc = m_view != nullptr && m_view->rootContext() != nullptr
                ? m_view->rootContext()->contextProperty(QStringLiteral("virtualConsole")).value<QObject *>() : nullptr;
    if (vc != nullptr)
    {
        QVariantList widgets;
        if (QMetaObject::invokeMethod(vc, "widgetsList", Qt::DirectConnection, Q_RETURN_ARG(QVariantList, widgets),
                                      Q_ARG(QVariantList, QVariantList()), Q_ARG(quint32, quint32(0xFFFFFFFFu))))
        {
            for (const QVariant &w : widgets)
            {
                const QVariantMap wm = w.toMap();
                QObject *widget = wm.value(QStringLiteral("classRef")).value<QObject *>();
                if (widget == nullptr)
                    continue;
                const QVariantList sources = widget->property("inputSourcesList").toList();
                for (const QVariant &s : sources)
                {
                    const QVariantMap sm = s.toMap();
                    if (sm.contains(QStringLiteral("universe")) == false || sm.value(QStringLiteral("invalid")).toBool())
                        continue;
                    const quint64 k = (quint64(sm.value(QStringLiteral("universe")).toUInt()) << 32)
                                    | (sm.value(QStringLiteral("channel")).toUInt() & 0xFFFF);
                    if (used.contains(k) == false)
                        used.insert(k, wm.value(QStringLiteral("label")).toString());
                }
            }
        }
    }
    for (MidiMap &m : m_midiMaps)
    {
        m.warn = used.value((quint64(m.universe) << 32) | (m.channel & 0xFFFF));
        // TRACK_APP_OWNMIDI_R623: its own port is handed on to the universe the show's MIDI patch stood on
        if (r623Own(m.universe) == false)
            continue;
        for (auto it = m_r623Qlc.constBegin(); it != m_r623Qlc.constEnd(); ++it)   // TRACK_APP_VCHANDON_R624
        {
            const QString w = used.value((quint64(*it) << 32) | (m.channel & 0xFFFF));
            if (w.isEmpty() == false)
                m.warn = w;
        }
    }
}

/* ------------------------------------------------------- for the pages */

bool TrackManager::midiLearn() const { return m_midiLearn; }
QString TrackManager::midiLearnTarget() const { return m_midiTarget; }
QVariantMap TrackManager::midiBanner() const { return m_midiBanner; }
QString TrackManager::midiListen() const { return m_midiListen; }
QString TrackManager::midiLast() const { return m_midiLast; }
bool TrackManager::midiCanUndo() const { return m_midiCanUndo; }

QVariantList TrackManager::midiMappings() const
{
    QVariantList list;
    // R491_M_NAMES: every row's name from ONE list - midiName() per row walked the whole show
    // (midiTargets -> groups(), ~3 ms) once per row, and the page reads this on every MIDI message
    QHash<QString, QString> names;
    const QVariantList targets = midiTargets();
    for (const QVariant &v : targets)
        names.insert(v.toMap().value(QStringLiteral("t")).toString(), v.toMap().value(QStringLiteral("name")).toString());
    for (const MidiMap &m : m_midiMaps)
    {
        QVariantMap row;
        row.insert(QStringLiteral("t"), m.target);
        row.insert(QStringLiteral("n"), names.value(m.target, m.target.section(QLatin1Char(':'), -1).toUpper()));
        row.insert(QStringLiteral("f"), r623Own(m.universe) ? r623MapSource(m)   // TRACK_APP_OWNMIDI_R623
                                                             : midiSource(m.universe, m.channel, false));
        // TRACK_APP_MIDIMAP_R611: where it sits on the controller drawing (SETUP > MIDI > MAP) - CC n / note n, -1 none
        {
            const quint32 c = m.channel & 0x0FFF;
            row.insert(QStringLiteral("cc"), c <= 127 ? int(c) : -1);
            row.insert(QStringLiteral("note"), (c >= 128 && c <= 255) ? int(c - 128) : -1);
        }
        row.insert(QStringLiteral("tag"), midiSource(m.universe, m.channel, true));
        row.insert(QStringLiteral("k"), m.kind == MidiFader ? QStringLiteral("FADER")
                                       : m.kind == MidiHold ? QStringLiteral("HOLD") : QStringLiteral("BUTTON"));
        row.insert(QStringLiteral("fader"), m.kind == MidiFader);
        row.insert(QStringLiteral("taken"), m.taken);
        // TRACK_APP_MIDIMARK_R705: "here" - its controller is connected; "at" - where that stands, known only once it
        // was heard since it came; "held" - the fader has the control now (not: had it when it last moved)
        const bool here = r705MapHere(m);
        row.insert(QStringLiteral("here"), here);
        const int at = m.lastRaw >= 0 && here && m.heard ? qRound(m.lastRaw * 100.0 / 255.0) : -1;
        row.insert(QStringLiteral("at"), at);
        row.insert(QStringLiteral("held"), m.kind == MidiFader && m.taken && qAbs(midiCurrent(m.target) - m.lastSet) <= 0.011);
        QString state;
        bool warn = false;
        if (m.kind == MidiFader)
        {
            const int screen = qRound(qMax(0.0, midiCurrent(m.target)) * 100.0);
            if (m.taken)
                state = QStringLiteral("Taken over - %1 %").arg(screen);
            else if (at < 0)
                state = QStringLiteral("Not heard yet - it takes over when it passes %1 %").arg(screen);
            else
            {
                state = QStringLiteral("Not taken over - controller at %1 %, screen at %2 %: move it %3 past %2 %")
                        .arg(at).arg(screen).arg(at < screen ? QStringLiteral("up") : QStringLiteral("down"));
                warn = true;
            }
            if (m.target == QLatin1String("haze") && m_engine != nullptr)
                state += QStringLiteral(". Above %1 % it is a burst: back to %1 after 3 s without a move")
                         .arg(m_engine->hazeLimit());
        }
        else if (m.kind == MidiHold)
            state = m.target == QLatin1String("blackout") ? QStringLiteral("Dark while the pad is down")
                  : m.target == QLatin1String("stutter") || m.target == QLatin1String("pump") ? QStringLiteral("Held while the pad is down - a quick press latches it")
                  : QStringLiteral("Held while the pad is down");
        else
            state = QStringLiteral("Press = tap");
        if (m.warn.isEmpty() == false)
        {
            state = QStringLiteral("Also on a Virtual Console widget (\"") + m.warn + QStringLiteral("\") - both will react");
            warn = true;
        }
        row.insert(QStringLiteral("s"), state);
        row.insert(QStringLiteral("w"), warn);
        list.append(row);
    }
    return list;
}

void TrackManager::midiTouch()
{
    m_midiDirty = true;
    if (m_midiTimer.isActive() == false)
        m_midiTimer.start();
}

void TrackManager::midiTick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // R486_MI_BURST_END: still for 3 s over the limit - back to his haze limit, and the
    // fader lets go (it comes down to the limit to push again)
    if (m_midiHazeMoveMs > 0 && now - m_midiHazeMoveMs >= TRACK_MIDI_BURST_MS)
    {
        m_midiHazeMoveMs = 0;
        for (MidiMap &m : m_midiMaps)
        {
            // R487_B1_BURST_LEARN: also when LEARN let it go - the haze can still be the burst's
            if (m.target != QLatin1String("haze"))
                continue;
            m.taken = false;
            m.anchorRaw = m.lastRaw;
            // only if the haze is still ours (the desk, AUTO or SHOW OFF may have it)
            if (m_engine != nullptr && qAbs(m_engine->haze() - m.lastSet) <= 0.011
                && m_engine->haze() > m_engine->hazeRest() + 0.001)
            {
                // R491_M_BURST_NOT_HAND: the timer puts it back, not his hand - a HAZE AUTO (or ALL AUTO)
                // he tapped during the 3 s stays on (the burst's own moves already ended the old one)
                m_engine->atmosNext(QStringLiteral("limit"));
                m_engine->setHaze(m_engine->hazeRest());
                m_engine->noteMidi(QStringLiteral("haze-burst-end"));
            }
        }
        m_midiDirty = true;
    }
    if (m_midiLearn && now - m_midiLearnMs > TRACK_MIDI_LEARN_IDLE_MS)
        midiLearnStop();
    if (m_midiDirty)
    {
        m_midiDirty = false;
        emit midiChanged();
    }
    if (m_midiHazeMoveMs == 0 && m_midiLearn == false)
        m_midiTimer.stop();
}

// R486_MI_END
// R459_RM_CPP
/* =====================================================================
 *  TRACK REMOTE (runde 459) - inserted into trackmanager.cpp by
 *  feature_trackview_engine.py from track_runtime/remote.inc.cpp.
 *
 *  Tobias, 2026-10-15 (mockups A-D approved): "en man faktisk kan trykke paa
 *  ... jeg gerne vil kunne styre det fra min telefon naar jeg gaar rundt i
 *  lokalet" / "Der skal ingen sikkerhed bygges paa ... QLC koerer paa et
 *  lukket netvaerk". The phone page (track_remote.html, served by QLC's own
 *  web server on the layout branch) sends one line per tap over its web
 *  socket: "TRACK|<command>|<args>". This is the one door those lines come
 *  through. Every command calls exactly what the desk's own button calls,
 *  so every rule of the engine (the lasers, ENERGY's lines, haze by hand)
 *  holds for the phone as it does for the desk. The last touch wins.
 *
 *  "state" answers with the page's state as JSON; the phone asks four times
 *  a second, and that is also its heartbeat: "state|blackout,flash" names
 *  what a finger still holds on that phone (BLACKOUT, STUTTER, FLASH WHITE).
 *  What is not named for 1.2 s lets go by itself (the Wi-Fi dropped, the
 *  screen locked) - per button, so a second phone does not keep it on
 *  (R463_RM_HELD). A latched one (slid off, as on the desk) stays.
 * ===================================================================== */

#define TRACK_REMOTE_GONE_MS 1200
#define TRACK_REMOTE_FREEZE_MS 600       // TRACK_APP_FREEZE_R727: a whole room stands still for that finger: sooner

// R463_RM_ARGS: a number, or nothing - a word where a number belongs is refused,
// not read as 100 (MASTER, a trim) or 0
static bool remoteArg(const QStringList &a, int i, int *v)
{
    bool ok = false;
    const int n = a.value(i).toInt(&ok);
    if (ok)
        *v = n;
    return ok;
}

static bool remoteHeldOn(TrackEngine *e, const QString &what)
{
    if (what == QLatin1String("blackout"))
        return e->blackout();
    if (what == QLatin1String("stutter"))
        return e->stutter();
    if (what == QLatin1String("haze"))
        return e->haze() > e->hazeRest() + 0.001;   // R484_HZ_PHONE_ON: held = over its rest
    if (what == QLatin1String("flashc"))
        return e->flashColourHeld();                // TRACK_APP_BUGROUND_R612 (was flashingColour, R610)
    if (what == QLatin1String("freeze"))
        return e->freezing();                       // TRACK_APP_FREEZE_R727
    return e->flashing();
}

void TrackManager::remoteWatch()
{
    // R459_REMOTE: a held button on a phone that went quiet lets go -
    // R463_RM_HELD: per button, from the phone that holds it
    if (m_remoteHeld.isEmpty() || m_engine == nullptr)
    {
        m_remoteHeld.clear();
        m_remoteHeldMs.clear();
        m_remoteTimer.stop();
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QStringList held = m_remoteHeld.values();
    for (const QString &what : held)
    {
        // the desk (or another phone) has let it go already: forgotten, not let go
        // again over a later hand
        if (remoteHeldOn(m_engine, what) == false)
        {
            m_remoteHeld.remove(what);
            m_remoteHeldMs.remove(what);
            continue;
        }
        if (now - m_remoteHeldMs.value(what, 0) < (what == QLatin1String("freeze") ? TRACK_REMOTE_FREEZE_MS : TRACK_REMOTE_GONE_MS))
            continue;
        if (what == QLatin1String("blackout"))
            m_engine->setBlackout(false);
        else if (what == QLatin1String("stutter"))
            m_engine->setStutter(false);
        else if (what == QLatin1String("haze"))
        {
            // R513_OLD_PHONE_HAZE (Tobias 10-28: a dropped phone only ends the burst, never HAZE AUTO): the
            // phone going quiet is no hand - "limit", as R491's MIDI burst end: back to the limit (AUTO steps on
            // from there) and a HAZE AUTO armed during the hold stays on. As a hand it switched AUTO off
            m_engine->atmosNext(QStringLiteral("limit"));
            m_engine->setHaze(m_engine->hazeRest());   // R484_HZ_PHONE_GONE: back to its rest - never off
        }
        else if (what == QLatin1String("flashc"))
            m_engine->setFlashColour(false);        // TRACK_APP_FLASHCOLOUR_R610
        else if (what == QLatin1String("freeze"))
            m_engine->freezeHand(2, false);         // TRACK_APP_FREEZE_R727
        else
            m_engine->setFlash(false);
        qDebug() << "[TRACK remote] the phone went quiet - let go of" << what;
        m_remoteHeld.remove(what);
        m_remoteHeldMs.remove(what);
    }
    if (m_remoteHeld.isEmpty())
        m_remoteTimer.stop();
}

void TrackManager::remoteHeld(const QString &what, bool on, const QStringList &a)
{
    // "<what>|1|held" while a finger is on it, "<what>|1|latched" slid off, "<what>|0"
    if (on && a.value(2) == QStringLiteral("held"))
    {
        m_remoteHeld.insert(what);
        m_remoteHeldMs.insert(what, QDateTime::currentMSecsSinceEpoch());   // R463_RM_HELD
        if (m_remoteTimerOn == false)
        {
            connect(&m_remoteTimer, &QTimer::timeout, this, &TrackManager::remoteWatch);
            m_remoteTimer.setInterval(300);
            m_remoteTimerOn = true;
        }
        if (what == QLatin1String("freeze"))
            m_remoteTimer.setInterval(100);         // TRACK_APP_FREEZE_R727
        if (m_remoteTimer.isActive() == false)
            m_remoteTimer.start();
    }
    else
    {
        m_remoteHeld.remove(what);
        m_remoteHeldMs.remove(what);
    }
}

QString TrackManager::remoteState()
{
    QJsonObject o;
    o.insert(QStringLiteral("show"), m_autoRun);
    o.insert(QStringLiteral("title"), title());
    o.insert(QStringLiteral("state"), currentState());
    o.insert(QStringLiteral("override"), overrideState());
    o.insert(QStringLiteral("beat"), currentBeat());
    o.insert(QStringLiteral("beats"), beatCount());
    o.insert(QStringLiteral("downbeat"), m_downbeat);   // TRACK_APP_FIX_R590 (#14): the phone's dots, as the desk's
    o.insert(QStringLiteral("playing"), playing());
    o.insert(QStringLiteral("bpm"), engineBpm());
    o.insert(QStringLiteral("tempo"), tempoSource());
    o.insert(QStringLiteral("connected"), connected());
    o.insert(QStringLiteral("test"), m_testTrack);
    o.insert(QStringLiteral("energy"), energyTrim());
    QJsonArray mk;
    const QVariantList markerList = markers();
    for (const QVariant &v : markerList)
    {
        const QVariantMap m = v.toMap();
        QJsonObject j;
        j.insert(QStringLiteral("b"), m.value(QStringLiteral("beat")).toInt());
        j.insert(QStringLiteral("t"), m.value(QStringLiteral("type")).toString());
        mk.append(j);
    }
    o.insert(QStringLiteral("markers"), mk);
    // R474_UPDATE: a newer rig build, and whether update-qlc.cmd can run
    {
        QJsonObject upd;
        if (QObject *ta = trackAppObject())          // TRACK_APP_PHONE_R549
        {
            upd.insert(QStringLiteral("app"), QStringLiteral("TRACK"));
            upd.insert(QStringLiteral("latest"), ta->property("updateLatest").toString());
            upd.insert(QStringLiteral("what"), ta->property("updateWhat").toString());   // TRACK_APP_SHOW_R558
            upd.insert(QStringLiteral("installed"), ta->property("build").toString());
            upd.insert(QStringLiteral("avail"), ta->property("updateAvailable").toBool());
            upd.insert(QStringLiteral("found"), true);
            upd.insert(QStringLiteral("st"), ta->property("updateStep").toInt());
        }
        else
        {
        upd.insert(QStringLiteral("latest"), m_updateLatest);
        upd.insert(QStringLiteral("installed"), m_updateInstalled);
        upd.insert(QStringLiteral("avail"), updateAvailable());
        upd.insert(QStringLiteral("found"), m_updateScript.isEmpty() == false);
        upd.insert(QStringLiteral("st"), m_updateStep);
        }
        o.insert(QStringLiteral("upd"), upd);
    }
    // TRACK_APP_UI_R560: the deck the lights follow, the room, the dark colours (TRACK app only)
    if (QObject *ta = trackAppObject())
    {
        o.insert(QStringLiteral("cacheV"), m_cacheSerial);   // TRACK_APP_CACHE_PHONE_R572: the CACHE tab, and when to fetch
        QJsonObject dk;
        dk.insert(QStringLiteral("m"), ta->property("deckMaster").toInt());
        dk.insert(QStringLiteral("f"), ta->property("deckFollowed").toInt());
        dk.insert(QStringLiteral("text"), ta->property("deckText").toString());
        dk.insert(QStringLiteral("warn"), ta->property("deckWarn").toString());
        o.insert(QStringLiteral("decks"), dk);
        // TRACK_APP_UI_R561: the next track's deck and whether the lights have it; the animation lasers by hand
        QJsonObject nt;
        nt.insert(QStringLiteral("d"), ta->property("nextDeck").toInt());
        nt.insert(QStringLiteral("s"), ta->property("nextState").toString());
        nt.insert(QStringLiteral("t"), ta->property("nextTrack").toString());
        o.insert(QStringLiteral("nexttrack"), nt);
        if (m_engine != nullptr)
        {
            QJsonObject ani;
            ani.insert(QStringLiteral("hand"), m_engine->aniHand());
            ani.insert(QStringLiteral("on"), m_engine->aniOn());
            ani.insert(QStringLiteral("prog"), m_engine->aniProgram());
            ani.insert(QStringLiteral("picked"), m_engine->aniPicked());
            ani.insert(QStringLiteral("queued"), m_engine->aniQueued());
            QJsonArray menu;
            foreach (const QVariant &v, m_engine->aniMenu())
            {
                const QVariantMap m = v.toMap();
                QJsonArray item;
                item.append(m.value(QStringLiteral("name")).toString());
                item.append(m.value(QStringLiteral("lab")).toBool() ? 1 : 0);
                menu.append(item);
            }
            ani.insert(QStringLiteral("menu"), menu);
            ani.insert(QStringLiteral("sec"), m_engine->aniSection());
            ani.insert(QStringLiteral("i"), m_engine->aniIndex());
            ani.insert(QStringLiteral("n"), m_engine->aniCount());
            ani.insert(QStringLiteral("may"), m_engine->aniHandOn());        // TRACK_APP_LASERSWITCH_R712: one of its switches is on
            o.insert(QStringLiteral("ani"), ani);
        }
        if (m_engine != nullptr)
        {
            // TRACK_APP_ROOMLIGHT_R710: there is a room to show; the phone asks for it itself ("room|map", remoteCommand)
            o.insert(QStringLiteral("room"), QCoreApplication::instance()->property("trackRoomCtl").value<QObject *>() != nullptr);
            o.insert(QStringLiteral("cdark"), QJsonArray::fromStringList(m_engine->coloursDark()));
            // TRACK_APP_CONTROL_PHONE_R713: there is a CONTROL tab, and what of it runs (gold on the tab)
            QJsonObject control;
            control.insert(QStringLiteral("run"), m_engine->controlRunning());
            control.insert(QStringLiteral("wait"), m_engine->controlWaiting());
            o.insert(QStringLiteral("control"), control);
        }
    }
    if (m_engine != nullptr)
    {
        TrackEngine *e = m_engine;           // (groups() and palette() are not const)
        o.insert(QStringLiteral("roomAuto"), e->roomAuto());
        o.insert(QStringLiteral("calm"), e->calmBarsLeft());
        o.insert(QStringLiteral("hold"), e->hold());
        o.insert(QStringLiteral("freeze"), e->freezing());               // TRACK_APP_FREEZE_R727
        o.insert(QStringLiteral("freezeOk"), e->freezeReady());
        o.insert(QStringLiteral("blackout"), e->blackout());
        o.insert(QStringLiteral("stutter"), e->stutter());
        o.insert(QStringLiteral("stutterRate"), e->stutterRate());
        o.insert(QStringLiteral("hitKind"), e->hitKind());
        o.insert(QStringLiteral("hitLast"), e->hitLast());
        o.insert(QStringLiteral("flash"), e->flashing() && e->flashingColour() == false);
        o.insert(QStringLiteral("flashc"), e->flashingColour());         // TRACK_APP_FLASHCOLOUR_R610
        o.insert(QStringLiteral("flashHue"), e->flashHue());
        o.insert(QStringLiteral("colour"), e->currentColour());
        o.insert(QStringLiteral("overrides"), QJsonArray::fromStringList(e->colourOverrides()));
        o.insert(QStringLiteral("colourMode"), e->colourMode());
        o.insert(QStringLiteral("palette"), QJsonArray::fromVariantList(e->palette()));
        o.insert(QStringLiteral("position"), e->positionMode());
        o.insert(QStringLiteral("speed"), e->speed());
        o.insert(QStringLiteral("master"), e->master());
        o.insert(QStringLiteral("haze"), e->haze());
        o.insert(QStringLiteral("fan"), e->fan());
        o.insert(QStringLiteral("hazeNag"), e->hazeNag());          // R467_HAZE_NAG
        o.insert(QStringLiteral("hazeLimit"), e->hazeLimit());
        o.insert(QStringLiteral("hazeAuto"), e->hazeAuto());        // R484_HZ_PHONE_STATE
        if (QObject *ta = trackAppObject())       // TRACK_APP_PHONE_R556: the bars by hand, the desk's warning
        {
            QJsonObject bars;
            bars.insert(QStringLiteral("aim"), e->barsAim());
            bars.insert(QStringLiteral("on"), e->barsOn());
            bars.insert(QStringLiteral("chase"), e->barsChase());
            o.insert(QStringLiteral("bars"), bars);
            QString warn;
            if (m_autoRun)
            {
                if (connected() == false)
                    warn = QStringLiteral("CDJ READER DOWN");
                else if (ta->property("cdjCount").toInt() <= 0)   // TRACK_APP_NOCDJS_R577 (was TRACK_APP_BLTFEEDS_R575)
                    warn = QStringLiteral("NO CDJs");
                else if (m_linkStale)
                    warn = QStringLiteral("CDJ LINK LOST");
            }
            o.insert(QStringLiteral("warn"), warn);
        }
        // R468_RATE: the groups on stage - what a held GOOD / BAD can point at
        QJsonArray stage;
        for (const QVariant &row : e->onStage())
            stage.append(row.toMap().value(QStringLiteral("group")).toString());
        o.insert(QStringLiteral("stage"), stage);
        // R469_PHONE_RIG: the lamps - on stage now, the next section's groups, the pads
        o.insert(QStringLiteral("cast"), QJsonArray::fromStringList(e->cast()));
        // (the drop's getters are the engine's own: read as the page reads them)
        o.insert(QStringLiteral("dropMode"), e->property("dropMode").toInt());
        o.insert(QStringLiteral("dropSet"), QJsonArray::fromStringList(e->property("dropSet").toStringList()));
        o.insert(QStringLiteral("plan"), e->property("planSection").toString());
        o.insert(QStringLiteral("planBy"), e->property("planBy").toString());   // TRACK_APP_PICKBACK_R705: his or the engine's
        o.insert(QStringLiteral("gflash"), QJsonArray::fromStringList(e->flashGroups()));
        // the groups' list is a walk over the show's functions - every 2 s is plenty
        // (a toggle or a trim from the phone refreshes it at once, below)
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (m_remoteGroups.isEmpty() || now - m_remoteGroupsMs > 2000)
        {
            m_remoteGroups = QJsonArray();
            const QVariantList groupList = e->groups();
            for (const QVariant &v : groupList)
            {
                const QVariantMap g = v.toMap();
                QJsonObject j;
                for (const char *k : { "key", "enabled", "base", "switchOnly", "strobes", "lasers", "ani" })
                    j.insert(QLatin1String(k), QJsonValue::fromVariant(g.value(QLatin1String(k))));
                m_remoteGroups.append(j);
            }
            m_remoteGroupsMs = now;
        }
        // R463_RM_GROUPS: on/off fresh every time - a desk tap held back for 2 s
        // made the phone's next tap do nothing
        for (int i = 0; i < m_remoteGroups.count(); i++)
        {
            QJsonObject j = m_remoteGroups.at(i).toObject();
            const bool en = e->groupEnabled(j.value(QStringLiteral("key")).toString());
            if (j.value(QStringLiteral("enabled")).toBool() != en)
            {
                j.insert(QStringLiteral("enabled"), en);
                m_remoteGroups.replace(i, j);
            }
        }
        o.insert(QStringLiteral("groups"), m_remoteGroups);
        QJsonObject laser;                       // TRACK_APP_LASERSWITCH_R712: the animation laser's two switches
        laser.insert(QStringLiteral("engine"), e->aniEngineOn());
        laser.insert(QStringLiteral("control"), e->aniControlOn());
        o.insert(QStringLiteral("laser"), laser);
        o.insert(QStringLiteral("trims"), QJsonObject::fromVariantMap(e->trims()));
        QJsonObject last;
        last.insert(QStringLiteral("stage"), e->lastTrack());
        last.insert(QStringLiteral("shown"), e->lastTrackShown());
        last.insert(QStringLiteral("left"), e->lastTrackLeft());
        last.insert(QStringLiteral("closeMin"), e->lastTrackCloseMin());
        last.insert(QStringLiteral("closeAt"), e->lastTrackCloseAt());
        o.insert(QStringLiteral("last"), last);
        // TRACK_APP_CLOSEWARN_R703: the desk's closing warning, while it is up - the show went off with only the desk told
        if (e->hazeCloseWarn())
        {
            QJsonObject closing;
            closing.insert(QStringLiteral("left"), e->hazeCloseLeftMin());
            closing.insert(QStringLiteral("from"), e->hazeCloseFrom());
            o.insert(QStringLiteral("hazeClose"), closing);
        }
        o.insert(QStringLiteral("glitch"), e->glitch());   // TRACK_APP_GLITCHMOB_R615: the phone's hidden toggle state
    }
    return QStringLiteral("TRACKSTATE|") + QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

// TRACK_APP_CACHE_PHONE_R572: the cache list for one phone - newest first, as the reader sends it
QString TrackManager::remoteCacheLine() const
{
    QJsonArray rows;
    for (const QVariant &v : m_cacheList)
    {
        const QVariantMap r = v.toMap();
        QJsonObject j;
        j.insert(QStringLiteral("t"), r.value(QStringLiteral("title")).toString());
        j.insert(QStringLiteral("f"), r.value(QStringLiteral("flags")).toInt());
        j.insert(QStringLiteral("m"), r.value(QStringLiteral("manual")).toBool());
        j.insert(QStringLiteral("at"), double(r.value(QStringLiteral("playedAt")).toLongLong()));   // epoch ms: a double holds it
        rows.append(j);
    }
    QJsonObject o;
    o.insert(QStringLiteral("v"), m_cacheSerial);
    o.insert(QStringLiteral("ok"), connected());
    o.insert(QStringLiteral("tracks"), rows);
    return QStringLiteral("TRACKCACHE|") + QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString TrackManager::remoteCommand(const QString &line)
{
    m_remoteSeenMs = QDateTime::currentMSecsSinceEpoch();
    const QStringList a = line.split(QLatin1Char('|'));
    const QString cmd = a.value(0);
    if (cmd == QStringLiteral("state") || cmd.isEmpty())
    {
        // R463_RM_HELD: what a finger still holds on this phone stays held
        const QStringList still = a.value(1).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &what : still)
        {
            if (m_remoteHeld.contains(what))
                m_remoteHeldMs.insert(what, m_remoteSeenMs);
        }
        return remoteState();
    }
    // TRACK_APP_CONTROL_PHONE_R713: CONTROL on the phone has a door of its own (trackphone.h): each line has its age, what a finger
    // holds is said ten times a second, and the answer is some 60 bytes and not the whole state
    if (cmd == QLatin1String("c") && m_engine != nullptr && trackAppObject() != nullptr)
    {
        if (m_phone == nullptr)
            m_phone = new TrackPhone(m_engine, this);
        return m_phone->line(line);
    }
    // TRACK_APP_ROOMLIGHT_R710: ROOM on the phone. "room|map" the places, "room|<number>" the light since that frame, some 200
    // bytes, up to 30 a second - only while a phone shows ROOM (it asks for each). The room was in the state before, places,
    // walls and all, four times a second to every phone whatever it showed
    if (cmd == QLatin1String("room"))
    {
        QString reply;
        QObject *room = QCoreApplication::instance() != nullptr
                      ? QCoreApplication::instance()->property("trackRoomCtl").value<QObject *>() : nullptr;
        if (room != nullptr)
            QMetaObject::invokeMethod(room, "remoteLine", Qt::DirectConnection, Q_RETURN_ARG(QString, reply), Q_ARG(QString, a.value(1)));
        return reply;
    }
    // TRACK_APP_CACHE_PHONE_R572 (Tobias 11-08, mockup approved): the desk's CACHE on the phone - the same
    // doors as SETUP's tiles (REFRESH, FORGET, FORGET ALL AUTOMATIC). The list is the reader's: it answers
    // with or without CDJs, as long as TRACK's CDJ reader runs. Not in the 4-a-second state (200+ titles):
    // the state carries cacheV, and the phone fetches with cacheGet when it moves. TRACK app only.
    if (cmd.startsWith(QLatin1String("cache")) && trackAppObject() != nullptr)
    {
        if (cmd == QLatin1String("cacheGet"))
            return remoteCacheLine();
        if (cmd == QLatin1String("cache"))
            requestCache();
        else if (cmd == QLatin1String("cacheForget"))
        {
            const QString t = line.section(QLatin1Char('|'), 1);     // the whole rest: a title may hold a |
            if (t.isEmpty())
                return QStringLiteral("TRACKERR|no title");
            forgetTrack(t);
        }
        else if (cmd == QLatin1String("cacheForgetAuto"))
            forgetAutomatic();
        else
            return QStringLiteral("TRACKERR|unknown command ") + cmd;
        if (m_engine != nullptr && cmd != QLatin1String("cache"))
            m_engine->noteRemote(cmd, line.section(QLatin1Char('|'), 1, 1));   // as R482: a trace in the log
        return remoteState();
    }
    TrackEngine *e = m_engine;
    if (e == nullptr)
        return QString();
    const QString bad = QStringLiteral("TRACKERR|not a number: ") + line;   // R463_RM_ARGS
    int n = 0;

    // ---- the top: the show switch (the page asks SURE? before OFF), LAST TRACK
    if (cmd == QStringLiteral("show"))
        setAutoRun(a.value(1) == QStringLiteral("1"));
    else if (cmd == QStringLiteral("last"))
    {
        // R464_RM_LAST: the phone says what it wants - last|1 arm, last|0 undo. The desk
        // may have done it between the phone's two taps; a bare "last" toggles (an old page)
        const QString want = a.value(1);
        if ((want == QLatin1String("1") && e->lastTrack() > 0) || (want == QLatin1String("0") && e->lastTrack() == 0))
            return remoteState();
        e->toggleLastTrack();
    }
    // ---- LIVE
    else if (cmd == QStringLiteral("energy"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        if (e->roomAuto())
            e->setRoomAuto(false);           // a hand on ENERGY, as the desk's slider
        setEnergyTrim(qBound(0, n, 100));
    }
    else if (cmd == QStringLiteral("energyAuto"))
        e->setRoomAuto(true);
    else if (cmd == QStringLiteral("calm"))
        e->calm(e->calmBarsLeft() > 0 ? 0 : 16);
    else if (cmd == QStringLiteral("next"))
        e->next();
    else if (cmd == QStringLiteral("hold"))
        e->setHold(!e->hold());
    else if (cmd == QStringLiteral("freeze"))       // TRACK_APP_FREEZE_R727: freeze|1|held, freeze|0
    {
        const bool on = a.value(1) == QStringLiteral("1");
        e->freezeHand(2, on);
        remoteHeld(QStringLiteral("freeze"), on, a);
    }
    else if (cmd == QStringLiteral("blackout"))
    {
        const bool on = a.value(1) == QStringLiteral("1");
        e->setBlackout(on);
        remoteHeld(QStringLiteral("blackout"), on, a);
        e->r712BoHold(3, on && a.value(2) == QStringLiteral("held"));               // TRACK_APP_CONTROL_R712
    }
    else if (cmd == QStringLiteral("stutter"))
    {
        const bool on = a.value(1) == QStringLiteral("1");
        e->setStutter(on);
        remoteHeld(QStringLiteral("stutter"), on, a);
    }
    else if (cmd == QStringLiteral("stutterRate"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        e->setStutterRate(n);
    }
    else if (cmd == QStringLiteral("hit"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        e->setHitKind(qBound(0, n, 4));
    }
    else if (cmd == QStringLiteral("flash"))
    {
        const bool on = a.value(1) == QStringLiteral("1");
        e->setFlash(on);
        remoteHeld(QStringLiteral("flash"), on, a);
    }
    else if (cmd == QStringLiteral("flashc"))   // TRACK_APP_FLASHCOLOUR_R610
    {
        const bool on = a.value(1) == QStringLiteral("1");
        e->setFlashColour(on);
        remoteHeld(QStringLiteral("flashc"), on, a);
    }
    else if (cmd == QStringLiteral("glitch"))   // TRACK_APP_GLITCHMOB_R615: his hidden joke mode, from the phone too
        e->setGlitch(a.value(1) == QStringLiteral("1"));
    // ---- LOOK
    else if (cmd == QStringLiteral("section"))
        setOverrideState(a.value(1) == overrideState() ? QString() : a.value(1));
    else if (cmd == QStringLiteral("colourAuto"))
        e->setColourOverride(QString());
    else if (cmd == QStringLiteral("colour"))
        e->toggleColourOverride(a.value(1));
    else if (cmd == QStringLiteral("colourMode"))
    {
        const int m = remoteArg(a, 1, &n) ? n : 0;
        if (m == 1 || m == 2)
            e->setColourMode(e->colourMode() == m ? 0 : m);
    }
    else if (cmd == QStringLiteral("position"))
        e->setPositionMode(a.value(1) == e->positionMode() ? QString() : a.value(1));
    else if (cmd == QStringLiteral("barsAuto") && trackAppObject() != nullptr)   // TRACK_APP_PHONE_R556
        e->barsAuto();
    else if (cmd == QStringLiteral("aniAuto") && trackAppObject() != nullptr)    // TRACK_APP_UI_R561
        e->aniAuto();
    else if (cmd == QStringLiteral("ani") && trackAppObject() != nullptr)
    {
        const QString k = a.value(1);
        if (k == QStringLiteral("on"))
            e->setAniOn(!e->aniOn());
        else if (k == QStringLiteral("prev"))
            e->aniStep(-1);
        else if (k == QStringLiteral("next"))
            e->aniStep(1);
        else if (k == QStringLiteral("engine"))
            e->aniPick(-1);
        else if (k == QStringLiteral("pick") && remoteArg(a, 2, &n) && n >= 0)
            e->aniPick(n);
        else
            return bad;
    }
    else if (cmd == QStringLiteral("bars") && trackAppObject() != nullptr)
    {
        const QString k = a.value(1);
        if (k == QStringLiteral("on"))
            e->setBarsOn(!e->barsOn());
        else if (k == QStringLiteral("chase"))
            e->setBarsChase(!e->barsChase());
        else if (k == QStringLiteral("home") || k == QStringLiteral("under") || k == QStringLiteral("down"))
            e->setBarsAim(e->barsAim() == k ? QString() : k);
        else
            return bad;
    }
    else if (cmd == QStringLiteral("speed"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        e->setSpeed(qBound(trackAppObject() != nullptr ? -2 : -1, n, 1));     // TRACK_APP_SPEED_R563: -2 = 1/4 (TRACK_APP_FIX_R570: the TRACK app's)
    }
    // ---- RIG
    else if (cmd == QStringLiteral("master"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        e->setMaster(qBound(0, n, 100) / 100.0);
    }
    else if (cmd == QStringLiteral("trim"))
    {
        // R463_RM_ARGS: a group that is one (an unknown key was saved for the night),
        // and the ends as on the desk's fader
        if (e->trims().contains(a.value(1)) == false)
            return QStringLiteral("TRACKERR|no group ") + a.value(1);
        if (remoteArg(a, 2, &n) == false)
            return bad;
        int v = qBound(0, n, 100);
        if (v > 97)
            v = 100;
        else if (v < 3)
            v = 0;
        e->setGroupTrim(a.value(1), v / 100.0);
    }
    else if (cmd == QStringLiteral("group"))
    {
        if (e->trims().contains(a.value(1)) == false)
            return QStringLiteral("TRACKERR|no group ") + a.value(1);
        e->setGroupEnabled(a.value(1), a.value(2) == QStringLiteral("1"));
        m_remoteGroupsMs = 0;                // the list again at once
    }
    else if (cmd == QStringLiteral("laser"))     // TRACK_APP_LASERSWITCH_R712: laser|engine|1, laser|control|0 - what it shall be, not a toggle
    {
        const bool on = a.value(2) == QStringLiteral("1");
        if (a.value(1) == QStringLiteral("engine"))
            e->setAniEngine(on);
        else if (a.value(1) == QStringLiteral("control"))
            e->setAniControl(on);
        else
            return bad;
        m_remoteGroupsMs = 0;
    }
    else if (cmd == QStringLiteral("haze"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        int v = qBound(0, n, 100);
        if (v < 3)
            v = 0;                           // as the desk's fader: the bottom is off
        e->setHaze(v / 100.0);
        // R484_HZ_PHONE_HOLD (Tobias 10-20: "midlertidigt kan holde den paa en hvilken som helst vaerdi
        // over 70% men at den automatisk ryger tilbage til 70"): over 70 % it is a held
        // finger - the phone names "haze" in its heartbeat while it holds; silent for 1.2 s
        // (TRACK_REMOTE_GONE_MS, as the held buttons) and the haze goes back to 70 by itself
        remoteHeld(QStringLiteral("haze"), v > e->hazeLimit(),
                   QStringList() << cmd << a.value(1) << QStringLiteral("held"));
    }
    // ---- R469_PHONE_RIG: the group's flash pad (held: again every second)
    else if (cmd == QStringLiteral("gflash"))
    {
        if (e->trims().contains(a.value(1)) == false)
            return QStringLiteral("TRACKERR|no group ") + a.value(1);
        e->flashGroup(a.value(1), a.value(2) == QStringLiteral("1"));
    }
    // ---- R468_RATE: GOOD / BAD, as the desk's thumbs - the finger landing is the moment
    else if (cmd == QStringLiteral("ratemark"))
        e->markVerdictPoint();
    else if (cmd == QStringLiteral("rate"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        if (n == 0)
            return bad;                  // R472_PHONE_RATE: GOOD is 1, BAD -1 - nothing else
        const int v = n > 0 ? 1 : -1;
        const QString group = a.value(2);
        if (group.isEmpty())
            e->rate(v);
        else
        {
            if (e->trims().contains(group) == false)
                return QStringLiteral("TRACKERR|no group ") + group;
            e->rateGroup(v, group);
        }
    }
    else if (cmd == QStringLiteral("hazeAuto"))
        e->setHazeAuto(true);                // R484_HZ_PHONE_AUTO: as the desk's tile - a hand on HAZE ends it
    else if (cmd == QStringLiteral("hazeContinue"))
        e->hazeCloseContinue();              // TRACK_APP_CLOSEWARN_R703: as the desk's CONTINUE (nothing without the warning)
    else if (cmd == QStringLiteral("hazelater"))
        e->hazeLater();                      // R467_HAZE_NAG: quiet for 30 min - the haze stays by hand
    else if (cmd == QStringLiteral("fan"))
    {
        if (remoteArg(a, 1, &n) == false)
            return bad;
        int v = qBound(0, n, 100);
        if (v < 3)
            v = 0;                           // R463_RM_ARGS: as the desk's fader
        e->setFan(v / 100.0);
    }
    else if (cmd == QStringLiteral("update"))
        startUpdate();                       // R474_UPDATE: SHOW OFF only - it says so (st 3)
    else
        return QStringLiteral("TRACKERR|unknown command ") + cmd;
    // R482_LOG_REMOTE_CALL (night review r478: the phone left no trace in the log): a
    // sig:remote line per command carried out - not "state" (the heartbeat, returned above),
    // not a refused one (returned above), not "ratemark" (the finger landing before "rate")
    if (cmd != QLatin1String("ratemark"))
        e->noteRemote(cmd, QStringList(a.mid(1, 2)).join(QLatin1Char(':')));
    return remoteState();
}


/* =====================================================================
 *  QLC+ UPDATE (runde 474, R474_UPDATE) - in track_runtime/remote.inc.cpp,
 *  the manager's door for the phone.
 *
 *  Tobias, 2026-10-16 (mockups approved): "et lille check i QLC (mobilsiden
 *  OG QLC) der checker om der er en ny version ... viser opdater knappen (med
 *  advarsel om at QLC lukker) ... non-intrusive" / "en lille knap paa
 *  mobilsiden, der kalder update scriptet, saa jeg kan opdatere qlc paa
 *  distancen" - C:\Users\User\Desktop\update-qlc.cmd.
 *
 *  - the check: every 30 min (the first 20 s after the start), Windows' curl.exe in
 *    a process of its own (R517_PROBE_DOC: no other shell since runde 517) reads rig-build.txt of the release rig-latest - the
 *    file update-qlc.cmd itself reads; the build installed is update-qlc's
 *    own state.json (%LOCALAPPDATA%\qlc-rig-update). Nothing waits for it.
 *  - UPDATE: only with SHOW OFF (approved: never the light out mid-track by
 *    accident). update-qlc.cmd runs in a window of its own on the PC
 *    ("start"), so it lives on when it closes QLC+; it installs, puts the
 *    show file in place and starts QLC+ again - and with nothing new it
 *    leaves QLC+ alone.
 *  - updateStep: 0, 1 started, 2 the script is not there (or would not
 *    start), 3 SHOW OFF first
 * ===================================================================== */

// TRACK_APP_PHONE_R549: the TRACK app's own object (main.cpp puts it on the application) - while it
// is active, the update the page, the phone and the chip deal with is TRACK's own
static QObject *trackAppObject()
{
    QObject *o = QCoreApplication::instance()
                 ? qvariant_cast<QObject *>(QCoreApplication::instance()->property("trackAppCtl")) : nullptr;
    return (o != nullptr && o->property("active").toBool()) ? o : nullptr;
}

QString TrackManager::updateLatest() const { return m_updateLatest; }
QString TrackManager::updateInstalled() const { return m_updateInstalled; }
QString TrackManager::updateScript() const { return m_updateScript; }
int TrackManager::updateStep() const { return m_updateStep; }

bool TrackManager::updateAvailable() const
{
    // a build in the release that update-qlc.cmd has not installed (nor rolled back)
    return m_updateLatest.isEmpty() == false && m_updateLatest != m_updateInstalled
        && m_updateRolledBack.contains(m_updateLatest) == false;
}

QString TrackManager::findUpdateScript()
{
    // the Desktop first (where it is on the lys-PC), then where update-qlc.cmd puts its things
    const QString home = qEnvironmentVariable("USERPROFILE", QDir::homePath());
    const QStringList dirs = QStringList()
        << QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)
        << home + QStringLiteral("/Desktop")
        << home + QStringLiteral("/OneDrive/Desktop")
        << home + QStringLiteral("/Downloads/qlc-update");
    for (const QString &d : dirs)
    {
        if (d.isEmpty())
            continue;
        const QString f = QDir(d).filePath(QStringLiteral("update-qlc.cmd"));
        if (QFileInfo::exists(f))
            return QDir::toNativeSeparators(f);
    }
    return QString();
}

void TrackManager::readUpdateInstalled()
{
    // update-qlc.cmd's own record: { exeRev, rolledBack } (PowerShell writes it with a BOM)
    const QString base = qEnvironmentVariable("LOCALAPPDATA");
    if (base.isEmpty())
        return;
    QFile f(QDir(base).filePath(QStringLiteral("qlc-rig-update/state.json")));
    if (f.open(QIODevice::ReadOnly) == false)
        return;
    QByteArray data = f.readAll();
    if (data.startsWith("\xEF\xBB\xBF"))
        data.remove(0, 3);
    const QJsonObject o = QJsonDocument::fromJson(data).object();
    m_updateInstalled = o.value(QStringLiteral("exeRev")).toVariant().toString().trimmed();
    m_updateRolledBack.clear();
    const QJsonValue rb = o.value(QStringLiteral("rolledBack"));
    if (rb.isArray())
        for (const QJsonValue &v : rb.toArray())
            m_updateRolledBack << v.toVariant().toString().trimmed();
    else if (rb.isString())
        m_updateRolledBack << rb.toString().trimmed();   // ConvertTo-Json: one item is not a list
}

void TrackManager::setUpdateStep(int state)
{
    if (state == m_updateStep)
        return;
    m_updateStep = state;
    emit updateChanged();
}

void TrackManager::updateCheck()
{
    if (trackAppObject() != nullptr)
        return;                          // TRACK_APP_PHONE_R549: TRACK checks its own release
    m_updateScript = findUpdateScript();
    readUpdateInstalled();
    emit updateChanged();
    if (m_updateProbe != nullptr)
        return;                          // the last check still runs
#if defined(Q_OS_WIN)
    QProcess *p = new QProcess(this);
    m_updateProbe = p;
    connect(p, &QProcess::finished, this, [this, p](int, QProcess::ExitStatus) {
        const QStringList lines = QString::fromLocal8Bit(p->readAllStandardOutput()).split(QLatin1Char('\n'));
        if (m_updateProbe == p)
            m_updateProbe = nullptr;
        p->deleteLater();
        for (const QString &line : lines)
        {
            // R517_PROBE_REV: curl prints rig-build.txt itself (the build's short hash); the old "REV=" still reads
            QString rev = line.trimmed();
            if (rev.startsWith(QLatin1String("REV=")))
                rev = rev.mid(4).trimmed();
            // R518_PROBE_RE: no named local in the lambda (verify_cxx's capture check)
            if (QRegularExpression(QStringLiteral("^[0-9a-f]{7,40}$")).match(rev).hasMatch() == false)
                continue;
            if (rev == m_updateLatest)
                break;
            m_updateLatest = rev;
            qDebug() << "[TrackManager] update: rig build" << rev << "- installed" << m_updateInstalled;
            emit updateChanged();
            break;
        }
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;                      // finished() follows the others
        if (m_updateProbe == p)
            m_updateProbe = nullptr;
        p->deleteLater();
    });
    // R517_PROBE_NO_POWERSHELL (Tobias 10-31: Windows Defender took qlcplus-qml.exe away five times on
    // 10-29/30 - killed it mid-show, removed the program and its shortcuts, LIGHTCONTROL.lnk in Startup
    // too): QLC+ no longer starts PowerShell. An unsigned program that runs "powershell -ExecutionPolicy
    // Bypass -Command Invoke-RestMethod ..." hidden, 20 s after its start and every 30 min, is what
    // Defender hunts for. Windows' own curl.exe reads the release's rig-build.txt (the file update-qlc.cmd
    // reads) straight from GitHub; no curl.exe (Windows before 10 1803) = no check - UPDATE still works.
    const QString curl = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows")))
                             .filePath(QStringLiteral("System32/curl.exe"));
    if (QFileInfo::exists(curl) == false)
    {
        if (m_updateProbe == p)
            m_updateProbe = nullptr;
        p->deleteLater();
        return;
    }
    // R475_UPDATE_STDIN: no stdin (QProcess always gives a pipe) - kept for curl
    p->setStandardInputFile(QProcess::nullDevice());
    p->start(curl, QStringList() << QStringLiteral("-sSfL") << QStringLiteral("--max-time") << QStringLiteral("45")
             << QStringLiteral("-A") << QStringLiteral("qlc-rig-update")
             << QStringLiteral("https://github.com/F4MES/qlcplus/releases/download/rig-latest/rig-build.txt"));
    // a check that hangs (no network) is stopped after a minute; finished() tidies up
    QTimer::singleShot(60000, p, [p]() { if (p->state() != QProcess::NotRunning) p->kill(); });
#endif
}

void TrackManager::startUpdate()
{
    // TRACK_APP_PHONE_R549: the phone's UPDATE in the TRACK app - TRACK's own (SHOW OFF only, as here)
    if (QObject *ta = trackAppObject())
    {
        QMetaObject::invokeMethod(ta, "startUpdate", Q_ARG(bool, m_autoRun));
        return;
    }
    if (m_autoRun)
    {
        // SHOW OFF first - the update closes QLC+ and the light with it
        setUpdateStep(3);
        QTimer::singleShot(4000, this, [this]() { if (m_updateStep == 3) setUpdateStep(0); });
        return;
    }
    // R475_UPDATE_ONCE: one at a time - a tap while one runs (its window says "busy") starts
    // no second one (it fought the first over the installer, or closed QLC+ again)
    if (m_updateStep == 1 || updateFlag(QStringLiteral("busy"), 15 * 60 * 1000))
    {
        setUpdateStep(1);
        if (m_updatePoll.isActive() == false)
        {
            m_updateStartedMs = QDateTime::currentMSecsSinceEpoch();
            m_updatePoll.start();
        }
        return;
    }
    m_updateScript = findUpdateScript();
    bool ok = false;
#if defined(Q_OS_WIN)
    // a window of its own: it lives on when it closes QLC+ (and shows what it does on the PC);
    // R475_UPDATE_WINDOW: "cmd /c" in it - the window goes when the script is done ("start"
    // ran the .cmd with /K: one more prompt window left on the PC per update)
    if (m_updateScript.isEmpty() == false)
        ok = QProcess::startDetached(QStringLiteral("cmd.exe"), QStringList() << QStringLiteral("/c") << QStringLiteral("start")
                                     << QStringLiteral("QLC+ update") << QStringLiteral("cmd.exe") << QStringLiteral("/c")
                                     << m_updateScript);
#endif
    qDebug() << "[TrackManager] update:" << (ok ? "started" : "not started") << m_updateScript;
    if (m_engine != nullptr)
        m_engine->noteUpdate(ok ? m_updateScript : QString());
    if (ok == false)
    {
        setUpdateStep(2);
        QTimer::singleShot(8000, this, [this]() { if (m_updateStep == 2) setUpdateStep(0); });
        return;
    }
    setUpdateStep(1);
    // nothing new: the script leaves QLC+ running - the button comes back (R475_UPDATE_POLL:
    // when its "busy" goes; 2 min for a script without it)
    m_updateStartedMs = QDateTime::currentMSecsSinceEpoch();
    m_updateSawBusy = false;
    m_updatePoll.start();
}

/* R475_UPDATE_FLAGS: update-qlc.cmd's folder, %LOCALAPPDATA%\qlc-rig-update -
 *  state.json  its record (R474)
 *  busy        it runs (written as it starts, gone when it is done)
 *  closing     it closes QLC+ now (2 s before CloseMainWindow)
 *  show-on     QLC+ writes it with SHOW ON: the script leaves QLC+ running (and says so)
 * update-qlc.cmd from 10-16 (runde 475) on; an older one on the Desktop does none of it */
QString TrackManager::updateDir()
{
    const QString base = qEnvironmentVariable("LOCALAPPDATA");
    return base.isEmpty() ? QString() : QDir(base).filePath(QStringLiteral("qlc-rig-update"));
}

bool TrackManager::updateFlag(const QString &name, qint64 freshMs)
{
    const QString dir = updateDir();
    if (dir.isEmpty())
        return false;
    const QFileInfo fi(QDir(dir).filePath(name));
    return fi.exists() && fi.lastModified().msecsTo(QDateTime::currentDateTime()) < freshMs;
}

void TrackManager::updateShowFlag()
{
    // R475_SHOWFLAG: a tap was checked for SHOW OFF, the script closes QLC+ a minute or
    // more later (the download) - SHOW ON meanwhile is in this file, and it stops there
    const QString dir = updateDir();
    if (dir.isEmpty())
        return;
    const QString path = QDir(dir).filePath(QStringLiteral("show-on"));
    if (m_autoRun)
    {
        QDir().mkpath(dir);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write("on");
    }
    else if (QFileInfo::exists(path))
        QFile::remove(path);
}

void TrackManager::updatePoll()
{
    // every second while UPDATE runs
    if (m_updateStep != 1)
    {
        m_updatePoll.stop();
        return;
    }
    const bool busy = updateFlag(QStringLiteral("busy"), 15 * 60 * 1000);
    if (busy)
        m_updateSawBusy = true;
    // the script closes QLC+ now: no "save?" box (it held the close for 15 s, then the
    // kill - the next start read it as a crash). The show file is the script's to replace
    if (updateFlag(QStringLiteral("closing"), 60 * 1000) && m_doc != nullptr && m_doc->isModified())
    {
        qDebug() << "[TrackManager] update: update-qlc.cmd closes QLC+ - no save box";
        m_doc->resetModified();
    }
    if (busy)
        return;
    if (m_updateSawBusy || QDateTime::currentMSecsSinceEpoch() - m_updateStartedMs > 120000)
    {
        m_updatePoll.stop();
        setUpdateStep(0);
        updateCheck();
    }
}
// R450_TT_CPP
/* =====================================================================
 *  TEST TRACK (runde 450) - put into trackmanager.cpp by
 *  feature_trackview_engine.py from track_runtime/testtrack.inc.cpp.
 *
 *  Tobias, 2026-10-14: "Lavede vi paa et tidspunkt ikke en knap hvor jeg
 *  kunne 'loade' et fiktivt track saa jeg kunne teste uden at skulle loade
 *  paa CDJS?" - mockup 3+4 approved: the button in the empty waveform,
 *  learns nothing, a real track takes over, a loop, lights on the rig.
 *
 *  A made-up track, played into the same two doors BLT uses (handleTrack,
 *  handlePosition), so the page and the engine cannot tell it from a deck -
 *  sim_track.py's track, in QLC+ itself. While it plays:
 *    - BLT's position messages are not listened to; a TRACK from BLT stops
 *      the test and is played (the real one takes over)
 *    - nothing is learned or logged (TrackEngine::setTestTrack - the
 *      verdicts, the section and colour taste, the track memory, the drop
 *      punch, the tracklog), and nothing goes back to BLT's cache
 *    - the tempo is Link's when the CDJs are on it (READ only - we never
 *      write to Link), else 128 BPM
 *    - it loops: after the outro it starts from the top, until STOP TEST
 * ===================================================================== */

bool TrackManager::testTrack() const { return m_testTrack; }

qreal TrackManager::testBpm() const { return m_testTrack ? m_testBpm : 0.0; }

void TrackManager::startTestTrack()
{
    if (m_testTrack || (m_beatCount > 0 && m_playing))
        return;                          // a real track is playing: it stays
    if (m_engine != nullptr && m_engine->lastTrack() > 0)
        return;                          // R464_NO_TEST: LAST TRACK is on - its undo would hide

    qreal bpm = 128.0;
    MasterTimer *mt = m_doc != nullptr ? m_doc->masterTimer() : nullptr;
    if (mt != nullptr && mt->linkEnabled() && mt->linkPeers() > 0
        && mt->linkBpm() >= 70.0 && mt->linkBpm() <= 180.0)
        bpm = mt->linkBpm();             // what the engine times on - read, never written

    // 104 bars (3:15 at 128): two drops, so DROP HIT and the drops' variety show
    static const struct { const char *type; int bars; double energy; } plan[] = {
        { "intro", 8, 0.40 }, { "normal", 16, 0.60 }, { "break", 8, 0.30 }, { "build", 8, 0.70 },
        { "drop", 16, 0.95 }, { "normal", 8, 0.60 }, { "break", 8, 0.30 }, { "build", 8, 0.70 },
        { "drop", 16, 0.95 }, { "outro", 8, 0.40 } };
    // the curves BLT would hear (sim_track.py's): drops loud with a kick on every
    // beat, breaks without the low end, builds ramping the highs
    quint32 seed = 450u;                 // the same track every time
    auto wobble = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return (int((seed >> 8) % 1001u) - 500) / 10000.0;   // +-0.05
    };
    auto byte = [](double x) { return int(qRound(255.0 * qBound(0.0, x, 1.0))); };
    QJsonArray markers, level, low, high, kick;
    int beat = 1;
    for (const auto &sec : plan)
    {
        const QString type = QString::fromLatin1(sec.type);
        QJsonObject m;
        m.insert(QStringLiteral("beat"), beat);
        m.insert(QStringLiteral("type"), type);
        m.insert(QStringLiteral("energy"), sec.energy);
        markers.append(m);
        const int n = sec.bars * 4;
        for (int i = 0; i < n; i++)
        {
            const double t = i / double(qMax(1, n - 1));
            const double w = wobble();
            double lv, lo, hi, kk;
            if (type == QLatin1String("drop"))
            {
                lv = 0.90; lo = 0.85; hi = 0.65; kk = (i % 2 == 0) ? 0.90 : 0.70;
            }
            else if (type == QLatin1String("build"))
            {
                lv = 0.55 + 0.35 * t; lo = 0.30 + 0.30 * t; hi = 0.40 + 0.50 * t;
                kk = (i % 2 == 0) ? 0.20 + 0.60 * t : 0.10 + 0.30 * t;
            }
            else if (type == QLatin1String("normal"))
            {
                lv = 0.65; lo = 0.60; hi = 0.45; kk = (i % 2 == 0) ? 0.60 : 0.30;
            }
            else                         // break, intro, outro
            {
                lv = 0.45 - 0.10 * t; lo = 0.15; hi = 0.40; kk = 0.05;
            }
            lv += 0.04 * std::sin(i * 1.5707963267948966);   // a little swell in each bar
            level.append(byte(lv + w));
            low.append(byte(lo + w));
            high.append(byte(hi + w));
            kick.append(byte(kk + w * 0.5));
        }
        beat += n;
    }

    QJsonObject track;
    track.insert(QStringLiteral("evt"), QStringLiteral("track"));
    track.insert(QStringLiteral("title"), tr("Test track"));
    track.insert(QStringLiteral("bpm"), bpm);
    track.insert(QStringLiteral("beats"), beat - 1);
    track.insert(QStringLiteral("duration"), int((beat - 1) * 60000.0 / bpm));
    track.insert(QStringLiteral("waveform"), level);
    track.insert(QStringLiteral("low"), low);
    track.insert(QStringLiteral("high"), high);
    track.insert(QStringLiteral("kick"), kick);
    track.insert(QStringLiteral("manual"), false);
    track.insert(QStringLiteral("markers"), markers);
    track.insert(QStringLiteral("analysis"), 10);   // the flags are final: no second pass
    track.insert(QStringLiteral("downbeat"), 0);
    track.insert(QStringLiteral("key"), QStringLiteral("Am"));

    m_testBpm = bpm;
    m_testBeats = beat - 1;
    m_testBeat = 0;
    m_testTicks = 0;
    nudgeDone();                         // TRACK_APP_NUDGESAVE_R703: the real song's, before the made-up one
    m_testTrack = true;                  // before the track: trackLoaded() learns nothing either
    if (m_engine != nullptr)
        m_engine->setTestTrack(true);
    emit testTrackChanged();
    handleTrack(track);
    m_testClock.start();
    testStep(++m_testSerial);
}

void TrackManager::testStep(quint32 serial)
{
    if (m_testTrack == false || serial != m_testSerial)
        return;                          // stopped, or another test since
    // the loop: after the last beat, the top again (a DJ cueing back)
    m_testBeat = m_testBeat >= m_testBeats ? 1 : m_testBeat + 1;
    const qreal beatMs = 60000.0 / m_testBpm;
    QJsonObject pos;
    pos.insert(QStringLiteral("evt"), QStringLiteral("pos"));
    pos.insert(QStringLiteral("beat"), m_testBeat);
    pos.insert(QStringLiteral("playing"), true);
    pos.insert(QStringLiteral("time"), int((m_testBeat - 1) * beatMs));
    pos.insert(QStringLiteral("bpm"), m_testBpm);
    wavePlace(pos);                      // TRACK_APP_LIVEDECK_R702
    handlePosition(pos);
    // on a clock of its own: the next beat is due n beats after the start,
    // so a late beat does not push every later one
    m_testTicks++;
    const qint64 due = qint64(m_testTicks * beatMs);
    const int wait = int(qMax<qint64>(1, due - m_testClock.elapsed()));
    QTimer::singleShot(wait, Qt::PreciseTimer, this, [this, serial]() { testStep(serial); });
}

void TrackManager::stopTestTrack()
{
    if (m_testTrack == false)
        return;
    m_testSerial++;                      // the beat on its way does nothing
    // R544_TEST_START_SCENE: clear() releases the engine and that took the ENERGY-0 start scene down - put back
    const bool hadStart = m_engine != nullptr && m_engine->startScene();
    const bool hadAuto = m_startAuto;
    clear();                             // the page empty again: TEST TRACK comes back
    m_stopSinceMs = 0;
    m_lastEngineBeat = -1;
    if (hadStart && m_autoRun && m_engine != nullptr && m_engine->startScene() == false)
    {
        m_engine->setStartScene(true, true);
        m_startAuto = hadAuto && m_engine->startScene();
    }
    // nothing playing: the start scene, as after a track (still not learned from)
    if (m_engine != nullptr && m_autoRun && m_roleMode)
        m_engine->idle();
    m_testTrack = false;
    if (m_engine != nullptr)
        m_engine->setTestTrack(false);
    emit testTrackChanged();
}

void TrackManager::clear()
{
    nudgeDone();                         // TRACK_APP_NUDGESAVE_R703: while the song still has its name
    stopLook();

    m_title.clear();
    m_bpm = 0;
    m_beatCount = 0;
    m_downbeat = 0;                     // DOWNBEAT_R104_CLEAR
    m_durationMs = 0;
    m_waveform.clear();
    m_low.clear(); m_high.clear(); m_kick.clear();
    m_kickRaw.clear(); m_highRaw.clear();          // R323_RAW_CLEAR
    m_markers.clear();
    m_currentBeat = 0;
    m_trackTimeMs = 0;
    m_playing = false;
    m_analysedState = QStringLiteral("normal");
    m_loopTop = -1;                       // R236_LOOP_CLEAR
    m_jumpFrom = m_jumpTo = -100;
    m_phantomTimer.stop();                // TRACK_APP_LOOP_R571
    m_phantomObj = QJsonObject();
    m_lastJumpMs = 0;
    waveTrack();                          // TRACK_APP_LIVEDECK_R702: no song
    m_waveClock.reset();
    mixTrack();                           // TRACK_APP_MIXVIEW_R704
    m_undo.clear();                       // TRACK_APP_LIVEDECK_R702: and nothing to take back - UNDO after TEST TRACK put the
    m_nudgeBeat = -1;                     // old song's flags on an empty page and sent them on without a title

    emit trackChanged();
    emit markersChanged();
    emit positionChanged();
    emit stateChanged();
}


/*********************************************************************
 * Roles
 *
 * A busking project is almost all static scenes, so assigning "a program
 * per section" asks for chases that do not exist. Instead every function
 * is given a role - what it DOES - and the engine below decides which
 * role runs when, and rides its intensity. That is what the operator's
 * hands do on the Virtual Console; here it happens on its own.
 *********************************************************************/

bool TrackManager::roleMode() const { return m_roleMode; }

void TrackManager::setRoleMode(bool enable)
{
    if (enable == m_roleMode)
        return;

    stopLook();
    m_roleMode = enable;
    QSettings().setValue(SETTINGS_TRACK_ROLEMODE, m_roleMode);

    emit looksChanged();
    if (m_autoRun)
        applyLook();
}

int TrackManager::roleCount() const { return TRACK_ROLE_COUNT; }

QString TrackManager::roleName(int role) const
{
    switch (role)
    {
    case TRACK_ROLE_COLOR:    return tr("Colour");
    case TRACK_ROLE_MOVEMENT: return tr("Movement");
    case TRACK_ROLE_BEAM:     return tr("Beams");
    case TRACK_ROLE_STROBE:   return tr("Strobe");
    case TRACK_ROLE_DARK:     return tr("Ambient");
    default:                  return tr("Unused");
    }
}

QString TrackManager::roleHint(int role) const
{
    switch (role)
    {
    case TRACK_ROLE_COLOR:
        return tr("Base look. Rotates on bar lines, faster as energy rises.");
    case TRACK_ROLE_MOVEMENT:
        return tr("Runs from the groove onward, holds still through a break.");
    case TRACK_ROLE_BEAM:
        return tr("Drops, and the second half of a build.");
    case TRACK_ROLE_STROBE:
        return tr("The last bar before a drop, and the drop's first hit.");
    case TRACK_ROLE_DARK:
        return tr("Breakdowns and intros.");
    default:
        return QString();
    }
}

QString TrackManager::roleKey(QString state, int role) const
{
    return QString("%1/%2").arg(state).arg(role);
}

int TrackManager::roleOf(quint32 fid) const
{
    for (int r = 0; r < m_roleFunctions.count(); r++)
        if (m_roleFunctions.at(r).contains(fid))
            return r;
    return -1;
}

void TrackManager::assignRole(quint32 fid, int role)
{
    for (int r = 0; r < m_roleFunctions.count(); r++)
        m_roleFunctions[r].removeAll(fid);

    if (role >= 0 && role < m_roleFunctions.count())
        m_roleFunctions[role].append(fid);

    saveRoles();
    emit looksChanged();

    if (m_autoRun && m_roleMode)
    {
        m_lastEngineBeat = -1;
        runEngine(true);
    }
}

QVariantList TrackManager::roleFunctions(int role) const
{
    QVariantList list;
    if (m_doc == nullptr || role < 0 || role >= m_roleFunctions.count())
        return list;

    foreach (quint32 fid, m_roleFunctions.at(role))
    {
        Function *func = m_doc->function(fid);
        if (func == nullptr)
            continue;

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), QVariant::fromValue(func->id()));
        entry.insert(QStringLiteral("name"), func->name());
        list.append(entry);
    }

    return list;
}

QVariantList TrackManager::roleTable() const
{
    QVariantList list;
    if (m_doc == nullptr)
        return list;

    foreach (Function *func, m_doc->functions())
    {
        if (func == nullptr || func->isVisible() == false
            || func->path(true).startsWith(QStringLiteral("AUTO Programs/Steps"))
            || func->path(true).startsWith(QStringLiteral("Light Rider/System")))   // R300_LR_SYSTEM
            continue;

        Function::Type t = func->type();
        if (t != Function::SceneType && t != Function::ChaserType &&
            t != Function::EFXType && t != Function::RGBMatrixType &&
            t != Function::CollectionType && t != Function::SequenceType)
            continue;

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), QVariant::fromValue(func->id()));
        entry.insert(QStringLiteral("name"), func->name());
        entry.insert(QStringLiteral("path"), func->path(true));
        entry.insert(QStringLiteral("role"), roleOf(func->id()));
        list.append(entry);
    }

    return list;
}

/** Guess what a function does. The name wins when it says anything useful -
 *  the operator chose it - and otherwise we look at which channel groups the
 *  scene actually touches. */
int TrackManager::classifyFunction(Function *func) const
{
    if (func == nullptr || m_doc == nullptr)
        return -1;

    QString n = (func->name() + QLatin1Char(' ') + func->path(true)).toLower();

    // What the scene DOES beats what it is on. "Laser green" is a colour,
    // "Laser up" is a position - "laser" only decides when nothing else does.
    static const QStringList strobeWords = { "strob", "blind", "flash", "blitz" };
    static const QStringList moveWords   = { "move", "pan", "tilt", "pos", "sweep",
        "fan", "circle", "cirkel", "wave", "anim", "position", "up", "down", "left", "right",
        "center", "centre", "midt", "op", "ned", "venstre", "hoejre", "højre" };
    static const QStringList colourWords = { "colour", "color", "farve", "red",
        "green", "blue", "cyan", "magenta", "magneta", "yellow", "white", "amber",
        "pink", "purple", "orange", "uv", "lime", "roed", "rød", "groen", "grøn",
        "blaa", "blå", "gul", "hvid", "lilla", "rgb", "rainbow", "regnbue" };
    static const QStringList darkWords   = { "dark", "ambient", "chill", "intro",
        "break", "moerk", "mørk", "dim", "low" };
    static const QStringList beamWords   = { "laser", "beam", "gobo", "prism", "spot" };

    auto hasWord = [](const QString &t, const QStringList &words) {
        foreach (const QString &w, words)
        {
            // short words must stand alone so "up" does not match "group"
            if (w.length() <= 3)
            {
                QRegularExpression re(QStringLiteral("(^|[^a-z\\x{00e6}\\x{00f8}\\x{00e5}])%1([^a-z\\x{00e6}\\x{00f8}\\x{00e5}]|$)").arg(w));
                if (re.match(t).hasMatch()) return true;
            }
            else if (t.contains(w))
                return true;
        }
        return false;
    };

    // "laserup" -> "up": strip the fixture words so what is left can be
    // matched on its own
    QString core = n;
    foreach (const QString &w, beamWords)
        core.replace(w, QStringLiteral(" "));

    if (hasWord(core, strobeWords)) return TRACK_ROLE_STROBE;
    if (hasWord(core, moveWords))   return TRACK_ROLE_MOVEMENT;
    if (hasWord(core, colourWords)) return TRACK_ROLE_COLOR;
    if (hasWord(core, darkWords))   return TRACK_ROLE_DARK;
    if (hasWord(n, beamWords))      return TRACK_ROLE_BEAM;

    if (func->type() == Function::EFXType)
        return TRACK_ROLE_MOVEMENT;
    if (func->type() == Function::RGBMatrixType)
        return TRACK_ROLE_COLOR;

    Scene *scene = qobject_cast<Scene *>(func);
    if (scene == nullptr)
        return TRACK_ROLE_COLOR;

    bool hasPos = false, hasShutter = false, hasColour = false, hasBeam = false;
    int dimCount = 0, dimSum = 0;

    foreach (SceneValue sv, scene->values())
    {
        Fixture *fxi = m_doc->fixture(sv.fxi);
        if (fxi == nullptr)
            continue;

        const QLCChannel *ch = fxi->channel(sv.channel);
        if (ch == nullptr)
            continue;

        switch (ch->group())
        {
        case QLCChannel::Pan:
        case QLCChannel::Tilt:
            hasPos = true;
            break;
        case QLCChannel::Shutter:
            // a shutter parked wide open is not a strobe look
            if (sv.value > 0 && sv.value < 250)
                hasShutter = true;
            break;
        case QLCChannel::Colour:
            hasColour = true;
            break;
        case QLCChannel::Gobo:
        case QLCChannel::Beam:
        case QLCChannel::Prism:
            hasBeam = true;
            break;
        case QLCChannel::Intensity:
            if (ch->colour() != QLCChannel::NoColour)
                hasColour = true;
            else
            {
                dimCount++;
                dimSum += int(sv.value);
            }
            break;
        default:
            break;
        }
    }

    if (hasPos)     return TRACK_ROLE_MOVEMENT;
    if (hasShutter) return TRACK_ROLE_STROBE;
    if (hasColour)  return TRACK_ROLE_COLOR;
    if (hasBeam)    return TRACK_ROLE_BEAM;

    if (dimCount > 0)
    {
        int avg = dimSum / dimCount;
        if (avg > 200) return TRACK_ROLE_STROBE;   // a plain dimmer at full: blinder
        if (avg < 80)  return TRACK_ROLE_DARK;     // a low wash: ambient
    }

    return TRACK_ROLE_COLOR;
}

void TrackManager::autoAssignRoles(bool force)
{
    if (m_doc == nullptr)
        return;

    if (force)
    {
        for (int r = 0; r < m_roleFunctions.count(); r++)
            m_roleFunctions[r].clear();
    }
    else
    {
        // drop anything that no longer exists in the project
        for (int r = 0; r < m_roleFunctions.count(); r++)
        {
            QList<quint32> keep;
            foreach (quint32 fid, m_roleFunctions.at(r))
                if (m_doc->function(fid) != nullptr)
                    keep.append(fid);
            m_roleFunctions[r] = keep;
        }
    }

    int added = 0;

    foreach (Function *func, m_doc->functions())
    {
        if (func == nullptr || func->isVisible() == false
            || func->path(true).startsWith(QStringLiteral("AUTO Programs/Steps"))
            || func->path(true).startsWith(QStringLiteral("Light Rider/System")))   // R300_LR_SYSTEM
            continue;

        Function::Type t = func->type();
        if (t != Function::SceneType && t != Function::ChaserType &&
            t != Function::EFXType && t != Function::RGBMatrixType &&
            t != Function::CollectionType && t != Function::SequenceType)
            continue;

        if (roleOf(func->id()) >= 0)
            continue;                       // never overwrite a manual choice

        int role = classifyFunction(func);
        if (role >= 0 && role < m_roleFunctions.count())
        {
            m_roleFunctions[role].append(func->id());
            added++;
        }
    }

    qDebug() << "[TrackManager] auto-assigned" << added << "functions to roles";

    saveRoles();
    emit looksChanged();
}

/*********************************************************************
 * Advanced: pin a role inside one section
 *********************************************************************/

void TrackManager::setForcedRole(QString state, int role, quint32 fid)
{
    if (stateNames().contains(state) == false)
        return;

    if (fid == Function::invalidId())
        m_forcedRole.remove(roleKey(state, role));
    else
        m_forcedRole.insert(roleKey(state, role), fid);

    saveRoles();
    emit looksChanged();

    if (state == currentState() && m_autoRun)
        applyLook();
}

quint32 TrackManager::forcedRole(QString state, int role) const
{
    return m_forcedRole.value(roleKey(state, role), Function::invalidId());
}

void TrackManager::setRoleEnabled(QString state, int role, bool enable)
{
    if (stateNames().contains(state) == false)
        return;

    if (enable)
        m_roleOff.remove(roleKey(state, role));
    else
        m_roleOff.insert(roleKey(state, role), true);

    saveRoles();
    emit looksChanged();

    if (state == currentState() && m_autoRun)
        applyLook();
}

bool TrackManager::roleEnabled(QString state, int role) const
{
    return m_roleOff.value(roleKey(state, role), false) == false;
}

/*********************************************************************
 * The engine
 *********************************************************************/

void TrackManager::sectionBounds(int beat, int &start, int &end) const
{
    start = 1;
    // no track (a "pos" before the "track"): a fixed end on a 64-beat grid.
    // beat + 64 moved every beat, and every beat was a new section - a new
    // pick and colour on every beat until the track arrived (R172_FIXED_END)
    end = m_beatCount > 0 ? m_beatCount + 1 : ((beat - 1) / 64 + 1) * 64 + 1;     // exclusive, like a flag's beat

    for (int i = 0; i < m_markers.count(); i++)
    {
        int mb = m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt();
        if (mb <= beat && mb > start)
            start = mb;
        if (mb > beat && mb < end)
            end = mb;
    }

    if (end <= start)
        end = start + 32;
}

quint32 TrackManager::pickRole(QString state, int role, int cursor) const
{
    if (roleEnabled(state, role) == false)
        return Function::invalidId();

    quint32 forced = forcedRole(state, role);
    if (forced != Function::invalidId() && m_doc != nullptr
        && m_doc->function(forced) != nullptr)
        return forced;

    if (role < 0 || role >= m_roleFunctions.count())
        return Function::invalidId();

    const QList<quint32> &list = m_roleFunctions.at(role);
    if (list.isEmpty())
        return Function::invalidId();

    return list.at(qAbs(cursor) % list.count());
}

void TrackManager::runEngine(bool sectionChanged)
{
    if (m_roleMode == false || m_autoRun == false || m_doc == nullptr || m_engine == nullptr)
        return;

    if (m_playing == false)
    {
        // STOP_GRACE_R105_HOLD: not for the first second - a touched jog
        // says stop for a moment; slotEnergyTick() idles when it lasts
        if (m_stopSinceMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_stopSinceMs < 4000)   // R412_STOP_GRACE
            return;
        // nothing playing: the start scene, not darkness
        m_engine->idle();
        m_lastEngineBeat = -1;
        return;
    }

    // the link went quiet mid-track: hold the last look rather than guess
    // (checked after the pause, so a paused track still reaches idle)
    if (m_linkStale)
        return;

    int beat = m_currentBeat;
    if (beat <= 0)
        return;
    if (sectionChanged == false && beat == m_lastEngineBeat)
        return;
    const int prevEngineBeat = m_lastEngineBeat;     // R327_PREV_BEAT: the beat ticked before this one
    m_lastEngineBeat = beat;
    m_syncLateSection = false;           // R475_SYNC_ONCE: this run drew the section the late beat owed

    QString state = currentState();
    // the state was picked on a quantised beat: the bounds, the
    // look-ahead and the section energy must use the same one, or the
    // engine is told about a section it is not in
    int stateBeat = beat;
    if (m_quantize > 1 && beat > m_downbeat)      // DOWNBEAT_R104_QUANT_ENGINE
        stateBeat = ((beat - 1 - m_downbeat) / m_quantize) * m_quantize + 1 + m_downbeat;
    int secStart = 1, secEnd = 1;
    sectionBounds(stateBeat, secStart, secEnd);
    // R172_QUANTISED_BOUNDS. The state flips on the quantise grid, so the
    // section starts and ends there too: a drop flag at 21 with quantise 8
    // becomes the state at beat 25, and the engine was told the section
    // began at 21 - bar 1 on its first beat, so no landing, no hit, no
    // wait for the kick.
    if (m_quantize > 1)
    {
        // DOWNBEAT_R104_QUANT_BOUNDS: on the track's grid; the pickup before
        // the first bar line stays where it is
        if (secStart > 1 + m_downbeat)
            secStart = ((secStart - 1 - m_downbeat + m_quantize - 1) / m_quantize) * m_quantize + 1 + m_downbeat;
        if (secEnd > 1 + m_downbeat)
            secEnd = ((secEnd - 1 - m_downbeat + m_quantize - 1) / m_quantize) * m_quantize + 1 + m_downbeat;
    }

    // R521_EARLYDROP_RUN (runde 521, EARLYDROP - Tobias 10-31, "Droppet lander, naar kicket kommer, ikke naar
    // flaget siger det"): where BLT's raw kick comes back steady 1-4 bars before a drop flag
    // (TrackEngine::r521EarlyLand), the drop lands there. The engine is told the build ends on the landing (its
    // climb, the countdown, the black beat before it) and the drop starts on it, so everything that keys on the
    // landing follows - the bang, the drop's form, DROP HIT, the drama; past its flag the drop keeps that start
    // (no second landing). His SECTION press, his own flags, HOLD, a mix and SETUP's quantise leave the drop on
    // its flag as before; a drop that has landed early goes on. The analysis and the flags are not touched.
    int r521Flag = -1, r521Land = -1;
    bool r521Pre = false;
    if (m_overrideState.isEmpty() && m_markersManual == false && m_quantize <= 1 && m_engine != nullptr
        && m_beatCount > 0)
    {
        int from = -1, flag = -1;
        if (state == QStringLiteral("build") && secEnd <= m_beatCount
            && stateAtBeat(secEnd) == QStringLiteral("drop"))
        {
            from = secStart;
            flag = secEnd;
        }
        else if (state == QStringLiteral("drop") && secStart > 1
                 && stateAtBeat(secStart - 1) == QStringLiteral("build"))
        {
            int s0 = 1, e0 = 1;
            sectionBounds(secStart - 1, s0, e0);
            from = s0;
            flag = secStart;
        }
        const int land = flag > 0 ? m_engine->r521EarlyLand(from, flag) : -1;
        if (land > 0 && land < flag)
        {
            const bool landed = m_lastSecStart == land;
            const bool r521Free = m_engine->hold() == false && m_mixing == false;
            if ((landed && (beat >= land || m_loopTop > 0))
                || (r521Free && beat >= land && beat - land < 4 && beat < flag))
            {
                if (landed == false)
                    m_engine->r521EarlyNote(land, flag);
                else if (beat >= flag && beat - flag < 4)
                    sectionChanged = false;          // its flag: the drop landed already
                int s1 = 1, dropEnd = 1;
                sectionBounds(flag, s1, dropEnd);
                state = QStringLiteral("drop");
                stateBeat = qMax(stateBeat, flag);   // the drop's own energy and what follows it
                secStart = land;
                secEnd = dropEnd;
                r521Flag = flag;
                r521Land = land;
            }
            else if (r521Free && beat < land && m_loopTop <= 0)
            {
                secEnd = land;                       // the build climbs to the landing
                r521Pre = true;
                r521Flag = flag;
                r521Land = land;
            }
        }
    }
    // a jump to a cue, or two flags of the same type in a row: the state
    // string does not change but the section does
    // R198_SECTION_START: a section is where it STARTS - a moved end (the
    // next flag dragged, bar by bar) is not a new one. Without flags the
    // fixed 64-beat end still turns a section (R172_FIXED_END).
    // R235_DJ_LOOP_HOLD: inside a running DJ loop the section it wrapped in
    // is kept - its state, bounds and energy - until the loop is let go
    const bool loopHeld = m_loopTop > 0 && m_overrideState.isEmpty() && m_lastSecStart > 0
                       && secStart != m_lastSecStart && stateBeat <= m_loopTop;
    if (loopHeld)
    {
        stateBeat = m_lastSecStart;
        secStart = m_lastSecStart;
        secEnd = m_lastSecEnd;
        state = stateAtBeat(stateBeat);
    }
    const bool insideOld = m_lastSecStart > 0 && stateBeat >= m_lastSecStart
                        && stateBeat < m_lastSecEnd;          // R205_SAME_SECTION
    if (loopHeld == false && m_overrideState.isEmpty()   // R235_DJ_LOOP_GATE
        && ((secStart != m_lastSecStart && insideOld == false)
            || (secEnd != m_lastSecEnd && m_markers.isEmpty())))
        sectionChanged = true;
    // TRACK_APP_DROPAGAIN_R706: the DJ sends the deck from inside a drop back to its first beat (the last drop twice). More
    // than 32 beats back is no DJ loop: the room hears the drop come once more, and the light played on as if nothing had
    // happened - no landing, the same look. It lands, on the first beat or (the jump came between two) on the second. Not
    // a drop that runs on his own set: that stays his
    if (loopHeld == false && m_loopTop <= 0 && m_overrideState.isEmpty() && m_engine->r706Pick() == false
        && state == QStringLiteral("drop")
        && secStart == m_lastSecStart && beat >= secStart && beat - secStart < 2 && prevEngineBeat - beat > 32)
        sectionChanged = true;
    m_lastSecStart = secStart;
    m_lastSecEnd = secEnd;

    // what comes next, so the engine can lean into a drop a bar early
    QString nextState;
    int beatsToNext = 0;
    nextSection(stateBeat, nextState, beatsToNext);
    const int nextFlag = stateBeat + beatsToNext;        // TRACK_APP_SOLO_R707
    // which section is next: from the quantised beat, so it agrees with
    // the state. How FAR it is: from the real beat, or a countdown that
    // has to hit exactly 1 never does once quantize > 1 - it would step
    // 8, 4, 0 and the pre-drop blink would never fire.
    // ... and to where the state actually flips (R172_QUANTISED_NEXT): the
    // flag itself is up to a grid step earlier, and the pre-drop blink came
    // that many beats before the drop. Decided on the count BEFORE the
    // subtraction (R187_QUANTISED_COUNTDOWN): a flag off the grid (21,
    // quantise 8) took it to 0 at the flag, the correction never ran, and
    // the last bar before the drop counted 0, 0, 0, 0 - no pre-drop, no blink.
    if (m_quantize > 1 && beatsToNext > 0)
    {
        beatsToNext = qMax(0, secEnd - beat);
        nextState = stateAtBeat(secEnd);        // R205_QUANTISED_NEXT_STATE
    }
    else if (beatsToNext > 0)
        beatsToNext = qMax(0, beatsToNext - (beat - stateBeat));

    if (r521Pre)                         // R521_EARLYDROP_COUNT: the build counts down to the early landing
    {
        nextState = QStringLiteral("drop");
        beatsToNext = qMax(0, r521Land - beat);
    }
    // TRACK_APP_SOLO_R707: a SOLO tapped in the section's last beat is for the coming one - and that one ends where the flag
    // after it stands (read before a SECTION press takes the coming section away: the press lets go on that flag too)
    {
        QString after;
        int gap = 0;
        if (beatsToNext > 0)
            nextSection(m_quantize > 1 ? secEnd : nextFlag, after, gap);
        m_engine->r707Ahead(beatsToNext, after);
    }
    // Energy = BPM dial x how loud this section is. The section's LEVEL slider
    // goes in separately as a brightness trim, so it cannot change how many
    // effects join.
    // TRACK_APP_CONTROL_R711: what waited falls on this beat - ENERGY here, the rest in the engine's own beat
    int r711Percent = -1;
    bool r711Auto = false;
    if (m_engine->controlDue(state, beat, secStart, &r711Percent, &r711Auto))
    {
        m_engine->setRoomAuto(r711Auto);
        if (r711Percent >= 0)
            setEnergyTrim(r711Percent);
    }
    qreal se = sectionEnergy(stateBeat);
    qreal en = energy();
    if (se >= 0.0)
        en *= 0.80 + 0.20 * se;   // ENERGY_SE_V2: the fader keeps its top fifth
    qreal levelScale = qreal(stateIntensity(state)) / 100.0;

    // what the analysis heard on this very beat (0..1), -1 when BLT did not
    // send the curves: the pulse follows the kick, hats-only passages sparkle
    auto curveAt = [](const QVariantList &c, int b) {
        return (b >= 1 && b - 1 < c.count()) ? c.at(b - 1).toInt() / 255.0 : -1.0;
    };
    auto curveMean = [&curveAt](const QVariantList &c, int from, int to) {
        // mean over [from, to], -1 when fewer than half the beats are there
        qreal sum = 0.0; int n = 0;
        for (int b = from; b <= to; b++)
        {
            qreal v = curveAt(c, b);
            if (v >= 0.0) { sum += v; n++; }
        }
        return (n > 0 && n * 2 >= (to - from + 1)) ? sum / n : -1.0;
    };
    qreal kick = curveAt(m_kick, beat);
    qreal high = curveAt(m_high, beat);

    // What the curves say about this beat beyond its own kick and highs,
    // so the engine can put its changes where the music turns rather than
    // on a timer (Tobias, 2026-09-15: "naar det skifter skal det vaere stilet
    // og passe med musikken").
    //   turn  - the kick comes back after at least two beats without one (a
    //           fill's end), a crash on the highs (well above the last two
    //           bars), or the bass jumping a quarter above its four-bar mean
    //   riser - the highs over the last eight bars against the eight before
    //   hats  - the highs over the last two bars
    //   bass  - the lows over the last two bars (the pulse's weight)
    bool turn = false;
    qreal riser = 0.0;
    qreal hats = -1.0;
    qreal bass = -1.0;
    qreal kickAhead = -1.0;              // R192_KICK_AHEAD_DECL
    if (kick >= 0.0)
    {
        // R323_RAW_TURN (runde 323): the turn read on the RAW per-beat kick
        // and highs when BLT sends them. On the smoothed curves (four beats)
        // the three rules below were measured on 92 tracks of the library:
        // the kick coming back landed on beat 1 in 35 % of its fires, the
        // crash fired on 0.05 % of beats, and the bass jump - 7 % of beats -
        // was on beat 1 as often as chance (24 %). The raw kick back lands
        // on beat 1 in 71 % (38 % on a four-bar line, chance is 6 %); the raw
        // crash 35 %. The bass jump is left out: it was noise, and it was
        // most of the turns.
        const bool rawCurves = m_kickRaw.isEmpty() == false && m_kickRaw.count() == m_kick.count();
        if (rawCurves)
        {
            // R327_TURN_CONTEXT (review): the kick back only out of a four-on-
            // the-floor - kicks on the two beats before the gap, or a gap of
            // four or more. A kick on beat 1 only (half time, a broken drop)
            // matched "back after two quiet beats" on EVERY downbeat. Measured
            // on 92 tracks: beat 1 in 78 % of fires (71 % before), a four-bar
            // line in 50 % (38 %).
            const qreal r0 = curveAt(m_kickRaw, beat);
            const qreal q1 = curveAt(m_kickRaw, beat - 1), q2 = curveAt(m_kickRaw, beat - 2);
            const qreal q3 = curveAt(m_kickRaw, beat - 3), q4 = curveAt(m_kickRaw, beat - 4);
            const bool quiet12 = q1 >= 0.0 && q1 < 0.20 && q2 >= 0.0 && q2 < 0.20;
            const bool fourFloor = (q3 >= 0.45 && q4 >= 0.45)
                                || (q3 >= 0.0 && q3 < 0.20 && q4 >= 0.0 && q4 < 0.20);
            if (r0 >= 0.45 && quiet12 && fourFloor)
                turn = true;
            // the crash on the raw highs - or on the smoothed ones when BLT
            // sent a raw kick but no raw highs (R327_CRASH_FALLBACK)
            const bool rawHigh = m_highRaw.count() == m_kick.count();
            const QVariantList &hc = rawHigh ? m_highRaw : m_high;
            const qreal h0 = curveAt(hc, beat);
            qreal hm = -1.0;
            for (int i = 1; i <= 8; i++)
                hm = qMax(hm, curveAt(hc, beat - i));
            if (h0 >= 0.75 && hm >= 0.0 && h0 >= hm + 0.15)
                turn = true;
        }
        else
        {
        qreal k1 = curveAt(m_kick, beat - 3), k2 = curveAt(m_kick, beat - 4);   // R211_KICK_BACK
        if (kick >= 0.45 && k1 >= 0.0 && k1 < 0.20 && k2 >= 0.0 && k2 < 0.20)
            turn = true;
        qreal hMax = -1.0;
        for (int i = 1; i <= 8; i++)
            hMax = qMax(hMax, curveAt(m_high, beat - i));
        if (high >= 0.75 && hMax >= 0.0 && high >= hMax + 0.15)
            turn = true;
        qreal low = curveAt(m_low, beat);
        qreal lowMean = curveMean(m_low, beat - 16, beat - 1);
        if (low >= 0.0 && lowMean >= 0.0 && low >= lowMean + 0.25)
            turn = true;
        }
        qreal hNow = curveMean(m_high, beat - 8, beat - 1);
        qreal hThen = curveMean(m_high, beat - 32, beat - 9);
        if (hNow >= 0.0 && hThen >= 0.0)
            riser = qBound(0.0, hNow - hThen, 1.0);
        hats = curveMean(m_high, beat - 7, beat);
        bass = curveMean(m_low, beat - 7, beat);
        // R192_KICK_AHEAD: the kick over this beat and the seven after it -
        // where the flag and the music disagree, the engine follows this
        kickAhead = curveMean(m_kick, beat, beat + 7);
    }

    int rawGapNow = -1, rawQuietNow = -1;        // R324_RAW_FILL_CALC
    if (m_kickRaw.isEmpty() == false && m_kickRaw.count() == m_kick.count())
    {
        const qreal r0 = curveAt(m_kickRaw, beat), r1 = curveAt(m_kickRaw, beat - 1);
        const qreal h0 = curveAt(m_highRaw, beat);
        // R327_GAP_WINDOW (review, replaces R325_GAP_ONSET): the gap's onset on ANY beat since the last
        // tick - a burst or a lost message skips beats, and the one onset beat
        // was lost with it - and only out of a four-on-the-floor (kicks on the
        // two beats before the gap): a half-time kick opened a "gap" on beat 3
        // of every bar
        if (r0 >= 0.0 && r1 >= 0.0)
        {
            rawGapNow = 0;
            const int from = qMax(beat - 3, prevEngineBeat > 0 ? prevEngineBeat + 1 : beat);
            for (int b = from; b <= beat && rawGapNow == 0; b++)
            {
                const qreal g0 = curveAt(m_kickRaw, b), g1 = curveAt(m_kickRaw, b - 1);
                const qreal g2 = curveAt(m_kickRaw, b - 2), g3 = curveAt(m_kickRaw, b - 3);
                if (r0 < 0.20 && g0 >= 0.0 && g0 < 0.20 && g1 >= 0.0 && g1 < 0.20 && g2 >= 0.45 && g3 >= 0.45)
                    rawGapNow = 1;
            }
        }
        if (r0 >= 0.0 && h0 >= 0.0)
            rawQuietNow = (r0 < 0.20 && h0 < 0.20) ? 1 : 0;
    }
    // R521_LOUDBREAK_RUN (Tobias 10-31, "Et break med fuldt kick behandles som drop"). Inside one of
    // BLT's breaks, four bars of a steady kick AHEAD (the raw kick >= 0.45 on 3 of every 4 beats - the
    // analysis' kick bar, :kick-on-beats 3) play as a DROP when the energy is drop-level (70 % of the
    // track's loudest drop flag - BLT's :kick-drop-rel - and his learned drop kick) or as a NORMAL when
    // it is groove-level (50 %): as if he pressed SECTION, on the bar line where the kick comes (that
    // bar is the section's first: a drop lands there). Two kickless bars ahead let it go (one bar is a
    // drop-out), so do the next flag and a jump back; none starts in the eight bars before a drop
    // flag (the flags' run-up). Never on his own flags (R210), after a SECTION press in this section
    // (also after AUTO), under HOLD, in a mix, in a DJ loop, under LAST TRACK, in the track's first or
    // last section, or without the raw curves. DROP HIT armed: a groove at most - his hit waits for
    // the drop he armed it for. A hat/perc loop has no kick bars: it stays a break.
    int lbFrom = -1;                      // the beat the engine's section starts on (the switch)
    {
        const qreal lbDropRel = 0.70, lbGrooveRel = 0.50;
        if (m_lbTitle != m_title || m_lbSec != secStart)
        {
            m_lbTitle = m_title;          // a new flag (or track): BLT's flags again
            m_lbSec = secStart;
            m_r709Loud.clear();
            m_lbState.clear();
            m_lbFrom = -1;
            m_lbBar = -1000;
            m_lbStop = false;
            m_lbQuiet = -1;
        }
        QString lbWhy;
        const bool lbWas = m_lbState.isEmpty() == false;
        if (m_overrideState.isEmpty() == false || m_markersManual)
        {
            if (lbWas && m_overrideState.isEmpty())
                lbWhy = QStringLiteral("flags");   // he moved a flag: his flags from here
            else if (lbWas)
                m_r709Loud = m_lbState;  // TRACK_APP_ANSWERS_R709: a break that played as a drop - his press lies over that
            m_lbStop = true;
            m_lbState.clear();
            m_lbFrom = -1;
        }
        else if (m_lbFrom > 0 && beat < m_lbFrom)
        {
            if (lbWas)
                lbWhy = QStringLiteral("back");    // a jump back before the switch: decided again
            m_lbState.clear();
            m_lbFrom = -1;
            m_lbBar = -1000;
        }
        const bool lbRaw = m_kickRaw.isEmpty() == false && m_kickRaw.count() == m_kick.count();
        int flagAt = -1, lbBefore = 0, lbAfter = 0;
        for (int i = 0; i < m_markers.count(); i++)
        {
            const int mb = m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt();
            if (mb <= stateBeat && mb > flagAt)
                flagAt = mb;
            if (mb > stateBeat)
                lbAfter++;
        }
        for (int i = 0; i < m_markers.count() && flagAt > 0; i++)
            if (m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt() < flagAt)
                lbBefore++;
        const bool lbFrozen = m_engine->hold() || m_mixing || m_loopTop > 0 || m_engine->lastTrack() != 0;
        const int bl = beat - (((beat - 1 - m_downbeat) % 4) + 4) % 4;   // this bar's line
        if (m_lbStop == false && lbRaw && lbFrozen == false && loopHeld == false
            && state == QStringLiteral("break") && flagAt > 0 && lbBefore > 0 && lbAfter > 0
            && bl != m_lbBar && beat - bl <= 1)
        {
            m_lbBar = bl;
            auto kickBar = [&curveAt, this](int from) {
                int n = 0;
                for (int b = from; b < from + 4; b++)
                    if (curveAt(m_kickRaw, b) >= 0.45)
                        n++;
                return n >= 3;
            };
            // the four bars from `from`: "drop", "normal" or nothing (k and er for the log). The last
            // eight bars before a drop flag are the flags' run-up (the countdown, the dark beat, the
            // landing): no switch starts there; one that runs keeps on into the flag.
            qreal k = -1.0, er = -1.0;
            auto decide = [&](int from) -> QString {
                bool on = from >= secStart && from + 16 <= secEnd
                       && (nextState != QStringLiteral("drop") || secEnd - from > 32);
                for (int i = 0; i < 4 && on; i++)
                    on = kickBar(from + 4 * i);
                if (on == false)
                    return QString();
                qreal top = 0.0, topAll = 0.0;
                for (int i = 0; i < m_markers.count(); i++)
                {
                    const QVariantMap mk = m_markers.at(i).toMap();
                    const qreal me = mk.value(QStringLiteral("energy"), -1.0).toDouble();
                    topAll = qMax(topAll, me);
                    if (mk.value(QStringLiteral("type")).toString() == QStringLiteral("drop"))
                        top = qMax(top, me);
                }
                if (top <= 0.0)
                    top = topAll;
                const qreal e = curveEnergy(from, from + 16);
                k = kickMean(from, 16);
                er = (top > 0.0 && e >= 0.0) ? e / top : -1.0;
                if (er >= lbDropRel && k >= m_dropKick && m_engine->hitKind() == 0)
                    return QStringLiteral("drop");
                if (er >= lbGrooveRel)
                    return QStringLiteral("normal");
                return QString();
            };
            if (lbWas == false)
            {
                m_lbState = decide(bl);
                if (m_lbState.isEmpty() == false)
                    lbWhy = QStringLiteral("k%1:e%2").arg(qRound(k * 100.0)).arg(qRound(er * 100.0));
                // the kick comes on the NEXT bar line: R192's look-ahead (the smoothed kick) would turn
                // the break into a groove one bar early and the drop land a bar later - two changes
                // one bar apart. It waits for this bar; the switch comes on the line where the kick is.
                else if (decide(bl + 4).isEmpty() == false)
                    m_lbQuiet = bl + 4;
            }
            else if (kickBar(bl) == false && kickBar(bl + 4) == false)
            {
                lbWhy = QStringLiteral("gone");
                m_lbState.clear();
            }
        }
        if (lbWhy.isEmpty() == false)
        {
            if (m_lbStop == false && lbWhy != QStringLiteral("back"))
                m_lbFrom = beat;          // the engine's section starts here: the switch, or BLT's break again
            sectionChanged = true;
            m_engine->noteLoudBreak(m_lbState.isEmpty() ? QStringLiteral("off") : m_lbState, lbWhy);
        }
        if (m_lbState.isEmpty() == false)
            state = m_lbState;
        if (m_lbFrom > secStart && m_lbFrom <= beat)
            lbFrom = m_lbFrom;
        if (m_lbQuiet > beat && m_lbQuiet - beat <= 4 && m_lbState.isEmpty() && m_lbStop == false)
            kickAhead = -1.0;             // R192 waits for the switch's bar line (above)
    }
    if (m_markersManual)                        // R210_MANUAL_WINS
        kickAhead = -1.0;
    if (m_overrideState.isEmpty() == false)     // R199_OVERRIDE_WINS
    {
        kickAhead = -1.0;
        riser = 0.0;
        nextState.clear();
        beatsToNext = 0;
    }
    m_engine->setDropForced(m_overrideState == QStringLiteral("drop"));   // R361_DROP_FORCED
    m_engine->setPressHeld(m_overrideState);   // R475_PRESS_HELD: his pick ends with a press for another kind
    m_engine->setPressWas(m_r709Loud.isEmpty() ? m_analysedState : m_r709Loud);    // R479_BUILD_STROBE_4: the music's own section under it (the riser; TRACK_APP_ANSWERS_R709: the strobe lamps' rest)
    {   // R363_NEXT_DROP: the next drop flag ahead - a build flagged in parts leads into it all the way
        int nextDrop = -1;
        for (int i = 0; i < m_markers.count() && m_overrideState.isEmpty(); i++)
        {
            const QVariantMap mk = m_markers.at(i).toMap();
            const int mb = mk.value(QStringLiteral("beat")).toInt();
            if (mb > beat && mk.value(QStringLiteral("type")).toString() == QStringLiteral("drop")
                && (nextDrop < 0 || mb < nextDrop))
                nextDrop = mb;
        }
        if (r521Flag > 0 && nextDrop == r521Flag)   // R521_EARLYDROP_AHEAD: the drop that lands early
        {
            nextDrop = r521Pre ? r521Land : -1;
            for (int i = 0; i < m_markers.count() && r521Pre == false; i++)
            {
                const QVariantMap mk = m_markers.at(i).toMap();
                const int mb = mk.value(QStringLiteral("beat")).toInt();
                if (mb > r521Flag && mk.value(QStringLiteral("type")).toString() == QStringLiteral("drop")
                    && (nextDrop < 0 || mb < nextDrop))
                    nextDrop = mb;
            }
        }
        m_engine->setNextDropBeat(nextDrop);
        // R509_DRAMA_FLAGS: the track's drop starts, sorted - a drop flagged in parts is one drop
        QVector<QPair<int, bool> > flags;
        for (int i = 0; i < m_markers.count(); i++)
        {
            const QVariantMap mk = m_markers.at(i).toMap();
            flags.append(qMakePair(mk.value(QStringLiteral("beat")).toInt(),
                                   mk.value(QStringLiteral("type")).toString() == QStringLiteral("drop")));
        }
        std::sort(flags.begin(), flags.end());
        QVector<int> drops;
        for (int i = 0; i < flags.count(); i++)
            if (flags.at(i).second && (i == 0 || flags.at(i - 1).second == false))
                drops.append(flags.at(i).first);
        for (int i = 0; i < drops.count() && r521Land > 0; i++)   // R521_EARLYDROP_DRAMA: it lands early
            if (drops.at(i) == r521Flag)
                drops[i] = r521Land;
        m_engine->r509DramaFlags(drops);
    }
    int tickStart = secStart;                 // R236_LOOP_TICK_START
    if (m_loopTop > 0 && m_jumpTo < secStart && beat <= m_loopTop)
        tickStart = secStart > 32 ? secStart - 32 : 1 + (secStart - 1) % 4;
    // R295_DOWNBEAT_TICK_START: the first section starts on beat 1, its first
    // bar on 1 + m_downbeat - the engine counts every bar line from what it gets
    if (tickStart == 1 && m_downbeat > 0 && beat > m_downbeat)
        tickStart = 1 + m_downbeat;
    if (lbFrom > tickStart)                // R521_LOUDBREAK_TICK: the switch is the engine's section start
        tickStart = lbFrom;
    m_engine->setSectionStart(secStart);   // R475_COLMEM_REAL: the section's own start, before R236
    m_engine->tick(state, beat, tickStart, secEnd, en, se,
                   stateDivision(state), sectionChanged, nextState, beatsToNext,
                   engineBpm(), levelScale, kick, high,   // R301_ENGINE_BPM
                   turn, riser, hats, bass, kickAhead,
                   rawGapNow, rawQuietNow);   // R324_RAW_FILL

    if (sectionChanged)
        emit stateChanged();
    emit engineChanged();
}

void TrackManager::driveRole(int role, quint32 fid, qreal level, int division,
                             bool hard)
{
    if (fid == Function::invalidId())
    {
        stopRole(role);
        return;
    }

    level = qBound(0.0, level, 1.0);

    // already the right function: just ride its intensity, never restart it
    if (m_roleActive.value(role, Function::invalidId()) == fid)
    {
        Function *func = m_doc->function(fid);
        int attr = m_roleAttr.value(role, -1);
        if (func != nullptr && attr >= 0)
            func->adjustAttribute(level, attr);
        m_roleLevel.insert(role, level);
        return;
    }

    if (hard)
        stopRole(role);
    else
        beginFade(role);

    Function *func = m_doc->function(fid);
    if (func == nullptr)
        return;

    // Coming straight back to a function that is still fading out: keep
    // it running and just take it over again.
    if (m_fadeAttr.contains(fid))
    {
        func->releaseAttributeOverride(m_fadeAttr.take(fid));
        m_fadeLevel.remove(fid);
        m_roleActive.insert(role, fid);
        m_roleLevel.insert(role, level);
        m_roleAttr.insert(role,
            func->requestAttributeOverride(TRACK_INTENSITY_ATTR, level));
        return;
    }

    // The division goes in as an overrideDuration with tempo type Beats, so
    // Ableton Link stays the only clock: we change how long a step lasts,
    // never the timing source.
    if (division > 0)
        func->start(m_doc->masterTimer(), FunctionParent::track(), 0,
                    Function::defaultSpeed(), Function::defaultSpeed(),
                    uint(division), Function::Beats);
    else
        func->start(m_doc->masterTimer(), FunctionParent::track());

    m_roleActive.insert(role, fid);
    m_roleLevel.insert(role, level);
    m_roleAttr.insert(role,
        func->requestAttributeOverride(TRACK_INTENSITY_ATTR, level));
}

void TrackManager::stopRole(int role)
{
    quint32 fid = m_roleActive.value(role, Function::invalidId());
    if (fid == Function::invalidId())
        return;

    Function *func = m_doc->function(fid);
    if (func != nullptr)
    {
        int attr = m_roleAttr.value(role, -1);
        if (attr >= 0)
            func->releaseAttributeOverride(attr);
        func->stop(FunctionParent::master());
    }

    m_roleActive.remove(role);
    m_roleAttr.remove(role);
    m_roleLevel.remove(role);
}

void TrackManager::stopAllRoles()
{
    if (m_engine != nullptr)
        m_engine->release();

    foreach (int role, m_roleActive.keys())
        stopRole(role);

    foreach (quint32 fid, m_fadeAttr.keys())
    {
        Function *func = m_doc ? m_doc->function(fid) : nullptr;
        if (func != nullptr)
        {
            func->releaseAttributeOverride(m_fadeAttr.value(fid));
            func->stop(FunctionParent::master());
        }
    }
    m_fadeAttr.clear();
    m_fadeLevel.clear();
    m_movePick = Function::invalidId();
    emit engineChanged();
}

QString TrackManager::roleReport() const
{
    if (m_roleMode == false)
        return runningLook();

    QStringList parts;
    for (int role = 0; role < TRACK_ROLE_COUNT; role++)
    {
        quint32 fid = m_roleActive.value(role, Function::invalidId());
        if (fid == Function::invalidId())
            continue;
        Function *func = m_doc ? m_doc->function(fid) : nullptr;
        if (func != nullptr)
            parts << QString("%1: %2").arg(roleName(role)).arg(func->name());
    }

    return parts.isEmpty() ? tr("(nothing)") : parts.join("   ");
}

/*********************************************************************
 * Role persistence
 *********************************************************************/

void TrackManager::saveRoles()
{
    QStringList roles;
    for (int r = 0; r < m_roleFunctions.count(); r++)
    {
        QStringList ids;
        foreach (quint32 fid, m_roleFunctions.at(r))
            ids << QString::number(fid);
        roles << ids.join(',');
    }
    QSettings().setValue(SETTINGS_TRACK_ROLES, roles.join(';'));

    QStringList forced;
    QMapIterator<QString, quint32> fit(m_forcedRole);
    while (fit.hasNext())
    {
        fit.next();
        forced << QString("%1=%2").arg(fit.key()).arg(fit.value());
    }
    QSettings().setValue(SETTINGS_TRACK_FORCED, forced.join(';'));

    QSettings().setValue(SETTINGS_TRACK_ROLEOFF,
                         QStringList(m_roleOff.keys()).join(';'));
}

void TrackManager::loadRoles()
{
    QSettings settings;

    m_roleMode = settings.value(SETTINGS_TRACK_ROLEMODE, true).toBool();

    QString stored = settings.value(SETTINGS_TRACK_ROLES, QString()).toString();
    if (stored.isEmpty() == false)
    {
        QStringList roles = stored.split(';');
        for (int r = 0; r < roles.count() && r < m_roleFunctions.count(); r++)
        {
            m_roleFunctions[r].clear();
            foreach (QString id, roles.at(r).split(',', Qt::SkipEmptyParts))
                m_roleFunctions[r].append(id.toUInt());
        }
    }

    foreach (QString entry,
             settings.value(SETTINGS_TRACK_FORCED, QString()).toString()
                     .split(';', Qt::SkipEmptyParts))
    {
        QStringList parts = entry.split('=');
        if (parts.count() == 2)
            m_forcedRole.insert(parts.at(0), parts.at(1).toUInt());
    }

    foreach (QString key,
             settings.value(SETTINGS_TRACK_ROLEOFF, QString()).toString()
                     .split(';', Qt::SkipEmptyParts))
        m_roleOff.insert(key, true);
}

/*********************************************************************
 * Crossfade and activity
 *********************************************************************/

void TrackManager::beginFade(int role)
{
    quint32 fid = m_roleActive.value(role, Function::invalidId());
    if (fid == Function::invalidId())
        return;

    int attr = m_roleAttr.value(role, -1);
    if (attr < 0 || m_doc == nullptr || m_doc->function(fid) == nullptr)
    {
        stopRole(role);
        return;
    }

    // hand the running function over to the fade list; it keeps its
    // attribute override and gets stepped down beat by beat
    m_fadeAttr.insert(fid, attr);
    m_fadeLevel.insert(fid, m_roleLevel.value(role, 1.0));

    m_roleActive.remove(role);
    m_roleAttr.remove(role);
    m_roleLevel.remove(role);
}

void TrackManager::tickFades()
{
    if (m_fadeAttr.isEmpty() || m_doc == nullptr)
        return;

    const qreal step = 1.0 / 4.0;          // one bar from full to silent

    foreach (quint32 fid, m_fadeAttr.keys())
    {
        Function *func = m_doc->function(fid);
        int attr = m_fadeAttr.value(fid);
        qreal level = m_fadeLevel.value(fid, 0.0) - step;

        if (func == nullptr || level <= 0.0)
        {
            if (func != nullptr)
            {
                func->releaseAttributeOverride(attr);
                func->stop(FunctionParent::master());
            }
            m_fadeAttr.remove(fid);
            m_fadeLevel.remove(fid);
        }
        else
        {
            func->adjustAttribute(level, attr);
            m_fadeLevel.insert(fid, level);
        }
    }
}

QVariantList TrackManager::roleActivity() const
{
    QVariantList list;
    for (int role = 0; role < TRACK_ROLE_COUNT; role++)
        list.append(m_roleActive.contains(role));
    return list;
}

qreal TrackManager::sectionEnergy(int beat) const
{
    qreal best = -1.0;
    int bestBeat = -1;
    int nextBeat = -1;

    for (int i = 0; i < m_markers.count(); i++)
    {
        QVariantMap marker = m_markers.at(i).toMap();
        int mb = marker.value(QStringLiteral("beat")).toInt();
        if (mb <= beat && mb > bestBeat)
        {
            bestBeat = mb;
            best = marker.value(QStringLiteral("energy"), -1.0).toDouble();
        }
        if (mb > beat && (nextBeat < 0 || mb < nextBeat))
            nextBeat = mb;
    }

    // a flag without an energy: measure the section on the curves rather than
    // hand the engine a -1 (fillMarkerEnergies() normally gets there first)
    if (best < 0.0 && bestBeat > 0)
        best = curveEnergy(bestBeat, nextBeat > 0 ? nextBeat : (m_beatCount > 0 ? m_beatCount + 1 : beat + 1));

    return best;
}

/*********************************************************************
 * Look-ahead, link watchdog, marker feedback
 *********************************************************************/

bool TrackManager::linkStale() const { return m_linkStale; }

void TrackManager::nextSection(int beat, QString &state, int &beatsToNext) const
{
    state.clear();
    beatsToNext = 0;
    int best = -1;
    for (int i = 0; i < m_markers.count(); i++)
    {
        QVariantMap marker = m_markers.at(i).toMap();
        int mb = marker.value(QStringLiteral("beat")).toInt();
        if (mb > beat && (best < 0 || mb < best))
        {
            best = mb;
            state = marker.value(QStringLiteral("type")).toString();
        }
    }
    if (best > 0)
        beatsToNext = best - beat;
}

void TrackManager::sendMarkers(bool manual)
{
    m_nudgeSave.stop();                  // TRACK_APP_NUDGESAVE_R703: the whole set goes now, whatever was waiting
    if (m_testTrack)
        return;                          // R450_TT_NOCACHE: BLT never caches the made-up track
    // The operator moved a flag. Tell BLT, so the correction is cached with
    // the track and comes back right the next time it is played.
    QJsonArray arr;
    for (int i = 0; i < m_markers.count(); i++)
    {
        QVariantMap marker = m_markers.at(i).toMap();
        QJsonObject mo;
        mo.insert(QStringLiteral("beat"), marker.value(QStringLiteral("beat")).toInt());
        mo.insert(QStringLiteral("type"), marker.value(QStringLiteral("type")).toString());
        mo.insert(QStringLiteral("energy"), marker.value(QStringLiteral("energy"), -1.0).toDouble());
        if (marker.value(QStringLiteral("own")).toBool())
            mo.insert(QStringLiteral("own"), true);   // TRACK_APP_LIVEDECK_R702: comes back with the track
        arr.append(mo);
    }
    QJsonObject obj;
    obj.insert(QStringLiteral("evt"), QStringLiteral("markers"));
    obj.insert(QStringLiteral("title"), m_title);
    obj.insert(QStringLiteral("manual"), manual);
    obj.insert(QStringLiteral("markers"), arr);
    QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n";

    int wrote = 0;
    foreach (QTcpSocket *client, m_clients)
        if (client != nullptr && client->state() == QAbstractSocket::ConnectedState)
        {
            client->write(line);
            wrote++;
        }
    // TRACK_APP_FIX_R588 (#40): nobody to tell (the reader restarting, the link down) - his correction lives only
    // in the reader's cache, so it was gone the next time the track came. Kept (the latest per track) and sent
    // when a reader connects
    if (manual && m_title.isEmpty() == false)
    {
        if (wrote == 0)
        {
            if (m_r588Markers.count() >= 50 && m_r588Markers.contains(m_title) == false)
                m_r588Markers.erase(m_r588Markers.begin());
            m_r588Markers.insert(m_title, line);
        }
        else
            m_r588Markers.remove(m_title);
    }
}

/*********************************************************************
 * Marker editing and the second pass
 *
 * BLT analyses the track; QLC+ has the beat curves too, and the operator.
 * Flags the operator sets are the truth and go back to BLT's cache as
 * manual. Flags from a fresh analysis get a second pass here - snapped to
 * bars, too-short sections merged, drops and breaks checked against the
 * kick, missed drops added - and two thresholds that learn from every
 * correction the operator makes: what counts as a drop's kick, and as a
 * break's silence, for THIS room's music.
 *********************************************************************/

qreal TrackManager::kickMean(int fromBeat, int count, bool needHalf) const
{
    // mean kick 0..1 over [fromBeat, fromBeat + count), -1 without a curve
    if (m_kick.isEmpty())
        return -1.0;
    qreal sum = 0.0;
    int n = 0;
    for (int b = fromBeat; b < fromBeat + count; b++)
    {
        if (b < 1 || b - 1 >= m_kick.count())
            continue;
        sum += m_kick.at(b - 1).toInt() / 255.0;
        n++;
    }
    // half the window has to be there. A short curve used to average over
    // the one or two beats that were in range and invent a drop at the tail
    return n > 0 && (needHalf == false || n * 2 >= count) ? sum / n : -1.0;
}

qreal TrackManager::curveEnergy(int fromBeat, int toBeat) const
{
    // BLT's energy curve is min(display, low), smoothed over four beats and
    // averaged over the section; the same two curves arrive here as 0..255
    if (m_waveform.isEmpty() || m_low.isEmpty())
        return -1.0;
    qreal sum = 0.0;
    int n = 0;
    for (int b = fromBeat; b < toBeat; b++)
    {
        if (b < 1 || b - 1 >= m_waveform.count() || b - 1 >= m_low.count())
            continue;
        sum += qMin(m_waveform.at(b - 1).toInt(), m_low.at(b - 1).toInt()) / 255.0;
        n++;
    }
    return n > 0 ? sum / n : -1.0;
}

void TrackManager::fillMarkerEnergies(bool all)
{
    // A flag set by hand, added by the second pass or moved carries energy -1,
    // and -1 went back to BLT's cache as a correction, so it stayed -1 for
    // good: the engine then ran the section at the fader's energy alone, and
    // the waveform had no energy to show for it. Measure it here instead.
    if (m_waveform.isEmpty() || m_low.isEmpty() || m_markers.isEmpty())
        return;
    QList<int> order;
    for (int i = 0; i < m_markers.count(); i++)
        order.append(i);
    std::sort(order.begin(), order.end(), [this](int a, int b) {
        return m_markers.at(a).toMap().value(QStringLiteral("beat")).toInt()
             < m_markers.at(b).toMap().value(QStringLiteral("beat")).toInt(); });
    int total = m_beatCount > 0 ? m_beatCount : m_waveform.count();
    for (int k = 0; k < order.count(); k++)
    {
        QVariantMap mk = m_markers.at(order.at(k)).toMap();
        if (all == false && mk.value(QStringLiteral("energy"), -1.0).toDouble() >= 0.0)
            continue;
        int from = mk.value(QStringLiteral("beat")).toInt();
        int to = k + 1 < order.count()
               ? m_markers.at(order.at(k + 1)).toMap().value(QStringLiteral("beat")).toInt()
               : total + 1;
        // a last flag on the last beat: an empty span would say 0, a dead outro
        qreal e = curveEnergy(from, qMax(to, from + 1));
        if (e < 0.0)
            continue;
        mk.insert(QStringLiteral("energy"), e);
        m_markers.replace(order.at(k), mk);
    }
}

static int tmSnapBar(int beat)
{
    // the nearest bar line (beats count from 1)
    int bar = (beat - 1 + 2) / 4;
    return qMax(1, bar * 4 + 1);
}

int TrackManager::snapBar(int beat) const
{
    // DOWNBEAT_R104_SNAP: the nearest bar line of THIS track - its first bar
    // starts on beat m_downbeat + 1. The beats before it (the pickup) go to
    // beat 1 when that is nearer, so the first flag stays where it is.
    const int shifted = tmSnapBar(qMax(1, beat - m_downbeat)) + m_downbeat;
    return (m_downbeat > 0 && beat - 1 < shifted - beat) ? 1 : shifted;
}

bool TrackManager::refineMarkers()
{
    if (m_beatCount < 64 || m_kick.isEmpty())
        return false;

    struct Flag { int beat; QString type; qreal energy; };
    QList<Flag> flags;
    bool changed = false;
    for (int i = 0; i < m_markers.count(); i++)
    {
        QVariantMap mk = m_markers.at(i).toMap();
        Flag f;
        // snapping rounds up, so the last flag can land past the end -
        // nextSection() then reports a section that never arrives
        f.beat = qBound(1, snapBar(mk.value(QStringLiteral("beat")).toInt()), m_beatCount);   // DOWNBEAT_R104_REFINE
        f.type = mk.value(QStringLiteral("type")).toString();
        f.energy = mk.value(QStringLiteral("energy"), -1.0).toDouble();
        if (f.type.isEmpty())
        {
            // only the rewrite at the end makes this stick, and that is
            // skipped when nothing else changed
            f.type = QStringLiteral("normal");
            changed = true;
        }
        flags.append(f);
    }
    std::sort(flags.begin(), flags.end(), [](const Flag &a, const Flag &b) { return a.beat < b.beat; });

    QStringList notes;                  // changed now lives above the loop

    // 1. sections shorter than four bars are noise: the later flag goes,
    //    unless it is a drop landing after a build (that is the point)
    for (int i = 1; i < flags.count(); i++)
    {
        // the drop-after-build exemption needs the drop to be somewhere
        // else: two flags on the same beat make a section of zero length
        if (flags.at(i).beat - flags.at(i - 1).beat < 16
            && !(flags.at(i).beat > flags.at(i - 1).beat
                 && flags.at(i).type == QStringLiteral("drop")
                 && flags.at(i - 1).type == QStringLiteral("build")))
        {
            notes << QString("merged %1@%2").arg(flags.at(i).type).arg(flags.at(i).beat);
            flags.removeAt(i);
            i--;
            changed = true;
        }
    }

    // 2. what the kick says about each flag
    for (int i = 0; i < flags.count(); i++)
    {
        int end = i + 1 < flags.count() ? flags.at(i + 1).beat : m_beatCount + 1;
        int len = qMin(8, end - flags.at(i).beat);
        qreal k = kickMean(flags.at(i).beat, qMax(1, len));
        if (k < 0.0)
            continue;
        QString was = flags.at(i).type;
        // A DRIVE is demoted on the same evidence as a drop. Analysis version
        // 7 renames the roughly half of BLT's drops that never earned the name
        // to "drive" (qlc_shared_functions.clj: 996 -> 525 drops + 471 drives),
        // and a drive is played nearly as hot: its star ceiling sits halfway
        // between a groove's and a drop's. Before version 7 those same
        // sections arrived here as "drop" and a kick well under the room's
        // drop threshold demoted them to a plain groove. Without this word
        // the upgrade would quietly take that net away from every one of
        // them. Nothing else changes: promotion still wants "normal", because
        // a drive is the analysis saying it looked for a build and found
        // none, and that is not ours to overrule from the kick alone.
        if ((was == QStringLiteral("drop") || was == QStringLiteral("drive"))
            && k < m_dropKick * 0.6)
            flags[i].type = QStringLiteral("normal");
        else if (was == QStringLiteral("break") && k > qMax(0.6, m_breakKick * 2.0))
            flags[i].type = QStringLiteral("normal");
        else if (was == QStringLiteral("normal") && k >= m_dropKick && i > 0
                 && (flags.at(i - 1).type == QStringLiteral("break") || flags.at(i - 1).type == QStringLiteral("build")))
            flags[i].type = QStringLiteral("drop");
        if (flags.at(i).type != was)
        {
            notes << QString("%1@%2 -> %3").arg(was).arg(flags.at(i).beat).arg(flags.at(i).type);
            changed = true;
        }
    }

    // 3. a drop the analysis missed: two bars without a kick, then two bars
    //    of kick, on a bar line, and no flag within two bars of it
    for (int b = 17 + m_downbeat; b + 16 <= m_beatCount + 1; b += 4)     // R210_STEP3_END DOWNBEAT_R104_STEP3
    {
        // R194_STEP3: "two bars without a kick" is BOTH bars - the two-bar
        // mean let a one-bar fill pass; and the four-bar minimum step 1
        // enforces holds here too, or the next load deletes what this added
        qreal before = qMax(kickMean(b - 8, 4), kickMean(b - 4, 4));
        qreal after = kickMean(b, 8);
        if (before < 0.0 || after < 0.0 || before >= m_breakKick || after < m_dropKick)
            continue;
        bool nearby = false;             // near is a macro in windows.h
        foreach (const Flag &f, flags)
            if (qAbs(f.beat - b) < 16)
                nearby = true;
        if (nearby)
            continue;
        // -1 is the SENTINEL for "measure me": fillMarkerEnergies() reads the
        // real value off the curves (curveEnergy) once the flags are in. Do
        // not guess one here - the ordering in handleTrack() is what let
        // these -1s survive into the cache, and that is fixed there.
        Flag drop;
        drop.beat = b;
        drop.type = QStringLiteral("drop");
        drop.energy = -1.0;
        flags.append(drop);
        // and the break that led into it, if none is flagged
        int start = b;
        while (start - 4 >= 1 && kickMean(start - 4, 4) >= 0.0 && kickMean(start - 4, 4) < m_breakKick)
            start -= 4;
        // R194_STEP3_BREAK: a break or a build leads in - a drop or a drive
        // there did not, and left drop -> drop; and the inserted break keeps
        // four bars itself, and four bars after the flag before it
        bool hasBreak = false;
        foreach (const Flag &f, flags)
            if (f.beat == start                    // anything already there
                || (f.beat >= start - 8 && f.beat < b
                    && (f.type == QStringLiteral("break") || f.type == QStringLiteral("build")))
                || (f.beat < start && start - f.beat < 16)
                // R195_STEP3_AFTER: nor a flag under four bars AFTER it - the
                // walk back can pass over one, and the next load deleted it
                || (f.beat > start && f.beat < b && f.beat - start < 16))
                hasBreak = true;
        if (hasBreak == false && b - start >= 16)
        {
            Flag brk;
            brk.beat = start;
            brk.type = QStringLiteral("break");
            brk.energy = -1.0;          // measured by fillMarkerEnergies()
            flags.append(brk);
        }
        std::sort(flags.begin(), flags.end(), [](const Flag &x, const Flag &y) { return x.beat < y.beat; });
        notes << QString("drop added @%1").arg(b);
        changed = true;
    }

    // snapping alone counts as a change only if a beat moved
    if (changed == false)
    {
        for (int i = 0; i < flags.count() && i < m_markers.count(); i++)
            if (flags.at(i).beat != m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt())
                changed = true;
    }
    if (changed == false)
        return false;

    m_markers.clear();
    foreach (const Flag &f, flags)
    {
        QVariantMap mk;
        mk.insert(QStringLiteral("beat"), f.beat);
        mk.insert(QStringLiteral("type"), f.type);
        mk.insert(QStringLiteral("energy"), f.energy);
        m_markers.append(mk);
    }
    qDebug() << "[TrackManager] second pass:" << notes.join(", ");
    emit markersChanged();
    return true;
}

int TrackManager::addMarker(int beat, QString type, bool exact)
{
    if (m_beatCount <= 0 || stateNames().contains(type) == false)
        return 0;
    beat = qBound(1, exact ? beat : snapBar(beat), m_beatCount);   // DOWNBEAT_R104_ADD

    // a flag already on this bar takes the new type instead
    for (int i = 0; i < m_markers.count(); i++)
    {
        // DOWNBEAT_R104_SAMEBAR: on this bar, not only on this beat - a hand
        // flag from before the track's own bar lines sits 1-3 beats off them
        const int there = m_markers.at(i).toMap().value(QStringLiteral("beat")).toInt();
        if ((exact ? there : snapBar(there)) == beat)   // TRACK_APP_LIVEDECK_R702: exact - on this very beat
        {
            setMarkerType(i, type);
            return there;
        }
    }

    pushUndo(QStringLiteral("+ ") + type.toUpper() + QStringLiteral(" \u00B7 ") + flagPlace(beat));
    QVariantMap mk;
    mk.insert(QStringLiteral("beat"), beat);
    mk.insert(QStringLiteral("type"), type);
    mk.insert(QStringLiteral("energy"), -1.0);
    mk.insert(QStringLiteral("own"), true);     // TRACK_APP_LIVEDECK_R702: his, not the analysis' - BLT keeps it with the flag
    m_markers.append(mk);
    learnFromFlag(type, beat, true);
    markersEdited();
    return beat;
}

void TrackManager::removeMarker(int index)
{
    if (index < 0 || index >= m_markers.count())
        return;
    QVariantMap mk = m_markers.at(index).toMap();
    pushUndo(QStringLiteral("\u2212 ") + mk.value(QStringLiteral("type")).toString().toUpper()
             + QStringLiteral(" \u00B7 ") + flagPlace(mk.value(QStringLiteral("beat")).toInt()));
    learnFromFlag(mk.value(QStringLiteral("type")).toString(), mk.value(QStringLiteral("beat")).toInt(), false);
    m_markers.removeAt(index);
    markersEdited();
}

void TrackManager::setMarkerType(int index, QString type)
{
    if (index < 0 || index >= m_markers.count() || stateNames().contains(type) == false)
        return;
    QVariantMap mk = m_markers.at(index).toMap();
    if (mk.value(QStringLiteral("type")).toString() == type)
        return;
    const QString oldType = mk.value(QStringLiteral("type")).toString();     // R210_RELABEL_LESSON
    pushUndo(oldType.toUpper() + QStringLiteral(" \u2192 ") + type.toUpper()
             + QStringLiteral(" \u00B7 ") + flagPlace(mk.value(QStringLiteral("beat")).toInt()));
    const bool sameKick = (oldType == QStringLiteral("drop")
                           && (type == QStringLiteral("drive") || type == QStringLiteral("build")))
                       || (oldType == QStringLiteral("break") && type == QStringLiteral("build"));
    if (sameKick == false)
        learnFromFlag(oldType, mk.value(QStringLiteral("beat")).toInt(), false);
    mk.insert(QStringLiteral("type"), type);
    mk.insert(QStringLiteral("own"), true);     // TRACK_APP_LIVEDECK_R702
    m_markers.replace(index, mk);
    learnFromFlag(type, mk.value(QStringLiteral("beat")).toInt(), true);
    markersEdited();
}

void TrackManager::markersEdited()
{
    m_markersManual = true;
    m_nudgeBeat = -1;                    // the next tap on an arrow is its own undo step
    fillMarkerEnergies(true);            // a flag came or went: the neighbours' spans moved too
    emit markersChanged();
    // updateState() already runs the engine when the edit changed the state
    // (applyLook -> runEngine(true)); a second call drew the section's
    // programme and accent twice on one beat (R172_ONE_ENGINE_CALL)
    const QString stateBefore = m_analysedState;
    updateState();
    const bool engineRan = m_analysedState != stateBefore && m_overrideState.isEmpty()
                        && m_loopTop <= 0;   // R236_LOOP_EDIT
    if (m_autoRun && m_roleMode && engineRan == false)
    {
        m_lastEngineBeat = -1;
        runEngine(false);                // R198_EDIT_NO_RESTART: new bounds, same section
    }
    sendMarkers(true);                   // BLT keeps it as a hand-made correction
}

void TrackManager::learnFromFlag(const QString &type, int beat, bool added)
{
    if (m_testTrack)
        return;                          // R450_TT_NOLEARN: its flags teach nothing
    // The operator is the teacher. A drop they add at a soft kick lowers
    // what the second pass demands of a drop; a drop they delete at a hard
    // kick raises it. Breaks the other way round. Small steps, remembered.
    // whatever is in range: a flag two bars from the end still teaches us
    qreal k = kickMean(beat, 8, false);
    if (k < 0.0)
        return;
    const qreal rate = 0.2;
    if (type == QStringLiteral("drop"))
    {
        if (added && k < m_dropKick)
            m_dropKick = m_dropKick * (1.0 - rate) + k * rate;
        else if (added == false && k > m_dropKick)
            m_dropKick = m_dropKick * (1.0 - rate) + k * rate;
    }
    else if (type == QStringLiteral("break"))
    {
        if (added && k > m_breakKick)
            m_breakKick = m_breakKick * (1.0 - rate) + k * rate;
        else if (added == false && k < m_breakKick)
            m_breakKick = m_breakKick * (1.0 - rate) + k * rate;
    }
    m_dropKick = qBound(0.30, m_dropKick, 0.90);
    m_breakKick = qBound(0.05, m_breakKick, qMin(0.50, m_dropKick - 0.10));
    QSettings settings;
    settings.setValue(SETTINGS_TRACK_DROPKICK, m_dropKick);
    settings.setValue(SETTINGS_TRACK_BREAKKICK, m_breakKick);
    qDebug() << "[TrackManager] learned: drop kick" << m_dropKick << "break kick" << m_breakKick;
}

bool TrackManager::markersManual() const { return m_markersManual; }

/*********************************************************************
 * Undo, the mix, the next track, the cache editor, generic events
 *********************************************************************/

void TrackManager::pushUndo(const QString &what)
{
    // a snapshot of the flags and the two learned thresholds, so an undo
    // takes the lesson back with the flag
    QVariantMap snap;
    snap.insert(QStringLiteral("markers"), m_markers);
    snap.insert(QStringLiteral("drop"), m_dropKick);
    snap.insert(QStringLiteral("break"), m_breakKick);
    // and whether this was a hand-made set at all: undoing the one edit that
    // made it manual has to make it automatic again, or BLT caches it as a
    // correction and the second pass never runs for this track again
    snap.insert(QStringLiteral("manual"), m_markersManual);
    snap.insert(QStringLiteral("what"), what);    // TRACK_APP_LIVEDECK_R702: said on the UNDO button
    m_undo.append(snap);
    while (m_undo.count() > 30)
        m_undo.removeFirst();
}

// R526_AI_FUNCS (runde 526): SETUP > ADVANCED's TRACK ANALYSIS row (mockup approved 11-01)
bool TrackManager::aiSections() const
{
    return QSettings().value(QStringLiteral("trackengine/ai-sections"), true).toBool();
}

void TrackManager::setAiSections(bool on)
{
    if (on == aiSections())
        return;
    QSettings().setValue(QStringLiteral("trackengine/ai-sections"), on);
    emit aiChanged();
    aiReapply();
}

bool TrackManager::aiDetails() const
{
    return QSettings().value(QStringLiteral("trackengine/ai-details"), false).toBool();
}

void TrackManager::setAiDetails(bool on)
{
    if (on == aiDetails())
        return;
    QSettings().setValue(QStringLiteral("trackengine/ai-details"), on);
    emit aiChanged();
    aiReapply();
}

// the track that plays now, read again as BLT sent it - the flags (and the events) follow the switch at
// once; the same title is a resend, so the song's place and the engine are kept (R187), and flags set
// by hand stay (R213)
void TrackManager::aiReapply()
{
    if (m_aiTrackObj.isEmpty() || m_title.isEmpty()
        || m_aiTrackObj.value(QStringLiteral("title")).toString() != m_title)
        return;
    QJsonObject again = m_aiTrackObj;
    again.insert(QStringLiteral("reread"), true);   // R544_AI_CALL_RESEND: deck stopped or not
    handleTrack(again);
}

bool TrackManager::canUndoMarkers() const { return m_undo.isEmpty() == false; }
int TrackManager::flagUndoCount() const { return m_undo.count(); }

QString TrackManager::flagUndoText() const
{
    return m_undo.isEmpty() ? QString() : m_undo.last().value(QStringLiteral("what")).toString();
}

void TrackManager::undoMarkers()
{
    if (m_undo.isEmpty())
        return;
    QVariantMap snap = m_undo.takeLast();
    m_markers = snap.value(QStringLiteral("markers")).toList();
    m_dropKick = snap.value(QStringLiteral("drop"), m_dropKick).toDouble();
    m_breakKick = snap.value(QStringLiteral("break"), m_breakKick).toDouble();
    QSettings settings;
    settings.setValue(SETTINGS_TRACK_DROPKICK, m_dropKick);
    settings.setValue(SETTINGS_TRACK_BREAKKICK, m_breakKick);
    m_markersManual = snap.value(QStringLiteral("manual"), true).toBool();
    m_nudgeBeat = -1;
    fillMarkerEnergies(false);
    emit markersChanged();
    const QString stateBefore = m_analysedState;     // R172_ONE_ENGINE_CALL_UNDO
    updateState();
    const bool engineRan = m_analysedState != stateBefore && m_overrideState.isEmpty()
                        && m_loopTop <= 0;   // R236_LOOP_UNDO
    if (m_autoRun && m_roleMode && engineRan == false)
    {
        m_lastEngineBeat = -1;
        runEngine(false);                // R198_UNDO_NO_RESTART
    }
    sendMarkers(m_markersManual);
}

void TrackManager::sendEvent(const QJsonObject &obj)
{
    nudgeDone();                         // TRACK_APP_NUDGESAVE_R703: in the order he did it
    QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n";
    foreach (QTcpSocket *client, m_clients)
        if (client != nullptr && client->state() == QAbstractSocket::ConnectedState)
            client->write(line);
}

bool TrackManager::mixing() const { return m_mixing; }
QString TrackManager::nextTitle() const { return m_nextTitle; }
QVariantList TrackManager::nextMarkers() const { return m_nextMarkers; }

int TrackManager::nextFirstDrop() const
{
    // the bar the next track's first drop lands on, or 0
    int best = 0;
    foreach (const QVariant &v, m_nextMarkers)
    {
        QVariantMap mk = v.toMap();
        if (mk.value(QStringLiteral("type")).toString() == QStringLiteral("drop"))
        {
            int beat = mk.value(QStringLiteral("beat")).toInt();
            if (best == 0 || beat < best)
                best = beat;
        }
    }
    return best > 0 ? (best - 1) / 4 + 1 : 0;
}

QVariantList TrackManager::cacheList() const { return m_cacheList; }

void TrackManager::requestCache()
{
    QJsonObject obj;
    obj.insert(QStringLiteral("evt"), QStringLiteral("cache-list"));
    sendEvent(obj);
}

void TrackManager::forgetTrack(QString title)
{
    if (m_engine && title.isEmpty() == false)
        m_engine->forgetTrackMemory(title);   // R439_TRACK_MEMORY
    QJsonObject obj;
    obj.insert(QStringLiteral("evt"), QStringLiteral("cache-forget"));
    obj.insert(QStringLiteral("title"), title);
    sendEvent(obj);
}

void TrackManager::forgetAutomatic()
{
    QJsonObject obj;
    obj.insert(QStringLiteral("evt"), QStringLiteral("cache-forget-auto"));
    sendEvent(obj);
}

void TrackManager::handleExtra(const QString &evt, const QJsonObject &obj)
{
    if (evt == QStringLiteral("mix-profile"))
    {
        if (m_engine != nullptr)
            m_engine->setIncomingProfile(obj.value("title").toString(),
                obj.value("state").toString(), obj.value("energy").toDouble(-1.0));
    }
    else if (evt == QStringLiteral("mix"))
    {
        // two decks on air: a transition. The engine holds colour and calm.
        bool mixing = obj.value(QStringLiteral("mixing")).toBool(false);
        if (mixing != m_mixing)
        {
            m_mixing = mixing;
            if (m_engine != nullptr)
                m_engine->setMixing(mixing);
            emit mixChanged();
        }
    }
    else if (evt == QStringLiteral("next"))
    {
        // what is loaded on the other deck, analysed ahead of time
        m_nextTitle = obj.value(QStringLiteral("title")).toString();
        if (m_engine != nullptr)
            m_engine->setNextKey(obj.value(QStringLiteral("key")).toString());
        m_nextMarkers.clear();
        // R525_AI_NEXT: the learnt sections for the preview too, as handleTrack picks them
        const bool nextAi = obj.value(QStringLiteral("markersAi")).toArray().count() >= 2
            && QSettings().value(QStringLiteral("trackengine/ai-sections"), true).toBool();
        QJsonArray mk = obj.value(nextAi ? QStringLiteral("markersAi") : QStringLiteral("markers")).toArray();
        for (int i = 0; i < mk.count(); i++)
        {
            QJsonObject mo = mk.at(i).toObject();
            QVariantMap marker;
            marker.insert(QStringLiteral("beat"), mo.value(QStringLiteral("beat")).toInt());
            marker.insert(QStringLiteral("type"), mo.value(QStringLiteral("type")).toString());
            marker.insert(QStringLiteral("energy"), mo.value(QStringLiteral("energy")).toDouble(-1.0));
            m_nextMarkers.append(marker);
        }
        if (m_nextTitle == m_title)
        {
            m_nextTitle.clear();         // it is this track, not the next
            m_nextMarkers.clear();       // ... so these are not its flags either
            if (m_engine != nullptr) m_engine->setNextKey(QString());
        }
        emit mixChanged();
    }
    else if (evt == QStringLiteral("cache"))
    {
        m_cacheList.clear();
        QJsonArray tracks = obj.value(QStringLiteral("tracks")).toArray();
        for (int i = 0; i < tracks.count(); i++)
        {
            QJsonObject t = tracks.at(i).toObject();
            QVariantMap row;
            row.insert(QStringLiteral("title"), t.value(QStringLiteral("title")).toString());
            row.insert(QStringLiteral("flags"), t.value(QStringLiteral("flags")).toInt());
            row.insert(QStringLiteral("manual"), t.value(QStringLiteral("manual")).toBool(false));
            row.insert(QStringLiteral("version"), t.value(QStringLiteral("version")).toInt());
            // epoch ms - a track's play time, 0 for an entry from before BLT
            // kept one. qint64, not int: 2026 in milliseconds does not fit.
            row.insert(QStringLiteral("playedAt"),
                       qint64(t.value(QStringLiteral("played-at")).toDouble(0.0)));
            m_cacheList.append(row);
        }
        m_cacheSerial++;                 // TRACK_APP_CACHE_PHONE_R572
        emit cacheChanged();
    }
}

#if defined(Q_OS_WIN)
/* R517_BLT_NATIVE_IMPL (runde 517): is Beat Link Trigger running - asked of Windows itself, not of
 * tasklist. The programs (Beat Link Trigger.exe), then the visible top-level windows' titles (a java
 * launch, or BLT waiting for the desk: "No DJ Link Devices Found Yet..."). At the file's end on purpose:
 * <windows.h> defines macros (near, far, small, interface ...) that nothing after it may meet. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>

static bool r517BltName(const QString &text)
{
    const QString t = text.toLower();
    return t.contains(QLatin1String("beat link trigger")) || t.contains(QLatin1String("beat-link-trigger"))
        || t.contains(QLatin1String("beatlinktrigger")) || t.contains(QLatin1String("no dj link devices found"));
}

static BOOL CALLBACK r517BltWindow(HWND window, LPARAM found)
{
    if (IsWindowVisible(window) == FALSE)
        return TRUE;
    wchar_t title[256] = { 0 };
    if (GetWindowTextW(window, title, 256) <= 0)
        return TRUE;
    if (r517BltName(QString::fromWCharArray(title)) == false)
        return TRUE;
    *reinterpret_cast<bool *>(found) = true;
    return FALSE;                        // found: no more windows
}

static bool r517BltSeenNative()
{
    bool seen = false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32W entry;
        ZeroMemory(&entry, sizeof(entry));
        entry.dwSize = sizeof(entry);
        for (BOOL more = Process32FirstW(snap, &entry); more != FALSE && seen == false; more = Process32NextW(snap, &entry))
            seen = r517BltName(QString::fromWCharArray(entry.szExeFile));
        CloseHandle(snap);
    }
    if (seen == false)
        EnumWindows(r517BltWindow, reinterpret_cast<LPARAM>(&seen));
    return seen;
}
#endif

// TRACK_APP_MIDIHEAL_R599: WM_DEVICECHANGE reaches every top-level window (DBT_DEVNODES_CHANGED needs no
// registration). Only seen and passed on - never eaten, nothing done inside the window procedure
#if defined(Q_OS_WIN)
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <qt_windows.h>
namespace {
class R599DevFilter : public QAbstractNativeEventFilter
{
public:
    std::function<void()> m_hit;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *) override
#else
    bool nativeEventFilter(const QByteArray &, void *message, long *) override
#endif
    {
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg != nullptr && msg->message == WM_DEVICECHANGE && m_hit)
            m_hit();
        return false;
    }
};
}

void r599InstallDevFilter(std::function<void()> hit)
{
    static R599DevFilter *filter = nullptr;
    if (filter != nullptr || QCoreApplication::instance() == nullptr)
        return;
    filter = new R599DevFilter;
    filter->m_hit = hit;
    QCoreApplication::instance()->installNativeEventFilter(filter);
}
#else
void r599InstallDevFilter(std::function<void()>)
{
}
#endif

/* ------------------------------------------------ TRACK_APP_OWNMIDI_R623: TRACK's own MIDI input, the show's side */

#define R623_BASE 1000                   // its ports are "universes" 1000 + Windows' place for them: never QLC+'s

bool TrackManager::r623Active() const
{
    // the TRACK app on Windows (or the test's stand-in). QLC_TRACK_OLDMIDI=1: QLC+'s MIDI plugin, as before R623
    static const bool old = qEnvironmentVariableIsSet("QLC_TRACK_OLDMIDI");
    return old == false && trackAppObject() != nullptr && r623::available();
}

QString TrackManager::r623Name(quint32 universe) const
{
    const int k = int(universe) - R623_BASE;
    return k >= 0 && k < m_r623Names.count() && m_r623States.at(k) >= 0 ? m_r623Names.at(k) : QString();
}

QString TrackManager::r623MapSource(const MidiMap &m) const
{
    // a row of the MIDI list: the control, and the controller it was learned on - there or not
    QString text = midiSource(quint32(R623_BASE + 63), m.channel, false);
    if (m.device.isEmpty())
        return text;
    const bool there = r594MidiBase(r623Name(m.universe)) == r594MidiBase(m.device);
    return text + midiDot() + m.device + (there ? QString() : QStringLiteral(" (not connected)"));
}

void TrackManager::r599Hook()
{
    if (m_r599Filter)
        return;
    m_r599Filter = true;
    m_r599DevTimer.setSingleShot(true);
    connect(&m_r599DevTimer, &QTimer::timeout, this, &TrackManager::r599DevSettle);
    QPointer<TrackManager> self(this);
    r599InstallDevFilter([self]() {
        if (self.isNull() == false)
            QMetaObject::invokeMethod(self.data(), [self]() {
                if (self.isNull() == false)
                    self->r599DevChanged();
            }, Qt::QueuedConnection);
    });
}

void TrackManager::r623Tick()
{
    if (m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return;
    r599Hook();
    // QLC+'s own MIDI patch lets go of the controller: Windows gives a MIDI input to one opener at a time, and the
    // show's patch had it from the moment the show loaded. (Nothing is written to the show: the patch is gone for
    // this run only.) A show loaded later brings its patch back - looked at every time
    InputOutputMap *io = m_doc->inputOutputMap();
    for (quint32 u = 0; u < io->universesCount(); u++)
    {
        InputPatch *ip = io->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
            continue;
        if (ip->pluginName() != QLatin1String("MIDI"))
        {
            m_r623Qlc.remove(u);         // another plugin's input stands here now: its own
            continue;
        }
        const QString name = ip->inputName();
        io->setInputPatch(u, QStringLiteral("None"), QString(), QLCIOPlugin::invalidLine());
        // ... and what the controller sends is handed on to this universe (r623Drain): a Virtual Console widget
        // on one of its controls reacts as it did. TRACK_APP_VCHANDON_R624: whatever name the patch had - a show
        // saves it by place ("None", line 1), and the controller is the one TRACK has open
        m_r623Qlc.insert(u);
        if (m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("own:unpatched:u%1:%2").arg(u + 1).arg(name));
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_r623Started == false)
    {
        m_r623Started = true;
        m_midiPatchTimer.setInterval(2000);
        if (m_midiOwnU >= 0)
            midiOwnReset();
        m_midiOwnU = -1;
        m_midiOwnName.clear();
        if (m_engine != nullptr)
            m_engine->noteMidi(QStringLiteral("own:start:%1:%2:midisrv-%3")
                               .arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion(),
                                    QString::fromStdWString(r623::service())));
        // Windows' threads say "look" - the look itself is here, on the show's thread
        r623::start([this]() { QMetaObject::invokeMethod(this, "r623Drain", Qt::QueuedConnection); });
        r623::askUsb();
        m_r623UsbMs = now;
    }
    r623Drain();
    // no controller: the USB bus is read again once a minute - it tells a pulled cable from a missing driver
    if (m_r623Ok == false && now - m_r623UsbMs >= 60000)
    {
        m_r623UsbMs = now;
        r623::askUsb();
    }
}

void TrackManager::r623Drain()
{
    if (m_r623Started == false || m_engine == nullptr)
        return;
    if (r623::serial() != m_r623Serial)
        r623Sync();
    const std::vector<r623::Msg> msgs = r623::take();
    bool first = false;
    for (const r623::Msg &m : msgs)
    {
        // QLC+'s own numbers (midiprotocol.cpp, OMNI): what was learned through its plugin means the same here
        const int cmd = m.status & 0xF0;
        quint32 channel = 0;
        int data = 0;
        if (cmd == 0x80)      { channel = 128 + m.d1; data = 0; }
        else if (cmd == 0x90) { channel = 128 + m.d1; data = m.d2; }
        else if (cmd == 0xA0) { channel = 256 + m.d1; data = m.d2; }
        else if (cmd == 0xB0) { channel = m.d1;       data = m.d2; }
        else if (cmd == 0xC0) { channel = 384 + m.d1; data = 127; }
        else if (cmd == 0xD0) { channel = 512;        data = m.d1; }
        else if (cmd == 0xE0) { channel = 513;        data = -1; }
        else
            continue;
        const int value = data < 0 ? ((int(m.d2) << 1) | ((int(m.d1) >> 6) & 1)) : (data == 127 ? 255 : data << 1);
        channel |= quint32(m.status & 0x0F) << 12;
        if (m.port >= m_r623Names.count())
            r623Sync();                  // a port opened this instant
        if (m.port < 0 || m.port >= m_r623Names.count())
            continue;
        if (m_r623Heard.at(m.port) == false)
        {
            m_r623Heard[m.port] = true;
            first = true;
            m_engine->noteMidi(QStringLiteral("own:first:%1:%2").arg(m_r623Names.at(m.port)).arg(channel));
        }
        midiInput(quint32(R623_BASE + m.port), channel, uchar(value), QString());
        // the universe the show's own MIDI patch stood on hears its controller as before (QLC+'s Virtual Console)
        if (m_r623Qlc.isEmpty() == false && m_doc != nullptr && m_doc->inputOutputMap() != nullptr)
            for (auto it = m_r623Qlc.constBegin(); it != m_r623Qlc.constEnd(); ++it)   // TRACK_APP_VCHANDON_R624
                emit m_doc->inputOutputMap()->inputValueChanged(*it, channel, uchar(value), QString());
    }
    if (first)
        r623Sync();
}

static QString r623UsbHint(const QString &usb)
{
    // "akai:<what is there> | remembered-not-connected:N | usb-audio:<...>" (r623::usb)
    if (usb.startsWith(QLatin1String("akai:")) == false)
        return QString();
    const QString akai = usb.mid(5).section(QStringLiteral(" | "), 0, 0);
    if (akai == QLatin1String("none"))
        return QStringLiteral("USB: no AKAI controller connected (cable, USB port or its power?)");
    const int at = akai.indexOf(QLatin1String(" PROBLEM "));
    if (at >= 0)
        return QStringLiteral("USB sees the AKAI, Windows reports problem %1 with it")
               .arg(akai.mid(at + 9).section(QLatin1Char(';'), 0, 0).trimmed());
    return QStringLiteral("USB sees the AKAI, but Windows gives it no MIDI port (driver / Windows MIDI service)");
}

void TrackManager::r623Sync()
{
    m_r623Serial = r623::serial();
    const std::vector<r623::Port> ports = r623::ports();
    QStringList names, bases, said, listed, hear, fail;
    QVector<int> states;
    bool any = false;                    // a controller in Windows' list
    for (int k = 0; k < int(ports.size()); k++)
    {
        const r623::Port &p = ports[size_t(k)];
        const QString name = QString::fromStdWString(p.name);
        const int state = p.present ? p.state : -1;
        names << name;
        bases << r594MidiBase(name);
        states << state;
        if (k >= m_r623Heard.count())
            m_r623Heard << false;
        if (state != 1)
        {
            m_r623Heard[k] = false;
            // it was open and is not (pulled out, a hub asleep): a pad it held never sends its release (R588)
            if (k < m_r623States.count() && m_r623States.at(k) == 1)
                for (MidiMap &m : m_midiMaps)
                    if (m.armed && m.universe == quint32(R623_BASE + k))
                        midiRelease(m);
        }
        if (state < 0)
            continue;
        listed << name;
        said << name + (state == 1 ? QStringLiteral(":open") : state == 2 ? QStringLiteral(":refused-%1").arg(p.err)
                                                                          : QStringLiteral(":closed"));
        // a virtual port is a controller only once it has spoken
        if (p.virt && m_r623Heard.at(k) == false)
            continue;
        any = true;
        if (state == 1)
            hear << name + (m_r623Heard.at(k) ? QString() : QStringLiteral(" (nothing heard from it yet)"));
        else if (state == 2)
            fail << QStringLiteral("Could not open %1 - %2").arg(name, p.err == 4 ? QStringLiteral("another program has it")
                                                                      : QStringLiteral("Windows error %1").arg(p.err));
    }
    m_r623Names = names;
    m_r623Bases = bases;
    m_r623States = states;
    r623Rehome();

    const QString usb = QString::fromStdWString(r623::usb());
    QString text;
    if (hear.isEmpty() == false)
        text = QStringLiteral("Listening on ") + hear.join(QStringLiteral(", "));
    if (fail.isEmpty() == false)
        text = fail.join(midiDot()) + (text.isEmpty() ? QString() : midiDot() + text);
    if (any == false)
    {
        text = QStringLiteral("No MIDI controller") + midiDot()
             + (listed.isEmpty() ? QStringLiteral("Windows lists no MIDI device")
                                 : QStringLiteral("Windows lists only ") + listed.join(QStringLiteral(", ")));
        const QString hint = r623UsbHint(usb);
        if (hint.isEmpty() == false)
            text += midiDot() + hint;
    }
    const bool ok = hear.isEmpty() == false;
    if (m_engine != nullptr)
    {
        const QString line = said.isEmpty() ? QStringLiteral("none") : said.join(QLatin1Char('|'));
        if (line != m_r623PortsSaid)
            m_engine->noteMidi(QStringLiteral("own:ports:") + line);
        m_r623PortsSaid = line;
        if (usb.isEmpty() == false && usb != m_r623UsbSaid)
        {
            m_engine->noteMidi(QStringLiteral("own:usb:") + usb);
            m_r623UsbSaid = usb;
        }
    }
    if (m_r623Ok && ok == false)
    {
        m_r623UsbMs = QDateTime::currentMSecsSinceEpoch();
        r623::askUsb();                  // the controller went: is it still on USB?
    }
    if (text != m_r623Listen || ok != m_r623Ok)
    {
        m_r623Listen = text;
        m_r623Ok = ok;
        midiRefresh();
    }
}

void TrackManager::r623Rehome()
{
    // A map belongs to its controller by NAME: Windows' place for it changes from start to start (and what was
    // learned through QLC+'s plugin sits on a QLC+ universe). Each map follows its controller to where it is now
    if (m_r623Started == false)
        return;
    bool changed = false;
    for (MidiMap &m : m_midiMaps)
    {
        if (m.device.isEmpty())
            continue;                    // learned before controllers had names: midiFind hands it over
        const QString base = r594MidiBase(m.device);
        if (r623Own(m.universe) && r594MidiBase(r623Name(m.universe)) == base)
            continue;                    // where it is
        int to = -1;
        for (int k = 0; k < m_r623Names.count() && to < 0; k++)
            if (m_r623States.at(k) >= 0 && r594MidiBase(m_r623Names.at(k)) == base)
                to = k;
        if (to < 0)
            continue;                    // not there now (or another plugin's input): left as it is
        if (m.armed)
            midiRelease(m);
        m.universe = quint32(R623_BASE + to);
        changed = true;
    }
    if (changed)
        midiSave();
}

/* =====================================================================
 * TRACK_APP_OWNMIDI_R623 - TRACK's own MIDI input (the end of trackmanager.cpp)
 *
 * Tobias 11-20: "tage en runde i MIDI og proeve at finde ud af hvad fanden der er galt. Evt. maa vi bygge et helt
 * nyt midi system hvis det QLC har ikke er godt nok?"
 *
 * What the logs said (to-claude 11-07, 11-14, 11-15): the MIDI Mix was in Windows' list only on two evenings
 * (11-06, 11-13, both on builds older than the R574 fixes) and not once on 11-14 - only "LoopBe Internal MIDI",
 * through 50 rescans and nine fresh starts. And never one value from it. QLC+'s MIDI plugin cannot say why: it
 * looks at Windows' devices once, when the program starts; a look again throws every device away; it opens by
 * the device's place in the list; and all of it runs on the show's own thread.
 *
 * So the TRACK app (Windows) reads its controller itself:
 *  - a thread of its own looks at Windows' MIDI inputs every 2 s (WinMM), opens every one that is there and lets
 *    go of the ones that left - a controller plugged in mid-show plays within 2 s, no restart. Every Windows call
 *    (the look, open, close - a close on a pulled device can hang) is on that thread, never on the show's;
 *  - the messages come in on Windows' MIDI thread into a queue; the show's thread drains it (r623Drain) and feeds
 *    MIDI LEARN / the map exactly as QLC+'s plugin did (the same channel numbers, OMNI, 0-255);
 *  - and it says WHY when there is no controller: the USB bus is read (SetupAPI) for the AKAI (VID_09E8) and any
 *    USB audio / MIDI device, with Windows' own problem code - "not on USB at all" (cable, port, power) is told
 *    from "on USB, but Windows made no MIDI port of it" (driver / the MIDI service) and from "listed, open, silent".
 * winmm / setupapi / cfgmgr32 are loaded at run time (no new link libraries); without them r623::available() is
 * false and QLC+'s plugin path stays as it was. QLC_TRACK_OLDMIDI=1 keeps the old path too.
 * ===================================================================== */
namespace r623 {
// A virtual port (a loopback, the network, Windows' own synth) is no controller: it is opened only when no other
// input is there (R571C) - what another program sends through it never lands in MIDI LEARN next to a controller
bool isVirtual(const std::wstring &name)
{
    std::wstring l = name;
    for (wchar_t &c : l)
        if (c >= L'A' && c <= L'Z')
            c = wchar_t(c - L'A' + L'a');
    static const wchar_t *marks[] = { L"loopbe", L"loopmidi", L"virtual", L"microsoft", L"rtpmidi", L"network" };
    for (const wchar_t *m : marks)
        if (l.find(m) != std::wstring::npos)
            return true;
    return false;
}
}
#if defined(Q_OS_WIN)
#include <windows.h>
#include <mmsystem.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <atomic>

namespace r623 {
namespace {

typedef void (*AnyFn)(void);
typedef UINT (WINAPI *FnNum)(void);
typedef MMRESULT (WINAPI *FnCaps)(UINT_PTR, LPMIDIINCAPSW, UINT);
typedef MMRESULT (WINAPI *FnOpen)(LPHMIDIIN, UINT, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI *FnHandle)(HMIDIIN);
typedef MMRESULT (WINAPI *FnId)(HMIDIIN, LPUINT);

struct Api
{
    bool tried = false;
    bool ok = false;
    FnNum num = nullptr;
    FnCaps caps = nullptr;
    FnOpen open = nullptr;
    FnHandle start = nullptr;
    FnHandle reset = nullptr;
    FnHandle close = nullptr;
    FnId id = nullptr;
};

AnyFn sym(HMODULE dll, const char *name)
{
    return dll != nullptr ? reinterpret_cast<AnyFn>(GetProcAddress(dll, name)) : nullptr;
}

Api &api()
{
    static Api a;
    if (a.tried == false)
    {
        a.tried = true;
        HMODULE dll = LoadLibraryW(L"winmm.dll");
        a.num = reinterpret_cast<FnNum>(sym(dll, "midiInGetNumDevs"));
        a.caps = reinterpret_cast<FnCaps>(sym(dll, "midiInGetDevCapsW"));
        a.open = reinterpret_cast<FnOpen>(sym(dll, "midiInOpen"));
        a.start = reinterpret_cast<FnHandle>(sym(dll, "midiInStart"));
        a.reset = reinterpret_cast<FnHandle>(sym(dll, "midiInReset"));
        a.close = reinterpret_cast<FnHandle>(sym(dll, "midiInClose"));
        a.id = reinterpret_cast<FnId>(sym(dll, "midiInGetID"));
        a.ok = a.num != nullptr && a.caps != nullptr && a.open != nullptr && a.start != nullptr
            && a.reset != nullptr && a.close != nullptr && a.id != nullptr;
    }
    return a;
}

const int MaxPorts = 32;
struct Dev
{
    std::wstring name;
    HMIDIIN handle = nullptr;
    UINT id = 0;
    int state = 0;                       // 0 not open, 1 open, 2 Windows refused it
    unsigned err = 0;
    bool present = false;
    int deadTrust = 3;                   // a handle Windows calls unknown is opened again - 3 times, then believed no more
};

// (on the heap and never freed: Windows' MIDI thread and the worker can outlive the program's own clean-up)
std::vector<Dev> &g_devs = *new std::vector<Dev>;                    // the worker thread's only
std::vector<std::wstring> &g_last = *new std::vector<std::wstring>;  // ... Windows' list at the last look
std::atomic<unsigned long long> g_counts[MaxPorts];
CRITICAL_SECTION g_lock;                 // the queue, the snapshot, the USB text
CRITICAL_SECTION g_wakeLock;             // the wake and the end of the program never meet
std::vector<Msg> &g_queue = *new std::vector<Msg>;
std::vector<Port> &g_snap = *new std::vector<Port>;
std::wstring &g_usb = *new std::wstring;
std::atomic<unsigned> g_serial(0);
std::atomic<bool> g_pending(false);
std::atomic<bool> g_force(false);
std::atomic<bool> g_usbAsk(false);
std::atomic<bool> g_quit(false);
std::function<void()> &g_wake = *new std::function<void()>;
HANDLE g_poke = nullptr;
HANDLE g_thread = nullptr;
bool g_started = false;

void wakeShow()
{
    if (g_pending.exchange(true))
        return;
    EnterCriticalSection(&g_wakeLock);
    if (g_quit == false && g_wake)
        g_wake();
    LeaveCriticalSection(&g_wakeLock);
}

// Windows' MIDI thread: nothing but the queue. The clock and active sensing are no controls
void CALLBACK midiProc(HMIDIIN, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR)
{
    if (msg != MIM_DATA || g_quit)
        return;
    const int port = int(inst);
    const unsigned char status = static_cast<unsigned char>(p1 & 0xFF);
    if (port < 0 || port >= MaxPorts || status < 0x80 || status >= 0xF0)
        return;
    g_counts[port]++;
    Msg m;
    m.port = port;
    m.status = status;
    m.d1 = static_cast<unsigned char>((p1 >> 8) & 0x7F);
    m.d2 = static_cast<unsigned char>((p1 >> 16) & 0x7F);
    EnterCriticalSection(&g_lock);
    if (g_queue.size() < 8192)
        g_queue.push_back(m);
    LeaveCriticalSection(&g_lock);
    wakeShow();
}

void publish();

bool look(bool force)
{
    Api &a = api();
    std::vector<std::wstring> names;
    const UINT n = a.num();
    for (UINT i = 0; i < n && i < 64; i++)
    {
        MIDIINCAPSW caps;
        ZeroMemory(&caps, sizeof(caps));
        if (a.caps(i, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
            names.push_back(std::wstring(caps.szPname));
        else
            names.push_back(std::wstring(L"?"));
    }
    bool changed = names != g_last;
    g_last = names;
    for (Dev &d : g_devs)
        d.present = false;
    for (size_t i = 0; i < names.size(); i++)
    {
        int at = -1;
        for (size_t k = 0; k < g_devs.size() && at < 0; k++)
            if (g_devs[k].present == false && g_devs[k].name == names[i])
                at = int(k);
        if (at < 0)
        {
            if (int(g_devs.size()) >= MaxPorts)
                continue;
            Dev d;
            d.name = names[i];
            g_devs.push_back(d);
            at = int(g_devs.size()) - 1;
        }
        g_devs[size_t(at)].present = true;
        g_devs[size_t(at)].id = UINT(i);
    }
    // TRACK_APP_MIDIMARK_R705: a controller that was open and is gone from Windows' list is told BEFORE its handle is
    // closed - a close on a pulled device can hang, and the show took it for connected (its marks, a pad it held)
    bool gone = false;
    for (const Dev &d : g_devs)
        gone = gone || (d.handle != nullptr && d.present == false);
    if (gone)
        publish();
    bool anyReal = false;
    for (const Dev &d : g_devs)
        anyReal = anyReal || (d.present && isVirtual(d.name) == false);
    for (size_t k = 0; k < g_devs.size(); k++)
    {
        Dev &d = g_devs[k];
        const bool want = d.present && (anyReal == false || isVirtual(d.name) == false);
        if (d.handle != nullptr)
        {
            // a handle Windows no longer knows (the device went and came back): closed, opened again below
            UINT id = 0;
            bool dead = a.id(d.handle, &id) != MMSYSERR_NOERROR;
            if (dead && d.deadTrust <= 0)
                dead = false;
            else if (dead)
                d.deadTrust--;
            if (want == false || force || dead)
            {
                a.reset(d.handle);
                a.close(d.handle);
                d.handle = nullptr;
                d.state = 0;
                changed = true;
            }
        }
        if (want == false)
        {
            if (d.state != 0)
                changed = true;
            d.state = 0;
            if (d.present == false)
                d.deadTrust = 3;
            continue;
        }
        if (d.handle == nullptr)
        {
            HMIDIIN h = nullptr;
            const MMRESULT rc = a.open(&h, d.id, reinterpret_cast<DWORD_PTR>(&midiProc), DWORD_PTR(k), CALLBACK_FUNCTION);
            if (rc == MMSYSERR_NOERROR && h != nullptr)
            {
                a.start(h);
                d.handle = h;
                if (d.state != 1)
                    changed = true;
                d.state = 1;
                d.err = 0;
            }
            else
            {
                if (d.state != 2 || d.err != unsigned(rc))
                    changed = true;
                d.state = 2;
                d.err = unsigned(rc);
            }
        }
    }
    return changed;
}

std::wstring upper(std::wstring s)
{
    for (wchar_t &c : s)
        if (c >= L'a' && c <= L'z')
            c = wchar_t(c - L'a' + L'A');
    return s;
}

// The USB bus, by SetupAPI: the AKAI (VID_09E8) and every USB audio / MIDI device that is there now, each with
// Windows' own problem code; and how many AKAI devices Windows remembers that are not there
std::wstring usbLook()
{
    typedef HDEVINFO (WINAPI *FnGet)(const GUID *, PCWSTR, HWND, DWORD);
    typedef BOOL (WINAPI *FnEnum)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
    typedef BOOL (WINAPI *FnProp)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, PDWORD, PBYTE, DWORD, PDWORD);
    typedef BOOL (WINAPI *FnDestroy)(HDEVINFO);
    typedef DWORD (WINAPI *FnStatus)(PULONG, PULONG, DWORD, ULONG);
    HMODULE s = LoadLibraryW(L"setupapi.dll");
    HMODULE c = LoadLibraryW(L"cfgmgr32.dll");
    FnGet get = reinterpret_cast<FnGet>(sym(s, "SetupDiGetClassDevsW"));
    FnEnum en = reinterpret_cast<FnEnum>(sym(s, "SetupDiEnumDeviceInfo"));
    FnProp prop = reinterpret_cast<FnProp>(sym(s, "SetupDiGetDeviceRegistryPropertyW"));
    FnDestroy destroy = reinterpret_cast<FnDestroy>(sym(s, "SetupDiDestroyDeviceInfoList"));
    FnStatus status = reinterpret_cast<FnStatus>(sym(c, "CM_Get_DevNode_Status"));
    if (status == nullptr)
        status = reinterpret_cast<FnStatus>(sym(s, "CM_Get_DevNode_Status"));
    if (get == nullptr || en == nullptr || prop == nullptr || destroy == nullptr)
        return std::wstring(L"usb: cannot be read");
    std::wstring akai, other;
    int akaiNow = 0, akaiGone = 0, otherNow = 0;
    for (int pass = 0; pass < 2; pass++)
    {
        HDEVINFO di = get(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | (pass == 0 ? DIGCF_PRESENT : 0));
        if (di == INVALID_HANDLE_VALUE)
            continue;
        for (DWORD i = 0; i < 20000; i++)
        {
            SP_DEVINFO_DATA dd;
            ZeroMemory(&dd, sizeof(dd));
            dd.cbSize = sizeof(dd);
            if (en(di, i, &dd) == FALSE)
                break;
            wchar_t hw[512];
            ZeroMemory(hw, sizeof(hw));
            if (prop(di, &dd, SPDRP_HARDWAREID, nullptr, reinterpret_cast<PBYTE>(hw), sizeof(hw) - 2 * sizeof(wchar_t), nullptr) == FALSE)
                continue;
            const std::wstring id = upper(std::wstring(hw));
            if (id.compare(0, 4, L"USB\\") != 0)
                continue;
            const bool isAkai = id.find(L"VID_09E8") != std::wstring::npos;
            if (pass == 1)
            {
                if (isAkai)
                    akaiGone++;
                continue;
            }
            wchar_t cls[64];
            ZeroMemory(cls, sizeof(cls));
            prop(di, &dd, SPDRP_CLASS, nullptr, reinterpret_cast<PBYTE>(cls), sizeof(cls) - sizeof(wchar_t), nullptr);
            const bool media = upper(std::wstring(cls)) == L"MEDIA";
            if (isAkai == false && media == false)
                continue;
            wchar_t name[160];
            ZeroMemory(name, sizeof(name));
            if (prop(di, &dd, SPDRP_FRIENDLYNAME, nullptr, reinterpret_cast<PBYTE>(name), sizeof(name) - sizeof(wchar_t), nullptr) == FALSE
                || name[0] == 0)
                prop(di, &dd, SPDRP_DEVICEDESC, nullptr, reinterpret_cast<PBYTE>(name), sizeof(name) - sizeof(wchar_t), nullptr);
            std::wstring line = std::wstring(name[0] != 0 ? name : L"(no name)");
            const size_t vid = id.find(L"VID_");
            if (vid != std::wstring::npos)
                line += L" [" + id.substr(vid, 17) + L"]";
            ULONG st = 0, problem = 0;
            if (status != nullptr && status(&st, &problem, dd.DevInst, 0) == 0)
                line += problem == 0 ? std::wstring(L" ok") : (L" PROBLEM " + std::to_wstring(problem));
            else
                line += L" status?";
            std::wstring &into = isAkai ? akai : other;
            int &count = isAkai ? akaiNow : otherNow;
            if (count < 4)
                into += (into.empty() ? L"" : L"; ") + line;
            count++;
        }
        destroy(di);
    }
    // (the second pass counted every AKAI device Windows knows, the ones that are there too)
    akaiGone = akaiGone > akaiNow ? akaiGone - akaiNow : 0;
    std::wstring out = L"akai:" + (akaiNow > 0 ? akai : std::wstring(L"none"))
                     + L" | remembered-not-connected:" + std::to_wstring(akaiGone)
                     + L" | usb-audio:" + (otherNow > 0 ? other : std::wstring(L"none"));
    return out;
}

void publish()
{
    std::vector<Port> snap;
    for (size_t k = 0; k < g_devs.size(); k++)
    {
        Port p;
        p.name = g_devs[k].name;
        p.state = g_devs[k].state;
        p.err = g_devs[k].err;
        p.present = g_devs[k].present;
        p.virt = isVirtual(g_devs[k].name);
        snap.push_back(p);
    }
    EnterCriticalSection(&g_lock);
    g_snap = snap;
    LeaveCriticalSection(&g_lock);
    g_serial++;
    g_pending = false;                   // the show hears of it even with a wake still on its way
    wakeShow();
}

DWORD WINAPI worker(LPVOID)
{
    bool first = true;
    while (g_quit == false)
    {
        bool changed = look(g_force.exchange(false)) || first;
        first = false;
        if (g_usbAsk.exchange(false))
        {
            const std::wstring usb = usbLook();
            EnterCriticalSection(&g_lock);
            if (usb != g_usb)
            {
                g_usb = usb;
                changed = true;
            }
            LeaveCriticalSection(&g_lock);
        }
        if (changed)
            publish();
        WaitForSingleObject(g_poke, 2000);
    }
    // the program ends: the handles let go (a hang here holds nothing up - stop() waits a second at most)
    Api &a = api();
    for (Dev &d : g_devs)
    {
        if (d.handle != nullptr)
        {
            a.reset(d.handle);
            a.close(d.handle);
            d.handle = nullptr;
        }
    }
    return 0;
}

} // namespace

bool available()
{
    return api().ok;
}

void start(std::function<void()> wake)
{
    if (g_started || api().ok == false)
        return;
    g_started = true;
    InitializeCriticalSection(&g_lock);
    InitializeCriticalSection(&g_wakeLock);
    g_wake = wake;
    g_poke = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
}

void stop()
{
    if (g_started == false || g_thread == nullptr)
        return;
    EnterCriticalSection(&g_wakeLock);
    g_quit = true;                       // no wake after this line
    LeaveCriticalSection(&g_wakeLock);
    SetEvent(g_poke);
    WaitForSingleObject(g_thread, 1000);
}

std::vector<Port> ports()
{
    std::vector<Port> out;
    if (g_started == false)
        return out;
    EnterCriticalSection(&g_lock);
    out = g_snap;
    LeaveCriticalSection(&g_lock);
    for (size_t k = 0; k < out.size() && k < size_t(MaxPorts); k++)
        out[k].msgs = g_counts[k];
    return out;
}

std::vector<Msg> take()
{
    std::vector<Msg> out;
    if (g_started == false)
        return out;
    g_pending = false;
    EnterCriticalSection(&g_lock);
    out.swap(g_queue);
    LeaveCriticalSection(&g_lock);
    return out;
}

unsigned serial()
{
    return g_serial;
}

void reopen()
{
    if (g_started == false)
        return;
    g_force = true;
    SetEvent(g_poke);
}

void askUsb()
{
    if (g_started == false)
        return;
    g_usbAsk = true;
    SetEvent(g_poke);
}

std::wstring usb()
{
    std::wstring out;
    if (g_started == false)
        return out;
    EnterCriticalSection(&g_lock);
    out = g_usb;
    LeaveCriticalSection(&g_lock);
    return out;
}

std::wstring service()
{
    // Windows' new MIDI service (Windows 11 24H2+): there or not, running or not
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm == nullptr)
        return std::wstring(L"unknown");
    std::wstring out = L"absent";
    SC_HANDLE svc = OpenServiceW(scm, L"midisrv", SERVICE_QUERY_STATUS);
    if (svc != nullptr)
    {
        SERVICE_STATUS st;
        ZeroMemory(&st, sizeof(st));
        if (QueryServiceStatus(svc, &st))
            out = st.dwCurrentState == SERVICE_RUNNING ? L"running" : (st.dwCurrentState == SERVICE_STOPPED ? L"stopped" : L"starting");
        else
            out = L"there";
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return out;
}

void fakeList(const std::vector<std::wstring> &) {}
void fakeMsg(int, int, int, int) {}

} // namespace r623
#else
namespace r623 {
namespace {
// not Windows: QLC+'s plugin path stays. QLC_TRACK_R623_FAKE=1 gives the harness a controller to plug in
std::vector<Port> g_fake;
std::vector<Msg> g_fakeQueue;
std::function<void()> g_fakeWake;
unsigned g_fakeSerial = 0;
}

bool available() { return qEnvironmentVariableIsSet("QLC_TRACK_R623_FAKE"); }
void start(std::function<void()> wake) { g_fakeWake = wake; }
void stop() { g_fakeWake = nullptr; }
std::vector<Port> ports() { return g_fake; }
std::vector<Msg> take() { std::vector<Msg> out; out.swap(g_fakeQueue); return out; }
unsigned serial() { return g_fakeSerial; }
void reopen() {}
void askUsb() {}
std::wstring usb() { return std::wstring(L"akai:none | remembered-not-connected:0 | usb-audio:none"); }
std::wstring service() { return std::wstring(L"absent"); }

void fakeList(const std::vector<std::wstring> &names)
{
    // the ports keep their place (as on Windows): one that left is "not present", a new one is added
    for (Port &p : g_fake)
    {
        p.present = false;
        p.state = 0;
    }
    for (const std::wstring &n : names)
    {
        const bool refused = n.size() > 0 && n[0] == L'!';
        const std::wstring name = refused ? n.substr(1) : n;
        int at = -1;
        for (size_t k = 0; k < g_fake.size() && at < 0; k++)
            if (g_fake[k].present == false && g_fake[k].name == name)
                at = int(k);
        if (at < 0)
        {
            Port p;
            p.name = name;
            g_fake.push_back(p);
            at = int(g_fake.size()) - 1;
        }
        g_fake[size_t(at)].present = true;
        g_fake[size_t(at)].state = refused ? 2 : 1;
        g_fake[size_t(at)].err = refused ? 4 : 0;
        g_fake[size_t(at)].virt = isVirtual(name);
    }
    bool anyReal = false;
    for (const Port &p : g_fake)
        anyReal = anyReal || (p.present && p.virt == false);
    for (Port &p : g_fake)
        if (p.present && p.virt && anyReal)
            p.state = 0;                 // as on Windows: a virtual port only when nothing else is there
    g_fakeSerial++;
    if (g_fakeWake)
        g_fakeWake();
}

void fakeMsg(int port, int status, int d1, int d2)
{
    if (port < 0 || port >= int(g_fake.size()) || g_fake[size_t(port)].state != 1)
        return;
    g_fake[size_t(port)].msgs++;
    Msg m;
    m.port = port;
    m.status = static_cast<unsigned char>(status);
    m.d1 = static_cast<unsigned char>(d1);
    m.d2 = static_cast<unsigned char>(d2);
    g_fakeQueue.push_back(m);
    if (g_fakeWake)
        g_fakeWake();
}

} // namespace r623
#endif
