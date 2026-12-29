/*
  Q Light Controller Plus
  trackmanager.h

  Receives track structure and playback position from Beat Link Trigger, derives
  the current section of the track, and fires a "look" for each section.

  A look is one Function per slot, where slots mirror the groups in the rig. A
  slot can be bound to a Function folder and set to RANDOM, so each time the
  section is entered it picks a different Function from that folder.

  Each section also carries a beat division. It is passed to Function::start()
  as an overrideDuration with overrideTempoType Beats, so Ableton Link remains
  the only timing source and we only change how many beats a step lasts.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRACKMANAGER_H
#define TRACKMANAGER_H

#include <QVariantList>
#include <QJsonObject>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QSet>                    // R459_RM_INC
#include <QJsonArray>
#include <QElapsedTimer>             // R450_TT_INC
#include <QHash>
#include <QList>
#include <QMap>
#include "trackwavedata.h"           // TRACK_APP_LIVEDECK_R702
#include "trackdeck.h"               // TRACK_APP_MIXVIEW_R704

class QTcpServer;
class QTcpSocket;
class QQuickView;
class TrackPhone;
class TrackEngine;
class QProcess;                          // R465_BLT_LIVE_FWD
class Function;
class Doc;

#define SETTINGS_TRACK_PORT       QStringLiteral("trackmanager/port")
#define SETTINGS_TRACK_BPMLOW     QStringLiteral("trackmanager/bpmlow")
#define SETTINGS_TRACK_BPMHIGH    QStringLiteral("trackmanager/bpmhigh")
#define SETTINGS_TRACK_TRIM       QStringLiteral("trackmanager/trim")
#define SETTINGS_TRACK_QUANTIZE   QStringLiteral("trackmanager/quantize")
#define SETTINGS_TRACK_LOOKS      QStringLiteral("trackmanager/looks")
#define SETTINGS_TRACK_RANDOM     QStringLiteral("trackmanager/random")
#define SETTINGS_TRACK_INTENSITY  QStringLiteral("trackmanager/intensity")
#define SETTINGS_TRACK_DIVISION   QStringLiteral("trackmanager/division")
#define SETTINGS_TRACK_SLOTNAMES  QStringLiteral("trackmanager/slotnames")
#define SETTINGS_TRACK_SLOTDIRS   QStringLiteral("trackmanager/slotdirs")
#define SETTINGS_TRACK_SLOTSPEED  QStringLiteral("trackmanager/slotspeed")
#define SETTINGS_TRACK_DROPKICK   QStringLiteral("trackmanager/dropkick")
#define SETTINGS_TRACK_BREAKKICK  QStringLiteral("trackmanager/breakkick")
#define SETTINGS_TRACK_SHOWRAN    QStringLiteral("trackmanager/showran")   // R184_START_SCENE: the night it ran

#define TRACK_DEFAULT_PORT     9998
#define TRACK_DEFAULT_BPM_LOW  80
#define TRACK_DEFAULT_BPM_HIGH 140
#define TRACK_SLOT_COUNT       6

/* Roles replace slots for automatic operation. A role is what a look DOES
 * in the rig, not which fixture it lives on, so the engine can pick a
 * function for each role on its own. */
#define TRACK_ROLE_COUNT       5
#define TRACK_ROLE_COLOR       0
#define TRACK_ROLE_MOVEMENT    1
#define TRACK_ROLE_BEAM        2
#define TRACK_ROLE_STROBE      3
#define TRACK_ROLE_DARK        4

#define SETTINGS_TRACK_ROLES    QStringLiteral("trackmanager/roles")
#define SETTINGS_TRACK_ROLEMODE QStringLiteral("trackmanager/rolemode")
#define SETTINGS_TRACK_FORCED   QStringLiteral("trackmanager/forcedroles")
#define SETTINGS_TRACK_ROLEOFF  QStringLiteral("trackmanager/roleoff")

class TrackManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(TrackManager)

    Q_PROPERTY(int listenPort READ listenPort WRITE setListenPort NOTIFY listenPortChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    // R526_AI_PROP: SETUP > ADVANCED - the learnt sections (or CLASSIC) and the fine events
    Q_PROPERTY(bool aiSections READ aiSections WRITE setAiSections NOTIFY aiChanged)
    Q_PROPERTY(bool aiDetails READ aiDetails WRITE setAiDetails NOTIFY aiChanged)
    Q_PROPERTY(QVariantList aiConf READ aiConf NOTIFY trackChanged)   // R529_AI_PROP: [[beat, 0..1]] per bar
    Q_PROPERTY(bool bltRunning READ bltRunning NOTIFY bltRunningChanged)   // R465_BLT_LIVE_PROP
    Q_PROPERTY(bool bltKnown READ bltKnown NOTIFY bltRunningChanged)       // R468_BLT_LOOK_PROP
    Q_PROPERTY(int bltStartState READ bltStartState NOTIFY bltStartChanged)   // R468_START_BLT_PROP: 0, 1 starting, 2 it did not
    // R474_UPDATE_PROP: the release's newest rig build, the one update-qlc.cmd installed last,
    // update-qlc.cmd where it can be run - and UPDATE's step: 0, 1 started, 2 no script, 3 SHOW OFF first
    Q_PROPERTY(QString updateLatest READ updateLatest NOTIFY updateChanged)
    Q_PROPERTY(QString updateInstalled READ updateInstalled NOTIFY updateChanged)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY updateChanged)
    Q_PROPERTY(QString updateScript READ updateScript NOTIFY updateChanged)
    Q_PROPERTY(int updateStep READ updateStep NOTIFY updateChanged)
    /** No position from BLT for a while although a track was playing:
     *  the engine holds its last look instead of guessing. */
    Q_PROPERTY(bool linkStale READ linkStale NOTIFY linkChanged)

    Q_PROPERTY(QString title READ title NOTIFY trackChanged)
    Q_PROPERTY(int beatCount READ beatCount NOTIFY trackChanged)
    Q_PROPERTY(int downbeat READ downbeat NOTIFY trackChanged)   // DOWNBEAT_R104
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY trackChanged)
    /** What the analysis saw, per beat 0..255: bass, highs, kick. */
    Q_PROPERTY(QVariantList lowCurve READ lowCurve NOTIFY trackChanged)
    Q_PROPERTY(QVariantList highCurve READ highCurve NOTIFY trackChanged)
    Q_PROPERTY(QVariantList kickCurve READ kickCurve NOTIFY trackChanged)
    Q_PROPERTY(QVariantList markers READ markers NOTIFY markersChanged)
    Q_PROPERTY(bool canUndoMarkers READ canUndoMarkers NOTIFY markersChanged)
    // TRACK_APP_LIVEDECK_R702: what UNDO takes back ("BREAK > DROP, BAR 81") and how many steps there are
    Q_PROPERTY(QString flagUndoText READ flagUndoText NOTIFY markersChanged)
    Q_PROPERTY(int flagUndoCount READ flagUndoCount NOTIFY markersChanged)
    // TRACK_APP_LIVEDECK_R702: the CDJ's own waveform (150 frames a second) is in for the song that plays, and
    // the song's length in ms. The drawing is TrackWave's (trackwave.h)
    Q_PROPERTY(bool waveReady READ waveReady NOTIFY waveChanged)
    Q_PROPERTY(qreal waveLengthMs READ waveLengthMs NOTIFY waveChanged)
    Q_PROPERTY(QVariant waveData READ waveData NOTIFY waveChanged)   // for TrackWave: nothing the page can read
    // TRACK_APP_LIVEDECK_R702: the DJ's loop, first and last beat (-1: none)
    Q_PROPERTY(int loopFromBeat READ loopFromBeat NOTIFY positionChanged)
    Q_PROPERTY(int loopToBeat READ loopToBeat NOTIFY positionChanged)
    // TRACK_APP_MIXVIEW_R704: the two songs of a mix, for the page's two lanes - mixTop was there first, mixBottom came
    // in, and neither moves till the mix is over. mixView: show them (a mix runs, both songs' frames, grids and places
    // are here, mixShown is on). mixLight: the lane the light follows, 0 the top one, 1 the bottom one
    Q_PROPERTY(QObject *mixTop READ mixTop CONSTANT)
    Q_PROPERTY(QObject *mixBottom READ mixBottom CONSTANT)
    Q_PROPERTY(bool mixView READ mixView NOTIFY mixViewChanged)
    Q_PROPERTY(int mixLight READ mixLight NOTIFY mixViewChanged)
    // ... and his two buttons on the wave, kept over a restart: which drawing (1 or 2), and may a mix be shown at all
    Q_PROPERTY(bool mixShown READ mixShown WRITE setMixShown NOTIFY mixViewChanged)
    Q_PROPERTY(int waveStyle READ waveStyle WRITE setWaveStyle NOTIFY waveStyleChanged)
    Q_PROPERTY(bool mixing READ mixing NOTIFY mixChanged)
    Q_PROPERTY(QString nextTitle READ nextTitle NOTIFY mixChanged)
    Q_PROPERTY(int nextFirstDrop READ nextFirstDrop NOTIFY mixChanged)
    Q_PROPERTY(QVariantList cacheList READ cacheList NOTIFY cacheChanged)

    Q_PROPERTY(int currentBeat READ currentBeat NOTIFY positionChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY positionChanged)
    Q_PROPERTY(int positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(int durationMs READ durationMs NOTIFY trackChanged)

    Q_PROPERTY(QString currentState READ currentState NOTIFY stateChanged)
    Q_PROPERTY(QString overrideState READ overrideState WRITE setOverrideState NOTIFY stateChanged)
    Q_PROPERTY(QString runningLook READ runningLook NOTIFY stateChanged)

    Q_PROPERTY(bool autoRun READ autoRun WRITE setAutoRun NOTIFY autoRunChanged)
    Q_PROPERTY(int quantize READ quantize WRITE setQuantize NOTIFY quantizeChanged)
    Q_PROPERTY(int slotCount READ slotCount CONSTANT)
    Q_PROPERTY(bool roleMode READ roleMode WRITE setRoleMode NOTIFY looksChanged)
    Q_PROPERTY(int roleCount READ roleCount CONSTANT)
    Q_PROPERTY(QVariantList roleActivity READ roleActivity NOTIFY engineChanged)

    Q_PROPERTY(int liveBpm READ liveBpm NOTIFY energyChanged)
    Q_PROPERTY(double engineTempo READ engineBpm NOTIFY tempoChanged)      // R308_TEMPO_SOURCE R313_TEMPO_NOTIFY
    Q_PROPERTY(QString tempoSource READ tempoSource NOTIFY tempoChanged)
    Q_PROPERTY(qreal energy READ energy NOTIFY energyChanged)
    Q_PROPERTY(qreal appliedEnergy READ appliedEnergy NOTIFY energyChanged)
    Q_PROPERTY(int energyTrim READ energyTrim WRITE setEnergyTrim NOTIFY energyChanged)
    Q_PROPERTY(int bpmLow READ bpmLow WRITE setBpmLow NOTIFY energyChanged)
    Q_PROPERTY(int bpmHigh READ bpmHigh WRITE setBpmHigh NOTIFY energyChanged)
    Q_PROPERTY(bool testTrack READ testTrack NOTIFY testTrackChanged)   // R450_TT_PROP
    Q_PROPERTY(qreal testBpm READ testBpm NOTIFY testTrackChanged)
    // R486_MI_PROP: MIDI LEARN (track_runtime/midimap.inc.cpp)
    Q_PROPERTY(bool midiLearn READ midiLearn NOTIFY midiChanged)
    Q_PROPERTY(QString midiLearnTarget READ midiLearnTarget NOTIFY midiChanged)
    Q_PROPERTY(QVariantMap midiBanner READ midiBanner NOTIFY midiChanged)
    Q_PROPERTY(QVariantList midiMappings READ midiMappings NOTIFY midiChanged)
    Q_PROPERTY(QString midiListen READ midiListen NOTIFY midiChanged)
    Q_PROPERTY(bool midiOk READ midiOk NOTIFY midiChanged)   // TRACK_APP_FIX_R590 (#15): a controller is patched and open
    // TRACK_APP_MIDIMARK_R705: a controller he has learned is here now - the page's MIDI marks show only then
    Q_PROPERTY(bool midiHere READ midiHere NOTIFY midiChanged)
    Q_PROPERTY(QString midiLast READ midiLast NOTIFY midiChanged)
    Q_PROPERTY(bool midiCanUndo READ midiCanUndo NOTIFY midiChanged)

public:
    TrackManager(QQuickView *view, Doc *doc, QObject *parent = nullptr);
    ~TrackManager();

    static QStringList stateNames();

    int listenPort() const;
    void setListenPort(int port);
    bool connected() const;
    bool aiSections() const;             // R526_AI_API: trackengine/ai-sections (default on)
    void setAiSections(bool on);
    bool aiDetails() const;              // trackengine/ai-details (default off)
    void setAiDetails(bool on);
    QVariantList aiConf() const { return m_aiConf; }   // R529_AI_GETTER: empty unless the learnt set is the flags
    bool bltRunning() const;             // R465_BLT_LIVE_GET
    bool bltKnown() const;               // R468_BLT_LOOK_GET
    int bltStartState() const;           // R468_START_BLT_GET
    /** START BLT on the empty track: Beat Link Trigger from the taskbar's own shortcut */
    Q_INVOKABLE void startBlt();
    QString updateLatest() const;        // R474_UPDATE_GET
    QString updateInstalled() const;
    bool updateAvailable() const;
    QString updateScript() const;
    int updateStep() const;
    Q_INVOKABLE void startUpdate();
    bool linkStale() const;

    QString title() const;
    int beatCount() const;
    int downbeat() const { return m_downbeat; }      // DOWNBEAT_R104_GET
    QVariantList waveform() const;
    QVariantList lowCurve() const;
    QVariantList highCurve() const;
    QVariantList kickCurve() const;
    QVariantList markers() const;
    int currentBeat() const;
    bool playing() const;
    int positionMs() const;
    int durationMs() const;

    QString currentState() const;
    QString overrideState() const;
    void setOverrideState(QString state);
    QString runningLook() const;

    bool autoRun() const;
    void setAutoRun(bool enable);
    int quantize() const;
    void setQuantize(int beats);
    int slotCount() const;

    int liveBpm() const;
    qreal energy() const;
    qreal appliedEnergy() const;
    int energyTrim() const;
    void setEnergyTrim(int percent);
    int bpmLow() const;
    void setBpmLow(int bpm);
    int bpmHigh() const;
    void setBpmHigh(int bpm);

    /** TRACK_APP_LIVEDECK_R702: the flags by hand. exact: on that very beat (else on the nearest bar line).
     *  moveMarker, addMarker and nudgeMarker say the beat the flag stands on now, 0 when nothing happened. */
    Q_INVOKABLE int moveMarker(int index, int beat, bool exact = false);
    /** Flags by hand: a flag on the bar nearest beat, a flag removed, a
     *  flag's type changed. Each goes to BLT's cache as manual and teaches
     *  the second pass what a drop and a break sound like here. */
    Q_INVOKABLE int addMarker(int beat, QString type, bool exact = false);
    Q_INVOKABLE void removeMarker(int index);
    Q_INVOKABLE void setMarkerType(int index, QString type);
    /** TRACK_APP_LIVEDECK_R702: one beat (or beats) to the side, over a beat that has a flag. The taps on one
     *  flag in a row are one step of UNDO */
    Q_INVOKABLE int nudgeMarker(int index, int beats);
    /** TRACK_APP_NUDGESAVE_R703: he has let go of the flag - the taps on its arrows are saved now, not in a second */
    Q_INVOKABLE void nudgeDone();
    /** TRACK_APP_LIVEDECK_R702: the place in markers of the flag on this beat, or -1 (markers is not in order) */
    Q_INVOKABLE int markerAt(int beat) const;
    Q_INVOKABLE bool markersManual() const;
    /** One step back: flags and the lesson they taught. */
    Q_INVOKABLE void undoMarkers();
    bool canUndoMarkers() const;
    /* TRACK_APP_LIVEDECK_R702 */
    QString flagUndoText() const;
    int flagUndoCount() const;
    bool waveReady() const;
    qreal waveLengthMs() const;
    QVariant waveData() const;
    int loopFromBeat() const;
    int loopToBeat() const;
    /** the song's ms at a beat (1 = the first, fractions between two) and back, by the CDJ's grid */
    Q_INVOKABLE qreal waveMs(qreal beat) const;
    Q_INVOKABLE qreal waveBeat(qreal ms) const;
    /** where the song is NOW, in ms: smooth between the beats - for a page that asks every frame */
    Q_INVOKABLE qreal wavePosMs();
    /** the kind the music at this beat suggests (for a flag just set) */
    Q_INVOKABLE QString waveSuggest(int beat) const;
    /* TRACK_APP_MIXVIEW_R704 */
    QObject *mixTop() const { return m_mixTop; }
    QObject *mixBottom() const { return m_mixBottom; }
    bool mixView() const { return m_mixView; }
    int mixLight() const { return m_mixLight; }
    bool mixShown() const { return m_mixShown; }
    void setMixShown(bool on);
    int waveStyle() const { return m_waveStyle; }
    void setWaveStyle(int style);
    bool mixing() const;
    QString nextTitle() const;
    QVariantList nextMarkers() const;
    int nextFirstDrop() const;
    /** BLT's analysis cache, on request: { title, flags, manual, version }. */
    QVariantList cacheList() const;
    Q_INVOKABLE void requestCache();
    Q_INVOKABLE void forgetTrack(QString title);
    Q_INVOKABLE void forgetAutomatic();
    Q_INVOKABLE QString stateAtBeat(int beat) const;

    /* ---- slots ---- */
    Q_INVOKABLE QString slotName(int slot) const;
    Q_INVOKABLE QString slotFolder(int slot) const;
    Q_INVOKABLE void setSlotFolder(int slot, QString folder);
    /** Does this slot follow the section's beat division? */
    Q_INVOKABLE bool slotFollowsSpeed(int slot) const;
    Q_INVOKABLE void setSlotFollowsSpeed(int slot, bool follow);

    Q_INVOKABLE QVariantList folderList() const;
    Q_INVOKABLE QVariantList slotFunctions(int slot) const;

    /* ---- looks ---- */
    Q_INVOKABLE void setLookFunction(QString state, int slot, quint32 fid);
    Q_INVOKABLE quint32 lookFunction(QString state, int slot) const;
    Q_INVOKABLE void setLookRandom(QString state, int slot, bool random);
    Q_INVOKABLE bool lookRandom(QString state, int slot) const;

    Q_INVOKABLE void setStateIntensity(QString state, int percent);
    Q_INVOKABLE int stateIntensity(QString state) const;

    /** Beat division for a section, in milliBEATs. 1000 = one beat per step,
     *  500 = half a beat, 250 = a quarter. 0 leaves the Function's own tempo
     *  alone. */
    Q_INVOKABLE void setStateDivision(QString state, int milliBeats);
    Q_INVOKABLE int stateDivision(QString state) const;

    Q_INVOKABLE void reroll();
    Q_INVOKABLE void clear();
    /** R450_TT_API: TEST TRACK - a made-up track when the CDJs have none;
     *  learns nothing, loops, a real track takes over */
    bool testTrack() const;
    qreal testBpm() const;
    Q_INVOKABLE void startTestTrack();
    Q_INVOKABLE void stopTestTrack();
    /** R459_RM_API: the phone remote - one line "<command>|<args>" from the
     *  page; the answer is the page's state ("TRACKSTATE|{json}") */
    Q_INVOKABLE QString remoteCommand(const QString &line);
    /* TRACK_APP_GAMES_R733: a guest's phone (trackphoneguest.cpp, trackguest.h): what it may open here, and the one door its lines come through */
    Q_INVOKABLE QString guestAt(const QString &path, const QString &query, const QString &from);
    Q_INVOKABLE QString guestLine(const QString &key, const QString &line);
    QString remoteState();
    /* R486_MI_API: MIDI LEARN - any controller, input only (track_runtime/midimap.inc.cpp) */
    bool midiLearn() const;
    QString midiLearnTarget() const;
    QVariantMap midiBanner() const;
    QVariantList midiMappings() const;
    QString midiListen() const;
    bool midiOk() const { return m_r590MidiOk; }
    bool midiHere() const;               // TRACK_APP_MIDIMARK_R705
    QString midiLast() const;
    bool midiCanUndo() const;
    /** the controls a controller can drive: { t (the page's objectName), name, kind 0 fader / 1 button / 2 held } */
    Q_INVOKABLE QVariantList midiTargets() const;
    Q_INVOKABLE void midiLearnStart();
    Q_INVOKABLE void midiLearnStop();
    Q_INVOKABLE void midiSelect(const QString &target);
    Q_INVOKABLE void midiCancel();
    Q_INVOKABLE void midiUndo();
    Q_INVOKABLE void midiClear(const QString &target);
    Q_INVOKABLE void midiClearAll();
    Q_INVOKABLE void midiRefresh();
    /** TRACK_APP_OWNMIDI_R623: TRACK's own MIDI input has something (messages, a port that came or went) */
    Q_INVOKABLE void r623Drain();
    /** R486_MI_ALL_AUTO: ALL AUTO, as the page's allAuto() */
    Q_INVOKABLE void allAuto();
    /** InputOutputMap::inputValueChanged, queued to the GUI thread */
    void midiInput(quint32 universe, quint32 channel, uchar value, const QString &key);

    /* ---- roles ---- */
    bool roleMode() const;
    void setRoleMode(bool enable);
    Q_INVOKABLE int roleCount() const;
    Q_INVOKABLE QString roleName(int role) const;
    Q_INVOKABLE QString roleHint(int role) const;

    /** Every assignable function with the role it currently sits in.
     *  Entries: { id, name, path, role }. role is -1 when unassigned. */
    Q_INVOKABLE QVariantList roleTable() const;
    Q_INVOKABLE QVariantList roleFunctions(int role) const;
    Q_INVOKABLE int roleOf(quint32 fid) const;
    Q_INVOKABLE void assignRole(quint32 fid, int role);

    /** Guess a role for every function from its channels and its name.
     *  force=false only fills in what has not been assigned yet. */
    Q_INVOKABLE void autoAssignRoles(bool force);

    /* ---- advanced: pin a role in one section ---- */
    Q_INVOKABLE void setForcedRole(QString state, int role, quint32 fid);
    Q_INVOKABLE quint32 forcedRole(QString state, int role) const;
    Q_INVOKABLE void setRoleEnabled(QString state, int role, bool enable);
    Q_INVOKABLE bool roleEnabled(QString state, int role) const;

    Q_INVOKABLE QString roleReport() const;

    /** One bool per role: is it driving output right now? */
    QVariantList roleActivity() const;
    /** Energy of the section containing beat, 0..1, or -1 if unknown. */
    Q_INVOKABLE qreal sectionEnergy(int beat) const;

signals:
    void testTrackChanged();             // R450_TT_SIG
    void midiChanged();                  // R486_MI_SIG
    void midiPage();                     // TRACK_APP_MIDIPAGES_R661: the HEADS / BARS / LASER page, one step on
    void listenPortChanged();
    void connectedChanged();
    void aiChanged();                    // R526_AI_SIG
    void bltRunningChanged();            // R465_BLT_LIVE_SIG
    void bltStartChanged();              // R468_START_BLT_SIG
    void updateChanged();                // R474_UPDATE_SIG
    void linkChanged();
    void tempoChanged();        // R313_TEMPO_SIGNAL: engineTempo / tempoSource
    void trackChanged();
    void waveChanged();                  // TRACK_APP_LIVEDECK_R702
    void markersChanged();
    void mixChanged();
    void mixViewChanged();               // TRACK_APP_MIXVIEW_R704
    void waveStyleChanged();
    void cacheChanged();
    void positionChanged();
    void stateChanged();
    void autoRunChanged();
    void quantizeChanged();
    void energyChanged();
    void looksChanged();
    void engineChanged();

protected slots:
    void slotNewConnection();
    void slotReadyRead();
    void slotDisconnected();
    void slotEnergyTick();

protected:
    void restartServer();
    void handleLine(const QByteArray &line);
    void handleTrack(const QJsonObject &obj);
    void handlePosition(const QJsonObject &obj);

    void updateState();
    void applyLook();
    void stopLook();
    void applyEnergy();
    quint32 resolveSlot(QString state, int slot) const;

    /* The busking engine. Called on every beat; decides what each role
     * should be doing right now and rides the intensities. */
    void runEngine(bool sectionChanged);
    void sectionBounds(int beat, int &start, int &end) const;
    void nextSection(int beat, QString &state, int &beatsToNext) const;
    void sendMarkers(bool manual = true);
    /** The second pass over a fresh analysis. True when it changed anything. */
    bool refineMarkers();
    qreal kickMean(int fromBeat, int count, bool needHalf = true) const;
    /** min(waveform, low) / 255 averaged over [fromBeat, toBeat), the way
     *  BLT measures a section's energy; -1 without curves. */
    qreal curveEnergy(int fromBeat, int toBeat) const;
    /** Give every flag whose energy is -1 (or every flag, when all is set)
     *  the energy of its section, measured on the curves. */
    void fillMarkerEnergies(bool all);
    void markersEdited();
    void markerMoved(bool more = false); // TRACK_APP_LIVEDECK_R702: what follows a flag on another beat
    void pushUndo(const QString &what = QString());
    QString flagPlace(int beat) const;   // TRACK_APP_LIVEDECK_R702: "BAR 81", "BAR 81.2" - as the page counts them
    void waveTrack();                    // ... the track that was read just now, without its frames
    void waveFrames(const QJsonObject &obj);   // ... and its frames, a message of their own
    void wavePlace(const QJsonObject &obj);    // ... and where it is
    double waveNow() const { return m_waveTime.nsecsElapsed() / 1.0e6; }
    // TRACK_APP_MIXVIEW_R704: the two songs of a mix, for the page - nothing the engine reads
    void mixTrack();                     // the song the light follows is another one, or has its frames now
    void mixWave(const QJsonObject &obj);              // the other deck's song
    void mixPlace(const QJsonObject &obj, double now); // ... and where it is
    void mixLightPlace(const QJsonObject &obj);        // the place of the song the light follows, for its lane
    void mixFlags(const TrackSong::Ptr &song);         // which of the reader's two sets, as handleTrack picks
    void mixUpdate();                    // who is in which lane, and is it shown
    void mixShow(const TrackSong::Ptr &song);          // something in that song is new: the lane it is in says so
    void sendEvent(const QJsonObject &obj);
    void handleExtra(const QString &evt, const QJsonObject &obj);
    void learnFromFlag(const QString &type, int beat, bool added);
    void testStep(quint32 serial);       // R450_TT_STEP: one beat of the test track
    void remoteWatch();                  // R459_RM_PRIV: a quiet phone lets go of what it held
    void remoteHeld(const QString &what, bool on, const QStringList &args);
    quint32 pickRole(QString state, int role, int cursor) const;
    void driveRole(int role, quint32 fid, qreal level, int division,
                   bool hard = false);
    void beginFade(int role);
    void tickFades();
    void stopRole(int role);
    void stopAllRoles();
    int classifyFunction(Function *func) const;
    QString roleKey(QString state, int role) const;
    void saveRoles();
    void loadRoles();

    QString mapKey(QString state, int slot) const;
    void loadSettingsMaps();
    void saveLooks();

private:
    QQuickView *m_view;
    Doc *m_doc;
    TrackEngine *m_engine;

    QTcpServer *m_server;
    QList<QTcpSocket *> m_clients;
    QHash<QTcpSocket *, QByteArray> m_buffers;

    int m_port;

    QString m_title;
    qreal m_bpm;
    int m_beatCount;
    int m_downbeat = 0;          // DOWNBEAT_R104_MEMBER: the first bar starts on beat m_downbeat + 1
    int snapBar(int beat) const;
    QVariantList m_waveform;
    QVariantList m_low;
    QVariantList m_high;
    QVariantList m_kick;
    QVariantList m_kickRaw;     // R323_RAW_CURVES: per beat, unsmoothed (BLT 323+)
    QVariantList m_highRaw;
    QVariantList m_markers;
    bool m_markersManual;     // the flags are the operator's, or a cached correction
    qreal m_dropKick;         // learned: the kick a drop needs
    qreal m_breakKick;        // learned: the kick a break stays under
    // R521_LOUDBREAK_MEM: one of BLT's breaks played as a drop or a groove (runEngine)
    QString m_lbState;                   // "drop" / "normal" while it plays so; empty = BLT's flag
    QString m_lbTitle;                   // the track and ...
    int m_lbSec = -1;                    // ... the flag section it was decided in
    QString m_r709Loud;                  // TRACK_APP_ANSWERS_R709: what it played as when he pressed SECTION over it
    int m_lbFrom = -1;                   // the beat of the last switch (on or back off) there
    int m_lbBar = -1000;                 // the bar line last decided
    bool m_lbStop = false;               // his SECTION or his flags: BLT's flags until the next flag
    int m_lbQuiet = -1;                  // R192's kick look-ahead waits until this bar line (the switch's)
    QList<QVariantMap> m_undo;   // snapshots: flags + thresholds
    // TRACK_APP_LIVEDECK_R702: the flag the arrows moved last (its beat) and what UNDO calls the whole way.
    // A drag is one call since R396, so every other move is a step of its own
    int m_nudgeBeat = -1;
    QString m_nudgeHead;
    // TRACK_APP_NUDGESAVE_R703: running = taps on the arrows the reader has not heard of yet
    QTimer m_nudgeSave;
    // ... the song for the page's live deck: nothing the light reads
    TrackWaveData::Ptr m_wave;
    TrackWaveClock m_waveClock;
    QElapsedTimer m_waveTime;
    QTimer m_waveWait;                   // the frames are on their way: the coarse drawing waits this long
    bool m_waveSent = true;              // this reader sends frames (believed until one song came without)
    int m_waveBeat = -1;                 // the last beat it said, and when
    double m_waveBeatMs = 0.0;
    // TRACK_APP_MIXVIEW_R704: the last song on each player, the one the light follows and the other one that plays
    QHash<int, TrackSong::Ptr> m_songs;
    TrackSong::Ptr m_songLight;
    int m_mixOther = -1;                 // the player of the other one
    TrackDeck *m_mixTop, *m_mixBottom;
    bool m_mixRuns = false;              // the lanes are taken: a mix runs
    bool m_mixView = false;
    int m_mixLight = 0;
    bool m_mixShown = true;
    int m_waveStyle = 1;
    QTimer m_mixTimer;                   // looks at the lanes again: the page has folded a mix away, a cue is long over
    double m_mixOverMs = -1.0e9;         // when the last mix was over
    TrackSong::Ptr m_mixWasTop, m_mixWasBottom;   // ... and its order, for one that only blinked
    bool m_mixReader = false;            // this reader says where the other deck is (an older one never does)
    double m_mixNoneMs = 0.0;            // when the reader named another deck's song without its waveform
    double m_readMs = 0.0;               // when the lines being handled now were read
    bool m_readOld = false;              // ... and a newer place came in the same read
    bool m_mixing;
    QString m_nextTitle;
    QString m_key;                       // this track's key from rekordbox, or empty
    QVariantList m_nextMarkers;
    QVariantList m_cacheList;
    int m_cacheSerial = 0;               // TRACK_APP_CACHE_PHONE_R572: one up per list from the reader - the phone asks again
    QString remoteCacheLine() const;     // TRACK_APP_CACHE_PHONE_R572: the cache for the phone, its own line

    int m_currentBeat;
    bool m_playing;
    int m_trackTimeMs;
    int m_durationMs;

    QString m_analysedState;
    QString m_overrideState;
    int m_pressBeat = -1;                // R479_PRESS_KEEP_MEMBER: the beat of his SECTION press

    bool m_autoRun;
    int m_quantize;

    QStringList m_slotNames;
    QStringList m_slotFolders;
    QList<bool> m_slotSpeed;

    QMap<QString, quint32> m_lookFunctions;
    QMap<QString, bool> m_lookRandom;
    // LEVEL and STEP per section were retired in runde 150 - see
    // TrackManager::stateIntensity(). The maps are gone with them.

    QList<quint32> m_runningFunctions;
    QMap<quint32, int> m_runningAttrIds;

    int m_bpmLow;
    int m_bpmHigh;
    int m_energyTrim;
    // R184_START_SCENE_MEMBERS
    QString m_showRanNight;      // R185_SHOWRAN_NIGHT: the night the show ran with ENERGY above 0 (nightKey)
    bool m_startAuto = false;    // the start scene on stage was put up by SHOW ON
    /** SHOW ON with ENERGY above 0: the show has run tonight, and a start
     *  scene SHOW ON put up comes down. */
    void noteShowRunning();
    int m_liveBpm;
    qreal m_posBpm = 0.0;        // R301_POS_BPM: the deck's effective tempo, from BLT's pos
    qint64 m_posBpmMs = 0;
    qreal engineBpm() const;     // what the engine times on (runde 301)
    QString tempoSource() const; // LINK / DECK / TRACK / CLOCK (runde 308)

    QTimer m_energyTimer;
    QJsonObject m_aiTrackObj;            // R526_AI_KEEP: the track as BLT sent it - a switch re-reads it
    void aiReapply();
    QVariantList m_aiConf;               // R529_AI_MEMBER
    qint64 m_stopSinceMs = 0;    // STOP_GRACE_R105: when a playing track said stop
    void forgetLinkState();      // LINK_FORGET_FJ3_DECL: NEXT and the mix, as BLT forgets them

    qint64 m_lastPosMs;
    qint64 m_beatChangedMs = 0;  // R187_LAGGING_BEAT: when the beat last moved
    int m_trackPlayer = -1;      // R188_TRACK_PLAYER: the deck the track came from (-1: not sent)
    bool m_linkStale;
    QString m_tempoShown;       // R313_TEMPO_SHOWN: what the tempo line last showed

    /* ---- roles ---- */
    bool m_roleMode;
    QList<QList<quint32> > m_roleFunctions;
    QMap<QString, quint32> m_forcedRole;
    QMap<QString, bool> m_roleOff;

    QMap<int, quint32> m_roleActive;
    QMap<int, int> m_roleAttr;
    QMap<int, qreal> m_roleLevel;

    /* functions on their way out: fid -> attribute id / current level */
    QMap<quint32, int> m_fadeAttr;
    QMap<quint32, qreal> m_fadeLevel;

    int m_colorCursor;
    int m_lastColorBar;
    int m_lastEngineBeat;
    int m_lastSecStart;                   // the section the engine was last told about
    int m_lastSecEnd;
    int m_loopTop = -1;                   // R235_DJ_LOOP: the top of a running DJ loop, -1 none
    int m_jumpFrom = -100;                // the last short step back: from
    int m_jumpTo = -100;                  // ... and to
    bool m_loopAgain = false;             // TRACK_APP_LIVEDECK_R702: that step came twice - a loop, for the page to show
    // TRACK_APP_LOOP_R571: BLT's beat one past a DJ loop's top, held until the loop's jump says it never was
    QJsonObject m_phantomObj;
    QTimer m_phantomTimer;
    bool m_phantomPass = false;
    qint64 m_lastJumpMs = 0;

    /* The movement pick is sticky: it only changes when a break starts,
     * inside a one-beat dark gap. Never at a drop, never mid-section. */
    quint32 m_movePick;

    /* R450_TT_MEM: the test track */
    bool m_testTrack = false;
    qreal m_testBpm = 128.0;
    int m_testBeats = 0;                 // its length
    int m_testBeat = 0;                  // the beat it is on
    qint64 m_testTicks = 0;              // beats since it started (the clock's count)
    quint32 m_testSerial = 0;            // a stop or a new test cancels the beat on its way
    QElapsedTimer m_testClock;

    /* R459_RM_MEM: the phone remote */
    QSet<QString> m_remoteHeld;          // blackout / stutter / flash held by a finger on a phone
    QHash<QString, qint64> m_remoteHeldMs;   // R463_RM_HELD: when its phone last named it
    int m_lastStageSeen = 0;             // R464_ZERO_AFTER
    void probeBlt();                     // R465_BLT_LIVE_MEM
    QTimer m_bltProbeTimer;
    QProcess *m_bltProbe = nullptr;
    qint64 m_bltProbeMs = 0;
    bool m_bltRunning = false;
    bool m_bltKnown = false;             // R468_BLT_LOOK_MEM: a look that ran to the end said so
    void runEngineSynced();              // R470_SYNC_MEM
    void syncEarlyBeat();
    void syncSawBeat(int beat);
    void syncPlanEarly(int beat, int afterMs);
    QTimer m_syncLate, m_syncEarly;
    bool m_syncTimersOn = false;
    int m_syncRealBeat = -1;             // the last beat BLT said
    int m_syncEarlyFor = -1;             // the early timer runs the beat after this one
    int m_syncAhead = -1;                // the beat run early, before BLT said it
    bool m_syncInPos = false;            // R472_SYNC_LOOK: updateState() from a BLT packet
    bool m_syncLateSection = false;      // ... and the section it turned waits with the beat
    qint64 m_bltChainMs = 0;             // R472_BLT_FRESH: when the chain of looks began
    qint64 m_bltLaunchAskedMs = 0;       // ... and when START BLT was tapped
    bool m_bltReprobed = false;
    int m_bltLook = 0;                   // 0 the names, 1 java's windows, 2 every window
    int m_bltStartState = 0;             // R468_START_BLT_MEM
    bool m_bltLaunchPending = false;
    QTimer m_bltStartTimer;
    // R474_UPDATE_MEM (track_runtime/remote.inc.cpp)
    QString m_updateLatest, m_updateInstalled, m_updateScript;
    QStringList m_updateRolledBack;
    int m_updateStep = 0;
    QProcess *m_updateProbe = nullptr;
    QTimer m_updateTimer;
    static QString findUpdateScript();
    void readUpdateInstalled();
    void setUpdateStep(int state);
    void updateCheck();
    // R475_UPDATE_MEM: one update at a time, and update-qlc.cmd's flags
    QTimer m_updatePoll;
    qint64 m_updateStartedMs = 0;
    bool m_updateSawBusy = false;
    static QString updateDir();
    static bool updateFlag(const QString &name, qint64 freshMs);
    void updateShowFlag();
    void updatePoll();
    void bltProbed(bool running);
    void setBltStart(int state);
    static QString bltShortcut();
    qint64 m_remoteSeenMs = 0;           // the last line from a phone
    TrackPhone *m_phone = nullptr;       // TRACK_APP_CONTROL_PHONE_R713: CONTROL's lines, from the first one on
    QTimer m_remoteTimer;
    bool m_remoteTimerOn = false;
    QJsonArray m_remoteGroups;           // the groups for the phone, every 2 s
    qint64 m_remoteGroupsMs = 0;

    /* R486_MI_MEM: MIDI LEARN (track_runtime/midimap.inc.cpp) */
    struct MidiMap
    {
        quint32 universe = 0;
        quint32 channel = 0;             // QLC's: CC n, 128 + note, OMNI's MIDI channel in bits 12-15
        QString device;                  // the input's name when it was learned
        QString target;                  // the control's objectName on the page
        int kind = 0;                    // 0 fader, 1 button, 2 held
        int lastRaw = -1;                // the last value heard, 0..255
        int appliedRaw = -1;             // the value that last moved the control
        int anchorRaw = -1;              // where it rested when it let go
        bool taken = false;              // a fader that has picked the control up
        qreal lastSet = -1.0;            // what it set
        bool armed = false;              // a held pad that holds
        int boGen = 0;                   // TRACK_APP_PAD_R561: BLACKOUT's let-go count when the pad armed it
        qint64 pressMs = 0;
        QString warn;                    // a VC widget on the same channel
        bool heard = false;              // TRACK_APP_MIDIMARK_R705: it spoke since its controller came
    };
    QList<MidiMap> m_midiMaps;
    QList<MidiMap> m_midiUndo;
    // TRACK_APP_MIDIMARK_R705: is the controller a control was learned on here now (by map, as it was last told to the
    // page), and the QLC+ universes something was heard from (a network input is there once it has spoken)
    QByteArray m_r705Here;
    QSet<quint32> m_r705Heard;
    bool r705MapHere(const MidiMap &m) const;
    bool r705Look();
    bool r705NoController() const;
    void r705WaitBanner(int kind);
    void r705Banner();
    bool m_midiInit = false;
    QTimer m_midiPatchTimer;             // TRACK_APP_MIDI_R571: no live MIDI input - look for the controller
    void midiAutoPatch();                // TRACK_APP_MIDI_R571
    QSet<quint32> m_midiDeadSeen;        // TRACK_APP_MIDI_R571: universes whose MIDI patch pointed at nothing
    int m_midiOwnU = -1;                 // TRACK_APP_MIDI_R571B: the universe TRACK patched the controller on
    QString m_midiOwnName;               // ... and the device
    QString m_midiListSeen;              // TRACK_APP_MIDIFIX_R615: the last MIDI input list logged
    QString m_midiFailName;              // the device that would not open (logged once)
    QString m_midiSeenList;              // TRACK_APP_MIDI_R571C: the MIDI inputs last logged
    bool m_midiRawHooked = false;        // TRACK_APP_MIDI_R571D: TRACK hears the MIDI plugin itself
    bool m_midiFromRaw = false;          // ... this midiInput() is the plugin's own (not the patch's)
    bool m_midiPatchWorks = false;       // ... the patch delivered a value: the plugin's are not needed
    qint64 m_midiRawCount = 0;           // ... values the plugin heard
    qint64 m_midiRescanMs = -1;          // TRACK_APP_MIDIFIX_R575: the last device rescan (no controller listed)
    int m_midiRescans = 0;
    int m_midiOpenTries = 0;             // TRACK_APP_MIDI_R571F: asked the plugin to open the controller
    // TRACK_APP_CDJLOOP_R582: the followed deck's own loop (from a helper that can read it) - -1 unknown / none
    bool m_cdjLoopOk = false;
    bool m_cdjLooping = false;           // TRACK_APP_NXS2LOOP_R586: the deck says it loops (an NXS2: not where)
    // TRACK_APP_FIX_R588: the reader went quiet for 30 s (the warning stays until it speaks again), his flag
    // corrections made while no reader was connected (title -> the line), the port's retry said once, and the
    // pads a controller that went away still held
    bool m_r590MidiOk = false;
    bool m_r588Quiet = false;
    QHash<QString, QByteArray> m_r588Markers;
    bool m_r588PortSaid = false;
    void r588MidiLetGo();
    int m_cdjLoopFrom = -1;
    int m_cdjLoopTo = -1;
    int m_midiOpenState = -1;            // TRACK_APP_MIDI_R572: the plugin's own word - 1 open, 0 not open, -1 unknown
    qint64 m_midiOpenLastMs = 0;         // ... and when TRACK last asked it to open
    qint64 m_midiLastMs = -1;            // ... the last value heard, to drop a copy of it (one per extra open request)
    quint32 m_midiLastCh = 0xFFFFFFFFu;
    uchar m_midiLastVal = 0;
    void midiOpenIfDeaf(class QLCIOPlugin *midi, quint32 line);
    // TRACK_APP_MIDIHEAL_R599 (Tobias 11-14: "Listening on MIDI Mix, men ingen Last heard"): the first device change
    // of a burst (Windows' WM_DEVICECHANGE), the last time TRACK opened the controller again and how often in a
    // row without hearing it, the settle timer, the Windows filter installed
    qint64 m_r599DevMs = -1;
    qint64 m_r599ReopenMs = -1;
    int m_r599Reopens = 0;
    int m_r599Waits = 0;
    QTimer m_r599DevTimer;
    bool m_r599Filter = false;
    void r599DevChanged();
    void r599DevSettle();
    void r599Reopen(const QString &why);
    // TRACK_APP_MIDIFIX_R574: another controller / number is another start - what was heard is forgotten
    void midiOwnReset() { m_midiPatchWorks = false; m_midiRawCount = 0; m_midiOpenTries = 0; m_midiOpenState = -1; r588MidiLetGo(); }
    // TRACK_APP_OWNMIDI_R623 (Tobias 11-20: "evt. maa vi bygge et helt nyt midi system"): the TRACK app reads its
    // controller itself (the end of trackmanager.cpp). Its ports are universes 1000.. - never one of QLC+'s
    static bool r623Own(quint32 universe) { return universe >= 1000 && universe < 1064; }
    bool r623Active() const;
    QString r623Name(quint32 universe) const;
    QString r623MapSource(const MidiMap &m) const;
    void r623Tick();
    void r623Sync();
    void r623Rehome();
    void r599Hook();
    bool m_r623Started = false;
    unsigned m_r623Serial = 0xFFFFFFFFu;  // the port list last looked at
    QStringList m_r623Names;             // by port: the name, the state (-1 not in Windows' list, 0 closed, 1 open,
    QVector<int> m_r623States;           // 2 refused) and whether it has spoken since it opened
    QVector<bool> m_r623Heard;
    QStringList m_r623Bases;             // ... its name as r594MidiBase has it
    QSet<quint32> m_r623Qlc;             // TRACK_APP_VCHANDON_R624: the QLC+ universes the show's MIDI patch stood on
    QString m_r623Listen;                // the MIDI page's line
    bool m_r623Ok = false;               // ... and its dot: a controller is open
    QString m_r623PortsSaid;             // logged last
    QString m_r623UsbSaid;
    qint64 m_r623UsbMs = 0;              // the USB bus last read
    bool m_midiLearn = false;
    bool m_midiCanUndo = false;
    bool m_midiDirty = false;
    QString m_midiTarget;
    QString m_midiListen;
    QString m_midiLast;
    QVariantMap m_midiBanner;
    qint64 m_midiLearnMs = 0;
    qint64 m_midiHazeMoveMs = 0;         // the haze burst's last move
    QTimer m_midiTimer;
    int m_r561BoOff = 0;                 // TRACK_APP_PAD_R561: how often BLACKOUT was let go
    bool m_r561BoWas = false;
    void midiInit();
    void midiLoad();
    void midiRelease(MidiMap &m);       // MIDI_EDIT_RELEASE_API
    void midiSave();
    void midiTick();
    void midiTouch();
    int midiFind(quint32 universe, quint32 channel);
    int midiKind(const QString &target) const;
    QString midiName(const QString &target) const;
    QString midiSource(quint32 universe, quint32 channel, bool shortForm) const;
    qreal midiCurrent(const QString &target) const;
    void midiFader(int idx, int raw, qint64 now);
    void midiButton(int idx, int raw, qint64 now);
    void midiTap(const QString &target);
    void midiLearnHeard(quint32 universe, quint32 channel, int raw);
    void midiSetBanner(int kind, const QString &text, const QString &sub, const QString &target);
    void midiIdleBanner();
    void midiScanVc();
};

#endif // TRACKMANAGER_H
